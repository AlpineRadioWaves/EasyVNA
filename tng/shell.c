/*
 * EasyVNA-TNG: the USB command line, in the NanoVNA style ("ch> " prompt), so PC programs
 * such as NanoVNA-Saver can talk to it. Only port 1 (S11) is measured; S21 answers are zero.
 * GPL v3 or later.
 */
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "usb.h"
#include "core.h"
#include "ui.h"
#include "gfx.h"

static char line[96];
static int line_n;
static uint32_t sh_f0 = 50000, sh_f1 = 900000000;
static int sh_n = 101;
static gam_t sh_g[POINTS_MAX], sh_g21[POINTS_MAX];
static bool sh_have, sh_have21;

static void out(const char *s) { usb_puts(s); }
static void out_u(uint32_t v) { char b[12], t[11]; int n = 0; do { t[n++] = (char)('0' + v % 10); v /= 10; } while (v); for (int k = 0; k < n; k++) b[k] = t[n - 1 - k]; b[n] = 0; out(b); }
static void out_f(float v) {
  char b[24], *p = b;
  if (v < 0) { *p++ = '-'; v = -v; }
  if (!(v < 1e9f)) { out("0.000000000"); return; }
  uint32_t ip = (uint32_t)v;
  float fr = v - (float)ip;
  p = fmt_int(p, (int32_t)ip);
  *p++ = '.';
  uint32_t f = (uint32_t)(fr * 1000000000.0f + 0.5f);
  if (f >= 1000000000u) f = 999999999u;
  for (uint32_t d = 100000000u; d; d /= 10) *p++ = (char)('0' + f / d % 10);
  *p = 0;
  out(b);
}
static void out_f1(float v) { char b[16]; fmt_float(b, v, 1); out(b); }
static uint32_t parse_freq(const char *s) {
  /* plain Hz, or with k / M / G */
  double v = 0, frac = 0, div = 1; int dot = 0;
  for (; *s; s++) {
    if (*s >= '0' && *s <= '9') { if (dot) { div *= 10; frac = frac * 10 + (*s - '0'); } else v = v * 10 + (*s - '0'); }
    else if (*s == '.') dot = 1;
    else if (*s == 'k' || *s == 'K') { v = (v + frac / div) * 1e3; frac = 0; div = 1; break; }
    else if (*s == 'M') { v = (v + frac / div) * 1e6; frac = 0; div = 1; break; }
    else if (*s == 'G') { v = (v + frac / div) * 1e9; frac = 0; div = 1; break; }
    else break;
  }
  v += frac / div;
  if (v < 0) v = 0;
  if (v > 4e9) v = 4e9;
  return (uint32_t)v;
}

/* ---- screen copy for the PC (Web App, EasyVNA Desktop) ---- */
/* Find out how the panel hands pixels back: draw four known pixels in the top left corner, read
   them back raw, and see which way of unpacking gives them again. The screen is drawn anew after. */
static const uint16_t probe[4] = {0xF800, 0x07E0, 0x001F, 0xFFFF};
static uint16_t probe_raw[12];
static int decode_ok(int fmt) {
  int pack = fmt & 3, sw = fmt & 4;
  const uint16_t *w = probe_raw;
  for (int i = 0; i < 4; i++) {
    uint8_t r, g, b;
    if (pack == 1) {
      uint16_t v = w[i];
      if (sw) v = (uint16_t)((v & 0x07E0) | (v >> 11) | (v << 11));
      if (v != probe[i]) return 0;
      continue;
    }
    if (pack == 2) { r = w[2 * i] >> 8; g = w[2 * i] & 0xFF; b = w[2 * i + 1] >> 8; }
    else {
      const uint16_t *q = w + (i / 2) * 3;
      if (i & 1) { r = q[1] & 0xFF; g = q[2] >> 8; b = q[2] & 0xFF; }
      else { r = q[0] >> 8; g = q[0] & 0xFF; b = q[1] >> 8; }
    }
    uint16_t v = sw ? RGB(b, g, r) : RGB(r, g, b);
    if (v != probe[i]) return 0;
  }
  return 1;
}
static void read_probe(void) {
  lcd_blit(0, 0, 4, 1, probe);
  lcd_read_raw(0, 0, 4, 1, probe_raw, 12);
  static const int order[6] = {0, 1, 2, 4, 5, 6};
  lcd_read_fmt = -2;
  for (int k = 0; k < 6; k++) if (decode_ok(order[k])) { lcd_read_fmt = order[k]; break; }
  ui_request_redraw();
}
static bool screen_ready(void) {
  if (lcd_read_fmt == -1) read_probe();
  return lcd_read_fmt >= 0;
}
static void out_hex4(uint16_t v) { char b[6]; fmt_hex(b, v, 4); out(b); }
static void cmd_lcdtest(void) {
  read_probe();
  out("lcd id "); out_hex4(lcd_id[0]); out(" "); out_hex4(lcd_id[1]); out(" "); out_hex4(lcd_id[2]); out("\r\n");
  out("raw");
  for (int i = 0; i < 12; i++) { out(" "); out_hex4(probe_raw[i]); }
  out("\r\nformat "); out(lcd_read_fmt >= 0 ? "" : "none ");
  char b[12]; fmt_int(b, lcd_read_fmt); out(b); out("\r\n");
}
static uint16_t cap_row[LCD_W];
/* plain: 480 x 800, RGB565 big endian (as NanoVNA's "capture") */
static void cmd_capture(void) {
  bool ok = screen_ready();
  for (int y = 0; y < LCD_H; y++) {
    if (ok) lcd_read(0, y, LCD_W, 1, cap_row); else for (int x = 0; x < LCD_W; x++) cap_row[x] = 0;
    for (int x = 0; x < LCD_W; x++) cap_row[x] = (uint16_t)((cap_row[x] >> 8) | (cap_row[x] << 8));
    if (!usb_write(cap_row, sizeof cap_row)) return;     /* the PC stopped reading */
  }
}
/* "ecap [last]" as EasyVNA H: "<frame> 0" when nothing was drawn since frame <last>, else
   "<frame> 1" and the screen PackBits-packed (c & 0x80: (c & 0x7F) + 1 times the next pixel,
   else c + 1 pixels follow), pixels big endian */
static uint8_t cap_pack[2 + LCD_W * 2 + LCD_W / 64 + 8];
static int rle_pack(const uint16_t *p, int n, uint8_t *o) {
  uint8_t *s = o;
  int i = 0;
  while (i < n) {
    int r = 1;
    while (i + r < n && r < 128 && p[i + r] == p[i]) r++;
    if (r >= 2) { *o++ = (uint8_t)(0x80 | (r - 1)); *o++ = (uint8_t)(p[i] >> 8); *o++ = (uint8_t)p[i]; i += r; continue; }
    int l = 1;
    while (i + l < n && l < 128 && !(i + l + 1 < n && p[i + l] == p[i + l + 1])) l++;
    *o++ = (uint8_t)(l - 1);
    for (int k = 0; k < l; k++) { *o++ = (uint8_t)(p[i + k] >> 8); *o++ = (uint8_t)p[i + k]; }
    i += l;
  }
  return (int)(o - s);
}
static void cmd_ecap(int argc, char *argv[]) {
  bool ok = screen_ready();
  uint16_t fr = (uint16_t)lcd_gen;
  char b[12];
  fmt_int(b, fr); out(b);
  if (argc > 1 && (uint16_t)atoi(argv[1]) == fr) { out(" 0\r\n"); return; }
  out(" 1\r\n");
  for (int y = 0; y < LCD_H; y++) {
    if (ok) lcd_read(0, y, LCD_W, 1, cap_row); else for (int x = 0; x < LCD_W; x++) cap_row[x] = 0;
    if (!usb_write(cap_pack, rle_pack(cap_row, LCD_W, cap_pack))) return;
  }
}

/* "ecapb last y0 n": rows y0 .. y0+n-1 for the Web App, each row as a 2-byte length (big endian)
   and the row PackBits-packed as in ecap; the PC can check every row and ask again for a band */
static void cmd_ecapb(int argc, char *argv[]) {
  bool ok = screen_ready();
  uint16_t fr = (uint16_t)lcd_gen;
  int y0 = argc > 2 ? atoi(argv[2]) : 0, n = argc > 3 ? atoi(argv[3]) : LCD_H;
  if (y0 < 0) y0 = 0;
  if (y0 > LCD_H) y0 = LCD_H;
  if (n < 0 || y0 + n > LCD_H) n = LCD_H - y0;
  char b[12];
  fmt_int(b, fr); out(b);
  if (y0 == 0 && argc > 1 && argv[1][0] != '-' && (uint16_t)atoi(argv[1]) == fr) { out(" 0\r\n"); return; }
  out(" 1\r\n");
  for (int y = y0; y < y0 + n; y++) {
    if (ok) lcd_read(0, y, LCD_W, 1, cap_row); else for (int x = 0; x < LCD_W; x++) cap_row[x] = 0;
    int len = rle_pack(cap_row, LCD_W, cap_pack + 2);
    cap_pack[0] = (uint8_t)(len >> 8); cap_pack[1] = (uint8_t)len;
    if (!usb_write(cap_pack, len + 2)) return;
  }
}

static void cmd_info(void) {
  out("EasyVNA-TNG " TNG_VERSION "\r\n");
#ifdef DT_FV2_REVC
  out("Board: NanoVNA-F V2 Rev.C (GD32F103)\r\n");
#else
  out("Board: NanoVNA-F V2 (AT32F403A)\r\n");
#endif
  out("Firmware by OE4JHW, GPL v3\r\n");
  out("Calibration slots: ");
  for (int i = 0; i < CAL_SLOTS; i++) out(cal_valid(i) ? "1" : "0");
  out("\r\n");
}
static void print_freqs(void) {
  for (int i = 0; i < sh_n; i++) {
    uint32_t f = sh_n > 1 ? sh_f0 + (uint32_t)((uint64_t)(sh_f1 - sh_f0) * (uint32_t)i / (uint32_t)(sh_n - 1)) : sh_f0;
    out_u(f); out("\r\n");
  }
}
static void measure_shell(void) {
  bool p = sweep_paused();
  sweep_pause(true);
  measure_block(sh_f0, sh_f1, sh_n, sh_g);
  sweep_pause(p);
  sh_have = true;
}

static void measure_shell21(void) {
  bool p = sweep_paused();
  sweep_pause(true);
  measure_s21_block(sh_f0, sh_f1, sh_n, sh_g21);
  sweep_pause(p);
  sh_have21 = true;
}
/* "s21test": levels of the reference and of port 2 at every receiver gain, for setting up S21 */
static void cmd_s21test(void) {
  static const uint32_t fq[9] = {1000000, 10000000, 30000000, 100000000, 145000000, 435000000, 1000000000, 2000000000, 3000000000u};
  bool p = sweep_paused();
  sweep_pause(true);
  out("MHz gain ref_dBFS port2_dBFS S21_dB\r\n");
  for (int i = 0; i < 9; i++)
    for (int g = 0; g < 4; g++) {
      rf_set_freq(fq[i]);
      cf_t ref, p2;
      rf_measure_s21_raw(&ref, &p2, 3000, g);
      float lr = rf_level_db(&ref, 3000), lp = rf_level_db(&p2, 3000);
      char b[16];
      fmt_int(b, (int32_t)(fq[i] / 1000000)); out(b); out(" "); fmt_int(b, g); out(b); out(" ");
      out_f1(lr); out(" "); out_f1(lp); out(" "); out_f1(lp - lr); out("\r\n");
    }
  sweep_pause(p);
}

static void run(char *argv[], int argc) {
  const char *c = argv[0];
  if (!strcmp(c, "help")) {
    out("commands: info version sweep scan data frequencies pause resume callsign capture ecap ecapb easy etap ekey lcdtest s21test s21gain bright touchcal reset\r\n");
  } else if (!strcmp(c, "version")) {
    out(TNG_VERSION "\r\n");
  } else if (!strcmp(c, "info")) {
    cmd_info();
  } else if (!strcmp(c, "sweep")) {
    if (argc == 1) { out_u(sh_f0); out(" "); out_u(sh_f1); out(" "); out_u((uint32_t)sh_n); out("\r\n"); return; }
    if (argc >= 2) sh_f0 = parse_freq(argv[1]);
    if (argc >= 3) sh_f1 = parse_freq(argv[2]);
    if (argc >= 4) sh_n = atoi(argv[3]);
    if (sh_n < 1) sh_n = 1;
    if (sh_n > POINTS_MAX) sh_n = POINTS_MAX;
    if (sh_f0 < FREQ_MIN) sh_f0 = FREQ_MIN;
    if (sh_f1 > FREQ_MAX) sh_f1 = FREQ_MAX;
    sh_have = false;
  } else if (!strcmp(c, "frequencies")) {
    print_freqs();
  } else if (!strcmp(c, "data")) {
    int port = argc > 1 ? atoi(argv[1]) : 0;
    if (port == 0 && !sh_have) measure_shell();
    if (port == 1 && !sh_have21) measure_shell21();
    for (int i = 0; i < sh_n; i++) {
      const gam_t *g = port == 1 ? &sh_g21[i] : &sh_g[i];
      out_f(g->re); out(" "); out_f(g->im); out("\r\n");
    }
    if (port == 1) { sh_have = false; sh_have21 = false; }   /* the next "data 0" measures again */
  } else if (!strcmp(c, "scan")) {
    if (argc < 3) { out("usage: scan {start(Hz)} {stop(Hz)} [points] [outmask]\r\n"); return; }
    sh_f0 = parse_freq(argv[1]); sh_f1 = parse_freq(argv[2]);
    sh_n = argc > 3 ? atoi(argv[3]) : 101;
    int mask = argc > 4 ? atoi(argv[4]) : 0;
    if (sh_n < 1) sh_n = 1;
    if (sh_n > POINTS_MAX) sh_n = POINTS_MAX;
    measure_shell();
    if (mask & 4) measure_shell21();
    for (int i = 0; mask && i < sh_n; i++) {
      uint32_t f = sh_n > 1 ? sh_f0 + (uint32_t)((uint64_t)(sh_f1 - sh_f0) * (uint32_t)i / (uint32_t)(sh_n - 1)) : sh_f0;
      bool sp = false;
      if (mask & 1) { out_u(f); sp = true; }
      if (mask & 2) { if (sp) out(" "); out_f(sh_g[i].re); out(" "); out_f(sh_g[i].im); sp = true; }
      if (mask & 4) { if (sp) out(" "); out_f(sh_g21[i].re); out(" "); out_f(sh_g21[i].im); }
      out("\r\n");
    }
  } else if (!strcmp(c, "pause")) {
    sweep_pause(true);
  } else if (!strcmp(c, "resume")) {
    sweep_pause(false);
  } else if (!strcmp(c, "callsign")) {
    if (argc > 1) {
      int n = 0;
      for (int a = 1; a < argc && n < CALL_MAX; a++) {
        if (a > 1 && n < CALL_MAX) cfg.call[n++] = ' ';
        for (const char *p = argv[a]; *p && n < CALL_MAX; p++) cfg.call[n++] = (char)(*p >= 'a' && *p <= 'z' ? *p - 32 : *p);
      }
      cfg.call[n] = 0;
      cfg_save();
      ui_request_redraw();
    }
    out(cfg.call); out("\r\n");
  } else if (!strcmp(c, "capture")) {
    cmd_capture();
  } else if (!strcmp(c, "ecap")) {
    cmd_ecap(argc, argv);
  } else if (!strcmp(c, "ecapb")) {
    cmd_ecapb(argc, argv);
  } else if (!strcmp(c, "bright")) {
    /* backlight in % for trying out (the steps in the menu are 20 .. 100 %) */
    if (argc > 1) lcd_backlight(atoi(argv[1]));
    out("ok\r\n");
  } else if (!strcmp(c, "bl")) {
    /* finding out how this board dims: bl pin 0|1, bl hz N, bl mode 1|2|3 (1 PWM, 2 panel, 3 both) */
    const char *k = argc > 1 ? argv[1] : "";
    int v = argc > 2 ? atoi(argv[2]) : -1;
    if (!strcmp(k, "pin") && v >= 0) lcd_backlight_pin(v);
    else if (!strcmp(k, "hz") && v >= 50 && v <= 100000) { bl_hz = (uint32_t)v; lcd_backlight_again(); }
    else if (!strcmp(k, "mode") && v >= 0 && v <= 3) { bl_mode = v; lcd_backlight_again(); }
    char b[12];
    out("mode "); fmt_int(b, bl_mode); out(b); out(" hz "); fmt_int(b, (int32_t)bl_hz); out(b); out("\r\n");
  } else if (!strcmp(c, "s21test")) {
    cmd_s21test();
  } else if (!strcmp(c, "s21gain")) {
    if (argc > 1) { int g = atoi(argv[1]); if (g >= 0 && g <= 3) s21_gain = g; }
    char b[8]; fmt_int(b, s21_gain); out(b); out("\r\n");
  } else if (!strcmp(c, "lcdtest")) {
    cmd_lcdtest();
  } else if (!strcmp(c, "easy")) {
    /* for the Web App and EasyVNA Desktop: name, version, screen size */
    out("EasyVNA-TNG " TNG_VERSION " 480 800\r\n");
  } else if (!strcmp(c, "etap")) {
    if (argc < 3) { out("usage: etap x y [ms]\r\n"); return; }
    int x = atoi(argv[1]), y = atoi(argv[2]), ms = argc > 3 ? atoi(argv[3]) : 100;
    if (ms < 40) ms = 40;
    input_inject(EV_TOUCH_DOWN, x, y, (uint32_t)ms);
    if (ms >= 2000) { input_inject(EV_TOUCH_HOLD, x, y, 2000); input_inject(EV_TOUCH_UP, x, y, 0xFFFFFFFFu); }
    else input_inject(EV_TOUCH_UP, x, y, (uint32_t)ms);
  } else if (!strcmp(c, "ekey")) {
    /* the three keys; the names of EasyVNA H work too */
    const char *k = argc > 1 ? argv[1] : "";
    int t = !strcmp(k, "left") || !strcmp(k, "minus") ? EV_KEY_LEFT
          : !strcmp(k, "right") || !strcmp(k, "plus") ? EV_KEY_RIGHT
          : !strcmp(k, "mid") || !strcmp(k, "ok") ? EV_KEY_MID
          : !strcmp(k, "long") || !strcmp(k, "back") ? EV_KEY_MID_LONG : 0;
    if (t) input_inject(t, 0, 0, 0); else out("keys: left mid right long (or minus ok plus back)\r\n");
  } else if (!strcmp(c, "touchcal")) {
    touch_calibrate();
    ui_request_redraw();
  } else if (!strcmp(c, "reset")) {
    out("\r\n");
    usb_poll();
    REG(0xE000ED0C) = 0x05FA0004;              /* system reset */
  } else {
    out(c); out("?\r\n");
  }
}

void shell_task(void) {
  uint8_t b[32];
  int n = usb_read(b, sizeof b);
  for (int i = 0; i < n; i++) {
    char ch = (char)b[i];
    if (ch == '\r' || ch == '\n') {
      if (ch == '\n' && line_n == 0) continue;
      usb_puts("\r\n");
      line[line_n] = 0;
      char *argv[8]; int argc = 0;
      for (char *p = line; *p && argc < 8;) {
        while (*p == ' ') *p++ = 0;
        if (!*p) break;
        argv[argc++] = p;
        while (*p && *p != ' ') p++;
      }
      if (argc) run(argv, argc);
      line_n = 0;
      usb_puts("ch> ");
    } else if (ch == 8 || ch == 127) {
      if (line_n) { line_n--; usb_puts("\b \b"); }
    } else if (line_n < (int)sizeof line - 1 && ch >= 32) {
      line[line_n++] = ch;
      usb_write(&ch, 1);                      /* echo, as NanoVNA does */
    }
  }
}

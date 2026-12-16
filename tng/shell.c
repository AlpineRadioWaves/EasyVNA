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

static char line[96];
static int line_n;
static uint32_t sh_f0 = 50000, sh_f1 = 900000000;
static int sh_n = 101;
static gam_t sh_g[POINTS_MAX];
static bool sh_have;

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

static void cmd_info(void) {
  out("EasyVNA-TNG " TNG_VERSION "\r\n");
  out("Board: NanoVNA-F V2 (AT32F403A)\r\n");
  out("Firmware by OE4JHW, hardware layer from DipStick by HamRadioDude, GPL v3\r\n");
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

static void run(char *argv[], int argc) {
  const char *c = argv[0];
  if (!strcmp(c, "help")) {
    out("commands: info version sweep scan data frequencies pause resume callsign capture touchcal reset\r\n");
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
    for (int i = 0; i < sh_n; i++) {
      if (port == 0) { out_f(sh_g[i].re); out(" "); out_f(sh_g[i].im); out("\r\n"); }
      else out("0.000000000 0.000000000\r\n");
    }
    if (port == 1) sh_have = false;           /* the next "data 0" measures again */
  } else if (!strcmp(c, "scan")) {
    if (argc < 3) { out("usage: scan {start(Hz)} {stop(Hz)} [points] [outmask]\r\n"); return; }
    sh_f0 = parse_freq(argv[1]); sh_f1 = parse_freq(argv[2]);
    sh_n = argc > 3 ? atoi(argv[3]) : 101;
    int mask = argc > 4 ? atoi(argv[4]) : 0;
    if (sh_n < 1) sh_n = 1;
    if (sh_n > POINTS_MAX) sh_n = POINTS_MAX;
    measure_shell();
    for (int i = 0; mask && i < sh_n; i++) {
      uint32_t f = sh_n > 1 ? sh_f0 + (uint32_t)((uint64_t)(sh_f1 - sh_f0) * (uint32_t)i / (uint32_t)(sh_n - 1)) : sh_f0;
      bool sp = false;
      if (mask & 1) { out_u(f); sp = true; }
      if (mask & 2) { if (sp) out(" "); out_f(sh_g[i].re); out(" "); out_f(sh_g[i].im); sp = true; }
      if (mask & 4) { if (sp) out(" "); out("0.000000000 0.000000000"); }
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
    /* 480 x 800 pixels, RGB565 little endian, row by row (experimental: reads the panel back) */
    static uint16_t row[LCD_W];
    for (int y = 0; y < LCD_H; y++) {
      lcd_read(0, y, LCD_W, 1, row);
      usb_write(row, sizeof row);
    }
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

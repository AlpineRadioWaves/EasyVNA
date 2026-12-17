/*
 * EasyVNA-TNG on a PC: the board functions draw into memory, a made-up antenna answers the
 * receiver, and a script taps through the screens and saves each one as a PPM picture.
 *   make sim && build/sim out_dir
 * GPL v3 or later.
 */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "core.h"
#include "ui.h"
#include "usb.h"

/* ---------------- screen ---------------- */
static uint16_t fb[LCD_H][LCD_W];
uint8_t lcd_id[3] = {0x00, 0x40, 0x00};
uint8_t lcd_alt;
uint32_t cpu_hz = 168000000;
static int flipped;
static void put(int x, int y, uint16_t c) {
  if (x < 0 || y < 0 || x >= LCD_W || y >= LCD_H) return;
  if (flipped) { x = LCD_W - 1 - x; y = LCD_H - 1 - y; }
  fb[y][x] = c;
}
uint32_t lcd_gen;
int lcd_read_fmt = -1;
void fill(int x, int y, int w, int h, uint16_t c) { lcd_gen++; for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) put(x + i, y + j, c); }
void lcd_blit(int x, int y, int w, int h, const uint16_t *px) { lcd_gen++; for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) put(x + i, y + j, *px++); }
void lcd_blit_swapped(int x, int y, int w, int h, const uint16_t *px) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++, px++) put(x + i, y + j, (uint16_t)((*px >> 8) | (*px << 8))); }
void lcd_set_flip(int on) { flipped = on; }
/* the panel's memory as it reads back: the turned picture comes back turned again */
static uint16_t get(int x, int y) { if (flipped) { x = LCD_W - 1 - x; y = LCD_H - 1 - y; } return fb[y][x]; }
static int sim_beeps, sim_last_hz;
void buzzer_tone(uint32_t hz) { if (hz && !sim_last_hz) sim_beeps++; sim_last_hz = (int)hz; }
int lcd_read(int x, int y, int w, int h, uint16_t *px) {
  if (lcd_read_fmt < 0) return 0;
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) *px++ = get(x + i, y + j);
  return 1;
}
/* behaves like the OTM8009A: R G B bytes, three words for two pixels */
int lcd_read_raw(int x, int y, int w, int h, uint16_t *wd, int n) {
  uint8_t by[64]; int k = 0;
  for (int j = 0; j < h; j++) for (int i = 0; i < w && k < 60; i++) {
    uint16_t c = get(x + i, y + j);
    by[k++] = (uint8_t)((c >> 11) << 3); by[k++] = (uint8_t)(((c >> 5) & 63) << 2); by[k++] = (uint8_t)((c & 31) << 3);
  }
  for (int i = 0; i < n; i++) wd[i] = (uint16_t)((2 * i + 1 < k) ? (by[2 * i] << 8 | by[2 * i + 1]) : 0);
  return n;
}
void lcd_init(void) {}

/* ---------------- time ---------------- */
static uint32_t clk;
uint32_t now_ms(void) { return clk; }
void time_init(void) {}
void delay_ms(uint32_t ms) { clk += ms; }
void udelay(uint32_t us) { (void)us; }

/* ---------------- keys and touch (scripted) ---------------- */
static int keys, tx = -1, ty = -1;
int buttons(void) { return keys; }
void touch_init(void) {}
int touch_raw(int *x, int *y) { clk++; if (tx < 0) return 0; *x = tx; *y = ty; return 1; }
void spi_flash_read(uint32_t addr, uint8_t *buf, uint32_t len) { memset(buf, 0, len); }

/* ---------------- flash ---------------- */
uint8_t sim_flash[FLASH2_SIZE];
int flash2_erase(uint32_t addr, uint32_t len) { memset(sim_flash + (addr - FLASH2_BASE), 0xFF, len); return 1; }
int flash2_write(uint32_t addr, const void *d, uint32_t len) { memcpy(sim_flash + (addr - FLASH2_BASE), d, len); return 1; }
void bat_init(void) {}
int bat_pin_mv(void) { return 2050; }
int hw_clock_init(void) { return 1; }
void hw_gpio_init(void) {}
void pin_mode(uint32_t p, int n, uint32_t m) {}

/* ---------------- number formatting (copied from board/hw.c) ---------------- */
char *fmt_int(char *b, int32_t v) {
  char t[12]; int n = 0; uint32_t u = v < 0 ? (uint32_t)-v : (uint32_t)v;
  do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
  if (v < 0) *b++ = '-';
  while (n) *b++ = t[--n];
  *b = 0;
  return b;
}
char *fmt_fix(char *b, int32_t v, int dec) {
  int32_t p = 1;
  for (int i = 0; i < dec; i++) p *= 10;
  uint32_t u = v < 0 ? (uint32_t)-v : (uint32_t)v;
  if (v < 0) *b++ = '-';
  b = fmt_int(b, (int32_t)(u / (uint32_t)p));
  if (dec) { *b++ = '.'; uint32_t fr = u % (uint32_t)p; for (int32_t q = p / 10; q > 0; q /= 10) *b++ = (char)('0' + fr / (uint32_t)q % 10); }
  *b = 0;
  return b;
}
char *fmt_hex(char *b, uint32_t v, int digits) {
  for (int i = digits - 1; i >= 0; i--) { b[i] = "0123456789ABCDEF"[v & 15]; v >>= 4; }
  b[digits] = 0;
  return b + digits;
}

/* ---------------- the receiver: a 40 m dipole, resonant at 7.08 MHz ---------------- */
static double cur_f;
int rf_init(void) { return RF_SI5351_FOUND | RF_ADC_RUNNING; }
void rf_set_freq(uint32_t hz) { cur_f = hz; clk += 1; }
/* a cable instead of the antenna: 4 m of 50 ohm, then a bad joint (60 ohm for 0.3 m), then
   8 m of 50 ohm; VF 0.66, loss 0.5 dB / 10 m at 10 MHz rising with the square root of f.
   sim_cable 1 = far end open, 2 = far end shorted, 3 = 75 ohm cable 10 m (open), 4 = same shorted */
static int sim_cable;
typedef struct { double re, im; } cx;
static cx cmul(cx a, cx b) { return (cx){a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
static cx cdiv(cx a, cx b) { double d = b.re * b.re + b.im * b.im; return (cx){(a.re * b.re + a.im * b.im) / d, (a.im * b.re - a.re * b.im) / d}; }
static cx c_tanh(cx z) {   /* tanh(a + jb) */
  double a = z.re, b = z.im, d = cosh(2 * a) + cos(2 * b);
  return (cx){sinh(2 * a) / d, sin(2 * b) / d};
}
static cx line(cx zl, double z0, double len, double f) {
  /* Zin = Z0 (ZL + Z0 tanh(gl)) / (Z0 + ZL tanh(gl)), g = alpha + j beta */
  double v = 0.66 * 2.998e8, beta = 2 * M_PI * f / v;
  double alpha = 0.05 / 8.686 * sqrt(f / 10e6);          /* nepers per metre */
  cx t = c_tanh((cx){alpha * len, beta * len}), Z0 = {z0, 0};
  if (zl.re > 1e8) return cdiv(Z0, t);                    /* open */
  cx zt = cmul(zl, t);
  cx num = {zl.re + z0 * t.re, zl.im + z0 * t.im}, den = {z0 + zt.re, zt.im};
  return cmul(Z0, cdiv(num, den));
}
static int cable_s11(cf_t *g) {
  double f = cur_f;
  cx z;
  if (sim_cable <= 2) {
    cx end = sim_cable == 1 ? (cx){1e9, 0} : (cx){0, 0};
    z = line(end, 50, 8, f);
    z = line(z, 60, 0.3, f);
    z = line(z, 50, 4, f);
  } else z = line(sim_cable == 3 ? (cx){1e9, 0} : (cx){0, 0}, 75, 10, f);
  cx gm = cdiv((cx){z.re - 50, z.im}, (cx){z.re + 50, z.im});
  g->re = (float)gm.re; g->im = (float)gm.im;
  return 1;
}
/* port 1 -> port 2: the unit's own path (some loss and delay) times the device:
   sim_s21 0 = a THRU cable, 1 = a 14.2 MHz band-pass (Q 8, 1.5 dB loss), 2 = loads (leak only) */
static int sim_s21;
static cx s21_dev(double f) {
  if (sim_s21 == 0) return (cx){0.98 * cos(-2 * M_PI * f * 1e-9), 0.98 * sin(-2 * M_PI * f * 1e-9)};
  if (sim_s21 == 2) return (cx){0, 0};
  double f0 = 14.2e6, q = 8, x = q * (f / f0 - f0 / f);
  cx h = cdiv((cx){0.84, 0}, (cx){1, x});              /* one resonator */
  return cmul(h, h);
}
static int s21_true(cf_t *g, uint32_t n, int gain) {
  double f = cur_f; (void)gain;
  cx unit = {0.3 * cos(-2 * M_PI * f * 4e-9), 0.3 * sin(-2 * M_PI * f * 4e-9)};
  cx r = cmul(unit, s21_dev(f));
  r.re += 2e-5; r.im += 1e-5;                         /* a little leak inside */
  clk += n / 1500 * 2;
  g->re = (float)r.re; g->im = (float)r.im;
  return 1;
}
int rf_measure_s21_raw(cf_t *ref, cf_t *p2, uint32_t n, int gain) {
  cf_t g; rf_measure_s21(&g, n, gain);
  ref->re = 1000; ref->im = 0; p2->re = g.re * 1000; p2->im = g.im * 1000;
  return 1;
}
static int sim_temp_mv = 1400;
int rf_chip_temp_mv(void) { return sim_temp_mv; }
float rf_level_db(const cf_t *z, uint32_t n) { (void)n; return 20 * log10f(sqrtf(z->re * z->re + z->im * z->im) + 1e-9f) - 80; }
int rf_diag(uint32_t n, rf_diag_t *d) { (void)n; d->ref_pp = 1800; d->dut_pp = 90; d->if_hz = 2; clk += 1; return 1; }
static int s11_true(cf_t *g, uint32_t n) {
  if (sim_cable) { clk += n / 1500; return cable_s11(g); }
  double f0 = 7.08e6, R = 46, Q = 12;
  /* odd harmonics resonate too, like a real dipole */
  double fr = cur_f / f0, k = floor(fr / 2) * 2 + 1;   /* nearest odd multiple */
  double x = R * Q * (fr / k - k / fr) / k;
  double zr = R * (1 + 0.4 * (k - 1)), zi = x;
  double dr = zr + 50, di = zi, nr = zr - 50, ni = zi, d = dr * dr + di * di;
  g->re = (float)((nr * dr + ni * di) / d);
  g->im = (float)((ni * dr - nr * di) / d);
  clk += n / 1500;
  return 1;
}

/* ---------------- USB: stdin / stdout in --serve mode, else nothing ---------------- */
#include <unistd.h>
#include <fcntl.h>
static int serve;
void usb_init(void) {}
void usb_poll(void) { if (serve) fflush(stdout); }
bool usb_configured(void) { return true; }
int usb_read(uint8_t *b, int m) { if (!serve) return 0; int n = (int)read(0, b, (size_t)m); return n > 0 ? n : 0; }
int usb_write(const void *b, int l) { if (serve) fwrite(b, 1, (size_t)l, stdout); return 1; }
void usb_puts(const char *s) { usb_write(s, (int)strlen(s)); }

/* ---------------- script ---------------- */
static const char *outdir = ".";
static int shot_n;
static void shot(const char *name) {
  char p[256];
  snprintf(p, sizeof p, "%s/%02d_%s.ppm", outdir, ++shot_n, name);
  FILE *f = fopen(p, "wb");
  fprintf(f, "P6\n%d %d\n255\n", LCD_W, LCD_H);
  for (int y = 0; y < LCD_H; y++)
    for (int x = 0; x < LCD_W; x++) {
      uint16_t c = fb[y][x];
      uint8_t rgb[3] = {(uint8_t)((c >> 11) << 3 | (c >> 13)), (uint8_t)(((c >> 5) & 63) << 2 | ((c >> 9) & 3)), (uint8_t)((c & 31) << 3 | ((c >> 2) & 7))};
      fwrite(rgb, 1, 3, f);
    }
  fclose(f);
  printf("%s\n", p);
}
static void run_ms(uint32_t ms) { uint32_t end = clk + ms; while (clk < end) { ui_task(); clk++; } }
static void tap(int x, int y) { tx = x; ty = y; run_ms(80); tx = ty = -1; run_ms(60); }
static void hold(int x, int y, uint32_t ms) { tx = x; ty = y; run_ms(ms); }
static void release(void) { tx = ty = -1; run_ms(60); }
static void press(int k) { keys = k; run_ms(40); keys = 0; run_ms(40); }
static void side(int i) { tap(38, 150 + 88 * i); }
static void sside(int i) { tap(38, 110 + 82 * i + 38); }      /* SETUP has seven square side buttons */
static void tile(int i) { tap(188 + (i & 1) * 188, 204 + (i >> 1) * 188); }

/* like the hardware: the receiver hands out the complex conjugate (IF = LO - signal) */
int rf_measure_s11(cf_t *g, uint32_t n) { int r = s11_true(g, n); g->im = -g->im; return r; }
int rf_measure_s21(cf_t *g, uint32_t n, int gain) { int r = s21_true(g, n, gain); g->im = -g->im; return r; }
int main(int argc, char **argv) {
  if (argc > 1 && !strcmp(argv[1], "--serve")) {
    /* the USB command line on stdin/stdout, the device running: for testing the Web App */
    serve = 1;
    fcntl(0, F_SETFL, fcntl(0, F_GETFL) | O_NONBLOCK);
    memset(sim_flash, 0xFF, sizeof sim_flash);
    cfg_load();
    cfg.touch_ok = 1; cfg.touch[0] = 0; cfg.touch[1] = 60; cfg.touch[2] = 360; cfg.touch[3] = 150; cfg.touch[4] = 500;
    cfg.region = 1; strcpy(cfg.call, "OE4JHW");
    cfg_save();
    input_init(); ui_init();
    for (;;) { ui_task(); clk++; usleep(100); }
  }
  if (argc > 1) outdir = argv[1];
  memset(sim_flash, 0xFF, sizeof sim_flash);
  cfg_load();
  /* touch "calibration" that maps 1:1 */
  cfg.touch_ok = 1; cfg.touch[0] = 0; cfg.touch[1] = 60; cfg.touch[2] = 360; cfg.touch[3] = 150; cfg.touch[4] = 500;
  cfg_save();
  for (int i = 0; i < CALAGE_STARTS + 2; i++) calage_boot();   /* starts without calibration */
  input_init();
  ui_init();
  run_ms(1500); shot("splash");
  run_ms(2000); shot("region");
  tap(236, 296 + 42);                   /* REGION 1 */
  run_ms(300); shot("first_start");
  tap(236, 382);                        /* HAM CALLSIGN */
  const char *call = "OE4JHW";
  static const char keys36[] = "1234567890ABCDEFGHIJKLMNOPQRSTUVWXYZ";
  for (const char *c = call; *c; c++) { int i = (int)(strchr(keys36, *c) - keys36); tap(128 + (i % 6) * 62, 252 + (i / 6) * 54); }
  shot("setup_callsign");
  tap(375, 228 + 6 * 54 + 28);          /* SAVE -> boot preview */
  run_ms(1200); shot("splash_callsign");
  run_ms(2500); shot("calhint_starts");
  tap(282, 674);                        /* LATER */
  run_ms(300); shot("main");
  hold(188, 392, 1200); shot("hold_bar");
  hold(188, 392, 1000); release(); shot("favorite_set");
  run_ms(3000);
  tile(2); run_ms(2500); shot("ham_40m");
  tap(282, 220); run_ms(2500); shot("ham_analog");
  tap(282, 220); run_ms(2500); shot("ham_bar");
  tap(282, 220); run_ms(300);
  tap(282, 220); run_ms(2500);
  tap(404, 86); run_ms(300); shot("ham_bands");
  tap(100 + 1 * 93 + 40, 120 + 1 * 112 + 50); run_ms(2500); shot("ham_20m");
  side(2); run_ms(2500); shot("ham_30m");
  side(0);
  tile(3); run_ms(3000); shot("free_swr");
  side(2); run_ms(3000); shot("free_smith");
  side(3); run_ms(3000); shot("free_rx");
  side(0);
  tile(0); run_ms(1500); shot("single_analog");
  tap(282, 300); run_ms(1500); shot("single_bar");
  sim_beeps = 0; tap(282, 300); run_ms(3200); shot("single");
  printf("SINGLE (SWR 7.7): tone %d Hz (steady)\n", sim_last_hz);
  tap(148, 747); sim_beeps = 0; run_ms(3000); shot("single_alarm_off");
  printf("ALARM OFF: beeps %d, tone %d Hz\n", sim_beeps, sim_last_hz);
  tap(148, 747); run_ms(300);
  side(0);
  tile(1); run_ms(500); shot("multi_hint"); run_ms(5500); shot("multi");
  tap(375, 700); run_ms(4000); shot("multi_vhf");
  tap(188, 700); run_ms(500);
  tap(250, 112 + 9 * 50 + 20); run_ms(2500); shot("multi_to_ham_11m");
  side(0); run_ms(300); shot("multi_back");
  side(0);
  side(1); run_ms(200); shot("main_tools");
  tile(0); run_ms(200); shot("cal_start");
  tap(282, 630); run_ms(300); shot("cal_after_open");
  press(BTN_MID); run_ms(300); press(BTN_MID); run_ms(300);   /* short, load */
  press(BTN_MID); run_ms(300); shot("cal_saved");               /* save */
  press(BTN_MID); run_ms(300);                                  /* done -> main menu */
  sim_temp_mv -= 55;                                            /* about 13 degrees warmer */
  run_ms(100000); shot("calhint_temp");
  tap(282, 674); run_ms(300);
  side(0);
  side(1); tile(1); run_ms(200); shot("assist_intro");
  tap(282, 660); run_ms(200); shot("assist_bands");
  tap(100 + 3 * 93 + 40, 170); run_ms(150); shot("assist_measuring"); run_ms(6000); shot("assist_40m");
  tap(376, 670); run_ms(200);
  tap(100 + 2 * 93 + 40, 282); run_ms(6000); shot("assist_17m");
  tap(376, 670); run_ms(200);
  tap(100 + 1 * 93 + 40, 170); run_ms(6000); shot("assist_80m");
  side(4); run_ms(200); shot("assist_exit");
  /* cable tools */
  side(1); tile(2); run_ms(200); shot("cable_start");
  sim_cable = 1;
  tap(282, 670); run_ms(8000); shot("cable_length");
  side(2); tap(282, 670); run_ms(4000); shot("cable_loss");
  side(3); sim_cable = 3; tap(282, 670); run_ms(3000); shot("cable_z0_short_now");
  sim_cable = 4; tap(282, 670); run_ms(3000); shot("cable_z0");
  side(4); sim_cable = 1; tap(376, 670); run_ms(3000); shot("cable_fault");
  sim_cable = 0;
  side(0); run_ms(200);
  side(2); run_ms(200); shot("main_extra");
  /* S21: no THRU yet, THRU with the cable, then a band-pass filter */
  tile(0); sim_s21 = 1; run_ms(3000); shot("s21_no_thru");
  side(2); run_ms(200); shot("s21_thru_ask");
  sim_s21 = 0; tap(376, 670); run_ms(8000); shot("s21_thru_done");
  sim_s21 = 1; run_ms(4000); tap(282, 300); run_ms(300); shot("s21_filter");
  sim_s21 = 0; side(0); run_ms(200);
  /* Antenna calculator: the four antennas, then TUNE against the sim's dipole (resonant at 7.08 MHz) */
  side(2); run_ms(200); shot("main_extra_ant");
  tile(2); run_ms(200); shot("ant_dipole");
  sside(2); run_ms(200); shot("ant_invv");
  sside(3); run_ms(200); shot("ant_vertical");
  sside(4); run_ms(200); shot("ant_efhw");
  sside(1); run_ms(100);
  tap(363, 138); run_ms(200);                       /* frequency: 7.25 MHz */
  { static const int k[4] = {0, 9, 7, 4};
    for (int i = 0; i < 4; i++) tap(100 + (k[i] % 3) * 124 + 58, 200 + (k[i] / 3) * 84 + 38); }
  tap(376, 588); run_ms(200); shot("ant_dipole_725");
  tap(282, 702); run_ms(200); shot("ant_tune_ready");
  tap(282, 678); run_ms(6000); shot("ant_tune_result");
  sside(0); run_ms(200);
  tap(30, 700); run_ms(200); shot("theme_dialog");
  tap(250, 360); run_ms(200); shot("main_bw");
  tap(30, 700); tap(250, 456); run_ms(200); shot("main_wb");
  tap(30, 700); tap(250, 264); run_ms(200);
  tap(30, 40); run_ms(200); shot("rotate_dialog");
  tap(332, 565); run_ms(200); shot("main_rotated");
  /* rotated: touch is mirrored by core; tap the DISPLAY corner again (now at the bottom right of the panel) */
  tap(LCD_W - 1 - 30, LCD_H - 1 - 40); tap(LCD_W - 1 - 332, LCD_H - 1 - 565); run_ms(200);
  side(3); run_ms(200); shot("setup_call_page");
  sside(2); run_ms(200); shot("setup_iaru");
  sside(3); run_ms(200); shot("setup_screen");
  sside(4); run_ms(200); shot("setup_sound");
  sside(5); run_ms(200); shot("setup_boot");
  sside(6); run_ms(200); shot("info");
  tap(282, 692); run_ms(300); shot("info_rfcheck");
  sside(0);
  tile(0); run_ms(500); side(4); run_ms(200); shot("keypad");
  return 0;
}

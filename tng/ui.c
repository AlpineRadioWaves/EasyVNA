/*
 * EasyVNA-TNG: the LCARS screens of the NanoVNA-F V2 (480 x 800, portrait).
 * Layout taken 1:1 from the design mockup (side bar 76 px, content 100..464).
 * GPL v3 or later.
 */
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "ui.h"
#include "usb.h"

/* ------------------------------------------------------------------ colours with dimming */
static int dim;                                  /* 1 while drawing the screen behind a dialog */
static uint16_t dimmed(uint16_t c) { return dim ? gfx_blend(c, T->bg, 4) : c; }
static uint16_t A(int role) { return dimmed(T->acc[role]); }      /* accent fill */
static uint16_t TX(int role) { return dimmed(T->txt[role]); }     /* text in a role's colour */
static uint16_t BG(void) { return T->bg; }
static uint16_t ON(void) { return dimmed(T->on_acc); }            /* text on an accent */
static uint16_t LINE(void) { return dimmed(T->line); }
static uint16_t SHADE(void) { return dim ? T->bg : (T->outline ? T->bg : RGB(0x2B, 0x16, 0x00)); }

/* a C_DIM pill: filled in colour, outlined in the black/white themes */
static void pill_dim(int x, int y, int w, int h, int tl, int tr, int br, int bl) {
  if (T->outline) { gfx_rbox(x, y, w, h, tl, tr, br, bl, BG()); gfx_rframe(x, y, w, h, tl, tr, br, bl, 2, LINE()); }
  else gfx_rbox(x, y, w, h, tl, tr, br, bl, A(C_DIM));
}

/* ------------------------------------------------------------------ hit areas */
typedef struct { int16_t x, y, w, h; uint8_t id; } hit_t;
static hit_t hits[64];
static int nhits;
static void hit(int x, int y, int w, int h, int id) {
  if (nhits < (int)(sizeof hits / sizeof hits[0])) { hit_t t = {(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, (uint8_t)id}; hits[nhits++] = t; }
}
static int hit_at(int x, int y) {
  for (int i = nhits - 1; i >= 0; i--)
    if (x >= hits[i].x && x < hits[i].x + hits[i].w && y >= hits[i].y && y < hits[i].y + hits[i].h) return hits[i].id;
  return 0;
}
enum {
  H_NONE = 0, H_SIDE0 = 1, H_SIDE4 = 5, H_DISPLAY = 10, H_THEME, H_ALARM, H_ALARM_LIM, H_TILE0 = 20, H_TILE3 = 23,
  H_SKIP = 30, H_OK, H_CANCEL, H_LATER, H_HAMCALL, H_CBSKIP, H_OPT0 = 40, H_OPT1, H_OPT2, H_OPT3, H_OPT4,
  H_KEY0 = 50, /* .. 50 + 39 keyboard keys */ H_KEYEND = 95, H_TITLE = 100, H_CHART, H_SWRVAL, H_BANDS, H_ROW0 = 110, H_ROW4 = 114,
  H_TOGGLE_HAM = 120, H_TOGGLE_CB, H_SAVE, H_DEL, H_SPECIAL
};

/* ------------------------------------------------------------------ screens */
enum { S_SPLASH, S_FIRST, S_MAIN, S_SETUP, S_SINGLE, S_MULTI, S_HAM, S_FREE, S_CAL, S_THEME, S_ROTATE, S_KEYPAD, S_INFO, S_REGION, S_BANDS, S_ASSIST, S_CABLE, S_S21, S_CALHINT, S_ANT };
static int scr = S_SPLASH, scr_prev = S_MAIN;
static int main_page;                            /* 0 SWR, 1 TOOLS, 2 EXTRA */
static int setup_page = 1;                       /* 1 CALL, 2 IARU, 3 SCREEN, 4 SOUND, 5 BOOT, 6 INFO */
static bool region_asked_this_boot;
static bool need_full = true, need_data;
static uint32_t splash_t0;
static bool asked_this_boot;
static uint32_t toast_until;
static char toast_txt[40];

void ui_request_redraw(void) { need_full = true; }
static void go(int s) { if (s != scr) { scr_prev = scr; scr = s; alarm_leave(); } need_full = true; }

/* ------------------------------------------------------------------ text helpers */
static char *sc(char *d, const char *s) { while (*s) *d++ = *s++; *d = 0; return d; }
static void txt(int x, int y, const dt_font_t *f, int sp, uint16_t fg, int al, const char *s) { gfx_text(x, y, f, sp, fg, BG(), al, s); }
static void txt_on(int x, int y, const dt_font_t *f, int sp, uint16_t fg, uint16_t bg, int al, const char *s) { gfx_text(x, y, f, sp, fg, bg, al, s); }
static char *fmt_swr(char *b, float s);
/* the SWR alarm switch, bottom left above the bar (SINGLE, HAM, ASSIST) */
static int alarm_mode_of(int s) { return s == S_SINGLE ? 0 : s == S_HAM ? 1 : s == S_ASSIST ? 2 : -1; }
static void alarm_pill(void) {
  int m = alarm_mode_of(scr);
  if (m < 0) return;
  bool on = alarm_on(m);
  uint16_t bg = on ? A(C_TA) : (T->outline ? BG() : A(C_DIM));
  fill(100, 728, 100, 38, BG());
  gfx_rbox(100, 730, 96, 34, 17, 17, 17, 17, bg);
  if (!on && T->outline) gfx_rframe(100, 730, 96, 34, 17, 17, 17, 17, 2, LINE());
  txt_on(148, 738, &f_18b, 1, on ? ON() : TX(C_PE), bg, AL_CENTER, on ? "ALARM ON" : "ALARM OFF");
  hit(96, 722, 108, 48, H_ALARM);
}
static void fmt_mhz(char *b, uint32_t hz, int dec) {      /* "7.095" in MHz */
  uint32_t div = 1; for (int i = 0; i < 6 - dec; i++) div *= 10;
  uint32_t v = (hz + div / 2) / div;
  uint32_t p = 1; for (int i = 0; i < dec; i++) p *= 10;
  b = fmt_int(b, (int32_t)(v / p));
  if (dec) { *b++ = '.'; uint32_t fr = v % p; for (uint32_t q = p / 10; q; q /= 10) *b++ = (char)('0' + fr / q % 10); }
  *b = 0;
}
static void fmt_freq_auto(char *b, uint32_t hz) {          /* "14.200 MHZ", "475.0 KHZ", "1.2960 GHZ" */
  if (hz < 1000000u) { b = fmt_fix(b, (int32_t)((hz + 50) / 100), 1); sc(b, " KHZ"); }
  else if (hz < 1000000000u) { fmt_mhz(b, hz, 3); sc(b + strlen(b), " MHZ"); }
  else { b = fmt_fix(b, (int32_t)((hz + 50000) / 100000), 4); sc(b, " GHZ"); }
}

/* ------------------------------------------------------------------ the LCARS frame */
typedef struct { const char *label; uint8_t role; uint8_t dark; } side_t;
static int frame_role = C_OR;                    /* the colour of the top elbow and bar */

static int side_count = 5;                       /* 7 only in SETUP */
static void frame(const char *title, const char *sub, const side_t *side, int active, const char *footer) {
  uint16_t top = A(frame_role);
  fill(0, 0, LCD_W, LCD_H, BG());
  /* top elbow and bar */
  gfx_rbox(0, 0, 170, 104, 64, 0, 0, 0, top);
  gfx_rbox(76, 30, 94, 74, 34, 0, 0, 0, BG());
  fill(176, 0, 112, 30, top);
  gfx_rbox(446, 0, 34, 30, 0, 15, 15, 0, A(C_PE));
  txt(440, 4, &f_27, 1, TX(C_PE), AL_RIGHT, title);
  if (sub) txt(464, 44, &f_20, 1, TX(C_LA), AL_RIGHT, sub);
  /* side buttons */
  int ns = side_count, pitch = ns == 7 ? 82 : 88, sh = pitch - 6;   /* SETUP: square 76 x 76 */
  for (int i = 0; i < ns && side; i++) {
    int y = 110 + pitch * i;
    if (!side[i].label) { fill(0, y, 76, sh, A(side[i].role)); continue; }
    uint16_t bg = side[i].dark ? (T->outline ? BG() : A(C_DIM)) : A(side[i].role);
    uint16_t fg = side[i].dark ? TX(C_PE) : ON();
    fill(0, y, 76, sh, bg);
    if (side[i].dark && T->outline) gfx_rframe(0, y, 76, sh, 0, 0, 0, 0, 2, LINE());
    if (i == active) gfx_rframe(0, y, 76, sh, 0, 0, 0, 0, 3, dim ? LINE() : (T->outline ? (T->bg == RGB(0, 0, 0) ? RGB(0, 0, 0) : RGB(255, 255, 255)) : RGB(255, 255, 255)));
    if (side[i].label[0] == '<' && !side[i].label[1]) gfx_tri_left(40, y + 42, 26, 30, fg);
    else if (side[i].label[0] == '>' && !side[i].label[1]) gfx_tri_right(40, y + 42, 26, 30, fg);
    else txt_on(70, y + sh - 36, &f_23, 2, fg, bg, AL_RIGHT, side[i].label);
    hit(0, y, 76, sh, H_SIDE0 + i);
  }
  /* bottom elbow and bar */
  int ey = ns == 7 ? 110 + 7 * pitch : 550;        /* SETUP: the elbow moves down below its square buttons */
  gfx_rbox(0, ey, 170, 800 - ey, 0, 0, 0, 64, A(C_LA));
  gfx_rbox(76, ey, 94, 770 - ey, 0, 0, 0, 34, BG());
  fill(176, 770, 210, 30, A(C_LA));
  fill(392, 770, 40, 30, A(C_BL));
  gfx_rbox(438, 770, 42, 30, 0, 15, 15, 0, A(C_OR));
  if (footer) txt(464, 740, &f_20, 1, TX(C_PE), AL_RIGHT, footer);
}
/* the corner labels of the main menu and their touch areas */
static void frame_corners(void) {
  txt_on(80, 9, &f_18b, 1, ON(), A(frame_role), AL_LEFT, "DISPLAY");
  txt_on(84, 778, &f_18b, 1, ON(), A(C_LA), AL_LEFT, "THEME");
  txt_on(256, 778, &f_18b, 1, ON(), A(C_LA), AL_LEFT, TNG_VERSION_SHORT);
  hit(0, 0, 76, 104, H_DISPLAY); hit(76, 0, 94, 30, H_DISPLAY);
  hit(0, 550, 76, 250, H_THEME); hit(76, 770, 100, 30, H_THEME);
}
/* battery charge from the cell voltage: a typical Li-ion discharge curve, not a straight line */
static int bat_pct(int mv) {
  static const short v[11] = {3300, 3450, 3550, 3650, 3700, 3750, 3800, 3900, 4000, 4100, 4200};
  static const uint8_t p[11] = {0, 3, 7, 15, 25, 35, 45, 62, 78, 90, 100};
  if (mv <= v[0]) return 0;
  for (int i = 1; i < 11; i++) if (mv < v[i]) return p[i - 1] + (p[i] - p[i - 1]) * (mv - v[i - 1]) / (v[i] - v[i - 1]);
  return 100;
}
/* the footer of the main menu and SETUP: battery symbol, per cent and voltage (on USB: no per cent,
   the voltage reads high while charging) */
static void status_footer(void) {
  char b[32], *p = b;
  int mv = bat_mv(), pc = bat_pct(mv);
  bool usb = usb_configured();
  if (usb) p = sc(p, "USB " S_DOT " ");
  else { p = fmt_int(p, pc); p = sc(p, " % " S_DOT " "); }
  p = fmt_fix(p, mv / 10, 2); sc(p, " V");
  int role = usb ? C_OR : pc > 50 ? C_LA : pc > 20 ? C_TA : C_RE;
  txt(464, 740, &f_20, 1, TX(role == C_LA ? C_PE : role), AL_RIGHT, b);
  int x = 464 - gfx_text_w(&f_20, 1, b) - 58, y = 741;
  gfx_rframe(x, y, 42, 20, 3, 3, 3, 3, 2, A(C_PE));
  fill(x + 42, y + 6, 4, 8, A(C_PE));
  int w = usb ? 36 : 36 * pc / 100; if (w < 3) w = 3;
  fill(x + 3, y + 3, w, 14, A(role));
  if (usb) for (int k = 0; k < 4; k++) fill(x + 6 + k * 9, y + 3, 3, 14, BG());
}

/* ------------------------------------------------------------------ bands */
typedef struct { uint32_t lo, hi; const char *name; } band_t;
/* band edges per IARU region (the allocations shared by most countries of the region) */
static const band_t bands_r1[] = {
  {1810000, 2000000, "160 M"}, {3500000, 3800000, "80 M"}, {5351500, 5366500, "60 M"}, {7000000, 7200000, "40 M"},
  {10100000, 10150000, "30 M"}, {14000000, 14350000, "20 M"}, {18068000, 18168000, "17 M"}, {21000000, 21450000, "15 M"},
  {24890000, 24990000, "12 M"}, {28000000, 29700000, "10 M"}, {50000000, 52000000, "6 M"}, {70000000, 70500000, "4 M"},
  {144000000, 146000000, "2 M"}, {430000000, 440000000, "70 CM"}, {1240000000, 1300000000, "23 CM"}, {2300000000u, 2450000000u, "13 CM"},
};
static const band_t bands_r2[] = {
  {1800000, 2000000, "160 M"}, {3500000, 4000000, "80 M"}, {5351500, 5366500, "60 M"}, {7000000, 7300000, "40 M"},
  {10100000, 10150000, "30 M"}, {14000000, 14350000, "20 M"}, {18068000, 18168000, "17 M"}, {21000000, 21450000, "15 M"},
  {24890000, 24990000, "12 M"}, {28000000, 29700000, "10 M"}, {50000000, 54000000, "6 M"}, {144000000, 148000000, "2 M"},
  {222000000, 225000000, "1.25 M"}, {420000000, 450000000, "70 CM"}, {902000000, 928000000, "33 CM"}, {1240000000, 1300000000, "23 CM"},
  {2300000000u, 2450000000u, "13 CM"},
};
static const band_t bands_r3[] = {
  {1800000, 2000000, "160 M"}, {3500000, 3900000, "80 M"}, {5351500, 5366500, "60 M"}, {7000000, 7200000, "40 M"},
  {10100000, 10150000, "30 M"}, {14000000, 14350000, "20 M"}, {18068000, 18168000, "17 M"}, {21000000, 21450000, "15 M"},
  {24890000, 24990000, "12 M"}, {28000000, 29700000, "10 M"}, {50000000, 54000000, "6 M"}, {144000000, 148000000, "2 M"},
  {430000000, 440000000, "70 CM"}, {1240000000, 1300000000, "23 CM"}, {2300000000u, 2450000000u, "13 CM"},
};
#define NB(a) ((int)(sizeof a / sizeof a[0]))
static int nbands(void) { return cfg.region == 2 ? NB(bands_r2) : cfg.region == 3 ? NB(bands_r3) : NB(bands_r1); }
static const band_t *band(int i) {
  const band_t *t = cfg.region == 2 ? bands_r2 : cfg.region == 3 ? bands_r3 : bands_r1;
  int n = nbands();
  return &t[((i % n) + n) % n];
}
static int ham_zoom;

static const char *fav_name(char *b) {
  switch (cfg.fav) {
  case FAV_SINGLE: return "SINGLE";
  case FAV_MULTI: return "MULTI";
  case FAV_HAM: { char *p = sc(b, "HAM "); sc(p, band(cfg.fav_param)->name); return b; }
  case FAV_FREE: return "FREE";
  case FAV_CAL: return "CALIBRATE";
  case FAV_ASSIST: return "ASSISTANT";
  }
  return "MAIN MENU";
}

/* ================================================================== SPLASH */
static void seal(int cx, int cy) {
  uint16_t ring = A(C_OR), blue = A(C_LA), grid = A(C_BL);
  gfx_disc(cx, cy, 168, ring);
  gfx_disc(cx, cy, 128, BG());
  for (int t = 0; t < 4; t++) gfx_circle(cx, cy, 121 + t, blue);
  /* a Smith chart inside */
  const int R = 106;
  for (int k = 0; k < 5; k++) {
    static const float rv[5] = {0.2f, 0.5f, 1, 2, 5};
    float c = rv[k] / (1 + rv[k]), rad = 1 / (1 + rv[k]);
    gfx_circle_clip(cx + (int)(c * R), cy, (int)(rad * R), cx, cy, R, grid);
    gfx_circle_clip(cx + R, cy - (int)(R / rv[k]), (int)(R / rv[k]), cx, cy, R, grid);
    gfx_circle_clip(cx + R, cy + (int)(R / rv[k]), (int)(R / rv[k]), cx, cy, R, grid);
  }
  gfx_hline(cx - R, cy, 2 * R, grid);
  for (int t = 0; t < 3; t++) gfx_circle(cx, cy, R - 1 + t, blue);
  /* an impedance sweep curling into the match point */
  int px = 0, py = 0;
  for (int i = 0; i <= 120; i++) {
    float t = (float)i / 120 * 2 * 3.14159265f * 1.1f, rr = 0.08f + 0.42f * (float)i / 120;
    float u = rr * cosf(t - 1.2f) - 0.05f, v = rr * sinf(t - 1.2f) * 0.85f;
    int x = cx + (int)(u * R), y = cy - (int)(v * R);
    if (i) gfx_thick_line(px, py, x, y, 3, A(C_PE));
    px = x; py = y;
  }
  gfx_disc(cx + (int)((-0.05f + 0.08f * cosf(-1.2f)) * R), cy - (int)(0.08f * sinf(-1.2f) * 0.85f * R), 7, A(C_TA));
  gfx_text_arc(cx, cy, 148, 0, &f_23, 1, ON(), ring, 0, "UNITED FEDERATION OF RADIO OPERATORS");
  gfx_text_arc(cx, cy, 148, 180, &f_20, 3, ON(), ring, 1, cfg.call[0] ? cfg.call : "EASYVNA-TNG");
}
static void splash_draw(void) {
  nhits = 0;
  fill(0, 0, LCD_W, LCD_H, BG());
  gfx_rbox(0, 0, 170, 104, 64, 0, 0, 0, A(C_OR));
  gfx_rbox(76, 30, 94, 74, 34, 0, 0, 0, BG());
  fill(176, 0, 210, 30, A(C_OR));
  gfx_rbox(392, 0, 54, 30, 0, 15, 15, 0, A(C_PE));
  fill(0, 110, 76, 434, A(C_PE));
  gfx_rbox(0, 550, 170, 250, 0, 0, 0, 64, A(C_LA));
  gfx_rbox(76, 550, 94, 220, 0, 0, 0, 34, BG());
  fill(176, 770, 210, 30, A(C_LA));
  gfx_rbox(392, 770, 54, 30, 0, 15, 15, 0, A(C_OR));
  txt_on(88, 9, &f_18b, 1, ON(), A(C_OR), AL_LEFT, "BOOT");
  txt_on(281, 778, &f_18b, 2, ON(), A(C_LA), AL_CENTER, "BY OE4JHW");
  seal(282, 286);
  txt(282, 548, &f_56, 6, TX(C_OR), AL_CENTER, "EASYVNA");
  txt(282, 608, &f_20, 3, TX(C_LA), AL_CENTER, "TNG " TNG_VERSION_SHORT);
  char b[40], n[24];
  char *p = sc(b, "STARTING " S_STAR " "); sc(p, fav_name(n));
  if (!cfg.fav) sc(b, "STARTING MAIN MENU");
  txt(100, 672, &f_20, 2, TX(C_PE), AL_LEFT, "3 S");
  txt(464, 672, &f_20, 2, TX(C_PE), AL_RIGHT, b);
  gfx_rbox(100, 704, 364, 52, 0, 26, 26, 0, A(C_BL));
  txt_on(282, 720, &f_23, 3, ON(), A(C_BL), AL_CENTER, "TAP TO SKIP");
  hit(0, 0, LCD_W, LCD_H, H_SKIP);
}
static void splash_progress(void) {
  uint32_t el = now_ms() - splash_t0;
  for (int k = 0; k < 3; k++) {
    int x = 100 + k * 124, w = 116;
    bool on = el >= (uint32_t)k * 1000u;
    if (T->outline) { gfx_rbox(x, 640, w, 16, 0, 0, 0, 0, on ? A(C_OR) : BG()); if (!on) gfx_rframe(x, 640, w, 16, 0, 0, 0, 0, 2, LINE()); }
    else fill(x, 640, w, 16, on ? A(C_OR) : A(C_DIM));
  }
}

/* ================================================================== screens below: forward */
static void open_fav_or_main(void);
static void start_ham(void); static void start_free(void); static void start_single(void); static void start_multi(void); static void start_cal(void);
static void start_assist(void); static void start_cable(void); static void start_s21(void); static void start_ant(void);

/* ================================================================== MAIN */
typedef struct { const char *code, *sub, *name; uint8_t role; uint8_t fav; } tile_t;
static int hold_tile = -1;
static uint32_t hold_t0;

static void tiles_for(int page, tile_t t[4]) {
  static char pts[12], thm[16], spl[8], usb[12];
  char *p = fmt_int(pts, points_list[cfg.points % 3]); sc(p, " PTS");
  sc(thm, cfg.theme == 0 ? "LCARS COLOR" : cfg.theme == 1 ? "BLACK/WHITE" : "WHITE/BLACK");
  sc(spl, cfg.splash ? "ON" : "OFF");
#ifdef DT_FV2_REVC
  sc(usb, "NOT IN REV.C TEST");
#else
  sc(usb, usb_configured() ? "CONNECTED" : "NO HOST");
#endif
  static char nb[24];
  { char *q = fmt_int(nb, nbands()); q = sc(q, " BANDS " S_DOT " R"); fmt_int(q, cfg.region ? cfg.region : 1); }
  const tile_t swr[4] = {{"01-01", "1 FREQUENCY", "SINGLE", C_OR, FAV_SINGLE}, {"01-02", "ALL BANDS", "MULTI", C_LA, FAV_MULTI},
                         {"01-03", nb, "HAM", C_TA, FAV_HAM}, {"01-04", "ANY RANGE", "FREE", C_BL, FAV_FREE}};
  if (page == 0) { memcpy(t, swr, sizeof swr); return; }
  if (page == 1) {
    tile_t a[4] = {{"02-01", "OPEN SHORT LOAD", "CALIB", C_RE, FAV_CAL}, {"02-02", "SWR MADE EASY", "ASSIST", C_TA, FAV_ASSIST},
                   {"02-03", "LENGTH " S_DOT " LOSS", "CABLE", C_LA, 0}, {"02-04", "PER SWEEP", pts, C_BL, 0}};
    memcpy(t, a, sizeof a); return;
  }
  if (page == 2) {
    tile_t a[4] = {{"04-01", "PORT 1 " S_ARROW " PORT 2", "S21", C_BL, 0}, {"04-02", usb, "USB", C_LA, 0},
                   {"04-03", "CALCULATOR", "ANTENNA", C_OR, 0}, {0, 0, 0, C_PE, 0}};
    memcpy(t, a, sizeof a); return;
  }
  memset(t, 0, sizeof(tile_t) * 4);
}
static void tile_draw(int i, const tile_t *t) {
  int x = 100 + (i & 1) * 188, y = 116 + (i >> 1) * 188;
  if (!t->name) return;                          /* an empty place */
  uint16_t c = A(t->role);
  gfx_rbox(x, y, 176, 176, 0, 34, 34, 0, c);
  txt_on(x + 12, y + 14, &f_20, 1, ON(), c, AL_LEFT, t->code);
  txt_on(x + 158, y + 111, &f_20, 1, ON(), c, AL_RIGHT, t->sub);
  txt_on(x + 158, y + 137, &f_34, 3, ON(), c, AL_RIGHT, t->name);
  if (t->fav && t->fav == cfg.fav) {
    fill(x + 138, y + 10, 24, 24, dimmed(T->on_acc));
    gfx_star(x + 150, y + 22, 9, c);
  }
  hit(x, y, 176, 176, H_TILE0 + i);
}
static void tile_hold_bar(int i, int pct) {
  int x = 100 + (i & 1) * 188, y = 116 + (i >> 1) * 188;
  int w = 152 * pct / 100;
  fill(x + 12, y + 76, w, 8, T->line);
  fill(x + 12 + w, y + 76, 152 - w, 8, T->on_acc);
}
static void main_draw(void) {
  static const side_t side[5] = {{"SWR", C_OR, 0}, {"TOOLS", C_PE, 0}, {"EXTRA", C_BL, 0}, {"SETUP", C_RE, 0}, {0, C_LA, 0}};
  static const char *const subs[3] = {"MAIN " S_DOT " 01-4471", "TOOLS " S_DOT " 02-0815", "EXTRA " S_DOT " 04-1966"};
  frame_role = C_OR;
  frame("EASYVNA", subs[main_page], side, main_page, 0);
  status_footer();
  frame_corners();
  txt(100, 80, &f_27, 3, TX(C_PE), AL_LEFT, main_page == 0 ? "MODE SELECT" : main_page == 1 ? "TOOLS" : "EXTRA");
  {
    tile_t t[4]; tiles_for(main_page, t);
    for (int i = 0; i < 4; i++) tile_draw(i, &t[i]);
  }
  /* bars and info pills */
  fill(100, 506, 199, 14, A(C_OR)); fill(307, 506, 50, 14, A(C_PE));
  if (T->outline) gfx_rframe(365, 506, 99, 14, 0, 0, 0, 0, 2, LINE()); else fill(365, 506, 99, 14, A(C_DIM));
  uint16_t pb = T->outline ? BG() : A(C_DIM);
  char b[40];
  pill_dim(100, 532, 364, 44, 0, 22, 22, 0);
  txt_on(116, 544, &f_23, 3, TX(C_PE), pb, AL_LEFT, "SWEEP");
  txt_on(448, 544, &f_23, 1, TX(C_PE), pb, AL_RIGHT, "50 KHZ " S_DASH " 3 GHZ");
  pill_dim(100, 584, 364, 44, 0, 22, 22, 0);
  int ca = cal_any();
  txt_on(116, 596, &f_23, 3, TX(C_PE), pb, AL_LEFT, ca ? "CAL ON" : "NO CAL");
  char *p = b;
  p = sc(p, ca & 2 ? "HF " : ""); p = sc(p, ca & 4 ? "VHF " : ""); sc(p, ca & 1 ? "FULL" : "");
  txt_on(448, 596, &f_23, 1, TX(C_PE), pb, AL_RIGHT, ca ? b : "TOOLS " S_ARROW " CALIB");
  if (now_ms() < toast_until) {
    gfx_rbox(100, 638, 364, 82, 0, 41, 41, 0, BG());
    gfx_rframe(100, 638, 364, 82, 0, 41, 41, 0, 4, A(C_TA));
    gfx_star(140, 679, 15, A(C_TA));
    txt(172, 660, &f_27, 3, TX(C_TA), AL_LEFT, toast_txt);
  } else {
    txt(100, 648, &f_20, 1, TX(C_OR), AL_LEFT, "HOLD A TILE 2 S = " S_STAR " = START-UP");
    txt(100, 680, &f_20, 1, TX(C_LA), AL_LEFT, "KEYS " S_DOT " LEFT/RIGHT = NEXT PAGE");
  }
}
static void toast(const char *s) { sc(toast_txt, s); toast_until = now_ms() + 2500; need_full = true; }

static void main_tile(int i, bool hold) {
  if (main_page == 0) {
    static const uint8_t f[4] = {FAV_SINGLE, FAV_MULTI, FAV_HAM, FAV_FREE};
    if (hold) {
      if (cfg.fav == f[i]) { cfg.fav = FAV_NONE; toast("FAVORITE CLEARED"); }
      else { cfg.fav = f[i]; cfg.fav_param = cfg.ham_band; toast("FAVORITE SET"); }
      cfg_save(); return;
    }
    if (i == 0) start_single(); else if (i == 1) start_multi(); else if (i == 2) start_ham(); else start_free();
  } else if (main_page == 1) {
    if (hold && i <= 1) {
      uint8_t f = i == 0 ? FAV_CAL : FAV_ASSIST;
      if (cfg.fav == f) { cfg.fav = FAV_NONE; toast("FAVORITE CLEARED"); } else { cfg.fav = f; toast("FAVORITE SET"); }
      cfg_save(); return;
    }
    if (i == 0) start_cal();
    else if (i == 1) start_assist();
    else if (i == 2) start_cable();
    else { cfg.points = (uint8_t)((cfg.points + 1) % 3); cfg_save(); need_full = true; }
  } else if (main_page == 2) {
    if (i == 0) start_s21();
    else if (i == 2) start_ant();
    else need_full = true;
  }
}

/* ================================================================== dialogs over the dimmed menu */
static void dimmed_main(void) { dim = 1; main_draw(); dim = 0; nhits = 0; }
static void dialog_box(int y, int h, int role, const char *title) {
  gfx_rbox(24, y, 432, h, 40, 0, 40, 0, A(role));
  gfx_rbox(28, y + 46, 424, h - 50, 0, 0, 36, 0, BG());
  txt_on(50, y + 12, &f_23, 3, ON(), A(role), AL_LEFT, title);
}
static void big_button(int x, int y, int w, int h, int role, const char *label, int id) {
  gfx_rbox(x, y, w, h, h / 2, h / 2, h / 2, h / 2, A(role));
  txt_on(x + w / 2, y + (h - f_23.height) / 2, &f_23, 3, ON(), A(role), AL_CENTER, label);
  hit(x, y, w, h, id);
}
static void option_row(int x, int y, int w, int h, int role, const char *label, const char *sub, int id) {
  gfx_rbox(x, y, w, h, 0, h / 2, h / 2, 0, A(role));
  txt_on(x + 24, y + 12, &f_27, 3, ON(), A(role), AL_LEFT, label);
  if (sub) txt_on(x + 24, y + 46, &f_14, 1, ON(), A(role), AL_LEFT, sub);
  hit(x, y, w, h, id);
}
static void rotate_draw(void) {
  dimmed_main();
  dialog_box(160, 480, C_OR, "DISPLAY");
  /* a turning arrow */
  int cx = 240, cy = 290;
  for (int a = 40; a <= 320; a += 2) {
    float t = (float)a * 3.14159265f / 180;
    fill(cx + (int)(36 * sinf(t)) - 4, cy - (int)(36 * cosf(t)) - 4, 9, 9, A(C_OR));
  }
  gfx_tri_right(cx + 14, cy - 54, 22, 28, A(C_OR));
  txt(240, 360, &f_44, 2, TX(C_OR), AL_CENTER, "ROTATE 180" S_DEG "?");
  txt(240, 420, &f_20, 1, TX(C_LA), AL_CENTER, "SCREEN + TOUCH UPSIDE DOWN.");
  txt(240, 448, &f_20, 1, TX(C_LA), AL_CENTER, "TAP THE CORNER AGAIN TO UNDO.");
  big_button(54, 530, 172, 70, C_RE, "CANCEL", H_CANCEL);
  big_button(246, 530, 172, 70, C_OR, "ROTATE", H_OK);
}
static void theme_draw(void) {
  dimmed_main();
  dialog_box(150, 500, C_BL, "THEME");
  static const char *const name[3] = {"LCARS COLOR", "BLACK / WHITE", "WHITE / BLACK"};
  static const char *const sub[3] = {"", "WHITE ON BLACK", "BLACK ON WHITE"};
  for (int i = 0; i < 3; i++) {
    int y = 222 + i * 96;
    gfx_rbox(64, y, 380, 84, 0, 42, 42, 0, RGB(0x16, 0x16, 0x16));
    if (i == cfg.theme) gfx_rframe(64, y, 380, 84, 0, 42, 42, 0, 4, LINE());
    /* swatch */
    fill(80, y + 16, 92, 52, i == 2 ? RGB(255, 255, 255) : RGB(0, 0, 0));
    gfx_rframe(80, y + 16, 92, 52, 0, 0, 0, 0, 2, RGB(255, 255, 255));
    static const uint32_t sw[4] = {0xFF8A00, 0x4D8BFF, 0xFFC414, 0xF2382F};
    for (int k = 0; k < 4; k++) {
      uint16_t c = i == 0 ? RGB(sw[k] >> 16, (sw[k] >> 8) & 255, sw[k] & 255) : i == 1 ? RGB(255, 255, 255) : RGB(0, 0, 0);
      fill(88 + k * 20, y + 24, 14, 36, c);
    }
    gfx_text(190, y + 18, &f_27, 3, T->txt[C_OR], RGB(0x16, 0x16, 0x16), AL_LEFT, name[i]);
    gfx_text(190, y + 54, &f_14, 1, T->txt[C_LA], RGB(0x16, 0x16, 0x16), AL_LEFT, i == cfg.theme ? "ACTIVE" : sub[i]);
    hit(64, y, 380, 84, H_OPT0 + i);
  }
  big_button(64, 530, 380, 64, C_RE, "CLOSE", H_CANCEL);
}
static void first_draw(void) {
  dimmed_main();
  dialog_box(130, 540, C_TA, "FIRST START");
  txt(54, 206, &f_44, 2, TX(C_TA), AL_LEFT, "WHO ARE YOU?");
  txt(54, 262, &f_20, 1, TX(C_LA), AL_LEFT, "ENTER CALLSIGN OR CB SKIP.");
  txt(54, 290, &f_20, 1, TX(C_LA), AL_LEFT, "SHOWN ON THE BOOT SCREEN.");
  option_row(54, 344, 364, 76, C_OR, "HAM CALLSIGN", "E.G. OE4JHW", H_HAMCALL);
  option_row(54, 436, 364, 76, C_LA, "CB SKIP", "NAME FOR CB RADIO", H_CBSKIP);
  big_button(54, 546, 172, 60, C_RE, "LATER", H_LATER);
  txt(240, 556, &f_14, 1, TX(C_PE), AL_LEFT, "ASKED AGAIN AT");
  txt(240, 576, &f_14, 1, TX(C_PE), AL_LEFT, "NEXT POWER-ON");
}

static void region_draw(void) {
  dimmed_main();
  dialog_box(110, 600, C_TA, "FIRST START");
  txt(54, 186, &f_44, 2, TX(C_TA), AL_LEFT, "IARU REGION?");
  txt(54, 242, &f_20, 1, TX(C_LA), AL_LEFT, "SETS THE BAND EDGES IN HAM.");
  static const char *const sub[3] = {"EUROPE " S_DOT " AFRICA " S_DOT " MIDDLE EAST " S_DOT " N ASIA", "NORTH AND SOUTH AMERICA", "ASIA " S_DOT " PACIFIC " S_DOT " AUSTRALIA"};
  static const uint8_t roles[3] = {C_OR, C_LA, C_BL};
  for (int i = 0; i < 3; i++) {
    char b[12]; char *p = sc(b, "REGION "); fmt_int(p, i + 1);
    option_row(54, 296 + i * 96, 364, 84, roles[i], b, sub[i], H_OPT0 + i);
    if (cfg.region == i + 1) gfx_rframe(54, 296 + i * 96, 364, 84, 0, 42, 42, 0, 4, LINE());
  }
  big_button(54, 590, 172, 60, C_RE, "LATER", H_LATER);
  txt(240, 600, &f_14, 1, TX(C_PE), AL_LEFT, "ASKED AGAIN AT");
  txt(240, 620, &f_14, 1, TX(C_PE), AL_LEFT, "NEXT POWER-ON");
  txt(54, 668, &f_14, 1, TX(C_PE), AL_LEFT, "CHANGE ANY TIME: SETUP " S_ARROW " IARU");
}

/* ================================================================== keyboards */
/* callsign / skip: 36 keys in 6 columns, then SPECIAL, DEL, SAVE */
static char kb_buf[CALL_MAX + 2];
static int kb_mode;                               /* 0 ham, 1 CB */
static const char kb_keys[] = "1234567890ABCDEFGHIJKLMNOPQRSTUVWXYZ";
static void kb_field(void) {
  uint16_t c = A(kb_mode ? C_LA : C_OR);
  gfx_rbox(100, 116, 364, 70, 0, 35, 35, 0, BG());
  gfx_rframe(100, 116, 364, 70, 0, 35, 35, 0, 4, c);
  int w = gfx_text_w(&f_44, 6, kb_buf);
  txt(124, 132, &f_44, 6, TX(kb_mode ? C_LA : C_OR), AL_LEFT, kb_buf);
  if ((int)strlen(kb_buf) < CALL_MAX) fill(124 + w + (kb_buf[0] ? 8 : 0), 132, 20, 38, A(C_TA));
}
static void setup_kb_draw(void) {
  txt(100, 80, &f_27, 3, TX(C_PE), AL_LEFT, kb_mode ? "CB SKIP" : "CALLSIGN");
  kb_field();
  /* HAM / CB toggle */
  for (int m = 0; m < 2; m++) {
    int x = m ? 286 : 100, on = m == kb_mode;
    uint16_t bg = on ? A(m ? C_LA : C_OR) : (T->outline ? BG() : A(C_DIM));
    gfx_rbox(x, 194, 178, 28, 0, m ? 14 : 0, m ? 14 : 0, 0, bg);
    if (!on && T->outline) gfx_rframe(x, 194, 178, 28, 0, m ? 14 : 0, m ? 14 : 0, 0, 2, LINE());
    txt_on(x + 89, 200, &f_18b, 2, on ? ON() : TX(C_PE), bg, AL_CENTER, m ? "CB SKIP" : "HAM CALLSIGN");
    hit(x, 194, 178, 28, m ? H_TOGGLE_CB : H_TOGGLE_HAM);
  }
  for (int i = 0; i < 36; i++) {
    int col = i % 6, row = i / 6, x = 100 + col * 62, y = 228 + row * 54;
    bool dig = i < 10;
    uint16_t bg = dig ? (T->outline ? BG() : A(C_DIM)) : A(C_BL);
    fill(x, y, 56, 48, bg);
    if (dig && T->outline) gfx_rframe(x, y, 56, 48, 0, 0, 0, 0, 2, LINE());
    char k[2] = {kb_keys[i], 0};
    txt_on(x + 28, y + 14, &f_23, 0, dig ? TX(C_PE) : ON(), bg, AL_CENTER, k);
    hit(x, y, 56, 48, H_KEY0 + i);
  }
  int yb = 228 + 6 * 54;
  uint16_t db = T->outline ? BG() : A(C_DIM);
  fill(100, yb, 56, 56, db);
  if (T->outline) gfx_rframe(100, yb, 56, 56, 0, 0, 0, 0, 2, LINE());
  txt_on(128, yb + 18, &f_20, 0, TX(C_PE), db, AL_CENTER, kb_mode ? "SPC" : "/");
  hit(100, yb, 56, 56, H_SPECIAL);
  fill(162, yb, 118, 56, A(C_RE));
  txt_on(221, yb + 17, &f_23, 3, ON(), A(C_RE), AL_CENTER, "DEL");
  hit(162, yb, 118, 56, H_DEL);
  gfx_rbox(286, yb, 178, 56, 0, 28, 28, 0, A(C_OR));
  txt_on(375, yb + 17, &f_23, 3, ON(), A(C_OR), AL_CENTER, "SAVE");
  hit(286, yb, 178, 56, H_SAVE);
  txt(100, yb + 72, &f_20, 1, TX(C_OR), AL_LEFT, "SAVE " S_ARROW " BOOT SCREEN PREVIEW");
}
static void kb_key(int id) {
  int n = (int)strlen(kb_buf);
  if (id == H_DEL) { if (n) kb_buf[n - 1] = 0; }
  else if (id == H_SPECIAL) { if (n < CALL_MAX && n) { kb_buf[n] = kb_mode ? ' ' : '/'; kb_buf[n + 1] = 0; } }
  else if (id >= H_KEY0 && id < H_KEY0 + 36 && n < CALL_MAX) { kb_buf[n] = kb_keys[id - H_KEY0]; kb_buf[n + 1] = 0; }
  kb_field();
}

/* frequency keypad: returns into *kp_target */
static char kp_buf[12];
static uint32_t *kp_target;
static int kp_back, kp_step;                      /* FREE: 0 start, 1 stop */
static const char *kp_title;
static const char kp_keys[] = "789456123.0";
static void kp_field(void) {
  gfx_rbox(100, 116, 364, 70, 0, 35, 35, 0, BG());
  gfx_rframe(100, 116, 364, 70, 0, 35, 35, 0, 4, A(C_OR));
  int w = gfx_text_w(&f_44, 4, kp_buf);
  txt(124, 132, &f_44, 4, TX(C_OR), AL_LEFT, kp_buf);
  fill(124 + w + (kp_buf[0] ? 8 : 0), 132, 20, 38, A(C_TA));
}
static void keypad_draw(void) {
  static const side_t side[5] = {{"BACK", C_RE, 0}, {0, C_PE, 0}, {0, C_PE, 0}, {0, C_PE, 0}, {0, C_PE, 0}};
  frame_role = C_OR;
  frame("ENTRY", "FREQUENCY " S_DOT " 05-0100", side, -1, "50 KHZ " S_DASH " 3000 MHZ");
  txt(100, 80, &f_27, 3, TX(C_PE), AL_LEFT, kp_title);
  kp_field();
  for (int i = 0; i < 11; i++) {
    int col = i % 3, row = i / 3, x = 100 + col * 124, y = 200 + row * 84;
    if (i == 10) x = 100 + 124;
    fill(x, y, 116, 76, A(i == 9 ? C_PE : C_BL));
    char k[2] = {kp_keys[i], 0};
    txt_on(x + 58, y + 22, &f_34, 0, ON(), A(i == 9 ? C_PE : C_BL), AL_CENTER, k);
    hit(x, y, 116, 76, H_KEY0 + i);
  }
  fill(348, 452, 116, 76, A(C_RE));
  txt_on(406, 476, &f_27, 3, ON(), A(C_RE), AL_CENTER, "DEL");
  hit(348, 452, 116, 76, H_DEL);
  big_button(100, 552, 176, 72, C_LA, "KHZ", H_OPT0);
  big_button(288, 552, 176, 72, C_OR, "MHZ", H_OPT1);
  txt(100, 648, &f_20, 1, TX(C_LA), AL_LEFT, "TYPE THE NUMBER, THEN THE UNIT");
}
static void keypad_open(uint32_t *target, const char *title, int back) {
  kp_target = target; kp_title = title; kp_back = back; kp_buf[0] = 0;
  scr_prev = back; scr = S_KEYPAD; need_full = true;
}
static uint32_t kp_value(int unit_mhz) {
  double v = 0, div = 1; int dot = 0;
  for (const char *p = kp_buf; *p; p++) {
    if (*p == '.') { dot = 1; continue; }
    v = v * 10 + (*p - '0');
    if (dot) div *= 10;
  }
  v /= div;
  v *= unit_mhz ? 1e6 : 1e3;
  if (v < FREQ_MIN) v = FREQ_MIN;
  if (v > FREQ_MAX) v = FREQ_MAX;
  return (uint32_t)(v + 0.5);
}

static bool info_rf;                         /* SETUP -> INFO: receiver check done */
static rf_check_t info_rc[4];
static void info_rf_check(void) {
  static const uint32_t f[4] = {3600000, 14200000, 50000000, 145000000};
  bool p = sweep_paused(); sweep_pause(true);
  for (int i = 0; i < 4; i++) rf_check(f[i], &info_rc[i]);
  sweep_pause(p);
  info_rf = true; need_full = true;
}
/* ================================================================== SETUP */
static void setup_draw(void) {
  static const side_t side[7] = {{"BACK", C_RE, 0}, {"CALL", C_OR, 0}, {"IARU", C_PE, 0}, {"SCREEN", C_LA, 0}, {"SOUND", C_OR, 0}, {"BOOT", C_BL, 0}, {"INFO", C_TA, 0}};
  frame_role = C_OR;
  side_count = 7;
  frame("SETUP", "SETUP " S_DOT " 05-0001", side, setup_page, 0);
  status_footer();
  side_count = 5;
  char b[48];
  if (setup_page == 1) setup_kb_draw();
  else if (setup_page == 2) {
    txt(100, 80, &f_27, 3, TX(C_PE), AL_LEFT, "IARU REGION");
    static const char *const sub[3] = {"EUROPE " S_DOT " AFRICA " S_DOT " MIDDLE EAST " S_DOT " N ASIA", "NORTH AND SOUTH AMERICA", "ASIA " S_DOT " PACIFIC " S_DOT " AUSTRALIA"};
    static const uint8_t roles[3] = {C_OR, C_LA, C_BL};
    for (int i = 0; i < 3; i++) {
      char r[12]; char *q = sc(r, "REGION "); fmt_int(q, i + 1);
      option_row(100, 124 + i * 96, 364, 84, roles[i], r, sub[i], H_OPT0 + i);
      if (cfg.region == i + 1) gfx_rframe(100, 124 + i * 96, 364, 84, 0, 42, 42, 0, 4, LINE());
    }
    txt(100, 430, &f_20, 1, TX(C_LA), AL_LEFT, cfg.region ? "SETS THE BAND EDGES IN HAM." : "NOT CHOSEN YET " S_DASH " HAM USES REGION 1.");
  } else if (setup_page == 3) {
    txt(100, 80, &f_27, 3, TX(C_PE), AL_LEFT, "SCREEN");
    static const char *const name[3] = {"LCARS COLOR", "BLACK / WHITE", "WHITE / BLACK"};
    for (int i = 0; i < 3; i++) {
      option_row(100, 120 + i * 80, 364, 70, i == 0 ? C_OR : i == 1 ? C_PE : C_LA, name[i], i == cfg.theme ? "THEME " S_DOT " ACTIVE" : "THEME", H_OPT0 + i);
      if (i == cfg.theme) gfx_rframe(100, 120 + i * 80, 364, 70, 0, 35, 35, 0, 4, LINE());
    }
    option_row(100, 368, 364, 70, C_BL, "ROTATE 180" S_DEG, cfg.flip ? "TURNED " S_DOT " TAP TO TURN BACK" : "NORMAL " S_DOT " TAP TO TURN", H_OPT3);
    option_row(100, 448, 364, 70, C_TA, "TOUCH", "CALIBRATE THE TOUCH PANEL (3 TARGETS)", H_OPT4);
  } else if (setup_page == 4) {
    txt(100, 80, &f_27, 3, TX(C_PE), AL_LEFT, "SOUND");
    option_row(100, 124, 364, 84, C_OR, start_sound_on() ? "START SOUND ON" : "START SOUND OFF", "THE FANFARE AT SWITCH-ON " S_DOT " TAP TO CHANGE", H_OPT0);
    {
      char al[32], *q = sc(al, "SWR ALARM ABOVE "); fmt_float(q, alarm_limit(), 1);
      option_row(100, 220, 364, 84, C_RE, al, "TAP TO CHANGE " S_DOT " 1.5 / 2.0 / 2.5 / 3.0 / 4.0", H_ALARM_LIM);
    }
    static const char *const mname[3] = {"SINGLE", "HAM", "ASSIST"};
    for (int m = 0; m < 3; m++) {
      char *q = sc(b, "ALARM IN "); q = sc(q, mname[m]); sc(q, alarm_on(m) ? " ON" : " OFF");
      option_row(100, 316 + m * 80, 364, 70, alarm_on(m) ? C_TA : C_PE, b, "TAP TO CHANGE " S_DOT " ALSO WITH THE ALARM BUTTON", H_OPT1 + m);
    }
  } else if (setup_page == 5) {
    txt(100, 80, &f_27, 3, TX(C_PE), AL_LEFT, "BOOT");
    option_row(100, 124, 364, 84, C_OR, cfg.splash ? "SPLASH ON" : "SPLASH OFF", "TAP TO CHANGE", H_OPT0);
    char n[24]; char *p = sc(b, S_STAR " "); sc(p, cfg.fav ? fav_name(n) : "NONE");
    option_row(100, 220, 364, 84, C_TA, b, cfg.fav ? "TAP TO CLEAR" : "HOLD A TILE 2 S TO SET", H_OPT1);
    option_row(100, 316, 364, 84, C_LA, "ASK AT START", "FORGET CALLSIGN / SKIP", H_OPT2);
  } else {
    txt(100, 80, &f_27, 3, TX(C_PE), AL_LEFT, "INFO");
    int y = 124;
    txt(100, y, &f_34, 3, TX(C_OR), AL_LEFT, "EASYVNA-TNG " TNG_VERSION); y += 50;
    txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, "FIRMWARE BY OE4JHW"); y += 30;
#ifdef DT_FV2_REVC
    txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, "NANOVNA-F V2 REV.C " S_DOT " GD32F103 " S_DOT " TEST BUILD"); y += 30;
#else
    txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, "NANOVNA-F V2 " S_DOT " AT32F403A " S_DOT " 480 X 800"); y += 30;
#endif
    char *p = sc(b, "SCREEN ID ");
    p = fmt_hex(p, lcd_id[0], 2); *p++ = ' '; p = fmt_hex(p, lcd_id[1], 2); *p++ = ' '; fmt_hex(p, lcd_id[2], 2);
    txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, b); y += 30;
    p = sc(b, "BATTERY "); p = fmt_fix(p, bat_mv() / 10, 2); sc(p, " V");
    txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, b); y += 30;
    int ca = cal_any();
    p = sc(b, "CAL  FULL "); p = sc(p, ca & 1 ? "OK" : "--"); p = sc(p, "  HF "); p = sc(p, ca & 2 ? "OK" : "--");
    p = sc(p, "  VHF/UHF "); sc(p, ca & 4 ? "OK" : "--");
    txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, b); y += 30;
    if (ca) {
      int d = calage_temp_delta();
      p = sc(b, "CAL AGE "); p = fmt_int(p, calage_starts()); p = sc(p, " STARTS " S_DOT " TEMP ");
      if (d > 0) *p++ = '+';
      p = fmt_int(p, d); sc(p, " " S_DEG "C");
      txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, b); y += 30;
    }
#ifdef DT_FV2_REVC
    txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, "USB " S_DASH " NOT IN THE REV.C TEST BUILD"); y += 44;
#else
    txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, usb_configured() ? "USB CONNECTED" : "USB " S_DASH " NO HOST"); y += 44;
#endif
    if (!info_rf) {
      txt(100, y, &f_20, 1, TX(C_PE), AL_LEFT, "CAL MATHS: NANOVNA-D BY DISLORD, EDY555"); y += 28;
      txt(100, y, &f_20, 1, TX(C_PE), AL_LEFT, "FONT: ANTONIO (SIL OFL 1.1)"); y += 28;
      txt(100, y, &f_20, 1, TX(C_PE), AL_LEFT, "LICENSE: GPL V3 OR LATER");
    } else {
      static const short cx[5] = {100, 240, 310, 390, 464};
      static const char *const hd[5] = {"MHZ", "REF", "PORT", "NOISE", "IF HZ"};
      for (int c = 0; c < 5; c++) txt(cx[c], y, &f_20, 1, TX(C_OR), c ? AL_RIGHT : AL_LEFT, hd[c]);
      y += 28;
      static const char *const fn[4] = {"3.6", "14.2", "50", "145"};
      for (int i = 0; i < 4; i++) {
        txt(cx[0], y, &f_20, 1, TX(C_LA), AL_LEFT, fn[i]);
        fmt_int(b, info_rc[i].ref_pp); txt(cx[1], y, &f_20, 1, TX(C_LA), AL_RIGHT, b);
        fmt_int(b, info_rc[i].dut_pp); txt(cx[2], y, &f_20, 1, TX(C_LA), AL_RIGHT, b);
        fmt_float(b, info_rc[i].noise, 3); txt(cx[3], y, &f_20, 1, TX(C_LA), AL_RIGHT, b);
        p = b; if (info_rc[i].if_hz >= 0) *p++ = '+';
        fmt_float(p, info_rc[i].if_hz, 0); txt(cx[4], y, &f_20, 1, TX(C_LA), AL_RIGHT, b);
        y += 28;
      }
    }
    big_button(100, 668, 364, 48, C_TA, info_rf ? "RF CHECK AGAIN" : "RF CHECK " S_DOT " LOAD ON PORT 1", H_OPT0);
  }
}
static void setup_open(int page) {
  setup_page = page;
  if (page == 1) { strcpy(kb_buf, cfg.call); kb_mode = cfg.call_mode; }
  go(S_SETUP);
}

/* ================================================================== measuring screens: shared parts */
static float sw_swr(int i) { return g_swr(sw_g[i]); }
static int sweep_min(void) { int m = 0; for (int i = 1; i < sw_n; i++) if (sw_swr(i) < sw_swr(m)) m = i; return m; }
/* the largest font up to *max* whose caps fit in h and whose text fits in w */
static const dt_font_t *fit_font(const char *s, int w, int h, const dt_font_t *max) {
  static const dt_font_t *const fs[4] = {&f_44, &f_34, &f_27, &f_23};
  int k = 0;
  while (k < 3 && fs[k] != max) k++;
  for (; k < 3; k++) if (fs[k]->height + 10 <= h && gfx_text_w(fs[k], 1, s) <= w) break;
  return fs[k];
}
static void value_line(int y, int role, const char *label, const char *val) {
  fill(100, y, 364, 36, BG());
  txt(100, y + 10, &f_23, 1, TX(role), AL_LEFT, label);
  const dt_font_t *f = fit_font(val, 280, 40, &f_34);
  txt(464, y + 32 - f->height, f, 1, TX(role), AL_RIGHT, val);
}
static void readout_pill_h(int y, int h, int role, const char *label, const char *val) {
  gfx_rbox(100, y, 96, h, h / 2, 0, 0, h / 2, A(role));
  txt_on(114, y + (h - 17) / 2, &f_23, 1, ON(), A(role), AL_LEFT, label);
  fill(196, y, 268, h, BG());
  const dt_font_t *f = fit_font(val, 256, h, &f_44);
  txt(464, y + (h - f->height) / 2, f, 1, TX(role), AL_RIGHT, val);
}
static void readout_pill(int y, int role, const char *label, const char *val) { readout_pill_h(y, 50, role, label, val); }
static char *fmt_z(char *b, gam_t g) {
  float r, x; g_z(g, &r, &x);
  b = fmt_float(b, r, 1);
  b = sc(b, x < 0 ? " - J" : " + J");
  b = fmt_float(b, fabsf(x), 1);
  return sc(b, " " S_OHM);
}
static char *fmt_lc(char *b, gam_t g, uint32_t f) {
  float r, x; g_z(g, &r, &x);
  float v = g_lc(g, f);
  if (x >= 0) {
    if (v < 1e-6f) { b = fmt_float(b, v * 1e9f, 1); return sc(b, " NH"); }
    b = fmt_float(b, v * 1e6f, 2); return sc(b, " " "UH");
  }
  if (v < 1e-9f) { b = fmt_float(b, v * 1e12f, 1); return sc(b, " PF"); }
  b = fmt_float(b, v * 1e9f, 2); return sc(b, " NF");
}
static char *fmt_swr(char *b, float s) {
  if (isinf(s) || s > 99.9f) return sc(b, S_INF);
  return fmt_float(b, s, s < 10 ? 2 : 1);
}
static void sweep_footer(void) {
  char b[40], *p = b;
  p = sc(p, sweep_paused() ? "HOLD" : "SWEEP ");
  if (!sweep_paused()) { p = fmt_float(p, sweep_rate(), 1); p = sc(p, " / S"); }
  p = sc(p, " " S_DOT " "); p = fmt_int(p, sw_n); p = sc(p, " PTS");
  if (!sweep_cal_applied()) sc(p, " " S_DOT " NO CAL");
  fill(206, 734, 258, 30, BG());
  txt(464, 740, &f_20, 1, TX(C_PE), AL_RIGHT, b);
}

/* a chart of one or two curves against frequency */
typedef struct { int x, y, w, h; float lo, hi; } plot_t;
static int plot_x(const plot_t *pl, int i) { return pl->x + 30 + (sw_n > 1 ? i * (pl->w - 38) / (sw_n - 1) : 0); }
static int plot_y(const plot_t *pl, float v) {
  if (isnan(v) || isinf(v)) v = pl->hi;
  if (v > pl->hi) v = pl->hi;
  if (v < pl->lo) v = pl->lo;
  return pl->y + 14 + (int)((pl->hi - v) * (float)(pl->h - 44) / (pl->hi - pl->lo));
}
static void plot_frame(const plot_t *pl, const float *ticks, int nt, uint32_t band_lo, uint32_t band_hi) {
  fill(pl->x, pl->y, pl->w, pl->h, BG());
  int y0 = pl->y + 14, y1 = pl->y + pl->h - 30;
  if (band_hi > band_lo && band_hi > sw_f0 && band_lo < sw_f1) {
    uint32_t a = band_lo < sw_f0 ? sw_f0 : band_lo, b = band_hi > sw_f1 ? sw_f1 : band_hi;
    int xa = pl->x + 30 + (int)((uint64_t)(a - sw_f0) * (uint32_t)(pl->w - 38) / (sw_f1 - sw_f0 ? sw_f1 - sw_f0 : 1));
    int xb = pl->x + 30 + (int)((uint64_t)(b - sw_f0) * (uint32_t)(pl->w - 38) / (sw_f1 - sw_f0 ? sw_f1 - sw_f0 : 1));
    fill(xa, y0, xb - xa, y1 - y0, SHADE());
  }
  for (int k = 0; k < nt; k++) {
    int y = plot_y(pl, ticks[k]);
    gfx_hline(pl->x + 30, y, pl->w - 38, A(C_DIM) == T->bg ? LINE() : (T->outline ? LINE() : A(C_DIM)));
    char b[12]; fmt_float(b, ticks[k], ticks[k] == (int)ticks[k] ? 0 : 1);
    txt(pl->x + 24, y - 7, &f_14, 0, TX(C_LA), AL_RIGHT, b);
  }
  char b[16];
  fmt_mhz(b, sw_f0, sw_f1 - sw_f0 < 2000000u ? 3 : 1);
  txt(pl->x + 30, y1 + 10, &f_14, 0, TX(C_LA), AL_LEFT, b);
  fmt_mhz(b, sw_f1, sw_f1 - sw_f0 < 2000000u ? 3 : 1);
  txt(pl->x + pl->w - 8, y1 + 10, &f_14, 0, TX(C_LA), AL_RIGHT, b);
  txt(pl->x + pl->w / 2 + 11, y1 + 10, &f_14, 0, TX(C_LA), AL_CENTER, "MHZ");
}
static void plot_curve(const plot_t *pl, float (*val)(int), uint16_t c) {
  int px = 0, py = 0;
  for (int i = 0; i < sw_n; i++) {
    int x = plot_x(pl, i), y = plot_y(pl, val(i));
    if (i) gfx_thick_line(px, py, x, y, 2, c);
    px = x; py = y;
  }
}

/* ================================================================== the analog SWR meter */
/* The needle moves linearly with the reflection |G| = (SWR - 1) / (SWR + 1), like the meter of a
   classic SWR bridge: 1 at the left end, infinity at the right, 3 a little past the middle. */
#define MET_HALF 55.0f                            /* degrees either side of upright */
static float met_angle(float s) {
  float rho = (isinf(s) || s > 1e6f) ? 1 : (s - 1) / (s + 1);
  if (rho < 0) rho = 0;
  if (rho > 1) rho = 1;
  return (-MET_HALF + 2 * MET_HALF * rho) * 3.14159265f / 180;
}
static float met_last = -9;                      /* angle of the needle on screen, -9 = none (scale needs drawing) */
static void swr_meter_scale(int cx, int cy, int r) {
  int top = cy - r - 28, left = cx - r - 34, w = 2 * r + 68;
  if (left < 100) { w -= 100 - left; left = 100; }
  if (left + w > 464) w = 464 - left;
  fill(left, top, w, cy + 18 - top, BG());
  /* coloured scale band: good up to 1.5, fair to 2, bad beyond */
  const float a15 = met_angle(1.5f), a2 = met_angle(2.0f);
  for (int y = cy - r; y <= cy; y++) {
    int run0 = -1; uint16_t runc = 0;
    for (int x = cx - r; x <= cx + r + 1; x++) {
      int dx = x - cx, dy = cy - y;
      int d2 = dx * dx + dy * dy;
      uint16_t c = 0; bool on = false;
      if (x <= cx + r && d2 <= r * r && d2 >= (r - 12) * (r - 12)) {
        float a = atan2f((float)dx, (float)dy);
        if (a >= -MET_HALF * 3.14159265f / 180 && a <= MET_HALF * 3.14159265f / 180) {
          on = true;
          c = a <= a15 ? A(C_LA) : a <= a2 ? A(C_TA) : A(C_RE);
        }
      }
      if (on && run0 >= 0 && c == runc) continue;
      if (run0 >= 0) fill(run0, y, x - run0, 1, runc);
      run0 = on ? x : -1; runc = c;
    }
  }
  /* ticks and numbers */
  static const float tick[7] = {1, 1.2f, 1.5f, 2, 3, 5, INFINITY};
  static const char *const lab[7] = {"1", "1.2", "1.5", "2", "3", "5", S_INF};
  for (int k = 0; k < 7; k++) {
    float a = met_angle(tick[k]), sn = sinf(a), cs = cosf(a);
    gfx_thick_line(cx + (int)(sn * (r - 14)), cy - (int)(cs * (r - 14)), cx + (int)(sn * (r - 28)), cy - (int)(cs * (r - 28)), 3, TX(C_PE));
    gfx_text(cx + (int)(sn * (r + 16)), cy - (int)(cs * (r + 16)) - 9, &f_20, 0, TX(C_PE), BG(), AL_CENTER, lab[k]);
  }
  met_last = -8;                                  /* scale on screen, no needle yet */
}
/* Only the needle moves: it stays inside the ticks, so wiping the old one never touches the scale. */
#define NEEDLE(r) ((r) - 34)
static void swr_meter_needle(int cx, int cy, int r, float s) {
  if (met_last <= -9) swr_meter_scale(cx, cy, r);
  float a = met_angle(s);
  if (fabsf(a - met_last) < 0.004f) return;
  if (met_last > -8) {
    float sn = sinf(met_last), cs = cosf(met_last);
    gfx_thick_line(cx, cy, cx + (int)(sn * NEEDLE(r)), cy - (int)(cs * NEEDLE(r)), 5, BG());
  }
  float sn = sinf(a), cs = cosf(a);
  gfx_thick_line(cx, cy, cx + (int)(sn * NEEDLE(r)), cy - (int)(cs * NEEDLE(r)), 5, A(C_OR));
  gfx_disc(cx, cy, 11, A(C_OR));
  met_last = a;
}

/* a number that only follows real changes, so the digits do not dance */
static float steady(float *shown, float v) {
  if (isnan(*shown) || isinf(v) != isinf(*shown) || fabsf(v - *shown) > fmaxf(0.02f, 0.012f * v)) *shown = v;
  return *shown;
}

/* ================================================================== the SWR bar */
/* 36 segments on the same scale as the needle (|G| linear); only segments that change are drawn */
#define BAR_SEG 36
static int bar_last = -9;                         /* lit segments on screen; -9 = scale not drawn */
static int bar_x, bar_y, bar_h;
static uint16_t bar_col(int i, bool on) {
  float rho = (i + 0.5f) / BAR_SEG;
  int role = rho <= 0.2f ? C_LA : rho <= 1.0f / 3 ? C_TA : C_RE;   /* SWR 1.5 and 2 */
  uint16_t c = A(role);
  return on ? c : (T->outline ? gfx_blend(T->line, T->bg, 3) : gfx_blend(c, T->bg, 3));
}
static void swr_bar_scale(int x, int y, int h) {
  bar_x = x; bar_y = y; bar_h = h;
  for (int i = 0; i < BAR_SEG; i++) fill(x + i * 10 + 2, y, 8, h, bar_col(i, false));
  static const float tick[7] = {1, 1.2f, 1.5f, 2, 3, 5, INFINITY};
  static const char *const lab[7] = {"1", "1.2", "1.5", "2", "3", "5", S_INF};
  for (int k = 0; k < 7; k++) {
    float rho = isinf(tick[k]) ? 1 : (tick[k] - 1) / (tick[k] + 1);
    int tx = x + 2 + (int)(rho * (BAR_SEG * 10 - 2));
    fill(tx - 1, y + h + 2, 3, 8, TX(C_PE));
    gfx_text(tx, y + h + 14, &f_20, 0, TX(C_PE), BG(), k == 0 ? AL_LEFT : k == 6 ? AL_RIGHT : AL_CENTER, lab[k]);
  }
  bar_last = 0;
}
static void swr_bar(float s) {
  float rho = (isinf(s) || s > 1e6f) ? 1 : (s - 1) / (s + 1);
  int n = (int)(rho * BAR_SEG + 0.5f);
  if (s > 1.005f && n < 1) n = 1;
  if (n > BAR_SEG) n = BAR_SEG;
  if (n == bar_last) return;
  int a = n < bar_last ? n : bar_last, b = n < bar_last ? bar_last : n;
  for (int i = a; i < b; i++) fill(bar_x + i * 10 + 2, bar_y, 8, bar_h, bar_col(i, i < n));
  bar_last = n;
}

/* ================================================================== HAM */
static uint32_t ham_lo, ham_hi;
static int ham_m = -1;                            /* point shown as the minimum (kept unless clearly beaten) */
static float ham_shown = NAN;
static const band_t *ham_custom;                 /* set: a band from MULTI that is not in the HAM list (11 m) */
static bool ham_from_multi;                       /* BACK returns to MULTI */
static const band_t *ham_band_now(void) { return ham_custom ? ham_custom : band(cfg.ham_band); }
static void ham_range(void) {
  const band_t *b = ham_band_now();
  uint32_t span = b->hi - b->lo, m = ham_zoom ? span : span / 8;
  ham_lo = b->lo; ham_hi = b->hi;
  uint32_t f0 = b->lo > m + FREQ_MIN ? b->lo - m : FREQ_MIN, f1 = b->hi + m;
  sweep_set(f0, f1, points_list[cfg.points % 3]);
  sweep_smooth(0.35f);
  ham_m = -1; ham_shown = NAN;
}
static void start_ham(void) { ham_custom = 0; ham_from_multi = false; ham_range(); sweep_pause(false); go(S_HAM); }
static void ham_draw_full(void) {
  static const side_t side[5] = {{"BACK", C_RE, 0}, {"<", C_PE, 0}, {">", C_PE, 0}, {"ZOOM", C_LA, 0}, {"HOLD", C_BL, 0}};
  frame_role = C_TA;
  frame("HAM", "ANALYSIS " S_DOT " 02-0740", side, sweep_paused() ? 4 : (ham_zoom ? 3 : -1), 0);
  char b[40], *p;
  p = sc(b, "BAND "); sc(p, ham_band_now()->name);
  txt(100, 78, &f_27, 3, TX(C_PE), AL_LEFT, b);
  gfx_rbox(344, 66, 120, 42, 21, 21, 21, 21, A(C_TA));
  txt_on(404, 76, &f_23, 3, ON(), A(C_TA), AL_CENTER, "BANDS");
  hit(100, 66, 364, 44, H_BANDS);
  p = b; fmt_mhz(p, ham_lo, 3); p += strlen(p); p = sc(p, " " S_DASH " "); fmt_mhz(p, ham_hi, 3); p += strlen(p); sc(p, " MHZ " S_DOT " LIVE");
  txt(100, 112, &f_20, 1, TX(C_LA), AL_LEFT, b);
  if (cfg.swr_view == 0) txt(100, 152, &f_23, 1, TX(C_TA), AL_LEFT, "SWR");
  if (cfg.swr_view == 2) { txt(100, 146, &f_23, 1, TX(C_TA), AL_LEFT, "SWR"); swr_bar_scale(100, 232, 52); }
  hit(100, 140, 364, 190, H_SWRVAL);
  alarm_pill();
  need_data = true;
}
static float swr_of(int i) { return sw_swr(i); }
static void ham_draw_data(void) {
  int m = sweep_min();
  if (ham_m >= 0 && ham_m < sw_n && sw_swr(ham_m) <= sw_swr(m) * 1.01f + 0.005f) m = ham_m;
  ham_m = m;
  float s = steady(&ham_shown, sw_swr(m));
  if (!sweep_paused()) alarm_feed(1, s);
  uint32_t fm = sweep_freq(m);
  char b[40], *p;
  if (cfg.swr_view == 2) {
    swr_bar(s);
    fill(100, 172, 230, 52, BG()); fill(300, 150, 164, 36, BG());
    fmt_swr(b, s);
    txt(100, 174, &f_44, 2, TX(C_OR), AL_LEFT, b);
    p = sc(b, "AT "); fmt_freq_auto(p, fm);
    txt(464, 156, &f_23, 1, TX(C_PE), AL_RIGHT, b);
  } else if ((cfg.swr_view == 1)) {
    swr_meter_needle(282, 314, 140, s);
    fill(100, 288, 140, 36, BG()); fill(330, 288, 134, 36, BG());
    fmt_swr(b, s);
    txt(100, 292, &f_34, 1, TX(C_OR), AL_LEFT, b);
    fmt_freq_auto(b, fm);
    txt(464, 298, &f_23, 1, TX(C_PE), AL_RIGHT, b);
  } else {
    fill(150, 152, 314, 116, BG());
    fmt_swr(b, s);
    txt(464, 160, &f_huge, 0, TX(C_OR), AL_RIGHT, b);
    fill(100, 284, 364, 40, BG());
    p = sc(b, "AT "); fmt_freq_auto(p, fm);
    txt(464, 290, &f_34, 1, TX(C_PE), AL_RIGHT, b);
  }
  /* verdict */
  const char *v; int role;
  if (s > 3) { v = "NO MATCH IN RANGE"; role = C_RE; }
  else if (fm < ham_lo) { v = "RESONANCE BELOW BAND"; role = C_TA; }
  else if (fm > ham_hi) { v = "RESONANCE ABOVE BAND"; role = C_TA; }
  else if (s <= 2) { v = "ANTENNA OK " S_DOT " IN BAND"; role = C_BL; }
  else { v = "IN BAND " S_DOT " SWR HIGH"; role = C_OR; }
  gfx_rbox(100, 340, 364, 46, 23, 23, 23, 23, A(role));
  txt_on(282, 352, &f_23, 2, ON(), A(role), AL_CENTER, v);
  static const float ticks[5] = {1, 1.5f, 2, 2.5f, 3};
  plot_t pl = {100, 400, 364, 198, 1, 3};
  plot_frame(&pl, ticks, 5, ham_lo, ham_hi);
  plot_curve(&pl, swr_of, A(C_OR));
  /* readouts */
  fmt_z(b, sw_g[m]); value_line(606, C_PE, "Z", b);
  p = fmt_float(b, g_rl(sw_g[m]), 1); sc(p, " DB"); value_line(648, C_TA, "RL", b);
  int a = m, z = m;
  while (a > 0 && sw_swr(a - 1) <= 2) a--;
  while (z < sw_n - 1 && sw_swr(z + 1) <= 2) z++;
  if (s <= 2) { p = b; fmt_mhz(p, sweep_freq(a), 3); p += strlen(p); p = sc(p, " " S_DASH " "); fmt_mhz(p, sweep_freq(z), 3); }
  else sc(b, "--");
  value_line(690, C_LA, "SWR<2", b);
  sweep_footer();
}

/* band picker: every band of the region as a tile */
static void bands_draw(void) {
  static const side_t side[5] = {{"BACK", C_RE, 0}, {0, C_PE, 0}, {0, C_PE, 0}, {0, C_PE, 0}, {0, C_PE, 0}};
  frame_role = C_TA;
  char b[32], *p;
  p = sc(b, "IARU REGION "); fmt_int(p, cfg.region ? cfg.region : 1);
  frame("HAM", "BAND SELECT " S_DOT " 02-0741", side, -1, b);
  txt(100, 78, &f_27, 3, TX(C_PE), AL_LEFT, "CHOOSE A BAND");
  static const uint8_t roles[4] = {C_OR, C_PE, C_LA, C_BL};
  for (int i = 0; i < nbands(); i++) {
    int col = i % 4, row = i / 4, x = 100 + col * 93, y = 120 + row * 112;
    const band_t *bd = band(i);
    uint16_t c = A(roles[row % 4]);
    gfx_rbox(x, y, 85, 104, 0, 0, 20, 0, c);
    if (!ham_custom && i == cfg.ham_band % nbands()) gfx_rframe(x, y, 85, 104, 0, 0, 20, 0, 4, T->outline ? LINE() : RGB(255, 255, 255));
    txt_on(x + 77, y + 50, &f_27, 1, ON(), c, AL_RIGHT, bd->name);
    fmt_mhz(b, bd->lo, bd->lo >= 1000000000u ? 0 : 3);
    txt_on(x + 8, y + 10, &f_14, 0, ON(), c, AL_LEFT, b);
    hit(x, y, 85, 104, H_KEY0 + i);
  }
}

/* ================================================================== SINGLE */
static const uint32_t steps[5] = {100, 1000, 10000, 100000, 1000000};
static gam_t single_g;
static bool single_new = true;
static float single_shown = NAN;
static void start_single(void) { sweep_pause(false); single_new = true; single_shown = NAN; go(S_SINGLE); }
static void single_draw_full(void) {
  static const side_t side[5] = {{"BACK", C_RE, 0}, {"<", C_PE, 0}, {">", C_PE, 0}, {"STEP", C_LA, 0}, {"ENTER", C_BL, 0}};
  frame_role = C_OR;
  frame("SINGLE", "MEASURE " S_DOT " 01-0001", side, -1, 0);
  txt(100, 78, &f_27, 3, TX(C_PE), AL_LEFT, "1 FREQUENCY");
  hit(100, 110, 364, 90, H_TITLE);
  hit(100, 226, 364, 172, H_SWRVAL);
  if (cfg.swr_view == 2) { txt(464, 252, &f_23, 1, TX(C_TA), AL_RIGHT, "SWR"); swr_bar_scale(100, 310, 50); }
  need_data = true;
}
static void single_draw_data(bool values) {
  char b[40], *p;
  if (!values) {
    fill(100, 112, 364, 104, BG());
    p = b; fmt_mhz(p, cfg.single_f, 6);
    txt(464, 120, &f_56, 2, TX(C_OR), AL_RIGHT, b);
    p = sc(b, "MHZ " S_DOT " STEP "); fmt_freq_auto(p, steps[cfg.step_idx % 5]);
    txt(464, 186, &f_20, 1, TX(C_LA), AL_RIGHT, b);
    txt(100, 186, &f_20, 1, TX(C_LA), AL_LEFT, "TAP TO TYPE");
    return;
  }
  gam_t g = single_g;
  float sv = steady(&single_shown, g_swr(g));
  if (!sweep_paused()) alarm_feed(0, sv);
  if (cfg.swr_view == 2) {
    swr_bar(sv);
    fill(100, 236, 250, 60, BG());
    fmt_swr(b, sv);
    txt(100, 240, &f_56, 2, TX(C_OR), AL_LEFT, b);
  } else if ((cfg.swr_view == 1)) {
    swr_meter_needle(282, 380, 140, sv);
    fill(100, 352, 140, 36, BG());
    fmt_swr(b, sv);
    txt(100, 356, &f_34, 1, TX(C_OR), AL_LEFT, b);
    txt(464, 362, &f_23, 1, TX(C_TA), AL_RIGHT, "SWR");
  } else {
    txt(100, 236, &f_23, 1, TX(C_TA), AL_LEFT, "SWR");
    fill(150, 236, 314, 116, BG());
    fmt_swr(b, sv);
    txt(464, 244, &f_huge, 0, TX(C_OR), AL_RIGHT, b);
    /* SWR bar 1..3 */
    float s = sv; if (isinf(s) || s > 3) s = 3;
    int w = (int)((s - 1) / 2 * 364);
    int role = s <= 1.5f ? C_LA : s <= 2 ? C_TA : C_RE;
    fill(100, 372, w, 14, A(role)); fill(100 + w, 372, 364 - w, 14, T->outline ? BG() : A(C_DIM));
  }
  fmt_z(b, g); readout_pill_h(410, 56, C_PE, "Z", b);
  float r, x; g_z(g, &r, &x);
  p = fmt_float(b, sqrtf(r * r + x * x), 1); sc(p, " " S_OHM); readout_pill_h(472, 56, C_OR, "|Z|", b);
  p = fmt_float(b, g_rl(g), 1); sc(p, " DB"); readout_pill_h(534, 56, C_TA, "RL", b);
  fmt_lc(b, g, cfg.single_f); readout_pill_h(596, 56, C_LA, x >= 0 ? "L" : "C", b);
  p = fmt_float(b, atan2f(g.im, g.re) * 57.29578f, 1); sc(p, S_DEG); readout_pill_h(658, 56, C_BL, "PHASE", b);
  fill(100, 734, 364, 30, BG());
  txt(464, 740, &f_20, 1, TX(C_PE), AL_RIGHT, cal_any() ? "CONTINUOUS " S_DOT " CAL ON" : "CONTINUOUS " S_DOT " NO CAL");
  alarm_pill();
}

/* ================================================================== MULTI: all bands on one screen, HF or VHF/UHF */
#define MB_MAX 12
#define MB_PTS 21
static const band_t cb11 = {26965000, 27405000, "11 M"};   /* CB, CEPT channels 1-40 */
static const band_t *mb_list[MB_MAX];
static int mb_n;
static float mb_swr[MB_MAX], mb_shown[MB_MAX];
static uint32_t mb_f[MB_MAX];
static int mb_i;
/* HF: the region's bands below 30 MHz with 11 m before 10 m; VHF/UHF: its bands from 6 m up */
static void multi_list(void) {
  mb_n = 0;
  for (int k = 0; k < nbands() && mb_n < MB_MAX; k++) {
    const band_t *b = band(k);
    bool hf = b->lo < 30000000u;
    if (hf != !cfg.multi_vhf) continue;
    if (hf && b->lo == 28000000u && mb_n < MB_MAX) mb_list[mb_n++] = &cb11;
    mb_list[mb_n++] = b;
  }
}
static void multi_reset(void) {
  multi_list();
  for (int i = 0; i < MB_MAX; i++) { mb_swr[i] = NAN; mb_f[i] = 0; }
  mb_i = 0;
}
static uint32_t multi_hint_until;              /* the "tap on a band" pop-up, shown when MULTI opens */
static void start_multi(void) { multi_reset(); sweep_pause(false); multi_hint_until = now_ms() + 2500; go(S_MULTI); }
static bool multi_hint(void) { return multi_hint_until && now_ms() < multi_hint_until; }
static void multi_measure(int i) {
  static gam_t g[MB_PTS];
  const band_t *bd = mb_list[i];
  measure_block(bd->lo, bd->hi, MB_PTS, g);
  int m = 0;
  for (int k = 1; k < MB_PTS; k++) if (g_swr(g[k]) < g_swr(g[m])) m = k;
  float s = g_swr(g[m]);
  uint32_t f = bd->lo + (uint32_t)((uint64_t)(bd->hi - bd->lo) * (uint32_t)m / (MB_PTS - 1));
  if (isnan(mb_swr[i]) || isinf(s) || isinf(mb_swr[i])) mb_swr[i] = s;
  else mb_swr[i] += (s - mb_swr[i]) * 0.4f;
  if (!mb_f[i] || s < mb_swr[i] * 0.99f || fabsf((float)f - (float)mb_f[i]) > (float)(bd->hi - bd->lo) * 0.15f) mb_f[i] = f;
}
#define MB_Y0 112
#define MB_DY 50
static void multi_row(int i, bool full) {
  static const uint8_t roles[4] = {C_OR, C_PE, C_LA, C_BL};
  int y = MB_Y0 + i * MB_DY;
  char b[24];
  if (full) {
    uint16_t c = A(mb_list[i] == &cb11 ? C_TA : roles[i % 4]);
    gfx_rbox(100, y, 96, 46, 23, 0, 0, 23, c);
    txt_on(186, y + 12, &f_23, 2, ON(), c, AL_RIGHT, mb_list[i]->name);
    hit(100, y, 364, 46, H_KEY0 + i);
    mb_shown[i] = NAN;
  }
  float s = mb_swr[i];
  if (!isnan(s)) s = steady(&mb_shown[i], s);
  fill(204, y, 260, 46, BG());
  if (isnan(s)) { txt(212, y + 12, &f_23, 1, TX(C_PE), AL_LEFT, "--"); return; }
  int role = s <= 1.5f ? C_LA : s <= 2 ? C_TA : C_RE;
  fmt_swr(b, s);
  txt(212, y + 8, &f_34, 1, TX(role), AL_LEFT, b);
  float rho = isinf(s) ? 1 : (s - 1) / (s + 1);
  int w = (int)(rho * 96);
  fill(296, y + 17, w, 12, A(role));
  fill(296 + w, y + 17, 96 - w, 12, T->outline ? gfx_blend(T->line, T->bg, 3) : gfx_blend(A(role), T->bg, 3));
  fmt_mhz(b, mb_f[i], mb_f[i] >= 100000000u ? 1 : 3);
  txt(464, y + 15, &f_20, 1, TX(C_PE), AL_RIGHT, b);
}
static void multi_draw_full(void) {
  static const side_t side[5] = {{"BACK", C_RE, 0}, {"HOLD", C_BL, 0}, {0, C_PE, 0}, {0, C_PE, 0}, {0, C_PE, 0}};
  frame_role = C_LA;
  char foot[32], *p = sc(foot, "TAP A BAND = HAM " S_DOT " R"); fmt_int(p, cfg.region ? cfg.region : 1);
  frame("MULTI", "ALL BANDS " S_DOT " 01-0011", side, sweep_paused() ? 1 : -1, foot);
  if (!mb_n) multi_list();
  p = sc(foot, mb_list[0]->name); p = sc(p, " " S_DASH " "); p = sc(p, mb_list[mb_n - 1]->name); sc(p, " " S_DOT " LOWEST SWR");
  txt(100, 78, &f_27, 3, TX(C_PE), AL_LEFT, foot);
  for (int i = 0; i < mb_n; i++) multi_row(i, true);
  if (multi_hint()) {
    gfx_rbox(100, 330, 364, 96, 48, 48, 48, 48, BG());
    gfx_rframe(100, 330, 364, 96, 48, 48, 48, 48, 4, A(C_TA));
    txt(282, 349, &f_27, 3, TX(C_TA), AL_CENTER, "TAP ON A BAND");
    txt(282, 385, &f_23, 3, TX(C_PE), AL_CENTER, "FOR DETAILS");
  }
  /* HF / VHF-UHF */
  for (int k = 0; k < 2; k++) {
    int x = k ? 286 : 100, on = k == (cfg.multi_vhf ? 1 : 0);
    uint16_t bg = on ? A(k ? C_BL : C_OR) : (T->outline ? BG() : A(C_DIM));
    gfx_rbox(x, 676, 178, 48, k ? 0 : 24, k ? 24 : 0, k ? 24 : 0, k ? 0 : 24, bg);
    if (!on && T->outline) gfx_rframe(x, 676, 178, 48, k ? 0 : 24, k ? 24 : 0, k ? 24 : 0, k ? 0 : 24, 2, LINE());
    txt_on(x + 89, 690, &f_23, 2, on ? ON() : TX(C_PE), bg, AL_CENTER, k ? "VHF / UHF" : "HF");
    hit(x, 676, 178, 48, H_OPT0 + k);
  }
}

/* ================================================================== ASSISTANT: SWR check for everyone */
/* Step 0 tells how to connect, step 1 picks the band, step 2 measures, step 3 says in plain words
   whether the antenna is fine and what to do if not. */
#define AS_WIDE 101                                /* resonance search around the band */
#define AS_BAND 51                                 /* the band itself */
static int as_step, as_pass, as_n;
static bool as_sound;                              /* play the result's sound once */
static const band_t *as_list[20], *as_b;
static gam_t as_wg[AS_WIDE], as_bg[AS_BAND], as_tmp[AS_WIDE];
static uint32_t as_w0, as_w1;
static void assist_list(void) {
  as_n = 0;
  for (int k = 0; k < nbands() && as_n < 19; k++) {
    if (band(k)->lo == 28000000u) as_list[as_n++] = &cb11;
    as_list[as_n++] = band(k);
  }
}
static void start_assist(void) { assist_list(); as_step = 0; sweep_pause(true); go(S_ASSIST); }
static void assist_begin(const band_t *b) {
  as_b = b; as_step = 2; as_pass = 0;
  uint32_t fc = b->lo / 2 + b->hi / 2, w = b->hi - b->lo;
  uint32_t d = fc / 100 * 22;                      /* +-22 % finds the resonance of a wrong length */
  if (d < w) d = w;
  as_w0 = fc > d ? fc - d : FREQ_MIN; as_w1 = fc + d;
  if (as_w0 < FREQ_MIN) as_w0 = FREQ_MIN;
  if (as_w1 > FREQ_MAX) as_w1 = FREQ_MAX;
  need_full = true;
}
static void as_add(gam_t *dst, const gam_t *src, int n, int first) {
  for (int i = 0; i < n; i++) {
    if (first) dst[i] = src[i];
    else { dst[i].re = (dst[i].re + src[i].re) / 2; dst[i].im = (dst[i].im + src[i].im) / 2; }
  }
}
/* four passes: wide, band, wide, band; the two of each are averaged */
static void assist_work(void) {
  if (as_pass & 1) { measure_block(as_b->lo, as_b->hi, AS_BAND, as_tmp); as_add(as_bg, as_tmp, AS_BAND, as_pass < 2); }
  else { measure_block(as_w0, as_w1, AS_WIDE, as_tmp); as_add(as_wg, as_tmp, AS_WIDE, as_pass < 2); }
  as_pass++;
  fill(100, 300, (364 * as_pass) / 4, 30, A(C_TA));
  if (as_pass >= 4) { as_step = 3; as_sound = true; need_full = true; }
}
static uint32_t as_wf(int i) { return as_w0 + (uint32_t)((uint64_t)(as_w1 - as_w0) * (uint32_t)i / (AS_WIDE - 1)); }
static uint32_t as_bf(int i) { return as_b->lo + (uint32_t)((uint64_t)(as_b->hi - as_b->lo) * (uint32_t)i / (AS_BAND - 1)); }
static void as_line(int *y, int role, const char *s) { txt(100, *y, &f_23, 1, TX(role), AL_LEFT, s); *y += 33; }
static int swr_role(float s) { return s <= 1.5f ? C_LA : s <= 2 ? C_TA : C_RE; }
static void assist_result(void) {
  char b[48], *p;
  /* the band */
  float bmin = 1e9f, bmax = 0; int bi = 0;
  for (int i = 0; i < AS_BAND; i++) { float s = g_swr(as_bg[i]); if (s < bmin) { bmin = s; bi = i; } if (s > bmax) bmax = s; }
  /* the best point near it */
  int wi = 0;
  for (int i = 1; i < AS_WIDE; i++) if (g_swr(as_wg[i]) < g_swr(as_wg[wi])) wi = i;
  float wmin = g_swr(as_wg[wi]);
  uint32_t fm = as_wf(wi), fc = as_b->lo / 2 + as_b->hi / 2;
  if (bmin <= wmin) fm = as_bf(bi);
  float best = bmin < wmin ? bmin : wmin;
  int role; const char *head;
  const char *l1 = 0, *l2 = 0, *l3 = 0, *l4 = 0;
  static char s1[48], s2[48], s3[48];
  bool lengthen = fm > fc;
  float pct = fabsf((float)fm - (float)fc) / (float)fc * 100;
  /* half-wave dipole: each leg about 71.3 m / f[MHz]; resonance goes with 1 / length */
  float leg = 71.3f / ((float)fm / 1e6f), dl = leg * fabsf(1 - (float)fm / (float)fc) * 100;
  if (best > 10) {
    float r, x; g_z(as_bg[AS_BAND / 2], &r, &x);
    float z = sqrtf(r * r + x * x);
    role = C_RE;
    if (z < 8) { head = "SHORT CIRCUIT?"; l1 = "CABLE OR ANTENNA LOOKS SHORTED."; l2 = "CHECK PLUGS AND THE FEED POINT."; }
    else {
      head = "NO MATCH";
      l1 = "SWR VERY HIGH EVERYWHERE.";
      l2 = "IS IT AN ANTENNA FOR THIS BAND?";
      l3 = "IF YES: CHECK CABLE, PLUGS";
      l4 = "AND THAT IT IS CONNECTED.";
    }
  } else if (bmax <= 2) {
    role = bmax <= 1.5f ? C_LA : C_BL; head = bmax <= 1.5f ? "VERY GOOD" : "GOOD";
    l1 = "SWR BELOW 2 IN THE WHOLE BAND.";
    l2 = "YOU CAN TRANSMIT ON ALL OF IT.";
    if (pct > 1.5f && wmin < bmin) l3 = lengthen ? "BEST POINT ABOVE THE BAND MIDDLE." : "BEST POINT BELOW THE BAND MIDDLE.";
  } else if (bmin <= 2) {
    role = C_TA; head = "PARTLY GOOD";
    int a = bi, z = bi;
    while (a > 0 && g_swr(as_bg[a - 1]) <= 2) a--;
    while (z < AS_BAND - 1 && g_swr(as_bg[z + 1]) <= 2) z++;
    p = sc(s1, "GOOD FROM "); fmt_mhz(p, as_bf(a), 3); p += strlen(p); p = sc(p, " TO "); fmt_mhz(p, as_bf(z), 3); p += strlen(p); sc(p, " MHZ.");
    l1 = s1;
    l2 = lengthen ? "TO COVER MORE: LENGTHEN A LITTLE." : "TO COVER MORE: SHORTEN A LITTLE.";
    if (as_bf(a) > as_b->lo && as_bf(z) < as_b->hi) l2 = "THE BAND IS WIDER THAN THE ANTENNA.";
  } else if (wmin <= 2) {
    role = C_RE; head = lengthen ? "ANTENNA TOO SHORT" : "ANTENNA TOO LONG";
    p = sc(s1, lengthen ? "LENGTHEN BY ABOUT " : "SHORTEN BY ABOUT "); p = fmt_float(p, pct, 1); sc(p, " %.");
    l1 = s1;
    p = sc(s2, "DIPOLE: ABOUT "); p = fmt_float(p, dl, dl < 10 ? 1 : 0); sc(p, " CM EACH SIDE.");
    l2 = s2;
    p = sc(s3, "BEST NOW AT "); fmt_mhz(p, fm, 3); p += strlen(p); sc(p, " MHZ.");
    l3 = s3;
    if (pct > 10) l4 = "SO FAR OFF: ANOTHER BAND'S ANTENNA?";
  } else {
    role = C_RE; head = "NOT MATCHED";
    l1 = "NO GOOD POINT NEAR THE BAND.";
    l2 = "USE A TUNER, OR CHECK CABLE,";
    l3 = "PLUGS, RADIALS OR GROUND.";
  }
  /* verdict */
  if (as_sound) {
    as_sound = false;
    if (alarm_on(2)) {
      static const uint16_t good[] = {2300, 100, 0, 60, 2900, 220};                 /* rising */
      static const uint16_t part[] = {2600, 300};                                  /* one tone */
      static const uint16_t bad[] = {2900, 200, 0, 120, 2900, 200, 0, 120, 2900, 200}; /* three */
      if (role == C_RE) alarm_play(bad, 5); else if (role == C_TA) alarm_play(part, 1); else alarm_play(good, 3);
    }
  }
  gfx_rbox(100, 112, 364, 86, 43, 43, 43, 43, A(role));
  txt_on(282, 112 + (86 - f_34.height) / 2, &f_34, 3, ON(), A(role), AL_CENTER, head);
  int y = 216;
  if (l1) as_line(&y, C_PE, l1);
  if (l2) as_line(&y, C_PE, l2);
  if (l3) as_line(&y, C_PE, l3);
  if (l4) as_line(&y, C_TA, l4);
  /* SWR at the start, the middle and the end of the band */
  y = 360;
  txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, "SWR IN THE BAND"); y += 30;
  static const char *const where[3] = {"START", "MIDDLE", "END"};
  for (int k = 0; k < 3; k++) {
    int i = k == 0 ? 0 : k == 1 ? AS_BAND / 2 : AS_BAND - 1, x = 100 + k * 124;
    float s = g_swr(as_bg[i]);
    gfx_rbox(x, y, 116, 92, 0, 20, 0, 20, A(swr_role(s)));
    txt_on(x + 12, y + 8, &f_14, 1, ON(), A(swr_role(s)), AL_LEFT, where[k]);
    fmt_swr(b, s);
    txt_on(x + 104, y + 40, &f_34, 1, ON(), A(swr_role(s)), AL_RIGHT, b);
  }
  y += 108;
  txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, "1.0 PERFECT " S_DOT " UP TO 1.5 VERY GOOD"); y += 26;
  txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, "UP TO 2 GOOD " S_DOT " ABOVE 3 DO NOT TRANSMIT");
  big_button(100, 640, 176, 60, C_OR, "AGAIN", H_OPT0);
  big_button(288, 640, 176, 60, C_PE, "OTHER BAND", H_OPT1);
  alarm_pill();
}
static void assist_draw_full(void) {
  static const side_t side[5] = {{"BACK", C_RE, 0}, {0, C_PE, 0}, {0, C_TA, 0}, {0, C_PE, 0}, {0, C_PE, 0}};
  static const side_t side_exit[5] = {{"BACK", C_RE, 0}, {0, C_PE, 0}, {0, C_TA, 0}, {0, C_PE, 0}, {"EXIT", C_OR, 0}};
  frame_role = C_TA;
  char foot[40], *p;
  p = sc(foot, cal_any() ? "CAL ON" : "NO CAL"); p = sc(p, " " S_DOT " R"); fmt_int(p, cfg.region ? cfg.region : 1);
  frame("ASSISTANT", "SWR CHECK " S_DOT " 02-0042", as_step ? side_exit : side, -1, foot);
  if (as_step == 0) {
    txt(100, 78, &f_27, 3, TX(C_PE), AL_LEFT, "SWR CHECK " S_DASH " STEP BY STEP");
    static const char *const t[] = {
      "1", "TRANSMITTER OFF!", "NEVER TRANSMIT INTO THIS DEVICE.",
      "2", "ANTENNA CABLE TO PORT 1", "THE LEFT SOCKET ON TOP.",
      "3", "HANDS OFF THE ANTENNA", "STAND BACK WHILE IT MEASURES.",
      "4", "CHOOSE THE BAND", "ONE TAP " S_DASH " THE REST IS AUTOMATIC."};
    static const uint8_t roles[4] = {C_RE, C_OR, C_LA, C_BL};
    for (int i = 0; i < 4; i++) {
      int y = 124 + i * 100;
      gfx_rbox(100, y, 64, 84, 32, 0, 0, 32, A(roles[i]));
      txt_on(132, y + 24, &f_34, 1, ON(), A(roles[i]), AL_CENTER, t[3 * i]);
      txt(180, y + 12, &f_27, 2, TX(roles[i]), AL_LEFT, t[3 * i + 1]);
      txt(180, y + 50, &f_20, 1, TX(C_PE), AL_LEFT, t[3 * i + 2]);
    }
    if (!cal_any()) txt(100, 548, &f_20, 1, TX(C_TA), AL_LEFT, "TIP: CALIBRATE FIRST (TOOLS " S_ARROW " CALIB).");
    big_button(100, 620, 364, 80, C_TA, "NEXT " S_DASH " CHOOSE BAND", H_OK);
  } else if (as_step == 1) {
    txt(100, 78, &f_27, 3, TX(C_PE), AL_LEFT, "WHICH BAND IS IT FOR?");
    static const uint8_t roles[4] = {C_OR, C_PE, C_LA, C_BL};
    for (int i = 0; i < as_n; i++) {
      int col = i % 4, row = i / 4, x = 100 + col * 93, y = 120 + row * 112;
      uint16_t c = A(as_list[i] == &cb11 ? C_TA : roles[row % 4]);
      gfx_rbox(x, y, 85, 104, 0, 0, 20, 0, c);
      txt_on(x + 77, y + 50, &f_27, 1, ON(), c, AL_RIGHT, as_list[i]->name);
      hit(x, y, 85, 104, H_KEY0 + i);
    }
  } else if (as_step == 2) {
    p = sc(foot, "MEASURING "); sc(p, as_b->name);
    txt(100, 160, &f_44, 3, TX(C_TA), AL_LEFT, foot);
    txt(100, 230, &f_23, 1, TX(C_PE), AL_LEFT, "A FEW SECONDS " S_DOT " HANDS OFF");
    fill(100, 300, 364, 30, T->outline ? BG() : A(C_DIM));
    if (T->outline) gfx_rframe(100, 300, 364, 30, 0, 0, 0, 0, 2, LINE());
  } else {
    p = sc(foot, "RESULT " S_DOT " "); sc(p, as_b->name);
    txt(100, 78, &f_27, 3, TX(C_PE), AL_LEFT, foot);
    assist_result();
  }
}

/* ================================================================== CABLE: length, loss, impedance, faults */
/* Everything from port 1 alone: the far end of the cable is left open (or shorted), so the whole
   signal comes back and its phase and level tell length and loss; open and short together give
   the impedance; a transform of a wide sweep into distance shows where reflections come from. */
static const struct { uint8_t vf; const char *name; } vfs[] = {
  {66, "RG58 " S_DOT " RG213 " S_DOT " RG174"}, {79, "H155 " S_DOT " RG8X"}, {83, "AIRCELL 7 " S_DOT " H2000"},
  {85, "LMR400 " S_DOT " AIRCOM"}, {86, "ECOFLEX 10 / 15"}, {100, "AIR " S_DOT " ELECTRICAL LENGTH"}};
#define NVF ((int)(sizeof vfs / sizeof vfs[0]))
#define CB_N POINTS_MAX
#define DTF_N 241
static int cb_mode, cb_state;                /* mode 0 length, 1 loss, 2 Z0, 3 faults */
static bool cb_busy;
static float cb_len = NAN;                   /* last measured length, m */
static gam_t cb_g[CB_N], cb_g2[CB_N];
static float cb_res[8];
static const char *cb_err;
static float dtf[DTF_N];
static uint8_t cb_range;                     /* faults: 0 = 15 m, 1 = 50 m, 2 = 150 m */
static const float dtf_max[3] = {15, 50, 150};
static float cb_v(void) { return (float)vfs[cfg.cable_vf % NVF].vf / 100.0f * 2.998e8f; }
static float g_phase(gam_t g) { return atan2f(g.im, g.re); }
static float g_mag(gam_t g) { return sqrtf(g.re * g.re + g.im * g.im); }
static void start_cable(void) { sweep_pause(true); cb_state = 0; cb_busy = false; go(S_CABLE); }

/* round-trip delay from the phase slope of a sweep: unwrap, then a straight line through it */
static float delay_of(const gam_t *g, int n, uint32_t f0, uint32_t f1, float *maxstep, float *mag) {
  double sx = 0, sy = 0, sxx = 0, sxy = 0, ph = g_phase(g[0]), m = 0;
  float worst = 0;
  for (int i = 0; i < n; i++) {
    if (i) {
      float d = g_phase(g[i]) - g_phase(g[i - 1]);
      while (d > 3.14159265f) d -= 6.2831853f;
      while (d < -3.14159265f) d += 6.2831853f;
      if (fabsf(d) > worst) worst = fabsf(d);
      ph += d;
    }
    double f = (double)f0 + (double)(f1 - f0) * i / (n - 1);
    sx += f; sy += ph; sxx += f * f; sxy += f * ph;
    m += g_mag(g[i]);
  }
  double slope = (n * sxy - sx * sy) / (n * sxx - sx * sx);   /* rad per Hz */
  if (maxstep) *maxstep = worst;
  if (mag) *mag = (float)(m / n);
  return (float)(-slope / 6.2831853);
}
static void cable_length(void) {
  float v = cb_v(), worst, mag;
  /* rough: low frequencies, small steps (no ambiguity up to about 2 km) */
  measure_block(50000, 5050000, CB_N, cb_g);
  float tau = delay_of(cb_g, CB_N, 50000, 5050000, &worst, &mag);
  if (mag < 0.25f) { cb_err = "NO ECHO: THE FAR END MUST BE OPEN OR SHORTED."; return; }
  float l = tau * v / 2;
  if (l < 0.3f) l = 0.3f;
  /* fine: a quarter turn per step, as wide as allowed */
  float df = v / (16 * l);
  float span = df * (CB_N - 1);
  if (span > 1.5e9f) span = 1.5e9f;
  if (span < 5e6f) span = 5e6f;
  uint32_t f0 = 50000, f1 = f0 + (uint32_t)span;
  measure_block(f0, f1, CB_N, cb_g);
  float tau2 = delay_of(cb_g, CB_N, f0, f1, &worst, 0);
  if (worst < 2.4f && tau2 > 0) tau = tau2;
  cb_len = tau * v / 2;
  cb_res[0] = cb_len;
  cb_res[1] = tau * 2.998e8f / 2;                    /* electrical length (VF 1) */
  cb_res[2] = v / (4 * cb_len);                      /* quarter wave */
}
static const uint32_t loss_f[8] = {1800000, 3600000, 7100000, 14200000, 28500000, 50000000, 145000000, 435000000};
static void cable_loss(void) {
  for (int i = 0; i < 8; i++) {
    gam_t g = measure_point(loss_f[i], 12);
    float m = g_mag(g);
    cb_res[i] = m > 0 ? -10 * log10f(m) : 99;          /* one way: half the return loss */
    if (cb_res[i] < 0) cb_res[i] = 0;
  }
}
static void cable_z0_range(uint32_t *f0, uint32_t *f1) {
  if (!isnan(cb_len) && cb_len < 1.5f) { *f0 = 10000000; *f1 = 1000000000; }
  else { *f0 = 1000000; *f1 = 100000000; }
}
static void cable_z0(void) {
  uint32_t f0, f1; cable_z0_range(&f0, &f1);
  measure_block(f0, f1, CB_N, cb_g2);                /* short now; cb_g holds open */
  /* Z0 = sqrt(Zopen * Zshort) at every point that is not near a resonance; the median of those */
  static float z[CB_N];
  int n = 0;
  for (int i = 0; i < CB_N; i++) {
    float ro, xo, rs, xs;
    g_z(cb_g[i], &ro, &xo); g_z(cb_g2[i], &rs, &xs);
    float ao = sqrtf(ro * ro + xo * xo), as = sqrtf(rs * rs + xs * xs);
    if (!(ao > 4 && ao < 3000 && as > 4 && as < 3000)) continue;
    float pr = ro * rs - xo * xs, pi = ro * xs + xo * rs;
    float pm = sqrtf(pr * pr + pi * pi);
    z[n++] = sqrtf(pm);                              /* |sqrt(P)| */
  }
  if (n < 5) { cb_err = "NO USABLE POINTS: OPEN AND SHORT THE FAR END."; return; }
  for (int i = 1; i < n; i++) { float t = z[i]; int k = i; while (k && z[k - 1] > t) { z[k] = z[k - 1]; k--; } z[k] = t; }
  cb_res[0] = z[n / 2];
}
static void cable_faults(void) {
  float v = cb_v(), dmax = dtf_max[cb_range % 3];
  float df = v / (2 * dmax * 1.25f);
  uint32_t f0 = (uint32_t)df, f1 = (uint32_t)(df * CB_N);
  if (f0 < FREQ_MIN) f0 = FREQ_MIN;
  if (f1 > FREQ_MAX) f1 = FREQ_MAX;
  measure_block(f0, f1, CB_N, cb_g);
  float fstep = (float)(f1 - f0) / (CB_N - 1), wsum = 0;
  for (int k = 0; k < CB_N; k++) wsum += 0.5f - 0.5f * cosf(6.2831853f * k / (CB_N - 1));
  for (int j = 0; j < DTF_N; j++) {
    float d = dmax * j / (DTF_N - 1), t = 2 * d / v;              /* round trip */
    float a0 = 6.2831853f * (float)f0 * t, da = 6.2831853f * fstep * t;
    float cr = cosf(a0), ci = sinf(a0), sr = cosf(da), si = sinf(da);
    float hr = 0, hi = 0;
    for (int k = 0; k < CB_N; k++) {
      float w = 0.5f - 0.5f * cosf(6.2831853f * k / (CB_N - 1));
      hr += w * (cb_g[k].re * cr - cb_g[k].im * ci);
      hi += w * (cb_g[k].re * ci + cb_g[k].im * cr);
      float nr = cr * sr - ci * si; ci = cr * si + ci * sr; cr = nr;
    }
    dtf[j] = sqrtf(hr * hr + hi * hi) / wsum;
  }
}
static void cable_work(void) {
  cb_err = 0;
  if (cb_mode == 0) cable_length();
  else if (cb_mode == 1) cable_loss();
  else if (cb_mode == 2) {
    uint32_t f0, f1; cable_z0_range(&f0, &f1);
    if (cb_state == 1) { measure_block(f0, f1, CB_N, cb_g); cb_busy = false; cb_state = 2; need_full = true; return; }
    cable_z0();
  } else cable_faults();
  cb_busy = false; cb_state = cb_err ? 5 : 9; need_full = true;
}
static void cable_measure(void) {
  if (cb_busy) return;
  if (cb_mode == 2) cb_state = cb_state == 2 ? 3 : 1;
  else cb_state = 1;
  cb_busy = true; need_full = true;
}
static char *fmt_m(char *b, float m) { b = fmt_float(b, m, m < 10 ? 2 : m < 100 ? 1 : 0); return sc(b, " M"); }
static void cb_text(int *y, int role, const char *s) { txt(100, *y, &f_23, 1, TX(role), AL_LEFT, s); *y += 32; }
static void cable_draw_full(void) {
  static const side_t side[5] = {{"BACK", C_RE, 0}, {"LENGTH", C_OR, 0}, {"LOSS", C_PE, 0}, {"Z0", C_LA, 0}, {"FAULT", C_BL, 0}};
  static const char *const title[4] = {"CABLE LENGTH", "CABLE LOSS", "IMPEDANCE Z0", "FAULT DISTANCE"};
  static const uint8_t role[4] = {C_OR, C_PE, C_LA, C_BL};
  frame_role = C_LA;
  char b[48], *p;
  p = sc(b, cal_any() ? "CAL ON" : "NO CAL " S_DASH " CALIBRATE FIRST");
  frame("CABLE", "CABLE TOOLS " S_DOT " 02-1701", side, cb_mode + 1, b);
  int r = role[cb_mode];
  txt(100, 78, &f_27, 3, TX(r), AL_LEFT, title[cb_mode]);
  /* velocity factor: tap to change */
  p = sc(b, "VF "); fmt_float(p, vfs[cfg.cable_vf % NVF].vf / 100.0f, 2);
  gfx_rbox(344, 116, 120, 40, 20, 20, 20, 20, A(C_TA));
  txt_on(404, 116 + (40 - f_23.height) / 2, &f_23, 2, ON(), A(C_TA), AL_CENTER, b);
  hit(330, 110, 134, 52, H_OPT4);
  txt(330, 128, &f_14, 1, TX(C_PE), AL_RIGHT, vfs[cfg.cable_vf % NVF].name);
  int y = 176;
  if (cb_busy) {
    txt(100, 300, &f_44, 3, TX(C_TA), AL_LEFT, "MEASURING");
    txt(100, 360, &f_23, 1, TX(C_PE), AL_LEFT, "A FEW SECONDS " S_DOT " HANDS OFF THE CABLE");
    return;
  }
  bool done = cb_state == 9;
  if (cb_state == 5) { cb_text(&y, C_RE, "NO RESULT:"); cb_text(&y, C_RE, cb_err); }
  if (cb_mode == 0) {
    if (!done) {
      cb_text(&y, C_PE, "1  CABLE TO PORT 1.");
      cb_text(&y, C_PE, "2  FAR END OPEN (OR SHORTED),");
      cb_text(&y, C_PE, "   NOTHING CONNECTED THERE.");
      cb_text(&y, C_PE, "3  CHOOSE THE VF OF THE CABLE.");
    } else {
      fmt_float(b, cb_res[0], cb_res[0] < 10 ? 2 : cb_res[0] < 100 ? 1 : 0);
      txt(420, 200, &f_huge, 0, TX(C_OR), AL_RIGHT, b);
      txt(464, 268, &f_44, 1, TX(C_OR), AL_RIGHT, "M");
      y = 340;
      p = sc(b, "ELECTRICAL LENGTH "); fmt_m(p, cb_res[1]); cb_text(&y, C_PE, b);
      p = sc(b, "1/4 WAVE AT "); p = fmt_float(p, cb_res[2] / 1e6f, cb_res[2] < 1e7f ? 3 : 2); sc(p, " MHZ"); cb_text(&y, C_PE, b);
      cb_text(&y, C_LA, "WRONG VF = WRONG LENGTH: CHECK THE");
      cb_text(&y, C_LA, "CABLE TYPE. TOOL USES IT FOR LOSS.");
    }
  } else if (cb_mode == 1) {
    if (!done) {
      cb_text(&y, C_PE, "1  CABLE TO PORT 1.");
      cb_text(&y, C_PE, "2  FAR END OPEN (OR SHORTED).");
      cb_text(&y, C_PE, "3  MEASURE: LOSS ONE WAY,");
      cb_text(&y, C_PE, "   AT 8 FREQUENCIES.");
      if (!isnan(cb_len)) { p = sc(b, "LENGTH "); fmt_m(p, cb_len); cb_text(&y, C_LA, b); }
    } else {
      txt(100, 172, &f_20, 1, TX(C_LA), AL_LEFT, "MHZ");
      txt(330, 172, &f_20, 1, TX(C_LA), AL_RIGHT, "LOSS DB");
      if (!isnan(cb_len) && cb_len > 0.5f) txt(464, 172, &f_20, 1, TX(C_LA), AL_RIGHT, "DB / 100 M");
      for (int i = 0; i < 8; i++) {
        int yy = 204 + i * 52;
        fill(100, yy, 364, 44, (i & 1) ? BG() : (T->outline ? BG() : A(C_DIM)));
        fmt_float(b, loss_f[i] / 1e6f, loss_f[i] < 10000000 ? 1 : 0);
        txt(112, yy + 10, &f_27, 1, TX(C_PE), AL_LEFT, b);
        fmt_float(b, cb_res[i], cb_res[i] < 10 ? 2 : 1);
        txt(330, yy + 6, &f_34, 1, TX(cb_res[i] < 1 ? C_LA : cb_res[i] < 3 ? C_TA : C_RE), AL_RIGHT, b);
        if (!isnan(cb_len) && cb_len > 0.5f) { fmt_float(b, cb_res[i] * 100 / cb_len, 1); txt(452, yy + 10, &f_27, 1, TX(C_PE), AL_RIGHT, b); }
      }
    }
  } else if (cb_mode == 2) {
    if (cb_state == 0 || cb_state == 5) {
      cb_text(&y, C_PE, "TWO MEASUREMENTS:");
      cb_text(&y, C_OR, "1  FAR END OPEN " S_DASH " MEASURE.");
      cb_text(&y, C_PE, "2  THEN FAR END SHORTED " S_DASH " MEASURE.");
    } else if (cb_state == 2) {
      cb_text(&y, C_LA, "OPEN END: DONE.");
      cb_text(&y, C_OR, "NOW SHORT THE FAR END");
      cb_text(&y, C_OR, "(INNER TO SHIELD), THEN MEASURE.");
    } else if (done) {
      fmt_float(b, cb_res[0], cb_res[0] < 100 ? 1 : 0);
      txt(420, 200, &f_huge, 0, TX(C_LA), AL_RIGHT, b);
      txt(464, 268, &f_44, 1, TX(C_LA), AL_RIGHT, S_OHM);
      static const int16_t std_z[6] = {50, 75, 93, 100, 300, 450};
      int k = 0;
      for (int i = 1; i < 6; i++) if (fabsf(cb_res[0] - std_z[i]) < fabsf(cb_res[0] - std_z[k])) k = i;
      y = 340;
      if (fabsf(cb_res[0] - std_z[k]) < std_z[k] * 0.12f) { p = sc(b, "LOOKS LIKE A "); p = fmt_int(p, std_z[k]); sc(p, " " S_OHM " CABLE."); cb_text(&y, C_PE, b); }
      else cb_text(&y, C_TA, "NOT A USUAL VALUE.");
      cb_text(&y, C_LA, "FROM OPEN AND SHORT AT MANY");
      cb_text(&y, C_LA, "FREQUENCIES (MEDIAN).");
    }
  } else {
    float dmax = dtf_max[cb_range % 3];
    if (!done) {
      cb_text(&y, C_PE, "1  CABLE TO PORT 1.");
      cb_text(&y, C_PE, "2  FAR END OPEN: SHOWS AS A BIG PEAK.");
      cb_text(&y, C_PE, "   WITH A 50 " S_OHM " LOAD ONLY FAULTS SHOW.");
      cb_text(&y, C_PE, "3  RANGE: TAP THE RANGE BUTTON.");
    } else {
      /* reflection over distance */
      int px = 130, py = 188, pw = 330, ph = 260;
      float top = 0;
      for (int j = 3; j < DTF_N; j++) if (dtf[j] > top) top = dtf[j];
      if (top < 0.05f) top = 0.05f;
      for (int t = 0; t <= 4; t++) gfx_hline(px, py + ph * t / 4, pw, T->outline ? LINE() : A(C_DIM));
      for (int t = 0; t <= 5; t++) {
        int x = px + pw * t / 5;
        gfx_vline(x, py, ph, T->outline ? LINE() : A(C_DIM));
        fmt_float(b, dmax * t / 5, 0);
        txt(x, py + ph + 8, &f_14, 1, TX(C_LA), t == 5 ? AL_RIGHT : t ? AL_CENTER : AL_LEFT, b);
      }
      txt(px + pw / 2, py + ph + 26, &f_14, 1, TX(C_LA), AL_CENTER, "METRES");
      int lx = 0, ly = 0;
      for (int j = 0; j < DTF_N; j++) {
        int x = px + pw * j / (DTF_N - 1), yv = py + ph - (int)(dtf[j] / top * ph);
        if (yv < py) yv = py;
        if (j) gfx_thick_line(lx, ly, x, yv, 2, A(C_OR));
        lx = x; ly = yv;
      }
      /* echoes: peaks above 6 % of the largest, after the connector, in order of distance */
      y = 492;
      int found = 0, big = 3;
      for (int j = 3; j < DTF_N; j++) if (dtf[j] > dtf[big]) big = j;
      for (int j = 3; j < DTF_N - 1 && found < 4; j++) {
        if (dtf[j] >= dtf[j - 1] && dtf[j] > dtf[j + 1] && dtf[j] > top * 0.06f) {
          float d = dmax * j / (DTF_N - 1);
          p = fmt_m(b, d); p = sc(p, "  "); p = fmt_int(p, (int)(dtf[j] / top * 100 + 0.5f)); p = sc(p, " %");
          if (j == big) sc(p, "  " S_DASH " STRONGEST (END?)");
          else sc(p, "  " S_DASH " JOINT / FAULT?");
          cb_text(&y, j == big ? C_OR : C_TA, b);
          found++;
        }
      }
      if (!found) cb_text(&y, C_LA, "NO CLEAR ECHO.");
    }
    p = sc(b, "RANGE "); p = fmt_int(p, (int)dmax); sc(p, " M");
    big_button(100, 640, 176, 60, C_PE, b, H_OPT3);
    big_button(288, 640, 176, 60, C_BL, "MEASURE", H_OK);
    return;
  }
  const char *lbl = cb_mode == 2 ? (cb_state == 2 ? "MEASURE SHORT" : "MEASURE OPEN") : done ? "MEASURE AGAIN" : "MEASURE";
  big_button(100, 640, 364, 60, r, lbl, H_OK);
}

/* ================================================================== ANTENNA CALCULATOR */
/* Start lengths for wire antennas from the frequency, and a tune assistant that measures where the
   antenna really is resonant and says how much to cut. The formulas give a start; height, wire and
   surroundings move the resonance, which is what TUNE is for. */
static const side_t ant_side[7] = {{"BACK", C_RE, 0}, {"DIPOLE", C_OR, 0}, {"INV-V", C_PE, 0}, {"VERT", C_LA, 0},
                                   {"EFHW", C_BL, 0}, {"TUNE", C_TA, 0}, {0, C_PE, 0}};
static const uint8_t ant_role[5] = {C_OR, C_PE, C_LA, C_BL, C_TA};
static int ant_mode, ant_last;               /* mode 0 dipole, 1 inverted V, 2 vertical, 3 EFHW, 4 tune; last: 0..3 */
static uint32_t ant_f = 7100000;
static uint8_t ant_wire = 1, ant_apex, ant_rad;   /* wire 0 bare, 1 insulated; apex 0 = 90, 1 = 120 deg; radials 0 = 45 deg, 1 = flat */
static int ant_state;                        /* tune: 0 ready, 1 measuring, 9 result */
#define ANT_N 101
static float ant_k(void) { return ant_wire ? 0.93f : 0.95f; }
static float ant_lambda(void) { return 299.79f / ((float)ant_f / 1e6f); }
/* the length the antenna is cut at: dipole and inverted V per leg, vertical radiator, EFHW wire */
static float ant_cut_len(int m) {
  float h = 0.5f * ant_lambda() * ant_k();
  if (m == 0) return h / 2;
  if (m == 1) return h / 2 * (ant_apex ? 0.97f : 0.95f);
  if (m == 2) return h / 2;
  return h * 1.02f;
}
static const char *ant_cut_what(int m) { return m == 2 ? "RADIATOR" : m == 3 ? "WIRE" : "EACH LEG"; }
static int ant_band_idx(void) {
  for (int i = 0; i < nbands(); i++) if (ant_f >= band(i)->lo && ant_f <= band(i)->hi) return i;
  return -1;
}
static void ant_next_band(int dir) {
  int n = nbands(), i = ant_band_idx();
  if (i < 0) { i = 0; while (i < n - 1 && band(i)->hi < ant_f) i++; if (dir < 0) i++; }
  i = (i + dir + n) % n;
  if (band(i)->lo > 500000000u) i = dir > 0 ? 0 : i;     /* up to 70 cm */
  while (band(i)->lo > 500000000u) i--;
  ant_f = (band(i)->lo + band(i)->hi) / 2 / 1000 * 1000;
  ant_state = 0;
}
static void start_ant(void) { sweep_pause(true); ant_state = 0; go(S_ANT); }

/* a length: metres, or centimetres below 1 m */
static char *ant_fmt(char *b, float m) {
  if (m < 1) { b = fmt_float(b, m * 100, m < 0.1f ? 1 : 0); return sc(b, " CM"); }
  return fmt_m(b, m);
}
static void ant_big(int y, int role, const char *what, float m) {
  char b[16];
  bool cm = m < 1;
  fmt_float(b, cm ? m * 100 : m, cm ? (m < 0.1f ? 1 : 0) : (m < 100 ? 2 : 1));
  txt(cm ? 380 : 400, y, &f_huge, 0, TX(role), AL_RIGHT, b);
  txt(464, y + 68, &f_44, 1, TX(role), AL_RIGHT, cm ? "CM" : "M");
  txt(100, y + 6, &f_23, 1, TX(C_PE), AL_LEFT, what);
}
static void ant_row(int y, const char *a, const char *v, int role) {
  fill(100, y, 364, 44, T->outline ? BG() : A(C_DIM));
  txt(112, y + 10, &f_27, 1, TX(C_PE), AL_LEFT, a);
  txt(452, y + 6, &f_34, 1, TX(role), AL_RIGHT, v);
}
static void ant_chip(int x, int y, int w, int role, const char *s, int id) {
  gfx_rbox(x, y, w, 40, 20, 20, 20, 20, A(role));
  txt_on(x + w / 2, y + (40 - f_23.height) / 2, &f_23, 2, ON(), A(role), AL_CENTER, s);
  hit(x - 4, y - 6, w + 8, 52, id);
}
static void ant_head(void) {
  char b[24];
  int bi = ant_band_idx();
  gfx_rbox(100, 116, 150, 44, 22, 22, 22, 22, A(C_TA));
  txt_on(175, 116 + (44 - f_27.height) / 2, &f_27, 2, ON(), A(C_TA), AL_CENTER, bi >= 0 ? band(bi)->name : "OTHER");
  hit(96, 110, 158, 56, H_OPT0);
  char *p = fmt_float(b, (float)ant_f / 1e6f, ant_f < 100000000u ? 3 : 2); sc(p, " MHZ");
  gfx_rbox(262, 116, 202, 44, 22, 22, 22, 22, A(C_BL));
  txt_on(363, 116 + (44 - f_27.height) / 2, &f_27, 2, ON(), A(C_BL), AL_CENTER, b);
  hit(258, 110, 210, 56, H_OPT1);
  txt(100, 166, &f_14, 1, TX(C_PE), AL_LEFT, "TAP: NEXT BAND");
  txt(464, 166, &f_14, 1, TX(C_PE), AL_RIGHT, "TAP TO TYPE");
}
static void ant_wire_chip(int y) {
  ant_chip(100, y, 364, C_PE, ant_wire ? "WIRE: INSULATED " S_DOT " K 0.93" : "WIRE: BARE " S_DOT " K 0.95", H_OPT2);
}
static void ant_feed(int x, int y, int role) { gfx_rbox(x - 12, y - 10, 24, 20, 4, 4, 4, 4, A(role)); }

static void ant_draw_calc(void) {
  char b[40], c[24], *p;
  int m = ant_mode, r = ant_role[m];
  float lam = ant_lambda();
  static const char *const title[4] = {"DIPOLE", "INVERTED V", "VERTICAL 1/4 WAVE", "END-FED HALF WAVE"};
  txt(100, 78, &f_27, 3, TX(r), AL_LEFT, title[m]);
  ant_head();
  if (m == 0 || m == 1) {
    float leg = ant_cut_len(m);
    ant_big(196, r, "TOTAL", 2 * leg);
    int y = 372;
    ant_fmt(c, leg);
    if (m == 0) {
      gfx_thick_line(110, y, 270, y, 4, A(r)); gfx_thick_line(294, y, 454, y, 4, A(r));
      gfx_disc(110, y, 6, A(r)); gfx_disc(454, y, 6, A(r));
      txt(190, y - 34, &f_20, 1, TX(C_PE), AL_CENTER, c); txt(374, y - 34, &f_20, 1, TX(C_PE), AL_CENTER, c);
    } else {
      int dy = ant_apex ? 44 : 64;
      gfx_thick_line(270, y - 20, 130, y - 20 + dy, 4, A(r)); gfx_thick_line(294, y - 20, 434, y - 20 + dy, 4, A(r));
      gfx_disc(130, y - 20 + dy, 6, A(r)); gfx_disc(434, y - 20 + dy, 6, A(r));
      txt(160, y - 44, &f_20, 1, TX(C_PE), AL_CENTER, c); txt(404, y - 44, &f_20, 1, TX(C_PE), AL_CENTER, c);
      y -= 20;
    }
    ant_feed(282, y, C_LA);
    gfx_thick_line(282, y + 10, 282, y + 60, 3, A(C_LA));
    txt(296, m == 0 ? y + 36 : y + 66, &f_20, 1, TX(C_LA), AL_LEFT, "COAX " S_DOT " 1:1 BALUN");
    ant_row(468, "EACH LEG", c, r);
    if (m == 0) {
      ant_row(520, "FEED IMPEDANCE", "50 - 75 " S_OHM, C_PE);
      p = ant_fmt(b, 0.5f * lam); (void)p;
      ant_row(572, "1/2 WAVE IN AIR", b, C_PE);
    } else {
      ant_row(520, "FEED IMPEDANCE", "ABOUT 50 " S_OHM, C_PE);
      /* the ends hang leg x cos(apex/2) below the top */
      ant_fmt(b, leg * (ant_apex ? 0.5f : 0.707f));
      ant_row(572, "ENDS BELOW THE TOP", b, C_PE);
      ant_chip(100, 680, 176, C_PE, ant_apex ? "APEX 120" S_DEG : "APEX 90" S_DEG, H_OPT3);
      ant_wire_chip(628);
      big_button(288, 680, 176, 40, C_TA, "TUNE IT", H_OK);
      return;
    }
    ant_wire_chip(628);
    big_button(100, 680, 364, 44, C_TA, "TUNE THIS ANTENNA", H_OK);
  } else if (m == 2) {
    float rad = ant_cut_len(2), radl = rad * 1.03f;
    ant_big(196, r, "RADIATOR", rad);
    int cx = 282, top = 360, base = 500;
    gfx_thick_line(cx, top, cx, base, 4, A(r)); gfx_disc(cx, top, 6, A(r));
    int d = ant_rad ? 6 : 60;
    gfx_thick_line(cx, base, cx - 160, base + d, 3, A(C_BL)); gfx_thick_line(cx, base, cx + 160, base + d, 3, A(C_BL));
    gfx_thick_line(cx, base, cx - 70, base + d + 14, 3, A(C_BL)); gfx_thick_line(cx, base, cx + 70, base + d + 14, 3, A(C_BL));
    ant_feed(cx, base, C_OR);
    ant_fmt(c, rad); txt(cx + 16, top + 50, &f_20, 1, TX(C_PE), AL_LEFT, c);
    p = sc(b, "2 - 4 RADIALS "); ant_fmt(p, radl);
    txt(100, 590, &f_20, 1, TX(C_BL), AL_LEFT, b);
    txt(464, 590, &f_20, 1, TX(C_BL), AL_RIGHT, ant_rad ? "FLAT" : "45" S_DEG " DOWN");
    ant_chip(100, 628, 176, C_BL, ant_rad ? "RADIALS FLAT" : "RADIALS 45" S_DEG, H_OPT3);
    ant_chip(288, 628, 176, C_PE, ant_rad ? "ABOUT 36 " S_OHM : "ABOUT 50 " S_OHM, H_OPT3);
    big_button(100, 680, 364, 44, C_TA, "TUNE THIS ANTENNA", H_OK);
  } else {
    float w = ant_cut_len(3);
    ant_big(196, r, "WIRE", w);
    int y = 372;
    gfx_rbox(100, y - 14, 34, 28, 4, 4, 4, 4, A(C_OR));
    txt_on(117, y - 8, &f_14, 1, ON(), A(C_OR), AL_CENTER, "49:1");
    gfx_thick_line(134, y, 454, y - 40, 4, A(r)); gfx_disc(454, y - 40, 6, A(r));
    gfx_thick_line(117, y + 14, 117, y + 50, 3, A(C_LA));
    p = sc(b, "COUNTERPOISE "); ant_fmt(p, 0.05f * lam);
    txt(130, y + 30, &f_20, 1, TX(C_LA), AL_LEFT, b);
    ant_fmt(c, w); txt(300, y - 64, &f_20, 1, TX(C_PE), AL_CENTER, c);
    /* the bands its harmonics fall into */
    p = b; *p = 0;
    for (int n = 2; n <= 6; n++) {
      float h = (float)ant_f * n;
      for (int i = 0; i < nbands(); i++)
        if (h >= band(i)->lo * 0.985f && h <= band(i)->hi * 1.015f && p - b < 24) {
          const char *nm = band(i)->name;               /* "20 M" -> "20" */
          if (p != b) *p++ = ' ';
          while (*nm && *nm != ' ') *p++ = *nm++;
          *p = 0;
        }
    }
    if (p != b) sc(p, " M"); else sc(b, "-");
    ant_row(468, "ALSO WORKS ON", b, C_TA);
    ant_row(520, "TRANSFORMER", "49:1", C_PE);
    ant_row(572, "FEED LINE", "CHOKE ON IT", C_PE);
    ant_wire_chip(628);
    big_button(100, 680, 364, 44, C_TA, "TUNE THIS ANTENNA", H_OK);
  }
}

static float ant_fr, ant_smin;               /* tune result: resonance, its SWR */
static uint32_t ant_t0, ant_t1;              /* the range measured */
static void ant_range(void) {
  ant_t0 = (uint32_t)(ant_f * 0.8f); ant_t1 = (uint32_t)(ant_f * 1.2f);
  if (ant_t0 < FREQ_MIN) ant_t0 = FREQ_MIN;
  if (ant_t1 > FREQ_MAX) ant_t1 = FREQ_MAX;
}
static void ant_work(void) {
  ant_range();
  measure_block(ant_t0, ant_t1, ANT_N, cb_g);
  int bi = 0;
  for (int i = 1; i < ANT_N; i++) if (g_swr(cb_g[i]) < g_swr(cb_g[bi])) bi = i;
  /* a little finer: a parabola through the three lowest points */
  float x = (float)bi;
  if (bi > 0 && bi < ANT_N - 1) {
    float a = g_swr(cb_g[bi - 1]), m = g_swr(cb_g[bi]), c = g_swr(cb_g[bi + 1]), d = a - 2 * m + c;
    if (d > 0) x += 0.5f * (a - c) / d;
  }
  ant_fr = ant_t0 + (float)(ant_t1 - ant_t0) * x / (ANT_N - 1);
  ant_smin = g_swr(cb_g[bi]);
  if (bi < 2 || bi > ANT_N - 3 || ant_smin > 5) ant_fr = 0;      /* no clear dip inside the range */
  ant_state = 9; need_full = true;
}
static void ant_draw_tune(void) {
  char b[40], *p;
  static const char *const nm[4] = {"DIPOLE", "INV-V", "VERTICAL", "EFHW"};
  p = sc(b, "TUNE " S_DOT " "); p = sc(p, nm[ant_last]); p = sc(p, " ");
  int bi = ant_band_idx();
  if (bi >= 0) sc(p, band(bi)->name);
  txt(100, 78, &f_27, 3, TX(C_TA), AL_LEFT, b);
  if (ant_state == 1) {
    txt(100, 300, &f_44, 3, TX(C_TA), AL_LEFT, "MEASURING");
    txt(100, 360, &f_23, 1, TX(C_PE), AL_LEFT, "A FEW SECONDS " S_DOT " HANDS OFF");
    return;
  }
  p = fmt_float(b, (float)ant_f / 1e6f, 3); sc(p, " MHZ");
  if (ant_state != 9) {
    ant_row(124, "TARGET", b, C_LA);
    int y = 200;
    cb_text(&y, C_PE, "1  CALIBRATE (TOOLS " S_ARROW " CALIB).");
    cb_text(&y, C_PE, "2  ANTENNA TO PORT 1, BUILT WITH");
    cb_text(&y, C_PE, "   THE LENGTHS OF THE CALCULATOR.");
    cb_text(&y, C_PE, "3  MEASURE: THE VNA LOOKS FOR THE");
    cb_text(&y, C_PE, "   RESONANCE " S_DASH "20 TO +20 %.");
    y += 16;
    p = sc(b, ant_cut_what(ant_last)); p = sc(p, " NOW "); ant_fmt(p, ant_cut_len(ant_last));
    cb_text(&y, C_LA, b);
    big_button(100, 650, 364, 56, C_OR, "MEASURE", H_OK);
    return;
  }
  /* result */
  char t[24]; p = fmt_float(t, ant_fr / 1e6f, 3); sc(p, " MHZ");
  ant_row(124, "RESONANCE NOW", ant_fr > 0 ? t : "NOT FOUND", ant_fr > 0 ? C_RE : C_RE);
  ant_row(176, "TARGET", b, C_LA);
  float L = ant_cut_len(ant_last);
  if (ant_fr <= 0) {
    int y = 250;
    cb_text(&y, C_RE, "NO CLEAR SWR DIP IN THIS RANGE.");
    cb_text(&y, C_PE, "CHECK THE CONNECTION, OR THE");
    cb_text(&y, C_PE, "ANTENNA IS FAR OFF: SEE FREE.");
  } else {
    float ratio = ant_fr / (float)ant_f, d = L - L * ratio;     /* > 0: cut, < 0: add */
    float pc = (1 - ratio) * 100;
    bool on = fabsf(pc) < 0.5f;
    if (on) {
      txt(100, 244, &f_23, 1, TX(C_PE), AL_LEFT, "RESONANT ON TARGET");
      txt(464, 236, &f_huge, 0, TX(C_LA), AL_RIGHT, "OK");
    } else {
      p = sc(b, d > 0 ? "CUT " : "ADD TO "); sc(p, ant_last == 2 ? "THE RADIATOR" : ant_last == 3 ? "THE WIRE" : "EACH LEG");
      txt(100, 244, &f_23, 1, TX(C_PE), AL_LEFT, b);
      float a = fabsf(d);
      bool m = a >= 1;
      fmt_float(b, m ? a : a * 100, m ? 2 : (a < 0.1f ? 1 : 0));
      txt(m ? 400 : 380, 236, &f_huge, 0, TX(C_TA), AL_RIGHT, b);
      txt(464, 304, &f_44, 1, TX(C_TA), AL_RIGHT, m ? "M" : "CM");
      p = fmt_float(b, fabsf(pc), 1); sc(p, d > 0 ? " % SHORTER" : " % LONGER");
      txt(100, 276, &f_23, 1, TX(C_TA), AL_LEFT, b);
    }
  }
  /* SWR curve over the range, 1 .. 4 */
  int x0 = 100, y0 = 380, w = 364, h = 160;
  gfx_rframe(x0, y0, w, h, 0, 0, 0, 0, 1, A(C_BL));
  int px = 0, py = 0;
  for (int i = 0; i < ANT_N; i++) {
    float s = g_swr(cb_g[i]); if (s > 4) s = 4;
    int x = x0 + i * (w - 1) / (ANT_N - 1), y = y0 + h - 4 - (int)((s - 1) / 3 * (h - 8));
    if (i) gfx_thick_line(px, py, x, y, 2, A(C_OR));
    px = x; py = y;
  }
  int xt = x0 + (int)((float)(ant_f - ant_t0) / (float)(ant_t1 - ant_t0) * (w - 1));
  gfx_vline(xt, y0, h, A(C_LA));
  fmt_float(b, (float)ant_f / 1e6f, 3);
  txt(xt + 4, y0 + h + 6, &f_14, 1, TX(C_LA), AL_LEFT, b);
  if (ant_fr > 0) {
    int xr = x0 + (int)((ant_fr - ant_t0) / (float)(ant_t1 - ant_t0) * (w - 1));
    gfx_vline(xr, y0, h, A(C_RE));
    p = sc(b, "SWR "); fmt_float(p, ant_smin, 2);
    txt(xr + (xr < xt ? -4 : 4), y0 + 6, &f_14, 1, TX(C_RE), xr < xt ? AL_RIGHT : AL_LEFT, b);
    fmt_float(b, ant_fr / 1e6f, 3);
    txt(xr + (xr < xt ? -4 : 4), y0 + h + 6, &f_14, 1, TX(C_RE), xr < xt ? AL_RIGHT : AL_LEFT, b);
    float ratio = ant_fr / (float)ant_f;
    if (fabsf(1 - ratio) >= 0.005f) {
      p = sc(b, ant_cut_what(ant_last)); p = sc(p, " "); p = ant_fmt(p, L); p = sc(p, " " S_ARROW " "); ant_fmt(p, L * ratio);
      txt(100, 576, &f_20, 1, TX(C_PE), AL_LEFT, b);
      txt(100, 604, &f_20, 1, TX(C_LA), AL_LEFT, ratio < 1 ? "CUT A LITTLE LESS, MEASURE AGAIN." : "THEN MEASURE AGAIN.");
    }
  }
  big_button(100, 650, 364, 56, C_OR, "MEASURE AGAIN", H_OK);
}
static void ant_draw_full(void) {
  frame_role = C_OR;
  side_count = 7;
  char foot[24];
  if (ant_mode == 4) sc(foot, cal_any() ? "CAL ON" : "NO CAL " S_DASH " CALIBRATE FIRST");
  else sc(foot, "START LENGTHS " S_DOT " THEN TUNE");
  frame("ANTENNA", "ANTENNA CALCULATOR " S_DOT " 04-0373", ant_side, ant_mode + 1, foot);
  side_count = 5;
  if (ant_mode == 4) ant_draw_tune(); else ant_draw_calc();
}
static void ant_measure(void) { if (ant_state != 1) { ant_state = 1; need_full = true; } }

/* ================================================================== S21: transmission, port 1 -> port 2 */
/* Filters, attenuators, amplifiers, cables: what comes through from port 1 to port 2, in dB, over a
   range. THRU (both ports joined by a cable) sets 0 dB; ISOLATION (loads on both ports) takes away
   what leaks inside the unit. */
#define S21_N 101
static const uint32_t s21_ranges[7][2] = {{1000000, 30000000}, {1000000, 60000000}, {50000000, 200000000},
  {100000000, 500000000}, {400000000, 1000000000}, {50000, 1500000000}, {50000, 3000000000u}};
static uint8_t s21_r;
static gam_t s21_g[S21_N];
static int s21_i, s21_mark = S21_N / 2, s21_state;          /* state 0 run, 1 ask THRU, 2 ask ISO, 3 working */
static bool s21_hold, s21_have;
static float s21_db(int i) { gam_t g = s21_g[i]; float m = g.re * g.re + g.im * g.im; return m > 1e-14f ? 10 * log10f(m) : -140; }
static uint32_t s21_f(int i) { const uint32_t *r = s21_ranges[s21_r % 7]; return r[0] + (uint32_t)((uint64_t)(r[1] - r[0]) * (uint32_t)i / (S21_N - 1)); }
static void start_s21(void) { sweep_pause(true); s21_state = 0; s21_i = 0; s21_have = false; go(S_S21); }
#define S21_PX 100
#define S21_PY 150
#define S21_PW 364
#define S21_PH 290
static float s21_top;
static int s21_y(float db) {
  float v = (s21_top - db) / 80;
  if (v < 0) v = 0;
  if (v > 1) v = 1;
  return S21_PY + (int)(v * S21_PH);
}
static int s21_x(int i) { return S21_PX + 30 + i * (S21_PW - 38) / (S21_N - 1); }
static void s21_draw_data(void) {
  char b[40], *p;
  float mx = -200; int pk = 0;
  for (int i = 0; i < S21_N; i++) if (s21_db(i) > mx) { mx = s21_db(i); pk = i; }
  s21_top = mx > 0 ? ceilf(mx / 10) * 10 : 0;
  /* plot */
  fill(S21_PX, S21_PY - 6, S21_PW, S21_PH + 40, BG());
  for (int k = 0; k <= 8; k++) {
    int y = S21_PY + S21_PH * k / 8;
    gfx_hline(S21_PX + 30, y, S21_PW - 38, T->outline ? LINE() : A(C_DIM));
    if (!(k & 1)) { fmt_int(b, (int)(s21_top - k * 10)); txt(S21_PX + 26, y - 7, &f_14, 1, TX(C_LA), AL_RIGHT, b); }
  }
  for (int k = 0; k <= 4; k++) gfx_vline(S21_PX + 30 + (S21_PW - 38) * k / 4, S21_PY, S21_PH, T->outline ? LINE() : A(C_DIM));
  const uint32_t *r = s21_ranges[s21_r % 7];
  fmt_mhz(b, r[0], r[0] < 10000000 ? 3 : 1); txt(S21_PX + 30, S21_PY + S21_PH + 8, &f_14, 1, TX(C_LA), AL_LEFT, b);
  fmt_mhz(b, r[1], 0); txt(S21_PX + S21_PW - 8, S21_PY + S21_PH + 8, &f_14, 1, TX(C_LA), AL_RIGHT, b);
  txt(S21_PX + 30 + (S21_PW - 38) / 2, S21_PY + S21_PH + 8, &f_14, 1, TX(C_LA), AL_CENTER, "MHZ " S_DOT " DB");
  if (!s21_have) return;
  int lx = 0, ly = 0;
  for (int i = 0; i < S21_N; i++) {
    int x = s21_x(i), y = s21_y(s21_db(i));
    if (i) gfx_thick_line(lx, ly, x, y, 2, A(C_BL));
    lx = x; ly = y;
  }
  gfx_vline(s21_x(s21_mark), S21_PY, S21_PH, A(C_TA));
  /* readouts */
  fmt_freq_auto(b, s21_f(s21_mark)); readout_pill(460, C_TA, "MARKER", b);
  p = fmt_float(b, s21_db(s21_mark), 1); sc(p, " DB"); readout_pill(514, C_BL, "S21", b);
  gam_t g = s21_g[s21_mark];
  p = fmt_float(b, atan2f(g.im, g.re) * 57.29578f, 1); sc(p, S_DEG); readout_pill(568, C_LA, "PHASE", b);
  p = fmt_float(b, mx, 1); p = sc(p, " DB  "); fmt_mhz(p, s21_f(pk), 3); p += strlen(p); sc(p, " MHZ");
  readout_pill(622, C_OR, "PEAK", b);
  int a = pk, z = pk;
  while (a > 0 && s21_db(a - 1) >= mx - 3) a--;
  while (z < S21_N - 1 && s21_db(z + 1) >= mx - 3) z++;
  if (a == 0 || z == S21_N - 1) sc(b, "WIDER THAN THE RANGE");
  else { p = sc(b, "BW "); p = fmt_float(p, (s21_f(z) - s21_f(a)) / 1e6f, 3); sc(p, " MHZ"); }
  readout_pill(676, C_PE, "-3 DB", b);
}
static void s21_progress(int pct) { fill(100, 400, 364 * pct / 100, 30, A(C_TA)); }
static void s21_draw_full(void) {
  static const side_t side[5] = {{"BACK", C_RE, 0}, {"RANGE", C_PE, 0}, {"THRU", C_OR, 0}, {"ISO", C_LA, 0}, {"HOLD", C_BL, 0}};
  frame_role = C_BL;
  const uint32_t *r = s21_ranges[s21_r % 7];
  char b[48], *p;
  bool norm = s21_norm_valid(r[0], r[1]);
  p = sc(b, norm ? "NORMALIZED" : "NO THRU FOR THIS RANGE");
  if (norm && s21_iso_valid()) sc(p, " + ISO");
  frame("S21", "TRANSMISSION " S_DOT " 04-0021", side, s21_hold ? 4 : -1, b);
  fmt_mhz(b, r[0], r[0] < 10000000 ? 3 : 0); p = b + strlen(b); p = sc(p, " " S_DASH " "); fmt_mhz(p, r[1], 0); p += strlen(p); sc(p, " MHZ");
  txt(100, 78, &f_27, 3, TX(C_PE), AL_LEFT, b);
  if (s21_state == 1 || s21_state == 2) {
    bool thru = s21_state == 1;
    txt(100, 150, &f_34, 3, TX(thru ? C_OR : C_LA), AL_LEFT, thru ? "THRU" : "ISOLATION");
    int y = 210;
    if (thru) {
      txt(100, y, &f_23, 1, TX(C_PE), AL_LEFT, "JOIN PORT 1 AND PORT 2 WITH THE CABLE"); y += 34;
      txt(100, y, &f_23, 1, TX(C_PE), AL_LEFT, "(OR ADAPTER) YOU WILL MEASURE WITH."); y += 34;
      txt(100, y, &f_23, 1, TX(C_LA), AL_LEFT, "THIS BECOMES 0 DB FOR THIS RANGE."); y += 34;
    } else {
      txt(100, y, &f_23, 1, TX(C_PE), AL_LEFT, "50 " S_OHM " LOADS ON BOTH PORTS."); y += 34;
      txt(100, y, &f_23, 1, TX(C_LA), AL_LEFT, "OPTIONAL: FOR VERY DEEP FILTERS."); y += 34;
      txt(100, y, &f_23, 1, TX(C_LA), AL_LEFT, "DO IT AFTER THRU."); y += 34;
    }
    big_button(100, 640, 176, 60, C_RE, "CANCEL", H_CANCEL);
    big_button(288, 640, 176, 60, thru ? C_OR : C_LA, "MEASURE", H_OK);
    return;
  }
  if (s21_state == 3) {
    txt(100, 300, &f_44, 3, TX(C_TA), AL_LEFT, "MEASURING");
    fill(100, 400, 364, 30, T->outline ? BG() : A(C_DIM));
    return;
  }
  if (!norm) txt(100, 112, &f_20, 1, TX(C_TA), AL_LEFT, "TAP THRU WITH A CABLE PORT 1 " S_ARROW " PORT 2");
  hit(S21_PX, S21_PY, S21_PW, S21_PH, H_CHART);
  s21_draw_data();
}
static void s21_work(void) {
  /* a few points each turn, the picture when the sweep is done */
  for (int k = 0; k < 6 && s21_i < S21_N; k++, s21_i++) {
    const uint32_t *r = s21_ranges[s21_r % 7];
    s21_g[s21_i] = s21_point(s21_f(s21_i), s21_norm_valid(r[0], r[1]));
  }
  if (s21_i >= S21_N) { s21_i = 0; s21_have = true; s21_draw_data(); }
}

/* ================================================================== FREE */
static int mark_i;
static void start_free(void) {
  sweep_set(cfg.free_f0, cfg.free_f1, points_list[cfg.points % 3]);
  sweep_smooth(1);
  sweep_pause(false);
  mark_i = sw_n / 2;
  go(S_FREE);
}
static float r_of(int i) { float r, x; g_z(sw_g[i], &r, &x); return r; }
static float x_of(int i) { float r, x; g_z(sw_g[i], &r, &x); return x; }
static void free_draw_full(void) {
  static const side_t side[5] = {{"BACK", C_RE, 0}, {"SWR", C_PE, 0}, {"SMITH", C_OR, 0}, {"R / X", C_LA, 0}, {"MARK", C_BL, 0}};
  frame_role = C_BL;
  frame("FREE", "VIEW " S_DOT " 03-0118", side, 1 + cfg.free_view % 3, 0);
  char b[40], *p = sc(b, "FREE " S_DOT " ");
  fmt_mhz(p, cfg.free_f0, cfg.free_f0 % 1000000 ? 3 : 0); p += strlen(p); p = sc(p, " " S_DASH " ");
  fmt_mhz(p, cfg.free_f1, cfg.free_f1 % 1000000 ? 3 : 0); p += strlen(p); sc(p, " MHZ");
  txt(100, 78, &f_27, 3, TX(C_PE), AL_LEFT, b);
  hit(100, 70, 364, 34, H_TITLE);
  hit(100, 108, 364, 340, H_CHART);
  need_data = true;
}
static void smith(int cx, int cy, int R) {
  fill(cx - R - 6, cy - R - 6, 2 * R + 12, 2 * R + 12, BG());
  uint16_t grid = T->outline ? gfx_blend(T->line, T->bg, 6) : A(C_BL);
  static const float rv[5] = {0.2f, 0.5f, 1, 2, 5};
  for (int k = 0; k < 5; k++) {
    float c = rv[k] / (1 + rv[k]), rad = 1 / (1 + rv[k]);
    gfx_circle_clip(cx + (int)(c * R), cy, (int)(rad * R), cx, cy, R, grid);
    gfx_circle_clip(cx + R, cy - (int)(R / rv[k]), (int)(R / rv[k]), cx, cy, R, grid);
    gfx_circle_clip(cx + R, cy + (int)(R / rv[k]), (int)(R / rv[k]), cx, cy, R, grid);
  }
  gfx_hline(cx - R, cy, 2 * R, grid);
  gfx_circle(cx, cy, R, A(C_LA)); gfx_circle(cx, cy, R + 1, A(C_LA));
  int px = 0, py = 0;
  for (int i = 0; i < sw_n; i++) {
    float gr = sw_g[i].re, gi = sw_g[i].im, m = sqrtf(gr * gr + gi * gi);
    if (m > 1) { gr /= m; gi /= m; }
    int x = cx + (int)(gr * R), y = cy - (int)(gi * R);
    if (i) gfx_thick_line(px, py, x, y, 2, A(C_OR));
    px = x; py = y;
  }
  float gr = sw_g[mark_i].re, gi = sw_g[mark_i].im, m = sqrtf(gr * gr + gi * gi);
  if (m > 1) { gr /= m; gi /= m; }
  gfx_disc(cx + (int)(gr * R), cy - (int)(gi * R), 7, A(C_TA));
}
static void free_draw_data(void) {
  if (mark_i >= sw_n) mark_i = sw_n - 1;
  if (cfg.free_view % 3 == 1) smith(282, 278, 164);
  else {
    plot_t pl = {100, 108, 364, 340, 0, 0};
    if (cfg.free_view % 3 == 0) {
      static const float ticks[5] = {1, 2, 3, 4, 5};
      pl.lo = 1; pl.hi = 5;
      plot_frame(&pl, ticks, 5, 0, 0);
      plot_curve(&pl, swr_of, A(C_OR));
    } else {
      float lo = 0, hi = 0;
      for (int i = 0; i < sw_n; i++) { float r = r_of(i), x = x_of(i); if (r > hi) hi = r; if (x > hi) hi = x; if (x < lo) lo = x; }
      if (hi > 1000) hi = 1000;
      if (lo < -1000) lo = -1000;
      float step = hi - lo > 400 ? 200 : hi - lo > 200 ? 100 : hi - lo > 80 ? 50 : 20;
      lo = floorf(lo / step) * step; hi = ceilf(hi / step) * step;
      if (hi <= lo) hi = lo + step;
      float ticks[8]; int nt = 0;
      for (float v = lo; v <= hi + 0.1f && nt < 8; v += step) ticks[nt++] = v;
      pl.lo = lo; pl.hi = hi;
      plot_frame(&pl, ticks, nt, 0, 0);
      plot_curve(&pl, r_of, A(C_OR));
      plot_curve(&pl, x_of, A(C_LA));
      txt(140, 112, &f_14, 1, TX(C_OR), AL_LEFT, "R");
      txt(160, 112, &f_14, 1, TX(C_LA), AL_LEFT, "X");
    }
    int x = plot_x(&pl, mark_i);
    gfx_vline(x, pl.y + 14, pl.h - 44, A(C_TA));
  }
  gam_t g = sw_g[mark_i];
  uint32_t f = sweep_freq(mark_i);
  char b[40], *p;
  fmt_freq_auto(b, f); readout_pill(458, C_OR, "FREQ", b);
  fmt_z(b, g); readout_pill(512, C_PE, "Z", b);
  fmt_swr(b, g_swr(g)); readout_pill(566, C_TA, "SWR", b);
  p = fmt_float(b, g_rl(g), 1); sc(p, " DB"); readout_pill(620, C_BL, "RL", b);
  float r, x; g_z(g, &r, &x);
  fmt_lc(b, g, f); readout_pill(674, C_LA, x >= 0 ? "L" : "C", b);
  sweep_footer();
}

/* ================================================================== CALIBRATION */
static int cal_step;                              /* 0 open, 1 short, 2 load, 3 finished */
static int cal_busy_pct = -1;
static const char *const std_name[3] = {"OPEN", "SHORT", "LOAD"};
static void start_cal(void) { cal_reset_wizard(); cal_step = 0; cal_busy_pct = -1; sweep_pause(true); go(S_CAL); }
static void cal_button(void) {
  char b[24];
  const char *l = cal_step >= 3 ? "SAVE " S_DOT " FINISH" : "OK " S_DOT " MEASURE";
  if (cal_busy_pct >= 0) { char *p = sc(b, "MEASURING "); p = fmt_int(p, cal_busy_pct); sc(p, " %"); l = b; }
  if (cal_step == 4) l = "SAVED " S_DOT " BACK";
  int role = cal_busy_pct >= 0 ? C_PE : C_TA;
  gfx_rbox(100, 590, 364, 80, 40, 40, 40, 40, A(role));
  txt_on(282, 590 + 26, &f_34, 3, ON(), A(role), AL_CENTER, l);
  hit(100, 590, 364, 80, H_OK);
}
static void cal_progress(int pct) { cal_busy_pct = pct; cal_button(); }
static void cal_draw(void) {
  side_t side[5] = {{"BACK", C_RE, 0}, {"OPEN", C_BL, 0}, {"SHORT", C_OR, 0}, {"LOAD", C_LA, 0}, {"THRU", C_DIM, 1}};
  for (int i = 0; i < 3; i++) if (i != cal_step && !cal_have(i)) side[1 + i].dark = 1;
  frame_role = C_RE;
  frame("CALIB", "ASSISTANT " S_DOT " 04-0002", side, cal_step < 3 ? 1 + cal_step : -1, "RANGES: FULL " S_DOT " HF " S_DOT " VHF/UHF");
  char b[24], *p;
  if (cal_step < 3) {
    p = sc(b, "STEP "); p = fmt_int(p, cal_step + 1); sc(p, " / 3");
    txt(100, 78, &f_27, 3, TX(C_PE), AL_LEFT, b);
    txt(100, 124, &f_23, 1, TX(C_LA), AL_LEFT, "CONNECT TO PORT 1");
    txt(464, 168, &f_56, 2, TX(C_OR), AL_RIGHT, std_name[cal_step]);
  } else {
    txt(100, 78, &f_27, 3, TX(C_PE), AL_LEFT, "ALL STEPS DONE");
    txt(100, 124, &f_23, 1, TX(C_LA), AL_LEFT, cal_step == 4 ? "CALIBRATION SAVED" : "SAVE TO KEEP IT");
    txt(464, 168, &f_56, 2, TX(C_OR), AL_RIGHT, cal_step == 4 ? "SAVED" : "READY");
  }
  static const char *const rows[4] = {"OPEN", "SHORT", "LOAD", "THRU"};
  static const uint8_t roles[4] = {C_BL, C_OR, C_LA, C_DIM};
  for (int i = 0; i < 4; i++) {
    int y = 256 + i * 64;
    bool done = i < 3 && cal_have(i), now = i == cal_step;
    const char *st = i == 3 ? "IN S21" : done ? "DONE" : now ? "NOW" : "NEXT";
    if (done || (now && i < 3)) {
      uint16_t c = A(now ? C_OR : roles[i]);
      gfx_rbox(100, y, 364, 54, 0, 27, 27, 0, c);
      txt_on(116, y + 14, &f_27, 2, ON(), c, AL_LEFT, rows[i]);
      txt_on(444, y + 16, &f_23, 1, ON(), c, AL_RIGHT, st);
    } else {
      pill_dim(100, y, 364, 54, 0, 27, 27, 0);
      uint16_t pb = T->outline ? BG() : A(C_DIM);
      txt_on(116, y + 14, &f_27, 2, TX(C_PE), pb, AL_LEFT, rows[i]);
      txt_on(444, y + 16, &f_23, 1, TX(C_PE), pb, AL_RIGHT, st);
    }
    if (i < 3) hit(100, y, 364, 54, H_ROW0 + i);
  }
  for (int k = 0; k < 3; k++) {
    int x = 100 + k * 124;
    fill(x, 524, 116, 14, cal_have(k) ? A(roles[k]) : (k == cal_step ? A(C_OR) : (T->outline ? LINE() : A(C_DIM))));
  }
  cal_button();
  txt(100, 690, &f_20, 1, TX(C_LA), AL_LEFT, "SAVED FOR ALL THREE RANGES");
  txt(100, 714, &f_20, 1, TX(C_LA), AL_LEFT, "AFTER THE LAST STEP");
}
static void cal_ok(void) {
  if (cal_step == 4) { sweep_pause(false); go(S_MAIN); return; }
  if (cal_step >= 3) {
    int e = cal_finish();
    cal_step = e ? 3 : 4;
    if (e) toast("FLASH ERROR");
    need_full = true;
    return;
  }
  cal_busy_pct = 0;
  cal_button();
  cal_measure(cal_step, cal_progress);
  cal_busy_pct = -1;
  /* next standard not yet measured */
  int n = 0;
  while (n < 3 && cal_have(n)) n++;
  cal_step = n;
  need_full = true;
}

/* ================================================================== calibration reminder */
/* After CALAGE_STARTS starts since the last calibration (shown once, right after the boot screen),
   or when the processor's temperature has moved CALAGE_DEG or more since then (checked every 30 s
   in the main menu, shown once per power-on). */
static int calhint_reason;                         /* 0 starts, 1 temperature */
static bool calhint_done, temphint_done;
static uint32_t ui_t0, temp_check_t;
static void calhint_draw(void) {
  static const side_t side[5] = {{0, C_TA, 0}, {0, C_PE, 0}, {0, C_TA, 0}, {0, C_PE, 0}, {0, C_PE, 0}};
  frame_role = C_TA;
  char b[48], *p;
  frame("CALIBRATION", "REMINDER " S_DOT " 02-0002", side, -1, cal_any() ? "CAL ON" : "NO CAL");
  txt(100, 120, &f_44, 3, TX(C_TA), AL_LEFT, "TIME TO");
  txt(100, 176, &f_44, 3, TX(C_TA), AL_LEFT, "CALIBRATE");
  int y = 260;
  if (!cal_any()) { txt(100, y, &f_23, 1, TX(C_PE), AL_LEFT, "THIS UNIT IS NOT CALIBRATED YET."); y += 34; }
  else if (calhint_reason == 0) {
    p = sc(b, "CALIBRATED "); p = fmt_int(p, calage_starts()); sc(p, " STARTS AGO.");
    txt(100, y, &f_23, 1, TX(C_PE), AL_LEFT, b); y += 34;
  } else {
    int d = calage_temp_delta();
    p = sc(b, "TEMPERATURE CHANGED BY ABOUT "); if (d > 0) *p++ = '+'; p = fmt_int(p, d); sc(p, " " S_DEG "C");
    txt(100, y, &f_23, 1, TX(C_PE), AL_LEFT, b); y += 34;
    txt(100, y, &f_23, 1, TX(C_PE), AL_LEFT, "SINCE THE LAST CALIBRATION."); y += 34;
  }
  y += 16;
  static const char *const why[] = {"CALIBRATION KEEPS THE READINGS RIGHT.", "TEMPERATURE, CABLES, ADAPTERS AND",
                                    "WORN PLUGS SHIFT THEM OVER TIME.", "ABOUT A MINUTE: OPEN, SHORT, LOAD."};
  for (int i = 0; i < 4; i++) { txt(100, y, &f_20, 1, TX(C_LA), AL_LEFT, why[i]); y += 30; }
  big_button(100, 560, 364, 70, C_TA, "CALIBRATE NOW", H_OK);
  big_button(100, 646, 364, 56, C_PE, "LATER", H_LATER);
}
static void calhint_check_temp(void) {
  uint32_t now = now_ms();
  if (temphint_done || !cal_any() || now - ui_t0 < 90000 || now - temp_check_t < 30000) return;
  temp_check_t = now;
  int d = calage_temp_delta();
  if (d >= CALAGE_DEG || d <= -CALAGE_DEG) { temphint_done = true; calhint_reason = 1; go(S_CALHINT); }
}

/* ================================================================== start-up */
static void open_fav_or_main(void) {
  switch (cfg.fav) {
  case FAV_SINGLE: start_single(); break;
  case FAV_MULTI: start_multi(); break;
  case FAV_HAM: cfg.ham_band = (uint8_t)(cfg.fav_param % nbands()); start_ham(); break;
  case FAV_FREE: start_free(); break;
  case FAV_CAL: start_cal(); break;
  case FAV_ASSIST: start_assist(); break;
  default: go(S_MAIN);
  }
}
static void after_splash(void) {
  if (!cfg.region && !region_asked_this_boot) { region_asked_this_boot = true; main_page = 0; go(S_REGION); return; }
  if (!cfg.call[0] && !asked_this_boot) { asked_this_boot = true; main_page = 0; go(S_FIRST); return; }
  /* not calibrated at all: at every start; else from the 10th start since calibrating */
  if (!calhint_done && (!cal_any() || calage_starts() >= CALAGE_STARTS) && cfg.fav != FAV_CAL) {
    calhint_done = true; calhint_reason = 0; main_page = 0; go(S_CALHINT); return;
  }
  open_fav_or_main();
}

void ui_init(void) {
  gfx_set_theme(cfg.theme);
  lcd_set_flip(cfg.flip);
  input_set_flip(cfg.flip);
  sweep_set(1000000, 30000000, 101);
  sweep_pause(true);
  ui_t0 = now_ms();
  if (start_sound_on()) start_fanfare();
  if (cfg.splash) { scr = S_SPLASH; splash_t0 = now_ms(); }
  else after_splash();
  need_full = true;
}

/* ================================================================== drawing and input */
static void draw_full(void) {
  nhits = 0;
  met_last = -9; bar_last = -9;
  switch (scr) {
  case S_SPLASH: splash_draw(); splash_progress(); break;
  case S_FIRST: first_draw(); break;
  case S_MAIN: main_draw(); break;
  case S_SETUP: setup_draw(); break;
  case S_SINGLE: single_draw_full(); single_draw_data(false); break;
  case S_MULTI: multi_draw_full(); break;
  case S_HAM: ham_draw_full(); break;
  case S_FREE: free_draw_full(); break;
  case S_CAL: cal_draw(); break;
  case S_THEME: theme_draw(); break;
  case S_ROTATE: rotate_draw(); break;
  case S_KEYPAD: keypad_draw(); break;
  case S_INFO: setup_page = 6; scr = S_SETUP; setup_draw(); break;
  case S_REGION: region_draw(); break;
  case S_BANDS: bands_draw(); break;
  case S_ASSIST: assist_draw_full(); break;
  case S_CABLE: cable_draw_full(); break;
  case S_ANT: ant_draw_full(); break;
  case S_S21: s21_draw_full(); break;
  case S_CALHINT: calhint_draw(); break;
  }
  need_full = false;
}

static void action(int id, bool hold) {
  if (id == H_ALARM) { alarm_toggle(alarm_mode_of(scr)); alarm_pill(); return; }
  switch (scr) {
  case S_SPLASH: after_splash(); break;
  case S_FIRST:
    if (id == H_HAMCALL || id == H_CBSKIP) { setup_open(1); kb_mode = id == H_CBSKIP; }
    else if (id == H_LATER) open_fav_or_main();
    break;
  case S_REGION:
    if (id >= H_OPT0 && id < H_OPT0 + 3) {
      cfg.region = (uint8_t)(id - H_OPT0 + 1);
      cfg.ham_band = 3;                            /* 40 m in every region */
      cfg_save();
      after_splash();
    } else if (id == H_LATER) { region_asked_this_boot = true; after_splash(); }
    break;
  case S_ROTATE:
    if (id == H_OK) { cfg.flip ^= 1; lcd_set_flip(cfg.flip); input_set_flip(cfg.flip); cfg_save(); }
    if (id == H_OK || id == H_CANCEL) go(S_MAIN);
    break;
  case S_THEME:
    if (id >= H_OPT0 && id < H_OPT0 + 3) { cfg.theme = (uint8_t)(id - H_OPT0); gfx_set_theme(cfg.theme); cfg_save(); go(S_MAIN); }
    else if (id == H_CANCEL) go(S_MAIN);
    break;
  case S_MAIN:
    if (id >= H_SIDE0 && id <= H_SIDE0 + 2) { main_page = id - H_SIDE0; need_full = true; }
    else if (id == H_SIDE0 + 3) setup_open(1);
    else if (id >= H_TILE0 && id <= H_TILE3) main_tile(id - H_TILE0, hold);
    else if (id == H_DISPLAY) go(S_ROTATE);
    else if (id == H_THEME) go(S_THEME);
    break;
  case S_SETUP:
    if (id == H_SIDE0) { go(S_MAIN); break; }
    if (id > H_SIDE0 && id <= H_SIDE0 + 6) { setup_open(id - H_SIDE0); need_full = true; break; }
    if (setup_page == 1) {
      if (id == H_TOGGLE_HAM || id == H_TOGGLE_CB) { kb_mode = id == H_TOGGLE_CB; need_full = true; }
      else if (id == H_SAVE) {
        strcpy(cfg.call, kb_buf); cfg.call_mode = (uint8_t)kb_mode; cfg_save();
        scr = S_SPLASH; splash_t0 = now_ms(); need_full = true;
      } else kb_key(id);
    } else if (setup_page == 2 && id >= H_OPT0 && id < H_OPT0 + 3) {
      cfg.region = (uint8_t)(id - H_OPT0 + 1); cfg.ham_band = 3; cfg_save(); need_full = true;
    } else if (setup_page == 3 && id >= H_OPT0 && id < H_OPT0 + 3) {
      cfg.theme = (uint8_t)(id - H_OPT0); gfx_set_theme(cfg.theme); cfg_save(); need_full = true;
    } else if (setup_page == 3 && id == H_OPT3) {
      cfg.flip ^= 1; lcd_set_flip(cfg.flip); input_set_flip(cfg.flip); cfg_save(); need_full = true;
    } else if (setup_page == 4 && id == H_ALARM_LIM) {
      alarm_set_limit_idx(alarm_limit_idx() + 1); need_full = true;
      static const uint16_t t[] = {2900, 200};
      alarm_play(t, 1);                            /* a sample of the sound */
    } else if (setup_page == 3 && id == H_OPT4) {
      touch_calibrate(); need_full = true;
    } else if (setup_page == 4) {
      if (id == H_OPT0) { start_sound_toggle(); if (start_sound_on()) start_fanfare(); }
      else if (id >= H_OPT1 && id <= H_OPT3) alarm_toggle(id - H_OPT1);
      need_full = true;
    } else if (setup_page == 6) {
      if (id == H_OPT0) info_rf_check();
    } else if (setup_page == 5) {
      if (id == H_OPT0) cfg.splash ^= 1;
      else if (id == H_OPT1) cfg.fav = FAV_NONE;
      else if (id == H_OPT2) { cfg.call[0] = 0; asked_this_boot = false; }
      cfg_save(); need_full = true;
    }
    break;
  case S_KEYPAD:
    if (id == H_SIDE0) { scr = kp_back; need_full = true; break; }
    if (id == H_DEL) { int n = (int)strlen(kp_buf); if (n) kp_buf[n - 1] = 0; kp_field(); break; }
    if (id >= H_KEY0 && id < H_KEY0 + 11) {
      int n = (int)strlen(kp_buf);
      char k = kp_keys[id - H_KEY0];
      if (n < 10 && !(k == '.' && strchr(kp_buf, '.'))) { kp_buf[n] = k; kp_buf[n + 1] = 0; }
      kp_field(); break;
    }
    if ((id == H_OPT0 || id == H_OPT1) && kp_buf[0]) {
      *kp_target = kp_value(id == H_OPT1);
      if (kp_back == S_FREE && kp_step == 0) {        /* FREE asks for the stop next */
        kp_step = 1; keypad_open(&cfg.free_f1, "STOP FREQUENCY", S_FREE); break;
      }
      if (kp_back == S_FREE) {
        kp_step = 0;
        if (cfg.free_f1 <= cfg.free_f0) { uint32_t t = cfg.free_f0; cfg.free_f0 = cfg.free_f1; cfg.free_f1 = t; }
        if (cfg.free_f1 == cfg.free_f0) cfg.free_f1 = cfg.free_f0 + 1000000;
        cfg_save(); start_free(); break;
      }
      cfg_save();
      scr = kp_back; need_full = true;
    }
    break;
  case S_SINGLE:
    if (id == H_SWRVAL) { cfg.swr_view = (uint8_t)((cfg.swr_view + 1) % 3); cfg_save(); need_full = true; break; }
    if (id == H_SIDE0) go(S_MAIN);
    else if (id == H_SIDE0 + 1 || id == H_SIDE0 + 2) {
      uint32_t st = steps[cfg.step_idx % 5];
      if (id == H_SIDE0 + 1) cfg.single_f = cfg.single_f > FREQ_MIN + st ? cfg.single_f - st : FREQ_MIN;
      else cfg.single_f = cfg.single_f + st < FREQ_MAX ? cfg.single_f + st : FREQ_MAX;
      single_new = true; single_shown = NAN;
      single_draw_data(false);
    } else if (id == H_SIDE0 + 3) { cfg.step_idx = (uint8_t)((cfg.step_idx + 1) % 5); single_draw_data(false); }
    else if (id == H_SIDE0 + 4 || id == H_TITLE) keypad_open(&cfg.single_f, "FREQUENCY", S_SINGLE);
    break;
  case S_MULTI:
    if (id == H_SIDE0) go(S_MAIN);
    else if (id == H_SIDE0 + 1) { sweep_pause(!sweep_paused()); need_full = true; }
    else if (id == H_OPT0 || id == H_OPT1) {
      if (cfg.multi_vhf != (id == H_OPT1)) { cfg.multi_vhf = id == H_OPT1; cfg_save(); multi_reset(); need_full = true; }
    } else if (id >= H_KEY0 && id < H_KEY0 + mb_n) {
      const band_t *bd = mb_list[id - H_KEY0];
      ham_custom = 0;
      if (bd == &cb11) ham_custom = bd;
      else for (int k = 0; k < nbands(); k++) if (band(k) == bd) cfg.ham_band = (uint8_t)k;
      cfg_save();
      ham_from_multi = true; ham_range(); sweep_pause(false); go(S_HAM);
    }
    break;
  case S_CALHINT:
    if (id == H_OK) start_cal();
    else if (id == H_LATER) { if (calhint_reason == 0) open_fav_or_main(); else go(S_MAIN); }
    break;
  case S_S21:
    if (s21_state == 3) break;
    if (s21_state == 1 || s21_state == 2) {
      if (id == H_CANCEL || id == H_SIDE0) { s21_state = 0; need_full = true; }
      else if (id == H_OK) { s21_state = s21_state == 1 ? 13 : 14; need_full = true; }
      break;
    }
    if (id == H_SIDE0) go(S_MAIN);
    else if (id == H_SIDE0 + 1) { s21_r = (uint8_t)((s21_r + 1) % 7); s21_i = 0; s21_have = false; need_full = true; }
    else if (id == H_SIDE0 + 2) { s21_state = 1; need_full = true; }
    else if (id == H_SIDE0 + 3) {
      const uint32_t *r = s21_ranges[s21_r % 7];
      if (s21_norm_valid(r[0], r[1])) s21_state = 2; else toast("THRU FIRST");
      need_full = true;
    } else if (id == H_SIDE0 + 4) { s21_hold = !s21_hold; need_full = true; }
    break;
  case S_ANT:
    if (ant_state == 1) break;
    if (id == H_SIDE0) go(S_MAIN);
    else if (id > H_SIDE0 && id <= H_SIDE0 + 5) {
      ant_mode = id - H_SIDE0 - 1;
      if (ant_mode < 4) ant_last = ant_mode;
      ant_state = 0; need_full = true;
    }
    else if (id == H_OPT0) { ant_next_band(1); need_full = true; }
    else if (id == H_OPT1) keypad_open(&ant_f, "FREQUENCY", S_ANT);
    else if (id == H_OPT2) { ant_wire ^= 1; need_full = true; }
    else if (id == H_OPT3) { if (ant_mode == 1) ant_apex ^= 1; else ant_rad ^= 1; need_full = true; }
    else if (id == H_OK) {
      if (ant_mode < 4) { ant_mode = 4; ant_state = 0; need_full = true; }
      else ant_measure();
    }
    break;
  case S_CABLE:
    if (cb_busy) break;
    if (id == H_SIDE0) go(S_MAIN);
    else if (id > H_SIDE0 && id <= H_SIDE4) { cb_mode = id - H_SIDE0 - 1; cb_state = 0; need_full = true; }
    else if (id == H_OK) cable_measure();
    else if (id == H_OPT4) { cfg.cable_vf = (uint8_t)((cfg.cable_vf + 1) % NVF); cfg_save(); if (cb_state == 9 && cb_mode == 0) cb_state = 0; need_full = true; }
    else if (id == H_OPT3) { cb_range = (uint8_t)((cb_range + 1) % 3); cb_state = 0; need_full = true; }
    break;
  case S_ASSIST:
    if (id == H_SIDE0) { if (as_step == 3 || as_step == 1) { as_step = as_step == 3 ? 1 : 0; need_full = true; } else go(S_MAIN); }
    else if (as_step && id == H_SIDE0 + 4) go(S_MAIN);                     /* EXIT: straight to the main menu */
    else if (as_step == 0 && id == H_OK) { as_step = 1; need_full = true; }
    else if (as_step == 1 && id >= H_KEY0 && id < H_KEY0 + as_n) assist_begin(as_list[id - H_KEY0]);
    else if (as_step == 3 && id == H_OPT0) assist_begin(as_b);
    else if (as_step == 3 && id == H_OPT1) { as_step = 1; need_full = true; }
    break;
  case S_BANDS:
    if (id == H_SIDE0) { scr = S_HAM; need_full = true; }
    else if (id >= H_KEY0 && id < H_KEY0 + nbands()) { cfg.ham_band = (uint8_t)(id - H_KEY0); ham_custom = 0; cfg_save(); ham_range(); scr = S_HAM; need_full = true; }
    break;
  case S_HAM:
    if (id == H_BANDS) { scr = S_BANDS; need_full = true; break; }
    if (id == H_SWRVAL) { cfg.swr_view = (uint8_t)((cfg.swr_view + 1) % 3); cfg_save(); need_full = true; break; }
    if (id == H_SIDE0) {
      if (ham_from_multi) { ham_from_multi = false; ham_custom = 0; sweep_pause(false); scr = S_MULTI; need_full = true; }
      else go(S_MAIN);
    }
    else if (id == H_SIDE0 + 1 || id == H_SIDE0 + 2) {
      bool up = id == H_SIDE0 + 2;
      if (ham_custom) {                          /* 11 m: its neighbours are 12 m and 10 m */
        for (int k = 0; k < nbands(); k++) if (band(k)->lo == (up ? 28000000u : 24890000u)) cfg.ham_band = (uint8_t)k;
        ham_custom = 0;
      } else cfg.ham_band = (uint8_t)((cfg.ham_band + (up ? 1 : nbands() - 1)) % nbands());
      ham_range(); need_full = true;
    }
    else if (id == H_SIDE0 + 3) { ham_zoom ^= 1; ham_range(); need_full = true; }
    else if (id == H_SIDE0 + 4) { sweep_pause(!sweep_paused()); need_full = true; }
    break;
  case S_FREE:
    if (id == H_SIDE0) go(S_MAIN);
    else if (id >= H_SIDE0 + 1 && id <= H_SIDE0 + 3) { cfg.free_view = (uint8_t)(id - H_SIDE0 - 1); need_full = true; }
    else if (id == H_SIDE0 + 4) { mark_i = sweep_min(); need_data = true; }
    else if (id == H_TITLE) { kp_step = 0; keypad_open(&cfg.free_f0, "START FREQUENCY", S_FREE); }
    break;
  case S_CAL:
    if (id == H_SIDE0) { sweep_pause(false); go(S_MAIN); }
    else if (id >= H_SIDE0 + 1 && id <= H_SIDE0 + 3) { cal_step = id - H_SIDE0 - 1; need_full = true; }
    else if (id >= H_ROW0 && id < H_ROW0 + 3) { cal_step = id - H_ROW0; need_full = true; }
    else if (id == H_OK) cal_ok();
    break;
  }
}

static void key(int k) {
  /* keys: left / right = the two arrow buttons, middle = the main action, middle held = back */
  if (k == EV_KEY_MID_LONG) {
    if (scr == S_MAIN || scr == S_SPLASH) return;
    if (scr == S_KEYPAD) { scr = kp_back; need_full = true; return; }
    if (scr == S_CAL || scr == S_HAM || scr == S_FREE || scr == S_SINGLE || scr == S_MULTI) sweep_pause(false);
    go(S_MAIN); return;
  }
  switch (scr) {
  case S_SPLASH: after_splash(); break;
  case S_MAIN:
    if (k == EV_KEY_LEFT) { main_page = (main_page + 2) % 3; need_full = true; }
    else if (k == EV_KEY_RIGHT) { main_page = (main_page + 1) % 3; need_full = true; }
    else if (k == EV_KEY_MID) { if (cfg.fav) open_fav_or_main(); else main_tile(0, false); }
    break;
  case S_MULTI:
    if (k == EV_KEY_MID) action(H_SIDE0 + 1, false);
    break;
  case S_HAM: case S_SINGLE:
    if (k == EV_KEY_LEFT) action(H_SIDE0 + 1, false);
    else if (k == EV_KEY_RIGHT) action(H_SIDE0 + 2, false);
    else action(scr == S_SINGLE ? H_SIDE0 + 3 : H_SIDE0 + 4, false);
    break;
  case S_FREE:
    if (k == EV_KEY_LEFT && mark_i > 0) { mark_i -= sw_n / 50 > 0 ? sw_n / 50 : 1; if (mark_i < 0) mark_i = 0; need_data = true; }
    else if (k == EV_KEY_RIGHT) { mark_i += sw_n / 50 > 0 ? sw_n / 50 : 1; if (mark_i >= sw_n) mark_i = sw_n - 1; need_data = true; }
    else if (k == EV_KEY_MID) { cfg.free_view = (uint8_t)((cfg.free_view + 1) % 3); need_full = true; }
    break;
  case S_CABLE:
    if (k == EV_KEY_MID) cable_measure();
    break;
  case S_ANT:
    if (ant_state == 1) break;
    if (ant_mode == 4) { if (k == EV_KEY_MID) ant_measure(); }
    else if (k == EV_KEY_LEFT || k == EV_KEY_RIGHT) { ant_next_band(k == EV_KEY_RIGHT ? 1 : -1); need_full = true; }
    break;
  case S_S21:
    if (s21_state) break;
    if (k == EV_KEY_MID) { s21_hold = !s21_hold; need_full = true; }
    else { s21_mark += k == EV_KEY_LEFT ? -2 : 2; if (s21_mark < 0) s21_mark = 0; if (s21_mark >= S21_N) s21_mark = S21_N - 1; if (s21_have) s21_draw_data(); }
    break;
  case S_CAL:
    if (k == EV_KEY_MID) cal_ok();
    else if (k == EV_KEY_LEFT && cal_step > 0 && cal_step < 3) { cal_step--; need_full = true; }
    else if (k == EV_KEY_RIGHT && cal_step < 2) { cal_step++; need_full = true; }
    break;
  case S_REGION:
    if (k == EV_KEY_MID) action(H_LATER, false);
    break;
  case S_FIRST:
    if (k == EV_KEY_MID) { setup_open(1); kb_mode = 0; }
    else open_fav_or_main();
    break;
  default:
    if (k == EV_KEY_MID) { if (scr == S_ROTATE || scr == S_THEME) go(S_MAIN); }
    break;
  }
}

static int down_id;
void ui_task(void) {
  if (need_full) draw_full();
  event_t e = input_poll();
  switch (e.type) {
  case EV_KEY_LEFT: case EV_KEY_RIGHT: case EV_KEY_MID: case EV_KEY_MID_LONG: key(e.type); break;
  case EV_TOUCH_DOWN:
    down_id = hit_at(e.x, e.y);
    if (scr == S_MAIN && down_id >= H_TILE0 && down_id <= H_TILE3 && (main_page == 0 || (main_page == 1 && down_id <= H_TILE0 + 1))) {
      hold_tile = down_id - H_TILE0; hold_t0 = now_ms();
    }
    if (scr == S_S21 && down_id == H_CHART) {
      int i = (e.x - S21_PX - 30) * (S21_N - 1) / (S21_PW - 38);
      s21_mark = i < 0 ? 0 : i >= S21_N ? S21_N - 1 : i;
      if (s21_have) s21_draw_data();
    }
    if (scr == S_FREE && down_id == H_CHART) {
      /* marker to the touched place */
      if (cfg.free_view % 3 == 1) {
        float best = 1e9f;
        for (int i = 0; i < sw_n; i++) {
          float gx = 282 + sw_g[i].re * 164 - e.x, gy = 278 - sw_g[i].im * 164 - e.y, d = gx * gx + gy * gy;
          if (d < best) { best = d; mark_i = i; }
        }
      } else {
        int i = (e.x - 130) * (sw_n - 1) / (364 - 38);
        mark_i = i < 0 ? 0 : i >= sw_n ? sw_n - 1 : i;
      }
      need_data = true;
    }
    break;
  case EV_TOUCH_HOLD:
    if (hold_tile >= 0 && scr == S_MAIN) { int t = hold_tile; hold_tile = -1; main_tile(t, true); }
    break;
  case EV_TOUCH_UP: {
    int id = hit_at(e.x, e.y);
    if (hold_tile >= 0) { hold_tile = -1; need_full = true; }
    if (e.held_ms != 0xFFFFFFFFu && id && id == down_id) action(id, false);
    down_id = 0;
    break;
  }
  }
  /* the hold bar while a tile is pressed */
  if (hold_tile >= 0 && scr == S_MAIN) {
    static uint32_t last;
    if (now_ms() - last > 60) { last = now_ms(); int pct = (int)((now_ms() - hold_t0) / 20); tile_hold_bar(hold_tile, pct > 100 ? 100 : pct); }
  }
  /* screen work */
  static uint32_t t_ui;
  switch (scr) {
  case S_SPLASH:
    if (now_ms() - t_ui > 200) { t_ui = now_ms(); splash_progress(); }
    if (now_ms() - splash_t0 >= 3000) after_splash();
    break;
  case S_MAIN: case S_SETUP:
    if (now_ms() - t_ui > 5000) { t_ui = now_ms(); if (scr == S_MAIN && now_ms() > toast_until && toast_until) { toast_until = 0; need_full = true; } }
    if (toast_until && now_ms() > toast_until) { toast_until = 0; need_full = true; }
    if (scr == S_MAIN) calhint_check_temp();
    break;
  case S_HAM: case S_FREE:
    if (sweep_step() || need_data) {
      if (scr == S_HAM) ham_draw_data(); else free_draw_data();
      need_data = false;
    }
    break;
  case S_SINGLE:
    if (!sweep_paused()) {
      gam_t g = measure_point(cfg.single_f, 6);
      if (single_new) { single_g = g; single_new = false; }
      else { single_g.re += (g.re - single_g.re) * 0.2f; single_g.im += (g.im - single_g.im) * 0.2f; }
      if (now_ms() - t_ui > 300) { t_ui = now_ms(); single_draw_data(true); }
    }
    break;
  case S_ASSIST:
    if (as_step == 2 && !need_full) assist_work();
    break;
  case S_CABLE:
    if (cb_busy && !need_full) cable_work();
    break;
  case S_ANT:
    if (ant_state == 1 && !need_full) ant_work();
    break;
  case S_S21:
    if (s21_state >= 13 && !need_full) {
      int which = s21_state - 13;
      s21_state = 3; draw_full();
      const uint32_t *r = s21_ranges[s21_r % 7];
      if (s21_normalise(which, r[0], r[1], s21_progress)) toast("FLASH ERROR");
      s21_state = 0; s21_i = 0; s21_have = false; need_full = true;
    } else if (s21_state == 0 && !s21_hold && !need_full) s21_work();
    break;
  case S_MULTI:
    if (multi_hint_until && now_ms() >= multi_hint_until) { multi_hint_until = 0; need_full = true; }
    if (!sweep_paused()) {
      multi_measure(mb_i);
      if (!multi_hint()) multi_row(mb_i, false);
      mb_i = (mb_i + 1) % (mb_n ? mb_n : 1);
    }
    break;
  }
  shell_task();
}

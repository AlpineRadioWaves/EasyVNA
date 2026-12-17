/*
 * EasyVNA-TNG: settings, calibration, sweeping, keys and touch.
 *
 * The flash layout, the touch calibration and the one-port error model follow DipStick's
 * NanoVNA-F V2 port (github.com/HamRadioDude/NanoVNA-DipStick, NANOVNA_F_V2/dipstick.c), whose
 * calibration maths in turn follows NanoVNA-D by DiSlord, from the original NanoVNA by edy555.
 *
 * GPL v3 or later.
 */
#include <string.h>
#include <stddef.h>
#include <math.h>
#include <stdlib.h>
#include <stdint.h>
#include "core.h"
#include "usb.h"

/* ------------------------------------------------------------------ flash access (the PC simulator maps it) */
#ifdef TNG_SIM
extern uint8_t sim_flash[];
static inline const void *fptr(uint32_t a) { return sim_flash + (a - FLASH2_BASE); }
#else
static inline const void *fptr(uint32_t a) { return (const void *)(uintptr_t)a; }
#endif

/* ------------------------------------------------------------------ settings */
#define TNG_MAGIC 0x31474E54u                    /* "TNG1": DipStick's data at the same place is ignored */
#define CFG_ADDR  (FLASH2_BASE)
#define SLOT_ADDR(i) (FLASH2_BASE + 0x1000u + (uint32_t)(i) * 0x2000u)

config_t cfg;
#ifdef DT_FV2_REVC
const uint16_t points_list[3] = {51, 76, 101};
#else
const uint16_t points_list[3] = {51, 101, 201};
#endif

static uint32_t checksum(const void *p, uint32_t len) {
  const uint32_t *w = (const uint32_t *)p;
  uint32_t v = 0;
  for (uint32_t i = 0; i < len / 4; i++) v = ((v << 5) | (v >> 27)) + w[i];
  return v;
}

void cfg_defaults(void) {
  memset(&cfg, 0, sizeof cfg);
  cfg.magic = TNG_MAGIC;
  cfg.splash = 1;
  cfg.ham_band = 3;                              /* 40 m */
  cfg.points = 1;                                /* 101 */
  cfg.single_f = 14200000;
  static const uint32_t mf[5] = {3650000, 7100000, 14200000, 21200000, 28500000};
  memcpy(cfg.multi_f, mf, sizeof mf);
  cfg.free_f0 = 1000000; cfg.free_f1 = 30000000;
  cfg.step_idx = 2;
}
void cfg_load(void) {
  const config_t *c = (const config_t *)fptr(CFG_ADDR);
  if (c->magic == TNG_MAGIC && c->checksum == checksum(c, offsetof(config_t, checksum))) {
    uint8_t ok = c->touch_ok; int32_t t[5]; memcpy(t, c->touch, sizeof t);
    cfg = *c;
    cfg.touch_ok = ok; memcpy(cfg.touch, t, sizeof t);
  } else cfg_defaults();
  cfg.call[CALL_MAX] = 0;
}
int cfg_save(void) {
  cfg.magic = TNG_MAGIC;
  cfg.checksum = checksum(&cfg, offsetof(config_t, checksum));
  return flash2_erase(CFG_ADDR, FLASH2_SECTOR) && flash2_write(CFG_ADDR, &cfg, sizeof cfg) ? 0 : -1;
}

/* ------------------------------------------------------------------ calibration age */
/* Starts since the last calibration and the chip temperature then, in their own flash sector so
   the settings record keeps its layout. */
#define CALAGE_ADDR (FLASH2_BASE + 0x800u)
typedef struct { uint32_t magic; uint16_t starts, has_temp; int32_t temp_mv; uint32_t checksum; } calage_t;
static calage_t calage;
static void calage_save(void) {
  calage.magic = TNG_MAGIC;
  calage.checksum = checksum(&calage, offsetof(calage_t, checksum));
  if (flash2_erase(CALAGE_ADDR, FLASH2_SECTOR)) flash2_write(CALAGE_ADDR, &calage, sizeof calage);
}
void calage_boot(void) {
  const calage_t *c = (const calage_t *)fptr(CALAGE_ADDR);
  if (c->magic == TNG_MAGIC && c->checksum == checksum(c, offsetof(calage_t, checksum))) calage = *c;
  else memset(&calage, 0, sizeof calage);
  if (calage.starts < 60000) calage.starts++;
  calage_save();
}
void calage_calibrated(void) {
  calage.starts = 0;
  calage.temp_mv = rf_chip_temp_mv();
  calage.has_temp = calage.temp_mv > 0;
  calage_save();
}
int calage_starts(void) { return calage.starts; }
/* degrees since calibration (+ = warmer now); 0 when not known */
int calage_temp_delta(void) {
  if (!calage.has_temp) return 0;
  int mv = rf_chip_temp_mv();
  if (mv <= 0) return 0;
  return (int)((float)(calage.temp_mv - mv) / 4.2f + (calage.temp_mv >= mv ? 0.5f : -0.5f));
}

/* ------------------------------------------------------------------ SWR alarm */
/* Settings in their own sector, so nothing else changes layout: which modes beep (stored as "off"
   flags, so an empty record means all on) and the SWR limit (stored + 1, 0 = 3.0). */
#define PREFS_ADDR (FLASH2_BASE + 0xA000u)
typedef struct { uint32_t magic; uint8_t alarm_off[3], limit, start_off, _r[3]; uint32_t checksum; } prefs_t;
static prefs_t prefs;
const float alarm_limits[ALARM_LIMITS] = {1.5f, 2.0f, 2.5f, 3.0f};
static void prefs_save(void) {
  prefs.magic = TNG_MAGIC;
  prefs.checksum = checksum(&prefs, offsetof(prefs_t, checksum));
  if (flash2_erase(PREFS_ADDR, FLASH2_SECTOR)) flash2_write(PREFS_ADDR, &prefs, sizeof prefs);
}
void prefs_load(void) {
  const prefs_t *p = (const prefs_t *)fptr(PREFS_ADDR);
  if (p->magic == TNG_MAGIC && p->checksum == checksum(p, offsetof(prefs_t, checksum))) prefs = *p;
  else memset(&prefs, 0, sizeof prefs);
}
bool alarm_on(int mode) { return mode >= 0 && mode < 3 && !prefs.alarm_off[mode]; }
void alarm_toggle(int mode) {
  if (mode < 0 || mode > 2) return;
  prefs.alarm_off[mode] ^= 1; prefs_save();
  if (!alarm_on(mode)) alarm_stop();
}
bool start_sound_on(void) { return !prefs.start_off; }
void start_sound_toggle(void) { prefs.start_off ^= 1; prefs_save(); }
/* the start-up fanfare (EasyVNA's own): three rising notes, a short step, then a long last note
   that shimmers a little (alternating a few hertz apart) */
void start_fanfare(void) {
  static const uint16_t f[] = {
    /* pitched so the long last note sits at 2.9 kHz, where the buzzer is loudest */
    1450, 110, 0, 30,
    1936, 110, 0, 30,
    2583, 170, 0, 50,
    2302, 90, 0, 20,                   /* a short step back */
    2900, 450                          /* long, one clean tone */
  };
  alarm_play(f, (int)(sizeof f / sizeof f[0] / 2));
}
int alarm_limit_idx(void) { return prefs.limit ? (prefs.limit - 1) % ALARM_LIMITS : 0; }   /* default: from 1.5 */
float alarm_limit(void) { return alarm_limits[alarm_limit_idx()]; }
void alarm_set_limit_idx(int i) { prefs.limit = (uint8_t)(i % ALARM_LIMITS + 1); prefs_save(); }

/* the beeper: a short beep every second while the fed SWR is above the limit; higher pitch the
   worse it is. A tune (a few tones) plays once. */
typedef struct { uint16_t hz, ms; } tone_t;
static tone_t tune[24];
static int tune_n, tune_i;
static uint32_t tune_t, al_seen, al_next;
static float al_swr;
static int al_mode = -1;
static bool al_steady;                       /* the steady tone (SWR 3.0 and up) is on */
void alarm_play(const uint16_t *hz_ms, int n) {
  if (n > 24) n = 24;
  for (int i = 0; i < n; i++) { tune[i].hz = hz_ms[2 * i]; tune[i].ms = hz_ms[2 * i + 1]; }
  tune_n = n; tune_i = 0; tune_t = now_ms() + tune[0].ms;
  buzzer_tone(tune[0].hz);
}
void alarm_feed(int mode, float swr) { al_mode = mode; al_swr = swr; al_seen = now_ms(); }
void alarm_stop(void) { al_seen = 0; al_mode = -1; tune_n = 0; al_steady = false; buzzer_tone(0); }
/* leaving a screen: the SWR beeping ends, a tune (the fanfare) plays on */
void alarm_leave(void) { al_seen = 0; al_mode = -1; al_steady = false; if (!tune_n) buzzer_tone(0); }
void alarm_tick(void) {
  uint32_t now = now_ms();
  if (tune_n) {
    if ((int32_t)(now - tune_t) < 0) return;
    if (++tune_i >= tune_n) { tune_n = 0; buzzer_tone(0); al_steady = false; }
    else { buzzer_tone(tune[tune_i].hz); tune_t = now + tune[tune_i].ms; }
    return;
  }
  /* from the chosen limit: slow beeps from 1.5, faster from 2.0 and 2.5, a steady tone from 3.0;
     always 2.9 kHz, where the buzzer is loudest */
  bool live = al_mode >= 0 && alarm_on(al_mode) && now - al_seen <= 1500 && al_swr >= alarm_limit();
  bool steady = live && !(al_swr < 3.0f);
  if (steady != al_steady) { al_steady = steady; buzzer_tone(steady ? 2900 : 0); if (!steady) al_next = now; }
  if (!live || steady || (int32_t)(now - al_next) < 0) return;
  static const uint16_t t[2] = {2900, 150};
  alarm_play(t, 1);
  al_next = now + (al_swr < 2.0f ? 1500 : al_swr < 2.5f ? 800 : 400);
}

/* ------------------------------------------------------------------ time, idle */
uint32_t ms(void) { return now_ms(); }
void idle_hook(void) {
  usb_poll();
  alarm_tick();
#ifndef TNG_SIM
  REG(0x40003000) = 0xAAAA;                      /* feed the watchdog, should the bootloader have started it */
#endif
}
void sleep_ms(uint32_t t) {
  uint32_t t0 = now_ms();
  for (uint32_t turns = t * 500u + 500u; turns && now_ms() - t0 < t; turns--) { idle_hook(); spin(200); }
}
int bat_mv(void) {
  static uint32_t next; static int mv;
  uint32_t t = now_ms();
  if (!mv || (int32_t)(t - next) >= 0) { mv = bat_pin_mv() * 2; next = t + 2000; }
  return mv;
}

/* ------------------------------------------------------------------ readouts */
float g_swr(gam_t g) {
  float x = sqrtf(g.re * g.re + g.im * g.im);
  return x > 0.995f ? INFINITY : (1 + x) / (1 - x);
}
void g_z(gam_t g, float *r, float *x) {
  float dr = 1 - g.re, di = -g.im, d = dr * dr + di * di;
  if (d < 1e-12f) d = 1e-12f;
  *r = 50 * ((1 + g.re) * dr + g.im * di) / d;
  *x = 50 * (g.im * dr - (1 + g.re) * di) / d;
}
float g_rl(gam_t g) {
  float m = sqrtf(g.re * g.re + g.im * g.im);
  return m < 1e-6f ? 99.9f : -20.0f * log10f(m);
}
float g_lc(gam_t g, uint32_t f) {
  float r, x; g_z(g, &r, &x);
  float w = 2 * 3.14159265f * (float)f;
  if (x >= 0) return x / w;                     /* henry */
  return -1.0f / (w * x);                        /* farad, reported positive */
}

/* ------------------------------------------------------------------ calibration storage */
typedef struct {
  uint32_t magic;
  uint32_t f0, f1;
  uint16_t n, status;
  float e[3][POINTS_MAX][2];                     /* Ed, Es, Er */
  uint32_t checksum;
} calslot_t;
_Static_assert(sizeof(calslot_t) <= 0x2000, "a calibration fits its four sectors");

/* full range; HF (fine steps for 160 m .. 6 m); VHF/UHF (2 m, 70 cm) */
const uint32_t cal_lo[CAL_SLOTS] = {50000u, 50000u, 50000000u};
const uint32_t cal_hi[CAL_SLOTS] = {3000000000u, 60000000u, 500000000u};

static const calslot_t *slot_ptr(int i) { return (const calslot_t *)fptr(SLOT_ADDR(i)); }
bool cal_valid(int i) {
  const calslot_t *p = slot_ptr(i);
  return p->magic == TNG_MAGIC && p->checksum == checksum(p, offsetof(calslot_t, checksum)) && p->n >= 2;
}
int cal_any(void) { int m = 0; for (int i = 0; i < CAL_SLOTS; i++) if (cal_valid(i)) m |= 1 << i; return m; }

/* the calibration slot that fits a range best: the narrowest one holding it, else the full one */
static int slot_for(uint32_t f0, uint32_t f1) {
  int best = -1; uint32_t span = 0xFFFFFFFFu;
  for (int i = 0; i < CAL_SLOTS; i++) {
    if (!cal_valid(i)) continue;
    const calslot_t *p = slot_ptr(i);
    if (f0 >= p->f0 && f1 <= p->f1 && p->f1 - p->f0 < span) { best = i; span = p->f1 - p->f0; }
  }
  if (best < 0 && cal_valid(0)) best = 0;
  return best;
}
/* error terms at f, linear between the slot's own points */
static void cal_terms(const calslot_t *p, uint32_t f, float c[3][2]) {
  int n = p->n, i; float t;
  if (f <= p->f0) { i = 0; t = 0; }
  else if (f >= p->f1) { i = n - 2; t = 1; }
  else {
    uint64_t pos = (uint64_t)(f - p->f0) * (uint32_t)(n - 1);
    uint32_t span = p->f1 - p->f0;
    i = (int)(pos / span);
    t = (float)(uint32_t)(pos % span) / (float)span;
    if (i > n - 2) { i = n - 2; t = 1; }
  }
  for (int k = 0; k < 3; k++)
    for (int j = 0; j < 2; j++) c[k][j] = p->e[k][i][j] + (p->e[k][i + 1][j] - p->e[k][i][j]) * t;
}
/* S11m' = S11m - Ed;  S11a = S11m' / (Er + Es S11m') */
static gam_t apply_terms(gam_t m, float c[3][2]) {
  float mr = m.re - c[0][0], mi = m.im - c[0][1];
  float er = c[2][0] + mr * c[1][0] - mi * c[1][1];
  float ei = c[2][1] + mr * c[1][1] + mi * c[1][0];
  float sq = er * er + ei * ei;
  if (sq <= 0) return m;
  gam_t a = {(mr * er + mi * ei) / sq, (mi * er - mr * ei) / sq};
  return a;
}

/* ------------------------------------------------------------------ the receiver */
#define NSAMP_SWEEP 900u
#define CAL_AVG     3u   /* calibration: 3 readings with exactly the sweep's timing, averaged. Reference and
                            port are read one after the other, so a few hertz between the 150 kHz IF and
                            the ADC clock turn the phase by an amount that grows with the reading length;
                            with the same length in calibration and measurement it cancels out. */
/* The receiver's IF is LO - signal (the LO sits 150 kHz above), so its phase is the signal's phase
   with the sign turned: every raw reading is the complex conjugate. Calibration with the real-valued
   standards keeps that, so the finished results are conjugated back here (cj), after the error terms.
   This way calibrations made before stay valid. Without it X had the wrong sign and a cable came out
   with a negative length. */
static inline gam_t cj(gam_t g) { g.im = -g.im; return g; }
static gam_t raw_point(uint32_t f, uint32_t nsamp) {
  rf_set_freq(f);
  cf_t g;
  if (!rf_measure_s11(&g, nsamp)) { gam_t z = {0, 0}; return z; }
  gam_t r = {g.re, g.im};
  return r;
}
/* receiver check for SETUP -> INFO: raw levels, IF offset, and the scatter of 16 raw readings */
void rf_check(uint32_t f, rf_check_t *r) {
  rf_set_freq(f);
  rf_diag_t d; rf_diag(NSAMP_SWEEP, &d);
  r->ref_pp = d.ref_pp; r->dut_pp = d.dut_pp; r->if_hz = d.if_hz;
  gam_t g[16], m = {0, 0};
  for (int k = 0; k < 16; k++) { g[k] = raw_point(f, NSAMP_SWEEP); m.re += g[k].re / 16; m.im += g[k].im / 16; }
  float s = 0;
  for (int k = 0; k < 16; k++) { float a = g[k].re - m.re, b = g[k].im - m.im; s += a * a + b * b; }
  r->noise = sqrtf(s / 16);
}
gam_t measure_point(uint32_t f, int avg) {
  gam_t s = {0, 0};
  if (avg < 1) avg = 1;
  for (int k = 0; k < avg; k++) { gam_t g = raw_point(f, NSAMP_SWEEP); s.re += g.re; s.im += g.im; idle_hook(); }
  s.re /= avg; s.im /= avg;
  int sl = slot_for(f, f);
  if (sl >= 0) { float c[3][2]; cal_terms(slot_ptr(sl), f, c); s = apply_terms(s, c); }
  return cj(s);
}
void measure_block(uint32_t f0, uint32_t f1, int n, gam_t *out) {
  int sl = slot_for(f0, f1);
  for (int i = 0; i < n; i++) {
    uint32_t f = n > 1 ? f0 + (uint32_t)((uint64_t)(f1 - f0) * (uint32_t)i / (uint32_t)(n - 1)) : f0;
    gam_t g = raw_point(f, NSAMP_SWEEP);
    if (sl >= 0) { float c[3][2]; cal_terms(slot_ptr(sl), f, c); g = apply_terms(g, c); }
    out[i] = cj(g);
    idle_hook();
  }
}

/* ------------------------------------------------------------------ transmission (S21) */
/* Normalised with a THRU sweep (and, if taken, an ISOLATION sweep): S21 = (m - iso) / (thru - iso).
   Kept in its own flash area, with the range and receiver gain it was taken with. */
static float cal_raw[3][CAL_SLOTS][POINTS_MAX][2];   /* defined with the calibration below */
#define S21_ADDR (FLASH2_BASE + 0x8000u)
typedef struct {
  uint32_t magic, f0, f1;
  uint16_t n, gain, has_iso, _r;
  float thru[POINTS_MAX][2], iso[POINTS_MAX][2];
  uint32_t checksum;
} s21slot_t;
_Static_assert(sizeof(s21slot_t) <= 0x2000, "the S21 normalisation fits its sectors");
int s21_gain;
static const s21slot_t *s21p(void) { return (const s21slot_t *)fptr(S21_ADDR); }
bool s21_norm_valid(uint32_t f0, uint32_t f1) {
  const s21slot_t *p = s21p();
  if (p->magic != TNG_MAGIC || p->checksum != checksum(p, offsetof(s21slot_t, checksum)) || p->n < 2) return false;
  return p->gain == (uint16_t)s21_gain && f0 >= p->f0 && f1 <= p->f1;
}
bool s21_iso_valid(void) { return s21p()->has_iso != 0; }
static void s21_terms(uint32_t f, float t[2], float i2[2]) {
  const s21slot_t *p = s21p();
  int n = p->n, i; float u;
  if (f <= p->f0) { i = 0; u = 0; }
  else if (f >= p->f1) { i = n - 2; u = 1; }
  else {
    uint64_t pos = (uint64_t)(f - p->f0) * (uint32_t)(n - 1);
    uint32_t span = p->f1 - p->f0;
    i = (int)(pos / span); u = (float)(uint32_t)(pos % span) / (float)span;
    if (i > n - 2) { i = n - 2; u = 1; }
  }
  for (int k = 0; k < 2; k++) {
    t[k] = p->thru[i][k] + (p->thru[i + 1][k] - p->thru[i][k]) * u;
    i2[k] = p->has_iso ? p->iso[i][k] + (p->iso[i + 1][k] - p->iso[i][k]) * u : 0;
  }
}
gam_t s21_raw(uint32_t f, uint32_t nsamp) {
  rf_set_freq(f);
  cf_t g;
  gam_t r = {0, 0};
  if (rf_measure_s21(&g, nsamp, s21_gain)) { r.re = g.re; r.im = g.im; }
  return r;
}
gam_t s21_point(uint32_t f, bool norm) {
  gam_t m = s21_raw(f, NSAMP_SWEEP);
  if (!norm) return cj(m);
  float t[2], i2[2]; s21_terms(f, t, i2);
  float mr = m.re - i2[0], mi = m.im - i2[1], tr = t[0] - i2[0], ti = t[1] - i2[1], d = tr * tr + ti * ti;
  if (d <= 0) return cj(m);
  gam_t a = {(mr * tr + mi * ti) / d, (mi * tr - mr * ti) / d};
  return cj(a);
}
void measure_s21_block(uint32_t f0, uint32_t f1, int n, gam_t *out) {
  bool norm = s21_norm_valid(f0, f1);
  for (int i = 0; i < n; i++) {
    uint32_t f = n > 1 ? f0 + (uint32_t)((uint64_t)(f1 - f0) * (uint32_t)i / (uint32_t)(n - 1)) : f0;
    out[i] = s21_point(f, norm);
    idle_hook();
  }
}
/* which: 0 = THRU (starts a new normalisation over f0..f1), 1 = ISOLATION (for the stored range) */
int s21_normalise(int which, uint32_t f0, uint32_t f1, void (*progress)(int pct)) {
  /* the calibration's raw buffer is free outside a calibration: use it as the work area */
  _Static_assert(sizeof cal_raw >= sizeof(s21slot_t), "room for the S21 work area");
  s21slot_t *wp = (s21slot_t *)(void *)cal_raw;
#define w (*wp)
  if (which == 0) { memset(&w, 0, sizeof w); w.f0 = f0; w.f1 = f1; w.n = POINTS_MAX; w.gain = (uint16_t)s21_gain; }
  else { if (s21p()->magic != TNG_MAGIC) return -1; memcpy(&w, s21p(), sizeof w); }
  for (int i = 0; i < w.n; i++) {
    uint32_t f = w.f0 + (uint32_t)((uint64_t)(w.f1 - w.f0) * (uint32_t)i / (uint32_t)(w.n - 1));
    gam_t s = {0, 0};
    for (unsigned k = 0; k < CAL_AVG; k++) { gam_t g = s21_raw(f, NSAMP_SWEEP); s.re += g.re / CAL_AVG; s.im += g.im / CAL_AVG; }
    if (which == 0) { w.thru[i][0] = s.re; w.thru[i][1] = s.im; } else { w.iso[i][0] = s.re; w.iso[i][1] = s.im; }
    if (progress && (i % 10) == 0) progress(i * 100 / w.n);
    idle_hook();
  }
  if (which == 1) w.has_iso = 1;
  w.magic = TNG_MAGIC;
  w.checksum = checksum(&w, offsetof(s21slot_t, checksum));
  return flash2_erase(S21_ADDR, 0x2000) && flash2_write(S21_ADDR, &w, sizeof w) ? 0 : -1;
#undef w
}
uint32_t s21_norm_f0(void) { return s21p()->f0; }
uint32_t s21_norm_f1(void) { return s21p()->f1; }

/* ------------------------------------------------------------------ sweeping */
gam_t sw_g[POINTS_MAX];
uint32_t sw_f0 = 1000000, sw_f1 = 30000000;
int sw_n = 101;
static int sw_i, sw_count, sw_slot = -1;
static bool sw_paused;
static float sw_alpha = 1;                       /* weight of a new reading: 1 = no smoothing */
void sweep_smooth(float a) { sw_alpha = a > 0 && a <= 1 ? a : 1; }
static uint32_t sw_t0, sw_dt = 1000;

void sweep_set(uint32_t f0, uint32_t f1, int n) {
  if (f0 < FREQ_MIN) f0 = FREQ_MIN;
  if (f1 > FREQ_MAX) f1 = FREQ_MAX;
  if (f1 < f0) { uint32_t t = f0; f0 = f1; f1 = t; }
  if (n < 2) n = 2;
  if (n > POINTS_MAX) n = POINTS_MAX;
  sw_f0 = f0; sw_f1 = f1; sw_n = n;
  sw_i = 0; sw_count = 0;
  sw_slot = slot_for(f0, f1);
  sw_t0 = now_ms();
}
uint32_t sweep_freq(int i) {
  return sw_n > 1 ? sw_f0 + (uint32_t)((uint64_t)(sw_f1 - sw_f0) * (uint32_t)i / (uint32_t)(sw_n - 1)) : sw_f0;
}
int sweep_step(void) {
  if (sw_paused) return 0;
  uint32_t f = sweep_freq(sw_i);
  gam_t g = raw_point(f, NSAMP_SWEEP);
  if (sw_slot >= 0) {
    const calslot_t *p = slot_ptr(sw_slot);
    float c[3][2];
    if (p->f0 == sw_f0 && p->f1 == sw_f1 && p->n == sw_n) memcpy(c, (float[3][2]){{p->e[0][sw_i][0], p->e[0][sw_i][1]},
        {p->e[1][sw_i][0], p->e[1][sw_i][1]}, {p->e[2][sw_i][0], p->e[2][sw_i][1]}}, sizeof c);
    else cal_terms(p, f, c);
    g = apply_terms(g, c);
  }
  g = cj(g);
  if (sw_count > 0 && sw_alpha < 1) {             /* average over the sweeps: calmer numbers and curves */
    sw_g[sw_i].re += (g.re - sw_g[sw_i].re) * sw_alpha;
    sw_g[sw_i].im += (g.im - sw_g[sw_i].im) * sw_alpha;
  } else sw_g[sw_i] = g;
  if (++sw_i >= sw_n) {
    sw_i = 0; sw_count++;
    uint32_t t = now_ms(); sw_dt = t - sw_t0; sw_t0 = t;
    return 1;
  }
  return 0;
}
int sweep_done_count(void) { return sw_count; }
bool sweep_cal_applied(void) { return sw_slot >= 0; }
float sweep_rate(void) { return sw_dt ? 1000.0f / (float)sw_dt : 0; }
void sweep_pause(bool p) { sw_paused = p; }
bool sweep_paused(void) { return sw_paused; }

/* ------------------------------------------------------------------ calibration wizard */
/* raw readings of the three standards in each range, kept until cal_finish */
static float cal_raw[3][CAL_SLOTS][POINTS_MAX][2];
static uint8_t cal_got;
void cal_reset_wizard(void) { cal_got = 0; }
bool cal_have(int std) { return (cal_got >> std) & 1; }

void cal_measure(int std, void (*progress)(int pct)) {
  int total = CAL_SLOTS * POINTS_MAX, done = 0;
  for (int s = 0; s < CAL_SLOTS; s++)
    for (int i = 0; i < POINTS_MAX; i++) {
      uint32_t f = cal_lo[s] + (uint32_t)((uint64_t)(cal_hi[s] - cal_lo[s]) * (uint32_t)i / (POINTS_MAX - 1));
      gam_t g = {0, 0};
      for (unsigned k = 0; k < CAL_AVG; k++) { gam_t r = raw_point(f, NSAMP_SWEEP); g.re += r.re / CAL_AVG; g.im += r.im / CAL_AVG; }
      cal_raw[std][s][i][0] = g.re; cal_raw[std][s][i][1] = g.im;
      idle_hook();
      if (progress && (++done % 20) == 0) progress(done * 100 / total);
    }
  cal_got |= (uint8_t)(1 << std);
  if (progress) progress(100);
}

/* Ed = load;  Es = (o' + s') / (o' - s');  Er = -(1 + Es) s'   with x' = x - Ed  (open = +1, short = -1) */
static calslot_t work;
int cal_finish(void) {
  int err = 0;
  for (int s = 0; s < CAL_SLOTS; s++) {
    memset(&work, 0, sizeof work);
    work.magic = TNG_MAGIC; work.f0 = cal_lo[s]; work.f1 = cal_hi[s]; work.n = POINTS_MAX;
    work.status = cal_got;
    for (int i = 0; i < POINTS_MAX; i++) {
      float edr = 0, edi = 0;
      if (cal_have(STD_LOAD)) { edr = cal_raw[STD_LOAD][s][i][0]; edi = cal_raw[STD_LOAD][s][i][1]; }
      float esr = 0, esi = 0, err_r = 1, err_i = 0;
      bool o = cal_have(STD_OPEN), sh = cal_have(STD_SHORT);
      float or_ = cal_raw[STD_OPEN][s][i][0] - edr, oi = cal_raw[STD_OPEN][s][i][1] - edi;
      float sr = cal_raw[STD_SHORT][s][i][0] - edr, si = cal_raw[STD_SHORT][s][i][1] - edi;
      if (o && sh) {
        float nr = sr + or_, ni = si + oi, dr = or_ - sr, di = oi - si, d = dr * dr + di * di;
        if (d <= 0) d = 1e-12f;
        esr = (nr * dr + ni * di) / d; esi = (ni * dr - nr * di) / d;
        float ar = 1 + esr, ai = esi;            /* (1 + Es) */
        err_r = -(ar * sr - ai * si); err_i = -(ar * si + ai * sr);
      } else if (sh) { err_r = -sr; err_i = -si; }
      else if (o) { err_r = or_; err_i = oi; }
      work.e[0][i][0] = edr;  work.e[0][i][1] = edi;
      work.e[1][i][0] = esr;  work.e[1][i][1] = esi;
      work.e[2][i][0] = err_r; work.e[2][i][1] = err_i;
    }
    work.checksum = checksum(&work, offsetof(calslot_t, checksum));
    if (!(flash2_erase(SLOT_ADDR(s), 0x2000) && flash2_write(SLOT_ADDR(s), &work, sizeof work))) err = -1;
  }
  sw_slot = slot_for(sw_f0, sw_f1);
  if (!err) calage_calibrated();
  return err;
}

/* ------------------------------------------------------------------ keys and touch */
static bool flip;
void input_set_flip(int on) { flip = on != 0; }

#define TC_X0 60
#define TC_X1 420
#define TC_Y0 150
#define TC_Y1 650
static bool touch_map(int rx, int ry, int *x, int *y) {
  if (!cfg.touch_ok || !cfg.touch[2] || !cfg.touch[4]) return false;
  int a = cfg.touch[0] ? ry : rx, b = cfg.touch[0] ? rx : ry;
  int px = TC_X0 + (a - cfg.touch[1]) * (TC_X1 - TC_X0) / cfg.touch[2];
  int py = TC_Y0 + (b - cfg.touch[3]) * (TC_Y1 - TC_Y0) / cfg.touch[4];
  if (flip) { px = LCD_W - 1 - px; py = LCD_H - 1 - py; }
  *x = px; *y = py;
  return true;
}
bool touch_pressed(int *x, int *y) {
  int rx, ry;
  if (!touch_raw(&rx, &ry)) return false;
  return touch_map(rx, ry, x, y);
}

static int keys_now(void) {
  int b = buttons();
  if (flip) b = (b & BTN_MID) | (b & BTN_LEFT ? BTN_RIGHT : 0) | (b & BTN_RIGHT ? BTN_LEFT : 0);
  return b;
}
static int last_keys, t_down, t_x, t_y, t_hold_sent, mid_long_sent;
static uint32_t key_ts, mid_t0, t_t0;
void input_init(void) { last_keys = keys_now(); key_ts = now_ms(); }

/* events from the USB remote control (etap / ekey), handed out before the real ones */
static event_t inj[8];
static int inj_h, inj_t;
static uint32_t inj_due;                          /* the next one is not given out before this time */
void input_inject(int type, int x, int y, uint32_t held_ms) {
  int nh = (inj_h + 1) % 8;
  if (nh == inj_t) return;
  inj[inj_h].type = type; inj[inj_h].x = x; inj[inj_h].y = y; inj[inj_h].held_ms = held_ms;
  inj_h = nh;
}
event_t input_poll(void) {
  event_t e = {EV_NONE, 0, 0, 0};
  uint32_t now = now_ms();
  idle_hook();
  if (inj_t != inj_h && (int32_t)(now - inj_due) >= 0) {
    e = inj[inj_t]; inj_t = (inj_t + 1) % 8;
    /* a remote press is held as long as the mouse button was: DOWN carries that time; a hold
       (2 s, for the favourite tile) comes as its own event after 2 s */
    if (e.type == EV_TOUCH_DOWN) { inj_due = now + (e.held_ms > 2000 ? 2000 : e.held_ms); e.held_ms = 0; }
    else if (e.type == EV_TOUCH_HOLD) inj_due = now + 200;
    return e;
  }
  /* keys: 20 ms debounce; middle key long (0.6 s) is its own event */
  if (now - key_ts >= 20) {
    int k = keys_now(), down = k & ~last_keys, up = last_keys & ~k;
    if (k != last_keys) key_ts = now;
    last_keys = k;
    if (down & BTN_MID) { mid_t0 = now; mid_long_sent = 0; }
    if ((k & BTN_MID) && !mid_long_sent && now - mid_t0 >= 600) { mid_long_sent = 1; e.type = EV_KEY_MID_LONG; return e; }
    if ((up & BTN_MID) && !mid_long_sent) { e.type = EV_KEY_MID; return e; }
    if (down & BTN_LEFT) { e.type = EV_KEY_LEFT; return e; }
    if (down & BTN_RIGHT) { e.type = EV_KEY_RIGHT; return e; }
  }
  /* touch: two readings that agree make a press; hold 2 s once */
  int x, y;
  bool p = touch_pressed(&x, &y);
  if (p && !t_down) {
    int x2, y2;
    spin(150000);
    if (!touch_pressed(&x2, &y2) || abs(x2 - x) > 24 || abs(y2 - y) > 24) return e;
    t_down = 1; t_x = x; t_y = y; t_t0 = now; t_hold_sent = 0;
    e.type = EV_TOUCH_DOWN; e.x = x; e.y = y;
    return e;
  }
  if (p && t_down) {
    t_x = x; t_y = y;
    if (!t_hold_sent && now - t_t0 >= 2000) { t_hold_sent = 1; e.type = EV_TOUCH_HOLD; e.x = x; e.y = y; e.held_ms = now - t_t0; return e; }
    return e;
  }
  if (!p && t_down) {
    t_down = 0;
    e.type = EV_TOUCH_UP; e.x = t_x; e.y = t_y; e.held_ms = now - t_t0;
    if (t_hold_sent) e.held_ms = 0xFFFFFFFFu;    /* the hold was already used */
    return e;
  }
  return e;
}

/* the three-target touch calibration (taken from DipStick, drawn in the LCARS colours) */
#include "gfx.h"
static void cross(int x, int y, uint16_t c) { fill(x - 24, y - 2, 49, 5, c); fill(x - 2, y - 24, 5, 49, c); }
void touch_calibrate(void) {
  static const int16_t tx[3] = {TC_X0, TC_X1, TC_X0}, ty[3] = {TC_Y0, TC_Y0, TC_Y1};
  int raw[3][2];
  /* targets are in panel pixels: draw unflipped */
  lcd_set_flip(0);
  fill(0, 0, LCD_W, LCD_H, RGB(0, 0, 0));
  uint16_t org = RGB(0xFF, 0x8A, 0x00), blu = RGB(0x4D, 0x8B, 0xFF), yel = RGB(0xFF, 0xC4, 0x14);
  gfx_text(LCD_W / 2, 300, &f_34, 3, org, 0, AL_CENTER, "TOUCH CALIBRATION");
  gfx_text(LCD_W / 2, 350, &f_20, 1, blu, 0, AL_CENTER, "TOUCH THE CENTRE OF EACH YELLOW CROSS");
  gfx_text(LCD_W / 2, 378, &f_20, 1, blu, 0, AL_CENTER, "WITH A FINGERNAIL OR STYLUS");
  gfx_text(LCD_W / 2, 430, &f_20, 1, RGB(0xFF, 0xB4, 0x63), 0, AL_CENTER, "ANY KEY: SKIP");
  while (buttons()) sleep_ms(10);
  { int rx, ry; while (touch_raw(&rx, &ry) && !buttons()) sleep_ms(10); sleep_ms(150); }
  for (int s = 0; s < 3; s++) {
    cross(tx[s], ty[s], yel);
    int held = 0, x = 0, y = 0;
    while (held < 8) {
      if (buttons()) { while (buttons()) sleep_ms(10); goto out; }
      int rx, ry;
      if (touch_raw(&rx, &ry)) {
        if (held && (abs(rx - x) > 120 || abs(ry - y) > 120)) held = 0;
        x = rx; y = ry; held++;
      } else held = 0;
      sleep_ms(8);
    }
    raw[s][0] = x; raw[s][1] = y;
    cross(tx[s], ty[s], RGB(40, 220, 90));
    int rx, ry;
    while (touch_raw(&rx, &ry)) sleep_ms(10);
    sleep_ms(150);
  }
  {
    int swap = abs(raw[1][0] - raw[0][0]) < abs(raw[1][1] - raw[0][1]);
    int ux = swap ? 1 : 0, uy = swap ? 0 : 1;
    int bx = raw[1][ux] - raw[0][ux], by = raw[2][uy] - raw[0][uy];
    if (abs(bx) > 400 && abs(by) > 400) {
      cfg.touch[0] = swap; cfg.touch[1] = raw[0][ux]; cfg.touch[2] = bx;
      cfg.touch[3] = raw[0][uy]; cfg.touch[4] = by;
      cfg.touch_ok = 1;
      cfg_save();
    }
  }
out:
  lcd_set_flip(cfg.flip);
  last_keys = keys_now();
  key_ts = now_ms();
}

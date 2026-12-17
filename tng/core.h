/*
 * EasyVNA-TNG: settings, calibration, sweeping, keys and touch.
 * GPL v3 or later.
 */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "board/hw.h"
#include "board/rf.h"

#define TNG_VERSION "0.4.9"
#define TNG_VERSION_SHORT "V " TNG_VERSION

#define FREQ_MIN 50000u
#define FREQ_MAX 3000000000u
#ifdef DT_FV2_REVC
#define POINTS_MAX 101                   /* Rev.C has 64 KB of RAM */
#else
#define POINTS_MAX 201
#endif

/* ---- settings ---- */
enum { FAV_NONE = 0, FAV_SINGLE, FAV_MULTI, FAV_HAM, FAV_FREE, FAV_CAL, FAV_ASSIST };
#define CALL_MAX 10
typedef struct {
  uint32_t magic;
  uint8_t  theme, flip, splash, call_mode;      /* call_mode: 0 ham callsign, 1 CB skip */
  char     call[CALL_MAX + 2];                   /* empty: nothing entered yet */
  uint8_t  fav, fav_param, ham_band, points;     /* points: index into points_list */
  uint8_t  free_view, multi_sel, step_idx, region;   /* region: IARU 1..3, 0 = not asked yet */
  uint32_t single_f;
  uint32_t multi_f[5];
  uint32_t free_f0, free_f1;
  uint8_t  touch_ok, swr_view, multi_vhf, cable_vf;              /* SWR in HAM and SINGLE: 0 digits, 1 needle meter, 2 bar */
  int32_t  touch[5];
  uint32_t checksum;
} config_t;
extern config_t cfg;
void cfg_defaults(void);
/* calibration age: starts since the last calibration, and the temperature change since then */
void calage_boot(void);
void calage_calibrated(void);
int  calage_starts(void);
/* SWR alarm: modes 0 SINGLE, 1 HAM, 2 ASSIST */
#define ALARM_LIMITS 4
extern const float alarm_limits[ALARM_LIMITS];
void prefs_load(void);
bool alarm_on(int mode);
void alarm_toggle(int mode);
int  alarm_limit_idx(void);
float alarm_limit(void);
void alarm_set_limit_idx(int i);
void alarm_feed(int mode, float swr);   /* call with every new reading; beeps while above the limit */
void alarm_play(const uint16_t *hz_ms, int n);   /* n tones: hz, ms pairs (hz 0 = pause) */
void alarm_stop(void);
void alarm_leave(void);
void alarm_tick(void);
bool start_sound_on(void);
void start_sound_toggle(void);
void start_fanfare(void);
int  calage_temp_delta(void);                    /* degrees C, + = warmer now; 0 when not known */
#define CALAGE_STARTS 10                         /* remind from this many starts on */
#define CALAGE_DEG    10                         /* or after this much temperature change */
void cfg_load(void);
int  cfg_save(void);
extern const uint16_t points_list[3];

/* ---- calibration: three ranges, measured together by the wizard ---- */
#define CAL_SLOTS 3
extern const uint32_t cal_lo[CAL_SLOTS], cal_hi[CAL_SLOTS];
enum { STD_OPEN = 0, STD_SHORT, STD_LOAD };
bool cal_valid(int slot);
int  cal_any(void);                              /* bit mask of slots holding a calibration */
/* wizard: measure one standard in every range (blocks for a few seconds; progress 0..100 via cb) */
void cal_measure(int std, void (*progress)(int pct));
bool cal_have(int std);
int  cal_finish(void);                           /* computes error terms, saves; 0 = ok */
void cal_reset_wizard(void);

/* ---- sweeping ---- */
typedef struct { float re, im; } gam_t;
extern gam_t sw_g[POINTS_MAX];
extern uint32_t sw_f0, sw_f1;
extern int sw_n;
void sweep_set(uint32_t f0, uint32_t f1, int n);  /* starts a new sweep over this range */
uint32_t sweep_freq(int i);
/* measures the next point; returns 1 when that completed a sweep */
int  sweep_step(void);
int  sweep_done_count(void);                     /* completed sweeps since sweep_set */
bool sweep_cal_applied(void);
float sweep_rate(void);                          /* sweeps per second, last sweep */
void sweep_smooth(float a);                     /* 0 < a <= 1: weight of each new sweep */
typedef struct { int ref_pp, dut_pp; float if_hz, noise; } rf_check_t;
void rf_check(uint32_t f, rf_check_t *r);
void sweep_pause(bool p);
bool sweep_paused(void);
/* one frequency, averaged; uses the calibration */
gam_t measure_point(uint32_t f, int avg);
void measure_block(uint32_t f0, uint32_t f1, int n, gam_t *out);   /* for USB scans */
/* transmission, port 1 -> port 2 */
extern int s21_gain;                             /* receiver gain for port 2, 0..3 */
gam_t s21_raw(uint32_t f, uint32_t nsamp);
gam_t s21_point(uint32_t f, bool norm);
void measure_s21_block(uint32_t f0, uint32_t f1, int n, gam_t *out);
bool s21_norm_valid(uint32_t f0, uint32_t f1);   /* a THRU for this range and gain is stored */
bool s21_iso_valid(void);
int  s21_normalise(int which, uint32_t f0, uint32_t f1, void (*progress)(int pct));   /* 0 THRU, 1 ISOLATION */
uint32_t s21_norm_f0(void);
uint32_t s21_norm_f1(void);

/* ---- readouts from a reflection coefficient ---- */
float g_swr(gam_t g);
void  g_z(gam_t g, float *r, float *x);
float g_rl(gam_t g);                             /* return loss, dB (positive) */
/* series L (H, x > 0) or C (F, x < 0) at f */
float g_lc(gam_t g, uint32_t f);

/* ---- keys and touch ---- */
enum { EV_NONE = 0, EV_KEY_LEFT, EV_KEY_RIGHT, EV_KEY_MID, EV_KEY_MID_LONG,
       EV_TOUCH_DOWN, EV_TOUCH_UP, EV_TOUCH_HOLD };
typedef struct { int type, x, y; uint32_t held_ms; } event_t;
void input_init(void);
event_t input_poll(void);                        /* one event, or EV_NONE */
void input_inject(int type, int x, int y, uint32_t held_ms);   /* a key or touch from the USB remote control */
bool touch_pressed(int *x, int *y);              /* current position, screen pixels (after flip) */
void touch_calibrate(void);                      /* full-screen three-target routine */
void input_set_flip(int on);
int  bat_mv(void);
uint32_t ms(void);
void sleep_ms(uint32_t t);                       /* keeps USB served */
void idle_hook(void);                            /* USB and other background work */

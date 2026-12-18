// Host simulator shim for EasyVNA stick_ui.c
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <math.h>
#ifndef SIM_H4
#define LCD_WIDTH 320
#define LCD_HEIGHT 240
#define _USE_FONT_ 1
#define SPI_BUFFER_SIZE 2048
#define SWEEP_POINTS_MAX 101
#else
#define LCD_WIDTH 480
#define LCD_HEIGHT 320
#define _USE_FONT_ 2
#define SPI_BUFFER_SIZE 2048
#define SWEEP_POINTS_MAX 401
#endif
#define SWEEP_POINTS_MIN 21
#define POINTS_COUNT_DEFAULT SWEEP_POINTS_MAX
#define FREQUENCY_MIN 600
#define FREQUENCY_MAX 2700000000U
typedef uint32_t freq_t;
typedef uint16_t pixel_t;
typedef uint32_t systime_t;
#define RGB565(r,g,b) ((((r)&0xf8)<<8)|(((g)&0xfc)<<3)|((b)>>3))
extern pixel_t spi_buffer[SPI_BUFFER_SIZE];
extern const uint8_t x6x10_bits[], x7x11b_bits[];
#if _USE_FONT_ == 1
#define FONT_START_CHAR 0x16
#define FONT_WIDTH 6
#define FONT_GET_HEIGHT 10
#define FONT_GET_DATA(ch) (&x6x10_bits[(ch-FONT_START_CHAR)*FONT_GET_HEIGHT])
#define FONT_GET_WIDTH(ch) (8-(x6x10_bits[(ch-FONT_START_CHAR)*FONT_GET_HEIGHT]&0x7))
#else
#define FONT_START_CHAR 0x16
#define FONT_WIDTH 7
#define FONT_GET_HEIGHT 11
#define FONT_GET_DATA(ch) (&x7x11b_bits[(ch-FONT_START_CHAR)*FONT_GET_HEIGHT])
#define FONT_GET_WIDTH(ch) (8-(x7x11b_bits[(ch-FONT_START_CHAR)*FONT_GET_HEIGHT]&7))
#endif
#define S_DELTA "\x17"
#define S_SARROW "\x18"
#define S_INFINITY "\x19"
#define S_LARROW "\x1A"
#define S_RARROW "\x1B"
#define S_PI "\x1C"
#define S_MICRO "\x1D"
#define S_OHM "\x1E"
#define S_DEGREE "\x1F"
#define S_HENRY "H"
#define S_FARAD "F"
#define VNA_PI 3.14159265358979323846f
#define vna_sqrtf sqrtf
#define vna_fabsf fabsf
#define vna_log10f_x_10(x) (10.0f*log10f(x))
#define vna_atan2f_deg(y,x) (atan2f(y,x)*(180.0f/VNA_PI))
enum {ST_START=0, ST_STOP, ST_CENTER, ST_SPAN, ST_CW};
#ifndef SIM_H4
#define FFT_SIZE 256
#else
#define FFT_SIZE 512
#endif
#define SPEED_OF_LIGHT 299792458
#define DOMAIN_MODE (1<<0)
#define DOMAIN_TIME (1<<0)
#define TD_FUNC (3<<1)
#define TD_FUNC_BANDPASS (0<<1)
#define TD_WINDOW (3<<3)
#define TD_WINDOW_NORMAL (0<<3)
extern uint16_t props_mode;
extern uint8_t velocity_factor;
#define SWEEP_ENABLE 1
#define SWEEP_ONCE 2
extern uint8_t sweep_mode;
extern uint16_t sweep_points;
extern float measured[2][SWEEP_POINTS_MAX][2];
freq_t get_sweep_frequency(int t);
freq_t getFrequency(uint16_t i);
void set_sweep_points(uint16_t p);
void set_sweep_frequency(int t, freq_t f);
#define CALSTAT_APPLY (1<<8)
extern uint16_t cal_status;
int16_t adc_vbat_read(void);
struct {uint32_t _vna_mode; uint16_t _bandwidth; int16_t _touch_cal[4]; uint8_t _reserved[3];} extern config;
#define CALIBRATION_OFFSET 16
#define VNA_MODE_FLIP_DISPLAY 3
#define VNA_MODE(i) (config._vna_mode&(1<<(i)))
void lcd_set_rotation(uint8_t r);
void lcd_set_flip(bool f);
int config_save(void);
void lcd_bulk(int x,int y,int w,int h);
int plot_printf(char *s, int n, const char *fmt, ...);
systime_t chVTGetSystemTimeX(void);
void chThdSleepMilliseconds(int ms);
#define CAL_LOAD 0
#define CAL_OPEN 1
#define CAL_SHORT 2
#define CAL_THRU 3
#define CALSTAT_LOAD (1<<0)
#define CALSTAT_OPEN (1<<1)
#define CALSTAT_SHORT (1<<2)
#define CALSTAT_THRU (1<<3)
#define CALSTAT_ENHANCED_RESPONSE (1<<10)
#define SAVEAREA_MAX 3
#define NO_SAVE_SLOT ((uint16_t)(-1))
typedef struct {freq_t _cal_frequency0, _cal_frequency1;} properties_t;
const properties_t *get_properties(uint32_t id);
int caldata_save(uint32_t id);
int caldata_recall(uint32_t id);
void cal_collect(uint16_t t);
void cal_done(void);
extern uint16_t lastsaveid;
extern freq_t cal_frequency0, cal_frequency1;
#define BANDWIDTH_1000 7
#define BANDWIDTH_333 23
#define BANDWIDTH_100 79
#define BANDWIDTH_30 255
void set_bandwidth(uint16_t b);
uint32_t get_bandwidth_frequency(uint16_t b);
void ui_touch_cal_exec(void);
bool lcd_is_st7789(void);
#define VNA_MODE_STICK_TOUCH 15
#define BOARD_NAME "NanoVNA-H"
#define __USE_RTC__
#define rtc_get_tr_bcd() 0x00203500u
#define rtc_get_dr_bcd() 0x00261214u
void rtc_set_time(uint32_t dr, uint32_t tr);
#define __STICK_UI__

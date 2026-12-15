/*
 * EasyVNA - RigExpert Stick Pro style user interface for the NanoVNA
 * Copyright (c) 2026, AlpineRadioWaves
 *
 * This is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3, or (at your option)
 * any later version.
 *
 * The software is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * This file is included from ui.c (it uses the static input helpers there).
 *
 * Display: portrait, drawn in horizontal bands into spi_buffer (no frame buffer
 * needed, no flicker). Rotation 90 or 270 degree (VNA_MODE_FLIP_DISPLAY).
 *
 * Input mapping (Stick Pro key -> NanoVNA):
 *   <  >   jog left / right
 *   OK     jog push (short)
 *   BACK   jog push (long)
 *   - +    touch left / right part of the screen
 *   OK     touch center of the screen
 */

#ifdef __STICK_UI__

//==============================================================================
//                               Geometry / colors
//==============================================================================
#define SW            LCD_HEIGHT                 // portrait width  (240 / 320)
#define SH            LCD_WIDTH                  // portrait height (320 / 480)
#define SBAND_H       (SPI_BUFFER_SIZE / SW)     // lines rendered at once
#define SC(v)         ((v) * SW / 240)           // scale 240 px design to display

// Text sizes (x scale, y scale) of the system font
#if SW <= 240
#define T_SMALL       2, 2
#define T_MED         2, 3
#define T_BIG         3, 4
#define T_HUGE        5, 7
#else
#define T_SMALL       2, 2
#define T_MED         3, 3
#define T_BIG         3, 5
#define T_HUGE        5, 8
#endif

// Color themes (selected in Config, stored in config._vna_mode bits 12..13)
enum {CI_BG = 0, CI_FG, CI_TEXT, CI_GRID, CI_DIM, CI_SEL, CI_MARK, CI_LOW, CI_OK, CI_COUNT};
#define THEME_COUNT   4
#define THEME_SHIFT   12
#define THEME_MASK    (3 << THEME_SHIFT)
static const char * const s_theme_name[THEME_COUNT] = {"Orange", "Black/White", "White/Black", "Green"};
static const pixel_t s_themes[THEME_COUNT][CI_COUNT] = {
  // background         values / lines         labels                 grid                   out of band            selected               min marker             warning                good
  {RGB565(  0,  0,  0), RGB565(255,135, 10), RGB565(255,255,255), RGB565( 80, 80, 80), RGB565( 80, 30,  0), RGB565(135, 58,  0), RGB565(255, 64, 64), RGB565(255,  0,  0), RGB565(  0,220,  0)},
  {RGB565(255,255,255), RGB565(  0,  0,  0), RGB565( 70, 70, 70), RGB565(190,190,190), RGB565(225,225,225), RGB565(200,200,200), RGB565(220,  0,  0), RGB565(220,  0,  0), RGB565(  0,150,  0)},
  {RGB565(  0,  0,  0), RGB565(255,255,255), RGB565(190,190,190), RGB565( 80, 80, 80), RGB565( 50, 50, 50), RGB565( 90, 90, 90), RGB565(255, 64, 64), RGB565(255,  0,  0), RGB565(  0,220,  0)},
  {RGB565(  0,  0,  0), RGB565(160,255,  0), RGB565(255,255,255), RGB565( 80, 80, 80), RGB565( 40, 60,  0), RGB565( 60,100,  0), RGB565(255, 80, 80), RGB565(255,  0,  0), RGB565(  0,200,255)},
};
static pixel_t s_col[CI_COUNT];

#define C_BG          s_col[CI_BG]
#define C_FG          s_col[CI_FG]
#define C_WHITE       s_col[CI_TEXT]                // secondary text, symbols
#define C_GRID        s_col[CI_GRID]
#define C_DIM         s_col[CI_DIM]                 // out of band stripes
#define C_SEL         s_col[CI_SEL]                 // selected tile / row
#define C_MARK        s_col[CI_MARK]                // minimum marker
#define C_LOW         s_col[CI_LOW]                 // battery low / warnings
#define C_OK          s_col[CI_OK]                  // good result

static int  s_theme(void) {return (config._vna_mode & THEME_MASK) >> THEME_SHIFT;}
static void s_theme_apply(void) {memcpy(s_col, s_themes[s_theme()], sizeof s_col);}

// Special glyphs inside strings (drawn as vectors)
#define G_MIN         "\x01"                     // "^" minimum sign
#define G_PM          "\x02"                     // "+-"
#define G_LARR        "\x03"                     // left triangle
#define G_RARR        "\x04"                     // right triangle
#define G_AT          "\x05"                     // "@"

// Calibration range used when calibration is started from EasyVNA
#define EASYVNA_VERSION     "0.6.2"
#define STICK_CAL_START     50000U

uint8_t stick_ui_active = 1;

//==============================================================================
//                           Band renderer primitives
//==============================================================================
static volatile uint16_t s_frame;               // counts screen updates (USB "ecap")
uint16_t stick_frame(void) {return s_frame;}

static int16_t band_y0, band_y1;                 // current band [y0, y1)

static inline void s_px(int x, int y, pixel_t c) {
  if ((uint32_t)x < SW && y >= band_y0 && y < band_y1)
    spi_buffer[(y - band_y0) * SW + x] = c;
}

static void s_fill(int x, int y, int w, int h, pixel_t c) {
  int y0 = y < band_y0 ? band_y0 : y;
  int y1 = y + h > band_y1 ? band_y1 : y + h;
  int x0 = x < 0 ? 0 : x;
  int x1 = x + w > SW ? SW : x + w;
  if (x0 >= x1 || y0 >= y1) return;
  for (int yy = y0; yy < y1; yy++) {
    pixel_t *p = &spi_buffer[(yy - band_y0) * SW + x0];
    for (int xx = x0; xx < x1; xx++) *p++ = c;
  }
}

static void s_rect(int x, int y, int w, int h, int t, pixel_t c) {
  s_fill(x, y, w, t, c);
  s_fill(x, y + h - t, w, t, c);
  s_fill(x, y, t, h, c);
  s_fill(x + w - t, y, t, h, c);
}

// Line with thickness t (square pen)
static void s_line(int x0, int y0, int x1, int y1, int t, pixel_t c) {
  int miny = (y0 < y1 ? y0 : y1) - t, maxy = (y0 > y1 ? y0 : y1) + t;
  if (maxy < band_y0 || miny >= band_y1) return;   // fast reject
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
  int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
  int err = dx + dy, o = t / 2;
  while (1) {
    if (t == 1) s_px(x0, y0, c); else s_fill(x0 - o, y0 - o, t, t, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) {err += dy; x0 += sx;}
    if (e2 <= dx) {err += dx; y0 += sy;}
  }
}

static void s_dashed_vline(int x, int y0, int y1, int t, pixel_t c) {
  for (int y = y0; y < y1; y += 10)
    s_fill(x - t / 2, y, t, (y + 6 > y1 ? y1 - y : 6), c);
}

// Filled polygon (scanline, even-odd), n <= 10
static void s_poly(const int16_t *xy, int n, pixel_t c) {
  int miny = 32767, maxy = -32768;
  for (int i = 0; i < n; i++) {
    if (xy[2*i+1] < miny) miny = xy[2*i+1];
    if (xy[2*i+1] > maxy) maxy = xy[2*i+1];
  }
  if (miny < band_y0) miny = band_y0;
  if (maxy >= band_y1) maxy = band_y1 - 1;
  for (int y = miny; y <= maxy; y++) {
    int16_t xs[10]; int k = 0;
    for (int i = 0, j = n - 1; i < n; j = i++) {
      int yi = xy[2*i+1], yj = xy[2*j+1];
      if ((yi > y) != (yj > y))
        xs[k++] = xy[2*i] + (y - yi) * (xy[2*j] - xy[2*i]) / (yj - yi);
    }
    for (int a = 1; a < k; a++)            // insertion sort
      for (int b = a; b > 0 && xs[b-1] > xs[b]; b--) {int16_t t = xs[b]; xs[b] = xs[b-1]; xs[b-1] = t;}
    for (int a = 0; a + 1 < k; a += 2)
      s_fill(xs[a], y, xs[a+1] - xs[a] + 1, 1, c);
  }
}

static void s_triangle(int x, int y, int w, int h, bool right, pixel_t c) {
  int16_t p[6] = {
    right ? x : x + w, y,
    right ? x : x + w, y + h,
    right ? x + w : x, y + h / 2
  };
  s_poly(p, 3, c);
}

//------------------------------------------------------------------------------
// Text: system font scaled with independent x / y factors (tall LCD look)
//------------------------------------------------------------------------------
static int s_char_w(uint8_t ch, int sx, int sy) {
  (void)sy;
  if (ch < FONT_START_CHAR) return (FONT_WIDTH + 1) * sx;
  return FONT_GET_WIDTH(ch) * sx;
}

static int s_text_w(const char *s, int sx, int sy) {
  (void)sy;
  int w = 0;
  while (*s) w += s_char_w(*s++, sx, sy);
  return w;
}

static int s_text_h(int sx, int sy) {(void)sx; return FONT_GET_HEIGHT * sy;}

static int s_char(uint8_t ch, int x, int y, int sx, int sy, pixel_t c) {
  int w = s_char_w(ch, sx, sy), h = FONT_GET_HEIGHT * sy;
  if (y >= band_y1 || y + h <= band_y0) return w;
  if (ch < FONT_START_CHAR) {                     // vector glyphs
    int gw = FONT_WIDTH * sx, t = sx > sy ? sy : sx;
    switch (ch) {
      case 1: // minimum sign "^"
        s_line(x, y + h - 1, x + gw / 2, y + h / 3, t, c);
        s_line(x + gw / 2, y + h / 3, x + gw - 1, y + h - 1, t, c);
        break;
      case 2: // +-
        s_fill(x, y + h / 3 - t / 2, gw, t, c);
        s_fill(x + gw / 2 - t / 2, y + h / 8, t, h * 3 / 8, c);
        s_fill(x, y + h * 3 / 4, gw, t, c);
        break;
      case 3: s_triangle(x, y + h / 6, gw - sx, h * 2 / 3, false, c); break;
      case 4: s_triangle(x, y + h / 6, gw - sx, h * 2 / 3, true,  c); break;
      case 5: { // "@": small "a" inside an open ring
        int l = x, r = x + gw - sx, t2 = y + h / 5, b = y + h - 1;
        s_fill(l, t2, t, b - t2, c);                       // left
        s_fill(l, t2, r - l, t, c);                        // top
        s_fill(r - t, t2, t, b - t2 - h / 5, c);           // right
        s_fill(l, b - t + 1, r - l, t, c);                 // bottom
        s_rect(l + 2 * t, t2 + 2 * t, r - l - 4 * t, b - t2 - h / 5 - 3 * t, t, c);
        break;
      }
    }
    return w;
  }
  if (ch == '.') {                                // square dot (bold font has a diamond)
    s_fill(x + sx / 2, y + h - 3 * sy, 2 * sx, 2 * sy, c);
    return w;
  }
  const uint8_t *bits = FONT_GET_DATA(ch);
  uint8_t mask = 0xFF << (8 - FONT_GET_WIDTH(ch));  // row 0 low bits hold the width
  for (int r = 0; r < FONT_GET_HEIGHT; r++) {
    int yy = y + r * sy;
    if (yy + sy <= band_y0 || yy >= band_y1) continue;
    uint8_t b = bits[r] & mask;
    for (int col = 0; b; col++, b <<= 1)
      if (b & 0x80) s_fill(x + col * sx, yy, sx, sy, c);
  }
  return w;
}

static int s_text(int x, int y, const char *s, int sx, int sy, pixel_t c) {
  while (*s) x += s_char(*s++, x, y, sx, sy, c);
  return x;
}

static void s_text_c(int cx, int y, const char *s, int sx, int sy, pixel_t c) {
  s_text(cx - s_text_w(s, sx, sy) / 2, y, s, sx, sy, c);
}

static void s_text_r(int rx, int y, const char *s, int sx, int sy, pixel_t c) {
  s_text(rx - s_text_w(s, sx, sy), y, s, sx, sy, c);
}

// Put text centered, shrink x scale if too wide for max_w
static void s_text_fit(int cx, int y, const char *s, int sx, int sy, int max_w, pixel_t c) {
  while (sx > 1 && s_text_w(s, sx, sy) > max_w) sx--;
  s_text_c(cx, y, s, sx, sy, c);
}

// Right aligned text, x scale reduced until it fits into max_w
static void s_text_rfit(int rx, int y, const char *s, int sx, int sy, int max_w, pixel_t c) {
  while (sx > 1 && s_text_w(s, sx, sy) > max_w) sx--;
  s_text_r(rx, y, s, sx, sy, c);
}

//==============================================================================
//                              Render engine
//==============================================================================
static void (*s_draw_fn)(void);
static void s_draw_back(void);
static void s_menu_draw(void);
static void tc_draw(void);
static void splash_draw(void);
static const char *s_message;            // popup message, cleared by any key

static void s_draw_popup(void) {
  int h = SC(70), y = SH / 2 - h / 2;
  s_fill(SC(10), y, SW - SC(20), h, C_BG);
  s_rect(SC(10), y, SW - SC(20), h, 3, C_FG);
  s_text_fit(SW / 2, y + (h - s_text_h(T_MED)) / 2, s_message, T_MED, SW - SC(30), C_FG);
}

static void s_render(int y0, int y1) {
  for (int y = y0; y < y1; y += SBAND_H) {
    band_y0 = y;
    band_y1 = y + SBAND_H > y1 ? y1 : y + SBAND_H;
    s_fill(0, band_y0, SW, band_y1 - band_y0, C_BG);
    if (s_draw_fn) s_draw_fn();
    if (s_draw_fn && s_draw_fn != s_menu_draw && s_draw_fn != tc_draw && s_draw_fn != splash_draw) s_draw_back();
    if (s_message) s_draw_popup();
    lcd_bulk(0, band_y0, SW, band_y1 - band_y0);
    s_frame++;                                   // screen changed (for the PC mirror)
  }
}

static inline void s_render_all(void) {s_render(0, SH);}

//==============================================================================
//                         Measurement helpers
//==============================================================================
typedef struct {
  freq_t f;
  float  re, im;                 // reflection coefficient
} s_point_t;

static float s_gamma_abs(float re, float im) {return vna_sqrtf(re * re + im * im);}

static float s_swr(float re, float im) {
  float g = s_gamma_abs(re, im);
  if (g >= 0.995f) return 999.0f;
  return (1.0f + g) / (1.0f - g);
}

// Z = Z0 (1 + G) / (1 - G)
static void s_z(float re, float im, float *r, float *x) {
  float d = (1.0f - re) * (1.0f - re) + im * im;
  if (d < 1e-12f) d = 1e-12f;
#ifdef __VNA_Z_RENORMALIZATION__
  float z0 = current_props._portz;
#else
  float z0 = 50.0f;
#endif
  *r = z0 * (1.0f - re * re - im * im) / d;
  *x = z0 * 2.0f * im / d;
}

// SWR scale: 1.0 1.2 1.5 3 5 10, equal distance like on the Stick
static const float swr_grid[] = {1.0f, 1.2f, 1.5f, 3.0f, 5.0f, 10.0f};
#define SWR_GRID_N (sizeof(swr_grid) / sizeof(swr_grid[0]))
static const char * const swr_grid_txt[] = {"1.0", "1.2", "1.5", "3", "5", "10"};

static int s_swr_y(float swr, int top, int bottom) {
  float seg = (float)(bottom - top) / (SWR_GRID_N - 1);
  if (swr <= swr_grid[0]) return bottom;
  for (uint32_t i = 1; i < SWR_GRID_N; i++)
    if (swr <= swr_grid[i])
      return bottom - (int)(seg * ((i - 1) + (swr - swr_grid[i-1]) / (swr_grid[i] - swr_grid[i-1])));
  return top;
}

// Format frequency in MHz with 3 decimals and 'M' suffix: "7.096M"
static void s_fmt_mhz(char *buf, int len, freq_t f) {
  uint32_t khz = (f + 500) / 1000;
  plot_printf(buf, len, "%u.%03uM", khz / 1000, khz % 1000);
}

// Format span like "5M" "500k" "10k"
static void s_fmt_span(char *buf, int len, freq_t f) {
  if (f >= 1000000 && f % 1000000 == 0) plot_printf(buf, len, "%uM", f / 1000000);
  else if (f >= 1000000)                plot_printf(buf, len, "%u.%uM", f / 1000000, (f / 100000) % 10);
  else                                  plot_printf(buf, len, "%uk", f / 1000);
}

// Frequency range in MHz like "0.05-450M"
static void s_fmt_range(char *buf, int len, freq_t f0, freq_t f1) {
  plot_printf(buf, len, f0 < 1000000 ? "0.%02u-%uM" : "%u-%uM",
              f0 < 1000000 ? f0 / 10000 : f0 / 1000000, (f1 + 500000) / 1000000);
}

static void s_fmt_swr(char *buf, int len, float swr) {
  if (swr >= 100.0f)     plot_printf(buf, len, ">99");
  else if (swr >= 10.0f) plot_printf(buf, len, "%.1f", swr);
  else                   plot_printf(buf, len, "%.2f", swr);
}

//==============================================================================
//                              HAM bands
//==============================================================================
typedef struct {
  const char *name;
  freq_t start, stop;
} s_band_t;

// IARU Region 1 band edges (Austria)
static const s_band_t s_bands[] = {
  {"2.2km",     135700,    137800},
  {"630m",      472000,    479000},
  {"160m",     1810000,   2000000},
  {"80m",      3500000,   3800000},
  {"60m",      5351500,   5366500},
  {"40m",      7000000,   7200000},
  {"30m",     10100000,  10150000},
  {"20m",     14000000,  14350000},
  {"17m",     18068000,  18168000},
  {"15m",     21000000,  21450000},
  {"12m",     24890000,  24990000},
  {"11m",     26965000,  27405000},
  {"10m",     28000000,  29700000},
  {"6m",      50000000,  52000000},
  {"2m",     144000000, 146000000},
  {"70cm",   430000000, 440000000},
};
#define S_BANDS_N (int)(sizeof(s_bands) / sizeof(s_bands[0]))

// Sweep range around a band: band + 1/8 of band width on each side (min 2 kHz)
static void s_band_range(int b, freq_t *start, freq_t *stop) {
  freq_t w = s_bands[b].stop - s_bands[b].start, m = w / 8;
  if (m < 2000) m = 2000;
  *start = s_bands[b].start - m;
  *stop  = s_bands[b].stop  + m;
}

//==============================================================================
//                       Sweep control (main thread side)
//==============================================================================
static uint8_t  s_range_changed;     // set when sweep range changed by input
static uint8_t  s_once;              // single measurement requested
static uint8_t  s_loop;              // measure in a loop
static uint8_t  s_dirty;             // screen needs redraw

static void s_set_range(freq_t start, freq_t stop, uint16_t points) {
  set_sweep_points(points);
  if (start == stop) {
    set_sweep_frequency(ST_CW, start);
  } else {
    set_sweep_frequency(ST_START, start);
    set_sweep_frequency(ST_STOP, stop);
  }
  s_range_changed = 1;
}

static void s_sweep_stop(void) {
  s_loop = 0; s_once = 0;
  sweep_mode &= ~(SWEEP_ENABLE | SWEEP_ONCE);
}

static void s_sweep_once(void) {
  s_once = 1; s_loop = 0;
  sweep_mode &= ~SWEEP_ENABLE;
  sweep_mode |= SWEEP_ONCE;
}

static void s_sweep_loop(void) {
  s_loop = 1; s_once = 0;
  sweep_mode |= SWEEP_ENABLE;
}

// Minimum SWR in measured data, returns index
static int s_find_min(float *min_swr) {
  int idx = 0; float m = 1e9f;
  for (int i = 0; i < sweep_points; i++) {
    float s = s_swr(measured[0][i][0], measured[0][i][1]);
    if (s < m) {m = s; idx = i;}
  }
  *min_swr = m;
  return idx;
}

//==============================================================================
//                                 Screens
//==============================================================================
enum {K_NONE = 0, K_LEFT, K_RIGHT, K_MINUS, K_PLUS, K_OK, K_BACK, K_DOUBLE};

typedef struct {
  void    (*enter)(void);
  void    (*draw)(void);
  void    (*key)(uint8_t key, uint8_t repeat);
  uint8_t (*tap)(int x, int y);          // returns key to emit, K_NONE = handled
  void    (*data)(void);                 // sweep completed
  uint8_t  dbl;                          // detect double click on push
} s_screen_t;

static const s_screen_t *s_scr;
static void s_goto(const s_screen_t *scr);

static void s_set_portrait(void);
static void s_popup(const char *msg);
static void s_touch_pos(int *x, int *y);
void stick_touch_cal(void);

// Shared layout of chart screens
#define CH_TITLE_Y     SC(4)
#define CH_LINE1_Y     SC(50)
static int16_t s_ch_top = SC(60);                 // chart top, HAM mode moves it down
#define CH_TOP         s_ch_top
#define CH_BOTTOM      (SH - SC(62))
#define CH_LEFT        SC(40)
#define CH_RIGHT       (SW - SC(6))
#define CH_LINE2_Y     (SH - SC(52))
#define CH_VALUE_Y     (SH - SC(46))

// BACK button (top left corner of every screen except the main menu)
#define BK_W           SC(60)                         // like the page tab arrows
#define BK_H           SC(50)
#define BK_X           SC(2)
#define BK_Y           (SH - BK_H - SC(1))
#define BOT_CX         ((BK_X + BK_W + SW) / 2)        // center of bottom line right of the button
#define BOT_W          (SW - BK_X - BK_W - SC(6))

static void s_draw_back(void) {
  s_rect(BK_X, BK_Y, BK_W, BK_H, 2, C_FG);
  s_triangle(BK_X + BK_W / 2 - SC(15), BK_Y + SC(4), SC(30), SC(30), false, C_WHITE);
  s_text_c(BK_X + BK_W / 2, BK_Y + BK_H - SC(3) - FONT_GET_HEIGHT, "BACK", 1, 1, C_WHITE);
}

static bool s_back_hit(int x, int y) {
  return x < BK_X + BK_W + SC(6) && y > BK_Y - SC(6);
}

static void s_title(const char *t) {
  s_text_fit(SW / 2, CH_TITLE_Y, t, T_BIG, SW - SC(8), C_FG);
}

// Default touch zones: left third = -, right third = +, middle = OK, top = OK long
static uint8_t s_tap_default(int x, int y) {
  (void)y;
  if (x < SW / 3)     return K_MINUS;
  if (x > SW * 2 / 3) return K_PLUS;
  return K_OK;
}

//------------------------------------------------------------------------------
// Chart engine: value function per sweep point + y mapping (SWR or linear)
//------------------------------------------------------------------------------
typedef float (*s_val_t)(int i);
static float ch_lo, ch_hi;                       // linear y range
static bool  ch_lin;                             // linear axis (else SWR scale)

static int s_ymap(float v) {
  if (!ch_lin) return s_swr_y(v, CH_TOP, CH_BOTTOM);
  if (v > ch_hi) v = ch_hi;
  if (v < ch_lo) v = ch_lo;
  return CH_BOTTOM - (int)((v - ch_lo) * (CH_BOTTOM - CH_TOP) / (ch_hi - ch_lo));
}

static inline int s_xmap(int i) {return CH_LEFT + i * (CH_RIGHT - CH_LEFT) / (sweep_points - 1);}

static float s_val_swr(int i)  {return s_swr(measured[0][i][0], measured[0][i][1]);}
static float s_val_s11(int i)  {float g = s_gamma_abs(measured[0][i][0], measured[0][i][1]); return g > 1e-5f ? vna_log10f_x_10(g * g) : -99.0f;}
static float s_val_abs(int i)  {return s_gamma_abs(measured[0][i][0], measured[0][i][1]);}
static float s_val_r(int i)    {float r, x; s_z(measured[0][i][0], measured[0][i][1], &r, &x); return r;}
static float s_val_x(int i)    {float r, x; s_z(measured[0][i][0], measured[0][i][1], &r, &x); return x;}

// Grid: SWR scale or n linear divisions with labels (format fmt, value scaled by k)
static void s_chart_grid(int n, const char *fmt) {
  int w = CH_RIGHT - CH_LEFT;
  char buf[8];
  if (!ch_lin) {
    for (uint32_t i = 0; i < SWR_GRID_N; i++) {
      int y = s_swr_y(swr_grid[i], CH_TOP, CH_BOTTOM);
      s_fill(CH_LEFT, y, w, 1, C_GRID);
      s_text_r(CH_LEFT - SC(3), y - s_text_h(T_SMALL) / 2, swr_grid_txt[i], T_SMALL, C_WHITE);
    }
  } else {
    for (int i = 0; i <= n; i++) {
      float v = ch_lo + (ch_hi - ch_lo) * i / n;
      int y = s_ymap(v);
      s_fill(CH_LEFT, y, w, 1, C_GRID);
      plot_printf(buf, sizeof buf, fmt, v);
      s_text_fit(CH_LEFT / 2, y - s_text_h(T_SMALL) / 2, buf, T_SMALL, CH_LEFT - 2, C_WHITE);
    }
  }
  for (int i = 1; i < 4; i++) s_fill(CH_LEFT + w * i / 4, CH_TOP, 1, CH_BOTTOM - CH_TOP, C_GRID);
}

// Shade frequencies outside [lo, hi]
static void s_chart_band(freq_t lo, freq_t hi) {
  freq_t f0 = get_sweep_frequency(ST_START), f1 = get_sweep_frequency(ST_STOP);
  int w = CH_RIGHT - CH_LEFT;
  if (f1 <= f0) return;
  if (lo > f0) s_fill(CH_LEFT, CH_TOP, (int)((uint64_t)(lo - f0) * w / (f1 - f0)), CH_BOTTOM - CH_TOP, C_DIM);
  if (hi < f1) {
    int xb = CH_LEFT + (int)((uint64_t)(hi - f0) * w / (f1 - f0));
    s_fill(xb, CH_TOP, CH_RIGHT - xb, CH_BOTTOM - CH_TOP, C_DIM);
  }
}

static void s_chart_markers(int marker_idx, int min_idx) {
  if (marker_idx >= 0) s_fill(s_xmap(marker_idx), CH_TOP, 2, CH_BOTTOM - CH_TOP, C_WHITE);
  if (min_idx >= 0)    s_dashed_vline(s_xmap(min_idx), CH_TOP, CH_BOTTOM, 2, C_MARK);
}

static void s_trace(s_val_t val, pixel_t c) {
  int px = 0, py = 0;
  for (int i = 0; i < sweep_points; i++) {
    int x = s_xmap(i), y = s_ymap(val(i));
    if (i) s_line(px, py, x, y, SC(3), c);
    px = x; py = y;
  }
}

static void s_set_swr_axis(void) {ch_lin = false;}
static void s_set_lin_axis(float lo, float hi) {ch_lin = true; ch_lo = lo; ch_hi = hi;}

static void s_draw_chart_frame(const char *title, const char *value) {
  s_ch_top = SC(60);
  s_title(title);
  s_fill(0, CH_LINE1_Y, SW, 2, C_WHITE);
  s_fill(0, CH_LINE2_Y, SW, 2, C_WHITE);
  s_text_fit(BOT_CX, CH_VALUE_Y, value, T_BIG, BOT_W, C_FG);
}

//------------------------------------------------------------------------------
//                                Main menu
//------------------------------------------------------------------------------
enum {P_SHEET = 0, P_TOOLS, P_CABLE, P_EXTRA, P_SETUP, P_COUNT};
static const char * const s_page_name[P_COUNT] = {"SWR", "TOOLS", "CABLE", "EXTRA", "SETUP"};
static const char * const s_tile_name[P_COUNT][4] = {
  {"Single", "Multi",  "HAM",    "Free"},
  {"Bound",  "TDR",    "R&X",    "RLoss"},
  {"StubT",  "cLen",   "cImp",   "cLoss"},
  {"Smith",  "S21",    "|Z|",    "Phase"},
  {"Calib",  "Memory", "Config", "Info"},
};
static uint8_t s_page, s_tile;
// Short description of each tile, shown in the list view
static const char * const s_tile_info[5][4] = {
  {"one freq.",     "all bands",    "band SWR",   "any range"},
  {"bandwidth",     "cable fault",  "R and X",    "RL in dB"},
  {"stub tune",     "cable length", "cable Z0",   "cable loss"},
  {"Smith chart",   "S21 in dB",    "impedance",  "S11 phase"},
  {"calibrate",     "slots",        "settings",   "version"},
};


#define MN_STATUS_H    SC(26)
#define MN_TAB_H       SC(50)
#define MN_TILE_TOP    (MN_STATUS_H + SC(2))
#define MN_TILE_BOT    (SH - MN_TAB_H - SC(2))
#define MN_TILE_H      ((MN_TILE_BOT - MN_TILE_TOP) / 2)
#define MN_ROW_H       ((MN_TILE_BOT - MN_TILE_TOP) / 4)  // list view
#define MN_ARROW_W     SC(56)                             // touch zone of the page arrows
// Main menu as list instead of tiles (config._vna_mode bit 14, 5 taps on the page name)
#define VNA_MODE_STICK_LIST  14
#define MN_LIST        (VNA_MODE(VNA_MODE_STICK_LIST) != 0)

// Tile / row under a touch point
static int s_menu_hit(int x, int y) {
  if (MN_LIST) {int r = (y - MN_TILE_TOP) / MN_ROW_H; return r > 3 ? 3 : r;}
  return (x >= SW / 2 ? 1 : 0) + (y >= MN_TILE_TOP + MN_TILE_H ? 2 : 0);
}

static void s_draw_tab(int y, int h, const char *name, bool top) {
  int x0 = SW / 2 - SC(58), x1 = SW / 2 + SC(58), d = SC(14);
  // trapezoid outline
  if (top) {
    s_line(x0 - d, y, x0, y + h, 2, C_FG);
    s_line(x1 + d, y, x1, y + h, 2, C_FG);
    s_fill(x0, y + h - 1, x1 - x0, 2, C_FG);
  } else {
    s_line(x0 - d, y + h, x0, y, 2, C_FG);
    s_line(x1 + d, y + h, x1, y, 2, C_FG);
    s_fill(x0, y, x1 - x0, 2, C_FG);
  }
  s_text_fit(SW / 2, y + (h - s_text_h(T_BIG)) / 2 + 1, name, T_BIG, x1 - x0 - SC(4), C_FG);
}

static void s_draw_battery(void) {
  int16_t vbat = adc_vbat_read();
  int x = SW - SC(46), y = SC(4), w = SC(36), h = SC(18);
  pixel_t c = vbat < 3300 ? C_LOW : C_FG;
  s_rect(x, y, w, h, 2, c);
  s_fill(x + w, y + h / 4, SC(3), h / 2, c);
  int lvl = (vbat - 3200) * (w - 6) / (4100 - 3200);
  if (lvl < 0) lvl = 0; else if (lvl > w - 6) lvl = w - 6;
  s_fill(x + 3, y + 3, lvl, h - 6, c);
}

// Favorite tile = start screen after power on, stored in config._reserved[0]:
// 0 = main menu, 0x80 | (page * 4 + tile) = tile. Old values 1..4 = Free, HAM, Multi, Single.
#define FAV_PAGES     P_SETUP                          // SETUP tiles can not be a favorite
static void mu_star(int cx, int cy, int r, bool filled, pixel_t c);

static int s_fav(void) {
  uint8_t v = config._reserved[0];
  static const int8_t old[5] = {-1, 3, 2, 1, 0};      // older EasyVNA versions
  if (v & 0x80) return (v & 0x7F) < FAV_PAGES * 4 ? (v & 0x7F) : -1;
  return v < 5 ? old[v] : -1;
}

static void s_fav_set(int idx) {
  config._reserved[0] = idx < 0 ? 0 : 0x80 | idx;
  config_save();
}

static void s_menu_draw(void) {
  // status line
  s_text(SC(4), SC(4), "EasyVNA", T_SMALL, C_FG);
  if (!(cal_status & CALSTAT_APPLY))
    s_text(SC(100), SC(4), "NO CAL", T_SMALL, C_LOW);
  else {
    char buf[16];
    s_fmt_range(buf, sizeof buf, cal_frequency0, cal_frequency1);
    s_text(SC(96), SC(6), buf, 1, 2, C_FG);
  }
  s_draw_battery();
  s_fill(0, MN_STATUS_H - 2, SW, 2, C_FG);
  // page tab: current page, arrows to previous / next page
  s_draw_tab(SH - MN_TAB_H, MN_TAB_H - 1, s_page_name[s_page], false);
  s_triangle(SC(8), SH - MN_TAB_H / 2 - SC(18), SC(36), SC(36), false, C_WHITE);        // <
  s_triangle(SW - SC(44), SH - MN_TAB_H / 2 - SC(18), SC(36), SC(36), true, C_WHITE);   // >
  if (MN_LIST) {
    for (int i = 0; i < 4; i++) {
      int y = MN_TILE_TOP + i * MN_ROW_H;
      if (i == s_tile) {
        s_fill(3, y + 2, SW - 6, MN_ROW_H - 4, C_SEL);
        s_rect(3, y + 2, SW - 6, MN_ROW_H - 4, 2, C_FG);
      }
      int ty = y + (MN_ROW_H - s_text_h(T_BIG)) / 2;
      int xe = s_text(SC(10), ty, s_tile_name[s_page][i], T_BIG, C_FG);
      int star = s_fav() == s_page * 4 + i;
      if (star) mu_star(SW - SC(18), y + MN_ROW_H / 2, SC(10), true, C_FG);
      s_text_rfit(SW - (star ? SC(34) : SC(10)), y + (MN_ROW_H - s_text_h(1, 2)) / 2,
                  s_tile_info[s_page][i], T_SMALL, SW - (star ? SC(34) : SC(10)) - xe - SC(8), C_WHITE);
      if (i) s_fill(0, y - 1, SW, 1, C_GRID);
    }
    return;
  }
  // tiles
  for (int i = 0; i < 4; i++) {
    int x = (i & 1) ? SW / 2 : 0, y = MN_TILE_TOP + (i >> 1) * MN_TILE_H;
    if (i == s_tile) {
      s_fill(x + 3, y + 3, SW / 2 - 6, MN_TILE_H - 6, C_SEL);
      s_rect(x + 3, y + 3, SW / 2 - 6, MN_TILE_H - 6, 2, C_FG);
    }
    s_text_fit(x + SW / 4, y + (MN_TILE_H - s_text_h(T_BIG)) / 2, s_tile_name[s_page][i], T_BIG, SW / 2 - 8, C_FG);
    if (s_fav() == s_page * 4 + i)                       // favorite: small star top right
      mu_star(x + SW / 2 - SC(18), y + SC(17), SC(10), true, C_FG);
  }
  s_fill(SW / 2 - 1, MN_TILE_TOP, 2, 2 * MN_TILE_H, C_WHITE);
  s_fill(0, MN_TILE_TOP + MN_TILE_H - 1, SW, 2, C_WHITE);
}

static const s_screen_t s_scr_single, s_scr_multi, s_scr_ham, s_scr_free, s_scr_info;
static const s_screen_t s_scr_bound, s_scr_tdr, s_scr_rx, s_scr_rloss;
static const s_screen_t s_scr_stub, s_scr_clen, s_scr_cimp, s_scr_closs;
static const s_screen_t s_scr_smith, s_scr_s21, s_scr_zabs, s_scr_phase;
static const s_screen_t s_scr_cal, s_scr_mem, s_scr_cfg;

static const s_screen_t * const s_tile_scr[P_COUNT][4] = {
  {&s_scr_single, &s_scr_multi, &s_scr_ham,  &s_scr_free},
  {&s_scr_bound,  &s_scr_tdr,   &s_scr_rx,   &s_scr_rloss},
  {&s_scr_stub,   &s_scr_clen,  &s_scr_cimp, &s_scr_closs},
  {&s_scr_smith,  &s_scr_s21,   &s_scr_zabs, &s_scr_phase},
  {&s_scr_cal,    &s_scr_mem,   &s_scr_cfg,  &s_scr_info},
};

static void s_menu_start(void) {
  s_goto(s_tile_scr[s_page][s_tile]);
}

static void s_menu_key(uint8_t key, uint8_t rep) {
  if (rep) return;
  switch (key) {
    case K_LEFT:  s_tile = (s_tile + 3) & 3; break;
    case K_RIGHT: s_tile = (s_tile + 1) & 3; break;
    case K_MINUS: s_page = (s_page + P_COUNT - 1) % P_COUNT; break;
    case K_PLUS:
    case K_BACK:  s_page = (s_page + 1) % P_COUNT; break;
    case K_OK:    s_menu_start(); return;
  }
  s_dirty = 1;
}

static uint8_t s_menu_tap(int x, int y) {
  if (y < MN_TILE_TOP)               return K_NONE;    // status line
  if (y >= MN_TILE_BOT)              return K_NONE;    // page tab: see s_process_touch
  s_tile = s_menu_hit(x, y);
  return K_OK;
}

static void s_menu_enter(void) {s_sweep_stop();}

static const s_screen_t s_scr_menu = {s_menu_enter, s_menu_draw, s_menu_key, s_menu_tap, NULL, 0};

//------------------------------------------------------------------------------
//                          Frequency edit screen
//------------------------------------------------------------------------------
// Value in kHz, 7 digits: MMMM.kkk MHz
#define FE_DIGITS 7
static uint32_t fe_khz;
static uint8_t  fe_pos;
static void   (*fe_done)(freq_t f);           // NULL on cancel callback target
static const s_screen_t *fe_return;
static const char *fe_title;

#define FE_DIG_Y   SC(110)

static int fe_digit_x(int i, int *w) {
  // digits + '.' between 4 and 5
  int cw = s_char_w('0', T_BIG);
  int total = FE_DIGITS * cw + cw / 2;
  int x = (SW - total) / 2 + i * cw + (i >= 4 ? cw / 2 : 0);
  if (w) *w = cw;
  return x;
}

static void fe_draw(void) {
  s_title(fe_title);
  s_fill(0, CH_LINE1_Y, SW, 2, C_WHITE);
  uint32_t v = fe_khz, div = 1000000;
  for (int i = 0; i < FE_DIGITS; i++, div /= 10) {
    int w, x = fe_digit_x(i, &w);
    char d = '0' + (v / div) % 10;
    if (i == fe_pos) s_fill(x - 1, FE_DIG_Y - 3, w, s_text_h(T_BIG) + 6, C_FG);
    s_char(d, x, FE_DIG_Y, T_BIG, i == fe_pos ? C_BG : C_FG);
  }
  int w, x = fe_digit_x(4, &w);
  s_fill(x - w / 2 + 1, FE_DIG_Y + s_text_h(T_BIG) - SC(4), SC(4), SC(4), C_FG);
  s_text_c(SW / 2, FE_DIG_Y + s_text_h(T_BIG) + SC(12), "MHz", T_MED, C_FG);
  // help + soft buttons
  s_text_c(SW / 2, SC(210), G_LARR " " G_RARR " value", T_SMALL, C_WHITE);
  s_text_c(SW / 2, SC(232), "push: next digit", T_SMALL, C_WHITE);
  int by = BK_Y;
  s_rect(SW / 2 + SC(8), by, SW / 2 - SC(16), BK_H, 2, C_FG);
  s_text_c(SW * 3 / 4, by + (BK_H - s_text_h(T_MED)) / 2, "OK", T_MED, C_FG);
}

static void fe_finish(bool ok) {
  if (ok && fe_done) {
    if (fe_khz == 0) fe_khz = 1;
    fe_done((freq_t)fe_khz * 1000);
  }
  s_goto(fe_return);
}

static void fe_key(uint8_t key, uint8_t rep) {
  static const uint32_t p10[FE_DIGITS] = {1000000, 100000, 10000, 1000, 100, 10, 1};
  uint32_t step = p10[fe_pos], max = FREQUENCY_MAX / 1000;
  switch (key) {
    case K_RIGHT: case K_PLUS:
      fe_khz = fe_khz + step > max ? max : fe_khz + step; break;
    case K_LEFT: case K_MINUS:
      fe_khz = fe_khz > step ? fe_khz - step : 1; break;
    case K_OK:     if (!rep) fe_pos = (fe_pos + 1) % FE_DIGITS; break;
    case K_DOUBLE: fe_finish(true);  return;
    case K_BACK:   fe_finish(false); return;
  }
  s_dirty = 1;
}

static uint8_t fe_tap(int x, int y) {
  if (y >= BK_Y - SC(6)) {if (x >= SW / 2) fe_finish(true); return K_NONE;}
  if (y >= FE_DIG_Y - SC(10) && y < FE_DIG_Y + s_text_h(T_BIG) + SC(10)) {
    for (int i = 0; i < FE_DIGITS; i++) {
      int w, dx = fe_digit_x(i, &w);
      if (x >= dx - 2 && x < dx + w + 2) {fe_pos = i; s_dirty = 1; return K_NONE;}
    }
    return K_NONE;
  }
  // upper / lower half of the middle: + / -
  return y < FE_DIG_Y ? K_PLUS : K_MINUS;
}

static void fe_enter(void) {}

static const s_screen_t s_scr_fedit = {fe_enter, fe_draw, fe_key, fe_tap, NULL, 1};

static void s_freq_edit(const char *title, freq_t f, void (*done)(freq_t)) {
  fe_title = title;
  fe_khz = (f + 500) / 1000;
  fe_pos = 3;
  fe_done = done;
  fe_return = s_scr;
  s_goto(&s_scr_fedit);
}

//------------------------------------------------------------------------------
//                               Single mode
//------------------------------------------------------------------------------
static freq_t  sg_freq = 7100000;
static uint8_t sg_page;               // 0..4
static uint8_t sg_valid;
static float   sg_re, sg_im;
static uint16_t sg_step_count;

static void sg_apply(void) {s_set_range(sg_freq, sg_freq, SWEEP_POINTS_MIN); sg_valid = 0;}

static void sg_set_freq(freq_t f) {sg_freq = f; sg_apply();}

static void sg_data(void) {
  float re = 0, im = 0;
  for (int i = 0; i < sweep_points; i++) {re += measured[0][i][0]; im += measured[0][i][1];}
  sg_re = re / sweep_points; sg_im = im / sweep_points;
  sg_valid = 1;
  s_dirty = 1;
}

static void sg_line(int y, const char *label, const char *value) {
  s_text(SC(8), y, label, T_MED, C_WHITE);
  s_text_r(SW - SC(8), y, value, T_BIG, C_FG);
}

static void sg_draw(void) {
  char buf[24], buf2[24];
  uint32_t khz = (sg_freq + 500) / 1000;
  plot_printf(buf, sizeof buf, "%u.%03u", khz / 1000, khz % 1000);
  s_text_fit(SW / 2 - SC(8), CH_TITLE_Y, buf, T_BIG, SW - SC(40), C_FG);
  s_text_r(SW - SC(4), CH_TITLE_Y + s_text_h(T_BIG) - s_text_h(T_SMALL), "M", T_SMALL, C_FG);
  if (sweep_mode & SWEEP_ENABLE) s_fill(SW - SC(12), SC(6), SC(8), SC(8), (chVTGetSystemTimeX() >> 9) & 1 ? C_FG : C_BG);
  s_fill(0, CH_LINE1_Y, SW, 2, C_WHITE);
  // page indicator
  plot_printf(buf, sizeof buf, G_LARR " %d of 5 " G_RARR, sg_page + 1);
  s_text_fit(BOT_CX, SH - SC(36), buf, T_MED, BOT_W, C_FG);
  if (!sg_valid) {s_text_c(SW / 2, SH / 2 - SC(20), "...", T_BIG, C_FG); return;}

  float r, x, w = 2.0f * VNA_PI * sg_freq;
  s_z(sg_re, sg_im, &r, &x);
  float z = vna_sqrtf(r * r + x * x);
  float rp = (r * r + x * x) / (r > 1e-6f ? r : 1e-6f);
  float xp = (r * r + x * x) / (vna_fabsf(x) > 1e-6f ? x : 1e-6f);
  int y = SC(70), dy = SC(64);
  switch (sg_page) {
    case 0: {
      float swr = s_swr(sg_re, sg_im);
      s_text_c(SW / 2, y, "SWR", T_MED, C_WHITE);
      s_fmt_swr(buf, sizeof buf, swr);
      s_text_fit(SW / 2, y + SC(30), buf, T_HUGE, SW - 8, C_FG);
      float g = s_gamma_abs(sg_re, sg_im);
      plot_printf(buf, sizeof buf, "%.1f", g > 1e-6f ? -vna_log10f_x_10(g * g) : 99.9f);
      sg_line(y + SC(130), "RL dB", buf);
      break;
    }
    case 1:
      plot_printf(buf, sizeof buf, "%.1f", z);   sg_line(y,          "|Z|", buf);
      plot_printf(buf, sizeof buf, "%.1f", r);   sg_line(y + dy,     "R",   buf);
      plot_printf(buf, sizeof buf, "%+.1f", x);  sg_line(y + 2 * dy, "X",   buf);
      s_text_c(SW / 2, y + 3 * dy - SC(10), "series " S_OHM, T_SMALL, C_WHITE);
      break;
    case 2:
      plot_printf(buf, sizeof buf, "%.1f", z);                    sg_line(y,          "|Z|", buf);
      plot_printf(buf, sizeof buf, "%F" S_HENRY, x / w);            sg_line(y + dy,     "L",   buf);
      plot_printf(buf2, sizeof buf2, "%F" S_FARAD, -1.0f / (w * (vna_fabsf(x) > 1e-6f ? x : 1e-6f)));
      sg_line(y + 2 * dy, "C", buf2);
      s_text_c(SW / 2, y + 3 * dy - SC(10), "series", T_SMALL, C_WHITE);
      break;
    case 3:
      plot_printf(buf, sizeof buf, "%.3f", s_gamma_abs(sg_re, sg_im)); sg_line(y, "|G|", buf);
      plot_printf(buf, sizeof buf, "%.1f", rp);  sg_line(y + dy,     "Rp", buf);
      plot_printf(buf, sizeof buf, "%+.1f", xp); sg_line(y + 2 * dy, "Xp", buf);
      s_text_c(SW / 2, y + 3 * dy - SC(10), "parallel " S_OHM, T_SMALL, C_WHITE);
      break;
    case 4:
      plot_printf(buf, sizeof buf, "%.1f" S_DEGREE, vna_atan2f_deg(sg_im, sg_re)); sg_line(y, "Ph", buf);
      plot_printf(buf, sizeof buf, "%F" S_HENRY, xp / w);         sg_line(y + dy, "Lp", buf);
      plot_printf(buf2, sizeof buf2, "%F" S_FARAD, -1.0f / (w * xp)); sg_line(y + 2 * dy, "Cp", buf2);
      s_text_c(SW / 2, y + 3 * dy - SC(10), "parallel", T_SMALL, C_WHITE);
      break;
  }
}

static void sg_key(uint8_t key, uint8_t rep) {
  if (!rep) sg_step_count = 0; else sg_step_count++;
  freq_t step = 1000;                                   // 1 kHz, accelerated on hold
  for (int i = sg_step_count / 8; i > 0 && step < 1000000; i--) step *= 10;
  switch (key) {
    case K_LEFT:  if (!rep) sg_page = (sg_page + 4) % 5; break;
    case K_RIGHT: if (!rep) sg_page = (sg_page + 1) % 5; break;
    case K_MINUS: sg_set_freq(sg_freq > step + FREQUENCY_MIN ? sg_freq - step : FREQUENCY_MIN); break;
    case K_PLUS:  sg_set_freq(sg_freq + step < FREQUENCY_MAX ? sg_freq + step : FREQUENCY_MAX); break;
    case K_OK:    if (sweep_mode & SWEEP_ENABLE) s_sweep_stop(); else s_sweep_loop(); break;
    case K_BACK:  s_goto(&s_scr_menu); return;
  }
  s_dirty = 1;
}

static uint8_t sg_tap(int x, int y) {
  if (y < CH_LINE1_Y + SC(10)) {s_freq_edit("Frequency", sg_freq, sg_set_freq); return K_NONE;}
  if (y > SH - SC(50)) return x < SW / 2 ? K_LEFT : K_RIGHT;   // page arrows
  return s_tap_default(x, y);
}

static void sg_enter(void) {sg_apply(); s_sweep_loop();}

static const s_screen_t s_scr_single = {sg_enter, sg_draw, sg_key, sg_tap, sg_data, 0};

//------------------------------------------------------------------------------
//                                HAM mode
//------------------------------------------------------------------------------
static uint8_t ham_band = 5;          // 40m
// Chart results, shared by HAM and Free mode (only one active)
static uint8_t  ch_valid;
static uint16_t ch_min_idx;
static float    ch_min_swr;
#define ham_valid    ch_valid
#define ham_min_idx  ch_min_idx
#define ham_min_swr  ch_min_swr

static void ham_apply(void) {
  freq_t f0, f1;
  s_band_range(ham_band, &f0, &f1);
  s_set_range(f0, f1, SWEEP_POINTS_MAX > 101 ? 201 : 101);
  ham_valid = 0;
  if (!s_loop) s_sweep_once();
}

static void ham_data(void) {
  ham_min_idx = s_find_min(&ch_min_swr);
  ham_valid = 1;
  s_dirty = 1;
}

// Antenna length hint: resonance (minimum SWR) compared with the band.
// Resonance below the band center: antenna too long, above: too short.
// Length and resonance frequency are inversely proportional: dL/L = -df/f.
static void ham_hint(void) {
  char pct[12];
  const char *msg;
  pixel_t c;
  freq_t lo = s_bands[ham_band].start, hi = s_bands[ham_band].stop;
  freq_t fc = (lo + hi) / 2, fr = getFrequency(ham_min_idx), q = (hi - lo) / 4;
  float dev = (float)fr / fc - 1.0f;
  bool edge = ham_min_idx == 0 || ham_min_idx == sweep_points - 1;   // resonance outside the chart
  pct[0] = 0;
  if (!edge && fr >= lo + q && fr <= hi - q) {msg = "OK"; c = C_OK;}
  else {
    if (dev < 0) {msg = "too long, shorten";   c = C_FG;}
    else         {msg = "too short, lengthen"; c = C_LOW;}
    if (!edge) plot_printf(pct, sizeof pct, "by %.1f%%", vna_fabsf(dev) * 100.0f);
  }
  if (pct[0]) {
    s_text_fit(SW / 2, CH_LINE1_Y + SC(4), msg, T_SMALL, SW - SC(8), c);
    s_text_fit(SW / 2, CH_LINE1_Y + SC(4) + s_text_h(T_SMALL) + SC(2), pct, T_SMALL, SW - SC(8), c);
  } else
    s_text_fit(SW / 2, CH_LINE1_Y + SC(8), msg, T_MED, SW - SC(8), c);
}

static void ham_draw(void) {
  char title[20], value[24], f[12];
  plot_printf(title, sizeof title, "SWR " G_AT " %s", s_bands[ham_band].name);
  if (ham_valid) {
    s_fmt_swr(value, sizeof value, ham_min_swr);
    s_fmt_mhz(f, sizeof f, getFrequency(ham_min_idx));
    plot_printf(value + strlen(value), sizeof value - strlen(value), G_AT "%s", f);
    memmove(value + 1, value, strlen(value) + 1); value[0] = G_MIN[0];
  } else
    plot_printf(value, sizeof value, s_loop ? "loop..." : "...");
  s_draw_chart_frame(title, value);
  s_ch_top = SC(102);                                                              // room for the hint
  s_triangle(SC(4), CH_TITLE_Y + SC(4), SC(26), SC(34), false, C_WHITE);           // band down
  s_triangle(SW - SC(30), CH_TITLE_Y + SC(4), SC(26), SC(34), true, C_WHITE);      // band up
  if (ham_valid) ham_hint();
  s_set_swr_axis();
  s_chart_band(s_bands[ham_band].start, s_bands[ham_band].stop);
  s_chart_grid(0, NULL);
  if (!ham_valid) return;
  s_chart_markers(-1, ham_min_idx);
  s_trace(s_val_swr, C_FG);
  if (s_loop) s_text(SW - SC(14), SC(2), "L", T_SMALL, C_WHITE);
}

static void free_set_center_span(freq_t c, freq_t span);
static void ham_key(uint8_t key, uint8_t rep) {
  if (rep) return;
  switch (key) {
    case K_LEFT:  ham_band = (ham_band + S_BANDS_N - 1) % S_BANDS_N; ham_apply(); break;
    case K_RIGHT: ham_band = (ham_band + 1) % S_BANDS_N;             ham_apply(); break;
    case K_MINUS:
    case K_PLUS: {
      freq_t f0, f1;
      s_band_range(ham_band, &f0, &f1);
      free_set_center_span((s_bands[ham_band].start + s_bands[ham_band].stop) / 2, f1 - f0);
      s_goto(&s_scr_free);
      return;
    }
    case K_OK:     if (s_loop) s_sweep_stop(); else s_sweep_once(); break;
    case K_DOUBLE: s_sweep_loop(); break;
    case K_BACK:   s_goto(&s_scr_menu); return;
  }
  s_dirty = 1;
}

static uint8_t ham_tap(int x, int y) {
  if (y < CH_LINE1_Y) return x < SW / 2 ? K_LEFT : K_RIGHT;    // title: change band
  return s_tap_default(x, y);
}

static void ham_enter(void) {s_loop = 0; ham_apply();}

static const s_screen_t s_scr_ham = {ham_enter, ham_draw, ham_key, ham_tap, ham_data, 1};

//------------------------------------------------------------------------------
//                                Free mode
//------------------------------------------------------------------------------
static freq_t  fr_center = 10100000, fr_span = 10000000;
#define fr_valid    ch_valid
#define fr_min_idx  ch_min_idx
#define fr_min_swr  ch_min_swr
static uint16_t fr_rep;

static const freq_t fr_spans[] = {
  10000, 20000, 50000, 100000, 200000, 500000, 1000000, 2000000, 5000000,
  10000000, 20000000, 50000000, 100000000, 200000000, 500000000, 1000000000
};
#define FR_SPANS_N (int)(sizeof(fr_spans) / sizeof(fr_spans[0]))

static void free_apply(void) {
  if (fr_center < FREQUENCY_MIN + fr_span / 2) fr_center = FREQUENCY_MIN + fr_span / 2;
  if (fr_center > FREQUENCY_MAX - fr_span / 2) fr_center = FREQUENCY_MAX - fr_span / 2;
  s_set_range(fr_center - fr_span / 2, fr_center + fr_span / 2, SWEEP_POINTS_MAX > 101 ? 201 : 101);
  fr_valid = 0;
  if (!s_loop) s_sweep_once();
}

static void free_set_center_span(freq_t c, freq_t span) {fr_center = c; fr_span = span;}

static void free_set_center(freq_t f) {fr_center = f; free_apply();}

static void free_data(void) {
  fr_min_idx = s_find_min(&ch_min_swr);
  fr_valid = 1;
  s_dirty = 1;
}

enum {FV_SWR = 0, FV_RLOSS, FV_RX, FV_BOUND, FV_S21, FV_Z, FV_PHASE, FV_CLOSS, FV_SMITH};
static uint8_t fr_view;                // what Free style screen shows

static float s_val_s21(int i)   {float g = measured[1][i][0] * measured[1][i][0] + measured[1][i][1] * measured[1][i][1];
                                 return g > 1e-12f ? vna_log10f_x_10(g) : -120.0f;}
static float s_val_z(int i)     {float r, x; s_z(measured[0][i][0], measured[0][i][1], &r, &x); return vna_sqrtf(r * r + x * x);}
static float s_val_ph(int i)    {return vna_atan2f_deg(measured[0][i][1], measured[0][i][0]);}
static float s_val_closs(int i) {return -s_val_s11(i) / 2.0f;}

// Index of maximum (sign = +1) of a value function
static int s_find_max(s_val_t v, float *m) {
  int idx = 0; *m = -1e30f;
  for (int i = 0; i < sweep_points; i++) {float a = v(i); if (a > *m) {*m = a; idx = i;}}
  return idx;
}

// Smallest "nice" scale >= m
static float s_scale_up(float m) {
  static const uint16_t sc[] = {1, 2, 5, 10, 25, 50, 100, 200, 500, 1000, 2000, 5000};
  for (uint32_t k = 0; k < sizeof sc / sizeof sc[0]; k++) if (sc[k] >= m) return sc[k];
  return 5000;
}

static void free_title(char *title, int len) {
  char t[12];
  uint32_t khz = (fr_center + 500) / 1000;
  s_fmt_span(t, sizeof t, fr_span / 2);
  plot_printf(title, len, "%u.%03u" G_PM "%s", khz / 1000, khz % 1000, t);
}

static void free_draw(void) {
  char title[24], value[24];
  free_title(title, sizeof title);
  int mid = sweep_points / 2, mk = fr_min_idx;
  float r = 0, x = 0, m = 0;
  s_val_t tr = s_val_swr, tr2 = NULL;
  const char *fmt = "%.0f";
  if (fr_valid) s_z(measured[0][mid][0], measured[0][mid][1], &r, &x);
  value[0] = 0;
  switch (fr_view) {
    case FV_SWR: {
      char a[8], b[8];
      s_set_swr_axis();
      s_fmt_swr(a, sizeof a, s_val_swr(mid));
      s_fmt_swr(b, sizeof b, fr_min_swr);
      plot_printf(value, sizeof value, "SWR%s " G_MIN "%s", a, b);
      break;
    }
    case FV_RLOSS:
      s_set_lin_axis(-40.0f, 0.0f);
      tr = s_val_s11;
      plot_printf(value, sizeof value, "RL%.1f " G_MIN "%.1f", -s_val_s11(mid), -s_val_s11(fr_min_idx));
      break;
    case FV_RX:
      for (int i = 0; fr_valid && i < sweep_points; i++) {
        float a = vna_fabsf(s_val_r(i)), b = vna_fabsf(s_val_x(i));
        if (a > m) m = a;
        if (b > m) m = b;
      }
      m = s_scale_up(m);
      s_set_lin_axis(-m, m);
      tr = s_val_r; tr2 = s_val_x; mk = -1;
      plot_printf(value, sizeof value, "R%.0f X%+.0f", r, x);
      break;
    case FV_S21: {
      mk = fr_valid ? s_find_max(s_val_s21, &m) : -1;
      float top = fr_valid ? 10.0f * (int)((m + 1000.0f) / 10.0f + 1) - 1000.0f : 0.0f;
      s_set_lin_axis(top - 60.0f, top);
      tr = s_val_s21;
      plot_printf(value, sizeof value, "%.1fdB " G_MIN "%.1f", s_val_s21(mid), m);
      break;
    }
    case FV_Z:
      if (fr_valid) s_find_max(s_val_z, &m);
      s_set_lin_axis(0.0f, s_scale_up(m));
      tr = s_val_z; mk = -1;
      plot_printf(value, sizeof value, "|Z|%.1f", s_val_z(mid));
      break;
    case FV_PHASE:
      s_set_lin_axis(-180.0f, 180.0f);
      tr = s_val_ph; mk = -1;
      plot_printf(value, sizeof value, "%.1f" S_DEGREE, s_val_ph(mid));
      break;
    case FV_CLOSS:
      if (fr_valid) s_find_max(s_val_closs, &m);
      m = s_scale_up(m);
      s_set_lin_axis(0.0f, m);
      if (m < 5) fmt = "%.1f";
      tr = s_val_closs; mk = -1;
      plot_printf(value, sizeof value, "Loss %.2fdB", s_val_closs(mid));
      break;
  }
  if (!fr_valid) plot_printf(value, sizeof value, s_loop ? "loop..." : "...");
  s_draw_chart_frame(title, value);
  s_chart_grid(4, fmt);
  if (!fr_valid) return;
  s_chart_markers(mid, mk);
  if (tr2) {
    s_trace(tr2, C_WHITE);
    s_text(CH_LEFT + SC(4), CH_TOP + SC(2), "R", T_SMALL, C_FG);
    s_text(CH_LEFT + SC(22), CH_TOP + SC(2), "X", T_SMALL, C_WHITE);
  }
  s_trace(tr, C_FG);
  if (s_loop) s_text(SW - SC(14), SC(2), "L", T_SMALL, C_WHITE);
}

//------------------------------------------------------------------------------
//                              Smith chart
//------------------------------------------------------------------------------
#define SM_R   ((CH_LINE2_Y - CH_LINE1_Y - SC(12)) / 2 < (SW - SC(16)) / 2 ? (CH_LINE2_Y - CH_LINE1_Y - SC(12)) / 2 : (SW - SC(16)) / 2)
#define SM_X   (SW / 2)
#define SM_Y   ((CH_LINE1_Y + CH_LINE2_Y) / 2)

// Circle with center (cx, cy) and radius r in reflection plane, only inside |G| <= 1
static void sm_circle(float cx, float cy, float r, pixel_t c) {
  const float cs = 0.99518473f, sn = 0.09801714f;          // 2 pi / 64
  float x = r, y = 0;
  int px = 0, py = 0; bool pin = false;
  for (int i = 0; i <= 64; i++) {
    float X = cx + x, Y = cy + y;
    bool in = X * X + Y * Y <= 1.0005f;
    int sx = SM_X + (int)(X * SM_R), sy = SM_Y - (int)(Y * SM_R);
    if (in && pin) s_line(px, py, sx, sy, 1, c);
    px = sx; py = sy; pin = in;
    float nx = x * cs - y * sn; y = x * sn + y * cs; x = nx;
  }
}

static void smith_draw(void) {
  char title[24], value[24];
  int mid = sweep_points / 2;
  free_title(title, sizeof title);
  float r = 0, x = 0;
  if (fr_valid) {
    s_z(measured[0][mid][0], measured[0][mid][1], &r, &x);
    plot_printf(value, sizeof value, "R%.0f X%+.0f", r, x);
  } else
    plot_printf(value, sizeof value, s_loop ? "loop..." : "...");
  s_draw_chart_frame(title, value);
  static const float k[] = {0.5f, 1.0f, 2.0f};
  for (int i = 0; i < 3; i++) {
    sm_circle(k[i] / (1 + k[i]), 0, 1 / (1 + k[i]), C_GRID);     // constant R
    sm_circle(1,  1 / k[i], 1 / k[i], C_GRID);                     // constant +X
    sm_circle(1, -1 / k[i], 1 / k[i], C_GRID);                     // constant -X
  }
  sm_circle(0, 0, 1, C_WHITE);
  s_fill(SM_X - SM_R, SM_Y, 2 * SM_R, 1, C_GRID);
  if (!fr_valid) return;
  int px = 0, py = 0;
  for (int i = 0; i < sweep_points; i++) {
    int sx = SM_X + (int)(measured[0][i][0] * SM_R), sy = SM_Y - (int)(measured[0][i][1] * SM_R);
    if (i) s_line(px, py, sx, sy, SC(2), C_FG);
    px = sx; py = sy;
  }
  px = SM_X + (int)(measured[0][mid][0] * SM_R); py = SM_Y - (int)(measured[0][mid][1] * SM_R);
  s_rect(px - SC(4), py - SC(4), SC(9), SC(9), 2, C_WHITE);
}

static void free_key(uint8_t key, uint8_t rep) {
  int si;
  if (!rep) fr_rep = 0; else fr_rep++;
  freq_t step = fr_span / 10;
  if (fr_rep > 10) step = fr_span / 2;
  if (step == 0) step = 1000;
  for (si = 0; si < FR_SPANS_N - 1 && fr_spans[si] < fr_span; si++) ;
  switch (key) {
    case K_LEFT:  fr_center = fr_center > step ? fr_center - step : FREQUENCY_MIN; free_apply(); break;
    case K_RIGHT: fr_center += step; free_apply(); break;
    case K_MINUS: if (rep) return; if (si > 0) si--;              fr_span = fr_spans[si]; free_apply(); break;
    case K_PLUS:  if (rep) return; if (si < FR_SPANS_N - 1) si++; fr_span = fr_spans[si]; free_apply(); break;
    case K_OK:     if (rep) return; if (s_loop) s_sweep_stop(); else s_sweep_once(); break;
    case K_DOUBLE: s_sweep_loop(); break;
    case K_BACK:   s_goto(&s_scr_menu); return;
  }
  s_dirty = 1;
}

static uint8_t free_tap(int x, int y) {
  if (y < CH_LINE1_Y) {s_freq_edit("Center", fr_center, free_set_center); return K_NONE;}
  return s_tap_default(x, y);
}

static void fr_start(uint8_t view) {fr_view = view; s_loop = 0; free_apply();}
static void free_enter(void)  {fr_start(FV_SWR);}
static void rloss_enter(void) {fr_start(FV_RLOSS);}
static void rx_enter(void)    {fr_start(FV_RX);}

static const s_screen_t s_scr_free  = {free_enter,  free_draw, free_key, free_tap, free_data, 1};
static const s_screen_t s_scr_rloss = {rloss_enter, free_draw, free_key, free_tap, free_data, 1};
static const s_screen_t s_scr_rx    = {rx_enter,    free_draw, free_key, free_tap, free_data, 1};

#define S_FREE_SCREEN(name, view, draw) \
  static void name##_enter(void) {fr_start(view);} \
  static const s_screen_t name = {name##_enter, draw, free_key, free_tap, free_data, 1};
S_FREE_SCREEN(s_scr_s21,   FV_S21,   free_draw)
S_FREE_SCREEN(s_scr_zabs,  FV_Z,     free_draw)
S_FREE_SCREEN(s_scr_phase, FV_PHASE, free_draw)
S_FREE_SCREEN(s_scr_closs, FV_CLOSS, free_draw)
S_FREE_SCREEN(s_scr_smith, FV_SMITH, smith_draw)

//------------------------------------------------------------------------------
//       Cable modes: cLen, StubT, cImp (search of the lambda/4 resonance)
//------------------------------------------------------------------------------
enum {CB_LEN = 0, CB_STUB, CB_IMP};
enum {CS_IDLE = 0, CS_COARSE, CS_FINE, CS_Z0, CS_DONE, CS_FAIL};
static uint8_t cb_mode, cb_state;
static float   cb_fq, cb_z0;
static freq_t  stub_target = 7100000;

// First index where reactance changes its sign, -1 if none
static int cb_cross(void) {
  float p = s_val_x(0);
  for (int i = 1; i < sweep_points; i++) {
    float x = s_val_x(i);
    if ((p < 0) != (x < 0)) return i;
    p = x;
  }
  return -1;
}

static void cb_run(void) {
  freq_t lo = 100000, hi = 120000000;
  if (cb_mode == CB_STUB) {lo = stub_target / 10 * 6; hi = stub_target / 10 * 14;}
  cb_state = CS_COARSE;
  s_set_range(lo, hi, SWEEP_POINTS_MAX > 101 ? 201 : 101);
  s_sweep_loop();
}

static void cb_data(void) {
  int n = sweep_points, i = cb_cross();
  switch (cb_state) {
    case CS_COARSE:
      if (i < 0) {cb_state = CS_FAIL; s_sweep_stop(); break;}
      s_set_range(getFrequency(i - 1), getFrequency(i), n);
      cb_state = CS_FINE;
      break;
    case CS_FINE: {
      float m;
      if (i < 0) cb_fq = (getFrequency(0) + getFrequency(n - 1)) / 2;
      else if (s_val_x(i - 1) > 0)                   // parallel resonance: |Z| maximum
        cb_fq = getFrequency(s_find_max(s_val_z, &m));
      else {                                         // series resonance: interpolate X = 0
        float x0 = s_val_x(i - 1), x1 = s_val_x(i);
        cb_fq = getFrequency(i - 1) + (getFrequency(i) - getFrequency(i - 1)) * x0 / (x0 - x1);
      }
      if (cb_mode == CB_IMP) {                       // lambda/8: |Z| = Z0
        cb_state = CS_Z0;
        s_set_range((freq_t)(cb_fq / 2), (freq_t)(cb_fq / 2), SWEEP_POINTS_MIN);
      } else {cb_state = CS_DONE; s_sweep_stop();}
      break;
    }
    case CS_Z0: {
      float re = 0, im = 0, r, x;
      for (int k = 0; k < n; k++) {re += measured[0][k][0]; im += measured[0][k][1];}
      s_z(re / n, im / n, &r, &x);
      cb_z0 = vna_sqrtf(r * r + x * x);
      cb_state = CS_DONE;
      s_sweep_stop();
      break;
    }
  }
  s_dirty = 1;
}

static void cb_draw(void) {
  static const char * const ttl[] = {"cLen", "StubT", "cImp"};
  char buf[24], f[12];
  s_title(ttl[cb_mode]);
  s_fill(0, CH_LINE1_Y, SW, 2, C_WHITE);
  int y = SC(60), dy = SC(44);
  if (cb_mode == CB_STUB) {s_fmt_mhz(f, sizeof f, stub_target); sg_line(y, "Target", f); y += dy;}
  s_text_fit(BOT_CX, SH - SC(28), "open or shorted end", T_SMALL, BOT_W, C_WHITE);
  if (cb_state == CS_FAIL) {s_text_c(SW / 2, y + dy, "No resonance", T_MED, C_LOW); return;}
  if (cb_state == CS_IDLE) {s_text_c(SW / 2, y + dy, "push OK", T_MED, C_FG); return;}
  if (cb_state != CS_DONE) {s_text_c(SW / 2, y + dy, "Measuring...", T_MED, C_FG); return;}
  s_fmt_mhz(f, sizeof f, (freq_t)cb_fq);
  sg_line(y, "Res", f);
  y += dy;
  pixel_t c = C_OK;
  switch (cb_mode) {
    case CB_LEN:
      plot_printf(buf, sizeof buf, "%.2fm", velocity_factor * (SPEED_OF_LIGHT / 400.0f) / cb_fq);
      plot_printf(f, sizeof f, "%u%%", velocity_factor);
      sg_line(y, "VF", f);
      break;
    case CB_STUB: {
      float dev = cb_fq / stub_target - 1.0f;          // < 0: stub too long
      if (vna_fabsf(dev) < 0.005f) plot_printf(buf, sizeof buf, "OK");
      else if (dev < 0) {plot_printf(buf, sizeof buf, "cut %.1f%%", -dev * 100.0f); c = C_FG;}
      else              {plot_printf(buf, sizeof buf, "add %.1f%%",  dev * 100.0f); c = C_LOW;}
      break;
    }
    case CB_IMP:
      plot_printf(buf, sizeof buf, "%.1f" S_OHM, cb_z0);
      break;
  }
  s_text_fit(SW / 2, y + dy, buf, T_HUGE, SW - SC(8), c);
}

static void stub_set(freq_t f) {stub_target = f; cb_run();}

static void cb_key(uint8_t key, uint8_t rep) {
  switch (key) {
    case K_LEFT: case K_MINUS: case K_RIGHT: case K_PLUS: {
      int d = (key == K_LEFT || key == K_MINUS) ? -1 : 1;
      if (cb_mode == CB_LEN) velocity_factor = velocity_factor + d < 30 ? 30 : velocity_factor + d > 100 ? 100 : velocity_factor + d;
      else if (cb_mode == CB_STUB) {stub_target += d * (freq_t)(stub_target / 1000); cb_state = CS_IDLE;}
      break;
    }
    case K_OK:   if (!rep) cb_run(); break;
    case K_BACK: s_goto(&s_scr_menu); return;
  }
  s_dirty = 1;
}

static uint8_t cb_tap(int x, int y) {
  if (cb_mode == CB_STUB && y < CH_LINE1_Y) {s_freq_edit("Target", stub_target, stub_set); return K_NONE;}
  return s_tap_default(x, y);
}

#define S_CABLE_SCREEN(name, mode) \
  static void name##_enter(void) {cb_mode = mode; cb_run();} \
  static const s_screen_t name = {name##_enter, cb_draw, cb_key, cb_tap, cb_data, 0};
S_CABLE_SCREEN(s_scr_clen, CB_LEN)
S_CABLE_SCREEN(s_scr_stub, CB_STUB)
S_CABLE_SCREEN(s_scr_cimp, CB_IMP)

//------------------------------------------------------------------------------
//         Bound mode: frequency range with SWR below a limit (numbers + color)
//------------------------------------------------------------------------------
static const uint8_t bd_limits[] = {15, 20, 25, 30};      // SWR limit * 10
static uint8_t bd_lim = 1;                                  // 2.0

static void bd_line(int y, const char *label, const char *value) {
  s_text(SC(8), y, label, T_MED, C_WHITE);
  s_text_r(SW - SC(8), y, value, T_MED, C_FG);
}

static void bd_draw(void) {
  char buf[24], f[12];
  float lim = bd_limits[bd_lim] / 10.0f;
  plot_printf(buf, sizeof buf, "Bound %.1f", lim);
  s_title(buf);
  s_fill(0, CH_LINE1_Y, SW, 2, C_WHITE);
  uint32_t khz = (fr_center + 500) / 1000;
  s_fmt_span(f, sizeof f, fr_span / 2);
  plot_printf(buf, sizeof buf, "%u.%03u" G_PM "%s", khz / 1000, khz % 1000, f);
  s_text_c(SW / 2, CH_LINE1_Y + SC(8), buf, T_MED, C_WHITE);
  if (!fr_valid) {s_text_c(SW / 2, SH / 2, s_loop ? "loop..." : "...", T_BIG, C_FG); return;}
  int n = sweep_points, lo = fr_min_idx, hi = fr_min_idx;
  bool ok = fr_min_swr <= lim;
  while (ok && lo > 0     && s_val_swr(lo - 1) <= lim) lo--;
  while (ok && hi < n - 1 && s_val_swr(hi + 1) <= lim) hi++;
  // color bar: whole sweep, green part = SWR below limit, white line = center
  int by = SC(98), bh = SC(26);
  s_fill(CH_LEFT, by, CH_RIGHT - CH_LEFT, bh, C_LOW);
  if (ok) s_fill(s_xmap(lo), by, s_xmap(hi) - s_xmap(lo) + 2, bh, C_OK);
  s_fill(s_xmap(n / 2), by - SC(4), 2, bh + SC(8), C_WHITE);
  int y = SC(134), dy = SC(34);
  if (!ok) {
    s_fmt_swr(f, sizeof f, fr_min_swr);
    plot_printf(buf, sizeof buf, "SWR %s", f);
    s_text_c(SW / 2, y, buf, T_BIG, C_LOW);
    s_text_c(SW / 2, y + dy, "above limit", T_MED, C_LOW);
    return;
  }
  s_fmt_mhz(f, sizeof f, getFrequency(lo));
  plot_printf(buf, sizeof buf, "%s%s", lo == 0 ? "<" : "", f);       bd_line(y, "Lo", buf);
  s_fmt_mhz(f, sizeof f, getFrequency(hi));
  plot_printf(buf, sizeof buf, "%s%s", hi == n - 1 ? ">" : "", f);   bd_line(y + dy, "Hi", buf);
  s_fmt_span(f, sizeof f, getFrequency(hi) - getFrequency(lo));
  bd_line(y + 2 * dy, "BW", f);
  s_fmt_swr(f, sizeof f, fr_min_swr);
  plot_printf(buf, sizeof buf, G_MIN "%s", f);
  bd_line(y + 3 * dy, "SWR", buf);
}

static void bd_key(uint8_t key, uint8_t rep) {
  if (key == K_MINUS || key == K_PLUS) {
    if (rep) return;
    if (key == K_MINUS && bd_lim > 0) bd_lim--;
    if (key == K_PLUS && bd_lim < sizeof bd_limits - 1) bd_lim++;
    s_dirty = 1;
    return;
  }
  free_key(key, rep);
}

static void bd_enter(void) {fr_start(FV_BOUND);}
static const s_screen_t s_scr_bound = {bd_enter, bd_draw, bd_key, free_tap, free_data, 1};

//------------------------------------------------------------------------------
//          TDR: reflection over distance (NanoVNA-D time domain transform)
//------------------------------------------------------------------------------
static const uint16_t td_ranges[] = {5, 10, 25, 50, 100, 200, 500};  // m
static uint8_t  td_range = 3;                                         // 50 m
static uint16_t td_old_mode;
static uint8_t  td_valid;

static float td_dist(int i) {             // distance of time index in m
  freq_t span = get_sweep_frequency(ST_SPAN);
  return velocity_factor * (SPEED_OF_LIGHT / 200.0f) * (i * (sweep_points - 1)) / ((float)FFT_SIZE * span);
}

static void td_apply(void) {
  // max distance = vf * c / 2 * (n-1)^2 / (FFT_SIZE * span)
  int n = sweep_points > 101 ? 201 : 101;
  float span = velocity_factor * (SPEED_OF_LIGHT / 200.0f) * (float)((n - 1) * (n - 1)) / ((float)FFT_SIZE * td_ranges[td_range]);
  if (span > FREQUENCY_MAX - 100000) span = FREQUENCY_MAX - 100000;
  s_set_range(100000, 100000 + (freq_t)span, n);
  td_valid = 0;
  if (!s_loop) s_sweep_once();
}

static void td_data(void) {td_valid = 1; s_dirty = 1;}

static void td_draw(void) {
  char title[20], value[24];
  plot_printf(title, sizeof title, "TDR %um", td_ranges[td_range]);
  int n = sweep_points, pk = 0;
  float m = 0;
  if (td_valid)
    for (int i = 2; i < n; i++) {            // skip the connector reflection
      float v = s_val_abs(i);
      if (v > m) {m = v; pk = i;}
    }
  if (td_valid) plot_printf(value, sizeof value, "%.1fm VF%u", td_dist(pk), velocity_factor);
  else          plot_printf(value, sizeof value, s_loop ? "loop..." : "...");
  s_draw_chart_frame(title, value);
  s_set_lin_axis(0.0f, 1.0f);
  s_chart_grid(4, "%.2f");
  if (!td_valid) return;
  s_chart_markers(-1, pk);
  s_trace(s_val_abs, C_FG);
}

static void td_key(uint8_t key, uint8_t rep) {
  switch (key) {
    case K_LEFT:  if (velocity_factor > 30)  velocity_factor--; s_dirty = 1; return;
    case K_RIGHT: if (velocity_factor < 100) velocity_factor++; s_dirty = 1; return;
    case K_MINUS: if (rep) return; if (td_range > 0) td_range--; td_apply(); break;
    case K_PLUS:  if (rep) return; if (td_range < sizeof td_ranges / sizeof td_ranges[0] - 1) td_range++; td_apply(); break;
    case K_OK:    if (rep) return; if (s_loop) s_sweep_stop(); else s_sweep_once(); break;
    case K_DOUBLE: s_sweep_loop(); break;
    case K_BACK:  s_goto(&s_scr_menu); return;
  }
  s_dirty = 1;
}

static void td_enter(void) {
  td_old_mode = props_mode;
  props_mode = (props_mode & ~(DOMAIN_MODE | TD_FUNC | TD_WINDOW)) | DOMAIN_TIME | TD_FUNC_BANDPASS | TD_WINDOW_NORMAL;
  s_loop = 0;
  td_apply();
}

static const s_screen_t s_scr_tdr = {td_enter, td_draw, td_key, NULL, td_data, 1};

//------------------------------------------------------------------------------
//                                Multi mode
//------------------------------------------------------------------------------
// Results stored compact (RAM is tight on NanoVNA-H)
static uint8_t  mu_band[S_BANDS_N];
static uint16_t mu_swr100[S_BANDS_N];
static uint32_t mu_khz[S_BANDS_N];
static uint8_t mu_count, mu_scan, mu_sel, mu_scanning;

static uint8_t mu_stars(float swr) {
  if (swr <= 1.10f) return 5;
  if (swr <= 1.15f) return 4;
  if (swr <= 1.30f) return 3;
  if (swr <= 1.70f) return 2;
  if (swr <= 3.00f) return 1;
  return 0;
}

static void mu_scan_band(void) {
  while (mu_scan < S_BANDS_N && s_bands[mu_scan].stop > FREQUENCY_MAX) mu_scan++;
  if (mu_scan >= S_BANDS_N) {mu_scanning = 0; s_sweep_stop(); s_dirty = 1; return;}
  s_set_range(s_bands[mu_scan].start, s_bands[mu_scan].stop, 51);
  s_sweep_loop();
}

static void mu_start(void) {
  mu_count = 0; mu_scan = 0; mu_sel = 0; mu_scanning = 1;
  mu_scan_band();
  s_dirty = 1;
}

static void mu_data(void) {
  if (!mu_scanning) return;
  float m; int idx = s_find_min(&m);
  if (mu_stars(m)) {
    mu_band[mu_count]   = mu_scan;
    mu_swr100[mu_count] = (uint16_t)(m * 100.0f + 0.5f);
    mu_khz[mu_count]    = (getFrequency(idx) + 500) / 1000;
    mu_count++;
  }
  mu_scan++;
  mu_scan_band();
  s_dirty = 1;
}

static void mu_star(int cx, int cy, int r, bool filled, pixel_t c) {
  // 5 point star, precomputed unit coordinates * 1000
  static const int16_t u[10][2] = {
    {   0,-1000}, { 224, -309}, { 951, -309}, { 363,  118}, { 588,  809},
    {   0,  382}, {-588,  809}, {-363,  118}, {-951, -309}, {-224, -309}
  };
  int16_t p[20];
  for (int i = 0; i < 10; i++) {p[2*i] = cx + u[i][0] * r / 1000; p[2*i+1] = cy + u[i][1] * r / 1000;}
  if (filled) s_poly(p, 10, c);
  else for (int i = 0; i < 10; i++) s_line(p[2*i], p[2*i+1], p[(2*i+2)%20], p[(2*i+3)%20], 2, c);
}

static void mu_draw(void) {
  char buf[24], f[12];
  s_title("Multi");
  s_fill(0, CH_LINE1_Y, SW, 2, C_WHITE);
  if (mu_scanning) {
    int n = mu_scan < S_BANDS_N ? mu_scan : S_BANDS_N - 1;
    s_text_c(SW / 2, SC(100), "Scanning", T_MED, C_FG);
    s_text_c(SW / 2, SC(140), s_bands[n].name, T_BIG, C_FG);
    int w = SW - SC(40);
    s_rect(SC(20), SC(210), w, SC(20), 2, C_FG);
    s_fill(SC(20) + 3, SC(213), (w - 6) * mu_scan / S_BANDS_N, SC(14), C_FG);
    return;
  }
  if (mu_count == 0) {
    static const char * const msg[] = {"No resonance", "found. Please", "connect an", "antenna, check", "cable, then", "push to rescan"};
    for (int i = 0; i < 6; i++) s_text_fit(SW / 2, SC(66) + i * SC(34), msg[i], T_MED, SW - 8, C_FG);
    return;
  }
  float swr = mu_swr100[mu_sel] / 100.0f;
  uint8_t stars = mu_stars(swr);
  s_text_c(SW / 2, SC(64), s_bands[mu_band[mu_sel]].name, T_BIG, C_FG);
  int sr = SC(20), sx = SW / 2 - 4 * (sr * 2 + SC(4)) / 2;
  for (int i = 0; i < 5; i++)
    mu_star(sx + i * (sr * 2 + SC(4)), SC(140), sr, i < stars, C_WHITE);
  s_fmt_swr(buf, sizeof buf, swr);
  s_fmt_mhz(f, sizeof f, (freq_t)mu_khz[mu_sel] * 1000);
  plot_printf(buf + strlen(buf), sizeof buf - strlen(buf), " " G_AT "%s", f);
  s_text_fit(SW / 2, SC(180), buf, T_BIG, SW - 6, C_FG);
  plot_printf(buf, sizeof buf, G_LARR " %d of %d " G_RARR, mu_sel + 1, mu_count);
  s_text_fit(BOT_CX, SH - SC(44), buf, T_BIG, BOT_W, C_FG);
}

static void mu_key(uint8_t key, uint8_t rep) {
  if (rep) return;
  if (mu_scanning) {if (key == K_BACK) {s_sweep_stop(); mu_scanning = 0; s_goto(&s_scr_menu);} return;}
  switch (key) {
    case K_LEFT:  if (mu_count) mu_sel = (mu_sel + mu_count - 1) % mu_count; break;
    case K_RIGHT: if (mu_count) mu_sel = (mu_sel + 1) % mu_count; break;
    case K_MINUS:
    case K_PLUS:
      if (!mu_count) {mu_start(); break;}
      ham_band = mu_band[mu_sel];
      s_goto(&s_scr_ham);
      return;
    case K_OK:    mu_start(); break;
    case K_BACK:  s_goto(&s_scr_menu); return;
  }
  s_dirty = 1;
}

static uint8_t mu_tap(int x, int y) {
  if (y > SH - SC(60)) return x < SW / 2 ? K_LEFT : K_RIGHT;
  return s_tap_default(x, y);
}

static const s_screen_t s_scr_multi = {mu_start, mu_draw, mu_key, mu_tap, mu_data, 0};

//------------------------------------------------------------------------------
//                                Info screen
//------------------------------------------------------------------------------
static void info_draw(void) {
  s_title("EasyVNA");
  s_fill(0, CH_LINE1_Y, SW, 2, C_WHITE);
  static const char * const t[] = {
    "Version " EASYVNA_VERSION, "Board " BOARD_NAME, "", "By OE4JHW", "youtube.com/@AH6UN_OE4JHW", "", "GPL v3",
  };
  for (uint32_t i = 0; i < sizeof t / sizeof t[0]; i++) s_text_fit(SW / 2, SC(70) + i * SC(26), t[i], T_SMALL, SW - SC(8), C_FG);
}
static void info_key(uint8_t key, uint8_t rep) {(void)key; if (!rep) s_goto(&s_scr_menu);}
static uint8_t info_tap(int x, int y) {(void)x; (void)y; return K_OK;}
static void info_enter(void) {}
static const s_screen_t s_scr_info = {info_enter, info_draw, info_key, info_tap, NULL, 0};

//------------------------------------------------------------------------------
//                 List screen (used by Calib, Memory and Config)
//------------------------------------------------------------------------------
typedef struct {
  const char *title;
  uint8_t     count;
  void      (*label)(int i, char *buf);       // row label
  void      (*value)(int i, char *buf);       // row value text
  void      (*action)(int i, int delta);      // delta 0 = push / tap, -1 / +1 = adjust
  const void *parent;                         // sub menu: screen to go back to (NULL = main menu)
  uint8_t     parent_sel;                     // row to select in the parent list
} s_list_t;

static const s_list_t *ls;
static uint8_t ls_sel;

#define LS_ROW_H    SC(32)
#define LS_TOP      (CH_LINE1_Y + SC(6))
#define LS_VIS      ((BK_Y - SC(4) - LS_TOP) / LS_ROW_H)

static int ls_first(void) {
  int f = ls_sel - LS_VIS / 2;
  if (f > ls->count - LS_VIS) f = ls->count - LS_VIS;
  return f < 0 ? 0 : f;
}

static void ls_draw(void) {
  char a[20], b[20];
  s_title(ls->title);
  s_fill(0, CH_LINE1_Y, SW, 2, C_WHITE);
  int f = ls_first();
  for (int i = f; i < ls->count && i < f + LS_VIS; i++) {
    int y = LS_TOP + (i - f) * LS_ROW_H;
    if (i == ls_sel) s_fill(0, y, SW, LS_ROW_H - 2, C_SEL);
    ls->label(i, a);
    b[0] = 0;
    ls->value(i, b);
    int ty = y + (LS_ROW_H - 2 - s_text_h(T_MED)) / 2;
    int lw = s_text(SC(6), ty, a, T_MED, C_WHITE);
    s_text_rfit(SW - SC(6), ty, b, T_MED, SW - SC(14) - lw, C_FG);
  }
  // scroll marks
  if (f > 0) {                   // more rows above
    int16_t p[6] = {SW / 2 - SC(10), LS_TOP - SC(1), SW / 2 + SC(10), LS_TOP - SC(1), SW / 2, LS_TOP - SC(7)};
    s_poly(p, 3, C_WHITE);
  }
  if (f + LS_VIS < ls->count) {  // more rows below
    int16_t p[6] = {SW / 2 - SC(14), BK_Y + SC(6), SW / 2 + SC(14), BK_Y + SC(6), SW / 2, BK_Y + SC(20)};
    s_poly(p, 3, C_WHITE);
  }
}

static void ls_key(uint8_t key, uint8_t rep) {
  switch (key) {
    case K_LEFT:  ls_sel = ls_sel ? ls_sel - 1 : ls->count - 1; break;
    case K_RIGHT: ls_sel = ls_sel + 1 < ls->count ? ls_sel + 1 : 0; break;
    case K_OK:    if (!rep) ls->action(ls_sel, 0); break;
    case K_MINUS: ls->action(ls_sel, -1); break;
    case K_PLUS:  ls->action(ls_sel, +1); break;
    case K_BACK:
      if (ls->parent) {uint8_t ps = ls->parent_sel; s_goto((const s_screen_t *)ls->parent); ls_sel = ps;}
      else s_goto(&s_scr_menu);
      return;
  }
  s_dirty = 1;
}

static uint8_t ls_tap(int x, int y) {
  if (y < LS_TOP) return K_NONE;
  int i = ls_first() + (y - LS_TOP) / LS_ROW_H;
  if (i >= ls->count) return K_NONE;
  if (i != ls_sel) {ls_sel = i; s_dirty = 1; return K_NONE;}
  return s_tap_default(x, y);                 // selected row: - / OK / +
}

#define S_LIST_SCREEN(name, list) \
  static void name##_enter(void) {s_sweep_stop(); ls = &list; ls_sel = 0;} \
  static const s_screen_t name = {name##_enter, ls_draw, ls_key, ls_tap, NULL, 0};

//------------------------------------------------------------------------------
//          Calibration assistant: Open, Short, Load, (Thru), auto save
//------------------------------------------------------------------------------
static const uint16_t cal_stops[] = {60, 200, 450, 900, 1500};       // MHz, start 50 kHz
#define CAL_RANGES (int)(sizeof cal_stops / sizeof cal_stops[0])
static uint8_t cal_range = 2;                                         // set in Config

// Preset that matches the stored calibration (called at start)
static void cal_range_init(void) {
  uint32_t m = (cal_frequency1 + 500000) / 1000000;
  for (int k = 0; k < CAL_RANGES; k++) if (cal_stops[k] == m) cal_range = k;
}

enum {CW_OPEN = 0, CW_SHORT, CW_LOAD, CW_THRU, CW_DONE};
static const char * const cw_name[] = {"OPEN", "SHORT", "LOAD", "THRU"};
static uint8_t cw_step;

#define CW_BTN_Y   BK_Y
#define CW_SKIP_X  (BK_X + BK_W + SC(8))

static void cw_draw(void) {
  char buf[24];
  s_title("Calib");
  s_fill(0, CH_LINE1_Y, SW, 2, C_WHITE);
  s_fmt_range(buf, sizeof buf, STICK_CAL_START, (freq_t)cal_stops[cal_range] * 1000000);
  s_text_c(SW / 2, CH_LINE1_Y + SC(8), buf, T_MED, C_WHITE);
  // progress: O S L T
  int bw = SC(48), bx = SW / 2 - 2 * bw, by = SC(96);
  for (int i = 0; i < 4; i++) {
    bool done = i < cw_step && (i != CW_THRU || (cal_status & CALSTAT_THRU));
    int x = bx + i * bw + SC(3);
    if (done)           s_fill(x, by, bw - SC(6), SC(34), C_OK);
    else if (i == cw_step) s_fill(x, by, bw - SC(6), SC(34), C_SEL);
    s_rect(x, by, bw - SC(6), SC(34), 2, C_FG);
    char c[2] = {cw_name[i][0], 0};
    s_text_c(x + (bw - SC(6)) / 2, by + (SC(34) - s_text_h(T_MED)) / 2, c, T_MED, done ? C_BG : C_FG);
  }
  int y = SC(146);
  if (cw_step < CW_DONE) {
    s_text_c(SW / 2, y, "Connect", T_MED, C_WHITE);
    s_text_c(SW / 2, y + SC(34), cw_name[cw_step], T_BIG, C_FG);
    s_text_c(SW / 2, y + SC(82), cw_step == CW_THRU ? "port 1 to port 2" : "to port 1", T_SMALL, C_WHITE);
    if (cw_step == CW_THRU) {
      s_rect(CW_SKIP_X, CW_BTN_Y, SW / 2 - CW_SKIP_X, BK_H, 2, C_FG);
      s_text_fit((CW_SKIP_X + SW / 2) / 2, CW_BTN_Y + (BK_H - s_text_h(T_MED)) / 2, "Skip", T_MED, SW / 2 - CW_SKIP_X - SC(4), C_FG);
    }
  } else {
    s_text_c(SW / 2, y, "Calibration", T_MED, C_WHITE);
    s_text_c(SW / 2, y + SC(34), "saved", T_BIG, C_OK);
    plot_printf(buf, sizeof buf, "in slot %d", lastsaveid + 1);
    s_text_c(SW / 2, y + SC(82), buf, T_MED, C_WHITE);
  }
  s_rect(SW / 2 + SC(8), CW_BTN_Y, SW / 2 - SC(16), BK_H, 2, C_FG);
  s_text_c(SW * 3 / 4, CW_BTN_Y + (BK_H - s_text_h(T_MED)) / 2, "OK", T_MED, C_FG);
}

static void cw_finish(void) {
  cal_done();
  caldata_save(lastsaveid < SAVEAREA_MAX ? lastsaveid : 0);   // sets lastsaveid
  cw_step = CW_DONE;
}

static void cw_measure(void) {
  static const uint8_t type[] = {CAL_OPEN, CAL_SHORT, CAL_LOAD, CAL_THRU};
  if (cw_step == CW_OPEN) {                  // new calibration in the selected range
    set_sweep_points(POINTS_COUNT_DEFAULT);
    set_sweep_frequency(ST_START, STICK_CAL_START);
    set_sweep_frequency(ST_STOP, (freq_t)cal_stops[cal_range] * 1000000);
    cal_status &= CALSTAT_ENHANCED_RESPONSE;
  }
  s_popup("Measuring...");
  cal_collect(type[cw_step]);
  s_message = NULL;
  if (++cw_step == CW_DONE) cw_finish();
}

static void cw_key(uint8_t key, uint8_t rep) {
  if (rep) return;
  switch (key) {
    case K_OK:
      if (cw_step == CW_DONE) {s_goto(&s_scr_menu); return;}
      cw_measure();
      break;
    case K_RIGHT: case K_PLUS:               // skip Thru
      if (cw_step == CW_THRU) cw_finish();
      break;
    case K_BACK:                             // abort: restore the saved calibration
      if (cw_step > CW_OPEN && cw_step < CW_DONE && lastsaveid < SAVEAREA_MAX)
        caldata_recall(lastsaveid);
      s_goto(&s_scr_menu);
      return;
  }
  s_dirty = 1;
}

static uint8_t cw_tap(int x, int y) {
  if (y < CW_BTN_Y - SC(6)) return K_NONE;
  if (x >= SW / 2) return K_OK;
  if (cw_step == CW_THRU && x >= CW_SKIP_X) return K_RIGHT;
  return K_NONE;
}

static void cw_enter(void) {s_sweep_stop(); cw_step = CW_OPEN;}

static const s_screen_t s_scr_cal = {cw_enter, cw_draw, cw_key, cw_tap, NULL, 0};

//------------------------------------------------------------------------------
//                     Memory: load / save calibration slots
//------------------------------------------------------------------------------
static void mem_label(int i, char *b) {
  plot_printf(b, 20, i < SAVEAREA_MAX ? "Load %d" : "Save %d", i % SAVEAREA_MAX + 1);
}

static void mem_value(int i, char *b) {
  int id = i % SAVEAREA_MAX;
  const properties_t *p = get_properties(id);
  if (p == NULL) {strcpy(b, "empty"); return;}
  if (id == lastsaveid) *b++ = '*';
  s_fmt_range(b, 18, p->_cal_frequency0, p->_cal_frequency1);
}

static void mem_action(int i, int d) {
  if (d) return;
  int id = i % SAVEAREA_MAX;
  if (i < SAVEAREA_MAX) s_message = caldata_recall(id) == 0 ? "Loaded" : "Slot empty";
  else {caldata_save(id); s_message = "Saved";}
}

static const s_list_t mem_list = {"Memory", 2 * SAVEAREA_MAX, mem_label, mem_value, mem_action, NULL, 0};
S_LIST_SCREEN(s_scr_mem, mem_list)

//------------------------------------------------------------------------------
//                                 Config
//------------------------------------------------------------------------------
#define SPLASH_OFF    (config._reserved[1] == 1)       // Config -> Splash Off (config._reserved[1])
#ifdef __USE_RTC__
static const s_screen_t s_scr_dt;
#endif
enum {
  CF_CALRANGE = 0, CF_THEME, CF_ROTATE, CF_BW, CF_VF,
#ifdef __LCD_BRIGHTNESS__
  CF_BRIGHT,
#endif
  CF_START, CF_SPLASH,
#ifdef __USE_RTC__
  CF_DATE,
#endif
  CF_TOUCH,
#ifdef __DFU_SOFTWARE_MODE__
  CF_DFU,
#endif
  CF_SAVE, CF_COUNT
};
static const char * const cf_names[CF_COUNT] = {
  "Range", "Theme", "Rotate", "IF BW", "VF",
#ifdef __LCD_BRIGHTNESS__
  "Bright",
#endif
  "Start", "Splash",
#ifdef __USE_RTC__
  "Date/Time",
#endif
  "Touch cal",
#ifdef __DFU_SOFTWARE_MODE__
  "DFU",
#endif
  "Save",
};

static const uint16_t cf_bw[] = {
  BANDWIDTH_1000, BANDWIDTH_333, BANDWIDTH_100, BANDWIDTH_30,
#ifdef BANDWIDTH_10
  BANDWIDTH_10,
#endif
};

#ifdef __USE_RTC__
// RTC register bytes: TR = sec, min, hour; DR = day, month, year
static const uint8_t cf_rtc_byte[] = {6, 5, 4, 2, 1};
static const uint8_t cf_rtc_min[]  = {0, 1, 1, 0, 0};
static const uint8_t cf_rtc_max[]  = {99, 12, 31, 23, 59};

static int cf_rtc(int field, int d) {
  uint32_t dt[2];
  dt[0] = rtc_get_tr_bcd();
  dt[1] = rtc_get_dr_bcd();
  uint8_t *t = (uint8_t *)dt, k = cf_rtc_byte[field];
  uint8_t mask = k == 5 ? 0x1F : 0xFF;
  int v = ((t[k] & mask) >> 4) * 10 + (t[k] & 0x0F);
  if (d) {
    v += d;
    if (v > cf_rtc_max[field]) v = cf_rtc_min[field];
    if (v < cf_rtc_min[field]) v = cf_rtc_max[field];
    t[k] = (t[k] & ~mask) | ((v / 10) << 4) | (v % 10);
    rtc_set_time(dt[1], dt[0]);
  }
  return v;
}
#endif

static void cf_label(int i, char *b) {strcpy(b, cf_names[i]);}

static void cf_value(int i, char *b) {
  switch (i) {
    case CF_CALRANGE: s_fmt_range(b, 20, STICK_CAL_START, (freq_t)cal_stops[cal_range] * 1000000); break;
    case CF_THEME:  strcpy(b, s_theme_name[s_theme()]); break;
    case CF_ROTATE: strcpy(b, VNA_MODE(VNA_MODE_FLIP_DISPLAY) ? "180" : "0"); break;
    case CF_BW:     plot_printf(b, 20, "%uHz", get_bandwidth_frequency(config._bandwidth)); break;
    case CF_VF:     plot_printf(b, 20, "%u%%", velocity_factor); break;
#ifdef __LCD_BRIGHTNESS__
    case CF_BRIGHT: plot_printf(b, 20, "%u%%", config._brightness); break;
#endif
    case CF_START: {int f = s_fav(); strcpy(b, f < 0 ? "Menu" : s_tile_name[f / 4][f % 4]); break;}
    case CF_SPLASH: strcpy(b, SPLASH_OFF ? "Off" : "On"); break;
#ifdef __USE_RTC__
    case CF_DATE:
      plot_printf(b, 20, "%02d-%02d-%02d", cf_rtc(0, 0), cf_rtc(1, 0), cf_rtc(2, 0)); break;
#endif
  }
}

static void cf_action(int i, int d) {
  int step = d ? d : 1;
  switch (i) {
    case CF_CALRANGE:
      cal_range = (cal_range + CAL_RANGES + step) % CAL_RANGES;
      break;
    case CF_THEME:
      config._vna_mode = (config._vna_mode & ~THEME_MASK) | (((s_theme() + THEME_COUNT + step) % THEME_COUNT) << THEME_SHIFT);
      s_theme_apply();
      config_save();
      break;
    case CF_ROTATE:
      config._vna_mode ^= 1 << VNA_MODE_FLIP_DISPLAY;
      lcd_set_rotation(VNA_MODE(VNA_MODE_FLIP_DISPLAY) ? 3 : 1);
      config_save();
      break;
    case CF_BW: {
      int k = 0, n = sizeof cf_bw / sizeof cf_bw[0];
      while (k < n - 1 && cf_bw[k] != config._bandwidth) k++;
      set_bandwidth(cf_bw[(k + n + step) % n]);
      break;
    }
    case CF_VF:
      velocity_factor = velocity_factor + step < 30 ? 30 : velocity_factor + step > 100 ? 100 : velocity_factor + step;
      break;
#ifdef __LCD_BRIGHTNESS__
    case CF_BRIGHT: {
      int v = config._brightness + 5 * step;
      config._brightness = v < 10 ? 10 : v > 100 ? 100 : v;
      lcd_setBrightness(config._brightness);
      break;
    }
#endif
    case CF_SPLASH:
      config._reserved[1] = SPLASH_OFF ? 0 : 1;
      config_save();
      break;
    case CF_START:
      // cycle Menu, then all tiles of SWR, TOOLS, CABLE, EXTRA
      s_fav_set((s_fav() + 1 + step + FAV_PAGES * 4 + 1) % (FAV_PAGES * 4 + 1) - 1);
      break;
#ifdef __USE_RTC__
    case CF_DATE:
      if (d) return;
      s_goto(&s_scr_dt);
      return;
#endif
    case CF_TOUCH:
      if (d) return;
      stick_touch_cal();
      config_save();
      s_message = "Touch calibrated";
      break;
#ifdef __DFU_SOFTWARE_MODE__
    case CF_DFU:
      if (d) return;
      ui_enter_dfu();
      break;
#endif
    case CF_SAVE:
      if (d) return;
      config_save();
      if (lastsaveid < SAVEAREA_MAX) caldata_save(lastsaveid);   // VF is stored with the slot
      s_message = "Settings saved";
      break;
  }
}

static const s_list_t cf_list = {"Config", CF_COUNT, cf_label, cf_value, cf_action, NULL, 0};

S_LIST_SCREEN(s_scr_cfg, cf_list)

#ifdef __USE_RTC__
// Date / time sub menu of Config
static const char * const dt_names[] = {"Year", "Month", "Day", "Hour", "Min"};
static void dt_label(int i, char *b)  {strcpy(b, dt_names[i]);}
static void dt_value(int i, char *b)  {plot_printf(b, 20, "%02d", cf_rtc(i, 0));}
static void dt_action(int i, int d)   {cf_rtc(i, d ? d : 1);}
static const s_list_t dt_list = {"Date/Time", 5, dt_label, dt_value, dt_action, &s_scr_cfg, CF_DATE};
S_LIST_SCREEN(s_scr_dt, dt_list)
#endif

//------------------------------------------------------------------------------
//                    Splash screen (3 s, any key or touch skips it)
//------------------------------------------------------------------------------
#define SPLASH_MS     3000

// Ring with center (cx, cy) and radius r, drawn as 64 segments
static void s_ring(int cx, int cy, int r, int t, pixel_t c) {
  const float cs = 0.99518473f, sn = 0.09801714f;      // 2 pi / 64
  float x = r, y = 0;
  int px = cx + r, py = cy;
  for (int i = 0; i < 64; i++) {
    float nx = x * cs - y * sn; y = x * sn + y * cs; x = nx;
    int sx = cx + (int)x, sy = cy + (int)y;
    s_line(px, py, sx, sy, t, c);
    px = sx; py = sy;
  }
}

static void splash_draw(void) {
  s_text_c(SW / 2, SC(12), "EasyVNA", T_BIG, C_FG);
  // sonar ping
  int cx = SW / 2, cy = SC(118);
  s_ring(cx, cy, SC(56), 2, C_GRID);
  s_ring(cx, cy, SC(38), 2, C_WHITE);
  s_ring(cx, cy, SC(20), 3, C_FG);
  s_fill(cx - SC(4), cy - SC(4), SC(9), SC(9), C_FG);
  s_fill(cx - SC(60), cy, SC(120), 1, C_GRID);
  s_fill(cx, cy - SC(60), 1, SC(120), C_GRID);
  // quote
  static const char * const q[] = {"\"Give me a ping,", "Vasily.", "One ping only,", "please.\""};
  for (int i = 0; i < 4; i++)
    s_text_fit(SW / 2, SC(186) + i * SC(24) + (i >= 2 ? SC(6) : 0), q[i], T_SMALL, SW - SC(8), C_WHITE);
  s_text_c(SW / 2, SH - SC(22), "v" EASYVNA_VERSION "  by OE4JHW", 1, 2, C_FG);
}

static void s_splash(void) {
  if (SPLASH_OFF) return;
  s_draw_fn = splash_draw;
  s_render_all();
  operation_requested = OP_NONE;
  for (int t = 0; t < SPLASH_MS; t += 20) {
    if (operation_requested || get_buttons()) break;      // skip
    chThdSleepMilliseconds(20);
  }
  // wait until the key / touch that skipped it is released, so it does nothing else
  while (get_buttons()) chThdSleepMilliseconds(10);
  if (operation_requested & OP_TOUCH) touch_wait_release();
  last_button = get_buttons();
  last_button_down_ticks = chVTGetSystemTimeX();
  operation_requested = OP_NONE;
}

//==============================================================================
//                         Screen switching / public API
//==============================================================================
static void s_goto(const s_screen_t *scr) {
  if (s_scr == &s_scr_tdr && scr != &s_scr_tdr) props_mode = td_old_mode;
  s_scr = scr;
  s_draw_fn = scr->draw;
  s_message = NULL;
  if (scr->enter) scr->enter();
  s_dirty = 1;
}

static void s_set_portrait(void) {
  lcd_set_rotation(VNA_MODE(VNA_MODE_FLIP_DISPLAY) ? 3 : 1);
}

void stick_ui_init(void) {
  if (!stick_ui_active) return;
  s_theme_apply();
  cal_range_init();
  s_set_portrait();
  s_splash();
  s_goto(&s_scr_menu);
  int fav = s_fav();
  if (fav >= 0) {s_page = fav / 4; s_tile = fav % 4; s_goto(s_tile_scr[s_page][s_tile]);}
  s_render_all();
  s_dirty = 0;
}

// Map touch (landscape coordinates) to portrait coordinates.
// ILI9341 / ST7796S: x = ly, y = W-1-lx; ST7789 portrait is turned by 180 degree.
// The touch check in Config can turn it once more (VNA_MODE_STICK_TOUCH).
//------------------------------------------------------------------------------
// Remote tap from the PC (USB command etap): a touch at portrait coordinates that
// releases itself after a given time. Used by the input code instead of the panel.
//------------------------------------------------------------------------------
static volatile uint8_t rt_state;              // 0 none, 1 pressed (not reported), 2 down
static int16_t   rt_x, rt_y;
static systime_t rt_release;

static int s_touch_check(void) {
  if (rt_state == 1) {rt_state = 2; return EVT_TOUCH_PRESSED;}
  if (rt_state == 2) {
    if ((int32_t)(chVTGetSystemTimeX() - rt_release) >= 0) {rt_state = 0; return EVT_TOUCH_RELEASED;}
    return EVT_TOUCH_DOWN;
  }
  return touch_check();
}

static void s_touch_wait_release(void) {
  if (rt_state) {while (s_touch_check() != EVT_TOUCH_RELEASED) chThdSleepMilliseconds(10); return;}
  touch_wait_release();
}

static void s_touch_map(int lx, int ly, int *x, int *y) {
  *x = ly;
  *y = LCD_WIDTH - 1 - lx;
  if (lcd_is_st7789() ^ (VNA_MODE(VNA_MODE_STICK_TOUCH) != 0)) {
    *x = SW - 1 - *x;
    *y = SH - 1 - *y;
  }
}

static void s_touch_pos(int *x, int *y) {
  int lx, ly;
  if (rt_state) {*x = rt_x; *y = rt_y; return;}  // remote tap: already portrait
  touch_position(&lx, &ly);                       // landscape, flip applied
  s_touch_map(lx, ly, x, y);
}

// Touch calibration in portrait. The crosses are placed with the same mapping
// that is used for touches later, so touch is right on every display type.
static int16_t tc_x, tc_y;
static uint8_t tc_step;

static void tc_draw(void) {
  char buf[12];
  s_text_c(SW / 2, SH / 2 - SC(40), "Touch cal", T_BIG, C_FG);
  plot_printf(buf, sizeof buf, "%d of 2", tc_step + 1);
  s_text_c(SW / 2, SH / 2 + SC(14), "tap the cross", T_MED, C_WHITE);
  s_text_c(SW / 2, SH / 2 + SC(44), buf, T_MED, C_WHITE);
  s_fill(tc_x - SC(12), tc_y - 1, SC(25), 3, C_WHITE);
  s_fill(tc_x - 1, tc_y - SC(12), 3, SC(25), C_WHITE);
  s_rect(tc_x - SC(6), tc_y - SC(6), SC(13), SC(13), 2, C_FG);
}

void stick_touch_cal(void) {
  // calibration points in unflipped landscape coordinates (as touch_position expects)
  const int16_t lx[2] = {CALIBRATION_OFFSET, LCD_WIDTH  - 1 - CALIBRATION_OFFSET};
  const int16_t ly[2] = {CALIBRATION_OFFSET, LCD_HEIGHT - 1 - CALIBRATION_OFFSET};
  void (*old)(void) = s_draw_fn;
  s_set_portrait();
  s_message = NULL;
  s_draw_fn = tc_draw;
  for (tc_step = 0; tc_step < 2; tc_step++) {
    int fx = lx[tc_step], fy = ly[tc_step], x, y;
#ifdef __FLIP_DISPLAY__
    if (VNA_MODE(VNA_MODE_FLIP_DISPLAY)) {fx = LCD_WIDTH - 1 - fx; fy = LCD_HEIGHT - 1 - fy;}
#endif
    s_touch_map(fx, fy, &x, &y);
    tc_x = x; tc_y = y;
    s_render_all();
    while (touch_check() != EVT_TOUCH_PRESSED) chThdSleepMilliseconds(10);
    chThdSleepMilliseconds(50);
    touch_check();                                // read again when settled
    config._touch_cal[2 * tc_step + 0] = last_touch_x;
    config._touch_cal[2 * tc_step + 1] = last_touch_y;
    touch_wait_release();
  }
  s_draw_fn = old;
  s_dirty = 1;
}

// Message from USB console or SD card script: popup, closed after delay (ms)
void stick_ui_message(const char *text, uint32_t delay) {
  if (text == NULL) return;
  s_message = text;
  s_render_all();
  if (delay) {
    chThdSleepMilliseconds(delay);
    s_message = NULL;
    s_render_all();
  }
}

void stick_dfu_message(void) {
  s_set_portrait();
  s_draw_fn = NULL;
  s_message = "DFU: reset to exit";
  s_render_all();
}

// Show a popup message now (also before a long blocking operation)
static void s_popup(const char *msg) {
  s_message = msg;
  s_render_all();
}

static void s_key(uint8_t key, uint8_t rep) {
  if (s_message) {                       // any key closes a popup
    if (!rep) {s_message = NULL; s_render_all();}
    return;
  }
  if (key != K_NONE && s_scr->key) s_scr->key(key, rep);
  if (s_dirty) {s_render_all(); s_dirty = 0;}
}

static void s_process_lever(void) {
  uint16_t st = btn_check();
  if (st & EVT_BUTTON_SINGLE_CLICK) {
    // push: short, long or double
    st = btn_wait_release();
    if (st & EVT_BUTTON_DOWN_LONG) {
      s_key(K_BACK, 0);
      while (get_buttons() & BUTTON_PUSH) chThdSleepMilliseconds(10);
      last_button = get_buttons();
      last_button_down_ticks = chVTGetSystemTimeX();
      return;
    }
    if (s_scr->dbl) {
      systime_t t = chVTGetSystemTimeX();
      while (chVTGetSystemTimeX() - t < BUTTON_DOUBLE_TICKS) {
        if (get_buttons() & BUTTON_PUSH) {
          while (get_buttons() & BUTTON_PUSH) chThdSleepMilliseconds(10);
          last_button = get_buttons();
          last_button_down_ticks = chVTGetSystemTimeX();
          s_key(K_DOUBLE, 0);
          return;
        }
        chThdSleepMilliseconds(10);
      }
    }
    s_key(K_OK, 0);
    return;
  }
  if (st & (EVT_UP | EVT_DOWN)) {
    uint8_t rep = 0;
    do {
      s_key((st & EVT_UP) ? K_RIGHT : K_LEFT, rep);
      rep = 1;
    } while ((st = btn_wait_release()) & (EVT_UP | EVT_DOWN));
  }
}

#define STICK_HOLD_TICKS  MS2ST(2000)                 // press and hold on a tile: 2 s

static void s_process_touch(void) {
  int status = s_touch_check();
  if (status != EVT_TOUCH_PRESSED) return;
  int x, y;
  s_touch_pos(&x, &y);
  // Main menu tile: short tap starts it (on release), press and hold toggles the favorite
  if (!s_message && s_scr == &s_scr_menu && y >= MN_TILE_TOP && y < MN_TILE_BOT) {
    s_tile = s_menu_hit(x, y);
    s_render_all();
    systime_t t0 = chVTGetSystemTimeX();
    bool held = false;
    while (s_touch_check() != EVT_TOUCH_RELEASED) {
      if (!held && chVTGetSystemTimeX() - t0 > STICK_HOLD_TICKS && s_page < FAV_PAGES) {
        held = true;
        int idx = s_page * 4 + s_tile;
        s_fav_set(s_fav() == idx ? -1 : idx);
        static char msg[20];
        plot_printf(msg, sizeof msg, "Start: %s", s_fav() < 0 ? "Menu" : s_tile_name[s_page][s_tile]);
        s_message = msg;
        s_render_all();
      }
      chThdSleepMilliseconds(10);
    }
    if (held) {chThdSleepMilliseconds(600); s_message = NULL; s_render_all();}
    else s_key(K_OK, 0);
    return;
  }
  // Main menu page tab: arrows change the page, the page name in the middle:
  // hold 2 s = turn the screen by 180 degree, 5 quick taps = tiles / list view
  if (!s_message && s_scr == &s_scr_menu && y >= MN_TILE_BOT) {
    if (x < MN_ARROW_W || x >= SW - MN_ARROW_W) {
      s_key(x < MN_ARROW_W ? K_MINUS : K_PLUS, 0);
      s_touch_wait_release();
      return;
    }
    static systime_t last_tap;
    static uint8_t taps;
    systime_t t0 = chVTGetSystemTimeX();
    bool held = false;
    while (s_touch_check() != EVT_TOUCH_RELEASED) {
      if (!held && chVTGetSystemTimeX() - t0 > STICK_HOLD_TICKS) {
        held = true;
        config._vna_mode ^= 1 << VNA_MODE_FLIP_DISPLAY;
        s_set_portrait();
        config_save();
        s_render_all();
      }
      chThdSleepMilliseconds(10);
    }
    if (held) {taps = 0; return;}
    taps = (chVTGetSystemTimeX() - last_tap < MS2ST(700)) ? taps + 1 : 1;
    last_tap = chVTGetSystemTimeX();
    if (taps >= 5) {
      taps = 0;
      config._vna_mode ^= 1 << VNA_MODE_STICK_LIST;
      config_save();
      s_render_all();
    }
    return;
  }
  uint8_t key;
  if (s_message) key = K_OK;
  else if (s_scr != &s_scr_menu && s_back_hit(x, y)) key = K_BACK;
  else key = s_scr->tap ? s_scr->tap(x, y) : s_tap_default(x, y);
  if (key == K_NONE) {
    if (s_dirty) {s_render_all(); s_dirty = 0;}
    s_touch_wait_release();
    return;
  }
  s_key(key, 0);
  // hold: repeat for value keys
  systime_t t0 = chVTGetSystemTimeX();
  uint8_t repeatable = key != K_OK && key != K_BACK;
  while (s_touch_check() != EVT_TOUCH_RELEASED) {
    if (repeatable && chVTGetSystemTimeX() - t0 > BUTTON_DOWN_LONG_TICKS) {
      s_key(key, 1);
      chThdSleepMilliseconds(60);
    } else
      chThdSleepMilliseconds(10);
  }
}

// USB: "easy" -> identification for PC software (printed in main.c)
const char *stick_version(void) {return EASYVNA_VERSION;}

// USB: "etap x y [ms]" -> tap at portrait coordinates, held for ms (default 100)
void stick_cmd_tap(int x, int y, int ms) {
  if ((uint32_t)x >= SW || (uint32_t)y >= SH) return;
  rt_x = x; rt_y = y;
  rt_release = chVTGetSystemTimeX() + MS2ST(ms < 50 ? 50 : ms);
  rt_state = 1;
  operation_requested |= OP_TOUCH;
}

// USB: "ekey name" -> key of the Stick (runs in the UI thread)
bool stick_cmd_key(const char *name) {
  static const char * const names[] = {"left", "right", "minus", "plus", "ok", "back", "double"};
  static const uint8_t keys[] = {K_LEFT, K_RIGHT, K_MINUS, K_PLUS, K_OK, K_BACK, K_DOUBLE};
  for (uint32_t i = 0; i < sizeof keys; i++)
    if (strcmp(name, names[i]) == 0) {s_key(keys[i], 0); return true;}
  return false;
}

bool stick_ui_pending(void) {return rt_state == 1;}

void stick_ui_input(void) {
  if (operation_requested & OP_LEVER) s_process_lever();
  if (operation_requested & OP_TOUCH) s_process_touch();
}

// Called from sweep thread after each loop
void stick_ui_draw(bool completed) {
  // Data of a sweep started before an input changed the range is invalid
  if (s_range_changed) {s_range_changed = 0; completed = false;}
  if (completed && s_scr->data) s_scr->data();
  // Range changes made by data() (Multi scan) apply to the next, fresh sweep
  s_range_changed = 0;
  // single sweep interrupted by input -> continue it
  if (!completed && s_once && !(sweep_mode & SWEEP_ONCE)) sweep_mode |= SWEEP_ONCE;
  if (completed && s_once) s_once = 0;
  // blink run indicator in single mode
  if (s_scr == &s_scr_single && (sweep_mode & SWEEP_ENABLE)) s_render(0, CH_LINE1_Y);
  if (s_dirty) {s_render_all(); s_dirty = 0;}
}

#endif // __STICK_UI__

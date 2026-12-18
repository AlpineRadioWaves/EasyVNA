/*
 * EasyVNA XP - task based user interface for the NanoVNA
 * (successor layout of EasyVNA CLASSIC, vna_modules/stick_ui.c)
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
enum {CI_BG = 0, CI_FG, CI_TEXT, CI_GRID, CI_DIM, CI_SEL, CI_MARK, CI_LOW, CI_OK,
      CI_CARD, CI_SUB, CI_WARN, CI_OKBG, CI_COUNT};
#define THEME_COUNT   4
#define THEME_SHIFT   12
#define THEME_MASK    (3 << THEME_SHIFT)
static const char * const s_theme_name[THEME_COUNT] = {"Orange", "Black/White", "White/Black", "Green"};
static const pixel_t s_themes[THEME_COUNT][CI_COUNT] = {
  // background, action / accent, values, lines, out of band, focus, min marker, bad, good,
  // card, labels, fair, good background
  {RGB565( 11, 11, 11), RGB565(255,138,  0), RGB565(255,255,255), RGB565( 46, 46, 46), RGB565( 30, 30, 30),
   RGB565(106,106,106), RGB565( 61,220,132), RGB565(255, 77, 77), RGB565( 61,220,132),
   RGB565( 26, 26, 26), RGB565(189,189,189), RGB565(255,210, 63), RGB565( 30, 58, 42)},
  {RGB565(255,255,255), RGB565(  0,  0,  0), RGB565( 20, 20, 20), RGB565(200,200,200), RGB565(230,230,230),
   RGB565(190,190,190), RGB565(  0,150,  0), RGB565(220,  0,  0), RGB565(  0,150,  0),
   RGB565(240,240,240), RGB565( 90, 90, 90), RGB565(180,140,  0), RGB565(210,240,210)},
  {RGB565(  0,  0,  0), RGB565(255,255,255), RGB565(255,255,255), RGB565( 58, 58, 58), RGB565( 30, 30, 30),
   RGB565( 80, 80, 80), RGB565(  0,220,  0), RGB565(255, 64, 64), RGB565(  0,220,  0),
   RGB565( 26, 26, 26), RGB565(176,176,176), RGB565(255,210, 63), RGB565( 16, 48, 16)},
  {RGB565(  0,  0,  0), RGB565(160,255,  0), RGB565(255,255,255), RGB565( 46, 58, 46), RGB565( 24, 36, 10),
   RGB565( 60,100,  0), RGB565(  0,200,255), RGB565(255, 80, 80), RGB565(  0,200,255),
   RGB565( 20, 28, 12), RGB565(176,192,160), RGB565(255,210, 63), RGB565( 12, 44, 60)},
};
static pixel_t s_col[CI_COUNT];

#define C_BG          s_col[CI_BG]
#define C_FG          s_col[CI_FG]                  // accent: actions, curves, headings
#define C_WHITE       s_col[CI_TEXT]                // values
#define C_GRID        s_col[CI_GRID]                // lines, borders
#define C_DIM         s_col[CI_DIM]                 // out of band stripes
#define C_SEL         s_col[CI_SEL]                 // inactive borders
#define C_MARK        s_col[CI_MARK]                // minimum marker
#define C_LOW         s_col[CI_LOW]                 // bad result / warnings
#define C_OK          s_col[CI_OK]                  // good result
#define C_CARD        s_col[CI_CARD]                // card background
#define C_SUB         s_col[CI_SUB]                 // labels
#define C_WARN        s_col[CI_WARN]                // fair result
#define C_OKBG        s_col[CI_OKBG]                // background of done steps

static int  s_theme(void) {return (config._vna_mode & THEME_MASK) >> THEME_SHIFT;}
static void s_theme_apply(void) {memcpy(s_col, s_themes[s_theme()], sizeof s_col);}

// Special glyphs inside strings (drawn as vectors)
#define G_MIN         "\x01"                     // "^" minimum sign
#define G_PM          "\x02"                     // "+-"
#define G_LARR        "\x03"                     // left triangle
#define G_RARR        "\x04"                     // right triangle
#define G_AT          "\x05"                     // "@"
#define G_DOT         "\x06"                     // middle dot (header separator)
#define G_CHECK       "\x07"                     // check mark

// Calibration range used when calibration is started from EasyVNA
#define EASYVNA_VERSION     "0.6.3"              // USB protocol level (same as CLASSIC)
#define XP_VERSION          "0.2.0"              // EasyVNA XP version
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

// Rounded box filled with c (corner radius r)
static int s_isqrt(int v) {int r = 0; while ((r + 1) * (r + 1) <= v) r++; return r;}
static void s_rfill(int x, int y, int w, int h, int r, pixel_t c) {
  if (r * 2 > h) r = h / 2;
  if (r * 2 > w) r = w / 2;
  int y0 = y < band_y0 ? band_y0 : y, y1 = y + h > band_y1 ? band_y1 : y + h;
  for (int yy = y0; yy < y1; yy++) {
    int d = yy - y < r ? r - (yy - y) : yy - (y + h - 1 - r);   // distance into the corner
    int in = d > 0 ? r - s_isqrt(r * r - d * d) : 0;
    s_fill(x + in, yy, w - 2 * in, 1, c);
  }
}
// Card: rounded box, fill f, border b of thickness t (t = 0: no border)
static void s_card(int x, int y, int w, int h, int r, pixel_t f, pixel_t b, int t) {
  if (t) {s_rfill(x, y, w, h, r, b); s_rfill(x + t, y + t, w - 2 * t, h - 2 * t, r > t ? r - t : 0, f);}
  else s_rfill(x, y, w, h, r, f);
}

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
      case 6: s_fill(x + gw / 2 - t, y + h / 2 - t, 2 * t, 2 * t, c); break;     // middle dot
      case 7:                                                                     // check mark
        s_line(x, y + h / 2, x + gw / 3, y + h - 2 * t, t + 1, c);
        s_line(x + gw / 3, y + h - 2 * t, x + gw - 1, y + h / 5, t + 1, c);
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
  int h = SC(56), y = SH / 2 - h / 2;
  s_card(SC(12), y, SW - SC(24), h, SC(8), C_CARD, C_FG, 2);
  s_text_fit(SW / 2, y + (h - s_text_h(T_SMALL)) / 2, s_message, T_SMALL, SW - SC(36), C_WHITE);
}

static void s_render(int y0, int y1) {
  for (int y = y0; y < y1; y += SBAND_H) {
    band_y0 = y;
    band_y1 = y + SBAND_H > y1 ? y1 : y + SBAND_H;
    s_fill(0, band_y0, SW, band_y1 - band_y0, C_BG);
    if (s_draw_fn) s_draw_fn();
    if (s_draw_fn && s_draw_fn != tc_draw && s_draw_fn != splash_draw) s_draw_back();   // XP bottom bar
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

// SWR scale: linear 1.0 .. 3.0 (above 3 at the top), grid at 1.5, 2.0 and 3.0
static const float swr_grid[] = {1.5f, 2.0f, 3.0f};
#define SWR_GRID_N (sizeof(swr_grid) / sizeof(swr_grid[0]))
static const char * const swr_grid_txt[] = {"1.5", "2.0", "3.0"};

static int s_swr_y(float swr, int top, int bottom) {
  if (swr <= 1.0f) return bottom;
  if (swr >= 3.0f) return top;
  return bottom - (int)((swr - 1.0f) * (bottom - top) / 2.0f);
}

// Frequency in MHz, trailing zeros removed: "145.08", "7.1"
static void s_fmt_f(char *buf, int len, freq_t f) {
  uint32_t khz = (f + 500) / 1000;
  plot_printf(buf, len, "%u.%03u", khz / 1000, khz % 1000);
  int n = strlen(buf);
  while (n > 2 && buf[n - 1] == '0' && buf[n - 2] != '.') buf[--n] = 0;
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
enum {K_NONE = 0, K_LEFT, K_RIGHT, K_MINUS, K_PLUS, K_OK, K_BACK, K_DOUBLE, K_MORE};

typedef struct {
  void    (*enter)(void);
  void    (*draw)(void);
  void    (*key)(uint8_t key, uint8_t repeat);
  uint8_t (*tap)(int x, int y);          // returns key to emit, K_NONE = handled
  void    (*data)(void);                 // sweep completed
  uint8_t  dbl;                          // detect double click on push
  const char *act;                       // bottom bar: middle button (K_OK)
  const char *more;                      // bottom bar: right button (K_MORE), NULL = not used
} s_screen_t;

static const s_screen_t *s_scr;
static const s_screen_t s_scr_menu;
static void s_goto(const s_screen_t *scr);
static void s_back(void);

static void s_set_portrait(void);
static void s_popup(const char *msg);
static void s_touch_pos(int *x, int *y);
void stick_touch_cal(void);

// Bottom bar and the usable height above it, header on top
#define BB_H           SC(40)
#define SHB            (SH - BB_H)
#define HD_H           SC(28)

// Shared layout of chart screens: header, range line (tap = edit), chart, value card
#define CH_TITLE_Y     SC(4)
#define CH_LINE1_Y     SC(58)                         // content starts here
static int16_t s_ch_top = SC(66);                     // chart top, HAM moves it down
#define CH_TOP         s_ch_top
#define CH_BOTTOM      (SHB - SC(58))
#define CH_LEFT        SC(8)
#define CH_RIGHT       (SW - SC(8))
#define CH_LINE2_Y     (SHB - SC(40))                 // value card
#define CH_VALUE_Y     (SHB - SC(32))

// XP bottom bar on every screen: BACK | main action | MORE (same place everywhere)
#define BOT_CX         (SW / 2)
#define BOT_W          (SW - SC(8))
static uint8_t s_bar_hi;                              // main action shown as active (HOLD on)
static const char *s_act_ovr, *s_more_ovr;            // labels set by a draw function (NULL = static)
static uint8_t s_more_off;                            // right button not usable now
static uint8_t s_pill_busy;                           // calibration running: "CAL ..."

enum {BT_OUTLINE = 0, BT_PRIMARY, BT_ACTIVE, BT_OFF};
static void s_bar_btn(int i, const char *t, int st) {
  int g = SC(5), m = SC(6), bw = (SW - 2 * m - 2 * g) / 3;
  int x = m + i * (bw + g), y = SHB + SC(1), bh = BB_H - SC(7), r = SC(6);
  pixel_t tc;
  switch (st) {
    case BT_PRIMARY: s_rfill(x, y, bw, bh, r, C_FG);              tc = C_BG;  break;
    case BT_ACTIVE:  s_rfill(x, y, bw, bh, r, C_WHITE);           tc = C_BG;  break;
    case BT_OFF:     s_card(x, y, bw, bh, r, C_DIM, C_GRID, 2);   tc = C_SEL; break;
    default:         s_card(x, y, bw, bh, r, C_CARD, C_FG, 2);    tc = C_FG;  break;
  }
  if (t) s_text_fit(x + bw / 2, y + (bh - s_text_h(T_SMALL)) / 2, t, T_SMALL, bw - SC(8), tc);
}

static void s_draw_back(void) {
  const char *more = s_more_ovr ? s_more_ovr : s_scr->more;
  s_bar_btn(0, "BACK", s_scr == &s_scr_menu ? BT_OFF : BT_OUTLINE);
  s_bar_btn(1, s_act_ovr ? s_act_ovr : s_scr->act, s_bar_hi ? BT_ACTIVE : BT_PRIMARY);
  s_bar_btn(2, more, s_more_off || !more ? BT_OFF : BT_OUTLINE);
}

// Calibration state: 0 = no calibration, 1 = sweep inside the calibrated range, 2 = outside
static int s_cal_state(void) {
  if (!(cal_status & CALSTAT_APPLY)) return 0;
  return get_sweep_frequency(ST_START) + 1 >= cal_frequency0 && get_sweep_frequency(ST_STOP) <= cal_frequency1 + 1 ? 1 : 2;
}

// Calibration pill, right aligned at rx: green CAL ok, yellow outside / running, red none
static int s_cal_pill(int rx) {
  static const char * const txt[] = {"NO CAL", "CAL " G_CHECK, "CAL ?", "CAL ..."};
  int st = s_pill_busy ? 3 : s_cal_state();
  pixel_t bg = st == 1 ? C_OK : st == 0 ? C_LOW : C_WARN;
  int w = s_text_w(txt[st], 1, 1) + SC(12), h = SC(17), x = rx - w;
  s_rfill(x, SC(5), w, h, SC(4), bg);
  s_text(x + SC(6), SC(5) + (h - s_text_h(1, 1)) / 2, txt[st], 1, 1, st == 0 ? C_WHITE : C_BG);
  return x;
}

static void s_hdr_title(char *buf, int len, const char *extra);
// Header: "GROUP · NAME [· extra]" in the accent color, calibration pill on the right
static void s_title(const char *extra) {
  char t[40];
  s_hdr_title(t, sizeof t, extra);
  int px = s_cal_pill(SW - SC(8));
  int sx = 2;
  while (sx > 1 && s_text_w(t, sx, 2) > px - SC(14)) sx--;
  s_text(SC(8), SC(4), t, sx, 2, C_FG);
  s_fill(0, HD_H - 2, SW, 2, C_GRID);
}

// Tappable value under the header (frequency, range): accent color, dashed underline
static void s_range_line(const char *t) {
  int w = s_text_w(t, T_SMALL), x = SW / 2 - w / 2, y = HD_H + SC(5);
  s_text(x, y, t, T_SMALL, C_FG);
  for (int k = 0; k < w; k += SC(6)) s_fill(x + k, y + s_text_h(T_SMALL) + SC(2), SC(4), 2, C_FG);
}

// Value card: label left, value right (or centered without label)
static void s_value_card(int x, int y, int w, int h, const char *label, const char *value, pixel_t vc) {
  s_card(x, y, w, h, SC(6), C_CARD, 0, 0);
  if (!label) {s_text_fit(x + w / 2, y + (h - s_text_h(T_SMALL)) / 2, value, T_SMALL, w - SC(10), vc); return;}
  s_text(x + SC(6), y + SC(4), label, 1, 1, C_SUB);
  s_text_rfit(x + w - SC(6), y + h - s_text_h(T_SMALL) - SC(3), value, T_SMALL, w - SC(12), vc);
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
      s_text_r(CH_RIGHT - SC(2), y + SC(2), swr_grid_txt[i], 1, 1, C_SUB);
    }
  } else {
    for (int i = 1; i <= n; i++) {
      float v = ch_lo + (ch_hi - ch_lo) * i / n;
      int y = s_ymap(v);
      s_fill(CH_LEFT, y, w, 1, C_GRID);
      plot_printf(buf, sizeof buf, fmt, v);
      s_text_r(CH_RIGHT - SC(2), y + SC(2), buf, 1, 1, C_SUB);
    }
  }
  s_fill(CH_LEFT, CH_BOTTOM, w, 2, C_SEL);
}

// Frequency labels below the chart: start, center, stop
static void s_chart_xlabels(void) {
  char b[12];
  int y = CH_BOTTOM + SC(4);
  s_fmt_f(b, sizeof b, get_sweep_frequency(ST_START)); s_text(CH_LEFT, y, b, 1, 1, C_SUB);
  s_fmt_f(b, sizeof b, (get_sweep_frequency(ST_START) + get_sweep_frequency(ST_STOP)) / 2); s_text_c(SW / 2, y, b, 1, 1, C_WHITE);
  s_fmt_f(b, sizeof b, get_sweep_frequency(ST_STOP));  s_text_r(CH_RIGHT, y, b, 1, 1, C_SUB);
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
    if (i) s_line(px, py, x, y, SC(2) + 1, c);
    px = x; py = y;
  }
}

static void s_set_swr_axis(void) {ch_lin = false;}
static void s_set_lin_axis(float lo, float hi) {ch_lin = true; ch_lo = lo; ch_hi = hi;}

static void s_draw_chart_frame(const char *title, const char *value) {
  s_ch_top = SC(66);
  s_more_ovr = s_loop ? "STOP" : NULL;
  s_title(NULL);
  s_range_line(title);
  s_value_card(SC(6), CH_LINE2_Y, SW - SC(12), SC(34), NULL, value, C_WHITE);
}

//------------------------------------------------------------------------------
//                     Main menu (tasks) and group lists
//------------------------------------------------------------------------------
static const s_screen_t s_scr_single, s_scr_multi, s_scr_ham, s_scr_free, s_scr_info;
static const s_screen_t s_scr_bound, s_scr_tdr, s_scr_rx, s_scr_rloss;
static const s_screen_t s_scr_stub, s_scr_clen, s_scr_cimp, s_scr_closs;
static const s_screen_t s_scr_smith, s_scr_s21, s_scr_zabs, s_scr_phase;
static const s_screen_t s_scr_cal, s_scr_mem, s_scr_cfg, s_scr_grp;

enum {G_ANT = 0, G_CABLE, G_PARTS, G_EXPERT, G_DEVICE, G_COUNT};
#define G_ITEMS        5
static const char * const g_name[G_COUNT] = {"ANTENNA", "CABLE", "PARTS", "EXPERT", "DEVICE"};
static const char * const g_sub[G_COUNT]  = {"Single HAM Multi", "Length TDR Loss", "R+X |Z| RLoss", "Smith S21 Phase", "Cal Memory Setup"};

typedef struct {
  const char *name, *info;
  const s_screen_t *scr;
} g_item_t;

static const g_item_t g_items[G_COUNT][G_ITEMS] = {
  {{"Single", "one freq.",    &s_scr_single}, {"HAM",    "band SWR",     &s_scr_ham},
   {"Multi",  "all bands",    &s_scr_multi},  {"Free",   "any range",    &s_scr_free},
   {"Bound",  "SWR bandw.",   &s_scr_bound}},
  {{"Length", "cable length", &s_scr_clen},   {"TDR",    "fault dist.",  &s_scr_tdr},
   {"Loss",   "cable loss",   &s_scr_closs},  {"Imped.", "cable Z0",     &s_scr_cimp},
   {"Stub",   "stub tuning",  &s_scr_stub}},
  {{"R+X",    "R and X",      &s_scr_rx},     {"|Z|",    "impedance",    &s_scr_zabs},
   {"RLoss",  "return loss",  &s_scr_rloss}},
  {{"Smith",  "Smith chart",  &s_scr_smith},  {"S21",    "port 2 dB",    &s_scr_s21},
   {"Phase",  "S11 phase",    &s_scr_phase}},
  {{"Calib",  "calibrate",    &s_scr_cal},    {"Memory", "cal slots",    &s_scr_mem},
   {"Config", "settings",     &s_scr_cfg},    {"Info",   "version",      &s_scr_info}},
};
static const uint8_t g_count[G_COUNT] = {5, 5, 3, 3, 4};
static uint8_t s_grp, s_item;                    // focused group (main menu), item (group list)

#define MN_TILE_TOP    (HD_H + SC(6))
#define MN_TILE_BOT    (SHB - SC(4))
#define MN_GAP         SC(6)
#define MN_ROW_H       ((MN_TILE_BOT - MN_TILE_TOP - 2 * MN_GAP) * 20 / 63)   // rows 1.15 : 1 : 1
#define MN_ROW0_H      (MN_TILE_BOT - MN_TILE_TOP - 2 * MN_GAP - 2 * MN_ROW_H)

// Header text of the current screen: "GROUP · NAME [· extra]"
static void s_hdr_title(char *buf, int len, const char *extra) {
  const char *g = NULL, *n = NULL;
  for (int i = 0; i < G_COUNT && !g; i++)
    for (int k = 0; k < g_count[i]; k++)
      if (g_items[i][k].scr == s_scr) {g = g_name[i]; n = g_items[i][k].name; break;}
  if (g) plot_printf(buf, len, extra ? "%s " G_DOT " %s " G_DOT " %s" : "%s " G_DOT " %s", g, n, extra);
  else   plot_printf(buf, len, "%s", extra ? extra : "");
  for (char *p = buf; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
}

// Favorite = start screen after power on, stored in config._reserved[0]:
// 0 = main menu, 0xC0 | (group * 8 + item). CLASSIC values (0x80 | n) are ignored.
#define FAV_GROUPS     G_DEVICE                          // DEVICE items can not be a favorite
static void mu_star(int cx, int cy, int r, bool filled, pixel_t c);

static int s_fav(void) {
  uint8_t v = config._reserved[0];
  if ((v & 0xC0) != 0xC0) return -1;
  int g = (v & 0x3F) >> 3, i = v & 7;
  return g < FAV_GROUPS && i < g_count[g] ? (v & 0x3F) : -1;
}

static void s_fav_set(int idx) {
  config._reserved[0] = idx < 0 ? 0 : 0xC0 | idx;
  config_save();
}

static const char *s_fav_name(void) {
  int f = s_fav();
  return f < 0 ? "Menu" : g_items[f >> 3][f & 7].name;
}

static void s_fav_toggle(void) {
  static char msg[20];
  int idx = s_grp * 8 + s_item;
  if (s_grp >= FAV_GROUPS) {s_message = "Not as start"; return;}
  s_fav_set(s_fav() == idx ? -1 : idx);
  plot_printf(msg, sizeof msg, "Start: %s", s_fav_name());
  s_message = msg;
}

static void s_draw_battery(int rx) {
  int16_t vbat = adc_vbat_read();
  int w = SC(22), h = SC(11), x = rx - w - SC(3), y = SC(8);
  pixel_t c = vbat < 3300 ? C_LOW : C_SUB;
  int pct = (vbat - 3200) * 100 / (4100 - 3200);
  if (pct < 0) pct = 0; else if (pct > 100) pct = 100;
  s_rect(x, y, w, h, 2, c);
  s_fill(x + w, y + h / 4, SC(3), h / 2, c);
  s_fill(x + 3, y + 3, pct * (w - 6) / 100, h - 6, c);
  char b[8];
  plot_printf(b, sizeof b, "%d%%", pct);
  s_text_r(x - SC(5), SC(8), b, 1, 1, c);
}

// Tile of the main menu: 0 = ANTENNA (full width), 1..4 = 2 x 2
static void s_tile_rect(int i, int *x, int *y, int *w, int *h) {
  int m = SC(8);
  if (i == 0) {*x = m; *y = MN_TILE_TOP; *w = SW - 2 * m; *h = MN_ROW0_H; return;}
  *w = (SW - 2 * m - MN_GAP) / 2;
  *h = MN_ROW_H;
  *x = (i - 1) & 1 ? SW - m - *w : m;
  *y = MN_TILE_TOP + MN_ROW0_H + MN_GAP + ((i - 1) / 2) * (MN_ROW_H + MN_GAP);
}

static int s_tile_hit(int x, int y) {
  if (y < MN_TILE_TOP + MN_ROW0_H + MN_GAP / 2) return 0;
  int r = (y - MN_TILE_TOP - MN_ROW0_H - MN_GAP) / (MN_ROW_H + MN_GAP);
  return 1 + (r > 1 ? 1 : r) * 2 + (x >= SW / 2);
}

// Line icons of the tasks (24 x 24 design, top left at x, y, size s)
static void s_icon(int i, int x, int y, int s, pixel_t c) {
  #define IX(v) (x + (v) * s / 24)
  #define IY(v) (y + (v) * s / 24)
  int t = s >= SC(30) ? SC(3) : SC(2);
  switch (i) {
    case G_ANT:                                          // antenna with waves
      s_line(IX(12), IY(23), IX(12), IY(9), t, c);
      s_line(IX(12), IY(9), IX(6), IY(2), t, c);  s_line(IX(12), IY(9), IX(18), IY(2), t, c);
      s_line(IX(12), IY(9), IX(9), IY(2), t, c);  s_line(IX(12), IY(9), IX(15), IY(2), t, c);
      s_line(IX(4), IY(8), IX(3), IY(12), t, c);  s_line(IX(3), IY(12), IX(4), IY(16), t, c);
      s_line(IX(20), IY(8), IX(21), IY(12), t, c); s_line(IX(21), IY(12), IX(20), IY(16), t, c);
      break;
    case G_CABLE: {                                      // cable arc with two plugs
      static const int8_t p[] = {3,18, 5,11, 8,7, 12,6, 16,7, 19,11, 21,18};
      for (int k = 0; k < 6; k++) s_line(IX(p[2*k]), IY(p[2*k+1]), IX(p[2*k+2]), IY(p[2*k+3]), t, c);
      s_fill(IX(1), IY(17), IX(5) - IX(1), IY(21) - IY(17), c);
      s_fill(IX(19), IY(17), IX(23) - IX(19), IY(21) - IY(17), c);
      break;
    }
    case G_PARTS: {                                      // resistor zigzag
      static const int8_t p[] = {1,12, 6,12, 8,7, 11,17, 14,7, 17,17, 19,12, 23,12};
      for (int k = 0; k < 7; k++) s_line(IX(p[2*k]), IY(p[2*k+1]), IX(p[2*k+2]), IY(p[2*k+3]), t, c);
      break;
    }
    case G_EXPERT:                                       // Smith chart
      s_ring(IX(12), IY(12), s * 9 / 24, t, c);
      s_ring(IX(16), IY(12), s * 5 / 24, t, c);
      s_fill(IX(3), IY(12) - t / 2, IX(21) - IX(3), t, c);
      break;
    default:                                             // gear
      s_ring(IX(12), IY(12), s * 4 / 24, t, c);
      for (int k = 0; k < 8; k++) {
        static const int8_t d[8][2] = {{0,-1},{1,-1},{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1}};
        int a = d[k][0] && d[k][1] ? 5 : 7, b = d[k][0] && d[k][1] ? 7 : 10;
        s_line(IX(12 + d[k][0] * a), IY(12 + d[k][1] * a), IX(12 + d[k][0] * b), IY(12 + d[k][1] * b), t, c);
      }
      break;
  }
  #undef IX
  #undef IY
}

static void s_menu_draw(void) {
  // header: name, calibration, battery
  int xe = s_text(SC(8), SC(4), "EasyVNA", T_SMALL, C_FG);
  s_text(xe + SC(4), SC(10), "XP", 1, 1, C_SUB);
  s_draw_battery(SW - SC(6));
  s_cal_pill(SW - SC(66));
  s_fill(0, HD_H - 2, SW, 2, C_GRID);
  int fav = s_fav();
  for (int i = 0; i < G_COUNT; i++) {
    int x, y, w, h;
    s_tile_rect(i, &x, &y, &w, &h);
    if (i == s_grp) s_card(x, y, w, h, SC(8), C_CARD, C_WHITE, 2);
    else            s_card(x, y, w, h, SC(8), C_CARD, C_GRID, 1);
    if (i == 0) {                                        // big tile: icon left, name and sub text
      int is = SC(34);
      s_icon(i, x + SC(12), y + (h - is) / 2, is, C_FG);
      s_text(x + SC(56), y + h / 2 - s_text_h(T_SMALL) - SC(1), g_name[i], T_SMALL, C_FG);
      s_text(x + SC(56), y + h / 2 + SC(5), g_sub[i], 1, 1, C_SUB);
    } else {                                             // small tile: icon top left, text bottom left
      s_icon(i, x + SC(9), y + SC(8), SC(20), C_FG);
      s_text(x + SC(9), y + h - SC(38), g_name[i], T_SMALL, C_FG);
      s_text(x + SC(9), y + h - SC(15), g_sub[i], 1, 1, C_SUB);
    }
    if (fav >= 0 && (fav >> 3) == i) mu_star(x + w - SC(12), y + SC(12), SC(6), true, C_WARN);
  }
}

static void s_menu_key(uint8_t key, uint8_t rep) {
  if (rep) return;
  switch (key) {
    case K_LEFT:  case K_MINUS: s_grp = (s_grp + G_COUNT - 1) % G_COUNT; break;
    case K_RIGHT: case K_PLUS:  s_grp = (s_grp + 1) % G_COUNT; break;
    case K_OK:    s_item = 0; s_goto(&s_scr_grp); return;
    case K_MORE:                                         // turn the screen by 180 degree
      config._vna_mode ^= 1 << VNA_MODE_FLIP_DISPLAY;
      s_set_portrait();
      config_save();
      break;
  }
  s_dirty = 1;
}

static uint8_t s_menu_tap(int x, int y) {
  if (y < MN_TILE_TOP) return K_NONE;                  // status line
  s_grp = s_tile_hit(x, y);
  return K_OK;
}

static void s_menu_enter(void) {s_sweep_stop();}

static const s_screen_t s_scr_menu = {s_menu_enter, s_menu_draw, s_menu_key, s_menu_tap, NULL, 0, "OK", "ROTATE"};

// Group list: the measurements of one task, one card per row
#define GR_TOP         (HD_H + SC(8))
#define GR_GAP         SC(5)
#define GR_ROW_H       ((SHB - SC(4) - GR_TOP) / G_ITEMS)

static void s_grp_draw(void) {
  char t[12];
  plot_printf(t, sizeof t, "%s", g_name[s_grp]);
  s_title(t);
  int fav = s_fav();
  for (int i = 0; i < g_count[s_grp]; i++) {
    int y = GR_TOP + i * GR_ROW_H, h = GR_ROW_H - GR_GAP, x = SC(8), w = SW - SC(16);
    s_card(x, y, w, h, SC(7), C_CARD, i == s_item ? C_WHITE : C_GRID, i == s_item ? 2 : 1);
    int xe = s_text(x + SC(10), y + (h - s_text_h(T_SMALL)) / 2, g_items[s_grp][i].name, T_SMALL, C_FG);
    bool star = fav == s_grp * 8 + i;
    if (star) mu_star(x + w - SC(14), y + h / 2, SC(6), true, C_WARN);
    int rx = x + w - (star ? SC(26) : SC(10));
    s_text_rfit(rx, y + (h - s_text_h(1, 1)) / 2, g_items[s_grp][i].info, 1, 1, rx - xe - SC(8), C_SUB);
  }
}

static void s_grp_key(uint8_t key, uint8_t rep) {
  if (rep) return;
  switch (key) {
    case K_LEFT:  case K_MINUS: s_item = s_item ? s_item - 1 : g_count[s_grp] - 1; break;
    case K_RIGHT: case K_PLUS:  s_item = s_item + 1 < g_count[s_grp] ? s_item + 1 : 0; break;
    case K_OK:    s_goto(g_items[s_grp][s_item].scr); return;
    case K_MORE:  s_fav_toggle(); break;
    case K_BACK:  s_goto(&s_scr_menu); return;
  }
  s_dirty = 1;
}

static int s_grp_hit(int y) {
  int i = (y - GR_TOP) / GR_ROW_H;
  return y < GR_TOP || i >= g_count[s_grp] ? -1 : i;
}

static uint8_t s_grp_tap(int x, int y) {
  (void)x;
  int i = s_grp_hit(y);
  if (i < 0) return K_NONE;
  s_item = i;
  return K_OK;
}

static void s_grp_enter(void) {s_sweep_stop();}

static const s_screen_t s_scr_grp = {s_grp_enter, s_grp_draw, s_grp_key, s_grp_tap, NULL, 0, "OPEN", "FAV"};

// BACK from a measurement: to the group list it was started from
static void s_back(void) {s_goto(&s_scr_grp);}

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

#define FE_DIG_Y   (HD_H + SC(12))
#define FE_BAND_Y  SC(124)                     // 4 x 4 band keys below the digits
#define FE_BAND_H  ((SHB - SC(2) - FE_BAND_Y) / 4)

static int fe_digit_x(int i, int *w) {
  // digits + '.' between 4 and 5, "MHz" right of them
  int cw = s_char_w('0', T_BIG);
  int total = FE_DIGITS * cw + cw / 2 + SC(26);
  int x = (SW - total) / 2 + i * cw + (i >= 4 ? cw / 2 : 0);
  if (w) *w = cw;
  return x;
}

static void fe_draw(void) {
  static const char * const step[FE_DIGITS] = {"1 GHz", "100 MHz", "10 MHz", "1 MHz", "100 kHz", "10 kHz", "1 kHz"};
  char buf[32];
  s_title(fe_title);
  s_card(SC(8), HD_H + SC(6), SW - SC(16), SC(72), SC(8), C_CARD, 0, 0);
  uint32_t v = fe_khz, div = 1000000;
  bool lead = true;
  for (int i = 0; i < FE_DIGITS; i++, div /= 10) {
    int w, x = fe_digit_x(i, &w);
    int d = (v / div) % 10;
    if (d || i >= 3) lead = false;
    if (i == fe_pos) s_rfill(x - 1, FE_DIG_Y - SC(3), w, s_text_h(T_BIG) + SC(5), SC(4), C_FG);
    s_char('0' + d, x, FE_DIG_Y, T_BIG, i == fe_pos ? C_BG : lead ? C_SEL : C_WHITE);
  }
  int w, x = fe_digit_x(4, &w);
  s_fill(x - w / 2 + 1, FE_DIG_Y + s_text_h(T_BIG) - SC(5), SC(4), SC(4), C_WHITE);
  x = fe_digit_x(FE_DIGITS - 1, &w) + w + SC(4);
  s_text(x, FE_DIG_Y + s_text_h(T_BIG) - s_text_h(1, 2), "MHz", 1, 2, C_SUB);
  plot_printf(buf, sizeof buf, "Jog: step %s", step[fe_pos]);
  s_text_fit(SW / 2, HD_H + SC(60), buf, 1, 1, SW - SC(24), C_SUB);
  s_text(SC(10), FE_BAND_Y - SC(14), "BANDS " G_DOT " IARU R1", 1, 1, C_SUB);
  // band keys: tap sets the band center
  for (int b = 0; b < S_BANDS_N; b++) {
    int g = SC(5), bw = (SW - SC(16) - 3 * g) / 4;
    int bx = SC(8) + (b & 3) * (bw + g), by = FE_BAND_Y + (b >> 2) * FE_BAND_H, bh = FE_BAND_H - SC(5);
    bool in = fe_khz * 1000 >= s_bands[b].start && fe_khz * 1000 <= s_bands[b].stop;
    if (in) s_rfill(bx, by, bw, bh, SC(6), C_FG); else s_card(bx, by, bw, bh, SC(6), C_CARD, C_GRID, 1);
    s_text_fit(bx + bw / 2, by + (bh - s_text_h(T_SMALL)) / 2, s_bands[b].name, T_SMALL, bw - SC(6), in ? C_BG : C_WHITE);
  }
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
    case K_OK:     if (!rep) fe_finish(true); return;          // bar: OK
    case K_DOUBLE: fe_finish(true);  return;
    case K_BACK:   fe_finish(false); return;
  }
  s_dirty = 1;
}

// Jog push = next digit, the bar OK button takes the value
static void fe_push(void) {fe_pos = (fe_pos + 1) % FE_DIGITS; s_dirty = 1;}

static uint8_t fe_tap(int x, int y) {
  if (y >= FE_BAND_Y) {                                    // band key
    int b = ((y - FE_BAND_Y) / FE_BAND_H) * 4 + (x < SC(8) ? 0 : (x - SC(8)) * 4 / (SW - SC(16)));
    if (b < S_BANDS_N && s_bands[b].stop <= FREQUENCY_MAX) {
      fe_khz = (s_bands[b].start + s_bands[b].stop) / 2000;
      s_dirty = 1;
    }
    return K_NONE;
  }
  if (y >= FE_DIG_Y - SC(10) && y < FE_DIG_Y + s_text_h(T_BIG) + SC(8)) {
    for (int i = 0; i < FE_DIGITS; i++) {
      int w, dx = fe_digit_x(i, &w);
      if (x >= dx - 2 && x < dx + w + 2) {
        if (i != fe_pos) {fe_pos = i; s_dirty = 1; return K_NONE;}
        // selected digit: upper half +, lower half -
        return y < FE_DIG_Y + s_text_h(T_BIG) / 2 ? K_PLUS : K_MINUS;
      }
    }
  }
  return K_NONE;
}

static void fe_enter(void) {}

static const s_screen_t s_scr_fedit = {fe_enter, fe_draw, fe_key, fe_tap, NULL, 1, "OK", NULL};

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

// Row card: label small top left, value big right (white)
static void sg_line(int y, const char *label, const char *value) {
  int h = SC(52), x = SC(8), w = SW - SC(16);
  s_card(x, y, w, h, SC(7), C_CARD, 0, 0);
  s_text(x + SC(8), y + SC(5), label, 1, 1, C_SUB);
  s_text_rfit(x + w - SC(8), y + h - s_text_h(T_MED) - SC(4), value, T_MED, w - SC(60), C_WHITE);
}

// Verdict color of an SWR value: good / fair / bad
static pixel_t s_swr_col(float swr) {return swr <= 1.5f ? C_OK : swr <= 2.0f ? C_WARN : C_LOW;}

// Rounded SWR scale 1.0 .. 3.0+ (green / yellow / red) with a white marker
static void s_swr_bar(int y, float swr) {
  int x0 = SC(10), w = SW - SC(20), h = SC(7);
  s_rfill(x0, y, w, h, h / 2, C_LOW);
  s_rfill(x0, y, w / 2 + h, h, h / 2, C_WARN);
  s_rfill(x0, y, w / 4 + h, h, h / 2, C_OK);
  s_fill(x0 + w / 4, y, w / 4, h, C_WARN);
  s_fill(x0 + w / 2, y, h, h, C_LOW);
  float p = swr <= 1.0f ? 0.0f : swr >= 3.0f ? 1.0f : (swr - 1.0f) / 2.0f;
  int mx = x0 + (int)(p * (w - SC(3)));
  s_rfill(mx, y - SC(4), SC(3), h + SC(8), SC(1), C_WHITE);
  static const char * const t[] = {"1.0", "1.5", "2.0", "3.0+"};
  int ty = y + h + SC(4);
  s_text(x0, ty, t[0], 1, 1, C_SUB);
  s_text_c(x0 + w / 4, ty, t[1], 1, 1, C_SUB);
  s_text_c(x0 + w / 2, ty, t[2], 1, 1, C_SUB);
  s_text_r(x0 + w, ty, t[3], 1, 1, C_SUB);
}

// Advice from the reactance at one frequency: X > 0 resonance below (too long)
static void sg_advice(int y, float r, float x) {
  int h = SC(42), bx = SC(8), w = SW - SC(16);
  s_card(bx, y, w, h, SC(7), C_CARD, C_FG, 2);
  const char *t, *u;
  int k;
  if (vna_fabsf(x) < 5.0f || vna_fabsf(x) < 0.1f * r) {t = "Resonant"; u = "X close to 0"; k = 0;}
  else if (x > 0) {t = "Too long";  u = "X > 0: resonance lower"; k = 1;}
  else            {t = "Too short"; u = "X < 0: resonance higher"; k = 2;}
  // icon: arrow into a bar (cut / add) or a check mark
  int ix = bx + SC(10), iy = y + h / 2, s3 = SC(3);
  if (k == 0) {s_line(ix, iy, ix + SC(6), iy + SC(6), s3, C_OK); s_line(ix + SC(6), iy + SC(6), ix + SC(18), iy - SC(7), s3, C_OK);}
  else {
    int dir = k == 1 ? 1 : -1, xb = k == 1 ? ix + SC(18) : ix;
    s_fill(xb - SC(1), iy - SC(8), SC(3), SC(17), C_FG);
    s_line(ix + (k == 1 ? 0 : SC(18)), iy, xb - dir * SC(3), iy, s3, C_FG);
    s_line(xb - dir * SC(8), iy - SC(5), xb - dir * SC(3), iy, s3, C_FG);
    s_line(xb - dir * SC(8), iy + SC(5), xb - dir * SC(3), iy, s3, C_FG);
  }
  s_text(bx + SC(38), y + SC(4), t, T_SMALL, k ? C_WHITE : C_OK);
  s_text_rfit(bx + w - SC(8), y + h - s_text_h(1, 1) - SC(4), u, 1, 1, w - SC(46), C_SUB);
}

static void sg_draw(void) {
  char buf[24], buf2[24];
  uint32_t khz = (sg_freq + 500) / 1000;
  s_title(NULL);
  plot_printf(buf, sizeof buf, "%u.%03u MHz", khz / 1000, khz % 1000);
  s_range_line(buf);
  bool run = sweep_mode & SWEEP_ENABLE;
  if (run && ((chVTGetSystemTimeX() >> 9) & 1)) s_rfill(SW - SC(16), HD_H + SC(12), SC(8), SC(8), SC(4), C_FG);
  s_act_ovr = run ? "STOP" : "RUN";
  // page dots
  for (int i = 0; i < 5; i++)
    s_rfill(SW / 2 - SC(30) + i * SC(12), HD_H + SC(32), i == sg_page ? SC(10) : SC(6), SC(4), SC(2), i == sg_page ? C_FG : C_SEL);
  if (!sg_valid) {s_text_c(SW / 2, SHB / 2 - SC(10), "...", T_BIG, C_FG); return;}

  float r, x, w = 2.0f * VNA_PI * sg_freq;
  s_z(sg_re, sg_im, &r, &x);
  float z = vna_sqrtf(r * r + x * x);
  float rp = (r * r + x * x) / (r > 1e-6f ? r : 1e-6f);
  float xp = (r * r + x * x) / (vna_fabsf(x) > 1e-6f ? x : 1e-6f);
  int y = SC(72), dy = SC(58);
  switch (sg_page) {
    case 0: {
      float swr = s_swr(sg_re, sg_im);
      s_text_c(SW / 2, SC(70), "SWR", 1, 1, C_SUB);
      s_fmt_swr(buf, sizeof buf, swr);
      s_text_fit(SW / 2, SC(84), buf, 4, 5, SW - SC(16), s_swr_col(swr));
      s_swr_bar(SC(146), swr);
      sg_advice(SC(176), r, x);
      float g = s_gamma_abs(sg_re, sg_im);
      int cw = (SW - SC(16) - 2 * SC(5)) / 3, cy = SC(224), ch = SC(50);
      plot_printf(buf, sizeof buf, "%.1f", r);
      s_value_card(SC(8), cy, cw, ch, "R " S_OHM, buf, C_WHITE);
      plot_printf(buf, sizeof buf, "%+.1f", x);
      s_value_card(SC(8) + cw + SC(5), cy, cw, ch, "X " S_OHM, buf, C_WHITE);
      plot_printf(buf2, sizeof buf2, "%.1f", g > 1e-6f ? -vna_log10f_x_10(g * g) : 99.9f);
      s_value_card(SC(8) + 2 * (cw + SC(5)), cy, cw, ch, "RL dB", buf2, C_WHITE);
      break;
    }
    case 1:
      plot_printf(buf, sizeof buf, "%.1f", z);   sg_line(y,          "|Z| " S_OHM, buf);
      plot_printf(buf, sizeof buf, "%.1f", r);   sg_line(y + dy,     "R " S_OHM,   buf);
      plot_printf(buf, sizeof buf, "%+.1f", x);  sg_line(y + 2 * dy, "X " S_OHM,   buf);
      s_text_c(SW / 2, y + 3 * dy, "series", 1, 1, C_SUB);
      break;
    case 2:
      plot_printf(buf, sizeof buf, "%.1f", z);                    sg_line(y,          "|Z| " S_OHM, buf);
      plot_printf(buf, sizeof buf, "%F" S_HENRY, x / w);            sg_line(y + dy,     "L", buf);
      plot_printf(buf2, sizeof buf2, "%F" S_FARAD, -1.0f / (w * (vna_fabsf(x) > 1e-6f ? x : 1e-6f)));
      sg_line(y + 2 * dy, "C", buf2);
      s_text_c(SW / 2, y + 3 * dy, "series", 1, 1, C_SUB);
      break;
    case 3:
      plot_printf(buf, sizeof buf, "%.3f", s_gamma_abs(sg_re, sg_im)); sg_line(y, "|G|", buf);
      plot_printf(buf, sizeof buf, "%.1f", rp);  sg_line(y + dy,     "Rp " S_OHM, buf);
      plot_printf(buf, sizeof buf, "%+.1f", xp); sg_line(y + 2 * dy, "Xp " S_OHM, buf);
      s_text_c(SW / 2, y + 3 * dy, "parallel", 1, 1, C_SUB);
      break;
    case 4:
      plot_printf(buf, sizeof buf, "%.1f" S_DEGREE, vna_atan2f_deg(sg_im, sg_re)); sg_line(y, "Phase", buf);
      plot_printf(buf, sizeof buf, "%F" S_HENRY, xp / w);         sg_line(y + dy, "Lp", buf);
      plot_printf(buf2, sizeof buf2, "%F" S_FARAD, -1.0f / (w * xp)); sg_line(y + 2 * dy, "Cp", buf2);
      s_text_c(SW / 2, y + 3 * dy, "parallel", 1, 1, C_SUB);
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
    case K_MORE:  sg_page = (sg_page + 1) % 5; break;
    case K_BACK:  s_back(); return;
  }
  s_dirty = 1;
}

static uint8_t sg_tap(int x, int y) {
  if (y < HD_H + SC(34)) {s_freq_edit("FREQUENCY", sg_freq, sg_set_freq); return K_NONE;}
  return s_tap_default(x, y);
}

static void sg_enter(void) {sg_apply(); s_sweep_loop();}

static const s_screen_t s_scr_single = {sg_enter, sg_draw, sg_key, sg_tap, sg_data, 0, "RUN", "PAGE"};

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

// RAM is tight on the NanoVNA-H: the HOLD curve of HAM shares its memory with the
// Multi results (Multi scans again when it is opened, HAM clears HOLD on enter)
#define S_BANDS_MAX 16
static union {
  struct {
    uint8_t  band[S_BANDS_MAX];
    uint16_t swr100[S_BANDS_MAX];
    uint32_t khz[S_BANDS_MAX];
  } mu;
  uint8_t hold[SWEEP_POINTS_MAX];            // y offset from the chart top per point
} s_shared;
static uint8_t ham_hold;                     // number of held points, 0 = no HOLD
static uint16_t ham_hold_swr, ham_hold_idx;  // minimum of the held curve (SWR * 100)

// Antenna length for the "cut / add" hint, config._reserved[2]:
// 0 = off, 1..100 = cm, above in 25 cm steps (max 39.75 m)
static uint16_t s_len_cm(void) {
  uint8_t v = config._reserved[2];
  return v <= 100 ? v : 100 + (v - 100) * 25;
}

static void s_fmt_len(char *buf, int len, uint32_t cm) {
  if (cm < 100) plot_printf(buf, len, "%ucm", cm);
  else          plot_printf(buf, len, "%u.%02um", cm / 100, cm % 100);
}

static void ham_apply(void) {
  freq_t f0, f1;
  s_band_range(ham_band, &f0, &f1);
  s_set_range(f0, f1, SWEEP_POINTS_MAX > 101 ? 201 : 101);
  ham_valid = 0;
  ham_hold = 0;                              // other band: HOLD curve does not fit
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
static void ham_hint(int y) {
  char txt[32];
  const char *msg;
  pixel_t c;
  freq_t lo = s_bands[ham_band].start, hi = s_bands[ham_band].stop;
  freq_t fc = (lo + hi) / 2, fr = getFrequency(ham_min_idx), q = (hi - lo) / 4;
  float dev = (float)fr / fc - 1.0f;
  bool edge = ham_min_idx == 0 || ham_min_idx == sweep_points - 1;   // resonance outside the chart
  if (!edge && fr >= lo + q && fr <= hi - q) {msg = "resonance in the band - OK"; c = C_OK;}
  else {
    uint16_t len = s_len_cm();
    c = C_WARN;
    if (!edge && len) {                      // length known: L_new = L * f_res / f_center
      char l[12];
      s_fmt_len(l, sizeof l, (uint32_t)(len * vna_fabsf(dev) + 0.5f));
      plot_printf(txt, sizeof txt, dev < 0 ? "too long " G_DOT " cut %s" : "too short " G_DOT " add %s", l);
    } else if (!edge)
      plot_printf(txt, sizeof txt, dev < 0 ? "too long " G_DOT " shorten %.1f%%" : "too short " G_DOT " lengthen %.1f%%", vna_fabsf(dev) * 100.0f);
    else
      plot_printf(txt, sizeof txt, dev < 0 ? "too long " G_DOT " resonance below" : "too short " G_DOT " resonance above");
    msg = txt;
  }
  s_text_fit(SW / 2, y, msg, 1, 1, SW - SC(12), c);
}

// Legend card: sample line + label + value
static void ham_legend(int x, int y, int w, int h, bool held, const char *label, const char *value) {
  s_card(x, y, w, h, SC(6), C_CARD, 0, 0);
  int ly = y + SC(9);
  if (held) for (int k = 0; k < SC(16); k += SC(6)) s_fill(x + SC(7) + k, ly, SC(4), 2, C_SUB);
  else s_fill(x + SC(7), ly - 1, SC(16), 3, C_FG);
  s_text(x + SC(27), y + SC(4), label, 1, 1, C_SUB);
  s_text_rfit(x + w - SC(6), y + h - s_text_h(1, 2) - SC(1), value, 1, 2, w - SC(12), held ? C_SUB : C_WHITE);
}

static void ham_draw(void) {
  char t[20], v[16], f[12];
  plot_printf(t, sizeof t, G_LARR " %s " G_RARR, s_bands[ham_band].name);
  s_title(t);
  s_ch_top = SC(88);
  s_bar_hi = ham_hold != 0;
  s_more_ovr = s_loop ? "STOP" : "RUN";
  // top row: minimum SWR, its frequency, hint
  s_text(SC(8), HD_H + SC(14), "MIN SWR", 1, 1, C_SUB);
  if (ham_valid) {
    s_fmt_swr(v, sizeof v, ham_min_swr);
    s_text_c(SW / 2 + SC(4), HD_H + SC(5), v, 3, 3, s_swr_col(ham_min_swr));
    s_fmt_f(f, sizeof f, getFrequency(ham_min_idx));
    plot_printf(v, sizeof v, G_AT "%s", f);
    s_text_r(SW - SC(8), HD_H + SC(9), v, 1, 2, C_WHITE);
    ham_hint(HD_H + SC(42));
  } else
    s_text_c(SW / 2, HD_H + SC(9), s_loop ? "measuring..." : "...", 1, 2, C_FG);
  // chart
  s_set_swr_axis();
  s_chart_band(s_bands[ham_band].start, s_bands[ham_band].stop);
  s_chart_grid(0, NULL);
  freq_t f0 = get_sweep_frequency(ST_START), f1 = get_sweep_frequency(ST_STOP);
  int cw = CH_RIGHT - CH_LEFT;
  if (f1 > f0) {                                 // band edges below the chart
    s_fmt_f(f, sizeof f, s_bands[ham_band].start);
    s_text_c(CH_LEFT + (int)((uint64_t)(s_bands[ham_band].start - f0) * cw / (f1 - f0)), CH_BOTTOM + SC(4), f, 1, 1, C_WHITE);
    s_fmt_f(f, sizeof f, s_bands[ham_band].stop);
    s_text_c(CH_LEFT + (int)((uint64_t)(s_bands[ham_band].stop - f0) * cw / (f1 - f0)), CH_BOTTOM + SC(4), f, 1, 1, C_WHITE);
  }
  if (ham_hold) {                                // held curve: dashed, behind the live one
    for (int i = 1; i < ham_hold; i++)
      if ((i / 3) & 1) s_line(s_xmap(i - 1), CH_TOP + s_shared.hold[i - 1], s_xmap(i), CH_TOP + s_shared.hold[i], SC(2), C_SUB);
  }
  int cy = CH_LINE2_Y - SC(2), chh = SC(38);
  if (ham_valid) {
    s_dashed_vline(s_xmap(ham_min_idx), CH_TOP, CH_BOTTOM, 1, C_MARK);
    s_trace(s_val_swr, C_FG);
    int mx = s_xmap(ham_min_idx), my = s_ymap(ham_min_swr);
    s_rfill(mx - SC(4), my - SC(4), SC(9), SC(9), SC(4), C_MARK);
  }
  if (ham_hold) {
    int w2 = (SW - SC(16) - SC(6)) / 2;
    s_fmt_swr(v, sizeof v, ham_valid ? ham_min_swr : 0);
    s_fmt_f(f, sizeof f, ham_valid ? getFrequency(ham_min_idx) : 0);
    plot_printf(t, sizeof t, "%s " G_AT "%s", v, f);
    ham_legend(SC(8), cy, w2, chh, false, "NOW", ham_valid ? t : "...");
    s_fmt_swr(v, sizeof v, ham_hold_swr / 100.0f);
    s_fmt_f(f, sizeof f, getFrequency(ham_hold_idx));
    plot_printf(t, sizeof t, "%s " G_AT "%s", v, f);
    ham_legend(SC(8) + w2 + SC(6), cy, w2, chh, true, "BEFORE", t);
  } else {
    char a[12], b[12], r[28];
    s_fmt_f(a, sizeof a, s_bands[ham_band].start);
    s_fmt_f(b, sizeof b, s_bands[ham_band].stop);
    plot_printf(r, sizeof r, "%s - %s MHz", a, b);
    s_value_card(SC(8), cy, SW - SC(16), chh, "BAND", r, C_WHITE);
  }
}

// HOLD: keep the current curve as reference (before / after tuning)
static void ham_hold_toggle(void) {
  if (ham_hold || !ham_valid) {ham_hold = 0; return;}
  s_set_swr_axis();
  for (int i = 0; i < sweep_points; i++) s_shared.hold[i] = s_ymap(s_val_swr(i)) - CH_TOP;
  ham_hold = sweep_points;
  ham_hold_swr = (uint16_t)(ham_min_swr * 100.0f + 0.5f);
  ham_hold_idx = ham_min_idx;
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
    case K_OK:     ham_hold_toggle(); break;
    case K_MORE:   if (s_loop) s_sweep_stop(); else s_sweep_loop(); break;
    case K_DOUBLE: s_sweep_loop(); break;
    case K_BACK:   s_back(); return;
  }
  s_dirty = 1;
}

static uint8_t ham_tap(int x, int y) {
  if (y < HD_H + SC(4)) return x < SW / 2 ? K_LEFT : K_RIGHT;  // header: change band
  return s_tap_default(x, y);
}

static void ham_enter(void) {s_loop = 0; ham_apply(); s_sweep_loop();}   // live for tuning

static const s_screen_t s_scr_ham = {ham_enter, ham_draw, ham_key, ham_tap, ham_data, 1, "HOLD", "RUN"};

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
  s_chart_xlabels();
  if (!fr_valid) return;
  s_chart_markers(mid, mk);
  if (tr2) {
    s_trace(tr2, C_WHITE);
    s_text(CH_LEFT + SC(4), CH_TOP + SC(2), "R", 1, 2, C_FG);
    s_text(CH_LEFT + SC(18), CH_TOP + SC(2), "X", 1, 2, C_WHITE);
  }
  s_trace(tr, C_FG);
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
    case K_MORE:
    case K_DOUBLE: if (s_loop) s_sweep_stop(); else s_sweep_loop(); break;
    case K_BACK:   s_back(); return;
  }
  s_dirty = 1;
}

static uint8_t free_tap(int x, int y) {
  if (y < CH_LINE1_Y) {s_freq_edit("CENTER", fr_center, free_set_center); return K_NONE;}
  return s_tap_default(x, y);
}

static void fr_start(uint8_t view) {fr_view = view; s_loop = 0; free_apply();}
static void free_enter(void)  {fr_start(FV_SWR);}
static void rloss_enter(void) {fr_start(FV_RLOSS);}
static void rx_enter(void)    {fr_start(FV_RX);}

static const s_screen_t s_scr_free  = {free_enter,  free_draw, free_key, free_tap, free_data, 1, "SWEEP", "LOOP"};
static const s_screen_t s_scr_rloss = {rloss_enter, free_draw, free_key, free_tap, free_data, 1, "SWEEP", "LOOP"};
static const s_screen_t s_scr_rx    = {rx_enter,    free_draw, free_key, free_tap, free_data, 1, "SWEEP", "LOOP"};

#define S_FREE_SCREEN(name, view, draw) \
  static void name##_enter(void) {fr_start(view);} \
  static const s_screen_t name = {name##_enter, draw, free_key, free_tap, free_data, 1, "SWEEP", "LOOP"};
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
static uint8_t cb_mode, cb_state, cb_short;     // cb_short: parallel resonance = shorted end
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
      else if (s_val_x(i - 1) > 0) {                 // parallel resonance: |Z| maximum
        cb_fq = getFrequency(s_find_max(s_val_z, &m));
        cb_short = 1;
      } else {                                       // series resonance: interpolate X = 0
        cb_short = 0;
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
  char buf[24], f[12];
  s_title(NULL);
  if (cb_mode == CB_LEN)  {plot_printf(buf, sizeof buf, "VF %u%%", velocity_factor); s_range_line(buf);}
  if (cb_mode == CB_STUB) {s_fmt_f(f, sizeof f, stub_target); plot_printf(buf, sizeof buf, "target %s MHz", f); s_range_line(buf);}
  if (cb_mode == CB_IMP)  s_text_c(SW / 2, HD_H + SC(10), "cable end open or shorted", 1, 1, C_SUB);
  int y = SC(84);
  if (cb_state == CS_FAIL) {s_text_c(SW / 2, y, "No resonance", T_SMALL, C_LOW);
                            s_text_c(SW / 2, y + SC(30), "open or shorted end?", 1, 1, C_SUB); return;}
  if (cb_state == CS_IDLE) {s_text_c(SW / 2, y, "push MEASURE", T_SMALL, C_FG); return;}
  if (cb_state != CS_DONE) {s_text_c(SW / 2, y, "Measuring...", T_SMALL, C_FG); return;}
  static const char * const lbl[] = {"LENGTH", "STUB", "IMPEDANCE"};
  s_text(SC(10), SC(68), lbl[cb_mode], 1, 1, C_SUB);
  pixel_t c = C_WHITE;
  const char *unit = "";
  switch (cb_mode) {
    case CB_LEN:
      plot_printf(buf, sizeof buf, "%.2f", velocity_factor * (SPEED_OF_LIGHT / 400.0f) / cb_fq);
      unit = "m";
      break;
    case CB_STUB: {
      float dev = cb_fq / stub_target - 1.0f;          // < 0: stub too long
      if (vna_fabsf(dev) < 0.005f) {plot_printf(buf, sizeof buf, "OK"); c = C_OK;}
      else if (dev < 0) {plot_printf(buf, sizeof buf, "cut %.1f%%", -dev * 100.0f); c = C_WARN;}
      else              {plot_printf(buf, sizeof buf, "add %.1f%%",  dev * 100.0f); c = C_LOW;}
      break;
    }
    case CB_IMP:
      plot_printf(buf, sizeof buf, "%.1f", cb_z0);
      unit = S_OHM;
      break;
  }
  int xe = SW / 2 + s_text_w(buf, 4, 5) / 2;
  if (xe > SW - SC(30)) xe = SW - SC(30);
  s_text_fit(SW / 2 - SC(10), SC(82), buf, 4, 5, SW - SC(50), c);
  s_text(xe - SC(6), SC(82) + s_text_h(4, 5) - s_text_h(T_SMALL), unit, T_SMALL, C_SUB);
  int cw = (SW - SC(16) - SC(6)) / 2, cy = SC(146), ch = SC(44);
  s_fmt_f(f, sizeof f, (freq_t)cb_fq);
  plot_printf(buf, sizeof buf, "%s MHz", f);
  s_value_card(SC(8), cy, cw, ch, "RESONANCE", buf, C_WHITE);
  s_value_card(SC(8) + cw + SC(6), cy, cw, ch, "CABLE END", cb_short ? "shorted" : "open", C_WHITE);
  if (cb_mode == CB_LEN) {
    plot_printf(buf, sizeof buf, "%u%%", velocity_factor);
    s_value_card(SC(8), cy + ch + SC(6), cw, ch, "VF", buf, C_FG);
  }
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
    case K_BACK: s_back(); return;
  }
  s_dirty = 1;
}

static uint8_t cb_tap(int x, int y) {
  if (cb_mode == CB_STUB && y < CH_LINE1_Y) {s_freq_edit("TARGET", stub_target, stub_set); return K_NONE;}
  return s_tap_default(x, y);
}

#define S_CABLE_SCREEN(name, mode) \
  static void name##_enter(void) {cb_mode = mode; cb_run();} \
  static const s_screen_t name = {name##_enter, cb_draw, cb_key, cb_tap, cb_data, 0, "MEASURE", NULL};
S_CABLE_SCREEN(s_scr_clen, CB_LEN)
S_CABLE_SCREEN(s_scr_stub, CB_STUB)
S_CABLE_SCREEN(s_scr_cimp, CB_IMP)

//------------------------------------------------------------------------------
//         Bound mode: frequency range with SWR below a limit (numbers + color)
//------------------------------------------------------------------------------
static const uint8_t bd_limits[] = {15, 20, 25, 30};      // SWR limit * 10
static uint8_t bd_lim = 1;                                  // 2.0

static void bd_draw(void) {
  char buf[24], f[12];
  float lim = bd_limits[bd_lim] / 10.0f;
  plot_printf(buf, sizeof buf, "SWR < %.1f", lim);
  s_title(buf);
  uint32_t khz = (fr_center + 500) / 1000;
  s_fmt_span(f, sizeof f, fr_span / 2);
  plot_printf(buf, sizeof buf, "%u.%03u" G_PM "%s", khz / 1000, khz % 1000, f);
  s_range_line(buf);
  s_more_ovr = s_loop ? "STOP" : NULL;
  if (!fr_valid) {s_text_c(SW / 2, SHB / 2, s_loop ? "measuring..." : "...", T_SMALL, C_FG); return;}
  int n = sweep_points, lo = fr_min_idx, hi = fr_min_idx;
  bool ok = fr_min_swr <= lim;
  while (ok && lo > 0     && s_val_swr(lo - 1) <= lim) lo--;
  while (ok && hi < n - 1 && s_val_swr(hi + 1) <= lim) hi++;
  // bar: whole sweep, green part = SWR below the limit, white line = center
  int by = SC(70), bh = SC(18);
  s_rfill(CH_LEFT, by, CH_RIGHT - CH_LEFT, bh, SC(5), C_LOW);
  if (ok) s_fill(s_xmap(lo), by, s_xmap(hi) - s_xmap(lo) + 2, bh, C_OK);
  s_fill(s_xmap(n / 2) - 1, by - SC(4), SC(3), bh + SC(8), C_WHITE);
  int cw = (SW - SC(16) - SC(6)) / 2, ch = SC(40), y = SC(104);
  if (!ok) {
    s_fmt_swr(f, sizeof f, fr_min_swr);
    plot_printf(buf, sizeof buf, "min SWR %s", f);
    s_text_c(SW / 2, y + SC(10), buf, T_SMALL, C_LOW);
    s_text_c(SW / 2, y + SC(40), "above the limit", 1, 1, C_SUB);
    return;
  }
  s_fmt_f(f, sizeof f, getFrequency(lo));
  plot_printf(buf, sizeof buf, "%s%s", lo == 0 ? "<" : "", f);       s_value_card(SC(8), y, cw, ch, "FROM MHz", buf, C_WHITE);
  s_fmt_f(f, sizeof f, getFrequency(hi));
  plot_printf(buf, sizeof buf, "%s%s", hi == n - 1 ? ">" : "", f);   s_value_card(SC(14) + cw, y, cw, ch, "TO MHz", buf, C_WHITE);
  s_fmt_span(f, sizeof f, getFrequency(hi) - getFrequency(lo));
  plot_printf(buf, sizeof buf, "%sHz", f);
  s_value_card(SC(8), y + ch + SC(6), cw, ch, "BANDWIDTH", buf, C_FG);
  s_fmt_swr(f, sizeof f, fr_min_swr);
  s_value_card(SC(14) + cw, y + ch + SC(6), cw, ch, "MIN SWR", f, s_swr_col(fr_min_swr));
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
static const s_screen_t s_scr_bound = {bd_enter, bd_draw, bd_key, free_tap, free_data, 1, "SWEEP", "LOOP"};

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
  plot_printf(title, sizeof title, "range %u m " G_DOT " VF %u%%", td_ranges[td_range], velocity_factor);
  int n = sweep_points, pk = 0;
  float m = 0;
  if (td_valid)
    for (int i = 2; i < n; i++) {            // skip the connector reflection
      float v = s_val_abs(i);
      if (v > m) {m = v; pk = i;}
    }
  if (td_valid) plot_printf(value, sizeof value, "fault at %.1f m", td_dist(pk));
  else          plot_printf(value, sizeof value, s_loop ? "loop..." : "...");
  s_draw_chart_frame(title, value);
  s_set_lin_axis(0.0f, 1.0f);
  s_chart_grid(4, "%.2f");
  char b[8];
  s_text(CH_LEFT, CH_BOTTOM + SC(4), "0", 1, 1, C_SUB);
  plot_printf(b, sizeof b, "%u m", td_ranges[td_range]);
  s_text_r(CH_RIGHT, CH_BOTTOM + SC(4), b, 1, 1, C_SUB);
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
    case K_MORE:
    case K_DOUBLE: if (s_loop) s_sweep_stop(); else s_sweep_loop(); break;
    case K_BACK:  s_back(); return;
  }
  s_dirty = 1;
}

static void td_enter(void) {
  td_old_mode = props_mode;
  props_mode = (props_mode & ~(DOMAIN_MODE | TD_FUNC | TD_WINDOW)) | DOMAIN_TIME | TD_FUNC_BANDPASS | TD_WINDOW_NORMAL;
  s_loop = 0;
  td_apply();
}

static const s_screen_t s_scr_tdr = {td_enter, td_draw, td_key, NULL, td_data, 1, "SWEEP", "LOOP"};

//------------------------------------------------------------------------------
//                                Multi mode
//------------------------------------------------------------------------------
// Results stored compact (RAM is tight on NanoVNA-H)
#define mu_band    s_shared.mu.band
#define mu_swr100  s_shared.mu.swr100
#define mu_khz     s_shared.mu.khz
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
  s_title(NULL);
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
  s_text_fit(BOT_CX, SHB - SC(40), buf, T_MED, BOT_W, C_FG);
}

static void mu_key(uint8_t key, uint8_t rep) {
  if (rep) return;
  if (mu_scanning) {if (key == K_BACK) {s_sweep_stop(); mu_scanning = 0; s_back();} return;}
  switch (key) {
    case K_LEFT:  if (mu_count) mu_sel = (mu_sel + mu_count - 1) % mu_count; break;
    case K_RIGHT: if (mu_count) mu_sel = (mu_sel + 1) % mu_count; break;
    case K_MINUS:
    case K_PLUS:
    case K_MORE:
      if (!mu_count) {mu_start(); break;}
      ham_band = mu_band[mu_sel];
      s_goto(&s_scr_ham);
      return;
    case K_OK:    mu_start(); break;
    case K_BACK:  s_back(); return;
  }
  s_dirty = 1;
}

static uint8_t mu_tap(int x, int y) {
  if (y > SHB - SC(50)) return x < SW / 2 ? K_LEFT : K_RIGHT;
  return s_tap_default(x, y);
}

static const s_screen_t s_scr_multi = {mu_start, mu_draw, mu_key, mu_tap, mu_data, 0, "SCAN", "HAM"};

//------------------------------------------------------------------------------
//                                Info screen
//------------------------------------------------------------------------------
static void info_draw(void) {
  s_title(NULL);
  int xe = s_text_w("EasyVNA ", T_BIG), xw = s_text_w("XP", T_BIG);
  s_text(SW / 2 - (xe + xw) / 2, HD_H + SC(10), "EasyVNA", T_BIG, C_FG);
  s_text(SW / 2 - (xe + xw) / 2 + xe, HD_H + SC(10), "XP", T_BIG, C_WHITE);
  s_value_card(SC(8), SC(92),  SW - SC(16), SC(32), "VERSION", XP_VERSION, C_WHITE);
  s_value_card(SC(8), SC(130), SW - SC(16), SC(32), "BOARD", BOARD_NAME, C_WHITE);
  s_value_card(SC(8), SC(168), SW - SC(16), SC(32), "USB PROTOCOL", EASYVNA_VERSION, C_WHITE);
  s_text_c(SW / 2, SC(212), "by OE4JHW " G_DOT " GPL v3", 1, 1, C_SUB);
  s_text_c(SW / 2, SC(230), "youtube.com/@AH6UN_OE4JHW", 1, 1, C_SUB);
}
static void info_key(uint8_t key, uint8_t rep) {(void)key; if (!rep) s_back();}
static uint8_t info_tap(int x, int y) {(void)x; (void)y; return K_OK;}
static void info_enter(void) {}
static const s_screen_t s_scr_info = {info_enter, info_draw, info_key, info_tap, NULL, 0, "OK", NULL};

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
#define LS_TOP      (HD_H + SC(10))
#define LS_VIS      ((SHB - SC(18) - LS_TOP) / LS_ROW_H)

static int ls_first(void) {
  int f = ls_sel - LS_VIS / 2;
  if (f > ls->count - LS_VIS) f = ls->count - LS_VIS;
  return f < 0 ? 0 : f;
}

static void ls_draw(void) {
  char a[20], b[20];
  s_title(ls->parent ? ls->title : NULL);
  int f = ls_first();
  for (int i = f; i < ls->count && i < f + LS_VIS; i++) {
    int y = LS_TOP + (i - f) * LS_ROW_H, h = LS_ROW_H - SC(4);
    s_card(SC(8), y, SW - SC(16), h, SC(6), C_CARD, i == ls_sel ? C_WHITE : C_CARD, 2);
    ls->label(i, a);
    b[0] = 0;
    ls->value(i, b);
    int ty = y + (h - s_text_h(T_SMALL)) / 2;
    int lw = s_text(SC(16), ty, a, T_SMALL, C_WHITE);
    s_text_rfit(SW - SC(16), ty, b, T_SMALL, SW - SC(24) - lw, C_FG);
  }
  // scroll marks
  if (f > 0) {                   // more rows above
    int16_t p[6] = {SW / 2 - SC(10), LS_TOP - SC(1), SW / 2 + SC(10), LS_TOP - SC(1), SW / 2, LS_TOP - SC(7)};
    s_poly(p, 3, C_WHITE);
  }
  if (f + LS_VIS < ls->count) {  // more rows below
    int16_t p[6] = {SW / 2 - SC(14), SHB - SC(16), SW / 2 + SC(14), SHB - SC(16), SW / 2, SHB - SC(4)};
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
      else s_back();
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
  static const s_screen_t name = {name##_enter, ls_draw, ls_key, ls_tap, NULL, 0, "SELECT", NULL};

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

static void cw_draw(void) {
  char buf[24];
  s_pill_busy = cw_step > CW_OPEN && cw_step < CW_DONE;
  s_title(NULL);
  // steps: done (green), current (accent), open (outline)
  int g = SC(4), pw = (SW - SC(16) - 3 * g) / 4, py = HD_H + SC(8), ph = SC(22);
  for (int i = 0; i < 4; i++) {
    bool done = i < cw_step && (i != CW_THRU || (cal_status & CALSTAT_THRU));
    int px = SC(8) + i * (pw + g);
    pixel_t tc;
    if (done)              {s_rfill(px, py, pw, ph, SC(5), C_OKBG); tc = C_OK;}
    else if (i == cw_step) {s_rfill(px, py, pw, ph, SC(5), C_FG);   tc = C_BG;}
    else                   {s_card(px, py, pw, ph, SC(5), C_BG, C_SEL, 1); tc = C_SUB;}
    plot_printf(buf, sizeof buf, done ? "%s" G_CHECK : "%s", cw_name[i]);
    s_text_fit(px + pw / 2, py + (ph - s_text_h(1, 1)) / 2, buf, 1, 1, pw - SC(4), tc);
  }
  int y = SC(68);
  if (cw_step < CW_DONE) {
    // sketch: NanoVNA, PORT 1, standard
    static const char * const std[] = {"OPEN", "SHORT", "50 " S_OHM, "THRU"};
    int bx = SC(26), by = y, bw = SC(56), bh = SC(44);
    s_card(bx, by, bw, bh, SC(6), C_CARD, C_SEL, 1);
    s_text_c(bx + bw / 2, by + (bh - s_text_h(1, 1)) / 2, "NanoVNA", 1, 1, C_SUB);
    s_fill(bx + bw, by + SC(14), SC(16), SC(16), C_SEL);
    s_text_c(bx + bw + SC(8), by + bh + SC(3), "PORT 1", 1, 1, C_WHITE);
    s_line(bx + bw + SC(36), by + bh / 2, bx + bw + SC(24), by + bh / 2, SC(2), C_WHITE);
    s_line(bx + bw + SC(24), by + bh / 2, bx + bw + SC(29), by + bh / 2 - SC(5), SC(2), C_WHITE);
    s_line(bx + bw + SC(24), by + bh / 2, bx + bw + SC(29), by + bh / 2 + SC(5), SC(2), C_WHITE);
    s_fill(bx + bw + SC(40), by + SC(12), SC(18), SC(20), C_SUB);
    s_rfill(bx + bw + SC(58), by + SC(7), SC(48), SC(30), SC(5), C_FG);
    s_text_fit(bx + bw + SC(82), by + SC(22) - s_text_h(1, 1) / 2, std[cw_step], 1, 1, SC(44), C_BG);
    plot_printf(buf, sizeof buf, "Connect %s", cw_name[cw_step]);
    s_text_c(SW / 2, SC(132), buf, T_SMALL, C_WHITE);
    static const char * const hint[] = {"open standard on PORT 1", "short standard on PORT 1",
                                         "50 " S_OHM " load on PORT 1", "cable PORT 1 to PORT 2 (S21)"};
    s_text_c(SW / 2, SC(160), hint[cw_step], 1, 1, C_SUB);
  } else {
    s_text_c(SW / 2, y + SC(4), "Calibration", T_SMALL, C_WHITE);
    s_text_c(SW / 2, y + SC(32), "saved", T_BIG, C_OK);
  }
  s_fmt_range(buf, sizeof buf, STICK_CAL_START, (freq_t)cal_stops[cal_range] * 1000000);
  s_value_card(SC(8), SC(184), SW - SC(16), SC(32), "RANGE", buf, C_FG);
  plot_printf(buf, sizeof buf, cw_step == CW_DONE ? "slot %d" : "slot %d " G_DOT " auto", (lastsaveid < SAVEAREA_MAX ? lastsaveid : 0) + 1);
  s_value_card(SC(8), SC(222), SW - SC(16), SC(32), cw_step == CW_DONE ? "SAVED IN" : "SAVE TO", buf, C_WHITE);
  s_more_off = cw_step != CW_THRU;                  // SKIP only for Thru
  s_act_ovr = cw_step == CW_DONE ? "DONE" : NULL;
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
      if (cw_step == CW_DONE) {s_back(); return;}
      cw_measure();
      break;
    case K_RIGHT: case K_PLUS: case K_MORE:  // skip Thru
      if (cw_step == CW_THRU) cw_finish();
      break;
    case K_BACK:                             // abort: restore the saved calibration
      if (cw_step > CW_OPEN && cw_step < CW_DONE && lastsaveid < SAVEAREA_MAX)
        caldata_recall(lastsaveid);
      s_back();
      return;
  }
  s_dirty = 1;
}

static uint8_t cw_tap(int x, int y) {(void)x; (void)y; return K_NONE;}   // buttons are in the bar

static void cw_enter(void) {s_sweep_stop(); cw_step = CW_OPEN;}

static const s_screen_t s_scr_cal = {cw_enter, cw_draw, cw_key, cw_tap, NULL, 0, "MEASURE", "SKIP"};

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
  CF_CALRANGE = 0, CF_THEME, CF_ROTATE, CF_BW, CF_VF, CF_LEN,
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
  "Range", "Theme", "Rotate", "IF BW", "VF", "Ant. len",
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
    case CF_LEN:    if (s_len_cm()) s_fmt_len(b, 20, s_len_cm()); else strcpy(b, "Off"); break;
#ifdef __LCD_BRIGHTNESS__
    case CF_BRIGHT: plot_printf(b, 20, "%u%%", config._brightness); break;
#endif
    case CF_START: strcpy(b, s_fav_name()); break;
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
    case CF_LEN:                              // antenna element length for the HAM hint
      config._reserved[2] = (uint8_t)(config._reserved[2] + step);
      config_save();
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
      // cycle Menu, then all measurements of ANTENNA, CABLE, PARTS, EXPERT
      {
        int f = s_fav();
        do {
          f += step;
          if (f < -1) f = FAV_GROUPS * 8 - 1;
          if (f >= FAV_GROUPS * 8) f = -1;
        } while (f >= 0 && (f & 7) >= g_count[f >> 3]);
        s_fav_set(f);
      }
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


static void splash_draw(void) {
  int xe = s_text_w("EasyVNA ", T_BIG), xw = s_text_w("XP", T_BIG);
  s_text(SW / 2 - (xe + xw) / 2, SC(12), "EasyVNA", T_BIG, C_FG);
  s_text(SW / 2 - (xe + xw) / 2 + xe, SC(12), "XP", T_BIG, C_WHITE);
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
  s_text_c(SW / 2, SH - SC(22), "XP " XP_VERSION "  by OE4JHW", 1, 2, C_FG);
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
  s_bar_hi = 0; s_act_ovr = s_more_ovr = NULL; s_more_off = 0; s_pill_busy = 0;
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
  if (fav >= 0) {s_grp = fav >> 3; s_item = fav & 7; s_goto(g_items[s_grp][s_item].scr);}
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
    // frequency entry: jog push = next digit (double push or the bar OK takes the value)
    if (s_scr == &s_scr_fedit && !s_message) {fe_push(); s_render_all(); s_dirty = 0; return;}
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
  // Bottom bar: BACK | action | MORE
  if (!s_message && y >= SHB) {
    int b = x * 3 / SW;
    uint8_t k = b == 0 ? (s_scr == &s_scr_menu ? K_NONE : K_BACK) : b == 1 ? K_OK : (s_scr->more && !s_more_off ? K_MORE : K_NONE);
    if (k != K_NONE) s_key(k, 0);
    s_touch_wait_release();
    return;
  }
  // Group list: tap opens, press and hold 2 s makes it the start screen
  if (!s_message && s_scr == &s_scr_grp) {
    int i = s_grp_hit(y);
    if (i < 0) {s_touch_wait_release(); return;}
    s_item = i;
    s_render_all();
    systime_t t0 = chVTGetSystemTimeX();
    bool held = false;
    while (s_touch_check() != EVT_TOUCH_RELEASED) {
      if (!held && chVTGetSystemTimeX() - t0 > STICK_HOLD_TICKS) {held = true; s_fav_toggle(); s_render_all();}
      chThdSleepMilliseconds(10);
    }
    if (held) {chThdSleepMilliseconds(600); s_message = NULL; s_render_all();}
    else s_key(K_OK, 0);
    return;
  }
  uint8_t key;
  if (s_message) key = K_OK;
  else key = s_scr->tap ? s_scr->tap(x, y) : s_tap_default(x, y);
  if (key == K_NONE) {
    if (s_dirty) {s_render_all(); s_dirty = 0;}
    s_touch_wait_release();
    return;
  }
  s_key(key, 0);
  // hold: repeat for value keys
  systime_t t0 = chVTGetSystemTimeX();
  uint8_t repeatable = key != K_OK && key != K_BACK && key != K_MORE;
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
const char *stick_xp_version(void) {return XP_VERSION;}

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
  static const char * const names[] = {"left", "right", "minus", "plus", "ok", "back", "double", "more"};
  static const uint8_t keys[] = {K_LEFT, K_RIGHT, K_MINUS, K_PLUS, K_OK, K_BACK, K_DOUBLE, K_MORE};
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

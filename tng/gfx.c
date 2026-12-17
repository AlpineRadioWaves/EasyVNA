/*
 * EasyVNA-TNG: LCARS drawing primitives. GPL v3 or later.
 */
#include <string.h>
#include <math.h>
#include "gfx.h"

#define RGBX(v) RGB(((v) >> 16) & 0xFF, ((v) >> 8) & 0xFF, (v) & 0xFF)
#define WHITE RGB(255, 255, 255)
#define BLACK RGB(0, 0, 0)

const theme_t themes[THEME_COUNT] = {
  [THEME_LCARS] = {
    .acc = {RGBX(0xFF8A00), RGBX(0xFFB463), RGBX(0x4D8BFF), RGBX(0x2E62FF), RGBX(0xF2382F), RGBX(0xFFC414), RGBX(0x17307F)},
    .bg = BLACK, .on_acc = BLACK,
    .txt = {RGBX(0xFF8A00), RGBX(0xFFB463), RGBX(0x4D8BFF), RGBX(0x2E62FF), RGBX(0xF2382F), RGBX(0xFFC414), RGBX(0x17307F)},
    .txt_dim = RGBX(0xFFB463), .outline = 0, .line = WHITE,
  },
  [THEME_BW] = {
    .acc = {WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, BLACK},
    .bg = BLACK, .on_acc = BLACK,
    .txt = {WHITE, WHITE, WHITE, WHITE, WHITE, WHITE, WHITE},
    .txt_dim = WHITE, .outline = 1, .line = WHITE,
  },
  [THEME_WB] = {
    .acc = {BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, WHITE},
    .bg = WHITE, .on_acc = WHITE,
    .txt = {BLACK, BLACK, BLACK, BLACK, BLACK, BLACK, BLACK},
    .txt_dim = BLACK, .outline = 1, .line = BLACK,
  },
};
const theme_t *T = &themes[0];
void gfx_set_theme(int t) { T = &themes[(t >= 0 && t < THEME_COUNT) ? t : 0]; }

uint16_t gfx_blend(uint16_t fg, uint16_t bg, int a) {
  if (a >= 15) return fg;
  if (a <= 0) return bg;
  int r = (((fg >> 11) & 31) * a + ((bg >> 11) & 31) * (15 - a)) / 15;
  int g = (((fg >> 5) & 63) * a + ((bg >> 5) & 63) * (15 - a)) / 15;
  int b = ((fg & 31) * a + (bg & 31) * (15 - a)) / 15;
  return (uint16_t)(r << 11 | g << 5 | b);
}

void gfx_pixel(int x, int y, uint16_t c) {
  if (x < 0 || y < 0 || x >= LCD_W || y >= LCD_H) return;
  fill(x, y, 1, 1, c);
}
void gfx_hline(int x, int y, int w, uint16_t c) { fill(x, y, w, 1, c); }
void gfx_vline(int x, int y, int h, uint16_t c) { fill(x, y, 1, h, c); }

/* how far row dy (0 = the corner's outer edge) is pulled in by a corner of radius r */
static int inset(int r, int dy) {
  if (r <= 0 || dy >= r) return 0;
  float yy = (float)r - (float)dy - 0.5f;
  float xx = sqrtf((float)r * r - yy * yy);
  return r - (int)(xx + 0.5f);
}

void gfx_rbox(int x, int y, int w, int h, int tl, int tr, int br, int bl, uint16_t c) {
  int rmax = tl > tr ? tl : tr, rb = br > bl ? br : bl;
  if (rmax + rb == 0) { fill(x, y, w, h, c); return; }
  for (int i = 0; i < h; i++) {
    int l = 0, r = 0;
    if (i < tl) l = inset(tl, i);
    if (i < tr) r = inset(tr, i);
    if (h - 1 - i < bl) { int v = inset(bl, h - 1 - i); if (v > l) l = v; }
    if (h - 1 - i < br) { int v = inset(br, h - 1 - i); if (v > r) r = v; }
    /* rows that are just straight sides: draw the rest in one go */
    if (!l && !r && i >= tl && i >= tr) {
      int rest = h - i - (bl > br ? bl : br);
      if (rest > 1) { fill(x, y + i, w, rest, c); i += rest - 1; continue; }
    }
    if (w - l - r > 0) fill(x + l, y + i, w - l - r, 1, c);
  }
}

void gfx_rframe(int x, int y, int w, int h, int tl, int tr, int br, int bl, int t, uint16_t c) {
  for (int i = 0; i < h; i++) {
    int l = 0, r = 0;
    if (i < tl) l = inset(tl, i);
    if (i < tr) r = inset(tr, i);
    if (h - 1 - i < bl) { int v = inset(bl, h - 1 - i); if (v > l) l = v; }
    if (h - 1 - i < br) { int v = inset(br, h - 1 - i); if (v > r) r = v; }
    /* inner edge of the ring on this row */
    int ii = i - t, ih = h - 2 * t;
    if (ii < 0 || ii >= ih) { if (w - l - r > 0) fill(x + l, y + i, w - l - r, 1, c); continue; }
    int itl = tl > t ? tl - t : 0, itr = tr > t ? tr - t : 0, ibr = br > t ? br - t : 0, ibl = bl > t ? bl - t : 0;
    int il = 0, ir = 0;
    if (ii < itl) il = inset(itl, ii);
    if (ii < itr) ir = inset(itr, ii);
    if (ih - 1 - ii < ibl) { int v = inset(ibl, ih - 1 - ii); if (v > il) il = v; }
    if (ih - 1 - ii < ibr) { int v = inset(ibr, ih - 1 - ii); if (v > ir) ir = v; }
    int lw = t + il - l, rw = t + ir - r;
    if (lw > 0) fill(x + l, y + i, lw, 1, c);
    if (rw > 0) fill(x + w - r - rw, y + i, rw, 1, c);
  }
}

void gfx_line(int x0, int y0, int x1, int y1, uint16_t c) {
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
  int dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
  int err = dx + dy;
  for (;;) {
    gfx_pixel(x0, y0, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 >= dy) { err += dy; x0 += sx; }
    if (e2 <= dx) { err += dx; y0 += sy; }
  }
}
void gfx_thick_line(int x0, int y0, int x1, int y1, int t, uint16_t c) {
  int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y1 - y0 : y0 - y1;
  int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx - dy, h = t / 2;
  for (;;) {
    fill(x0 - h, y0 - h, t, t, c);
    if (x0 == x1 && y0 == y1) break;
    int e2 = 2 * err;
    if (e2 > -dy) { err -= dy; x0 += sx; }
    if (e2 < dx) { err += dx; y0 += sy; }
  }
}

static int in_clip(int x, int y, int ccx, int ccy, int cr) {
  if (cr <= 0) return 1;
  int dx = x - ccx, dy = y - ccy;
  return dx * dx + dy * dy <= cr * cr;
}
void gfx_circle_clip(int cx, int cy, int r, int ccx, int ccy, int cr, uint16_t c) {
  if (r <= 0) return;
  int x = r, y = 0, err = 1 - r;
  while (x >= y) {
    const int px[8] = {cx + x, cx + y, cx - y, cx - x, cx - x, cx - y, cx + y, cx + x};
    const int py[8] = {cy + y, cy + x, cy + x, cy + y, cy - y, cy - x, cy - x, cy - y};
    for (int k = 0; k < 8; k++) if (in_clip(px[k], py[k], ccx, ccy, cr)) gfx_pixel(px[k], py[k], c);
    y++;
    if (err < 0) err += 2 * y + 1;
    else { x--; err += 2 * (y - x) + 1; }
  }
}
void gfx_circle(int cx, int cy, int r, uint16_t c) { gfx_circle_clip(cx, cy, r, 0, 0, 0, c); }
void gfx_disc(int cx, int cy, int r, uint16_t c) {
  for (int dy = -r; dy <= r; dy++) {
    int dx = (int)(sqrtf((float)(r * r - dy * dy)) + 0.5f);
    fill(cx - dx, cy + dy, 2 * dx + 1, 1, c);
  }
}

void gfx_tri_left(int x, int y, int w, int h, uint16_t c) {
  for (int i = 0; i < h; i++) {
    int d = i < h / 2 ? i : h - 1 - i;
    int len = (2 * d + 1) * w / h;
    fill(x + w - len, y + i, len, 1, c);
  }
}
void gfx_tri_right(int x, int y, int w, int h, uint16_t c) {
  for (int i = 0; i < h; i++) {
    int d = i < h / 2 ? i : h - 1 - i;
    int len = (2 * d + 1) * w / h;
    fill(x, y + i, len, 1, c);
  }
}
/* five-pointed star by scanline over its ten-corner outline */
void gfx_star(int cx, int cy, int r, uint16_t c) {
  float px[10], py[10];
  for (int k = 0; k < 10; k++) {
    float a = (float)k * 3.14159265f / 5.0f, rr = (k & 1) ? r * 0.42f : (float)r;
    px[k] = cx + rr * sinf(a); py[k] = cy - rr * cosf(a);
  }
  for (int y = cy - r; y <= cy + r; y++) {
    float xs[10]; int n = 0;
    for (int k = 0; k < 10; k++) {
      int j = (k + 1) % 10;
      float y0 = py[k], y1 = py[j], yc = (float)y + 0.5f;
      if ((y0 <= yc && y1 > yc) || (y1 <= yc && y0 > yc)) xs[n++] = px[k] + (yc - y0) * (px[j] - px[k]) / (y1 - y0);
    }
    for (int i = 1; i < n; i++) for (int j = i; j > 0 && xs[j - 1] > xs[j]; j--) { float t = xs[j]; xs[j] = xs[j - 1]; xs[j - 1] = t; }
    for (int i = 0; i + 1 < n; i += 2) {
      int a = (int)(xs[i] + 0.5f), b = (int)(xs[i + 1] + 0.5f);
      if (b > a) fill(a, y, b - a, 1, c);
    }
  }
}

/* ---------------- text ---------------- */
static const dt_glyph_t *glyph(const dt_font_t *f, uint8_t ch) {
  if (ch < f->first || ch > f->last) return 0;
  return &f->g[ch - f->first];
}
int gfx_text_w(const dt_font_t *f, int sp, const char *s) {
  int w = 0, n = 0;
  for (; *s; s++) { const dt_glyph_t *g = glyph(f, (uint8_t)*s); if (g) { w += g->adv + sp; n++; } }
  return n ? w - sp : 0;
}

/* one band of alpha values, so neighbouring letters can overlap (Rev.C, short of RAM: two a byte) */
#define ABUF (LCD_W * 72)
#ifdef DT_FV2_REVC
static uint8_t abuf[ABUF / 2];
static inline int ab_get(int i) { return (abuf[i >> 1] >> ((i & 1) * 4)) & 15; }
static inline void ab_max(int i, int a) {
  if (a > ab_get(i)) abuf[i >> 1] = (uint8_t)(i & 1 ? (abuf[i >> 1] & 0x0F) | (a << 4) : (abuf[i >> 1] & 0xF0) | a);
}
#define AB_CLEAR(n) memset(abuf, 0, (size_t)((n) + 1) / 2)
#else
static uint8_t abuf[ABUF];
static inline int ab_get(int i) { return abuf[i]; }
static inline void ab_max(int i, int a) { if (a > abuf[i]) abuf[i] = (uint8_t)a; }
#define AB_CLEAR(n) memset(abuf, 0, (size_t)(n))
#endif

/* one glyph into a plain byte buffer (letters on a circle) */
static void glyph_bytes(const dt_font_t *f, const dt_glyph_t *g, uint8_t *dst, int stride) {
  const uint8_t *d = f->bits + g->off;
  int n = g->w * g->h;
  for (int pos = 0; pos < n;) {
    uint8_t v = *d++;
    int a = v >> 4, run = (v & 15) + 1;
    for (int k = 0; k < run && pos < n; k++, pos++) {
      uint8_t *t = &dst[(pos / g->w) * stride + pos % g->w];
      if (a > *t) *t = (uint8_t)a;
    }
  }
}
static void glyph_alpha(const dt_font_t *f, const dt_glyph_t *g, int base, int stride) {
  const uint8_t *d = f->bits + g->off;
  int n = g->w * g->h;
  for (int pos = 0; pos < n;) {
    uint8_t v = *d++;
    int a = v >> 4, run = (v & 15) + 1;
    for (int k = 0; k < run && pos < n; k++, pos++) ab_max(base + (pos / g->w) * stride + pos % g->w, a);
  }
}

void gfx_text(int x, int y, const dt_font_t *f, int sp, uint16_t fg, uint16_t bg, int align, const char *s) {
  if (align == AL_CENTER) x -= gfx_text_w(f, sp, s) / 2;
  else if (align == AL_RIGHT) x -= gfx_text_w(f, sp, s);
  int top = 1 << 30, bot = -(1 << 30), lft = 1 << 30, rgt = -(1 << 30), cx = x;
  for (const char *c = s; *c; c++) {
    const dt_glyph_t *g = glyph(f, (uint8_t)*c);
    if (!g) continue;
    if (g->w && g->h) {
      if (cx + g->xo < lft) lft = cx + g->xo;
      if (cx + g->xo + g->w > rgt) rgt = cx + g->xo + g->w;
      if (y + g->yo < top) top = y + g->yo;
      if (y + g->yo + g->h > bot) bot = y + g->yo + g->h;
    }
    cx += g->adv + sp;
  }
  if (rgt <= lft || bot <= top) return;
  int bw = rgt - lft, bh = bot - top;
  if (bw * bh > ABUF) return;
  AB_CLEAR(bw * bh);
  cx = x;
  for (; *s; s++) {
    const dt_glyph_t *g = glyph(f, (uint8_t)*s);
    if (!g) continue;
    if (g->w && g->h) glyph_alpha(f, g, (y + g->yo - top) * bw + (cx + g->xo - lft), bw);
    cx += g->adv + sp;
  }
  uint16_t ramp[16];
  for (int a = 0; a < 16; a++) ramp[a] = gfx_blend(fg, bg, a);
  /* clip to the screen, then send row by row */
  int x0 = lft < 0 ? -lft : 0, y0 = top < 0 ? -top : 0;
  int x1 = rgt > LCD_W ? bw - (rgt - LCD_W) : bw, y1 = bot > LCD_H ? bh - (bot - LCD_H) : bh;
  if (x1 <= x0 || y1 <= y0) return;
  static uint16_t row[LCD_W];
  for (int yy = y0; yy < y1; yy++) {
    for (int xx = x0; xx < x1; xx++) row[xx - x0] = ramp[ab_get(yy * bw + xx)];
    lcd_blit(lft + x0, top + yy, x1 - x0, 1, row);
  }
}

/* Letters along a circle. Each letter is turned about its own centre and set pixel by pixel
   (only used for the short texts of the splash seal). */
void gfx_text_arc(int cx, int cy, int r, float a0, const dt_font_t *f, int sp, uint16_t fg, uint16_t bg, int bottom, const char *s) {
  const float rad = 3.14159265f / 180.0f;
  float total = (float)gfx_text_w(f, sp, s);
  float ang = total / (float)r / rad;               /* degrees the text covers */
  float pos = 0;
  uint16_t ramp[16];
  for (int a = 0; a < 16; a++) ramp[a] = gfx_blend(fg, bg, a);
  static uint8_t gb[64 * 64];
  for (; *s; s++) {
    const dt_glyph_t *g = glyph(f, (uint8_t)*s);
    if (!g) continue;
    float mid = pos + g->adv / 2.0f;                 /* letter centre, along the text */
    pos += g->adv + sp;
    if (!g->w || !g->h || g->w > 64 || g->h > 64) continue;
    float th = bottom ? a0 + ang / 2 - mid / (float)r / rad : a0 - ang / 2 + mid / (float)r / rad;
    float t = th * rad, sn = sinf(t), cs = cosf(t);
    /* centre of the letter cell: the capitals' middle sits on the circle */
    float lx = cx + r * sn, ly = cy - r * cs;
    float rot = bottom ? t + 3.14159265f : t;         /* letters upright when read from the centre outward */
    float rs = sinf(rot), rc = cosf(rot);
    memset(gb, 0, (size_t)(g->w * g->h));
    glyph_bytes(f, g, gb, g->w);
    /* glyph pixel (u, v) relative to the cell centre: u = xo + gx - adv/2, v = yo + gy - caps/2 */
    float ox = g->xo - g->adv / 2.0f, oy = g->yo - f->height / 2.0f;
    int rad_box = (int)(sqrtf((float)(g->w * g->w + g->h * g->h)) / 2 + fabsf(ox) + fabsf(oy) + 2);
    for (int dy = -rad_box; dy <= rad_box; dy++)
      for (int dx = -rad_box; dx <= rad_box; dx++) {
        /* back-rotate the screen offset into the letter's frame */
        float u = dx * rc + dy * rs, v = -dx * rs + dy * rc;
        int gx = (int)floorf(u - ox), gy = (int)floorf(v - oy);
        if (gx < 0 || gy < 0 || gx >= g->w || gy >= g->h) continue;
        int a = gb[gy * g->w + gx];
        if (a) gfx_pixel((int)(lx + dx), (int)(ly + dy), ramp[a]);
      }
  }
}

/* ---------------- numbers ---------------- */
static char *put(char *b, const char *s) { while (*s) *b++ = *s++; *b = 0; return b; }
char *fmt_float(char *b, float v, int dec) {
  if (isnan(v)) return put(b, "--");
  if (isinf(v)) return put(b, S_INF);
  int32_t p = 1;
  for (int i = 0; i < dec; i++) p *= 10;
  float r = v * (float)p;
  if (r > 2e9f) r = 2e9f;
  if (r < -2e9f) r = -2e9f;
  return fmt_fix(b, (int32_t)(r < 0 ? r - 0.5f : r + 0.5f), dec);
}
char *fmt_freq(char *b, uint32_t hz, int unit) {
  if (unit == 0) unit = hz < 1000000u ? 1 : 2;
  if (unit == 1) { b = fmt_fix(b, (int32_t)((hz + 5) / 10), 2); return put(b, " KHZ"); }
  if (hz >= 1000000000u) { b = fmt_fix(b, (int32_t)((hz + 500) / 1000), 3); }
  else b = fmt_fix(b, (int32_t)((hz + 500) / 1000), 3);
  return put(b, " MHZ");
}

/*
 * EasyVNA-TNG: LCARS drawing on top of board/hw.c (fill, lcd window).
 * GPL v3 or later.
 */
#pragma once
#include <stdint.h>
#include "board/hw.h"
#include "dt_fonts.h"

/* ---- colours by role; the theme decides what each role looks like ---- */
enum {
  C_OR = 0,   /* orange       #FF8A00 */
  C_PE,       /* peach        #FFB463 */
  C_LA,       /* light blue   #4D8BFF */
  C_BL,       /* blue         #2E62FF */
  C_RE,       /* red          #F2382F */
  C_TA,       /* yellow       #FFC414 */
  C_DIM,      /* dark blue    #17307F (info pills, empty bars) */
  C_ROLES
};
typedef struct {
  uint16_t acc[C_ROLES];     /* fill colour of each role */
  uint16_t bg;               /* screen background */
  uint16_t on_acc;           /* text on an accent fill */
  uint16_t txt[C_ROLES];     /* text in that role's colour, on the background */
  uint16_t txt_dim;          /* text on a C_DIM pill */
  uint8_t  outline;          /* 1: pills and dim fills are drawn as outlines (black/white themes) */
  uint16_t line;             /* outline / ring colour */
} theme_t;

enum { THEME_LCARS = 0, THEME_BW, THEME_WB, THEME_COUNT };
extern const theme_t themes[THEME_COUNT];
extern const theme_t *T;
void gfx_set_theme(int t);
uint16_t gfx_blend(uint16_t fg, uint16_t bg, int a);     /* a 0..15 */

/* ---- shapes ---- */
void gfx_pixel(int x, int y, uint16_t c);
/* box with its own radius per corner: top left, top right, bottom right, bottom left */
void gfx_rbox(int x, int y, int w, int h, int tl, int tr, int br, int bl, uint16_t c);
/* the same as a ring of thickness t (inside the box) */
void gfx_rframe(int x, int y, int w, int h, int tl, int tr, int br, int bl, int t, uint16_t c);
void gfx_hline(int x, int y, int w, uint16_t c);
void gfx_vline(int x, int y, int h, uint16_t c);
void gfx_line(int x0, int y0, int x1, int y1, uint16_t c);
void gfx_thick_line(int x0, int y0, int x1, int y1, int t, uint16_t c);
void gfx_circle(int cx, int cy, int r, uint16_t c);                 /* outline, 1 px */
void gfx_disc(int cx, int cy, int r, uint16_t c);
/* circle outline clipped to a disc (for Smith charts) */
void gfx_circle_clip(int cx, int cy, int r, int ccx, int ccy, int cr, uint16_t c);
void gfx_tri_left(int x, int y, int w, int h, uint16_t c);          /* filled, pointing left */
void gfx_tri_right(int x, int y, int w, int h, uint16_t c);
void gfx_star(int cx, int cy, int r, uint16_t c);

/* ---- text ---- */
enum { AL_LEFT = 0, AL_CENTER = 1, AL_RIGHT = 2 };
/* y is the top of the capitals; sp = extra pixels after each letter (letter-spacing) */
int  gfx_text_w(const dt_font_t *f, int sp, const char *s);
void gfx_text(int x, int y, const dt_font_t *f, int sp, uint16_t fg, uint16_t bg, int align, const char *s);
/* text along a circle: centred at angle a0 (degrees, 0 = top, clockwise), letters standing
   outward (top half) or upright inward (bottom = 1, read left to right along the bottom) */
void gfx_text_arc(int cx, int cy, int r, float a0, const dt_font_t *f, int sp, uint16_t fg, uint16_t bg, int bottom, const char *s);

/* ---- number formatting ---- */
char *fmt_freq(char *b, uint32_t hz, int unit);     /* unit: 0 auto, 1 kHz, 2 MHz; "14.200 MHZ" */
char *fmt_float(char *b, float v, int dec);

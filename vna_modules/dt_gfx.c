/*
 * Dude Tested UI drawing layer, see dt_gfx.h
 * GPL v3 or later, same as NanoVNA-D.
 */
#include <string.h>
#include "dt_gfx.h"

// Reference builds use a display list with the same physical coordinates.
#if defined(DT_H_SD) && !defined(DT_H_SD_REFERENCE)
#define DT_IMMEDIATE
#endif

#define DT_MAX_PRIMS   150
#define DT_MAX_POINTS  1200                     // Smith chart: grid circles plus a 101-point trace
#define DT_TEXT_POOL  2048

enum { P_RECT, P_TEXT, P_POLY, P_LINE, P_HDASH, P_VDASH, P_BITS };

typedef struct {
  uint8_t  type;
  uint8_t  a, b;               // dash on/off, line thickness
  dt_color_t c;
  int16_t  x, y, w, h;         // bounding box (rect / dash) or text origin
  union {
    struct { const dt_font_t *f; const char *s; } t;
    struct { uint16_t first, n; } p;
    struct { const uint8_t *b; uint8_t n, stride; } m;   // 1-bit image; a = scale
  } u;
} dt_prim_t;

// Display list storage lives in caller-provided memory (on the H4 it borrows the
// classic graph's point cache, so it costs no RAM of its own)
static dt_prim_t *prims;
static int16_t   *points;
static char      *text_pool;
static int        max_prims, max_points, max_text;
static int        n_prims, n_points, n_text, overflow;
static uint16_t *band;          // current pixel strip
static int band_y, band_h;

#ifdef DT_IMMEDIATE
static dt_prim_t immediate;
static void paint(const dt_prim_t *p);
static void strip_background(dt_color_t c);
// Within one vertical slice, commands grow up and their owned text and
// polyline coordinates grow down. The pixel buffer is separate from both.
static uint8_t *commands;
static int payload_end;
static void record(const dt_prim_t *p);
#define EMIT(p) do { if (commands) record(p); else paint(p); } while (0)
#else
#define EMIT(p) ((void)0)
#endif

void dt_gfx_set_memory(void *mem, uint32_t size) {
  uint8_t *m = (uint8_t *)mem;
  uint32_t pr = DT_MAX_PRIMS * sizeof(dt_prim_t), pt = DT_MAX_POINTS * sizeof(int16_t);
  if (size < pr + pt + 256) { prims = NULL; return; }
  prims  = (dt_prim_t *)m;                  max_prims = DT_MAX_PRIMS;
  points = (int16_t *)(m + pr);             max_points = DT_MAX_POINTS;
  text_pool = (char *)(m + pr + pt);
  max_text = size - pr - pt;
  if (max_text > DT_TEXT_POOL) max_text = DT_TEXT_POOL;
}
static dt_color_t bg_color;

static dt_prim_t *add(uint8_t type, dt_color_t c) {
#ifdef DT_IMMEDIATE
  dt_prim_t *p = &immediate;
#else
  if (!prims || n_prims >= max_prims) { overflow = 1; return NULL; }
  dt_prim_t *p = &prims[n_prims++];
#endif
  p->type = type;
  p->c = c;
  return p;
}

void dt_gfx_begin(dt_color_t background) {
  n_prims = n_points = n_text = overflow = 0;
  bg_color = background;
#ifdef DT_IMMEDIATE
  if (!commands) strip_background(background);
#endif
}

int dt_gfx_prim_count(void) { return n_prims; }
int dt_gfx_overflow(void)   { return overflow; }

const char *dt_strdup(const char *s) {
#ifdef DT_IMMEDIATE
  return s; // consumed synchronously by the primitive
#else
  int len = strlen(s) + 1;
  if (!prims || n_text + len > max_text) { overflow = 1; return ""; }
  char *d = &text_pool[n_text];
  memcpy(d, s, len);
  n_text += len;
  return d;
#endif
}

// Everything below is stored in real pixels. At one to one DT_PX() changes nothing.
#define DT_THICK(t) (((t) * DT_SCALE2 + 1) >> 1)   // line thickness: 1 -> 2 and 2 -> 3 at one and a half
#define DT_HAIR     ((DT_SCALE2 + 1) >> 1)         // thinnest line that still looks even

static void rect_px(int x, int y, int w, int h, dt_color_t c) {
  if (w <= 0 || h <= 0) return;
  dt_prim_t *p = add(P_RECT, c);
  if (!p) return;
  p->x = x; p->y = y; p->w = w; p->h = h;
  EMIT(p);
}

void dt_rect(int x, int y, int w, int h, dt_color_t c) {
  if (w <= 0 || h <= 0) return;
  // Edges, not sizes, are scaled: boxes that touch on the layout grid still touch on the screen
  int x0 = DT_X(x), y0 = DT_Y(y), dw = DT_X(x + w) - x0, dh = DT_Y(y + h) - y0;
  if (dw < DT_HAIR) dw = DT_HAIR;
  if (dh < DT_HAIR) dh = DT_HAIR;
  rect_px(x0, y0, dw, dh, c);
}

void dt_frame(int x, int y, int w, int h, int t, dt_color_t c) {
  int x0 = DT_X(x), y0 = DT_Y(y), x1 = DT_X(x + w), y1 = DT_Y(y + h), d = DT_THICK(t);
  rect_px(x0, y0, x1 - x0, d, c);
  rect_px(x0, y1 - d, x1 - x0, d, c);
  rect_px(x0, y0 + d, d, y1 - y0 - 2 * d, c);
  rect_px(x1 - d, y0 + d, d, y1 - y0 - 2 * d, c);
}

void dt_hline(int x, int y, int w, int t, dt_color_t c) { dt_rect(x, y, w, t, c); }
void dt_vline(int x, int y, int h, int t, dt_color_t c) { dt_rect(x, y, t, h, c); }

void dt_hdash(int x, int y, int w, int t, int on, int off, dt_color_t c) {
  dt_prim_t *p = add(P_HDASH, c);
  if (!p) return;
  p->x = DT_X(x); p->y = DT_Y(y); p->w = DT_X(x + w) - p->x; p->h = DT_THICK(t);
  p->a = DT_X(on) ? DT_X(on) : 1; p->b = DT_X(off) ? DT_X(off) : 1;
  EMIT(p);
}

void dt_vdash(int x, int y, int h, int t, int on, int off, dt_color_t c) {
  dt_prim_t *p = add(P_VDASH, c);
  if (!p) return;
  p->x = DT_X(x); p->y = DT_Y(y); p->w = DT_THICK(t); p->h = DT_Y(y + h) - p->y;
  p->a = DT_Y(on) ? DT_Y(on) : 1; p->b = DT_Y(off) ? DT_Y(off) : 1;
  EMIT(p);
}

static dt_prim_t *add_points(uint8_t type, const int16_t *xy, int n, dt_color_t c) {
#ifdef DT_IMMEDIATE
  points = (int16_t *)xy; // consumed before the caller reuses its scratch space
  n_points = 0;
#else
  if (n < 2 || n_points + 2 * n > max_points) { overflow = 1; return NULL; }
#endif
  dt_prim_t *p = add(type, c);
  if (!p) return NULL;
  int minx = 32767, miny = 32767, maxx = -32768, maxy = -32768;
  for (int i = 0; i < n; i++) {
    int x = DT_X(xy[2 * i]), y = DT_Y(xy[2 * i + 1]);
#ifndef DT_IMMEDIATE
    points[n_points + 2 * i] = xy[2 * i]; points[n_points + 2 * i + 1] = xy[2 * i + 1];
#endif
    if (x < minx) minx = x;
    if (x > maxx) maxx = x;
    if (y < miny) miny = y;
    if (y > maxy) maxy = y;
  }
  p->u.p.first = n_points; p->u.p.n = n;
  n_points += 2 * n;
  p->x = minx; p->y = miny; p->w = maxx - minx + 1; p->h = maxy - miny + 1;
  return p;
}

void dt_poly(const int16_t *xy, int n, dt_color_t c) {
  dt_prim_t *p = add_points(P_POLY, xy, n, c);
  if (p) EMIT(p);
}

void dt_bits(int x, int y, const uint8_t *bits, int n, int stride, int scale, dt_color_t c) {
  if (n <= 0 || scale <= 0) return;
  dt_prim_t *p = add(P_BITS, c);
  if (!p) return;
  p->x = DT_X(x); p->y = DT_Y(y); p->w = DT_X(n * scale); p->h = DT_Y(n * scale); p->a = scale;
  p->u.m.b = bits; p->u.m.n = n; p->u.m.stride = stride;
  EMIT(p);
}

void dt_polyline(const int16_t *xy, int n, int thick, dt_color_t c) {
  dt_prim_t *p = add_points(P_LINE, xy, n, c);
  if (!p) return;
  thick = DT_THICK(thick);
  p->a = thick;
  p->x -= thick; p->y -= thick; p->w += 2 * thick; p->h += 2 * thick;
  EMIT(p);
}

static const dt_glyph_t *glyph(const dt_font_t *f, uint8_t ch) {
  if (ch < f->first || ch > f->last) ch = '?';
  if (ch < f->first || ch > f->last) return NULL;
  return &f->g[ch - f->first];
}

static int text_width_px(const dt_font_t *f, const char *s) {
  int w = 0;
  for (; *s; s++) {
    const dt_glyph_t *g = glyph(f, (uint8_t)*s);
    if (g) w += g->adv;
  }
  return w;
}

// In layout pixels, rounded up, so anything laid out beside the text clears it
int dt_text_width(const dt_font_t *f, const char *s) {
#ifdef DT_H_SD
  return (text_width_px(f, s) * 4 + 2) / 3;
#else
  return (text_width_px(f, s) * 2 + DT_SCALE2 - 1) / DT_SCALE2;
#endif
}

void dt_text(int x, int y, const dt_font_t *f, dt_color_t c, int align, const char *s) {
  if (!s || !*s) return;
#ifdef DT_IMMEDIATE
  if (DT_Y(y) >= band_y + band_h || DT_Y(y) + DT_Y(f->height) + 2 <= band_y) return;
#endif
  int w = text_width_px(f, s);
  x = DT_X(x);
  if (align == DT_CENTER) x -= w / 2;
  else if (align == DT_RIGHT) x -= w;
  dt_prim_t *p = add(P_TEXT, c);
  if (!p) return;
  // A font's height is in layout pixels; scaled glyphs can round a pixel or two past it
  p->x = x; p->y = DT_Y(y); p->w = w; p->h = DT_Y(f->height) + 2;
  p->u.t.f = f; p->u.t.s = s;
  EMIT(p);
}

//------------------------------------------------------------------------------
// Rendering
//------------------------------------------------------------------------------
#define SWAP16(v) ((uint16_t)(((v) >> 8) | ((v) << 8)))

static inline void put(int x, int y, dt_color_t c) {
  if ((unsigned)x >= DT_DW) return;
  y -= band_y;
  if ((unsigned)y >= (unsigned)band_h) return;
  band[y * DT_DW + x] = SWAP16(c);
}

static void fill(int x, int y, int w, int h, dt_color_t c) {
  int x1 = x + w, y1 = y + h;
  if (x < 0) x = 0;
  if (x1 > DT_DW) x1 = DT_DW;
  if (y < band_y) y = band_y;
  if (y1 > band_y + band_h) y1 = band_y + band_h;
  uint16_t v = SWAP16(c);
  for (; y < y1; y++) {
    uint16_t *row = &band[(y - band_y) * DT_DW];
    for (int i = x; i < x1; i++) row[i] = v;
  }
}

// Blend color c over the band pixel with alpha a (0..15)
static inline void blend(int x, int y, dt_color_t c, int a) {
  if (a <= 0 || (unsigned)x >= DT_DW) return;
  y -= band_y;
  if ((unsigned)y >= (unsigned)band_h) return;
  uint16_t *d = &band[y * DT_DW + x];
  if (a >= 15) { *d = SWAP16(c); return; }
  uint16_t b = SWAP16(*d);
  int br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  int fr = c >> 11, fg = (c >> 5) & 63, fb = c & 31;
#ifdef DT_IMMEDIATE
  // Exact unsigned /15 for RGB565 blend numerators (0..952). The M0
  // otherwise calls the software division routine three times per pixel.
  int r = ((fr * a + br * (15 - a) + 7) * 2185) >> 15;
  int g = ((fg * a + bg * (15 - a) + 7) * 2185) >> 15;
  int bl = ((fb * a + bb * (15 - a) + 7) * 2185) >> 15;
#else
  int r = (fr * a + br * (15 - a) + 7) / 15;
  int g = (fg * a + bg * (15 - a) + 7) / 15;
  int bl = (fb * a + bb * (15 - a) + 7) / 15;
#endif
  *d = SWAP16((uint16_t)((r << 11) | (g << 5) | bl));
}

static void draw_glyph(int gx, int gy, const dt_font_t *f, const dt_glyph_t *g, dt_color_t c) {
  int w = g->w, h = g->h;
  if (w == 0 || h == 0) return;
  int r0 = band_y - gy, r1 = band_y + band_h - gy;    // rows inside this band
  if (r0 < 0) r0 = 0;
  if (r1 > h) r1 = h;
  if (r0 >= r1) return;
  const uint8_t *d = f->bits + g->off;
  if (!f->rle) {
    for (int r = r0; r < r1; r++)
      for (int col = 0; col < w; col++) {
        int i = r * w + col;
        int a = (i & 1) ? (d[i >> 1] & 15) : (d[i >> 1] >> 4);
        if (a) blend(gx + col, gy + r, c, a);
      }
    return;
  }
  // Run-length: byte = value << 4 | (run - 1); decode from the start, skip rows above the band
  int pos = 0, end = r1 * w, start = r0 * w;
  while (pos < end) {
    uint8_t v = *d++;
    int a = v >> 4, n = (v & 15) + 1;
    if (a && pos + n > start) {
      for (int k = 0; k < n; k++) {
        int i = pos + k;
        if (i < start || i >= end) continue;
        blend(gx + i % w, gy + i / w, c, a);
      }
    }
    pos += n;
  }
}

static void draw_text(const dt_prim_t *p) {
  int x = p->x;
  for (const char *s = p->u.t.s; *s; s++) {
    const dt_glyph_t *g = glyph(p->u.t.f, (uint8_t)*s);
    if (!g) continue;
    draw_glyph(x + g->xo, p->y + g->yo, p->u.t.f, g, p->c);
    x += g->adv;
  }
}

// Even-odd scanline fill, sampling each row at its center
static void draw_poly(const dt_prim_t *p) {
  const int16_t *xy = &points[p->u.p.first];
  int n = p->u.p.n;
  int ya = p->y > band_y ? p->y : band_y;
  int yb = p->y + p->h < band_y + band_h ? p->y + p->h : band_y + band_h;
  for (int y = ya; y < yb; y++) {
    float sy = y + 0.5f, xs[16];
    int k = 0;
    for (int i = 0; i < n && k < 16; i++) {
      float x0 = DT_X(xy[2 * i]), y0 = DT_Y(xy[2 * i + 1]);
      float x1 = DT_X(xy[2 * ((i + 1) % n)]), y1 = DT_Y(xy[2 * ((i + 1) % n) + 1]);
      if ((y0 <= sy && y1 > sy) || (y1 <= sy && y0 > sy))
        xs[k++] = x0 + (sy - y0) * (x1 - x0) / (y1 - y0);
    }
    for (int i = 1; i < k; i++)                         // sort (k is tiny)
      for (int j = i; j > 0 && xs[j] < xs[j - 1]; j--) { float t = xs[j]; xs[j] = xs[j - 1]; xs[j - 1] = t; }
    for (int i = 0; i + 1 < k; i += 2) {
      int xa = (int)(xs[i] + 0.5f), xb = (int)(xs[i + 1] + 0.5f);
      fill(xa, y, xb - xa, 1, p->c);
    }
  }
}

// Thick line: step along the major axis, square brush
static void draw_line(const dt_prim_t *p) {
  const int16_t *xy = &points[p->u.p.first];
  int t = p->a, h0 = t / 2;
  for (int i = 0; i + 1 < p->u.p.n; i++) {
    int x0 = DT_X(xy[2 * i]), y0 = DT_Y(xy[2 * i + 1]), x1 = DT_X(xy[2 * i + 2]), y1 = DT_Y(xy[2 * i + 3]);
    int ymin = (y0 < y1 ? y0 : y1) - t, ymax = (y0 > y1 ? y0 : y1) + t;
    if (ymax < band_y || ymin >= band_y + band_h) continue;
    int dx = x1 - x0, dy = y1 - y0;
    int steps = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) : (dy < 0 ? -dy : dy);
    if (steps == 0) steps = 1;
    for (int s = 0; s <= steps; s++) {
      int x = x0 + (dx * s + (dx >= 0 ? steps / 2 : -steps / 2)) / steps;
      int y = y0 + (dy * s + (dy >= 0 ? steps / 2 : -steps / 2)) / steps;
      fill(x - h0, y - h0, t, t, p->c);
    }
  }
}

static void draw_dash(const dt_prim_t *p) {
  int period = p->a + p->b;
  if (p->type == P_HDASH) {
    for (int x = 0; x < p->w; x++)
      if (x % period < p->a) fill(p->x + x, p->y, 1, p->h, p->c);
  } else {
    int ya = p->y > band_y ? p->y : band_y;
    int yb = p->y + p->h < band_y + band_h ? p->y + p->h : band_y + band_h;
    for (int y = ya; y < yb; y++)
      if ((y - p->y) % period < p->a) fill(p->x, y, p->w, 1, p->c);
  }
}

// 1-bit image: runs of set modules in the rows that cross this band
static void draw_bits(const dt_prim_t *p) {
  int s = p->a, n = p->u.m.n;
  for (int r = 0; r < n; r++) {
    int y = p->y + DT_Y(r * s), sy = DT_Y((r + 1) * s) - DT_Y(r * s);
    if (y >= band_y + band_h || y + sy <= band_y) continue;
    const uint8_t *row = p->u.m.b + r * p->u.m.stride;
    for (int c = 0; c < n;) {
      if (!(row[c >> 3] & (0x80 >> (c & 7)))) { c++; continue; }
      int e = c;
      while (e < n && (row[e >> 3] & (0x80 >> (e & 7)))) e++;
      fill(p->x + DT_X(c * s), y, DT_X(e * s) - DT_X(c * s), sy, p->c);
      c = e;
    }
  }
}

static void paint(const dt_prim_t *p) {
  if (p->y >= band_y + band_h || p->y + p->h <= band_y) return;
  switch (p->type) {
    case P_RECT:  fill(p->x, p->y, p->w, p->h, p->c); break;
    case P_TEXT:  draw_text(p); break;
    case P_POLY:  draw_poly(p); break;
    case P_LINE:  draw_line(p); break;
    case P_HDASH:
    case P_VDASH: draw_dash(p); break;
    case P_BITS:  draw_bits(p); break;
  }
}

#ifdef DT_IMMEDIATE
static void strip_background(dt_color_t c) { fill(0, band_y, DT_DW, band_h, c); }

void dt_gfx_strip(uint16_t *buf, int y, int rows) {
  band = buf;
  band_y = y;
  band_h = rows;
}

static void save_command(dt_prim_t p, const void *data, int bytes) {
  // Keep coordinate payloads halfword aligned; commands are serialized so
  // the SPI buffer need not have dt_prim_t's native pointer alignment.
  int offset = (payload_end - bytes) & ~1;
  if (offset < (n_prims + 1) * (int)sizeof p) { overflow = 1; return; }
  if (bytes) {
    memcpy(commands + offset, data, bytes);
    if (p.type == P_TEXT) p.u.t.s = (const char *)commands + offset;
    else p.u.p.first = offset / 2;
    payload_end = offset;
  }
  memcpy(commands + n_prims++ * sizeof p, &p, sizeof p);
}

static void record(const dt_prim_t *p) {
  if (overflow || p->y >= band_y + band_h || p->y + p->h <= band_y) return;
  if (p->type == P_LINE) {
    // Keep only connected runs of segments touching this slice. In
    // particular, a Smith grid circle need not be stored in its entirety.
    int first = 0;
    for (int i = 1; i <= p->u.p.n; i++) {
      if (i < p->u.p.n) {
        int a = DT_Y(points[i * 2 - 1]), b = DT_Y(points[i * 2 + 1]);
        int lo = band_y - p->a, hi = band_y + band_h + p->a;
        if (!(a < lo && b < lo) && !(a >= hi && b >= hi)) continue;
      }
      if (i - first >= 2) {
        dt_prim_t run = *p;
        run.u.p.n = i - first;
        save_command(run, points + 2 * first, run.u.p.n * 4);
        if (overflow) return;
      }
      first = i;
    }
  } else if (p->type == P_POLY) save_command(*p, points, p->u.p.n * 4);
  else if (p->type == P_TEXT) save_command(*p, p->u.t.s, strlen(p->u.t.s) + 1);
  else save_command(*p, NULL, 0);
}

void dt_gfx_record(uint16_t *arena, int bytes, int y, int rows) {
  commands = (uint8_t *)arena;
  payload_end = bytes;
  band_y = y;
  band_h = rows;
}

bool dt_gfx_finish_record(void) {
  points = (int16_t *)(void *)commands;
  commands = NULL;
  return !overflow;
}

void dt_gfx_replay(uint16_t *buf, int y, int rows) {
  dt_gfx_strip(buf, y, rows);
  strip_background(bg_color);
  const uint8_t *src = (const uint8_t *)(const void *)points;
  for (int i = 0; i < n_prims; i++) {
    dt_prim_t p;
    memcpy(&p, src + i * sizeof p, sizeof p);
    paint(&p);
  }
}
#endif

void dt_gfx_render(int y0, int y1, uint16_t *buf, int buf_pixels, dt_flush_t flush) {
  int bh = buf_pixels / DT_DW;
  if (bh < 1 || !prims) return;
  if (y0 < 0) y0 = 0;
  if (y1 > DT_H) y1 = DT_H;
  y0 = DT_Y(y0); y1 = DT_Y(y1);
  band = buf;
  for (band_y = y0; band_y < y1; band_y += bh) {
    band_h = (band_y + bh <= y1) ? bh : y1 - band_y;
    fill(0, band_y, DT_DW, band_h, bg_color);
    for (int i = 0; i < n_prims; i++) paint(&prims[i]);
    flush(band_y, band_h, buf);
  }
}

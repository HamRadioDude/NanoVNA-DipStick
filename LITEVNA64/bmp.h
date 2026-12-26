/*
 * DipStick for the LiteVNA 64: a BMP file from what the panel is told to draw.
 * No file system in here: the caller gives one function that writes bytes at
 * an offset in the file (shot.c: FatFs; a host test: a buffer).
 * Use: bmp_begin(), then hand bmp_win and bmp_run to lcd_capture_sink while
 * the screen is drawn, then bmp_end().
 * GPL v3 or later, like DipStick.
 */
#ifndef LV_BMP_H
#define LV_BMP_H
#include <stdint.h>

#define BMP_MAX_W 480                         /* widest screen the row buffer holds */
#define BMP_MAX_H 480                         /* tallest one (one bit per row is kept) */
typedef int (*bmp_write_fn)(void *ctx, uint32_t off, const void *p, uint32_t n);   /* 1 = written */

/* Writes the header of a w x h picture (16 bits, RGB565, top-down, pixels from byte 512). What the panel does not draw is black. 1 = ok. */
int  bmp_begin(bmp_write_fn wr, void *ctx, int w, int h);
void bmp_win(int x0, int y0, int x1, int y1);        /* a window the panel is told to fill */
void bmp_run(uint16_t c, uint32_t n);                /* n pixels of colour c into it, row by row */
int  bmp_end(void);                                  /* 1 if every write worked */
uint32_t bmp_size(int w, int h);                     /* the file's size in bytes */
#endif

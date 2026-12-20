#!/usr/bin/env python3
"""Exercise the actual bounded LCD renderers with a 1024-pixel buffer."""
import os
from pathlib import Path
import subprocess
import tempfile

source = (Path(__file__).resolve().parents[2] / "lcd.c").read_text()
def extract(signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start) + 2]

fixture = r"""#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
#define SPI_BUFFER_SIZE 1024
#define DT_LITE_RAM_SMALL
typedef uint16_t pixel_t;
static pixel_t spi_buffer[SPI_BUFFER_SIZE], framebuffer[240][320];
static pixel_t foreground_color=0xffff,background_color=0;
static uint8_t glyph[10]={0x80,0x44,0x28,0x10,0x28,0x44,0x80,0xFC,0,0xFC};
#define FONT_GET_DATA(c) glyph
#define FONT_GET_WIDTH(c) 6
#define FONT_GET_HEIGHT 10
static void lcd_bulk(int x,int y,int w,int h){
 assert(w*h<=SPI_BUFFER_SIZE && x>=0 && y>=0 && x+w<=320 && y+h<=240);
 for(int r=0;r<h;r++)memcpy(&framebuffer[y+r][x],spi_buffer+r*w,w*sizeof(pixel_t));
}
"""
tests = r"""int main(void){
 static uint8_t bitmap[240*40];
 int cases=0;
 for(unsigned w=1;w<=320;w+=7){
  unsigned stride=(w+7)/8,h=190;
  for(unsigned i=0;i<stride*h;i++)bitmap[i]=(uint8_t)(i*137u+23u);
  lcd_blitBitmap(0,0,w,h,bitmap);
  for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++)
    assert(framebuffer[y][x]==((bitmap[y*stride+x/8]&(0x80u>>(x%8)))?foreground_color:background_color));
  cases++;
 }
 for(unsigned size=1;size<=20;size++){
  assert(lcd_drawchar_size('A',0,0,size)==6*size);
  for(unsigned y=0;y<10*size;y++)for(unsigned x=0;x<6*size;x++)
    assert(framebuffer[y][x]==((glyph[y/size]&(0x80u>>(x/size)))?foreground_color:background_color));
  cases++;
 }
 printf("LCD strip tests: %d cases passed (1024 pixels, no out-of-bounds).\n",cases);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    c = Path(tmp) / "test.c"
    exe = Path(tmp) / "test"
    c.write_text(fixture + extract("void lcd_blitBitmap(") + "\n"
                 + extract("int lcd_drawchar_size(") + "\n" + tests)
    subprocess.run([os.environ.get("CC", "cc"), "-O1", "-g",
                    "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                    str(c), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)

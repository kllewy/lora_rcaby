// Atrapa TFT_eSPI: zamiast rysowac, zapisuje polecenia rysowania (potem odtwarza je render.py).
#pragma once
#include <stdint.h>
#include <stdio.h>
#define TFT_WHITE 0xFFFF
#define TFT_CYAN 0x07FF
#define TFT_YELLOW 0xFFE0
#define TFT_GREEN 0x07E0
#define TFT_RED 0xF800
#define TFT_ORANGE 0xFDA0
#define TFT_DARKGREY 0x7BEF
#define TFT_LIGHTGREY 0xD69A
struct TFT_eSPI {
  uint16_t fg = 0xFFFF, bg = 0;
  void init() {} void setRotation(int) {}
  uint16_t color565(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
  void setTextColor(uint16_t f, uint16_t b) { fg = f; bg = b; }
  void fillScreen(uint16_t c) { printf("clear %u\n", c); }
  void fillRect(int x, int y, int w, int h, uint16_t c) { printf("fillrect %d %d %d %d %u\n", x, y, w, h, c); }
  void drawRect(int x, int y, int w, int h, uint16_t c) { printf("rect %d %d %d %d %u\n", x, y, w, h, c); }
  void fillCircle(int x, int y, int r, uint16_t c) { printf("fillcircle %d %d %d %u\n", x, y, r, c); }
  void drawCircle(int x, int y, int r, uint16_t c) { printf("circle %d %d %d %u\n", x, y, r, c); }
  void drawString(const char* s, int x, int y, int font) { printf("text %d %d %d %u %u %s\n", x, y, font, fg, bg, s); }
};

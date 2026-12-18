#pragma once
#include <stdint.h>

namespace gfx {
constexpr uint16_t kBlack = 0x0000, kWhite = 0xFFFF, kRed = 0xF800, kGreen = 0x07E0, kBlue = 0x22BF,
                   kYellow = 0xFFE0, kCyan = 0x07FF, kMagenta = 0xF81F, kOrange = 0xFD20,
                   kGray = 0x4208, kPurple = 0x801F;
void fill(int x, int y, int w, int h, uint16_t color);
void text(int x, int y, const char* s, int scale, uint16_t fg, uint16_t bg);
void center(int cx, int y, const char* s, int scale, uint16_t fg, uint16_t bg);
void line(int x0, int y0, int x1, int y1, int thick, uint16_t color);
}

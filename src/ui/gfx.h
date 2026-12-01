// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Portable 8-bit indexed canvas. No Arduino code, so the Mac preview draws the same pixels.
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
namespace gfx {
constexpr int W = 205, H = 251;
enum : uint8_t { BLK, MAROON, BLOOD, RED, ORANGE, YELLOW, PINKD, CRIM, PINKH, PINK, PINKL,
                 NAVY, INDIGO, VIOLET, LILAC, BARK, OLIVE, TAN, SAND, CREAM, GREEND, GREEN, MINT, WHITE, COLORS };
// Sampled from the reference art, nudged a little for an AMOLED.
constexpr uint8_t kRgb[COLORS][3] = {
  {0, 0, 0}, {0x51, 9, 7}, {0x9b, 7, 10}, {0xeb, 12, 3}, {0xf6, 0x5a, 12}, {0xff, 0xd0, 0x3a},
  {0x7a, 4, 0x34}, {0xe2, 5, 0x49}, {0xf6, 0x27, 0x80}, {0xfc, 0x62, 0xa2}, {0xff, 0xa6, 0xc8},
  {0x24, 14, 0x45}, {0x51, 0x34, 0x82}, {0x6c, 0x4c, 0xb0}, {0x96, 0x71, 0xc6}, {0x2c, 0x1b, 8}, {0x5d, 0x3a, 17}, {0x87, 0x58, 28},
  {0xd4, 0xb6, 0x6d}, {0xf4, 0xd6, 0x9c}, {0x0c, 0x3c, 16}, {0x34, 0xab, 0x29}, {0x1d, 0xd2, 0x94}, {255, 255, 245}};
inline uint8_t bayer(int x, int y) {   // 0..15
  static const uint8_t m[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
  return m[y & 3][x & 3];
}
struct Cv {
  uint8_t* p = nullptr;
  void px(int x, int y, uint8_t c) { if (unsigned(x) < unsigned(W) && unsigned(y) < unsigned(H)) p[y * W + x] = c; }
  void hl(int x, int y, int w, uint8_t c) {
    if (y < 0 || y >= H) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > W) w = W - x;
    if (w > 0) memset(p + y * W + x, c, w);
  }
  void vl(int x, int y, int h, uint8_t c) { for (int i = 0; i < h; ++i) px(x, y + i, c); }
  void rect(int x, int y, int w, int h, uint8_t c) { for (int i = 0; i < h; ++i) hl(x, y + i, w, c); }
  void line(int x0, int y0, int x1, int y1, uint8_t c) {
    const int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    for (int e = dx + dy;;) {
      px(x0, y0, c);
      if (x0 == x1 && y0 == y1) break;
      const int e2 = 2 * e;
      if (e2 >= dy) { e += dy; x0 += sx; }
      if (e2 <= dx) { e += dx; y0 += sy; }
    }
  }
  void disc(int cx, int cy, int r, uint8_t c) {
    for (int y = -r; y <= r; ++y) { const int w = int(sqrtf(float(r * r - y * y))); hl(cx - w, cy + y, 2 * w + 1, c); }
  }
  // Rectangle with cut corners: the panel shape used everywhere.
  void cham(int x, int y, int w, int h, int k, uint8_t c) {
    for (int i = 0; i < h; ++i) {
      const int d = i < k ? k - i : (i >= h - k ? i - (h - k - 1) : 0);
      hl(x + d, y + i, w - 2 * d, c);
    }
  }
  void chamLine(int x, int y, int w, int h, int k, uint8_t c) {
    const int r = x + w - 1, b = y + h - 1;
    line(x + k, y, r - k, y, c); line(x + k, b, r - k, b, c); line(x, y + k, x, b - k, c); line(r, y + k, r, b - k, c);
    line(x, y + k, x + k, y, c); line(r - k, y, r, y + k, c); line(x, b - k, x + k, b, c); line(r - k, b, r, b - k, c);
  }
  void text(const char* s, int x, int y, uint8_t c, int z = 1);
  static int textW(const char* s, int z = 1) { return int(strlen(s)) * 6 * z - z; }
  void center(const char* s, int y, uint8_t c, int z = 1) { text(s, (W - textW(s, z)) / 2, y, c, z); }
  void centerInk(const char* s, int y, uint8_t c, int z = 1) {   // with a black outline
    const int x = (W - textW(s, z)) / 2;
    for (int a = -1; a <= 1; ++a) for (int b = -1; b <= 1; ++b) if (a || b) text(s, x + a, y + b, BLK, z);
    text(s, x, y, c, z);
  }
};
}  // namespace gfx

// SPDX-License-Identifier: GPL-3.0-only
#include "ui.h"
#include <Arduino_GFX_Library.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>
#include "../board/pins.h"
#include "view.h"
// Drawn at 205x251 with a 24-colour palette in internal RAM, pixel-doubled to 410x502 on the way out.
// Every panel pixel is written every frame: untouched panel RAM is not black on this display.
namespace ui {
uint32_t lastDrawUs = 0, lastPushUs = 0;
namespace {
constexpr int PW = gfx::W * 2, PH = gfx::H * 2, kRows = 4;   // half-size rows per transfer
Arduino_CO5300* panel = nullptr;
Arduino_ESP32QSPI* bus = nullptr;
gfx::Cv cv;
uint32_t* strip = nullptr;
uint32_t lut[256];                       // two identical big-endian RGB565 pixels
uint8_t peaks[scenes::kPeaks];
int peaksFor = -1;
void push() {
  const uint8_t* src = cv.p;
  panel->startWrite();
  panel->writeAddrWindow(0, 0, PW, PH);
  for (int y = 0; y < gfx::H;) {
    uint32_t* d = strip;
    for (int rows = 0; rows < kRows && y < gfx::H; ++rows, ++y) {
      uint32_t* row = d;
      for (int x = 0; x < gfx::W; ++x) *d++ = lut[*src++];
      memcpy(d, row, PW * 2); d += gfx::W;
    }
    bus->writeBytes(reinterpret_cast<uint8_t*>(strip), uint32_t(d - strip) * 4);
  }
  panel->endWrite();
}
}  // namespace

bool begin() {
  bus = new Arduino_ESP32QSPI(pin::LCD_CS, pin::LCD_CLK, pin::LCD_D0, pin::LCD_D1, pin::LCD_D2, pin::LCD_D3);
  // GFX 1.6.9 signature (some older releases had an extra `ips` flag). Column offset is 22.
  panel = new Arduino_CO5300(bus, pin::LCD_RST, 0, PW, PH, 22, 0, 0, 0);
  if (!panel->begin(40000000)) return false;
  cv.p = static_cast<uint8_t*>(heap_caps_malloc(gfx::W * gfx::H, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  strip = static_cast<uint32_t*>(heap_caps_aligned_alloc(16, PW * 2 * kRows * 2, MALLOC_CAP_DMA));
  auto* scratch = static_cast<uint8_t*>(heap_caps_malloc(gfx::W * gfx::H, MALLOC_CAP_SPIRAM));
  if (!cv.p || !strip || !scratch) return false;
  for (int i = 0; i < 256; ++i) {
    const auto* c = gfx::kRgb[i < gfx::COLORS ? i : 0];
    const uint16_t be = __builtin_bswap16(RGB565(c[0], c[1], c[2]));
    lut[i] = uint32_t(be) << 16 | be;
  }
  memset(cv.p, 0, gfx::W * gfx::H);
  push();
  brightness(170);
  scenes::init(scratch);
  return true;
}
void brightness(uint8_t v) { if (panel) panel->setBrightness(v); }

void frame(ws::Engine& e, const Info& in) {
  const int64_t t0 = esp_timer_get_time();
  scenes::View v;
  fillView(v, e.c, e.st, in);
  const int len = e.st.takeLen.load();
  if (v.cap == 0 && len != peaksFor) { takePeaks(e.take(), len, e.takeGain(), peaks); peaksFor = len; }   // new take: once
  else if (v.cap != 0) peaksFor = -1;
  v.peaks = peaks;
  static uint32_t n = 0; v.frame = n++;
  scenes::draw(cv, v);
  const int64_t t1 = esp_timer_get_time();
  push();
  lastDrawUs = uint32_t(t1 - t0); lastPushUs = uint32_t(esp_timer_get_time() - t1);
}
}  // namespace ui

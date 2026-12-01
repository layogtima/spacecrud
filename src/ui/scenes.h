// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "gfx.h"
namespace scenes {
// Console layout shared by Mangle and Scrap, in half-size pixels. main.cpp uses it for touch.
constexpr int kScopeX = 18, kScopeY = 54, kScopeW = 169, kScopeH = 112;
constexpr int kDialX = kScopeX + kScopeW / 2, kDialY = kScopeY + kScopeH / 2, kDialR = 50;
constexpr int kMeterX[3] = {14, 75, 135}, kMeterW = 56, kMeterTop = 170;
constexpr int kPlateTop = 24, kPlateBottom = 52;
constexpr int kPeaks = 128;
struct View {
  int scene = 0, cap = 0;                 // numbering as in engine.h
  bool raw = false, touched = false, usb = false, hasTake = false;
  int tx = 0, ty = 0, volume = -1, battery = -1;
  bool texture = false, root = true, hint = false, splash = false, bootHeld = false;
  int step = 0; uint32_t deals = 0;
  float dial = 0, lvl[3] = {0.8f, 0.8f, 0.8f}, lamp[3] = {0, 0, 0}, tiltY = 0;   // dial in turns
  float x = 0.5f, y = 0.5f, level = 0, mic = 0, tilt = 0, rate = 0.5f, play = 0, recSec = 0;
  const uint8_t* peaks = nullptr;         // kPeaks values, 0..255
  uint32_t frame = 0;
};
void init(uint8_t* scratch);              // W*H bytes, any RAM: holds the rock field
void draw(gfx::Cv& c, const View& v);
enum Part { Plate, Meter, Knob, Scope, Iris, Dither, Letters, PartCount };
void part(gfx::Cv& c, Part p, float value);   // one piece of the kit on its own, for the documentation
}  // namespace scenes

// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cmath>
#include <cstdint>
namespace ws {
constexpr float kPi = 3.14159265358979f;
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
// Padé tanh, clamped so it never exceeds +-1.
inline float softClip(float x) {
  x = clampf(x, -3.0f, 3.0f);
  const float x2 = x * x;
  return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
// xorshift32: deterministic across host and device.
struct Rng {
  uint32_t s = 0x1234567u;
  void seed(uint32_t v) { s = v ? v : 0x1234567u; for (int i = 0; i < 8; ++i) next(); }
  uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  float uni() { return (next() >> 8) * (1.0f / 16777216.0f); }        // [0,1)
  float bi() { return uni() * 2.0f - 1.0f; }                          // [-1,1)
  int range(int n) { return n > 0 ? int(uint64_t(next()) * n >> 32) : 0; }
};
inline float noteHz(float midi) { return 440.0f * exp2f((midi - 69.0f) / 12.0f); }
}  // namespace ws

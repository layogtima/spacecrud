// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// A made-up field recording for people without a microphone handy: a hummed tune, taps and bells.
#include <cmath>
#include "../src/engine/util.h"
inline float demoTape(uint32_t n) {          // n: samples at 32 kHz, repeats every 8 s
  using namespace ws;
  constexpr int R = 32000;
  const float t = float(n % (8 * R)) / R;
  static const float tune[8] = {57, 60, 64, 62, 57, 67, 64, 60};
  float s = 0;
  { const int k = int(t); const float u = t - k, hz = noteHz(tune[k & 7]) * (1 + 0.006f * sinf(2 * kPi * 5.2f * t));
    const float env = fminf(u * 9, 1) * fminf((1 - u) * 5, 1), open = 0.5f + 0.5f * sinf(2 * kPi * 0.37f * t);
    const float f1 = 320 + 480 * open, f2 = 900 + 500 * open;      // "ooh" to "aah"
    for (int h = 1; h <= 14; ++h) {
      const float f = hz * h, a = (f - f1) / 160, b = (f - f2) / 260;
      s += env * (expf(-a * a) + 0.45f * expf(-b * b) + 0.06f) / sqrtf(float(h)) * sinf(2 * kPi * fmodf(hz * h * u, 1.0f)) * 0.30f;
    } }
  { const float p = fmodf(t + 0.5f, 1.0f);                         // taps
    uint32_t h = n * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
    s += (float(h & 0xffff) / 32768.0f - 1) * expf(-p * 60) * 0.30f; }
  { const float p = fmodf(t + 0.25f, 2.0f);                        // bells
    s += 0.14f * expf(-p * 4) * (sinf(2 * kPi * 1318.5f * p) + 0.6f * sinf(2 * kPi * 3640.0f * p)); }
  return clampf(s * 0.8f, -0.95f, 0.95f);
}

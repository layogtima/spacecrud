// SPDX-License-Identifier: GPL-3.0-only
#include "scrap.h"
namespace ws {
void TakeMap::build(const int16_t* take, int len) {
  n = 0; tune = 0;
  constexpr int H = 256;
  if (len < kSampleRate / 4) return;
  // Onsets: a frame clearly louder than its recent past. Spread across the take, loudest kept.
  float past = 0; int last = -kSampleRate;
  int bestAt = 0; float bestE = 0;
  for (int f = 0; (f + 1) * H <= len; ++f) {
    float e = 0;
    for (int i = 0; i < H; i += 2) { const float v = take[f * H + i] / 32768.0f; e += v * v; }
    e = sqrtf(e / (H / 2));
    if (e > bestE) { bestE = e; bestAt = f * H; }
    if (e > past * 1.6f + 0.0008f && f * H - last > kSampleRate / 12) {
      const int at_ = f * H > H ? f * H - H / 2 : 0;
      if (n < kMax) { at[n] = at_; w[n] = e; ++n; }
      else { int q = 0; for (int i = 1; i < kMax; ++i) if (w[i] < w[q]) q = i; if (e > w[q]) { at[q] = at_; w[q] = e; } }
      last = f * H;
    }
    past += (e - past) * (e > past ? 0.5f : 0.06f);
  }
  constexpr int need = kPitchWin + 2 * kPitchMaxLag;
  if (len > need) {
    if (bestAt > len - need) bestAt = len - need;
    float clear = 0;
    const int lag = findPeriod(take + bestAt, &clear);
    if (clear > 0.75f) {
      const float midi = 69 + 12 * log2f(float(kSampleRate) / lag / 440.0f);
      tune = floorf(midi + 0.5f) - midi;
    }
  }
}
}  // namespace ws

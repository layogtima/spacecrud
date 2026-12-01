// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "util.h"
#include "config.h"
namespace ws {
struct Grains {
  struct G { bool on = false; float pos = 0, rate = 1, amp = 0; int age = 0, len = 1; };
  G g[kMaxGrains];
  float hann[257];
  float wait = 0;
  void init() { for (int i = 0; i <= 256; ++i) hann[i] = 0.5f - 0.5f * cosf(2 * kPi * i / 256.0f); }
  void reset() { for (auto& x : g) x.on = false; wait = 0; }
  // center 0..1 in the take, density grains/s, ratio playback rate
  void render(const int16_t* take, int len, Rng& r, float center, float spread, float density,
              float ratio, float* out) {
    if (len < kSampleRate / 4) return;
    wait -= float(kBlock) / kSampleRate;
    if (wait <= 0) {
      wait = (0.5f + r.uni()) / fmaxf(density, 0.2f);
      for (auto& x : g) if (!x.on) {
        static const float iv[] = {0.5f, 1.0f, 1.0f, 1.0f, 1.5f, 2.0f};
        x.rate = ratio * iv[r.range(6)] * (r.uni() < 0.2f ? -1.0f : 1.0f);
        x.len = int(kSampleRate * (0.08f + 0.35f * r.uni()));
        const float travel = fabsf(x.rate) * x.len + 4.0f;
        if (travel * 2 > len) x.len = int((len * 0.5f - 4) / fabsf(x.rate));
        const float need = fabsf(x.rate) * x.len + 2.0f;
        float p = (center + spread * r.bi()) * len;
        x.pos = x.rate > 0 ? clampf(p, 0, len - need - 2) : clampf(p, need, float(len - 2));
        x.amp = 0.35f + 0.35f * r.uni(); x.age = 0; x.on = x.len > 64;
        break;
      }
    }
    for (auto& x : g) {
      if (!x.on) continue;
      const float ws = 256.0f / x.len;
      for (int i = 0; i < kBlock; ++i) {
        if (x.age >= x.len) { x.on = false; break; }
        int k = int(x.pos); const float fr = x.pos - k;
        if (k < 0 || k >= len - 1) { x.on = false; break; }
        const float s = (take[k] + (take[k + 1] - take[k]) * fr) * (1.0f / 32768.0f);
        out[i] += s * hann[int(x.age * ws)] * x.amp;
        x.pos += x.rate; ++x.age;
      }
    }
  }
};
}  // namespace ws

// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "util.h"
#include "wavetable.h"
namespace ws {
// Two detuned wavetable oscillators -> attack/release envelope -> TPT state-variable low-pass.
struct Voice {
  struct Note { float hz = 110, vel = 0, atk = 0, rel = 0, hold = 0; };
  Note n, next;
  float p1 = 0, p2 = 0, env = 0, duck = 1, ic1 = 0, ic2 = 0;
  float lastPos = -1, c1 = -1, c2 = 0, c3 = 0;
  bool rising = false, stolen = false;
  bool active() const { return stolen || rising || n.hold > 0 || env > 0.0005f; }
  float loud() const { return active() ? env * n.vel + (rising ? 0.2f : 0.0f) : -1.0f; }
  void trigger(float f, float v, float attackS, float holdS, float releaseS) {
    Note t;
    t.hz = f; t.vel = v; t.hold = holdS;
    t.atk = 1.0f / (attackS * kSampleRate);
    t.rel = expf(-1.0f / (releaseS * 0.25f * kSampleRate));
    next = t;
    // A ringing voice dips to silence over 5 ms first, so the change of pitch and level cannot click.
    if (active() && env * n.vel > 0.002f) stolen = true; else start();
  }
  void start() { n = next; env = 0; duck = 1; rising = true; stolen = false; }
  void render(const WaveSet& w, float pos, float cutoff, float res, float* out, float bend = 1.0f) {
    if (!active()) { lastPos = -1; c1 = -1; return; }
    const float f1 = n.hz * bend * 1.0017f, f2 = n.hz * bend * 0.9983f;
    const int mip = mipFor(f1);
    float d1 = f1 / kSampleRate, d2 = f2 / kSampleRate;
    const float fc = clampf(cutoff, 40.0f, kSampleRate * 0.42f);
    const float g = tanf(kPi * fc / kSampleRate), k = 2.0f - 1.8f * res;
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    if (c1 < 0) { c1 = a1; c2 = a2; c3 = a3; }
    if (lastPos < 0) lastPos = pos;
    constexpr float inv = 1.0f / kBlock;
    const float s1 = (a1 - c1) * inv, s2 = (a2 - c2) * inv, s3 = (a3 - c3) * inv;
    const float q = pos * (kFrames - 1);
    int f = int(q); if (f > kFrames - 2) f = kFrames - 2; if (f < 0) f = 0;
    float ft = clampf(lastPos * (kFrames - 1) - f, 0, 1);
    const float sft = (clampf(q - f, 0, 1) - ft) * inv;
    lastPos = pos;
    const int16_t* A = w.d[f][mip]; const int16_t* B = w.d[f + 1][mip];
    auto osc = [&](float ph, float t) {
      const float p = ph * kTableSize; const int i = int(p); const float fr = p - i;
      const int j = i & (kTableSize - 1);
      const float a = A[j] + (A[j + 1] - A[j]) * fr, b = B[j] + (B[j + 1] - B[j]) * fr;
      return (a + (b - a) * t) * (0.5f / 32768.0f);
    };
    for (int i = 0; i < kBlock; ++i) {
      if (stolen) { duck -= 1.0f / (0.005f * kSampleRate); if (duck <= 0) { start(); d1 = n.hz * bend * 1.0017f / kSampleRate; d2 = n.hz * bend * 0.9983f / kSampleRate; } }
      else if (rising) { env += n.atk; if (env >= 1.0f) { env = 1.0f; rising = false; } }
      else if (n.hold > 0) n.hold -= 1.0f / kSampleRate;
      else env *= n.rel;
      const float s = osc(p1, ft) + osc(p2, ft);
      ft += sft;
      p1 += d1; if (p1 >= 1.0f) p1 -= 1.0f;
      p2 += d2; if (p2 >= 1.0f) p2 -= 1.0f;
      c1 += s1; c2 += s2; c3 += s3;
      const float v3 = s - ic2;
      const float v1 = c1 * ic1 + c2 * v3, v2 = ic2 + c2 * ic1 + c3 * v3;
      ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
      out[i] += v2 * env * env * n.vel * duck;   // squared: softer onsets than a straight ramp
    }
  }
};
}  // namespace ws

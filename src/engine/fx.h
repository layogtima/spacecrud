// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstring>
#include "util.h"
#include "config.h"
namespace ws {
inline float foldDrive(float x, float amt) {           // amt 0..1
  const float g = 1.0f + 14.0f * amt * amt;
  float y = x * g;
  if (amt > 0.35f) { const float t = (amt - 0.35f) / 0.65f; y = lerp(y, 1.2f * sinf(y * 1.5f), t); }
  return softClip(y) / (1.0f + 0.9f * amt);
}
struct Crush {                                          // sample-rate and bit reduction
  float hold = 0, ph = 1;
  float run(float x, float amt) {
    if (amt < 0.02f) return x;
    ph += 1.0f - 0.94f * amt;
    if (ph >= 1.0f) {
      ph -= floorf(ph);
      const float q = exp2f(11.0f - 8.0f * amt);
      hold = floorf(x * q + 0.5f) / q;
    }
    return hold;
  }
};
struct Delay {
  float* buf = nullptr; int len = 0, w = 0; float lp = 0;
  void init(float* b, int n) { buf = b; len = n; w = 0; if (b) memset(b, 0, sizeof(float) * n); }
  void run(float* io, float time, float fb, float mix) {
    if (!buf) return;
    const int d = int(clampf(time, 0.02f, 0.98f) * len);
    for (int i = 0; i < kBlock; ++i) {
      int r = w - d; if (r < 0) r += len;
      const float y = buf[r];
      lp += 0.35f * (y - lp);
      buf[w] = softClip(io[i] + lp * fb);
      if (++w == len) w = 0;
      io[i] += y * mix;
    }
  }
};
// Small 4-line feedback delay network.
struct Reverb {
  static constexpr int L[4] = {1031, 1327, 1523, 1871};
  float b0[1031] = {}, b1[1327] = {}, b2[1523] = {}, b3[1871] = {};
  int i0 = 0, i1 = 0, i2 = 0, i3 = 0; float f[4] = {};
  void run(float* io, float decay, float mix) {
    for (int n = 0; n < kBlock; ++n) {
      const float in = io[n] * 0.35f;
      float a = b0[i0], b = b1[i1], c = b2[i2], d = b3[i3];
      f[0] += 0.45f * (a - f[0]); f[1] += 0.45f * (b - f[1]);
      f[2] += 0.45f * (c - f[2]); f[3] += 0.45f * (d - f[3]);
      a = f[0]; b = f[1]; c = f[2]; d = f[3];
      b0[i0] = in + decay * 0.5f * (a + b + c + d);     // Hadamard mix
      b1[i1] = in + decay * 0.5f * (a - b + c - d);
      b2[i2] = in + decay * 0.5f * (a + b - c - d);
      b3[i3] = in + decay * 0.5f * (a - b - c + d);
      if (++i0 == L[0]) i0 = 0;
      if (++i1 == L[1]) i1 = 0;
      if (++i2 == L[2]) i2 = 0;
      if (++i3 == L[3]) i3 = 0;
      io[n] += mix * (a + b + c + d);
    }
  }
};
// Tilt filter: flat in the middle, low-pass one way, high-pass the other.
struct TiltFilter {
  float a = 0, ic1 = 0, ic2 = 0;
  void run(float* io, float t) {                        // t -1..1
    const float a0 = a; a += (t - a) * 0.15f;
    if (fabsf(a0) < 0.004f && fabsf(a) < 0.004f) { ic1 = ic2 = 0; return; }
    const float amt = fabsf(a);
    const float fc = a < 0 ? 3600.0f * exp2f(-3.9f * amt) : 130.0f * exp2f(2.5f * amt);
    const float g = tanf(kPi * fc / kSampleRate), k = 1.0f, a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
    const float m0 = fminf(fabsf(a0) / 0.15f, 1.0f), m1 = fminf(amt / 0.15f, 1.0f);   // untouched at neutral
    for (int i = 0; i < kBlock; ++i) {
      const float v3 = io[i] - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
      ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
      const float wet = a < 0 ? v2 : io[i] - k * v1 - v2;
      io[i] = lerp(io[i], wet, lerp(m0, m1, float(i) / kBlock));
    }
  }
};
// Speaker high-pass, slow leveler, one-block look-ahead limiter, then only a light soft knee.
// (An earlier rectified bass enhancer and heavy saturation measured at -12 dB distortion on chords.)
struct Master {
  static constexpr float kCeil = 0.95f, kKnee = 0.80f;
  bool bypassLevel = false, bypassKnee = false;        // bench only
  float z1 = 0, z2 = 0, ms = 0.01f, mk = 1, held[kBlock] = {}, g = 1, needHeld = 1;
  void run(float* io) {
    // Second-order Butterworth high-pass, 170 Hz at 32 kHz: the speaker cannot use what is below.
    constexpr float b0 = 0.976672f, a1 = -1.952799f, a2 = 0.953888f;
    float e = 0;
    for (int i = 0; i < kBlock; ++i) {
      const float w = io[i] - a1 * z1 - a2 * z2;
      io[i] = b0 * (w - 2 * z1 + z2);
      z2 = z1; z1 = w;
      e += io[i] * io[i];
    }
    e /= kBlock;
    ms += (e - ms) * 0.003f;                            // ~0.7 s
    const float rms = sqrtf(ms);
    const float want = rms < 0.01f ? mk : clampf(0.32f / rms, 0.7f, 3.0f);   // frozen in silence
    const float m0 = bypassLevel ? 1.0f : mk;
    mk += (want - mk) * (want < mk ? 0.01f : 0.002f);
    const float m1 = bypassLevel ? 1.0f : mk;
    float pk = 1e-6f;
    for (int i = 0; i < kBlock; ++i) {
      io[i] *= lerp(m0, m1, float(i) / kBlock);
      pk = fmaxf(pk, fabsf(io[i]));
    }
    // The block going out is already known to fit under `g`; ramp toward what it and the next need.
    const float need = fminf(1.0f, 1.0f / pk);
    const float end = fminf(fminf(needHeld, need), g + 0.004f);
    for (int i = 0; i < kBlock; ++i) {
      const float x = held[i] * lerp(g, end, float(i + 1) / kBlock), a = fabsf(x);
      const float y = a <= kKnee || bypassKnee ? x : copysignf(kKnee + (1 - kKnee) * softClip((a - kKnee) / (1 - kKnee)), x);
      held[i] = io[i];
      io[i] = kCeil * y;
    }
    g = end; needHeld = need;
  }
};
}  // namespace ws

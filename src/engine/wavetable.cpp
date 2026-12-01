// SPDX-License-Identifier: GPL-3.0-only
#include "wavetable.h"
#include "util.h"
namespace ws {
namespace {
constexpr int kHarm = kTableSize / 2;  // index 1..255 usable
float gSin[kTableSize];
bool gSinReady = false;
void initSin() {
  if (gSinReady) return;
  for (int i = 0; i < kTableSize; ++i) gSin[i] = sinf(2.0f * kPi * i / kTableSize);
  gSinReady = true;
}
int harmLimit(int mip) { const int h = kHarm >> mip; return h > kHarm - 1 ? kHarm - 1 : h; }
// Scratch lives here, not on a small task stack. Builders run on one task at a time.
float gA[kHarm], gB[kHarm], gTmp[kTableSize];

// Synthesize every mip of one frame from cosine (gA) and sine (gB) amplitudes.
void render(WaveSet& w, int frame) {
  float norm = 0.0f;
  for (int mip = 0; mip < kMips; ++mip) {
    const int lim = harmLimit(mip);
    for (int i = 0; i < kTableSize; ++i) {
      float s = 0.0f;
      int ph = 0;
      for (int h = 1; h <= lim; ++h) {
        ph = (ph + i) & (kTableSize - 1);
        s += gB[h] * gSin[ph] + gA[h] * gSin[(ph + kTableSize / 4) & (kTableSize - 1)];
      }
      gTmp[i] = s;
    }
    if (mip == 0) {  // one gain for all mips keeps loudness steady across pitch
      float pk = 1e-6f, e = 0.0f;
      for (float v : gTmp) { pk = fmaxf(pk, fabsf(v)); e += v * v; }
      const float rms = sqrtf(e / kTableSize) + 1e-6f;
      norm = fminf(0.32f / rms, 0.95f / pk);
    }
    for (int i = 0; i < kTableSize; ++i)
      w.d[frame][mip][i] = int16_t(clampf(gTmp[i] * norm, -1.0f, 1.0f) * 32767.0f);
    w.d[frame][mip][kTableSize] = w.d[frame][mip][0];
  }
}
void clearSpec() { for (int h = 0; h < kHarm; ++h) gA[h] = gB[h] = 0.0f; }
}  // namespace

void WaveSet::buildFactory() {
  initSin();
  for (int f = 0; f < kFrames; ++f) {
    clearSpec();
    for (int h = 1; h < kHarm; ++h) {
      const float n = float(h);
      switch (f) {
        case 0: gB[h] = h == 1 ? 1.0f : (h == 2 ? 0.15f : 0.0f); break;                       // near-sine
        case 1: gB[h] = (h & 1) ? ((h >> 1) & 1 ? -1.0f : 1.0f) / (n * n) : 0.0f; break;      // triangle
        case 2: gB[h] = (h & 1) ? 1.0f / n : 0.0f; break;                                     // square
        case 3: gB[h] = 1.0f / n; break;                                                      // saw
        case 4: {  // vowel-like formants
          const float a = (n - 5.0f) / 2.2f, b = (n - 14.0f) / 3.5f;
          gB[h] = (expf(-a * a) + 0.5f * expf(-b * b) + 0.4f / n) / sqrtf(n);
          break;
        }
        default: {  // glassy: sparse, phase-scattered partials
          const bool on = h == 1 || h == 3 || h == 4 || h == 9 || h == 11 || h == 17 || h == 24;
          if (on) { gB[h] = cosf(n * 1.7f) / sqrtf(n); gA[h] = sinf(n * 1.7f) / sqrtf(n); }
        }
      }
    }
    render(*this, f);
  }
}

int findPeriod(const int16_t* x, float* clarity) {
  constexpr int kMinLag = 64;                                // 80..500 Hz
  int lag = 200; float bestR = -2.0f;
  for (int l = kMinLag; l <= kPitchMaxLag; ++l) {
    float xy = 0, xx = 1e-9f, yy = 1e-9f;
    for (int i = 0; i < kPitchWin; i += 2) {
      const float a = x[i] / 32768.0f, b = x[i + l] / 32768.0f;
      xy += a * b; xx += a * a; yy += b * b;
    }
    const float r = xy / sqrtf(xx * yy);
    if (r > bestR + 0.005f) { bestR = r; lag = l; }          // prefer the shortest good lag
  }
  if (clarity) *clarity = bestR;
  return lag;
}

bool WaveSet::buildFromAudio(const int16_t* take, int len) {
  constexpr int kWin = kPitchWin;
  constexpr int kNeed = kWin + kPitchMaxLag * 2;
  if (!take || len < kNeed * 2) return false;
  initSin();
  float total = 0.0f;
  for (int i = 0; i < len; i += 97) { const float v = take[i] / 32768.0f; total += v * v; }
  if (sqrtf(total / float(len / 97 + 1)) < 0.0025f) return false;

  for (int f = 0; f < kFrames; ++f) {
    // Loudest spot in this sixth of the take.
    const int segA = int(int64_t(len - kNeed) * f / kFrames);
    const int segB = int(int64_t(len - kNeed) * (f + 1) / kFrames);
    int best = segA; float bestE = -1.0f;
    for (int c = 0; c < 24; ++c) {
      const int at = segA + int(int64_t(segB - segA) * c / 24);
      float e = 0.0f;
      for (int i = 0; i < kWin; i += 4) { const float v = take[at + i] / 32768.0f; e += v * v; }
      if (e > bestE) { bestE = e; best = at; }
    }
    const int lag = findPeriod(take + best, nullptr);
    // One period, its last quarter blended into the previous period so it loops cleanly.
    const int start = best + lag;
    for (int i = 0; i < kTableSize; ++i) {
      const float p = float(i) * lag / kTableSize;
      const int k = int(p); const float fr = p - k;
      auto at = [&](int n) { return take[n] / 32768.0f; };
      float v = lerp(at(start + k), at(start + k + 1), fr);
      const float prev = lerp(at(start - lag + k), at(start - lag + k + 1), fr);
      const float t = clampf((float(i) / kTableSize - 0.75f) * 4.0f, 0.0f, 1.0f);
      gTmp[i] = lerp(v, prev, t);
    }
    clearSpec();
    for (int h = 1; h < kHarm; ++h) {
      int ph = 0; float a = 0, b = 0;
      for (int i = 0; i < kTableSize; ++i) {
        b += gTmp[i] * gSin[ph];
        a += gTmp[i] * gSin[(ph + kTableSize / 4) & (kTableSize - 1)];
        ph = (ph + h) & (kTableSize - 1);
      }
      gA[h] = a; gB[h] = b;
    }
    render(*this, f);
  }
  return true;
}

int mipFor(float hz) {
  int m = 0;
  float limit = (kSampleRate * 0.5f) / kHarm;  // hz at which 256 harmonics reach Nyquist
  while (m < kMips - 1 && hz > limit) { limit *= 2.0f; ++m; }
  return m;
}

float readWave(const WaveSet& w, int mip, float phase, float pos) {
  const float p = phase * kTableSize;
  int i = int(p); const float fr = p - i; i &= kTableSize - 1;
  const float q = pos * (kFrames - 1);
  int f = int(q); if (f > kFrames - 2) f = kFrames - 2; if (f < 0) f = 0;
  const float ft = q - f;
  const int16_t* a = w.d[f][mip]; const int16_t* b = w.d[f + 1][mip];
  const float va = a[i] + (a[i + 1] - a[i]) * fr;
  const float vb = b[i] + (b[i + 1] - b[i]) * fr;
  return (va + (vb - va) * ft) * (1.0f / 32768.0f);
}
}  // namespace ws

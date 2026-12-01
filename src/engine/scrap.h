// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <atomic>
#include "config.h"
#include "util.h"
#include "wavetable.h"
namespace ws {
// What the Building step learns about a take. Written by the UI side while audio is muted.
struct TakeMap {
  static constexpr int kMax = 96;
  int n = 0, at[kMax] = {};
  float w[kMax] = {};          // loudness weight
  float tune = 0;              // semitones that bring the take's pitch onto the note grid (0 if unpitched)
  void build(const int16_t* take, int len);
};

// Chance looper. Every deal throws the loop away and makes another from a 2 s window of the take.
// The random state only moves forward, so nothing can be dealt twice.
struct Scrap {
  static constexpr int kSteps = 16, kStepLen = kSampleRate / 8, kWin = kSteps * kStepLen;  // 2 s
  static constexpr int kLayers = 3, kSlices = 4;   // per layer
  enum { Bed, Beat, Ghost };
  struct Hit { bool on = false, rev = false; int off = 0, steps = 1; float semi = 0, vel = 1; };
  struct Slice {
    bool on = false; float pos = 0, rate = 1, amp = 0, fade = 1, dfade = 0, ph = 0, hz = 0, wpos = 0;
    int age = 0, len = 1, atk = 1, rel = 1; bool hann = false;
  };
  Rng r; Hit pat[kLayers][kSteps]; Slice sl[kLayers][kSlices];
  float lvl[kLayers] = {1, 1, 1}, lamp[kLayers] = {};
  int start = 0, clock = 0, step = -1; uint32_t deals = 0; bool texture = false, root = true;
  float hann[257];

  void init(uint32_t seed) { r.seed(seed ^ 0xC1A55u); for (int i = 0; i <= 256; ++i) hann[i] = 0.5f - 0.5f * cosf(2 * kPi * i / 256.0f); }
  void reset() { for (auto& l : sl) for (auto& s : l) s.on = false; clock = 0; step = -1; }
  void stir(uint32_t v) { r.s ^= v * 2654435761u; if (!r.s) r.s = 1; }   // a new take joins the state

  float pitch(int layer) {
    if (!root) return layer == Bed ? 6.0f * r.bi() : 12.0f * r.bi();
    static const int8_t B[] = {0, 0, 0, -12, -5, 7}, T[] = {0, 0, 0, 0, 7, 12, -5, -12}, G[] = {12, 7, -12, 5, 3, 10, 19, -5};
    return layer == Bed ? B[r.range(6)] : layer == Beat ? T[r.range(8)] : G[r.range(8)];
  }
  void deal(const TakeMap& m, int len) {
    ++deals;
    for (auto& l : sl) for (auto& s : l) if (s.on && s.dfade == 0) s.dfade = 1.0f / (0.03f * kSampleRate);
    const int win = len < kWin ? len : kWin;
    start = 0;
    if (len > win) {
      float tot = 0; for (int i = 0; i < m.n; ++i) tot += m.w[i];
      if (m.n > 0 && tot > 0) {
        float u = r.uni() * tot; int k = 0;
        while (k < m.n - 1 && (u -= m.w[k]) > 0) ++k;
        start = m.at[k];
      } else start = r.range(len - win);
      if (start > len - win) start = len - win;
      if (start < 0) start = 0;
    }
    for (auto& l : pat) for (auto& h : l) h = Hit();
    auto put = [&](int layer, int st, int steps, float vel, float rev) {
      Hit& h = pat[layer][st & 15];
      h.on = true; h.steps = steps; h.vel = vel; h.rev = r.uni() < rev; h.semi = pitch(layer);
      // Half the time sit on the step grid, otherwise on an onset inside the window.
      h.off = r.range(kSteps) * kStepLen;
      if (layer != Bed && m.n && r.uni() < 0.6f) {
        const int o = m.at[r.range(m.n)] - start;
        if (o >= 0 && o < win) h.off = o;
      }
    };
    if (texture) {                                   // few, long, overlapping
      for (int s = 0; s < 16; s += 8) put(Bed, s, 16, 0.8f, 0.2f);
      for (int s = 2 + r.range(3); s < 16; s += 5 + r.range(4)) put(Beat, s, 6 + r.range(5), 0.6f, 0.3f);
      for (int s = r.range(6); s < 16; s += 6 + r.range(5)) put(Ghost, s, 8 + r.range(8), 0.5f, 0.5f);
    } else {
      put(Bed, 0, 8 + r.range(9), 0.7f, 0.15f);
      if (r.uni() < 0.6f) put(Bed, 8, 8, 0.6f, 0.15f);
      const int hits = 4 + r.range(6), rot = r.range(16);          // evenly spread, then nudged
      for (int i = 0; i < hits; ++i) put(Beat, rot + i * 16 / hits + (r.uni() < 0.2f), 1 + r.range(2), 0.6f + 0.4f * r.uni(), 0.1f);
      const int g = 1 + r.range(4);
      for (int i = 0; i < g; ++i) put(Ghost, r.range(16), 2 + r.range(3), 0.4f + 0.3f * r.uni(), 0.5f);
    }
    clock = 0; step = -1;
  }
  void fire(int layer, const Hit& h, const TakeMap& m, int len, bool pluck) {
    Slice* s = nullptr;
    for (auto& x : sl[layer]) if (!x.on) { s = &x; break; }
    if (!s) {                                        // all busy: hurry the oldest out, skip this hit
      Slice* o = &sl[layer][0];
      for (auto& x : sl[layer]) if (x.age > o->age) o = &x;
      if (o->dfade == 0) o->dfade = 1.0f / (0.01f * kSampleRate);
      return;
    }
    *s = Slice();
    s->amp = h.vel; s->hann = texture;
    s->len = h.steps * kStepLen;
    if (pluck) {
      s->hz = noteHz((layer == Bed ? 45.0f : layer == Beat ? 57.0f : 69.0f) + h.semi * 0.5f + (h.off / kStepLen % 5) * 2.0f);
      s->wpos = layer * 0.3f + 0.1f;
      if (!texture && s->len > kStepLen * 3) s->len = kStepLen * 3;
    } else {
      const int win = len < kWin ? len : kWin;
      s->rate = exp2f((h.semi + (root ? m.tune : 0)) / 12.0f);
      if (s->rate * s->len > win - 4) s->len = int((win - 4) / s->rate);
      if (s->len < 64) return;
      const float span = s->rate * s->len;
      float off = float(h.off % win);
      if (off + span > win - 2) off = win - 2 - span;
      if (off < 0) off = 0;
      s->pos = start + off + (h.rev ? span : 0);
      if (h.rev) s->rate = -s->rate;
    }
    s->atk = layer == Beat ? 96 : 320;               // 3 or 10 ms
    s->rel = layer == Bed ? s->len / 4 : s->len * 2 / 3;
    s->on = true; lamp[layer] = h.vel;
  }
  // levels: 3 targets 0..1. bend: playback ratio from tilt.
  void render(const int16_t* take, int len, float tgain, const TakeMap& m, const WaveSet& fac,
              const float* levels, float bend, float* out) {
    const bool pluck = len < kSampleRate / 4;
    const int st = clock / kStepLen;
    if (st != step) {
      step = st;
      for (int l = 0; l < kLayers; ++l) if (pat[l][st & 15].on) fire(l, pat[l][st & 15], m, len, pluck);
    }
    clock += kBlock; if (clock >= kWin) clock -= kWin;
    float mix[kBlock] = {};
    for (int l = 0; l < kLayers; ++l) {
      lamp[l] *= 0.985f;
      const float l0 = lvl[l], l1 = l0 + (levels[l] - l0) * 0.1f;
      lvl[l] = l1 < 0.0005f ? 0 : l1;
      for (auto& s : sl[l]) {
        if (!s.on) continue;
        const int mip = pluck && s.hz > 0 ? mipFor(s.hz * bend) : 0;
        for (int i = 0; i < kBlock; ++i) {
          if (s.age >= s.len || s.fade <= 0) { s.on = false; break; }
          float e;
          if (s.hann) e = hann[int(int64_t(s.age) * 256 / s.len)];
          else {
            e = s.age < s.atk ? float(s.age) / s.atk : 1.0f;
            const int left = s.len - s.age;
            if (left < s.rel) { const float t = float(left) / s.rel; e *= t * t; }
          }
          float v;
          if (s.hz > 0) {
            v = 0.7f * readWave(fac, mip, s.ph, s.wpos);
            s.ph += s.hz * bend / kSampleRate; if (s.ph >= 1) s.ph -= 1;
          } else {
            const int k = int(s.pos);
            if (s.pos < 0 || k >= len - 1) { s.on = false; break; }
            if (s.dfade == 0 && ((s.rate > 0 && k > len - 400) || (s.rate < 0 && k < 400))) s.dfade = 1.0f / 160;   // ran out of take
            v = (take[k] + (take[k + 1] - take[k]) * (s.pos - k)) * (tgain / 32768.0f);
            s.pos += s.rate * bend;
          }
          mix[i] += v * e * s.amp * s.fade * lerp(l0, l1, float(i) / kBlock);
          s.fade -= s.dfade; ++s.age;
        }
      }
    }
    for (int i = 0; i < kBlock; ++i) out[i] += 0.75f * mix[i];
  }
};
}  // namespace ws

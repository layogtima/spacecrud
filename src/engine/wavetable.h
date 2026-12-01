// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
#include "config.h"
namespace ws {
struct WaveSet {
  int16_t d[kFrames][kMips][kTableSize + 1];  // +1 guard for interpolation
  void buildFactory();
  // Derive a set from recorded audio: one pitch-aligned cycle per frame.
  // Returns false (set untouched) when the take is too short or silent.
  bool buildFromAudio(const int16_t* take, int len);
};
// Period in samples of a window of kPitchWin + 2*kPitchMaxLag samples; `clarity` is 0..1.
constexpr int kPitchWin = 1024, kPitchMaxLag = 400;
int findPeriod(const int16_t* x, float* clarity);
// Mip whose highest harmonic stays at or below Nyquist for this frequency.
int mipFor(float hz);
float readWave(const WaveSet& w, int mip, float phase /*0..1*/, float pos /*0..1*/);
}  // namespace ws

// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Portable engine settings. No Arduino includes anywhere in src/engine.
namespace ws {
constexpr int kSampleRate = 32000;
constexpr int kBlock = 64;
constexpr int kVoices = 6;
constexpr int kMaxGrains = 16;
constexpr int kTableSize = 512;   // samples per cycle
constexpr int kFrames = 6;        // morph positions
constexpr int kMips = 7;          // 255, 128, 64, 32, 16, 8, 4 harmonics
constexpr int kTakeSeconds = 60;
constexpr int kTakeSamples = kSampleRate * kTakeSeconds;
constexpr int kDelaySamples = kSampleRate;  // 1 s
}  // namespace ws

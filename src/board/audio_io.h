// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <atomic>
#include <cstdint>
struct AudioStats {
  std::atomic<uint32_t> blocks{0}, txUnder{0}, rxOver{0}, realigns{0}, worstUs{0}, sumUs{0}, n{0};
  std::atomic<float> micL{0}, micR{0};
};
extern AudioStats audioStats;
extern std::atomic<bool> audioRamp;   // bench: mic replaced by a sample counter
extern std::atomic<int> audioStallMs; // bench: make the audio task late once
extern std::atomic<float> audioToneHz, audioToneAmp;
void audioLoopBegin();                // bench: 0.5 s mic buffer recorded while the amp is on
const int16_t* audioLoopData(int* n);
void audioLoopback();                 // plays the tone, records it, prints harmonic distortion
extern std::atomic<bool> audioGate;   // bench: quiet sine out instead of the engine
bool audioClocksBegin();              // I2S up, MCLK running, silence out
using AudioFn = void (*)(const int16_t* mic, float* out);
void audioStart(AudioFn fn);          // spawns the core 1 task

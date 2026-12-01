// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
// ES8311 DAC + ES7210 ADC, both I2S slaves at 32 kHz / 16 bit, MCLK = 512 fs.
// (The ES7210 has no 32 kHz entry at 256 fs.) Start MCLK before calling this.
bool codecBegin();
bool codecVolume(int percent);
bool codecMicGain(int step);   // 3 dB steps, 0..10 (normal)

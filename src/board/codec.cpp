// Register sequences adapted from Espressif esp-bsp components es8311 and es7210
// (SPDX-FileCopyrightText: 2015-2026 Espressif Systems (Shanghai) CO LTD,
//  SPDX-License-Identifier: Apache-2.0), reduced to this board's one configuration.
#include "codec.h"
#include "i2c.h"
namespace {
constexpr uint8_t DAC = 0x18, ADC_ = 0x40;
bool dw(uint8_t r, uint8_t v) { return i2cWrite(DAC, r, v); }
bool aw(uint8_t r, uint8_t v) { return i2cWrite(ADC_, r, v); }
bool dm(uint8_t r, uint8_t keep, uint8_t set) {
  uint8_t v; return i2cRead(DAC, r, &v, 1) && dw(r, (v & keep) | set);
}
bool es8311() {
  bool ok = dw(0x00, 0x1F); delay(20);
  ok &= dw(0x00, 0x00) && dw(0x00, 0x80);
  ok &= dw(0x01, 0x3F);                       // all clocks on, MCLK from pin
  ok &= dm(0x06, 0xDF, 0);                    // SCLK not inverted
  // {16384000, 32000}: pre_div 2, mult 0, adc/dac div 1, lrck 0x00ff, bclk div 4, osr 0x10
  ok &= dm(0x02, 0x07, (2 - 1) << 5);
  ok &= dw(0x03, 0x10) && dw(0x04, 0x10) && dw(0x05, 0x00);
  ok &= dm(0x06, 0xE0, 4 - 1);
  ok &= dm(0x07, 0xC0, 0x00) && dw(0x08, 0xFF);
  ok &= dm(0x00, 0xBF, 0);                    // slave
  ok &= dw(0x09, 3 << 2) && dw(0x0A, 3 << 2); // I2S, 16 bit
  ok &= dw(0x0D, 0x01) && dw(0x0E, 0x02) && dw(0x12, 0x00) && dw(0x13, 0x10);
  ok &= dw(0x1C, 0x6A) && dw(0x37, 0x08);
  return ok;
}
bool es7210() {
  bool ok = aw(0x00, 0xFF) && aw(0x00, 0x32);
  ok &= aw(0x09, 0x30) && aw(0x0A, 0x30);
  ok &= aw(0x23, 0x2A) && aw(0x22, 0x0A) && aw(0x21, 0x2A) && aw(0x20, 0x0A);
  ok &= aw(0x11, 0x60) && aw(0x12, 0x00);     // I2S, 16 bit, no TDM: mics 1+2 on the bus
  ok &= aw(0x40, 0xC3);
  ok &= aw(0x41, 0x70) && aw(0x42, 0x70);     // mic bias 2.87 V
  for (uint8_t r = 0x43; r <= 0x46; ++r) ok &= aw(r, 10 | 0x10);   // +30 dB
  for (uint8_t r = 0x47; r <= 0x4A; ++r) ok &= aw(r, 0x08);
  // {16384000, 32000}: adc_div 1, dll 1, doubler 0, osr 0x20, lrck 0x0200
  ok &= aw(0x07, 0x20) && aw(0x02, 0x01 | (1 << 7)) && aw(0x04, 0x02) && aw(0x05, 0x00);
  ok &= aw(0x06, 0x04) && aw(0x4B, 0x0F) && aw(0x4C, 0x0F);
  ok &= aw(0x00, 0x71) && aw(0x00, 0x41);
  return ok;
}
}  // namespace
bool codecVolume(int p) {
  if (p < 0) p = 0;
  if (p > 100) p = 100;
  return dw(0x32, p ? p * 256 / 100 - 1 : 0);
}
bool codecMicGain(int s) {
  bool ok = true;
  for (uint8_t r = 0x43; r <= 0x46; ++r) ok &= aw(r, uint8_t(s & 15) | 0x10);
  return ok;
}
bool codecBegin() {
  const bool d = es8311(), a = es7210();
  const bool v = codecVolume(75)   /* register 0xBF: 0 dB */;
  Serial.printf("[codec] es8311=%s es7210=%s\n", d && v ? "ok" : "FAIL", a ? "ok" : "FAIL");
  return d && a && v;
}

// SPDX-License-Identifier: GPL-3.0-only
#include "sensors.h"
#include "i2c.h"
#include "pins.h"
namespace {
uint8_t tp = 0, imu = 0; bool pmu = false;
}
void sensorsBegin() {
  pinMode(pin::TP_RST, OUTPUT);
  digitalWrite(pin::TP_RST, LOW); delay(20); digitalWrite(pin::TP_RST, HIGH); delay(120);
  pinMode(pin::TP_INT, INPUT_PULLUP);
  Serial.print("[i2c]");
  for (uint8_t a = 8; a < 0x78; ++a) if (i2cPing(a)) Serial.printf(" 0x%02x", a);
  Serial.println();
  // Both controllers share the count/coordinate layout at registers 0x02-0x06.
  if (i2cPing(0x38)) tp = 0x38; else if (i2cPing(0x15)) tp = 0x15;
  for (uint8_t a : {0x6B, 0x6A}) {
    uint8_t id = 0;
    if (i2cRead(a, 0x00, &id, 1) && id == 0x05) { imu = a; break; }
  }
  if (imu) {                  // QMI8658: auto-increment, accel +-4 g at 125 Hz, accel only
    i2cWrite(imu, 0x02, 0x40); i2cWrite(imu, 0x03, 0x16); i2cWrite(imu, 0x08, 0x01);
  }
  uint8_t id = 0;
  pmu = i2cRead(0x34, 0x03, &id, 1);
  Serial.printf("[sensors] touch=0x%02x imu=0x%02x pmu=%s(id 0x%02x)\n", tp, imu, pmu ? "ok" : "none", id);
}
uint32_t touchErrors = 0, touchResets = 0;
static void touchActive() {                // FT-series: active mode, no automatic monitor mode
  if (tp == 0x38) { i2cWrite(tp, 0xA5, 0x00); i2cWrite(tp, 0x86, 0x00); }
}
Touch touchRead() {
  static Touch last = {false, 0, 0};
  static uint32_t okAt = 0;
  static bool pending = true;              // (re)apply settings on the first good read
  uint8_t d[5];
  if (!tp) return {false, 0, 0};
  if (!i2cRead(tp, 0x02, d, 5)) {          // an odd failed read is not a finger lifting
    ++touchErrors;
    if (millis() - okAt > 80) last.down = false;
    static uint32_t resetAt = 0;           // silent for half a second: pulse reset, without blocking long
    static bool inReset = false;
    if (inReset && millis() - resetAt > 10) { digitalWrite(pin::TP_RST, HIGH); inReset = false; pending = true; }
    else if (!inReset && millis() - okAt > 500 && millis() - resetAt > 1000) {
      digitalWrite(pin::TP_RST, LOW); inReset = true; resetAt = millis(); ++touchResets;
    }
    return last;
  }
  okAt = millis();
  if (pending) { pending = false; touchActive(); }
  const int n = d[0] & 0x0F;
  if (n < 1 || n > 2) { last.down = false; return last; }
  last = {true, ((d[1] & 0x0F) << 8) | d[2], ((d[3] & 0x0F) << 8) | d[4]};
  return last;
}
bool imuRead(float g[3]) {
  uint8_t d[6];
  if (!imu || !i2cRead(imu, 0x35, d, 6)) return false;
  for (int i = 0; i < 3; ++i) g[i] = int16_t(d[2 * i] | (d[2 * i + 1] << 8)) / 8192.0f;
  return true;
}
int batteryPercent() {
  uint8_t v;
  return pmu && i2cRead(0x34, 0xA4, &v, 1) && v <= 100 ? v : -1;
}
bool onUsbPower() {
  uint8_t v;
  return pmu && i2cRead(0x34, 0x00, &v, 1) && (v & 0x20);
}

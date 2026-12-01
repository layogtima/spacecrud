// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <cstdint>
struct Touch { bool down; int x, y; };
void sensorsBegin();          // scan bus, find touch/IMU/PMU, print what answered
Touch touchRead();
bool imuRead(float g[3]);     // in g
int batteryPercent();         // -1 when unknown
bool onUsbPower();
extern uint32_t touchErrors, touchResets;

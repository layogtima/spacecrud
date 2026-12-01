// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "control.h"
namespace ui {
bool begin();
void frame(ws::Engine& e, const Info& i);   // draw and push one frame
void brightness(uint8_t v);
extern uint32_t lastDrawUs, lastPushUs;
}  // namespace ui

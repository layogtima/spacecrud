// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Engine state to picture: fills scenes::View. Portable.
#include "control.h"
#include "scenes.h"
namespace ui {
void fillView(scenes::View& v, const ws::Controls& c, const ws::Status& st, const Info& in);
void takePeaks(const int16_t* take, int len, float gain, uint8_t* peaks);   // scenes::kPeaks values
}  // namespace ui

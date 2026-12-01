// SPDX-License-Identifier: GPL-3.0-only
#include "view.h"
namespace ui {
void fillView(scenes::View& v, const ws::Controls& c, const ws::Status& st, const Info& in) {
  v.scene = c.scene.load(); v.cap = st.cap.load(); v.raw = c.raw.load();
  v.hasTake = st.takeLen.load() >= ws::kSampleRate / 4;
  v.touched = in.touched; v.tx = in.tx; v.ty = in.ty; v.usb = in.usb; v.battery = in.battery; v.volume = in.volume;
  v.x = st.pos.load(); v.y = st.posY.load(); v.tilt = c.tiltX.load(); v.tiltY = c.tiltY.load();
  v.level = st.level.load(); v.mic = st.mic.load(); v.play = st.play.load();
  v.recSec = st.recLen.load() / float(ws::kSampleRate);
  v.texture = c.texture.load(); v.root = c.root.load(); v.step = st.step.load(); v.deals = st.deals.load();
  v.lvl[0] = c.lvl0.load(); v.lvl[1] = c.lvl1.load(); v.lvl[2] = c.lvl2.load();
  v.lamp[0] = st.lamp0.load(); v.lamp[1] = st.lamp1.load(); v.lamp[2] = st.lamp2.load();
  v.dial = in.dial; v.hint = in.hint; v.splash = in.splash; v.bootHeld = in.bootHeld;
  v.rate = 0.5f + 0.5f * ws::clampf(c.tiltX.load() + c.rate.load(), -1, 1);
}
void takePeaks(const int16_t* take, int len, float gain, uint8_t* peaks) {
  for (int c = 0; c < scenes::kPeaks; ++c) {
    int pk = 0;
    const int a = int(int64_t(len) * c / scenes::kPeaks), b = int(int64_t(len) * (c + 1) / scenes::kPeaks);
    const int step = (b - a) / 200 + 1;
    for (int i = a; i < b; i += step) { const int s = abs(int(take[i])); if (s > pk) pk = s; }
    peaks[c] = uint8_t(fminf(255.0f, pk * gain * (255.0f / 32768.0f)));
  }
}
}  // namespace ui

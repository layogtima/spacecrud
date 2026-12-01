// SPDX-License-Identifier: GPL-3.0-only
#include "control.h"
#include <cmath>
#include "scenes.h"
namespace ui {
void Control::toggleCapture() {
  if (cap() == ws::Cap::Idle) c_.capStart.fetch_add(1); else c_.capStop.fetch_add(1);
}
void Control::nextScene() {
  if (cap() == ws::Cap::Idle) c_.scene.store((c_.scene.load() + 1) % uint8_t(ws::Scene::Count));
}

// Mangle and Scrap: a touch belongs to whatever it landed on until it lifts.
void Control::console(const Input& t, bool scrap) {
  using namespace scenes;
  std::atomic<float>* lv[3] = {&c_.lvl0, &c_.lvl1, &c_.lvl2};
  if (!t.down) {
    if (grab_ == Plate && t.now - grabAt_ < 600) {       // tap a plate to switch what it says
      auto& f = !scrap ? c_.raw : which_ ? c_.root : c_.texture;
      f.store(!f.load());
    }
    grab_ = None; c_.touched.store(false); info.touched = false;
    return;
  }
  const float x = t.x * 0.5f, y = t.y * 0.5f, dx = x - kDialX, dy = y - kDialY;
  const float a = atan2f(dx, -dy) / (2 * ws::kPi);       // turns, clockwise from the top
  if (grab_ == None) {
    grabAt_ = t.now;
    if (y < kPlateBottom) { grab_ = Plate; which_ = x > 102; }
    else if (y >= kMeterTop) { grab_ = y < 210 ? Meter : Dead; which_ = x < 72 ? 0 : x < 133 ? 1 : 2; }
    else if (scrap) { grab_ = Dial; lastA_ = a; acc_ = 0; }
    else grab_ = Scope;
    // Crush, drive and rate do nothing to the raw tape, so reaching for them leaves it.
    if (!scrap && (grab_ == Scope || grab_ == Meter)) c_.raw.store(false);
  }
  if (grab_ == Meter) {
    const float v = ws::clampf((x - kMeterX[which_] - 4) / float(kMeterW - 8), 0, 1);
    if (scrap) lv[which_]->store(v);
    else if (which_ == 2) c_.rate.store(fabsf(v - 0.5f) < 0.06f ? 0 : v * 2 - 1);   // easy to find the middle
    else {
      c_.x.store(which_ == 0 ? v : st_.pos.load()); c_.y.store(which_ == 1 ? v : st_.posY.load());
      c_.touched.store(true);
    }
  } else if (grab_ == Scope) {
    c_.x.store(ws::clampf((x - kScopeX - 8) / (kScopeW - 16), 0, 1));
    c_.y.store(1 - ws::clampf((y - kScopeY - 8) / (kScopeH - 16), 0, 1));
    c_.touched.store(true);
    info.tx = t.x; info.ty = t.y; info.touched = true;
  } else if (grab_ == Dial && dx * dx + dy * dy > 100) {
    float d = a - lastA_; if (d > 0.5f) d -= 1; if (d < -0.5f) d += 1;
    lastA_ = a; acc_ += d; info.dial += d; info.dial -= floorf(info.dial);
    if (fabsf(acc_) >= 1 / 24.0f) { c_.dial.fetch_add(1); acc_ -= acc_ > 0 ? 1 / 24.0f : -1 / 24.0f; }
  }
}

// Small wobbles do nothing; about 35 degrees is full effect.
static float tiltCurve(float g) {
  const float m = fabsf(g);
  return m < 0.07f ? 0 : copysignf(ws::clampf((m - 0.07f) / 0.5f, 0, 1), g);
}
void Control::motion(const Input& in) {
  const float* a = in.a;
  if (zn_ < 40) { zx_ += a[0] / 40; zy_ += a[1] / 40; ++zn_; }   // start from the pose at power-on...
  else {
    zx_ += (a[0] - zx_) * 0.002f; zy_ += (a[1] - zy_) * 0.002f;  // ...and settle to however it is held, over ~10 s
    c_.tiltX.store(tiltCurve(a[0] - zx_)); c_.tiltY.store(tiltCurve(a[1] - zy_));
  }
  const float m = sqrtf(a[0] * a[0] + a[1] * a[1] + a[2] * a[2]);
  if (in.now - joltAt_ > 600) jolts_ = 0;
  if (fabsf(m - 1) > 0.9f) { ++jolts_; joltAt_ = in.now; }
  if (jolts_ >= 4 && in.now - lastShake_ > 1500) {
    lastShake_ = in.now; jolts_ = 0;
    if (c_.scene.load() != uint8_t(ws::Scene::Scrap)) c_.seed.store(in.rnd);
  }
}

void Control::step(const Input& in) {
  const uint32_t now = in.now;
  if (in.down) benchTouch = false;         // a real finger always wins over the bench command
  if (in.down || in.boot || in.pwr) lastInput.store(now);
  const auto sc = ws::Scene(c_.scene.load());
  info.volume = -1;
  if (in.boot && in.down) {                // hold BOOT and slide: volume
    bootSlide_ = true; slid_ = true;
    setVolume(ws::clampf(1.04f - in.y / 463.0f, 0, 1));   // a little margin at both ends
    info.volume = int(volPos * 100 + 0.5f);
    c_.touched.store(false); info.touched = false;
  } else if ((sc == ws::Scene::Scrap || sc == ws::Scene::Mangle) && !benchTouch) {
    console(in, sc == ws::Scene::Scrap);
  } else if (!benchTouch) {
    if (in.down) {
      c_.x.store(ws::clampf(in.x / 409.0f, 0, 1)); c_.y.store(1 - ws::clampf(in.y / 501.0f, 0, 1));
      info.tx = in.x; info.ty = in.y;
    }
    c_.touched.store(in.down); info.touched = in.down;
  }
  info.bootHeld = in.boot && bootAt_ && now - bootAt_ > 350 && cap() == ws::Cap::Idle;
  if (info.bootHeld && info.volume < 0) info.volume = int(volPos * 100 + 0.5f);
  info.splash = now < 3200; info.hint = !info.splash && now < 8200;
  if (!in.boot && slid_) { slid_ = false; saveVolume = true; }
  if (in.imu) motion(in);
  // BOOT: short press = capture. A longer hold is only ever the volume panel.
  if (in.boot) {
    if (!bootAt_) { bootAt_ = now; bootSlide_ = in.down; }
  } else if (bootAt_) {
    const uint32_t held = now - bootAt_;
    if (!bootSlide_ && held > 25 && held < 500) toggleCapture();
    bootAt_ = 0;
  }
  // PWR: short = next scene (on the watch the hardware owns the long press)
  if (in.pwr) { if (!pwrAt_) pwrAt_ = now; }
  else if (pwrAt_) { if (now - pwrAt_ > 25 && now - pwrAt_ < 1500) nextScene(); pwrAt_ = 0; }
}
}  // namespace ui

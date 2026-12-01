// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Hands to sound: touch, buttons and tilt in, engine controls out. Portable (no Arduino code), so the
// watch, the browser simulator, the GIF maker and the host checks all run exactly the same gestures.
#include <atomic>
#include "../engine/engine.h"
namespace ui {
struct Info {                              // what the screen needs beyond the engine's own state
  int battery = -1; bool usb = false, touched = false; int tx = 0, ty = 0;
  int volume = -1;                         // -1: panel hidden
  bool bootHeld = false, hint = false, splash = false; float dial = 0;
};
struct Input {
  uint32_t now = 0;                        // ms
  bool down = false; int x = 0, y = 0;     // touch, in 410x502 panel pixels
  bool boot = false, pwr = false;
  bool imu = false; float a[3] = {0, 0, 1};  // a fresh accelerometer reading, in g (about every 20 ms)
  uint32_t rnd = 1;                        // a fresh random number, for shake
};
class Control {
 public:
  Info info;
  float volPos = 0;                        // slider position 0..1; volume is its square
  bool saveVolume = false;                 // set when a volume slide ends; the caller clears it
  bool benchTouch = false;                 // a fake touch is held over serial
  std::atomic<uint32_t> lastInput{0};      // for dimming
  Control(ws::Controls& c, ws::Status& st) : c_(c), st_(st) {}
  void setVolume(float pos) { volPos = pos; c_.volume.store(pos * pos); }
  void step(const Input& in);              // call every few ms
  void toggleCapture();
  void nextScene();
  ws::Cap cap() const { return ws::Cap(st_.cap.load()); }
 private:
  void console(const Input& in, bool scrap);
  void motion(const Input& in);
  ws::Controls& c_; ws::Status& st_;
  enum Grab { None, Plate, Dial, Meter, Scope, Dead };
  Grab grab_ = None; int which_ = 0; float lastA_ = 0, acc_ = 0; uint32_t grabAt_ = 0;
  uint32_t bootAt_ = 0, pwrAt_ = 0, joltAt_ = 0, lastShake_ = 0;
  bool bootSlide_ = false, slid_ = false; float zx_ = 0, zy_ = 0; int zn_ = 0, jolts_ = 0;
};
}  // namespace ui

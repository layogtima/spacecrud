// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <atomic>
#include "config.h"
#include "fx.h"
#include "generator.h"
#include "grains.h"
#include "scrap.h"
#include "voice.h"
#include "wavetable.h"
namespace ws {
enum class Scene : uint8_t { Drift, Grain, Mangle, Scrap, Count };
// Idle -> Arming (fade out) -> Recording -> Building (UI task derives a wavetable) -> Idle
enum class Cap : uint8_t { Idle, Arming, Recording, Building };

// Written by the UI task, read by audio. Every field is independently atomic.
struct Controls {
  std::atomic<float> x{0.5f}, y{0.5f}, tiltX{0}, tiltY{0}, volume{0.8f};
  std::atomic<bool> touched{false}, raw{false};
  std::atomic<uint8_t> scene{0};
  std::atomic<uint32_t> seed{1};      // change to reseed
  std::atomic<uint32_t> capStart{0}, capStop{0};
  std::atomic<bool> mute{false};      // fade out fast, e.g. around a flash write
  std::atomic<float> rate{0};         // Mangle speed, -1..1 octave, on top of tilt
  // Scrap
  std::atomic<uint32_t> dial{0};      // clicks so far, either direction: each one deals
  std::atomic<bool> texture{false}, root{true};
  std::atomic<float> lvl0{0.8f}, lvl1{0.8f}, lvl2{0.8f};
};
// Written by audio, read by UI.
struct Status {
  std::atomic<uint8_t> cap{0};
  std::atomic<int> takeLen{0};
  std::atomic<float> level{0}, mic{0}, pos{0.5f}, posY{0.5f}, play{0};
  std::atomic<int> recLen{0}, step{0};
  std::atomic<float> lamp0{0}, lamp1{0}, lamp2{0}, gain{0};
  std::atomic<uint32_t> deals{0};
  std::atomic<uint32_t> notes{0};
};

class Engine {
 public:
  Controls c; Status st;
  void init(int16_t* take, int takeCap, float* delay, int delayLen);
  void process(const int16_t* mic, float* out);  // kBlock samples each
  // UI task: call when st.cap == Building. Audio is silent and ignores the tables meanwhile.
  bool finishTake();
  Master& master() { return ms_; }   // bench switches
  float takeGain() const { return tgain_; }
  const ws::Scrap& scrapState() const { return sc_; }   // host tests
  const int16_t* take() const { return take_; }
 private:
  void drift(float* o); void grain(float* o); void mangle(float* o); void scrap(float* o);
  int16_t* take_ = nullptr; int cap_ = 0, rec_ = 0;
  WaveSet factory_, user_; bool userOk_ = false;
  Voice v_[kVoices]; Grains gr_; ws::Scrap sc_; TakeMap map_; uint32_t seenDial_ = 0; Generator gen_; Rng gr2_; Crush cr_; Delay dl_; TiltFilter tf_; Reverb rv_; Master ms_;
  float x_ = 0.5f, y_ = 0.5f, tx_ = 0, ty_ = 0, lfo_ = 0, gain_ = 0, mpos_ = 0, rawMix_ = 0;
  float tgain_ = 1;   // playback gain for the take; written only while Building
  uint32_t seed_ = 0, seenStart_ = 0, seenStop_ = 0; uint8_t scene_ = 0; float xfade_ = 1;
};
}  // namespace ws

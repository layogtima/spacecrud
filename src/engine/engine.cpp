// SPDX-License-Identifier: GPL-3.0-only
#include "engine.h"
#include <cstring>
namespace ws {
void Engine::init(int16_t* take, int takeCap, float* delay, int delayLen) {
  take_ = take; cap_ = takeCap;
  factory_.buildFactory();
  gr_.init(); dl_.init(delay, delayLen);
  seed_ = c.seed.load(); gen_.seed(seed_); gr2_.seed(seed_ ^ 0x9e3779b9u);
  sc_.init(seed_); sc_.deal(map_, 0);
}

bool Engine::finishTake() {
  if (Cap(st.cap.load(std::memory_order_acquire)) != Cap::Building) return false;
  const int len = st.takeLen.load();
  // Loudness: lift quiet takes by up to 24 dB, ignoring the odd click by using block peaks.
  int hist[256] = {};
  int blocks = 0;
  for (int i = 0; i + kBlock <= len; i += kBlock, ++blocks) {
    int pk = 0;
    for (int j = 0; j < kBlock; j += 2) { const int v = take_[i + j]; pk = v > pk ? v : (-v > pk ? -v : pk); }
    ++hist[pk > 32767 ? 255 : pk >> 7];
  }
  int seen = 0, b = 255;
  for (; b > 0 && seen + hist[b] <= blocks / 100; --b) seen += hist[b];
  tgain_ = clampf(0.7f * 256.0f / float(b + 1), 1.0f, 16.0f);
  // A silent or tiny take leaves no wavetable behind: Drift returns to the factory set.
  userOk_ = user_.buildFromAudio(take_, len);
  map_.build(take_, len);
  sc_.reset(); sc_.stir(uint32_t(len) + uint32_t(uint16_t(len ? take_[len / 2] : 0)) * 65537u);
  sc_.deal(map_, len);                                   // audio never touches sc_ while Building
  st.cap.store(uint8_t(Cap::Idle), std::memory_order_release);
  return true;
}

void Engine::drift(float* o) {
  const auto n = gen_.tick(y_ * 0.8f);
  if (n.on) {
    int q = 0;                                           // take the quietest voice
    for (int i = 1; i < kVoices; ++i) if (v_[i].loud() < v_[q].loud()) q = i;
    v_[q].trigger(noteHz(n.midi), n.vel * 1.0f, 0.6f + 1.2f * (1 - y_), 0.6f, 5.0f);
    st.notes.fetch_add(1, std::memory_order_relaxed);
  }
  const float cut = 220.0f * exp2f(y_ * 3.6f);
  const float bend = exp2f(tx_ * 5.0f / 12.0f);           // tilt: up to a fourth either way
  // Audio owns userOk_ only while Idle/Arming; finishTake writes it only while Building.
  const WaveSet& w = userOk_ ? user_ : factory_;
  for (int i = 0; i < kVoices; ++i) {
    const float wob = 0.12f * sinf(lfo_ * (1.0f + 0.31f * i) + i);
    v_[i].render(w, clampf(x_ + wob, 0, 1), cut, 0.4f, o, bend);
  }
}

void Engine::grain(float* o) {
  const int len = st.takeLen.load();
  if (len < kSampleRate / 4) { drift(o); return; }      // nothing captured yet
  gr_.render(take_, len, gr2_, x_, 0.05f, 4.0f + 36.0f * y_ * y_, exp2f(tx_), o);
  for (int i = 0; i < kBlock; ++i) o[i] *= 0.9f * tgain_;
}

void Engine::mangle(float* o) {
  const int len = st.takeLen.load();
  if (len < kSampleRate / 4) { drift(o); return; }
  const float target = c.raw.load() ? 1.0f : 0.0f;
  const float rate = lerp(exp2f(clampf(tx_ + c.rate.load(), -1.5f, 1.5f)), 1.0f, rawMix_);
  const int fade = 512;
  for (int i = 0; i < kBlock; ++i) {
    rawMix_ += (target - rawMix_) * 0.002f;
    int k = int(mpos_); if (k >= len - 1) { mpos_ = 0; k = 0; }
    const float fr = mpos_ - k;
    float s = (take_[k] + (take_[k + 1] - take_[k]) * fr) * (1.0f / 32768.0f) * tgain_;
    // Fade the loop ends so the seam does not click.
    if (k < fade) s *= float(k) / fade;
    if (len - k < fade) s *= float(len - k) / fade;
    mpos_ += rate;
    const float wet = foldDrive(cr_.run(s * 1.5f, x_), y_);
    o[i] += lerp(wet, s, rawMix_);
  }
  st.play.store(mpos_ / len, std::memory_order_relaxed);
}

void Engine::scrap(float* o) {
  sc_.texture = c.texture.load(); sc_.root = c.root.load();
  const uint32_t d = c.dial.load();
  if (d != seenDial_) {
    const uint32_t n = d - seenDial_;
    for (uint32_t i = 0; i < n && i < 4; ++i) sc_.deal(map_, st.takeLen.load());
    seenDial_ = d;
  }
  const float lv[3] = {c.lvl0.load(), c.lvl1.load(), c.lvl2.load()};
  sc_.render(take_, st.takeLen.load(), tgain_, map_, factory_, lv, exp2f(tx_ * 7.0f / 12.0f), o);
  st.step.store(sc_.step & 15, std::memory_order_relaxed); st.deals.store(sc_.deals, std::memory_order_relaxed);
  st.lamp0.store(sc_.lamp[0]); st.lamp1.store(sc_.lamp[1]); st.lamp2.store(sc_.lamp[2]);
}

void Engine::process(const int16_t* mic, float* out) {
  memset(out, 0, sizeof(float) * kBlock);
  float mp = 0;
  for (int i = 0; i < kBlock; ++i) mp = fmaxf(mp, fabsf(mic[i] / 32768.0f));
  st.mic.store(fmaxf(mp, st.mic.load() * 0.9f), std::memory_order_relaxed);

  Cap cap = Cap(st.cap.load(std::memory_order_acquire));
  const uint32_t a = c.capStart.load(), z = c.capStop.load();
  if (a != seenStart_) { seenStart_ = a; if (cap == Cap::Idle && take_) cap = Cap::Arming; }
  bool stop = false;
  if (z != seenStop_) { seenStop_ = z; stop = true; }

  if (cap == Cap::Arming) {
    if (stop) cap = Cap::Idle;
    else if (gain_ < 0.001f) {
      rec_ = 0; st.takeLen.store(0); gr_.reset(); mpos_ = 0; gain_ = 0;
      cap = Cap::Recording;
    }
  } else if (cap == Cap::Recording) {
    const int n = cap_ - rec_ < kBlock ? cap_ - rec_ : kBlock;
    memcpy(take_ + rec_, mic, n * sizeof(int16_t)); rec_ += n; st.recLen.store(rec_, std::memory_order_relaxed);
    if (stop || rec_ >= cap_) { st.takeLen.store(rec_); cap = Cap::Building; }
  }
  if (Cap(st.cap.load()) != cap) st.cap.store(uint8_t(cap), std::memory_order_release);
  if (cap == Cap::Recording || cap == Cap::Building) { st.level.store(0); return; }

  const uint32_t sd = c.seed.load();
  if (sd != seed_) { seed_ = sd; gen_.seed(sd); gr2_.seed(sd ^ 0x9e3779b9u); }

  // Hands off: slow drift. Hands on: follow the finger.
  lfo_ += 2 * kPi * 0.03f * kBlock / kSampleRate;
  if (lfo_ > 200 * kPi) lfo_ -= 200 * kPi;               // every use is a multiple of 0.01, so this is seamless
  const bool t = c.touched.load();
  const bool hold = !t && Scene(scene_) == Scene::Mangle;  // Mangle keeps what you set
  const float gx = hold ? x_ : t ? c.x.load() : 0.5f + 0.38f * sinf(lfo_);
  const float gy = hold ? y_ : t ? c.y.load() : 0.45f + 0.25f * sinf(lfo_ * 0.73f + 1.0f);
  const float k = t ? 0.05f : 0.0006f;
  x_ += (gx - x_) * k; y_ += (gy - y_) * k;
  tx_ += (c.tiltX.load() - tx_) * 0.02f; ty_ += (c.tiltY.load() - ty_) * 0.02f;
  st.pos.store(x_, std::memory_order_relaxed); st.posY.store(y_, std::memory_order_relaxed);

  const uint8_t want = c.scene.load();                   // dip to silence when switching
  if (want != scene_) { xfade_ -= 0.04f; if (xfade_ <= 0) { xfade_ = 0; scene_ = want; gr_.reset(); sc_.reset(); mpos_ = 0; } }
  else if (xfade_ < 1) xfade_ = fminf(1.0f, xfade_ + 0.04f);

  switch (Scene(scene_)) {
    case Scene::Grain: grain(out); break;
    case Scene::Mangle: mangle(out); break;
    case Scene::Scrap: scrap(out); break;
    default: drift(out);
  }
  const bool dry = Scene(scene_) == Scene::Mangle || Scene(scene_) == Scene::Scrap;
  tf_.run(out, Scene(scene_) == Scene::Mangle ? ty_ * (1 - rawMix_) : ty_);
  for (int i = 0; i < kBlock; ++i) out[i] *= xfade_;
  dl_.run(out, 0.43f, dry ? 0.25f : 0.5f, (dry ? 0.12f : 0.3f) * (1 - rawMix_ * (Scene(scene_) == Scene::Mangle)));
  rv_.run(out, 0.86f, (dry ? 0.08f : 0.28f) * (1 - rawMix_ * (Scene(scene_) == Scene::Mangle)));

  const bool hush = cap == Cap::Arming || c.mute.load();
  const float tgt = hush ? 0.0f : c.volume.load();
  const float gk = hush ? 0.004f : 0.0008f;
  for (int i = 0; i < kBlock; ++i) out[i] *= 1.6f;
  ms_.run(out);
  float pk = 0;
  for (int i = 0; i < kBlock; ++i) {
    gain_ += (tgt - gain_) * gk;
    out[i] *= gain_;
    pk = fmaxf(pk, fabsf(out[i]));
  }
  st.gain.store(gain_, std::memory_order_relaxed);
  st.level.store(fmaxf(pk, st.level.load() * 0.92f), std::memory_order_relaxed);
}
}  // namespace ws

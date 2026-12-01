// SPDX-License-Identifier: GPL-3.0-only
// The watch, without the watch: the firmware's own engine, gestures and screens behind a few C calls.
// The page runs one copy (hands and picture); the audio worklet runs another (sound).
#include <cmath>
#include <cstring>
#include "../src/ui/view.h"
#include "demo_tape.h"
#define API extern "C" __attribute__((used, visibility("default")))
using namespace ws;
namespace {
Engine e; ui::Control k(e.c, e.st);
int16_t take[kTakeSamples], tray[kSampleRate * 10]; float delayBuf[kDelaySamples];
uint8_t fb[gfx::W * gfx::H], scratch[gfx::W * gfx::H], peaks[scenes::kPeaks];
double pack[32]; uint32_t frameNo = 0, takeNo = 0; int force = 0;

// Windowed-sinc rate conversion between 32 kHz and whatever the browser runs at.
struct Resampler {
  static constexpr int T = 32, P = 128;
  float tab[P + 1][T], h[T] = {}; double step = 1, at = 0; int w = 0;
  void init(double in, double out) {
    step = in / out; at = 0; w = 0; memset(h, 0, sizeof h);
    const double fc = 0.94 * (out < in ? out / in : 1);
    for (int p = 0; p <= P; ++p) {
      double sum = 0;
      for (int i = 0; i < T; ++i) {
        const double x = i - (T / 2 - 1) - double(p) / P, y = M_PI * x * fc, q = x / (T / 2);
        const double win = fabs(q) >= 1 ? 0 : 0.42 + 0.5 * cos(M_PI * q) + 0.08 * cos(2 * M_PI * q);
        tab[p][i] = float((fabs(y) < 1e-9 ? 1 : sin(y) / y) * fc * win); sum += tab[p][i];
      }
      for (int i = 0; i < T; ++i) tab[p][i] = float(tab[p][i] / sum);
    }
  }
  void push(float x) { h[w] = x; w = (w + 1) % T; }
  float read() const {
    const double q = at * P; const int p = int(q); const float f = float(q - p); float s = 0;
    for (int i = 0; i < T; ++i) s += h[(w + i) % T] * (tab[p][i] + (tab[p + 1 > P ? P : p + 1][i] - tab[p][i]) * f);
    return s;
  }
} up, down;
constexpr int kMax = 2048, kFifo = 8192;
float micIn[kMax], audioOut[kMax], block[kBlock]; int blockAt = kBlock;
int16_t fifo[kFifo]; uint32_t fw = 0, fr = 0; bool demo = true; uint32_t demoAt = 0; int weave = 0, feed = 0;
void engineBlock() {
  int16_t m[kBlock];
  if (feed && Cap(e.st.cap.load()) == Cap::Idle) {          // the page handed us a tape: hush, swap, weave
    e.c.mute = true;
    if (e.st.gain.load() < 0.002f) { memcpy(take, tray, size_t(feed) * 2); e.st.takeLen = feed; feed = 0; e.c.mute = false; e.st.cap = uint8_t(Cap::Building); }
  }
  const bool rec = Cap(e.st.cap.load()) == Cap::Recording;
  if (!rec) demoAt = 0;
  for (int16_t& s : m) {
    if (demo) s = rec ? int16_t(demoTape(demoAt++) * 32767) : 0;
    else s = fr != fw ? fifo[fr++ % kFifo] : 0;
  }
  e.process(m, block);
  if (Cap(e.st.cap.load()) == Cap::Building) {            // the watch needs a moment for this, so linger on the screen
    if ((weave += kBlock) > kSampleRate * 7 / 10) {
      e.finishTake(); weave = 0; ++takeNo;
      ui::takePeaks(take, e.st.takeLen.load(), e.takeGain(), peaks);
    }
  }
}
float next() { if (blockAt == kBlock) { engineBlock(); blockAt = 0; } return block[blockAt++]; }
}  // namespace

API void sim_init(uint32_t seed, double rate) {
  e.c.seed = seed ? seed : 1; k.setVolume(0.9f); k.info.battery = 80;
  e.init(take, kTakeSamples, delayBuf, kDelaySamples);
  scenes::init(scratch); up.init(kSampleRate, rate); down.init(rate, kSampleRate); fw = 256;   // a little slack
}
API float* sim_mic() { return micIn; }
API float* sim_out() { return audioOut; }
API int16_t* sim_tray() { return tray; }                   // up to 10 s at 32 kHz, then sim_feed(samples)
API void sim_feed(int n) { feed = n < 0 ? 0 : n > kSampleRate * 10 ? kSampleRate * 10 : n; }
API void sim_demo(int on) { demo = on; }
API void sim_audio(int n) {                               // n samples at the browser's rate
  if (n > kMax) n = kMax;
  if (!demo) for (int i = 0; i < n; ++i) {
    down.push(micIn[i]); down.at -= 1;
    for (; down.at < 0; down.at += down.step) {
      const double keep = down.at; down.at = keep + 1;
      fifo[fw++ % kFifo] = int16_t(clampf(down.read(), -1, 1) * 32767);
      down.at = keep;
    }
    if (fw - fr > kFifo / 2) fr = fw - 256;               // never lag behind the room
  }
  for (int i = 0; i < n; ++i) {
    while (up.at >= 1) { up.push(next()); up.at -= 1; }
    audioOut[i] = clampf(up.read() * 0.9f, -1, 1); up.at += up.step;   // room for what conversion adds between samples
  }
}
API void sim_step(uint32_t now, int dn, int x, int y, int boot, int pwr, int imu, float ax, float ay, float az, uint32_t rnd) {
  ui::Input in; in.now = now; in.down = dn; in.x = x; in.y = y; in.boot = boot; in.pwr = pwr;
  in.imu = imu; in.a[0] = ax; in.a[1] = ay; in.a[2] = az; in.rnd = rnd;
  k.step(in); k.saveVolume = false;
}
// Extra overlays for the screen picker: 1 weaving, 2 volume, 3 title, 4 hint, 5 no tape.
API void sim_force(int f) { force = f; }
API void sim_set(int what, double v) {
  switch (what) {
    case 0: e.c.scene = uint8_t(v); break; case 1: e.c.raw = v != 0; break;
    case 2: e.c.texture = v != 0; break; case 3: e.c.root = v != 0; break;
    case 4: if (k.cap() == Cap::Idle) k.toggleCapture(); break;
    case 5: if (k.cap() != Cap::Idle) k.toggleCapture(); break;
    case 6: k.setVolume(float(v)); break;
    case 7: e.c.dial.fetch_add(1); k.info.dial += 1 / 24.0f; k.info.dial -= floorf(k.info.dial); break;
    case 8: e.c.seed = uint32_t(v); break;
  }
}
API uint8_t* sim_frame() {
  scenes::View v; ui::fillView(v, e.c, e.st, k.info);
  v.peaks = peaks; v.frame = frameNo++;
  if (force) v.hint = v.splash = false;
  if (force == 1) v.cap = 3;
  if (force == 2) { v.volume = int(k.volPos * 100 + 0.5f); v.bootHeld = true; }
  if (force == 3) v.splash = true;
  if (force == 4) v.hint = true;
  if (force == 5) v.hasTake = false;
  gfx::Cv c{fb}; scenes::draw(c, v);
  return fb;
}
API const uint8_t* sim_palette() { return &gfx::kRgb[0][0]; }
API int sim_info(int what) { return what == 0 ? gfx::W : what == 1 ? gfx::H : what == 2 ? gfx::COLORS : scenes::kPeaks; }
API uint8_t* sim_peaks() { return peaks; }
API uint32_t sim_take_no() { return takeNo; }
API double* sim_pack() { return pack; }

template <class F> static int controls(F f) {
  Controls& c = e.c; int i = 0;
  f(c.x, i++); f(c.y, i++); f(c.tiltX, i++); f(c.tiltY, i++); f(c.volume, i++); f(c.touched, i++); f(c.raw, i++);
  f(c.scene, i++); f(c.seed, i++); f(c.capStart, i++); f(c.capStop, i++); f(c.rate, i++); f(c.dial, i++);
  f(c.texture, i++); f(c.root, i++); f(c.lvl0, i++); f(c.lvl1, i++); f(c.lvl2, i++);
  return i;
}
template <class F> static int status(F f) {
  Status& s = e.st; int i = 0;
  f(s.cap, i++); f(s.takeLen, i++); f(s.level, i++); f(s.mic, i++); f(s.pos, i++); f(s.posY, i++); f(s.play, i++);
  f(s.recLen, i++); f(s.step, i++); f(s.lamp0, i++); f(s.lamp1, i++); f(s.lamp2, i++); f(s.gain, i++); f(s.deals, i++); f(s.notes, i++);
  return i;
}
static auto put = [](auto& a, int i) { pack[i] = double(a.load()); };
static auto get = [](auto& a, int i) { using T = decltype(a.load()); a.store(T(pack[i])); };
API int sim_get_controls() { return controls(put); }
API int sim_set_controls() { return controls(get); }
API int sim_get_status() { return status(put); }
API int sim_set_status() { return status(get); }

// --- The explainers further down the page ---
static uint8_t partFb[gfx::W * gfx::H]; static float wave[1024];
API uint8_t* sim_part(int p, float v) { gfx::Cv c{partFb}; scenes::part(c, scenes::Part(p), v); return partFb; }   // top-left 100x60
API float* sim_wave(float pos, int n) {                   // one cycle of the factory wavetable
  static WaveSet w; static bool ok = false; if (!ok) { w.buildFactory(); ok = true; }
  for (int i = 0; i < n && i < 1024; ++i) wave[i] = readWave(w, 2, float(i) / n, pos);
  return wave;
}
API float* sim_mangle(float crush, float drive, int n) {  // four cycles of a sine through the real effects
  Crush c; for (int i = 0; i < n && i < 1024; ++i) wave[i] = foldDrive(c.run(1.2f * sinf(8 * kPi * i / n), crush), drive);
  return wave;
}
API float* sim_tape(int n) {                              // the demo tape's outline
  for (int i = 0; i < n && i < 1024; ++i) { float p = 0; for (int j = 0; j < 40; ++j) p = fmaxf(p, fabsf(demoTape(uint32_t((i + j / 40.0) * 8 * kSampleRate / n)))); wave[i] = p; }
  return wave;
}

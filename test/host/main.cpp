// SPDX-License-Identifier: GPL-3.0-only
// Offline checks for src/engine. Build and run with test/host/run.sh
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "../../src/engine/engine.h"
#include "../../src/ui/scenes.h"
#include "../../src/ui/view.h"
using namespace ws;
static int fails = 0;
#define CHECK(c, ...) do { bool ok_ = (c); printf("%s  ", ok_ ? "ok  " : "FAIL"); printf(__VA_ARGS__); puts(""); if (!ok_) ++fails; } while (0)

static void wav(const std::string& p, const std::vector<float>& s) {
  FILE* f = fopen(p.c_str(), "wb"); if (!f) return;
  auto u32 = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; auto u16 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
  const uint32_t n = uint32_t(s.size()) * 2;
  fwrite("RIFF", 1, 4, f); u32(36 + n); fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(1); u16(1);
  u32(kSampleRate); u32(kSampleRate * 2); u16(2); u16(16); fwrite("data", 1, 4, f); u32(n);
  for (float v : s) { int16_t i = int16_t(v * 32767); fwrite(&i, 2, 1, f); }
  fclose(f);
}
struct Rig {
  std::unique_ptr<Engine> e{new Engine};
  std::vector<int16_t> take = std::vector<int16_t>(kTakeSamples);
  std::vector<float> delay = std::vector<float>(kDelaySamples);
  int64_t t = 0; double micHz = 180, micAmp = 6000;
  Rig(uint32_t seed = 1) { e->c.seed = seed; e->init(take.data(), kTakeSamples, delay.data(), kDelaySamples); }
  std::vector<float> run(double sec) {
    std::vector<float> o; int16_t m[kBlock]; float b[kBlock];
    for (int n = int(sec * kSampleRate / kBlock); n > 0; --n) {
      for (int i = 0; i < kBlock; ++i, ++t) {
        double s = 0; for (int h = 1; h < 8; ++h) s += sin(2 * M_PI * micHz * h * t / kSampleRate) / h;
        m[i] = int16_t(micAmp * s * (0.6 + 0.4 * sin(t * 0.0002)));
      }
      e->process(m, b); o.insert(o.end(), b, b + kBlock);
    }
    return o;
  }
  void capture(double sec) {
    e->c.capStart++; for (int i = 0; i < 400 && Cap(e->st.cap.load()) != Cap::Recording; ++i) run(0.01);
    run(sec); e->c.capStop++; run(0.01);
  }
};
static float peak(const std::vector<float>& v) { float p = 0; for (float x : v) p = fmaxf(p, fabsf(x)); return p; }
static float rms(const std::vector<float>& v) { double e = 0; for (float x : v) e += x * x; return float(sqrt(e / v.size())); }
static bool finite(const std::vector<float>& v) { for (float x : v) if (!std::isfinite(x)) return false; return true; }

int main(int argc, char** argv) {
  const std::string out = argc > 1 ? argv[1] : ".";
  { // worst inharmonic energy relative to total, over a pitch sweep and all frames
    static WaveSet w; w.buildFactory();
    constexpr int N = 4096; float worst = -200;
    for (int bin = 8; bin < 260; bin += 7) for (int fr = 0; fr < kFrames; ++fr) {
      const float hz = float(bin) * kSampleRate / N; const int mip = mipFor(hz);
      std::vector<float> s(N); float ph = 0;
      for (int i = 0; i < N; ++i) { s[i] = readWave(w, mip, ph, fr / float(kFrames - 1)); ph += hz / kSampleRate; if (ph >= 1) ph -= 1; }
      double good = 0, bad = 0;
      for (int k = 1; k < N / 2; ++k) {
        double re = 0, im = 0; // single DFT bins, rotating phasor
        const double cr = cos(2 * M_PI * k / N), ci = -sin(2 * M_PI * k / N); double pr = 1, pi = 0;
        for (int i = 0; i < N; ++i) { re += s[i] * pr; im += s[i] * pi; const double q = pr * cr - pi * ci; pi = pr * ci + pi * cr; pr = q; }
        (k % bin == 0 ? good : bad) += re * re + im * im;
      }
      worst = fmaxf(worst, float(10 * log10(bad / good + 1e-20)));
    }
    CHECK(worst < -45, "aliasing: worst inharmonic energy %.1f dB (limit -45)", worst);
  }
  for (int sc = 0; sc < int(Scene::Count); ++sc) {
    Rig r(7); r.run(1); r.capture(4);
    CHECK(Cap(r.e->st.cap.load()) == Cap::Building, "scene %d: capture reaches Building", sc);
    r.e->finishTake(); r.e->c.scene = sc;
    r.run(3);
    auto a = r.run(12);
    for (int i = 0; i < 40; ++i) { // abuse the controls
      r.e->c.touched = (i & 1); r.e->c.x = (i % 7) / 6.0f; r.e->c.y = (i % 5) / 4.0f;
      r.e->c.tiltX = (i % 3) - 1.0f; r.e->c.tiltY = (i % 4) / 1.5f - 1.0f; r.e->c.raw = (i / 8) & 1; r.e->c.dial += i % 3; r.e->c.texture = (i / 5) & 1; r.e->c.root = (i / 7) & 1;
      auto b = r.run(0.2); a.insert(a.end(), b.begin(), b.end());
    }
    CHECK(finite(a), "scene %d: finite", sc);
    CHECK(peak(a) < 0.96f, "scene %d: peak %.3f < 0.96", sc, peak(a));
    CHECK(rms(a) > 0.01f, "scene %d: audible, rms %.3f", sc, rms(a));
    const char* nm[] = {"drift", "grain", "mangle", "scrap"};
    wav(out + "/" + nm[sc] + ".wav", a);
  }
  { // determinism
    Rig a(42), b(42), d(43); auto x = a.run(10), y = b.run(10), z = d.run(10);
    CHECK(x == y, "same seed is bit-identical");
    CHECK(x != z, "different seed differs");
  }
  { // capture accuracy: take is silent-output and contiguous
    Rig r(3); r.run(1); r.e->c.capStart++;
    for (int i = 0; i < 1000 && Cap(r.e->st.cap.load()) != Cap::Recording; ++i) r.run(0.002);
    auto q = r.run(2); CHECK(peak(q) == 0, "output fully silent while recording");
    r.e->c.capStop++; r.run(0.01);
    const int n = r.e->st.takeLen; int jumps = 0;
    for (int i = 1; i < n; ++i) if (abs(r.take[i] - r.take[i - 1]) > 9000) ++jumps;
    CHECK(n >= 2 * kSampleRate - kBlock * 4 && n % kBlock == 0, "take length %d", n);
    CHECK(jumps == 0, "take has no gaps");
    r.e->finishTake(); r.run(0.2);
    r.e->c.capStart++; for (int i = 0; i < 1000 && Cap(r.e->st.cap.load()) != Cap::Recording; ++i) r.run(0.002);
    r.run(kTakeSeconds + 1);
    CHECK(Cap(r.e->st.cap.load()) == Cap::Building && r.e->st.takeLen == kTakeSamples, "stops itself at %d s", kTakeSeconds);
  }
  for (int sc = 1; sc < 3; ++sc) { // a whisper is still audible
    Rig r(9); r.micAmp = 150; r.run(1); r.capture(3); r.e->finishTake(); r.e->c.scene = sc; r.run(3);
    auto a = r.run(6); CHECK(rms(a) > 0.01f && peak(a) < 0.96f, "quiet take, scene %d: rms %.3f gain %.1f", sc, rms(a), r.e->takeGain());
  }
  { Rig r(9); r.micAmp = 0; r.run(1); r.capture(3); r.e->finishTake(); r.run(8); auto a = r.run(8);
    CHECK(finite(a) && rms(a) > 0.01f, "silent take: Drift still plays the factory set, rms %.3f", rms(a)); }
  { // tiny and silent takes must not break anything
    Rig r(5); r.run(0.5); r.e->c.capStart++;
    for (int i = 0; i < 1000 && Cap(r.e->st.cap.load()) != Cap::Recording; ++i) r.run(0.002);
    r.e->c.capStop++; r.run(0.004); r.e->finishTake();
    for (int sc = 0; sc < 4; ++sc) { r.e->c.scene = sc; auto a = r.run(2); CHECK(finite(a), "tiny take, scene %d finite", sc); }
  }
  { // chord distortion through the master chain
    Master m; std::vector<float> o; float b[kBlock]; const int N = 16384, bins[] = {56, 84, 113, 141, 225};
    for (int t = 0; t < kSampleRate * 6; t += kBlock) {
      for (int i = 0; i < kBlock; ++i) { double v = 0; for (int k : bins) v += sin(2 * M_PI * k * double(t + i) / N + k); b[i] = float(0.12 * v); }
      m.run(b); o.insert(o.end(), b, b + kBlock);
    }
    o.erase(o.begin(), o.end() - N); double P = 0, g = 0; for (float x : o) P += x * x;
    for (int k : bins) { double re = 0, im = 0; for (int n = 0; n < N; ++n) { re += o[n] * cos(2 * M_PI * k * n / N); im += o[n] * sin(2 * M_PI * k * n / N); } g += 2 * (re * re + im * im) / N; }
    const double d = 10 * log10((P - g) / g + 1e-12); CHECK(d < -40, "loud chord distortion %.1f dB (was -12)", d);
  }
  { // Scrap: clicks always move forward, and the window never leaves the take
    auto fp = [](const Scrap& s) { std::string k = std::to_string(s.start); for (auto& l : s.pat) for (auto& h : l) k += "," + std::to_string(h.on ? h.off + h.steps * 7 + int(h.semi * 100) + h.rev : -1); return k; };
    auto play = [&](std::vector<std::string>& out) { Rig r(11); r.run(1); r.capture(7); r.e->finishTake(); r.e->c.scene = 3; r.run(1);
      bool in = true; for (int i = 0; i < 200; ++i) { r.e->c.dial++; auto a = r.run(0.03); out.push_back(fp(r.e->scrapState())); const int st = r.e->scrapState().start; in &= st >= 0 && st + Scrap::kWin <= r.e->st.takeLen; }
      CHECK(in, "scrap windows stay inside the take (onsets %s)", "ok"); return r.run(2); };
    std::vector<std::string> a, b; auto x = play(a), y = play(b);
    CHECK(a == b && x == y, "scrap: same seed and clicks are identical");
    auto u = a; std::sort(u.begin(), u.end()); CHECK(std::unique(u.begin(), u.end()) == u.end(), "scrap: 200 deals, none repeated");
  }
  for (int tx = 0; tx < 2; ++tx) { Rig r(12); r.run(1); r.capture(5); r.e->finishTake(); r.e->c.scene = 3; r.e->c.texture = tx; r.e->c.dial++; r.run(4); auto a = r.run(8);
    CHECK(finite(a) && rms(a) > 0.03f && peak(a) < 0.96f, "scrap %s: rms %.3f peak %.3f", tx ? "texture" : "rhythm", rms(a), peak(a)); wav(out + (tx ? "/scrap_texture.wav" : "/scrap_rhythm.wav"), a);
    r.e->c.lvl0 = 0; r.e->c.lvl1 = 0; r.e->c.lvl2 = 0; r.run(12); auto q = r.run(1); CHECK(peak(q) < 1e-3f, "scrap: all levels 0 is silent, peak %.5f", peak(q)); }
  { Rig r(13); r.e->c.scene = 3; r.run(3); auto a = r.run(8); CHECK(rms(a) > 0.02f, "scrap without a take plays plucks, rms %.3f", rms(a)); wav(out + "/scrap_pluck.wav", a); }

  { // gestures: the same control code the watch runs, driven by scripted hands
    struct Hand {
      Rig r{21}; ui::Control k{r.e->c, r.e->st}; ui::Input in; uint32_t nextImu = 0;
      Hand(int scene) { r.e->c.scene = scene; k.setVolume(0.5f); wait(60); r.run(1); }
      void wait(uint32_t ms) {                         // the watch steps about every 8 ms, tilt every 20
        for (uint32_t e = in.now + ms; in.now < e;) {
          in.now += 8; in.imu = in.now >= nextImu; if (in.imu) nextImu = in.now + 20;
          k.step(in); r.run(0.008);
        }
      }
      void at(float x, float y) { in.down = true; in.x = int(x * 2); in.y = int(y * 2); wait(24); }   // half-size pixels
      void lift() { in.down = false; wait(24); }
      void tap(float x, float y) { at(x, y); lift(); }
      void boot(uint32_t ms) { in.boot = true; wait(ms); in.boot = false; wait(24); }
      void pwr(uint32_t ms) { in.pwr = true; wait(ms); in.pwr = false; wait(24); }
    };
    using namespace scenes;
    auto near = [](float a, float b, float e) { return fabsf(a - b) < e; };
    { Hand h(2); auto& c = h.r.e->c;
      h.tap(100, 38); const bool on = c.raw; h.tap(100, 38);
      CHECK(on && !c.raw, "touch: Mangle plate toggles raw tape and back");
      h.at(100, 38); h.wait(700); h.lift(); CHECK(!c.raw, "touch: a long press on a plate does nothing");
      c.raw = true; h.at(kMeterX[0] + 4 + 0.75f * (kMeterW - 8), 190); h.wait(1500); h.lift(); h.wait(500);
      CHECK(!c.raw && near(h.r.e->st.pos, 0.75f, 0.05f), "touch: crush meter leaves raw and stays put (%.2f)", h.r.e->st.pos.load());
      h.tap(kMeterX[2] + kMeterW - 4, 190); CHECK(near(c.rate, 1, 0.02f), "touch: rate meter to the top (%.2f)", c.rate.load());
      h.tap(kMeterX[2] + kMeterW / 2, 190); CHECK(c.rate == 0, "touch: rate meter finds its middle");
      h.at(kScopeX + 8 + 0.2f * (kScopeW - 16), kScopeY + 8 + 0.1f * (kScopeH - 16)); h.wait(2000); h.lift(); h.wait(500);
      CHECK(near(h.r.e->st.pos, 0.2f, 0.06f) && near(h.r.e->st.posY, 0.9f, 0.06f), "touch: scope sets crush %.2f and drive %.2f", h.r.e->st.pos.load(), h.r.e->st.posY.load());
      h.at(100, 220); h.lift(); CHECK(!c.raw, "touch: the lamps are not buttons"); }
    { Hand h(3); auto& c = h.r.e->c;
      h.tap(60, 38); CHECK(c.texture && c.root, "touch: left Scrap plate is texture"); h.tap(140, 38); CHECK(!c.root, "touch: right Scrap plate is root/random");
      for (int i = 0; i < 3; ++i) h.tap(kMeterX[i] + 4 + 0.1f * (i + 1) * (kMeterW - 8), 190);
      CHECK(near(c.lvl0, 0.1f, 0.02f) && near(c.lvl1, 0.2f, 0.02f) && near(c.lvl2, 0.3f, 0.02f), "touch: three Scrap levels");
      const uint32_t d0 = c.dial;
      for (int i = 0; i <= 96; ++i) { const float a = i / 96.0f * 2 * kPi; h.at(kDialX + 40 * sinf(a), kDialY - 40 * cosf(a)); }
      h.lift(); const int cw = int(c.dial - d0);
      for (int i = 0; i <= 96; ++i) { const float a = -i / 96.0f * 2 * kPi; h.at(kDialX + 40 * sinf(a), kDialY - 40 * cosf(a)); }
      h.lift(); const int both = int(c.dial - d0);
      CHECK(abs(cw - 24) <= 1 && abs(both - 48) <= 2, "touch: one turn deals %d times, turning back deals %d more", cw, both - cw);
      h.at(kDialX, kDialY); h.lift(); CHECK(int(c.dial - d0) == both, "touch: tapping the knob deals nothing");
      for (int i = 0; i < 120; ++i) { h.in.a[0] = i & 1 ? 3 : -3; h.wait(20); } CHECK(c.seed == 21, "shake does nothing in Scrap"); }
    { Hand h(0); auto& c = h.r.e->c;
      h.at(51, 63); CHECK(c.touched && near(c.x, 0.25f, 0.02f) && near(c.y, 0.75f, 0.02f), "touch: Drift reads x %.2f y %.2f", c.x.load(), c.y.load());
      h.lift(); CHECK(!c.touched, "touch: lifting lets go");
      for (int i = 1; i < 6; ++i) { h.pwr(100); CHECK(c.scene == i % 4, "PWR short: scene %d", c.scene.load()); }
      h.pwr(2000); CHECK(c.scene == 1, "PWR long changes nothing");
      h.boot(900); CHECK(h.k.cap() == Cap::Idle, "BOOT held never records"); 
      h.in.boot = true; h.wait(400); CHECK(h.k.info.bootHeld && h.k.info.volume == 50, "BOOT held shows volume %d", h.k.info.volume);
      h.at(100, 6); const float loud = c.volume; h.at(100, 241); const float quiet = c.volume; h.at(100, 120); h.in.down = false; h.wait(24); h.in.boot = false; h.wait(24);
      CHECK(loud > 0.97f && quiet == 0 && h.k.saveVolume && h.k.cap() == Cap::Idle, "BOOT + slide: volume %.2f..%.2f, then saved, no recording", quiet, loud);
      h.boot(120); h.wait(400); CHECK(h.k.cap() == Cap::Recording, "BOOT short records"); h.pwr(100); CHECK(c.scene == 1, "PWR is ignored while recording");
      h.wait(600); h.boot(120); CHECK(h.k.cap() == Cap::Building, "BOOT short stops"); h.r.e->finishTake(); h.wait(100);
      uint8_t pk[kPeaks]; ui::takePeaks(h.r.take.data(), h.r.e->st.takeLen, h.r.e->takeGain(), pk); View v; ui::fillView(v, c, h.r.e->st, h.k.info);
      CHECK(v.hasTake && *std::max_element(pk, pk + kPeaks) > 100, "view: tape shows up"); }
    { Hand h(0); auto& c = h.r.e->c; h.wait(1500);
      h.in.a[0] = 0.04f; h.wait(300); CHECK(c.tiltX == 0, "tilt: a wobble does nothing");
      h.in.a[0] = 0.6f; h.wait(60); CHECK(c.tiltX > 0.95f, "tilt: 37 degrees is full (%.2f)", c.tiltX.load());
      h.wait(30000); CHECK(fabsf(c.tiltX) < 0.1f, "tilt: neutral settles to the pose (%.2f)", c.tiltX.load());
      for (int i = 0; i < 12; ++i) { h.in.rnd = 999; h.in.a[0] = i & 1 ? 3 : -3; h.wait(20); } CHECK(c.seed == 999, "shake reseeds Drift"); }
  }
  printf("%d failure(s)\n", fails);
  return fails ? 1 : 0;
}

// SPDX-License-Identifier: GPL-3.0-only
// Plays the watch with scripted hands and films it: GIFs for the readme and the website. Usage: demo OUTDIR
#include "../../web/sim.cpp"
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
using gfx::W; using gfx::H;
struct Gif {                                  // indexed, pixel-doubled, rounded corners, only changed pixels stored
  static constexpr int CLEAR = gfx::COLORS, BITS = 5;
  FILE* f; std::vector<uint8_t> last, mask; long frames = 0;
  explicit Gif(const std::string& p) : f(fopen(p.c_str(), "wb")), last(W * H, CLEAR), mask(W * H) {
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
      const int rx = x < 50 ? 50 - x : x >= W - 50 ? x - (W - 51) : 0, ry = y < 50 ? 50 - y : y >= H - 50 ? y - (H - 51) : 0;
      mask[y * W + x] = rx * rx + ry * ry <= 50 * 50;
    }
    const int w = W * 2, h = H * 2;
    const uint8_t hd[] = {'G','I','F','8','9','a', uint8_t(w), uint8_t(w >> 8), uint8_t(h), uint8_t(h >> 8), 0xF0 | (BITS - 1), CLEAR, 0};
    fwrite(hd, 1, sizeof hd, f);
    for (int i = 0; i < 1 << BITS; ++i) { const uint8_t k[3] = {}; fwrite(i < gfx::COLORS ? gfx::kRgb[i] : k, 1, 3, f); }
    const uint8_t loop[] = {0x21, 0xFF, 11, 'N','E','T','S','C','A','P','E','2','.','0', 3, 1, 0, 0, 0}; fwrite(loop, 1, sizeof loop, f);
  }
  void add(const uint8_t* fb, int cs) {
    std::vector<uint8_t> px(W * H);
    int x0 = W, y0 = H, x1 = -1, y1 = -1;
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
      const int i = y * W + x; px[i] = CLEAR;
      if (mask[i] && fb[i] != last[i]) { px[i] = last[i] = fb[i]; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; y1 = y; }
    }
    if (x1 < 0) x0 = y0 = x1 = y1 = 100;
    const int l = x0 * 2, t = y0 * 2, w = (x1 - x0 + 1) * 2, h = (y1 - y0 + 1) * 2;
    const uint8_t g[] = {0x21, 0xF9, 4, 0x05, uint8_t(cs), 0, CLEAR, 0, 0x2C, uint8_t(l), uint8_t(l >> 8), uint8_t(t), uint8_t(t >> 8),
                         uint8_t(w), uint8_t(w >> 8), uint8_t(h), uint8_t(h >> 8), 0, BITS};
    fwrite(g, 1, sizeof g, f); ++frames;
    std::vector<uint8_t> out; uint32_t acc = 0; int nb = 0;
    auto emit = [&](int code, int bits) { acc |= uint32_t(code) << nb; nb += bits; while (nb >= 8) { out.push_back(uint8_t(acc)); acc >>= 8; nb -= 8; } };
    static int16_t child[4096][32]; const int CC = 1 << BITS, EOI = CC + 1; int next = EOI + 1, bits = BITS + 1, cur = -1;
    memset(child, -1, sizeof child); emit(CC, bits);
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
      const int c = px[(y0 + y / 2) * W + x0 + x / 2];
      if (cur < 0) { cur = c; continue; }
      if (child[cur][c] >= 0) { cur = child[cur][c]; continue; }
      emit(cur, bits);
      if (next < 4096) { child[cur][c] = int16_t(next); if (next++ == 1 << bits) ++bits; }
      else { emit(CC, bits); memset(child, -1, sizeof child); next = EOI + 1; bits = BITS + 1; }
      cur = c;
    }
    emit(cur, bits); emit(EOI, bits); if (nb) out.push_back(uint8_t(acc));
    for (size_t i = 0; i < out.size(); i += 255) { const uint8_t n = uint8_t(std::min<size_t>(255, out.size() - i)); fputc(n, f); fwrite(&out[i], 1, n, f); }
    fputc(0, f);
  }
  void close(const char* name) { fputc(0x3B, f); printf("%-12s %3ld frames %5.2f MB\n", name, frames, ftell(f) / 1e6); fclose(f); }
};
static std::string dir; static uint32_t now = 0; static std::vector<Gif*> rolling; static uint32_t drawn = 0;
struct Hands { int dn = 0; float x = 100, y = 125; int boot = 0, pwr = 0; float ax = 0, ay = 0; };
static void play(double sec, const std::function<void(Hands&, float)>& f = [](Hands&, float) {}) {   // f gets 0..1 through the move
  const uint32_t t0 = now, t1 = now + uint32_t(sec * 1000);
  while (now < t1) {
    Hands h; f(h, float(now - t0) / float(t1 - t0));
    now += 5;
    sim_step(now, h.dn, int(h.x * 2), int(h.y * 2), h.boot, h.pwr, now % 20 == 0, h.ax, h.ay, 1, now);
    sim_audio(160);
    if (now % 35 == 0) { uint8_t* p = sim_frame(); if (++drawn & 1) for (Gif* g : rolling) g->add(p, 7); }   // ~29 fps drawn, every second frame filmed
  }
}
static void still(const char* n) {              // PPM, converted to PNG by demo.sh
  FILE* f = fopen((dir + "/" + n + ".ppm").c_str(), "wb"); fprintf(f, "P6 %d %d 255\n", W * 2, H * 2);
  for (int y = 0; y < H * 2; ++y) for (int x = 0; x < W * 2; ++x) fwrite(gfx::kRgb[fb[y / 2 * W + x / 2]], 1, 3, f);
  fclose(f);
}
static void film(const char* n, const std::function<void()>& f, bool last = true) {
  Gif g(dir + "/" + n + ".gif"); rolling.push_back(&g); drawn = 0; f(); rolling.pop_back(); g.close(n); if (last) still(n);
}
static void press(int Hands::*b, double s = 0.12) { play(s, [=](Hands& h, float) { h.*b = 1; }); play(0.06); }
int main(int, char** a) {
  dir = a[1]; sim_init(2026, kSampleRate);
  using namespace scenes; const float tau = 6.2831853f;
  auto sweep = [=](Hands& h, float u) { h.dn = 1; h.x = 102 + 62 * sinf(u * tau); h.y = 120 - 52 * sinf(u * tau * 2); };
  auto turn = [=](float from, float to) { return [=](Hands& h, float u) { const float q = (from + (to - from) * u) * tau; h.dn = 1; h.x = kDialX + 36 * sinf(q); h.y = kDialY - 36 * cosf(q); }; };
  auto slide = [=](int m, float from, float to) { return [=](Hands& h, float u) { h.dn = 1; h.x = kMeterX[m] + 4 + (from + (to - from) * u) * (kMeterW - 8); h.y = 190; }; };
  auto tap = [=](float x, float y) { play(0.1, [=](Hands& h, float) { h.dn = 1; h.x = x; h.y = y; }); play(0.5); };
  film("title", [&] { play(3.1); }); play(6);
  film("drift", [&] { play(1.2); play(3.2, sweep); play(1.6); });
  film("tilt", [&] { play(0.4); play(4, [=](Hands& h, float u) { h.ax = 0.55f * sinf(u * tau); h.ay = 0.5f * sinf(u * tau * 2); }); });
  play(1);
  film("volume", [&] { play(0.6, [](Hands& h, float) { h.boot = 1; }); play(2.4, [=](Hands& h, float u) { h.boot = 1; h.dn = 1; h.x = 100; h.y = 70 + 80 * (0.5f - 0.5f * cosf(u * tau)); if (u > 0.29f && u < 0.30f) still("volume"); }); play(0.8); }, false);
  sim_set(0, 1); play(1.2); film("notape", [&] { play(1.6); }); sim_set(0, 0); play(1);
  sim_set(6, 0.9);
  film("record", [&] { press(&Hands::boot); play(2); still("record"); play(2.2); press(&Hands::boot); play(1.2); }, false);
  sim_set(0, 1); play(2);
  film("grain", [&] { play(0.8); play(3.2, sweep); play(0.8); });
  sim_set(0, 2); play(2);
  film("mangle", [&] { play(0.5); play(2.4, [=](Hands& h, float u) { h.dn = 1; h.x = kScopeX + 20 + 120 * (0.5f - 0.5f * cosf(u * tau)); h.y = kDialY - 34 * sinf(u * tau); });
    play(1.2, slide(2, 0.5f, 0.9f)); play(0.6, slide(2, 0.9f, 0.5f)); play(0.3); });
  film("raw", [&] { tap(100, 38); play(2.2); });
  tap(100, 38); sim_set(0, 3); play(3);
  film("scrap", [&] { play(1); play(1.2, turn(0, 0.5f)); play(1.4); tap(60, 38); tap(140, 38); play(1, slide(0, 0.8f, 0.3f)); play(0.9, turn(0.5f, 0.2f)); play(1); tap(60, 38); tap(140, 38); });
  sim_set(2, 1); sim_set(3, 0); play(1.3); still("texture"); sim_set(2, 0); sim_set(3, 1);
  sim_force(1); play(0.5); still("weaving"); sim_force(0);
  sim_set(0, 0); play(2); sim_force(4); play(0.3); still("hint"); sim_force(0);
  film("tour", [&] { sim_force(3); play(1.8); sim_force(0); play(1.6, sweep); press(&Hands::boot); play(1.6); press(&Hands::boot); play(1);
    press(&Hands::pwr); play(2, sweep); press(&Hands::pwr); play(2, [=](Hands& h, float u) { h.dn = 1; h.x = kScopeX + 20 + 120 * u; h.y = kDialY - 30 * sinf(u * tau); });
    press(&Hands::pwr); play(0.5); play(1.2, turn(0, 0.5f)); play(1); press(&Hands::pwr); play(0.5); });
}

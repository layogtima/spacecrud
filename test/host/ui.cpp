// SPDX-License-Identifier: GPL-3.0-only
// Renders every screen with the same code the device runs. Usage: ui OUTDIR
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>
#include "../../src/ui/scenes.h"
using namespace gfx;
int main(int, char** a) {
  std::vector<uint8_t> fb(W * H), scratch(W * H), pk(scenes::kPeaks);
  for (int i = 0; i < scenes::kPeaks; ++i) pk[i] = uint8_t(40 + 200 * fabsf(sinf(i * .09f) * sinf(i * .031f)) * (0.6f + 0.4f * sinf(i * 1.7f)));
  scenes::init(scratch.data()); Cv c{fb.data()};
  struct S { const char* n; scenes::View v; };
  std::vector<S> all;
  auto add = [&](const char* n, auto f) { scenes::View v; v.battery = 80; v.peaks = pk.data(); v.level = .35f; v.hasTake = true; v.play = .4f; f(v); all.push_back({n, v}); };
  add("drift", [](auto& v) { v.y = .3f; v.x = .2f; });
  add("drift_hi", [](auto& v) { v.x = .95f; v.y = .9f; v.level = .7f; v.touched = true; v.tx = 250; v.ty = 300; });
  add("grain", [](auto& v) { v.scene = 1; v.y = .7f; });
  add("grain_empty", [](auto& v) { v.scene = 1; v.hasTake = false; });
  add("mangle", [](auto& v) { v.scene = 2; v.x = .4f; v.y = .6f; v.level = .5f; });
  add("mangle_raw", [](auto& v) { v.scene = 2; v.raw = true; });
  add("rec", [](auto& v) { v.cap = 2; v.mic = .3f; v.recSec = 12.4f; });
  add("weave", [](auto& v) { v.cap = 3; });
  add("volume", [](auto& v) { v.volume = 70; });
  add("scrap", [](auto& v) { v.scene = 3; v.deals = 5; v.step = 6; v.lamp[0] = .2f; v.lamp[1] = .9f; v.lamp[2] = .5f; v.dial = .08f; });
  add("scrap_tex", [](auto& v) { v.scene = 3; v.deals = 41; v.step = 12; v.texture = true; v.root = false; v.lvl[0] = 1; v.lvl[1] = .3f; v.lvl[2] = 0; v.dial = .6f; });
  add("drift_tilt", [](auto& v) { v.tilt = -1; v.tiltY = 1; v.hint = true; });
  add("splash", [](auto& v) { v.splash = true; v.y = .3f; });
  add("grain_tilt", [](auto& v) { v.scene = 1; v.tilt = 1; v.y = 1; });
  add("vol_held", [](auto& v) { v.scene = 3; v.deals = 77; v.volume = 45; v.bootHeld = true; });
  const int cols = 5, rows = 3, gap = 6;
  const int SW = cols * (W + gap) + gap, SH = rows * (H + gap) + gap;
  std::vector<uint8_t> sheet(SW * SH * 3, 40);
  for (size_t n = 0; n < all.size(); ++n) {
    for (int f = 0; f < 120; ++f) { all[n].v.frame = f; scenes::draw(c, all[n].v); }
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
      // The watch glass rounds off the corners; show that.
      const int rx = x < 50 ? 50 - x : x >= W - 50 ? x - (W - 51) : 0, ry = y < 50 ? 50 - y : y >= H - 50 ? y - (H - 51) : 0;
      const bool hidden = rx * rx + ry * ry > 50 * 50;
      const int ox = gap + int(n % cols) * (W + gap) + x, oy = gap + int(n / cols) * (H + gap) + y;
      for (int k = 0; k < 3; ++k) sheet[((SH - 1 - oy) * SW + ox) * 3 + k] = hidden ? 40 : kRgb[fb[y * W + x]][2 - k];
    }
  }
  const std::string p = std::string(a[1]) + "/ui.bmp";
  FILE* o = fopen(p.c_str(), "wb"); const int st = (SW * 3 + 3) / 4 * 4; uint32_t sz = 54 + st * SH;
  uint8_t h[54] = {'B', 'M'}; memcpy(h + 2, &sz, 4); h[10] = 54; h[14] = 40; memcpy(h + 18, &SW, 4); memcpy(h + 22, &SH, 4); h[26] = 1; h[28] = 24;
  fwrite(h, 1, 54, o); std::vector<uint8_t> r(st);
  for (int y = 0; y < SH; ++y) { memcpy(r.data(), &sheet[y * SW * 3], SW * 3); fwrite(r.data(), 1, st, o); }
  fclose(o);
}

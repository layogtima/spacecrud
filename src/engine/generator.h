// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "util.h"
#include "config.h"
namespace ws {
// Seeded, scale-aware random walk. Same seed and controls give the same piece.
struct Generator {
  Rng r; int scale = 0, root = 45, degree = 0; float wait = 0;
  void seed(uint32_t s) { r.seed(s); scale = r.range(5); root = 43 + r.range(8); degree = 0; wait = 0.1f; }
  struct Note { bool on; float midi, vel; };
  Note tick(float density) {                            // once per block
    wait -= float(kBlock) / kSampleRate;
    if (wait > 0) return {false, 0, 0};
    static const int8_t S[5][7] = {{0, 2, 4, 7, 9, -1, -1}, {0, 3, 5, 7, 10, -1, -1},
                                   {0, 2, 3, 7, 9, -1, -1}, {0, 2, 4, 6, 7, 9, 11},
                                   {0, 2, 3, 5, 7, 9, 10}};
    const int n = scale < 3 ? 5 : 7;
    degree += r.range(5) - 2;
    if (degree > n + 2) degree -= 3;
    if (degree < -2) degree += 3;
    int d = degree, oct = 0;
    while (d < 0) { d += n; --oct; }
    while (d >= n) { d -= n; ++oct; }
    const float u = r.uni();
    if (u < 0.2f) oct -= 1; else if (u > 0.75f) oct += 1;
    wait = lerp(4.5f, 0.5f, clampf(density, 0, 1)) * (0.6f + 0.8f * r.uni());
    return {true, float(root + S[scale][d] + 12 * oct), 0.45f + 0.4f * r.uni()};
  }
};
}  // namespace ws

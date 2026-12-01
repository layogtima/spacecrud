// SPDX-License-Identifier: GPL-3.0-only
// The simulator compiled for this computer, running the same script as parity.mjs.
#include "../../web/sim.cpp"
#include <cstdio>
#include <cstdlib>
static uint32_t now = 0;
static void run(double rate, double sec, int dn, int x, int y, int boot, float ax) {
  static double owed = 0; double sum = 0, pk = 0; long n = 0;
  for (uint32_t end = now + uint32_t(sec * 1000); now < end;) {
    now += 8; sim_step(now, dn, x, y, boot, 0, now % 24 == 0, ax, 0, 1, 7);
    for (owed += rate * 0.008; owed >= 128; owed -= 128) {
      sim_audio(128); for (int i = 0; i < 128; ++i) { const double v = sim_out()[i]; sum += v * v; if (fabs(v) > pk) pk = fabs(v); ++n; }
    }
    if (now % 32 == 0) sim_frame();
  }
  const uint8_t* f = sim_frame(); uint32_t h = 0; int hist[24] = {};
  for (int i = 0; i < gfx::W * gfx::H; ++i) { h = h * 31 + f[i]; ++hist[f[i]]; }
  printf("%.5f %.5f %d %u", sqrt(sum / n), pk, int(e.st.cap.load()), h); for (int v : hist) printf(" %d", v); puts("");
}
int main(int, char** a) {
  const double R = atof(a[1]); sim_init(5, R);
  run(R, 8, 0, 0, 0, 0, 0); run(R, 4, 1, 100, 100, 0, 0); run(R, 4, 0, 0, 0, 0, 0.5f);
  run(R, 0.1, 0, 0, 0, 1, 0); run(R, 6, 0, 0, 0, 0, 0); run(R, 0.1, 0, 0, 0, 1, 0); run(R, 2, 0, 0, 0, 0, 0);
  for (int s = 1; s < 4; ++s) { sim_set(0, s); run(R, 6, 0, 0, 0, 0, 0); }
  sim_set(0, 2); sim_set(1, 1); run(R, 4, 0, 0, 0, 0, 0);
  for (int f = 1; f < 6; ++f) { sim_force(f); run(R, 0.5, 0, 0, 0, 0, 0); }
}

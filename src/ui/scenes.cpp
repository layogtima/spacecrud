// SPDX-License-Identifier: GPL-3.0-only
#include "scenes.h"
#include <cstdio>
using namespace gfx;
namespace scenes {
namespace {
constexpr float kTau = 6.2831853f;
float st[256];                                         // sine table: cheap per-column waves
inline float sn(float turns) { return st[int((turns - floorf(turns)) * 256.0f) & 255]; }
inline float cl(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
uint32_t hash(uint32_t n) { n ^= n << 13; n *= 0x5bd1e995; n ^= n >> 15; n *= 0x27d4eb2d; return n ^ (n >> 13); }
uint8_t* rock = nullptr;                               // 255 = open chasm, 254 = chasm wall
float lv = 0, phase = 0;                               // phase in turns, wraps at 100
struct Spark { float x, y, v; uint8_t on; } sp[48];
uint32_t rs = 77;
float rnd() { rs = rs * 1664525u + 1013904223u; return (rs >> 8) * (1.0f / 16777216.0f); }

void stars(Cv& c, int y1, uint32_t f) {
  for (int i = 0; i < 46; ++i) {
    const uint32_t h = hash(i * 31 + 5);
    const int x = h % W, y = (h >> 10) % y1;
    if (((f >> 3) + i) % 23 == 0) continue;            // twinkle
    c.px(x, y, (h >> 24) & 3 ? LILAC : CREAM);
  }
}

// --- Drift: dunes whose profile is the waveform, under a ringed planet -------------------------
void drift(Cv& c, const View& v) {
  stars(c, 100, v.frame);
  for (int y = 74; y < 130; ++y) {                     // dithered violet haze above the horizon
    const int a = (y - 74) * 40 / 56;                  // 0..40
    uint8_t* r = c.p + y * W;
    for (int x = 0; x < W; ++x) {
      const int d = a + bayer(x, y);
      if (d >= 44) r[x] = INDIGO; else if (d >= 24) r[x] = NAVY;
    }
  }
  const int R = 25 + int(5 * lv), px = 136 + int(20 * v.tilt), py = 62 + int(12 * v.tiltY);   // planet slides with tilt
  for (int y = -R; y <= R; ++y) {
    const int w = int(sqrtf(float(R * R - y * y)));
    for (int x = -w; x <= w; ++x) {
      const int lit = (-x * 10 - y * 8 + 8 * R) / R + bayer(px + x, py + y) - 8;   // light from upper left
      const bool band = ((y + 60 + int(2 * sn((x + y) * 0.02f))) / 5) & 1;
      c.px(px + x, py + y, lit > 11 ? (band ? YELLOW : CREAM) : lit > 2 ? (band ? ORANGE : PINK)
                           : lit > -6 ? (band ? CRIM : PINKD) : MAROON);
    }
  }
  for (int i = 0; i < 180; ++i) {                      // ring, front half only passes over the disc
    const float a = i / 180.0f;
    const float s = sn(a), k = sn(a + 0.25f);
    const int x = px + int(k * R * 1.75f), y = py + int(s * R * 0.34f + k * R * 0.30f);
    if (s < 0 && (x - px) * (x - px) + (y - py) * (y - py) < R * R) continue;
    c.px(x, y, CREAM); c.px(x, y + 1, s > 0 ? LILAC : VIOLET);
  }
  static const uint8_t body[5] = {PINKD, CRIM, PINKH, PINK, PINK}, line[5] = {CRIM, PINKH, PINK, PINKL, PINKL},
                       dark[5] = {MAROON, PINKD, CRIM, PINKH, PINKH};
  static const int base[5] = {122, 138, 160, 188, 220};
  for (int x = 0; x < W; ++x) {
    int top[6];
    for (int k = 0; k < 5; ++k) {
      const float q = x * (0.0105f - 0.0014f * k) + phase * (0.05f + 0.05f * k) + 0.37f * k - v.tilt * 0.05f * (k + 1);
      const float s = sn(q), f = q - floorf(q);
      const float ridge = f < 0.8f ? f * 2.5f - 1 : 1 - (f - 0.8f) * 10;   // slow rise, steep slip face
      const float w = s + (ridge - s) * v.x;           // sine dunes lean into ridges with X
      const float rip = sn(q * 3.0f + phase) * (0.25f + 0.75f * v.y);
      top[k] = base[k] - int(w * (4 + 2.6f * k) * (0.7f + 0.9f * lv) + rip * (1.5f + k * 0.7f));
    }
    top[5] = H;
    for (int k = 0; k < 5; ++k) {
      int y = top[k] < 0 ? 0 : top[k];
      const int end = k < 4 ? (top[k + 1] > y ? top[k + 1] : y) : H;
      const int wob = int(5 * sn(x * 0.013f + k * 0.2f) + 2 * sn(x * 0.041f + phase * 0.2f));
      uint8_t* p = c.p + y * W + x;
      const int gap = 7 + 2 * k;
      for (int d = 0; y < end; ++y, ++d, p += W) {
        if (d < 1) *p = k == 4 ? CREAM : line[k];
        else if (d < 2) *p = line[k];
        else {
          const int m = (d + wob + 64) % gap;          // wind ripples
          *p = m == 0 ? dark[k] : (d > 12 + 5 * k && bayer(x, y) < (d - 12 - 5 * k) / 2) ? dark[k] : body[k];
        }
      }
    }
  }
}

// --- Grain: cracked plateau split by lava; every spark is a grain ------------------------------
int chasmMid(int y) { return 104 + int(22 * sn(y * 0.006f + 0.1f) + 9 * sn(y * 0.021f)); }
int chasmHalf(int y) { return y < 84 ? 0 : 5 + (y - 84) / 7 + int(4 * sn(y * 0.037f + 0.4f)); }
void buildRock() {
  constexpr int N = 64;
  int sx[N], sy[N];
  for (int i = 0; i < N; ++i) { const uint32_t h = hash(i * 97 + 11); sx[i] = h % W; sy[i] = 74 + (h >> 12) % (H - 70); }
  for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) {
    uint8_t& o = rock[y * W + x];
    if (y < 70 + int(3 * sn(x * 0.009f + 0.2f) + 2 * sn(x * 0.043f)) + int((hash(x / 5) >> 6) & 1)) { o = BLK; continue; }
    int b1 = 1 << 30, b2 = 1 << 30, id = 0;            // flattened cells read as perspective plates
    const int jx = x + int(3 * sn(y * 0.06f)), jy = y + int(2 * sn(x * 0.07f));
    for (int i = 0; i < N; ++i) {
      const int dx = jx - sx[i], dy = (jy - sy[i]) * 2, d = dx * dx + dy * dy;
      if (d < b1) { b2 = b1; b1 = d; id = i; } else if (d < b2) b2 = d;
    }
    const float edge = sqrtf(float(b2)) - sqrtf(float(b1));
    const uint32_t h = hash(id + 400);
    uint8_t col = h & 1 ? OLIVE : TAN;
    if (bayer(x, y) < (h >> 4) % 7) col = h & 1 ? TAN : OLIVE;
    if (edge < 1.8f) col = BARK;
    else if (edge < 3.4f && jy < sy[id]) col = SAND;   // lit upper rim
    const int half = chasmHalf(y), off = abs(x - chasmMid(y));
    if (half > 0 && off < half) {
      // Pixels just under the far lip are wall, the rest is open lava.
      const bool lip = y < 10 || [&] { for (int k = 1; k < 14; ++k) if (abs(x - chasmMid(y - k)) >= chasmHalf(y - k)) return true; return false; }();
      o = lip ? 254 : 255;
    } else if (half > 0 && off < half + 2) o = BLK;
    else o = col;
  }
}
void grain(Cv& c, const View& v) {
  memcpy(c.p, rock, W * H);
  stars(c, 34, v.frame);
  for (int x = 0; x < W; ++x) {                        // burning ridgeline
    const int a = 40 + int(8 * sn(x * 0.011f + phase * 0.06f) + 4 * sn(x * 0.031f));
    const int b = a + 5 + int(3 * sn(x * 0.023f + phase * 0.1f)), d = b + 8 + int(4 * sn(x * 0.017f - phase * 0.07f + 0.5f));
    const int e = 66 + int(5 * sn(x * 0.015f + 0.3f) + 2 * sn(x * 0.06f));
    for (int y = a; y < 66 || (y < 80 && rock[y * W + x] == BLK); ++y) {
      uint8_t col = y < a + 1 ? YELLOW : y < b ? ORANGE : y < d ? RED : (bayer(x, y) < 8 ? BLOOD : MAROON);
      if (y >= e) col = y < e + 1 ? BARK : BLK;
      c.px(x, y, col);
    }
  }
  static const uint8_t hot[8] = {MAROON, BLOOD, RED, RED, ORANGE, ORANGE, YELLOW, RED};
  const int heat = int(lv * 3);
  const int flow = int(phase * 14);
  for (int y = 84; y < H; ++y) {
    const uint8_t* r = rock + y * W; uint8_t* o = c.p + y * W;
    const int mid = chasmMid(y), hf = chasmHalf(y) + 2;
    for (int x = mid - hf < 0 ? 0 : mid - hf; x <= mid + hf && x < W; ++x) {
      if (r[x] == 254) o[x] = ((hash(x * 7) >> 3) & 3) ? ((x & 3) ? RED : BLOOD) : ORANGE;   // glowing cliff
      else if (r[x] == 255) {
        const int n = (hash(x / 2 + 9) & 31) + y / 2 - flow + int(v.tilt * x * 0.12f) + int(3 * sn(x * 0.05f + y * 0.01f));
        o[x] = hot[((n >> 2) + heat) & 7];
      }
    }
  }
  const int want = v.hasTake ? 8 + int(38 * v.y) : 5;  // density follows Y, like the sound
  for (int i = 0; i < 48; ++i) {
    auto& s = sp[i];
    if (!s.on && i < want) {
      const int y = 120 + int(rnd() * 125);
      s = {chasmMid(y) + (rnd() - 0.5f) * chasmHalf(y) * 1.4f, float(y), 0.8f + 1.8f * rnd(), 1};
    }
    if (!s.on) continue;
    s.y -= s.v * (0.8f + 1.4f * lv); s.x += 0.8f * sn(s.y * 0.02f + i * 0.13f) + (v.x - 0.5f) * 0.8f + v.tilt * 2.2f;
    if (s.y < 6) { s.on = 0; continue; }
    const int x = int(s.x), y = int(s.y);
    const uint8_t col = y > 150 ? YELLOW : y > 80 ? ORANGE : PINKH;
    c.rect(x - 1, y - 1, 4, 4, BLK); c.rect(x, y, 2, 2, col); c.vl(x, y + 3, 2, RED); c.px(x, y + 6, BLOOD);
    if (i % 5 == 0) { c.px(x - 1, y, CREAM); c.px(x + 2, y + 1, CREAM); }
  }
}

// --- Mangle and Scrap share one console: bezel, plates, scope, three meters, sixteen lamps ---------
void console(Cv& c, const View& v) {
  stars(c, H, v.frame);
  c.cham(3, 14, 199, 222, 22, NAVY);                   // hull bezel, three steps of violet
  c.cham(6, 17, 193, 216, 20, INDIGO);
  c.cham(10, 21, 185, 208, 18, NAVY);
  c.chamLine(3, 14, 199, 222, 22, VIOLET); c.chamLine(7, 18, 191, 214, 20, LILAC);
  for (int i = 0; i < 9; ++i) { c.px(34 + i * 17, 19, CREAM); c.px(34 + i * 17, 231, CREAM); }   // rivets
  c.cham(kScopeX - 2, kScopeY - 2, kScopeW + 4, kScopeH + 4, 15, BLK);
  c.chamLine(kScopeX - 2, kScopeY - 2, kScopeW + 4, kScopeH + 4, 15, BLOOD);
  c.chamLine(kScopeX, kScopeY, kScopeW, kScopeH, 14, RED);
}
void plate(Cv& c, int x, int w, const char* s, uint8_t col) {
  c.cham(x, 30, w, 17, 4, MAROON); c.chamLine(x, 30, w, 17, 4, CRIM);
  c.text(s, x + (w - Cv::textW(s)) / 2, 35, col);
}
void meter(Cv& c, int i, const char* name, float val, bool hot = false) {
  const int x = kMeterX[i], y = 176;
  c.cham(x, y, kMeterW, 28, 3, GREEND); c.chamLine(x, y, kMeterW, 28, 3, hot ? MINT : GREEN);
  c.text(name, x + (kMeterW - Cv::textW(name)) / 2, y + 4, hot ? WHITE : MINT);
  const int n = int(cl(val, 0, 1) * 10 + 0.5f);
  for (int k = 0; k < 10; ++k) c.rect(x + 4 + k * 5, y + 16, 3, 7, k < n ? (k > 7 ? YELLOW : MINT) : BLK);
}
void mangle(Cv& c, const View& v) {
  console(c, v);
  plate(c, 56, 93, v.raw ? "RAW TAPE" : "MANGLE", v.raw ? MINT : PINKL);
  const int X = kScopeX, Y = kScopeY, WW = kScopeW, HH = kScopeH, CX = kDialX, CY = kDialY;
  for (int s = -1; s <= 1; s += 2) {                   // reticle
    c.line(CX + s * 82, CY - 34, CX + s * 60, CY, MAROON); c.line(CX + s * 82, CY + 34, CX + s * 60, CY, MAROON);
    c.line(CX - 30, CY + s * 54, CX, CY + s * 40, MAROON); c.line(CX + 30, CY + s * 54, CX, CY + s * 40, MAROON);
  }
  c.hl(X + 6, CY, WW - 12, BLOOD); c.vl(CX, Y + 4, HH - 8, MAROON);
  if (v.hasTake && v.peaks) {
    const int at = int(v.play * kPeaks);
    for (int i = 0; i < kPeaks; ++i) {
      const int x = X + 20 + i;
      int h = 1 + v.peaks[i] * 46 / 255;
      const int near = abs(i - at);
      if (!v.raw) {                                    // the picture is crushed and torn like the sound
        const int q = 1 + int(9 * v.x); h = (h / q) * q + 1;
        if (v.y > 0.1f) h = int(h * (1 + 0.5f * v.y * sn(i * 0.11f + phase * 2)));
        if (h > 50) h = 50;
      }
      const uint8_t a = v.raw ? GREEN : i < at ? BLOOD : RED, b = v.raw ? MINT : i < at ? RED : ORANGE;
      for (int d = 0; d < h; ++d) {
        const uint8_t col = near < 2 ? WHITE : d > h - 3 ? (v.raw ? CREAM : YELLOW) : d > h / 2 ? b : a;
        c.px(x, CY - d, col); c.px(x, CY + d, col);
      }
    }
    c.vl(X + 20 + at, Y + 5, HH - 10, YELLOW);
  }
  meter(c, 0, "CRUSH", v.raw ? 0 : v.x);
  meter(c, 1, "DRIVE", v.raw ? 0 : v.y);
  meter(c, 2, "RATE", v.raw ? 0.5f : v.rate);
  for (int i = 0; i < 16; ++i)                         // level lamps
    c.rect(41 + i * 8, 212, 5, 8, i < int(lv * 16 + 0.5f) ? (i > 12 ? YELLOW : i > 8 ? ORANGE : RED) : MAROON);
}

// --- Scrap: the same console with one big faceted knob where the scope trace would be ------------
float tip = 0; uint32_t lastDeal = 0;                  // tip: 1 right after a deal, decays
void knob(Cv& c, int cx, int cy, int R, float turn) {
  static const uint8_t shade[5] = {PINKD, CRIM, PINKH, PINK, PINKL};
  const float s = sinf(turn * kTau), k = cosf(turn * kTau);
  float lit[8];
  for (int f = 0; f < 8; ++f) {                        // light from upper left, fixed while the knob turns
    const float a = turn + f / 8.0f;
    lit[f] = 1.9f - 1.9f * (0.7f * sn(a) + 0.7f * sn(a + 0.25f) * -1.0f);
  }
  for (int y = -R - 5; y <= R + 5; ++y) for (int x = -R - 5; x <= R + 5; ++x) {
    const float u = x * k + y * s, w = -x * s + y * k; // knob coordinates, w < 0 is the pointer side
    const float au = fabsf(u), aw = fabsf(w), dg = (au + aw) * 0.7071f;
    const float d = au > aw ? (au > dg ? au : dg) : (aw > dg ? aw : dg);
    if (d > R) continue;
    uint8_t col;
    if (d > R - 2) col = CREAM;
    else if (d > R - 4) col = BLK;
    else if (d < 11) col = d > 9 ? BLK : tip > 0.45f ? YELLOW : tip > 0.15f ? ORANGE : RED;
    else if (w < -14 && au < 2.5f) col = YELLOW;
    else if (w < -13 && au < 4.5f) col = BLK;
    else {
      int f;                                           // which of the eight faces
      if (dg >= au && dg >= aw) f = u > 0 ? (w < 0 ? 1 : 3) : (w < 0 ? 7 : 5);
      else if (au > aw) f = u > 0 ? 2 : 6;
      else f = w < 0 ? 0 : 4;
      const int l = int(lit[f] * 16 + bayer(x + 64, y + 64)) >> 4;
      col = shade[l < 0 ? 0 : l > 4 ? 4 : l];
      if (d < R * 0.55f && l > 0) col = shade[l > 4 ? 3 : l - 1];   // dished middle
    }
    c.px(cx + x, cy + y, col);
  }
}
void scrap(Cv& c, const View& v) {
  if (v.deals != lastDeal) { lastDeal = v.deals; tip = 1; }
  tip *= 0.86f;
  console(c, v);
  plate(c, 34, 66, v.texture ? "TEXTURE" : "RHYTHM", v.texture ? PINKL : YELLOW);
  plate(c, 105, 66, v.root ? "ROOT" : "RANDOM", v.root ? PINKL : YELLOW);
  knob(c, kDialX, kDialY, kDialR, v.dial);
  static const char* nm[3] = {"BED", "BEAT", "GHOST"};
  for (int i = 0; i < 3; ++i) meter(c, i, nm[i], v.lvl[i], v.lamp[i] > 0.45f && v.lvl[i] > 0.02f);
  for (int i = 0; i < 16; ++i)                         // where the loop is
    c.rect(41 + i * 8, 212, 5, 8, i == v.step ? YELLOW : i < v.step ? RED : MAROON);
}

// --- Recording: an airlock that opens with the sound -------------------------------------------
void octa(Cv& c, int cx, int cy, int r, uint8_t col) { c.cham(cx - r, cy - r, 2 * r, 2 * r, r * 6 / 10, col); }
void airlock(Cv& c, const View& v, bool arming) {
  const int cx = W / 2, cy = 116;
  static const uint8_t ring[8] = {NAVY, CREAM, PINKD, PINKH, NAVY, SAND, INDIGO, BLK};
  static const int rad[8] = {142, 112, 108, 96, 82, 78, 66, 60};
  for (int i = 0; i < 8; ++i) octa(c, cx, cy, rad[i], ring[i]);
  for (int i = 0; i < 8; ++i) {                        // struts
    const float a = (i + 0.5f) / 8;
    const float s = sn(a), k = sn(a + 0.25f);
    for (int o = -1; o <= 1; ++o)
      c.line(cx + int(k * 64) + o, cy + int(s * 64), cx + int(k * 150) + o, cy + int(s * 150), o ? BLK : CREAM);
  }
  const int open = arming ? 5 : 9 + int(44 * cl(v.mic * 2.2f, 0, 1));
  octa(c, cx, cy, 58, MAROON);
  octa(c, cx, cy, open + 4 > 57 ? 57 : open + 4, BLOOD); octa(c, cx, cy, open, RED);
  octa(c, cx, cy, open * 2 / 3, ORANGE); octa(c, cx, cy, open / 3, YELLOW);
  c.cham(46, 214, 113, 24, 6, BLK); c.chamLine(46, 214, 113, 24, 6, RED);
  char b[24];
  if (arming) snprintf(b, sizeof b, "HUSH...");
  else snprintf(b, sizeof b, "REC %d.%d", int(v.recSec), int(v.recSec * 10) % 10);
  if (!arming && (v.frame >> 3) & 1) c.disc(58, 225, 3, RED);
  c.center(b, 222, CREAM);
}
void weaving(Cv& c, const View& v) {
  stars(c, H, v.frame);
  c.cham(24, 92, 157, 66, 8, GREEND); c.chamLine(24, 92, 157, 66, 8, GREEN);
  c.center("WEAVING", 104, MINT, 2);
  for (int i = 0; i < 14; ++i) c.rect(34 + i * 10, 132, 7, 12, (i + v.frame / 2) % 5 < 2 ? MINT : BLK);
}
// The first few seconds: the name, set like a sunset.
void title(Cv& c) {
  static const uint8_t band[7] = {YELLOW, YELLOW, ORANGE, RED, CRIM, PINKH, PINK};
  const char* s = "SPACECRUD";
  const int z = 3, x = (W - Cv::textW(s, z)) / 2, y = 150;
  for (int a = -2; a <= 2; ++a) for (int b = -2; b <= 2; ++b) c.text(s, x + a, y + b, BLK, z);
  c.text(s, x, y, WHITE, z);
  for (int j = 0; j < 7 * z; ++j) for (int i = x; i < x + Cv::textW(s, z); ++i)   // only the letters are white
    if (c.p[(y + j) * W + i] == WHITE) c.px(i, y + j, band[j / z]);
  c.cham(22, 178, 161, 17, 4, BLK); c.chamLine(22, 178, 161, 17, 4, VIOLET);
  c.center("WRIST-SYNTH FOR ALL AGES!", 183, CREAM);
}
}  // namespace

void init(uint8_t* scratch) {
  for (int i = 0; i < 256; ++i) st[i] = sinf(i * kTau / 256);
  rock = scratch;
  buildRock();
}
void draw(Cv& c, const View& v) {
  lv += (cl(v.level * 1.3f, 0, 1) - lv) * 0.3f;
  phase += 0.012f; if (phase >= 100) phase -= 100;
  memset(c.p, BLK, W * H);
  char b[24];
  if (v.cap == 1 || v.cap == 2) airlock(c, v, v.cap == 1);
  else if (v.cap == 3) weaving(c, v);
  else {
    if (v.scene == 1) grain(c, v); else if (v.scene == 2) mangle(c, v); else if (v.scene == 3) scrap(c, v); else drift(c, v);
    if ((v.scene == 1 || v.scene == 2) && !v.hasTake) {
      const int y = v.scene == 2 ? 96 : 118;
      c.cham(30, y, 145, 32, 6, BLK); c.chamLine(30, y, 145, 32, 6, RED);
      c.center("NO TAPE LOADED", y + 6, ORANGE); c.center("PRESS BOOT", y + 18, CREAM);
    }
    if (v.touched && v.scene != 3) {                                   // targeting brackets
      const int x = v.tx / 2, y = v.ty / 2;
      for (int a = -1; a <= 1; a += 2) for (int d = -1; d <= 1; d += 2) {
        for (int k = 0; k < 2; ++k) { c.hl(x + a * 15 - (a > 0 ? 6 : 0), y + d * (15 + k), 7, k ? BLK : CREAM); }
        c.vl(x + a * 15, y + d * 15 - (d > 0 ? 6 : 0), 7, CREAM);
      }
      c.px(x, y, YELLOW);
    }
    if (v.splash) title(c);
    else if (v.scene < 2) c.centerInk(v.scene == 1 ? "GRAIN" : "DRIFT", 236, CREAM);
  }
  if (v.hint && v.volume < 0 && v.cap == 0) {
    c.cham(22, 150, 161, 34, 6, BLK); c.chamLine(22, 150, 161, 34, 6, LILAC);
    c.center("HOLD BOOT + SLIDE", 157, CREAM); c.center("FOR VOLUME", 169, PINK);
  }
  if (v.volume >= 0) {
    c.cham(32, 88, 141, 56, 8, BLK); c.chamLine(32, 88, 141, 56, 8, LILAC); c.chamLine(34, 90, 137, 52, 7, INDIGO);
    snprintf(b, sizeof b, "VOLUME %d", v.volume);
    c.center(b, 96, CREAM);
    if (v.bootHeld) { c.cham(52, 148, 101, 15, 4, BLK); c.chamLine(52, 148, 101, 15, 4, INDIGO); c.center("SLIDE UP DOWN", 152, PINK); }
    for (int i = 0; i < 12; ++i) c.rect(43 + i * 10, 114, 7, 20, i * 100 < v.volume * 12 ? (i > 9 ? YELLOW : i > 6 ? GREEN : MINT) : GREEND);
  }
  if (v.battery >= 0 && v.cap == 0) {                  // five small lamps, top centre
    const bool low = v.battery < 20 && !v.usb;
    for (int i = 0; i < 5; ++i) c.rect(W / 2 - 14 + i * 6, 6, 4, 2, i * 20 < v.battery ? (low ? RED : v.usb ? LILAC : INDIGO) : NAVY);
  }
}
void part(Cv& c, Part p, float v) {          // drawn in the top-left 100x60 of the canvas
  for (int y = 0; y < 60; ++y) c.hl(0, y, 100, BLK);
  char b[8];
  switch (p) {
    case Plate:
      c.rect(0, 0, 100, 60, NAVY);
      c.cham(17, 21, 66, 17, 4, MAROON); c.chamLine(17, 21, 66, 17, 4, CRIM);
      c.text(v < 0.5f ? "RHYTHM" : "TEXTURE", 50 - Cv::textW(v < 0.5f ? "RHYTHM" : "TEXTURE") / 2, 26, v < 0.5f ? YELLOW : PINKL);
      break;
    case Meter: {
      c.rect(0, 0, 100, 60, NAVY);
      c.cham(22, 16, kMeterW, 28, 3, GREEND); c.chamLine(22, 16, kMeterW, 28, 3, v > 0.9f ? MINT : GREEN);
      c.text("DRIVE", 36, 20, v > 0.9f ? WHITE : MINT);
      for (int k = 0; k < 10; ++k) c.rect(26 + k * 5, 32, 3, 7, k < int(v * 10 + 0.5f) ? (k > 7 ? YELLOW : MINT) : BLK);
      break; }
    case Knob: knob(c, 50, 30, 26, v); break;
    case Scope:
      c.rect(0, 0, 100, 60, NAVY); c.cham(8, 5, 84, 50, 10, BLK); c.chamLine(8, 5, 84, 50, 10, BLOOD); c.chamLine(10, 7, 80, 46, 9, RED);
      for (int x = 0; x < 64; ++x) { const int h = int(2 + 16 * fabsf(sn(x * 0.017f) * sn(x * 0.11f + v))); c.vl(18 + x, 30 - h, 2 * h, x < int(v * 64) ? BLOOD : RED); c.px(18 + x, 30 - h, YELLOW); c.px(18 + x, 29 + h, YELLOW); }
      break;
    case Iris: { const int r = 4 + int(22 * v); octa(c, 50, 30, 28, MAROON); octa(c, 50, 30, r, BLOOD); octa(c, 50, 30, r * 5 / 6, RED); octa(c, 50, 30, r * 2 / 3, ORANGE); octa(c, 50, 30, r / 3, YELLOW); break; }
    case Dither:
      for (int y = 0; y < 60; ++y) for (int x = 0; x < 100; ++x) c.px(x, y, x * 16 / 100.0f * (0.4f + 1.2f * v) > bayer(x, y) ? PINKH : NAVY);
      break;
    default: {
      const int z = 1 + int(v * 2.99f); snprintf(b, sizeof b, z == 3 ? "AZ" : z == 2 ? "CRUD" : "A-Z 0-9");
      c.text(b, 50 - Cv::textW(b, z) / 2, 30 - 7 * z / 2, MINT, z); }
  }
}
}  // namespace scenes

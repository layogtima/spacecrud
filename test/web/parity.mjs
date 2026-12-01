// SPDX-License-Identifier: GPL-3.0-only
// Runs the same script in site/spacecrud.wasm and natively, and compares sound and pictures.
import { readFileSync } from 'node:fs';
import { execFileSync } from 'node:child_process';
const root = new URL('../../', import.meta.url).pathname, bin = '/tmp/spacecrud_native';
execFileSync('c++', ['-std=c++17', '-O2', '-Wno-unused', '-o', bin, root + 'test/web/native.cpp', ...['engine', 'scrap', 'wavetable'].map(f => `${root}src/engine/${f}.cpp`),
  ...['gfx', 'scenes', 'control', 'view'].map(f => `${root}src/ui/${f}.cpp`)]);
const bytes = readFileSync(root + 'site/spacecrud.wasm');
let bad = 0;
for (const R of [32000, 48000, 44100]) {
  const want = execFileSync(bin, [String(R)]).toString().trim().split('\n').map(l => l.split(' ').map(Number));
  const s = new WebAssembly.Instance(new WebAssembly.Module(bytes), {}).exports; s._initialize(); s.sim_init(5, R);
  let now = 0, owed = 0; const got = [];
  const run = (sec, dn, x, y, boot, ax) => {
    let sum = 0, pk = 0, n = 0;
    for (const end = now + Math.floor(sec * 1000); now < end;) {
      now += 8; s.sim_step(now, dn, x, y, boot, 0, now % 24 == 0 ? 1 : 0, ax, 0, 1, 7);
      for (owed += R * 0.008; owed >= 128; owed -= 128) {
        s.sim_audio(128); const o = new Float32Array(s.memory.buffer, s.sim_out(), 128);
        for (const v of o) { sum += v * v; pk = Math.max(pk, Math.abs(v)); ++n; }
      }
      if (now % 32 == 0) s.sim_frame();
    }
    const f = new Uint8Array(s.memory.buffer, s.sim_frame(), 205 * 251), hist = new Array(24).fill(0); let h = 0;
    for (const p of f) { h = (Math.imul(h, 31) + p) >>> 0; ++hist[p]; }
    s.sim_get_status(); got.push([Math.sqrt(sum / n), pk, new Float64Array(s.memory.buffer, s.sim_pack(), 1)[0], h, ...hist]);
  };
  run(8, 0, 0, 0, 0, 0); run(4, 1, 100, 100, 0, 0); run(4, 0, 0, 0, 0, 0.5);
  run(0.1, 0, 0, 0, 1, 0); run(6, 0, 0, 0, 0, 0); run(0.1, 0, 0, 0, 1, 0); run(2, 0, 0, 0, 0, 0);
  for (let i = 1; i < 4; ++i) { s.sim_set(0, i); run(6, 0, 0, 0, 0, 0); }
  s.sim_set(0, 2); s.sim_set(1, 1); run(4, 0, 0, 0, 0, 0);
  for (let f = 1; f < 6; ++f) { s.sim_force(f); run(0.5, 0, 0, 0, 0, 0); }
  let same = 0;
  got.forEach((g, i) => {
    const w = want[i], db = 20 * Math.log10((g[0] + 1e-6) / (w[0] + 1e-6)); same += g[3] === w[3];
    const px = g.slice(4).reduce((a, v, j) => a + Math.abs(v - w[4 + j]), 0) / 2 / (205 * 251);
    const ok = Math.abs(db) < 0.5 && g[2] === w[2] && px < 0.02 && g[1] < 0.97 && Number.isFinite(g[0]); bad += !ok;
    console.log(ok ? 'ok  ' : 'FAIL', `${R} Hz step ${i}: rms ${g[0].toFixed(3)} (${db.toFixed(2)} dB) peak ${g[1].toFixed(3)} cap ${g[2]}, ${(px * 100).toFixed(2)}% of pixels differ in colour count`);
  });
  console.log(`     ${same}/${got.length} frames identical to the pixel`);
}
console.log(bad ? `${bad} failure(s)` : 'parity: all good'); process.exit(bad ? 1 : 0);

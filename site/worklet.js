// SPDX-License-Identifier: GPL-3.0-only
// The watch's sound engine on the browser's audio thread, and a pair of ears with a five second memory.
class SpaceCrud extends AudioWorkletProcessor {
  constructor(o) {
    super();
    const { wasm, seed } = o.processorOptions;
    const x = this.x = new WebAssembly.Instance(new WebAssembly.Module(wasm), {}).exports;
    x._initialize(); x.sim_init(seed, sampleRate);
    const b = x.memory.buffer;
    this.mic = new Float32Array(b, x.sim_mic(), 2048); this.out = new Float32Array(b, x.sim_out(), 2048);
    this.pack = new Float64Array(b, x.sim_pack(), 32); this.peaks = new Uint8Array(b, x.sim_peaks(), x.sim_info(3));
    this.tray = new Int16Array(b, x.sim_tray(), 320000);
    this.n = 0; this.take = 0;
    this.port.onmessage = ({ data }) => {
      if (data.controls) { this.pack.set(data.controls); x.sim_set_controls(); }
      if ('demo' in data) x.sim_demo(data.demo ? 1 : 0);
      if (data.tape) { const t = data.tape.subarray(0, 320000); this.tray.set(t); x.sim_feed(t.length); }
    };
  }
  process(inputs, outputs) {
    const out = outputs[0], n = out[0].length, mic = inputs[0] && inputs[0][0];
    if (mic) this.mic.set(mic); else this.mic.fill(0, 0, n);
    this.x.sim_audio(n);
    for (const ch of out) ch.set(this.out.subarray(0, n));
    if (++this.n % 10 === 0) {                      // about every 27 ms
      const k = this.x.sim_get_status(), m = { status: this.pack.slice(0, k) };
      if (this.x.sim_take_no() !== this.take) { this.take = this.x.sim_take_no(); m.peaks = this.peaks.slice(); }
      this.port.postMessage(m);
    }
    return true;
  }
}
class Ears extends AudioWorkletProcessor {
  constructor() {
    super(); this.ring = new Float32Array(Math.ceil(sampleRate * 5)); this.at = 0; this.n = 0; this.pk = 0;
    this.port.onmessage = ({ data }) => {
      if (data === 'grab') { const r = this.ring, o = new Float32Array(Math.min(this.n, r.length)); for (let i = 0, j = this.at - o.length + r.length; i < o.length; ++i, ++j) o[i] = r[j % r.length]; this.port.postMessage({ heard: o, rate: sampleRate }, [o.buffer]); }
      if (data === 'forget') { this.ring.fill(0); this.n = 0; this.pk = 0; }
    };
  }
  process(inputs) {
    const c = inputs[0] && inputs[0][0]; if (!c) return true;
    for (const v of c) { this.ring[this.at] = v; this.at = (this.at + 1) % this.ring.length; ++this.n; this.pk = Math.max(this.pk, Math.abs(v)); }
    if (this.n % 2048 < c.length) { this.port.postMessage({ level: this.pk }); this.pk = 0; }
    return true;
  }
}
registerProcessor('spacecrud', SpaceCrud); registerProcessor('ears', Ears);

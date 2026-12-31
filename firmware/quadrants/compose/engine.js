/* runs the three engines: in the audio thread for what you hear, and in a worker of its own for the load. Shared by both, so it knows neither */
class Composer {
  constructor(mod, rate) { this.w = new WebAssembly.Instance(mod, {}).exports; this.w.cx_init(); this.rate = rate; this.on = false; this.g = 0; this.at = 0; this.k = 480; this.pos = 0; this.seen = 0; this.a = [0, 0, 0, 0]; this.b = [0, 0, 0, 0]; this.step = 48000 / rate; }
  set(v) { for (const [i, x] of v) this.w.cx_set(i, x); }
  start() { this.w.cx_apply(); this.w.cx_start(); this.seen = this.w.cx_logn(); this.k = 480; this.pos = 0; this.a.fill(0); this.b.fill(0); this.on = true; }
  stop() { this.on = false; }
  tick() { const o = this.w.cx_tick(); return new Float32Array(this.w.memory.buffer, o, 960); }
  /* the notes since last time: line, note or drum, how hard, its tick */
  notes() { const n = this.w.cx_logn(), p = this.w.cx_log(), a = new Float32Array(this.w.memory.buffer, p, 1024), o = []; for (let i = Math.max(this.seen, n - 256); i < n; i++) o.push(...a.subarray(4 * (i & 255), 4 * (i & 255) + 4)); this.seen = n; return o; }
  state() { return Array.from(new Float32Array(this.w.memory.buffer, this.w.cx_state(), 38)); }
  /* what is heard: 48 kHz from the engines, at whatever rate the device has */
  fill(L, R) {
    const n = L.length, to = this.on ? 1 : 0, dg = 1 / (0.03 * this.rate);
    if (!this.on && this.g <= 0) { L.fill(0); R.fill(0); return false; }
    for (let i = 0; i < n; i++) {
      this.pos += this.step;
      while (this.pos >= 1) { this.pos -= 1; if (this.k >= 480) { this.f = this.tick(); this.k = 0; } const a = this.a, b = this.b; a[0] = a[1]; a[1] = a[2]; a[2] = a[3]; a[3] = this.f[2 * this.k]; b[0] = b[1]; b[1] = b[2]; b[2] = b[3]; b[3] = this.f[2 * this.k++ + 1]; }
      const g = this.g += Math.max(-dg, Math.min(dg, to - this.g)), x = this.step === 1 ? 0 : this.pos, h = (p) => { const c1 = 0.5 * (p[2] - p[0]), c2 = p[0] - 2.5 * p[1] + 2 * p[2] - 0.5 * p[3], c3 = 0.5 * (p[3] - p[0]) + 1.5 * (p[1] - p[2]); return ((c3 * x + c2) * x + c1) * x + p[1]; };
      L[i] = h(this.a) * g; R[i] = h(this.b) * g;
    }
    return true;
  }
}
/* the load of a piece from its start: what each half second takes, line by line. Runs many times quicker than it plays */
const weigh = (mod, set, secs, post, live) => {
  const c = new Composer(mod, 48000), w = c.w; c.set(set); c.start(); const half = []; let top = 0, acc = 0, t = 0; const n = secs * 100;
  const go = () => {
    if (!live()) return; const t0 = Date.now();
    while (t < n && Date.now() - t0 < 40) { w.cx_tick(); const x = w.cx_now(); acc += x; if (x > top) top = x; if (++t % 50 === 0) { half.push(+(acc / 50).toFixed(2)); acc = 0; } }
    const parts = Array.from({ length: 10 }, (_, l) => +w.cx_cost(3 + l).toFixed(2)); post({ half: half.slice(), top, avg: w.cx_cost(0), space: w.cx_cost(2), parts, got: parts.map((_, l) => w.cx_got(l)), done: t >= n });
    if (t < n) setTimeout(go, 0);
  };
  go();
};
if (typeof module !== "undefined") module.exports = { Composer, weigh };

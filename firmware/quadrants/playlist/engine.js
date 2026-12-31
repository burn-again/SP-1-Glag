/* The three benches behind one door, and the crossing from one piece to the next. Runs in an AudioWorklet, and in node for the checks (test.js) */
class BenchCore {
  constructor(o) { const w = this.w = new WebAssembly.Instance(o.wasm, {}).exports; w.lab_seed(11); w.lab_init(); const F = (p) => new Float32Array(w.memory.buffer, p, 48); this.L = F(w.lab_l()); this.R = F(w.lab_r()); this.st = 24000 / o.rate; this.h = new Float32Array(8); }
  go(p) { const w = this.w; w.lab_seed(11); w.lab_load(p.rig); const root = (p.tr || 0) + ((p.sets.find((s) => s[0] === 113) || [0, w.lab_get(113)])[1]); for (const [i, v] of p.sets) { w.lab_set(i, i === 113 ? root : v); w.lab_apply(); } if (p.tr) { w.lab_set(113, root); w.lab_apply(); } this.k = 48; this.p = 0; this.g = 0; this.h.fill(0); }
  run(a, b) {
    const h = this.h, L = this.L, R = this.R;
    for (let i = 0; i < a.length; i++) {
      this.p += this.st; this.g += (1 - this.g) * 0.002;
      while (this.p >= 1) { this.p -= 1; if (this.k >= 48) { this.w.lab_run(); this.k = 0; } h[0] = h[1]; h[1] = h[2]; h[2] = h[3]; h[3] = L[this.k]; h[4] = h[5]; h[5] = h[6]; h[6] = h[7]; h[7] = R[this.k++]; }
      const x = this.p;
      let c = (h[2] - h[0]) * 0.5, v = h[1] - h[2], w = c + v, e = w + v + (h[3] - h[1]) * 0.5; a[i] = ((((e * x) - (w + e)) * x + c) * x + h[1]) * this.g;
      c = (h[6] - h[4]) * 0.5; v = h[5] - h[6]; w = c + v; e = w + v + (h[7] - h[5]) * 0.5; b[i] = ((((e * x) - (w + e)) * x + c) * x + h[5]) * this.g;
    }
  }
}
/* One piece on its own engine. load() is a generator: a dark half has to be played down to first, a little per block */
class Voice {
  constructor(mods, rate) {
    this.m = mods; this.rate = rate; this.e = {}; this.p = null; this.ready = false; this.job = null; this.at = new Float32Array(4); this.L = new Float32Array(128); this.R = new Float32Array(128);
    this.n = Math.round(12 * rate); this.rl = new Float32Array(this.n); this.rr = new Float32Array(this.n); this.hop = Math.round(rate / 20); this.en = new Float32Array(240);
  }
  begin(p, id, lead) { this.p = p; this.lead = lead || p.pre || 0; this.id = id; this.ready = false; this.job = this.load(p); }
  /* a slice of the work; true when there is no more */
  work() { if (this.job && this.job.next().done) { this.job = null; this.ready = true; } return this.ready; }
  *load(p) {
    this.w = this.wn = 0; this.acc = 0; this.stop = p.stop; this.at.set(p.f); this.en.fill(0);
    if (p.k === "A") {
      if (!this.e.A) { this.e.A = new QDCore({ wasm: this.m.a, rate: this.rate, vol: 1, first: [] }); yield; }
      const e = this.e.A, w = e.w; e.n = e.pos = e.r = e.since = e.skip = 0; e.f.fill(0);
      if (p.tune) e.cmd({ t: "tune", a: p.tune });
      if (parseInt(p.code, 2) < 16) this.keyA(w, parseInt(p.code, 2), p.tr || 0);
      w.qw_init(p.seed); w.qw_lean(1); this.sliders(); w.qw_wake(p.seed); w.qw_rock(p.stop); yield;
      if (p.dark) { for (let i = 0; i < 26; i++) { w.qw_skip(100); yield; } for (let i = 0; i < 1200 && e.st()[84] !== 3; i++) { w.qw_skip(100); yield; } for (let i = 0; i < 3; i++) { w.qw_skip(100); yield; } }
      /* the way down to noir stays unheard: played, since its band has a clock of its own, a few blocks at a time */
      if (p.noir && p.stop < 0) for (let i = 0, z = (p.stop === -3 ? 18 : 60) * this.rate / 128; i < z && w.qw_noir() !== 3; i++) { e.run(this.L, this.R); if (i % 8 === 7) yield; }
      w.qw_log_take(); e.g = 0;
    } else if (p.k === "C") {
      if (!this.e.C) { this.e.C = new TCore({ top: 9, l: this.m.l, q: this.m.q, rate: this.rate, vol: 1, first: [] }); yield; }
      const e = this.e.C; e.n = e.pos = e.r = e.since = 0; e.f.fill(0); e.lk = 0; e.fv = null; const oc = this.keyC(e.l, p.go.h, p.tr || 0), go = { ...p.go, at: this.lead || p.go.at }; if (oc) go.a = go.a.map((x, i) => i < 8 ? { ...x, f: x.f.map((v, k) => k === 4 ? v + oc : v) } : x); e.cmd(go); while (e.skip) { e.run(this.L, this.R); yield; }
    } else { if (!this.e.B) { this.e.B = new BenchCore({ wasm: this.m.b, rate: this.rate }); yield; } this.e.B.go(p); }
  }
  /* p.tr: the whole piece up or down by so many semitones, by its entry in the instrument's own table of keys (the Sound bench has a setting for it) */
  keyA(w, h, tr) { if (!this.ka) { const u = new Uint32Array(w.memory.buffer), n = w.qw_harbor(0, 0), s = w.qw_harbor(0, 1); let i = 0; while (i < u.length && !(u[i] === n && u[i + 1] === s)) i++; this.ka = { at: i * 4, by: {} }; }
    const b = new Uint8Array(w.memory.buffer), step = this.ks || (this.ks = (() => { const u = new Uint32Array(w.memory.buffer), n = w.qw_harbor(1, 0); let i = this.ka.at / 4 + 1; while (u[i] !== n) i++; return i * 4 - this.ka.at; })()), at = this.ka.at + h * step + 8;
    if (this.ka.by[h] === undefined) this.ka.by[h] = b[at]; b[at] = (this.ka.by[h] + tr + 12) % 12; }
  keyC(l, h, tr) { const b = new Uint8Array(l.memory.buffer), T = [2, 0, 4, 6, 4, 9, 5, 8, 1, 10, 6, 11, 7, 4, 3, 1]; if (!this.kc) { let i = 0; while (!T.every((x, k) => b[i + k] === x)) i++; this.kc = i; }
    b[this.kc + h] = (T[h] + tr + 12) % 12; const was = (T[h] + 3) % 12; return Math.round((was + tr - (was + tr + 12) % 12) / 12); }      /* (v23 keeps a key between A and G sharp: the octaves that takes away) */
  /* a slider stops just short of its other end: with all four at another harbor, that one would come in */
  aim(i) { const v = this.at[i]; return this.p.k === "B" ? v : this.p.f[i] > 0.5 ? Math.max(v, 0.05) : Math.min(v, 0.95); }
  sliders() { const k = this.p.k, e = this.e[k]; if (k === "A") for (let i = 0; i < 4; i++) e.w.qw_fader(i, this.aim(i)); else if (k === "C") e.fv = [0, 1, 2, 3].map((i) => this.aim(i)); else for (let i = 0; i < 4; i++) e.w.lab_set(121 + i, this.aim(i)); }
  rock(v) { this.stop = v; const k = this.p.k, e = this.e[k]; if (k === "A") e.w.qw_rock(v); else if (k === "C") e.cmd({ t: "rock", v }); else e.w.lab_set(125, v); }
  /* what it plays, at the level all pieces share, and its last twelve seconds for the glue */
  run() {
    const L = this.L, R = this.R, g = this.p.g; this.e[this.p.k].run(L, R);
    for (let i = 0; i < 128; i++) {
      const x = L[i] *= g, y = R[i] *= g; this.rl[this.w] = x; this.rr[this.w] = y; this.acc += x * x + y * y;
      if (++this.w % this.hop === 0) { this.en[Math.floor((this.w - 1) / this.hop) % 240] = this.acc / (2 * this.hop); this.acc = 0; }
      if (this.w >= this.n) this.w = 0; if (this.wn < this.n) this.wn++;
    }
  }
  /* where the fullest `sec` seconds of them begin, and how loud it has been on the whole */
  best(sec) {
    const c = Math.floor(this.wn / this.hop), n = Math.min(c, Math.round(sec * 20)), last = Math.floor(this.w / this.hop) - 1, E = this.en; let sum = 0, all = 0, top = -1, at = 0;
    for (let i = 0; i < c; i++) { const v = E[(last - i + 480) % 240]; all += v; sum += v; if (i >= n) sum -= E[(last - i + n + 480) % 240]; if (i >= n - 1 && sum > top) { top = sum; at = last - i; } }
    return { at: ((at + 480) % 240) * this.hop, len: n * this.hop, rms: Math.sqrt(all / Math.max(1, c)) };
  }
}
const S01 = (x, a, b) => { const t = x <= a ? 0 : x >= b ? 1 : (x - a) / (b - a); return t * t * (3 - 2 * t); }, geo = (a, b, t) => a * Math.pow(b / a, t);
const GLUES = ["swell", "freeze", "grains", "below", "slice", "back", "gaps", "turns"];
/* The glue: one echo, one room and a handful of grains, set up in eight ways. It lives on what the old piece has just played */
class Glue {
  constructor(rate) {
    this.sr = rate; const F = Float32Array, s = rate / 48000;
    this.N = [1487, 1777, 2131, 2467, 2903, 3323, 3727, 4177].map((n) => Math.round(n * s)); this.D = this.N.map((n) => new F(n)); this.di = new Int32Array(8); this.lp = new F(8); this.o = new F(8);
    this.en = Math.round(2 * rate); this.el = new F(this.en); this.er = new F(this.en); this.ei = 0; this.z = new F(6);
    this.G = Array.from({ length: 14 }, () => ({ on: 0, i: 0, n: 1, pos: 0, r: 1, l: 0, rr: 0, back: 0 })); this.c = {}; this.wl = this.wr = 0; this.on = false;
  }
  start(kind, old, neu, x, opt) {
    this.kind = kind; this.old = old; this.x = x; this.t = 0; for (const d of this.D) d.fill(0); this.lp.fill(0); this.el.fill(0); this.er.fill(0); this.z.fill(0); this.lim = 1; for (const g of this.G) g.on = 0;
    const b = old.best(3); this.at = b.at; this.len = Math.max(b.len, Math.round(this.sr * 0.3)); this.want = Math.max(0.01, Math.min(0.12, b.rms)); this.pw = this.want * this.want; this.gm = 1;
    this.beat = 60 / old.p.bpm; while (this.beat > 0.95) this.beat /= 2; while (this.beat < 0.42) this.beat *= 2;
    this.dt = Math.round(Math.min(0.72, Math.max(0.27, this.beat * 0.75)) * this.sr);
    let k = (((neu.p.root - old.p.root) % 12) + 12) % 12; this.shift = k > 6 ? k - 12 : k; this.due = 0; this.k = 0; this.live = 0; this.gate = 1; this.step = -1; this.win = -1; this.thr = 0; this.tg = 0; this.on = true;
    /* the loudest moment of those seconds, for the slice: a little before it */
    let top = 0, n = old.n, a = this.at, s = 0; const w = Math.round(this.sr * 0.01); for (let i = 0; i + w < this.len; i += w) { let e = 0; for (let j = 0; j < w; j += 4) { const v = old.rl[(a + i + j) % n]; e += v * v; } if (e - s * 1.5 > top) { top = e - s * 1.5; this.hit = i; } s = e; }
    this.hit = (this.at + Math.max(0, (this.hit || 0) - w)) % n;
  }
  grain(pos, sec, r, amp, pan, back, shape = 0) { const g = this.G.find((q) => !q.on) || this.G[0]; g.on = 1; g.i = 0; g.n = Math.round(sec * this.sr); g.pos = pos; g.r = r; g.l = amp * Math.cos((pan + 1) * Math.PI / 4) * 1.414; g.rr = amp * Math.sin((pan + 1) * Math.PI / 4) * 1.414; g.back = back; g.shape = shape; }
  /* where everything stands at p, 0 to 1: once per block */
  plan(p, dt) {
    const c = this.c, k = this.kind, sr = this.sr, R = Math.random, late = this.t, key = p > 0.5 ? Math.pow(2, this.shift / 12) : 1;
    c.old = 1 - S01(p, 0.2, 0.56); c.neu = S01(p, 0.36, 0.92); c.olp = geo(18000, 900, S01(p, 0.14, 0.56)); c.nlp = geo(600, 18000, S01(p, 0.38, 0.86));
    c.wet = S01(p, 0.03, 0.28) * (1 - S01(p, 0.7, 0.98)); c.es = c.ge = 0; c.fb = 0.5; c.elp = 2200; c.ew = 0; c.vs = c.gv = c.ev = 0; c.dec = 0.9; c.vw = 0; c.gd = 0; c.gate = 1; c.thr = 0;
    /* an old piece that happens to be silent just now still gives the echo or the room something: its own last seconds */
    if ((k === "swell" || k === "freeze" || k === "gaps") && p > 0.03 && p < 0.42 && late >= this.due && this.live < this.want * 0.35) { this.due = late + 1.1; this.grain(this.at + R() * this.len * 0.4, 2.2, 1, 1, R() - 0.5, 0); }
    if (k === "swell") { c.es = c.ge = 0.9 * S01(p, 0.03, 0.25) * (1 - S01(p, 0.5, 0.6)); c.fb = 0.55 + 0.4 * S01(p, 0.1, 0.45) - 0.45 * S01(p, 0.74, 0.95); c.elp = geo(3400, 1300, S01(p, 0.2, 0.75)); c.ew = 1; c.ev = 0.3; c.vw = 0.8; }
    else if (k === "freeze") { c.vs = c.gv = S01(p, 0.03, 0.12) * (1 - S01(p, 0.3, 0.36)); c.dec = p < 0.33 ? 0.94 : p < 0.7 ? 0.9996 : 0.96; c.vw = 1; }
    else if (k === "grains") { if (late >= this.due && p < 0.86) { const thick = S01(p, 0.06, 0.3) * (1 - 0.7 * S01(p, 0.6, 0.86)), n = this.len, half = R() < 0.25 + 0.3 * p; this.due = late + (0.05 + 0.09 * R()) / (0.35 + 0.65 * thick); this.grain(this.at + R() * n * 0.9, 0.14 + 0.34 * R(), (half ? 0.5 : 1) * key, 0.5 + 0.3 * R(), R() * 1.4 - 0.7, R() < 0.2 ? 1 : 0); } c.gd = 1; c.gv = 0.5; c.vw = 0.8; c.dec = 0.95; }
    else if (k === "below") { if (late >= this.due && p < 0.84) { this.due = late + 0.24; this.k++; const span = (late * 0.25 * sr) % Math.max(1, this.len * 0.8); this.grain(this.at + span + R() * 0.02 * sr, 1.25, 0.5 * key, 0.42, this.k & 1 ? 0.5 : -0.5, 0); } c.gd = 1; c.gv = 0.45; c.vw = 0.7; c.dec = 0.95; }
    else if (k === "slice") { const T = [0, 1, 2, 3.5, 5, 7, 9.5, 12.5, 16, 20, 24, 28, 32]; if (this.k < T.length && p > 0.06 && p < 0.84) { if (this.k === 0) this.t0 = late; if (late >= this.t0 + T[this.k] * this.beat) { this.grain(this.hit, Math.min(0.85, this.beat * 0.98), key, 0.95 * Math.pow(0.93, this.k), this.k & 1 ? 0.25 : -0.25, 0, 1); this.k++; } } c.gd = 1; c.ge = 0.4; c.ew = 0.7; c.fb = 0.55; c.elp = geo(3000, 1000, S01(p, 0.1, 0.7)); c.gv = 0.25 + 0.3 * p; c.vw = 0.7; c.dec = 0.94; }
    else if (k === "back") { const W = [0.05, 0.22, 0.4]; if (this.k < 3 && p >= W[this.k]) { const sec = Math.min(3.4, 0.19 * this.x); this.grain(this.at + Math.min(this.len, sec * sr) + this.k * 0.1 * sr, sec, this.k === 2 ? key : 1, 1.2, [-0.35, 0.35, 0][this.k], 1, 2); this.k++; } c.gd = 1; c.gv = 0.55; c.vw = 0.9; c.dec = 0.957; c.ge = 0.2; c.ew = 0.5; c.fb = 0.5; }
    else if (k === "gaps") { const st = Math.floor(late / (this.beat / 2)); if (st !== this.step) { this.step = st; const open = 1 - 0.9 * S01(p, 0.06, 0.6), n = Math.max(1, Math.round(open * 8)); this.gate = ((st % 8) * n) % 8 < n ? 1 : 0; } c.gate = this.gate; c.old = 1 - S01(p, 0.4, 0.62); c.olp = geo(18000, 1400, S01(p, 0.2, 0.62)); c.es = c.ge = 0.55 * (1 - S01(p, 0.55, 0.64)); c.fb = 0.5 + 0.42 * S01(p, 0.2, 0.55) - 0.4 * S01(p, 0.74, 0.95); c.elp = 1600; c.ew = 1; c.ev = 0.35; c.vw = 0.8; }
    else if (k === "turns") { const T = [0.2, 0.3, 0.42, 0.52, 0.62, 0.72], w = T.filter((x) => p >= x).length; if (w !== this.win) { this.win = w; } const mine = w % 2 === 0 && w < 6 ? 1 : 0; c.gate = mine; c.old = 1 - 0.45 * S01(p, 0.2, 0.62); c.olp = geo(18000, 1800, S01(p, 0.2, 0.62)); c.neu = (w >= 5 ? 1 : w % 2 ? 1 : 0) * (0.45 + 0.55 * S01(p, 0.3, 0.8)); c.nlp = geo(900, 18000, S01(p, 0.3, 0.8)); c.es = mine * 0.45; c.fb = 0.55; c.ew = 0.9; c.elp = 1500; c.ev = 0.35; c.vw = 0.7; c.quick = 1; }
    if (k !== "turns") c.quick = 0; this.t += dt;
  }
  /* adds itself to outL and outR; oL, oR: the old piece as it plays */
  run(oL, oR, outL, outR) {
    const c = this.c, o = this.old, n = o.n, N = this.N, D = this.D, di = this.di, lp = this.lp, X = this.o, z = this.z, sr = this.sr, a = 1 - Math.exp(-6.2832 * c.elp / sr), hp = 1 - Math.exp(-6.2832 * 150 / sr), damp = c.dec > 0.99 ? 0.995 : 0.55, up = (v, t, s) => v + (t - v) * s; let e = 0, v0 = 0; for (let i = 0; i < oL.length; i += 4) v0 += oL[i] * oL[i] + oR[i] * oR[i]; this.lp2 = (this.lp2 || 0) * 0.994 + v0 / oL.length * 2 * 0.006; this.live = Math.sqrt(this.lp2);
    for (let i = 0; i < oL.length; i++) {
      let gl = 0, gr = 0;
      for (const g of this.G) if (g.on) {
        const u = g.i / g.n, w = g.shape === 1 ? Math.min(1, g.i / (0.006 * sr), (g.n - g.i) / (0.09 * sr)) : g.shape === 2 ? u * u * Math.min(1, (g.n - g.i) / (0.06 * sr)) : 0.5 - 0.5 * Math.cos(6.2832 * u);
        let q = (g.back ? g.pos - g.i * g.r : g.pos + g.i * g.r) % n; if (q < 0) q += n; const k = Math.floor(q), x = q - k, m = k + 1 < n ? k + 1 : 0;
        gl += (o.rl[k] + (o.rl[m] - o.rl[k]) * x) * w * g.l; gr += (o.rr[k] + (o.rr[m] - o.rr[k]) * x) * w * g.rr; if (++g.i >= g.n) g.on = 0;
      }
      /* the echo: from side to side, darker and thinner each time */
      let j = this.ei - this.dt; if (j < 0) j += this.en; const dl = this.el[j], dr = this.er[j];
      this.ces = up(this.ces || 0, c.es, 0.002); this.cfb = up(this.cfb || 0, c.fb, 0.0005);
      z[0] += (dl - z[0]) * a; z[1] += (dr - z[1]) * a; z[2] += (z[0] - z[2]) * hp; z[3] += (z[1] - z[3]) * hp; const fl = z[0] - z[2], fr = z[1] - z[3];
      const il = oL[i] * this.ces + gl * c.ge, ir = oR[i] * this.ces + gr * c.ge; this.el[this.ei] = Math.tanh(ir * 0.7 + il * 0.3 + fr * this.cfb); this.er[this.ei] = Math.tanh(il * 0.7 + ir * 0.3 + fl * this.cfb); if (++this.ei >= this.en) this.ei = 0;
      /* the room: eight lines, each into all */
      this.cvs = up(this.cvs || 0, c.vs, 0.002); this.cdec = up(this.cdec || 0.9, c.dec, 0.001);
      const vl = oL[i] * this.cvs + gl * c.gv + fl * c.ev, vr = oR[i] * this.cvs + gr * c.gv + fr * c.ev; let sum = 0; for (let k = 0; k < 8; k++) { const v = D[k][di[k]]; lp[k] += (v - lp[k]) * damp; X[k] = lp[k]; sum += X[k]; } sum *= 0.25;
      for (let k = 0; k < 8; k++) { D[k][di[k]] = (X[k] - sum) * this.cdec + (k & 1 ? vr : vl) * 0.5; if (++di[k] >= N[k]) di[k] = 0; }
      const rl = (X[0] - X[2] + X[4] - X[6]) * 0.5, rr = (X[1] - X[3] + X[5] - X[7]) * 0.5;
      let y = gl * c.gd + fl * c.ew + rl * c.vw, q = gr * c.gd + fr * c.ew + rr * c.vw; e += y * y + q * q; this.gw = up(this.gw || 0, c.wet, 0.001); const g = this.gw * this.gm; outL[i] += y * g; outR[i] += q * g;
    }
    /* about as loud as the old piece was, whatever the glue is made of */
    this.pw += (e / (2 * oL.length) - this.pw) * 0.006; const t = Math.min(4.5, Math.max(0.25, this.want * (0.8 - 0.35 * c.old) / Math.sqrt(this.pw + 1e-9))); this.gm += (t - this.gm) * 0.01;
  }
}
class Player {
  constructor(o) {
    this.sr = o.rate; this.post = o.post || (() => {}); this.v = [new Voice(o.mods, o.rate), new Voice(o.mods, o.rate)]; this.c = 0; this.glue = new Glue(o.rate); this.on = false; this.g = 0; this.t = 0; this.len = 120; this.x = 16; this.xt = -1; this.xl = 16;
    this.has = false; this.kind = "swell"; this.now = false; this.first = null; const F = Float32Array; this.a = new F(128); this.b = new F(128); this.z = new F(8); this.go = 1; this.gn = 0; this.q = [0, 0, 0]; this.s = new F(4); this.cnt = 0; this.lv = 0; this.la = Math.round(0.003 * o.rate); this.dl = new F(this.la); this.dr = new F(this.la); this.dp = 0; this.pk = 0; this.lg = 1; this.hold = 0;
  }
  cmd(m) {
    const V = this.v, cur = V[this.c], nx = V[1 - this.c];
    if (m.t === "start") { this.first = m; this.now = this.has = false; this.wait = null; }                    /* from silence: this piece, from its beginning */
    else if (m.t === "next") { this.kind = m.glue; if (this.xt < 0 && !this.first) { this.has = true; nx.begin(m.p, m.id, m.p.lead); } else this.wait = m; }
    else if (m.t === "nonext") { this.has = false; this.wait = null; }
    else if (m.t === "cross") { if ((this.has || this.wait) && this.xt < 0) { this.now = true; this.nx = m.x; } else if (this.wait) this.wait.now = m.x; }
    else if (m.t === "on") this.on = m.v; else if (m.t === "len") this.len = m.v; else if (m.t === "x") this.x = m.v; else if (m.t === "glue") { if (this.xt < 0) this.kind = m.v; else if (this.wait) this.wait.glue = m.v; }
    else if (m.t === "rock") { if (cur.ready) cur.rock(m.v); } else if (m.t === "f") { if (cur.ready && this.xt < 0) { cur.at[m.i] = m.v; cur.sliders(); this.s[m.i] = m.v; } }
  }
  say(x) { this.post(x); }
  /* the four sliders on their way: one after the other, in an order of their own; one that stays where it is goes out to the middle and comes back */
  route() {
    const A = this.v[this.c], B = this.v[1 - this.c], o = [0, 1, 2, 3]; for (let i = 3; i > 0; i--) { const j = Math.floor(Math.random() * (i + 1)); [o[i], o[j]] = [o[j], o[i]]; }
    this.r = o.map((_, i) => { const k = o.indexOf(i), a = A.at[i], b = B.p.f[i], near = Math.abs(a - b) < 0.3; return { a, b, s: 0.03 + 0.13 * k + 0.05 * Math.random(), w: 0.4 + 0.1 * Math.random(), out: near ? (a > 0.5 ? -1 : 1) * (0.32 + 0.25 * Math.random()) : 0, ph: 6.2832 * Math.random(), hz: 0.12 + 0.2 * Math.random() }; });
  }
  /* the piece that is coming keeps its sliders at home, except on the Sound bench: leaving a harbor and coming back to it deals its notes anew, and it is wanted as it was tuned */
  move(p, t) {
    const A = this.v[this.c], B = this.v[1 - this.c];
    for (let i = 0; i < 4; i++) {
      const r = this.r[i], u = S01(p, r.s, r.s + r.w), mid = 4 * u * (1 - u), v = Math.min(1, Math.max(0, r.a + (r.b - r.a) * u + (r.out + 0.07 * Math.sin(r.ph + 6.2832 * r.hz * t)) * mid)); this.s[i] = v; A.at[i] = v; if (B.p.k === "B") B.at[i] = B.p.f[i] + (v - B.p.f[i]) * 0.6;
    }
    if (p < 0.7) A.sliders(); if (p > 0.36 && B.p.k === "B") B.sliders();
  }
  process(L, R) {
    const n = 128, V = this.v; L.fill(0); R.fill(0);
    if (this.first) {
      if (this.g > 0.001) this.fade(0, 0.006); else { const m = this.first; this.first = null; this.xt = -1; this.glue.on = false; this.has = false; V[this.c].begin(m.p, m.id); this.t = 0; this.lone = true; }
    } else this.fade(this.on && V[this.c].ready ? 1 : 0, this.on ? (this.lone ? 0.0016 : 0.008) : 0.02);
    const cur = V[this.c], nx = V[1 - this.c];
    if (!cur.ready) { if (cur.job) { for (let i = 0; i < 6 && !cur.work(); i++); if (cur.ready) { this.s.set(cur.p.f); this.say({ e: "in", id: cur.id }); if (this.wait) { const m = this.wait; this.wait = null; this.cmd(m); } } } this.tell(); return; }
    if (this.has && !nx.ready) nx.work();
    if (this.g < 1e-4 && !this.on) { this.tell(); return; }
    if (this.g > 0.98) this.lone = false;
    if (this.xt < 0) {
      this.t += n / this.sr;
      if (this.has && nx.ready && (this.now || this.t >= this.len)) { this.xl = this.now && this.nx ? this.nx : this.x; this.now = false; this.xt = 0; this.route(); this.glue.start(this.kind, cur, nx, this.xl); this.say({ e: "cross", id: nx.id, glue: this.kind, x: this.xl }); }
    }
    if (this.xt < 0) { cur.run(); L.set(cur.L); R.set(cur.R); this.go = 1; this.gn = 0; }
    else {
      const p = this.xt / this.xl, G = this.glue, z = this.z, a = this.a, b = this.b; if (++this.cnt % 4 === 0) this.move(p, this.xt);
      G.plan(p, n / this.sr); const c = G.c, oa = 1 - Math.exp(-6.2832 * c.olp / this.sr), na = 1 - Math.exp(-6.2832 * c.nlp / this.sr), sp = c.quick ? 0.0004 : 0.002, og = c.old * c.gate, ng = c.neu, m0 = 1 - S01(p, 0, 0.05), m1 = S01(p, 0.92, 0.99);
      if (p < 0.65) cur.run(); else { cur.L.fill(0); cur.R.fill(0); } if (p > 0.3) nx.run(); else { nx.L.fill(0); nx.R.fill(0); }
      for (let i = 0; i < n; i++) {
        this.go += (og - this.go) * (c.gate < 1 || this.kind === "gaps" ? 0.0035 : sp); this.gn += (ng - this.gn) * sp;
        z[0] += (cur.L[i] - z[0]) * oa; z[1] += (cur.R[i] - z[1]) * oa; z[2] += (nx.L[i] - z[2]) * na; z[3] += (nx.R[i] - z[3]) * na; z[4] += (z[2] - z[4]) * na; z[5] += (z[3] - z[5]) * na;
        a[i] = (z[0] + (cur.L[i] - z[0]) * m0) * this.go; b[i] = (z[1] + (cur.R[i] - z[1]) * m0) * this.go; L[i] = a[i] + (z[4] + (nx.L[i] - z[4]) * m1) * this.gn; R[i] = b[i] + (z[5] + (nx.R[i] - z[5]) * m1) * this.gn;
      }
      if (this.kind !== "gaps" && this.kind !== "turns") { a.set(cur.L); b.set(cur.R); }
      G.run(a, b, L, R); this.xt += n / this.sr;
      if (this.xt >= this.xl) { this.c = 1 - this.c; this.xt = -1; this.t = 0; G.on = false; nx.at.set(nx.p.f); if (nx.p.k === "B") nx.sliders(); this.s.set(nx.p.f); this.has = false; this.say({ e: "in", id: nx.id }); if (this.wait) { const m = this.wait; this.wait = null; this.cmd(m); if (m.now) { this.now = true; this.nx = m.now; } } }
    }
    this.out(L, R); this.tell();
  }
  fade(to, k) { this.gt = to; this.gk = k; this.g += (to - this.g) * Math.min(1, k * 3); }
  /* the way out: the page's own volume ramp, then a limiter that looks 3 ms ahead */
  out(L, R) {
    let e = 0; const g0 = this.gl === undefined ? this.g : this.gl, d = (this.g - g0) / 128; this.gl = this.g;
    for (let i = 0; i < 128; i++) {
      const g = g0 + d * i, x = L[i] * g, y = R[i] * g, p = Math.max(Math.abs(x), Math.abs(y)); if (p >= this.pk) { this.pk = p; this.hold = this.la * 2; } else if (this.hold > 0) this.hold--; else this.pk *= 0.9997;
      const t = this.pk > 0.86 ? 0.86 / this.pk : 1; this.lg += (t - this.lg) * (t < this.lg ? 0.03 : 0.0005); const u = this.dl[this.dp] * this.lg, w = this.dr[this.dp] * this.lg; this.dl[this.dp] = x; this.dr[this.dp] = y; if (++this.dp >= this.la) this.dp = 0;
      L[i] = u > 0.97 ? 0.97 : u < -0.97 ? -0.97 : u; R[i] = w > 0.97 ? 0.97 : w < -0.97 ? -0.97 : w; e += L[i] * L[i] + R[i] * R[i];
    }
    this.lv += (e / 256 - this.lv) * 0.03;
  }
  tell() { if ((this.tk = (this.tk || 0) + 128) >= this.sr / 24) { this.tk = 0; this.say({ s: Array.from(this.s), t: this.t, p: this.xt < 0 ? -1 : this.xt / this.xl, lv: Math.sqrt(this.lv), ok: this.has && V01(this.v[1 - this.c]) }); } }
}
const V01 = (v) => v.ready;

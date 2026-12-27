/* v23 and, beside it, whoever plays the parts it has let go. In an AudioWorklet where there is one, on the page where not; and for the checks (t/core.js) */
class TCore {
  constructor(o) {
    const up = (b) => new WebAssembly.Instance(new WebAssembly.Module(b), {}).exports, l = this.l = up(o.l), q = this.q = up(o.q), F = Float32Array;
    this.lm = (p, n) => new F(l.memory.buffer, p, n); this.qm = (p, n) => new F(q.memory.buffer, p, n);
    q.lq_init(7); l.lc_look(1);
    this.lev = this.lm(l.lc_ev(), 256 * 9); this.lctl = this.lm(l.lc_ctl(), 160); this.lsp = this.lm(l.lc_space(), 6);
    this.qev = this.qm(q.lq_ev(), 256 * 9); this.qctl = this.qm(q.lq_ctl(), 160); this.qsp = this.qm(q.lq_space(), 6); this.qles = this.qm(q.lq_les(), 48); this.qheard = this.qm(q.lq_heard(), 960);
    this.ratio = 48000 / o.rate; this.f = new F(16384); this.skip = this.r = this.n = this.pos = this.since = this.tail = this.time = this.lk = 0; this.g = 0; this.vol = o.vol; this.on = 0; this.h = 0; this.ev = [];
    this.in = Array(17).fill(-1); this.held = []; this.last = {}; this.chord = null; this.add = []; this.nid = 0;
    for (const m of o.first) this.cmd(m);
  }
  cmd(m) {
    const l = this.l, q = this.q;
    if (m.t === "vol") this.vol = m.v;
    else if (m.t === "rock") l.lw_time_set(Math.pow(2, m.v));
    else if (m.t === "set") this.set(m);
    else if (m.t === "hear") this.hear(m);
    else if (m.t === "go") {              /* a harbor from its beginning, or (at) from some seconds in: played up to there without a sound, as fast as it goes */
      this.h = m.h; this.set(m, true);
      this.parts(m);
      l.lw_time_set(Math.pow(2, m.k)); l.lc_init(m.seed); q.lq_world(2, m.h === 1 ? 1 : 0); q.lq_init(m.seed);
      this.time = 0; this.g = 0; this.ev = []; this.tail = 0; this.held = []; this.last = {}; this.chord = null; this.add = [];
      this.skip = Math.round((m.at || 0) * 100); l.lc_quiet(this.skip ? 1 : 0); if (this.skip) { this.n = this.pos = 0; }
    }
  }
  /* there: whatever is held at that moment goes on */
  arrive() { const l = this.l, t = this.time; l.lc_quiet(0); this.goOn(0); this.in.forEach((v, g) => { if (v >= 0 && g) this.goOn(g); else if (v === -1 && this.held.some((n) => n.g === g && n.to > t + 0.15)) l.lc_hear(g); }); }
  /* v23's side: who still plays there, itself or its slim copy (s: its cuts, pitch, echo and room), and the kinds of the six effects (x.k) */
  parts(m) {
    const l = this.l, x = m.x;
    m.a.forEach((p, i) => { l.lc_part(i, p.own, p.own ? p.f[1] : 1); if (p.own && i < 13) l.lc_slim(i, p.s ? 1 : 0, ...(p.s || [0, 0, 1, 1, 1])); });
    for (let e = 0; e < 6; e++) l.lc_fx(e, x ? x.k[e] : 0);
    l.lc_amount(m.w[0], m.w[1], x ? x.div : -1, x ? x.amt : 2); l.lc_rooms(m.w[2] || 1, m.w[3] || 1);
  }
  /* what each part holds and what it played last (e: lt.h), t: now */
  know(e, t) {
    const k = e[1], g = e[2];
    if (k === 4) this.chord = e;
    else if (k === 1) this.held = this.held.filter((n) => n.id !== e[6]);
    else if (k === 7) this.held = this.held.filter((n) => n.g !== g || (e[3] && n.id !== "g" + e[3]));
    else {
      this.last[g] = { e, t, gap: this.last[g] ? t - this.last[g].t : 9 };
      if (k === 0 || k === 6) { this.held = this.held.filter((n) => n.to > t); this.held.push({ g, id: k ? "g" + e[3] : e[6], e, to: k ? 1e9 : t + e[8] / 48000 + e[5] }); }
    }
  }
  /* whoever takes a part over in the middle goes on with what it holds: the chord, a long note */
  goOn(g, anew) {
    if (g === 0 && this.chord) this.add.push([0, ...this.chord.slice(1)]);
    for (const { e, id, to, g: x } of this.held) if (x === g && to > this.time + 0.1) {
      if (anew) this.add.push(e[1] ? [0, 7, g, e[3], 0, 0, 0, 0, 0] : [0, 1, 0, 0, 0, 0, id, 0, 0]);
      this.add.push(e[1] ? [0, ...e.slice(1)] : [0, 0, g, e[3], e[4], to - this.time, id, e[7], 0]);
    }
  }
  /* a part that rests plays its last note once more, so that what was just changed is heard */
  hear(m) {
    const g = m.g;
    const i = this.in[g]; let x = this.last[g];
    if (!x && (m.n || m.drum)) x = this.last[g] = { t: -9, gap: 9, e: m.drum ? [0, g === 9 ? 3 : 2, g, 0, m.ref || 0.5, 0, 0, 0, 0] : [0, 0, g, m.n, m.ref || 0.3, 0.8, 1, 0, 0] };      /* (it has not played yet) */
    if (!x || this.time - x.t < (x.gap > 1.2 ? 0.35 : 1) || this.held.some((n) => n.g === g && n.to > this.time + 0.1)) return;
    if (i === -1) { if (!this.l.lc_hear(g)) return; }
    else if (i >= 0) { const e = [0, ...x.e.slice(1)]; e[8] = 0; if (e[1] === 0) { e[5] = Math.min(1.5, Math.max(0.3, e[5])); e[6] = 16000000 + (this.nid = (this.nid + 1) % 1000); } if (e[1] === 6) { e[1] = 0; e[4] *= this.f0[g][12] / 0.7; e[5] = 0.8; e[6] = 16001000; } this.add.push(e); }
    else return;
    x.t = this.time;
  }
  /* a: for each part whether v23 plays it itself, and lq.c's settings (enum F_) */
  set(m, still) {
    const q = this.q, l = this.l, was = this.in, now = m.a.map((p) => p.f[0]);
    /* first whoever leaves one of Glag's four channels, then whoever comes */
    const ch = (v) => (v >= 0 && v < 100) || (v >= 200 && v < 230), ord = [...now.keys()].sort((a, b) => ch(now[a]) - ch(now[b]));
    for (const g of ord) { m.a[g].f.forEach((v, k) => { if (k) q.lq_set(g, k, v); }); if (!q.lq_set(g, 0, now[g])) q.lq_set(g, 0, -2); }
    q.lq_world(0, m.w[0]); q.lq_world(1, m.w[1]); q.lq_world(5, m.w[2] || 1); q.lq_world(6, m.w[3] || 1);
    if (!still) for (const g of ord) { const f = m.a[g].f, w = this.f0 && this.f0[g]; if (now[g] >= 0 && now[g] < 400 && !f[13] && w && (w[0] !== f[0] || w[13] || w[4] !== f[4])) this.goOn(g, w[0] === f[0] && !w[13]); }
    this.f0 = m.a.map((p) => p.f);
    const x = m.x; q.lq_world(3, x ? x.room : -1); q.lq_world(4, x ? x.echo : -1);
    const came = still || !this.o0 ? [] : ord.filter((g) => m.a[g].own && !this.o0[g]); this.o0 = m.a.map((p) => p.own);
    if (!still) { this.parts(m); for (const g of came) if (this.held.some((n) => n.g === g && n.to > this.time + 0.15)) l.lc_hear(g); }
    /* the old sound goes at once, and the echo and the room with it */
    if (!still && m.wipe) { l.lc_wipe(); q.lq_wipe(); }
    this.in = now; this.on = now.some((v) => v >= 0) ? 1 : 0;
  }
  tick(out, at, mask) {
    const l = this.l, q = this.q, c = [8, 4, 2, 1].map((b) => this.h & b ? 1 : 0);
    l.lw_faders(...c);
    const a = this.lm(l.lc_tick(), 960), n = l.lc_evn(); this.qheard.set(a);
    for (let i = 0; i < 9 * n; i++) this.ev.push(this.lev[i]);
    for (let i = 0; i < n; i++) this.ev[this.ev.length - 9 * (n - i)] = this.time + this.lev[9 * i] / 48000;
    for (let i = 0; i < n; i++) this.know(Array.from(this.lev.subarray(9 * i, 9 * i + 9)), this.time);
    /* (its first chord, half a second in: until then v23's faders are on their way to the harbor, and so is its chord) */
    if (this.time < 0.55) { for (let i = 0; i < n; i++) if (this.lev[9 * i + 1] === 4) this.lev[9 * i + 1] = 9; if (this.time + 0.01 >= 0.55 && this.on) this.goOn(0); }
    this.time += 0.01;
    let b = null;
    if (this.on) this.tail = 1000; else if (this.tail) this.tail--;
    if (this.tail) {
      const p = this.add.splice(0, 255 - n); p.forEach((e, i) => this.qev.set(e, 9 * i)); this.qev.set(this.lev.subarray(0, 9 * n), 9 * p.length); this.qctl.set(this.lctl); this.qsp.set(this.lsp);
      if (this.h === 1) this.qles.set(this.lm(l.lc_les(), 48));
      b = this.qm(q.lq_tick(n + p.length), 960);
    } else this.add = [];
    let k = this.lk;
    for (let i = 0; i < 960; i += 2) {
      let x = a[i], y = a[i + 1];
      if (b) { x += b[i]; y += b[i + 1]; const p = Math.max(Math.abs(x), Math.abs(y)); k = p > k ? p : k * 0.9998; if (k > 0.94) { const g = 0.94 / k; x *= g; y *= g; } }
      out[(at + i) & mask] = x; out[(at + i + 1) & mask] = y;
    }
    this.lk = b ? k : 0;
  }
  look() {
    const s = this.lm(this.l.lc_seen(), 17), l = s.slice(), q = this.qm(this.q.lq_seen(), 17), ev = Float32Array.from(this.ev); this.ev = []; s.fill(0);
    return { time: this.time, h: this.h, ev, sn: Array.from(l, (x, i) => this.in[i] === -1 ? x : q[i]), sp: Array.from(this.lsp), rt: [this.l.lc_rt(), this.q.lq_rt()] };
  }
  run(L, R) {
    if (this.skip) {
      for (let i = 0, n = Math.max(64, L.length >> 1); this.skip && i < n; i++) {
        this.l.lw_faders(...[8, 4, 2, 1].map((b) => this.h & b ? 1 : 0)); this.l.lc_tick(); const n = this.l.lc_evn();
        for (let j = 0; j < n; j++) { const e = Array.from(this.lev.subarray(9 * j, 9 * j + 9)); this.know(e, this.time); if (this.skip < 1200) this.ev.push(this.time + e[0] / 48000, ...e.slice(1)); }
        this.time += 0.01; if (!--this.skip) this.arrive();
      }
      L.fill(0); R.fill(0); return null;
    }
    const f = this.f, need = Math.ceil(this.pos + L.length * this.ratio) + 2;
    while (this.n < need) { this.tick(f, this.r + this.n * 2, 16383); this.n += 480; this.since += 480; }
    for (let i = 0; i < L.length; i++) {
      const k = Math.floor(this.pos), x = this.pos - k, a = (this.r + 2 * k) & 16383, b = (a + 2) & 16383;
      this.g += (this.vol - this.g) * 0.002;
      L[i] = (f[a] + (f[b] - f[a]) * x) * this.g; R[i] = (f[a + 1] + (f[b + 1] - f[a + 1]) * x) * this.g;
      this.pos += this.ratio;
    }
    const adv = Math.floor(this.pos);
    this.r = (this.r + 2 * adv) & 16383; this.n -= adv; this.pos -= adv;
    if (this.since < 960) return null;
    this.since = 0;
    return this.look();
  }
}

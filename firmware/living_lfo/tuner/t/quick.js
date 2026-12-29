/* node t/quick.js A OF [echo]: how soon a turned dial is heard once a part has a new player: volume to -24 dB, the cuts' sliders to 60 and to 5, to 40 and to 95. At three loud moments the engine is frozen and gone on with twice,
 * with the dial turned and not: how far the sound went after 50 ms, 200 ms and 1 s. All of it, its echo and room too. The high cut as the ear weighs it (over 500 Hz); and the biggest step from sample to sample just then, against the sound's own */
const { TCore, l, q } = require("./core.js"), X = JSON.parse(require("fs").readFileSync(__dirname + "/../build/picks.json", "utf8"));
const DIALS = [["vol", { 1: 0.063 }, 0], ["high cut 60", { 2: 0 }, 1], ["5", { 2: 1 }, 1], ["low cut 40", { 3: 2 }, 0], ["95", { 3: 3 }, 0]], cp = (a) => a.map((x) => ({ own: x.own, f: [...x.f] }));
const save = (c) => ({ l: new Uint8Array(c.l.memory.buffer).slice(), q: new Uint8Array(c.q.memory.buffer).slice(), lk: c.lk, tail: c.tail }), load = (c, s) => { new Uint8Array(c.l.memory.buffer).set(s.l); new Uint8Array(c.q.memory.buffer).set(s.q); c.lk = s.lk; c.tail = s.tail; c.ev = []; };
let bad = 0, step = 0;
for (let n = +process.argv[2]; n < X.length; n += +process.argv[3]) {
  const x = X[n]; if (process.argv[4] && +process.argv[4] !== x.h) continue;
  const f = new Float32Array(960), z = [0, 0, 0, 0]; let st = 0, pv = 0; const tick = (c) => { c.tick(f, 0, 1023); let s = 0, h = 0, l = 0; for (let i = 0; i < 960; i += 2) { const v = f[i] + f[i + 1]; z[0] += 0.0634 * (v - z[0]); const y = v - z[0]; h += y * y; st = Math.max(st, Math.abs(v - pv)); pv = v; z[2] += 0.0385 * (v - z[2]); z[3] += 0.0385 * (z[2] - z[3]); l += z[3] * z[3]; s += f[i] * f[i] + f[i + 1] * f[i + 1]; } return [s, h, l]; };
  const c = new TCore({ l, q, rate: 48000, vol: 1, first: [{ t: "go", h: x.h, seed: 7 + x.h, k: 0, a: x.a, w: x.w }] }), E = [], S = [];
  let peak = 0, last = -999; for (let i = 0; i < 2600 && S.length < 3; i++) { const [e] = tick(c); if (i < 200) { peak = Math.max(peak, e); continue; } if (e > 0.4 * peak && e > 1e-4 && i - last > 300) { S.push(save(c)); last = i; } peak = Math.max(peak * 0.9995, e); }
  const row = []; step = 0;
  for (const [what, o, w] of DIALS) {
    const D = [];
    for (const s of S) { load(c, s); z.fill(0); const A = [], B = []; let sa = 0; for (let i = 0; i < 120; i++) { if (!i) tick(c), i++, A.push(null), st = 0; A.push(tick(c)[w]); } sa = st; load(c, s); z.fill(0); const b = cp(x.a); for (const k in o) b[x.g].f[k] = k === "1" ? b[x.g].f[1] * o[k] : x.cut[o[k]]; c.cmd({ t: "set", a: b, w: x.w }); for (let i = 0; i < 120; i++) { if (!i) tick(c), i++, B.push(null), st = 0; B.push(tick(c)[w]); if (i === 8) step = Math.max(step, st / Math.max(sa, 0.002)); }
      const db = A.map((v, i) => v > 1e-6 * (w ? 0.2 : 1) ? 10 * Math.log10((B[i] + 1e-10) / v) : null); D.push(db); }
    const at = (a, b) => { const v = D.flatMap((d) => d.slice(a, b)).filter((y) => y !== null).sort((a, b) => a - b); return v.length > 2 ? v[v.length >> 1] : null; }, r = [at(4, 7), at(15, 26), at(85, 115)];
    row.push(`${what} ${r.map((v) => v === null ? "  -" : v.toFixed(0).padStart(3)).join(" ")}`); if (what === "vol" && r.some((v) => v !== null && v > -17)) { bad++; row.push("<"); }
  }
  console.log(`${String(x.h).padStart(2)} ${x.n.slice(0, 18).padEnd(18)} i ${String(x.i).padStart(3)} ${S.length ? row.join(" | ") + " | step " + step.toFixed(2) : "no loud moment"}`);
}
console.log("late:", bad);

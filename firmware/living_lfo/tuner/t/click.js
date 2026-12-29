/* node t/click.js A OF: does turning a dial click? At one loud moment each: the second difference (what a click is made of) in the 60 ms after the turn, biggest, against the same moment left alone; per dial; in the harbor's own units (1 = full scale) */
const { TCore, l, q } = require("./core.js"), X = JSON.parse(require("fs").readFileSync(__dirname + "/../build/picks.json", "utf8"));
const DIALS = [["vol-24", { 1: 0.063 }], ["hi60", { 2: 0 }], ["hi5", { 2: 1 }], ["lo40", { 3: 2 }], ["lo95", { 3: 3 }]], cp = (a) => a.map((x) => ({ own: x.own, f: [...x.f] }));
const save = (c) => ({ l: new Uint8Array(c.l.memory.buffer).slice(), q: new Uint8Array(c.q.memory.buffer).slice(), lk: c.lk, tail: c.tail }), load = (c, s) => { new Uint8Array(c.l.memory.buffer).set(s.l); new Uint8Array(c.q.memory.buffer).set(s.q); c.lk = s.lk; c.tail = s.tail; c.ev = []; };
for (let n = +process.argv[2]; n < X.length; n += +process.argv[3]) {
  const x = X[n], f = new Float32Array(960), c = new TCore({ l, q, rate: 48000, vol: 1, first: [{ t: "go", h: x.h, seed: 7 + x.h, k: 0, a: x.a, w: x.w }] });
  let peak = 0, s = null, pre = null; const en = () => { c.tick(f, 0, 1023); let e = 0; for (const v of f) e += v * v; return e; };
  for (let i = 0; i < 2000 && !s; i++) { const e = en(); if (i < 200) { peak = Math.max(peak, e); continue; } if (e > 0.4 * peak && e > 1e-4) { s = save(c); pre = [f[956] + f[957], f[958] + f[959]]; } peak = Math.max(peak * 0.9995, e); }
  if (!s) continue;
  const run = (o) => { load(c, s); if (o) { const b = cp(x.a); for (const k in o) b[x.g].f[k] = k === "1" ? b[x.g].f[1] * o[k] : x.cut[o[k]]; c.cmd({ t: "set", a: b, w: x.w }); } let [a, b] = pre, m = 0, at = 0, r = 0; for (let i = 0; i < 6; i++) { en(); for (let j = 0; j < 960; j += 2) { const v = f[j] + f[j + 1], d = Math.abs(v - 2 * b + a); if (d > m) { m = d; at = i * 480 + j / 2; } r = Math.max(r, Math.abs(v)); a = b; b = v; } } return [m, at, r]; };
  const z = run(null), r = DIALS.map(([k, o]) => [k, ...run(o)]), bad = r.filter((v) => v[1] > 2 * z[0] + 0.002);
  console.log(`${String(x.h).padStart(2)} ${x.n.slice(0, 18).padEnd(18)} i ${String(x.i).padStart(3)} own ${z[0].toFixed(4)} peak ${z[2].toFixed(2)} | ${r.map((v) => `${v[0]} ${v[1].toFixed(4)}`).join(" ")}${bad.length ? "  CLICK " + bad.map((v) => v[0] + "@" + v[2]).join(" ") : ""}`);
}

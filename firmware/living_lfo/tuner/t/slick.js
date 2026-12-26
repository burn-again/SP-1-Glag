/* node t/slick.js A OF: slim copies and effects: does a dial, a switch between v23's own and its slim copy, or another effect click, and is it heard at once? Each harbor all slim (and as it was), at three loud moments the engine is frozen and
 * gone on with twice, changed and not. Click: the biggest second difference in the 60 ms after, against the same moment left alone (1 = full scale). Heard: how much of the change after 1 s is there within 60 ms (dB) */
const { TCore, l, q } = require("./core.js"), fs = require("fs"), H = JSON.parse(/^const H = (.*);$/m.exec(fs.readFileSync(__dirname + "/../build/side-c.html", "utf8"))[1]);
const save = (c) => ({ l: new Uint8Array(c.l.memory.buffer).slice(), q: new Uint8Array(c.q.memory.buffer).slice(), lk: c.lk, tail: c.tail }), load = (c, s) => { new Uint8Array(c.l.memory.buffer).set(s.l); new Uint8Array(c.q.memory.buffer).set(s.q); c.lk = s.lk; c.tail = s.tail; c.ev = []; };
const F = [-1, 1, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0], S0 = [0, 0, 1, 1, 1], X = (k) => ({ k: [...k], div: -1, amt: 2, echo: k[1] === 9 ? 9 : -1, room: k[2] === 9 ? 9 : k[2] >= 2 ? k[2] - 2 : -1 });
let n = 0, bad = 0; const slow = [];
for (let h = +process.argv[2]; h < 16; h += +process.argv[3]) {
  if (h === 1) continue;
  const P = H[h].parts, slim = () => ({ t: "set", a: Array.from({ length: 17 }, (_, g) => ({ own: 1, f: [...F], ...(P.some((t) => t.g === g && !t.z) ? { s: [...S0] } : {}) })), w: [0, 0], x: X([1, 1, 1, 1, 1, 1]) }), own = () => ({ t: "set", a: Array.from({ length: 17 }, () => ({ own: 1, f: [...F] })), w: [0, 0], x: X([0, 0, 0, 0, 0, 0]) });
  const C = [];
  for (const t of P) if (!t.z && t.rel[3] > -36) { const g = t.g, d = (n, f) => { const m = slim(); f(m.a[g]); C.push([0, `${t.n} ${n}`, m]); };
    d("volume", (a) => { a.f[1] = 0.063; }); d("high cut", (a) => { a.s[0] = 500; }); d("low cut", (a) => { a.s[1] = 900; }); if (t.dial.includes("oct")) d("octave", (a) => { a.s[2] = 2; }); if (t.dial.includes("echo")) d("echo", (a) => { a.s[3] = 2; }); if (t.dial.includes("verb")) d("room", (a) => { a.s[4] = 2; }); d("own", (a) => { delete a.s; }); d("out", (a) => { a.own = 0; a.f[0] = -2; delete a.s; }); const m = own(); m.a[g].s = [...S0]; C.push([1, `${t.n} slim`, m]); }
  for (const e of H[h].use) for (const v of [0, 9, 2, 3, 4, 5]) if (v === 0 || v === 9 || v <= [2, 2, 5, 1, 5, 1][e]) { const m = slim(), k = [1, 1, 1, 1, 1, 1]; k[e] = v; m.x = X(k); C.push([0, `${["chorus", "echo", "room", "tape", "drive", "glue"][e]} to ${v}`, m]); }
  for (const e of H[h].use) { const m = own(), k = [0, 0, 0, 0, 0, 0]; k[e] = 1; m.x = X(k); C.push([1, `${["chorus", "echo", "room", "tape", "drive", "glue"][e]} slim`, m]); }
  const o = new Map();
  for (const from of [0, 1]) {
    const m0 = from ? own() : slim(), c = new TCore({ l, q, rate: 48000, vol: 1, first: [{ ...m0, t: "go", h, seed: 7 + h, k: 0 }] }), f = new Float32Array(1024); let at = 0;
    const run = (k) => { const y = new Float32Array(960 * k); for (let i = 0; i < k; i++) { c.tick(f, 0, 1023); y.set(f.subarray(0, 960), 960 * i); } return y; }, kink = (y, L) => { let m = 0; for (let i = 4; i < 960 * L; i++) m = Math.max(m, Math.abs(y[i] - 2 * y[i - 2] + y[i - 4])); return m; };
    for (const T of [650, 1040, 1470]) {
      run(T - at); let s = save(c), best = 0, bt = 0; for (let i = 0; i < 100; i++) { const y = run(1); let e = 0; for (const v of y) e += v * v; if (e > best) { best = e; bt = i; } }
      load(c, s); run(bt); s = save(c); at = T + bt; const A = run(100);
      for (const [w, name, m] of C) { if (w !== from) continue; load(c, s); c.cmd(JSON.parse(JSON.stringify(m))); const B = run(100), ka = kink(A, 6), kb = kink(B, 6); let d1 = 0, d2 = 0; for (let i = 960 * 3; i < 960 * 8; i++) d1 += (A[i] - B[i]) ** 2; for (let i = 960 * 3; i < 960 * 100; i++) d2 += (A[i] - B[i]) ** 2; const r = o.get(name) || { k: 0, d: [] }; if (kb - ka > r.k) { r.k = kb - ka; r.ka = ka; } r.d.push(10 * Math.log10((d1 / 5 + 1e-14) / (d2 / 97 + 1e-14))); r.e = Math.max(r.e || 0, d2); o.set(name, r); }
      load(c, s); 
    }
  }
  for (const [name, r] of o) { n++; const best = Math.max(...r.d); if (r.k > 0.02 && r.k > 0.5 * r.ka) { bad++; console.log(h, name, "click", r.k.toFixed(3), "over", r.ka.toFixed(3)); } if (r.e > 1e-3 && best < -10) slow.push(`${h} ${name} ${best.toFixed(0)}`); }
}
console.log(n, "changes,", bad, "with a step; slow to be heard:", slow.join("; ") || "none");

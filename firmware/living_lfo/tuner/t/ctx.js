/* node t/ctx.js H[,H..]: which dials are heard in the harbor as it plays: the same moment twice, turned and not, at three moments, the part's last note played again as the page does.
 * The most any octave band within 35 dB of the loudest changes in the 1.6 s after (dB), by part and dial: build/heard{h}.json, slim copies and new players apart */
const { TCore, l, q, own } = require("./core.js"), fs = require("fs"), f = new Float32Array(1024), H = JSON.parse(/^const H = (.*);$/m.exec(fs.readFileSync(__dirname + "/../build/side-c.html", "utf8"))[1]);
const KEYS = ["lk", "tail", "time", "in", "on", "held", "last", "chord", "add", "f0", "o0", "nid"];
const save = (c) => ({ l: new Uint8Array(c.l.memory.buffer).slice(), q: new Uint8Array(c.q.memory.buffer).slice(), j: structuredClone(Object.fromEntries(KEYS.map((k) => [k, c[k]]))) });
const load = (c, s) => { new Uint8Array(c.l.memory.buffer).set(s.l); new Uint8Array(c.q.memory.buffer).set(s.q); Object.assign(c, structuredClone(s.j)); c.ev = []; };
const FC = [70, 180, 450, 1100, 2800, 7000], K = FC.map((fc) => { const w = 2 * Math.PI * fc / 48000, a = Math.sin(w) / 2.2; return [a / (1 + a), -2 * Math.cos(w) / (1 + a), (1 - a) / (1 + a)]; }), B = FC.length;
function run(c, m, say) {
  if (m) c.cmd({ t: "set", ...m }); if (say) c.cmd(say); const z = K.map(() => new Float64Array(4)), R = [], SEG = [8, 50, 160];
  for (let s = 0; s < 2; s++) { const e = new Float64Array(B); for (let i = s ? SEG[s] : 0; i < SEG[s + 1]; i++) { c.tick(f, 0, 1023); for (let b = 0; b < B; b++) { const [g, a1, a2] = K[b], y = z[b]; let s0 = 0, [x1, x2, y1, y2] = y; for (let j = 0; j < 960; j += 2) { const x = f[j] + f[j + 1], v = g * (x - x2) - a1 * y1 - a2 * y2; x2 = x1; x1 = x; y2 = y1; y1 = v; s0 += v * v; } y[0] = x1; y[1] = x2; y[2] = y1; y[3] = y2; if (i >= SEG[s]) e[b] += s0; } } R.push(Array.from(e, (x) => 10 * Math.log10(x / 480 / (SEG[s + 1] - SEG[s]) + 1e-12))); }
  return R;
}
const diff = (X, Y) => Math.max(...X.map((a, s) => { const t = Math.max(...a, ...Y[s]); let d = 0; if (t < -75) return 0; a.forEach((x, b) => { const y = Y[s][b]; if (Math.max(x, y) > t - 35) d = Math.max(d, Math.abs(Math.max(x, t - 50) - Math.max(y, t - 50))); }); return d; }));
for (const h of process.argv[2].split(",").map(Number)) {
  const S = JSON.parse(fs.readFileSync(__dirname + `/../build/ctx${h}.json`)), out = { slim: {}, new: {} }, W = (process.argv[3] || "").split(",").filter(Boolean).map(Number);
  S.forEach((s, n) => { if (W.length && !W.includes(n)) return;
    const c = new TCore({ l, q, rate: 48000, vol: 1, first: [{ t: "go", h, seed: 7 + h, k: 0, a: own(), w: [0, 0] }] }), D = s.dials.map(() => 0); for (let i = 0; i < 200; i++) c.tick(f, 0, 1023); c.cmd({ t: "set", wipe: 1, ...s.base });
    for (let k = 0; k < 3; k++) { for (let i = 0; i < (k ? 1130 : 700); i++) c.tick(f, 0, 1023); const z = save(c), A = {}; s.dials.forEach(([g, , m], i) => { if (D[i] >= 3) return; const t = H[h].parts.find((x) => x.g === g), say = t ? { t: "hear", g, n: t.nt ? t.nt[0] : 0, drum: t.t === "drums" ? 1 : 0, ref: t.ref } : null; if (!A[g]) { load(c, z); A[g] = run(c, null, say); } load(c, z); D[i] = Math.max(D[i], diff(A[g], run(c, m, say))); }); load(c, z); }
    const o = out[s.name === "slim" ? "slim" : "new"]; s.dials.forEach(([g, k], i) => { const p = o[g] = o[g] || {}; p[k] = Math.round(10 * Math.max(p[k] || 0, D[i])) / 10; });
  });
  fs.writeFileSync(__dirname + `/../build/heard${h}${W.length ? "_" + W.join("") : ""}.json`, JSON.stringify(out)); console.log(h, JSON.stringify(out));
}

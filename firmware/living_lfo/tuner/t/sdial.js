/* node t/sdial.js A OF: which dials change a part's slim copy: each part of each harbor alone, 14 s from its first note, a dial turned from the start or not: how far apart the two are, against the sound itself (dB) -> build/sdial{A}.json */
const { TCore, l, q } = require("./core.js"), fs = require("fs"), B = __dirname + "/../build/", H = JSON.parse(/^const H = (.*);$/m.exec(fs.readFileSync(B + "side-c.html", "utf8"))[1]), out = {};
const run = (h, g, s, k) => {
  const a = Array.from({ length: 17 }, (_, i) => i === g ? { own: 1, s, f: [-1, 1, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0] } : { own: 0, f: [-2, 1, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0] });
  const c = new TCore({ l, q, rate: 48000, vol: 1, first: [{ t: "go", h, seed: 7 + h, k, a, w: [0, 0], x: { k: [1, 1, 1, 1, 1, 9], div: -1, amt: 2, echo: -1, room: -1 } }] }), f = new Float32Array(1024), o = [];
  let on = -1; for (let i = 0; i < 6000 && (on < 0 || i < on + 1400); i++) { c.tick(f, 0, 1023); if (on < 0) { let s = 0; for (let j = 0; j < 960; j++) s += f[j] * f[j]; if (s > 1e-6) on = i; } if (on >= 0) o.push(f.slice(0, 960)); }
  return [on, o]; };
for (let h = +process.argv[2]; h < 16; h += +process.argv[3]) for (const t of H[h].parts) {
  if (h === 1 || t.z || t.t === "noise" || !t.slim || !t.rel.some((r) => r > -36)) continue;
  const k = t.rel[3] > -36 ? 0 : t.rel.indexOf(Math.max(...t.rel)) - 3, [on, A] = run(h, t.g, [0, 0, 1, 1, 1], k); if (on < 0) { console.log(h, t.n, "silent"); continue; }
  const r = {}; for (const [n, s] of [["lp", [500, 0, 1, 1, 1]], ["hp", [0, 900, 1, 1, 1]], ["oct", [0, 0, 2, 1, 1]], ["echo", [0, 0, 1, 2, 1]], ["verb", [0, 0, 1, 1, 2]]]) { const [, D] = run(h, t.g, s, k); let e = 0, d = 0; A.forEach((x, i) => { const y = D[i] || new Float32Array(960); for (let j = 0; j < 960; j++) { e += x[j] * x[j]; d += (x[j] - y[j]) ** 2; } }); r[n] = 10 * Math.log10(d / e + 1e-12); }
  const l = Object.keys(r).filter((n) => r[n] > -32 && (n !== "oct" || t.t !== "drums")); out[h + "," + t.g] = l;
  console.log(h, t.n.padEnd(16), Object.entries(r).map(([n, v]) => `${n} ${v.toFixed(0)}`).join("  "), "->", l.join(" "));
}
fs.writeFileSync(B + `sdial${process.argv[2]}.json`, JSON.stringify(out));

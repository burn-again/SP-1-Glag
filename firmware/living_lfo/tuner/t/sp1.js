/* node t/sp1.js SP1 0110 [50]: the page's core with the SP-1's settings against the SP-1's own code (t/sp1.sh builds SP1 from t/sp1.c): loudness, and six bands beyond that, in dB */
const fs = require("fs"), cp = require("child_process"), { TCore, l, q } = require("./core.js"), D = __dirname + "/../../../quadrants/sidec/", J = (f) => JSON.parse(fs.readFileSync(D + f));
const [, , bin, code, sec = "50"] = process.argv, TOP = J("tops.json")[code] || {}, m = J("settings.json")[code], N = +sec * 48000;
const LEV = +new RegExp(`"${code}": (-?[\\d.]+)`).exec(/^LEVEL = .*$/m.exec(fs.readFileSync(D + "pack.py", "utf8"))[0])[1];
m.a.forEach((p, g) => p.f.push(...(g < 8 ? [(TOP[g] || 0) / 127, 0, 0] : p.f[0] >= 200 && p.f[0] < 300 ? [0, 1, 2].map((r) => (TOP["kit" + r] || 0) / 255) : [0, 0, 0]))); m.k = m.at = 0; m.lev = 10 ** ((LEV + (TOP.level || 0)) / 20);
const c = new TCore({ l, q, rate: 48000, vol: 1, first: [m] }), f = new Float32Array(2 * N); for (let i = 0; i < +sec * 100; i++) c.tick(f, 960 * i, -1);
const o = cp.spawnSync(bin, [parseInt(code, 2), sec], { maxBuffer: 1 << 30 }).stdout, s = new Int16Array(o.buffer, o.byteOffset, o.length >> 1), HZ = [150, 400, 1000, 2500, 6000, 12000];
function bands(g) {
  const e = new Float64Array(7), z = HZ.map(() => [0, 0]), k = HZ.map((x) => 1 - Math.exp(-2 * Math.PI * x / 48000));
  for (let i = 3 * 48000; i < N - 48000; i++) { const a = g(2 * i), b = g(2 * i + 1); let p = 0; e[6] += (a * a + b * b) / 2; z.forEach((w, j) => { w[0] += k[j] * ((a + b) / 2 - w[0]); w[1] += k[j] * (w[0] - w[1]); e[j] += (w[1] - p) ** 2; p = w[1]; }); }
  return [...e].map((x) => 10 * Math.log10(x + 1e-9));
}
const A = bands((i) => f[i]), B = bands((i) => s[i] / 32768), d = B[6] - A[6]; console.log(code, m.name.padEnd(11), "the SP-1 is", d.toFixed(1), "dB louder; bands", HZ.map((_, j) => (B[j] - A[j] - d).toFixed(1)).join(" "));

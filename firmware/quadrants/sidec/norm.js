const fs = require("fs"), W = fs.readFileSync("W", "utf8").trim().split("\n").sort(), T = +process.argv[2];
const bq = (x, b, a) => { const y = new Float64Array(x.length); let x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (let i = 0; i < x.length; i++) { const v = b[0] * x[i] + b[1] * x1 + b[2] * x2 - a[0] * y1 - a[1] * y2; x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = v; } return y; };
const K = x => bq(bq(x, [1.53512485958697, -2.69169618940638, 1.19839281085285], [-1.69065929318241, 0.73248077421585]), [1, -2, 1], [-1.99004745483398, 0.99007225036621]);
const un = y => { let l = y / 1.5; for (let i = 0; i < 6; i++) l = (y + 0.5 * l * l * l) / 1.5; return l; }, d = v => 20 * Math.log10(v + 1e-9), res = {};
for (const w of W) for (const k of [0, 2, -3]) {
  const b = fs.readFileSync(`n/${w}.${k}`), a = new Float32Array(b.buffer, b.byteOffset, b.length >> 2), n = a.length >> 1, ch = [0, 1].map(c => Float64Array.from({ length: n }, (_, i) => un(a[2 * i + c]) * 1.5 / 0.18)), kk = ch.map(K), e = [];
  for (let s = 0; s + 19200 <= n; s += 4800) { let t = 0; for (const y of kk) for (let i = s; i < s + 19200; i++) t += y[i] * y[i]; e.push(t / 19200); }
  const L = v => -0.691 + 10 * Math.log10(v + 1e-15), mean = v => v.reduce((x, y) => x + y, 0) / v.length; let g = e.filter(v => L(v) > -70); const r = L(mean(g)) - 10; g = g.filter(v => L(v) > r);
  let pk = 0; for (const x of ch) for (const v of x) pk = Math.max(pk, Math.abs(v)); const lu = L(mean(g)), gain = T - lu; const lim = Math.pow(10, (-1 - gain) / 20); let hits = 0, last = -1e9; for (let i = 0; i < n; i++) if (Math.max(Math.abs(ch[0][i]), Math.abs(ch[1][i])) > lim && i - last > 4800) { hits++; last = i; } else if (Math.max(Math.abs(ch[0][i]), Math.abs(ch[1][i])) > lim) last = i;
  (res[w] = res[w] || {})[k] = { lu, pk: d(pk), gain, after: d(pk) + gain, hits };
}
for (const w of W) console.log(w, [0, 2, -3].map(k => { const r = res[w][k]; return `k${k}: ${r.lu.toFixed(1)} LUFS, peak ${r.pk.toFixed(1)}, to ${T}: ${r.gain.toFixed(1)} dB, peak then ${r.after.toFixed(1)}, over ${r.hits}`; }).join(" | "));
fs.writeFileSync("norm.json", JSON.stringify(res));

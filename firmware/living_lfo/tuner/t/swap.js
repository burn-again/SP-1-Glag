/* node t/swap.js A OF: in each harbor, all of v23's audible parts swapped at 4 s: v23's own gone within half a second? any step between samples bigger than the music's own? never NaN, never over 1 */
const { TCore, l, q, own } = require("./core.js"), fs = require("fs"), H = JSON.parse(/^const H = (.*);$/m.exec(fs.readFileSync(__dirname + "/../build/side-c.html", "utf8"))[1]);
for (let h = +process.argv[2]; h < 16; h += +process.argv[3]) {
  const c = new TCore({ l, q, rate: 48000, vol: 1, first: [{ t: "go", h, seed: 7 + h, k: 0, a: own(), w: [0, 0] }] }), f = new Float32Array(1024), a = own();
  const G = [2, 3, 34, 42]; let n = 0, air = 0, kit = 0;
  for (const p of a) { p.own = 0; p.f[0] = -2; }
  for (const t of H[h].parts) if (!t.z) { let i = t.t === "noise" ? 400 : t.t === "drums" ? (kit++ ? (t.g === 13 ? 200 : 308) : 230) : n < 4 ? G[n++] : air++ ? -2 : 103; a[t.g].f[0] = i; a[t.g].f[1] = Math.pow(10, (t.fix[i] || 0) / 20); a[t.g].f[12] = t.ref; }
  let px = 0, py = 0, top = 0, step = [0, 0, 0], nan = 0; const left = [], L = [];
  for (let i = 0; i < 1200; i++) {
    if (i === 400) c.cmd({ t: "set", a, w: [0, 0], wipe: 1 });
    c.tick(f, 0, 1023); const z = i < 400 ? 0 : i < 410 ? 1 : 2; let s = 0;
    for (let j = 0; j < 960; j += 2) { const x = f[j], y = f[j + 1]; if (!(Math.abs(x) < 9)) nan++; step[z] = Math.max(step[z], Math.abs(x - px), Math.abs(y - py)); top = Math.max(top, Math.abs(x), Math.abs(y)); px = x; py = y; s += x * x + y * y; }
    L.push(s / 960);
  }
  /* what is left of v23's own, half a second and a second after */
  const rms = (a, b) => 10 * Math.log10(L.slice(a, b).reduce((x, y) => x + y, 0) / (b - a) + 1e-12);
  console.log(h, `before ${rms(100, 400).toFixed(1)} dB, after ${rms(500, 1200).toFixed(1)} dB; biggest step before ${step[0].toFixed(3)}, at the swap ${step[1].toFixed(3)}, after ${step[2].toFixed(3)}; top ${top.toFixed(2)}${nan ? " NaN!" : ""}`);
}

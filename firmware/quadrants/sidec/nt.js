// the notes of one piece at one speed, thinned: nt.js CODE K SECONDS -> nt/CODE_K.json
const fs = require("fs"), P = "@TUNER@/firmware/living_lfo/tuner/", { TCore, l, q } = require(P + "t/core.js");
const [w, K, S] = [process.argv[2], +process.argv[3], +process.argv[4]], m = JSON.parse(fs.readFileSync("settings.json"))[w]; m.k = K; m.at = 0;
const c = new TCore({ l, q, rate: 48000, vol: 1, first: [m] }), f = new Float32Array(960), ev = [], ctl = Array.from({ length: 16 }, () => []), sp = Array.from({ length: 6 }, () => []);
const o0 = c.q; let e, ct, s; c.q = Object.assign({}, o0, { lq_tick: (n) => { e = Float32Array.from(c.qev.subarray(0, 9 * n)); ct = Float32Array.from(c.qctl.subarray(0, 16)); s = Float32Array.from(c.qsp.subarray(0, 6)); return o0.lq_tick(n); } });
const r = (x) => +x.toPrecision(4), N = S * 100;
for (let i = 0; i < N; i++) { c.tick(f, 0, 1023); for (let j = 0; j < e.length; j += 9) ev.push([i, ...[...e.subarray(j, j + 9)].map(r)]); for (let k = 0; k < 16; k++) ctl[k].push(ct[k]); for (let k = 0; k < 6; k++) sp[k].push(s[k]); }
// a curve as the fewest points that straight lines stay within 3 % of its range (Douglas and Peucker)
const thin = (y) => { let lo = Infinity, hi = -Infinity; for (const v of y) { if (v < lo) lo = v; if (v > hi) hi = v; } if (hi - lo < 1e-4 * Math.max(1, Math.abs(hi))) return [[0, r(y[0])]]; const t = 0.03 * (hi - lo), keep = [0, y.length - 1], st = [[0, y.length - 1]]; while (st.length) { const [a, b] = st.pop(); let g = 0, at = 0; for (let i = a + 1; i < b; i++) { const d = Math.abs(y[i] - (y[a] + (y[b] - y[a]) * (i - a) / (b - a))); if (d > g) g = d, at = i; } if (g > t) keep.push(at), st.push([a, at], [at, b]); } return keep.sort((a, b) => a - b).map((i) => [i, r(y[i])]); };
const C = ctl.map(thin), Z = sp.map(thin); fs.writeFileSync(`nt/${w}_${K}.json`, JSON.stringify({ code: w, k: K, ticks: N, ev, ctl: C, sp: Z }));
console.log(w, K, "events", ev.length, (ev.length / S).toFixed(1) + "/s", "curve points", C.map((x) => x.length).join(","), "|", Z.map((x) => x.length).join(","));

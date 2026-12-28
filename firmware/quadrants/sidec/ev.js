// the notes and movements a harbor hands over, tick by tick: ev.js CODE K WARM MEAS(ticks) -> data_CODE_K.h
const fs = require("fs"), P = "@TUNER@/firmware/living_lfo/tuner/", { TCore, l, q } = require(P + "t/core.js");
const [w, K, W, M] = [process.argv[2], +process.argv[3], +process.argv[4], +process.argv[5]], m = JSON.parse(fs.readFileSync("go.json"))[w]; m.k = K; m.at = 0;
const c = new TCore({ l, q, rate: 48000, vol: 1, first: [m] }), f = new Float32Array(960), T = [], count = {}; let n = 0; const wav = [];
const o0 = c.q; let evs, ctl, sp; c.q = Object.assign({}, o0, { lq_tick: (n) => { evs = Float32Array.from(c.qev.subarray(0, 9 * n)); ctl = Float32Array.from(c.qctl); sp = Float32Array.from(c.qsp); return o0.lq_tick(n); } });
for (let i = 0; i < W + M; i++) {
  evs = null; c.tick(f, 0, 1023); T.push([evs, ctl, sp]); wav.push(Float32Array.from(f.subarray(0, 960)));
  for (let j = 0; j < evs.length; j += 9) { const k = evs[j + 1] + ":" + evs[j + 2]; count[k] = (count[k] || 0) + 1; n++; }
}
const F = (x) => { const s = String(Math.fround(x)); return (/[.e]/.test(s) ? s : s + ".0") + "f"; };
let o = "static const float EV[] = {", at = [0], C = "static const float CTL_[][16] = {", S = "static const float SP[][6] = {", k = 0;
for (const [e, ct, sp] of T) { for (const x of e) o += F(x) + ","; k += e.length / 9; at.push(k); C += "{" + [...ct.subarray(0, 16)].map(F).join(",") + "},"; S += "{" + [...sp].map(F).join(",") + "},"; }
o += "0};\nstatic const uint16_t AT[] = {" + at.join(",") + "};\n" + C + "};\n" + S + "};\n";
let set = "static const float SET[17][14] = {" + m.a.map((p) => "{" + p.f.map(F).join(",") + "}").join(",") + "};\nstatic const float WD[] = {" + [m.w[0], m.w[1], m.w[2] || 1, m.w[3] || 1, m.x.room, m.x.echo].map(F).join(",") + "};\n";
fs.writeFileSync(`d/${w}_${K}.h`, "enum { HARB = " + m.h + ", WARM = " + W + ", MEAS = " + M + " };\n" + o + set);
console.log(w, "k", K, "events", n, "per s", (n / (W + M) * 100).toFixed(1), JSON.stringify(count), "KB", (o.length / 1024).toFixed(0));

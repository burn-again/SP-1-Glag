// a step, or a run of them, to a wav, with its loads and any clicks: node play.js out.wav "0:20,1:32,..." [cycles]
const fs = require("fs"), { TCore, l, q } = require("../t/core.js"), S = JSON.parse(fs.readFileSync(process.env.SET))["0011"], D = JSON.parse(fs.readFileSync(__dirname + "/geiger.json"));
const plan = process.argv[3].split(",").map((x) => x.split(":").map(Number)), c = new TCore({ l, q, rate: 48000, vol: 1, first: [{ t: "go", h: 3, seed: 10, k: 0, a: S.a, w: S.w, x: S.x }] }), f = new Float32Array(1024), out = [];
const n = plan.reduce((a, [, s]) => a + s, 0), W = new Int16Array(n * 96000); let o = 0;
if (process.argv[4] === "old") { for (let i = 0; i < D.at / 10; i++) c.tick(f, 0, 1023); for (let i = 0; i < n * 100; i++) { c.tick(f, 0, 1023); for (let j = 0; j < 960; j++) W[o++] = 32767 * f[j]; } }
else for (const [v, s] of plan) {
  c.cmd({ t: "geig", h: 3, seed: 10, v, a: S.a, w: S.w, x: S.x, d: D }); c.q.lq_cost_begin(); let sum = 0, cnt = {}, top = 0;
  for (let i = 0; i < s * 100; i++) { c.tick(f, 0, 1023); for (let j = 0; j < c.ev.length; j += 9) cnt[c.ev[j + 1] + "." + c.ev[j + 2]] = (cnt[c.ev[j + 1] + "." + c.ev[j + 2]] || 0) + 1; c.ev = []; for (let j = 0; j < 960; j++) { W[o++] = 32767 * f[j]; sum += f[j] * f[j]; top = Math.max(top, Math.abs(f[j])); } }
  out.push(`${v}: rms ${(10 * Math.log10(sum / s / 96000)).toFixed(1)} dB, peak ${top.toFixed(2)}, load ${c.q.lq_cost(0).toFixed(1)} / ${c.q.lq_cost(1).toFixed(1)}, a second: low ${((cnt["0.1"] || 0) / s).toFixed(1)} arp ${((cnt["0.2"] || 0) / s).toFixed(1)} bass ${((cnt["0.5"] || 0) / s).toFixed(1)} drums ${((cnt["2.8"] || 0) / s).toFixed(1)} ticks ${((cnt["3.9"] || 0) / s).toFixed(1)} chords ${cnt["4.0"] || 0}`);
}
const h = Buffer.alloc(44); h.write("RIFF"); h.writeUInt32LE(36 + W.length * 2, 4); h.write("WAVEfmt ", 8); h.writeUInt32LE(16, 16); h.writeUInt16LE(1, 20); h.writeUInt16LE(2, 22); h.writeUInt32LE(48000, 24); h.writeUInt32LE(192000, 28); h.writeUInt16LE(4, 32); h.writeUInt16LE(16, 34); h.write("data", 36); h.writeUInt32LE(W.length * 2, 40);
fs.writeFileSync(process.argv[2], Buffer.concat([h, Buffer.from(W.buffer)])); console.log(out.join("\n"));

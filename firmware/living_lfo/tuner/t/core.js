// the page's core in node: untouched it is v23 (the plain engine, web/build/living_lfo.wasm); a part that is swapped stops; no clicks; how long it takes
const fs = require("fs"), P = __dirname + "/../", TCore = eval("(" + fs.readFileSync(P + "core.js", "utf8").replace(/^\/\*[^]*?\*\/\s*/, "") + ")");
const l = fs.readFileSync(P + "build/l.wasm"), q = fs.readFileSync(P + "build/q.wasm");
const own = () => Array.from({ length: 17 }, () => ({ own: 1, f: [-1, 1, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0] }));
module.exports = { TCore, l, q, own };
if (require.main === module) {
  const h = +process.argv[2] || 6, c = new TCore({ l, q, rate: 48000, vol: 1, first: [{ t: "go", h, seed: 7 + h, k: 0, a: own(), w: [0, 0] }] }), f = new Float32Array(960);
  let t = Date.now(), s = 0; for (let i = 0; i < 1000; i++) { c.tick(f, 0, 959 | 1023); for (const x of f) s += x * x; }
  console.log("v23 alone: 10 s in", Date.now() - t, "ms, rms", Math.sqrt(s / 960000).toFixed(4));
  const a = own(); a[2] = { own: 0, f: [42, 1, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 0.3, 0] };
  c.cmd({ t: "set", a, w: [0, 0], wipe: 1 });
  t = Date.now(); s = 0; for (let i = 0; i < 1000; i++) { c.tick(f, 0, 959 | 1023); for (const x of f) s += x * x; }
  console.log("with one of Glag's: 10 s in", Date.now() - t, "ms, rms", Math.sqrt(s / 960000).toFixed(4), "channel", c.q.lq_channel(2), "look", c.look().sn.map((x) => x.toFixed(3)).join(" "));
}

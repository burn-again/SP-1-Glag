/* node t/wsame.js V23.wasm [A OF]: the page's own copy of v23, untouched and through core.js's path, against the wasm of v23's page: every sample of 12 s, 16 harbors, 3 stops */
const fs = require("fs"), b = __dirname + "/../build/", M = (f) => new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(f)), {}).exports, A = M(process.argv[2]), L = M(b + "l.wasm");
const SET = [[0, 0], [1, 0], [2, 0], [3, 1], [9, 0], [4, 1], [5, 50], [13, 0], [6, 0.85], [7, 0], [8, 2], [10, 16], [11, 1], [12, 1], [14, 1], [15, 1], [16, 1], [17, 1], [18, 1], [19, 1]];
let bad = 0, runs = 0;
for (let h = +(process.argv[3] || 0); h < 16; h += +(process.argv[4] || 1)) for (const k of [0, -3, 3]) {
  A.lw_source(0); for (const [i, v] of SET) A.lw_cfg(i, v); A.lw_play(1); A.lw_volume(0.7); A.lw_time_set(2 ** k); A.lw_init(7 + h);
  for (let g = 0; g < 17; g++) { L.lc_part(g, 1, 1); if (g < 13) L.lc_slim(g, 0, 0, 0, 1, 1, 1); } for (let e = 0; e < 6; e++) L.lc_fx(e, 0); L.lc_amount(0, 0, -1, 2);
  L.lw_time_set(2 ** k); L.lc_look(1); L.lc_init(7 + h);
  let d = 0; for (let t = 0; t < 1200; t++) { const f = [8, 4, 2, 1].map((x) => h & x ? 1 : 0); A.lw_faders(...f); L.lw_faders(...f); const p = new Float32Array(A.memory.buffer, A.lw_render(), 960), q = new Float32Array(L.memory.buffer, L.lc_tick(), 960); for (let i = 0; i < 960; i++) if (p[i] !== q[i]) d++; }
  runs++; if (d) { bad++; console.log("harbor", h, "stop", k, "differs in", d); }
}
console.log(runs - bad, "of", runs, "the same");

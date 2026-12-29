/* node t/poly.js: how many notes each part has sounding at once when one begins (nine times in ten no more than that): build/poly.json */
const fs = require("fs"), b = __dirname + "/../build/", l = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(b + "l.wasm")), {}).exports, out = [];
const ev = new Float32Array(l.memory.buffer, l.lc_ev(), 2304);
for (let h = 0; h < 16; h++) {
  const n = {}, c = {};
  for (const [k, s] of [[0, 30], [3, 15], [-3, 40]]) {
    l.lw_time_set(Math.pow(2, k)); l.lc_quiet(1); l.lc_init(7 + h); const on = [];
    for (let t = 0; t < 100 * s; t++) {
      l.lw_faders(...[8, 4, 2, 1].map((x) => h & x ? 1 : 0)); l.lc_tick(); const m = l.lc_evn();
      for (let i = 0; i < m; i++) { const [, kd, g, , , sec, id] = ev.subarray(9 * i, 9 * i + 9);
        if (kd === 4) c[t] = 1;
        if (kd === 1) { const x = on.find((y) => y.id === id); if (x) x.e = t; }
        if (kd === 0) { on.push({ g, id, t, e: t + Math.min(3, sec) * 100 }); (n[g] = n[g] || []).push(on.filter((y) => y.g === g && y.e > t).length); } }
      if (t % 200 === 0) for (let i = on.length; i--;) if (on[i].e < t) on.splice(i, 1);
    }
  }
  const r = {}; for (const g in n) { n[g].sort((a, b) => a - b); r[g] = n[g][Math.floor(0.9 * (n[g].length - 1))]; }
  out.push(r); console.log(h, JSON.stringify(r));
}
fs.writeFileSync(b + "poly.json", JSON.stringify(out));

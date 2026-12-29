/* node t/hang.js A OF: each harbor with its stand-ins (no pad, no wind: they hold by nature), 20 s of its notes and then no more: how quiet is it 6 s and 12 s later? And every player that is
 * offered for the harbor's first line, the same */
const { chromium } = require("playwright"), f = "file://" + require("path").resolve(__dirname + "/../build/side-c.html"), A = +process.argv[2], N = +process.argv[3];
(async () => {
  const b = await chromium.launch(), p = await b.newPage(); p.on("pageerror", (e) => console.log("ERROR", e.message)); await p.goto(f); await p.waitForFunction(() => sc().weight, null, { timeout: 60000 }); await p.waitForTimeout(500);
  for (let h = A; h < 16; h += N) console.log(h, await p.evaluate(async (h) => {
    const s = sc(), id = s.est.id = 1e6 + h, T = await s.tape(h, 0, id), q = new WebAssembly.Instance(new WebAssembly.Module(s.wasmQ), {}).exports, M = (p, x) => new Float32Array(q.memory.buffer, p, x); q.lq_init(1);
    const ev = M(q.lq_ev(), 2304), ct = M(q.lq_ctl(), 160), sp = M(q.lq_space(), 6), out = [];
    const run = (L) => {
      const a = s.told(h, (g) => L[g]).a; for (let g = 0; g < 17; g++) q.lq_set(g, 0, -1); a.forEach((x, g) => x.f.forEach((v, i) => { if (i) q.lq_set(g, i, v); })); a.forEach((x, g) => q.lq_set(g, 0, x.f[0]));
      if (T.les) M(q.lq_les(), 48).set(T.les); q.lq_world(2, h === 1 ? 1 : 0); q.lq_init(5); const e = [0, 0, 0];
      for (let i = 0; i < 3200; i++) { const [m, x, c, y] = T.a[Math.min(i, 1999)]; if (i < 2000) ev.set(x); ct.set(c); sp.set(y); const o = M(q.lq_tick(i < 2000 ? m : 0), 960); let z = 0; for (const v of o) z += v * v; if (i < 2000) e[0] += z / 2000; else if (i >= 2600 && i < 2700) e[1] += z / 100; else if (i >= 3100) e[2] += z / 100; }
      return e.map((v) => +(10 * Math.log10(v / 960 + 1e-12)).toFixed(0));
    };
    const L = s.standins(h, 0, () => false); for (const t of s.H[h].parts) if (t.g === 0 || t.t === "noise") L[t.g] = { ...s.ZERO, i: 300 + 99, m: 1 };
    for (const t of s.H[h].parts) if (t.g === 0 || t.t === "noise") L[t.g] = { ...s.ZERO, m: 1 };
    out.push("stand-ins " + run(L).join("/"));
    const t = s.H[h].parts.find((x) => x.t === "line" && Object.keys(x.fix).length); if (t && h % 3 === 0) for (const i of Object.keys(t.fix)) { const K = {}; for (const x of s.H[h].parts) K[x.g] = { ...s.ZERO, m: 1 }; K[t.g] = { ...s.ZERO, i: +i }; const r = run(K); if (r[2] > -75) out.push(`${i}: ${r.join("/")}`); }
    return out.join("; ");
  }, h));
  await b.close();
})();

/* node t/ctx_grab.js A OF: for each harbor, all slim and three shuffles of it: every dial of every part at both ends, as the page would tell the engine (build/ctx{h}.json, for t/ctx.js) */
const { chromium } = require("playwright"), fs = require("fs"); (async () => {
  const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 1100, height: 900 } }); p.on("pageerror", (e) => console.log("ERR", e.message));
  await p.goto("file://" + require("path").resolve(__dirname + "/../build/side-c.html"));
  for (let h = +process.argv[2]; h < 16; h += +process.argv[3]) {
    await p.click("#h" + h); await p.waitForTimeout(900); const out = [];
    const all = async (name) => out.push(await p.evaluate((name) => {
      const s = window.sc(), h = s.set, get = (g) => s.part(h, g), told = (g, d) => s.told(h, (x) => x === g ? { ...get(x), ...d } : get(x), null), r = { name, code: s.line(h), base: told(-1), dials: [] };
      const ENDS = { lp: "lp", hp: "hp", oct: [-1, 1], tone: [-0.6, 0.6], len: [-0.6, 0.6], echo: [-0.6, 0.6], verb: [-0.6, 0.6], chr: [0, 1], rot: [1, 2], n: [1, 2] };
      for (const t of s.H[h].parts) { if (t.z || t.rel[3] <= -36 || t.glag !== undefined) continue; for (const k in ENDS) { const p = get(t.g); if (p.i === -1 || !s.dialOf(t, p, k)) continue; const v = ENDS[k] === k ? [k === "lp" ? s.toCut(k, t, p, 6) : s.toCut(k, t, p, 94)] : ENDS[k]; for (const x of v) r.dials.push([t.g, k, told(t.g, { [k]: x })]); } }
      const w0 = (s.E[h] || {}).w || {}; for (const k of ["echo", "verb"]) for (const x of [-0.6, 0.6]) r.dials.push([-1, k, s.told(h, get, null, { ...w0, [k]: x })]);
      return r;
    }, name));
    if (h !== 1) { await p.click("#slim"); await p.waitForTimeout(1500); await all("slim"); }
    for (let i = 0; i < 3; i++) { const was = await p.inputValue("#code"); await p.click("#shuffle"); await p.waitForFunction((w) => document.getElementById("code").value !== w, was, { timeout: 9000 }).catch(() => console.log(h, "shuffle", i, "did nothing")); await p.waitForTimeout(700); await all("shuffle " + i); }
    fs.writeFileSync(__dirname + `/../build/ctx${h}.json`, JSON.stringify(out)); console.log(h, out.map((o) => o.dials.length).join(" "), out[out.length - 1].code);
  } await b.close(); })();

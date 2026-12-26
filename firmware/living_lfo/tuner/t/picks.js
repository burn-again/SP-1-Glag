/* node t/picks.js: what the page tells the engine once each harbor has its cheap stand-ins, each part by itself -> build/picks.json (for quick.js) */
const { chromium } = require("playwright"), f = "file://" + require("path").resolve(__dirname + "/../build/side-c.html");
(async () => {
  const b = await chromium.launch(), p = await b.newPage(); p.on("pageerror", (e) => console.log("ERROR", e.message)); await p.goto(f);
  const r = await p.evaluate(() => { const s = sc(), o = []; for (let h = 0; h < 16; h++) { const L = s.standins(h, 0, (t) => t.glag !== undefined); for (const t of s.H[h].parts) if (L[t.g].i >= 0 && !L[t.g].m) o.push({ h, g: t.g, n: t.n, i: L[t.g].i, cut: [s.toCut("lp", t, L[t.g], 60), s.toCut("lp", t, L[t.g], 5), s.toCut("hp", t, L[t.g], 40), s.toCut("hp", t, L[t.g], 95)], ...s.told(h, (g) => L[g], (x) => x.g !== t.g) }); } return o; });
  require("fs").writeFileSync(__dirname + "/../build/picks.json", JSON.stringify(r)); console.log(r.length, "players"); await b.close();
})();

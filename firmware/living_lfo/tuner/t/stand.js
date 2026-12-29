/* node t/stand.js A OF: in the page, every harbor: what v23 takes, what Cheap stand-ins brings it to, and the code read back; then undo */
const { chromium } = require("playwright"), f = "file://" + require("path").resolve(__dirname + "/../build/side-c.html"), A = +process.argv[2], N = +process.argv[3];
(async () => {
  const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 1000, height: 900 } }); p.on("pageerror", (e) => console.log("ERROR", e.message));
  await p.goto(f);
  for (let h = A; h < 16; h += N) {
    await p.evaluate((h) => document.getElementById("h" + h).click(), h);
    await p.waitForFunction((h) => sc().weight && sc().weight.h === h, h, { timeout: 60000 });
    const v = await p.evaluate(() => sc().weight.avg);
    await p.click("#stand"); await p.waitForFunction(() => /\.$/.test(document.getElementById("smsg").textContent), null, { timeout: 60000 });
    await p.waitForFunction(() => Object.values(sc().weight.p).length && sc().weight.fx === 0 || sc().weight.avg < 100, null, { timeout: 60000 }).catch(() => {});
    await p.waitForTimeout(1200);
    const r = await p.evaluate(() => { const s = sc(), c = document.getElementById("code").value, g = s.parse(c), e = s.E[g.h]; const same = JSON.stringify(Object.keys(e).sort().map((k) => [k, s.line(g.h)])) && s.line(g.h) === c; const w = s.weight;
      return { avg: w.avg, top: w.top, brain: w.brain, space: w.space, fx: w.fx, p: w.p, code: c, odd: g.odd, same, msg: document.getElementById("smsg").textContent, diff: Object.keys(e).filter((k) => k !== "w" && JSON.stringify({ ...s.ZERO, ...e[k] }) !== JSON.stringify({ ...s.ZERO, ...g.out[k] })) }; });
    console.log(`${h.toString(2).padStart(4, "0")} v23 ${v.toFixed(0)} -> ${r.avg.toFixed(1)}/${r.top.toFixed(1)} (engine ${r.brain.toFixed(1)}, fx ${r.fx})${r.odd.length || r.diff.length ? " CODE DIFFERS " + r.odd + "|" + r.diff : ""}\n     ${r.code}`);
    await p.click("#undo"); if (await p.evaluate((h) => !!sc().E[h], h)) console.log("UNDO left something");
  }
  await b.close();
})();

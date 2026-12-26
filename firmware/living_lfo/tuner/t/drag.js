/* node t/drag.js A OF: in the page, with sound on, every harbor given its cheap stand-ins: each part's volume and cuts dragged. How long from the hand to the engine (the message sent) and until the next picture; whether what
 * it sets is what the slider shows; and that the new players' sliders begin and end where they should */
const { chromium } = require("playwright"), http = require("http"), html = require("fs").readFileSync(__dirname + "/../build/side-c.html");       /* (over http: a file has no audio worklet) */
(async () => {
  const b = await chromium.launch({ args: ["--autoplay-policy=no-user-gesture-required"] }), p = await b.newPage({ viewport: { width: 1000, height: 900 } }); p.on("pageerror", (e) => console.log("ERROR", e.message));
  await p.addInitScript(() => { const P = MessagePort.prototype, o = P.postMessage; window.sent = []; P.postMessage = function (m, ...a) { if (m && m.t === "set") window.sent.push([performance.now(), m]); return o.call(this, m, ...a); }; });
  const w = http.createServer((q, r) => { r.setHeader("content-type", "text/html; charset=utf-8"); r.end(html); }).listen(0); await p.goto(`http://localhost:${w.address().port}/`); await p.click("#start"); await p.waitForTimeout(500);
  if (+process.argv[4]) { const c = await p.context().newCDPSession(p); await c.send("Emulation.setCPUThrottlingRate", { rate: +process.argv[4] }); }
  for (let h = +process.argv[2]; h < 16; h += +process.argv[3]) {
    await p.evaluate((h) => { document.getElementById("h" + h).click(); const s = sc(), L = s.standins(h, 0, (t) => t.glag !== undefined); for (const t of s.H[h].parts) if (L[t.g].i >= 0) { s.E[h] = s.E[h] || {}; s.E[h][t.g] = { i: L[t.g].i }; } document.getElementById("so" + s.H[h].parts.find((t) => t.rel.some((r) => r > -36)).g).click(); document.getElementById("so" + s.H[h].parts.find((t) => t.rel.some((r) => r > -36)).g).click(); }, h);
    const r = await p.evaluate(async (h) => {
      const s = sc(), hand = [], pic = [], odd = [], wait = (ms) => new Promise((r) => setTimeout(r, ms)), frame = () => new Promise((r) => requestAnimationFrame(r));
      for (const t of s.H[h].parts) for (const k of ["g", "lp", "hp"]) {
        const e = document.getElementById(k + t.g); if (!e || e.closest("label").hidden) continue;
        for (const x of k === "g" ? [-4, -12, -24, 0] : k === "lp" ? [90, 50, 5, 100] : [5, 50, 95, 0]) { const n = sent.length, a = performance.now(); e.value = x; e.dispatchEvent(new Event("input")); hand.push((sent.length > n ? sent[sent.length - 1][0] : 1e4) - a); await frame(); pic.push(performance.now() - a); if (+e.value !== x) odd.push(`${t.n} ${k} ${x}->${e.value}`); }
        await wait(230); const v = s.part(h, t.g)[k]; if (+e.value !== (k === "lp" ? 100 : 0) || v) odd.push(`${t.n} ${k} at rest ${e.value} ${v}`);
      }
      const q = (l, x) => l.sort((a, b) => a - b)[Math.floor(x * (l.length - 1))]; return { n: hand.length, hand: [q(hand, 0.5), q(hand, 1)], pic: [q(pic, 0.5), q(pic, 1)], odd };
    }, h);
    console.log(`${String(h).padStart(2)}: ${r.n} moves; to the engine ${r.hand.map((x) => x.toFixed(1)).join(", most ")} ms; next picture ${r.pic.map((x) => x.toFixed(0)).join(", most ")} ms${r.odd.length ? "  ODD " + r.odd.join("; ") : ""}`);
  }
  await b.close(); w.close();
})();

/* node t/look.js DIR: the page in Chromium: errors, sideways scroll, small type, small buttons, pictures */
const { chromium } = require("playwright"), f = "file://" + require("path").resolve(__dirname + "/../build/side-c.html"), dir = process.argv[2];
(async () => {
  const b = await chromium.launch(), bad = [];
  for (const [w, h] of [[360, 740], [390, 844], [720, 900], [1200, 850]]) {
    const p = await b.newPage({ viewport: { width: w, height: h } }); p.on("pageerror", (e) => bad.push(w + ": " + e.message)); p.on("console", (m) => { if (m.type() === "error" && !/fonts|ERR_/.test(m.text())) bad.push(w + " console: " + m.text()); });
    await p.goto(f); await p.waitForFunction(() => sc().weight, null, { timeout: 30000 });
    if (w === 390 || w === 1200) { await p.waitForTimeout(3500); await p.screenshot({ path: `${dir}/c${w}.png`, fullPage: true }); await p.screenshot({ path: `${dir}/v${w}.png` }); }
    for (const hb of [6, 9, 0, 1]) {
      await p.click("#h" + hb); await p.waitForTimeout(150);
      const r = await p.evaluate(() => { const o = []; if (document.documentElement.scrollWidth > innerWidth) o.push("scrolls sideways " + document.documentElement.scrollWidth);
        for (const e of document.querySelectorAll("body *")) { if (!e.offsetParent || !e.childNodes.length) continue; const own = [...e.childNodes].some((n) => n.nodeType === 3 && n.textContent.trim()); if (own && parseFloat(getComputedStyle(e).fontSize) < 13) o.push("small type " + e.tagName + " " + e.textContent.slice(0, 30)); if ((e.tagName === "BUTTON" || e.tagName === "SELECT") && e.getBoundingClientRect().height < 43.5) o.push("low " + e.tagName + " " + e.id + " " + e.getBoundingClientRect().height); const r = e.getBoundingClientRect(); if (r.right > innerWidth + 1) o.push("past the edge: " + e.tagName + " " + e.id + " " + e.className); }
        return [...new Set(o)].slice(0, 8); });
      for (const x of r) bad.push(`${w}, harbor ${hb}: ${x}`);
    }
    await p.close();
  }
  console.log(bad.length ? bad.join("\n") : "clean"); await b.close();
})();

const { chromium } = require("playwright"), fs = require("fs");
(async () => {
  const b = await chromium.launch(), p = await b.newPage(); p.on("pageerror", e => console.log("ERR", e.message));
  await p.goto("file://@HERE@/sc.html"); await p.waitForTimeout(800);
  await p.fill("#paste", fs.readFileSync("codes.txt", "utf8")); await p.click("#load"); await p.waitForTimeout(800);
  const out = {};
  for (const c of fs.readFileSync("codes.txt", "utf8").trim().split("\n")) {
    const w = c.split("|")[1].slice(0, 4), h = parseInt(w, 2); await p.click("#h" + h); await p.waitForTimeout(250);
    out[w] = await p.evaluate(() => JSON.parse(JSON.stringify(window.__go())));
    out[w].name = await p.evaluate((h) => window.__H[h].name || window.__H[h].n, h);
  }
  fs.writeFileSync("go.json", JSON.stringify(out)); console.log(JSON.stringify(out["0101"]).slice(0, 1500)); console.log(Object.entries(out).map(([k, v]) => k + " " + v.name + " own:" + v.a.filter(x => x.own).length + " inst " + v.a.map(x => x.f[0]).join(",")).join("\n"));
  await b.close();
})();

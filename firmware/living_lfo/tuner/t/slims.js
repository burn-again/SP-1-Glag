/* node t/slims.js: the page with slim copies and effects: every harbor slimmed and undone; codes there and back, older codes; the effects' lists; what the totals say */
const { chromium } = require("playwright"), f = "file://" + require("path").resolve(__dirname + "/../build/side-c.html");
let bad = 0; const ok = (n, v, x = "") => { if (!v) bad++; console.log(v ? "ok  " : "BAD ", n, v ? "" : JSON.stringify(x)); };
(async () => {
  const b = await chromium.launch(), p = await b.newPage({ viewport: { width: 1100, height: 900 } }); p.on("pageerror", (e) => { bad++; console.log("ERROR", e.message); });
  await p.goto(f); const code = () => p.inputValue("#code"), pts = async () => { await p.waitForFunction(() => /points/.test(document.getElementById("cost").textContent), null, { timeout: 30000 }); await p.waitForTimeout(150); return +/([\d.]+) points/.exec(await p.textContent("#cost"))[1]; };
  const all = [];
  for (let h = 0; h < 16; h++) {
    await p.click("#h" + h); await p.waitForTimeout(500); const was = await pts(), c0 = await code();
    await p.click("#slim"); if (h === 1) { ok("Lesnoto says there is nothing to slim", /Glag’s own/.test(await p.textContent("#smsg"))); continue; }
    await p.waitForFunction(() => /^Slim copies, about/.test(document.getElementById("smsg").textContent), null, { timeout: 30000 }); await p.waitForTimeout(1200); const now = await pts(), c = await code(); all.push(c);
    const said = +/about (\d+)/.exec(await p.textContent("#smsg"))[1]; ok(`${h}: ${was} -> ${now}, said ${said}`, now < 0.25 * was && Math.abs(said - now) <= 1.01, c);
    const own = await p.evaluate(() => [...document.querySelectorAll("#quads select[id^=i]")].filter((e) => e.value === "-1").length); ok(`${h}: none left`, own === 0, own);
    await p.click("#undo"); ok(`${h}: undone`, (await code()) === c0, await code());
  }
  await p.fill("#paste", all.join("\n")); await p.click("#load"); await p.waitForTimeout(600); await p.click("#copyall").catch(() => {});
  for (const c of all) { const h = parseInt(c.split("|")[1], 2); await p.click("#h" + h); const x = await code(), s = (t) => t.replace(/\|cpu=.*/, ""); if (s(x) !== s(c)) ok(`${h} reads back`, false, [x, c]); }
  ok("all fifteen read back", true);
  const back = async (c) => { await p.fill("#paste", c); await p.click("#load"); await p.waitForTimeout(400); return code(); };
  const strip = (t) => t.replace(/\|cpu=.*/, "");
  for (const c of ["QC1|1001C|mel=slim,-3dB,lp900,oct+1,echo+0.2|bass=slim,lp80,hp30|fx=echo:glag,room:chamber,drive:fuzz*3,time:1/8.", "QC1|1001C|fx=room:none,chorus:juno,tape:none", "QC1|1001C|fx=room:bloom,drive:xor", "QC1|1001C|mel=Flute,match+4.9|wind=slim,tone+0.2"]) { const x = strip(await back(c)); ok("same back: " + c, x === c, x); }
  console.log("  old:", strip(await back("QC1|1001C|wind=light copy|world=echo+0.2,room-0.1")), await p.textContent("#lmsg"));
  await b.close(); console.log(bad ? bad + " bad" : "all good");
})();

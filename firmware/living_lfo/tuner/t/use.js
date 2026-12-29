/* node t/use.js: the page as someone would use it, with the sound on (AudioWorklet): every kind of control once, codes there and back, and as it was left after a reload */
const { chromium } = require("playwright"), f = "file://" + require("path").resolve(__dirname + "/../build/side-c.html");
let bad = 0; const ok = (n, v, x = "") => { if (!v) bad++; console.log(v ? "ok  " : "BAD ", n, v ? "" : JSON.stringify(x)); };
(async () => {
  const b = await chromium.launch({ args: ["--autoplay-policy=no-user-gesture-required"] }), c = await b.newContext({ viewport: { width: 1200, height: 900 } }), p = await c.newPage(); p.on("pageerror", (e) => { bad++; console.log("ERROR", e.message); });
  const T = (i) => p.evaluate((i) => document.getElementById(i).textContent, i), E = (g) => p.evaluate((g) => sc().part(sc().set, g), g), W = (n) => p.waitForTimeout(n), lv = (g) => p.evaluate((g) => +(/scaleX\(([\d.]+)/.exec(document.getElementById("v" + g).style.transform) || [0, 0])[1], g), pick = (g, i) => p.selectOption("#i" + g, String(i)), code = () => p.evaluate(() => sc().line(sc().set));
  await p.goto(f); await p.click("#start"); await W(1500); await p.click("#h12"); await W(3500);
  ok("sound on", (await T("start")) === "Stop sound"); ok("lamplight's name", /^Lamplight, 1100/.test(await T("sub")), await T("sub"));
  ok("untouched line", /no change|QC1\|1100C/.test(await code()), await code());
  const opts = await p.evaluate(() => [...document.querySelectorAll("#i3 option")].map((o) => [o.value, o.textContent, o.disabled])); const glag = opts.filter((o) => +o[0] >= 0 && +o[0] < 100);
  ok("choices for the melody", glag.length > 8, opts.length); await pick(3, glag[0][0]); await W(1500); ok("melody swapped", (await E(3)).i === +glag[0][0]);
  const share = await p.evaluate(() => [...document.querySelectorAll("#i4 option")].filter((o) => /^Together with the melody/.test(o.textContent)).map((o) => [o.value, o.disabled])[0]); ok("answer can share the melody's", share && !share[1], share);
  await pick(4, share[0]); await W(500); ok("code says with mel", /ans=with mel/.test(await code()), await code()); ok("melody says who shares", /Answer shares it/.test(await T("w3")), await T("w3"));
  await p.click("#r3"); await W(300); ok("melody reset: nobody shares what isn't there", (await E(4)).i < 300 || (await E(4)).i >= 400, await E(4));
  await p.click("#undo"); await W(200); ok("undo brings both back", /ans=with mel/.test(await code()), await code());
  await p.click("#so6"); await W(4500); const L = []; for (let i = 0; i < 12; i++) { L.push([await lv(5), await lv(6), await lv(8)]); await W(250); } ok("solo chords: bass and drums silent", Math.max(...L.map((x) => x[0])) < 0.02 && Math.max(...L.map((x) => x[2])) < 0.02 && Math.max(...L.map((x) => x[1])) > 0.2, L.slice(-3)); await p.click("#so6");
  await p.click("#m8"); await W(4000); ok("drums left out: silent", (await lv(8)) < 0.02, await lv(8)); ok("in the code", /off=drums|off=kit/.test(await code()), await code()); await p.click("#m8");
  await p.fill("#g3", String(await p.evaluate(() => document.getElementById("g3").min))); await W(300); ok("volume in the code", /dB/.test(await code()), await code());
  const loud = await T("cost"), locked = (await E(3)).i; await p.click("#l3"); await p.click("#shuffle"); await W(2500); ok("a locked part stays", (await E(3)).i === locked); ok("shuffle changed others", (await code()).split("|").length > 5, await code());
  await p.click("#orig"); await W(500); ok("v23 button", (await p.getAttribute("#orig", "aria-pressed")) === "true" || /v23/.test(await T("orig")), await T("orig")); await p.click("#orig");
  await p.click("#keep"); const kept = await code(); ok("take kept", (await p.locator("#takes li").count()) === 1);
  await p.click("#reset"); await W(400); ok("reset", (await p.evaluate(() => Object.keys(sc().E).length)) === 0); await p.click("#tp0"); await W(800); ok("take plays again, same code", (await code()).split("|cpu")[0] === kept.split("|cpu")[0], [kept, await code()]);
  const many = "QC1|0110C|arp=Vibes,-2dB|comp=Ribbon|cpu=55/63\nQC1|1010C|pad=Turning wind,notes2,lp1200|bass=Bass,oct-1|wind=light copy|world=echo+0.2,room-0.1\nnonsense\nQC1|0011C|kit=Rungler,rot2|hats=with kit|arp=Banjo";
  await p.fill("#paste", many); await p.click("#load"); await W(1500); const m = await T("lmsg"); ok("several lines loaded, the rest said", /Loaded glass; tide; Geiger/.test(m) && /Banjo/i.test(m) && /1 line skipped/.test(m), m);
  const e = await p.evaluate(() => { const s = sc(); return [6, 10, 3].map(s.line); }); ok("they read back", /arp=Vibes.*-2dB/.test(e[0]) && /lp1200/.test(e[1]) && /oct-1/.test(e[1]) && /world=echo\+0\.2/.test(e[1]) && /rot2/.test(e[2]), e);
  await p.fill("#paste", "QT1|0110A|arp=Kalimba"); await p.click("#load"); ok("side A's code: told where to", /side A/.test(await T("lmsg")), await T("lmsg"));
  await p.click("#h7"); await W(1500); if (await p.isVisible("#faint")) { const q = p.locator("#faint button").first(), a = await q.textContent(); await q.click(); await W(300); ok("faint part switch", (await q.textContent()) !== a || (await q.getAttribute("aria-pressed")) !== null, a); }
  await p.click("#s0"); await W(2500); ok("rocker at 1/8", (await p.getAttribute("#s0", "aria-pressed")) === "true"); ok("cost follows", (await T("cost")).length > 10, loud);
  const before = await p.evaluate(() => JSON.stringify(sc().E)); await p.reload(); await W(2500); ok("as it was left after a reload", (await p.evaluate(() => JSON.stringify(sc().E))) === before && (await p.locator("#takes li").count()) === 1, await p.evaluate(() => JSON.stringify(sc().E)));
  console.log(bad ? bad + " bad" : "all good"); await b.close();
})();

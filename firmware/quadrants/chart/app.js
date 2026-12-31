{
const $ = (i) => document.getElementById(i), esc = (s) => String(s).replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`), S01 = (x) => x * x * (3 - 2 * x), up16 = [...Array(16).keys()];
const KEY = "harbor-chart-1", P = Object.fromEntries(PIECES.map((p) => [p.id, p])), DARK = { a0110: "a0110d", a0111: "a0111d", a1110: "a1110n", c1111: "c1111n" }, HALF = new Set(Object.values(DARK));
/* the proposal, 0000 to 1111: the song at x8 and the ambience at 1/8 */
const PLAN = [["a0000", "c0000"], ["c1001", "n9"], ["a0010", "c0010"], ["c0011", "n5"], ["a0100", "c0100"], ["a0101", "c0101"], ["a0110", "c0110"], ["a0111", "c0111"], ["c1100", "c1000"], ["a1001", "n2"], ["a1010", "c1010"], ["a1011", "c1011"], ["a1100", "n4"], ["a1101", "n10"], ["a1110", "n8"], ["c1111", "n1"]];
const MOVE = { c1001: -1, c1111: -1, c1111n: -1, a0010: 1, c1100: -3 }, STAY = new Set(["c1010", "n2", "n3"]);      /* songs that move, for their neighbors; tide is the user's own score, and Sandpile's notes don't follow */
const AMB = new Set(["c0000", "c0010", "c0100", "c0101", "c0110", "c0111", "c1000", "c1010", "c1011", ...PIECES.filter((p) => p.k === "B").map((p) => p.id)]);
const KN = ["C", "D♭", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B"], SC = { Dorian: [0, 2, 3, 5, 7, 9, 10], Aeolian: [0, 2, 3, 5, 7, 8, 10], minor: [0, 2, 3, 5, 7, 8, 10], Phrygian: [0, 1, 3, 5, 7, 8, 10], Ionian: [0, 2, 4, 5, 7, 9, 11], major: [0, 2, 4, 5, 7, 9, 11], Lydian: [0, 2, 4, 6, 7, 9, 11], altered: [0, 1, 3, 4, 6, 8, 10], "Mixolydian ♭6": [0, 2, 4, 5, 7, 8, 10], "Phrygian dominant": [0, 1, 4, 5, 7, 8, 10], "harmonic minor": [0, 2, 3, 5, 7, 8, 11], hirajoshi: [0, 2, 3, 7, 8], insen: [0, 1, 5, 7, 10], pentatonic: [0, 3, 5, 7, 10], "minor pentatonic": [0, 3, 5, 7, 10] };
const LAB = ["Notes", "Breaks", "Pads", "Drama"], LV = { s: "×8", d: "×1", a: "1/8" }, bits = (h) => h.toString(2).padStart(4, "0"), GRAY = [0, 1, 3, 2], CELLS = GRAY.flatMap((r) => GRAY.map((c) => r << 2 | c));
const OPT = { way: [["amb", "By ambience"], ["direct", "Straight over"]], keys: [["fit", "Matched"], ["own", "As tuned"]], x: [[8, "8"], [14, "14"], [24, "24"]], drift: [[0, "Never"], [1, "1"], [2, "2"], [3, "3"]] };

/* ---- what is kept ---- */
let S = { v: 1, h: PLAN.map((x) => [...x]), way: "amb", keys: "fit", x: 14, drift: 0, t: 0, at: 14 };
const take = (o) => { if (!o || typeof o !== "object") return false; if (Array.isArray(o.h) && o.h.length === 16) S.h = o.h.map((x, i) => { const y = Array.isArray(x) ? x : String(x).split(" "); return [P[y[0]] ? y[0] : PLAN[i][0], P[y[1]] ? y[1] : PLAN[i][1]]; }); for (const k in OPT) if (OPT[k].some((x) => x[0] === o[k])) S[k] = o[k]; S.t = +o.t || 0; return true; };
try { const o = JSON.parse(localStorage.getItem(KEY) || "null"); if (take(o) && up16.includes(o.at)) S.at = o.at; } catch (e) {}
let kept = true, db = null, dbs = 0, saveT = 0;
const store = () => { try { localStorage.setItem(KEY, JSON.stringify(S)); kept = true; } catch (e) { kept = false; } }, body = () => ({ h: S.h.map((x) => x.join(" ")), way: S.way, keys: S.keys, x: S.x, drift: S.drift, t: S.t });
const where = () => { $("where").textContent = dbs > 0 ? "Your swaps are kept with the page, and I can read them when you ask in the chat." : kept ? "Your swaps are kept in this browser." : "This browser keeps nothing, so copy the chart before you leave."; };
const push = async () => { if (dbs < 1) return; for (let n = 0; n < 2; n++) try { await db.doc("chart/state").set(body()); return; } catch (e) { await new Promise((r) => setTimeout(r, 900)); } dbs = -1; where(); };
const save = () => { S.t = Date.now(); store(); clearTimeout(saveT); saveT = setTimeout(push, 400); };
const join = async () => {
  where(); const lost = () => { dbs = -1; where(); };
  try { db = window.claude && claude.use ? await claude.use("db") : null; if (!db) return lost();
    db.collection("chart").onSnapshot((s) => { const d = s.docs.find((x) => x.id === "state"), b = d && d.data(), t = (b && +b.t) || 0; if (t > S.t) { take(b); store(); all(); step(); } if (s.metadata.fromCache || s.metadata.hasPendingWrites) return; const was = dbs; dbs = 1; where(); if (was < 1 && S.t > t) push(); }, lost);
  } catch (e) { lost(); }
};

/* ---- keys: a song moves for its neighbors, an ambience to where its sounding notes agree best with the song's ---- */
const mod = (x) => ((x % 12) + 12) % 12, move = (id) => S.keys === "fit" ? MOVE[id] || 0 : 0, scale = (id, t) => new Set((SC[P[id].scale] || SC.minor).map((x) => mod(x + P[id].root + t))), shared = (a, b) => [...scale(a, move(a))].filter((x) => scale(b, move(b)).has(x)).length;
const fit = (a, s) => {
  if (S.keys !== "fit" || STAY.has(a) || P[a].k === "A" || (P[a].root === P[s].root && P[a].scale === P[s].scale && !move(s))) return 0;
  const A = NOTES[a], B = NOTES[s], st = move(s), T = scale(s, st); let top = -9, to = 0;
  for (let t = -6; t < 6; t++) { let i = 0, x = 0, y = 0, z = 0; for (let k = 0; k < 12; k++) { const u = A[mod(k - t)], v = B[mod(k - st)]; if (T.has(k)) i += u; x += u * v; y += u * u; z += v * v; } const q = i + 0.5 * x / Math.sqrt(y * z) - 0.015 * Math.abs(t - st); if (q > top + 1e-9) { top = q; to = t; } }
  return to;
};
const slot = (h, e) => { const [s, a] = S.h[h], id = e === "s" ? s : e === "a" ? a : DARK[s]; if (!id) return null; const tr = e === "a" ? (HALF.has(id) || !AMB.has(id) ? move(id) : fit(id, s)) : move(id); return { h, e, id, tr, key: [h, e, id, tr].join() }; };
const keyOf = (id, tr) => KN[mod(P[id].root + tr)] + " " + P[id].scale, semi = (t) => t ? `${t > 0 ? "up" : "down"} ${Math.abs(t)} half step${Math.abs(t) > 1 ? "s" : ""}` : "";
const side = (p) => ({ A: "side A", C: "side C", B: "noise" })[p.k], stars = (id) => RATE[id] ? RATE[id] + "★" : "not rated", opened = (id) => RATE[id] && RATE[id] < 4;

/* ---- the sound ---- */
let ctx = null, node = null, eng = null, on = false, started = false, goal = { h: S.at, e: "s" }, cur = null, sent = null, cross = null, last = -1, p_ = -1, T_ = 0, sentAll = {}, holdT = 0, until = 0, trouble = "";
const send = (m) => node && node.port.postMessage(m), want = () => slot(goal.h, goal.e) || slot(goal.h, "s");
const msg = (s) => { const p = P[s.id], g = GAIN[s.id + s.tr] || 1; return { ...p, g: p.g * g, tr: s.tr, root: mod(p.root + s.tr) }; };
const GL = { down: ["swell", "freeze", "below"], up: ["grains", "back", "swell"], sea: ["freeze", "grains", "below", "swell"], any: ["swell", "freeze", "grains", "below", "back", "turns", "slice"] }; let glueWas = "";
const glue = (a, b) => { const l = (S.way === "direct" && a.h !== b.h && a.e !== "a" && b.e !== "a" ? GL.any : a.e === "a" && b.e === "a" ? GL.sea : b.e === "a" ? GL.down : GL.up).filter((g) => g !== glueWas); return glueWas = l[Math.floor(Math.random() * l.length)]; };
/* the next leg to where the rocker and the sliders point: into another harbor by its ambience, which stays alone for a moment before the song */
const step = () => {
  clearTimeout(holdT); if (!on || !started || !cur || cross) return show();
  const w = want(); if (w.key === cur.key) { if (sent && sent.key !== cur.key) { send({ t: "nonext" }); sent = null; } return show(); }
  if (cur.h === w.h && performance.now() < until) { holdT = setTimeout(step, until - performance.now() + 20); return show(); }
  let n = w; if (S.way === "amb" && cur.h !== w.h && w.e !== "a") n = slot(w.h, "a");
  if (!sent || sent.key !== n.key) { sent = n; sentAll[n.key] = n; send({ t: "next", id: n.key, p: msg(n), glue: glue(cur, n) }); send({ t: "cross", x: S.x }); }
  show();
};
const heard = (m) => {
  if (m.e === "cross") { cross = sentAll[m.id]; p_ = 0; show(); }
  else if (m.e === "in") { if (cur && cur.h !== sentAll[m.id].h) last = cur.h; cur = sentAll[m.id]; cross = null; p_ = -1; T_ = 0; S.at = goal.h; store(); if (sent && sent.key !== cur.key) return show(); sent = null; const w = want(); until = w.key !== cur.key && w.h === cur.h && cur.e === "a" ? performance.now() + 5000 : 0; step(); }
  else if (m.s) { T_ = m.t; if (m.p >= 0 || p_ >= 0) { p_ = m.p; tide(); } if (S.drift && on && cur && !cross && T_ >= S.drift * 60 && want().key === cur.key) wander(); }
};
const wander = () => { const n = [1, 2, 4, 8].map((b) => goal.h ^ b).filter((h) => h !== last), h = n[Math.floor(Math.random() * n.length)], r = Math.random(); go(h, r < 0.5 ? "s" : r < 0.65 && DARK[S.h[h][0]] ? "d" : "a"); };
const b64 = (s) => { const b = atob(s), u = new Uint8Array(b.length); for (let i = 0; i < b.length; i++) u[i] = b.charCodeAt(i); return u; };
const load = () => new Promise((ok, no) => { const s = document.createElement("script"); s.src = "engines.js"; s.onload = async () => { try { const m = {}; for (const k of "alqb") { m[k] = await WebAssembly.compile(await new Response(new Blob([b64(ENG[k])]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer()); ENG[k] = ""; } eng = m; ok(); } catch (e) { no(e); } }; s.onerror = no; document.head.append(s); });
const wake = async () => {
  ctx = new (window.AudioContext || window.webkitAudioContext)({ latencyHint: "playback" }); await ctx.audioWorklet.addModule(URL.createObjectURL(new Blob([ENG.worklet], { type: "text/javascript" })));
  node = new AudioWorkletNode(ctx, "playlist", { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2], processorOptions: { mods: eng } }); node.connect(ctx.destination); node.port.onmessage = ({ data }) => heard(data); node.onprocessorerror = () => { trouble = "The sound stopped. Reload the page to start it again."; on = false; show(); }; send({ t: "len", v: 1e9 });
};
const play = async () => {
  on = true; trouble = ""; show(); try { try { navigator.audioSession.type = "playback"; } catch (e) {} if (!ctx) await wake(); await ctx.resume(); } catch (e) { on = false; ctx = node = null; trouble = "This browser wouldn’t start the sound. Try a current Safari, Chrome or Firefox."; return show(); }
  if (!started) { const w = want(); sentAll[w.key] = w; cur = cross = sent = null; until = 0; send({ t: "start", id: w.key, p: msg(w) }); started = true; } send({ t: "on", v: true }); show(); step();
};
const halt = () => { on = false; clearTimeout(holdT); send({ t: "on", v: false }); show(); };
document.addEventListener("visibilitychange", () => { if (!on || !ctx || document.visibilityState !== "visible") return; ctx.resume().catch(() => {}); setTimeout(() => { if (on && ctx.state !== "running") { on = false; trouble = "The phone paused the sound. Press Play to go on."; show(); } }, 800); });
const go = (h, e) => { goal = { h, e: slot(h, e) ? e : e === "d" ? "s" : e }; if (!on) { S.at = h; store(); if (started) started = false; cur = cross = sent = null; } all(); step(); };

/* ---- what is shown ---- */
const tide = () => { for (const h of up16) $("h" + h).style.setProperty("--p", cross ? h === cross.h && cur.h !== h ? S01(p_) : h === cur.h && cross.h !== h ? 1 - S01(p_) : h === cur.h ? 1 : 0 : cur && on && h === cur.h ? 1 : 0); for (const e of "sda") { const b = $("l" + e); if (b) b.style.setProperty("--p", on && cur ? cross && cross.h === goal.h && cross.e === e ? S01(p_) : cur.h === goal.h && cur.e === e ? cross ? 1 - S01(p_) : 1 : 0 : 0); } };
const show = () => {
  const g = $("go"); g.disabled = !eng; g.textContent = !eng ? (trouble ? "No sound" : "Loading") : on ? "Stop" : "Play"; const w = want(), n = P[w.id].name;
  $("now").firstChild.textContent = n; const via = cross || (sent && on ? sent : null);
  $("now").lastChild.textContent = trouble || (!on ? `${bits(w.h)}, ${LV[w.e]}` : !cur ? "Starting" : cur.key === w.key && !cross ? `${bits(w.h)}, ${LV[w.e]}, ${keyOf(w.id, w.tr)}` : via && via.key !== w.key ? `On the way, through ${P[via.id].name}` : cross ? `Coming up, out of ${P[cur.id].name}` : cur.h === w.h ? `Next, after ${P[cur.id].name}` : "Getting ready");
  const L = ["a", "d", "s"].filter((e) => slot(goal.h, e)), i = L.indexOf(goal.e); $("rwd").disabled = i < 1; $("ffwd").disabled = i >= L.length - 1; for (const b of ["rwd", "ffwd"]) $(b).style.opacity = $(b).disabled ? 0.45 : 1;
  for (const e of "sda") { const b = $("l" + e); if (b) { b.classList.toggle("on", goal.e === e); b.setAttribute("aria-pressed", "false"); b.setAttribute("aria-current", goal.e === e ? "true" : "false"); } } tide();
};
const opts = (sel) => [["Ambiences", PIECES.filter((p) => AMB.has(p.id))], ["Songs", PIECES.filter((p) => !AMB.has(p.id) && !HALF.has(p.id))], ["Dark halves", PIECES.filter((p) => HALF.has(p.id))]].map(([l, a]) => `<optgroup label="${l}">${a.sort((x, y) => (RATE[y.id] || 0) - (RATE[x.id] || 0)).map((p) => `<option value="${p.id}"${p.id === sel ? " selected" : ""}>${esc(p.name)}, ${side(p)}, ${stars(p.id)}</option>`).join("")}</optgroup>`).join("");
const all = () => {
  const H = goal.h, focus = document.activeElement && document.activeElement.id;
  for (const h of up16) { const b = $("h" + h), [s, a] = S.h[h], near = [1, 2, 4, 8].includes(h ^ H), o = opened(s) + opened(a); b.className = h === H ? "here" : near ? "near" : ""; b.setAttribute("aria-current", h === H ? "true" : "false"); b.innerHTML = `<i></i><b>${esc(P[s].name)}</b><em>${esc(P[a].name.split(",").slice(0, 2).join(","))}</em><span>${esc(keyOf(s, move(s)).replace(" altered", " alt."))}${o ? ` <u>${o} open</u>` : ""}</span>`; }
  $("name").textContent = P[S.h[H][0]].name; 
  $("lvs").innerHTML = ["s", "d", "a"].map((e) => { const x = slot(H, e); if (!x) return `<div class="lv" style="grid-template-columns:1fr"><button disabled><strong>×1</strong><span><b>No dark half yet</b></span></button></div>`; const p = P[x.id]; return `<div class="lv"${e === "d" ? ' style="grid-template-columns:1fr"' : ""}><button id="l${e}"><i></i><strong>${LV[e]}</strong><span><b>${esc(p.name)}</b><small>${[side(p)[0].toUpperCase() + side(p).slice(1) + (p.code ? " " + p.code : ""), keyOf(x.id, x.tr) + (x.tr ? ` (${semi(x.tr)})` : ""), p.bpm + " BPM", p.load ? Math.round(p.load) + "%" : "", stars(x.id)].filter(Boolean).map(esc).join(", ")}</small></span></button>${e === "d" ? "" : `<label class="sw">Swap<select id="w${e}" aria-label="Swap the ${e === "s" ? "song" : "ambience"} of ${bits(H)}">${opts(x.id)}</select></label>`}</div>`; }).join("");
  $("sls").innerHTML = LAB.map((l, i) => { const b = 8 >> i, n = H ^ b, v = H & b ? 1 : 0; return `<button id="s${i}" aria-label="${l} ${v ? "down" : "up"}, to ${esc(P[S.h[n][0]].name)}"><span>${l}</span><i style="--v:${v}"></i><b>${esc(P[S.h[n][0]].name)}</b><small>${shared(S.h[H][0], S.h[n][0])} of 7 notes</small></button>`; }).join("");
  for (const k in OPT) for (const [v] of OPT[k]) $(`o-${k}-${v}`).setAttribute("aria-pressed", S[k] === v);
  const mean = () => { let s = 0; for (const h of up16) for (const b of [1, 2, 4, 8]) if (!(h & b)) s += shared(S.h[h][0], S.h[h | b][0]); return (s / 32).toFixed(1); }, k = S.keys; S.keys = "fit"; $("avg").textContent = mean(); S.keys = "own"; $("avg0").textContent = mean(); S.keys = k;
  const O = up16.flatMap((h) => [["s", 0], ["a", 1]].filter(([, i]) => opened(S.h[h][i])).map(([e, i]) => [h, e, S.h[h][i]])), up = (h) => LAB.filter((_, i) => h & (8 >> i)), list = (a) => a.length === 4 ? "everything up" : a.length ? a.join(" and ").toLowerCase() + " up" : "everything down";
  $("open").parentNode.querySelector("h2").textContent = O.length ? `${["", "One place is", "Two places are", "Three places are", "Four places are", "Five places are"][O.length] || O.length + " places are"} still open` : "Every place has a piece you rated 4 or more";
  $("open").innerHTML = O.map(([h, e, id]) => `<li><b>${bits(h)}, ${e === "s" ? "a song" : "an ambience"}</b><span>With ${list(up(h))}, ${e === "s" ? `over ${esc(P[S.h[h][1]].name)}` : `under ${esc(P[S.h[h][0]].name)}`}. ${esc(P[id].name)} stands in.</span><button data-h="${h}" data-e="${e}">Go there</button></li>`).join("");
  const used = new Set(S.h.flatMap(([s, a]) => [s, a, DARK[s]])), out = PIECES.filter((p) => !used.has(p.id)); $("left").textContent = out.length ? `Not on the chart: ${out.map((p) => p.name + (["Room tone", "Off-world"].includes(p.name) ? " (" + side(p) + ")" : "")).join("; ")}.` : "";
  $("back").hidden = S.h.every((x, i) => x[0] === PLAN[i][0] && x[1] === PLAN[i][1]);
  if (focus && $(focus) && document.activeElement !== $(focus)) $(focus).focus({ preventScroll: true }); show();
};

/* ---- hands on it ---- */
$("map").innerHTML = CELLS.map((h) => `<button id="h${h}"></button>`).join(""); $("map").onclick = (e) => { const b = e.target.closest("button"); if (b) go(+b.id.slice(1), goal.e); };
$("lvs").onclick = (e) => { const b = e.target.closest("button"); if (b && b.id) go(goal.h, b.id[1]); };
$("lvs").onchange = (e) => { const i = e.target.id === "ws" ? 0 : 1; S.h[goal.h][i] = e.target.value; if (goal.e === "d" && !DARK[S.h[goal.h][0]]) goal.e = "s"; save(); all(); if (!on) { started = false; cur = cross = sent = null; } step(); };
$("sls").onclick = (e) => { const b = e.target.closest("button"); if (b) go(goal.h ^ (8 >> +b.id[1]), goal.e); };
for (const k in OPT) { $("o-" + k).innerHTML = OPT[k].map(([v, l]) => `<button id="o-${k}-${v}">${l}</button>`).join(""); $("o-" + k).onclick = (e) => { const b = e.target.closest("button"); if (!b) return; S[k] = OPT[k].find((x) => `o-${k}-${x[0]}` === b.id)[0]; save(); all(); if (!on && k === "keys") { started = false; cur = cross = sent = null; } step(); }; }
$("open").onclick = (e) => { const b = e.target.closest("button"); if (b) { go(+b.dataset.h, b.dataset.e); $("top").scrollIntoView({ behavior: matchMedia("(prefers-reduced-motion:reduce)").matches ? "auto" : "smooth" }); } };
$("go").onclick = () => on ? halt() : play();
const rock = (d) => { const L = ["a", "d", "s"].filter((e) => slot(goal.h, e)), e = L[L.indexOf(goal.e) + d]; if (e) go(goal.h, e); }; $("rwd").onclick = () => rock(-1); $("ffwd").onclick = () => rock(1);
$("back").onclick = () => { S.h = PLAN.map((x) => [...x]); save(); all(); step(); $("said").textContent = "Back as it was proposed."; };
const text = () => ["HARBOR CHART, keys " + (S.keys === "fit" ? "matched" : "as tuned"), ...up16.map((h) => bits(h) + "  " + ["s", "d", "a"].map((e) => slot(h, e)).filter(Boolean).map((x) => `${LV[x.e]} ${x.id} ${P[x.id].name}${x.tr ? ` (${x.tr > 0 ? "+" : ""}${x.tr})` : ""}`).join("  |  "))].join("\n");
$("copy").onclick = async () => { const t = text(); try { await navigator.clipboard.writeText(t); $("said").textContent = "Copied. You can paste it into the chat."; } catch (e) { const a = document.createElement("textarea"); a.value = t; document.body.append(a); a.select(); const ok = document.execCommand("copy"); a.remove(); $("said").textContent = ok ? "Copied. You can paste it into the chat." : "This browser wouldn’t copy it."; } };
all(); join(); load().then(show, () => { trouble = "The sound didn’t load. Reload the page to try again."; show(); });
}

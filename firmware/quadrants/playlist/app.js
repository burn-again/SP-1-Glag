{
const $ = (i) => document.getElementById(i), esc = (s) => String(s).replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`), clamp = (x, a, b) => x < a ? a : x > b ? b : x, calm = matchMedia("(prefers-reduced-motion:reduce)");
const KEY = "harbor-playlist-1", STOPS = ["1/8", "1/4", "1/2", "×1", "×2", "×4", "×8"], SIDE = { A: "Side A", C: "Side C", B: "Noise" };
const LABS = { A: ["Notes", "Breaks", "Pads", "Drama"], C: ["Notes", "Breaks", "Pads", "Drama"], B: ["Voice", "Rhythm", "Air", "Effect"] };
const GLUE = [["swell", "Echo swell", "The old piece runs into an echo that feeds itself, longer and darker, until the new one stands in it."], ["freeze", "Frozen room", "The room catches a few seconds and holds them as one chord."], ["grains", "Grains", "Small bits of the old piece in a cloud. Halfway they move to the new key."], ["below", "Half speed", "The old piece an octave down and four times as slow, then in the new key."], ["slice", "Echo slice", "Its loudest moment comes back, each time later and darker."], ["back", "Backward swells", "Three swells of the old piece played backward. The new one lands under the last."], ["gaps", "Dropouts", "The old piece loses more and more steps, and the echo fills the holes."], ["turns", "Taking turns", "Old and new swap places every couple of seconds, until only the new one is left."]];
const GN = Object.fromEntries(GLUE.map((g) => [g[0], g[1]])), P = Object.fromEntries(PIECES.map((p) => [p.id, p])), IDS = ["C", "B", "A"].flatMap((k) => PIECES.filter((p) => p.k === k).map((p) => p.id));

/* ---- what is kept: ratings, times, order. This browser has a copy, the page's own database has the rest ---- */
let S = { v: 1, p: {}, o: [...IDS], ot: 0, sort: "mine", m: 2, x: 16, glue: "any", st: 0, q: "", qt: 0, at: "", prev: null };
try { const o = JSON.parse(localStorage.getItem(KEY) || "null"); if (o && o.v === 1) S = { ...S, ...o }; } catch (e) {}
const tidy = (o) => { const a = (Array.isArray(o) ? o : []).filter((i, n, l) => i in P && l.indexOf(i) === n); for (const i of IDS) if (!a.includes(i)) { const j = a.indexOf(P[i].two); a.splice(j < 0 ? a.length : j + 1, 0, i); } return a; };
S.o = tidy(S.o); if (!P[S.at]) S.at = "";
const q = (id) => S.p[id] || {}, mins = (id) => q(id).m || S.m, startOf = (id) => q(id).stop ?? P[id].stop;
let kept = true, saveT = 0; const store = () => { try { localStorage.setItem(KEY, JSON.stringify(S)); kept = true; } catch (e) { kept = false; } };
let db = null, dbs = 0, going = false; const jobs = new Map();
const where = () => { $("where").textContent = dbs > 0 ? "Your order, ratings and times are kept with the page. Your other devices show them too, and I can read them when you ask in the chat." : kept ? (dbs < 0 ? "Your order and ratings are kept in this browser only." : "") : "This browser keeps nothing, so copy the list before you leave."; };
const flush = async () => { if (going || dbs < 1) return; going = true; while (jobs.size && dbs > 0) { const [p, d] = jobs.entries().next().value; jobs.delete(p); for (let n = 0; n < 2; n++) try { await db.doc(p).set(d); break; } catch (e) { const c = e && e.code; if (["invalid_argument", "revoked", "not_granted", "capability_disabled"].includes(c)) { dbs = -1; break; } await new Promise((r) => setTimeout(r, 900)); } } going = false; where(); };
const pdoc = (id) => { const x = S.p[id]; return { r: x.r || 0, m: x.m || 0, off: !!x.off, stop: x.stop ?? null, name: P[id].name, t: x.t }; }, ldoc = () => ({ ids: S.o, t: S.ot }), sdoc = () => ({ sort: S.sort, m: S.m, x: S.x, glue: S.glue, t: S.st }), qdoc = () => ({ lines: S.q, t: S.qt });
const up = (p, d) => { if (dbs >= 0) jobs.set(p, d); clearTimeout(saveT); saveT = setTimeout(flush, 400); store(); };
const setP = (id, d) => { S.p[id] = { ...q(id), ...d, t: Date.now() }; up("pieces/" + id, pdoc(id)); }, setO = (o) => { S.o = o; S.ot = Date.now(); up("list/order", ldoc()); }, setS = (d) => { Object.assign(S, d); S.st = Date.now(); up("list/settings", sdoc()); };
const num = (v, d) => Number.isFinite(+v) && v !== null ? +v : d;
const join = async () => {
  where(); const late = setTimeout(() => { if (!dbs) { $("where").textContent = "Still asking for the saved list. Until then this browser’s copy is shown."; } }, 10000), lost = () => { clearTimeout(late); if (dbs < 1) { dbs = -1; jobs.clear(); } where(); };
  try {
    db = window.claude && claude.use ? await claude.use("db") : null; if (!db) return lost();
    let first = true; const have = {};
    db.collection("pieces").onSnapshot((s) => {
      const T = {}; for (const d of s.docs) { const b = d.data() || {}; if (!(d.id in P)) continue; T[d.id] = num(b.t, 1); if (T[d.id] > (q(d.id).t || 0)) { S.p[d.id] = { r: clamp(num(b.r, 0) | 0, 0, 5), t: T[d.id] }; if (num(b.m, 0) >= 1) S.p[d.id].m = clamp(+b.m, 1, 3); if (b.off) S.p[d.id].off = true; if (Number.isInteger(b.stop)) S.p[d.id].stop = clamp(b.stop, -3, 3); have.ch = 1; } }
      if (have.ch) { have.ch = 0; store(); all(); }
      if (s.metadata.fromCache || s.metadata.hasPendingWrites) return; clearTimeout(late); dbs = 1;
      if (first) { first = false; for (const id in S.p) if ((S.p[id].t || 0) > (T[id] || 0) && id in P) jobs.set("pieces/" + id, pdoc(id)); } where(); flush();
    }, lost);
    let one = true;
    db.collection("list").onSnapshot((s) => {
      const T = {}; for (const d of s.docs) { const b = d.data() || {}, t = T[d.id] = num(b.t, 1); if (d.id === "order" && t > S.ot) { S.o = tidy(b.ids); S.ot = t; have.l = 1; } if (d.id === "settings" && t > S.st) { S.sort = SORTS.some((x) => x[0] === b.sort) ? b.sort : "mine"; S.m = clamp(num(b.m, 2), 1, 3); S.x = [8, 16, 32].includes(b.x) ? b.x : 16; S.glue = GN[b.glue] ? b.glue : "any"; S.st = t; have.l = 1; } if (d.id === "tuned" && t > S.qt) { S.q = String(b.lines || ""); S.qt = t; have.l = 1; tuned(); } }
      if (have.l) { have.l = 0; store(); all(); }
      if (s.metadata.fromCache || s.metadata.hasPendingWrites || !one) return; one = false;
      for (const [k, t, f] of [["order", S.ot, ldoc], ["settings", S.st, sdoc], ["tuned", S.qt, qdoc]]) if (t > (T[k] || 0)) jobs.set("list/" + k, f()); if (dbs > 0) flush();
    }, () => {});
  } catch (e) { lost(); }
};

/* ---- the order that is shown, and played ---- */
const my = (id) => S.o.indexOf(id), low = (a, b) => a < b ? -1 : a > b ? 1 : 0, src = { C: 0, B: 1, A: 2 };
const SORTS = [["mine", "My order", () => 0], ["rate", "Rating, best first", (a, b) => (q(b.id).r || 0) - (q(a.id).r || 0)], ["from", "Where it’s from", (a, b) => src[a.k] - src[b.k] || low(IDS.indexOf(a.id), IDS.indexOf(b.id))], ["name", "Name", (a, b) => a.name.localeCompare(b.name)], ["code", "Slider positions, 0000 to 1111", (a, b) => low(a.code || "2", b.code || "2")], ["key", "Key", (a, b) => a.root - b.root || low(a.scale, b.scale)], ["bpm", "Tempo, slow first", (a, b) => a.bpm - b.bpm], ["load", "SP-1 load, light first", (a, b) => (a.load ?? 999) - (b.load ?? 999)]];
const order = () => { const f = SORTS.find((s) => s[0] === S.sort)[2]; return S.o.map((i) => P[i]).sort((a, b) => f(a, b) || my(a.id) - my(b.id)).map((p) => p.id); };
const step = (id, d) => { const o = order(), n = o.length; let i = o.indexOf(id); for (let k = 1; k < n; k++) { const j = o[(i + d * k + n * k) % n]; if (!q(j).off) return j; } return null; };

/* ---- the sound ---- */
let ctx = null, node = null, on = false, cur = S.at && !q(S.at).off ? S.at : order().find((i) => !q(i).off) || IDS[0], old = null, queue = null, next = null, phase = "idle", gnow = "", bag = [], stop = startOf(cur), T_ = 0, X_ = -1, xl = 16, lv = 0, pos = [...P[cur].f], goal = [...P[cur].f], held = -1, started = false, eng = null;
const send = (m) => node && node.port.postMessage(m), say = (t) => { $("how").textContent = t; };
const msg = (id) => { const { tune, ...p } = P[id]; return { ...p, stop: startOf(id), ...(p.k === "C" ? { go: { ...p.go, k: startOf(id) } } : {}), ...(p.k === "A" && QT.any ? { tune: QT.tunes(p.set) } : {}) }; };
const pickGlue = () => { if (S.glue !== "any") return S.glue; if (!bag.length) { bag = GLUE.map((g) => g[0]).sort(() => Math.random() - 0.5); if (bag.at(-1) === gnow) bag.unshift(bag.pop()); } return bag.pop(); };
const line = () => { const n = queue && queue !== cur ? queue : step(cur, 1), key = n && [n, startOf(n), QT.n, S.glue].join(); if (key === next) return show(); next = key; if (n) send({ t: "next", id: n, p: msg(n), glue: pickGlue() }); else send({ t: "nonext" }); show(); };
const b64 = (s) => { const b = atob(s), u = new Uint8Array(b.length); for (let i = 0; i < b.length; i++) u[i] = b.charCodeAt(i); return u; };
const load = () => new Promise((ok, no) => { const s = document.createElement("script"); s.src = "engines.js"; s.onload = async () => { try { const m = {}; for (const k of "alqb") { m[k] = await WebAssembly.compile(await new Response(new Blob([b64(ENG[k])]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer()); ENG[k] = ""; } eng = m; ok(); } catch (e) { no(e); } }; s.onerror = no; document.head.append(s); });
const start = async () => {
  ctx = new (window.AudioContext || window.webkitAudioContext)({ latencyHint: "playback" }); await ctx.audioWorklet.addModule(URL.createObjectURL(new Blob([ENG.worklet], { type: "text/javascript" })));
  node = new AudioWorkletNode(ctx, "playlist", { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2], processorOptions: { mods: eng } }); node.connect(ctx.destination); node.port.onmessage = ({ data: m }) => heard(m); node.onprocessorerror = () => { say("The sound stopped. Reload the page to start it again."); on = false; show(); };
  send({ t: "x", v: S.x });
};
/* a phone stops the sound when it locks or shows something else: go on when it comes back, or say that Play is needed */
document.addEventListener("visibilitychange", () => { if (!on || !ctx || document.visibilityState !== "visible") return; ctx.resume().catch(() => {}); setTimeout(() => { if (on && ctx.state !== "running") { on = false; show(); say("The phone paused the sound. Press Play to go on."); } }, 800); });
/* from silence: this piece from its beginning */
const begin = (id) => { cur = id; old = null; queue = null; next = null; phase = "in"; X_ = -1; T_ = 0; stop = startOf(id); goal = [...P[id].f]; S.at = id; store(); send({ t: "start", id, p: msg(id) }); send({ t: "len", v: mins(id) * 60 }); started = true; line(); };
const play = async (id) => {
  on = true; show(); try { try { navigator.audioSession.type = "playback"; } catch (e) {} if (!ctx) await start(); await ctx.resume(); } catch (e) { on = false; ctx = node = null; show(); say("This browser wouldn’t start the sound. Try a current Safari, Chrome or Firefox."); return; }
  if (id || !started) begin(id || cur); send({ t: "on", v: true }); show();
};
const halt = () => { on = false; send({ t: "on", v: false }); show(); };
/* another piece by hand: with sound, a shorter crossing; in silence, at once */
const to = (id) => { if (!eng) return; if (!on || !started) { say(""); return play(id); } if (id === cur && !queue) return; if (id === cur) { queue = null; next = null; return line(); } queue = id; next = null; line(); send({ t: "cross", x: Math.min(8, S.x) }); say(phase === "x" ? `${full(P[id])} comes right after this crossing.` : `Getting ${full(P[id])} ready.`); };
const heard = (m) => {
  if (m.s) { if (held < 0) pos = m.s; T_ = m.t; X_ = m.p; lv = m.lv; tick(); return; }
  if (m.e === "cross") { old = cur; cur = m.id; queue = queue === m.id ? null : queue; phase = "x"; gnow = m.glue; xl = m.x; stop = startOf(cur); goal = [...P[cur].f]; S.at = cur; store(); next = null; send({ t: "len", v: mins(cur) * 60 }); say(`${GN[gnow]}, from ${full(P[old])} to ${full(P[cur])}.`); line(); }
  else if (m.e === "in") { if (phase === "x") say(""); phase = "in"; old = null; show(); }
};

/* ---- what is on the page ---- */
const TWIN = PIECES.filter((p) => PIECES.some((o) => o !== p && o.name === p.name)).map((p) => p.id), full = (p) => p.name + (TWIN.includes(p.id) ? (p.k === "C" ? ", side C" : ", side A") : "");
const LEVEL = (p) => p.load ? Math.round(p.load) + "%" : "", sub = (p) => [SIDE[p.k] + (p.code ? " " + p.code : ""), p.key, p.bpm + " BPM", LEVEL(p)].filter(Boolean).join(", "), nm = (p) => p.name + (p.two ? "*" : "");
const bars = (f) => `<svg class="bars" viewBox="0 0 34 28" aria-hidden="true">${f.map((v, i) => `<rect x="${i * 9}" y="0" width="7" height="28" rx="2"/><rect class="v" x="${i * 9}" y="${(24 - 24 * v).toFixed(1)}" width="7" height="${(4 + 24 * v).toFixed(1)}" rx="2"/>`).join("")}</svg>`;
const STAR = '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 2.8l2.8 5.9 6.4.8-4.7 4.4 1.2 6.4L12 17.2l-5.7 3.1 1.2-6.4L2.8 9.5l6.4-.8z"/></svg>', stars = (id) => { const r = q(id).r || 0; return [1, 2, 3, 4, 5].map((n) => `<button data-r="${n}" class="${n <= r ? "on" : ""}" aria-pressed="${n === r}" aria-label="${n} ${n > 1 ? "stars" : "star"}">${STAR}</button>`).join(""); };
const time = (s) => { s = Math.max(0, Math.round(s)); return `${s / 60 | 0}:${String(s % 60).padStart(2, "0")}`; }, M = [1, 1.5, 2, 2.5, 3], mt = (m) => String(m).replace(".5", "½").replace(/^0/, "");
const NOTE = (p) => p.id === "a1110" ? "* From 1/2 down the rocker leads to its noir half, about 50 seconds away." : p.id === "a1110n" ? "* City pop after its way down: brushes, upright, Rhodes, trumpet. 1/4 leaves the trumpet out, 1/8 is the Prophet and the upright alone, ×1 climbs back to City pop." : p.id === "c1111" ? "* The Living LFO’s own city pop. The rocker at 1/4 and 1/8 crosses to its noir half." : p.id === "c1111n" ? "* The Living LFO’s own noir, Full bloom with the rocker at 1/4 or 1/8. ×1 goes back to Full bloom." : p.k === "C" ? `On the SP-1 it shares its sliders with side A’s ${P["a" + p.code].name}${P["a" + p.code].two ? " and its other half" : ""}.` : p.k === "B" ? "One of the ten settings you starred on the Sound bench." : p.id === "a1011" ? "* Shares a harbor with Bouncing. The rocker at 1/8 and 1/4 is Doom strums, ×4 is Bouncing." : p.id === "a1001" ? "* Shares a harbor with Doom strums. The rocker at ×4 is Bouncing, 1/8 and 1/4 are Doom strums." : p.dark ? `* The dark end of ${P[p.two].name}, reached with the rocker at 1/4.` : p.two ? `* Shares a harbor with its dark half, which the rocker reaches at 1/4.` : `Side A’s own harbor at ${p.code}.`;
const li = {}, opened = new Set();
$("list").innerHTML = IDS.map((i) => P[i]).map((p) => `<li id="r-${p.id}" data-id="${p.id}"><button class="g" aria-label="Move ${esc(p.name)}. Arrow keys work too"><svg viewBox="0 0 20 10"><rect y="0" width="20" height="2.4" rx="1.2"/><rect y="6.4" width="20" height="2.4" rx="1.2"/></svg><em style="font-style:normal"></em></button><button class="t"><b>${esc(nm(p))}</b><span></span>${bars(p.f)}</button><div class="st r" role="group" aria-label="Rate ${esc(p.name)}"></div><select class="ln" id="m-${p.id}" aria-label="How long ${esc(p.name)} plays">${M.map((m) => `<option value="${m}">${mt(m)} min</option>`).join("")}</select><button class="mo" aria-expanded="false" aria-label="More about ${esc(p.name)}"><svg viewBox="0 0 20 20"><path d="M4 7l6 6 6-6"/></svg></button><div class="d" hidden></div></li>`).join("");
for (const e of $("list").children) li[e.dataset.id] = e;
const row = (id, i) => { const e = li[id], x = q(id), p = P[id], ch = startOf(id) !== p.stop; e.classList.toggle("now", id === cur && started); e.classList.toggle("off", !!x.off); if (i !== undefined) e.querySelector("em").textContent = i + 1; const s = sub(p) + (ch ? `, starts at ${STOPS[startOf(id) + 3]}` : "") + (QT.has(p) ? ", your tuning" : "") + (x.off ? ", left out" : ""), t = e.querySelector(".t span"); if (t.textContent !== s) t.textContent = s; const r = e.querySelector(".r"), k = String(x.r || 0); if (r.dataset.k !== k) { r.dataset.k = k; const f = document.activeElement, n = f && r.contains(f) && f.dataset.r; r.innerHTML = stars(id); if (n) r.children[n - 1].focus({ preventScroll: true }); } const l = e.querySelector(".ln"); if (l.value !== String(mins(id))) l.value = String(mins(id)); };
const more = (id) => { const e = li[id], d = e.querySelector(".d"), is = opened.has(id); e.querySelector(".mo").setAttribute("aria-expanded", is); d.hidden = !is; if (is) d.innerHTML = `<p>${esc(NOTE(P[id]))}</p><div class="f"><button data-a="up">Move up</button><button data-a="down">Move down</button><button data-a="top">To the top</button><button data-a="then">Play next</button><button data-a="off" aria-pressed="${!!q(id).off}">Leave out</button></div>`; };
const all = () => { const o = order(), L = $("list"), f = document.activeElement; o.forEach((id, i) => { if (L.children[i] !== li[id]) L.insertBefore(li[id], L.children[i] || null); row(id, i); }); if (f && f !== document.activeElement && L.contains(f)) f.focus({ preventScroll: true }); $("sort").value = S.sort; $("glue").value = S.glue; for (const b of $("mins").children) b.setAttribute("aria-pressed", +b.dataset.v === S.m); for (const b of $("xs").children) b.setAttribute("aria-pressed", +b.dataset.v === S.x); $("drop").hidden = !S.q; const on_ = o.filter((i) => !q(i).off), t = Math.round(on_.reduce((s, i) => s + mins(i) + S.x / 60, 0)); $("sum").textContent = `${on_.length} pieces, ${t >= 60 ? (t / 60 | 0) + " h " : ""}${t % 60} min once through, then around again`; if (node) line(); else show(); };
let shown = "";
const show = () => {
  const p = P[cur], n = queue && queue !== cur ? queue : step(cur, 1), away = started && phase === "in" && pos.some((v, i) => Math.abs(v - p.f[i]) > 0.04);
  $("name").textContent = nm(p); $("sub").textContent = sub(p) + (p.load ? " of the SP-1" : ""); $("go").textContent = $("bgo").textContent = !eng ? "Loading" : on ? "Stop" : "Play"; if (!eng) $("bgo").textContent = "Wait"; $("go").disabled = $("bgo").disabled = !eng; $("prev").disabled = $("skip").disabled = $("bskip").disabled = !eng || !n;
  $("labs").innerHTML = LABS[p.k].map((t) => `<span>${t}</span>`).join(""); $("deck").classList.toggle("x", phase === "x");
  const k = `${cur}|${stop}|${q(cur).r}|${startOf(cur)}`; if (k !== shown) { shown = k; [...$("rk").children].forEach((b, i) => { b.setAttribute("aria-pressed", i - 3 === stop); b.disabled = p.k === "A" && i === 6; }); const f = document.activeElement, r = f && $("dst").contains(f) && f.dataset.r; $("dst").innerHTML = stars(cur); if (r) $("dst").children[r - 1].focus({ preventScroll: true }); $("rkn").textContent = p.two ? NOTE(p) : ""; }
  $("keepst").hidden = !started || stop === startOf(cur); $("keepst").textContent = `Always start at ${STOPS[stop + 3]}`; $("home").hidden = !away || held >= 0;
  $("next").textContent = n ? `${queue ? "Then" : "Next"}: ${full(P[n])}` : "Nothing after this"; for (const id in li) li[id].classList.toggle("now", id === cur && started); tick();
};
let bmid = ""; const tick = () => {
  const L = mins(cur) * 60, x = X_ >= 0, w = x ? X_ : started ? clamp(T_ / L, 0, 1) : 0, left = !started ? `${mt(mins(cur))} min` : x ? `Crossing, ${Math.max(0, Math.ceil(xl * (1 - X_)))} s` : `${time(L - T_)} left`; $("line").firstChild.style.width = (w * 100).toFixed(1) + "%"; $("line").setAttribute("aria-valuenow", Math.round(w * 100)); if ($("left_").textContent !== left) $("left_").textContent = left;
  for (let i = 0; i < 4; i++) { const e = $("f" + i); e.style.setProperty("--v", pos[i]); const v = String(Math.round(pos[i] * 100)); if (e.getAttribute("aria-valuenow") !== v) e.setAttribute("aria-valuenow", v); }
  const n = queue && queue !== cur ? queue : step(cur, 1), k = [cur, left, pos.map((v) => v.toFixed(2)), n].join(); if (k !== bmid) { bmid = k; $("bmid").innerHTML = `${bars(pos)}<b>${esc(full(P[cur]))}</b><span>${esc(x ? GN[gnow] : left)}${n && !x ? esc(", then " + full(P[n])) : ""}</span>`; }
  $("home").hidden = !(started && phase === "in" && held < 0 && pos.some((v, i) => Math.abs(v - P[cur].f[i]) > 0.04)); if (!on || calm.matches) draw(0);
};
/* four basins: the water stands where the slider stands, and moves with the sound */
const COL = ["#ff7ab8", "#6fd0c3", "#b8a5f2", "#d8bd7a"]; let amp = 0;
const draw = (t) => {
  const c = $("water"), d = Math.min(2, devicePixelRatio || 1), W = Math.round(c.clientWidth * d), H = Math.round(c.clientHeight * d); if (!W) return; if (c.width !== W || c.height !== H) { c.width = W; c.height = H; } const g = c.getContext("2d"); g.clearRect(0, 0, W, H); const w = W / 4, pad = 12 * d, h = H - 2 * pad; amp += ((on ? Math.min(1, lv * 7) : 0) - amp) * 0.12;
  g.fillStyle = "#8fc4d2"; for (let i = 0; i < 4; i++) for (let k = 0; k <= 8; k++) { g.globalAlpha = k % 4 ? 0.22 : 0.5; const s = (k % 4 ? 5 : 11) * d, y = Math.round(pad + k / 8 * h - d / 2); g.fillRect(i * w + 6 * d, y, s, d); g.fillRect((i + 1) * w - 6 * d - s, y, s, d); }
  for (let i = 0; i < 4; i++) { const y0 = pad + (1 - pos[i]) * h, x0 = i * w + 2 * d, x1 = (i + 1) * w - 2 * d, a = (1.5 + 9 * amp) * d; for (const [lay, al] of [[1, 0.28], [0, 0.72]]) { g.globalAlpha = al; g.fillStyle = COL[i]; g.beginPath(); g.moveTo(x0, H); for (let x = x0; x <= x1; x += 4 * d) { const u = (x - x0) / (x1 - x0); g.lineTo(x, y0 - lay * 7 * d * amp + a * Math.sin(u * 7 + t * (1.3 + 0.35 * i) + lay * 2 + i) * 0.7 + a * 0.4 * Math.sin(u * 15 - t * 1.9 + i)); } g.lineTo(x1, H); g.closePath(); g.fill(); }
    g.globalAlpha = 0.9; g.fillStyle = "#e2f3f7"; const yh = pad + (1 - goal[i]) * h; if (Math.abs(goal[i] - pos[i]) > 0.05) { g.fillRect(x0, yh - d, 12 * d, 2 * d); g.fillRect(x1 - 12 * d, yh - d, 12 * d, 2 * d); } }
  g.globalAlpha = 1;
};
const loop = (t) => { if (on && !calm.matches && document.visibilityState === "visible") draw(t / 1000); requestAnimationFrame(loop); };

/* ---- hands on it ---- */
$("sls").innerHTML = [0, 1, 2, 3].map((i) => `<div class="sl" id="f${i}" role="slider" tabindex="0" aria-orientation="vertical" aria-valuemin="0" aria-valuemax="100" aria-valuenow="0" aria-label="Slider ${i + 1}"><i></i></div>`).join("");
const pull = (i, v) => { if (phase === "x" || !started) return; pos = [...pos]; pos[i] = clamp(v, 0, 1); send({ t: "f", i, v: pos[i] }); tick(); };
for (let i = 0; i < 4; i++) {
  const e = $("f" + i), at = (ev) => { const r = e.getBoundingClientRect(); pull(i, 1 - (ev.clientY - r.top) / r.height); };
  e.addEventListener("pointerdown", (ev) => { if (phase === "x" || !started) { if (!started) say("Press Play first, then pull the sliders."); return; } held = i; e.setPointerCapture(ev.pointerId); at(ev); }); e.addEventListener("pointermove", (ev) => { if (held === i) at(ev); }); for (const k of ["pointerup", "pointercancel"]) e.addEventListener(k, () => { if (held === i) { held = -1; show(); } });
  e.addEventListener("keydown", (ev) => { const d = { ArrowUp: 0.05, ArrowRight: 0.05, ArrowDown: -0.05, ArrowLeft: -0.05, PageUp: 0.2, PageDown: -0.2, Home: -1, End: 1 }[ev.key]; if (d) { ev.preventDefault(); pull(i, pos[i] + d); } });
}
$("home").onclick = () => { P[cur].f.forEach((v, i) => pull(i, v)); show(); };
$("rk").innerHTML = STOPS.map((t, i) => `<button data-v="${i - 3}" id="k${i}">${t}</button>`).join(""); $("rk").onclick = (e) => { const b = e.target.closest("button"); if (!b) return; if (!started) { say("Press Play first, then use the rocker."); return; } if (phase === "x") { say("The rocker comes back when the crossing is done."); return; } stop = +b.dataset.v; send({ t: "rock", v: stop }); show(); };
$("keepst").onclick = () => { setP(cur, { stop }); all(); say(`${P[cur].name} starts at ${STOPS[stop + 3]} from now on.`); };
$("go").onclick = $("bgo").onclick = () => on ? halt() : play(); $("skip").onclick = $("bskip").onclick = () => { const n = queue && queue !== cur ? queue : step(cur, 1); if (n) to(n); }; $("prev").onclick = () => { const n = step(cur, -1); if (n) to(n); };
$("dst").onclick = (e) => { const b = e.target.closest("button"); if (b) rate(cur, +b.dataset.r); };
const rate = (id, r) => { setP(id, { r: q(id).r === r ? 0 : r }); if (S.sort === "rate") all(); else { row(id); show(); } };
const undo = (t) => { const u = $("said"); u.textContent = t; if (S.prev) { const b = document.createElement("button"); b.textContent = "Undo"; b.onclick = () => { const [o, s] = S.prev; S.prev = null; setO(tidy(o)); setS({ sort: s }); all(); u.textContent = "The order is back as it was."; }; u.append(b); } };
const arrange = (o, t) => { S.prev = [S.o, S.sort]; setO(o); if (S.sort !== "mine") setS({ sort: "mine" }); all(); undo(t); };
const shift = (id, j) => { const o = order(), i = o.indexOf(id); j = clamp(j, 0, o.length - 1); if (i === j) return; o.splice(i, 1); o.splice(j, 0, id); arrange(o, `${full(P[id])} is now number ${j + 1}.`); };
$("list").onclick = (e) => {
  const l = e.target.closest("li"), b = e.target.closest("button"); if (!l || !b) return; const id = l.dataset.id, a = b.dataset.a;
  if (b.dataset.r) rate(id, +b.dataset.r); else if (b.classList.contains("t")) to(id); else if (b.classList.contains("mo")) { opened.has(id) ? opened.delete(id) : opened.add(id); more(id); }
  else if (a === "up" || a === "down" || a === "top") { shift(id, a === "top" ? 0 : order().indexOf(id) + (a === "up" ? -1 : 1)); b.focus({ preventScroll: true }); } else if (a === "then") { if (id === cur) return; queue = id; next = null; node ? line() : show(); $("said").textContent = `${full(P[id])} comes next.`; } else if (a === "off") { setP(id, { off: !q(id).off }); all(); more(id); }
};
$("list").onchange = (e) => { const l = e.target.closest("li"); if (l && e.target.matches(".ln")) { setP(l.dataset.id, { m: +e.target.value }); if (l.dataset.id === cur) send({ t: "len", v: mins(cur) * 60 }); tick(); } };
$("list").addEventListener("keydown", (e) => { const b = e.target.closest(".g"), d = { ArrowUp: -1, ArrowDown: 1 }[e.key]; if (!b || !d) return; e.preventDefault(); const id = b.closest("li").dataset.id; shift(id, order().indexOf(id) + d); b.focus(); b.closest("li").scrollIntoView({ block: "nearest" }); });
/* dragging a line by its handle: the others make room, and the page scrolls at its edges */
$("list").addEventListener("pointerdown", (ev) => {
  const h = ev.target.closest(".g"); if (!h || ev.button) return; const L = $("list"), e = h.closest("li"), R = [...L.children], i0 = R.indexOf(e), top0 = R.map((r) => r.offsetTop), hh = R.map((r) => r.offsetHeight), y0 = ev.clientY + scrollY; let y = ev.clientY, j = i0, live = true, moved = false; h.setPointerCapture(ev.pointerId);
  const put = () => { const dy = y + scrollY - y0; if (!moved && Math.abs(dy) < 5) return; if (!moved) { moved = true; L.classList.add("drag"); e.classList.add("lift"); } e.style.transform = `translateY(${dy}px)`; const mid = top0[i0] + hh[i0] / 2 + dy; j = 0; for (let k = 0; k < R.length; k++) if (k !== i0 && top0[k] + hh[k] / 2 < mid) j++; R.forEach((r, k) => { if (k !== i0) r.style.transform = k > i0 && k <= j ? `translateY(${-hh[i0]}px)` : k < i0 && k >= j ? `translateY(${hh[i0]}px)` : ""; }); };
  const edge = () => { if (!live) return; const b = innerHeight - 110, v = y < 90 ? (y - 90) / 6 : y > b ? (y - b) / 6 : 0; if (moved && v) { scrollBy(0, clamp(v, -16, 16)); put(); } requestAnimationFrame(edge); }; requestAnimationFrame(edge);
  const mv = (x) => { y = x.clientY; put(); }, end = (x) => { live = false; h.removeEventListener("pointermove", mv); h.removeEventListener("pointerup", end); h.removeEventListener("pointercancel", end); L.classList.remove("drag"); e.classList.remove("lift"); R.forEach((r) => { r.style.transform = ""; }); if (moved && x.type === "pointerup" && j !== i0) shift(e.dataset.id, j); };
  h.addEventListener("pointermove", mv); h.addEventListener("pointerup", end); h.addEventListener("pointercancel", end);
});
$("sort").innerHTML = SORTS.map(([v, t]) => `<option value="${v}">${t}</option>`).join(""); $("sort").onchange = (e) => { S.prev = null; setS({ sort: e.target.value }); all(); $("said").textContent = e.target.value === "mine" ? "" : "It plays in this order now. Drag a line and this becomes your own order."; };
$("glue").innerHTML = `<option value="any">A random one each time</option>` + GLUE.map(([v, t]) => `<option value="${v}">${t}</option>`).join(""); $("glue").onchange = (e) => { setS({ glue: e.target.value }); next = null; all(); };
$("mins").innerHTML = M.map((m) => `<button data-v="${m}">${mt(m)}</button>`).join(""); $("mins").onclick = (e) => { const b = e.target.closest("button"); if (!b) return; setS({ m: +b.dataset.v }); all(); send({ t: "len", v: mins(cur) * 60 }); const n = IDS.filter((i) => q(i).m).length; $("said").textContent = n ? `${n} ${n > 1 ? "pieces keep" : "piece keeps"} the time you gave ${n > 1 ? "them" : "it"} in the list.` : ""; };
$("xs").innerHTML = [8, 16, 32].map((m) => `<button data-v="${m}">${m}</button>`).join(""); $("xs").onclick = (e) => { const b = e.target.closest("button"); if (!b) return; setS({ x: +b.dataset.v }); send({ t: "x", v: S.x }); all(); };
$("shuffle").onclick = () => { const o = [...S.o]; for (let i = o.length - 1; i > 0; i--) { const j = Math.random() * (i + 1) | 0; [o[i], o[j]] = [o[j], o[i]]; } arrange(o, "Shuffled."); $("tools").scrollIntoView({ block: "start", behavior: calm.matches ? "auto" : "smooth" }); };
$("copy").onclick = async () => { const t = ["PLAYLIST", ...order().map((id, i) => `${i + 1}. ${id} ${P[id].name}: ${q(id).r ? q(id).r + "/5" : "no rating"}, ${mt(mins(id))} min${startOf(id) !== P[id].stop ? ", starts at " + STOPS[startOf(id) + 3] : ""}${q(id).off ? ", left out" : ""}`)].join("\n"); try { await navigator.clipboard.writeText(t); $("where").textContent = "Copied. Paste it into the chat."; } catch (e) { $("where").textContent = "Copying isn’t allowed here."; } setTimeout(where, 5000); };
$("glues").innerHTML = GLUE.map(([, t, d]) => `<div><dt>${t}</dt><dd>${d}</dd></div>`).join("");
/* side A's own changes */
const tuned = () => { QT.load(S.q); };
$("use").onclick = () => { const t = $("paste").value.trim(), r = QT.load(t); if (!r.n) { QT.load(S.q); $("usaid").textContent = "I don’t see a QT1 line in that. They look like QT1|1110A|arp=…"; return; } S.q = t; S.qt = Date.now(); up("list/tuned", qdoc()); next = null; all(); $("usaid").textContent = `${r.names.join(", ")} ${r.n > 1 ? "play" : "plays"} with your changes from the next start.${r.odd.length ? " Not understood, so left out: " + r.odd.join(", ") + "." : ""}`; };
$("drop").onclick = () => { S.q = ""; S.qt = Date.now(); QT.load(""); QT.any = true; up("list/tuned", qdoc()); next = null; all(); $("usaid").textContent = "Side A is back as the Harbor tuner opens."; };
/* the player as a sheet over the list, on a phone */
const sheet = (v) => { const d = $("deck"); if (v) $("hold").style.minHeight = $("hold").offsetHeight + "px"; d.classList.toggle("sheet", v); if (!v) $("hold").style.minHeight = ""; $("bmid").setAttribute("aria-expanded", v); draw(performance.now() / 1000); };
let seen = true; const look = new IntersectionObserver(([e]) => { seen = e.isIntersecting; if (seen && $("deck").classList.contains("sheet") && e.intersectionRatio > 0.6) sheet(false); }, { threshold: [0, 0.65] }); look.observe($("hold"));
$("bmid").onclick = () => { if ($("deck").classList.contains("sheet")) return sheet(false); if (seen && $("hold").getBoundingClientRect().top > -120) return; sheet(true); }; $("close").onclick = () => sheet(false); addEventListener("keydown", (e) => { if (e.key === "Escape" && $("deck").classList.contains("sheet")) sheet(false); });
/* the player changes its height with the piece: the list under it stays where the eye is */
let high = $("hold").offsetHeight; const steady = new ResizeObserver(() => { const n = $("hold").offsetHeight, d = n - high; high = n; if (d && innerWidth < 1000 && $("hold").getBoundingClientRect().bottom - d < innerHeight * 0.4) scrollBy(0, d); }); steady.observe($("hold"));
const size = new ResizeObserver(() => { if (innerWidth >= 1000) sheet(false); draw(performance.now() / 1000); }); size.observe($("bay"));

tuned(); all(); more(cur); requestAnimationFrame(loop); join();
load().then(() => { show(); }).catch(() => { say("The instruments didn’t load. Reload the page to try again."); });
window.claude?.hot?.snapshot(() => ({ paste: $("paste").value })); window.claude?.hot?.ready?.((d) => { if (d && typeof d.paste === "string" && !$("paste").value) $("paste").value = d.paste; });
}

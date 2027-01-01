{
const $ = (i) => document.getElementById(i), esc = (s) => String(s).replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`), up = (n) => [...Array(n).keys()], clamp = (x, a, b) => x < a ? a : x > b ? b : x, put = (e, t) => { if (e.textContent !== t) e.textContent = t; };
const GN = "BPM KEY SCALE CHORDS CSPEED SWING TEMPO TFAR TOFTEN FORM FEVERY FDEPTH PAUSE ECHO ELEV EFB ELEN ROOM RLEV RSIZE SEED LEVEL AROUND ASPEED AWIDE HAND HFAR HOFT FX FX0 FX1 FX2 FX3 ETYPE EDARK EROUGH".split(" "), KN = "SND TRICK DB OCT STEP LEN HIGH LOWC ECH ROM D0 D1 D2 D3 ROLL ALWAYS OFF TRIM TURN TONE V0 V1 V2 V3".split(" ");
const G0 = { BPM: 100, KEY: 2, SCALE: 1, CHORDS: 2, CSPEED: 2, SWING: 0, TEMPO: 0, TFAR: .5, TOFTEN: 1, FORM: 0, FEVERY: 2, FDEPTH: .5, PAUSE: .2, ECHO: 6, ELEV: .4, EFB: .4, ELEN: 0, ROOM: 4, RLEV: .6, RSIZE: .7, SEED: 1, LEVEL: 0, AROUND: 0, ASPEED: 1, AWIDE: .7, HAND: 0, HFAR: .6, HOFT: 1, FX: 0, FX0: .45, FX1: .45, FX2: .2, FX3: .3, ETYPE: 0, EDARK: .5, EROUGH: .35 }, L0 = { SND: -1, TRICK: 1, DB: 0, OCT: 0, STEP: 2, LEN: .5, HIGH: 0, LOWC: 0, ECH: 0, ROM: 0, D0: .5, D1: .5, D2: .5, D3: .5, ROLL: 0, ALWAYS: 0, OFF: 0, TURN: 0, TONE: 0, V0: -1, V1: -1, V2: -1, V3: -1 };
const LN = ["Kit", "Second kit", "Bass", "Arp", "Second arp", "Loop", "Tune", "Answer", "Soundscape", "Noise"], FIRST = [235, 505, 2, 4, 46, 57, 7, 28, 58, 400], FTRICK = [6, 10, 8, 1, 2, 10, 6, 9, 1, 1];
const KEYS = ["C", "D♭", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B"], SCALES = ["Dorian", "minor", "Phrygian", "Lydian", "pentatonic", "insen", "hirajoshi", "major", "harmonic minor", "in", "harmonic major", "Mixolydian", "major pentatonic", "yo", "Phrygian dominant", "double harmonic", "blues", "whole tone"];
/* these chords bring their own notes, whatever the scale */
const OWN_NOTES = [5, 6, 7, 8, 9, 10, 11, 12, 13, 15], keyOf = (g) => OWN_NOTES.includes(g.CHORDS) ? "key of " + KEYS[g.KEY] : `${KEYS[g.KEY]} ${SCALES[g.SCALE]}`;
const CH = [["Yours and the bench’s", [[0, "Stay on one"], [1, "Two, slowly"], [2, "Four, out and back"], [3, "Four, wandering"], [4, "Three, long"], [5, "Royal road"], [6, "Noir turn"], [7, "Trading scales"], [8, "Your Tide chords"], [9, "One voice sinking"], [10, "The sigh"]]], ["For these styles", [[11, "Walking down to the fifth"], [12, "Circle of fifths"], [13, "Liquid ninths"], [14, "Dungeon"], [15, "Slow ground"], [16, "Berlin, one for a long time"]]]];
const STEPS = ["1/32", "1/16 triplet", "1/16", "1/8 triplet", "1/16 dotted", "1/8", "1/4 triplet", "1/8 dotted", "1/4", "1/4 dotted", "1/2", "1/2 dotted", "1 bar"], ECHOES = [[5, "1/8"], [6, "1/8 dotted"], [7, "1/4"], [0, "1/4 dotted"], [1, "1/2"], [2, "1/2 dotted"], [3, "1 bar"], [4, "2 bars"], [8, "String, short and tuned"], [9, "None"]], ROOMS = [[10, "Shift room, dark", 4.8], [4, "Small room", 6.6], [1, "Chamber", 13], [3, "Bloom", 21.5], [2, "Shimmer", 22], [0, "Hall", 25], [9, "None", 0]], CSP = ["A quarter", "Half", "As written", "Twice as fast", "Four times"].map((x, i) => [i, ["Four times slower", "Twice as slow", "As written", "Twice as fast", "Four times faster"][i]]), TURNS = ["Never", "Every 8 bars", "Every 4 bars", "Every 2 bars", "Every bar"];
const OVER = 1.06, KEY = "harbor-composer-1", MODS = { 600: 14, 601: 10, 602: 9, 603: 1, 604: 18, 605: 1, 606: 18, 607: 9, 608: 7, 609: 13, 610: 6 };
const BEATS = { 5: .5, 6: .75, 7: 1, 0: 1.5, 1: 2, 2: 3, 3: 4, 4: 8 }, LTIMES = [5, 6, 7, 0, 1, 2, 3, 4], LSHORT = ["1/8", "1/8.", "1/4", "1/4.", "1/2", "1/2.", "1/1", "2/1"];
const AROUNDS = ["Nobody moves", "Together, round and round", "Each at its own pace"], ROUNDS = ["8 bars", "4 bars", "2 bars", "1 bar", "Half a bar"], HANDS = ["Nobody touches it", "It throws a line in", "It changes the time", "Repeats climb, then cut", "All three"], HOFTS = ["Every bar", "Every 2 bars", "Every 4 bars", "Every 8 bars"];
const FXS = ["None", "Flip-flop octave", "Shifted"], FXT = ["", "An old octave pedal’s trick: every second wave is turned over, and a dark octave appears under it.", "Crunch that comes and goes on the beat."], FXF = [[], [["Amount", "none", "a lot", .4], ["Follows", "only the bass", "higher too", .35], ["Second octave", "one down", "two down", .2], ["Dry sound", "all of it", "a quarter", .1]], [["How far", "one bit", "three bits", .4], ["How often", "never", "always", .45], ["Sample rate", "full", "an eighth", .3], ["Amount", "none", "all", .45]]];
/* the kinds the list of sounds goes by */
const KIND = (id) => id < 45 ? "Glag’s voices" : id < 60 ? "Tiny voices" : id < 200 ? "Light pads" : id < 224 ? "Glag’s kits" : id < 252 ? "Light kits" : id === 400 ? "Wind" : id === 401 ? "Far hammer" : id < 600 ? "Sound bench kits" : id < 700 ? "Sound bench voices" : id < 800 ? "Sound bench noises" : id < 900 ? "Side A’s textures" : id < 902 ? "303s" : id < 910 ? "New voices" : id < 920 ? "New kits" : "New noises";

/* ---- the piece ---- */
const line = (o) => o ? { ...L0, ...o } : { ...L0 }, make = (p) => ({ n: p.n || "", g: { ...G0, ...p.g }, l: up(10).map((i) => line(p.l[i])) });
/* the starred parts, as pieces to start from */
let stars = "", starsT = 0, STARS = []; const starsUp = () => { STARS = stars ? tightPieces(stars, TIGHT, PRESETS).out.map((p, i) => ({ ...p, id: "s" + i, b: "star" })) : []; for (const p of STARS) { const k = STARS.filter((q) => q.n === p.n); if (k.length > 1) k.forEach((q, i) => { q.n += ` (${i + 1})`; }); } }, start = (id) => PRESETS.find((p) => p.id === id) || STARS.find((p) => p.id === id);
let S = make(PRESETS[0]), from = PRESETS[0].id, sel = 3, hist = [], lastKey = "", lastT = 0, saves = {}, view = { f: "mine", s: "cost" };
const air = (id) => id === 400 || (id >= 700 && id < 900) || id >= 920, own = (id) => id >= 900, type = (l, id) => { const t = SOUNDS[id].t; return t === "k" ? "k" : t === "a" ? (l === 8 ? "p" : "a") : l === 2 ? "b" : l === 8 ? "h" : "n"; }, cost = (l, id) => (COST[id] || {})[type(l, id)] ?? 0;
const fam = (l, id) => l < 2 ? "drums" : id >= 0 && air(id) ? "airs" : l === 8 ? "pads" : l === 9 ? "airs" : "notes", tricks = (l) => TRICKS[fam(l, S.l[l].SND)].flatMap((g) => g[1]).filter((t) => t.line === undefined || t.line === l), crew = (t) => [2, 3, 4, 5, 6, 7].filter((k) => S.l[k].SND >= 0 && !S.l[k].OFF && !air(S.l[k].SND) && trick(k) === t), dials = (l, t) => t.crew && crew(t)[0] !== l && crew(t).length ? [] : t.d.filter((d) => !d.on || (d.on === "bass") === (l === 2)), fresh = (l, t) => { for (const d of dials(l, t)) S.l[l]["D" + d.k] = d.o ? at(d, d.v || 0) : d.v; if (t.step !== undefined) S.l[l].STEP = t.step; }, trick = (l) => tricks(l).find((t) => t.id === S.l[l].TRICK) || tricks(l)[0];
const may = (l) => Object.values(SOUNDS).filter((s) => l < 2 ? s.t === "k" : l < 8 ? s.t === "v" : l === 8 ? s.t !== "k" && s.id !== 900 && s.id !== 901 : s.t === "a");
/* the engines' own limits: what already has the place this sound needs */
const place = (id) => id < 45 || (id >= 200 && id < 224) ? "glag" : id < 60 ? "" : id < 200 ? "pad" : id < 252 ? "kit" : id === 400 ? "wind" : id === 401 ? "hammer" : id < 600 ? "bkit" : id < 700 ? "bvoice" : id < 800 ? "bair" : id < 900 ? "tex" : id < 902 ? "acid" : id < 920 ? "" : "own";
const PLACES = { glag: 4, pad: 1, kit: 1, wind: 1, hammer: 1, bkit: 1, bvoice: 2, bair: 1, tex: 1, acid: 6, own: 1 };
const taken = (l, id, P = S) => {
  const p = place(id); if (!p) return ""; const o = up(10).filter((k) => k !== l && P.l[k].SND >= 0 && place(P.l[k].SND) === p), who = o.map((k) => LN[k]).join(", ");
  if (id >= 200 && id < 215) { const x = o.find((k) => P.l[k].SND >= 200 && P.l[k].SND < 215 && P.l[k].SND !== id); if (x !== undefined) return `${LN[x]} has Glag’s kit in another tuning`; }
  if (p === "bvoice") { const m = MODS[id] ?? id - 630, x = o.find((k) => (MODS[P.l[k].SND] ?? P.l[k].SND - 630) === m); if (x !== undefined) return `${LN[x]} has this voice`; }
  return o.length < PLACES[p] ? "" : p === "glag" ? `Glag’s four places are taken: ${who}` : `${who} has this place`;
};
const flat = (P) => { const o = GN.map((k, i) => [i, +P.g[k]]); P.l.forEach((x, l) => KN.forEach((k, i) => o.push([40 + 24 * l + i, k === "TRIM" ? (x.SND >= 0 ? (TRIM[x.SND] || {})[type(l, x.SND)] ?? 0 : 0) : +x[k]]))); return o; };
let told = {}; const send = (m) => node && node.port.postMessage(m), tell = () => { const v = flat(S).filter(([i, x]) => told[i] !== x); for (const [i, x] of v) told[i] = x; if (v.length) send({ t: "set", v }); };

/* ---- its code: HC1, the settings in order, then each line that has a sound ---- */
const num = (x) => String(+(+x).toFixed(3)), CK = KN.filter((k) => k !== "TRIM");
const tidy = (K, x, o, n) => { let e = K.length; while (e > n && +x[K[e - 1]] === o[K[e - 1]]) e--; return K.slice(0, e).map((k) => num(x[k])).join(","); }, code = (P, c) => `HC1|${tidy(GN, P.g, G0, 22)}${P.l.map((x, l) => x.SND >= 0 ? `|${l}:${tidy(CK, x, L0, 19)}` : "").join("")}${c ? `|cpu=${c}` : ""}`;
const read = (s) => {
  const p = String(s).trim().split("|"); if (p[0] !== "HC1" || !p[1]) return null; const P = make({ g: {}, l: [] }), g = p[1].split(",").map(Number); GN.forEach((k, i) => { if (Number.isFinite(g[i])) P.g[k] = g[i]; });
  for (const x of p.slice(2)) { const m = /^(\d):(.+)$/.exec(x); if (!m) continue; const v = m[2].split(",").map(Number); CK.forEach((k, i) => { if (Number.isFinite(v[i])) P.l[+m[1]][k] = v[i]; }); }
  P.g.BPM = clamp(P.g.BPM, 40, 240); for (const [k, n] of [["KEY", 12], ["SCALE", 18], ["CHORDS", 17], ["CSPEED", 5], ["TEMPO", 6], ["TOFTEN", 4], ["FORM", 7], ["FEVERY", 5], ["ECHO", 10], ["ROOM", 11], ["AROUND", 3], ["ASPEED", 5], ["HAND", 5], ["HOFT", 4], ["FX", 3], ["ETYPE", 2]]) P.g[k] = clamp(Math.round(P.g[k]), 0, n - 1);
  P.l.forEach((x, l) => { if (x.SND >= 0 && !(SOUNDS[x.SND] && may(l).some((q) => q.id === x.SND))) x.SND = -1; x.STEP = clamp(Math.round(x.STEP), 0, 12); }); return P;
};

/* ---- what is kept ---- */
let kept = true, db = null, dbs = 0;
const store = () => { try { localStorage.setItem(KEY, JSON.stringify({ c: code(S), n: S.n, from, sel, view, saves, stars, starsT })); kept = true; } catch (e) { kept = false; } };
try { const o = JSON.parse(localStorage.getItem(KEY) || "null"), P = o && read(o.c); if (o && o.stars) { stars = String(o.stars); starsT = +o.starsT || 0; starsUp(); } if (P) { S = P; S.n = String(o.n || ""); from = start(o.from) ? o.from : ""; sel = up(10).includes(o.sel) ? o.sel : 3; if (o.view) view = { f: o.view.f === "all" ? "all" : "mine", s: o.view.s === "kind" ? "kind" : "cost" }; for (const k in o.saves || {}) if (o.saves[k] && read(o.saves[k].c)) saves[k] = o.saves[k]; } } catch (e) {}
const where = () => put($("where"), dbs > 0 ? "Your pieces are kept with the page, and I can read them when you ask in the chat." : kept ? "Your pieces are kept in this browser." : "This browser keeps nothing, so copy a piece’s code before you leave.");
const up1 = async (id) => { if (dbs < 1) return; for (let n = 0; n < 2; n++) try { await db.doc("pieces/" + id).set(saves[id]); return; } catch (e) { await new Promise((r) => setTimeout(r, 900)); } dbs = -1; where(); };
const upStars = async () => { if (dbs > 0) try { await db.doc("pieces/stars").set({ stars, t: starsT }); } catch (e) {} };
const join = async () => {
  where(); const lost = () => { dbs = -1; where(); };
  try { db = window.claude && claude.use ? await claude.use("db") : null; if (!db) return lost();
    db.collection("pieces").onSnapshot((s) => { const there = {}; for (const d of s.docs) { const b = d.data(); if (d.id === "stars") { if ((+b.t || 0) > starsT) { stars = String(b.stars || ""); starsT = +b.t; starsUp(); pres(); } else if (+b.t < starsT) setTimeout(upStars, 0); continue; } there[d.id] = +b.t || 0; if (read(b.c) && !(saves[d.id] && saves[d.id].t >= (+b.t || 0))) saves[d.id] = { n: String(b.n || ""), c: String(b.c), t: +b.t || 0, gone: b.gone ? 1 : 0, load: String(b.load || "") }; } store(); list(); if (s.metadata.fromCache || s.metadata.hasPendingWrites) return; const was = dbs; dbs = 1; where(); if (was < 1 && starsT && !s.docs.some((d) => d.id === "stars")) upStars(); if (was < 1) for (const id in saves) if (!(there[id] >= saves[id].t)) up1(id); }, lost);
  } catch (e) { lost(); }
};
/* before every change: the way back. A slider that is dragged is one change */
const mark = (key) => { const t = Date.now(); if (key && key === lastKey && t - lastT < 1200) { lastT = t; return; } lastKey = key || ""; lastT = t; hist.push(JSON.stringify([S, from])); if (hist.length > 60) hist.shift(); $("undo").disabled = false; };
const after = (o = {}) => { tell(); store(); soon(); if (o.all) all(); else rows(); bar(); };

/* ---- the sound ---- */
let ctx = null, node = null, mod = null, on = false, st = null, trouble = "", stT = 0;
const N = up(10).map(() => []), E = [[], []], loadEngine = async () => { const b = Uint8Array.from(atob(CX), (c) => c.charCodeAt(0)); mod = await WebAssembly.compile(await new Response(new Blob([b]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer()); CX = ""; };
const wake = async () => {
  ctx = new (window.AudioContext || window.webkitAudioContext)({ latencyHint: "playback" }); await ctx.audioWorklet.addModule(URL.createObjectURL(new Blob([ENGINE + '\nregisterProcessor("composer", class extends AudioWorkletProcessor { constructor(o) { super(); this.c = new Composer(o.processorOptions.mod, sampleRate); this.n = 0; this.z = new Float32Array(128); this.port.onmessage = ({ data: m }) => { if (m.t === "set") this.c.set(m.v); else if (m.t === "play") this.c.start(); else this.c.stop(); }; } process(_, o) { if (this.c.fill(o[0][0], o[0][1] || this.z) && (this.n += 128) >= sampleRate / 25) { this.n = 0; this.port.postMessage({ s: this.c.state(), n: this.c.notes() }); } return true; } });'], { type: "text/javascript" })));
  node = new AudioWorkletNode(ctx, "composer", { numberOfInputs: 0, numberOfOutputs: 1, outputChannelCount: [2], processorOptions: { mod } }); node.connect(ctx.destination); told = {};
  node.port.onmessage = ({ data: m }) => { if (!on) return; st = m.s; stT = performance.now(); for (let i = 0; i < m.n.length; i += 4) { const a = N[m.n[i]]; a.push([m.n[i + 1], m.n[i + 2], m.n[i + 3]]); if (a.length > 400) a.splice(0, 200); } const t = tick(); for (const k of [0, 1]) { E[k].push([t, st[8 + 3 * (8 + k)]]); if (E[k].length > 500) E[k].splice(0, 250); } bar(); };
  node.onprocessorerror = () => { trouble = "The sound stopped. Reload the page to start it again."; on = false; bar(); };
};
const tick = () => st[0] * 192 + st[1] * 12 + Math.min(200, performance.now() - stT) / 1000 * st[4] * .8;
const play = async (x) => {
  if (!mod) return; if (!x) { on = false; send({ t: "stop" }); return bar(); }
  on = true; trouble = ""; st = null; for (const a of [...N, ...E]) a.length = 0; bar(); try { try { navigator.audioSession.type = "playback"; } catch (e) {} if (!ctx) await wake(); await ctx.resume(); } catch (e) { on = false; ctx = node = null; trouble = "This browser wouldn’t start the sound. Try a current Safari, Chrome or Firefox."; return bar(); }
  tell(); finger(); send({ t: "play" });
};
document.addEventListener("visibilitychange", () => { if (!on || !ctx || document.visibilityState !== "visible") return; ctx.resume().catch(() => {}); setTimeout(() => { if (on && ctx.state !== "running") { on = false; send({ t: "stop" }); trouble = "The phone paused the sound. Press Play to go on."; bar(); } }, 800); });

/* ---- the load: the same three engines, run quicker than they play, in a worker ---- */
let wk = null, job = 0, W = null, wT = 0; const waits = {};
const weigh = (P, live) => new Promise((ok) => { if (!wk) { try { wk = new Worker(URL.createObjectURL(new Blob([ENGINE + "\nlet now = 0; onmessage = ({ data: m }) => { now = m.id; weigh(m.mod, m.set, m.secs, (r) => postMessage({ id: m.id, ...r }), () => now === m.id); };"], { type: "text/javascript" }))); wk.onmessage = ({ data: r }) => { const w = waits[r.id]; if (!w) return; if (w.live) w.live(r); if (r.done) { delete waits[r.id]; w.ok(r); } }; } catch (e) { return ok(null); } } const id = ++job; for (const k in waits) { waits[k].ok(null); delete waits[k]; } waits[id] = { ok, live }; wk.postMessage({ id, mod, set: flat(P), secs: 64 }); });
const figures = (r) => { const h = r.half.map((x) => x * OVER), a = h.reduce((x, y) => x + y, 0) / (h.length || 1), t = Math.max(0, ...h); return { h, avg: a, top: t, fit: a <= 70 && t <= 82 ? 0 : a <= 78 && t <= 90 ? 1 : 2 }; };
const soon = () => { clearTimeout(wT); wT = setTimeout(async () => { if (mod && !making) await weigh(S, (r) => { W = { ...r, ...figures(r) }; loads(); }); }, 350); };
const pct = (x) => Math.round(x) + "%", SAY = ["It should fit.", "It’s tight. Notes may wait in the busiest moments.", "Too much for the chip: notes would go missing."];
const loads = () => {
  if (!W || !W.half.length) return; put($("big"), pct(W.avg)); put($("fit"), `on average, ${pct(W.top)} in the busiest half second. ${SAY[W.fit]}`); $("mk").hidden = W.fit === 0 || !W.done;
  const w = $("gr").clientWidth || 340, h = 150, m = 100, y = (v) => h - 20 - (h - 26) * Math.min(v, m) / m, n = 128, bw = w / n;
  $("gr").setAttribute("viewBox", `0 0 ${w} ${h}`);
  $("gr").innerHTML = W.h.map((v, i) => `<rect x="${(i * bw).toFixed(1)}" y="${y(v).toFixed(1)}" width="${Math.max(1, bw - .8).toFixed(1)}" height="${(h - 20 - y(v)).toFixed(1)}" fill="${v > 82 ? "var(--mark)" : "var(--full)"}"/>`).join("") + `<line x1="0" x2="${w}" y1="${y(82)}" y2="${y(82)}" stroke="var(--ink)" stroke-dasharray="4 4"/><text x="0" y="${y(82) - 5}">82%: notes start to wait</text>` + [0, 16, 32, 48, 64].map((s) => `<text x="${s / 64 * w}" y="${h - 4}" text-anchor="${s ? s === 64 ? "end" : "middle" : "start"}">${s} s</text>`).join("");
  put($("grn"), "The first 64 seconds, half a second at a time.");
  const p = [["Echo, room and mixing", W.space * OVER], ...up(10).filter((l) => S.l[l].SND >= 0).map((l) => [`${LN[l]}: ${SOUNDS[S.l[l].SND].n}`, W.parts[l] * OVER, W.got[l]])].sort((a, b) => b[1] - a[1]);
  $("parts").innerHTML = p.map(([t, v, g]) => `<li style="--w:${clamp(v * 2, 0, 100).toFixed(1)}%"><span>${esc(t)}${g === 0 ? " (no place for it)" : ""}</span><i>${v < 9.95 ? v.toFixed(1) : Math.round(v)}%</i></li>`).join("");
  rows(); bar();
};
/* under the bar, one saving at a time, the largest first */
let making = false;
const nearer = (l) => { const id = S.l[l].SND, c = cost(l, id), k = KIND(id); return may(l).filter((s) => s.id !== id && air(s.id) === air(id) && !taken(l, s.id) && cost(l, s.id) <= c - 1.5).sort((a, b) => (b.from.length > 0) - (a.from.length > 0) || (KIND(b.id) === k) - (KIND(a.id) === k) || cost(l, b.id) - cost(l, a.id))[0]; };
const makeFit = async () => {
  if (making) return; making = true; mark(); $("mk").disabled = true; const did = [];
  for (let n = 0; n < 9; n++) {
    const r = await weigh(S); if (!r) break; W = { ...r, ...figures(r) }; if (W.fit === 0) break;
    const rm = ROOMS.find((x) => x[0] === S.g.ROOM); if (rm && rm[2] > 7) { S.g.ROOM = 4; S.g.RLEV = clamp(S.g.RLEV + .15, 0, 1); S.g.RSIZE = clamp(S.g.RSIZE + .2, 0, 1); did.push(`${rm[1]} became the small room`); continue; }
    const f = up(10).filter((l) => S.l[l].SND >= 0 && !S.l[l].OFF && (S.l[l].HIGH > 0 || S.l[l].LOWC > 0)); if (f.length) { for (const l of f) { if (S.l[l].HIGH > 0 && (S.l[l].SND < 500 || own(S.l[l].SND))) S.l[l].TONE = -.25; S.l[l].HIGH = S.l[l].LOWC = 0; } did.push(`the filters on ${f.map((l) => LN[l]).join(", ")} became a darker tone`); continue; }
    const o = up(10).filter((l) => S.l[l].SND >= 0 && !S.l[l].OFF).sort((a, b) => W.parts[b] - W.parts[a]); let hit = false;
    for (const l of o) { const s = nearer(l); if (s) { did.push(`${LN[l]}: ${SOUNDS[S.l[l].SND].n} became ${s.n}`); S.l[l].SND = s.id; hit = true; break; } if (l === 8 && S.l[8].SND < 700 && S.l[8].D0 > .3) { S.l[8].D0 = .3; did.push("Soundscape: two voices"); hit = true; break; } }
    if (!hit) { const l = o.find((k) => k !== 0 && k !== 2); if (l === undefined) break; S.l[l].OFF = 1; did.push(`${LN[l]} is muted`); }
  }
  making = false; $("mk").disabled = false; put($("why"), did.length ? `Changed to fit: ${did.join("; ")}. Undo takes it all back.` : "Nothing had to change."); from = ""; after({ all: true });
};

/* ---- the lines ---- */
const desk = matchMedia("(min-width:1000px)");
const rowHtml = (l) => { const x = S.l[l], s = SOUNDS[x.SND]; return `<div class="ln" id="ln${l}"><div class="rw"><button data-l="${l}" id="r${l}"><b></b><i></i><small></small><canvas id="cv${l}" aria-hidden="true"></canvas></button><button class="mu" data-m="${l}" id="m${l}">Mute</button></div></div>`; };
const rows = () => up(10).forEach((l) => {
  const x = S.l[l], s = SOUNDS[x.SND], e = $("ln" + l), none = !s; e.className = "ln" + (none ? " no" : "") + (x.OFF ? " off" : "") + (l === sel ? " now" : ""); const [b, i, sm] = [...$("r" + l).children];
  put(b, none ? `${LN[l]}: add a sound` : `${LN[l]}: ${s.n}`); put(i, none ? "" : W && W.parts && !x.OFF ? (W.parts[l] * OVER).toFixed(1) + "%" : ""); put(sm, none ? "" : trick(l).n + (x.ROLL && !none ? `, pattern ${x.ROLL + 1}` : "") + (x.ALWAYS && S.g.FORM ? ", always on" : "")); sm.hidden = none; $("cv" + l).toggleAttribute("hidden", none);
  $("r" + l).setAttribute("aria-expanded", l === sel); $("m" + l).setAttribute("aria-pressed", !!x.OFF); put($("m" + l), x.OFF ? "Muted" : "Mute"); $("m" + l).setAttribute("aria-label", `Mute ${LN[l]}`); $("m" + l).hidden = none;
});
const opts = (l, v) => l.map((x) => { const [a, b] = Array.isArray(x) ? x : [l.indexOf(x), x]; return `<option value="${a}"${+a === +v ? " selected" : ""}>${esc(b)}</option>`; }).join("");
const rng = (id, name, v, lo, hi, stp, txt) => `<label for="${id}"><span>${esc(name)}<output id="${id}o" for="${id}">${esc(txt(v))}</output></span><input type="range" id="${id}" min="${lo}" max="${hi}" step="${stp}" value="${v}" style="--p:${(v - lo) / (hi - lo) * 100}%"></label>`;
const sel1 = (id, name, o, v) => `<label for="${id}"><span>${esc(name)}</span><select id="${id}">${opts(o, v)}</select></label>`;
const between = (a, b) => (v) => v < .04 ? a : v > .96 ? b : pct(v * 100), dB = (v) => `${v > 0 ? "+" : v < 0 ? "−" : ""}${Math.abs(v)} dB`, tilt = (a, b) => (v) => Math.abs(v) < .025 ? "as made" : `${pct(Math.abs(v) * 200)} ${v < 0 ? a : b}`, less = (v) => Math.abs(v) < .04 ? "as made" : `${pct(Math.abs(v) * 100)} ${v < 0 ? "less" : "more"}`;
/* a dial with stops: where each one is, and which one a value is in */
const at = (d, i) => { const c = d.cut; if (!c) return (i + .5) / d.o.length; const a = [0, ...c, 1]; return (a[i] + a[i + 1]) / 2; }, which = (d, v) => d.cut ? d.cut.filter((c) => v >= c).length : Math.min(d.o.length - 1, Math.floor(v * d.o.length - .001 * (v >= 1)));
const FMT = {}; let bind = {};
const editor = () => {
  const l = sel, x = S.l[l], s = SOUNDS[x.SND]; let e = $("ed"); if (!e) { e = document.createElement("section"); e.id = "ed"; } e.setAttribute("aria-label", LN[l]); if (desk.matches) $("side").append(e); else if (e.parentNode !== $("ln" + l)) $("ln" + l).append(e);
  if (!s) { e.innerHTML = `<h3>${LN[l]}</h3><button class="pick" id="snd"><b>Pick a sound</b><span>${may(l).filter((q) => q.from.length).length} from your tracks</span></button>`; return; }
  const t = trick(l), f = fam(l, x.SND), bench = x.SND >= 500 && x.SND < 700, isAir = air(x.SND); bind = {};
  const h = [`<div class="two w2" style="align-items:stretch"><div class="lb"><span>${LN[l]}</span><button class="pick" id="snd"><b>${esc(s.n)}</b><span>${(cost(l, x.SND) * OVER).toFixed(1)}%</span></button></div><label for="trk"><span>Trick</span><select id="trk">${TRICKS[f].map(([g, a]) => [g, a.filter((q) => q.line === undefined || q.line === l)]).map(([g, a]) => g ? `<optgroup label="${esc(g)}">${opts(a.map((q) => [q.id, q.n]), t.id)}</optgroup>` : opts(a.map((q) => [q.id, q.n]), t.id)).join("")}</select></label></div><p class="note" style="margin:0">${esc(t.t)}${t.id === 9 && f === "notes" && ![6, 5, 3, 4].some((k) => S.l[k].SND >= 0 && !S.l[k].OFF) ? " Nothing plays for it to answer yet." : ""}${t.id === 25 && ![6, 5, 3, 4].some((k) => k !== l && S.l[k].SND >= 0 && !S.l[k].OFF && S.l[k].TRICK !== 25) ? " Nothing plays for it to repeat yet." : ""}${t.crew ? (crew(t).length < 2 ? " Give it to a few more lines." : ` ${crew(t).map((k) => LN[k]).join(", ")} have it.${crew(t)[0] === l ? "" : ` Its settings are on ${LN[crew(t)[0]]}.`}`) : ""}${t.bench && up(10).some((k) => k !== l && S.l[k].SND >= 0 && (k < 2) === (l < 2) && k < 8 && trick(k).bench && !S.l[k].OFF) ? " Only one line at a time can play one of the Sound bench’s own patterns." : ""}</p>`];
  const D = dials(l, t).map((d) => { const id = "D" + d.k; if (d.o) { bind[id] = (v) => at(d, +v); return sel1("e" + id, d.n, d.o, which(d, x[id])); } FMT["e" + id] = between(d.a, d.b); return rng("e" + id, d.n, x[id], 0, 1, .01, FMT["e" + id]); });
  if (t.step !== undefined) D.push(sel1("eSTEP", "Step", STEPS, x.STEP)); if (l < 2 && !(x.SND === 401 || x.SND === 502 || x.SND === 505 || x.SND === 507 || x.SND === 506 || x.SND === 515)) D.push(sel1("eTURN", "The kit rotates", TURNS, x.TURN));
  if (D.length) h.push(`<div class="two hr">${D.join("")}</div>`);
  const F = FACES[x.SND] || []; if (F.length) h.push(`<div class="two hr">${F.map(([n, a, b, v], k) => { const id = "eV" + k; if (Array.isArray(a)) { const d = { o: a, cut: a.length === 2 ? [.5] : 0 }; bind["V" + k] = (q) => at(d, +q); return sel1(id, n, a, which(d, x["V" + k] < 0 ? b : x["V" + k])); } FMT[id] = between(a, b); return rng(id, n, x["V" + k] < 0 ? v : x["V" + k], 0, 1, .01, FMT[id]); }).join("")}</div>`);
  const M = [], r = (k, n, lo, hi, stp, fm) => { FMT["e" + k] = fm; M.push(rng("e" + k, n, x[k], lo, hi, stp, fm)); };
  r("DB", "Level", -24, 9, 1, dB); if (!bench) r("TONE", isAir ? "Color" : "Tone", -.5, .5, .01, tilt("darker", "brighter")); if (!isAir && l !== 8 && x.SND !== 401 && !F.some((q) => q[0] === "Length")) r("LEN", "Length", 0, 1, .01, (v) => Math.abs(v - .5) < .02 ? "as made" : v < .5 ? "shorter" : "longer");
  if (x.SND < 800 || own(x.SND)) { r("HIGH", "High cut", 0, 1, .01, (v) => v < .01 ? "off" : pct(v * 100)); r("LOWC", "Low cut", 0, 1, .01, (v) => v < .01 ? "off" : pct(v * 100)); r("ECH", "Echo", -1, 1, .01, less); r("ROM", "Room", -1, 1, .01, less); }
  if (!isAir && l > 1) M.push(sel1("eOCT", "Octave", [[-2, "Two down"], [-1, "One down"], [0, "As written"], [1, "One up"], [2, "Two up"]], x.OCT));
  h.push(`<div class="two hr">${M.join("")}</div><div class="f hr">${isAir && f === "airs" || f === "pads" ? "" : `<button id="roll">${t.roll || "Another pattern"}</button>`}${S.g.FORM ? `<button id="alw" aria-pressed="${!!x.ALWAYS}">Always on</button>` : ""}<button id="out">Take it out</button></div>`);
  e.innerHTML = h.join("");
};
/* the row that was tapped stays where it is, whatever opens or closes above it */
const still = (el, f) => { const y = el.getBoundingClientRect().top; f(); const d = el.getBoundingClientRect().top - y; if (d) window.scrollBy(0, d); };
$("lines").innerHTML = up(10).map(rowHtml).join("");
$("lines").addEventListener("click", (e) => { const m = e.target.closest("[data-m]"), r = e.target.closest("[data-l]"); if (m) { const l = +m.dataset.m; mark(); S.l[l].OFF = S.l[l].OFF ? 0 : 1; from = ""; after(); } else if (r) { const l = +r.dataset.l; still(r, () => { if (l === sel && !desk.matches && $("ed") && $("ed").parentNode === $("ln" + l)) { $("ed").remove(); sel = -1; } else sel = l; rows(); if (sel >= 0) editor(); }); store(); if (sel >= 0 && !SOUNDS[S.l[l].SND]) picker(); } });
document.addEventListener("input", (e) => { const t = e.target; if (t.type !== "range") return; const id = t.id, v = +t.value, a = id.slice(0, 1), k = id.slice(1); t.style.setProperty("--p", (v - t.min) / (t.max - t.min) * 100 + "%"); if (a === "e" && sel >= 0) { mark("l" + sel + k); S.l[sel][k] = v; } else if (a === "g") { mark(id); S.g[k] = v; pad(); } else return; if (FMT[id]) put($(id + "o"), FMT[id](v)); from = from && ""; after(); heads(); });
document.addEventListener("change", (e) => {
  const t = e.target; if (t.id === "gBPM") { const f = document.activeElement === t; whole(); if (f) $("gBPM").focus({ preventScroll: true }); } if (t.tagName !== "SELECT") return; const id = t.id, v = +t.value; if (id !== "trk" && !/^[eg][A-Z]/.test(id)) return; mark(); from = "";
  if (id === "trk") { const x = S.l[sel]; x.TRICK = v; fresh(sel, trick(sel)); x.ROLL = 0; editor(); }
  else if (id[0] === "e") { const k = id.slice(1); S.l[sel][k] = bind[k] ? bind[k](v) : v; } else { const k = id.slice(1); S.g[k] = v; if (k === "ECHO" && v === 8) S.g.ETYPE = 0; if (k === "FX") FXF[v].forEach((q, i) => { S.g["FX" + i] = q[3]; }); }
  after(id[0] === "g" ? { all: true } : {});
});
document.addEventListener("click", (e) => {
  const b = e.target.closest("button"); if (!b) return; const x = S.l[sel];
  if (b.id === "snd") picker(); else if (b.id === "roll") { mark(); x.ROLL = (x.ROLL + 1) % 24; from = ""; after(); } else if (b.id === "alw") { mark(); x.ALWAYS = x.ALWAYS ? 0 : 1; b.setAttribute("aria-pressed", !!x.ALWAYS); from = ""; after(); } else if (b.id === "out") { mark(); S.l[sel] = line(); from = ""; after({ all: true }); }
});

/* ---- the sounds, by what they cost ---- */
const picker = () => { $("pk").open || $("pk").showModal(); sounds(); const c = $("pl").querySelector("[aria-pressed=true]"); if (c) c.scrollIntoView({ block: "center" }); };
const sounds = () => {
  const l = sel, cur = S.l[l].SND; put($("pt"), LN[l]); for (const b of $("pf").children) b.setAttribute("aria-pressed", b.dataset.v === view.f); for (const b of $("ps").children) b.setAttribute("aria-pressed", b.dataset.v === view.s);
  const a = may(l).filter((s) => view.f === "all" || s.from.length || s.id === cur); if (view.s === "cost") a.sort((p, q) => cost(l, p.id) - cost(l, q.id));
  const g = view.s === "cost" ? [["", a]] : Object.entries(a.reduce((o, s) => { (o[KIND(s.id)] ??= []).push(s); return o; }, {})), y = $("pl").scrollTop, big = Math.max(...a.map((s) => cost(l, s.id)));
  $("pl").innerHTML = g.map(([h, o]) => (h ? `<h4>${esc(h)}</h4>` : "") + o.map((s) => { const w = taken(l, s.id); return `<button data-s="${s.id}" aria-pressed="${s.id === cur}"${w ? " disabled" : ""} style="--w:${(cost(l, s.id) / big * 100).toFixed(1)}%"><span><b>${esc(s.n)}</b><small>${esc(w || (s.from.length ? s.from.join(", ") : `${s.e}, in none of your tracks`))}</small></span><i>${(cost(l, s.id) * OVER).toFixed(1)}%</i></button>`; }).join("")).join(""); $("pl").scrollTop = y;
};
const slot = (l, id) => { const was = fam(l, S.l[l].SND), none = S.l[l].SND < 0; S.l[l].SND = id; for (const k of [0, 1, 2, 3]) S.l[l]["V" + k] = -1; if (none || fam(l, id) !== was) { S.l[l].TRICK = none && fam(l, FIRST[l]) === fam(l, id) ? FTRICK[l] : tricks(l)[0].id; fresh(l, trick(l)); if (none) S.l[l].DB = [-1, -7, 0, -3, -5, -3, -3, -7, -3, 0][l]; } };
$("pl").addEventListener("click", (e) => { const b = e.target.closest("[data-s]"); if (!b || b.disabled) return; mark(); slot(sel, +b.dataset.s); from = ""; after(); editor(); sounds(); });
$("pf").addEventListener("click", (e) => { if (e.target.dataset.v) { view.f = e.target.dataset.v; store(); sounds(); } }); $("ps").addEventListener("click", (e) => { if (e.target.dataset.v) { view.s = e.target.dataset.v; $("pl").scrollTop = 0; store(); sounds(); } });
$("px").addEventListener("click", () => $("pk").close()); $("pk").addEventListener("click", (e) => { if (e.target === $("pk")) $("pk").close(); }); $("pp").addEventListener("click", () => play(!on));

/* ---- the whole piece ---- */
/* the echo times that differ: Glag's tape counts at half past 120, and the one-bit echo halves what is longer than it can hold */
const reach = (k) => S.g.ETYPE ? BEATS[k] * 60 / S.g.BPM <= 1.36 : S.g.BPM <= 120 || BEATS[k] >= 1, HALF = { 4: 3, 3: 1, 1: 7, 7: 5, 2: 0, 0: 6 }, echo = (k = S.g.ECHO) => { if (k > 7) return k; if (!S.g.ETYPE) return reach(k) ? k : { 5: 7, 6: 0 }[k]; for (let i = 0; i < 4 && !reach(k) && HALF[k] !== undefined; i++) k = HALF[k]; return k; }, open = {};
const lit = () => S.l.some((x) => !x.OFF && ((x.SND >= 500 && x.SND < 800) || own(x.SND)));
const HEAD = { tempo: () => `${S.g.BPM} BPM, ${keyOf(S.g)}`, around: () => S.g.AROUND ? `${AROUNDS[S.g.AROUND]}, ${ROUNDS[S.g.ASPEED].toLowerCase()}` : AROUNDS[0], hand: () => HANDS[S.g.ECHO === 9 ? 0 : S.g.HAND], fx: () => FXS[S.g.FX], shift: () => TEMPOS[S.g.TEMPO][0], form: () => FORMS[S.g.FORM][0], space: () => { const e = ECHOES.find((x) => x[0] === echo())[1], r = ROOMS.find((x) => x[0] === S.g.ROOM)[1]; return `Echo ${e.split(",")[0].toLowerCase()}, ${r === "None" ? "no room" : r.toLowerCase()}`; } };
const heads = () => { for (const k in HEAD) if ($("h-" + k)) put($("h-" + k), HEAD[k]()); };
const whole = () => {
  for (const d of $("all").querySelectorAll("details")) open[d.id] = d.open; const g = S.g, F = FORMS[g.FORM], T = TEMPOS[g.TEMPO], R = (k, n, lo, hi, s, fm) => { FMT["g" + k] = fm; return rng("g" + k, n, g[k], lo, hi, s, fm); }, box = (id, n, t, o) => `<details id="d-${id}"${open["d-" + id] ?? innerWidth >= 760 ? " open" : ""}><summary><b>${n}</b><span id="h-${id}">${esc(HEAD[id]())}</span></summary><div>${t ? `<p class="note" style="margin:0">${esc(t)}</p>` : ""}<div class="two">${o.join("")}</div></div></details>`;
  const fo = [sel1("gFORM", "Who plays when", FORMS.map((x) => x[0]), g.FORM)]; if (g.FORM) { fo.push(sel1("gFEVERY", F[2], BARS, g.FEVERY)); const d = F[3]; if (Array.isArray(d[1])) { fo.push(sel1("gFDEPTH", d[0], [[.2, d[1][0]], [.7, d[1][1]]], g.FDEPTH < d[2][0] ? .2 : .7)); } else fo.push(R("FDEPTH", d[0], 0, 1, .01, between(d[1], d[2]))); } if (g.FORM !== 4) fo.push(R("PAUSE", "Pauses", 0, 1, .01, between("none", "often")));
  const ts = [sel1("gTEMPO", "Tempo shift", TEMPOS.map((x) => x[0]), g.TEMPO)]; if (g.TEMPO) { if (T[2]) ts.push(R("TFAR", T[2], 0, 1, .01, between("hardly", "far"))); ts.push(sel1("gTOFTEN", T[3], T[4], g.TOFTEN)); }
  const e9 = g.ECHO === 9, r9 = g.ROOM === 9, r = ROOMS.map(([a, n, c]) => [a, c ? `${n}, ${c}%` : n]);
  pad(); $("all").innerHTML = box("tempo", "Tempo and key", "", [R("BPM", "Tempo", 40, 240, 1, (v) => `${v} BPM`), R("SWING", "Swing", 0, 1, .01, between("straight", "hard")), sel1("gKEY", "Key", KEYS, g.KEY), OWN_NOTES.includes(g.CHORDS) ? `<label><span>Scale</span><select disabled><option>Set by the chords</option></select></label>` : sel1("gSCALE", "Scale", SCALES.map((x) => x[0].toUpperCase() + x.slice(1)), g.SCALE), `<label for="gCHORDS"><span>Chords</span><select id="gCHORDS">${CH.map(([n, a]) => `<optgroup label="${n}">${opts(a, g.CHORDS)}</optgroup>`).join("")}</select></label>`, sel1("gCSPEED", "Chords change", CSP, g.CSPEED), R("LEVEL", "Level of all", -12, 9, 1, dB)]) + box("shift", "Tempo shifts", T[1], ts) + box("form", "Who plays when", F[1], fo) + box("space", "Echo and room", "", [sel1("gECHO", "Echo", ECHOES.filter((x) => x[0] > 7 || reach(x[0])), echo()), ...(e9 ? [] : [...(g.ECHO === 8 ? [] : [sel1("gETYPE", "Made of", ["Glag’s tape", "One bit, rougher each time"], g.ETYPE)]), R("ELEV", "Echo level", 0, 1, .01, between("silent", "full")), R("EFB", "Repeats", 0, .85, .01, (v) => v < .02 ? "one" : pct(v * 100)), ...(g.ETYPE && g.ECHO < 8 ? [R("EDARK", "Dark", 0, 1, .01, between("bright", "dark")), R("EROUGH", "Rough", 0, 1, .01, between("smooth", "rough"))] : [])]), sel1("gROOM", "Room", r, g.ROOM), ...(r9 ? [] : [R("RLEV", "Room level", 0, 1, .01, between("silent", "full")), R("RSIZE", "Room size", 0, 1, .01, between("small", "large"))])]) + (e9 ? "" : box("hand", "A hand on the echo", "The piece plays its own echo, a little differently each time.", [sel1("gHAND", "What it does", HANDS, g.HAND), ...(g.HAND ? [sel1("gHOFT", "How often", HOFTS, g.HOFT), R("HFAR", "How far", 0, 1, .01, between("gently", "all the way"))] : [])]))
    + box("around", "Around the head", "Lines circle you: left, near, right, far. Bass and main kit stay in the middle. You need headphones or two speakers to hear it: the SP-1 has only one of its own.", [sel1("gAROUND", "Who circles", AROUNDS, g.AROUND), ...(g.AROUND ? [sel1("gASPEED", "Once round takes", ROUNDS, g.ASPEED), R("AWIDE", "How wide", 0, 1, .01, between("narrow", "wide"))] : [])])
    + (lit() || g.FX ? box("fx", "Effect", `${FXT[g.FX] ? FXT[g.FX] + " " : ""}It works on the Sound bench’s sounds and the new ones.`, [sel1("gFX", "Which", FXS, g.FX), ...FXF[g.FX].map(([n, a, b], k) => R("FX" + k, n, 0, 1, .01, between(a, b)))]) : "");
};
/* ---- where to start: the ones where methods meet, the scenes, the ones from Fifteen tight parts with your stars, and the styles ---- */
const GROUPS = [["pre", (p) => p.b === "weld"], ["pre5", (p) => p.b === "new"], ["pre2", (p) => p.b === "tight"], ["pre4", (p) => !p.b]];
const pres = () => {
  const b = (p) => `<button data-p="${p.id}" id="p-${p.id}" aria-pressed="${p.id === from}">${esc(p.n)}</button>`; for (const [id, f] of GROUPS) $(id).innerHTML = PRESETS.filter(f).map(b).join(""); $("pre3").innerHTML = STARS.map(b).join(""); $("mystars").hidden = !STARS.length;
  put($("s-tight"), STARS.length ? `${STARS.length} starred` : "add your stars"); $("topad").hidden = !S.g.HAND || S.g.ECHO > 7;
};
const why = () => put($("why"), (start(from) || {}).t || (S.n ? `“${S.n}”` : ""));
$("starts").addEventListener("click", (e) => { const b = e.target.closest("[data-p]"); if (!b) return; const p = start(b.dataset.p); mark(); S = make(p); from = p.id; put($("why"), p.t); if (on) play(true); after({ all: true }); });
$("tp").addEventListener("submit", (e) => {
  e.preventDefault(); const t = $("tt").value.trim(), { out, bad } = tightPieces(t, TIGHT, PRESETS); if (!out.length) return put($("tsay"), t ? "I can’t find any starred parts in that. The text should start with TIGHT PARTS." : "Paste the list first.");
  const have = stars.split("\n").filter(Boolean), rows = t.split(/\r?\n/).map((x) => x.trim()).filter((x) => x.includes("|") && !have.includes(x) && tightPieces(x, TIGHT, PRESETS).out.length); stars = [...have, ...rows].join("\n"); starsT = Date.now(); starsUp(); $("tt").value = ""; store(); pres(); upStars();
  put($("tsay"), `${rows.length ? `Added ${rows.length}.` : "They’re all here already."}${bad.length ? ` I couldn’t read: ${bad.join(", ")}.` : ""}`);
});
let starsWas = ""; $("tx").addEventListener("click", () => { starsWas = stars; stars = ""; starsT = Date.now(); starsUp(); store(); pres(); upStars(); $("tsay").innerHTML = `Taken off this page. <button type="button" id="tback">Put them back</button>`; });
$("tsay").addEventListener("click", (e) => { if (e.target.id !== "tback") return; stars = starsWas; starsT = Date.now(); starsUp(); store(); pres(); upStars(); put($("tsay"), "They’re back."); });

/* ---- the echo under a finger. It isn't part of the piece: let go, and the piece has its own echo again ---- */
let held = null, throwing = false, latch = false; const finger = () => send({ t: "set", v: [[36, held ? 1 : 0], [37, held ? held.k : 0], [38, held ? held.y : .5], [39, throwing ? 1 : 0]] });
const times = () => LTIMES.map((e, i) => [e, i]).filter(([e]) => reach(e));
const pad = () => {
  const off = S.g.ECHO > 7; $("padband").hidden = off; if (off) { if (held || throwing) { held = null; throwing = false; finger(); } return; } const T = times(); if (held && !T.some(([, i]) => i === held.k)) { held = null; finger(); }
  $("cols").innerHTML = T.map(([, i]) => `<span data-k="${i}">${LSHORT[i]}</span>`).join(""); $("cols").style.gridTemplateColumns = `repeat(${T.length},minmax(0,1fr))`; dot();
};
const dot = () => {
  const T = times(), d = clamp(.15 + .9 * S.g.ELEV + .4 * (S.g.EFB - .5), 0, 1), own = { k: LTIMES.indexOf(echo()), y: clamp((.37 + .4 * d) / .86, 0, 1) }, put1 = (e, q) => { const i = T.findIndex(([, k]) => k === q.k); e.hidden = i < 0; e.style.left = `${(i + .5) / T.length * 100}%`; e.style.top = `${8 + (1 - q.y) * 72}%`; }; put1($("ring"), own); if (held) put1($("dot"), held); else $("dot").hidden = true;
  for (const c of $("cols").children) c.classList.toggle("on", !!held && +c.dataset.k === held.k); $("pad").classList.toggle("live", !!held);
  put($("padsay"), held ? `${ECHOES.find((x) => x[0] === LTIMES[held.k])[1]}, ${held.y < .03 ? "one repeat" : `repeats ${pct(held.y * 100)}`}` : on ? "The ring is the piece’s own echo." : "Press Play, then touch the pad."); $("pad").setAttribute("aria-valuetext", $("padsay").textContent);
};
const hold = (q) => { if (!on) return dot(); if (held && q && held.k === q.k && held.y === q.y) return; held = q; finger(); dot(); };
const spot = (e) => { const r = $("pad").getBoundingClientRect(), T = times(), i = clamp(Math.floor((e.clientX - r.left) / r.width * T.length), 0, T.length - 1); return { k: T[i][1], y: +clamp(1 - ((e.clientY - r.top) / r.height - .08) / .72, 0, 1).toFixed(2) }; };
let touch = -1; $("pad").addEventListener("pointerdown", (e) => { if (touch >= 0 || (e.pointerType === "mouse" && e.button)) return; touch = e.pointerId; try { $("pad").setPointerCapture(touch); } catch (x) {} hold(spot(e)); });
$("pad").addEventListener("pointermove", (e) => { if (e.pointerId === touch) hold(spot(e)); }); const lift = (e) => { if (e.pointerId !== touch) return; touch = -1; if (!latch) hold(null); }; for (const n of ["pointerup", "pointercancel"]) $("pad").addEventListener(n, lift);
$("pad").addEventListener("keydown", (e) => { const m = { ArrowLeft: [-1, 0], ArrowRight: [1, 0], ArrowUp: [0, .05], ArrowDown: [0, -.05] }[e.key]; if (e.key === "Escape") return hold(null); if (!m) return; e.preventDefault(); const T = times(), h = held || { k: LTIMES.indexOf(echo()), y: .6 }, i = clamp(T.findIndex(([, k]) => k === h.k) + m[0], 0, T.length - 1); hold({ k: T[i][1], y: +clamp(h.y + m[1], 0, 1).toFixed(2) }); });
$("pad").addEventListener("blur", () => { if (!latch && touch < 0) hold(null); });
const toss = (v) => { if (v && !on) return dot(); if (throwing === v) return; throwing = v; $("toss").setAttribute("aria-pressed", v); finger(); }; $("toss").addEventListener("pointerdown", (e) => { try { $("toss").setPointerCapture(e.pointerId); } catch (x) {} toss(true); }); for (const n of ["pointerup", "pointercancel", "blur"]) $("toss").addEventListener(n, () => toss(false)); $("toss").addEventListener("keydown", (e) => { if (e.key === " " || e.key === "Enter") { e.preventDefault(); toss(true); } }); $("toss").addEventListener("keyup", () => toss(false)); $("toss").addEventListener("contextmenu", (e) => e.preventDefault()); $("pad").addEventListener("contextmenu", (e) => e.preventDefault());
$("latch").addEventListener("click", () => { latch = !latch; $("latch").setAttribute("aria-pressed", latch); if (!latch) hold(null); });
$("topad").addEventListener("click", () => $("padband").scrollIntoView({ behavior: calm.matches ? "auto" : "smooth", block: "center" }));

/* ---- deal: one of the styles with other sounds and tricks from the tracks, kept under the bar by their measured costs ---- */
const rnd = (a) => a[Math.floor(Math.random() * a.length)];
const deal = () => {
  mark(); const p = rnd(PRESETS.filter((q) => !q.b)), P = make(p), R = Math.random; let c = 24 + 10;
  P.g.KEY = Math.floor(R() * 12); P.g.BPM = Math.round(P.g.BPM * (.92 + .16 * R())); if (R() < .5) P.g.CHORDS = rnd([1, 2, 3, 4, 6, 8, 9, 10, 11, 12, 13, 14, 15]); if (R() < .4) P.g.FORM = Math.floor(R() * 6); if (R() < .3) P.g.TEMPO = Math.floor(R() * 6); P.g.SEED = 1 + Math.floor(R() * 999); P.g.ROOM = 4;
  if (P.g.SCALE !== 5 && R() < .35) P.g.SCALE = rnd([0, 1, 2, 8]);
  P.l.forEach((x, l) => { if (x.SND < 0) return; const a = may(l).filter((s) => s.from.length && air(s.id) === air(x.SND) && !(l === 0 && s.id === 401) && !taken(l, s.id, P)); if (R() < .75 && a.length) { const m = [...a].sort((q, r) => cost(l, q.id) - cost(l, r.id)); x.SND = m[Math.floor(R() ** 1.5 * m.length)].id; } x.ROLL = Math.floor(R() * 12);
    if (R() < .4 && l !== 8 && l !== 9 && x.TRICK !== 9) { const f = TRICKS[fam(l, x.SND)], q = rnd(l === 2 ? f[3][1].filter((t) => ![49, 12].includes(t.id)) : l < 2 ? rnd(f)[1].filter((t) => l === 0 || t.id !== 3) : rnd(f.slice(0, 3))[1]); x.TRICK = q.id; for (const d of dials(l, q)) x["D" + d.k] = d.o ? at(d, Math.floor(R() * d.o.length)) : clamp(d.v + (R() - .5) * .4, 0, 1); if (q.step !== undefined) x.STEP = q.step; }
    else for (const k of [0, 1, 2, 3]) x["D" + k] = clamp(x["D" + k] + (R() - .5) * .2, 0, 1); });
  c = 33 + P.l.reduce((s, x, l) => s + (x.SND >= 0 ? cost(l, x.SND) * (fam(l, x.SND) === "notes" ? .8 : 1) : 0), 0); for (const l of [4, 7, 1, 5]) if (c > 61 && P.l[l].SND >= 0) { c -= cost(l, P.l[l].SND) * .8; P.l[l] = line(); }
  S = P; S.n = ""; from = ""; put($("why"), `Dealt from ${p.n}, with other sounds and tricks.`); if (on) play(true); after({ all: true });
};
$("deal").addEventListener("click", deal); $("undo").addEventListener("click", () => { const h = hist.pop(); if (!h) return; [S, from] = JSON.parse(h); lastKey = ""; $("undo").disabled = !hist.length; why(); after({ all: true }); if ($("pk").open) sounds(); });
$("mk").addEventListener("click", makeFit); $("go").addEventListener("click", () => play(!on));

/* ---- keeping ---- */
const short = (P) => `${P.g.BPM} BPM, ${keyOf(P.g)}`, cpu = () => W && W.done ? `${Math.round(W.avg)}/${Math.round(W.top)}` : "";
const list = () => { const a = Object.entries(saves).filter(([, s]) => !s.gone).sort((x, y) => y[1].t - x[1].t); $("kept").innerHTML = a.map(([id, s]) => `<li><span><b>${esc(s.n || "Untitled")}</b><small>${esc(short(read(s.c)))}${s.load ? `, ${esc(s.load.split("/")[0])}% load` : ""}</small></span><button data-o="${esc(id)}">Open</button><button data-d="${esc(id)}" aria-label="Delete ${esc(s.n)}">Delete</button></li>`).join(""); };
$("sv").addEventListener("submit", (e) => { e.preventDefault(); let n = $("nm").value.trim() || S.n || "Piece"; const h = Object.values(saves).filter((s) => !s.gone).map((s) => s.n), b = n; for (let i = 2; h.includes(n); i++) n = `${b} ${i}`; const id = "p" + Date.now().toString(36); S.n = n; saves[id] = { n, c: code(S, cpu()), t: Date.now(), gone: 0, load: cpu() }; $("nm").value = ""; store(); list(); up1(id); put($("said"), `Saved as “${n}”.`); });
let gone = "";
$("kept").addEventListener("click", (e) => { const o = e.target.closest("[data-o]"), d = e.target.closest("[data-d]"); if (o) { const s = saves[o.dataset.o], P = read(s.c); mark(); S = P; S.n = s.n; from = ""; put($("why"), `“${s.n}” is open.`); if (on) play(true); after({ all: true }); put($("said"), `“${s.n}” is open. Saving keeps it as a new piece.`); } else if (d) { const s = saves[gone = d.dataset.d]; s.gone = 1; s.t = Date.now(); store(); list(); up1(gone); $("said").innerHTML = `Deleted “${esc(s.n)}”. <button id="ret">Put it back</button>`; } });
$("said").addEventListener("click", (e) => { if (e.target.id !== "ret" || !saves[gone]) return; saves[gone].gone = 0; saves[gone].t = Date.now(); store(); list(); up1(gone); put($("said"), "It’s back."); });
$("cp").addEventListener("click", async () => { const c = code(S, cpu()); try { await navigator.clipboard.writeText(c); put($("said"), "Copied. Paste it into our chat and I can read the piece."); } catch (e) { $("cd").value = c; $("cd").select(); put($("said"), "The browser wouldn’t copy, so the code is in the field below. Copy it from there."); } });
$("ld").addEventListener("submit", (e) => { e.preventDefault(); const v = $("cd").value, P = read(v); if (/^\s*TIGHT PARTS/i.test(v)) { $("g-tight").open = true; $("tt").scrollIntoView({ block: "center" }); return put($("said"), "That’s a list of stars. Paste it into “Paste your stars” at the top."); } if (!P) return put($("said"), "That isn’t a code from this page. It should start with HC1."); mark(); S = P; from = ""; $("cd").value = ""; put($("said"), "The code is loaded."); if (on) play(true); after({ all: true }); });

/* ---- the bar, and the notes going by ---- */
let wasOn = false; const bar = () => {
  if (wasOn !== on) { wasOn = on; if (!on) { held = null; throwing = false; $("toss").setAttribute("aria-pressed", false); } dot(); }
  $("go").disabled = !mod; for (const b of [$("go"), $("pp")]) { put(b, !mod ? "Loading" : on ? "Stop" : "Play"); b.disabled = !mod; } const [b, s] = $("now").children, p = start(from);
  put(b, trouble ? "No sound" : on && st ? `Bar ${st[0] + 1}, ${Math.round(st[4])} BPM${st[5] ? ", pause" : ""}` : p ? p.n : S.n || "Your own"); put(s, trouble || (W && W.half.length ? `Load ${pct(W.avg)}, top ${pct(W.top)}` : "Working out the load"));
};
const calm = matchMedia("(prefers-reduced-motion:reduce)"); let drawn = 0, ink = "", mk = "";
const draw = (t) => {
  requestAnimationFrame(draw); if (t - drawn < (calm.matches ? 500 : 33) || !on || !st) return; drawn = t; const cs = getComputedStyle(document.documentElement); if (!(t % 1000 > 40)) ink = ""; if (!ink) { ink = getComputedStyle($("go")).borderColor; mk = getComputedStyle($("lines")).color; }
  const T = tick(), span = 768, px = Math.min(2, devicePixelRatio || 1);
  for (let l = 0; l < 10; l++) {
    const c = $("cv" + l), w = c.clientWidth, h = c.clientHeight; if (!w || c.hidden) continue; const r = c.getBoundingClientRect(); if (r.bottom < 0 || r.top > innerHeight) continue; if (c.width !== Math.round(w * px)) { c.width = Math.round(w * px); c.height = Math.round(h * px); }
    const g = c.getContext("2d"); g.setTransform(px, 0, 0, px, 0, 0); g.clearRect(0, 0, w, h); g.fillStyle = mk; g.globalAlpha = .16; const X = (q) => w - 3 - (T - q) / span * w; for (let b = Math.floor(T / 192); X(b * 192) > 0; b--) g.fillRect(X(b * 192), 0, 1, h);
    if (l > 7) { const a = E[l - 8]; g.globalAlpha = .45; g.beginPath(); g.moveTo(w, h); let x = w; for (let i = a.length - 1; i >= 0; i--) { x = X(a[i][0]); g.lineTo(x, h - a[i][1] * (h - 3)); if (x < 0) break; } g.lineTo(x, h); g.fill(); }
    const a = N[l]; let lo = 200, hi = -1; if (l < 2) { lo = 0; hi = 5; } else for (const n of a) { if (T - n[2] > span) continue; if (n[0] < lo) lo = n[0]; if (n[0] > hi) hi = n[0]; } if (hi - lo < 7) hi = lo + 7;
    for (let i = a.length - 1; i >= 0; i--) { const n = a[i], age = T - n[2]; if (age > span) break; const x = X(n[2]); if (x > w + 2) continue; const y = h - 5 - (n[0] - lo) / (hi - lo) * (h - 9); g.globalAlpha = .3 + .7 * Math.min(1, n[1]); g.fillStyle = age < 26 ? ink : mk; g.fillRect(x, y, Math.max(3, w / 110), 4); }
  }
};
const all = () => { pres(); rows(); if (sel >= 0) editor(); whole(); list(); };
desk.addEventListener("change", () => { if (sel < 0) sel = 3; rows(); editor(); }); const ro = new ResizeObserver(() => loads()); ro.observe($("gr"));
/* where script can keep the piece when the page is replaced under it */
if (window.claude && claude.hot && claude.hot.snapshot) { claude.hot.snapshot(() => ({ c: code(S), n: S.n, from })); if (claude.hot.ready) claude.hot.ready((d) => { const P = !kept && d && read(d.c); if (P) { S = P; S.n = String(d.n || ""); from = d.from || ""; after({ all: true }); } }); }
for (const [g, f] of [["g-new", (p) => p.b === "new"], ["g-tight", (p) => p.b === "tight" || p.b === "star"], ["g-old", (p) => !p.b]]) if (from && start(from) && f(start(from))) $(g).open = true;
why(); if (!desk.matches) sel = -1; else if (sel < 0) sel = 3; all(); bar(); join(); requestAnimationFrame(draw);
loadEngine().then(() => { bar(); soon(); }).catch(() => { trouble = "The sound didn’t load. Reload the page to try again."; bar(); });
}

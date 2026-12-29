const $ = (id) => document.getElementById(id), clamp = (x, a, b) => x < a ? a : x > b ? b : x, up = (n) => [...Array(n).keys()], esc = (s) => s.replace(/[&<>"']/g, (c) => `&#${c.charCodeAt(0)};`);
const put = (id, t) => { if ($(id).textContent !== t) $(id).textContent = t; };
const KEYS = ["C", "D♭", "D", "E♭", "E", "F", "F♯", "G", "A♭", "A", "B♭", "B"], STOPS = [[-3, "1/8"], [-2, "1/4"], [-1, "1/2"], [0, "x1"], [1, "x2"], [2, "x4"], [3, "x8"]];

/* ---- who can play (as in side A's tuner) ---- */
const VOICE = ["Pad", "Bells", "Bass", "Piano", "Marimba", "Drone", "Kalimba", "Flute", "Arp", "Swell", "EP", "Gong", "Pizz", "Shimmer", "Tails", "Pulse", "Strings", "Glow", "Seq", "Super", "Ribbon", "Funk", "Harp", "Harpsichord", "Kit", "Lite Kit", "Perc", "Organ", "Music Box", "Breath", "Chip", "Choir", "Koto", "Grains", "Trumpet", "Timpani", "Sax", "Cello", "Upright", "Haze", "Vibes", "Brushes", "Rhodes", "Guitar", "Prophet", "Tiny skin", "Tiny bar", "Tiny bell", "Tiny iron", "Tiny string", "Tiny low drum", "Tiny triangle", "Tiny drop", "Tiny breath", "Tiny beads", "Tiny 1-bit", "Tiny chip", "Tiny rungler", "Tiny gendy", "Caught notes"];
const LONG = { 2: "Bass, one note at a time", 8: "Arp synth", 10: "EP, electric piano", 12: "Pizz, plucked strings", 18: "Seq, sequencer", 19: "Super, wide saws", 20: "Ribbon, one note at a time", 21: "Funk, one note at a time", 38: "Upright bass", 33: "Grains, bits of the last seconds", 51: "Tiny triangle, NES", 55: "Tiny 1-bit, a clank", 57: "Tiny rungler, rough", 58: "Tiny gendy, held", 53: "Tiny breath, held", 59: "Caught notes, the sound just heard" };
const AIR = ["", "Hum", "Bowed iron", "Light choir", "Turning wind", "Wandering wave", "Dub chords", "Melodica", "Tape flutes", "Low bows", "Rubbed glass", "Overtones"];
const GROUPS = [["Keys and mallets", [3, 10, 42, 27, 23, 4, 40, 6, 28, 1, 11]], ["Plucked", [22, 32, 12, 43]], ["Wind and brass", [7, 34, 36, 29]], ["Bows and voices", [16, 37, 31]], ["Synths", [8, 18, 30, 17, 13, 14, 9, 19, 0, 44]], ["Low", [2, 38, 5, 20, 21, 35]], ["Tiny hits, with a pitch", [45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58]], ["Made of what just played", [59, 33]]];
const KIT = { 0: "Glag", 1: "Cumbia Bell", 2: "Brush Boom", 3: "Brush Comb", 4: "Brush Comb Wet", 5: "Drill Shimmer", 6: "Soggy", 7: "Chip Vespers", 8: "String Drum Mass", 9: "Rungler Rain", 10: "Bead Machine", 11: "1-bit Funeral", 12: "Rule of Three", 13: "Lich Canvas", 14: "Brush Ring", 20: "Lite Kit", 21: "Brushes", 22: "Pulse", 23: "Caught kit",
  30: "Skins between bells", 31: "Rungler", 32: "Shaped noise", 33: "Cells", 34: "Hands on skins", 35: "Clean machine", 36: "Drops of water", 37: "Iron", 38: "Breath kit", 39: "One low drum", 40: "Ticks", 41: "Landings", 42: "Bells and tambourine", 43: "Raked strings",
  44: "Tiny canvas", 45: "Tiny string drums", 46: "Tiny 1-bit", 47: "Tiny beads", 48: "Tiny brushes", 49: "Tiny drill", 50: "Tiny felt", 51: "Tiny gendy" };
const KITS = [["Quadrants’ light drums", up(14).map((i) => 30 + i)], ["Tiny versions of Glag’s kits", up(8).map((i) => 44 + i)], ["Glag’s Kit, 15 tunings", up(15)], ["Glag’s other drums", [20, 21, 22]], ["Made of what just played", [23]]];
const ROT = ["As written", "One place on: the kick’s rhythm on the snare", "Two places on: the kick’s rhythm on the hats"];
const OWN = -1, AIR0 = 100, KIT0 = 200, WITH = 300, COPY = 400, SLIM = 500;      /* COPY: a noise's slim copy, SLIM: any other part's */

/* ---- v23's six effects (lt.h, lt_effects()): what can stand in for each. k its number there, w its name in a code, own what v23's is called; o: number, name, name in a code */
const FX = [
  { k: 1, w: "echo", n: "Echo", own: "v23’s tape echo", o: [[1, "Slim copy", "slim"], [2, "Glag’s tape echo", "glag"], [9, "None", "none"]] },
  { k: 2, w: "room", n: "Room", own: "v23’s reverb", o: [[1, "Slim copy", "slim"], [3, "Glag’s Chamber", "chamber"], [2, "Glag’s Hall", "hall"], [4, "Glag’s Shimmer", "shimmer"], [5, "Glag’s Bloom", "bloom"], [6, "Small room", "small"], [9, "None", "none"]] },
  { k: 0, w: "chorus", n: "Chorus", own: "v23’s chorus", o: [[1, "Slim copy", "slim"], [2, "Glag’s Juno chorus", "juno"], [9, "None", "none"]] },
  { k: 3, w: "tape", n: "Tape wobble", own: "v23’s tape", o: [[1, "Slim copy", "slim"], [9, "None", "none"]] },
  { k: 4, w: "drive", n: "Drive and lo-fi", own: "v23’s drive and lo-fi", o: [[1, "Slim copy", "slim"], [3, "Glag’s Overdrive", "overdrive"], [2, "Glag’s Chebyshev", "chebyshev"], [4, "Glag’s Fuzz", "fuzz"], [5, "Glag’s XOR", "xor"], [9, "None", "none"]] },
  { k: 5, w: "glue", n: "Glue", own: "v23’s glue", o: [[1, "Slim copy", "slim"], [9, "None", "none"]] }];
/* the length of Glag's echo, in beats: its number + 1 */
const TIMES = [[0, "As v23’s", ""], [9, "String, a short tuned one", "string"], [6, "1/8", "1/8"], [7, "1/8 dotted", "1/8."], [8, "1/4", "1/4"], [1, "1/4 dotted", "1/4."], [2, "1/2", "1/2"], [3, "1/2 dotted", "1/2."], [4, "1 bar", "1bar"], [5, "2 bars", "2bars"]];
const WF = ["echo", "verb", "f0", "f1", "f2", "f3", "f4", "f5", "div", "amt", "size", "tail"];     /* what "w" keeps: how much echo and room, the kinds, the echo's length, how much distortion (0: 2 of 4), the room's size in % and its tail, times what it would be (0: as made) */
/* Glag's rooms are at their full size as made, the small one at 40 of 100 */
const roomOf = (w) => w.f2 >= 2 && w.f2 < 9 ? w.f2 : 3, size0 = (w) => roomOf(w) === 6 ? 40 : 100;

/* ---- the harbors: all of it measured on v23 (page.py) ----
 * parts: g the engine's number, k its key in a code, n its name, t its type, own what v23 plays it with, rel how far under the harbor's loudest part it is at
 * each stop (dB), cost at x1/8, x1, x8, slim its slim copy's, ref what its notes' level is measured against, lv its loudness, fix what brings a player to that, near the closest five */
const H = @@DATA@@;
/* the dials that change each player: measured (t/dials.c). 1 brightness, 2 length, 4 echo, 8 room, 16 character, 32 octave, 64 notes at once, 128 trade places, 256 cuts */
const DIAL = @@DIAL@@;
const BIT = { tone: 1, len: 2, echo: 4, verb: 8, chr: 16, oct: 32, n: 64, rot: 128, lp: 256, hp: 256 };
const COL = { pad: "#b8a5f2", low: "#9cc4ff", arp: "#ff6f59", mel: "#f2d091", ans: "#f09cc3", bass: "#b4e35f", comp: "#6fb0e8", more: "#e39a6a", kit: "#8fd3c7", hats: "#d9efe9", wind: "#a6c0bb", siren: "#ffb3a6", hammer: "#d0c49a", ch0: "#8fd3c7", ch1: "#b4e35f", ch2: "#f2d091", ch3: "#ff6f59" };
const DOT = [["Notes", "#ff6f59", ["low", "arp", "mel", "ans", "comp", "more", "ch2", "ch3"]], ["Bass", "#b4e35f", ["bass", "ch1"]], ["Drums", "#8fd3c7", ["kit", "hats", "ch0"]], ["Pad", "#b8a5f2", ["pad"]], ["Noise", "#a6c0bb", ["wind", "siren", "hammer"]]];
/* a part has a card where it is heard at some stop; what is far under the rest is in a list of its own */
const heardAt = (t, k) => t.rel[k + 3] > -36, isCard = (t) => t.rel.some((r) => r > -36);

/* ---- a part's settings: what is written down is only what differs ---- */
const F = ["i", "m", "g", "lp", "hp", "oct", "tone", "len", "echo", "verb", "chr", "rot", "n"], ZERO = { i: OWN, m: 0, g: 0, lp: 0, hp: 0, oct: 0, tone: 0, len: 0, echo: 0, verb: 0, chr: -1, rot: 0, n: 0 };
/* side C as the SP-1 plays it (sp1.json: the settings Quadrants' sidec/settings.json was made of): the same shape as E. LEVEL how much louder or softer the whole piece is there, in dB, TOPS how
 * hard its notes may be struck at most, by part (sidec/pack.py, sidec/tops.json) */
const SP1 = @@SP1@@, LEVEL = @@LEVEL@@, TOPS = @@TOPS@@, copyOf = (x) => JSON.parse(JSON.stringify(x));
let E = copyOf(SP1);                    /* by harbor, then by part's number; "w": the new players' echo and room */
const flat = (e) => JSON.stringify(Object.keys(e || {}).sort().map((g) => [g, Object.keys(e[g]).sort().map((k) => [k, e[g][k]])])), changed = (h) => flat(E[h]) !== flat(SP1[h]), changedPart = (h, g) => flat({ x: (E[h] || {})[g] || {} }) !== flat({ x: (SP1[h] || {})[g] || {} });
/* (tide's chords overlap when they are slow, so it is softer there) */
const levelOf = (h) => LEVEL[h] === undefined ? 0 : Math.pow(10, (LEVEL[h] - (h === 10 && stop < 0 ? [0.9, 1.6, 2.7][-stop - 1] : 0)) / 20);
const topsOf = (h, g, p) => { const x = SP1[h] && TOPS[h], s = x && SP1[h][g]; return !s || s.i !== p.i ? [0, 0, 0] : isKit(p.i) ? [0, 1, 2].map((r) => (x["kit" + r] || 0) / 255) : [(x[g] || 0) / 127, 0, 0]; };
const part = (h, g, e = E) => ({ ...ZERO, ...(e[h] && e[h][g]) }), touched = (h) => !!E[h] && Object.keys(E[h]).length > 0;
function write(h, g, d) { const p = {}; for (const k of F) { const v = d[k]; if (v !== undefined && v !== ZERO[k]) p[k] = v; } E[h] = E[h] || {}; if (Object.keys(p).length) E[h][g] = p; else delete E[h][g]; if (!Object.keys(E[h]).length) delete E[h]; }
const P = (h, g) => H[h].parts.find((t) => t.g === g), isNew = (p) => p.i >= 0 && p.i < SLIM, isSlim = (p) => p.i === SLIM, withOf = (p) => p.i >= WITH && p.i < COPY ? p.i - WITH : -1, placed = (i) => (i >= 45 && i < 60 && i !== 49) || i === KIT0 + 23, onGlag = (i) => ((i >= 0 && i < AIR0) || (i >= KIT0 && i < KIT0 + 30)) && !placed(i), isKitG = (i) => i >= KIT0 && i < KIT0 + 15, isAir = (i) => i > AIR0 && i < KIT0, isKit = (i) => i >= KIT0 && i < WITH, isLight = (i) => i >= KIT0 + 30 && i < WITH;
/* placed: the tiny ones have a place of their own for each part, so they are never in the way of Glag's four */
/* z: a part v23 runs here without a sound, at no cost: it is there as long as any other of v23's own is, and goes with the last of them */
const awake = (h, get) => H[h].parts.some((t) => !t.z && t.glag === undefined && get(t.g).i === OWN && !get(t.g).m);
const fixOf = (t, i) => t.fix[i] || 0;
const LOUDEST = (h) => Math.max(...H[h].parts.map((t) => t.lv));
const slims = (h, get) => H[h].parts.some((t) => isSlim(get(t.g)) && !get(t.g).m), here = (h, get) => awake(h, get) || slims(h, get);      /* v23's side plays: itself, or its slim copies */
const wOf = (h) => (original && h === set ? (original === 2 ? (SP1[h] || {}).w : null) : E[h] && E[h].w) || {}, uses = (h, k) => H[h].use.includes(k);
/* which of an effect's kinds sounds, for v23's side and its slim copies */
const kind = (h, get, w, k) => h === 1 ? 0 : w["f" + k] || (uses(h, k) || awake(h, get) ? 0 : 1);
/* what the engine is told of a part (lq.c, enum F_) */
function told(h, get, hush, w = wOf(h)) {
  const ow = awake(h, get), L = here(h, get), a = up(17).map(() => ({ own: ow ? 1 : 0, f: [ow ? OWN : -2, 1, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0] }));
  for (const t of H[h].parts) {
    if (t.z) continue;
    const p = get(t.g), o = withOf(p), out = p.m || (hush && hush(t)); let gain = p.g;
    if (p.i === OWN) { a[t.g] = out ? { own: 0, f: [-2, 1, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0] } : { own: 1, f: [OWN, Math.pow(10, p.g / 20), 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0] }; continue; }
    /* (a slim copy is played on v23's side; a noise's there while anything else is, and beside the new players when not) */
    if (isSlim(p) || (p.i === COPY && L)) { a[t.g] = out ? { own: 0, f: [-2, 1, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0] } : { own: 1, s: [p.lp, p.hp, Math.pow(2, isSlim(p) ? p.oct : 2 * p.tone), 1 + p.echo / 0.6, 1 + p.verb / 0.6], f: [OWN, Math.pow(10, p.g / 20), 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0] }; continue; }
    if (o >= 0) gain += t.lv - P(h, o).lv; else gain += fixOf(t, p.i);
    a[t.g] = { own: 0, f: [p.i, Math.pow(10, gain / 20), p.lp, p.hp, p.oct, p.tone, p.len, p.echo, p.verb, p.chr, p.rot, p.n, t.ref, out ? 1 : 0, ...topsOf(h, t.g, p)] };
  }
  const e = w.f1 === 9 ? 9 : w.div ? w.div - 1 : -1, v = w.f2 === 9 ? 9 : w.f2 >= 2 ? w.f2 - 2 : -1;
  return { a, lev: levelOf(h), w: [w.echo || 0, w.verb || 0, (w.size || size0(w)) / 100, w.tail || 1], x: { k: up(6).map((k) => kind(h, get, w, k)), div: w.div ? w.div - 1 : -1, amt: w.amt || 2, echo: e, room: v } };
}

/* ---- the state of the page ---- */
let set = 6, vol = 0.8, stop = 0, sp = null, notes = [], marks = [], seen = 0, original = 0, gstep = null, solo = -1, locks = {}, takes = [], past = [], ahead = [], stamp = ["", 0], quiet = {}, byCost = false, begin = 0, rings = [0, 0], ran = 0;      /* ran: the stop the piece has been at since its beginning (null: changed on the way) */
const SEED = 7, state = () => ({ v: 22, E, set, takes, vol, locks, byCost });      /* (v: the settings are those of firmware 0.22 and what was changed since) */
let older = null;                       /* kept by an earlier page, where a harbor began as v23 */
const remember = () => { try { localStorage.setItem("side-c-tuner-1", JSON.stringify(state())); } catch (e) {} };
function recall(d) {
  if (!d || typeof d !== "object") return;
  const e = {};
  for (const h of Object.keys(d.E || {})) if (H[h]) for (const g of Object.keys(d.E[h])) { const p = d.E[h][g], c = {}; if (g !== "w" && !P(+h, +g)) continue; for (const k of g === "w" ? WF : F) if (Number.isFinite(p[k])) c[k] = p[k]; if (Object.keys(c).length) (e[h] = e[h] || {})[g] = c; }
  older = null; if (!(d.v >= 22)) for (const h of Object.keys(SP1)) { if (e[h] && flat(e[h]) !== flat(SP1[h])) (older = older || {})[h] = e[h]; e[h] = copyOf(SP1[h]); }
  E = e; if (H[d.set]) set = d.set; if (Array.isArray(d.takes)) takes = d.takes.filter((t) => typeof t === "string").slice(0, 60); locks = d.locks || {}; byCost = !!d.byCost; if (Number.isFinite(d.vol)) vol = clamp(d.vol, 0, 1);
}

/* ---- the instrument ---- */
@@CORE@@
const WORKLET = TCore.toString() + `
registerProcessor("tuner", class extends AudioWorkletProcessor {
  constructor(o) { super(); this.c = new TCore(o.processorOptions); this.port.onmessage = (e) => this.c.cmd(e.data); }
  process(_, o) { const m = this.c.run(o[0][0], o[0][1]); if (m) this.port.postMessage(m); return true; }
});`;
const un64 = (t) => Uint8Array.from(atob(t), (c) => c.charCodeAt(0)), wasmL = un64("@@WASML@@"), wasmQ = un64("@@WASMQ@@");
try { recall(JSON.parse(localStorage.getItem("side-c-tuner-1") || "null")); } catch (e) {}
const heard = (h, g) => original === 2 ? part(h, g, SP1) : original ? { ...ZERO } : part(h, g);
const hush = (t) => solo >= 0 && t.g !== solo;
const all = (wipe) => gstep !== null && !gplays() ? go() : { t: "set", wipe, ...told(set, (g) => heard(set, g), hush) }, go = () => (gstep = null, { t: "go", h: set, seed: SEED + set, k: stop, at: begin, ...told(set, (g) => heard(set, g), hush) });
let ctx = null, sink = null;
/* Geiger's addendum (addendum/geiger.py, core.js): which of its steps is on, or null */
const GEIG = @@GEIGER@@, GSENT = "QC1|0011C|low=Upright bass,+7dB,match-2.2,oct-2,notes1,tone-0.6,len+0.5,echo+0.38,room+0.5|arp=Upright bass,+6dB,match-14.8,lp700,hp165,oct-2,notes1,tone-0.6,len+0.6,echo+0.6,room+0.6|bass=Pizz,+3dB,match+8.6,hp250,oct+1,tone-0.6,len+0.6,echo+0.08,room+0.28|kit=Tiny 1-bit,+3dB,match+6.6,echo+0.3,room+0.46|hats=with kit|world=echo+0.4,room-0.18|fx=room:small,size:30,tail:1.39,time:string|cpu=51/67";
const GSTEPS = [[-3, "Down 3", "one held chord, G minor. The echo and the room move round it, and a tick falls now and then."], [-2, "Down 2", "no drums. The pad’s two chords drone low, a few plucked notes stay, and the counter all but stops."], [-1, "Down 1", "sparse. Half the notes, one kick a bar, and a snare every other bar."], [0, "Home", "Geiger as it plays at x1 on your SP-1."], [1, "Up 1", "the same tune on a reworked beat: moved kicks, ghost notes, a fill in bar 4, and in bar 8 a pause where only the counter ticks."], [2, "Up 2", "the drums take over. Broken beats, the kit turned round, and the ticks speeding up into a stop. The bass follows the kick, and the high ticks rest half the time."]];
const gplays = () => set === 3 && !original && H[3].parts.filter(isCard).every((t) => { const p = part(3, t.g); return p.m || isNew(p); });
const pre = new TCore({ l: wasmL, q: wasmQ, first: [go()], rate: 48000, vol });
const send = (m) => { if (sink) sink(m); else pre.cmd(m); };

/* a part that rests plays its last note once more (core.js), so that what was just changed is heard now, not at its next one */
const hear = (g) => { const t = P(set, g); if (t && heardAt(t, stop) && !heard(set, g).m) send({ t: "hear", g, n: t.nt ? t.nt[0] : 0, drum: drumsy(t) ? 1 : 0, ref: t.ref || 0 }); };

/* ---- the harbors ---- */
const GRAY = [0, 1, 3, 2], bits = (h) => h.toString(2).padStart(4, "0");
const cardsOf = (h) => H[h].parts.filter(isCard), faintOf = (h) => H[h].parts.filter((t) => !isCard(t) && !t.z);
$("map").innerHTML = GRAY.flatMap((r) => GRAY.map((c) => c * 4 + r)).map((h) => { const l = DOT.filter(([, , k]) => cardsOf(h).some((t) => k.includes(t.k))); return `<button class="hb" type="button" id="h${h}" lang="en" aria-label="${H[h].n}, ${bits(h)}: ${l.map(([n]) => n.toLowerCase()).join(", ")}"><span class="dots">${l.map(([, c]) => `<b style="background:${c}"></b>`).join("")}</span><i></i><span>${H[h].n}</span></button>`; }).join("");
$("key").innerHTML = DOT.map(([n, c]) => `<span><b style="background:${c}"></b>${n}</span>`).join("");
for (const h of up(16)) $("h" + h).addEventListener("click", () => sail(h));
$("stops").innerHTML = STOPS.map(([n, a]) => `<button class="pb" type="button" id="s${n + 3}">${a}</button>`).join("");
for (const [n] of STOPS) $("s" + (n + 3)).addEventListener("click", () => rock(n));
$("gsix").innerHTML = GSTEPS.map(([v, n]) => `<button class="pb" type="button" id="g${v + 3}s">${n}</button>`).join("");
for (const [v] of GSTEPS) $(`g${v + 3}s`).addEventListener("click", () => geig(v));
$("goff").addEventListener("click", () => rock(0));
$("vol").addEventListener("input", (e) => { vol = e.target.value / 100; send({ t: "vol", v: vol }); show(); remember(); });
function sail(h) {
  set = h; est.job = 0; est.id++; begin = 0; ran = 0; solo = -1; original = 0; stop = 0; notes = []; marks = []; seen = 0; quiet = {}; put("live", ""); put("smsg", "");
  send(go()); cards(); show(); weigh(); remember();
}

/* ---- changing something ---- */
const snap = () => JSON.stringify([set, E]);
function commit(key) {                  /* before a change: what Undo goes back to. One drag is one change */
  const n = performance.now();
  if (key && key === stamp[0] && n - stamp[1] < 1200) { stamp[1] = n; return; }
  stamp = [key, n]; past.push(snap()); if (past.length > 200) past.shift(); ahead = [];
}
/* those who shared a player that is gone go back to v23's own */
function orphans(h) { const l = []; for (const t of H[h].parts) { const p = part(h, t.g), o = withOf(p); if (o >= 0 && (!isNew(part(h, o)) || withOf(part(h, o)) >= 0)) { write(h, t.g, { ...p, i: OWN, lp: 0, hp: 0, oct: 0 }); l.push(t.n); } } return l; }
function change(g, d, key) {
  let gave = ""; const clash = d.i !== undefined && cant(set, g, d.i) ? makeRoom(set, g, d.i) : null;
  if (clash && !clash.t) { put("smsg", clash.say); return show(); }
  commit(key); original = 0; const was = part(set, g); if (clash) { write(set, clash.t.g, clash.p); gave = clash.say; } write(set, g, { ...was, ...d });
  const l = orphans(set), sw = d.i !== undefined || l.length > 0, now = part(set, g), side = (p) => p.i === OWN || isSlim(p);
  send(all(sw && (l.length > 0 || !side(was) || !side(now)))); if (sw) put("smsg", l.length ? `${gave ? gave + " " : ""}${l.join(" and ")} shared that player, and ${l.length > 1 ? "are" : "is"} back to v23’s own.` : gave);
  hear(g); after();
}
function after() { show(); weigh(); remember(); }
/* a slider: the sound first, at once, and its own number; all the rest of the page once the hand rests */
let resting = 0;
function turn(t, s, x) {
  const k = s[0], g = t.g, was = part(set, g), v = from(s, t, x); if (v === was[k]) return;
  commit(k + g); original = 0; write(set, g, { ...was, [k]: v }); send(all(false)); put("o" + k + g, s[7](v));
  est.id++; clearTimeout(due); clearTimeout(resting); resting = setTimeout(() => { resting = 0; hear(g); show(); if (owed || k === "len" || (isCut(k) && !was[k] !== !v)) weigh(); }, 180); clearTimeout(kept); kept = setTimeout(remember, 250);
}
let kept = 0;
function back(from, to) {
  if (!from.length) return;
  to.push(snap()); stamp = ["", 0]; const [h, e] = JSON.parse(from.pop()); E = e; original = 0;
  if (h !== set) sail(h); else send(all(true));
  after();
}
$("undo").addEventListener("click", () => back(past, ahead)); $("redo").addEventListener("click", () => back(ahead, past));
const against = (n) => { original = original === n ? 0 : n; send(all(true)); show(); weigh(); };
$("orig").addEventListener("click", () => against(1)); $("as1").addEventListener("click", () => against(2));
$("to23").addEventListener("click", () => { commit(""); original = 0; solo = -1; delete E[set]; send(all(true)); put("smsg", ""); after(); });
$("reset").addEventListener("click", () => { commit(""); original = 0; solo = -1; if (SP1[set]) E[set] = copyOf(SP1[set]); else delete E[set]; send(all(true)); put("smsg", ""); after(); });

/* ---- the parts ---- */
/* the cuts' sliders go only where the player has something to cut: from as high as it reaches with this part's notes (measured: t/reach.c) down to its lowest, and the other way round */
const REACH = @@REACH@@;
function span(t, p) {
  const oct = 12 * p.oct, [mid, high] = t.nt || [52, 62], r = REACH[p.i] || [8000], f = isKit(p.i) ? 60 : 440 * Math.pow(2, (mid + oct - 69) / 12), at = clamp((high + oct - 36) / 16, 0, 2), k = Math.min(1, Math.floor(at)), top = r.length < 3 ? r[0] : r[k] * Math.pow(r[k + 1] / r[k], at - k);
  const hi = clamp(1.2 * top, 5 * f, 9000), lo = clamp(0.8 * f, 65, 0.25 * hi); return { lp: [lo, hi], hp: [clamp(0.6 * f, 30, 400), clamp(8 * f, 700, 3500)] };
}
const near3 = (v) => { const d = v >= 1000 ? 50 : v >= 200 ? 10 : 5; return Math.round(v / d) * d; };
const toCut = (k, t, p, x) => { const [a, b] = span(t, p)[k]; return k === "lp" ? x >= 100 ? 0 : near3(a * Math.pow(b / a, x / 99)) : x <= 0 ? 0 : near3(a * Math.pow(b / a, (x - 1) / 99)); };
const ofCut = (k, t, p) => { const v = p[k]; if (!v) return k === "lp" ? 100 : 0; const [a, b] = span(t, p)[k], x = 99 * Math.log(v / a) / Math.log(b / a); return k === "lp" ? clamp(Math.round(x), 0, 99) : clamp(Math.round(1 + x), 1, 100); };
const hz = (v) => v >= 1000 ? (v / 1000).toFixed(1) + " kHz" : v + " Hz", sg = (v, d = 0) => (v > 0 ? "+" : v < 0 ? "−" : "") + Math.abs(v).toFixed(d), pct = (v) => v ? sg(v * 100) + "%" : "as it is", db = (v) => v ? sg(v, 1) + " dB" : "as it is";
/* a slider: field, name, least, most, step, to the slider, from it, in words */
const VOL = ["g", "Volume", -24, 12, 0.5, (v) => v, (x) => x, db];
const CUT = [["lp", "High cut", 0, 100, 1, null, null, (v) => v ? "above " + hz(v) : "off"], ["hp", "Low cut", 0, 100, 1, null, null, (v) => v ? "below " + hz(v) : "off"]];
const MORE = [...[["tone", "Brightness"], ["len", "Length"], ["echo", "Echo"], ["verb", "Room"]].map(([k, n]) => [k, n, -60, 60, 2, (v) => Math.round(v * 100), (x) => x / 100, pct]), ["chr", "Character", -2, 100, 2, (v) => v < 0 ? -2 : Math.round(v * 100), (x) => x < 0 ? -1 : x / 100, (v) => v < 0 ? "its own" : Math.round(v * 100) + "%"]];
const SL = [VOL, ...CUT, ...MORE], isCut = (k) => k === "lp" || k === "hp";
/* what a slider at x sets, and where a setting puts it */
const from = ([k, , , , , , un], t, x) => isCut(k) ? toCut(k, t, part(set, t.g), x) : un(x), onto = ([k, , , , , to], t, p) => isCut(k) ? ofCut(k, t, p) : to(p[k]);
const drumsy = (t) => t.t === "drums", noisy = (t) => t.t === "noise";
const nameI = (h, i) => i === OWN ? "" : i === COPY || i === SLIM ? "Its slim copy" : i >= WITH ? `Together with ${low(P(h, i - WITH))}` : i >= KIT0 ? KIT[i - KIT0] : i >= AIR0 ? AIR[i - AIR0] : VOICE[i], label = (i) => i === COPY || i === SLIM ? "Slim copy" : i >= KIT0 && i < WITH ? KIT[i - KIT0] : i >= AIR0 && i < KIT0 ? AIR[i - AIR0] : LONG[i] || VOICE[i];
const low = (t) => (/^(the|its) /i.test(t.n) ? "" : "the ") + t.n[0].toLowerCase() + t.n.slice(1), nameOf = (t, p) => p.i === OWN ? t.own : nameI(set, p.i);
/* does this dial do anything to this player? And is it heard in the harbor at all (t.mute, slim copies and new players: measured, t/ctx.js)? A part turned up well above its place, or soloed, has them all; so has one that stands out more at this stop than at x1, where that was measured */
const dialOf = (t, p, k) => k === "g" || (!(t.mute && !p[k] && p.g < 6 && solo !== t.g && t.rel[stop + 3] < t.rel[3] + 4 && t.mute[isSlim(p) || (p.i === COPY && slims(set, (g) => part(set, g))) ? 0 : 1].includes(k)) && p.i !== OWN && (isSlim(p) ? t.dial.includes(k) : withOf(p) >= 0 ? k === "oct" && !drumsy(t) : p.i === COPY ? ["tone", "echo", "verb"].includes(k) && (k !== "tone" || t.k === "wind") : !!((DIAL[p.i] || 0) & BIT[k]) && (k !== "n" || t.poly > 1) && (k !== "rot" || drumsy(t))));
/* can this part have that player now? "" or why not: as on the SP-1, four of Glag's, a light pad and a light kit at once */
function cant(h, g, i, get = (x) => part(h, x)) {
  const o = H[h].parts.filter((t) => t.g !== g).map((t) => get(t.g).i);
  if (onGlag(i) && o.filter(onGlag).length >= 4) return "All four of Glag’s are taken";
  if (isAir(i) && o.some(isAir)) return "The light pad is taken";
  if (isLight(i) && o.some(isLight)) return "The light kit is taken";
  if (isKitG(i) && o.some(isKitG)) return "Glag’s Kit is taken";
  return "";
}
/* who gives way when a part is handed a player there is no room for, and to what: whoever is left out, or heard the least; the drums last. It goes to what comes closest of the players
 * there is room for, a tiny one as a rule; drums share the new kit */
function givesWay(h, g, i) {
  const kit = isLight(i) || (isKitG(i) && H[h].parts.some((t) => t.g !== g && isKitG(part(h, t.g).i))), same = isAir(i) ? isAir : isLight(i) ? isLight : kit ? isKitG : onGlag;
  return H[h].parts.filter((t) => t.g !== g && same(part(h, t.g).i) && free(t)).map((t) => [t, (part(h, t.g).m ? -200 : 0) + t.rel[stop + 3] + part(h, t.g).g + (drumsy(t) ? 60 : 0)]).sort((a, b) => a[1] - b[1]).map(([t]) => t)[0];
}
function makeRoom(h, g, i) {
  const t = givesWay(h, g, i), what = isAir(i) ? "one light pad" : isLight(i) ? "one light kit" : isKitG(i) && H[h].parts.some((x) => x.g !== g && isKitG(part(h, x.g).i)) ? "one of Glag’s Kits" : "four of Glag’s bigger instruments";
  if (!t) return { say: `The SP-1 plays ${what} at once, and what has ${what.startsWith("four") ? "them" : "it"} here is locked. Unlock a part, or pick a Tiny one: those always have room.` };
  const G = (x) => x === g ? { ...ZERO, i } : part(h, x), had = new Set(H[h].parts.map((x) => G(x.g).i)), p = { ...part(h, t.g), chr: -1 }, shares = drumsy(t) && drumsy(P(h, g));
  const n = shares ? WITH + g : wants(h, t, G).find((x) => !had.has(x) && (t.t === "chords" || !isAir(x))); p.i = n === undefined ? (h === 1 ? OWN : SLIM) : n;
  return { t, p, say: `${t.n} made room and ${shares ? "plays on the same kit" : `went to ${nameI(h, p.i) || "v23’s own"}`} now: the SP-1 plays ${what} at once. Undo brings it back.` };
}
const partners = (h, t) => H[h].parts.filter((x) => x.g !== t.g && drumsy(x) === drumsy(t) && !noisy(x) && !noisy(t) && isNew(part(h, x.g)) && withOf(part(h, x.g)) < 0);
const offered = (t, i) => t.fix[i] !== undefined || part(set, t.g).i === i;
function choices(t) {
  if (noisy(t)) return [["", [COPY]]]; if (t.glag !== undefined) return choicesNew(t);
  return [["", [SLIM]], ...choicesNew(t)];
}
function choicesNew(t) {
  const near = [["Closest", t.near]], w = partners(set, t).map((x) => WITH + x.g).filter((i) => !H[set].parts.some((x) => withOf(part(set, x.g)) === t.g));
  const rest = drumsy(t) ? KITS.map(([n, l]) => [n, l.map((i) => KIT0 + i)]) : t.t === "chords" ? [["Quadrants’ light pads", up(11).map((i) => 101 + i)], ...GROUPS] : [...GROUPS, ["Quadrants’ light pads", up(11).map((i) => 101 + i)]];
  return [...(w.length ? [["Share a player", w]] : []), ...near, ...rest.map(([n, l]) => [n, l.filter((i) => offered(t, i))])].filter(([, l]) => l.length);
}
/* where the rocker has to be for a part that does not play here */
const nearest = (t) => STOPS.map(([n]) => n).filter((n) => heardAt(t, n)).sort((a, b) => Math.abs(a - stop) - Math.abs(b - stop))[0], nameS = (n) => STOPS[n + 3][1];
const rock = (n) => { stop = n; if (gstep !== null) { ran = n; begin = 0; send(go()); } else { ran = null; send({ t: "rock", v: n, lev: levelOf(set) }); } show(); weigh(); };
/* a step of Geiger's addendum. v23's own sound cannot play them: whatever of Geiger is still v23's takes the player it has on the SP-1 */
function geig(v) {
  original = 0; const l = cardsOf(3).filter((t) => { const p = part(3, t.g); return !p.m && !isNew(p); });
  if (l.length) {
    const g = parse(GSENT).out; commit(""); for (const t of l) write(3, t.g, g[t.g]); if (!(E[3] || {}).w) (E[3] = E[3] || {}).w = g.w; orphans(3);
    put("smsg", l.length === cardsOf(3).length ? "The new steps need Geiger’s light players, so Geiger is as on the SP-1 again. Undo brings yours back." : `The new steps can’t use v23’s own sound, so ${list(l.map(low))} ${l.length > 1 ? "have" : "has"} the player from the SP-1. Undo takes ${l.length > 1 ? "them" : "it"} out again.`);
  }
  const m = { t: "geig", v, h: 3, seed: SEED + 3, d: GEIG, ...told(3, (g) => part(3, g), hush) }; stop = 0; ran = null; gstep = v; send(m); show(); weigh(); remember();
}
const slide = (g, [k, n, a, b, st]) => `<label for="${k}${g}" id="l${k}${g}">${n} <output id="o${k}${g}"></output><input type="range" id="${k}${g}" min="${a}" max="${b}" step="${st}"></label>`;
const NOTES = ["As written, up to four", "One", "Two", "Three"];
const price = (t, i) => i === OWN ? costAt(t.cost) : i === COPY ? t.copy : i === SLIM ? costAt(t.slim) : i >= WITH ? 0 : (t.est[i] || 0);
/* who can play a part: in groups, or (Sort: by cost) all of them from the cheapest up */
const lineup = (t) => { const l = [["", [OWN]], ...choices(t)]; return byCost ? [["Cheapest first", [...new Set(l.flatMap(([, x]) => x))].sort((a, b) => price(t, a) - price(t, b))]] : l; };
function options(t) {
  const c = (i) => i >= WITH && i < COPY ? "" : i === OWN ? ` (${price(t, i).toFixed(0)})` : ` (${pts(price(t, i))})`;
  return lineup(t).map(([n, l]) => { const o = l.map((i) => `<option value="${i}">${esc(i === OWN ? `${t.own}: v23’s own` : i >= WITH ? nameI(set, i) : label(i))}${c(i)}</option>`).join(""); return n ? `<optgroup label="${n}">${o}</optgroup>` : o; }).join("");
}
/* the cards by what their parts take now, the dearest first. They are put in order when it is asked for, in a new harbor, and when a button changes several: not under your hand */
const takesNow_ = (t) => { const p = heard(set, t.g); return p.m ? -1 : weight && !owed && weight.h === set && weight.k === stop && weight.p[t.g] !== undefined ? weight.p[t.g] : price(t, p.i); };
const inOrder = () => byCost ? cardsOf(set).map((t, i) => [t, takesNow_(t), i]).sort((a, b) => b[1] - a[1] || a[2] - b[2]).map(([t]) => t) : cardsOf(set);
function arrange() {
  const q = $("quads"), l = inOrder().map((t) => $("n" + t.g).closest("section")); if (l.some((e, i) => q.children[i] !== e)) l.forEach((e) => q.appendChild(e));
  const r = $("room").querySelector(".quads"), f = r && FX.filter((x) => $("f" + x.k)); if (!f) return;
  if (byCost) f.sort((a, b) => fxNow(b.k) - fxNow(a.k)); const m = f.map((x) => $("f" + x.k).closest("section")); if (m.some((e, i) => r.children[i] !== e)) m.forEach((e) => r.appendChild(e));
}
const fxNow = (k) => { const v = wOf(set)["f" + k] || 0; return fxCost(set, k, v || dflt(k)); };
function sortBy(on) { byCost = on; show(); arrange(); remember(); }
$("sn").addEventListener("click", () => sortBy(false)); $("sc").addEventListener("click", () => sortBy(true));
function cards() {
  cards.key = set;
  $("quads").innerHTML = inOrder().map((t) => { const g = t.g; return `<section class="tk" style="--c:${COL[t.k]}" aria-labelledby="n${g}"><div class="lvl" aria-hidden="true"><i id="v${g}"></i></div><div class="th"><h2 id="n${g}">${t.n}</h2><span id="p${g}"></span></div><p class="was" id="w${g}"></p>
  <label for="i${g}">Played by<select id="i${g}"></select></label><p class="why" id="y${g}"></p><div id="off${g}" hidden><p class="why">${t.n} doesn’t play at this tempo.</p><div class="act"><button class="pb" type="button" id="go${g}"></button></div></div><div id="dl${g}">
  ${noisy(t) ? "" : `<div class="pick"><button class="pb" type="button" id="b${g}" aria-label="${t.n}: the one before">Prev</button><button class="pb" type="button" id="a${g}" aria-label="${t.n}: the next one">Next</button><button class="pb" type="button" id="d${g}" aria-label="Shuffle ${t.n} only">Shuffle</button><button class="pb" type="button" id="l${g}" aria-label="Lock ${t.n}: Shuffle and Cheap stand-ins leave it alone">Lock</button></div>`}
  ${slide(g, VOL)}${CUT.map((x) => slide(g, x)).join("")}</div>
  <div class="pick" style="grid-template-columns:repeat(3,minmax(0,1fr))"><button class="pb" type="button" id="m${g}" aria-label="Leave ${t.n} out">Leave out</button><button class="pb" type="button" id="so${g}" aria-label="Hear only ${t.n}">Solo</button><button class="pb" type="button" id="r${g}" aria-label="${SP1[set] ? `Put ${t.n} back to how the SP-1 has it` : `Put ${t.n} back to v23’s own`}">Reset</button></div>
  <details id="more${g}"><summary>More</summary><label for="n_${g}" id="ln${g}">Notes at once<select id="n_${g}">${NOTES.map((n, i) => `<option value="${i}">${n}</option>`).join("")}</select></label><label for="rot${g}" id="lrot${g}">Drums trade places<select id="rot${g}">${ROT.map((r, i) => `<option value="${i}">${r}</option>`).join("")}</select></label><label for="oct${g}" id="loct${g}">Octave<select id="oct${g}">${[-2, -1, 0, 1, 2].map((v) => `<option value="${v}">${v ? `${Math.abs(v) > 1 ? "Two" : "One"} ${v < 0 ? "down" : "up"}` : "As written"}</option>`).join("")}</select></label>${MORE.map((x) => slide(g, x)).join("")}</details></section>`; }).join("");
  for (const t of cardsOf(set)) {
    const g = t.g, to = (i) => { const p = part(set, g); change(g, i === OWN ? { ...ZERO, m: p.m } : { ...p, i, g: p.i === OWN ? 0 : p.g, chr: -1 }); };
    const step = (d) => { const l = [...new Set(lineup(t).flatMap(([, x]) => x))]; let i = l.indexOf(part(set, g).i); for (let n = 0; n < l.length; n++) { i = (i + d + l.length) % l.length; if (!cant(set, g, l[i])) break; } to(l[i]); };
    $("i" + g).addEventListener("change", (e) => to(+e.target.value));
    if (!noisy(t)) { $("b" + g).addEventListener("click", () => step(-1)); $("a" + g).addEventListener("click", () => step(1)); $("d" + g).addEventListener("click", () => shuffle([t], true)); $("l" + g).addEventListener("click", () => { const n = set + "." + g; if (locks[n]) delete locks[n]; else locks[n] = 1; show(); remember(); }); }
    for (const s of SL) $(s[0] + g).addEventListener("input", (e) => turn(t, s, +e.target.value));
    $("m" + g).addEventListener("click", () => { commit(""); original = 0; write(set, g, { ...part(set, g), m: part(set, g).m ? 0 : 1 }); if (solo === g) solo = -1; send(all(false)); hear(g); if (part(set, g).m && weight && weight.h === set && weight.p[g]) { weight.avg -= weight.p[g]; weight.top -= weight.p[g]; weight.p[g] = 0; bill(); } after(); }); $("so" + g).addEventListener("click", () => { solo = solo === g ? -1 : g; send(all(false)); if (solo === g) hear(g); show(); }); $("go" + g).addEventListener("click", () => rock(nearest(t)));
    $("r" + g).addEventListener("click", () => change(g, part(set, g, SP1)));
    $("n_" + g).addEventListener("change", (e) => change(g, { n: +e.target.value })); for (const n of ["rot", "oct"]) $(n + g).addEventListener("change", (e) => change(g, { [n]: +e.target.value }));
  }
  const f = faintOf(set);
  $("faint").hidden = !f.length;
  if (f.length) {
    $("faint").innerHTML = `<h2 id="nfaint">Too faint to hear</h2><p id="fsay"></p><div class="act" role="group" aria-label="Too faint to hear: which of them play">${f.map((t) => `<button class="pb" type="button" id="q${t.g}"></button>`).join("")}</div>`;
    for (const t of f) $("q" + t.g).addEventListener("click", () => { commit(""); original = 0; write(set, t.g, { ...part(set, t.g), m: part(set, t.g).m ? 0 : 1 }); send(all(false)); after(); });
  }
  effects();
}
/* ---- the harbor's effects: only those it uses ---- */
const FXAT = {}; for (const f of FX) FXAT[f.k] = f;
const isG = (k, v) => v >= 2 && v < 9;
/* what an effect takes at this stop, its kind v. Glag's: from the SP-1's own budget (DEVICE_BUDGET.md), the other three rooms beside the Chamber as weighed */
const GLAGS = [[0, 0, 3.2], [0, 0, 5.6], [0, 0, 25, 13, 22, 21.5, 6.6], [], [0, 0, 3.1, 2.7, 2.1, 2.7], []];
const fxCost = (h, k, v, at = stop) => v === 9 ? 0 : v === 0 ? (H[h].fxo[k] ? costAt(H[h].fxo[k], at) : 0) : v === 1 ? H[h].fxs[k] : GLAGS[k][v];
const pts = (v) => v.toFixed(v < 9.95 ? 1 : 0);
function world(d, key) { commit(key || ""); original = 0; const w = { ...((E[set] || {}).w || {}) }; for (const k in d) if (d[k]) w[k] = d[k]; else delete w[k]; E[set] = E[set] || {}; if (Object.keys(w).length) E[set].w = w; else delete E[set].w; if (!Object.keys(E[set]).length) delete E[set]; send(all(false)); }
function effects() {
  const row = (f) => `<section class="tk" style="--c:var(--foam)" aria-labelledby="nf${f.k}"><div class="th"><h3 id="nf${f.k}">${f.n}</h3><span id="pf${f.k}"></span></div><label for="f${f.k}">Made by<select id="f${f.k}"></select></label>${f.k === 1 ? `<label for="wecho" id="lwecho">Echo, more or less <output id="owecho"></output><input type="range" id="wecho" min="-60" max="60" step="2"></label><label for="wdiv" id="lwdiv">Echo time<select id="wdiv">${TIMES.map(([v, n]) => `<option value="${v}">${n}</option>`).join("")}</select></label>` : f.k === 2 ? `<label for="wverb" id="lwverb">Room, more or less <output id="owverb"></output><input type="range" id="wverb" min="-60" max="60" step="2"></label><label for="wsize" id="lwsize">Size <output id="owsize"></output><input type="range" id="wsize" min="15" max="100" step="5"></label><label for="wtail" id="lwtail">Tail <output id="owtail"></output><input type="range" id="wtail" min="-100" max="100" step="4"></label>` : f.k === 4 ? `<label for="wamt" id="lwamt">How much<select id="wamt">${[1, 2, 3, 4].map((v) => `<option value="${v}">${v} of 4</option>`).join("")}</select></label>` : ""}</section>`;
  const l = FX.filter((f) => uses(set, f.k) || (set === 1 && (f.k === 1 || f.k === 2)));
  $("room").innerHTML = `<h2 id="nroom">Echo, room and the other effects</h2><p id="sroom"></p><p class="why" id="mroom" style="max-width:70ch" hidden></p><div class="quads">${l.map(row).join("")}</div><div class="act" id="idle" role="group" aria-label="Effects v23 runs here with nothing going through them">${set === 1 ? "" : FX.filter((f) => !uses(set, f.k)).map((f) => `<button class="pb" type="button" id="z${f.k}"></button>`).join("")}</div>`;
  for (const f of l) $("f" + f.k).addEventListener("change", (e) => { const v = +e.target.value, w = wOf(set); if (f.k === 2) rings = [0, 0]; world({ ["f" + f.k]: v === dflt(f.k) ? 0 : v, ...(f.k === 1 && v !== 2 ? { div: 0 } : f.k === 2 ? { size: 0, tail: 0 } : f.k === 4 && !isG(4, v) ? { amt: 0 } : {}) }); after(); });
  for (const f of FX) if ($("z" + f.k)) $("z" + f.k).addEventListener("click", () => { world({ ["f" + f.k]: (wOf(set)["f" + f.k] || 0) ? 0 : 9 }); after(); });
  for (const [k, id] of [["div", "wdiv"], ["amt", "wamt"]]) if ($(id)) $(id).addEventListener("change", (e) => { world({ [k]: k === "amt" && +e.target.value === 2 ? 0 : +e.target.value }); after(); });
  for (const k of ["echo", "verb", "size", "tail"]) if ($("w" + k)) $("w" + k).addEventListener("input", (e) => { const v = +e.target.value; world({ [k]: k === "size" ? (v === size0(wOf(set)) ? 0 : v) : k === "tail" ? (v ? +Math.pow(4, v / 100).toFixed(2) : 0) : v / 100 }, "w" + k); said(); clearTimeout(resting); resting = setTimeout(() => { resting = 0; show(); if (owed) weigh(); }, 180); clearTimeout(kept); kept = setTimeout(remember, 250); });
}
/* the echo's and the room's dials, in words. How long it rings: as the engine has it now (rings), and at once by what the two dials do to it */
function said() {
  const w = wOf(set), small = roomOf(w) === 6, sz = (w.size || size0(w)) / 100, tl = w.tail || 1, base = rings[isG(2, w.f2 || 0) && set !== 1 && here(set, (g) => heard(set, g)) ? 0 : 1] / (rings[2] || 1), s = base * tl * (small ? 0.25 + 1.5 * sz : sz);
  for (const k of ["echo", "verb"]) if ($("w" + k)) put("ow" + k, pct(w[k] || 0));
  if ($("wsize")) { put("owsize", `${Math.round(sz * 100)}%`); put("owtail", s > 0 && Number.isFinite(s) ? `about ${s < 9.5 ? s.toFixed(1) : Math.round(s)} seconds` : ""); }
}
/* with only new players left, an effect is Glag's or none: what counts as untouched then */
const dflt = (k) => set !== 1 && here(set, (g) => heard(set, g)) ? 0 : k === 1 ? 2 : k === 2 ? 3 : 0;
function showFx() {
  const get = (g) => heard(set, g), L = set !== 1 && here(set, get), own = awake(set, get), nw = H[set].parts.some((t) => isNew(get(t.g)) && !get(t.g).m && !(get(t.g).i === COPY && L)), w = wOf(set);
  $("room").hidden = !L && !nw;
  put("sroom", set === 1 ? "Glag’s echo and room of the new players." : !L ? "The new players go through Glag’s echo and room." : nw ? "For v23’s own parts and their slim copies. The new players always go through Glag’s echo and room; pick those here too, and they run only once." : own ? "v23’s own until you change them. A slim copy sounds nearly the same for much less; Glag’s have their own sound." : "Nothing here is v23’s own sound now, so its effects can go too: slim copies, or Glag’s.");
  const big = L ? [1, 2].filter((k) => kind(set, get, w, k) === 1).map((k) => k === 1 ? "echo" : "room") : [];
  $("mroom").hidden = !big.length; put("mroom", `The slim ${big.join(" and ")} sound${big.length > 1 ? "" : "s"} closest to v23, but need${big.length > 1 ? "" : "s"} about ${big.length > 1 ? 100 : big[0] === "echo" ? 65 : 35} KB of memory, and the SP-1 has about 8 KB left. To build this harbor in, pick Glag’s: they are in there already, for about the same load.`);
  const lost = (k) => !stop && !w[k] && !!H[set].mute && H[set].mute[own || L ? 0 : 1].includes(k);
  for (const f of FX) {
    const e = $("f" + f.k), z = $("z" + f.k);
    if (z) { z.hidden = !own; const off = w["f" + f.k] === 9; z.setAttribute("aria-pressed", !off); put("z" + f.k, `${f.n}, ${pts(fxCost(set, f.k, 0))} points${off ? ": left out" : ", nothing goes through it"}`); }
    if (!e) continue;
    const html = (L ? `<option value="0">${f.own} (${pts(fxCost(set, f.k, 0))})</option>` : "") + f.o.filter(([v]) => L || isG(f.k, v) || v === 9).sort((a, b) => byCost ? fxCost(set, f.k, a[0]) - fxCost(set, f.k, b[0]) : 0).map(([v, n]) => `<option value="${v}">${n}${v === 9 ? "" : ` (${pts(fxCost(set, f.k, v))})`}</option>`).join("");
    e.closest("section").hidden = !L && f.k !== 1 && f.k !== 2;
    if (e.dataset.h !== html) e.innerHTML = e.dataset.h = html;
    const v = w["f" + f.k] || 0, sh = !L && !isG(f.k, v) && v !== 9 ? dflt(f.k) : v; e.value = sh; e.classList.toggle("ch", v !== 0);
    put("pf" + f.k, sh === 9 ? "none" : `${pts(fxCost(set, f.k, sh))} points`);
    if (f.k === 1) { $("lwecho").hidden = (sh === 9 && !nw) || lost("echo"); $("lwdiv").hidden = sh !== 2 || set === 1; $("wdiv").value = w.div || 0; }
    if (f.k === 2) {
      $("lwverb").hidden = sh === 9 || lost("verb"); const g = isG(2, sh) || (nw && sh !== 9), c = size0(w); $("lwsize").hidden = $("lwtail").hidden = !g || lost("verb");
      const z = w.size || c, y = w.tail ? Math.round(25 * Math.log(w.tail) / Math.log(4)) * 4 : 0; if (+$("wsize").value !== z) $("wsize").value = z; if (+$("wtail").value !== y) $("wtail").value = y;
    }
    if (f.k === 4) { $("lwamt").hidden = !isG(4, sh); $("wamt").value = w.amt || 2; }
  }
  $("idle").hidden = !own || !$("idle").children.length;
  for (const k of ["echo", "verb"]) if ($("w" + k)) { const v = w[k] || 0; if (+$("w" + k).value !== Math.round(v * 100)) $("w" + k).value = Math.round(v * 100); }
  said();
}
const list = (a) => a.length > 1 ? a.slice(0, -1).join(", ") + " and " + a[a.length - 1] : a[0] || "";
/* everything on the page that shows a setting */
function show() {
  if (cards.key !== set) cards();
  const l = cardsOf(set);
  up(16).forEach((i) => { $("h" + i).setAttribute("aria-pressed", i === set); $("h" + i).classList.toggle("ed", changed(i)); $("h" + i).classList.toggle("sp", !!SP1[i]); });
  for (const [n] of STOPS) $("s" + (n + 3)).setAttribute("aria-pressed", n === stop && gstep === null);
  $("gadd").hidden = set !== 3; $("goff").hidden = gstep === null;
  for (const [v, n, d] of GSTEPS) { $(`g${v + 3}s`).setAttribute("aria-pressed", v === gstep); if (v === gstep) put("gsay", `${n}: ${d}`); } if (gstep === null) put("gsay", "Pick one to hear it.");
  if (+$("vol").value !== Math.round(vol * 100)) $("vol").value = Math.round(vol * 100); put("ovol", Math.round(vol * 100) + "%");
  const own = l.filter((t) => part(set, t.g).i === OWN && !part(set, t.g).m).length;
  put("onsp", SP1[set] ? changed(set) ? "On side C of your SP-1. You’ve changed it here." : "On side C of your SP-1. This is how it plays there." : "Not on side C of the SP-1. It opens as v23.");
  const mine = l.filter((t) => changedPart(set, t.g)).map(low), wc = flat({ x: (E[set] || {}).w || {} }) !== flat({ x: (SP1[set] || {}).w || {} });
  put("has", SP1[set] ? !changed(set) ? `${H[set].n[0].toUpperCase() + H[set].n.slice(1)}, part by part, as on the SP-1` : `Changed from the SP-1: ${list([...mine, ...(wc ? ["the echo and room"] : [])]) || "a faint part"}` : own === l.length ? `${H[set].n[0].toUpperCase() + H[set].n.slice(1)} has ${l.length} part${l.length > 1 ? "s" : ""} you can hear, all as in v23` : own ? `${own} of ${l.length} parts are still v23’s own` : "Nothing you hear is v23’s own sound any more");
  for (const t of l) {
    const g = t.g, p = part(set, g), o = withOf(p), at = l.filter((x) => withOf(part(set, x.g)) === g);
    const html = options(t); if ($("i" + g).dataset.h !== html && document.activeElement !== $("i" + g)) { $("i" + g).innerHTML = $("i" + g).dataset.h = html; } else if ($("i" + g).dataset.h !== html) { const v = document.activeElement; $("i" + g).innerHTML = $("i" + g).dataset.h = html; v.focus(); }
    $("i" + g).value = p.i; $("i" + g).classList.toggle("ch", p.i !== part(set, g, SP1).i);
    const only = up(7).filter((k) => heardAt(t, k - 3)), some = only.length < 7 ? only.length && only[0] === 0 && only.every((k, i) => k === i) ? `Heard at ${STOPS[only[only.length - 1]][1]} and slower` : only[only.length - 1] === 6 && only.every((k, i) => k === only[0] + i) ? `Heard from ${STOPS[only[0]][1]} up` : `Heard at ${list(only.map((k) => STOPS[k][1]))}` : "";
    const plays = heardAt(t, stop), off = !plays || !!p.m, under = Math.round(-t.rel[stop + 3] - p.g);
    const sp_ = SP1[set] && part(set, g, SP1), silent = sp_ && sp_.m && isCard(t);
    put("w" + g, [silent ? "Left out on the SP-1" : sp_ && p.i !== sp_.i ? `On the SP-1: ${nameI(set, sp_.i).split(",")[0]}` : "", p.i !== OWN ? `Was ${t.own}` : "", some, plays && !p.m && under >= 20 ? `Faint here, about ${under} dB under the loudest part${p.i !== OWN && t.mute && p.g < 6 && solo !== g && t.mute[0].concat(t.mute[1]).length && t.rel[stop + 3] < t.rel[3] + 4 ? ". Solo it or turn it up for more dials" : ""}` : "", at.length ? `${list(at.map((x) => x.n))} share${at.length > 1 ? "" : "s"} it` : ""].filter(Boolean).join(". "));
    const full = !noisy(t) && !onGlag(p.i) && o < 0 && !drumsy(t) && H[set].parts.filter((x) => x.g !== g && onGlag(part(set, x.g).i)).length >= 4, gone = full && givesWay(set, g, 3);
    put("y" + g, full ? `Four of Glag’s bigger instruments play here, as many as fit. ${gone ? `Pick one more and ${low(gone)} makes room.` : "All of them are locked."} The Tiny ones always have room.` : o >= 0 ? `One player for both: ${low(P(set, o))}’s high cut and low cut are on this part too.` : ""); $("y" + g).hidden = !full && o < 0;
    $("dl" + g).hidden = off; $("off" + g).hidden = plays; if (!plays) put("go" + g, `Go to ${nameS(nearest(t))}`); $("so" + g).hidden = off; put("m" + g, p.m ? "Put back" : "Leave out"); $("m" + g).setAttribute("aria-label", `${p.m ? "Put" : "Leave"} ${low(t)} ${p.m ? "back" : "out"}`); $("n" + g).closest("section").classList.toggle("out", !!p.m);
    for (const s of SL) { const k = s[0], e = $(k + g); $("l" + k + g).hidden = !dialOf(t, p, k); if (from(s, t, +e.value) !== p[k]) e.value = onto(s, t, p); put("o" + k + g, s[7](p[k])); }
    for (const k of ["n", "rot", "oct"]) $("l" + k + g).hidden = !dialOf(t, p, k);
    $("n_" + g).value = p.n; $("rot" + g).value = p.rot; $("oct" + g).value = p.oct;
    $("more" + g).hidden = off || !["n", "rot", "oct", ...MORE.map((x) => x[0])].some((k) => dialOf(t, p, k));
    $("so" + g).setAttribute("aria-pressed", solo === g); if ($("l" + g)) $("l" + g).setAttribute("aria-pressed", !!locks[set + "." + g]);
  }
  const f = faintOf(set);
  for (const t of f) { const p = part(set, t.g); $("q" + t.g).setAttribute("aria-pressed", !p.m); put("q" + t.g, `${t.n}, ${costAt(t.cost).toFixed(0)} points`); }
  if (f.length) { const on = f.filter((t) => !part(set, t.g).m), c = on.reduce((a, t) => a + costAt(t.cost), 0); put("fsay", `${f.length > 1 ? "These run" : "This runs"} in v23 too, far under everything else. ${on.length ? `Leaving ${on.length > 1 ? "them" : "it"} out saves about ${c.toFixed(0)} points${set === 1 ? ", and all of v23’s own echo, room and tape, which nothing you hear goes through" : ""}.` : "Left out now."}`); }
  showFx(); $("sn").setAttribute("aria-pressed", !byCost); $("sc").setAttribute("aria-pressed", byCost);
  $("undo").disabled = !past.length; $("redo").disabled = !ahead.length; $("orig").disabled = !touched(set); $("as1").disabled = !SP1[set] || !changed(set); $("reset").disabled = !changed(set); $("to23").hidden = !SP1[set]; $("to23").disabled = !touched(set); $("orig").setAttribute("aria-pressed", original === 1); $("as1").setAttribute("aria-pressed", original === 2); put("reset", SP1[set] ? "Put this harbor back to the SP-1’s" : "Put this harbor back to v23");
  const n = l.map((t) => { const p = heard(set, t.g); return `<div><b style="color:${COL[t.k]}">${t.n}</b> <span>${p.m ? "left out" : esc(nameOf(t, p))}</span></div>`; }).join("");
  if (show.leg !== n) $("leg").innerHTML = show.leg = n;
  codes();
}

const ZERO1 = { ...ZERO, m: 1 };
/* ---- what it costs ----
 * v23's own: weighed on the cycle model at x1/8, x1 and x8 (cpu/), between them drawn straight. The new players: a second, silent copy of the engine plays the
 * harbor's own notes to them, ahead of time */
const est = { l: null, q: null, tape: {}, id: 0, at: 0, job: 0, jobs: 0 }, wait = () => new Promise((r) => setTimeout(r)), MOST = [66, 86],
  RULES = 3.2, CAL = @@CAL@@;       /* what makes up side C's notes on the SP-1 (RULES.md); and what the cycle model found each piece to take there, over or under the sum of its parts here: on average, at worst */
/* never longer than a few ms at a time: the sliders and the picture go first. false: something newer is asked for */
const breath = async (id) => { if (performance.now() - est.at < 7) return true; await wait(); est.at = performance.now(); return id === est.id || id === est.job; };
const costAt = (c, k = stop) => k <= 0 ? c[1] + (c[0] - c[1]) * (-k / 3) : c[1] + (c[2] - c[1]) * (k / 3);
/* the harbor's notes and swells at this stop, some seconds of them */
async function tape(h, k, id) {
  const n = h + "|" + k; if (est.tape[n]) return est.tape[n];
  if (!est.l) est.l = new WebAssembly.Instance(new WebAssembly.Module(wasmL), {}).exports;
  const l = est.l, M = (p, x) => new Float32Array(l.memory.buffer, p, x), a = [], warm = k < -1 ? 800 : 300, long = k < -1 ? 4000 : 2000;
  for (const g of up(17)) l.lc_part(g, 1, 1); l.lw_time_set(Math.pow(2, k)); l.lc_quiet(1); l.lc_init(SEED + h);
  for (let i = 0; i < warm + long; i++) {
    l.lw_faders(...[8, 4, 2, 1].map((b) => h & b ? 1 : 0)); l.lc_tick(); const m = l.lc_evn();
    a.push([m, M(l.lc_ev(), 9 * m).slice(), M(l.lc_ctl(), 160).slice(), M(l.lc_space(), 6).slice()]);
    if (i % 4 === 3 && !await breath(id)) return null;
  }
  return (est.tape[n] = { a, warm, les: h === 1 ? M(l.lc_les(), 48).slice() : null });
}
async function costNew(h, k, get, id, w) {
  const T = await tape(h, k, id); if (!T) return null;
  if (!est.q) { est.q = new WebAssembly.Instance(new WebAssembly.Module(wasmQ), {}).exports; est.q.lq_init(1); }
  const q = est.q, M = (p, x) => new Float32Array(q.memory.buffer, p, x), ev = M(q.lq_ev(), 2304), ct = M(q.lq_ctl(), 160), sp = M(q.lq_space(), 6);
  tellQ(q, h, get, w); if (T.les) M(q.lq_les(), 48).set(T.les); q.lq_init(SEED + h);
  for (let i = 0; i < T.a.length; i++) {
    const [m, e, c, x] = T.a[i]; if (i === T.warm) q.lq_cost_begin();
    ev.set(e); ct.set(c); sp.set(x); q.lq_tick(m);
    if (i % 4 === 3 && !await breath(id)) return null;
  }
  return { avg: q.lq_cost(0), top: q.lq_cost(1), p: up(17).map((g) => q.lq_cost(3 + g)) };
}
/* a silent copy of the new players' engine is told who plays */
function tellQ(q, h, get, w) {
  const s = told(h, get, null, w);
  /* (0001: what is still Lesnoto's own is Glag's too, and weighed the same way) */
  if (h === 1) for (const t of H[1].parts) if (t.glag !== undefined && get(t.g).i === OWN && !get(t.g).m) s.a[t.g].f = [t.glag, 1, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0];
  /* (who is left out isn't built at all: it costs nothing, unless a part that plays shares its player) */
  for (const t of H[h].parts) if (get(t.g).m && isNew(get(t.g)) && !H[h].parts.some((x) => !get(x.g).m && withOf(get(x.g)) === t.g)) s.a[t.g].f = [-2, 1, 0, 0, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0];
  for (const g of up(17)) q.lq_set(g, 0, -1);
  s.a.forEach((p, g) => { p.f.forEach((v, i) => { if (i) q.lq_set(g, i, v); }); }); s.a.forEach((p, g) => q.lq_set(g, 0, p.f[0]));
  q.lq_world(0, s.w[0]); q.lq_world(1, s.w[1]); q.lq_world(5, s.w[2]); q.lq_world(6, s.w[3]); q.lq_world(3, s.x.room); q.lq_world(4, s.x.echo); q.lq_world(2, h === 1 ? 1 : 0);
}
/* all of it. r.p each part's; r.brain what writes v23's notes; r.fx the effects'; r.mix the rest: v23's mixing, sample by sample at 48 kHz, as long as any part is still its
 * own; and Glag's at 24 kHz, its control and its last stage, once for whoever plays there. Glag's echo and room run once if both sides use the same */
const MIX = { slim: 12, glag: 17.4, down: 6 };
async function cost(h, k, get, id, w = wOf(h)) {
  const l = H[h].parts, on = (t) => !t.z && !get(t.g).m, L = here(h, get), sl = (t) => isSlim(get(t.g)) || (get(t.g).i === COPY && L), own = l.filter((t) => on(t) && get(t.g).i === OWN && t.glag === undefined), slim = l.filter((t) => on(t) && sl(t));
  const glagOwn = l.some((t) => t.glag !== undefined && get(t.g).i === OWN && !get(t.g).m), nw = l.some((t) => isNew(get(t.g)) && !sl(t) && !get(t.g).m) || glagOwn, r = { p: {}, fx: 0, mix: 0, brain: 0, top: 0, e: {} };
  for (const t of own) r.p[t.g] = costAt(t.cost, k); for (const t of slim) r.p[t.g] = t.slim ? costAt(t.slim, k) : t.copy;
  let kinds = up(6).map((e) => (own.length || (slim.length && uses(h, e)) ? kind(h, get, w, e) : 9)), ownFx = kinds.some((v) => v === 0);
  if (h === 1) { kinds = up(6).map(() => own.length ? 0 : 9); ownFx = own.length > 0; }
  for (const e of up(6)) r.fx += r.e[e] = kinds[e] === 1 && !uses(h, e) ? 0 : fxCost(h, e, kinds[e], k);
  const all = own.length || ownFx;                         /* (v23's note engine leaves something out once nothing at all is v23's own sound) */
  r.brain = costAt(all ? H[h].brain : slim.length ? H[h].thin : H[h].bare, k);
  if (own.length) { r.mix = costAt(H[h].st, k); r.top = costAt(H[h].top, k); } else { const all = l.reduce((a, t) => a + (t.z || !t.slim ? 0 : costAt(t.slim, 1)), 0), now = slim.reduce((a, t) => a + (t.slim ? costAt(t.slim, 1) : 0), 0); r.top = H[h].btop + Math.max(0, H[h].stop - H[h].btop) * (all ? Math.min(1, now / all) : 0); }      /* (measured with every slim copy playing, and with none: in between by how much of them plays) */
  r.side = r.top; r.own = own; r.slim = slim;
  if (nw) {
    const n = await costNew(h, k, get, id, w); if (!n) return null;
    l.forEach((t) => { if (!own.includes(t) && !slim.includes(t)) r.p[t.g] = n.p[t.g]; }); r.top += n.top - n.avg; r.q = n.avg;
    const ec = w.f1 === 9 ? 9 : 2, rm = w.f2 === 9 ? 9 : w.f2 >= 2 ? w.f2 : 3;
    if (kinds[1] !== 2) r.fx += r.e.q1 = fxCost(h, 1, ec); if (kinds[2] !== rm) r.fx += r.e.q2 = fxCost(h, 2, rm);
  }
  if (nw && !all && !slim.length && SP1[h]) { r.brain = RULES; r.mix += CAL[h][0]; r.top += CAL[h][1] - CAL[h][0]; }
  if (nw) r.mix += MIX.glag; else if (slim.length) r.mix += MIX.slim;
  if (all && (nw || slim.length || kinds.some((v) => v > 0 && v < 9))) r.mix += MIX.down;
  r.avg = r.fx + r.mix + r.brain + Object.values(r.p).reduce((a, x) => a + x, 0); r.top += r.avg;
  return r;
}
let weight = null, due = 0, owed = false; const cost_ = {}, was_ = {};
function weigh() { owed = true; clearTimeout(due); due = setTimeout(weighNow, 160); }
/* what a button asks for (Shuffle, a stand-in, a fit) is weighed by itself, and nothing that weighs the page breaks it off; another button does, or another harbor */
async function job(f) {
  clearTimeout(due); est.id++; const id = est.job = "j" + ++est.jobs; owed = true;
  try { return await f(id); } finally { if (est.job === id) { est.job = 0; if (owed) weigh(); } }
}
async function weighNow() {
  if (est.job) { owed = true; return; }
  const id = ++est.id, h = set, k = stop, c = {}; for (const t of H[h].parts) c[t.g] = heard(h, t.g);
  if (!was_[h + "|" + k]) { const w = await cost(h, k, () => ZERO, id, {}); if (!w) return; was_[h + "|" + k] = w; }
  const r = await cost(h, k, (g) => c[g], id); if (!r || h !== set || k !== stop) return;
  weight = { ...r, h, k };
  /* (the code has it at x1) */
  if (!original) { if (k === 0) cost_[h] = `${r.avg.toFixed(0)}/${r.top.toFixed(0)}`; else { const o = await cost(h, 0, (g) => c[g], id); if (o) cost_[h] = `${o.avg.toFixed(0)}/${o.top.toFixed(0)}`; } }
  if (id === est.id) { owed = false; clearTimeout(sw.due); sw.due = setTimeout(sweep, 250); }
  bill(); codes();
}
function bill() {
  const r = weight; if (!r || r.h !== set) return;
  const most = Math.max(r.top, r.whole || 0), over = r.avg > MOST[0] || most > MOST[1], a = say(r.avg), b = most.toFixed(0), w = was_[r.h + "|" + r.k], at = STOPS[r.k + 3][1], scale = 100 / Math.max(80, r.avg);
  put("cost", over ? r.avg > MOST[0] ? `About ${a} points of processor. The SP-1 has room for 66` : `About ${a} points of processor, but ${b} at its busiest${r.whole > r.top ? ` (at ${mmss(r.when)})` : ""}: a little too much for the SP-1` : `About ${a} points of processor, ${b} at its busiest: it fits the SP-1`); $("cost").classList.toggle("over", over);
  const l = H[set].parts.filter((t) => r.p[t.g] >= 0.05), seg = [["Mixing and output", "#5f7f7c", r.mix], ["Echo, room and effects", "#4a686b", r.fx], [r.brain === RULES ? "The note rules" : "v23’s note engine", "#7d9a96", r.brain], ...l.map((t) => [t.n, COL[t.k], r.p[t.g]])].filter((x) => x[2] >= 0.05);
  const m = seg.map(([, c, v]) => `<i style="width:${v * scale}%;background:${c}"></i>`).join("") + `<span class="lim" style="left:${MOST[0] * scale}%"></span>`; $("meter").innerHTML = m;
  $("bill").innerHTML = seg.map(([n, c, v]) => `<li><b style="background:${c}"></b>${n} ${v.toFixed(v < 9.95 ? 1 : 0)}</li>`).join("");
  const own = H[set].parts.filter((t) => !t.z && t.glag === undefined && heard(set, t.g).i === OWN && !heard(set, t.g).m);
  put("costs", `At ${at}. The white line is the limit: 66 on average, and 86 in the busiest moment. ${touched(set) && !original ? `v23 takes about ${w.avg.toFixed(0)} here. ` : ""}${own.length && touched(set) && !original ? `v23’s own mixing, ${costAt(H[set].st).toFixed(0)} points, stays as long as ${own.length > 2 ? "any part is" : list(own.map(low)) + (own.length > 1 ? " are" : " is")} v23’s own. ` : ""}${r.avg > 100 ? `That is about ${(r.avg / MOST[0]).toFixed(0)} times what fits.` : `On your SP-1 it should read about ${(r.avg * 1.1 - 4).toFixed(0)}%, worked out, not measured.`}`);
  put("mini", `CPU ${a}`); $("mini").classList.toggle("over", over);
  $("fitrow").hidden = !over || original; points(); showFx();
}
function points() { for (const t of cardsOf(set)) { const o = withOf(heard(set, t.g)), w = o >= 0 ? "shared" : weight && weight.h === set && weight.p[t.g] !== undefined ? `${weight.p[t.g].toFixed(weight.p[t.g] < 9.95 ? 1 : 0)} points` : ""; put("p" + t.g, heard(set, t.g).m ? "left out" : !heardAt(t, stop) ? "silent at " + nameS(stop) : quiet[t.g] ? "resting" : w); } }

/* ---- the load over the whole piece ----
 * Its first three minutes at this stop, ten ms at a time, by a copy of the engines that makes no sound: the new players as they are counted, tick by tick; v23's own and slim parts are
 * known by their average and by the harbor's worst moment only, so theirs is spread by who plays when (an estimate) */
const LONGEST = 180, COLS = 360, PER = LONGEST * 100 / COLS;
const sw = { id: 0, l: null, q: null, who: {}, r: null, at: -1, due: 0, from: 0 };
const mmss = (s) => `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, "0")}`;
const swBreath = async (id) => { if (performance.now() - sw.from < 7) return true; await wait(); sw.from = performance.now(); return id === sw.id; };
const swStart = (l, h, k) => { for (const g of up(17)) l.lc_part(g, 1, 1); l.lw_time_set(Math.pow(2, k)); l.lc_quiet(1); l.lc_init(SEED + h); };
/* who plays when: for each part how many notes at once (a hit rings a quarter of a second) */
async function whoPlays(h, k, id) {
  const n = h + "|" + k; if (sw.who[n]) return sw.who[n];
  if (!sw.l) sw.l = new WebAssembly.Instance(new WebAssembly.Module(wasmL), {}).exports;
  const l = sw.l, T = LONGEST * 100, c = up(17).map(() => new Float32Array(T)), off = up(17).map(() => []), live = {}; swStart(l, h, k); sw.from = performance.now();
  const add = (g, a, b, v) => { for (let i = Math.max(0, a); i < b && i < T; i++) c[g][i] += v; };
  for (let i = 0; i < T; i++) {
    l.lw_faders(...[8, 4, 2, 1].map((b) => h & b ? 1 : 0)); l.lc_tick(); const m = l.lc_evn(), e = new Float32Array(l.memory.buffer, l.lc_ev(), 9 * m);
    for (let j = 0; j < m; j++) {
      const [, y, g, a, , len, no] = e.subarray(9 * j, 9 * j + 9);
      if (y === 0) { const to = Math.min(T, i + Math.round(100 * len) + 25); add(g, i, to, 1); live[no] = [g, to]; } else if (y === 1 && live[no]) { const [x, to] = live[no]; add(x, i + 25, to, -1); delete live[no]; }
      else if (y === 6) off[g].push([a, i]); else if (y === 7) off[g] = off[g].filter(([n, s]) => { if (a && n !== a) return true; add(g, s, i + 25, 1); return false; });
      else if (y === 2 || y === 3 || y === 5 || y === 8) for (let q = 0; q < 25; q++) if (i + q < T) c[g][i + q] += 1 - q / 25;
    }
    if (i % 32 === 31 && !await swBreath(id)) return null;
  }
  off.forEach((l, g) => l.forEach(([, s]) => add(g, s, T, 1))); c[0].fill(1);
  return (sw.who[n] = c.map((x) => { const m = x.reduce((a, v) => a + v, 0) / T; return m > 0 ? { x, m } : null; }));
}
async function sweep() {
  const w = weight, id = ++sw.id, h = set, k = stop; if (!w || w.h !== h || w.k !== k) return;
  const who = await whoPlays(h, k, id); if (!who || id !== sw.id) return;
  const T = LONGEST * 100, side = new Float32Array(T), l = [...w.own, ...w.slim].filter((t) => who[t.g] && w.p[t.g] > 0); let big = 0;
  for (const t of l) { const { x, m } = who[t.g], p = w.p[t.g]; for (let i = 0; i < T; i++) side[i] += p * (x[i] / m - 1); if (!await swBreath(id)) return; }
  for (let i = 0; i < T; i++) big = Math.max(big, side[i]); const f = big > 0 ? w.side / big : 0;
  const r = { h, k, n: 0, top: new Float32Array(COLS), avg: new Float32Array(COLS), at: new Int32Array(COLS), who: Array(COLS), f }, rest = w.avg - (w.q || 0);
  const part_ = (t, i) => Math.max(0, w.p[t.g] * (1 + f * (who[t.g].x[i] / who[t.g].m - 1)));
  let q = null, l2 = null, M = null, now = null;
  if (w.q) {
    if (!sw.q) { sw.q = new WebAssembly.Instance(new WebAssembly.Module(wasmQ), {}).exports; sw.q.lq_init(1); }
    q = sw.q; l2 = sw.l; M = (p, n) => new Float32Array(q.memory.buffer, p, n); tellQ(q, h, (g) => heard(h, g)); if (h === 1) M(q.lq_les(), 48).set(new Float32Array(l2.memory.buffer, l2.lc_les(), 48)); q.lq_init(SEED + h); swStart(l2, h, k); q.lq_cost_begin();
    now = M(q.lq_now(), 18);
  }
  if (!sw.r || sw.r.h !== h || sw.r.k !== k) sw.r = null;
  for (let c = 0; c < COLS; c++) {
    let top = -1, sum = 0, at = 0, mine = null;
    for (let j = 0; j < PER; j++) {
      const i = c * PER + j; let v = rest + f * side[i];
      if (q) {
        l2.lw_faders(...[8, 4, 2, 1].map((b) => h & b ? 1 : 0)); l2.lc_tick(); const m = l2.lc_evn(), L = (p, n) => new Float32Array(l2.memory.buffer, p, n);
        M(q.lq_ev(), 2304).set(L(l2.lc_ev(), 9 * m)); M(q.lq_ctl(), 160).set(L(l2.lc_ctl(), 160)); M(q.lq_space(), 6).set(L(l2.lc_space(), 6)); if (h === 1) M(q.lq_les(), 48).set(L(l2.lc_les(), 48)); q.lq_tick(m); v += now[17];
        if (j % 4 === 3 && !await swBreath(id)) return;
      }
      sum += v; if (v > top) { top = v; at = i; if (q) mine = now.slice(0, 17); }
    }
    r.top[c] = top; r.avg[c] = sum / PER; r.at[c] = at; r.n = c + 1;
    r.who[c] = [...l.map((t) => [t.g, part_(t, at)]), ...(mine ? H[h].parts.filter((t) => !l.includes(t) && mine[t.g] > 0.05).map((t) => [t.g, mine[t.g]]) : [])].sort((a, b) => b[1] - a[1]);
    if (q && c % 24 === 23 && c < COLS - 1) { sw.r = r; graph(); }
    if (!await swBreath(id)) return;
  }
  /* (a piece as on the SP-1: the cycle model's busiest moment is higher than the parts add up to, a chord's notes all beginning at once. The peaks are drawn that much taller) */
  const m = Math.max(...r.top); if (w.brain === RULES && w.top > m && m > w.avg) for (let c = 0; c < COLS; c++) if (r.top[c] > w.avg) r.top[c] = w.avg + (r.top[c] - w.avg) * (w.top - w.avg) / (m - w.avg);
  sw.r = r; r.most = Math.max(...r.top); r.mean = r.avg.reduce((a, v) => a + v, 0) / COLS;
  if (weight === w && !w.whole) { w.whole = r.most; w.when = r.at[r.top.indexOf(r.most)] / 100; bill(); }
  spikes(); graph();
}
/* the worst moments, two seconds apart at least: those over the limit, or simply the three busiest */
function spikes() {
  const r = sw.r, l = [...Array(COLS).keys()].sort((a, b) => r.top[b] - r.top[a]), got = []; r.over = l.filter((c) => r.top[c] > MOST[1]).length;
  for (const c of l) { if (got.length >= (r.over ? 6 : 3)) break; if (r.over && r.top[c] <= MOST[1]) break; if (got.every((x) => Math.abs(x - c) * PER > 300)) got.push(c); }
  r.got = got; if (sw.at < 0 || sw.of !== r.h + "|" + r.k) { sw.at = got[0]; sw.of = r.h + "|" + r.k; }
  $("peaks").classList.toggle("hot", r.over > 0);
  $("peaks").innerHTML = got.map((c) => `<button class="pb" type="button" id="pk${c}">${mmss(r.at[c] / 100)} <span>${Math.round(r.top[c])}</span></button>`).join("");
  for (const c of got) $("pk" + c).addEventListener("click", () => pickAt(c));
}
function pickAt(c) { sw.at = clamp(c, 0, COLS - 1); graph(); }
const PAD = 22;
function graph() {
  const r = sw.r, e = $("ld"), W = e.clientWidth, HT = e.clientHeight, d = Math.min(devicePixelRatio || 1, 2), done = r && r.n === COLS; if (!W) return;
  put("ldsay", !r ? "Playing it through without a sound…" : !done ? `Playing it through: ${mmss(r.n * PER / 100)} of ${mmss(LONGEST)}…` : (r.over ? `Over the limit in ${r.over === 1 ? "one half second" : `${mmss(r.over * PER / 100)} of ${mmss(LONGEST)}`}, ${Math.round(r.most)} at the worst` : `Never over the limit: ${Math.round(r.most)} at its busiest`) + (r.k ? `, at ${nameS(r.k)}.` : "."));
  $("peaksay").hidden = $("peaks").hidden = $("ldrow").hidden = !done; if (done) put("peaksay", r.over ? "The worst moments, tap one:" : "The busiest moments, tap one:");
  if (e.width !== Math.round(W * d) || e.height !== Math.round(HT * d)) { e.width = Math.round(W * d); e.height = Math.round(HT * d); }
  const c = e.getContext("2d"); c.setTransform(d, 0, 0, d, 0, 0); c.clearRect(0, 0, W, HT); c.font = "600 13px Archivo, system-ui, sans-serif";
  const max = Math.max(80, r ? 1.12 * Math.max(...r.top.subarray(0, r.n)) : 0), base = HT - PAD, y = (v) => base - v / max * (base - 6), x = (i) => i / COLS * W, lim = y(MOST[1]);
  for (let s = 0; s <= LONGEST; s += 30) { const t = mmss(s), w = c.measureText(t).width, p = x(s * 100 / PER); c.fillStyle = "#1b4a52"; c.fillRect(Math.min(p, W - 1), 0, 1, base); c.fillStyle = "#a6c0bb"; if (W > 460 || s % 60 === 0) c.fillText(t, clamp(p - w / 2, 0, W - w), HT - 5); }
  if (r) {
    const shape = (a) => { c.beginPath(); c.moveTo(0, base); for (let i = 0; i < r.n; i++) { c.lineTo(x(i), y(a[i])); c.lineTo(x(i + 1), y(a[i])); } c.lineTo(x(r.n), base); c.closePath(); };
    c.save(); c.beginPath(); c.rect(0, lim, W, base - lim); c.clip(); shape(r.top); c.fillStyle = "#3f7f7c"; c.fill(); shape(r.avg); c.fillStyle = "#8fd3c7"; c.fill(); c.restore();
    c.save(); c.beginPath(); c.rect(0, 0, W, Math.max(0, lim)); c.clip(); shape(r.top); c.fillStyle = "#ff6f59"; c.fill(); shape(r.avg); c.fillStyle = "#ffb3a6"; c.fill(); c.restore();
  }
  c.fillStyle = "#eaf3f0"; c.fillRect(0, lim - 1, W, 2); const s = `${MOST[1]}, the limit`, w = c.measureText(s).width, ly = lim > 24 ? lim - 7 : lim + 16; c.fillStyle = "#0a2226"; c.globalAlpha = 0.8; c.fillRect(W - w - 12, ly - 13, w + 12, 18); c.globalAlpha = 1; c.fillStyle = "#eaf3f0"; c.fillText(s, W - w - 6, ly);
  if (done && sw.at >= 0) { const p = x(sw.at + 0.5), q = y(r.top[sw.at]); c.fillStyle = "#f2d091"; c.fillRect(p - 1, 0, 2, base); c.beginPath(); c.arc(p, q, 5, 0, 7); c.fill(); c.strokeStyle = "#0a2226"; c.lineWidth = 2; c.stroke(); }
  if (sink && ran === stop && seen && seen < LONGEST) { c.fillStyle = "#eaf3f0"; c.fillRect(x(clockT() * 100 / PER) - 1, 0, 2, base); }
  if (!done || sw.at < 0) return;
  const at = r.at[sw.at] / 100, names = r.who[sw.at].filter(([, v]) => v >= 0.5).slice(0, 4).map(([g, v]) => `${P(r.h, g).n} ${v.toFixed(v < 9.95 ? 1 : 0)}`);
  if (+$("lx").value !== sw.at) $("lx").value = sw.at; $("lx").setAttribute("aria-valuetext", `${mmss(at)}, ${Math.round(r.top[sw.at])} points`);
  put("ldat", `${mmss(at)}: ${Math.round(r.top[sw.at])} points at its busiest, ${Math.round(r.avg[sw.at])} around it${names.length ? `. Most of it: ${names.join(", ")}` : ""}.`); put("ldgo", `Hear it from ${mmss(Math.max(0, at - 2))}`);
}
const under = (e) => { const b = $("ld").getBoundingClientRect(); pickAt(Math.floor((e.clientX - b.left) / b.width * COLS)); };
$("ld").addEventListener("pointerdown", (e) => { if (sw.r) under(e); }); $("ld").addEventListener("pointermove", (e) => { if (sw.r && (e.buttons || e.pointerType === "mouse")) under(e); });
$("lx").addEventListener("input", (e) => pickAt(+e.target.value));
$("ldgo").addEventListener("click", () => {
  if (!sw.r || sw.at < 0) return; begin = Math.max(0, sw.r.at[sw.at] / 100 - 2); ran = stop; notes = []; marks = []; seen = 0;
  if (!ctx) $("start").click(); else { send(go()); begin = 0; if (ctx.state !== "running") $("start").click(); }
});
addEventListener("resize", () => graph());

/* ---- a cheap player for whatever is still v23's own ---- */
const any = (l) => l[Math.floor(Math.random() * l.length)], free = (t) => !locks[set + "." + t.g];
/* Glag's own version of the instrument first; then by how far it is from v23's sound (measured), what it costs and how much it would have to be lifted. No bells or
 * cowbells for drums unasked */
const DEEP = [2, 38, 5, 21, 17, 3, 37, 16, 27, 18, 44, 14, 42, 10, 9, 49, 50, 51, 58];
/* (not given unasked: those whose pitch is loose, and what is made of the others' sound) */
const ODD = [33, 48, 52, 54, 57, 59, KIT0 + 23];
const score = (t, i) => 0.6 * (t.far[i] === undefined ? 40 : t.far[i]) + 1.1 * price(t, i) + (fixOf(t, i) >= 13.9 ? 8 : 0) - (t.like.includes(i) ? 14 - 3 * t.like.indexOf(i) : 0) - (t.g === 0 && isAir(i) ? 12 : 0) + ([1, 30, 42].includes(i - KIT0) ? 20 : 0) + (isKit(i) && !isLight(i) ? 8 : 0) + (t.t === "bass" && !DEEP.includes(i) ? 15 : 0) + (ODD.includes(i) ? 12 : 0);
const wants = (h, t, get) => Object.keys(t.fix).map(Number).filter((i) => !cant(h, t.g, i, get)).sort((a, b) => score(t, a) - score(t, b));
function standins(h, roll, keep) {
  const L = {}; for (const t of H[h].parts) L[t.g] = keep(t) ? part(h, t.g) : { ...ZERO };
  const rank = (t) => t.g === 0 ? 3 : drumsy(t) ? 2 - (t.k === "hats") : t.t === "bass" ? 1 : 0;
  const get = (g) => L[g], order = cardsOf(h).filter((t) => !keep(t)).sort((a, b) => rank(b) - rank(a) || b.lv - a.lv), waiting = [], pad = order.some((t) => t.g === 0);
  for (const t of order) {
    if (noisy(t)) { L[t.g].i = COPY; continue; }
    if (t.k === "hats" && isNew(L[8] || ZERO) && withOf(L[8]) < 0) { L[t.g].i = WITH + 8; continue; }
    const taken = new Set(H[h].parts.map((x) => L[x.g].i)), l = wants(h, t, get).filter((i) => !taken.has(i) && !(isAir(i) && t.g !== 0 && (pad || t.t !== "chords")));
    /* (its own instrument plays already, for another part: rather that one, shared, than a stranger) */
    const o = H[h].parts.find((x) => x.g !== t.g && x.g !== 0 && t.like.slice(0, 2).includes(L[x.g].i)); if (!roll && o && !t.like.includes(l[0])) { L[t.g].i = WITH + o.g; continue; }
    if (!l.length) { waiting.push(t); continue; }
    L[t.g].i = roll ? any(l.slice(0, 10)) : l[0];
  }
  for (const t of waiting) { const by = (x) => score(t, L[x.g].i) + (x.t === "bass" ? 15 : 0), o = H[h].parts.filter((x) => x.g !== t.g && drumsy(x) === drumsy(t) && !noisy(x) && x.g !== 0 && isNew(L[x.g]) && withOf(L[x.g]) < 0).sort((a, b) => by(a) - by(b))[0]; if (o) L[t.g].i = WITH + o.g; else L[t.g].m = 1; }
  for (const t of faintOf(h)) if (!keep(t)) L[t.g].m = 1;
  return L;
}
const say = (v) => v <= MOST[0] ? Math.min(66, Math.round(v)) : Math.max(67, Math.round(v));
/* (more: what the whole piece was found to take over the half minute that is weighed) */
const more = () => weight && weight.h === set && !weight.k && weight.whole > weight.top ? Math.min(8, weight.whole - weight.top) : 0, fitsIt = (r, x = 0) => r.avg <= MOST[0] && r.top + x <= MOST[1];
/* until it fits: whoever takes the most gets fewer notes at once (a chord keeps two), then a cheaper player as close to v23's sound. Glag's own version of the instrument stays */
async function trim(h, L, id, keep) {
  let r = await cost(h, 0, (g) => L[g], id);
  const least = (t) => t.t === "chords" ? 2 : 1, tried = {};
  for (let i = 0; r && !fitsIt(r) && i < 9; i++) {
    const l = H[h].parts.filter((x) => isNew(L[x.g]) && withOf(L[x.g]) < 0 && !drumsy(x) && !noisy(x) && !keep(x) && !tried[x.g]).sort((a, b) => r.p[b.g] - r.p[a.g]), t = l[0]; if (!t) break;
    const was = { ...L[t.g] }, far = (x) => t.far[x] === undefined ? 40 : t.far[x]; if (Math.min(was.n || 4, t.poly) > least(t)) L[t.g].n = Math.min(was.n || 4, t.poly) - 1;
    else { tried[t.g] = 1; const taken = new Set(H[h].parts.map((x) => L[x.g].i)), c = wants(h, t, (g) => g === t.g ? ZERO : L[g]).filter((x) => !taken.has(x) && isAir(x) === isAir(was.i) && !t.like.includes(was.i) && far(x) < far(was.i) + 3 && price(t, x) < price(t, was.i) - 0.7).sort((a, b) => price(t, a) - price(t, b))[0]; if (c === undefined) continue; L[t.g].i = c; }
    r = await cost(h, 0, (g) => L[g], id);
  }
  return r;
}
function take(h, L, fx) { setTimeout(arrange); commit(""); original = 0; for (const t of H[h].parts) write(h, t.g, L[t.g]); if (fx) thinFx(h); orphans(h); send(all(true)); after(); }
/* what is still v23's own of the effects goes slim, once nothing is its own sound; beside new players the echo and the room are Glag's, as theirs are: so they run once */
function thinFx(h) {
  const get = (g) => part(h, g); if (h === 1 || awake(h, get) || !slims(h, get)) return;
  const q = H[h].parts.some((t) => isNew(get(t.g)) && !noisy(t) && !get(t.g).m), w = { ...((E[h] || {}).w || {}) };
  for (const f of FX) if (uses(h, f.k)) { if (!w["f" + f.k]) w["f" + f.k] = q && f.k === 1 ? 2 : q && f.k === 2 ? 3 : 1; } else delete w["f" + f.k];
  (E[h] = E[h] || {}).w = w;
}
$("slim").addEventListener("click", async () => {
  const h = set, s = H[h].parts.filter((t) => !t.z && t.glag === undefined && part(h, t.g).i === OWN && !part(h, t.g).m && free(t));
  if (h === 1) return put("smsg", "Lesnoto is Glag’s own already: there is nothing of v23’s to slim here.");
  const was = JSON.stringify(E[h] || {}); commit(""); original = 0;
  for (const t of s) write(h, t.g, isCard(t) ? { ...part(h, t.g), i: noisy(t) ? COPY : SLIM } : { ...ZERO, m: 1 });
  thinFx(h); if (JSON.stringify(E[h] || {}) === was) { past.pop(); return put("smsg", H[h].parts.some((t) => !free(t) && part(h, t.g).i === OWN) ? "What is still v23’s own here is locked." : "Nothing here is v23’s own any more."); }
  send(all(false)); after(); arrange();
  const r = await job((id) => cost(h, 0, (g) => part(h, g), id)); if (!r || h !== set) return;
  const big = H[h].parts.filter((t) => r.p[t.g]).sort((a, b) => r.p[b.g] - r.p[a.g]).slice(0, 2).filter((t, i) => !i || r.p[t.g] > 5);
  put("smsg", `Slim copies, about ${r.avg.toFixed(0)} points at x1 in all. ${fitsIt(r) ? "It fits the SP-1." : `That is still over 66. ${list(big.map(low)).replace(/^./, (c) => c.toUpperCase())} take${big.length > 1 ? "" : "s"} the most: hand ${big.length > 1 ? "those" : "that"} to one of Glag’s, or leave something out.`}`);
});
$("stand").addEventListener("click", async () => {
  const h = set, keep = (t) => !free(t) || t.glag !== undefined || part(h, t.g).i !== OWN || part(h, t.g).m; if (!H[h].parts.some((t) => !keep(t))) return put("smsg", "Every part here has a stand-in or a slim copy already, or is locked.");
  put("smsg", "Finding players…"); const L = standins(h, 0, keep), r = await job((id) => trim(h, L, id, keep)); if (!r || h !== set) return;
  const n = cardsOf(h).filter((t) => !keep(t)); take(h, L, true);
  put("smsg", `${n.length ? "" : "Lesnoto is Glag’s own already, so only what nobody hears went. "}${n.map((t) => `${t.n}: ${L[t.g].m ? "left out" : nameI(h, L[t.g].i)}`).join(", ")}${n.length ? ". " : ""}${fitsIt(r) ? "A start that fits the SP-1: now go by ear." : h === 1 ? `About ${r.avg.toFixed(0)} points now, close to what Glag takes to play it.` : `Still ${r.avg.toFixed(0)} points, ${r.brain.toFixed(0)} of them v23’s note engine. Leaving a part out or letting two share brings it lower.`}`);
});
/* leaves things out, what is heard the least first, until the harbor fits: an echo nobody hears; the faint parts; v23's smaller effects; then the other parts, the pad, the bass and the
 * drums last, and never the last two */
const KEEPS = { chords: 6, bass: 4, drums: 4, line: 0, noise: -12 };
$("fit").addEventListener("click", async () => {
  const xt = more(); let bare = null, small = false; const h = set, L = {}, gone = [], fewer = [], w = { ...((E[h] || {}).w || {}) }, get = (g) => L[g]; for (const t of H[h].parts) L[t.g] = part(h, t.g);
  const own = (t) => !t.z && t.glag === undefined && L[t.g].i === OWN && !L[t.g].m, still = h === 1 ? [] : cardsOf(h).filter((t) => own(t) && !noisy(t));
  if (still.length) return put("smsg", `${list(still.map(low)).replace(/^./, (c) => c.toUpperCase())} ${still.length > 1 ? "are" : "is"} still v23’s own, and that keeps v23’s own mixing, ${costAt(H[h].st, 0).toFixed(0)} points. Slim copies or Cheap stand-ins first, then this.`);
  if (h !== 1) for (const t of H[h].parts) if (own(t)) L[t.g] = noisy(t) && isCard(t) ? { ...L[t.g], i: COPY } : { ...L[t.g], m: 1 };
  const nw = H[h].parts.some((t) => isNew(L[t.g]) && !L[t.g].m && !noisy(t)), sl = h !== 1 && slims(h, get), loud = (t) => t.rel[3] + L[t.g].g, no = (k, n) => () => { w["f" + k] = 9; if (k === 1) delete w.div; if (k === 4) delete w.amt; gone.push(n); };
  if (sl) for (const f of FX) if (uses(h, f.k) && !w["f" + f.k]) w["f" + f.k] = nw && f.k === 1 ? 2 : nw && f.k === 2 ? 3 : 1;
  put("smsg", "Finding what to leave out…"); const r = await job(async (id) => {
    let r = await cost(h, 0, get, id, w); const out = [], drop = (t) => () => { L[t.g] = { ...L[t.g], m: 1 }; out.push(t); };
    const l = cardsOf(h).filter((t) => !L[t.g].m && free(t)).sort((a, b) => loud(a) + KEEPS[a.t] - loud(b) - KEEPS[b.t]), faint = l.filter((t) => loud(t) < -18), rest = l.filter((t) => loud(t) >= -18), can = (t) => r.p[t.g] >= 0.4 && !H[h].parts.some((x) => !L[x.g].m && withOf(L[x.g]) === t.g) && cardsOf(h).filter((x) => !L[x.g].m).length > 2;
    const echo = w.f1 !== 9 && H[h].mute && H[h].mute[nw ? 1 : 0].includes("echo"), least = (t) => t.t === "chords" ? 2 : 1, many = rest.filter((t) => isNew(L[t.g]) && withOf(L[t.g]) < 0 && !drumsy(t) && !noisy(t) && Math.min(L[t.g].n || 4, t.poly) > least(t));
    const walk = async (l) => { for (const [t, f] of l) { if (!r || fitsIt(r, xt)) break; if (t && !can(t)) continue; f(); r = await cost(h, 0, get, id, w); } return r; };
    await walk([...(echo ? [[0, no(1, "the echo (hardly heard at x1)")]] : []), ...(nw && [2, 4, 5].includes(w.f2) ? [[0, () => { w.f2 = 3; delete w.size; delete w.tail; }]] : []), ...faint.map((t) => [t, drop(t)]), ...many.map((t) => [0, () => { L[t.g] = { ...L[t.g], n: least(t) }; fewer.push(t); }]),
      ...(sl ? [[3, "the tape wobble"], [0, "the chorus"], [5, "the glue"], [4, "the drive"]].filter(([k]) => uses(h, k) && w["f" + k] !== 9).map(([k, n]) => [0, no(k, n)]) : []), ...(nw && (!w.f2 || w.f2 === 3 || (w.f2 === 1 && !sl)) ? [[0, () => { w.f2 = 6; delete w.size; delete w.tail; small = true; }]] : [])]);
    if (!r) return null; const was = { L: { ...L }, r, n: out.length }; await walk(rest.map((t) => [t, drop(t)])); if (!r) return null;
    /* (not even then: the parts stay, and it says so. Otherwise whoever turns out not to have been in the way comes back) */
    if (!fitsIt(r, xt)) { bare = { r, l: cardsOf(h).filter((t) => !L[t.g].m).map(low) }; Object.assign(L, was.L); out.length = was.n; r = was.r; }
    else for (const t of out.slice(0, -1).reverse()) { L[t.g] = { ...L[t.g], m: 0 }; const x = await cost(h, 0, get, id, w); if (!x) return null; if (fitsIt(x, xt)) { r = x; out.splice(out.indexOf(t), 1); } else L[t.g] = { ...L[t.g], m: 1 }; }
    gone.push(...out.map(low)); return r;
  }); if (!r || h !== set) return;
  commit(""); original = 0; for (const t of H[h].parts) write(h, t.g, L[t.g]); if (Object.keys(w).length) (E[h] = E[h] || {}).w = w; send(all(false)); after(); arrange();
  const few = fewer.filter((t) => !L[t.g].m).map(low), pts = (r) => `about ${say(r.avg)} points${r.avg <= MOST[0] && r.top > MOST[1] ? ` and ${r.top.toFixed(0)} at its busiest` : ""}`;
  put("smsg", `${gone.length ? `Left out: ${list(gone)}. ` : ""}${small ? "The room is the small one now. " : ""}${few.length ? `Fewer notes at once for ${list(few)}. ` : ""}${pts(r).replace("a", "A")}. ${!bare ? `It fits the SP-1${sl && uses(h, 2) && w.f2 === 1 ? "’s processor, but the slim room needs more memory than it has: Glag’s Chamber is the one to build with" : ""}. Undo brings everything back.` : `Leaving out more won’t do it: with only ${list(bare.l)} left it is still ${pts(bare.r)}, so the other parts stay. ${sl ? "Hand the dearest to Glag’s players instead." : "Try a lighter player for the dearest part."}`}`);
});
async function shuffle(l, one) {
  const h = set, s = l.filter((t) => !noisy(t) && (one || free(t))), keep = (t) => !s.includes(t); if (!s.length) return put("smsg", "Every part that plays here is locked.");
  const best = await job(async (id) => { const from = performance.now(); let best = null;
  for (let n = 0; n < (one ? 1 : 12) && (!n || performance.now() - from < 300); n++) {      /* (the lightest of what it can weigh in 0.3 s) */
    let L, same = 0; do L = standins(h, 1, keep); while (s.every((t) => L[t.g].i === part(h, t.g).i) && same++ < 20);      /* (not what is there already) */
    if (one) for (const t of faintOf(h)) L[t.g] = part(h, t.g);
    const r = await cost(h, 0, (g) => L[g], id); if (!r || h !== set) return null;
    if (!best || r.avg < best.r.avg) best = { L, r }; if (fitsIt(r)) { best = { L, r }; break; }
  }
  return best; }); if (!best || h !== set) return;
  if (!one) for (const t of H[h].parts) if (noisy(t) && !t.z && free(t) && best.L[t.g].i === OWN && !best.L[t.g].m && !awake(h, (g) => g === t.g || noisy(P(h, g)) ? ZERO1 : best.L[g])) best.L[t.g] = isCard(t) ? { ...best.L[t.g], i: COPY } : { ...best.L[t.g], m: 1 };      /* (nothing else is v23's own: its wind and hammer would keep all of its mixing) */
  take(h, best.L); if (one) hear(s[0].g); put("smsg", s.map((t) => `${t.n}: ${nameI(h, part(h, t.g).i)}`).join(", ") + ".");
}
$("shuffle").addEventListener("click", () => shuffle(cardsOf(set)));

/* ---- the code: one line a harbor, only what differs ---- */
const plus = (v, d = 2) => (v < 0 ? "-" : "+") + String(+Math.abs(v).toFixed(d));
function line(h) {
  const out = ["QC1", bits(h) + "C"], off = [];
  for (const t of H[h].parts) {
    const p = part(h, t.g), a = [], o = withOf(p); if (p.m && p.i === OWN) { off.push(t.k); continue; }
    if (o >= 0) a.push("with " + P(h, o).k); else if (p.i === COPY || isSlim(p)) a.push("slim"); else if (isNew(p)) a.push(label(p.i).split(",")[0]);
    if (p.m) a.push("off"); if (p.g) a.push(plus(p.g, 1) + "dB"); if (isNew(p) && o < 0 && fixOf(t, p.i) && !(p.i === COPY && here(h, (g) => part(h, g)))) a.push("match" + plus(fixOf(t, p.i), 1));
    if (dialOf(t, p, "lp")) { if (p.lp) a.push("lp" + p.lp); if (p.hp) a.push("hp" + p.hp); } if (p.oct && dialOf(t, p, "oct")) a.push("oct" + plus(p.oct, 0)); if (p.rot && dialOf(t, p, "rot")) a.push("rot" + p.rot); if (p.n && dialOf(t, p, "n")) a.push("notes" + p.n);
    for (const [k, n] of [["tone", "tone"], ["len", "len"], ["echo", "echo"], ["verb", "room"]]) if (p[k] && dialOf(t, p, k)) a.push(n + plus(p[k])); if (p.chr >= 0 && dialOf(t, p, "chr")) a.push("chr" + +p.chr.toFixed(2));
    if (a.length) out.push(`${t.k}=${a.join(",")}`);
  }
  if (off.length) out.push("off=" + off.join(",")); const w = (E[h] || {}).w; if (w && (w.echo || w.verb)) out.push("world=" + [w.echo ? "echo" + plus(w.echo) : "", w.verb ? "room" + plus(w.verb) : ""].filter(Boolean).join(","));
  const x = w ? FX.filter((f) => w["f" + f.k]).map((f) => `${f.w}:${f.o.find(([v]) => v === w["f" + f.k])[2]}${f.k === 4 && w.amt && isG(4, w.f4) ? "*" + w.amt : ""}`) : []; if (w && w.size) x.push("size:" + w.size); if (w && w.tail) x.push("tail:" + w.tail); if (w && w.div) x.push("time:" + TIMES.find(([v]) => v === w.div)[2]); if (x.length) out.push("fx=" + x.join(","));
  if (cost_[h]) out.push(`cpu=${cost_[h]}`);
  return out.join("|");
}
function codes() { const t = touched(set); $("code").value = t ? line(set) : "As v23: no changes."; $("copy").disabled = $("keep").disabled = !t; $("copyall").disabled = !up(16).some((h) => changed(h) && touched(h)); }
async function copy(t, say) { try { await navigator.clipboard.writeText(t); put("cmsg", say); } catch (e) { $("code").value = t; $("code").focus(); $("code").select(); put("cmsg", "Copying isn’t allowed here: the code is selected, so copy it by hand."); } }
$("copy").addEventListener("click", () => copy(line(set), "Copied. Paste it to Claude to build it in."));
$("copyall").addEventListener("click", () => { const l = up(16).filter(changed).filter(touched); copy(l.map(line).join("\n"), `Copied ${l.length} ${l.length === 1 ? "line" : "lines"}.`); });
const NAMES = {}; VOICE.forEach((n, i) => { NAMES[n.toLowerCase()] = i; }); AIR.forEach((n, i) => { if (i) NAMES[n.toLowerCase()] = AIR0 + i; }); GROUPS.forEach(([, l]) => l.forEach((i) => { NAMES[label(i).split(",")[0].toLowerCase()] = i; }));
const KITNO = {}; for (const k of Object.keys(KIT)) KITNO[KIT[k].toLowerCase()] = KIT0 + +k;
function parse(s) {
  const [tag, w, ...rest] = s.trim().split("|"), m = /^([01]{4})C$/.exec(w || ""); if (tag !== "QC1" || !m) return null;
  const h = parseInt(m[1], 2), out = {}, odd = [];
  for (const r of rest) {
    const [k, a = ""] = r.split("="), xs = a.split(",").map((y) => y.trim()).filter(Boolean); if (k === "cpu") continue;
    if (k === "off") { for (const x of xs) { const t = H[h].parts.find((y) => y.k === x); if (t) out[t.g] = { ...ZERO, m: 1 }; else odd.push(x); } continue; }
    if (k === "world") { const o = {}; for (const x of xs) { const z = /^(echo|room)([+-][\d.]+)$/.exec(x); if (z) o[z[1] === "room" ? "verb" : "echo"] = clamp(+z[2], -0.6, 0.6); } if (Object.keys(o).length) out.w = { ...out.w, ...o }; continue; }
    if (k === "fx") {
      const o = {};
      for (const x of xs) { const y = /^(size|tail):([\d.]+)$/.exec(x.toLowerCase()); if (y) { o[y[1]] = y[1] === "size" ? clamp(Math.round(+y[2]), 15, 100) : clamp(+y[2], 0.25, 4); continue; } const z = /^(\w+):([\w/.]+)(?:\*([1-4]))?$/.exec(x.toLowerCase()), f = z && FX.find((y) => y.w === z[1]), v = f && f.o.find((y) => y[2] === z[2]), t = z && z[1] === "time" && TIMES.find((y) => y[2] === z[2]); if (v) { o["f" + f.k] = v[0]; if (z[3] && f.k === 4 && z[3] !== "2") o.amt = +z[3]; } else if (t) o.div = t[0]; else odd.push(x); }
      if (Object.keys(o).length) out.w = { ...out.w, ...o }; continue;
    }
    const t = H[h].parts.find((y) => y.k === k); if (!t) { odd.push(k); continue; }
    const p = { ...ZERO };
    for (const x of xs) {
      let z; const n = x.toLowerCase();
      if (n === "off") p.m = 1; else if ((z = /^([+-][\d.]+)db$/.exec(n))) p.g = clamp(+z[1], -24, 12); else if (/^match/.test(n)) continue; else if ((n === "light copy" || n === "slim") && noisy(t)) p.i = COPY; else if (n === "slim" && t.glag === undefined) p.i = SLIM;
      else if ((z = /^with (\w+)$/.exec(n))) { const o = H[h].parts.find((y) => y.k === z[1]); if (o && o.g !== t.g) p.i = WITH + o.g; else odd.push(x); }
      else if ((z = /^(lp|hp)(\d+)$/.exec(n))) p[z[1]] = z[1] === "lp" ? clamp(+z[2], 60, 8990) : clamp(+z[2], 25, 4000);
      else if ((z = /^oct([+-]\d)$/.exec(n))) p.oct = clamp(+z[1], -2, 2); else if ((z = /^rot([12])$/.exec(n))) p.rot = +z[1]; else if ((z = /^notes([123])$/.exec(n))) p.n = +z[1];
      else if ((z = /^(tone|len|echo|room)([+-][\d.]+)$/.exec(n))) p[z[1] === "room" ? "verb" : z[1]] = clamp(+z[2], -0.6, 0.6); else if ((z = /^chr([\d.]+)$/.exec(n))) p.chr = clamp(+z[1], 0, 1);
      else { const v = drumsy(t) ? KITNO[n] : NAMES[n]; if (v === undefined || noisy(t) || t.fix[v] === undefined) odd.push(x); else p.i = v; }
    }
    out[t.g] = p;
  }
  /* (no more at once than the page allows) */
  const L = (g) => ({ ...ZERO, ...out[g] }); for (const t of H[h].parts) if (isNew(L(t.g)) && cant(h, t.g, L(t.g).i, L)) { odd.push(`${t.k}=${nameI(h, L(t.g).i)}`); out[t.g] = { ...L(t.g), i: OWN }; }
  return { h, out, odd };
}
function load(txt, id) {
  const got = txt.split(/\n+/).filter((l) => l.trim()).map(parse), ok = got.filter(Boolean);
  if (!ok.length) return put(id, /^\s*QT1/.test(txt) ? "That is a code for side A. Its own tuner loads it." : "That isn’t a code from this page. Those start with QC1.");
  commit(""); original = 0;
  for (const g of ok) { delete E[g.h]; for (const q of Object.keys(g.out)) if (q !== "w") write(g.h, +q, g.out[q]); if (g.out.w) (E[g.h] = E[g.h] || {}).w = g.out.w; orphans(g.h); }
  const odd = ok.flatMap((g) => g.odd), bad = got.length - ok.length;
  if (ok[0].h !== set) sail(ok[0].h); else send(all(true)); after();
  put(id, `Loaded ${ok.map((g) => H[g.h].n).join("; ")}.${odd.length ? ` Not understood or no room for it, so left out: ${odd.join(", ")}.` : ""}${bad ? ` ${bad} line${bad > 1 ? "s" : ""} skipped.` : ""}`);
}
$("load").addEventListener("click", () => load($("paste").value, "lmsg"));
function takesNow() {
  $("takes").innerHTML = takes.map((t, i) => { const g = parse(t); return `<li><span><b>${g ? esc(H[g.h].n) : ""}</b><br>${esc(t.split("|").slice(2).join(" · "))}</span><button class="pb" type="button" id="tp${i}">Play</button><button class="pb" type="button" id="tx${i}" aria-label="Remove take ${i + 1}">Remove</button></li>`; }).join("");
  takes.forEach((t, i) => { $("tp" + i).addEventListener("click", () => load(t, "cmsg")); $("tx" + i).addEventListener("click", () => { takes.splice(i, 1); takesNow(); remember(); }); });
}
$("keep").addEventListener("click", () => { const l = line(set); if (!takes.includes(l)) takes.unshift(l); takes = takes.slice(0, 60); takesNow(); remember(); put("cmsg", "Kept below, on this device."); });

/* ---- the notes, and the score ---- */
let t0 = 0; const last = {}, lv = {};
const clockT = () => Math.min(performance.now() / 1000 + t0, seen + 0.3);
/* the pad's chord by its tones */
function chordName(r, f, t, s) {
  const n = (x) => ((Math.round(x) - Math.round(r)) % 12 + 12) % 12, a = n(t), b = n(f), c = s ? n(s) : -1, third = a === 3 ? "m" : a === 4 ? "" : a === 2 ? "sus2" : a === 5 ? "sus4" : "", five = b === 6 ? (a === 3 ? "dim" : "♭5") : b === 8 ? "+" : "";
  return KEYS[((Math.round(r) % 12) + 12) % 12] + (five === "dim" ? "dim" : third + five) + (c === 10 ? "7" : c === 11 ? "maj7" : c === 9 ? "6" : c === 2 ? "add9" : "");
}
const LANE = [0, 1, 1, 2, 2, 2, 1, 1, 1];
function levels(sn) {
  const n = performance.now(); let told_ = false;
  for (const t of cardsOf(set)) {
    const g = t.g, x = sn[g], e = $("v" + g); lv[g] = Math.max(x, (lv[g] || 0) * 0.93); if (e) e.style.transform = `scaleX(${clamp(1 + 20 * Math.log10(lv[g] + 1e-6) / 54, 0, 1).toFixed(3)})`;
    if (x > 0.0008 || !last[g] || n - (last.at || 0) > 1000) last[g] = n;
    const z = n - last[g] > 3500; if (z !== !!quiet[g]) { quiet[g] = z; told_ = true; }
  }
  last.at = n; if (told_) points();
}
function onState(m) {
  if (m.h !== set) return;
  if (sink) levels(m.sn); sp = m.sp;
  if (m.rt) { const w = wOf(set), sz = (w.size || size0(w)) / 100, by = (w.tail || 1) * (roomOf(w) === 6 ? 0.25 + 1.5 * sz : sz), n = !rings[0] && !rings[1]; if (performance.now() - stamp[1] > 1000) { const o = rings[0] / rings[2]; rings = [...m.rt, by]; if (n || !(Math.abs(rings[0] / by / o - 1) < 0.05)) said(); } }
  const T = m.time, n = performance.now() / 1000; if (T < seen) { notes = []; marks = []; }
  if (Math.abs(n + t0 - T) > 0.15) t0 = T - n; else t0 += (T - n - t0) * 0.05; seen = T;
  for (let i = 0; i < m.ev.length; i += 9) {
    const [t, k, g, a, b, c, id, d, w] = m.ev.slice(i, i + 9), at = t + w / 48000, on = H[set].parts.some((x) => x.g === g);
    if (k === 0 && on) notes.push({ t: at, g, n: a, v: Math.min(1, 0.7 * b / (P(set, g).ref || 1)), e: at + Math.max(0.03, c), id });
    else if (k === 1) { const x = notes.find((y) => y.id === id && y.e > t); if (x) x.e = t; }
    else if (k === 2 && on) notes.push({ t: at, g, d: LANE[a] || 0, v: Math.min(1, b), e: at }); else if (k === 3 && on) notes.push({ t: at, g, d: a === 1 ? 1 : 2, v: Math.min(1, 4 * b), e: at });
    else if (k === 8) notes.push({ t: at, g, d: { 36: 0, 41: 0, 45: 0, 38: 1, 37: 1, 39: 1, 40: 1 }[a] === undefined ? 2 : { 36: 0, 41: 0, 45: 0 }[a] === 0 ? 0 : 1, v: b, e: at });
    else if (k === 4) { const pad = P(set, 0); for (const y of notes) if (y.p && y.e > t) y.e = t; if (pad && (isCard(pad) || (gstep !== null && GEIG.steps[gstep].pad))) for (const x of [a, b, c, id]) if (x > 0) notes.push({ t, g: 0, n: x, v: 0.6, e: 1e9, p: 1 }); if (H[set].chords) { const nm = chordName(a, b, c, id); if (!marks.length || marks[marks.length - 1].c !== nm) { marks.push({ t, c: nm }); put("chord", nm); } } }
    else if (k === 5) notes.push({ t: at, g, n: 26, v: 0.8, e: at + 0.25 });
    else if (k === 6) notes.push({ t: at, g, n: a, v: b, e: 1e9, l: a }); else if (k === 7) for (const x of notes) if (x.g === g && x.e > 1e8 && (!a || x.l === a)) x.e = Math.max(at, x.t + 0.03);
  }
  notes = notes.filter((x) => x.e > T - 14); while (marks.length > 1 && marks[0].t < T - 14) marks.shift();
}
const cv = $("pr"), g2 = cv.getContext("2d");
function roll() {
  const W = cv.clientWidth, HT = cv.clientHeight, d = Math.min(devicePixelRatio || 1, 2);
  if (cv.width !== Math.round(W * d) || cv.height !== Math.round(HT * d)) { cv.width = Math.round(W * d); cv.height = Math.round(HT * d); }
  g2.setTransform(d, 0, 0, d, 0, 0); g2.clearRect(0, 0, W, HT);
  const drums = cardsOf(set).some(drumsy), now = clockT(), foot = drums ? 64 : 0, top = 26, sec = W < 500 ? 8 : 12, x = (t) => W - (now - t) / sec * W, y = (n) => top + (1 - (clamp(n, 20, 100) - 18) / 84) * (HT - foot - top - 8);
  if (drums) { g2.fillStyle = "#123940"; g2.fillRect(0, HT - foot, W, 1); }
  g2.font = "600 13px Archivo, system-ui, sans-serif";
  marks.forEach((m, i) => { g2.fillStyle = "#1b4a52"; g2.fillRect(x(m.t), 0, 1, HT - foot); if (marks[i + 1] && x(marks[i + 1].t) - x(m.t) < 40) return; g2.fillStyle = "#a6c0bb"; g2.fillText(m.c, x(m.t) + 6, 17); });
  for (const n of [...notes].sort((a, b) => (a.g > 0) - (b.g > 0))) {
    const t = P(set, n.g), a = x(n.t); if (!t || a > W || (!isCard(t) && !(n.p && gstep !== null)) || heard(set, n.g).m || (solo >= 0 && solo !== n.g)) continue; g2.fillStyle = COL[t.k]; const e = x(Math.min(n.e, now)), oct = 12 * heard(set, n.g).oct;
    if (n.d !== undefined) { g2.globalAlpha = 0.35 + 0.65 * n.v; g2.beginPath(); g2.arc(a, HT - foot + 13 + n.d * 18, 2 + 5 * n.v, 0, 7); g2.fill(); }
    else if (n.p) { g2.globalAlpha = 0.4; g2.fillRect(a, y(n.n + oct) - 5, Math.max(3, e - a), 10); }
    else { g2.globalAlpha = 0.4 + 0.6 * Math.min(1, n.v); g2.fillRect(a, y(n.n + oct) - 3, Math.max(3, e - a), 6); }
  }
  g2.globalAlpha = 1;
  if (drums) ["Kick", "Snare", "Hats"].forEach((s, i) => { const yy = HT - foot + 14 + i * 18, w = g2.measureText(s).width; g2.globalAlpha = 0.8; g2.fillStyle = "#0a2226"; g2.fillRect(0, yy - 11, w + 14, 16); g2.globalAlpha = 1; g2.fillStyle = "#a6c0bb"; g2.fillText(s, 8, yy + 2); });
}
const f32 = new Float32Array(1024);
function draw() {
  requestAnimationFrame(draw);
  if (!sink) {                           /* before Start: silent, in real time */
    const n = performance.now(); if (!draw.at || n - draw.at > 200) draw.at = n - 10; let k = 0;
    while (draw.at + 10 <= n && k++ < 6) { pre.tick(f32, 0, 1023); draw.at += 10; }
    if (k) onState(pre.look());
  }
  const h = H[set]; let bpm = sp ? sp[5] : 0; while (bpm > 170) bpm /= 2; while (bpm > 1 && bpm < 34) bpm *= 2;
  if (!h.chords && $("chord").textContent !== h.big) put("chord", h.big);
  put("sub", `${h.n[0].toUpperCase() + h.n.slice(1)}, ${bits(set)}${h.key ? ", in " + h.key : ""}${bpm ? `, about ${Math.round(bpm)} BPM` : ""}`);
  roll(); if (sink && sw.r && ran === stop && n60++ % 6 === 0) graph();
}
let n60 = 0;

/* ---- the sound ---- */
$("start").addEventListener("click", async () => {
  const on = (v) => { put("start", v ? "Stop sound" : "Start sound"); $("start").classList.toggle("on", v); };
  if (ctx) { if (ctx.state === "running") { await ctx.suspend(); on(false); } else { await ctx.resume(); on(true); } return; }
  try { ctx = new AudioContext({ sampleRate: 48000, latencyHint: "balanced" }); } catch (e) { ctx = new AudioContext(); }
  const opt = { l: wasmL, q: wasmQ, first: [go()], rate: ctx.sampleRate, vol };
  try {
    await ctx.audioWorklet.addModule(URL.createObjectURL(new Blob([WORKLET], { type: "text/javascript" })));
    const n = new AudioWorkletNode(ctx, "tuner", { numberOfInputs: 0, outputChannelCount: [2], processorOptions: opt });
    n.port.onmessage = (e) => onState(e.data); n.connect(ctx.destination); sink = (m) => n.port.postMessage(m);
  } catch (e) {
    const c = new TCore(opt), s = ctx.createScriptProcessor(2048, 0, 2);
    s.onaudioprocess = (v) => { const m = c.run(v.outputBuffer.getChannelData(0), v.outputBuffer.getChannelData(1)); if (m) onState(m); };
    s.connect(ctx.destination); sink = (m) => c.cmd(m);
  }
  notes = []; marks = []; seen = 0; ran = stop; const gs = gstep; send(go()); if (gs !== null) geig(gs); begin = 0;          /* (whatever changed while it was starting) */
  await ctx.resume(); on(true);
});

/* ---- as it was left ---- */
const hot = window.claude && window.claude.hot;
if (hot && hot.snapshot) hot.snapshot(state);
/* what an earlier page kept goes to the takes: the harbor itself opens as the SP-1 plays it */
function keepOlder() {
  if (!older) return; const l = Object.keys(older).map(Number), was = E;
  E = { ...E, ...older }; for (const h of l) { const t = line(h); if (!takes.includes(t)) takes.unshift(t); } E = was; older = null;
  put("smsg", `This page now opens as your SP-1 plays side C. Your own ${list(l.map((h) => H[h].n))} ${l.length > 1 ? "are" : "is"} kept under Code for this harbor: press Play there.`); remember();
}
keepOlder(); cards(); show(); takesNow(); weigh(); draw();
const again = (d) => { if (!d || !d.E) return; recall(d); keepOlder(); takesNow(); sail(set); };
if (hot && hot.ready) hot.ready(again); else if (hot) again(hot.data);
window.sc = () => ({ seen_: () => [seen, clockT(), ran, stop], sw, sweep, cant, makeRoom, change, options, lineup, choices, sortBy, dialOf, toCut, told, tape, wasmQ, part, H, E, set, weight, was_, notes, past, line, parse, cost, est, geig, gstep, gplays, ZERO, fitsIt, standins, trim, SP1, changed, heard, levelOf });

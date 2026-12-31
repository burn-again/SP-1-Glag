/* The page "Fifteen tight parts" copies its stars as a text: "TIGHT PARTS", then a line each. This makes a piece for the composer of every line. TIGHT (tight.json, not in the repository) has the setting each part was heard in, as numbers: own, its plain company; ten, the starred settings of the Sound bench */
const tightPieces = (() => {
  const VOX = { 1: 603, 6: 610, 7: 608, 9: 607, 10: 601, 13: 609, 14: 600, 18: 606 }, voice = (m) => !m || m === 5 ? -1 : VOX[m] || 630 + m, KIT = { 1: 506, 2: 505, 3: 502, 4: 507, 5: 500, 6: 515 }, AIR = { 1: 703, 2: -1, 3: -1, 4: 700, 5: 702, 6: 701, 7: 704, 8: 705, 9: 706 };
  /* what the ten starred settings have in the composer already, as they had it */
  const TEN = [[600, -1, 500], [601, 602, 502], [601, 603, 502], [604, 605, 501], [606, -1, 503], [607, 608, 505], [609, 608, 504], [609, 608, 504], [610, -1, 505], [610, -1, 506]];
  const ET = [5, 5, 6, 7, 0, 1, 2, 3], cl = (x, a, b) => x < a ? a : x > b ? b : x, two = (x) => +x.toFixed(2), db = (x) => cl(Math.round(20 * Math.log10(Math.max(x, .01) / .5)), -18, 6);
  const ORD = { up: 0, down: 1, "up and down": 2, "centre out": 3, "centre in": 4, patterned: 5, random: 6 }, SPD = { 1: 8, 2: 5, 3: 3, 4: 2, 5: 1, 6: 0 };
  /* a: the setting. at: the part that was starred, f its faders, lev its level */
  const piece = (a, ten, at, f, lev) => {
    const m = a.slice(0, 9), par = (s) => [0, 1, 2, 3].map((k) => two(a[18 + 4 * s + k])), strip = (s, k) => a[54 + 9 * s + k], P = [0, 1, 2, 3, 4, 5, 6, 7, 8].map(par), S = ["RHY", "NOTE", "VOX", "HIT", "AIR", "FX", "ANS", "ECHO", "ROOM"], slot = S.indexOf((at || "").replace(/\d+$/, "")), had = at ? m[slot] : -1;
    if (at) { m[slot] = +at.replace(/\D+/, ""); f.forEach((x, k) => { P[slot][k] = x; }); } const L = Array(10).fill(null), t = ten >= 0 ? TEN[ten] : null, own = (s) => at && s === slot && had !== m[s];
    const base = (s, l, o) => ({ DB: db(at && s === slot && lev != null ? lev : strip({ 2: 0, 6: 1, 3: 2, 4: 3 }[s], 0)) + { 2: 2, 6: 1, 3: 0, 4: 2 }[s], HIGH: s === 4 ? 0 : two(cl((1 - strip({ 2: 0, 6: 1, 3: 2 }[s], 2)) / .72, 0, .6)), ECH: two(cl((strip({ 2: 0, 6: 1, 3: 2, 4: 3 }[s], 5) - .4) / .6, -.6, .8)), ROM: two(cl((strip({ 2: 0, 6: 1, 3: 2, 4: 3 }[s], 6) - .5) / .6, -.6, .8)), ALWAYS: 1, ...o });
    const D = (s) => ({ D0: P[s][0], D1: P[s][1], D2: P[s][2], D3: P[s][3] }), V = (s) => ({ V0: P[s][0], V1: P[s][1], V2: P[s][2], V3: P[s][3] }), fresh = (id) => id === 515 || id === 651 || id === 652 || id >= 704;
    const v = own(2) || !t ? voice(m[2]) : t[0], an = own(6) || !t ? voice(m[6]) : t[1], k = own(3) || !t ? KIT[m[3]] ?? -1 : t[2], n = m[1];
    /* the bench had a line that only repeats and one that wanders on the chord; the composer has arpeggios for those */
    const tune = n === 0 ? null : n === 1 || n === 2 ? { TRICK: 1, STEP: 5, D0: .93, D1: .375, D2: .6, D3: .1 } : n === 13 ? { TRICK: 17, STEP: 2, D0: 1, D1: .3, D2: 0 } : { TRICK: 40 + n, STEP: 2, ...D(1) };
    if (v >= 0 && tune) L[6] = base(2, 6, { SND: v, ...tune, OCT: cl(Math.round(a[117]), -2, 2), ...(fresh(v) ? V(2) : {}) });
    if (an >= 0 && tune) L[7] = base(6, 7, { SND: an, TRICK: tune.TRICK > 40 ? 21 : 9, STEP: 2, OCT: cl(Math.round(a[118]), -2, 2), ...(tune.TRICK > 40 ? {} : { D0: .6, D1: .3, D2: .3, D3: 0 }) });
    if (k >= 0 && m[0]) L[0] = base(3, 0, { SND: k, TRICK: m[0] === 9 ? 5 : 40 + m[0], STEP: 2, ...D(0), ...(fresh(k) ? V(3) : {}) });
    const w = AIR[m[4]] ?? -1; if (m[4] && w >= 0) L[9] = base(4, 9, { SND: w, TRICK: 1, D0: .25, D1: .4, D2: 0, D3: .3, ...(fresh(w) ? V(4) : {}) });
    const g = { BPM: a[112], KEY: ((a[113] % 12) + 12) % 12, SCALE: cl(a[114], 0, 17), CHORDS: cl(a[115], 0, 10), CSPEED: 2, FORM: 0, PAUSE: two(a[108]), ROOM: m[8] ? m[8] === 8 ? 10 : 4 : 9, RLEV: two(a[120]), RSIZE: m[8] ? m[8] > 1 && m[8] < 6 ? 1 : P[8][0] : .5, LEVEL: t ? 1 : 4 };
    if (m[7]) Object.assign(g, { ECHO: ET[Math.floor(P[7][0] * 7.99)], ELEV: two(a[119]), EFB: cl(P[7][1], 0, .85) }, m[7] === 9 ? { ETYPE: 1, EDARK: P[7][2], EROUGH: P[7][3] } : {}); else g.ECHO = 9;
    if (m[5] === 9 || m[5] === 10) Object.assign(g, { FX: m[5] - 8, FX0: P[5][0], FX1: P[5][1], FX2: P[5][2], FX3: P[5][3] });
    return { g, l: L };
  };
  const arr = (o) => { const a = Array(131).fill(0); for (const i in o) a[i] = o[i]; return a; };
  /* what was starred, in words, so that two stars of one part can be told apart */
  const say = (p) => {
    if (/^m\d$/.test(p[1])) return ["Your star: the whole mix", ...p.slice(2).map(more)].filter(Boolean).join(", ") + ".";
    const f = (p[3] || "").split(" ")[0].split(",").map((x) => Math.round(x * 100)), n = /^in (\d+)$/.exec(p[2] || ""), lv = /level ([\d.]+)/.exec(p[3] || ""); return [`Your star: ${n ? `in starred setting ${n[1]}` : "in plain company"}, faders at ${f.slice(0, 3).join(", ")} and ${f[3]}`, lv ? `level ${Math.round(lv[1] * 100)}` : "", ...p.slice(4).map(more)].filter(Boolean).join(", ") + ".";
  }, more = (q) => { const r = /^arp ([a-z ]+?) [-\d.,]+$/.exec(q); return r ? `arpeggio ${r[1].replace("centre", "center")}` : /^roll \d+$/.test(q) ? q : /scale -?\d+, octave/.test(q) ? q.split(",")[0].trim() : ""; };
  return (text, T, mixes) => {
    const out = [], bad = []; for (const row of String(text).split(/\r?\n/)) {
      const p = row.split("|").map((x) => x.trim()); if (p.length < 2 || !p[1]) { if (p[0] && !/^TIGHT PARTS$/i.test(p[0])) bad.push(p[0]); continue; }
      let P = null, i = 2; const at = p[1]; if (/^m[1-6]$/.test(at)) { const q = mixes.find((x) => x.id === at); if (q) P = { g: { ...q.g }, l: q.l.map((x) => x && { ...x }) }; }
      else if (T && T.own[at]) { const n = /^in (\d+)$/.exec(p[2] || ""), f = (p[3] || "").split(" ")[0].split(",").map(Number), lv = /level ([\d.]+)/.exec(p[3] || ""); i = 4; if (f.length === 4 && f.every(Number.isFinite)) P = piece(arr(n && T.ten[n[1] - 1] ? T.ten[n[1] - 1].a : T.own[at]), n && T.ten[n[1] - 1] ? n[1] - 1 : -1, at, f, lv ? +lv[1] : null); }
      if (!P) { bad.push(p[0]); continue; }
      for (const q of p.slice(i)) { let r;
        if (r = /^roll (\d+)$/.exec(q)) { P.g.SEED = 1 + +r[1] * 17; P.l.forEach((x) => { if (x) x.ROLL = +r[1] % 24; }); }
        else if (r = /^arp ([a-z ]+?) ([-\d.,]+)$/.exec(q)) { const v = r[2].split(",").map(Number), l = [6, 7].find((k) => P.l[k]); if (l !== undefined && r[1] in ORD) Object.assign(P.l[l], { TRICK: 1, D0: two((ORD[r[1]] + .5) / 7), D1: two((cl(v[1], 1, 4) - .5) / 4), D2: two(1 - (v[8] || 0)), D3: v[3] ? .5 : .05, STEP: SPD[v[4]] ?? 2 }); }
        else if (r = /scale (-?\d+), octave (-?\d+), tuning (\d+), A (\d+)$/.exec(q)) { const key = /^(C♯|D♭|E♭|F♯|G♭|A♭|G♯|B♭|D♯|A♯|[A-G])(?![a-z])/.exec(q), K = { C: 0, "C♯": 1, "D♭": 1, D: 2, "D♯": 3, "E♭": 3, E: 4, F: 5, "F♯": 6, "G♭": 6, G: 7, "G♯": 8, "A♭": 8, A: 9, "A♯": 10, "B♭": 10, B: 11 }; if (key) P.g.KEY = K[key[1]]; if (+r[1] >= 0) P.g.SCALE = cl(+r[1], 0, 17); for (const l of [6, 7]) if (P.l[l]) P.l[l].OCT = cl((P.l[l].OCT || 0) + +r[2], -2, 2); } }
      out.push({ n: p[0] + (/^in \d/.test(p[2] || "") ? `, ${p[2]}` : ""), t: say(p), ...P });
    } return { out, bad };
  };
})();
if (typeof module !== "undefined") module.exports = { tightPieces };

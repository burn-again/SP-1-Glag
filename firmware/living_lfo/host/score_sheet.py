#!/usr/bin/env python3
"""Living LFO score sheet: readable scores, in MIDI note numbers and names, of what each harbor
plays, from ll_render -score runs (one JSON object a line: chords "c", bars "b", notes "n").

usage: score_sheet.py OUT.html RUN.ndjson ...   (runs named hHH_sS_tT.ndjson)

For each harbor: the key and tempo, the progressions heard, then labelled excerpts of eight
bars (one per variation: home, bolder, another home, slower, faster; full bloom by world and
section), every part a row, each note written  beat.sixteenth  name  MIDI  (length in
sixteenths). Last, the figures that keep coming back in each part, with how often."""
import html
import json
import os
import re
import sys
from collections import Counter, defaultdict

NN = ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"]
HNAME = {1: "embers", 4: "umbrella", 5: "dripping", 7: "aurora", 8: "monolith", 9: "fog",
         12: "lamplight", 13: "submerged", 14: "sequencer", 15: "full bloom"}
SECN = {0: "verse", 1: "pre-chorus", 2: "chorus", 3: "bridge", 4: "glue"}
WORLDN = {0: "city", 1: "noir", 2: "bright"}
ROUNDN = {0: "home", 1: "bolder", 2: "boldest", 3: "home again"}
ORDER = ["m", "a", "c", "r0", "r1", "r2", "r3", "g1", "g3", "g0", "b"]
GENERIC = {"m": "Melody", "a": "Response (answers)", "c": "Accompaniment: comping chords",
           "r0": "Accompaniment: arp, low voice", "r1": "Accompaniment: arp voice 2",
           "r2": "Accompaniment: arp voice 3", "r3": "Accompaniment: arp voice 4",
           "g1": "Accompaniment: grid part (low)", "g3": "Accompaniment: grid part (chords)",
           "g0": "Counter-line", "b": "Bass"}
NAMES = {
    1: {"m": "Melody: tenor sax", "c": "Accompaniment: comping chords"},
    4: {"g1": "Sequencer A: 5-note loop, low", "c": "Sequencer B: 7-note loop, an octave up",
        "g0": "Sequencer C: 16-note loop, the top", "b": "Bass: the long low root",
        "m": "Melody: Berlin lead"},
    5: {"c": "Accompaniment: the skank", "b": "Bass: the dub riff",
        "r0": "Line: flute and breath, low", "r1": "Line: flute and breath, voice 2",
        "r2": "Line: flute and breath, voice 3", "r3": "Line: flute and breath, voice 4"},
    7: {"g0": "Response: the ribbon, below the line"},
    8: {"b": "Bass: the doom line"},
    9: {"b": "Bass: the upright", "c": "Accompaniment: Rhodes"},
    12: {"m": "Melody: muted trumpet", "c": "Accompaniment: Rhodes",
         "g0": "Counter-line: flute and breath between the chords"},
    13: {"g0": "Counter-line: between the steps"},
    14: {"c": "Accompaniment: comping chords", "g0": "Counter-line: the phasing players (Reich)"},
    15: {"c": "Accompaniment: keys", "g0": "Counter-line"},
}
CHORD_Q = {(4, 7): "", (3, 7): "m", (3, 6): "dim", (4, 8): "+", (5, 7): "sus4", (2, 7): "sus2"}


def nname(m):
    m = int(round(m))
    return "%s%d" % (NN[m % 12], m // 12 - 1)


def chord_name(c):
    """From Glag's chord (root above the key, its tones) when there is one, else the scale's
    root, third, fifth (and seventh)."""
    if c.get("gch"):
        root = c["key"] + c["root"]
        iv = [x for x in c["iv"][:c["cn"]]]
    else:
        t = c["tones"]
        root = t[0]
        iv = [0, t[2] - t[0], t[4] - t[0]] + ([t[6] - t[0]] if c["sev"] else [])
    s = sorted(set(x % 12 for x in iv) - {0})
    third = next((x for x in s if x in (3, 4)), None)
    fifth = next((x for x in s if x in (6, 7, 8)), 7)
    if third is None:
        third = 5 if 5 in s else 2 if 2 in s else 4
    q = CHORD_Q.get((third, fifth), "")
    sev = next((x for x in s if x in (9, 10, 11)), None)
    if sev == 10:
        q = {"m": "m7", "dim": "m7b5", "": "7"}.get(q, q + "7")
    elif sev == 11:
        q = {"m": "m(maj7)", "": "maj7"}.get(q, q + "(maj7)")
    elif sev == 9 and q in ("", "m") and fifth == 7:
        q += "6"
    elif sev == 9 and q == "dim":
        q = "dim7"
    col = c.get("col", 0)
    if col & (1 << 2) and "7" in q:
        q = q.replace("7", "9", 1)
    voicing = sorted(set(root + x for x in iv))
    while voicing and voicing[0] > 55:
        voicing = [v - 12 for v in voicing]
    return NN[root % 12] + q, voicing


def load(path):
    C, B, N = [], [], []
    for line in open(path):
        d = json.loads(line)
        (C if d["k"] == "c" else B if d["k"] == "b" else N).append(d)
    return C, B, N


def row_id(d):
    p = d["p"]
    if p in "mabc":
        return p
    if p == "r":
        return "r%d" % (0 if d["kind"] == 1 else min(3, max(1, d["v"])))
    return "g%d" % d["kind"]


class Run:
    def __init__(self, path):
        m = re.search(r"h(\d+)_s(\d+)_t([\d.]+?)\.ndjson", os.path.basename(path))
        self.h, self.seed, self.ts = int(m.group(1)), int(m.group(2)), float(m.group(3))
        self.C, self.B, self.N = load(path)
        import bisect
        import statistics
        # The engine's bar counter and the chords' moves can sit a grid step apart, harbor by
        # harbor: each bar mark goes to a chord change within a quarter bar of it, the others
        # by the run's usual shift (chords move on the bar line)
        bt = [b["t"] for b in self.B]
        ct = [c["t"] for c in self.C]
        shift = [None] * len(bt)
        for i in range(len(bt) - 1):
            dur = bt[i + 1] - bt[i]
            j = bisect.bisect_left(ct, bt[i] - 0.25 * dur)
            if j < len(ct) and abs(ct[j] - bt[i]) <= 0.25 * dur:
                shift[i] = (ct[j] - bt[i]) / dur
        known = [s for s in shift if s is not None]
        med = statistics.median(known) if known else 0.0
        for i in range(len(bt)):
            dur = (bt[i + 1] - bt[i]) if i + 1 < len(bt) else (bt[i] - bt[i - 1])
            self.B[i]["t"] = bt[i] + (shift[i] if shift[i] is not None else med) * dur
        self.bt = [b["t"] for b in self.B] + [self.B[-1]["t"] + (self.B[-1]["t"] - self.B[-2]["t"])]
        self.bars = []                       # per bar: notes by row, chords, the label
        self._bis = bisect
        for i, b in enumerate(self.B):
            self.bars.append({"t": b["t"], "dur": self.bt[i + 1] - b["t"], "sec": b["sec"], "world": b["world"],
                              "round": b["round"], "glue": b["glue"], "prog": b["prog"], "key": b["key"],
                              "mode": b["mode"], "rows": defaultdict(list), "chords": []})
        for n in self.N:
            i = bisect.bisect_right(self.bt, n["t"] + 1e-4) - 1
            if 0 <= i < len(self.bars):
                self.bars[i]["rows"][row_id(n)].append(n)
        for c in self.C:
            i = bisect.bisect_right(self.bt, c["t"] + 1e-3) - 1
            if 0 <= i < len(self.bars):
                self.bars[i]["chords"].append(c)
        cur = None                           # the chord sounding at each bar's start
        ci = 0
        for b in self.bars:
            while ci < len(self.C) and self.C[ci]["t"] <= b["t"] + 1e-3:
                cur = self.C[ci]
                ci += 1
            b["start_chord"] = cur

    def label(self):
        t = "x%g" % self.ts if self.ts >= 1 else "÷%g" % (1 / self.ts)
        return "%s, seed %d" % (t, self.seed)


def pos16(n, bar):
    f = (n["t"] - bar["t"]) / bar["dur"] if bar["dur"] > 0 else 0
    return max(0, min(15, int(f * 16 + 0.25)))


GRACE = 0.06   # (s: a note this short is a grace note, struck 55 ms before the note it leads into)


def tokens(notes, bar):
    """Notes of one part in one bar: those starting together grouped (a chord); a grace note on
    its own, marked, before the note it leads into."""
    g = defaultdict(list)
    gr = defaultdict(list)
    for n in notes:
        (gr if n["len"] <= GRACE else g)[pos16(n, bar)].append(n)
    out = []
    for p in sorted(set(g) | set(gr)):
        for n in sorted(gr.get(p, []), key=lambda n: n["t"]):
            m = int(round(n["m"]))
            out.append(("%d.%d" % (p // 4 + 1, p % 4 + 1), "<u>grace</u> %s <b>%d</b>" % (nname(m), m), "", False))
        if p not in g:
            continue
        ms = sorted(set(int(round(n["m"])) for n in g[p]))
        L = max(n["len"] for n in g[p]) / (bar["dur"] / 16) if bar["dur"] > 0 else 0
        L = "%d" % round(L) if L >= 0.75 else "½"
        where = "%d.%d" % (p // 4 + 1, p % 4 + 1)
        orn = any(n.get("orn") for n in g[p])
        if len(ms) == 1:
            out.append((where, "%s <b>%d</b>" % (nname(ms[0]), ms[0]), L, orn))
        else:
            out.append((where, "%s <b>%s</b>" % (" ".join(nname(m) for m in ms), " ".join(str(m) for m in ms)), L, orn))
    return out


def cell(notes, bar, cap=14):
    t = tokens(notes, bar)
    s = []
    for where, nm, L, orn in t[:cap]:
        if not L:
            s.append('<span class="n g"><i>%s</i> %s</span>' % (where, nm))
            continue
        s.append('<span class="n"><i>%s</i> %s <small>(%s)</small>%s</span>' % (where, nm, L, " <em>orn</em>" if orn else ""))
    if len(t) > cap:
        s.append('<span class="more">+%d more</span>' % (len(t) - cap))
    return "".join(s) if s else '<span class="rest">rest</span>'


def scene_key(r, b):
    if r.h == 15:
        if b["sec"] == 4 or b["glue"] >= 0:
            return None
        return (WORLDN.get(b["world"], "?"), SECN.get(b["sec"], "?"))
    return (ROUNDN.get(b["round"], "round %d" % b["round"]),)


def pick_window(r, idx, n=8):
    """Of a scene's bars, the n in a row that most of its parts play in (the fullest stretch,
    not its quiet opening)."""
    best, bi = -1, idx[0]
    runs = []
    cur = [idx[0]]
    for i in idx[1:]:
        if i == cur[-1] + 1:
            cur.append(i)
        else:
            runs.append(cur)
            cur = [i]
    runs.append(cur)
    for run in runs:
        for s in range(0, max(1, len(run) - n + 1)):
            w = run[s:s + n]
            parts = set()
            cnt = 0
            for i in w:
                for k, v in r.bars[i]["rows"].items():
                    parts.add(k)
                    cnt += len(v) * (3 if k == "m" else 1)
            score = len(parts) * 1000 + min(cnt, 900)
            if score > best:
                best, bi = score, w[0]
    return [i for i in range(bi, min(bi + n, len(r.bars)))]


def excerpt_html(r, bars_i, title, names):
    rows = set()
    for i in bars_i:
        rows |= set(r.bars[i]["rows"].keys())
    rows = [k for k in ORDER if k in rows]
    b0 = r.bars[bars_i[0]]
    bpm = 240.0 / b0["dur"] if b0["dur"] > 0 else 0
    out = ['<div class="ex"><h4>%s</h4>' % title,
           '<p class="meta">%s, bars %d–%d of the run (%.0f s in), about %.0f BPM (a bar %.1f s); progression: %s</p>' %
           (html.escape(r.label()), bars_i[0] + 1, bars_i[-1] + 1, b0["t"], bpm, b0["dur"], html.escape(b0["prog"] or "the harbor's own"))]
    for half in (bars_i[:4], bars_i[4:8]):
        if not half:
            continue
        out.append('<table><tr><th class="pn"></th>' + "".join('<th>bar %d</th>' % (i + 1) for i in half) + "</tr>")
        cells = []
        for i in half:
            b = r.bars[i]
            chs = ([b["start_chord"]] if b["start_chord"] and (not b["chords"] or b["chords"][0]["t"] > b["t"] + 0.05) else []) + b["chords"]
            parts = []
            for c in chs[:3]:
                nm, v = chord_name(c)
                at = "" if c is b["start_chord"] and c not in b["chords"] else "<i>%d.%d</i> " % (pos16(c, b) // 4 + 1, pos16(c, b) % 4 + 1)
                parts.append('<span class="ch">%s<b>%s</b> <small>%s</small></span>' % (at, nm, " ".join(str(x) for x in v)))
            cells.append("".join(parts))
        out.append('<tr class="harm"><td class="pn">Harmony (chord, its tones)</td>' + "".join("<td>%s</td>" % c for c in cells) + "</tr>")
        for k in rows:
            nm = names.get(k, GENERIC[k])
            if r.h == 15 and k == "m":
                nm = "Melody (%s)" % SECN.get(b0["sec"], "")
            out.append('<tr><td class="pn">%s</td>%s</tr>' % (nm, "".join("<td>%s</td>" % cell(r.bars[i]["rows"].get(k, []), r.bars[i]) for i in half)))
        out.append("</table>")
    out.append("</div>")
    return "\n".join(out)


def figures_html(runs, names):
    """Per part, its bars as figures relative to the chord's root (timing and intervals),
    counted over every run; the ones heard three times or more, each with an example."""
    figs = defaultdict(Counter)
    ex = {}
    where = defaultdict(set)
    for r in runs:
        for b in r.bars:
            c = b["start_chord"]
            if not c:
                continue
            root = (c["key"] + c["root"]) if c.get("gch") else c["tones"][0]
            for k, notes in b["rows"].items():
                if not notes or len(notes) > 40:
                    continue
                f = tuple(sorted(set((pos16(n, b), int(round(n["m"])) - root) for n in notes if n["len"] > GRACE)))
                figs[k][f] += 1
                where[(k, f)].add(r.label())
                ex.setdefault((k, f), (r, b))
    out = []
    for k in ORDER:
        if k not in figs:
            continue
        top = [(f, n) for f, n in figs[k].most_common(4) if n >= 3]
        if not top:
            out.append('<p><b>%s</b>: no bar comes back the same; it is written afresh each time (see the excerpts).</p>' %
                       names.get(k, GENERIC[k]))
            continue
        out.append('<p><b>%s</b></p><table class="fig"><tr><th>heard</th><th>relative to the chord root (R)</th><th>an example, in MIDI</th></tr>' %
                   names.get(k, GENERIC[k]))
        for f, n in top:
            rel = " ".join("%d.%d&nbsp;R%+d" % (p // 4 + 1, p % 4 + 1, d) for p, d in f[:16])
            r, b = ex[(k, f)]
            nm, _ = chord_name(b["start_chord"])
            out.append("<tr><td>%d bars<br><small>%s</small></td><td><code>%s</code></td><td>over <b>%s</b>: %s</td></tr>" %
                       (n, html.escape(", ".join(sorted(where[(k, f)]))), rel, nm, cell(b["rows"][k], b, cap=16)))
        out.append("</table>")
    return "\n".join(out)


def progressions_html(runs):
    seen = {}
    for r in runs:
        cur = None
        seq = []
        for c in r.C:
            key = (c["world"], c["round"], c["prog"])
            if key != cur:
                if cur and seq:
                    seen.setdefault((cur[2], cur[0]), (r, seq[:12]))
                cur, seq = key, []
            nm, v = chord_name(c)
            if not seq or seq[-1][0] != nm:
                seq.append((nm, v))
        if cur and seq:
            seen.setdefault((cur[2], cur[0]), (r, seq[:12]))
    out = ['<table class="prog"><tr><th>progression</th><th>chords as heard (first pass), tones in MIDI</th><th>first heard in</th></tr>']
    for (p, w), (r, seq) in seen.items():
        lab = (p or "the harbor's own") + ("" if r.h != 15 else " (%s)" % WORLDN.get(w, ""))
        out.append("<tr><td>%s</td><td>%s</td><td>%s</td></tr>" % (html.escape(lab), " → ".join(
            '<span class="ch"><b>%s</b> <small>%s</small></span>' % (nm, " ".join(str(x) for x in v)) for nm, v in seq), r.label()))
    out.append("</table>")
    return "\n".join(out)


REVIEWED = (1, 9, 12, 8, 13)   # (v18: the harbors the score review's rules were asked for)


def harbor_html(h, runs):
    names = dict(GENERIC)
    names.update(NAMES.get(h, {}))
    pri = {(1.0, 1): 0, (1.0, 2): 1, (4.0, 1): 2, (0.5, 1): 3, (0.25, 1): 4, (0.25, 2): 5}
    runs = sorted(runs, key=lambda r: pri.get((r.ts, r.seed), 9))
    r0 = runs[0]
    b = r0.bars[len(r0.bars) // 2]
    out = ['<section><h2>%s %s</h2>' % (format(h, "04b"), HNAME[h])]
    keys = sorted(set((NN[r.bars[5]["key"] % 12], r.bars[5]["mode"]) for r in runs))
    out.append('<p class="meta">Key: %s. Runs: %s, six minutes each.</p>' % (
        "; ".join("%s %s" % k for k in keys), "; ".join(r.label() for r in runs)))
    out.append("<h3>Progressions heard</h3>" + progressions_html(runs))
    if h in REVIEWED:
        from score_checks import report
        out.append("<h3>The review's checks (v18)</h3><pre class=\"chk\">%s</pre>" % html.escape("\n".join(report(h, runs))))
    out.append("<h3>The score, by variation</h3>")
    shown = set()
    letter = 0
    for r in runs:
        groups = defaultdict(list)
        for i, bb in enumerate(r.bars):
            k = scene_key(r, bb)
            if k:
                groups[k].append(i)
        for k, idx in groups.items():
            if len(idx) < 2:
                continue
            if h == 15:
                sk = k
            else:
                sk = (r.ts, r.seed, k) if r.ts == 1 and (r.seed == 1 or k[0] == "home") else (r.ts, k) if r.ts != 1 else None
                if r.ts != 1 and k[0] != "home" and not (r.ts > 1 and k[0] == "boldest"):
                    sk = None
            if not sk or sk in shown:
                continue
            shown.add(sk)
            w = pick_window(r, idx)
            why = {("home",): "home: the visit's first round", ("bolder",): "bolder: the second round, further from home",
                   ("boldest",): "boldest: the third round", ("home again",): "home again"}.get(k, "%s world, %s" % k if h == 15 else str(k))
            if h != 15 and r.seed == 2 and r.ts == 1:
                why += " (another visit: a different home dealt)"
            if h != 15 and r.ts != 1:
                why += " (at %s)" % ("x%g" % r.ts if r.ts > 1 else "÷%g" % (1 / r.ts))
            out.append(excerpt_html(r, w, "%s. %s" % (chr(65 + letter), why), names))
            letter += 1
    out.append("<h3>Figures that keep coming back</h3>" + figures_html(runs, names))
    out.append("</section>")
    return "\n".join(out)


CSS = """
body{font:14px/1.45 system-ui,-apple-system,Segoe UI,sans-serif;color:#17202a;background:#fbfaf7;margin:0;padding:24px 28px 60px}
h1{font-size:26px;margin:0 0 4px}h2{font-size:22px;border-bottom:2px solid #17202a;padding-bottom:4px;margin-top:40px}
h3{font-size:16px;margin:22px 0 8px}h4{font-size:14px;margin:16px 0 2px}
.meta{color:#4a5560;margin:2px 0 8px}
table{border-collapse:collapse;width:100%;margin:6px 0 10px;table-layout:fixed}
th,td{border:1px solid #c9ccd0;padding:4px 6px;vertical-align:top;text-align:left}
th{background:#eceae4;font-weight:600}
td.pn,th.pn{width:15%;font-weight:600;background:#f3f1ec}
tr.harm td{background:#f1f5f9}
.n{display:inline-block;margin:0 8px 2px 0;font-family:ui-monospace,Menlo,Consolas,monospace;font-size:12.5px;white-space:nowrap}
.n i{color:#7a8590;font-style:normal}.n b{color:#0b4f8a}.n small{color:#7a8590}.n em{color:#a0522d;font-style:normal;font-size:11px}
.ch{display:inline-block;margin-right:10px;font-family:ui-monospace,Menlo,Consolas,monospace;font-size:12.5px}
.ch i{color:#7a8590;font-style:normal}.ch small{color:#4a5560}
.n.g{font-size:11px;color:#6b5a8a}.n.g u{text-decoration:none;font-style:italic;color:#6b5a8a}
.chk{background:#fff;border:1px solid #c9ccd0;padding:8px 12px;font-size:11.5px;overflow-x:auto;white-space:pre}
.rest{color:#9aa3ab;font-style:italic}.more{color:#7a8590;font-size:12px}
table.prog td:first-child{width:22%}table.prog td:last-child{width:14%}
table.fig td:first-child{width:14%}table.fig td:nth-child(2){width:38%}
code{font-size:12px;white-space:normal}
.key{background:#fff;border:1px solid #c9ccd0;padding:10px 14px;margin:12px 0}
section{break-before:page}
@media print{body{padding:0;background:#fff;font-size:11px}.n,.ch{font-size:10px}h2{margin-top:0}}
"""


def main():
    out = sys.argv[1]
    runs = defaultdict(list)
    for p in sys.argv[2:]:
        r = Run(p)
        runs[r.h].append(r)
    order = [1, 12, 9, 5, 8, 7, 13, 14, 15, 4]
    body = ["<!DOCTYPE html><html lang=en><head><meta charset=utf-8><title>Living LFO score sheet</title>",
            "<meta name=viewport content='width=device-width,initial-scale=1'><style>%s</style></head><body>" % CSS,
            "<h1>Living LFO score sheet</h1>",
            '<p class="meta">What ten harbors play, from six-minute renders of the engine and synth (v18), the page\'s defaults, '
            "the faders on the corner. Each harbor: its progressions, then eight-bar excerpts labelled by variation, then the "
            "figures that come back. Full bloom is shown by world (city and noir, bright at x4) and section.</p>",
            '<div class="key"><b>How to read it.</b> Each note is written <span class="n"><i>beat.sixteenth</i> name '
            "<b>MIDI</b> <small>(length in sixteenths)</small></span>: <span class=\"n\"><i>1.1</i> C4 <b>60</b> <small>(4)</small></span> "
            "is middle C on the downbeat, a quarter note long. <span class=\"n g\"><i>1.1</i> <u>grace</u> B3 <b>59</b></span> is a grace note, "
            "a 50 ms note struck just before the note after it (it is not a second voice). Notes struck together are listed together: "
            "<span class=\"n\"><i>2.3</i> C4 E4 G4 <b>60 64 67</b> <small>(2)</small></span>. "
            "<em style='color:#a0522d;font-style:normal'>orn</em> marks a note the ornament lane decorated (the decoration itself is "
            "the synth's, not shown). A chord's tones are the engine's (root, third, fifth, seventh) in a close voicing. "
            "The four beats of a bar are its sixteen steps, whatever the harbor's grid.</div>"]
    body.append("<p><b>Harbors:</b> " + " · ".join('<a href="#h%d">%s %s</a>' % (h, format(h, "04b"), HNAME[h]) for h in order if h in runs) + "</p>")
    for h in order:
        if h in runs:
            body.append('<a id="h%d"></a>' % h + harbor_html(h, runs[h]))
    body.append("</body></html>")
    open(out, "w").write("\n".join(body))
    print(out, os.path.getsize(out))


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""page.py: Side C's tuner, one file: the measurements (build/survey.json, build/*.cyc, build/m*.json, build/poly.json, build/dial.txt), the page and both engines"""
import base64, json, os
os.chdir(os.path.dirname(os.path.abspath(__file__)))
rd = lambda f: json.load(open("build/" + f))
NAME = ["room tone", "Lesnoto Brass", "wind", "Geiger", "umbrella", "dripping", "glass", "aurora", "monolith", "fog", "tide", "off-world", "lamplight", "submerged", "sequencer", "full bloom"]
# (living_lfo.c's table)
KEY = ["D Dorian", "", "E Lydian", "F♯ altered", "E minor", "A minor pentatonic", "F hirajoshi", "A♭ Mixolydian ♭6", "C♯ Phrygian dominant", "B♭ minor", "F♯ minor", "B Lydian", "G minor", "E Hungarian minor", "E♭ major", "D♭ major"]
K = "pad low arp mel ans bass comp more kit hats wind siren hammer ch0 ch1 ch2 ch3".split()
T = ["sine", "triangle", "saw", "square", "Rhodes", "vibes", "bell", "upright bass", "sax", "trumpet", "cello", "music box", "breath", "flute", "ribbon", "shimmer", "organ", "funk bass"]
PART = ["Pad", "Low line", "Arpeggio", "Melody", "Answer", "Bass", "Chords", "Second line", "Drums", "Hats", "Wind", "Siren", "Hammer", "Kit", "Bass", "Trumpet", "Sax"]
PARTS = {(0, 7): "Soft notes", (0, 9): "Crackle", (3, 1): "Low ticks", (3, 2): "High ticks", (6, 6): "Ribbon line", (4, 1): "Low sequence", (4, 6): "Sequence", (4, 7): "Second sequence", (14, 1): "Low sequence", (14, 2): "Sequence", (14, 7): "Phasing figures", (13, 7): "Quick figure", (15, 1): "Low sequence", (15, 2): "Sequence"}
OWN = {(g,): n for g, n in {0: "Wide pad", 8: "v23’s drum kit", 9: "Noise ticks", 10: "Filtered noise", 11: "Far siren", 12: "Far hammer", 13: "Glag’s Kit", 14: "Glag’s Bass", 15: "Glag’s Trumpet", 16: "Glag’s Sax"}.items()}
GLAG = {13: None, 14: 2, 15: 34, 16: 36}
S = [json.loads(l) for l in open("build/survey.json")]
POLY = rd("poly.json")
cyc = {n: rd(n + ".cyc") for n in [a + str(h) for h in range(16) for a in ("c", "s", "f", "nn")] + ["z1"]}
by = lambda n, g: cyc[n]["by"].get(str(g), 0.0)
# what each part's code takes with nothing to play: it runs in every harbor, so it goes with the effects
FLOOR = [min(by(a + str(h), g) for h in range(16) for a in "csf") for g in range(13)] + [0] * 4
r1 = lambda x: round(x, 1)
def own(h, g):
    if (g,) in OWN: return OWN[(g,)]
    n = {}
    for x in S:
        if x["h"] == h:
            for t, c in (x["parts"].get(str(g), {}).get("tm") or {}).items(): n[int(t)] = n.get(int(t), 0) + c
    if not n: return "Synth"
    top, out = max(n.values()), []
    for t, c in sorted(n.items(), key=lambda x: -x[1]):
        s = T[t & 31] + (" and " + T[t >> 5 & 31] if t >> 5 & 31 < 18 and (t >> 5 & 31) != 31 else "")
        if c > 0.2 * sum(n.values()) and s not in out: out.append(s)
    s = ", ".join(out[:3])
    return s[0].upper() + s[1:]
# Glag's own of what v23 plays (v23's voices were modelled on them): by v23's timbre, the best first
LIKE = {0: [17, 40], 1: [17, 6], 2: [18, 44, 8], 3: [30, 18], 4: [42, 10], 5: [40], 6: [1], 7: [38], 8: [36], 9: [34], 10: [37], 11: [28], 12: [29, 7], 13: [7, 29], 14: [20], 15: [13], 16: [27], 17: [21]}
LOWS = {0: [2, 17], 1: [2, 17], 2: [2, 18], 3: [2, 30], 7: [38]}
def like(h, g, bass):
    n = {}
    for x in S:
        if x["h"] == h:
            for t, c in (x["parts"].get(str(g), {}).get("tm") or {}).items():
                for a, w in ((int(t) & 31, 1), (int(t) >> 5 & 31, 0.6)):
                    if a < 18: n[a] = n.get(a, 0) + c * w
    out = []
    for t, c in sorted(n.items(), key=lambda x: -x[1])[:2]:
        if c > 0.3 * max(n.values()): out += [i for i in (LOWS if bass else LIKE).get(t, LIKE[t]) if i not in out]
    return out
NOTES = {(int(a), int(b)): [round(float(c)), round(float(d))] for a, b, c, d in (l.split() for l in open("build/notes.txt"))}      # (t/reach.c)
REACH = {int(l.split()[0]): [max(200, int(x)) for x in l.split()[1:]] for l in open("build/reach.txt")}
for r in REACH.values():               # (what only begins with a longer note)
    for i in range(len(r) - 2, -1, -1): r[i] = r[i] if r[i] > 200 or r[i + 1] < 700 else round(r[i + 1] / 1.7)
H, warn = [], []
for h in range(16):
    R = [x for x in S if x["h"] == h]
    M = rd(f"m{h}.json")["parts"]
    if h in (4, 15): M["0"] = rd(f"p{h}.json")["parts"]["0"]
    for g in ("4", "7"):           # (cpu/extra.sh: too rare or too slow for the first half minute at x1)
        if os.path.exists(f"build/e{h}_{g}.json") and os.path.getsize(f"build/e{h}_{g}.json"):
            M.update({a: b for a, b in rd(f"e{h}_{g}.json")["parts"].items() if a == g})
    if h == 4 and "4" not in M: M["4"] = rd("e12_4.json")["parts"]["4"]   # (umbrella's rare answer: lamplight's, on the same Rhodes)
    loud = [max([p["db"] for p in x["parts"].values()] + [-99]) for x in R]
    parts, idle = [], [0, 0, 0]
    at = (f"s{h}", f"c{h}", f"f{h}")
    for g in range(17):
        cost = [r1(max(0, by(n, g) - FLOOR[g])) for n in at]
        ch = g >= 13
        if h == 1 and ch: rel = [0.0] * 7
        elif h == 1: rel = [-99.0] * 7
        else: rel = [r1(x["parts"][str(g)]["db"] - l) if str(g) in x["parts"] else -99.0 for x, l in zip(R, loud)]
        there = str(g) in M or max(rel) > -99 or max(cost) >= 1
        if not there or (ch and h != 1):
            idle = [a + b for a, b in zip(idle, cost)]
            continue
        m = M.get(str(g))
        t = {"g": g, "k": K[g], "n": PARTS.get((h, g), PART[g]), "own": own(h, g), "rel": [round(x) for x in rel], "cost": cost}
        poly = 4 if g == 0 else POLY[h].get(str(g), 1)
        t["poly"] = 1 if ch else min(4, poly)
        t["t"] = "drums" if g in (8, 9, 13) else "noise" if g in (10, 11, 12) else "bass" if g in (5, 14) else "chords" if g == 0 or (g == 6 and poly >= 3) else "line"
        t["ref"], t["lv"], fix, far, est = 1, -60, {}, {}, {}
        if (h, g) in NOTES: t["nt"] = NOTES[h, g]
        lk = like(h, g, t["t"] == "bass") if g not in (0, 8, 9) and g < 13 else []
        if m:
            t["ref"], t["lv"] = m["ref"], m["own"]
            for i, (lu, pk, avg, top, ap) in m["by"].items():
                need = m["own"] - lu
                if lu < -90 or need > (26 if int(i) in lk else 14): continue
                fix[i], far[i], est[i] = r1(min(14, need)), r1(ap), r1(max(0, avg - 36))
        elif max(rel) > -36: warn.append((h, K[g], "no loudness"))
        if t["t"] == "noise":
            t["copy"] = est.get("400", 1); est = {}
        t["fix"], t["far"], t["est"] = fix, far, est
        t["like"] = [i for i in lk if str(i) in fix]
        t["near"] = (t["like"][:3] + [int(i) for i in sorted(far, key=far.get) if int(i) not in t["like"][:3]])[:6] if t["t"] != "noise" else []
        if max(rel) <= -36 and max(cost) < 1: t["z"] = 1
        if ch: t["glag"] = 200 if g == 13 else GLAG[g]
        parts.append(t)
    fxg = [22, 23, 24, 25, 26, 27] + ([28] if h != 1 else [])
    run = [g for g in range(13)]
    fx = [r1(sum(by(n, g) for g in fxg) + sum(min(FLOOR[g], by(n, g)) for g in run) + i) for n, i in zip(at, idle)]
    # (0001: what v23 wraps around Lesnoto; Glag itself is 64 on the device build, DEVICE_BUDGET.md, 62 as weighed here)
    if h == 1: fx = [r1(a + max(0, by(n, 28) - 62)) for a, n in zip(fx, at)]
    brain = [r1(by(n, 20) + by(n, 21)) for n in at]
    z = "z1" if h == 1 else f"nn{h}"
    bare = by(z, 20) + by(z, 21)
    bares = [r1(bare + by(n, 20) - by(at[1], 20)) for n in at]
    if h == 1: bares = [0, 0, 0]          # (Glag plays its own piece)
    top = [r1(cyc[n]["worst"] - cyc[n]["avg"]) for n in at]
    names = {t["n"] for t in parts}
    assert len(names) == len(parts), (h, [t["n"] for t in parts])
    e = {"n": NAME[h], "key": KEY[h], "big": "Lesnoto" if h == 1 else "", "chords": h != 1, "fx": fx, "brain": brain, "bare": bares, "top": top,
         "btop": r1(cyc[f"nn{h}"]["worst"] - cyc[f"nn{h}"]["avg"]) if h != 1 else 0, "parts": parts}
    H.append(e)
    tot = fx[1] + brain[1] + sum(t["cost"][1] for t in parts)
    print(f"{h:04b} {NAME[h]:14s} v23 {cyc[at[1]]['avg']:6.1f} ({tot:6.1f} by parts)  fx {fx[1]:5.1f} brain {brain[1]:4.1f} bare {bares[1]:4.1f} | " + " ".join(f"{t['n']}:{t['own']}={t['cost'][1]:.0f}{'' if max(t['rel']) > -36 else ' (faint)'}" for t in parts))
print("floor", [r1(x) for x in FLOOR], "warn", warn, "z1", cyc["z1"]["avg"])
html = open("page_c.html").read()
js = open("page.js").read()
b64 = lambda f: base64.b64encode(open("build/" + f, "rb").read()).decode()
dial = "{" + open("build/dial.txt").read().strip() + "}"
for a, b in (("@@DATA@@", json.dumps(H, ensure_ascii=False, separators=(",", ":"))), ("@@DIAL@@", dial), ("@@REACH@@", "{" + ",".join(f"{i}:[{chr(44).join(map(str, r))}]" for i, r in sorted(REACH.items())) + "}"), ("@@CORE@@", open("core.js").read()), ("@@WASML@@", b64("l.wasm")), ("@@WASMQ@@", b64("q.wasm"))):
    assert js.count(a) == 1, a
    js = js.replace(a, b)
for a, b in (("@@CSS@@", open("page_css.txt").read()), ("@@JS@@", js)):
    assert html.count(a) == 1, a
    html = html.replace(a, b)
open("build/side-c.html", "w").write(html)
print(len(html), "bytes")

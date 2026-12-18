#!/usr/bin/env python3
"""Living LFO score checks: the eleven checks of the score review (living-lfo-score-review.md),
run on ll_render -score runs (the score sheet's data), harbor by harbor.

usage: score_checks.py RUN.ndjson ...   (runs named hHH_sS_tT.ndjson)

Lengths are in sixteenths of the bar (a bar is sixteen, whatever the harbor's grid). A note's
length is what was asked of the synth, cut at the next note of its part where the part is one
instrument (melody, answer, bass, comping). Grace notes (the engine's, 50 ms) are counted apart."""
import os
import statistics
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from score_sheet import HNAME, Run, nname  # noqa: E402

FLOOR = {1: ("tenor sax", 46, 65), 9: ("tenor sax", 46, 65), 12: ("muted trumpet", 53, 69)}
NOIR = {1, 9, 12}          # noir / doom: checks 2 and 10 apply
MONO = "mabc"


def chord_pcs(c):
    """The chord's tones (root, third, fifth, seventh) as pitch classes, its root, dominant."""
    if c.get("gch"):
        root = (c["key"] + c["root"]) % 12
        iv = c["iv"][:c["cn"]]
    else:
        t = c["tones"]
        root = t[0] % 12
        iv = [0, t[2] - t[0], t[4] - t[0]] + ([t[6] - t[0]] if c["sev"] else [])
    pcs = {(root + x) % 12 for x in iv}
    rel = {x % 12 for x in iv}
    dom = 4 in rel and 10 in rel
    return pcs, root, dom, rel


class Sixteenths:
    def __init__(self, run):
        self.r = run

    def at(self, t):
        b = self.r._bis.bisect_right(self.r.bt, t) - 1
        b = max(0, min(len(self.r.bars) - 1, b))
        return self.r.bars[b]["dur"] / 16.0


def chord_at(C, ct, t, bis):
    # (a chord's record can follow the notes struck on it by a few milliseconds)
    i = bis.bisect_right(ct, t + 0.03) - 1
    return C[i] if i >= 0 else None


def analyse(run):
    bis = run._bis
    C = run.C
    ct = [c["t"] for c in C]
    s16 = Sixteenths(run)
    lanes = defaultdict(list)
    grace = 0
    for n in run.N:
        if n["p"] == "m" and n["len"] <= 0.06:
            grace += 1
            continue
        lanes[n["p"] if n["p"] in MONO else "%s%d" % (n["p"], n["v"])].append(n)
    for k, L in lanes.items():
        L.sort(key=lambda n: n["t"])
        if k[0] in MONO:
            starts = sorted({n["t"] for n in L})
            for n in L:
                j = bis.bisect_right(starts, n["t"] + 1e-3)
                n["eff"] = min(n["len"], starts[j] - n["t"]) if j < len(starts) else n["len"]
        else:
            for n in L:
                n["eff"] = n["len"]
    # chord changes: where the chord's tones or root move
    changes = []
    prev = None
    for c in C:
        key = (tuple(sorted(chord_pcs(c)[0])), chord_pcs(c)[1])
        if key != prev:
            changes.append(c["t"])
        prev = key
    res = {}
    # 1 / 3: the progressions and keys heard
    res["progs"] = sorted({c["prog"] for c in C if c["prog"]})
    res["keys"] = sorted({nname(c["key"])[:-1] for c in C})
    # 2: plain major triads
    plain = set()
    for c in C:
        pcs, root, dom, rel = chord_pcs(c)
        if len(rel) == 3 and rel == {0, 4, 7} and (not c.get("gch") or c.get("col", 0) == 0):
            plain.add(nname(root + 60)[:-1])
    res["plain"] = sorted(plain)
    # 4 / 5 / 6: the lead's range, its floor over the bass, one note at a time
    M = lanes.get("m", [])
    A = lanes.get("a", [])
    B = lanes.get("b", [])
    res["lead"] = (min(n["m"] for n in M), max(n["m"] for n in M)) if M else None
    res["ans"] = (min(n["m"] for n in A), max(n["m"] for n in A)) if A else None
    bstart = [n["t"] for n in B]
    v5 = 0
    for n in M:
        i = bis.bisect_right(bstart, n["t"] + 1e-3) - 1
        if i >= 0 and B[i]["t"] + B[i]["eff"] > n["t"] and n["m"] < B[i]["m"] + 10:
            v5 += 1
    res["floor_bad"] = v5
    ans_low = 0
    for n in A:
        i = bis.bisect_right(bstart, n["t"] + 1e-3) - 1
        if i >= 0 and B[i]["t"] + B[i]["eff"] > n["t"] and n["m"] <= B[i]["m"]:
            ans_low += 1
    res["ans_below_bass"] = ans_low
    poly = 0
    for L in (M, A):
        for a, b in zip(L, L[1:]):
            if b["t"] - a["t"] < 0.02 and int(round(a["m"])) != int(round(b["m"])):
                poly += 1
    res["poly"] = poly
    res["grace"] = grace
    # 7: bass notes outside the chord: short, in the last eighth before a change
    bad7, out7 = 0, 0
    for n in B:
        c = chord_at(C, ct, n["t"], bis)
        if not c:
            continue
        pcs = chord_pcs(c)[0]
        if int(round(n["m"])) % 12 in pcs:
            continue
        out7 += 1
        q = s16.at(n["t"])
        j = bis.bisect_right(changes, n["t"] + 1e-3)
        nxt = changes[j] if j < len(changes) else 1e9
        if n["eff"] > 2.2 * q or nxt - n["t"] > 2.2 * q:
            bad7 += 1
    res["bass_out"] = (bad7, out7)
    # 8: a note a semitone above a chord tone (not a dominant's b9), 4 sixteenths or longer
    bad8 = defaultdict(int)
    for k, L in lanes.items():
        for n in L:
            c = chord_at(C, ct, n["t"], bis)
            if not c:
                continue
            pcs, root, dom, rel = chord_pcs(c)
            p = int(round(n["m"])) % 12
            if p in pcs or (p - 1) % 12 not in pcs:
                continue
            if dom and p == (root + 1) % 12:
                continue
            if n["eff"] >= 4 * s16.at(n["t"]) - 1e-3:
                bad8[k] += 1
    res["sour"] = dict(bad8)
    # 9: bars of the bass that are eight (or more) roots
    pulse, nb = 0, 0
    for b in run.bars:
        ns = b["rows"].get("b", [])
        if not ns or not b["start_chord"]:
            continue
        nb += 1
        root = chord_pcs(b["start_chord"])[1]
        if len(ns) >= 8 and all(int(round(n["m"])) % 12 == root for n in ns):
            pulse += 1
    res["pulse"] = (pulse, nb)
    # 10: the melody's median length
    res["mel_med"] = statistics.median(n["eff"] / s16.at(n["t"]) for n in M) if M else None
    # (written: to the next note of the melody, no longer than the note as asked over the
    # writer's legato, 0.95)
    wr = []
    for a, b in zip(M, M[1:] + [None]):
        w = a["len"] / 0.95
        if b is not None:
            w = min(w, b["t"] - a["t"])
        wr.append(w / s16.at(a["t"]))
    res["mel_wmed"] = statistics.median(wr) if wr else None
    res["mel_per_bar"] = len(M) / max(1, len(run.bars))
    # 11: a bass note on every chord change's downbeat
    miss = 0
    for t in changes[1:]:
        q = s16.at(t)
        i = bis.bisect_left(bstart, t - 0.6 * q)
        if not (i < len(bstart) and bstart[i] <= t + 1.1 * q):
            miss += 1
    res["change_nobass"] = (miss, max(0, len(changes) - 1))
    # rule 8: comping with the root in it; struck the same as the last
    groups = defaultdict(list)
    for n in lanes.get("c", []):
        groups[round(n["t"], 2)].append(int(round(n["m"])))
    withroot, same, last = 0, 0, None
    for t in sorted(groups):
        v = tuple(sorted(groups[t]))
        c = chord_at(C, ct, t, bis)
        if c and chord_pcs(c)[1] in {m % 12 for m in v}:
            withroot += 1
        if v == last:
            same += 1
        last = v
    res["comp"] = (withroot, same, len(groups))
    return res


def fmt_rng(r):
    return "%d-%d" % (round(r[0]), round(r[1])) if r else "-"


def report(h, runs):
    """The checks for one harbor's runs, as lines of text."""
    out = []
    p = out.append
    rs = sorted(runs, key=lambda r: (r.ts != 1, r.ts, r.seed))
    x1 = {r.seed: analyse(r) for r in rs if r.ts == 1}
    if 1 in x1 and 2 in x1:
        ok = x1[1]["progs"] == x1[2]["progs"]
        p("  1 same progressions seeds 1, 2: %s  (%s | %s)" % ("PASS" if ok else "FAIL",
          "; ".join(x1[1]["progs"]) or "scale chords", "; ".join(x1[2]["progs"]) or "scale chords"))
    for r in rs:
        a = analyse(r)
        f = FLOOR.get(h)
        p("  -- %s" % r.label())
        p("     2 plain major triads: %s" % (", ".join(a["plain"]) or "none") +
          ("" if h in NOIR else "  (not noir)"))
        p("     3 keys heard: %s" % ", ".join(a["keys"]))
        if a["lead"]:
            s = "     4 lead %s" % fmt_rng(a["lead"])
            if f:
                s += " (%s %d-%d): %s" % (f[0], f[1], f[2], "PASS" if a["lead"][0] >= f[1] and a["lead"][1] <= f[2] + 2 else "FAIL")
            p(s)
            p("     5 lead under bass + 10: %d" % a["floor_bad"])
            p("     6 two notes at once in lead/answer: %d (graces before notes: %d)" % (a["poly"], a["grace"]))
        if a["ans"]:
            p("       answer %s, at or under the bass: %d" % (fmt_rng(a["ans"]), a["ans_below_bass"]))
        p("     7 bass outside the chord, long or not into a change: %d of %d" % a["bass_out"])
        p("     8 semitone over a chord tone, >= 4/16: %s" % (", ".join("%s %d" % kv for kv in sorted(a["sour"].items())) or "none"))
        p("     9 bars of eight roots: %d of %d" % a["pulse"])
        if a["mel_med"] is not None:
            p("    10 melody median length %.1f/16 written, %.1f/16 sounding, %.2f notes a bar: %s" % (
                a["mel_wmed"], a["mel_med"], a["mel_per_bar"],
                ("PASS" if a["mel_wmed"] >= 4 - 0.05 else "FAIL") if h in NOIR else "(not noir)"))
        p("    11 chord changes with no bass: %d of %d" % a["change_nobass"])
        if a["comp"][2]:
            p("       comping: root in %d of %d, the same as the last %d" % (a["comp"][0], a["comp"][2], a["comp"][1]))
    return out


def main(paths):
    runs = defaultdict(list)
    for p in paths:
        r = Run(p)
        runs[r.h].append(r)
    for h in sorted(runs):
        print("== %s (%d%d%d%d)" % (HNAME.get(h, h), h >> 3 & 1, h >> 2 & 1, h >> 1 & 1, h & 1))
        print("\n".join(report(h, runs[h])))


if __name__ == "__main__":
    main(sys.argv[1:])

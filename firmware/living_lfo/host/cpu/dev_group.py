#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""dev_group.py OUTDIR: dev_cpu.py's cycles (per inline chain) summed by piece of the device build,
in per cent of the 64 MHz M4F, one column a scenario. Synth loop sections by their header line in
ll_synth.c's ls_core (update SEC when the loop moves)."""
import json, sys, re, collections, glob, os
D = sys.argv[1]
# ls_core's sections, by the line of their header comment
SEC = [(5337, "synth loop: per-sample bookkeeping (mutes, weave)"), (5355, "synth: drone / pad (oscillators, 2 SVF, tide saw sub)"),
       (5431, "synth: wind (noise, filters)"), (5458, "synth: rain flutter"), (5489, "synth: siren"),
       (5509, "synth: hammer"), (5523, "synth: crackles and hats"), (5578, "synth: notes (voices)"),
       (5841, "synth: stutter (lead+comp)"), (5883, "synth: kit"), (5890, "synth: lean hand-off (drive, lo-fi, leveler, glue)"),
       (6064, "?")]


def sec_of(line):
    g = SEC[0][1]
    for l, n in SEC:
        if line >= l:
            g = n
    return g


GLAG = [("rv_block", "Glag: reverb"), ("fdn4_tick", "Glag: reverb"), ("space_block", "Glag: space (echo/reverb routing)"),
        ("tape_block", "Glag: tape echo"), ("kit_", "Glag: kit (drums)"), ("horn_render", "Glag: Lesnoto voices"),
        ("chan_render", "Glag: Lesnoto voices"), ("tb4", "Glag: Lesnoto voices"), ("voice", "Glag: Lesnoto voices"),
        ("comp", "Glag: output (compressor, clip, half-band)"), ("hb", "Glag: output (compressor, clip, half-band)")]


def group(chain):
    fr = []
    for part in chain.split(" < "):
        f, _, w = part.partition("@")
        fn_, _, ln = w.partition(":")
        fr.append((f.split(".")[0], fn_, int(ln) if ln.isdigit() else 0))
    names = [f for f, _, _ in fr]
    for f, file, ln in fr:                     # (outermost meaningful container last; check the core first)
        if f == "ls_core":
            g = sec_of(ln)
            if g.startswith("synth: notes"):
                if any(n.startswith("gv_") for n in names):
                    return "synth: notes, Glag-style voices (music box, flute, ribbon...)"
                return "synth: notes, classic voices (osc, filter, env)"
            return g
    inner, file, ln = fr[0]
    files = [x[1] for x in fr]
    if "drums" in names:
        return "synth: kit"
    if "post_dry" in names or "lean_post" in names:
        return "synth: lean hand-off (drive, lo-fi, leveler, glue)"
    if "lean_feed" in names:
        return "lean: 48 to 24 kHz into Glag"
    if "control" in names and "ll_synth.c" in files:
        return "synth: control (every ms)"
    if "ls_control" in names:
        return "synth: ls_control (every 10 ms)"
    if "ls_event" in names or "note_on" in names:
        return "synth: events, note starts"
    if "ll_glag.c" in files:
        if "pre" in names or "to16" in names:
            return "0001: stutter ring"
        return "0001: glue (steer, gain)"
    if file.startswith("ieee754") or inner.startswith("__aeabi"):
        return "double-precision math (library)"
    if any(f.startswith("glag") for f in files):
        for f, _, _ in fr:
            for key, gname in GLAG:
                if f.startswith(key):
                    return gname
        if "gl_render" in names and inner == "gl_render":
            return "Glag: render mix"
        return "Glag: other (%s)" % inner
    if "living_lfo.c" in files or "ll_tick" in names:
        return "engine: living_lfo.c (tick)"
    if inner.startswith("mem"):
        return "memset/memcpy"
    return "other (%s@%s)" % (inner, file)


res = {}
for p in sorted(glob.glob(D + "/[hx]*.json")):
    d = json.load(open(p))
    g = collections.Counter()
    for ch, c in d["by_chain"].items():
        g[group(ch)] += c / d["ticks"] / 6400.0   # (percent of 64 MHz per 10 ms)
    res[os.path.basename(p)[:-5]] = {"avg": d["avg"] / 6400.0, "worst": d["worst"] / 6400.0, "stack": d["stack"], "g": g}
json.dump({k: {"avg": v["avg"], "worst": v["worst"], "stack": v["stack"], "g": dict(v["g"])} for k, v in res.items()},
          open(D + "/grouped.json", "w"), indent=1)
allg = collections.Counter()
for v in res.values():
    for k, c in v["g"].items():
        allg[k] = max(allg[k], c)
names = [k for k, _ in allg.most_common()]
cols = sorted(res, key=lambda k: (k[0], int(re.sub(r"\D", "", k))))
print("%-62s %s" % ("piece  (% of the 64 MHz CPU)", " ".join("%6s" % c for c in cols)))
for n in names:
    print("%-62s %s" % (n[:62], " ".join("%6.1f" % res[c]["g"].get(n, 0) for c in cols)))
print("%-62s %s" % ("TOTAL avg", " ".join("%6.1f" % res[c]["avg"] for c in cols)))
print("%-62s %s" % ("worst 10 ms", " ".join("%6.1f" % res[c]["worst"] for c in cols)))
print("%-62s %s" % ("stack B", " ".join("%6d" % res[c]["stack"] for c in cols)))

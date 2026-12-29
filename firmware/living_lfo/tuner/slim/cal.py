#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""slim/cal.py [check] [harbors]: each other echo, room, chorus and distortion as loud as v23's own in its harbor, and what loses its drive or its glue as loud as
with it -> slim/lt_cal.h. Without drive, tape and glue all is linear: so an effect's own sound is the output with it less the output without. check: how far off now"""
import json, os, re, subprocess, sys
for v in ("OMP_NUM_THREADS", "OPENBLAS_NUM_THREADS"): os.environ[v] = "1"
import numpy as np
from scipy.signal import welch
from concurrent.futures import ThreadPoolExecutor
D = os.path.dirname(os.path.abspath(__file__)); P = D + "/../build/cal"; CHECK = "check" in sys.argv; S = 24
H = [int(x) for x in sys.argv[-1].split(",")] if sys.argv[-1][0].isdigit() else [h for h in range(16) if h != 1]
K = lambda f: 10 * np.log10(np.maximum(1e-9, (f / 60) ** 4 / (1 + (f / 60) ** 4))) + 4 / (1 + (1500 / np.maximum(f, 1)) ** 4)
def run(h, *k): return np.frombuffer(subprocess.run([P, str(h), str(S), *map(str, k)], stdout=subprocess.PIPE, check=True).stdout, np.float32).reshape(-1, 2)[48000 * 3:].astype(float)
def lv(x):
    f, X = welch(x, 48000, nperseg=4096, axis=0); return 10 * np.log10((X.sum(1) * 10 ** (K(f) / 10)).sum() * f[1] + 1e-14)
def one(h):
    n = (9, 9, 9); no_e, no_r, no_c = run(h, 0, 9, 0, *n), run(h, 0, 0, 9, *n), run(h, 8, 0, 0, *n); own = run(h, 0, 0, 0, *n); r = {}
    e, v, c = lv(own - no_e), lv(own - no_r), lv(own - no_c); r["wet"] = [lv(own), e, v, c]
    r["E"] = [e - lv(run(h, 0, k, 0, *n) - no_e) if e > -95 else 0 for k in (1, 2)]
    r["V"] = [v - lv(run(h, 0, 0, k, *n) - no_r) if v > -95 else 0 for k in (1, 2, 3, 4, 5)]
    r["C"] = [c - lv(run(h, k, 0, 0, *n) - no_c) if c > -95 else 0 for k in (1, 2)]
    g = lv(run(h, 0, 0, 0, 9, 0, 9)); r["G"] = [g - lv(run(h, 0, 0, 0, 9, k, 9)) for k in (1, 9, 2, 3, 4, 5)]
    a = lv(run(h, 0, 0, 0, 0, 0, 0)); r["L"] = [a - lv(run(h, 0, 0, 0, 0, 0, k)) for k in (1, 9)]; r["T"] = [a - lv(run(h, 0, 0, 0, k, 0, 0)) for k in (1, 9)]; r["A"] = a - lv(own)
    return h, r
with ThreadPoolExecutor(4) as ex: R = dict(ex.map(one, H))
for h, r in sorted(R.items()): print("%2d all %5.1f echo %6.1f room %6.1f chorus %6.1f | echo slim %+4.1f Glag's %+5.1f | room slim %+4.1f Hall %+5.1f Chamber %+5.1f Shimmer %+5.1f Bloom %+5.1f | chorus slim %+4.1f Juno %+4.1f | drive slim %+4.1f none %+4.1f, %+4.1f %+4.1f %+4.1f %+4.1f | glue slim %+4.1f none %+5.1f | tape %+4.1f %+4.1f" % (h, *r["wet"], *r["E"], *r["V"], *r["C"], *r["G"], *r["L"], *r["T"]))
f = D + "/../build/cal.json"; old = json.load(open(f)) if os.path.exists(f) else {}
old.update({str(h): r for h, r in R.items()})
if not CHECK:
    json.dump(old, open(f, "w")); lin = lambda d: "%.3gf" % 10 ** (float(np.clip(d, -40, 24)) / 20)
    lin = lambda d: ("%.4g" % 10 ** (float(np.clip(d, -40, 24)) / 20)) + ("" if "." in "%.4g" % 10 ** (float(np.clip(d, -40, 24)) / 20) else ".0") + "f"
    get = lambda fn: "{" + ", ".join(lin(fn(old[str(h)])) if str(h) in old else "1.0f" for h in range(16)) + "}"
    o = ["/* made by slim/cal.py: what brings the other echoes, rooms and the rest to the loudness of v23's own, by harbor. Into Glag's echo (which goes past v23's drive and glue), */",
         f"static const float LT_KE[16] = {get(lambda r: r['E'][1] + r['A'])};", "/* its rooms (Hall, Chamber, Shimmer, Bloom), */",
         "static const float LT_KV[4][16] = {" + ",\n	".join(get(lambda r, k=k: r["V"][k] + r["A"]) for k in range(1, 5)) + "};", "/* its chorus; without the glue; without drive and lo-fi, or with one of its distortions (Chebyshev, overdrive, fuzz, XOR) */",
         f"static const float LT_KC[16] = {get(lambda r: r['C'][1])};", f"static const float LT_KL[16] = {get(lambda r: r['L'][1])};", "static const float LT_KG[5][16] = {" + ",\n	".join(get(lambda r, k=k: r["G"][k]) for k in range(1, 6)) + "};", ""]
    open(D + "/lt_cal.h", "w").write("\n".join(o))

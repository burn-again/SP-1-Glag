#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""slim/cmp.py [harbors] [ts] [seconds]: each slim part beside v23's own, by itself: how loud, and by band; how it moves (50 ms levels)"""
import os, subprocess, sys
for v in ("OMP_NUM_THREADS", "OPENBLAS_NUM_THREADS"): os.environ[v] = "1"
import numpy as np
from scipy.signal import welch
from concurrent.futures import ThreadPoolExecutor
P = os.path.dirname(os.path.abspath(__file__)) + "/../build/cmp"
N = "pad low arp mel ans bass comp more kit hats wind siren hammer".split()
E = [30, 100, 250, 600, 1500, 3500, 6500, 11000]
LANE = os.environ.get('LANE', '-1'); ONLY = os.environ.get('ONLY', '-1')
def run(h, slim, ts, s): return np.frombuffer(subprocess.run([P, str(h), str(s), str(slim), str(ts), LANE, ONLY], stdout=subprocess.PIPE, check=True).stdout, np.float32).reshape(-1, 13)
K = lambda f: 10 * np.log10(np.maximum(1e-9, (f / 60) ** 4 / (1 + (f / 60) ** 4))) + 4 / (1 + (1500 / np.maximum(f, 1)) ** 4)
def one(h, ts, s):
    a, b = run(h, 0, ts, s), run(h, 1, ts, s); o = []
    for g in ([8] if LANE != '-1' else range(13)):
        x, y = a[:, g].astype(float), b[:, g].astype(float)
        if (x ** 2).mean() < 1e-12: continue
        f, X = welch(x, 24000, nperseg=4096); _, Y = welch(y, 24000, nperseg=4096); w = 10 ** (K(f) / 10)
        lv = lambda Z: 10 * np.log10((Z * w).sum() * f[1] + 1e-20)
        B = [(10 * np.log10((X * w)[(f >= p) & (f < q)].sum() * f[1] + 1e-20), 10 * np.log10((Y * w)[(f >= p) & (f < q)].sum() * f[1] + 1e-20)) for p, q in zip(E, E[1:])]; top = max(p for p, _ in B)
        n = len(x) // 1200; ex, ey = [np.sqrt((z[:n * 1200].reshape(n, 1200) ** 2).mean(1)) for z in (x, y)]; k = ex > ex.max() * 0.03; d = 20 * np.log10(np.maximum(ey[k], 1e-9) / ex[k])
        c = np.corrcoef(x, y)[0, 1]
        o.append("%2d %-5s %6.1f dB  %+5.1f | " % (h, N[g][:5], lv(X), lv(Y) - lv(X)) + " ".join(("%+5.1f" % (q - p)) if p > top - 30 else ("  .  " if q < top - 30 else "%+4.0f!" % (q - p)) for p, q in B) + " | moves %4.1f  worst %+5.1f %+5.1f  same %.2f  peak %.2f/%.2f" % (np.sqrt(np.average(d ** 2, weights=ex[k] ** 2)), np.percentile(d, 1), np.percentile(d, 99), c, abs(y).max(), abs(x).max()))
    return o
if __name__ == "__main__":
    if sys.argv[1:2] == ["trim"]:                            # how much louder each should be: from three speeds -> trim.json, for make.py
        import json
        f = os.path.dirname(P) + "/../slim/trim.json"; T = json.load(open(f)) if os.path.exists(f) else {}; D = {}
        def lv(a):
            h, ts = a; x, y = run(h, 0, ts, 40), run(h, 1, ts, 40)
            for g in range(1, 8):
                f, X = welch(x[:, g].astype(float), 24000, nperseg=4096); w = 10 ** (K(f) / 10); X = (X * w).sum(); Y = (welch(y[:, g].astype(float), 24000, nperseg=4096)[1] * w).sum()
                if X > 1e-9: D.setdefault((h, g), []).append(10 * np.log10(Y / X))
        with ThreadPoolExecutor(4) as ex: list(ex.map(lv, [(h, t) for h in range(16) if h != 1 for t in (1, 0.25, 4)]))
        for (h, g), d in sorted(D.items()):
            m = float(np.median(d)) * 0.5 + float(np.mean(d)) * 0.5; k = f"{h},{g}"
            if abs(m) > 0.25 or k in T: T[k] = round(T.get(k, 0) - m, 2); print(k, N[g], [round(x, 1) for x in d], "->", T[k])
        json.dump(T, open(f, "w")); sys.exit()
    H = [int(x) for x in sys.argv[1].split(",")] if len(sys.argv) > 1 and sys.argv[1] != "all" else [0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15]; ts = float(sys.argv[2]) if len(sys.argv) > 2 else 1; s = int(sys.argv[3]) if len(sys.argv) > 3 else 40
    print("         v23's    slim   | " + " ".join("%5d" % e for e in E[:-1]))
    with ThreadPoolExecutor(4) as ex:
        for o in ex.map(lambda h: one(h, ts, s), H): print("\n".join(o), flush=True)

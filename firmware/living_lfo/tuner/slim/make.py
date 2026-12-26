#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""slim/make.py: slim copies of v23's own instruments, one for each part of each harbor, from its notes (cap.c): for up to three ranges of notes, six single cycles.
Which of them sounds goes by whatever its colour goes by there: how far its filter is open, what is left of its strike, or how long it has sounded. The cycles are
those whose blend comes nearest to all of the part's notes at once (least squares, harmonics and their phases). -> slim/lt_tab.h, and how near each comes"""
import glob, json, os, sys
for v in ("OMP_NUM_THREADS", "OPENBLAS_NUM_THREADS"): os.environ[v] = "1"
import numpy as np
from concurrent.futures import ProcessPoolExecutor
os.chdir(os.path.dirname(os.path.abspath(__file__)))
CAP = sys.argv[1]
SR, NF = 24000.0, 6
N = "pad low arp mel ans bass comp more kit hats wind siren hammer".split()
T = ["sine", "tri", "saw", "sqr", "EP", "vibes", "bell", "upright", "sax", "brass", "cello"]
TRIM = json.load(open("trim.json")) if os.path.exists("trim.json") else {}      # (cmp.py trim: evened out, played)
AX = ["time", "filter", "strike"]
hz = lambda m: 440.0 * 2.0 ** ((m - 69.0) / 12.0)
def read(f):
    if os.path.getsize(f) < 64: return
    b = np.memmap(f, np.float32, "r"); i = 0
    while i + 8 <= len(b):
        h = b[i:i + 8]; n = int(h[5]); m = n // 24 + 1; i += 8
        yield dict(g=int(h[1]) & 31, who=int(h[1]) >> 5, midi=float(h[2]), hp=float(h[7]) > 0.5, amp=float(h[3]), len=float(h[4]), y=b[i:i + n], q=b[i + n:i + 2 * n], c=b[i + 2 * n:i + 2 * n + 3 * m].reshape(m, 3)); i += 2 * n + 3 * m
def study(x):
    """its harmonics at some thirty places, against its own phase: (time, filter, strike), how loud it is there, the harmonics"""
    y, q, n = x["y"], x["q"], len(x["y"]); f0 = hz(x["midi"]); p = SR / f0; half = max(1.5 * p, 30.0); K = int(min(48, 11500.0 / f0))
    at = np.unique(np.concatenate([np.arange(half, min(n - half, 0.1 * SR), max(p, 96)), np.geomspace(0.1 * SR, max(0.1 * SR + 1, n - half), 24)]).astype(int)); at = at[(at >= half) & (at + half < n)]
    if not len(at) or K < 1: return None
    o = []
    for a in at:
        s = slice(int(a - half), int(a + half)); w = np.hanning(s.stop - s.start + 2)[1:-1]; w /= w.sum(); c = x["c"][min(len(x["c"]) - 1, a // 24)]
        z = 2.0 * (np.exp(-2j * np.pi * np.outer(np.arange(1, K + 1), q[s])) @ (w * y[s])); o.append(((np.log2((a + 24) / SR), c[0], c[1]), c[2] ** 2 * x["amp"] ** 2, z, np.sum(w * y[s] ** 2) * 2))
    # (a place counts for as long as it lasts)
    dt = np.gradient(at / SR) if len(at) > 1 else np.array([0.02])
    return x["midi"], np.array([a[0] for a in o]), np.array([a[1] for a in o]) * dt + 1e-12, np.array([a[2] for a in o]), np.array([a[3] for a in o])
def fit(X, W, Z, b0, b1):
    p = np.clip((X - b0) / max(b1 - b0, 1e-6) * (NF - 1), 0, NF - 1); f = np.minimum(p.astype(int), NF - 2); u = p - f
    B = np.zeros((len(X), NF)); B[np.arange(len(X)), f] = 1 - u; B[np.arange(len(X)), f + 1] += u
    w = np.sqrt(W)[:, None]; reg = 1e-3 * np.sqrt(W.sum() / NF)
    # (where nothing is ever heard: as next door)
    D = np.zeros((NF - 1, NF)); D[np.arange(NF - 1), np.arange(NF - 1)] = -reg; D[np.arange(NF - 1), np.arange(1, NF)] = reg
    A = np.linalg.lstsq(np.vstack([B * w, D]), np.vstack([Z * w, np.zeros((NF - 1, Z.shape[1]))]), rcond=None)[0]
    return A, B @ A
def one(a):
    """(where the harbor turns its filter from low-pass to high-pass and back: one of each, if that comes much nearer)"""
    h, g, who, L = a; r = [fits((h, g, who, L), 0)]; P = [x for x in L if not x["hp"]], [x for x in L if x["hp"]]
    if min(map(len, P)) >= 6 and r[0] and r[0]["err"] > 0.01 * r[0]["tot"]:
        t = [fits((h, g, who, p), i + 1) for i, p in enumerate(P)]
        if all(t) and sum(x["err"] for x in t) / sum(x["tot"] for x in t) < 0.6 * r[0]["err"] / r[0]["tot"]: return t
    return r
def fits(a, mode):
    h, g, who, L = a; S = [s for s in map(study, L) if s is not None]
    if not S: return None
    mid = np.array([s[0] for s in S]); lo, hi = mid.min(), mid.max(); R = hi - lo; nz = 1 if R <= 10 else 2 if R <= 21 else 3; edge = [lo + R * (i + 1) / nz for i in range(nz - 1)]
    best = None
    for ax in range(3):
        X = np.concatenate([s[1][:, ax] for s in S]); W = np.concatenate([s[2] for s in S]); i = np.argsort(X); c = np.cumsum(W[i]) / W.sum()
        b0, b1 = X[i][np.searchsorted(c, 0.004)], X[i][min(len(i) - 1, np.searchsorted(c, 0.996))]
        if ax and b1 - b0 < 0.02: continue
        b1 = max(b1, b0 + 0.05); zs = []; err = tot = 0.0; bands = np.zeros((2, 6))
        for iz in range(nz):
            Q = [s for s in S if sum(s[0] > e for e in edge) == iz] or [min(S, key=lambda s: abs(s[0] - (lo + R * (iz + 0.5) / nz)))]
            top = max(s[0] for s in Q); K = max(1, int(min(48, 11500.0 / hz(top + 0.5)))); pad = lambda z: np.pad(z[:, :K], ((0, 0), (0, max(0, K - z.shape[1]))))
            Z = np.concatenate([pad(s[3]) for s in Q]); x = np.concatenate([s[1][:, ax] for s in Q]); w = np.concatenate([s[2] for s in Q]); A, Y = fit(x, w, Z, b0, b1)
            # (as loud as the notes, where their phases do not agree)
            l = np.sqrt(np.sum(w[:, None] * np.abs(Z) ** 2) / np.sum(w[:, None] * np.abs(Y) ** 2)); A, Y = A * l, Y * l
            err += np.sum(w[:, None] * (np.abs(Z) - np.abs(Y)) ** 2); tot += np.sum(w[:, None] * np.abs(Z) ** 2)
            # (as many as are heard: 66 dB under the loudest)
            m = np.abs(A).max(0); k = np.nonzero(m > m.max() * 5e-4)[0]; zs.append(A[:, :(k[-1] + 1) if len(k) else 1])
        lost = 1 - sum(np.sum(s[2] * np.sum(np.abs(s[3]) ** 2, 1)) for s in S) / max(1e-12, sum(np.sum(s[2] * s[4]) for s in S))
        if best is None or err < (0.8 if best["ax"] == 0 else 0.97) * best["err"]: best = dict(mode=mode, h=h, g=g, who=who, n=len(S), ax=ax, b0=b0, b1=b1, edge=edge, z=zs, err=err, tot=tot, lost=lost)
    return best
def harbor(h):
    sets = {}
    for f in sorted(glob.glob(f"{CAP}/h{h}_*.raw")):
        for x in read(f): sets.setdefault((x["g"], x["who"]), []).append(x)
    O = []; rng = np.random.default_rng(h)
    for (g, w), L in sorted(sets.items()):
        if len(L) < 3: continue
        # some of every pitch
        by = {}
        for i in rng.permutation(len(L)): by.setdefault(round(L[i]["midi"]), []).append(L[i])
        P = []; k = 0
        while len(P) < 90 and any(len(v) > k for v in by.values()): P += [v[k] for v in by.values() if len(v) > k]; k += 1
        O.append((h, g, w, P[:110]))
    return [r for l in map(one, O) for r in l if r]
if __name__ == "__main__":
    with ProcessPoolExecutor(4) as ex: R = [r for rs in ex.map(harbor, [int(x) for x in sys.argv[2:]] or [15, 14, 4, 13, 9, 12, 11, 8, 7, 5, 6, 3, 10, 0]) for r in rs]
    R.sort(key=lambda r: (r["h"], r["g"], -r["n"])); rows, at, ks, tb = [], [], [], bytearray()
    for r in R:
        e = [*(r["edge"] + [999.0, 999.0])[:2]]; rows.append("	{%d, %d, %d, %d, %d, %d, %d, %.4gf, %.5gf, {%.2ff, %.2ff}}," % (r["h"], r["g"], r["who"], len(r["z"]), len(at), r["ax"], r["mode"], r["b0"], (NF - 1) / (r["b1"] - r["b0"]), *e))
        for A in r["z"]:
            A = A * 10 ** (TRIM.get("%d,%d" % (r["h"], r["g"]), 0) / 20)
            at.append(len(tb)); ks.append(A.shape[1])
            for f in range(NF):
                a = np.abs(A[f]); tb += bytes(int(np.clip(round((12 - 20 * np.log10(max(x, 1e-9))) * 2), 0, 255)) for x in a); tb += bytes(int(round((np.angle(x) / (2 * np.pi)) * 256)) & 255 for x in A[f])
        print("%2d %-5s %-10s n %-3d zones %d (%s harmonics) by its %-6s %6.2f..%6.2f  off by %5.1f dB, not harmonic %5.1f dB" % (r["h"], N[r["g"]], T[r["who"]] + ["", " lp", " hp"][r["mode"]], r["n"], len(r["z"]), ",".join(str(A.shape[1]) for A in r["z"]), AX[r["ax"]], r["b0"], r["b1"], 10 * np.log10(r["err"] / r["tot"] + 1e-9), 10 * np.log10(max(r["lost"], 1e-6))))
    o = ["/* made by slim/make.py from v23's own notes: for each part of each harbor its cycles' harmonics. h, g, who: harbor, part, v23's timbre; nz ranges of notes from z",
         " * on, e where one ends; hp: 1 for when v23's filter there is a low-pass, 2 a high-pass, 0 either way; which cycle: by ax (0 log2 of the seconds, 1 octaves its filter is over the note, 2 what is left of its strike), (x - b0) * b1.",
         " * LT_TB: for each range from LT_ZAT on, LT_FR times: LT_ZK levels (half dB under +12) and as many angles (256ths of a turn, as cosines) */",
         f"#define LT_FR {NF}", "static const struct { uint8_t h, g, who, nz; uint16_t z; uint8_t ax, hp; float b0, b1, e[2]; } LT_IN[] = {", *rows, "};", f"#define LT_INN {len(rows)}",
         "static const uint32_t LT_ZAT[] = {" + ", ".join(map(str, at)) + "};", "static const uint8_t LT_ZK[] = {" + ", ".join(map(str, ks)) + "};", "static const uint8_t LT_TB[] = {"]
    for i in range(0, len(tb), 40): o.append("	" + ", ".join(map(str, tb[i:i + 40])) + ",")
    open("lt_tab.h", "w").write("\n".join(o + ["};", ""])); print(len(rows), "instruments,", len(at), "ranges,", len(tb), "bytes")

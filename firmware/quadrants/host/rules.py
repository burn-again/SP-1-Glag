#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Are the notes side C makes up The Living LFO's? rules.py RULES REF H SEED SECONDS: what host/rules.c prints of a piece, against what v23 itself played from
# that seed (recipes/host.c on the tuner's branch, in REF/H_SEED.txt) put through the same dials: key, velocity, length, drum
import json, os, subprocess, sys
D = os.path.dirname(os.path.abspath(__file__)) + "/../sidec/"
rules, ref, h, seed, secs = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), int(sys.argv[5])
src = open(D + "pack.py").read().replace("\nmain()", "").replace("os.path.abspath(__file__)", repr(D + "pack.py"))
exec(src)
TOPS = "--tops" in sys.argv
code = format(h, "04b")
P = piece(code)
T, owner, on, K = P["T"], P["owner"], P["on"], P["kit"]
own = lambda g: 1.0 if owner(g) == g else T[g][GAIN]
shared = lambda g: any(k != g and owner(k) == g for k in range(13))
def key(g, midi):
    q = owner(g)
    n = int(midi + .5) + 12 * int(T[g][OCT]) + (12 * int(T[q][OCT]) if q != g else 0)
    while n > 108: n -= 12
    while n < 22: n += 12
    return n
def vel(g, raw): return min(1.0, max(.03, raw * own(g))) if shared(owner(g)) else min(1.0, max(.04, raw))
want = []
E = [l.split() for l in open("%s/%d_%d.txt" % (ref, h, seed)) if l[:2] in ("E ", "P ")]
for l in E:
    t = float(l[1])
    if t > secs: break
    if l[0] == "P":
        q = owner(PAD)
        if on(PAD) and on(q) and T[q][INST] < KIT:
            n = int(T[PAD][POLY]) or 8
            n = n if n < 5 else 4 if T[q][INST] < AIR else 3
            want.append((t, "C", P["who"][q], int(127 * vel(PAD, .7)), *[key(PAD, float(x)) for x in l[3:3 + n] if float(x) > 0]))
        continue
    kind, g, a, b, c, wait = int(l[2]), int(l[3]), float(l[4]), float(l[5]), float(l[6]), float(l[7])
    r = T[g][REF] or 1.0
    q = owner(g)
    if kind == 0 and on(g) and on(q) and T[q][INST] < KIT:
        least = 220 if int(T[q][INST]) in SLOW or T[q][INST] >= AIR and T[q][INST] != AIR + 6 else 60
        want.append((t + wait / 48000, "N", P["who"][q], key(g, a), int(127 * vel(g, .7 * b / r)), max(25, int(max(int(1000 * c), least) * 2 ** (2 * T[q][LEN])))))
    elif kind in (2, 3) and on(g) and K and q == K["part"]:
        d = int(a) % 9
        role, soft, ring, v = (ROLE[d], SOFT[d], LONG[d], .75 * b / r * (.7 if d == 5 else 1.0)) if kind == 2 else (1 if a == 1 else 2, int(a != 0), 0, .6 * b / r)
        v = min(1.0, max(.03, v * (own(g) if shared(q) else 1.0)))
        want.append((t, "D", (role + K["rot"]) % 3 | soft << 2 | ring << 3, round(4095 * v)))
    elif kind == 5 and T[HAMMER][INST] == COPY and on(HAMMER):
        want.append((t, "K", round(16 * a), round(4095 * min(1.0, b))))
got = []
q = subprocess.run([rules, str(h), "0", str(secs)], capture_output=True, text=True)
for l in q.stdout.split("\n"):
    a = l.split()
    if a and a[0] in "NCDK":
        x = tuple(map(int, a[1:]))
        got.append((x[0] / 1000, a[0], *(x[1:5] if a[0] == "N" else x[1:])))
want = [w for w in want if w[0] < secs - 1]
got = [w for w in got if w[0] < secs - 1]
near = lambda a, b: a[1] == b[1] and abs(a[0] - b[0]) <= .0101 and len(a) == len(b) and all(abs(x - y) <= m for x, y, m in zip(a[2:], b[2:], {"N": (0, 0, 2, 15), "D": (0, 60), "K": (2, 60)}.get(a[1], [0, 1] + [0] * 9)))
free, miss, late = list(got), [], 0
for w in want:
    i = next((i for i, x in enumerate(free[:60]) if near(w, x)), None)
    if i is None: miss.append(w)
    else:
        late = max(late, abs(free[i][0] - w[0]))
        free.pop(i)
print("%-10s %5d notes, chords and hits of v23's, %5d here; %d not found, %d too many; at most %.1f ms apart" % (G[code]["name"], len(want), len(got), len(miss), len(free), 1000 * late), "" if not miss else miss[:4], "" if not free else free[:4])
print("   ", q.stderr.strip())

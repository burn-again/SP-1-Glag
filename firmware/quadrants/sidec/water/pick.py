#!/usr/bin/env python3
"""The tour's forty places (WATER in ../../device/app/src/qd_water.h), from sweep.c's lines: by plan the 8 heaviest a side, then the 4 loudest and the 4
quietest against home, and the 4 furthest from it in sound; no harbor more than twice in a kind. A second file has place.c's lines of side C's homes with
the sliders at home: a piece's level goes up and down, so a place is held against its home at the same time. Aurora is left out: it begins in silence.
usage: pick.py SWEEP HOMES"""
import sys
lines = lambda f: [l.split() for l in open(f) if l[:2] in ("A ", "C ")]
of = lambda r, k: float(r[r.index(k) + 1])
home = {r[1]: of(r, "lev") for r in lines(sys.argv[2])}
WAY = {"A": [0, 1, 3, 2, 6, 7, 5, 4, 12, 13, 15, 14, 10, 11, 9, 8], "C": [0, 3, 2, 6, 5, 4, 12, 15, 10, 11, 9, 8]}      # (a slider at a time)
for side in "AC":
    X, got = [r for r in lines(sys.argv[1]) if r[0] == side and (side == "A" or r[1] != "7")], []
    lev = lambda r: of(r, "dlev") if side == "A" else of(r, "lev") - home[r[1]]
    far = lambda a, b: a[1] != b[1] or sum(abs(float(x) - float(y)) for x, y in zip(a[3:7], b[3:7])) >= 0.5
    for kind, key, n in (("heavy", lambda r: -of(r, "plan"), 8), ("loud", lambda r: -lev(r), 4), ("quiet", lev, 4), ("far", lambda r: -of(r, "novel"), 4)):
        mine = []
        for r in sorted(X, key=key):
            if len(mine) < n and sum(m[1] == r[1] for m in mine) < 2 and all(far(r, o) for o, _ in got):
                mine.append(r)
                got.append((r, kind))
    for r, kind in sorted(got, key=lambda t: WAY[side].index(int(t[0][1]))):
        print("\tP(%s, %d, %s),    /* %s */" % (r[1], side == "C", ", ".join(str(round(100 * float(x))) for x in r[3:7]), kind))

#!/usr/bin/env python3
"""lt_shed.py FILES: t/shed.c's runs as lt_shed.h (runs under a quarter of a second joined to the one before)"""
import sys
R, A = [], [[0] * 7 for _ in range(16)]
for l in (l for f in sys.argv[1:] for l in open(f)):
    h, k, *r = l.split()
    o = []
    for x in r:
        n, t = map(int, x.split(":"))
        if o and (t < 25 or o[-1][0] == n):
            o[-1][1] += t
        else:
            o.append([n, t])
    A[int(h)][int(k) + 3] = len(R)
    R += [(n << 13) | min(t, 8191) for n, t in o] + [0]
print("/* made by lt_shed.py: for each harbor and stop, how many layers the governor keeps silent (the top three bits) and for how many ticks; 0 ends one */")
print("static const uint16_t LT_SHED_AT[16][7] = {%s};" % ", ".join("{%s}" % ", ".join(map(str, a)) for a in A))
print("static const uint16_t LT_SHED[] = {%s};" % ", ".join(map(str, R)))

#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""reads what cost.sh wrote: average, highest block, per setting and place, in % of the 128,000 cycles a block has"""
import collections, glob, json, sys
R, F, Z, st = collections.defaultdict(list), collections.Counter(), {}, 0
for f in glob.glob(sys.argv[1] + '/c_*.json'):
    d = json.load(open(f)); st = max(st, d['stack'])
    for c, t, u in d['rows']:
        R[t].append(c / 1280)
    for n, c, z in d['fn']:
        F[n] += c; Z[n] = z
P = ['rocker -3', 'rocker -2', 'rocker -1', 'rocker 0', 'rocker +1', 'rocker +2', 'rocker +3', 'sliders up', 'sliders down', 'the way in']
for t in sorted(k for k in R if k):
    v = R[t]; print('%2d %-12s %s avg %5.1f  max %5.1f' % (t // 1000 + 1, P[t // 10 % 100 % 10], ['', 'mono  ', 'stereo'][t % 10], sum(v) / len(v), max(v)))
s = sum(F.values()); print('stack %d B' % st); a = 0
for n, c in F.most_common(34):
    a += Z[n]; print('  %-16s %5.1f%% of all, %5d B, %6d B so far' % (n, 100 * c / s, Z[n], a))

#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Makes app/src/ten.h, the settings this firmware plays, from codes of the page (LAB2|name|...|#rig:id=value,...), one a line.

A line may begin with "name;trim;": the name for the log and how much softer the setting plays (1 as it is). See ../README.md for the codes.
usage: ten.py codes.txt > app/src/ten.h"""
import re, sys
out, tab = [], []
for k, line in enumerate(l for l in open(sys.argv[1], encoding='utf-8').read().splitlines() if l.strip()):
    name, trim, code = line.split(';', 2) if line.count(';') >= 2 else (line.split('|')[1], '1', line)
    m = re.search(r'#(\d+):([-\d.=,]*)', code)
    sets = [p.split('=') for p in m[2].split(',') if p]
    assert all(0 <= int(i) < 343 for i, _ in sets) and '|without' not in code, 'not a setting this can play: ' + name
    f = lambda v: ('%.7g' % float(v)) + ('' if '.' in '%.7g' % float(v) or 'e' in '%.7g' % float(v) else '.0') + 'f'
    out.append('static const ten_set TEN_%d[] = {%s};' % (k, ', '.join('{%s, %s}' % (i, f(v)) for i, v in sets) or '{0, 0}'))
    rock = next((int(float(v)) for i, v in reversed(sets) if i == '125'), None)
    tab.append('{"%s", TEN_%d, %d, %s, %d, %s}' % (name.replace('"', "'"), k, len(sets), m[1], 0 if rock is None else rock, f(trim)))
print('/* made by ten.py */\n#ifndef TEN_H\n#define TEN_H\n#include <stdint.h>\ntypedef struct { uint16_t i; float v; } ten_set;')
print('typedef struct { const char *name; const ten_set *set; uint8_t n, rig; int8_t rock; float trim; } ten_t;')
print('\n'.join(out))
print('#define TEN_N %d\nstatic const ten_t TEN[TEN_N] = {\n\t%s};\n#endif' % (len(tab), ',\n\t'.join(tab)))

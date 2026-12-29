#!/usr/bin/env python3
"""How loud each part is by itself in its harbor on side A, for open.c's lift: writes ../loud.h. Run it in firmware/quadrants after a part or a level has
changed. It builds a copy of the engine in which one part can be heard alone, and plays 40 s of each at x1 (half a minute on four processors)."""
import math, os, re, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__)); Q = os.path.abspath(HERE + "/../.."); OUT = HERE + "/../loud.h"
MAIN = r'''
#include <stdio.h>
#include <stdlib.h>
#include "qd_core.h"
extern int solo;
int main(int c, char **v)
{
	static int16_t o[192];
	const int h = atoi(v[1]);
	double e = 0;
	solo = atoi(v[2]);
	qd_init(c > 3 ? atoi(v[3]) : 1);
	for (int j = 0; j < 4; j++)
		qd_fader(j, h >> (3 - j) & 1);
	qd_play(1);
	for (int t = 0; t < 45000; t += 2) {
		qd_render(o, 96, 1.0f);
		for (int i = 0; t >= 5000 && i < 192; i++)
			e += (double)o[i] * o[i];
	}
	printf("%g\n", e / 3840000.0 / 1073741824.0);
	return 0;
}
'''
if not os.path.exists(OUT):
    open(OUT, "w").write("static const int8_t LOUD_A[16][4] = {{0}};\n")
with tempfile.TemporaryDirectory() as T:
    shutil.copytree(Q, T + "/q/quadrants", ignore=shutil.ignore_patterns("web", "device", "tuner", "build")); shutil.copytree(Q + "/../living_lfo/glag", T + "/q/living_lfo/glag")
    D = T + "/q/quadrants/"; s = open(D + "harbor.c").read(); a = "(q ? 1.0f : 1.0f - 0.35f * sea.hard) * side.a;\n"; assert s.count(a) == 1
    open(D + "harbor.c", "w").write(s.replace(a, a[:-2] + " * (float)(solo >> q & 1);\n").replace("static void faders(void)", "int solo = 15;\nstatic void faders(void)"))
    open(D + "main.c", "w").write(MAIN)
    F = "gcc -std=gnu99 -O2 -w -ffp-contract=off -fno-math-errno -DQD_SIDEC -DQD_OPEN -I. -I../living_lfo/glag "
    C = [f for f in os.listdir(D) if f.endswith(".c") and f not in ("beyond.c", "descents.c", "side.c")]
    with ThreadPoolExecutor(4) as x:
        assert not any(x.map(lambda f: subprocess.run(F + f"-c {f} -o {f}.o", shell=True, cwd=D).returncode, C))
        subprocess.run(F + "*.o -lm -o loud", shell=True, cwd=D, check=True)
        J = [(h, q) for h in range(16) for q in (0, 1, 2, 4, 8, 15)]
        E = dict(zip(J, x.map(lambda j: sum(float(subprocess.run([D + "loud", str(j[0]), str(j[1]), str(s)], capture_output=True, text=True).stdout) for s in (1, 4)) / 2, J)))
db = lambda e: -99 if e < 1e-9 else round(10 * math.log10(e))
R = [[db(E[h, 1 << q] - E[h, 0]) for q in range(4)] for h in range(16)]
for h in range(16):
    print(format(h, "04b"), R[h], "all", db(E[h, 15]), "none", db(E[h, 0]))
open(OUT, "w").write("/* made by water/loud.py: not to be changed by hand. dB by harbor on side A and part: arps, percussion, texture, pad */\nstatic const int8_t LOUD_A[16][4] = {\n" +
    "".join("\t{%s},\n" % ", ".join(map(str, r)) for r in R) + "};\n")

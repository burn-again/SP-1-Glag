#!/usr/bin/env python3
"""How much louder or softer each way of side C has to be, for sidec_open.h: writes ../lift.h. Run it in firmware/quadrants after a piece, a trim (ways.h)
or a glue has changed. Each of five points of a slider's way, straight from home, for 26 s, left at three times, at a quarter of the volume so that nothing clips; the
level without the first 7 s, in which several change hands at once and which count for what has to go down (a minute on four processors). To 4 dB under home where it is quieter than that, but no more than 10 dB up and to 3 dB under full scale; down
where the peaks are over 1 dB under it."""
import math, os, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__)); Q = os.path.abspath(HERE + "/../.."); OUT = HERE + "/../lift.h"
MAIN = r'''
#include <stdio.h>
#include <stdlib.h>
#include "qd_core.h"
static double e; static int top, n;
static void run(int ms)
{
	static int16_t o[192];
	e = top = n = 0;
	for (int t = 0; t < ms; t += 2) {
		qd_render(o, 96, 0.25f);
		for (int i = 0; i < 192; i++, n++) {
			e += (double)o[i] * o[i];
			top = abs(o[i]) > top ? abs(o[i]) : top;
		}
	}
}
int main(int c, char **v)
{
	static const float AT[5] = {0.35f, 0.50f, 0.65f, 0.80f, 0.92f};
	const int h = atoi(v[1]), s = atoi(v[2]), up = h >> (3 - s) & 1, i = atoi(v[4]);
	(void)c;
	qd_init(atoi(v[3]));
	for (int j = 0; j < 4; j++)
		qd_fader(j, h >> (3 - j) & 1);
	qd_play(1);
	run(3000);
	qd_rock(3);
	while (!sidec.on)
		run(100);
	run(atoi(v[5]) * 1000);
	if (i < 5)
		qd_fader(s, up ? 1.0f - AT[i] : AT[i]);
	run(7000);
	const int first = top;
	run(19000);
	printf("%g %d %d", e / n, top, first > top ? first : top);
	return 0;
}
'''
SEEDS = (1, 4, 7); LEFT = {1: 30, 4: 6, 7: 18}      # (side C's pieces depend on the time far more than on the seed)
PIECES = [0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 15]
T5 = ", ".join(["0"] * 5)
def write(R):
    open(OUT, "w").write("/* made by water/lift.py: not to be changed by hand. Half dB, by home, slider and how far along its way it is: 0.35 0.50 0.65 0.80 0.92 */\n#define LIFTS 5\n" +
        "static const int8_t OW_LIFT[13][4][LIFTS] = {\n" + "".join("\t{%s},\n" % ", ".join("{%s}" % ", ".join(map(str, r)) for r in p) for p in R) + "};\n")
old = open(OUT).read() if os.path.exists(OUT) else None
write([[[0] * 5] * 4] * 13)
try:
    with tempfile.TemporaryDirectory() as T, ThreadPoolExecutor(4) as x:
        open(T + "/main.c", "w").write(MAIN)
        F = "gcc -std=gnu99 -O2 -w -ffp-contract=off -fno-math-errno -DQD_SIDEC -DQD_OPEN -I. -I../living_lfo/glag "
        C = [f for f in os.listdir(Q) if f.endswith(".c") and f not in ("beyond.c", "descents.c", "side.c")] + [T + "/main.c"]
        assert not any(x.map(lambda f: subprocess.run(F + f"-c {f} -o {T}/{os.path.basename(f)}.o", shell=True, cwd=Q).returncode, C))
        subprocess.run(F + f"{T}/*.o -lm -o {T}/lift", shell=True, cwd=Q, check=True)
        J = [(h, s, d, i) for h in PIECES for s in range(4) for d in SEEDS for i in range(5)] + [(h, 0, d, 5) for h in PIECES for d in SEEDS]
        E = dict(zip(J, x.map(lambda j: list(map(float, subprocess.run([T + "/lift", *map(str, j), str(LEFT[j[2]])], capture_output=True, text=True, check=True).stdout.split())), J)))
except BaseException:
    if old: open(OUT, "w").write(old)
    raise
R = []
for h in PIECES:
    R.append([])
    for s in range(4):
        r = []
        for i in range(5):
            m = [E[h, s, d, i] for d in SEEDS]
            lev = sum(10 * math.log10(x[0] / E[h, 0, d, 5][0] + 1e-9) for x, d in zip(m, SEEDS)) / 3;      # (against home at the same time)
            room, first = (-1.0 - 20 * math.log10(max(x[k] for x in m) * 4 / 32768 + 1e-9) for k in (1, 2))
            r.append(round(2 * (max(0.0, min(10.0, -4.0 - lev, room - 2.0)) if lev < -4.0 else min(0.0, first))))
        R[-1].append(r); print(format(h, "04b"), "F%d" % (s + 1), r)
write(R)

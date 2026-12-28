/* SPDX-License-Identifier: MIT
 * How loud each player of side C's crossings is on home's notes, alone, as home has it and as the next piece has it; and from that sidec/ways.h: how much
 * softer the next one is to be. Built with sidec.c inside it, in place of sidec.o, with QD_SIDEC and QD_OPEN (host/ways.sh).
 *   ways PIECE SLIDER   a line: both, then twelve numbers, halves of a dB */
#include "sidec.c"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define SECS 48
static double heard(int h, int i, int way, int next)    /* way -1: everybody */
{
	static int16_t b[192];
	double e = 0.0;
	int n = 0, on = 0;
	qd_init(1);
	for (int j = 0; j < 4; j++)
		qd_fader(j, h >> (3 - j) & 1 ? 1.0f : 0.0f);
	if (!vw.playing)
		qd_play(1);
	for (int t = 0; !on || t < on + 1000 * SECS; t += 2) {
		if (t == 1000)
			qd_rock(3);
		if (t > 60000 && !on)
			exit(1);
		if (sidec.on && !on) {
			on = t;
			W.v[i] = h >> (3 - i) & 1 ? 0.9f : 0.1f;
			qd_fader(i, W.v[i]);
		}
		qd_render(b, 96, 1.0f);
		if (!on || W.to == NO)
			continue;
		for (int a = 0; a < W.ways; a++)
			W.w[a].at = a == way && next ? -1.0f : 2.0f;
		if (way >= W.ways)
			return -99.0;
		if (way >= 0 && next && !((W.away >> way) & 1) && t > on + 1000)
			turn_(way);
		for (int s = 0; s < SEVEN + 3 && way >= 0; s++)
			W.share[s] = s == W.w[way].slot;
		for (int j = 0; j < 192 && t > on + 6000; j++, n++)
			e += (double)b[j] * b[j];
	}
	return 10.0 * log10(e / n / 1073741824.0 + 1e-10);
}
int main(int c, char **a)
{
	const int p = atoi(a[1]), i = atoi(a[2]), h = PIECE[p].h;
	(void)c;
	const double all = heard(h, i, -1, 0);
	printf("%d %d", p, i);
	for (int w = 0; w < WAYS; w++) {
		const double was = heard(h, i, w, 0), now = was > -98.0 ? heard(h, i, w, 1) : -99.0;
		const int in = W.to != NO && w < W.ways, new_ = in && W.w[w].h < 0, gone = in && W.w[w].d < 0;
		const double most = new_ ? all - 2.0 : was;
		const int off = now < -98.0 || gone || now <= most ? 0 : (int)ceil(2.0 * (now - most));
		if (getenv("SAY") && now > -98.0)
			fprintf(stderr, "%d F%d way %d part %d: %s%.1f, next %.1f, all %.1f: off %.1f\n", h, i + 1, w, W.w[w].part, new_ ? "new " : gone ? "goes " : "", was, now, all, 0.5 * off);
		printf(" %d", off);
	}
	printf("\n");
	return 0;
}

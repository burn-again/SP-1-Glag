/* SPDX-License-Identifier: MIT
 * A place between harbors played again on a computer, from its code in the test firmware's log.
 * usage: zone 'QZ1|0010A|f=...' OUT.wav [SECONDS]; prints who then plays, at once and at the end */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../quadrants.h"
static FILE *out;
static double e; static long n;
static void run(int ms, int keep)
{
	static int16_t b[192];
	for (int t = 0; t < ms; t += 2) {
		qd_render(b, 96, 1.0f);
		if (keep && out)
			fwrite(b, 1, sizeof b, out);
		for (int i = 0; keep && i < 192; i++, n++)
			e += (double)b[i] * b[i];
	}
}
static void say(const qd_zone *w, const char *when)
{
	printf("%s: %s%c f=%u,%u,%u,%u stop=%d key=%u at=%u,%u,%u,%u glue=%u,%u\n", when, (const char *[]){"0000", "0001", "0010", "0011", "0100", "0101", "0110", "0111", "1000", "1001", "1010", "1011", "1100", "1101", "1110", "1111"}[w->home & 15],
	       w->side ? 'C' : 'A', w->f[0], w->f[1], w->f[2], w->f[3], w->stop, w->side ? 99 : w->key, w->at[0], w->at[1], w->at[2], w->at[3], w->glue, w->glue2);
}
int main(int c, char **v)
{
	qd_zone z = {0}, w;
	char bits[5] = "", side = 0;
	unsigned f[4], a[4], p[8], key = 0, bpm, tenth, seed, prog = 0;
	int stop;
	const char *s = c > 1 ? strstr(v[1], "QZ1|") : 0, *more = s ? strstr(s, "|at=") : 0, *tune = s ? strstr(s, "|key=") : 0, *pace = s ? strstr(s, "|bpm=") : 0, *wave = s ? strstr(s, "|w=") : 0;
	if (!more || !wave || !tune || !pace || sscanf(s, "QZ1|%4[01]%c|f=%u,%u,%u,%u|stop=%d", bits, &side, f, f + 1, f + 2, f + 3, &stop) != 7 || sscanf(pace, "|bpm=%u.%u|seed=%x", &bpm, &tenth, &seed) != 3 ||
	    (side == 'A' && sscanf(tune, "|key=%u.%u", &key, &prog) != 2) ||
	    sscanf(more, "|at=%u,%u,%u,%u", a, a + 1, a + 2, a + 3) != 4 || sscanf(wave, "|w=%u,%u,%u,%u,%u,%u,%u,%u", p, p + 1, p + 2, p + 3, p + 4, p + 5, p + 6, p + 7) != 8) {
		fprintf(stderr, "usage: zone 'QZ1|...' OUT.wav [SECONDS]\n");
		return 1;
	}
	z.side = side == 'C';
	z.home = (uint8_t)strtol(bits, 0, 2);
	z.stop = (int8_t)stop;
	z.key = (uint8_t)key;
	z.prog = (uint8_t)prog;
	z.seed = seed;
	for (int i = 0; i < 4; i++) {
		z.f[i] = (uint16_t)f[i];
		z.at[i] = (uint8_t)a[i];
		z.wave[i] = (uint16_t)p[i];
		z.stir[i] = (uint8_t)p[4 + i];
	}
	qd_init(seed ? seed : 1u);
	for (int i = 0; i < 4; i++)
		qd_fader(i, z.home >> (3 - i) & 1 ? 1.0f : 0.0f);
	qd_play(1);
	run(3000, 0);
	const qd_view *q = qd_look();
	int want = z.side ? 3 : z.stop;         /* (the rocker, tapped until it is there) */
	for (int i = 0; i < 40 && (q->stop_to != want || q->side != z.side); i++) {
		if (q->side == z.side)
			want = z.stop;
		if (q->stop_to != want) {
			qd_buttons(q->stop_to < want ? QB_FFWD : QB_RWD);
			run(100, 0);
			qd_buttons(0);
		}
		run(900, 0);
	}
	run(4000, 0);
	qd_again(&z, 0);
	run(4000, 0);
	for (int j = 1; j <= 30; j++) {
		for (int i = 0; i < 4; i++) {
			const float h = z.home >> (3 - i) & 1 ? 1.0f : 0.0f;
			qd_fader(i, h + (0.001f * (float)z.f[i] - h) * (float)j / 30.0f);
		}
		run(50, 0);
	}
	run(1000, 0);
	qd_again(&z, 1);
	qd_keep(&w);
	say(&w, "at once");
	const int secs = c > 3 ? atoi(v[3]) : 30;
	if (c > 2 && (out = fopen(v[2], "wb"))) {
		const uint32_t bytes = (uint32_t)secs * 192000u, head[11] = {0x46464952u, 36u + bytes, 0x45564157u, 0x20746D66u, 16u, 0x00020001u, 48000u, 192000u, 0x00100004u, 0x61746164u, bytes};
		fwrite(head, 4, 11, out);
	}
	run(1000 * secs, 1);
	if (out)
		fclose(out);
	qd_keep(&w);
	say(&w, "at the end");
	printf("%.0f dB\n", 10.0 * log10(e / (double)(n ? n : 1) / 1073741824.0 + 1e-12));
	return 0;
}

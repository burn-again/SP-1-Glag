/* SPDX-License-Identifier: MIT
 * The instrument to a WAV file on this computer, with its levels and a note count.
 * usage: render OUT.wav [seconds] [F1 0..1] [seed] [bpm] [arp 1..4] [notes.txt|-] [F2 0..1] [percussion 1..4]
 *        [F3 0..1] [texture 1..4] */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../quadrants.h"

static int notes[QD_ALL], most, held[QD_ALL];
static FILE *nf;
static void hook(int lane, int note, int vel, uint32_t ms)
{
	if (nf)
		fprintf(nf, "%u %d %d %d\n", ms, lane, note, vel);
	held[lane] = vel > 0;
	notes[lane] += vel > 0;
	int h = 0;
	for (int l = 0; l < QD_ALL; l++)
		h += held[l];
	most = h > most ? h : most;
}
int main(int c, char **v)
{
	if (c < 2)
		return 1;
	const float secs = c > 2 ? (float)atof(v[2]) : 60.0f;
	qd_note_hook = hook;
	nf = c > 7 && strcmp(v[7], "-") ? fopen(v[7], "w") : 0;
	qd_init(c > 4 ? (uint32_t)strtoul(v[4], 0, 0) : 1u);
	qd_sea(0);                              /* four plain sliders, a part each: see sail.c for the harbors */
	qd_fader(0, c > 3 ? (float)atof(v[3]) : 0.45f);
	if (c > 5)
		qd_bpm(atoi(v[5]));
	if (c > 6)
		qd_preset(0, atoi(v[6]) - 1);
	if (c > 8)
		qd_fader(1, (float)atof(v[8]));
	if (c > 9)
		qd_preset(1, atoi(v[9]) - 1);
	if (c > 10)
		qd_fader(2, (float)atof(v[10]));
	if (c > 11)
		qd_preset(2, atoi(v[11]) - 1);
	if (getenv("QD_HEAVY"))
		qd_light(0);
	const uint32_t n = (uint32_t)(secs * 500.0f);
	FILE *f = fopen(v[1], "wb");
	const uint32_t bytes = n * 96u * 4u, rate = 48000, br = rate * 4, sz = 36 + bytes, sixteen = 16;
	const uint16_t fmt[2] = {1, 2}, al[2] = {4, 16};
	fwrite("RIFF", 1, 4, f); fwrite(&sz, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&sixteen, 4, 1, f);
	fwrite(fmt, 2, 2, f); fwrite(&rate, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(al, 2, 2, f);
	fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
	double sq = 0;
	int peak = 0;
	int16_t b[192];
	for (uint32_t i = 0; i < n; i++) {
		qd_render(b, 96, 1.0f);
		for (int k = 0; k < 192; k++) {
			sq += (double)b[k] * b[k];
			peak = abs(b[k]) > peak ? abs(b[k]) : peak;
		}
		fwrite(b, 2, 192, f);
	}
	fclose(f);
	printf("peak %.1f dB, rms %.1f dB, notes a second %.1f + %.1f + %.1f, percussion %.1f + %.1f + %.1f, textures %.1f + %.1f + %.1f, most held at once %d, key %d prog %d\n",
	       20 * log10(peak / 32768.0 + 1e-9), 10 * log10(sq / (n * 192.0) / 1073741824.0 + 1e-12),
	       notes[0] / secs, notes[1] / secs, notes[2] / secs, notes[3] / secs, notes[4] / secs, notes[5] / secs,
	       notes[6] / secs, notes[7] / secs, notes[8] / secs, most, qd_look()->key, qd_look()->prog);
	return 0;
}

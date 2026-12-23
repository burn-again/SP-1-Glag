/* SPDX-License-Identifier: MIT
 * The instrument in the sea, to a WAV file, with what it did a second at a time.
 * usage: sail OUT.wav SECONDS SEED "0 0 0 0 0; 10 1 0 0.5 0 5; ..." [quiet]
 * Each move: when (s), the four sliders, and over how many seconds they get there (0 by default).
 * Text after a # in the same place is a button mask from that moment on: "12 #1; 12.2 #0" taps T1. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../quadrants.h"
int main(int c, char **v)
{
	if (c < 5)
		return 1;
	const int secs = atoi(v[2]);
	qd_init((uint32_t)atoi(v[3]));
	float from[4] = {0}, to[4] = {0}, now[4] = {0}, t0 = 0.0f, len = 0.0f;
	char *p = v[4];
	FILE *f = fopen(v[1], "wb");
	const uint32_t bytes = (uint32_t)secs * 48000u * 4u;
	uint8_t h[44] = "RIFF....WAVEfmt ";
	const uint32_t a[3] = {bytes + 36, 48000, 192000};
	const uint16_t s[4] = {1, 2, 4, 16};
	const uint32_t sixteen = 16;
	memcpy(h + 4, &a[0], 4); memcpy(h + 16, &sixteen, 4); memcpy(h + 20, &s[0], 4);
	memcpy(h + 24, &a[1], 8); memcpy(h + 32, &s[2], 4); memcpy(h + 36, "data", 4); memcpy(h + 40, &bytes, 4);
	fwrite(h, 1, 44, f);
	const qd_view *q = qd_look();
	double sum = 0;
	int peak = 0;
	for (int ms = 0; ms < secs * 1000; ms += 2) {
		const float t = (float)ms * 0.001f;
		for (;;) {
			char *e;
			const float at = strtof(p, &e);
			if (e == p || at > t)
				break;
			while (*e == ' ')
				e++;
			if (*e == '#')
				qd_buttons((uint32_t)strtol(e + 1, &e, 16));
			else {
				for (int i = 0; i < 4; i++) {
					from[i] = now[i];
					to[i] = strtof(e, &e);
				}
				t0 = at;
				len = strtof(e, &e);
			}
			p = *e == ';' ? e + 1 : strchr(e, ';') ? strchr(e, ';') + 1 : e + strlen(e);
		}
		for (int i = 0; i < 4; i++) {
			const float x = len > 0.0f && t < t0 + len ? (t - t0) / len : 1.0f;
			now[i] = from[i] + (to[i] - from[i]) * x;
			qd_fader(i, now[i]);
		}
		int16_t b[192];
		qd_render(b, 96, 1.0f);
		fwrite(b, 1, sizeof b, f);
		for (int i = 0; i < 192; i++) {
			sum += (double)b[i] * b[i];
			peak = abs(b[i]) > peak ? abs(b[i]) : peak;
		}
		if (ms % 1000 == 998) {
			if (c < 6)
				printf("%4d s  %.2f %.2f %.2f %.2f  %-20s %-8s bpm %6.2f bar %3u.%u  arp %d kit %d tex %d pad %d  lean %d cost %.1f  char %2d glue %2d stop %2d guest %2d open %2d  %6.1f dB peak %5.1f\n", ms / 1000 + 1,
				       (double)q->x[0], (double)q->x[1], (double)q->x[2], (double)q->x[3], qd_harbor_at(q->harbor)->name, qd_chord_name(q->prog, q->chord), (double)q->bpm,
				       q->step / 16 + 1, q->step / 4 % 4 + 1, q->preset[0], q->preset[1], q->preset[2], q->preset[3], q->lean, (double)q->cost, q->chr, q->glue, q->stop, q->guest, q->open,
				       10.0 * log10(sum / 96000.0 / 1073741824.0 + 1e-12), 20.0 * log10(peak / 32768.0 + 1e-9));
			sum = 0;
			peak = 0;
		}
	}
	fclose(f);
	return 0;
}

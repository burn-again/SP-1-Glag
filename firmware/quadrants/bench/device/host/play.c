/* SPDX-License-Identifier: MIT
 * The firmware's player and tour on a computer.
 *   play level          each setting as saved, four starts of 60 s: average, loud seconds, highest sample, at the output
 *   play tour [LOAD]    the whole tour, its log on stdout, with a made-up load (over 0.94 it eases off)
 *   play hands          buttons and sliders pressed at random for ten minutes, every sample checked
 *   play wav N SEC F    a setting as a stereo WAV file
 * cc -DLAB_LIBC -std=gnu99 -O2 -w -I../app/src -I../.. play.c -include ../app/src/bp.h ../app/src/bp.c ../../lab.c -lm -o play */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lab.h"
#include "bp.h"
static int a_at = -9, a_rock; static float a_hold[4] = {-1, -1, -1, -1}; static int asks;
static void ask(int at, int rock) { a_at = at; a_rock = rock; asks++; }
static void tour_end(void) { printf("BENCH (the device's own line)\n"); }
#define TOUR_PRINTF printf
#define TOUR_LOCK()
#define TOUR_UNLOCK()
#define TOUR_ASK ask
#define TOUR_HOLD(f, v) (a_hold[f] = (v))
#define TOUR_VERSION "on a computer"
#include "bp_tour.h"
static int16_t b[192];
static float hand[4] = {0.5f, 0.5f, 0.5f, 0.5f};
static void block(uint32_t down)
{
	for (int f = 0; f < 4; f++) { bp_fader(f, hand[f]); bp_hold(f, a_hold[f]); }
	bp_buttons(down);
	if (asks) { bp_ask(a_at, a_rock); asks = 0; }
	bp_render(b, 96, 1.0f);
}
static int cmp(const void *x, const void *y) { return *(float *)x > *(float *)y ? 1 : -1; }
static double db(double x) { return 10 * log10(x + 1e-12); }
int main(int n, char **v)
{
	const char *m = n > 1 ? v[1] : "level";
	bp_init(n > 5 ? atoi(v[5]) : 12345);
	if (!strcmp(m, "level")) {
		for (int s = 0; s < TEN_N; s++) {
			static float sec[240]; int k = 0; double all = 0, mono = 0; float pk = 0, pkm = 0;
			for (int r = 0; r < 4; r++) {
				ask(s, 9); block(0); while (!bp_look.ready) block(0);
				for (int q = 0; q < 60; q++) { double e = 0; for (int i = 0; i < 500; i++) { block(0); for (int j = 0; j < 96; j++) { const float x = b[2 * j] / 32000.0f, y = b[2 * j + 1] / 32000.0f, z = (x + y) / 2; e += x * x + y * y; mono += z * z; pk = fmaxf(pk, fmaxf(fabsf(x), fabsf(y))); pkm = fmaxf(pkm, fabsf(z)); } } sec[k++] = e / 96000; all += e / 96000; }
			}
			qsort(sec, k, 4, cmp);
			printf("%2d %-34s avg %6.1f  loud seconds %6.1f  peak %.2f  one speaker %6.1f %.2f\n", s + 1, TEN[s].name, db(all / k), db(sec[(int)(k * 0.95)]), pk, db(mono / k / 48000), pkm);
		}
	} else if (!strcmp(m, "tour")) {
		uint32_t t = 0;
		tour_enter(0);
		for (; t < 1200000u && !(TR.over && TR.print < 0 && t - TR.end > 20000u); t += 4) {
			const uint32_t d = tour_tick(t, hand, 0);
			tour_print();
			for (int q = 0; q < 2; q++) { const float w = n > 2 ? atof(v[2]) - 0.1f * bp_ease_ : 0.5f; block(d); bp_load(w); tour_load(w); }
		}
		printf("(%.1f minutes)\n", t / 60000.0);
	} else if (!strcmp(m, "hands")) {
		uint32_t d = 0, c[TEN_N] = {0}; double top = 0; long bad = 0, quiet = 0, qmax = 0; int last[2] = {0, 0}, jump = 0; srand(atoi(n > 2 ? v[2] : "1"));
		TR.on = 0; ask(0, 9);
		for (int i = 0; i < 300000; i++) {
			if (rand() % 60 == 0) d = rand() % 3 ? 0 : 1u << rand() % 8 | (rand() % 3 ? 0 : BB_FN);
			if (rand() % 400 == 0) hand[rand() % 4] = rand() % 1001 / 1000.0f;
			block(d); c[bp_look.at]++;
			int any = 0;
			for (int j = 0; j < 192; j++) { any |= b[j]; top = fmax(top, fabs(b[j])); }
			for (int j = 0; j < 96; j++) { const int q = abs(b[2 * j] - last[0]); jump = q > jump ? q : jump; last[0] = b[2 * j]; }
			quiet = any || !bp_look.playing ? 0 : quiet + 1; qmax = quiet > qmax ? quiet : qmax;
			for (int k = 0; k < 343; k++) if (i % 997 == 0 && lab_get(k) != lab_get(k)) bad++;
		}
		printf("highest %.0f of 32767, longest silence while playing %ld ms, bad numbers %ld, steepest step %d, blocks at each:", top, 2 * qmax, bad, jump);
		for (int s = 0; s < TEN_N; s++) printf(" %u", c[s]);
		printf("\n");
	} else {
		const int s = atoi(v[2]) - 1, sec = atoi(v[3]); FILE *f = fopen(v[4], "wb"); const uint32_t by = sec * 192000u, h[11] = {0x46464952, by + 36, 0x45564157, 0x20746d66, 16, 0x20001, 48000, 192000, 0x100004, 0x61746164, by};
		fwrite(h, 4, 11, f); ask(s, 9); block(0); while (!bp_look.ready) block(0);
		for (int i = 0; i < sec * 500; i++) { block(0); fwrite(b, 2, 192, f); }
		fclose(f);
	}
	return 0;
}

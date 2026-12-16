/* SPDX-License-Identifier: MIT
 * Living LFO: render the page's sound on a computer, to check it without a browser.
 *   ll_render [-t SECONDS] [-f F1,F2,F3,F4] [-o out.wav] [-seed N]
 *   ll_render -harbors      every harbor and open water for -t seconds each: levels
 * The same placement as ll_wasm.c: one tick, then its 480 samples, events at their sample. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "living_lfo.h"
#include "ll_synth.h"

#define TICK 480

static ll_engine E;

static void render_tick(float *L, float *R, const float f[4])
{
	ll_event ev[LL_MAX_EVENTS];
	ll_faders(&E, f);
	const int n = ll_tick(&E, ev, LL_MAX_EVENTS);
	ls_control(&E);
	int pos = 0;
	for (int i = 0; i < n; i++) {
		int at = (int)(ev[i].frac * (float)TICK);
		at = at < pos ? pos : at > TICK - 1 ? TICK - 1 : at;
		if (at > pos) {
			ls_render(L + pos, R + pos, at - pos);
			pos = at;
		}
		ls_event(&ev[i]);
	}
	ls_render(L + pos, R + pos, TICK - pos);
}

static void wav_header(FILE *fp, unsigned frames)
{
	const unsigned data = frames * 4;
	unsigned char h[44] = "RIFF....WAVEfmt \x10\0\0\0\x01\0\x02\0....;...\x04\0\x10\0data....";
	const unsigned v[4] = {36 + data, 48000, 48000 * 4, data};
	const int at[4] = {4, 24, 28, 40};
	for (int k = 0; k < 4; k++)
		for (int b = 0; b < 4; b++)
			h[at[k] + b] = (unsigned char)(v[k] >> (8 * b));
	fwrite(h, 1, 44, fp);
}

typedef struct { double peak, sum, n, clip, nan; } stats;

static void run(const float f[4], float secs, FILE *wav, stats *s, unsigned seed)
{
	ll_init(&E, NULL, seed);
	ls_init(seed ^ 0xA5A5A5A5u);
	memset(s, 0, sizeof *s);
	const int ticks = (int)(secs * 100.0f);
	float L[TICK], R[TICK];
	for (int t = 0; t < ticks; t++) {
		render_tick(L, R, f);
		for (int i = 0; i < TICK; i++) {
			const float a[2] = {L[i], R[i]};
			for (int c = 0; c < 2; c++) {
				if (a[c] != a[c]) { s->nan++; continue; }
				const double x = fabs(a[c]);
				if (t >= 200) {                    /* after 2 s, once the drone has come up */
					s->peak = x > s->peak ? x : s->peak;
					s->sum += x * x;
					s->n++;
					s->clip += x > 0.98;
				}
				if (wav) {
					const short v = (short)lrintf(a[c] * 32767.0f);
					fwrite(&v, 2, 1, wav);
				}
			}
		}
	}
}

int main(int argc, char **argv)
{
	float secs = 20.0f, f[4] = {0.5f, 0.5f, 0.5f, 0.5f};
	const char *out = NULL;
	unsigned seed = 1;
	int harbors = 0;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "-t") && i + 1 < argc) secs = (float)atof(argv[++i]);
		else if (!strcmp(argv[i], "-f") && i + 1 < argc) sscanf(argv[++i], "%f,%f,%f,%f", &f[0], &f[1], &f[2], &f[3]);
		else if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
		else if (!strcmp(argv[i], "-seed") && i + 1 < argc) seed = (unsigned)atoi(argv[++i]);
		else if (!strcmp(argv[i], "-harbors")) harbors = 1;
	}
	stats s;
	if (harbors) {
		printf("%-16s %8s %8s %8s %6s\n", "", "peak", "rms dB", "clipped", "NaN");
		for (int c = 0; c <= 16; c++) {
			float g[4];
			for (int i = 0; i < 4; i++)
				g[i] = c == 16 ? 0.5f : (float)((c >> (3 - i)) & 1);
			run(g, secs, NULL, &s, seed);
			const double rms = sqrt(s.sum / (s.n > 0 ? s.n : 1));
			printf("%d%d%d%d %-11s %8.3f %8.1f %8.0f %6.0f\n", (int)g[0], (int)g[1], (int)g[2], (int)g[3],
				c == 16 ? "open water" : LL_HARBOR_NAME[c], s.peak, 20.0 * log10(rms + 1e-12), s.clip, s.nan);
		}
		return 0;
	}
	FILE *wav = out ? fopen(out, "wb") : NULL;
	if (wav)
		wav_header(wav, (unsigned)(secs * 100.0f) * TICK);
	run(f, secs, wav, &s, seed);
	if (wav)
		fclose(wav);
	printf("peak %.3f  rms %.1f dB  clipped %.0f  NaN %.0f\n", s.peak, 20.0 * log10(sqrt(s.sum / (s.n > 0 ? s.n : 1)) + 1e-12), s.clip, s.nan);
	return 0;
}

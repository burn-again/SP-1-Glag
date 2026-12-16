/* SPDX-License-Identifier: MIT
 * Living LFO: render the page's sound on a computer, to check it without a browser.
 *   ll_render [-t SECONDS] [-f F1,F2,F3,F4] [-o out.wav] [-seed N] [-code "LL2 seed=..."]
 *   ll_render -harbors      every harbor and open water for -t seconds each: levels
 * -code takes the page's patch code (see emulator.html: patchCode) and plays what it plays:
 * the same seed and settings from the start. The same placement as ll_wasm.c: one tick, then
 * its 480 samples, events at their sample. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "living_lfo.h"
#include "ll_synth.h"

#define TICK 480

static ll_engine E;

typedef struct {
	ll_config cfg;
	unsigned seed;
	float f[4], time_scale, vol;
	int source;
} patch;

static void patch_default(patch *p)
{
	ll_config_default(&p->cfg);
	p->cfg.harbor_modes = 1;                /* the page's default: the mode follows the harbor */
	p->seed = 1;
	for (int i = 0; i < 4; i++)
		p->f[i] = 0.5f;
	p->time_scale = 1.0f;
	p->vol = 0.7f;
	p->source = LL_SRC_LOGISTIC;
}

static int find(const char *v, const char *const *names, int n)
{
	for (int i = 0; i < n; i++)
		if (!strcmp(v, names[i]))
			return i;
	return -1;
}

/* the page's patch code: words of key=value; unknown keys are ignored */
static int parse_code(const char *code, patch *p)
{
	static const char *const SRC[] = {"logistic", "sine", "riemann", "zeta"};
	static const char *const SHAPE[] = {"sine", "quad", "cheb2", "cheb3", "fold"};
	static const char *const GAP[] = {"logistic", "zeta", "ball", "cross"};
	static const char *const MODE[] = {"ionian", "dorian", "phrygian", "lydian", "mixolydian",
		"aeolian", "locrian"};
	static const char *const KEY[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
	char buf[512];
	strncpy(buf, code, sizeof buf - 1);
	buf[sizeof buf - 1] = 0;
	for (char *w = strtok(buf, " \t\n"); w; w = strtok(NULL, " \t\n")) {
		char *v = strchr(w, '=');
		if (!v)
			continue;
		*v++ = 0;
		int k;
		if (!strcmp(w, "seed"))
			p->seed = (unsigned)strtoul(v, NULL, 16);
		else if (!strcmp(w, "f")) {
			float g[4];
			if (sscanf(v, "%f,%f,%f,%f", &g[0], &g[1], &g[2], &g[3]) != 4)
				return -1;
			for (int i = 0; i < 4; i++)
				p->f[i] = g[i] * 0.01f;
		} else if (!strcmp(w, "src") && (k = find(v, SRC, 4)) >= 0)
			p->source = k;
		else if (!strcmp(w, "shape") && (k = find(v, SHAPE, 5)) >= 0)
			p->cfg.shape = k;
		else if (!strcmp(w, "gap") && (k = find(v, GAP, 4)) >= 0)
			p->cfg.gapgen = k;
		else if (!strcmp(w, "lambda"))
			p->cfg.lambda_mode = !strcmp(v, "mono") ? LL_LAMBDA_MONO : LL_LAMBDA_WILD;
		else if (!strcmp(w, "dyads"))
			p->cfg.dyads = !strcmp(v, "on");
		else if (!strcmp(w, "shared"))
			p->cfg.source_shared = !strcmp(v, "on");
		else if (!strcmp(w, "key") && (k = find(v, KEY, 12)) >= 0)
			p->cfg.key = 48 + k;
		else if (!strcmp(w, "mode")) {
			p->cfg.harbor_modes = !strcmp(v, "harbor");
			if ((k = find(v, MODE, 7)) >= 0)
				p->cfg.scale = k;
		} else if (!strcmp(w, "spread"))
			p->cfg.spread_threshold = (float)atof(v) * 0.01f;
		else if (!strcmp(w, "time"))
			p->time_scale = (float)atof(v);
		else if (!strcmp(w, "vol"))
			p->vol = (float)atof(v) * 0.01f;
	}
	return 0;
}

static void start(const patch *p)
{
	ll_init(&E, &p->cfg, p->seed);
	ll_source_set(&E, p->source);
	E.out.time_scale = p->time_scale < 0.125f ? 0.125f : p->time_scale > 8.0f ? 8.0f : p->time_scale;
	ls_init(p->seed ^ 0xA5A5A5A5u);
	ls_volume(p->vol);
}

static int render_tick(float *L, float *R, const float f[4])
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
		ls_clock(((float)ev[i].tick + ev[i].frac) / E.cfg.tick_hz);
		ls_event(&ev[i]);
	}
	ls_render(L + pos, R + pos, TICK - pos);
	return n;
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

typedef struct { double peak, sum, n, clip, nan, notes, hits; } stats;

static void run(const patch *p, float secs, FILE *wav, stats *s)
{
	start(p);
	memset(s, 0, sizeof *s);
	const int ticks = (int)(secs * 100.0f);
	float L[TICK], R[TICK];
	for (int t = 0; t < ticks; t++) {
		render_tick(L, R, p->f);
		s->hits += ls_log_n();
		ls_log_clear();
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
	float secs = 20.0f;
	const char *out = NULL;
	int harbors = 0;
	patch p;
	patch_default(&p);
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "-t") && i + 1 < argc) secs = (float)atof(argv[++i]);
		else if (!strcmp(argv[i], "-f") && i + 1 < argc) sscanf(argv[++i], "%f,%f,%f,%f", &p.f[0], &p.f[1], &p.f[2], &p.f[3]);
		else if (!strcmp(argv[i], "-o") && i + 1 < argc) out = argv[++i];
		else if (!strcmp(argv[i], "-seed") && i + 1 < argc) p.seed = (unsigned)atoi(argv[++i]);
		else if (!strcmp(argv[i], "-code") && i + 1 < argc) {
			if (parse_code(argv[++i], &p)) {
				fprintf(stderr, "ll_render: cannot read the patch code\n");
				return 2;
			}
		} else if (!strcmp(argv[i], "-brief")) p.cfg.harbor_modes = 0;
		else if (!strcmp(argv[i], "-harbors")) harbors = 1;
	}
	stats s;
	if (harbors) {
		printf("%-16s %8s %8s %8s %6s %8s\n", "", "peak", "rms dB", "clipped", "NaN", "groove/s");
		for (int c = 0; c <= 16; c++) {
			patch q = p;
			for (int i = 0; i < 4; i++)
				q.f[i] = c == 16 ? 0.5f : (float)((c >> (3 - i)) & 1);
			run(&q, secs, NULL, &s);
			const double rms = sqrt(s.sum / (s.n > 0 ? s.n : 1));
			printf("%d%d%d%d %-11s %8.3f %8.1f %8.0f %6.0f %8.1f\n", (int)q.f[0], (int)q.f[1], (int)q.f[2], (int)q.f[3],
				c == 16 ? "open water" : LL_HARBOR_NAME[c], s.peak, 20.0 * log10(rms + 1e-12), s.clip, s.nan,
				s.hits / secs);
		}
		return 0;
	}
	FILE *wav = out ? fopen(out, "wb") : NULL;
	if (wav)
		wav_header(wav, (unsigned)(secs * 100.0f) * TICK);
	run(&p, secs, wav, &s);
	if (wav)
		fclose(wav);
	printf("peak %.3f  rms %.1f dB  clipped %.0f  NaN %.0f  groove hits %.0f\n", s.peak,
		20.0 * log10(sqrt(s.sum / (s.n > 0 ? s.n : 1)) + 1e-12), s.clip, s.nan, s.hits);
	return 0;
}

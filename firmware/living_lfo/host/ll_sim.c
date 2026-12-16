/* SPDX-License-Identifier: MIT
 * Living LFO, Phase 0: run the engine on a computer and print what it does.
 *
 *   ll_sim [-t SECONDS] [-f F1,F2,F3,F4] [-walk S] [-src logistic|sine|riemann|zeta]
 *          [-shape sine|quad|cheb2|cheb3|fold] [-gap logistic|zeta|ball|cross]
 *          [-seed N] [-p EVERY_S] [-q] [-csv FILE] [-modes]
 *
 *   -f     raw fader positions 0..1 (default 0.5 each: open water)
 *   -walk  wander: a new random fader target every S seconds, glided to
 *   -p     a parameter line every EVERY_S seconds (default 5)
 *   -q     no event lines
 *   -csv   one row per 10 ticks: time, faders, wildness, modulators, live parameters
 *   -modes each harbor its own mode and chord progression (cfg.harbor_modes)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "living_lfo.h"

static const char *NOTE[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};

static const char *name(int midi, char *buf)
{
	if (midi < 0)
		return "-";
	sprintf(buf, "%s%d", NOTE[midi % 12], midi / 12 - 1);
	return buf;
}

static int pick(const char *s, const char *const *names, int n)
{
	for (int i = 0; i < n; i++)
		if (!strcmp(s, names[i]))
			return i;
	fprintf(stderr, "unknown: %s\n", s);
	exit(2);
}

int main(int argc, char **argv)
{
	static const char *const SHAPES[] = {"sine", "quad", "cheb2", "cheb3", "fold"};
	static const char *const GAPS[] = {"logistic", "zeta", "ball", "cross"};
	float secs = 60.0f, every = 5.0f, walk = 0.0f, f[LL_NV] = {0.5f, 0.5f, 0.5f, 0.5f};
	int src = LL_SRC_LOGISTIC, quiet = 0;
	unsigned seed = 1;
	const char *csv = NULL;
	ll_config cfg;
	ll_config_default(&cfg);
	for (int i = 1; i < argc; i++) {
		const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : "";
		if (!strcmp(a, "-t")) secs = (float)atof(v), i++;
		else if (!strcmp(a, "-f")) {
			if (sscanf(v, "%f,%f,%f,%f", &f[0], &f[1], &f[2], &f[3]) != 4) return 2;
			i++;
		} else if (!strcmp(a, "-walk")) walk = (float)atof(v), i++;
		else if (!strcmp(a, "-src")) src = pick(v, LL_SOURCE_NAME, LL_NSRC), i++;
		else if (!strcmp(a, "-shape")) cfg.shape = pick(v, SHAPES, LL_NSHAPE), i++;
		else if (!strcmp(a, "-gap")) cfg.gapgen = pick(v, GAPS, LL_NGAP), i++;
		else if (!strcmp(a, "-seed")) seed = (unsigned)strtoul(v, NULL, 0), i++;
		else if (!strcmp(a, "-p")) every = (float)atof(v), i++;
		else if (!strcmp(a, "-csv")) csv = v, i++;
		else if (!strcmp(a, "-q")) quiet = 1;
		else if (!strcmp(a, "-modes")) cfg.harbor_modes = 1;
		else {
			fprintf(stderr, "usage: see the comment at the top of ll_sim.c\n");
			return 2;
		}
	}

	static ll_engine e;
	ll_init(&e, &cfg, seed);
	ll_source_set(&e, src);
	FILE *out = csv ? fopen(csv, "w") : NULL;
	if (csv && !out) {
		perror(csv);
		return 1;
	}
	if (out) {
		fprintf(out, "t,x1,x2,x3,x4,w,lfo1,lfo2,lfo3,lfo4,coupling,lambda,zeta_mag");
		for (int k = 0; k < LL_NP; k++)
			fprintf(out, ",%s", LL_PARAM_NAME[k]);
		fprintf(out, "\n");
	}

	uint32_t wr = seed * 2654435761u + 1u;
	float target[LL_NV], cur[LL_NV];
	memcpy(cur, f, sizeof cur);
	memcpy(target, f, sizeof target);
	const int ticks = (int)(secs * cfg.tick_hz);
	const int pe = every > 0.0f ? (int)(every * cfg.tick_hz) : 0;
	const int we = walk > 0.0f ? (int)(walk * cfg.tick_hz) : 0;
	int notes = 0, crk = 0;
	ll_event ev[LL_MAX_EVENTS];
	char b1[8], b2[8];
	for (int t = 0; t < ticks; t++) {
		if (we && t % we == 0)
			for (int i = 0; i < LL_NV; i++) {
				wr ^= wr << 13; wr ^= wr >> 17; wr ^= wr << 5;
				target[i] = (float)(wr >> 8) / 16777216.0f;
			}
		for (int i = 0; i < LL_NV; i++)
			cur[i] += 0.002f * (target[i] - cur[i]);
		ll_faders(&e, cur);
		const int n = ll_tick(&e, ev, LL_MAX_EVENTS);
		for (int k = 0; k < n; k++) {
			const ll_event *x = &ev[k];
			const double ts = (x->tick + (double)x->frac) / cfg.tick_hz;
			if (x->type == LL_EV_NOTE)
				notes++;
			if (x->type == LL_EV_CRACKLE)
				crk++;
			if (quiet)
				continue;
			switch (x->type) {
			case LL_EV_NOTE:
				printf("%9.3f NOTE  v%d %-4s deg %3d", ts, x->voice + 1, name(x->note, b1), x->degree);
				if (x->note2 >= 0)
					printf(" +%d %-4s", x->interval, name(x->note2, b2));
				else
					printf("         ");
				printf(" vel %.2f len %.2f gap %.2f  %s%s%s%s%s\n", x->vel, x->length, x->gap,
					LL_SOURCE_NAME[x->source], x->flags & LL_EVF_RATCHET ? " ratchet" : "",
					x->flags & LL_EVF_UNISON ? " unison" : "", x->flags & LL_EVF_NUDGED ? " nudged" : "",
					x->flags & LL_EVF_FROZEN ? " frozen" : "");
				break;
			case LL_EV_CRACKLE:
				printf("%9.3f crackle vel %.2f\n", ts, x->vel);
				break;
			case LL_EV_CHOP:
				printf("%9.3f CHOP  drone muted %.2f s\n", ts, x->length);
				break;
			case LL_EV_CHORD:
				printf("%9.3f CHORD degree %d (%s)\n", ts, x->degree, name(x->note, b1));
				break;
			default:                                 /* LL_EV_STEP: the beat, not printed */
				break;
			}
		}
		const ll_out *o = &e.out;
		if (pe && t % pe == 0) {
			printf("%9.2f  x %.3f %.3f %.3f %.3f  w %.2f  lfo %+.2f %+.2f %+.2f %+.2f  coup %.2f  "
				"lambda %.3f  up %d\n          ", t / cfg.tick_hz, o->x[0], o->x[1], o->x[2], o->x[3],
				o->wg, o->lfo[0], o->lfo[1], o->lfo[2], o->lfo[3], o->coupling, o->lambda, o->up);
			for (int k = 0; k < LL_NP; k++)
				printf(" %s %.2f", LL_PARAM_NAME[k], o->p[k]);
			printf("\n");
		}
		if (out && t % 10 == 0) {
			fprintf(out, "%.2f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f",
				t / cfg.tick_hz, o->x[0], o->x[1], o->x[2], o->x[3], o->wg, o->lfo[0], o->lfo[1],
				o->lfo[2], o->lfo[3], o->coupling, o->lambda, o->zeta_mag);
			for (int k = 0; k < LL_NP; k++)
				fprintf(out, ",%.4f", o->p[k]);
			fprintf(out, "\n");
		}
	}
	if (out)
		fclose(out);
	printf("%.0f s: %d notes, %d crackles, %u dropped\n", secs, notes, crk, e.dropped);
	return 0;
}

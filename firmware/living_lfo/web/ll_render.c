/* SPDX-License-Identifier: MIT
 * Living LFO: render the page's sound on a computer, to check it without a browser.
 *   ll_render [-t SECONDS] [-f F1,F2,F3,F4] [-o out.wav] [-seed N] [-ts TIME] [-code "LL4 ..."]
 *   ll_render -harbors      every harbor and open water for -t seconds each: levels
 *   ll_render -times        the same at the slowest, normal and fastest times
 *   -v3                     without v4's grid, phrases and Glag's chords
 *   -noorn                  v15: without the ornament lane
 * -code takes the page's patch code (see emulator.html: patchCode) and plays what it plays:
 * the same seed and settings from the start. The same placement as ll_wasm.c: one tick, then
 * its 480 samples, events at their sample. */
#include <math.h>
#include <time.h>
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
	/* a v3 code's state: the latch, the harmony playing and the motion */
	int restore, harbor, key, family, mode, shape, gap, spread, loop, rolls, lock;
	float thr;
} patch;

static void patch_default(patch *p)
{
	ll_config_default(&p->cfg);
	p->cfg.harbor_modes = 2;                /* the page's defaults: harbors latch their key, */
	p->cfg.latch_s = 16.0f;                 /* scale and mode; hits roll; time shapes it all  */
	p->cfg.roll = 1;
	p->cfg.time_shapes = 1;
	p->cfg.grid_lock = 1;                   /* v4: the steady grid, phrases, Glag's chords */
	p->cfg.phrasing = 1;
	p->cfg.gchords = 1;
	p->cfg.melody = 1;                      /* v5: the lead sings */
	p->restore = 0;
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

/* the modes' names in a patch code: family by family, seven each (the pentatonics five) */
static const char *const MODE3[LL_NFAM][7] = {
	{"ionian", "dorian", "phrygian", "lydian", "mixolydian", "aeolian", "locrian"},
	{"melodic-minor", "dorian-b2", "lydian-augmented", "lydian-dominant", "mixolydian-b6",
		"locrian-n2", "altered"},
	{"harmonic-minor", "locrian-n6", "ionian-s5", "dorian-s4", "phrygian-dominant", "lydian-s2",
		"ultralocrian"},
	{"harmonic-major", "dorian-b5", "phrygian-b4", "lydian-b3", "mixolydian-b2",
		"lydian-augmented-s2", "locrian-bb7"},
	{"double-harmonic", "lydian-s2-s6", "ultraphrygian", "hungarian-minor", "oriental",
		"ionian-s2-s5", "locrian-bb3-bb7"},
	{"major-pentatonic", "suspended", "blues-minor", "yo", "minor-pentatonic", "", ""},
	{"hirajoshi", "in", "insen", "iwato", "kumoi", "", ""},
};

/* the page's patch code: words of key=value; unknown keys are ignored. LL2 (v2), LL3 and LL4
 * (v4: its grid, phrases and chords words; its scenes, t1= to t4=, are not played here). */
static int parse_code(const char *code, patch *p)
{
	static const char *const SRC[] = {"logistic", "sine", "riemann", "zeta"};
	static const char *const SHAPE[] = {"sine", "quad", "cheb2", "cheb3", "fold"};
	static const char *const GAP[] = {"logistic", "zeta", "ball", "cross"};
	static const char *const MODE[] = {"ionian", "dorian", "phrygian", "lydian", "mixolydian",
		"aeolian", "locrian"};
	static const char *const KEY[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
	static const char *const KEYF[] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
	char buf[2048];
	strncpy(buf, code, sizeof buf - 1);
	buf[sizeof buf - 1] = 0;
	/* the code's version: LL2 to LL12 (v12: read as a number, so LL6 and later count as v5's and on) */
	const char *ll = strstr(code, "LL");
	const int ver = ll ? atoi(ll + 2) : 0;
	const int v5 = ver >= 5, v4 = ver >= 4;
	const int v3 = ver >= 3;
	if (!v4)                                     /* v2 and v3 codes: without v4's additions */
		p->cfg.grid_lock = p->cfg.phrasing = p->cfg.gchords = 0;
	if (!v5)                                     /* before v5: no melody */
		p->cfg.melody = 0;
	if (v3) {
		p->restore = 1;
		p->harbor = 0;
		p->key = p->cfg.key;
		p->family = p->mode = 0;
		p->spread = LL_SPREAD_BRIEF;
		p->thr = 0.85f;
		p->loop = 8;
		p->rolls = 0;
		p->lock = 0;
	} else {                                     /* v2's: the harbor's mode, no latch */
		p->cfg.harbor_modes = 1;
		p->cfg.latch_s = 0.0f;
		p->cfg.roll = 0;
		p->cfg.time_shapes = 0;
	}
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
			p->cfg.shape = p->shape = k;
		else if (!strcmp(w, "gap") && (k = find(v, GAP, 4)) >= 0)
			p->cfg.gapgen = p->gap = k;
		else if (!strcmp(w, "lambda"))
			p->cfg.lambda_mode = !strcmp(v, "mono") ? LL_LAMBDA_MONO : LL_LAMBDA_WILD;
		else if (!strcmp(w, "dyads"))
			p->cfg.dyads = !strcmp(v, "on");
		else if (!strcmp(w, "shared"))
			p->cfg.source_shared = !strcmp(v, "on");
		else if (!strcmp(w, "key") && ((k = find(v, KEY, 12)) >= 0 || (k = find(v, KEYF, 12)) >= 0)) {
			p->cfg.key = v3 ? ll_key_midi(k) : 48 + k;
			p->key = p->cfg.key;
		} else if (!strcmp(w, "mode") && !v3) {
			p->cfg.harbor_modes = !strcmp(v, "harbor");
			if ((k = find(v, MODE, 7)) >= 0)
				p->cfg.scale = k;
		} else if (!strcmp(w, "mode")) {
			for (int f = 0; f < LL_NFAM; f++)
				for (int m = 0; m < 7; m++)
					if (MODE3[f][m][0] && !strcmp(v, MODE3[f][m]))
						p->family = p->cfg.family = f, p->mode = p->cfg.scale = m;
		} else if (!strcmp(w, "spread") && !v3)
			p->cfg.spread_threshold = (float)atof(v) * 0.01f;
		else if (!strcmp(w, "spread")) {
			char *at = strchr(v, '@');
			if (at) {
				*at++ = 0;
				p->thr = (float)atof(at) * 0.01f;
			}
			if ((k = find(v, LL_SPREAD_NAME, LL_NSPREAD)) >= 0)
				p->spread = k;
		} else if (!strcmp(w, "harbor"))
			p->harbor = atoi(v);
		else if (!strcmp(w, "grid"))
			p->cfg.grid_lock = !strcmp(v, "on");
		else if (!strcmp(w, "phrases"))
			p->cfg.phrasing = !strcmp(v, "on");
		else if (!strcmp(w, "chords"))
			p->cfg.gchords = !strcmp(v, "glag");
		else if (!strcmp(w, "loop"))
			p->loop = atoi(v);
		else if (!strcmp(w, "rolls"))
			p->rolls = atoi(v);
		else if (!strcmp(w, "lock"))
			p->lock = !strcmp(v, "on");
		else if (!strcmp(w, "harmony"))
			p->cfg.harbor_modes = !strcmp(v, "key") ? 2 : !strcmp(v, "scale") ? 1 : 0;
		else if (!strcmp(w, "latch"))
			p->cfg.latch_s = (float)atof(v);
		else if (!strcmp(w, "roll"))
			p->cfg.roll = !strcmp(v, "on");
		else if (!strcmp(w, "shapes"))
			p->cfg.time_shapes = !strcmp(v, "on");
		else if (!strcmp(w, "time"))
			p->time_scale = (float)atof(v);
		else if (!strcmp(w, "vol"))
			p->vol = (float)atof(v) * 0.01f;
		else if (!strcmp(w, "ornaments"))         /* (v15: the ornament lane) */
			ls_ornaments(strcmp(v, "off") != 0);
	}
	return 0;
}

static int show_load, mute_bits;
static void start(const patch *p)
{
	ll_init(&E, &p->cfg, p->seed);
	ll_source_set(&E, p->source);
	E.out.time_scale = p->time_scale < 0.125f ? 0.125f : p->time_scale > 8.0f ? 8.0f : p->time_scale;
	ls_init(p->seed ^ 0xA5A5A5A5u);
	ls_volume(p->vol);
	for (int k = 0; k < 4; k++)
		ls_mute(k, (mute_bits >> k) & 1);
	if (p->restore) {                       /* as the page's lw_restore() */
		ll_rolls_set(&E, (uint32_t)(p->rolls < 0 ? 0 : p->rolls));
		ll_latch_to(&E, p->harbor, p->key, p->family, p->mode);
		ll_source_set(&E, p->source);
		E.cfg.shape = p->shape;
		E.cfg.gapgen = p->gap;
		ll_spread_set(&E, p->spread, p->thr);
		E.out.pat_len = p->loop < 1 ? 8 : p->loop > LL_PAT_MAX ? LL_PAT_MAX : p->loop;
		ll_lock(&E, p->lock);
	}
}

/* -study: every note each harbor plays, as JSON, for the melody study page (study.html): the
 * notes to a scratch file (study_nf), the chords to the output (study_fp), joined at the end */
static FILE *study_fp, *study_nf;
static const ll_event *study_ev;
static float study_t, study_grid, study_now, study_t0;   /* (v14: t0, the round's start) */
static int study_n, study_cn;
static void study_chord(float t)
{
	/* [time, key (MIDI), the mode's name, its pitch classes as bits, the chord's seven from its
	 * root: root, 9th, 3rd, 11th, 5th, 13th, 7th (pitch classes), 1 if it has its seventh] */
	int mask = 0;
	for (int k = 0; k < 7; k++)
		mask |= 1 << ((E.out.key + ll_scale_step(E.out.family, E.out.scale, k)) % 12);
	fprintf(study_fp, "%s[%.3f,%d,\"%s\",%d", study_cn++ ? "," : "", (double)(t - study_t0), E.out.key,
		MODE3[E.out.family][E.out.scale], mask);
	for (int k = 0; k < 7; k++)
		fprintf(study_fp, ",%d", ll_midi(&E, E.out.chord + k) % 12);
	/* (and whether the chord has its seventh: Glag's chords say; the scale's always do) */
	fprintf(study_fp, ",%d]", E.out.gchord ? (E.out.chord_n >= 4 || (E.out.chord_col & (1u << 11))) : 1);
}
static void study_note(int kind, float midi, float len, float amp, int timbre)
{
	const ll_event *ev = study_ev;
	if (!study_nf)
		return;
	const float t = (ev ? study_t : study_now) - study_t0;
	char part;
	int v = 0;
	if (kind == 3 && !(ev && ev->type == LL_EV_NOTE && (ev->flags & LL_EVF_ANSWER)))
		return;                                 /* (the comping's chords: not a line) */
	if (ev && ev->type == LL_EV_NOTE) {
		if (ev->flags & LL_EVF_ANSWER)
			part = 'a';
		else if (ev->flags & LL_EVF_MELODY)
			part = 'm';
		else {
			part = kind == 2 ? 'b' : 'r';
			v = ev->voice & 3;
		}
	} else if (kind == 2)
		part = 'b';
	else
		part = ev && ev->type == LL_EV_STEP ? 'f' : 'x';
	fprintf(study_nf, "%s[%.3f,%.3f,%.2f,%.2f,\"%c\",%d,%d", study_n++ ? "," : "", (double)t, (double)len,
		(double)midi, (double)amp, part, v, timbre);
	if (part == 'm') {
		/* the writer's part (1 motif, 2 again, 3 answer), its long tone's role (0 third, 1 seventh,
		 * 2 fifth, 3 colour), the motif's steps into it, held (a phrase's last), an ornament */
		fprintf(study_nf, ",%d,%d,\"", E.m_part, E.m_role);
		for (int k = 0; k < E.m_mn && k < 8; k++)
			fprintf(study_nf, "%s%d", k ? " " : "", E.m_moff[k]);
		fprintf(study_nf, "\",%d,%d", (ev->flags & LL_EVF_PHRASE) != 0, (ev->flags & LL_EVF_ORN) != 0);
	}
	fputc(']', study_nf);
}
static int render_tick(float *L, float *R, const float f[4]);
/* v17 -score FILE: for the score sheet (tools/score.py), one JSON object a line: each chord
 * ("c": its tones as MIDI, the key, the mode, where the arc and the song are), each bar's start
 * ("b"), and every note the synth starts ("n": its part as the study tags it, the comping's
 * chord notes "c" too) */
static FILE *score_fp;
static float score_bp = 2.0f;
static int score_due;
static void score_where(void)
{
	fprintf(score_fp, ",\"sec\":%d,\"world\":%d,\"round\":%d,\"glue\":%d,\"key\":%d,\"mode\":\"%s\",\"prog\":\"%s\"",
		E.out.section, E.out.world, E.out.arc_loop, E.out.glue, E.out.key, MODE3[E.out.family][E.out.scale],
		E.out.prog >= 0 ? LL_PROG_NAME[E.out.prog] : "");
	fprintf(score_fp, ",\"harm\":%d,\"gch\":%d,\"root\":%d,\"iv\":[%d,%d,%d,%d],\"cn\":%d,\"col\":%d", E.out.harmony, E.out.gchord,
		E.out.chord_root, E.out.chord_iv[0], E.out.chord_iv[1], E.out.chord_iv[2], E.out.chord_iv[3], E.out.chord_n, E.out.chord_col);
}
static void score_chord(float t)
{
	fprintf(score_fp, "{\"k\":\"c\",\"t\":%.3f,\"tones\":[", (double)t);
	for (int k = 0; k < 7; k++)
		fprintf(score_fp, "%s%d", k ? "," : "", ll_midi(&E, E.out.chord + k));
	fprintf(score_fp, "],\"sev\":%d", E.out.gchord ? (E.out.chord_n >= 4 || (E.out.chord_col & (1u << 11))) : 1);
	score_where();
	fprintf(score_fp, "}\n");
}
static void score_note(int kind, float midi, float len, float amp, int timbre)
{
	(void)timbre;
	const ll_event *ev = study_ev;
	char part;
	int v = 0;
	if (ev && ev->type == LL_EV_NOTE) {
		if (ev->flags & LL_EVF_ANSWER)
			part = 'a';
		else if (ev->flags & LL_EVF_MELODY)
			part = 'm';
		else if (kind == 3)
			part = 'c';
		else {
			part = kind == 2 ? 'b' : 'r';
			v = ev->voice & 3;
		}
	} else if (kind == 2)
		part = 'b';
	else if (kind == 3)
		part = 'c';
	else
		part = ev && ev->type == LL_EV_STEP ? 'f' : 'x';
	fprintf(score_fp, "{\"k\":\"n\",\"t\":%.3f,\"len\":%.3f,\"m\":%.2f,\"a\":%.3f,\"p\":\"%c\",\"v\":%d,\"kind\":%d",
		(double)(ev ? study_t : study_now), (double)len, (double)midi, (double)amp, part, v, kind);
	if (part == 'm')
		fprintf(score_fp, ",\"mp\":%d,\"orn\":%d", E.m_part, (ev->flags & LL_EVF_ORN) != 0);
	score_where();
	fprintf(score_fp, "}\n");
}
/* v14: each harbor's visit, round by round (home, bolder, boldest, home again): an entry
 * each, its times from the round's start */
static int study(float secs, float ts, unsigned seed, const char *path)
{
	(void)secs;
	FILE *out = fopen(path, "w");
	if (!out)
		return 1;
	ls_note_hook = study_note;
	fprintf(out, "[");
	for (int h = 0; h < 16; h++) {
		patch q;
		patch_default(&q);
		q.seed = seed;
		q.time_scale = ts;
		for (int i = 0; i < 4; i++)
			q.f[i] = (float)((h >> (3 - i)) & 1);
		start(&q);
		float L[TICK], R[TICK];
		study_fp = study_nf = NULL;
		study_t0 = 0.0f;
		render_tick(L, R, q.f);                   /* (the key and the scale once latched) */
		int t = 1;
		for (int round = 0; round < 4; round++) {
			study_n = study_cn = 0;
			study_grid = 0.0f;
			study_t0 = round ? (float)t * 0.01f : 0.0f;
			fprintf(out, "%s\n{\"h\":%d,\"name\":\"%s\",\"melody\":%.2f,\"round\":%d,\"adv\":%.2f,"
				"\"arc\":%d,\"kmove\":%d,\"arc_s\":%.1f,\"chords\":[", h || round ? "," : "", h,
				LL_HARBOR_NAME[h], (double)LL_HARBOR_MELODY[h], round, (double)E.out.adventure,
				E.out.arc_shape, E.out.kmove, (double)E.out.arc_s);
			study_fp = out;
			study_chord(study_t0);
			study_nf = tmpfile();
			if (!study_nf)
				return 1;
			const int t_end = t + (int)(3000.0f * 100.0f);
			for (; t < t_end && E.out.arc_loop == round; t++) {
				study_now = (float)t * 0.01f;
				render_tick(L, R, q.f);
			}
			fprintf(out, "],\"grid\":%.4f,\"bar\":%d,\"prog\":\"%s\",\"notes\":[", (double)study_grid,
				E.out.bar_len, E.out.prog >= 0 ? LL_PROG_NAME[E.out.prog] : "");
			rewind(study_nf);
			int c;
			while ((c = fgetc(study_nf)) != EOF)
				fputc(c, out);
			fclose(study_nf);
			study_nf = NULL;
			study_fp = NULL;
			fprintf(out, "]}");
		}
	}
	fprintf(out, "\n]\n");
	fclose(out);
	ls_note_hook = NULL;
	return 0;
}
static int n_end, n_home, show_arp;
static int n_mel, n_ans, show_mel, show_glog, n_arp[4], s_arp[4], x_arp[4];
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
		study_ev = &ev[i];
		study_t = ((float)ev[i].tick + ev[i].frac) / E.cfg.tick_hz;
		if (study_fp && ev[i].type == LL_EV_CHORD)
			study_chord(study_t);
		if (study_fp && ev[i].type == LL_EV_STEP && ev[i].gap > 0.0f)
			study_grid = ev[i].gap;
		if (score_fp && ev[i].type == LL_EV_CHORD)
			score_chord(study_t);
		if (score_fp && ev[i].type == LL_EV_STEP) {
			/* (the engine's bar_pos already reads the next step's place: the bar starts on the
			 * step after it wraps) */
			if (score_due) {
				score_due = 0;
				fprintf(score_fp, "{\"k\":\"b\",\"t\":%.3f,\"bar_len\":%d", (double)study_t, E.out.bar_len);
				score_where();
				fprintf(score_fp, "}\n");
			}
			if (E.out.bar_pos < score_bp)
				score_due = 1;
			score_bp = E.out.bar_pos;
		}
		ls_event(&ev[i]);
		study_ev = NULL;
		n_mel += ev[i].type == LL_EV_NOTE && (ev[i].flags & LL_EVF_MELODY) && !(ev[i].flags & LL_EVF_ANSWER);
		if (show_mel && ev[i].type == LL_EV_NOTE && (ev[i].flags & LL_EVF_MELODY)) {
			static const char *const NN[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
			printf("%7.2f %s %-3s%d len %.2f vel %.2f part %d arc %.2f chord %d%s%s\n",
				((float)ev[i].tick + ev[i].frac) / E.cfg.tick_hz, ev[i].flags & LL_EVF_ANSWER ? "  answer" : "melody",
				NN[ev[i].note % 12], ev[i].note / 12 - 1, ev[i].length, ev[i].vel, E.out.mel_part, E.out.arc,
				E.out.chord_root, ev[i].flags & LL_EVF_ORN ? " orn" : "", ev[i].flags & LL_EVF_PHRASE ? " held" : "");
		}
		if (show_arp && ev[i].type == LL_EV_NOTE && !(ev[i].flags & LL_EVF_MELODY))
			printf("%7.2f arp v%d %d%s\n", ((float)ev[i].tick + ev[i].frac) / E.cfg.tick_hz, ev[i].voice & 3,
				ev[i].note, ev[i].flags & LL_EVF_RATCHET ? " r" : "");
		if (show_mel && ev[i].type == LL_EV_CHORD)
			printf("%7.2f chord degree %d key %d\n", ((float)ev[i].tick + ev[i].frac) / E.cfg.tick_hz,
				ev[i].degree, E.out.key);
		if (ev[i].type == LL_EV_NOTE && (ev[i].voice & 3) && !(ev[i].flags & (LL_EVF_MELODY | LL_EVF_RATCHET)) &&
			((ev[i].flags & LL_EVF_PHRASE) || ev[i].gap > 0.6f)) {
			n_end++;                           /* v10: lines' last notes, and how many land home */
			n_home += ev[i].note % 12 == ll_midi(&E, E.out.chord) % 12;
		}
		n_ans += ev[i].type == LL_EV_NOTE && (ev[i].flags & LL_EVF_ANSWER) != 0;
		if (ev[i].type == LL_EV_NOTE && !(ev[i].flags & LL_EVF_MELODY))
			{ n_arp[ev[i].voice & 3]++; s_arp[ev[i].voice & 3] += ev[i].note; if (ev[i].note > x_arp[ev[i].voice & 3]) x_arp[ev[i].voice & 3] = ev[i].note; }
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

static const char *shed_names(int m)
{
	static char b[96];
	static const char *const N[LS_NLY] = {"space", "drone", "lead", "bass", "comp", "kit", "hats",
		"wind", "shapers", "glue", "lead2", "2 voices"};
	b[0] = 0;
	for (int k = 0; k < LS_NLY; k++)
		if ((m >> k) & 1) {
			strcat(b, b[0] ? "," : "shed ");
			strcat(b, N[k]);
		}
	return b;
}
typedef struct { double peak, sum, n, clip, nan, notes, hits; 	double voices, load, loadb;
	int vmax, shed;
	double ly[LS_NLY], nly;
} stats;

static float to_f[4], to_at = -1.0f;            /* -to: the faders move there at -at seconds */
static float tsto = 0.0f, tsto_at = -1.0f;
static int glue_was;      /* v10, -tsto: the time rocker moves at a time */
static void run(const patch *p, float secs, FILE *wav, stats *s)
{
	start(p);
	memset(s, 0, sizeof *s);
	n_mel = n_ans = 0;
	const int ticks = (int)(secs * 100.0f);
	float L[TICK], R[TICK];
	for (int t = 0; t < ticks; t++) {
		if (tsto_at >= 0.0f && t == (int)(tsto_at * 100.0f)) {
			E.out.time_scale = tsto;
			if (show_glog)
				printf("%7.2f time x%.3f\n", (double)tsto_at, (double)tsto);
		}
		if (show_glog == 2 && E.out.wglue != glue_was) {
			glue_was = E.out.wglue;
			printf("%7.2f glue %d to %d (every %d)\n", (double)t * 0.01, E.out.wglue, E.out.wglue_to, E.out.every);
		}
		study_now = (float)t * 0.01f;
		render_tick(L, R, to_at >= 0.0f && (float)t >= to_at * 100.0f ? to_f : p->f);
		s->hits += ls_log_n();
		if (show_glog) {
			static const char *const LN[11] = {"kick", "snare", "clap", "hat", "ohat", "ride", "rim", "tom",
				"brush", "bass", "comp"};
			const float *g = ls_log();
			for (int k = 0; k < ls_log_n(); k++)
				if (g[5 * k + 1] < 9.0f || show_glog > 1)
					printf("%7.2f bar %3d %-6s %.2f  m %.0f\n", g[5 * k], (int)(E.step_n / 8u), LN[(int)g[5 * k + 1]], g[5 * k + 3], g[5 * k + 2]);
		}
		ls_log_clear();
		const int v = ls_voices(-1);
		s->voices += v;
		s->vmax = v > s->vmax ? v : s->vmax;
		if (t >= 200) {                            /* the device's load, Glag's points */
			const float *ld = ls_load();
			s->load = ld[0] > s->load ? ld[0] : s->load;
			s->loadb = ld[3] > s->loadb ? ld[3] : s->loadb;
			s->shed = (int)ld[2];          /* (as it ends) */
			for (int k = 0; k < LS_NLY; k++)
				s->ly[k] += ld[4 + k];
			s->nly++;
		}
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
		else if (!strcmp(argv[i], "-noorn")) ls_ornaments(0);   /* (v15: v14's lines, no ornaments) */
		else if (!strcmp(argv[i], "-v3")) p.cfg.grid_lock = p.cfg.phrasing = p.cfg.gchords = 0;
		else if (!strcmp(argv[i], "-harbors")) harbors = 1;
		else if (!strcmp(argv[i], "-mel")) show_mel = 1;
		else if (!strcmp(argv[i], "-arps")) show_arp = 1;
		else if (!strcmp(argv[i], "-glog")) show_glog = 1;
		else if (!strcmp(argv[i], "-glog2")) show_glog = 2;
		else if (!strcmp(argv[i], "-load")) show_load = 1;
		else if (!strcmp(argv[i], "-mute") && i + 1 < argc) mute_bits = atoi(argv[++i]);   /* 1 drone 2 lead 4 bass 8 groove */
		else if (!strcmp(argv[i], "-times")) harbors = 3;
		else if (!strcmp(argv[i], "-to") && i + 2 < argc) {
			sscanf(argv[++i], "%f,%f,%f,%f", &to_f[0], &to_f[1], &to_f[2], &to_f[3]);
			to_at = (float)atof(argv[++i]);
		}
		else if (!strcmp(argv[i], "-tsto") && i + 2 < argc) {
			tsto = (float)atof(argv[++i]);
			tsto_at = (float)atof(argv[++i]);
		}
		else if (!strcmp(argv[i], "-ts") && i + 1 < argc) p.time_scale = (float)atof(argv[++i]);
		else if (!strcmp(argv[i], "-score") && i + 1 < argc) {
			score_fp = fopen(argv[++i], "w");
			if (!score_fp)
				return 1;
			ls_note_hook = score_note;
		}
		else if (!strcmp(argv[i], "-study") && i + 1 < argc)
			return study(secs, p.time_scale, p.seed, argv[++i]);
	}
	stats s;
	for (int pass = 0; harbors && pass < harbors; pass++) {
		static const float TS[3] = {0.125f, 1.0f, 8.0f};
		if (harbors == 3)
			p.time_scale = TS[pass];
		printf("%s%-16s %7s %7s %5s %4s %8s %7s %8s %6s %6s %13s  time x%g\n", pass ? "\n" : "", "", "peak", "rms dB",
			"clip", "NaN", "groove/s", "core %", "voices", "mel/s", "ans/s", "load (before)", p.time_scale);
		for (int c = 0; c <= 16; c++) {
			patch q = p;
			for (int i = 0; i < 4; i++)
				q.f[i] = c == 16 ? 0.5f : (float)((c >> (3 - i)) & 1);
			const clock_t c0 = clock();
			run(&q, secs, NULL, &s);
			const double core = 100.0 * (double)(clock() - c0) / CLOCKS_PER_SEC / secs;   /* of one core, here */
			const double rms = sqrt(s.sum / (s.n > 0 ? s.n : 1));
			printf("%d%d%d%d %-11s %7.3f %7.1f %5.0f %4.0f %8.1f %7.2f %5.1f/%-2d %6.2f %6.2f %5.1f (%5.1f) %s\n", (int)q.f[0], (int)q.f[1], (int)q.f[2], (int)q.f[3],
				c == 16 ? "open water" : LL_HARBOR_NAME[c], s.peak, 20.0 * log10(rms + 1e-12), s.clip, s.nan,
				s.hits / secs, core, s.voices / (secs * 100.0f), s.vmax, n_mel / secs, n_ans / secs, s.load, s.loadb,
				shed_names(s.shed));
			if (show_load) {
				static const char *const N[LS_NLY] = {"space", "drone", "lead", "bass", "comp", "kit",
					"hats", "wind", "shape", "glue", "lead2", "poly"};
				printf("     ");
				for (int k = 0; k < LS_NLY; k++)
					printf(" %s %.1f", N[k], s.ly[k] / (s.nly > 0 ? s.nly : 1));
				printf("\n");
			}
		}
	}
	if (harbors)
		return 0;
	FILE *wav = out ? fopen(out, "wb") : NULL;
	if (wav)
		wav_header(wav, (unsigned)(secs * 100.0f) * TICK);
	const clock_t c0 = clock();
	run(&p, secs, wav, &s);
	const double core = 100.0 * (double)(clock() - c0) / CLOCKS_PER_SEC / secs;
	if (wav)
		fclose(wav);
	if (score_fp)
		fclose(score_fp);
	if (show_load)                              /* v10: the load, and the synth's cost here */
		printf("load %.1f points at most (%.1f asked) %s; %.2f %% of a core here%s\n", s.load, s.loadb,
			shed_names(s.shed), core, wav ? " (with the file)" : "");
	printf("peak %.3f  rms %.1f dB  clipped %.0f  NaN %.0f  groove hits %.0f\n", s.peak,
		20.0 * log10(sqrt(s.sum / (s.n > 0 ? s.n : 1)) + 1e-12), s.clip, s.nan, s.hits);
	printf("arp notes by voice %d %d %d %d  melody %d  answers %d\n", n_arp[0], n_arp[1], n_arp[2], n_arp[3], n_mel, n_ans);
	printf("line endings (a phrase's last, or before a long gap) %d, on the chord's root %d\n", n_end, n_home);
	for (int v = 0; v < 4; v++)
		if (n_arp[v])
			printf("  voice %d: mean MIDI %.1f, top %d (before the synth's octave)\n", v, (double)s_arp[v] / n_arp[v], x_arp[v]);
	return 0;
}

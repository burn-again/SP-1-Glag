/* SPDX-License-Identifier: MIT
 * The browser page's glue: the Living LFO engine (unchanged) and the page's synth, compiled to
 * WebAssembly. The page calls lw_render() once per control tick from its AudioWorklet: one
 * tick of the engine, then 480 samples at 48 kHz with each event started at its own sample
 * (tick + frac), as Glag's 1 ms sub-blocks would place it. lw_step() is the same tick without
 * the sound, for the page's silent preview.
 *
 * The settings (config, note source, time scale, play) are kept here too, so lw_init() can
 * start again from a seed with the same settings: a patch code plays the same every time. */
#include <stdint.h>
#include <stddef.h>
#include "living_lfo.h"
#include "ll_synth.h"

#define EXPORT __attribute__((visibility("default")))

void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
void *memmove(void *d, const void *s, size_t n)
{
	unsigned char *p = d;
	const unsigned char *q = s;
	if (p < q)
		while (n--) *p++ = *q++;
	else
		while (n--) p[n] = q[n];
	return d;
}

#define TICK 480                 /* samples a tick: 48 kHz / 100 Hz */
#define LOGN 512
#define LOGW 8
#define NST 128

static ll_engine E;
static ll_config C;
static int have_c, src_sel, play_sel = 1;
static float ts_sel = 1.0f;
static ll_event ev[LL_MAX_EVENTS];
static float fader[LL_NV] = {0.5f, 0.5f, 0.5f, 0.5f};
static float pcm[2 * TICK];
/* The page reads these. st: see lw_state(). log: one row of LOGW per event since the page last
 * read it: time (s), type, voice, flags, note (CHORD: degree; STEP: step), note2, vel, length. */
static float st[NST];
static float logb[LOGN * LOGW];
static int logn;

static void conf(void)
{
	if (have_c)
		return;
	ll_config_default(&C);
	C.harbor_modes = 1;              /* the page's default: each harbor its mode and chords */
	have_c = 1;
}

EXPORT void lw_init(uint32_t seed)
{
	conf();
	ll_init(&E, &C, seed);
	ll_source_set(&E, src_sel);
	E.out.time_scale = ts_sel;
	ll_play(&E, play_sel);
	ls_init(seed ^ 0xA5A5A5A5u);
	logn = 0;
}

EXPORT void lw_faders(float f1, float f2, float f3, float f4)
{
	fader[0] = f1;
	fader[1] = f2;
	fader[2] = f3;
	fader[3] = f4;
}

EXPORT void lw_kick(int v) { ll_kick(&E, v); }
EXPORT void lw_freeze(int v) { ll_freeze(&E, v); }
EXPORT void lw_time(int dir) { ll_time_step(&E, dir); ts_sel = E.out.time_scale; }
EXPORT void lw_time_set(float ts)
{
	ts_sel = ts < 0.125f ? 0.125f : ts > 8.0f ? 8.0f : ts;
	E.out.time_scale = ts_sel;
}
EXPORT void lw_source_cycle(int dir) { ll_source_cycle(&E, dir); src_sel = E.src_type; }
EXPORT void lw_source(int s) { ll_source_set(&E, s); src_sel = E.src_type; }
EXPORT void lw_play(int on) { play_sel = on ? 1 : 0; ll_play(&E, play_sel); }
EXPORT void lw_volume(float v) { ls_volume(v); }

/* config, live and kept for lw_init(): 0 shape, 1 gap generator, 2 lambda mode, 3 dyads,
 * 4 scale, 5 key, 6 spread threshold, 7 shared source, 8 the mode follows the harbor */
EXPORT void lw_cfg(int k, float v)
{
	conf();
	for (int pass = 0; pass < 2; pass++) {
		ll_config *c = pass ? &E.cfg : &C;
		switch (k) {
		case 0: c->shape = (int)v % LL_NSHAPE; break;
		case 1: c->gapgen = (int)v % LL_NGAP; break;
		case 2: c->lambda_mode = (int)v ? LL_LAMBDA_MONO : LL_LAMBDA_WILD; break;
		case 3: c->dyads = (int)v ? 1 : 0; break;
		case 4: c->scale = (int)v % 7; break;
		case 5: c->key = (int)v; break;
		case 6: c->spread_threshold = v < 0.05f ? 0.05f : v > 0.99f ? 0.99f : v; break;
		case 7: c->source_shared = (int)v ? 1 : 0; break;
		case 8:
			if (pass && (int)v && !c->harbor_modes)
				E.chord_due = 1;     /* the harbor's progression from the next bar */
			c->harbor_modes = (int)v ? 1 : 0;
			break;
		default: break;
		}
	}
	if (k == 4 || k == 8)
		E.out.scale = E.cfg.harbor_modes && E.out.harbor >= 0 ? LL_HARBOR_MODE[E.out.harbor] : E.cfg.scale;
}

static int tick(void)
{
	ll_faders(&E, fader);
	const int n = ll_tick(&E, ev, LL_MAX_EVENTS);
	for (int i = 0; i < n && logn < LOGN; i++) {
		float *r = &logb[logn++ * LOGW];
		r[0] = ((float)ev[i].tick + ev[i].frac) / E.cfg.tick_hz;
		r[1] = ev[i].type;
		r[2] = ev[i].voice;
		r[3] = ev[i].flags;
		r[4] = ev[i].type == LL_EV_CHORD ? ev[i].degree : ev[i].type == LL_EV_STEP ? ev[i].value : ev[i].note;
		r[5] = ev[i].note2;
		r[6] = ev[i].vel;
		r[7] = ev[i].type == LL_EV_STEP ? ev[i].gap : ev[i].length;
	}
	return n;
}

/* one tick and its 480 samples; returns the interleaved stereo buffer */
EXPORT float *lw_render(void)
{
	const int n = tick();
	ls_control(&E);
	static float L[TICK], R[TICK];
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
	for (int i = 0; i < TICK; i++) {
		pcm[2 * i] = L[i];
		pcm[2 * i + 1] = R[i];
	}
	return pcm;
}

EXPORT int lw_step(void)
{
	const int n = tick();
	ls_control(&E);                  /* the sound table's blend, for the page */
	return n;
}

/* the page's view, after a tick:
 *   0-3 x   4-7 w   8 wg   9-12 lfo   13-16 phase   17-20 rate (Hz)   21 coupling
 *   22-34 live parameters   35-47 the harbor blend alone   48 lambda   49 zeta t   50 |zeta|
 *   51 chord (degree)   52 faders up   53 drone muted   54 time scale   55 playing
 *   56-59 track LEDs (0..255)   60-63 side LEDs   64 source   65-68 frozen   69 time (s)
 *   70 output level   71-74 depth   75 dropped events   76 key   77 the mode in use
 *   78 nearest harbor   79 mode follows harbor   80 grid steps   81 progression position
 *   82-97 the blend's weight on each harbor */
EXPORT float *lw_state(void)
{
	const ll_out *o = &E.out;
	for (int i = 0; i < LL_NV; i++) {
		st[i] = o->x[i];
		st[4 + i] = o->w[i];
		st[9 + i] = o->lfo[i];
		st[13 + i] = o->phase[i];
		st[17 + i] = o->rate[i];
		st[56 + i] = o->led_track[i];
		st[60 + i] = o->led_side[i];
		st[65 + i] = (float)E.frozen[i];
		st[71 + i] = o->depth[i];
	}
	st[8] = o->wg;
	st[21] = o->coupling;
	for (int k = 0; k < LL_NP; k++) {
		st[22 + k] = o->p[k];
		st[35 + k] = o->base[k];
	}
	st[48] = o->lambda;
	st[49] = o->zeta_t;
	st[50] = o->zeta_mag;
	st[51] = (float)o->chord;
	st[52] = (float)o->up;
	st[53] = (float)o->drone_mute;
	st[54] = o->time_scale;
	st[55] = (float)o->playing;
	st[64] = (float)E.src_type;
	st[69] = (float)E.tick / E.cfg.tick_hz;
	st[70] = ls_level();
	st[75] = (float)E.dropped;
	st[76] = (float)E.cfg.key;
	st[77] = (float)o->scale;
	st[78] = (float)o->harbor;
	st[79] = (float)E.cfg.harbor_modes;
	st[80] = (float)E.step_n;
	st[81] = (float)E.prog_i;
	for (int c = 0; c < 16; c++)
		st[82 + c] = o->wt[c];
	return st;
}

EXPORT float *lw_log(void) { return logb; }
EXPORT int lw_log_n(void) { return logn; }
EXPORT void lw_log_clear(void) { logn = 0; }

/* the sound table's blend now (S_N values) and its column names, one a line */
EXPORT const float *lw_sound(void) { return ls_sound(); }
EXPORT int lw_sound_n(void) { return S_N; }
EXPORT const char *lw_names(void) { return ls_names(); }
/* what the groove played: rows of 5 (time, lane, note, vel, length), see ll_synth.h */
EXPORT const float *lw_glog(void) { return ls_log(); }
EXPORT int lw_glog_n(void) { return ls_log_n(); }
EXPORT void lw_glog_clear(void) { ls_log_clear(); }

/* SPDX-License-Identifier: MIT
 * The browser page's glue: the Living LFO engine (unchanged) and the page's synth, compiled to
 * WebAssembly. The page calls lw_render() once per control tick from its AudioWorklet: one
 * tick of the engine, then 480 samples at 48 kHz with each event started at its own sample
 * (tick + frac), as Glag's 1 ms sub-blocks would place it. lw_step() is the same tick without
 * the sound, for the page's silent preview. */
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

static ll_engine E;
static ll_event ev[LL_MAX_EVENTS];
static float fader[LL_NV] = {0.5f, 0.5f, 0.5f, 0.5f};
static float pcm[2 * TICK];
/* The page reads these. st: see lw_state(). log: one row of LOGW per event since the page last
 * read it: time (s), type, voice, flags, note, note2, vel, length. */
static float st[96];
static float logb[LOGN * LOGW];
static int logn;

EXPORT void lw_init(uint32_t seed)
{
	ll_init(&E, NULL, seed);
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
EXPORT void lw_time(int dir) { ll_time_step(&E, dir); }
EXPORT void lw_source_cycle(int dir) { ll_source_cycle(&E, dir); }
EXPORT void lw_source(int s) { ll_source_set(&E, s); }
EXPORT void lw_play(int on) { ll_play(&E, on); }
EXPORT void lw_volume(float v) { ls_volume(v); }

/* config, live: 0 shape, 1 gap generator, 2 lambda mode, 3 dyads, 4 scale, 5 key,
 * 6 spread threshold, 7 shared source */
EXPORT void lw_cfg(int k, float v)
{
	ll_config *c = &E.cfg;
	switch (k) {
	case 0: c->shape = (int)v % LL_NSHAPE; break;
	case 1: c->gapgen = (int)v % LL_NGAP; break;
	case 2: c->lambda_mode = (int)v ? LL_LAMBDA_MONO : LL_LAMBDA_WILD; break;
	case 3: c->dyads = (int)v ? 1 : 0; break;
	case 4: c->scale = (int)v % 7; break;
	case 5: c->key = (int)v; break;
	case 6: c->spread_threshold = v < 0.05f ? 0.05f : v > 0.99f ? 0.99f : v; break;
	case 7: c->source_shared = (int)v ? 1 : 0; break;
	default: break;
	}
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
		r[4] = ev[i].type == LL_EV_CHORD ? ev[i].degree : ev[i].note;
		r[5] = ev[i].note2;
		r[6] = ev[i].vel;
		r[7] = ev[i].length;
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
		ls_event(&ev[i]);
	}
	ls_render(L + pos, R + pos, TICK - pos);
	for (int i = 0; i < TICK; i++) {
		pcm[2 * i] = L[i];
		pcm[2 * i + 1] = R[i];
	}
	return pcm;
}

EXPORT int lw_step(void) { return tick(); }

/* the page's view, after a tick:
 *   0-3 x   4-7 w   8 wg   9-12 lfo   13-16 phase   17-20 rate (Hz)   21 coupling
 *   22-32 live parameters   33-43 the harbor blend alone   44 lambda   45 zeta t   46 |zeta|
 *   47 chord (degree)   48 faders up   49 drone muted   50 time scale   51 playing
 *   52-55 track LEDs (0..255)   56-59 side LEDs   60 source   61-64 frozen   65 time (s)
 *   66 output level   67-70 depth   71 dropped events   72 key   73 scale */
EXPORT float *lw_state(void)
{
	const ll_out *o = &E.out;
	for (int i = 0; i < LL_NV; i++) {
		st[i] = o->x[i];
		st[4 + i] = o->w[i];
		st[9 + i] = o->lfo[i];
		st[13 + i] = o->phase[i];
		st[17 + i] = o->rate[i];
		st[52 + i] = o->led_track[i];
		st[56 + i] = o->led_side[i];
		st[61 + i] = (float)E.frozen[i];
		st[67 + i] = o->depth[i];
	}
	st[8] = o->wg;
	st[21] = o->coupling;
	for (int k = 0; k < LL_NP; k++) {
		st[22 + k] = o->p[k];
		st[33 + k] = o->base[k];
	}
	st[44] = o->lambda;
	st[45] = o->zeta_t;
	st[46] = o->zeta_mag;
	st[47] = (float)o->chord;
	st[48] = (float)o->up;
	st[49] = (float)o->drone_mute;
	st[50] = o->time_scale;
	st[51] = (float)o->playing;
	st[60] = (float)E.src_type;
	st[65] = (float)E.tick / E.cfg.tick_hz;
	st[66] = ls_level();
	st[71] = (float)E.dropped;
	st[72] = (float)E.cfg.key;
	st[73] = (float)E.cfg.scale;
	return st;
}

EXPORT float *lw_log(void) { return logb; }
EXPORT int lw_log_n(void) { return logn; }
EXPORT void lw_log_clear(void) { logn = 0; }

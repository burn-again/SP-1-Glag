/* SPDX-License-Identifier: MIT
 * The browser page's glue: the Living LFO engine (unchanged) and the page's synth, compiled to
 * WebAssembly. The page calls lw_render() once per control tick from its AudioWorklet: one
 * tick of the engine, then 480 samples at 48 kHz with each event started at its own sample
 * (tick + frac), as Glag's 1 ms sub-blocks would place it. lw_step() is the same tick without
 * the sound, for the page's silent preview.
 *
 * The settings (config, note source, time scale, play) are kept here too, so lw_init() can
 * start again from a seed with the same settings: a patch code plays the same every time.
 * v3: the page's defaults latch each harbor's key, scale and mode for 16 s, roll the motion
 * on each hit, and let the time rocker shape the envelopes and the rhythm. T1 hold, T2 roll,
 * T3 lock, T4 drop; shift + T mutes a layer.
 * v4: the page also keeps the arp on a steady grid, plays in phrases where a harbor asks, and
 * plays Glag's chords and song forms; T1-T4 are scenes (lw_scene_*), each keeping the layers'
 * mutes and the drop as they were when it was saved. */
#include <stdint.h>
#include <stddef.h>
#include "living_lfo.h"
#include "ll_synth.h"

#define EXPORT __attribute__((visibility("default")))

void *memset(void *d, int c, size_t n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
int memcmp(const void *a, const void *b, size_t n)   /* (v19: the Glag engine's) */
{
	const unsigned char *p = a, *q = b;
	for (; n; n--, p++, q++)
		if (*p != *q)
			return *p - *q;
	return 0;
}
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
#define NST 196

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
/* v5: each chord as it starts, for the page's MIDI: time (s), tones, then up to six MIDI notes
 * voiced from the root in the octave over C3 (Glag's chords: its 7th and colours over it) */
#define CHLN 64
static float chl[CHLN * 8];
static int chln;
/* the layers' mutes and the drop as the page set them; each scene's (and the faders' own) */
static int mute_on[4], drop_on;
static int sc_mute[LL_NSCENE + 1][4], sc_drop[LL_NSCENE + 1];

static void conf(void)
{
	if (have_c)
		return;
	ll_config_default(&C);
	C.harbor_modes = 2;              /* the page's default: each harbor its key, scale, chords */
	C.latch_s = 16.0f;
	C.roll = 1;
	C.time_shapes = 1;
	C.grid_lock = 1;                 /* v4: the rhythm on a steady grid */
	C.phrasing = 1;                  /* v4: phrases and breaths where a harbor asks */
	C.gchords = 1;                   /* v4: Glag's chords and song forms */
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
	chln = 0;
	drop_on = 0;
	for (int k = 0; k <= LL_NSCENE; k++) {
		sc_drop[k] = 0;
		for (int i = 0; i < 4; i++)
			sc_mute[k][i] = mute_on[i] = 0;
	}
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
EXPORT int lw_part_timbre(int p) { return ls_part_timbre(p); }
EXPORT void lw_part_set(int h, int p, float db, float cut, float env) { ls_part_set(h, p, db, cut, env); }
EXPORT void lw_hold(int on) { ll_hold(&E, on); }
EXPORT void lw_reroll(void) { ll_reroll(&E); }
EXPORT void lw_lock(int on) { ll_lock(&E, on); }
EXPORT void lw_drop(int on) { drop_on = on ? 1 : 0; ls_drop(on); }
EXPORT void lw_mute(int layer, int on)
{
	if (layer >= 0 && layer < 4)
		mute_on[layer] = on ? 1 : 0;
	ls_mute(layer, on);
}

/* scenes: T1-T4. Saved with the layers' mutes and the drop; going to one (or home to the
 * faders) brings those back when its state takes over, halfway through the morph */
static void sc_keep(int k)
{
	for (int i = 0; i < 4; i++)
		sc_mute[k][i] = mute_on[i];
	sc_drop[k] = drop_on;
}
static void sc_apply(int k)
{
	for (int i = 0; i < 4; i++)
		if (sc_mute[k][i] != mute_on[i])
			lw_mute(i, sc_mute[k][i]);
	if (sc_drop[k] != drop_on)
		lw_drop(sc_drop[k]);
}
EXPORT void lw_scene_save(int k)
{
	if (k < 0 || k >= LL_NSCENE)
		return;
	ll_scene_save(&E, k);
	sc_keep(k);
}
EXPORT void lw_scene_go(int k)
{
	if (E.out.scene_at < 0 && E.out.scene_to == -2)
		sc_keep(LL_NSCENE);              /* (the faders' own, for coming home) */
	ll_scene_go(&E, k);
}
EXPORT void lw_scene_home(void) { ll_scene_home(&E); }
EXPORT void lw_scene_clear(int k) { ll_scene_clear(&E, k); }
/* a scene for a patch code: 26 numbers (see lw_scene_put); valid 0 when empty */
static float scb[32];
EXPORT float *lw_scene_get(int k)
{
	for (int i = 0; i < 32; i++)
		scb[i] = 0.0f;
	const ll_scene *s = ll_scene_get(&E, k);
	if (!s || !s->valid)
		return scb;
	const float v[26] = {1.0f, s->held, s->locked, s->pat_len, s->src, s->shape, s->gap, s->family,
		s->mode, s->harbor, s->harmony, s->spread, s->prog_a, s->prog_b, s->key, s->x[0], s->x[1],
		s->x[2], s->x[3], s->ts, s->thr, (float)s->rolls,
		(float)sc_mute[k][0] + 2.0f * (float)sc_mute[k][1] + 4.0f * (float)sc_mute[k][2] +
		8.0f * (float)sc_mute[k][3], (float)sc_drop[k], 0.0f, 0.0f};
	for (int i = 0; i < 26; i++)
		scb[i] = v[i];
	return scb;
}
EXPORT float *lw_scene_buf(void) { return scb; }
/* put scene k from lw_scene_buf()'s 26 numbers (the page writes them there first) */
EXPORT void lw_scene_put(int k)
{
	if (k < 0 || k >= LL_NSCENE)
		return;
	ll_scene s;
	unsigned char *z = (unsigned char *)&s;
	for (unsigned i = 0; i < sizeof s; i++)
		z[i] = 0;
	const float *v = scb;
	if (v[0] < 0.5f) {
		ll_scene_clear(&E, k);
		return;
	}
	s.valid = 1;
	s.held = (uint8_t)(v[1] > 0.5f);
	s.locked = (uint8_t)(v[2] > 0.5f);
	s.pat_len = (uint8_t)v[3];
	s.src = (uint8_t)v[4];
	s.shape = (uint8_t)v[5];
	s.gap = (uint8_t)v[6];
	s.family = (uint8_t)v[7];
	s.mode = (uint8_t)v[8];
	s.harbor = (int8_t)v[9];
	s.harmony = (int8_t)v[10];
	s.spread = (int8_t)v[11];
	s.prog_a = (int8_t)v[12];
	s.prog_b = (int8_t)v[13];
	s.key = (int16_t)v[14];
	for (int i = 0; i < LL_NV; i++)
		s.x[i] = v[15 + i];
	s.ts = v[19];
	s.thr = v[20];
	s.rolls = (uint32_t)v[21];
	ll_scene_put(&E, k, &s);
	const int mm = (int)v[22];
	for (int i = 0; i < 4; i++)
		sc_mute[k][i] = (mm >> i) & 1;
	sc_drop[k] = v[23] > 0.5f;
}

/* A patch code's state, right after lw_init(): the latched harbor and the harmony it plays,
 * the motion its last roll gave and how many rolls there were. */
EXPORT void lw_restore(int h, int key, int family, int mode, int src, int shape, int gap,
	int spread, float thr, int pat_len, int rolls)
{
	ll_rolls_set(&E, rolls < 0 ? 0u : (uint32_t)rolls);
	ll_latch_to(&E, h, key, family, mode);
	ll_source_set(&E, src);
	E.cfg.shape = shape < 0 ? 0 : shape % LL_NSHAPE;
	E.cfg.gapgen = gap < 0 ? 0 : gap % LL_NGAP;
	ll_spread_set(&E, spread, thr);
	E.out.pat_len = pat_len < 1 ? 8 : pat_len > LL_PAT_MAX ? LL_PAT_MAX : pat_len;
}

/* config, live and kept for lw_init(): 0 shape, 1 gap generator, 2 lambda mode, 3 dyads,
 * 4 mode, 5 key, 6 spread threshold, 7 shared source, 8 harbor_modes (0 fixed, 1 the
 * harbor's scale and mode, 2 its key too), 9 family, 10 latch seconds (0 the nearest),
 * 11 roll on each hit, 12 time shapes the rhythm and envelopes, 13 spread preset,
 * 14 the rhythm on a steady grid, 15 phrases, 16 Glag's chords and song forms, 17 (v5) the
 * melody writer, 18 (v5) the synth's load governor */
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
		case 8: c->harbor_modes = (int)v < 0 ? 0 : (int)v > 2 ? 2 : (int)v; break;
		case 9: c->family = (int)v < 0 ? 0 : (int)v % LL_NFAM; break;
		case 10: c->latch_s = v < 0.0f ? 0.0f : v; break;
		case 11: c->roll = (int)v ? 1 : 0; break;
		case 12: c->time_shapes = (int)v ? 1 : 0; break;
		case 14: c->grid_lock = (int)v ? 1 : 0; break;
		case 15: c->phrasing = (int)v ? 1 : 0; break;
		case 16: c->gchords = (int)v ? 1 : 0; break;
		case 17: c->melody = (int)v ? 1 : 0; break;
		case 18: if (pass) ls_governor((int)v); break;
		case 19: if (pass) ls_ornaments((int)v); break;   /* (v15) */
		case 13:
			if ((int)v >= 0 && (int)v < LL_NSPREAD) {
				if (pass)
					ll_spread_set(&E, (int)v, E.cfg.spread_threshold);
				else
					for (int i = 0; i <= LL_NV; i++)
						c->spread_rule[i] = LL_SPREAD_PRESET[(int)v][i];
			}
			break;
		default: break;
		}
	}
	if (k == 4 || k == 5 || k == 8 || k == 9 || k == 16)
		ll_retune(&E);
}

static void chord_log(const ll_event *x)
{
	if (chln >= CHLN)
		return;
	const ll_out *o = &E.out;
	float *r = &chl[8 * chln++];
	for (int k = 0; k < 8; k++)
		r[k] = 0.0f;
	r[0] = ((float)x->tick + x->frac) / E.cfg.tick_hz;
	const int d = x->degree, m0 = ll_midi(&E, d);
	int root = m0;
	while (root < 48)
		root += 12;
	while (root >= 60)
		root -= 12;
	int use[6] = {0, 2, 4, -1, -1, -1}, n = 3;
	if (o->gchord) {                 /* the 7th and the colours the page names */
		if (o->chord_n >= 4 || (o->chord_col & 2048))
			use[n++] = 6;
		if (o->chord_col & (2 | 4))
			use[n++] = 1;
		if (o->chord_col & (32 | 64))
			use[n++] = 3;
		if (o->chord_col & 512)
			use[n++] = 5;
	}
	for (int k = 0; k < n; k++) {
		int t = ll_midi(&E, d + use[k]) - m0 + root;
		while (t < root)
			t += 12;
		while (use[k] && t <= root)
			t += 12;
		if (use[k] & 1)              /* 9th, 11th, 13th: over the octave */
			while (t < root + 12)
				t += 12;
		r[2 + k] = (float)t;
	}
	r[1] = (float)n;
}

static int tick(void)
{
	ll_faders(&E, fader);
	const int n = ll_tick(&E, ev, LL_MAX_EVENTS);
	for (int i = 0; i < n; i++)
		if (ev[i].type == LL_EV_SCENE)
			sc_apply(ev[i].note < 0 ? LL_NSCENE : ev[i].note % LL_NSCENE);
		else if (ev[i].type == LL_EV_CHORD)
			chord_log(&ev[i]);
	for (int i = 0; i < n && logn < LOGN; i++) {
		float *r = &logb[logn++ * LOGW];
		r[0] = ((float)ev[i].tick + ev[i].frac) / E.cfg.tick_hz;
		r[1] = ev[i].type;
		r[2] = ev[i].voice;
		r[3] = ev[i].flags;
		r[4] = ev[i].type == LL_EV_CHORD || ev[i].type == LL_EV_LATCH ? ev[i].degree :
			ev[i].type == LL_EV_STEP ? ev[i].value : ev[i].note;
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
 *   78 nearest harbor   79 harbor_modes   80 grid steps   81 progression position
 *   82-97 the blend's weight on each harbor
 *   98 latched harbor   99 the harbor whose harmony plays   100 seconds of latch left
 *   101 family   102 locked   103 held   104 spread preset   105 spread threshold   106 shape
 *   107 gap generator   108 loop length   109 arp every n steps   110 loop mutation
 *   111 log2 time scale   112 rolls   113 latch seconds   114 lead attack (s)   115 sustain
 *   116 release (s)   117 note length (x)   118 drop (0 in, 1 out, 2 waiting, 3 fill)
 *   119-122 layers on (drone, lead, bass, groove)   123 roll on hits   124 time shapes
 *   125-128 where the sound's faders are (a scene's, or the hand's)   129 the scene sounding
 *   (-1 the faders)   130 a morph's target (-1 the faders, -2 none)   131 the morph 0..1
 *   132 its direction   133 its length (s)   134 faders taken back (bits)   135 saved (bits)
 *   136 Glag's chord on   137 its root (semitones over the key)   138 its tones
 *   139-142 its intervals   143 its colours (bits)   144 the progression   145 the section
 *   146 the glue   147 the key's lift   148 the last chorus   149 through the section
 *   150 the section's last chord   151 the next root   152 grid steps left on the chord
 *   153 steps to the bar   154 the tempo's ritardando   155 phrasing here   156 in a phrase
 *   157 grid_lock   158 phrasing   159 gchords */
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
	st[76] = (float)o->key;
	st[77] = (float)o->scale;
	st[78] = (float)o->harbor;
	st[79] = (float)E.cfg.harbor_modes;
	st[80] = (float)E.step_n;
	st[81] = (float)E.prog_i;
	for (int c = 0; c < 16; c++)
		st[82 + c] = o->wt[c];
	st[98] = (float)o->latched;
	st[99] = (float)o->harmony;
	st[100] = o->latch_left;
	st[101] = (float)o->family;
	st[102] = (float)o->locked;
	st[103] = (float)o->held;
	st[104] = (float)o->spread;
	st[105] = E.cfg.spread_threshold;
	st[106] = (float)E.cfg.shape;
	st[107] = (float)E.cfg.gapgen;
	st[108] = (float)o->pat_len;
	st[109] = (float)o->every;
	st[110] = o->mutate;
	st[111] = o->tpos;
	st[112] = (float)o->rolls;
	st[113] = E.cfg.latch_s;
	const float *in = ls_info();
	for (int i = 0; i < 9; i++)
		st[114 + i] = in[i];
	for (int i = 0; i < 4; i++)
		st[192 + i] = in[9 + i];                 /* (v15: the ornament lane) */
	st[123] = (float)E.cfg.roll;
	st[124] = (float)E.cfg.time_shapes;
	for (int i = 0; i < LL_NV; i++)
		st[125 + i] = o->sound_x[i];
	st[129] = (float)o->scene_at;
	st[130] = (float)o->scene_to;
	st[131] = o->morph;
	st[132] = (float)o->morph_dir;
	st[133] = o->morph_s;
	st[134] = (float)o->took;
	st[135] = (float)o->scenes;
	st[136] = (float)o->gchord;
	st[137] = (float)o->chord_root;
	st[138] = (float)o->chord_n;
	for (int i = 0; i < 4; i++)
		st[139 + i] = (float)o->chord_iv[i];
	st[143] = (float)o->chord_col;
	st[144] = (float)o->prog;
	st[145] = (float)o->section;
	st[146] = (float)o->wglue;
	st[147] = (float)o->kshift;
	st[148] = (float)o->lift;
	st[149] = o->sec_pos;
	st[150] = (float)o->sec_last;
	st[151] = (float)o->next_root;
	st[152] = o->chord_steps;
	st[153] = (float)o->bar_len;
	st[154] = o->rit;
	st[155] = o->phrase;
	st[156] = (float)o->in_phrase;
	st[157] = (float)E.cfg.grid_lock;
	st[158] = (float)E.cfg.phrasing;
	st[159] = (float)E.cfg.gchords;
	/* v5: the melody (its weight, part, the arc, cfg); the device's load in Glag's points (after
	 * the governor, the budget, the shed layers' bits, before, then each layer's) */
	st[160] = o->melody;
	st[161] = (float)o->mel_part;
	st[162] = o->arc;
	st[163] = (float)E.cfg.melody;
	{
		const float *ld = ls_load();
		for (int k = 0; k < 4 + LS_NLY; k++)
			st[164 + k] = ld[k];
	}
	/* v7: the grid's steps a second (full bloom's noir counts eighths at 0.70 of its tempo) and
	 * full bloom's world */
	st[180] = o->p[LP_ARP_RATE] * o->rit * o->tf / (o->bar_len == 8 && o->harmony == 15 ? 2.0f : 1.0f);
	st[181] = (float)o->world;
	/* v8: Geiger's tier, full bloom's dusk */
	st[182] = (float)o->tier;
	st[183] = o->dusk;
	st[184] = (float)o->wglue;
	st[185] = (float)o->wglue_to;
	/* v14: the visit: where in the arc, the round, how far it strays, the arc's length, the
	 * key's move, the arc's shape */
	st[186] = o->arc_pos;
	st[187] = (float)o->arc_loop;
	st[188] = o->adventure;
	st[189] = o->arc_s;
	st[190] = (float)o->kmove;
	st[191] = (float)o->arc_shape;
	return st;
}

EXPORT float *lw_log(void) { return logb; }
EXPORT int lw_log_n(void) { return logn; }
EXPORT void lw_log_clear(void) { logn = 0; }
EXPORT float *lw_chl(void) { return chl; }
EXPORT int lw_chl_n(void) { return chln; }
EXPORT void lw_chl_clear(void) { chln = 0; }

/* the sound table's blend now (S_N values) and its column names, one a line */
EXPORT const float *lw_sound(void) { return ls_sound(); }
EXPORT int lw_sound_n(void) { return S_N; }
EXPORT const char *lw_names(void) { return ls_names(); }
/* what the groove played: rows of 5 (time, lane, note, vel, length), see ll_synth.h */
EXPORT const float *lw_glog(void) { return ls_log(); }
EXPORT int lw_glog_n(void) { return ls_log_n(); }
EXPORT void lw_glog_clear(void) { ls_log_clear(); }

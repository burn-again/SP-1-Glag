/* SPDX-License-Identifier: MIT
 * Quadrants, stage 1: "Clashing loops". Three loops of 16, 7 and 5 steps run on one clock, so
 * they line up again only every 560 sixteenths (or more: the third steps at half speed). Each
 * walks the same chord in its own octave. Each has a slow wave of its own, whose length is a
 * whole number of its loops, so the waves clash as the loops do. A wave moves its loop's
 * loudness, how many of its steps play, and at its top its octave.
 *
 * F1 morphs: one sparse loop, then two, then three, then octave leaps and double hits. */
#include "quadrants.h"
#include "../living_lfo/glag/glag_engine.h"

void (*qd_note_hook)(int lane, int note, int vel, uint32_t ms) = 0;

#define CHORD_STEPS 64u                 /* four bars a chord */

/* ---- the preset ---- */
typedef struct {
	uint8_t len, div;               /* steps, sixteenths a step */
	uint8_t base;                   /* the lowest note its chord tones may have */
	uint8_t span;                   /* how many chord tones up it walks */
	uint8_t cycles;                 /* its wave's length, in loops */
	uint8_t gate;                   /* a note's length, in 1/16 of a step */
	float enter, full;              /* F1: where the loop starts to come in, where it is all in */
	float vel, dens0, dens1;        /* its loudest velocity; the share of steps at F1 0 and 1 */
} lane_def;
static const lane_def LANE[QD_LANES] = {
	{16, 1, 45, 7, 5, 10, 0.00f, 0.00f, 0.80f, 0.30f, 0.70f},
	{ 7, 1, 57, 8, 9, 9, 0.12f, 0.42f, 0.72f, 0.45f, 0.85f},
	{ 5, 2, 69, 7, 7, 8, 0.40f, 0.75f, 0.62f, 0.55f, 0.90f},
};
/* chords as five pitch classes above the key, their names, and each one's root */
typedef struct { uint8_t pc[5], root; const char *name; } chord_def;
static const chord_def PROG[4][4] = {
	{{{0, 2, 3, 7, 10}, 0, "i9"}, {{0, 3, 7, 8, 10}, 8, "\xe2\x99\xadVImaj9"},
	 {{2, 3, 5, 7, 10}, 3, "\xe2\x99\xadIIImaj9"}, {{0, 3, 5, 8, 10}, 10, "\xe2\x99\xadVII11"}},
	{{{0, 2, 4, 7, 11}, 0, "Imaj9"}, {{2, 4, 7, 9, 11}, 4, "iii11"},
	 {{0, 4, 7, 9, 11}, 9, "vi9"}, {{0, 4, 5, 7, 9}, 5, "IVmaj9"}},
	{{{0, 3, 5, 7, 10}, 0, "i11"}, {{0, 3, 5, 7, 9}, 5, "IV9"},
	 {{0, 2, 3, 7, 10}, 0, "i9"}, {{0, 2, 5, 9, 10}, 10, "\xe2\x99\xadVIImaj9"}},
	{{{0, 2, 3, 7, 11}, 0, "i(maj9)"}, {{0, 3, 5, 7, 8}, 5, "iv9"},
	 {{0, 2, 3, 7, 8}, 8, "\xe2\x99\xadVImaj7\xe2\x99\xaf" "11"}, {{0, 2, 5, 7, 8}, 7, "V7sus\xe2\x99\xad" "9"}},
};

/* ---- the loops as rolled ---- */
#define ROOT (-1)
typedef struct {
	int8_t tone[QD_MAXSTEPS];       /* which chord tone, from the lane's base up; ROOT: the chord's root */
	float when[QD_MAXSTEPS];        /* it plays once the loop is this dense */
	float odd[QD_MAXSTEPS];         /* its own dice for octave leaps and double hits */
	uint32_t phase;                 /* its wave, 2^32 a turn */
	int off_ms, off_note;           /* the note sounding, for its end */
	int again_ms, again_note, again_vel;   /* a double hit's second half */
} loop_t;
static loop_t lp[QD_LANES];
static qd_view vw;
static float f1 = 0.45f, f1s = 0.45f;
static uint32_t rng, clock_ph, now_ms;
static uint8_t start_now;
static gl_patch pt;

static uint32_t r32(void)
{
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return rng;
}
static float rf(void) { return (float)(r32() >> 8) * (1.0f / 16777216.0f); }
static int ri(int n) { return (int)((r32() >> 8) % (uint32_t)n); }
static float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
static float ramp01(float x, float a, float b) { return b <= a ? (x >= a ? 1.0f : 0.0f) : clamp01((x - a) / (b - a)); }
/* a sine for 2^32 a turn, as 0..1 (two parabolas: within 6 % of the sine, the same everywhere) */
static float wave(uint32_t p)
{
	const float x = (float)(int32_t)p * (1.0f / 2147483648.0f), a = x < 0.0f ? -x : x;
	return 0.5f + 2.0f * x * (1.0f - a);
}

/* ---- notes on the chord ---- */
static int above(int base, int pc) { return base + (((pc - base) % 12) + 12) % 12; }
static int step_note(int l, int s)
{
	const chord_def *c = &PROG[vw.prog][vw.chord];
	const int base = LANE[l].base, t = lp[l].tone[s];
	if (t == ROOT)
		return above(base - 7, vw.key + c->root);
	int n[5];
	for (int i = 0; i < 5; i++) {           /* the chord's tones from the base up, in order */
		int x = above(base, vw.key + c->pc[i]), j = i;
		for (; j > 0 && n[j - 1] > x; j--)
			n[j] = n[j - 1];
		n[j] = x;
	}
	return n[t % 5] + 12 * (t / 5);
}
static void notes_now(void)
{
	for (int l = 0; l < QD_LANES; l++)
		for (int s = 0; s < LANE[l].len; s++)
			vw.lane[l].note[s] = (uint8_t)step_note(l, s);
}

/* ---- rolling the loops ---- */
static int walk(int t, int span)
{
	static const int8_t MOVE[8] = {1, 1, 2, -1, -1, -2, 3, -3};
	t = (t < 0 ? 0 : t) + MOVE[ri(8)];
	return t < 0 ? -t : t >= span ? 2 * span - 2 - t : t;
}
static void roll(uint32_t seed)
{
	rng = seed ? seed : 1u;
	for (int i = 0; i < 8; i++)
		r32();
	vw.seed = seed;
	vw.key = (uint8_t)ri(12);
	vw.prog = (uint8_t)ri(4);
	vw.chord = 0;
	vw.step = 0;
	for (int l = 0; l < QD_LANES; l++) {
		const int n = LANE[l].len;
		int t = ri(3);
		for (int s = 0; s < n; s++) {
			t = walk(t, LANE[l].span);
			lp[l].tone[s] = (int8_t)t;
			/* steps on the beat come in first, then the eighths, then the rest */
			lp[l].when[s] = clamp01((s % 4 == 0 ? 0.0f : s % 2 == 0 ? 0.2f : 0.4f) + 0.55f * rf());
			lp[l].odd[s] = rf();
		}
		lp[l].when[0] = 0.0f;           /* the first step always: it is what shows the length */
		if (l == 0)
			lp[l].tone[0] = ROOT;
		lp[l].phase = 0x40000000u + (uint32_t)l * 0x55555555u;   /* the first loop's wave starts at its top */
		lp[l].again_ms = 0;
		vw.lane[l].len = LANE[l].len;
		vw.lane[l].div = LANE[l].div;
		vw.lane[l].pos = 0;
	}
	notes_now();
	clock_ph = 0;
	start_now = 1;
}
/* as a loop turns over, now and then one of its steps moves on: it is never the same for long */
static void drift(int l)
{
	if (rf() > 0.22f)
		return;
	const int s = 1 + ri(LANE[l].len - 1);
	if (rf() < 0.7f)
		lp[l].tone[s] = (int8_t)walk(lp[l].tone[s], LANE[l].span);
	else
		lp[l].when[s] = clamp01(0.1f + 0.85f * rf());
	vw.lane[l].note[s] = (uint8_t)step_note(l, s);
}

/* ---- playing ---- */
static void off(int l)
{
	if (!lp[l].off_ms)
		return;
	lp[l].off_ms = 0;
	gl_midi_note(0, lp[l].off_note, 0);
	if (qd_note_hook)
		qd_note_hook(l, lp[l].off_note, 0, now_ms);
}
static void on(int l, int note, int vel, int ms)
{
	off(l);
	gl_midi_note(0, note, vel);
	lp[l].off_ms = ms < 20 ? 20 : ms;
	lp[l].off_note = note;
	vw.lane[l].glow = 1.0f;
	if (qd_note_hook)
		qd_note_hook(l, note, vel, now_ms);
}
static float dens(int l) { return clamp01(LANE[l].dens0 + (LANE[l].dens1 - LANE[l].dens0) * f1s + 0.35f * (vw.lane[l].lfo - 0.5f)); }

static void sixteenth(void)
{
	const uint32_t k = vw.step;
	const float step_ms = 15000.0f / (float)vw.bpm;
	if (k % CHORD_STEPS == 0u) {
		vw.chord = (uint8_t)((k / CHORD_STEPS) % 4u);
		notes_now();
	}
	int cand[QD_LANES], cv[QD_LANES], n = 0;
	for (int l = 0; l < QD_LANES; l++) {
		const lane_def *d = &LANE[l];
		qd_lane_view *v = &vw.lane[l];
		if (k % d->div)
			continue;
		const uint32_t q = k / d->div;
		const int s = (int)(q % d->len);
		v->pos = (uint8_t)s;
		if (s == 0 && q)
			drift(l);
		if (lp[l].when[s] > dens(l) || v->level < 0.02f)
			continue;
		const float acc = s == 0 ? 1.0f : 0.72f + 0.16f * lp[l].odd[s];
		const int vel = (int)(127.0f * d->vel * v->level * acc * (0.35f + 0.65f * v->lfo) + 0.5f);
		if (vel < 6)
			continue;
		cand[n] = l;
		cv[n++] = vel;
	}
	if (n == 3) {                           /* two at once at most: the quietest waits for its next step */
		const int q = cv[0] <= cv[1] && cv[0] <= cv[2] ? 0 : cv[1] <= cv[2] ? 1 : 2;
		for (int i = q; i < 2; i++) {
			cand[i] = cand[i + 1];
			cv[i] = cv[i + 1];
		}
		n = 2;
	}
	const float wild = ramp01(f1s, 0.60f, 1.0f);
	for (int i = 0; i < n; i++) {
		const int l = cand[i], s = vw.lane[l].pos;
		const float odd = lp[l].odd[s];
		int note = vw.lane[l].note[s];
		/* at the top of its wave, some of its steps leap an octave */
		if (lp[l].tone[s] != ROOT && vw.lane[l].lfo > 0.7f && odd < 0.45f * wild)
			note += 12;
		note = note > 100 ? note - 12 : note;
		const int len = (int)(step_ms * (float)(LANE[l].div * LANE[l].gate) * (1.0f / 16.0f));
		on(l, note, cv[i], len);
		/* and others hit twice */
		if (odd > 1.0f - 0.30f * wild) {
			lp[l].again_ms = (int)(step_ms * 0.5f * (float)LANE[l].div);
			lp[l].again_note = note;
			lp[l].again_vel = cv[i] * 5 / 8;
		}
	}
	for (int l = 0; l < QD_LANES; l++)
		for (int s = 0; s < LANE[l].len; s++)
			vw.lane[l].on[s] = lp[l].when[s] <= dens(l) && vw.lane[l].level >= 0.02f ? 1 : 2;
	vw.step = k + 1u;
}

/* the patch follows F1 and the first two waves, 50 times a second */
static void post(void)
{
	float *c = pt.ch[0];
	c[CP_TONE] = clamp01(0.22f + 0.38f * f1s + 0.22f * (vw.lane[1].lfo - 0.5f));
	c[CP_LENGTH] = clamp01(0.37f - 0.25f * f1s + 0.20f * (vw.lane[2].lfo - 0.5f));   /* busier, shorter: a note still ringing costs 2 points */
	c[CP_PAN] = 0.5f + 0.16f * (vw.lane[0].lfo - 0.5f);
	pt.g[GP_TEMPO] = (float)(vw.bpm - 20) * 0.01f;
	gl_post_patch(&pt);
}

static void ms(void)
{
	f1s += (f1 - f1s) * 0.01f;
	for (int l = 0; l < QD_LANES; l++) {
		loop_t *p = &lp[l];
		qd_lane_view *v = &vw.lane[l];
		v->lfo = wave(p->phase);
		v->level = ramp01(f1s, LANE[l].enter, LANE[l].full);
		v->glow *= 0.985f;
		if (p->off_ms && --p->off_ms == 0) {
			p->off_ms = 1;
			off(l);
		}
		if (p->again_ms && --p->again_ms == 0 && vw.playing)
			on(l, p->again_note, p->again_vel, 40);
	}
	if (vw.playing) {
		const uint32_t inc = (uint32_t)vw.bpm * 286331u;   /* 2^32 / 15000: a sixteenth a turn */
		const uint32_t was = clock_ph;
		clock_ph += inc;
		if (start_now || clock_ph < was) {
			start_now = 0;
			sixteenth();
		}
		for (int l = 0; l < QD_LANES; l++)
			lp[l].phase += inc / (uint32_t)(LANE[l].len * LANE[l].div * LANE[l].cycles);
	}
	if (now_ms % 20u == 0u)
		post();
	now_ms++;
}

/* ---- the calls ---- */
void qd_init(uint32_t seed)
{
	static const gl_patch Z;
	gl_init(seed ? seed : 1u);
	pt = Z;
	/* the arp: Glag's Seq (a saw, its filter snapping open on each note). The other three
	 * channels hold a light voice, silent, until their quadrants are written */
	pt.voice[0] = GV_SEQ;
	pt.voice[1] = pt.voice[2] = pt.voice[3] = GV_MARIMBA;
	for (int c = 0; c < GL_NCH; c++) {
		pt.ch[c][CP_ACTIVITY] = pt.ch[c][CP_TONE] = pt.ch[c][CP_REGISTER] = 0.5f;
		pt.ch[c][CP_LENGTH] = pt.ch[c][CP_PAN] = pt.ch[c][CP_CHAR] = 0.5f;
		pt.ch[c][CP_LEVEL] = c == 0 ? 0.80f : 0.0f;
	}
	pt.ch[0][CP_ECHO] = 0.48f;
	pt.ch[0][CP_VERB] = 0.42f;
	pt.g[GP_DELAY] = 0.45f;
	pt.g[GP_REVERB] = 0.45f;
	pt.g[GP_FILTER] = 0.5f;
	pt.g[GP_ROOT] = pt.g[GP_MODE] = pt.g[GP_DRIFT] = pt.g[GP_MOTION] = 0.0f;
	pt.space[GL_SP_REVERB] = GR_CHAMBER;
	pt.space[GL_SP_ECHO] = 6;               /* a dotted eighth */
	pt.space[GL_SP_FLAGS] = GL_FLAG_PINGPONG;
	gl_midi_keep(0xF);                      /* every channel plays only what it is sent */
	now_ms = 0;
	vw.bpm = 96;
	vw.playing = 1;
	for (int l = 0; l < QD_LANES; l++)
		lp[l].off_ms = 0;
	roll(seed);
	post();
	gl_play(1);
	gl_fresh(seed ? seed : 1u);
}
void qd_seed(uint32_t seed)
{
	for (int l = 0; l < QD_LANES; l++)
		off(l);
	roll(seed);
}
void qd_fader(int f, float v)
{
	if (f == 0)
		f1 = clamp01(v);
}
void qd_bpm(int bpm) { vw.bpm = (uint8_t)(bpm < QD_BPM_LO ? QD_BPM_LO : bpm > QD_BPM_HI ? QD_BPM_HI : bpm); }
void qd_play(int on_)
{
	vw.playing = (uint8_t)(on_ != 0);
	for (int l = 0; l < QD_LANES && !on_; l++)
		lp[l].again_ms = 0;
}
void qd_render(int16_t *lr, uint32_t n, float gain)
{
	for (; n >= GL_SUB; n -= GL_SUB, lr += 2u * GL_SUB) {
		ms();
		gl_render(lr, GL_SUB, gain);
	}
}
void qd_skip(uint32_t n)
{
	while (n--)
		ms();
}
const qd_view *qd_look(void) { return &vw; }
const char *qd_chord_name(int prog, int chord) { return PROG[prog & 3][chord & 3].name; }

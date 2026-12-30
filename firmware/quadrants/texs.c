/* SPDX-License-Identifier: MIT
 * Quadrant 3, textures. Four presets, three lines each. Three of them have no sound of their own:
 * they take what the arps and the percussion just played, out of the mix, the echo's tape or the
 * reverb, and play it back in pieces. The rain is made here. F3 at the bottom is silence; then
 * the lines come in one after another, and the upper half takes them further from the original.
 *
 * Unlike the other quadrants this one makes audio: mix() runs inside Glag, once a millisecond, on
 * its 24 kHz mix, before the echo and the reverb. */
#include "qd_core.h"
#define F fs[2]
#define A 6                             /* its three lines' numbers */
#define B 7
#define C 8
enum { GRAINS, HAZE, RAIN, FROZEN };
#define KIND (vw.preset[2])

/* ---- the memory: 1.37 s of the mix at 12 kHz (grains), or two halves of 1.02 s of the reverb at
 * 8 kHz (frozen chords). The haze reads the echo's own tape, 4.1 s at 8 kHz ---- */
#define MEM 16384u
#define HALF (MEM / 2u)
static int16_t mem[MEM];
static uint32_t wr, had;                /* samples written; how many of them since this preset began */
static int16_t to16(float x)            /* 1.0 = 16384 */
{
	x *= 16384.0f;
#if defined(__ARM_ARCH) && defined(__ARM_FEATURE_SAT)
	return (int16_t)__builtin_arm_ssat((int32_t)x, 16);
#else
	return (int16_t)(x > 32767.0f ? 32767.0f : x < -32768.0f ? -32768.0f : x);
#endif
}
/* between a sample and the next, f of the way in 16384ths: times 16384. (The M4 loads both at once
 * and multiplies both at once) */
static inline int32_t between(const int16_t *m, int32_t f)
{
#if defined(__ARM_ARCH) && defined(__ARM_FEATURE_DSP)
	uint32_t two;
	__builtin_memcpy(&two, m, 4);
	return __builtin_arm_smuad((int32_t)two, (int32_t)((uint32_t)f << 16 | (uint32_t)(16384 - f)));
#else
	return m[0] * (16384 - f) + m[1] * f;
#endif
}
static inline int32_t times(int32_t a, int32_t b) { return (int32_t)(((int64_t)a * b) >> 32); }

/* ---- grains: a window on a stretch of memory, read at any speed, either way. Each is worked out in
 * whole numbers at 12 kHz, onto one of two sides ---- */
#define NG 9
enum { BELL, ARCH, PLUCK, SWELL };      /* window shapes; two ARCHes half a length apart sum to a steady level */
typedef struct {
	const int16_t *m;
	uint32_t mask, at;
	int32_t fr, inc;                /* the fraction and the speed, 16.16 */
	float x, dx, g;                 /* its place in its window, 0..1, and a ms of that; its loudness */
	int32_t q;                      /* its gain where the last ms ended, 1.0 = 2^22 */
	uint8_t on, side, shape;
	uint8_t live;                   /* 1..3: it follows live[] of that line (a held chord); 0: as struck */
} grain;
static grain gr[NG];
static int ng;                          /* how many are sounding */
#if defined(__GNUC__) && !defined(__clang__)
#define GL_UNROLL _Pragma("GCC unroll 4")
#else
#define GL_UNROLL
#endif
static float live[QD_LANES + 1] = {1.0f};   /* the held chord's levels, which move while it sounds */
static uint8_t flip, mute;              /* mute: ms left of the fade between presets */
static float wow, tone_k, tone_s[2], low_s, keep_s, up_s[2];
static int busy;                        /* ms the last grain's filters still have to run down */

static float window(int shape, float x)
{
	if (x >= 1.0f)
		return 0.0f;
	const float a = 4.0f * x * (1.0f - x);
	switch (shape) {
	case BELL:
		return a * a;
	case ARCH:
		return a;
	case PLUCK:
		return x < 0.05f ? x * 20.0f : (1.0f - x) * (1.0f - x) * 1.108f;
	default:
		return x > 0.93f ? (1.0f - x) * 14.286f : x * x * 1.156f;
	}
}
static grain *grain_new(float ms, int shape, float g)
{
	if (mute || g < 0.004f)
		return 0;
	for (int i = 0; i < NG; i++)
		if (!gr[i].on) {
			grain *p = &gr[i];
			p->x = 0.0f;
			p->dx = 1.0f / ms;
			p->g = g;
			p->q = 0;
			p->fr = 0;
			p->live = 0;
			p->shape = (uint8_t)shape;
			p->side = flip ^= 1u;
			p->on = 1;
			ng++;
			return p;
		}
	return 0;                               /* (all sounding: none is cut) */
}
/* a grain of what was played `back` ms ago: from the mix, or (haze) the echo's tape */
static void grain_back(float back, float rate, float ms, int shape, float g)
{
	const int tape = KIND == HAZE;
	const float sr = tape ? 8.0f : 12.0f, most = tape ? 4000.0f : 1300.0f;
	/* it may neither overtake what is being written nor be overtaken by it */
	const float drift_ = ms * (1.0f - rate);
	if (back + drift_ < 12.0f)
		back = 12.0f - drift_;
	if (back + drift_ > most)
		back = most - drift_;
	if (back < 12.0f || (!tape && back * sr > (float)had))
		return;
	grain *p = grain_new(ms, shape, tape ? g * (1.0f / 3.0f) : g);
	if (!p)
		return;
	uint32_t w = wr;
	p->m = tape ? gl_tape_now(&w) : mem;
	p->mask = tape ? 32767u : MEM - 1u;
	p->at = w - (uint32_t)(back * sr);
	p->inc = (int32_t)(rate * sr * (65536.0f / 12.0f));
}
/* one ms of a grain, 12 samples */
static void grain_run(grain *p, int32_t *out)
{
	p->x += p->dx;
	float g = window(p->shape, p->x) * p->g * live[p->live];
	if (mute)
		g *= (float)(mute - 1) * (1.0f / 30.0f);
	const int32_t q1 = (int32_t)(4194304.0f * (g > 7.9f ? 7.9f : g)), inc = p->inc + (int32_t)((float)p->inc * wow);
	const int32_t dq = (q1 - p->q) / 12;
	int32_t q = p->q, fr = p->fr;
	const uint32_t at = p->at & p->mask, to = at + (uint32_t)((fr + 12 * inc) >> 16);
	const int16_t *m = p->m;
	if (at < p->mask - 1u && to < p->mask - 1u) {           /* (nowhere near the memory's end) */
		m += at;
		GL_UNROLL
		for (int i = 0; i < 12; i++) {
			out[i] += times(between(m + (fr >> 16), (fr >> 2) & 16383), q);
			q += dq;
			fr += inc;
		}
	} else
		for (int i = 0; i < 12; i++) {
			const uint32_t k = at + (uint32_t)(fr >> 16);
			const int16_t two[2] = {m[k & p->mask], m[(k + 1u) & p->mask]};
			out[i] += times(between(two, (fr >> 2) & 16383), q);
			q += dq;
			fr += inc;
		}
	p->at = at + (uint32_t)(fr >> 16);
	p->fr = fr & 0xFFFF;
	p->q = q1;
	p->on = p->x < 1.0f;
}

/* ---- grains to come: a burst, one every few ms ---- */
static struct { int wait; uint8_t shape; float back, rate, ms, g; } later[6];
static int waiting;
static void grain_at(int wait, float back, float rate, float ms, int shape, float g)
{
	if (wait <= 0) {
		grain_back(back, rate, ms, shape, g);
		return;
	}
	for (int i = 0; i < 6; i++)
		if (!later[i].wait) {
			later[i].wait = wait;
			waiting++;
			later[i].shape = (uint8_t)shape;
			later[i].back = back;
			later[i].rate = rate;
			later[i].ms = ms;
			later[i].g = g;
			return;
		}
}
static void grains_due(void)
{
	for (int i = 0; i < 6 && waiting; i++)
		if (later[i].wait && --later[i].wait == 0) {
			waiting--;
			grain_back(later[i].back, later[i].rate, later[i].ms, later[i].shape, later[i].g);
		}
}
/* a new roll or preset: what sounds fades over 30 ms, and the memory starts again */
static uint8_t was_kind = 255;
static struct { uint8_t half, have, want, tries; uint32_t left; int peak; float norm, hold, gate; int wait; } fz;
#ifdef QD_OPEN
#define ICED open_.ice                  /* (frozen between two harbors: open.c, sidec_open.h) */
static float ice_loud, ice_sum, ice_low;        /* how loud it is to be; what is being caught, its squares, without the lows the texture cuts */
static int ice_wait, ice_c;             /* ms until the next catch; how far into the chord it was */
static uint8_t ice_dim;                 /* another chord has begun: softer, until that one is caught or can't be */
#define ICE_K 2.0f
#define ICE_MOST 64.0f
static void catch_(void);
#else
#define ICED 0
#endif
static void fresh(void)
{
	if (was_kind != KIND) {
		mute = 30;
		had = 0;
		fz.hold = 0.0f;
		was_kind = KIND;
	}
	for (int i = 0; i < 6; i++)
		later[i].wait = 0;
	waiting = 0;
	fz.have = fz.want = 0;
	fz.left = 0;
	fz.wait = 0;
	wow = 0.0f;
	tone_k = 0.9f;
#ifdef QD_OPEN
	if (ICED && KIND == FROZEN)             /* (what rings is to be held: now) */
		catch_();
#endif
}
/* a row whose steps are not notes: how high each stands, 0..1 */
static void height(int l, int s, float y) { vw.lane[l].note[s] = (uint8_t)(60.0f + 24.0f * clamp01(y)); }

/* ================================================================ 1: grains
 * Pieces of the last second. A: a loop of sixteen, each step the moment two to seven sixteenths
 * ago, a sixteenth or so of it. B: quick bursts an octave up. C: backwards, swelling.
 * F3: A, B, C; then pieces a fifth up or a fourth down, stutters on one spot, and C at half speed. */
static const lane_def CRUMB[QD_LANES] = {
	{16, 1, 0, 6, 5, 0, 0.04f, 0.10f, 0.95f, 0.30f, 0.75f},
	{ 7, 2, 0, 6, 6, 0, 0.14f, 0.42f, 0.70f, 0.30f, 0.80f},
	{ 5, 3, 0, 6, 7, 0, 0.42f, 0.72f, 1.00f, 0.45f, 0.90f},
};
static const uint8_t BACK[6] = {2, 3, 3, 5, 6, 7};
static float ago(int l, int s)          /* how long ago, ms: whole sixteenths, inside the memory */
{
	int n = BACK[(int)(5.99f * lp[l].odd[s])];
	const float st = step_ms();
	while (n > 1 && (float)n * st > 1050.0f)
		n--;
	return (float)n * st;
}
static void crumb_rolled(void)
{
	fresh();
	for (int l = A; l <= C; l++)
		for (int s = 0; s < ld(l)->len; s++)
			height(l, s, (float)BACK[(int)(5.99f * lp[l].odd[s])] * (1.0f / 7.0f));
}
static void crumb_step(uint32_t k)
{
	const float st = step_ms(), wild = ramp01(F, 0.5f, 1.0f);
	int s = turn(A, k);
	if (s >= 0) {
		const float o = lp[A].odd[(s + 3) % 16], g = loud(A, 0.7f + 0.3f * lp[A].odd[(s + 7) % 16]);
		const float ms = 45.0f + st * (0.5f + 0.9f * vw.lane[A].lfo), rate = o < 0.25f * wild ? 1.5f : o < 0.4f * wild ? 0.75f : 1.0f;
		const int n = o > 1.0f - 0.45f * wild ? 3 : 1;   /* a stutter: the same spot, three times */
		for (int i = 0; i < n; i++)
			grain_at((int)((float)i * st * 0.5f), ago(A, s) + (float)i * st * 0.5f, rate, n > 1 ? st * 0.55f : ms, PLUCK, 1.3f * g);
		shown(A, vw.lane[A].note[s], (int)(127.0f * g), (int)ms);
	}
	s = turn(B, k);
	if (s >= 0) {
		const float o = lp[B].odd[(s + 2) % 7], w = vw.lane[B].lfo, g = loud(B, 1.0f), gap = st * (o < 0.5f ? 0.5f : 0.6667f);
		const int n = 2 + (int)(2.99f * w * (0.4f + 0.6f * F));
		for (int i = 0; i < n; i++)
			grain_at((int)((float)i * gap), ago(B, s) + 60.0f, 2.0f, 35.0f + gap * 0.8f, BELL, 1.3f * g * (1.0f - 0.15f * (float)i));
		shown(B, vw.lane[B].note[s], (int)(127.0f * g), (int)((float)n * gap));
	}
	s = turn(C, k);
	if (s >= 0) {
		const float o = lp[C].odd[(s + 2) % 5], g = loud(C, 1.0f);
		float ms = st * (1.8f + 1.4f * vw.lane[C].lfo);
		ms = ms > 460.0f ? 460.0f : ms;
		grain_at(0, 40.0f, o < 0.7f * wild ? -0.5f : -1.0f, ms, SWELL, 1.1f * g);
		shown(C, vw.lane[C].note[s], (int)(127.0f * g), (int)ms);
	}
}
static void crumb_tick(uint32_t inc)
{
	(void)inc;
	grains_due();
	tone_k = 0.55f + 0.4f * F;
}

/* ================================================================ 2: tape haze
 * The echo's tape, read by three slow heads. A: at half speed, so an octave down, a long piece on
 * most beats. B: backwards, swelling. C: at a quarter speed, two octaves down, under it all.
 * F3: A, B, C; then deeper wow, some pieces at three quarters speed (a fourth down), and the haze
 * goes back onto the tape. */
static const lane_def SMOKE[QD_LANES] = {
	{8, 4, 0, 6, 3, 0, 0.04f, 0.10f, 1.00f, 0.60f, 1.00f},
	{6, 4, 0, 6, 5, 0, 0.14f, 0.42f, 0.85f, 0.40f, 0.85f},
	{3, 8, 0, 6, 5, 0, 0.42f, 0.72f, 0.90f, 0.60f, 1.00f},
};
static uint32_t wow_ph[2];
static float wild_s;                    /* how much of the haze goes back onto the tape */
static void smoke_rolled(void)
{
	fresh();
	for (int l = A; l <= C; l++)
		for (int s = 0; s < ld(l)->len; s++)
			height(l, s, 0.15f + 0.7f * lp[l].odd[s]);
}
static void smoke_step(uint32_t k)
{
	const float beat = 4.0f * step_ms(), wild = ramp01(F, 0.5f, 1.0f);
	int s = turn(A, k);
	if (s >= 0) {
		const float o = lp[A].odd[s], g = loud(A, 1.0f), ms = beat * 2.0f > 2400.0f ? 2400.0f : beat * 2.0f;
		grain_back(200.0f + 900.0f * o, lp[A].odd[(s + 3) % 8] < 0.4f * wild ? 0.75f : 0.5f, ms, BELL, 1.9f * g);
		shown(A, vw.lane[A].note[s], (int)(127.0f * g), (int)ms);
	}
	s = turn(B, k);
	if (s >= 0) {
		const float o = lp[B].odd[s], g = loud(B, 1.0f), ms = beat * (0.9f + 0.7f * o) > 1700.0f ? 1700.0f : beat * (0.9f + 0.7f * o);
		grain_back(60.0f + 300.0f * o, -1.0f, ms, SWELL, 1.5f * g);
		shown(B, vw.lane[B].note[s], (int)(127.0f * g), (int)ms);
	}
	s = turn(C, k);
	if (s >= 0) {
		const float o = lp[C].odd[s], g = loud(C, 1.0f), ms = beat * 3.2f > 3400.0f ? 3400.0f : beat * 3.2f;
		grain_back(150.0f + 600.0f * o, 0.25f, ms, BELL, 3.2f * g);
		shown(C, vw.lane[C].note[s], (int)(127.0f * g), (int)ms);
	}
}
/* a sine-like swing for 2^32 a turn, -1..1 */
static float swing(uint32_t p)
{
	const float x = (float)(int32_t)p * (1.0f / 2147483648.0f), a = x < 0.0f ? -x : x;
	return 4.0f * x * (1.0f - a);
}
static void smoke_tick(uint32_t inc)
{
	(void)inc;
	static uint8_t n;
	if (++n & 3u)                           /* (every fourth ms) */
		return;
	wow_ph[0] += 9448928u;                  /* 0.55 Hz */
	wow_ph[1] += 22504820u;                 /* 1.31 Hz */
	wild_s = 0.88f * ramp01(F, 0.6f, 1.0f);
	wow = (0.004f + 0.022f * ramp01(F, 0.4f, 1.0f)) * (swing(wow_ph[0]) + 0.4f * swing(wow_ph[1]));
	tone_k = 0.40f + 0.25f * F;
}

/* ================================================================ 3: tuned rain
 * Rain on the roof, heard from inside the house: all its noise goes through a low-pass at 60 % of the dial (20 Hz to 20 kHz: 1.26 kHz).
 * A: the rain itself, two low bands of it that wander, in gusts, one level a beat. B: single drops, each a soft pat, with no noise in it.
 * C: drips on the chord's tones, each rising into its note as a drop in water does.
 * F3: the rain, the drops, the drips; then a downpour, and drips that rise further and double. */
static const lane_def STORM[QD_LANES] = {
	{ 8, 4,  0, 9, 3, 0, 0.04f, 0.12f, 1.00f, 0.60f, 1.00f},
	{16, 1,  0, 6, 5, 0, 0.14f, 0.42f, 0.90f, 0.35f, 1.00f},
	{11, 2, 72, 9, 5, 0, 0.42f, 0.72f, 0.85f, 0.35f, 0.75f},
};
#define KNOCKS 6
static struct {
	uint32_t r;
	float bed, want, f[2], ft[2], s[4], roof[4];        /* the rain's level and bands, 1.0 = 2^18; the low-pass, a side each */
	struct { float g, k, pan, f, lo, bp; int wait; } drop[KNOCKS];
	float pat[2][4];                /* what takes the mids and the highs off them */
	float pace, to, often, gap, turn;       /* how fast they fall, where that is going, and what it makes of the chance; in a sputter, the ms to the next and how that changes */
	int in, left;                   /* ms to the next of a sputter, or of quiet after it; how many it has left */
	struct { uint32_t ph; float inc, to, g, k; int wait; } drip[3];
	uint8_t np, wet, tick;          /* wet: something of it still sounds, or is falling */
} rn = {.r = 0x2545F491u, .f = {0.10f, 0.18f}, .ft = {0.10f, 0.18f}};
static void storm_rolled(void)
{
	fresh();
	for (int s = 0; s < 8; s++)
		height(A, s, 0.15f + 0.85f * (float)lp[A].tone[s] * (1.0f / 8.0f));
	for (int s = 0; s < 16; s++)
		height(B, s, 0.1f + 0.8f * lp[B].odd[s]);
	rn.want = 0.0f;
}
static float rdice(void) { rn.r = (rn.r * 1664525u + 1013904223u) | 1u; return (float)(rn.r >> 8) * (1.0f / 16777216.0f); }
/* a drop, in so many ms, if there is a voice for it: none is cut short */
static void knock(float g, int wait)
{
	for (int j = 0; j < KNOCKS; j++)
		if (rn.drop[j].g == 0.0f && !rn.drop[j].wait) {
			rn.drop[j].f = 0.084f + 0.115f * rdice();       /* 160 to 380 Hz */
			rn.drop[j].k = 0.25f + 0.35f * rdice();         /* (gone in 10 to 30 ms) */
			rn.drop[j].pan = 0.1f + 0.8f * rdice();
			rn.drop[j].g = g;
			rn.drop[j].wait = wait;
			return;
		}
}
/* soft ones all the time, more of them in a gust. They slow down and speed up, going somewhere new every two seconds or so; and
 * every five they sputter: three to nine, one after another, closer and closer or further and further apart, then nothing for a
 * moment. A ms of it */
#define PATTER 0.024f
static void patter(float gust)
{
	if (rn.tick++ % 32u == 0u) {
		if (rdice() < 0.016f)
			rn.to = 2.0f * rdice() - 1.0f;
		rn.pace += (rn.to - rn.pace) * 0.047f;
		rn.often = PATTER * exp2_(1.2f * rn.pace);
	}
	if (rn.in > 0) {
		if (--rn.in == 0 && rn.left > 0) {
			knock(0.13f + 0.12f * rdice(), 1);
			rn.in = 1 + (int)(rn.gap * (0.8f + 0.4f * rdice()));
			rn.gap *= rn.turn;
			if (--rn.left == 0)
				rn.in += 80 + (int)(420.0f * rdice());
		}
		return;
	}
	if (rdice() < 0.0002f) {
		rn.left = 3 + (int)(7.0f * rdice());
		rn.gap = 40.0f + 60.0f * rdice();
		rn.turn = 0.86f + 0.30f * rdice();
		rn.in = 1 + (int)(150.0f * rdice());
	} else if (rdice() < rn.often * (0.3f + 0.7f * gust)) {
		const float g = rdice();
		knock(0.06f + 0.34f * g * g * g, 1);
	}
}
static void drip(int note, float vel, int wait)
{
	const int i = rn.np;
	rn.np = (uint8_t)((i + 1) % 3);
	static const float HZ[12] = {261.626f, 277.183f, 293.665f, 311.127f, 329.628f, 349.228f, 369.994f, 391.995f, 415.305f, 440.0f, 466.164f, 493.883f};
	float hz = HZ[note % 12];               /* (octave 5 in MIDI's numbers) */
	for (int o = note / 12; o > 5; o--)
		hz *= 2.0f;
	rn.drip[i].to = hz * (4294967296.0f / 12000.0f);
	rn.drip[i].inc = rn.drip[i].to * (0.90f - 0.35f * ramp01(F, 0.5f, 1.0f));
	rn.drip[i].g = 0.0f;
	rn.drip[i].k = vel;                     /* (kept here until it falls) */
	rn.drip[i].wait = 1 + wait;
}
static void storm_step(uint32_t k)
{
	int s = turn(A, k);
	if (k % 4u == 0u) {
		const int at = vw.lane[A].pos;
		rn.want = loud(A, s >= 0 ? 0.35f + 0.65f * (float)lp[A].tone[at] * (1.0f / 8.0f) : 0.22f);
		if (s >= 0)
			shown(A, vw.lane[A].note[s], (int)(127.0f * rn.want), (int)(4.0f * step_ms()));
	}
	s = turn(B, k);
	if (s >= 0) {
		const float g = loud(B, 0.4f + 0.6f * lp[B].odd[s]);
		const int n = 1 + (int)((0.5f + 2.4f * F) * vw.lane[B].lfo);
		for (int i = 0; i < n && !mute; i++)
			knock(g * (0.4f + 0.6f * rf()), 1 + (int)(step_ms() * 0.9f * rf()));
		shown(B, vw.lane[B].note[s], (int)(127.0f * g), 60);
	}
	s = turn(C, k);
	if (s >= 0 && !mute) {
		const float g = loud(C, s == 0 ? 1.0f : 0.55f + 0.4f * lp[C].odd[s]);
		drip(vw.lane[C].note[s], g, 0);
		if (lp[C].odd[(s + 4) % 11] < 0.8f * ramp01(F, 0.5f, 1.0f))
			drip(vw.lane[C].note[s], 0.6f * g, (int)(step_ms() * 0.6667f));
		shown(C, vw.lane[C].note[s], (int)(127.0f * g), 160);
	}
}
/* a ms of it, all onto the grains' two sides, at 12 kHz. Says whether there was anything */
#define ROOF 0.6478f                            /* 2 sin(pi * 1262 / 12000): the low-pass, 12 dB an octave, no peak */
#define BED 2.04f
#define KNOCK 139000.0f
#define PAT 0.2611f                             /* 500 Hz: the drops', 24 dB an octave */
static int rain_ms(int32_t sum[2][12])
{
	const float out = mute ? 0.9f : 1.0f;
	const float want = vw.playing && !mute && KIND == RAIN ? rn.want : 0.0f, was = rn.bed;
	int any = 0, close = 0, due = 0;
	if (want > 0.0f)
		patter(was);
	uint32_t x = rn.r;
	rn.bed += (want - was) * (mute ? 0.05f : 0.004f);
	if (rn.bed < 1e-4f)
		rn.bed = 0.0f;
	for (int i = 0; i < KNOCKS; i++) {
		due |= rn.drop[i].wait;
		if (rn.drop[i].wait && --rn.drop[i].wait == 0) {
			rn.drop[i].lo = 0.0f;
			rn.drop[i].bp = rn.drop[i].g;           /* (struck once) */
		}
		close |= rn.drop[i].g > 0.0f && !rn.drop[i].wait;
	}
	if (rn.bed > 0.0f || was > 0.0f || close) {
		float y[2][12], z[2][12];
		any = 1;
		/* the two bands, each off to a new place every few seconds: from 130 to 420 Hz, and higher as F3 rises */
		for (int i = 0; i < 2; i++) {
			x = x * 1664525u + 1013904223u;
			if ((x >> 16) < 40u)
				rn.ft[i] = 0.07f + (0.15f + 0.12f * F) * (float)((x >> 4) & 4095u) * (1.0f / 4095.0f);
			rn.f[i] += (rn.ft[i] - rn.f[i]) * 0.0009f;
		}
		x |= 1u;
		float s0 = rn.s[0], s1 = rn.s[1], s2 = rn.s[2], s3 = rn.s[3], bed = was * BED;
		const float f0 = rn.f[0], f1 = rn.f[1], db = (rn.bed - was) * (BED / 12.0f);
		for (int j = 0; j < 12; j++) {
			x ^= x << 13;
			x ^= x >> 17;
			x ^= x << 5;
			s0 += f0 * s1;
			s1 += f0 * ((float)((int32_t)x >> 16) - s0 - 0.9f * s1);
			s2 += f1 * s3;
			s3 += f1 * ((float)(int16_t)x - s2 - 0.9f * s3);
			y[0][j] = s0 * bed;
			y[1][j] = s2 * bed;
			bed += db;
		}
		rn.s[0] = s0; rn.s[1] = s1; rn.s[2] = s2; rn.s[3] = s3;
		/* a drop: one blow, and what it strikes sounds on for a moment. Then the mids and the highs off all of them together, which
		 * also rounds each one's start */
		for (int j = 0; j < 12; j++)
			z[0][j] = z[1][j] = 0.0f;
		for (int i = 0; i < KNOCKS; i++) {
			float lo = rn.drop[i].lo, bp = rn.drop[i].bp;
			if (rn.drop[i].g == 0.0f || rn.drop[i].wait)
				continue;
			const float f = rn.drop[i].f, d = rn.drop[i].k, r = KNOCK * rn.drop[i].pan, l = KNOCK - r;
			for (int j = 0; j < 12; j++) {
				lo += f * bp;
				bp -= f * (lo + d * bp);
				z[0][j] += l * bp;
				z[1][j] += r * bp;
			}
			rn.drop[i].lo = lo;
			rn.drop[i].bp = bp;
			if (lo * lo + bp * bp < 1e-7f)
				rn.drop[i].g = 0.0f;
		}
		for (int i = 0; i < 2; i++) {
			float *p = rn.pat[i], a = p[0], b = p[1], c = p[2], d = p[3];
			for (int j = 0; j < 12; j++) {
				a += PAT * b;
				b += PAT * (z[i][j] - a - 1.848f * b);
				c += PAT * d;
				d += PAT * (a - c - 0.765f * d);
				y[i][j] += c;
			}
			p[0] = a; p[1] = b; p[2] = c; p[3] = d;
		}
		/* the roof: last, so that nothing begins with a tick */
		for (int i = 0; i < 2; i++) {
			float lo = rn.roof[2 * i], bp = rn.roof[2 * i + 1];
			for (int j = 0; j < 12; j++) {
				lo += ROOF * bp;
				bp += ROOF * (y[i][j] - lo - 1.4142f * bp);
				sum[i][j] += (int32_t)lo;
			}
			rn.roof[2 * i] = lo;
			rn.roof[2 * i + 1] = bp;
		}
	}
	rn.r = x | 1u;
	for (int i = 0; i < 3; i++) {
		due |= rn.drip[i].wait;
		if (rn.drip[i].wait && --rn.drip[i].wait == 0) {
			rn.drip[i].g = rn.drip[i].k * 0.30f;
			rn.drip[i].ph = 0;
		}
		const float g = rn.drip[i].g;
		if (g < 1e-3f || rn.drip[i].wait)
			continue;
		any = 1;
		rn.drip[i].inc += (rn.drip[i].to - rn.drip[i].inc) * 0.05f;
		rn.drip[i].g = g * 0.9869f * out;       /* (60 dB in half a second; the last 10 are left out) */
		const uint32_t inc = (uint32_t)rn.drip[i].inc;
		int32_t q = (int32_t)(g * 4194304.0f);
		const int32_t dq = ((int32_t)(rn.drip[i].g * 4194304.0f) - q) / 12;
		uint32_t ph = rn.drip[i].ph;
		int32_t *to = sum[i & 1];
		for (int j = 0; j < 12; j++) {          /* (two parabolas for a sine) */
			const int32_t a = (int32_t)ph >> 17, b = a < 0 ? -a : a;
			to[j] += times(a * (16384 - b) * 4, q);
			ph += inc;
			q += dq;
		}
		rn.drip[i].ph = ph;
	}
	rn.wet = any || due;
	return any;
}

/* ================================================================ 4: frozen chords
 * A second of the reverb is caught early in every chord and held until just before the next one,
 * rising and falling, so no chord is held over another. A: the hold. B: the same an octave down.
 * C: bright pieces of it an octave up, on a loop of seven.
 * F3: A, B, C; then the hold is chopped, more and more, into the sixteenths of its row, and some
 * of C goes a twelfth up. */
static const lane_def ICE[QD_LANES] = {
	{16, 1, 0, 6, 4, 0, 0.04f, 0.15f, 0.85f, 0.35f, 0.70f},
	{ 4, 4, 0, 6, 9, 0, 0.14f, 0.42f, 0.90f, 1.00f, 1.00f},
	{ 7, 2, 0, 6, 5, 0, 0.42f, 0.72f, 0.80f, 0.35f, 0.80f},
};
/* How much of what is being caught is in tune with the chord: a narrow filter on each of the 24 notes
 * from C3 up, at 2 kHz. A zap mid-sweep or a drum's own pitch in the reverb would otherwise drone on
 * for a whole chord. Such a catch is dropped and the next sixteenth starts another; after two, a
 * little less will do */
#define EARS 24
static const float EAR[EARS] = {        /* 2 cos(2 pi hz / 2000) */
	1.833475f, 1.813405f, 1.790960f, 1.765872f, 1.737842f, 1.706546f, 1.671624f, 1.632687f,
	1.589308f, 1.541026f, 1.487346f, 1.427736f, 1.361631f, 1.288438f, 1.207539f, 1.118303f,
	1.020096f, 0.912299f, 0.794328f, 0.665666f, 0.525899f, 0.374763f, 0.212199f, 0.038430f,
};
static float ear[EARS][2];
static void listen(float a, float b)
{
	for (int i = 0; i < EARS; i++) {
		const float k = EAR[i], s = a + k * ear[i][0] - ear[i][1];
		ear[i][1] = s;
		ear[i][0] = b + k * s - ear[i][0];
	}
}
static int in_tune(void)
{
	float all = 0.0f, on = 0.0f;
	for (int i = 0; i < EARS; i++) {
		const float p = ear[i][0], q = ear[i][1], e = p * p + q * q - EAR[i] * p * q;
		all += e;
		if (in_chord(48 + i))
			on += e;
	}
	return on > (fz.tries++ < 2 ? 0.8f : 0.7f) * all;
}
static void ice_rolled(void)
{
	fresh();
	for (int s = 0; s < 16; s++)
		height(A, s, 0.5f);
	for (int s = 0; s < 4; s++)
		height(B, s, 0.1f);
	for (int s = 0; s < 7; s++)
		height(C, s, lp[C].odd[s] < 0.35f ? 0.95f : 0.75f);
}
/* a piece of the half being held, from a place of its own */
static void held(int l, float rate, float ms, int shape, float g)
{
	const float span = ms * 8.0f * rate, room = (float)HALF - 8.0f - span;
	grain *p = fz.have ? grain_new(ms, shape, g) : 0;
	if (!p)
		return;
	p->live = (uint8_t)(l - A + 1);
	p->m = mem;
	p->mask = MEM - 1u;
	p->at = fz.half * HALF + 2u + (uint32_t)(room > 0.0f ? room * rf() : 0.0f);
	p->inc = (int32_t)(rate * 8.0f * (65536.0f / 12.0f));
}
static void tail(const float *l, const float *r, int n);
static void catch_(void)                /* into the half not being held */
{
	fz.left = HALF;
	fz.peak = 0;
	for (int i = 0; i < EARS; i++)
		ear[i][0] = ear[i][1] = 0.0f;
#ifdef QD_OPEN
	ice_sum = ice_low = 0.0f;
#endif
	gl_ext_tail = tail;
}
#ifdef QD_OPEN
void tex_ice(float loud_)
{
	if (loud_ > 0.0f) {
		ice_loud = loud_;
		ice_wait = ice_c = ice_dim = 0;
		fz.have = fz.tries = 0;
		catch_();
	}
	fz.want = 0;
}
#endif
static void ice_step(uint32_t k)
{
	const int n = chord_steps(), c = (int)chord_at(k);
#ifdef QD_OPEN
	if (ICED) {                             /* another chord: what rings of that one is held, if there is enough of it. If not, this one goes on */
		if (c < ice_c) {
			fz.tries = 0;
			ice_dim = 1;
			ice_wait = 700;
		}
		ice_c = c;
	} else
#endif
	if (F > 0.02f && !fz.left && (c == 6 || (!fz.have && c > 3 && c < n - (n > 32 ? 24 : 16))))
		catch_();
	if (!ICED && (c == n - 5 || c == 0))
		fz.want = fz.tries = 0;
	const int s = turn(A, k);
	fz.gate = s >= 0 ? 1.0f : 0.0f;
	if (s >= 0)
		shown(A, vw.lane[A].note[s], (int)(127.0f * loud(A, 1.0f)), (int)step_ms());
	const int b = turn(B, k);
	if (b >= 0) {
		const float ms = 8.0f * step_ms() > 1900.0f ? 1900.0f : 8.0f * step_ms();
		held(B, 0.5f, ms, ARCH, 1.0f);
		shown(B, vw.lane[B].note[b], (int)(127.0f * loud(B, 1.0f)), (int)(4.0f * step_ms()));
	}
	const int t = turn(C, k);
	if (t >= 0) {
		const int far = lp[C].odd[t] < 0.35f && lp[C].odd[(t + 3) % 7] < ramp01(F, 0.5f, 1.0f);
		const float g = loud(C, 0.6f + 0.4f * lp[C].odd[(t + 1) % 7]), ms = far ? 250.0f : 90.0f + 280.0f * vw.lane[C].lfo;
		held(C, far ? 3.0f : 2.0f, ms, PLUCK, g);
		shown(C, vw.lane[C].note[t], (int)(127.0f * g), (int)ms);
	}
}
static void ice_tick(uint32_t inc)
{
	(void)inc;
	const float st = ICED ? 60.0f : step_ms(), chop = (ICED ? 0.5f : 1.0f) * ramp01(F, 0.45f, 1.0f);
#ifdef QD_OPEN
	if (ICED && ice_wait && --ice_wait == 0)
		catch_();
#endif
	/* up over eight sixteenths, down over four */
	fz.hold += fz.want ? 1.0f / (8.0f * st) : -1.0f / (4.0f * st);
#ifdef QD_OPEN
	if (ICED && ice_dim && fz.hold > 0.35f)
		fz.hold -= 2.0f / (8.0f * st);
#endif
	fz.hold = clamp01(fz.hold);
	static float g;
	g += (fz.gate - g) * (fz.gate > g ? 0.12f : 0.025f);
	live[1] = fz.norm * fz.hold * loud(A, 1.0f) * (1.0f - chop * (1.0f - g));
	live[2] = fz.norm * fz.hold * loud(B, 1.0f);
	live[3] = fz.norm * (fz.hold < 0.25f ? 4.0f * fz.hold : 1.0f);
	if (fz.have && F > 0.004f && --fz.wait <= 0) {
		held(A, flip ? 1.002f : 0.998f, 520.0f, ARCH, 1.0f);
		fz.wait = 260;
	}
	tone_k = 0.45f + 0.35f * F;
}
/* the reverb's output, a ms of it: into the memory while a chord is being caught, at 8 kHz, four
 * times as loud */
static void tail(const float *l, const float *r, int n)
{
	if (!fz.left || KIND != FROZEN) {
		gl_ext_tail = 0;
		return;
	}
	int16_t *to = mem + (fz.half ^ 1u) * HALF + (HALF - fz.left);
	float four[2] = {0.0f, 0.0f};
	for (int i = 0; i + 2 < n; i += 3) {
		const int x = to16((l[i] + r[i] + l[i + 1] + r[i + 1] + l[i + 2] + r[i + 2]) * (4.0f / 6.0f));
		*to++ = (int16_t)x;
		four[i >= n / 2] += (float)x;
#ifdef QD_OPEN
		ice_low += 0.138f * ((float)x - ice_low);
		ice_sum += ((float)x - ice_low) * ((float)x - ice_low);
#endif
		fz.peak = x > fz.peak ? x : -x > fz.peak ? -x : fz.peak;
		if (--fz.left == 0)
			break;
	}
	listen(four[0], four[1]);
	if (fz.left)
		return;
#ifdef QD_OPEN
	const float x = ICED ? ice_loud * ICE_K * 16384.0f / __builtin_sqrtf(ice_sum * (1.0f / HALF) + 1.0f) : 0.0f;
	if (ICED && fz.peak > 60 && (!fz.have || (x <= ICE_MOST && in_tune()))) {      /* (the first is what there was, whatever that is) */
		fz.half ^= 1u;
		fz.have = fz.want = 1;
		fz.wait = ice_dim = 0;
		fz.norm = x > ICE_MOST ? ICE_MOST : x;
		return;
	}
	if (ICED) {
		if (!fz.have || fz.tries < 3)
			ice_wait = 300;
		else
			ice_dim = 0;
		fz.tries += fz.tries < 9;
		return;
	}
#endif
	fz.have = 0;
	if (fz.peak > 160 && in_tune()) {       /* (nothing there to hold, below that) */
		fz.half ^= 1u;
		fz.have = fz.want = 1;
		fz.wait = 0;
		const float x = 5600.0f / (float)fz.peak;
		fz.norm = x > 5.0f ? 5.0f : x;
	}
}

/* ================================================================ into Glag's mix */
static float lim = 1.0f, peak;          /* the ceiling's gain; the last ms's loudest, both sides together */
/* what else is made here, 24 kHz (on its own, so that the rest of mix() keeps its registers) */
static __attribute__((noinline)) void others(float *hl, float *hr, float *e, float *v)
{
	beyond_via(room_mix, 1, hl, hr, e, v);
	if (drums_busy())
		beyond_via(drums_mix, 1, hl, hr, e, v);
	if (airs_busy())
		beyond_via(airs_mix, 3, hl, hr, e, v);
	if (saws_on)
		beyond_via(saws_mix, 3, hl, hr, e, v);
	if (bells_on)
		beyond_via(bells_mix, 2, hl, hr, e, v);
}
static void textures(float *hl, float *hr, float *e, float *v)
{
	const int kind = KIND;
	if (F <= 0.004f && !ng && !busy) {      /* nothing on, nothing ringing */
		had = 0;
		return;
	}
	if (kind == GRAINS) {                   /* the mix, kept before anything is added to it */
		float lo = keep_s;              /* (from 150 Hz up: a piece of a thump is only a bump) */
		for (int i = 0; i < 24; i += 2) {
			const float x = 0.5f * (hl[i] + hr[i] + hl[i + 1] + hr[i + 1]);
			lo += 0.0755f * (x - lo);
			mem[wr++ & (MEM - 1u)] = to16(x - lo);
		}
		keep_s = lo;
		had += had < MEM ? 12u : 0u;
	}
	int32_t sum[2][12];
	for (int j = 0; j < 12; j++)
		sum[0][j] = sum[1][j] = 0;
	int any = ng;
	for (int i = 0; i < NG && ng; i++)
		if (gr[i].on) {
			grain_run(&gr[i], sum[gr[i].side]);
			if (mute == 1)
				gr[i].on = 0;
			ng -= !gr[i].on;
		}
	if (kind == RAIN || rn.wet)
		any += rain_ms(sum);
	if (mute)
		mute--;
	if (any)
		busy = 40;
	else if (busy)
		busy--;
	else
		return;
	/* The two sides as a middle and a difference; a soft low-pass on both; nothing below 90 Hz in the
	 * middle (the drums read slowly would be all of it); then up to 24 kHz, a sample and the point
	 * halfway to it. A ceiling: when a loud moment is caught by several pieces at once, the next ms
	 * is turned down, and it comes back over fifty */
	const float top = 0.36f * 262144.0f, k = tone_k;
	static float was = 1.0f;                /* (the dropouts' gain, a ms ago) */
	float g = lim * was * (0.6f / 262144.0f);
	was = (ICED && !sidec.on ? 1.0f : gain[2] * (ICED ? 1.0f : drama.dry)) * PART_AT(2);        /* (what is held isn't cut, nor thinned by a punch-in) */
	const float back = lim + (1.0f - lim) * 0.02f, need = peak > top ? top / peak : 1.0f;
	lim = need < back ? need : back;
	const float dg = (lim * was * (0.6f / 262144.0f) - g) * (1.0f / 12.0f);
	float m = tone_s[0], d = tone_s[1], lo = low_s, a0 = up_s[0], b0 = up_s[1], mid[12];
	int32_t pk = 0;
	for (int i = 0; i < 12; i++) {
		const int32_t x = sum[0][i], y = sum[1][i], xy = x + y, w = xy < 0 ? -xy : xy;
		pk = w > pk ? w : pk;
		m += k * ((float)xy * g - m);
		d += k * ((float)(x - y) * 0.42f * g - d);
		g += dg;
		lo += 0.046f * (m - lo);
		const float c = m - lo, a = c + d, b = c - d;
		mid[i] = c;
		hl[2 * i] += 0.5f * (a0 + a);
		hl[2 * i + 1] += a;
		hr[2 * i] += 0.5f * (b0 + b);
		hr[2 * i + 1] += b;
		a0 = a;
		b0 = b;
	}
	peak = (float)pk;
	tone_s[0] = m; tone_s[1] = d; low_s = lo; up_s[0] = a0; up_s[1] = b0;
	/* the sends take every other sample, twice as loud: the echo and the reverb run at 8 and 12 kHz,
	 * behind filters of their own. (The echo goes on into the reverb) */
	const float vs = kind == GRAINS ? 1.2f : 0.0f;
	const float es = kind == RAIN ? 0.9f : kind == HAZE ? wild_s : 0.0f;
	if (vs > 0.0f)
		for (int i = 0; i < 12; i++)
			v[2 * i] += vs * mid[i];
	if (es > 0.0f)
		for (int i = 0; i < 12; i++)
			e[2 * i] += es * mid[i];
}
static void mix(float *hl, float *hr, float *e, float *v, int n)
{
	(void)n;                                /* (24: a ms) */
#ifdef QD_SIDEC
	if (sidec.on) {
		sidec_mix(hl, hr, e, v);
#ifdef QD_OPEN
		textures(hl, hr, e, v);         /* (a glue's) */
#endif
		return;
	}
	if (sidec.a < 1.0f) {                   /* on the way to side C, or back */
		float t[4][24] = {{0}}, *const to[4] = {hl, hr, e, v};
		others(t[0], t[1], t[2], t[3]);
		textures(t[0], t[1], t[2], t[3]);
		for (int c = 0; c < 4; c++)
			for (int i = 0; i < 24; i++)
				to[c][i] += sidec.a * t[c][i];
		return;
	}
#endif
	others(hl, hr, e, v);
#ifdef QD_DESCENTS
	if (bey.busy) {
		float d[4][24];
		const float *from[4] = {hl, hr, e, v};
		for (int c = 0; c < 4; c++)
			for (int i = 0; i < 24; i++)
				d[c][i] = from[c][i];
		textures(hl, hr, e, v);
		beyond_mix(0, (const float (*)[24])d, hl, hr, e, v);
		return;
	}
#endif
	textures(hl, hr, e, v);
}
void tex_init(void)
{
	gl_ext_pre = mix;
	gl_ext_tail = 0;
	for (int i = 0; i < NG; i++)
		gr[i].on = 0;
	ng = 0;
	mute = 0;
	had = 0;
#ifdef QD_OPEN
	rn.wet = busy = 0;                      /* (side C hears them too) */
#endif
}
static void none(float *c) { (void)c; }

/* (their Glag channel only holds a light voice, silent) */
const preset_def TEX[QD_PRESETS] = {
	{GV_MARIMBA, 0, 0.5f, 0, 0, CRUMB, crumb_rolled, crumb_step, crumb_tick, none},
	{GV_MARIMBA, 0, 0.5f, 0, 0, SMOKE, smoke_rolled, smoke_step, smoke_tick, none},
	{GV_MARIMBA, 0, 0.5f, 0, 0, STORM, storm_rolled, storm_step, 0, none},
	{GV_MARIMBA, 0, 0.5f, 0, 0, ICE, ice_rolled, ice_step, ice_tick, none},
	{GV_MARIMBA, 0.60f, 0.5f, 0.35f, 0.60f, BOX, box_rolled, box_step, box_tick, box_patch},        /* (offworld.c) */
};

/* SPDX-License-Identifier: MIT
 * Light pads, made here at 24 kHz and mixed in before Glag's echo and reverb, as the light drums are. They take each
 * harbor's own envelope, filter, gate and dropouts (char.c), which Glag's Choir and Cello, with envelopes of their own,
 * would not.
 *
 * Three voices at most (the hum has six), two oscillators each, one on either side. An oscillator reads one turn of a wave from a table,
 * drawn from its overtones when the pad is put on. The table has two columns: the wave with its filter shut, and open.
 * A voice's filter is where it reads between the two, so it costs nothing. Two pads have waves that never stay the same:
 * they read one column while the other is drawn afresh, then go over to it. And one is only noise, through resonances on
 * the chord.
 *
 * Towards something soft, a note slides from the one its voice had before. */
#include "qd_core.h"

#define SR 24000.0f
#define N 24                            /* a ms */
#define HALF (SR / 2.0f)                /* the wind is low: worked out at 12 kHz */
#define LINES QD_LANES
#define SIX (2 * LINES)                 /* the hum's: two voices of three notes */
#define WAVE 512
#define TOP 12                          /* overtones */
#define TURNS (4294967296.0f / SR)      /* Hz to a phase's step */

typedef struct {
	uint8_t shut[TOP], open[TOP];   /* the overtones, filter shut and open: % of the loudest */
	float a[LINES], b[LINES];       /* the two oscillators' pitch over the note's, by voice */
	float beat;                     /* and how many Hz the second is above it */
	float rate, vib;                /* a vibrato: Hz, and how far, of the pitch */
	float wow;                      /* slow and uneven, as far */
	float breath;                   /* noise under the notes */
	float part, every;              /* the share of its loudness that comes and goes by itself; about how many seconds a turn */
	uint8_t apart;                  /* its two oscillators come and go apart */
	float loud[LINES];              /* the voices against each other */
} air_def;
#define ONE {1.0f, 1.0f, 1.0f}
static const air_def K[AIRS] = {
	/* (a chord: its three notes as loud as each other, the first being struck a little harder, and never far down) */
	[AIR_HUM] = {{100, 12, 4}, {100, 45, 28, 14, 9, 5}, ONE, ONE, 0.35f, 0.0f, 0.0f, 0.0015f, 0.0f, 0.35f, 5.0f, 0, {0.73f, 0.8f, 0.8f}},
	/* (the root's own partials as a bar of iron has them: 1, 1.51, 2.42, 3.76. The second voice is a fifth up) */
	[AIR_IRON] = {{100, 8, 3}, {100, 40, 24, 14, 8, 5}, {1.0f, 1.0067f, 1.0f}, {2.42f, 2.507f, 1.0f}, 0.0f, 0.0f, 0.0f, 0.010f, 0.02f, 0.80f, 0.9f, 1, {1.0f, 0.8f, 0.0f}},
	/* oo, and ah */
	[AIR_CHOIR] = {{100, 62, 26, 8, 3, 1}, {55, 80, 100, 78, 34, 14, 7, 9, 14, 10, 4, 2}, ONE, {1.0035f, 0.9960f, 1.0045f}, 0.0f, 5.1f, 0.0065f, 0.006f, 0.010f, 0.25f, 1.7f, 0, {0.9f, 0.9f, 0.9f}},
	[AIR_WIND] = {{0}, {0}, ONE, ONE, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0, {1.0f, 1.0f, 1.0f}},
	[AIR_WAVE] = {{0}, {0}, ONE, ONE, 0.45f, 0.0f, 0.0f, 0.004f, 0.0f, 0.20f, 2.0f, 0, {0.9f, 0.8f, 0.8f}},
	/* a saw, and one with a resonance in its fifth and sixth */
	[AIR_CHORD] = {{100, 24, 10, 5, 3, 2}, {100, 55, 48, 62, 78, 66, 36, 20, 13, 10, 8, 6}, ONE, {1.0050f, 0.9950f, 1.0060f}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0, {1.0f, 0.9f, 0.9f}},
	[AIR_REED] = {{100, 52, 34, 18, 9, 5, 3}, {82, 78, 90, 100, 74, 52, 56, 34, 24, 18, 12, 8}, ONE, ONE, 0.9f, 5.6f, 0.0020f, 0.0f, 0.012f, 0.12f, 1.3f, 0, {0.9f, 0.9f, 0.9f}},
	[AIR_FLUTES] = {{100, 7, 3}, {100, 34, 18, 6, 4, 2}, ONE, {1.0015f, 0.9990f, 1.0020f}, 0.0f, 4.8f, 0.0022f, 0.012f, 0.05f, 0.18f, 0.8f, 0, {0.8f, 1.0f, 1.0f}},
	[AIR_BOWS] = {{100, 46, 22, 12, 7, 4, 3}, {100, 70, 62, 34, 40, 30, 18, 16, 14, 11, 9, 7}, ONE, {1.0025f, 0.9972f, 1.0030f}, 0.0f, 5.3f, 0.0045f, 0.004f, 0.025f, 0.35f, 1.6f, 0, {1.0f, 0.9f, 0.9f}},
	[AIR_GLASS] = {{100, 2}, {100, 12, 5, 0, 3}, ONE, ONE, 1.1f, 0.0f, 0.0f, 0.0015f, 0.006f, 0.45f, 2.4f, 1, {0.8f, 1.0f, 0.9f}},
	[AIR_TONES] = {{0}, {0}, ONE, {1.0010f, 0.9992f, 1.0013f}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0, {1.0f, 0.8f, 0.8f}},
};
#define MOVES(k) ((k) == AIR_WAVE || (k) == AIR_TONES)

typedef struct {
	uint8_t stage;                  /* 0 silent, 1 coming up, 2 there, 3 let go */
	float hz, env, vel, now;        /* now: its loudness as last played */
	float open;                     /* its filter */
	float off;                      /* semitones from its note, while it slides there */
	float note;
	uint32_t pa, pb, vib;
	int t;                          /* ms */
	float z[2], to[2];              /* how loud each oscillator is by itself, and where that is going */
	float drift, drift_to;
	uint32_t ga, gb;                /* what each oscillator plays of the two columns */
	uint32_t ia, ib, dg;            /* the hum's: its oscillators' steps, and its gains' */
	float a, dec, s;                /* the hum's: its own shape */
	float y1[2], y2[2], c[2], r[2], k[2]; /* the wind's resonances */
} air;
static air V[SIX];
static union { int16_t at[WAVE + 1][2]; uint32_t word[WAVE + 1]; } W;   /* (the last is the first again) */
static float over[2][TOP];              /* the overtones a table is drawn from */
static float point[TOP], mean;          /* the wandering wave's */
static struct {
	uint8_t kind, next, wait;       /* wait: ms until the old pad is gone, before the new one is drawn */
	uint8_t late;                   /* the same, when the old one is Glag's */
	uint16_t at;                    /* entries drawn */
	uint8_t col, fresh;             /* a moving wave: the column heard; its first is being drawn */
	float go;                       /* and how far over to the other */
	float a, s, f0, f1;
	float dec, rel, turn;           /* what a ms leaves of its fall, its end, its filter's move */
	float wake, lean;               /* what comes and goes: how often it sets out elsewhere, and how fast it gets there */
	int32_t low, low2;              /* the breath's filter; the wind's last sample */
	int32_t last[2];
	uint32_t slow;
} S;
static uint32_t rn = 1;
static int32_t sum[N][2];               /* the two sides, with a wave as loud as it goes at FULL */
#define FULL 536870912.0f
static float hiss[N / 2];

static inline float white(void) { rn = rn * 1664525u + 1013904223u; return (float)(int32_t)rn * (1.0f / 2147483648.0f); }
static float unit(void) { rn = rn * 1664525u + 1013904223u; return (float)(rn >> 8) * (1.0f / 16777216.0f); }
/* a sine for 2^32 a turn */
static inline float sine(uint32_t p)
{
	const float x = (float)(int32_t)p * (1.0f / 2147483648.0f), y = 4.0f * x * (1.0f - __builtin_fabsf(x));
	return y * (0.775f + 0.225f * __builtin_fabsf(y));
}
static float root(float x)              /* its square root */
{
	union { float f; uint32_t u; } g = {x};
	g.u = (g.u >> 1) + 0x1FBD1DF5u;         /* (near enough: half its exponent) */
	g.f = 0.5f * (g.f + x / g.f);
	return 0.5f * (g.f + x / g.f);
}

/* the share of what is left after a ms, when 60 dB go in t seconds */
static float fall(float t) { return exp2_(-0.00996578f / t); }

/* ---- the table ---- */
/* overtones made as loud as each other pad's: a table's level is its RMS */
static void even(float *a)
{
	float s = 1e-6f;
	for (int h = 0; h < TOP; h++)
		s += a[h] * a[h];
	const float g = 0.24f * 32767.0f / root(0.5f * s);
	for (int h = 0; h < TOP; h++)
		a[h] *= g;
}
static int16_t to16(float x) { return (int16_t)(x > 32767.0f ? 32767.0f : x < -32767.0f ? -32767.0f : x); }
static void put(float x, float y, int both)     /* a moving wave's first is both its columns */
{
	if (both || S.fresh || S.col)
		W.at[S.at][0] = to16(x);
	if (both || S.fresh || !S.col)
		W.at[S.at][1] = to16(y);
}
static void draw(int n, int cols)
{
	for (; n && S.at < WAVE; n--, S.at++) {
		/* (each overtone's sine out of the two before it) */
		const uint32_t p = (uint32_t)S.at << 23;
		const float twice = 2.0f * sine(p + 0x40000000u);
		float x = 0.0f, y = 0.0f, s = sine(p), was = 0.0f;
		for (int h = 0; h < TOP; h++) {
			x += over[0][h] * s;
			y += over[1][h] * s;
			const float next = twice * s - was;
			was = s;
			s = next;
		}
		put(x, cols == 2 ? y : x, cols == 2);
		W.word[WAVE] = W.word[0];
	}
}
/* the wandering wave: twelve points, joined smoothly, and as much of a plain sine as its filter is shut */
static void draw_wave(int n, float open)
{
	for (; n && S.at < WAVE; n--, S.at++) {
		const float x = (float)S.at * ((float)TOP / (float)WAVE);
		const int i = (int)x;
		const float f = x - (float)i, y0 = point[i], y1 = point[i == TOP - 1 ? 0 : i + 1];
		const float w = y0 + (y1 - y0) * f * f * (3.0f - 2.0f * f) - mean, s = 0.34f * sine((uint32_t)S.at << 23);
		const float z = 32767.0f * (s + (0.45f * w - 0.7f * s) * open);
		put(z, z, 0);
	}
}
/* what a moving wave is about to be */
static void next_wave(float open)
{
	S.at = 0;
	S.slow += 1u;
	if (S.kind == AIR_WAVE) {
		mean = 0.0f;
		for (int i = 0; i < TOP; i++) {
			const float y = point[i] + 0.16f * white();
			point[i] = y > 1.0f ? 2.0f - y : y < -1.0f ? -2.0f - y : y;
			mean += point[i] * (1.0f / (float)TOP);
		}
		return;
	}
	/* each overtone swells and goes in its own time, 5 to 17 seconds. (Not the seventh and the eleventh, which are in no key) */
	for (int h = 0; h < TOP; h++) {
		const float up = 0.5f + 0.5f * sine(S.slow * (uint32_t)(4294967296.0f * 0.192f / (5.0f + 1.1f * (float)h)) + (uint32_t)h * 1640531527u);
		const float shut = 1.0f - (float)h / (2.0f + 10.0f * open);
		over[0][h] = h == 6 || h == 10 || shut <= 0.0f ? 0.0f : shut * (h ? up * up : 0.5f + 0.5f * up) * (h == 4 || h == 8 ? 0.35f : 1.0f) / (1.0f + 0.35f * (float)h);
	}
	even(over[0]);
}
static void put_on(void)
{
	S.kind = S.next;
	S.at = S.kind == AIR_WIND ? WAVE : 0;
	S.col = 0;
	S.go = 1.0f;
	S.low = S.low2 = S.last[0] = S.last[1] = 0;
	S.wake = 0.0016f / K[S.kind].every;
	S.lean = 0.004f / K[S.kind].every;
	for (int i = 0; i < SIX; i++) {
		V[i].stage = 0;
		V[i].now = V[i].env = 0.0f;
		V[i].ga = V[i].gb = 0;
	}
	for (int h = 0; h < TOP; h++) {
		over[0][h] = 0.01f * (float)K[S.kind].shut[h];
		over[1][h] = 0.01f * (float)K[S.kind].open[h];
	}
	if (!MOVES(S.kind)) {
		even(over[0]);
		even(over[1]);
	} else {
		next_wave(0.5f);
		S.fresh = 1;
	}
}
void air_wear(int kind)
{
	if (!kind) {                            /* (one of Glag's: what still sounds may ring out) */
		S.rel = fall(0.3f);
		S.late = 34;
		S.next = S.wait = 0;
		return;
	}
	S.next = (uint8_t)kind;
	S.wait = airs_busy() ? 12 : 1;
}

/* ---- the notes ---- */
void air_shape(float a, float r)
{
	S.a = 0.001f / (a > 0.004f ? a : 0.004f);
	S.dec = fall(chr.d);
	S.s = chr.s;
	S.rel = fall(r > 0.05f ? r : 0.05f);
	S.f0 = chr.f0;
	S.f1 = chr.f1;
	S.turn = fall(chr.ft > 0.02f ? chr.ft : 0.02f);
}
void air_own(int i, float a, float d, float s)
{
	V[i].a = 0.002f / (a > 0.03f ? a : 0.03f);      /* (in two ms) */
	V[i].dec = fall(0.5f * d);
	V[i].s = s;
}
void air_note(int i, int note, int vel)
{
	air *v = &V[i];
	const float was = v->note;
	v->note = (float)note;
	v->hz = 440.0f * exp2_(((float)note - 69.0f) * (1.0f / 12.0f));
	v->off = sea.soft > 0.06f && was > 0.0f && was - v->note < 13.0f && v->note - was < 13.0f ? was - v->note : 0.0f;
	v->vel = (float)vel * (1.0f / 127.0f);
	if (!v->stage) {
		v->env = 0.0f;
		v->y1[0] = v->y1[1] = v->y2[0] = v->y2[1] = 0.0f;
		v->z[0] = v->z[1] = 0.6f;
		v->pa = v->pb = v->ga = v->gb = 0;
	}
	TUNE(if (vw.preset[3] != 6) {           /* (the hum in another harbor: its notes have that one's shape) */
		v->a = 2.0f * S.a;
		v->dec = S.dec * S.dec;
		v->s = S.s;
	})
	v->stage = 1;
	v->t = 0;
	v->open = S.f0;
}
void air_end(int i)
{
	if (V[i].stage)
		V[i].stage = 3;
}
#ifdef QD_TUNE
void air_cut(void)                      /* (tune.c has faded them out) */
{
	for (int i = 0; i < SIX; i++) {
		V[i].stage = 0;
		V[i].now = V[i].env = V[i].note = 0.0f;
		V[i].ga = V[i].gb = 0;
	}
}
#endif
static int sounds(void) { return V[0].stage || V[1].stage || V[2].stage || V[3].stage || V[4].stage || V[5].stage; }
int airs_busy(void) { return sounds() || S.wait || (S.at < WAVE && (S.fresh || !MOVES(S.kind))); }
/* a ms of one voice: its shape, its pitch, where its oscillators are */
static float shape(air *v)
{
	if (S.wait > 1)                         /* (another pad is waiting) */
		v->env *= 0.70f;
	else if (v->stage == 1) {
		if ((v->env += S.a) >= 1.0f) {
			v->env = 1.0f;
			v->stage = 2;
		}
	} else if (v->stage == 2)
		v->env = S.s + (v->env - S.s) * S.dec;
	else if ((v->env *= S.rel) < 0.0006f) {
		v->env = 0.0f;
		v->stage = 0;
	}
	v->open = S.f1 + (v->open - S.f1) * S.turn;
	v->t++;
	return v->env;
}
/* two halves of two words multiplied, and added to a sum; two halves added */
#if defined(__ARM_FEATURE_DSP)
static inline int32_t both(uint32_t a, uint32_t b, int32_t sum) { return __builtin_arm_smlad((int32_t)a, (int32_t)b, sum); }
static inline uint32_t plus(uint32_t a, uint32_t b) { return (uint32_t)__builtin_arm_uadd16(a, b); }
#else
static inline int32_t both(uint32_t a, uint32_t b, int32_t sum) { return sum + (int16_t)a * (int16_t)b + (int16_t)(a >> 16) * (int16_t)(b >> 16); }
static inline uint32_t plus(uint32_t a, uint32_t b) { return ((a + b) & 0xFFFFu) | ((a & 0xFFFF0000u) + (b & 0xFFFF0000u)); }
#endif
/* a gain for each column, one in each half: from where they are, the step for four samples towards two others */
static uint32_t pair(uint32_t g, float shut, float open)
{
	const int x = (int)(shut * 16384.0f), y = (int)(open * 16384.0f);
	return ((uint32_t)(((x > 24000 ? 24000 : x) - (int)(g & 0xFFFFu)) / (N / 4)) & 0xFFFFu) | (uint32_t)(((y > 24000 ? 24000 : y) - (int)(g >> 16)) / (N / 4)) << 16;
}
/* in whole numbers: a wave's two columns are one word, and so are their gains */
static void run(air *v, uint32_t ia, uint32_t ib, uint32_t da, uint32_t db)
{
	uint32_t pa = v->pa, pb = v->pb, ga = v->ga, gb = v->gb;
	int32_t *o = &sum[0][0];
	const uint32_t *w = W.word;
	__asm__("" : "+r"(w));                  /* (one register for the table, and each sample finished before the next: gcc runs out of registers otherwise) */
#define ONE_(k) { o[k] = both(w[pa >> 23], ga, o[k]); pa += ia; o[k + 1] = both(w[pb >> 23], gb, o[k + 1]); pb += ib; __asm__("" : : : "memory"); }
	for (int i = 0; i < N; i += 4, o += 8) {
		ga = plus(ga, da);
		gb = plus(gb, db);
		ONE_(0) ONE_(2) ONE_(4) ONE_(6)
	}
	v->pa = pa;
	v->pb = pb;
	v->ga = ga;
	v->gb = gb;
}
/* ---- the hum: two voices of three notes. They are low, with nothing above 2 kHz in them, so their oscillators are worked out at 6 kHz
 * and what they add up to is brought up to 12; and their shapes and pitches every 2 ms, the first voice's in one and the
 * second's in the next ---- */
#define SECOND 0.80f                    /* the second voice, against the first */
static uint8_t turn_;
static int32_t low_[5 + N / 4][2];      /* the sum at 6 kHz, after the five before */
/* one oscillator, a ms. Notes this low are heard as hiss if the table is read in steps: from each point on a line to the next */
static __attribute__((noinline)) uint32_t osc(uint32_t p, uint32_t inc, uint32_t g, uint32_t dg, int32_t *o)
{
	for (int32_t *end = o + 2 * (N / 4); o != end; o += 4) {
#define LINE(k) { const uint32_t *e = W.word + (p >> 23); const int32_t x = both(e[0], g, 0), y = both(e[1], g, 0) - x; \
		o[k] += x + 2 * (int32_t)(((int64_t)y * (int32_t)(p << 9 >> 1)) >> 32); p += inc; }
		g = plus(g, dg);
		LINE(0)
		LINE(2)
	}
	return p;
}
/* its two filters, one for each voice: each opens and shuts in a time of its own that wanders, 3 to 30 seconds a turn, and the beat
 * of its two oscillators slows down and speeds up with it (pace, of the beat in the table). Two ms of one; 0 shut to 1 open */
static struct { uint32_t ph, inc; float rate, to, pace; uint8_t n; } slow_[2];
static float wander(int i)
{
	if (slow_[i].n++ % 32u == 0u) {         /* (its speed, sixteen times a second) */
		if (unit() < 0.016f)
			slow_[i].to = white();
		slow_[i].rate += (slow_[i].to - slow_[i].rate) * 0.038f;
		slow_[i].pace = exp2_(1.2f * slow_[i].rate);
		slow_[i].inc = (uint32_t)(2.0f * 4294967.296f * (i ? 0.13f : 0.075f) * slow_[i].pace);
	}
	slow_[i].ph += slow_[i].inc;
	return 0.5f + 0.5f * sine(slow_[i].ph);
}
/* every sixteen seconds or so a voice sputters: three to seven soft dips of 4 dB, a tenth to a quarter of a second each, closer and
 * closer or further and further apart. Two ms of it: how loud */
static struct { uint32_t ph, inc; float turn; int left; } dip[2];
static float sputter(int i)
{
	if (!dip[i].left) {
		if (unit() < 0.00012f) {
			dip[i].left = 3 + (int)(5.0f * unit());
			dip[i].inc = (uint32_t)(2.0f * 4294967296.0f / (110.0f + 150.0f * unit()));
			dip[i].turn = 0.84f + 0.36f * unit();
		}
		return 1.0f;
	}
	const uint32_t was = dip[i].ph;
	dip[i].ph += dip[i].inc;
	if (dip[i].ph < was) {
		dip[i].ph = 0;
		dip[i].left--;
		dip[i].inc = (uint32_t)((float)dip[i].inc * dip[i].turn);
	}
	return 0.8f + 0.2f * sine(dip[i].ph + 0x40000000u);
}
/* two ms of a note's shape, its own: S's are for the pads whose notes are all alike */
static float shape_own(air *v)
{
	if (S.wait > 1)
		v->env *= 0.49f;
	else if (v->stage == 1) {
		if ((v->env += v->a) >= 1.0f) {
			v->env = 1.0f;
			v->stage = 2;
		}
	} else if (v->stage == 2)
		v->env = v->s + (v->env - v->s) * v->dec;
	else if ((v->env *= S.rel * S.rel) < 0.0006f) {
		v->env = 0.0f;
		v->stage = 0;
	}
	v->open = S.f1 + (v->open - S.f1) * S.turn * S.turn;
	v->t++;
	return v->env;
}
static void hum(float level, float tone, float slide)
{
	const air_def *d = &K[AIR_HUM];
	const int two = turn_ ^= 1;
	const float filter = 0.25f + 0.75f * wander(two), dips = sputter(two), beat = d->beat * slow_[two].pace;
	for (int i = 0; i < LINES; i++) {
		air *p = &V[two * LINES + i];
		if (!p->stage) {
			p->ga = p->dg = 0;
			continue;
		}
		const float to = shape_own(p) * p->vel * level * d->loud[i] * dips * (two ? SECOND : 1.0f);
		/* (brightest where it is loudest; the first voice opens slowly besides) */
		float x = tone * filter * (0.3f + 0.7f * p->env) * (two ? S.f1 : 0.12f + 0.88f * p->open);
		x = x > 1.0f ? 1.0f : x;
		if (p->hz > 330.0f)                     /* (a note lifted an octave: overtones this rate has no room for) */
			x *= p->hz < 560.0f ? (560.0f - p->hz) * (1.0f / 230.0f) : 0.0f;
		if (unit() < 2.0f * S.wake)             /* what comes and goes by itself */
			p->to[0] = unit();
		p->z[0] += (p->to[0] - p->z[0]) * 2.0f * S.lean;
		if (((unsigned)p->t & 31u) == (unsigned)i)
			p->drift_to = white();
		p->drift += (p->drift_to - p->drift) * 0.012f;
		float hz = p->hz * (1.0f + d->wow * p->drift);
		if (p->off != 0.0f) {
			hz *= exp2_(p->off * (1.0f / 12.0f));
			p->off *= slide;
			p->off = p->off < 0.02f && p->off > -0.02f ? 0.0f : p->off;
		}
		const float z = to * (1.0f - d->part * (1.0f - p->z[0]));
		p->ia = (uint32_t)(hz * (4.0f * TURNS));
		p->ib = (uint32_t)((hz + beat) * (4.0f * TURNS));
		p->dg = pair(p->ga, z * (1.0f - x), z * x);     /* (six steps: two ms of them) */
	}
	for (int i = 0; i < 5; i++) {
		low_[i][0] = low_[i + N / 4][0];
		low_[i][1] = low_[i + N / 4][1];
	}
	for (int i = 5; i < 5 + N / 4; i++)
		low_[i][0] = low_[i][1] = 0;
	for (air *p = V; p != V + SIX; p++)
		if (p->ga | p->dg) {
			p->pa = osc(p->pa, p->ia, p->ga, p->dg, &low_[5][0]);
			p->pb = osc(p->pb, p->ib, p->ga, p->dg, &low_[5][1]);
			p->ga = plus(plus(plus(p->ga, p->dg), p->dg), p->dg);
		}
	for (int k = 0; k < 2; k++)             /* to 12 kHz: a sample, and what lies between it and the next */
		for (int i = 0; i < N / 4; i++) {
			const int32_t *x = &low_[i][k];
			sum[4 * i + 1][k] = x[4];
			sum[4 * i + 3][k] = ((x[4] + x[6]) >> 8) * 150 - ((x[2] + x[8]) >> 8) * 25 + ((x[0] + x[10]) >> 8) * 3;
		}
}
/* one of the wind's resonances; how loud its noise must be for the sound to be as loud at any pitch */
static float narrow(float hz, float wide, float *c, float *r)
{
	const float half = 3.14159265f * hz * (1.0f / HALF), h2 = half * half;
	const float s = half * (1.0f - h2 * (1.0f / 6.0f) * (1.0f - h2 * (1.0f / 20.0f)));
	const float q = 1.0f - 3.14159265f * wide * (1.0f / HALF);
	*c = 2.0f * q * (1.0f - 2.0f * s * s);
	*r = q * q;
	return 2.0f * s * root(2.0f * (1.0f - q * q));
}
static void wind(air *v, int i, float open, float g, float dg)
{
	if (((unsigned)v->t & 3u) == (unsigned)i || v->t < 2) {
		const float wide = 3.0f + 14.0f * open;
		v->k[0] = narrow(v->hz, wide, &v->c[0], &v->r[0]);
		if (!i)
			v->k[1] = 0.7f * narrow(2.0f * v->hz, wide, &v->c[1], &v->r[1]);
	}
	const float c0 = v->c[0], r0 = v->r[0], k0 = v->k[0], c1 = v->c[1], r1 = v->r[1], k1 = v->k[1];
	float a = v->y1[0], b = v->y2[0], p = v->y1[1], q = v->y2[1];
	const float l = FULL * (i == 1 ? 1.0f : i ? 0.35f : 0.7f), r = FULL * (i == 2 ? 1.0f : i ? 0.35f : 0.7f);
	for (int n = 1; n < N; n += 2) {
		const float w = hiss[n >> 1];
		g += dg;
		const float x = c0 * a - r0 * b + k0 * w;
		b = a;
		a = x;
		float y = x;
		if (!i) {
			const float z = c1 * p - r1 * q + k1 * w;
			q = p;
			p = z;
			y += z;
		}
		y *= g;
		sum[n][0] += (int32_t)(l * y);  /* (the samples between them in airs_mix) */
		sum[n][1] += (int32_t)(r * y);
	}
	v->y1[0] = a;
	v->y2[0] = b;
	v->y1[1] = p;
	v->y2[1] = q;
}

#ifdef CX_DEVICE
int airs_one;
float airs_ke, airs_kv;
#endif
/* into Glag's mix, a ms at 24 kHz */
void airs_mix(float *hl, float *hr, float *e, float *v)
{
	if (S.wait && --S.wait == 0)
		put_on();
	if (!S.wait && S.late && S.next)
		S.late--;
	else if (S.at < WAVE && (S.fresh || !MOVES(S.kind))) {  /* the table, in 64 ms */
		if (S.kind == AIR_WAVE)
			draw_wave(8, 0.5f);
		else
			draw(8, MOVES(S.kind) ? 1 : 2);
		S.fresh = S.fresh && S.at < WAVE;
	}
	if (!S.kind || !sounds())
		return;
	const air_def *d = &K[S.kind];
	const float *c = TUNE(tune_ch(3)) NOTUNE(pt.ch[3]);
	const float level = c[CP_LEVEL] * drama.dry * gain[3];
	const float tone = 0.25f + 1.35f * c[CP_TONE];
	const float slide = sea.soft > 0.06f ? 1.0f - 0.004f / (sea.soft < 1.0f ? sea.soft : 1.0f) : 0.97f;
	const float bar = ((float)((vw.step - 1u) & 15u) + (float)(clock_ph >> 8) * (1.0f / 16777216.0f)) * (1.0f / 16.0f);
	for (int i = 0; i < N; i++)
		sum[i][0] = sum[i][1] = 0;
	if (S.kind == AIR_WIND)
		for (int i = 0; i < N / 2; i++)
			hiss[i] = white();
	float breath = 0.0f, open_ = 0.0f;
	if (S.kind == AIR_HUM)
		hum(level, tone, slide * slide);
	for (int i = 0; i < LINES && S.kind != AIR_HUM; i++) {
		air *p = &V[i];
		if (!p->stage)
			continue;
		float to = shape(p) * p->vel * level * d->loud[i];
		float open = tone * (0.12f + 0.88f * p->open);
		open = open > 1.0f ? 1.0f : open;
		open_ = open > open_ ? open : open_;
		if (S.kind == AIR_WIND) {               /* each note loudest in its turn, once a bar */
			float x = bar - (float)i * (1.0f / 3.0f);
			x += x < 0.0f ? 1.0f : 0.0f;
			x = x > 0.5f ? 1.0f - x : x;
			to *= 0.22f + 0.78f * (x < 0.34f ? 1.0f - x * (1.0f / 0.34f) : 0.0f);
			const float dg = (to - p->now) * (2.0f / (float)N);
			wind(p, i, open, p->now, dg);
			p->now = to;
			continue;
		}
		/* what comes and goes by itself */
		if (d->part > 0.0f) {
			for (int o = 0; o <= d->apart; o++) {
				if (unit() < S.wake)
					p->to[o] = unit();
				p->z[o] += (p->to[o] - p->z[o]) * S.lean;
			}
		}
		if (d->wow > 0.0f) {
			if (((unsigned)p->t & 63u) == (unsigned)i)
				p->drift_to = white();
			p->drift += (p->drift_to - p->drift) * 0.006f;
		}
		float hz = p->hz * (1.0f + d->wow * p->drift);
		if (d->vib > 0.0f) {                    /* (it comes in half a second after its note) */
			p->vib += (uint32_t)(4294967.296f * d->rate * (1.0f + 0.07f * (float)i));
			const float deep = p->t < 400 ? 0.0f : p->t < 1200 ? (float)(p->t - 400) * (1.0f / 800.0f) : 1.0f;
			hz *= 1.0f + d->vib * deep * sine(p->vib);
		}
		if (p->off != 0.0f) {
			hz *= exp2_(p->off * (1.0f / 12.0f));
			p->off *= slide;
			p->off = p->off < 0.02f && p->off > -0.02f ? 0.0f : p->off;
		}
		const float za = 1.0f - d->part * (1.0f - p->z[0]), zb = d->apart ? 1.0f - d->part * (1.0f - p->z[1]) : za;
		const float x = MOVES(S.kind) ? S.col ? S.go : 1.0f - S.go : open;
		run(p, (uint32_t)(hz * d->a[i] * TURNS), (uint32_t)((hz * d->b[i] + d->beat) * TURNS), pair(p->ga, to * za * (1.0f - x), to * za * x), pair(p->gb, to * zb * (1.0f - x), to * zb * x));
		breath += to;
	}
	if (S.kind == AIR_WIND || S.kind == AIR_HUM)
		for (int i = 0; i < N; i += 2)
			for (int k = 0; k < 2; k++) {
				sum[i][k] = (S.last[k] >> 1) + (sum[i + 1][k] >> 1);
				S.last[k] = sum[i + 1][k];
			}
	/* a moving wave: the next one drawn, four entries a ms, then over to it in 64 ms */
	if (MOVES(S.kind) && !S.fresh) {
		if (S.at < WAVE) {
			if (S.kind == AIR_WAVE)
				draw_wave(4, open_);
			else
				draw(4, 1);
		} else if ((S.go -= 1.0f / 64.0f) <= 0.0f) {
			S.go = 1.0f;
			S.col ^= 1;
			next_wave(open_);
		}
	}
	if (d->breath > 0.0f) {                 /* between about 700 Hz and 3 kHz */
		const int32_t g = (int32_t)(d->breath * breath * 65536.0f);
		int32_t lo = S.low, l2 = S.low2;
		uint32_t r = rn;
		for (int i = 0; i < N; i++) {
			r = r * 1664525u + 1013904223u;
			lo += (((int32_t)r >> 16) - lo) >> 1;
			l2 += (lo - l2) * 11 >> 6;
			const int32_t x = (lo - l2) * g >> 2;
			sum[i][0] += x;
			sum[i][1] += x;
		}
		rn = r;
		S.low = lo;
		S.low2 = l2;
	}
	const float pan = c[CP_PAN], l = (1.5f - pan) / FULL, r = (0.5f + pan) / FULL, ke = 1.4f * c[CP_ECHO] / FULL, kv = 1.4f * c[CP_VERB] / FULL;
#ifdef CX_DEVICE
	if (airs_one) {                         /* (one speaker: one sum, and its sends are as much of it) */
		airs_ke = ke * (FULL / 1.375f);
		airs_kv = kv * (FULL / 1.375f);
		for (int i = 0; i < N; i++)
			hl[i] += (1.375f / FULL) * (float)(sum[i][0] + sum[i][1]);
		return;
	}
#endif
	for (int i = 0; i < N; i += 2) {        /* (with three eighths of each side in the other) */
		const int32_t x = sum[i][0], y = sum[i][1], x2 = sum[i + 1][0], y2 = sum[i + 1][1];
		const float m = (float)(x + y);
		hl[i] += l * (float)(x + (y >> 2) + (y >> 3));
		hr[i] += r * (float)(y + (x >> 2) + (x >> 3));
		e[i] += ke * m;
		v[i] += kv * m;
		hl[i + 1] += l * (float)(x2 + (y2 >> 2) + (y2 >> 3));
		hr[i + 1] += r * (float)(y2 + (x2 >> 2) + (x2 >> 3));
	}
}

void airs_init(uint32_t seed)
{
	rn = seed ^ 0xC2B2AE35u;
	slow_[0].ph = seed * 40503u;
	slow_[1].ph = seed * 2654435761u;
	slow_[0].rate = slow_[0].to = slow_[1].rate = slow_[1].to = 0.0f;
	slow_[0].n = 0;
	slow_[1].n = 16;                        /* (never both in one ms) */
	slow_[0].inc = slow_[1].inc = 0;
	slow_[0].pace = slow_[1].pace = 1.0f;
	dip[0].ph = dip[1].ph = 0;
	dip[0].left = dip[1].left = turn_ = 0;
	S.kind = S.next = S.wait = S.late = S.fresh = S.col = 0;
	S.at = WAVE;
	S.slow = seed & 0xFFFu;
	for (int i = 0; i < SIX; i++) {
		static const air Z;
		V[i] = Z;
	}
	for (int i = 0; i < TOP; i++)
		point[i] = 1.6f * unit() - 0.8f;
	S.a = 0.003f;
	S.s = S.f0 = S.f1 = S.dec = S.rel = S.turn = 1.0f;
}

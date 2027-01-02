/* SPDX-License-Identifier: MIT
 * The tuning page's filter: a high cut (12 dB an octave) and a low cut (6), with a gain, 24 samples at 24 kHz. */
#ifndef TUNE_FILTER_H
#define TUNE_FILTER_H
#define TE_GLIDE 0.1f                   /* a ms: there in some 20 ms */
typedef struct {
	float g, gt;                    /* the gain, and where it is going */
	float lp, lpt, hp, hpt;         /* the cuts in Hz; 9000 and up, 0: none */
	float a1, a2, a3, h;            /* from them */
	float s1[2], s2[2], l[2];
#ifdef CX_DEVICE
	float wl, wh;                   /* (the cuts the four above are for) */
	unsigned char both;             /* (its first side has the sum of two) */
#endif
	unsigned char on, lp_on, hp_on, warm[2];        /* warm: the high cut has begun, from what sounded just then */
} tune_eq;
static inline float te_tan(float x) { return x * (15.0f - x * x) / (15.0f - 6.0f * x * x); }
static inline void te_set(tune_eq *q, float g, float lp, float hp)
{
	q->gt = g;
	q->lpt = lp <= 0.0f || lp > 9000.0f ? 9000.0f : lp < 60.0f ? 60.0f : lp;
	q->hpt = hp < 10.0f ? 0.0f : hp > 4000.0f ? 4000.0f : hp;
	if (!q->on) {
		q->on = 1;
		q->g = 1.0f;
		q->lp = 9000.0f;
		q->hp = 0.0f;
		for (int i = 0; i < 2; i++)
			q->s1[i] = q->s2[i] = q->l[i] = 0.0f;
	}
}
/* each ms, before its sides: the settings glide. 0: it does nothing */
static inline int te_tick(tune_eq *q)
{
	if (!q->on)
		return 0;
	q->lp += (q->lpt - q->lp) * TE_GLIDE;
	q->hp += (q->hpt - q->hp) * TE_GLIDE;
	if (q->lpt >= 9000.0f && q->lp > 8800.0f)
		q->lp = 9000.0f;
	if (q->hpt == 0.0f && q->hp < 12.0f)
		q->hp = 0.0f;
	const unsigned char l = q->lp < 8800.0f, h = q->hp >= 10.0f;
#ifdef CX_DEVICE                         /* (only what moves is worked out again) */
	if (q->lpt - q->lp < 0.5f && q->lp - q->lpt < 0.5f)
		q->lp = q->lpt;
	if (q->hpt - q->hp < 0.1f && q->hp - q->hpt < 0.1f)
		q->hp = q->hpt;
	if (q->lp == q->wl && q->hp == q->wh)
		goto known;
	q->wl = q->lp, q->wh = q->hp;
#endif
	if (l) {
		const float w = te_tan(q->lp * (3.14159265f / 24000.0f)), k = 1.41421356f;
		q->a1 = 1.0f / (1.0f + w * (w + k));
		q->a2 = w * q->a1;
		q->a3 = w * q->a2;
	}
	if (h) {
		const float w = te_tan(q->hp * (3.14159265f / 24000.0f));
		q->h = 2.0f * w / (1.0f + w);
	}
#ifdef CX_DEVICE
known:
#endif
	q->lp_on = l;
	q->hp_on = h;
	if (!l)
		q->warm[0] = q->warm[1] = 0;
	const float d = q->gt - q->g;
	if (!l && !h && d < 1e-4f && d > -1e-4f && q->gt == 1.0f) {
		q->g = 1.0f;
		for (int i = 0; i < 2; i++)
			q->s1[i] = q->s2[i] = q->l[i] = 0.0f;
		return 0;
	}
	return 1;
}
static inline void te_run(tune_eq *q, int side, float *x, int n)
{
	const float g0 = q->g, dg = (q->gt - q->g) * TE_GLIDE / (float)n;
	float g = g0, s1 = q->s1[side], s2 = q->s2[side], l = q->l[side];
	const float in = !q->warm[side] && q->lp_on ? 1.0f / (float)n : 0.0f;        /* it begins: from what sounds, and over this ms */
	if (in > 0.0f) {
		s1 = 0.0f;
		s2 = x[0] - l;
	}
	q->warm[side] = q->lp_on;
	for (int i = 0; i < n; i++) {
		float y = x[i];
		if (q->hp_on) {
			l += q->h * 0.5f * (y - l);
			y -= l;
		}
		if (q->lp_on) {
			const float v3 = y - s2, v1 = q->a1 * s1 + q->a2 * v3, v2 = s2 + q->a2 * s1 + q->a3 * v3;
			s1 = 2.0f * v1 - s1;
			s2 = 2.0f * v2 - s2;
			y = in > 0.0f ? y + (v2 - y) * in * (float)(i + 1) : v2;
		}
		g += dg;
		x[i] = y * g;
	}
	q->s1[side] = s1;
	q->s2[side] = s2;
	q->l[side] = l;
}
#ifdef CX_DEVICE
/* for one speaker: a ms of x through q's cuts and on into the dry sum and the two sends, its level going from g by dg a sample. The sends are at 12 kHz: neither the echo's tape
 * nor the room takes in more */
static inline __attribute__((always_inline)) void te_go(tune_eq *q, const int lp, const int hp, const float *x, float g, float dg, float kd, float ke, float kv, float *D, float *E, float *V)
{
	float s1 = q->s1[0], s2 = q->s2[0], l = q->l[0];
	const float a1 = q->a1, a2 = q->a2, a3 = q->a3, h = q->h * 0.5f;
#pragma GCC unroll 2
	for (int i = 0; i < 12; i++) {
		float y = x[2 * i], z = x[2 * i + 1];
		if (hp) {
			l += h * (y - l);
			y -= l;
			l += h * (z - l);
			z -= l;
		}
		if (lp) {
			float v3 = y - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
			s1 = v1 + v1 - s1;
			s2 = v2 + v2 - s2;
			y = v2;
			v3 = z - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
			s1 = v1 + v1 - s1;
			s2 = v2 + v2 - s2;
			z = v2;
		}
		g += dg;
		y *= g;
		z *= g;
		D[2 * i] += y * kd;
		D[2 * i + 1] += z * kd;
		y += z;
		E[i] += y * ke;
		V[i] += y * kv;
	}
	if (lp)
		q->s1[0] = s1, q->s2[0] = s2;
	if (hp)
		q->l[0] = l;
}
/* (on: what te_tick() said; the cut's own gain is in g and dg already) */
static __attribute__((noinline)) void te_into(tune_eq *q, int on, float *x, float g, float dg, float kd, float ke, float kv, float *D, float *E, float *V)
{
	ke *= 0.5f, kv *= 0.5f;
	int lp = on && q->lp_on, hp = on && q->hp_on;
	if (lp && !q->warm[0]) {                /* (it begins: te_run() has that) */
		tune_eq t = *q;
		t.g = t.gt = 1.0f;
		te_run(&t, 0, x, 24);
		q->s1[0] = t.s1[0], q->s2[0] = t.s2[0], q->l[0] = t.l[0], q->warm[0] = 1;
		lp = hp = 0;
	}
	if (lp && hp)
		te_go(q, 1, 1, x, g, dg, kd, ke, kv, D, E, V);
	else if (lp)
		te_go(q, 1, 0, x, g, dg, kd, ke, kv, D, E, V);
	else if (hp)
		te_go(q, 0, 1, x, g, dg, kd, ke, kv, D, E, V);
	else
		te_go(q, 0, 0, x, g, dg, kd, ke, kv, D, E, V);
}
#endif
/* while nothing sounds: there at once, so that its next note begins at the right level */
static inline void te_there(tune_eq *q)
{
	if (q->on) {
		q->g = q->gt;
		q->lp = q->lpt;
		q->hp = q->hpt;
	}
}
/* ---- what still rings follows the dials: tune_glag.h, tune_glag2.h ---- */
#define TT_SRC 20                       /* sources: the four channels, unless gl_tail_who() says otherwise, and whatever comes in by gl_ext_pre */
#define TT_B 5
/* x, n samples of source s at 24 kHz (side: 0, or 1 for a second signal of its own), dials and all, as they go into the echo at ke and into the reverb at kv; of
 * that its dials are gain, se, sv and q's cuts */
void gl_tail_in(int s, int side, const float *x, int n, float ke, float kv, float gain, float se, float sv, const tune_eq *q);
/* where a source's dials are now (a channel's own are known) */
void gl_tail_dial(int s, float gain, float se, float sv, float lp, float hp);
/* channel c is source s */
void gl_tail_who(int c, int s);
/* n play as one, as source s: whose, how much of its sound is each one's, and the level each has within it */
void gl_tail_split(int s, int n, const int *who, const float *share, const float *dial);
static inline void te_done(tune_eq *q) { q->g += (q->gt - q->g) * TE_GLIDE; }
#endif

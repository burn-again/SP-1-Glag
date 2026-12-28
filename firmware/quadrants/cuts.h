/* SPDX-License-Identifier: MIT
 * A player's cuts on side C: a high cut (12 dB an octave) and a low cut (6), with a level, 24 samples at 24 kHz. */
#ifndef CUTS_H
#define CUTS_H
#include <stdint.h>
#define CUT_GLIDE 0.1f                  /* a ms: there in some 20 ms */
typedef struct {
	float g, gt;                    /* the level, and where it is going */
	float lp, lpt, hp, hpt;         /* the cuts in Hz; 9000 and up, 0: none */
	float a1, a2, a3, h;            /* from them */
	float s1[2], s2[2], l[2];
	uint8_t on, lp_on, hp_on, warm[2];      /* warm: the high cut has begun, from what sounded just then */
} cut_t;
static inline float cut_tan(float x) { return x * (15.0f - x * x) / (15.0f - 6.0f * x * x); }
static inline void cut_set(cut_t *q, float g, float lp, float hp)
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
static inline int cut_tick(cut_t *q)
{
	if (!q->on)
		return 0;
	q->lp += (q->lpt - q->lp) * CUT_GLIDE;
	q->hp += (q->hpt - q->hp) * CUT_GLIDE;
	if (q->lpt >= 9000.0f && q->lp > 8800.0f)
		q->lp = 9000.0f;
	if (q->hpt == 0.0f && q->hp < 12.0f)
		q->hp = 0.0f;
	const uint8_t l = q->lp < 8800.0f, h = q->hp >= 10.0f;
	if (l) {
		const float w = cut_tan(q->lp * (3.14159265f / 24000.0f)), k = 1.41421356f;
		q->a1 = 1.0f / (1.0f + w * (w + k));
		q->a2 = w * q->a1;
		q->a3 = w * q->a2;
	}
	if (h) {
		const float w = cut_tan(q->hp * (3.14159265f / 24000.0f));
		q->h = 2.0f * w / (1.0f + w);
	}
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
static inline void cut_run(cut_t *q, int side, float *x, int n)
{
	const float g0 = q->g, dg = (q->gt - q->g) * CUT_GLIDE / (float)n;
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
/* after its sides */
static inline void cut_done(cut_t *q) { q->g += (q->gt - q->g) * CUT_GLIDE; }
/* while nothing sounds: there at once, so that its next note begins at the right level */
static inline void cut_there(cut_t *q)
{
	if (q->on) {
		q->g = q->gt;
		q->lp = q->lpt;
		q->hp = q->hpt;
	}
}
#endif

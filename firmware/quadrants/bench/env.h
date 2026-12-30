/* SPDX-License-Identifier: MIT
 * One envelope for every voice: attack, fall, level, length, fade. ctx: 0 the voice, 1 its answer. */
typedef struct { float v, g, t, o; signed char st; } env;     /* level, how hard, how long still held, last block's end */
static struct { float a, d, s, r, gate; } EC[2];
static int ctx;
#ifdef TALLY                                                    /* only the page: how many notes, bubbles and drums ring, block by block */
static int tl_[10];
#define TL(i) (tl_[i]++)
#else
#define TL(i)
#endif
static float dur_;                                              /* how long the tune asks a note to last, seconds */
static void en_on(env *e, float g) { if (e->st && e->g > 0 && g > 0) e->v *= e->g / g; else e->v = 0; e->g = g; e->st = 1; e->t = dur_ < EC[ctx].gate ? dur_ : EC[ctx].gate; }
/* own: the voice's own say in how long it falls, 1 for as the envelope says */
static float en_go(env *e, float own)
{
	const float s = EC[ctx].s;
	if (!e->st) return 0;
	TL(ctx);
	if (e->st < 3 && (e->t -= DT) <= 0) e->st = 3;
	if (e->st == 1) { e->v += EC[ctx].a; if (e->v >= 1) { if (e->v < 1 + EC[ctx].a) e->v = 1; e->st = 2; } }
	else if (e->st == 2) { e->v = s + (e->v - s) * ex2(EC[ctx].d / own); if (s < 2e-4f && e->v < 2e-4f) { e->v = 0; e->st = 0; } }
	else { e->v *= ex2(EC[ctx].r); if (e->v < 2e-4f) { e->v = 0; e->st = 0; } }
	return e->v * e->g;
}
#define RESTS(q) (!(q).en.st && (q).en.o == 0)
#define RAMP(q, own) const float e1_ = en_go(&(q).en, own), de = (e1_ - (q).en.o) * (1.0f / N); float e = (q).en.o; (q).en.o = e1_;

/* The tuning page's hands on a Glag, in glag_engine.c: each channel's gain and cuts after its instrument and before its
 * pan and sends, a little more or less of its tone and sends, and what it is doing. Never in the firmware. */
#include "tune_filter.h"
static tune_eq te_ch[GL_NCH];
static float te_echo[GL_NCH], te_verb[GL_NCH], te_tone[GL_NCH], te_g[GL_NCH];
static float te_seen[GL_NCH];
static int te_krot;                     /* the Kit's drums trade places, 0..2 */
#ifdef CX_DEVICE
enum { te_wipe = 0 };
#else
static const int te_wipe = 1;           /* (te_wiped() has the echo and the reverb to itself, every ms) */
#endif
static int te_wc;                       /* ms: 50 to 11 they go, at 10 they are emptied, and to 0 they come back */
/* What rings in the echo and the reverb went in at its part's dials as they were. So that a dial is heard at once: in five bands, how much of what comes back is
 * whose, and what it would be at the dials as they are now (tune_glag2.h). While nothing is turned this is 1, and does nothing */
static int tt_who[GL_NCH] = {0, 1, 2, 3};
void gl_tune(int c, float gain, float lp, float hp, float tone, float echo, float verb, int mute);
void gl_tune(int c, float gain, float lp, float hp, float tone, float echo, float verb, int mute)
{
	c &= 3;
#ifdef TE_BARE                         /* (to weigh it as the firmware would have it: the level in its table) */
	if (lp <= 0.0f && hp <= 0.0f && gain > 0.0f)
		gain = 1.0f;
#endif
	gain = mute ? 0.0f : gain;
	te_tone[c] = tone;
	te_echo[c] = echo;
	te_verb[c] = verb;
	if (te_ch[c].on || gain != 1.0f || lp > 0.0f || hp > 0.0f)
		te_set(&te_ch[c], gain, lp, hp);
}
/* what channel c would be mixed at, whether or not it is muted here */
float gl_tune_g(int c);
float gl_tune_g(int c) { return te_g[c & 3]; }
/* a channel's send, as its dial has it: all of it where the patch is made from dials (TT_SENDS), and otherwise only what the dial adds to it, as a factor: what
 * the piece itself does with its sends is no dial, and rings as it went in */
static float te_send(float own, float add)
{
	const float x = clampf(own + add, 0.0f, 1.0f);
#ifdef TT_SENDS
	return x;
#else
	return add == 0.0f ? 1.0f : x / (own > 0.02f ? own : 0.02f);
#endif
}
/* how loud channel c has been since the last look */
static void te_look(int c, const float *x, int n)
{
#if defined(TE_BARE) || defined(CX_DEVICE)
	return;
#endif
	for (int i = 0; i < n; i += 3) {
		const float a = (x[i] < 0.0f ? -x[i] : x[i]) * te_g[c];
		te_seen[c] = a > te_seen[c] ? a : te_seen[c];
	}
	const float es = clampf(P.ch[c][CP_ECHO] + te_echo[c], 0.0f, 1.0f), vs = clampf(P.ch[c][CP_VERB] + te_verb[c], 0.0f, 1.0f);
	gl_tail_in(tt_who[c], 0, x, n, 4.0f * te_g[c] * es, 4.0f * te_g[c] * vs, te_ch[c].on ? te_ch[c].g : 1.0f, te_send(P.ch[c][CP_ECHO], te_echo[c]), te_send(P.ch[c][CP_VERB], te_verb[c]), &te_ch[c]);
}
float gl_tune_seen(int c);
float gl_tune_seen(int c)
{
	const float x = te_seen[c & 3];
	te_seen[c & 3] = 0.0f;
	return x;
}
/* another instrument: what the echo and the reverb still have of the old one goes */
void gl_tune_wipe(void);
#ifdef CX_DEVICE
void gl_tune_wipe(void) {}
#else
void gl_tune_wipe(void) { te_wc = te_wc > 10 ? te_wc : 50; }
#endif
static void te_wiped(const float *dl, const float *dr, float *l, float *r);
#ifdef TN_HITS                          /* tune_hits.h */
static void hits_note(chan *c, int ch, int note, float vel);
static void hits_let(int ch, int note);
static int hits_render(chan *c, float *A);
static void hits_own(const float *a, float g);
static void hits_hear(const float *l, const float *r);
static void hits_init(uint32_t seed);
static int hits_units(int ch);
static uint32_t far_now(void);
static float far_read(uint32_t i, float f);
static float far_gain(void);
static float far_rate(int note);
#endif

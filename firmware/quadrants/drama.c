/* SPDX-License-Identifier: MIT
 * Breaks and drama (HARBORS.md, 7): the parts dropping out in a rhythm or taking turns, the eight-bar arc
 * F4 shapes with its pause and its return, the punch-ins, and FFWD's build and drop.
 *
 * All of it is muting: a bit a part in vw.open, set each sixteenth. The arps and the kit leave out the notes
 * that would start; the pad and the texture fade, 20 ms out and 60 in. So none of it costs anything. */
#include "qd_core.h"
#define AR 1
#define KT 2
#define PA 12                           /* the pad, and its texture with it */
#define ALL 15

struct drama_ drama;
static struct {
	uint8_t pat, was;               /* the pattern for these two bars, and the last: 0 none */
	uint8_t both;                   /* in both bars, or in the second */
	uint8_t building, landing;      /* FFWD is held; it was let go, and everything waits */
	uint32_t from, land;            /* the sixteenths (tick's) of the build's start and of the landing */
	uint32_t rng;
	uint8_t head;                   /* the punch-in in Glag now */
	float dry, pad;                 /* the dry channels under it; the pad's own level when last told */
} D;
static uint32_t dice(void) { return (D.rng = D.rng * 1664525u + 1013904223u) >> 8; }

/* a bar in eighths. TURN + n: the parts take turns of n eighths, only those that are up */
#define TURN 16
static const uint8_t PAT[9][8] = {
	{ALL, ALL, ALL, ALL, ALL, ALL, ALL, ALL},
	/* D from 0.20 */
	{ALL, ALL, ALL, ALL, ALL, ALL, ALL, 0},
	{ALL, ALL, ALL, ALL, AR | PA, AR | PA, ALL, ALL},
	{KT | PA, KT | PA, ALL, ALL, ALL, ALL, KT | PA, KT | PA},
	/* from 0.45 */
	{AR | PA, AR | PA, AR | PA, AR | PA, KT, KT, KT, KT},
	{TURN + 2},
	/* from 0.75 */
	{TURN + 1},
	{ALL, 0, 0, ALL, 0, 0, ALL, 0},
	{ALL, 0, 0, 0, 0, 0, 0, 0},
};
static int up_now(void)                 /* the parts there are */
{
	return (fs[0] > 0.06f ? AR : 0) | (fs[1] > 0.06f ? KT : 0) | (fs[3] > 0.06f || fs[2] > 0.06f ? PA : 0);
}
/* turn t of the parts that are up, in the order arp, kit, pad, kit */
static int whose(int t, int up)
{
	static const uint8_t ORDER[4] = {AR, KT, PA, KT};
	int have[4], n = 0;
	for (int i = 0; i < 4; i++)
		if ((up & ORDER[i]) && !(i == 3 && (n < 3)))
			have[n++] = ORDER[i];
	return n < 2 ? ALL : have[t % n];
}
static int pattern(uint32_t s)
{
	const int up = up_now(), e = (int)(s / 2u);
	const uint8_t *p = PAT[D.pat];
	const int m = p[0] >= TURN ? whose(e / (p[0] - TURN), up) : p[e];
	return m && !(m & up) ? ALL : m;        /* (never a part's rest with nothing else to hear) */
}
static void draw(float much)
{
	static const uint8_t FROM[4] = {0, 1, 4, 6}, N[4] = {1, 3, 2, 3};
	const int c = much < 0.20f ? 0 : much < 0.45f ? 1 : much < 0.75f ? 2 : 3;
	int p = FROM[c] + (int)(dice() % N[c]);
	if (p == D.was && p)
		p = FROM[c] + (p - FROM[c] + 1) % N[c];
	D.was = D.pat = (uint8_t)p;
	D.both = much >= 0.6f;
}
/* the pause before the return, in sixteenths */
static uint32_t pause(void) { const float d = vw.x[3]; return d < 0.3f ? 0u : d < 0.6f ? 4u : d < 0.9f ? 8u : 16u; }

/* sixteenths from step k until a new key may begin: the next bar line, or the arc's return if that is
 * under two bars off */
uint32_t drama_wait(uint32_t k)
{
	const uint32_t bar = 16u - k % 16u;
	return pause() && (vw.arc == 5u || vw.arc == 6u) ? bar + 16u * (7u - vw.arc) : bar;
}
void drama_restart(void) { vw.arc = 0; }
/* a sixteenth begins; entry: how many until a new key, or 99 */
void drama_step(uint32_t k, uint32_t entry)
{
	const uint32_t s = k % 16u;
	const float d = vw.x[3];
	drama.roll = drama.lead = drama.home = 0;
	if (s == 0u && vw.arc % 2u == 0u)
		draw(vw.x[1] * (0.5f + 0.5f * d));
	const uint8_t before = vw.open;
	int open = D.both || vw.arc % 2u ? pattern(s) : ALL, quick = 0;
	if (vw.arc == 6u && pause()) {          /* the kit rolls into the pause */
		drama.roll = 1;
		open |= KT;
	}
	if (vw.arc == 7u && s >= 16u - pause())
		open = 0;
	if (s == 0u && vw.arc == 0u && (!before || D.landing))
		drama.home = 1;                 /* the return, on the root */
	if (D.building) {                       /* turns of a beat, then an eighth, then each sixteenth */
		const uint32_t at = tick - D.from, len = at < 16u ? 4u : at < 32u ? 2u : 1u;
		open = whose((int)(at / len), up_now());
		quick = 1;
		drama.lift = at < 16u ? 0 : 12;
		drama.roll = at >= 32u;
	} else
		drama.lift = 0;
	if (entry <= 4u && vw.v[3] > 0.3f)      /* before a new key, a beat of nothing: the tails ring into it */
		open = 0;
	if (D.landing) {
		if (drama.home)
			D.landing = 0;
		else
			open = 0;
	}
	if (drama.home)
		open = ALL;
	/* a part whose turn begins is heard to begin */
	if ((s % 2u == 0u || quick) && open != ALL && open)
		drama.lead = (uint8_t)(open & ~before);
	if (drama.home)
		drama.lead = ALL;
	vw.open = (uint8_t)open;
}
/* the arc's growth, 0 to 1 over six bars; what it leaves of a part's fader */
float drama_grow(void)
{
	if (D.building)
		return 1.0f;
	const float p = clamp01(((float)vw.arc * 16.0f + (float)(vw.step % 16u)) * (1.0f / 96.0f));
	return 1.0f - 0.3f * vw.x[3] * (1.0f - p);
}
float drama_push(void)                  /* the tempo's lean under FFWD: 12 % in four bars */
{
	return D.building ? 1.0f + 0.12f * clamp01((float)(tick - D.from) * (1.0f / 64.0f)) : 1.0f;
}

void sea_build(int on_)
{
	if (on_) {
		D.building = vw.playing;
		D.from = tick;
		D.landing = 0;
	} else if (D.building) {                /* a beat or so of silence, onto a beat */
		D.building = 0;
		D.landing = 1;
		D.land = (tick + 3u + 3u) / 4u * 4u;
	}
	vw.build = D.building;
}
/* is this the sixteenth where the drop lands? Then it is a bar line, and the first chord's */
int drama_lands(void) { return D.landing && (int32_t)(tick - D.land) >= 0; }

/* ---- the punch-ins, each ms: on the echo's tape and the reverb, with the dry sound turned down ---- */
void drama_ms(void)
{
	const uint8_t p = sea.punch;
	if (p != D.head) {
		if (D.head == 4)
			gl_perform(GF_HOLD_VERB, 0.0f);
		else if (D.head)
			gl_perform(GF_HEAD, 0.0f);
		if (p == 4)
			gl_perform(GF_HOLD_VERB, 1.0f);
		else if (p)
			gl_perform(GF_HEAD, (float)p);
		D.head = p;
		sea.hold_pad = p == 4;          /* (the reverb held costs what the pad does) */
	}
	const float to = p ? 0.15f : 1.0f;
	if (D.dry != to || gain[3] != D.pad) {
		D.dry += D.dry < to - 0.0425f ? 0.0425f : D.dry > to + 0.0425f ? -0.0425f : to - D.dry;
		D.pad = gain[3];
		for (int c = 0; c < GL_NCH; c++)
			gl_ch_gain(c, c == 3 ? D.dry * gain[3] : D.dry);
		drama.dry = D.dry;
	}
}
void drama_init(uint32_t seed)
{
	static const struct drama_ Z;
	drama = Z;
	D.pat = D.was = D.both = D.building = D.landing = 0;
	D.rng = seed ^ 0x3C6EF372u;
	D.dry = drama.dry = 1.0f;
	D.pad = -1.0f;
	if (D.head) {
		gl_perform(GF_HOLD_VERB, 0.0f);
		gl_perform(GF_HEAD, 0.0f);
	}
	D.head = 0;
	vw.arc = vw.build = 0;
}

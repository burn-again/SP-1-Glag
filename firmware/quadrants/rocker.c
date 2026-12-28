/* SPDX-License-Identifier: MIT
 * The rocker is time (HARBORS.md, 6). Each tap is a stop, 1/8 (the drone) 1/4 1/2 x1 x2 x4 (the rush). It
 * divides the parts' own steps and never the beat, so bars, chords, glides and mixes go on as they were; and it
 * stays where it is put, from harbor to harbor.
 *
 * At each end every harbor has a visitor, heard nowhere else in it: the first a bar or two after the stop is
 * reached, for a few bars, then again after some, drawn from the seed. It goes when the rocker, the character
 * or PLAY moves on. */
#include "qd_core.h"

#define F fs[1]
#define A 1
#define D 2
#define P 12
#define ALL 15
#define KEEP 99
struct guest_ guest;
static struct {
	uint32_t rng, t0;               /* its dice; the sixteenth it came on */
	uint8_t side, h, wait, left, going;     /* 1 slow, 2 fast; whose; bars until it comes; bars it stays */
	int8_t own[2];                  /* the arps' and the kit's pace while it is here, or KEEP */
	uint8_t n, at, slot;            /* small counts of a visitor's own */
	int tone, ms, gap;
	float ph;
	uint32_t fed;                   /* since when the held echo has been filling */
	uint8_t hold, chord;
} G;
static uint32_t dice(uint32_t n) { return ((G.rng = G.rng * 1664525u + 1013904223u) >> 12) % n; }

/* ---- the stops ---- */
static void paces(void)
{
	const int a = stop_at(sea.at[0]), d = stop_at(sea.at[1]), p = stop_at(sea.at[3]);
#define HALF(q) ((open_.half >> (q)) & 1)       /* (between two harbors a wave may slow them) */
	part_pace(0, guest.on && G.own[0] != KEEP ? G.own[0] : a == -3 ? REST : a - HALF(0));
	part_pace(1, guest.on && G.own[1] != KEEP ? G.own[1] : d <= -2 ? REST : d - HALF(1));
	part_pace(3, p <= -2 ? REST : p);
	guest.thin = a == -2 && !(guest.on && G.own[0] != KEEP) ? 0.5f : 1.0f;
}
void paces_now(void) { paces(); }
#ifdef QD_DESCENTS
#define FASTEST 3                       /* x8: x1's pace, heard through something else (beyond.c) */
#elif defined QD_SIDEC
#define FASTEST (sidec.on || sidec_has(chr.now) ? 3 : 2)        /* the other side, from its next bar line */
#else
#define FASTEST 2
#endif
#ifdef QD_SIDEC
#define SLOWEST (-4)                    /* no drums, and the echo held; otherwise 1/8 */
void qd_rock(int n) { vw.stop_to = (int8_t)(n < SLOWEST ? SLOWEST : n > FASTEST ? FASTEST : n); }
int time_due(void) { return vw.stop_to != 3 && vw.stop_to != (vw.frozen ? SLOWEST : vw.stop); }
void time_take(void)
{
	vw.frozen = vw.stop_to == SLOWEST;
	vw.stop = vw.frozen ? -3 : vw.stop_to;
}
#else
void qd_rock(int n) { vw.stop_to = (int8_t)(n < -3 ? -3 : n > FASTEST ? FASTEST : n); }
int time_due(void) { return vw.stop_to != (X8 ? 3 : vw.stop); }
void time_take(void)
{
	vw.x8 = vw.stop_to == 3;
	vw.stop = vw.x8 ? 0 : vw.stop_to;
}
#endif
void time_tap(int by) { qd_rock(vw.stop_to + by); }

/* ---- the visitors ---- */
/* the voice the slow ones bring, on the arps' channel: they are not on it then */
static const struct { uint8_t voice; float level, tone, len, echo, verb; } LEND[5] = {
	{GV_CHOIR, 0.55f, 0.30f, 0.60f, 0.20f, 0.70f},
	{GV_GONG, 0.60f, 0.30f, 0.75f, 0.15f, 0.60f},
	{GV_SAX, 0.60f, 0.40f, 0.60f, 0.45f, 0.60f},
	{GV_UPRIGHT, 0.75f, 0.40f, 0.60f, 0.55f, 0.35f},
	{GV_GONG, 0.60f, 0.45f, 0.55f, 0.25f, 0.55f},
};
static const uint8_t BARS[2][QD_HARBORS] = {
	{4, 3, 4, 2, 3, 2, 6, 3, 4, 4, 2, 2, 4, 6, 2, 6},
	{2, 2, 3, 3, 4, 2, 4, 3, 3, 2, 3, 2, 2, 2, 4, 3}};
static int lends(void) { return guest.on >= 1 && guest.on <= 5; }
static void clean(void)
{
	for (int l = 0; l < 6; l++)
		guest.len[l] = 0;
	guest.on = guest.head = guest.sink = guest.mask = guest.string = 0;
	guest.lift = 0;
	guest.soft = 1.0f;
	guest.gate = -1.0f;
	G.own[0] = G.own[1] = KEEP;
	G.ms = 0;
	G.going = 0;
}
void guest_leave(void)
{
	if (G.hold)
		gl_perform(GF_HOLD_ECHO, 0.0f);
	G.hold = 0;
	if (!guest.on)
		return;
	if (lends())
		arps_back();                    /* (Glag fades the lent voice out: 30 ms) */
	clean();
	paces();
	lens_now();
	vw.guest = 0;
	patch_soon();
}
static void lens(int a, int b, int c, int k, int g, int h)
{
	const int n[6] = {a, b, c, k, g, h};
	for (int l = 0; l < 6; l++)
		guest.len[l] = (uint8_t)n[l];
}
static void arrive(uint32_t k)
{
	const int fast = G.side == 2, h = G.h;
	clean();
	guest.on = (uint8_t)(1 + h + 16 * fast);
	vw.guest = guest.on;
	G.t0 = k;
	G.left = vw.stop == 1 ? 1 : BARS[fast][h];
	G.tone = 2 + (int)dice(3);
	G.n = (uint8_t)(3 + dice(3));
	G.at = 0;
	G.ph = 0.0f;
	G.fed = k;
	G.chord = vw.chord;
	if (lends()) {
		G.own[0] = REST;
		arps_back();
	}
	switch (guest.on) {
	case SLOW(1): room_call(9, beat_ms() * (16.0f / 3.0f), 1.0f); break;
	case SLOW(2): off_ask(); break;
	case SLOW(3): guest.string = 1; break;
	case SLOW(7): guest.sink = 12; break;
	case SLOW(8): lens(16, 13, 11, 0, 0, 0); G.own[0] = -1; break;
	case SLOW(11): G.own[0] = 0; break;
	case SLOW(10): G.own[0] = 0; guest.soft = 0.4f; break;
	case SLOW(12): G.own[0] = REST; break;
	case SLOW(13): case SLOW(15): G.own[0] = G.own[1] = -1; break;
	case FAST(0): room_call(12, beat_ms() * (8.0f / 3.0f), 1.0f); break;
	case FAST(1): room_call(10, beat_ms() * 4.0f, 0.72f); break;
	case FAST(4): lens(0, 0, 0, 13, 11, 7); break;
	case FAST(6): G.own[1] = 1; break;
	case FAST(7): case FAST(12): G.own[1] = REST; break;
	case FAST(8): lens(7, 5, 3, 0, 0, 0); break;
	case FAST(13): G.own[0] = G.own[1] = 0; break;
	case FAST(14): guest.lift = 12; break;
	case FAST(15): lens(5, 5, 5, 5, 5, 5); break;
	default: break;
	}
	paces();
	lens_now();
	patch_soon();
}
/* Another home, for as long as the rocker is where it is. City pop's day: the same seven notes from another home, while the rocker is at its fast end. (Its slow end is noir.c) */
static void home(void)
{
	const int pop = chr.now == 14 && vw.harbor == 14;
	if (pop && !noir.on && (vw.stop == 2 || guest.on == FAST(14)))
		sea_home(5, 5);                 /* C Lydian */
	else if (joined(chr.now) && chr.now == vw.harbor)
		sea_stop();
	else
		sea_home(0, -1);
}
static int long_(float sixteenths);
static void hold(int on_);
void time_step(uint32_t k)
{
#ifdef QD_SIDEC
	static uint8_t was_;                    /* frozen */
#endif
	const uint32_t s = k % 16u;
	if (s % 4u == 0u && time_due()) {
		time_take();
		paces();
		sea_long();
		patch_soon();
	}
	const int stop = stop_at(chr.now), side = vw.frozen ? 0 : stop <= -2 ? 1 : stop >= 1 ? 2 : 0;
	if (side != G.side || as_one(chr.now) != G.h || chr.glue || sea.to != QD_NONE) {
		guest_leave();
		G.side = (uint8_t)side;
		G.h = as_one(chr.now);
		G.wait = (uint8_t)(1u + (s >= 8u) + dice(2));
	}
	if (s == 0u && G.going) {
		guest_leave();
		G.wait = (uint8_t)(vw.stop == -3 ? 1 + dice(3) : 2 + dice(5));
	}
	if (s == 8u)
		home();
#ifdef QD_SIDEC
	if (vw.frozen) {                        /* the pad and the texture go into the echo for two bars, and it is held till the next chord */
		if (!was_ || vw.chord != G.chord) {
			G.chord = vw.chord;
			G.fed = k;
			hold(0);
		}
		if (s == 0u) {
			hold(k - G.fed >= 32u);
			chr.cast[3] = (uint16_t)long_(12.0f);
			patch_soon();
		}
	} else if (was_)
		hold(0);
	was_ = vw.frozen;
#endif
	if (guest.on) {                         /* what it does to all of them at once */
		const int t = (int)(k - G.t0), b = t / 16;
		static const uint8_t LEAVE[6] = {ALL, D | P, P, P, A | P, ALL}, TURN[4] = {A, D, P, D};
		switch (guest.on) {
		case SLOW(13): guest.mask = TURN[t / 32 % 3]; break;
		case SLOW(15): guest.mask = LEAVE[b % 6]; break;
		case FAST(13): guest.mask = TURN[t & 3]; break;
		case FAST(8):
			if (t == 16)
				lens(5, 3, 3, 0, 0, 0);
			break;
		case FAST(2): guest.gate = euclid((uint32_t)(t + 3 * b) % 16u, 5, 16) ? 1.0f : 0.05f; break;
		case FAST(15): guest.gate = euclid((uint32_t)t % 5u, 3, 5) ? 1.0f : 0.05f; break;
		default: break;
		}
	}
	if (s != 15u || !side || chr.glue || sea.to != QD_NONE)      /* (it is made ready a sixteenth early: a voice takes 45 ms to change) */
		return;
	if (guest.on)
		G.going = --G.left == 0;
	else if (--G.wait == 0) {
		if (vw.stop == 1 && dice(4))
			G.wait = (uint8_t)(2 + dice(5));
		else
			arrive(k + 1u);
	}
}
static int root(int base) { return tone_note(base, ROOT); }
static int long_(float sixteenths) { return (int)(sixteenths * beat_ms()); }
static void hold(int on_)
{
	if (G.hold != on_)
		gl_perform(GF_HOLD_ECHO, on_ ? 1.0f : 0.0f);
	G.hold = (uint8_t)on_;
}
/* a part's turn in a sixteenth: the slow stops' own few notes, and the visitors' */
void guest_beat(int q, uint32_t k)
{
	const uint32_t s = k % 16u;
	const int t = (int)(k - G.t0);
	const int stop = stop_at(sea.at[q]);
	if (stop <= -2 && !chr.glue) {
		/* at 1/4 the kit keeps the downbeat; the Rhodes strikes once a bar */
		if (q == 1 && s == 0u && stop == -2 && F > 0.05f && G.own[1] == KEEP)
			perc_drum(0, root(40), 0.55f + 0.25f * F, 0.4f);
		if (q == 3 && s == (vw.preset[3] == 4 ? 6u : 0u))
			pads_lead();
	}
	if (!guest.on || t < 0 || chr.glue)
		return;
	switch (guest.on + 64 * q) {
	/* the room hums: a chord tone a bar */
	case SLOW(0):
		if (s == 0u) {
			G.tone = walk(G.tone, 6);
			lent(0, tone_note(50, G.tone), 74, long_(15.0f));
		}
		break;
	/* the tenor, one phrase; then the music box asks a question */
	case SLOW(2):
		off_beat(t);
		break;
	/* a bass walks down in half steps onto the root */
	case SLOW(3):
		if (s % 4u == 0u && t < 32)
			lent(0, root(35) + 7 - t / 4, t == 28 ? 104 : 88, long_(3.6f));
		break;
	/* single drums, as gongs */
	case SLOW(4):
		if (s == 0u || (s % 2u == 0u && dice(3) == 0u))
			perc_ring(tone_note(dice(2) ? 60 : 48, (int)dice(5)), 0.35f + 0.1f * (float)dice(4), 900);
		break;
	/* three loops of different lengths, weaving */
	case SLOW(12):
		if (s % 2u == 0u)
			for (int l = 0; l < 2; l++) {
				const uint32_t e = (uint32_t)t / 2u, n = l ? 11u : 8u;
				if (euclid(e % n, l ? 4 : 3, (int)n))
					on(l, tone_note(l ? 67 : 55, (int)(e % 5u)), (int)(127.0f * loud(l, 0.9f)), long_(3.0f));
			}
		break;
	case SLOW(12) + 64:
		if (s % 2u == 0u && euclid((uint32_t)t / 2u % 13u, 5, 13))
			perc_drum((t / 2) % 13 ? 10 : 0, root(45), 0.7f * F, 0.3f);
		break;
	/* a beat of the kit, then the same backwards */
	case SLOW(5) + 64:
		if (s == 0u) {
			part_pace(1, 0);
			perc_lead(0);
			chr.cast[1] = (uint16_t)long_(4.0f);
			patch_soon();
		} else if (s == 4u)
			part_pace(1, REST);
		guest.head = s >= 5u && s < 13u ? 3 : 0;
		break;
	/* one hit a bar, until the echo is the drone */
	case SLOW(6) + 64:
		if (vw.chord != G.chord) {
			G.chord = vw.chord;
			G.fed = k;
			hold(0);
		}
		if (s == 0u) {
			hold(k - G.fed >= 32u);
			chr.cast[1] = chr.cast[3] = (uint16_t)long_(8.0f);
			patch_soon();
			perc_drum(1, root(52), 0.7f, 0.25f);
		}
		break;
	/* one snare, far back in the echo */
	case SLOW(7) + 64:
		if (s == 0u)
			G.at = (uint8_t)(4 + dice(11));
		if (s == G.at) {
			chr.cast[1] = 700;
			patch_soon();
			perc_drum(1, root(52), 0.45f, 0.3f);
		}
		break;
	/* the blows' last, alone */
	case FAST(1) + 64:
		if (t == 28)
			room_hit(1.0f);
		break;
	/* the last eighth, two to six times, shorter each time */
	case FAST(5) + 64:
		if (s == 0u)
			G.n = (uint8_t)(3 + dice(5));
		guest.head = s >= 8u && s < 8u + G.n;
		break;
	/* steppers */
	case FAST(6) + 64:
		if (s % 4u == 0u)
			perc_drum(0, root(40), 0.9f, 0.3f);
		break;
	case FAST(6) + 192:
		if (s % 4u == 2u)
			pads_lead();
		break;
	/* half time, under hats in twos, threes and fours */
	case FAST(7) + 64:
		if (s == 0u || s == 8u)
			perc_drum(s ? 1 : 0, root(s ? 52 : 40), 0.9f, 0.35f);
		if (s % 2u == 0u) {
			G.n = (uint8_t)(2 + dice(3));
			G.gap = long_(2.0f) / G.n;
			G.ms = 1;
		}
		break;
	default:
		break;
	}
}
void guest_ms(void)
{
	if (!guest.on)
		return;
	const int t = (int)(vw.step - 1u - G.t0);
	if (t < 0)
		return;
	switch (guest.on) {
	case FAST(3): {                         /* the chord trembles, faster and faster, then holds */
		const float x = (float)t * (1.0f / 40.0f);
		G.ph += (3.0f + 10.0f * x) * 0.001f;
		G.ph -= G.ph >= 1.0f ? 1.0f : 0.0f;
		guest.gate = x >= 1.0f ? 1.0f : G.ph < 0.5f ? 1.0f : 0.12f;
		break;
	}
	case FAST(7):
		if (G.n && G.ms && --G.ms == 0) {
			perc_drum(2, 60, 0.35f + 0.10f * (float)G.n, 0.08f);
			G.ms = --G.n ? G.gap : 0;
		}
		break;
	default:
		break;
	}
}
/* in the patch, after everything else's */
static void add(float *x, float y) { *x = clamp01(*x + y); }
void guest_patch(void)
{
	static const float LEN[6] = {0.30f, 0.25f, 0.10f, 0.0f, -0.15f, -0.40f};
	float *c = pt.ch[0];
	const int stop = stop_at(chr.now);
	add(&c[CP_LENGTH], LEN[stop + 3]);
	if (stop <= -2 && vw.chr != 2)       /* (Off-world's is long at every stop) */
		add(&pt.g[GP_REVERB], 0.15f);
	if (stop == -3) {                       /* the drone opens and thickens */
		add(&pt.ch[3][CP_TONE], 0.15f);
		pt.ch[3][CP_LEVEL] = clamp01(1.1f * pt.ch[3][CP_LEVEL]);
	}
	sea.kit_len -= stop == 2 ? 0.20f : 0.0f;
	if (stop > 0)                           /* many more notes are louder together */
		for (int q = 0; q < 2; q++)
			pt.ch[q][CP_LEVEL] *= stop == 1 ? 0.88f : 0.74f;
	if (guest.on == SLOW(8))
		c[CP_LENGTH] = 0.95f;
	if (guest.on == SLOW(8))                /* (long notes on top of each other) */
		c[CP_LEVEL] *= 0.75f;
	if (guest.on == SLOW(10)) {             /* (far off) */
		c[CP_VERB] = 0.95f;
		c[CP_LEVEL] *= 0.5f;
	}
	pt.voice[0] = ARP[vw.preset[0]].voice;
	if (lends()) {
		const int i = guest.on - 1;
		pt.voice[0] = LEND[i].voice;
		c[CP_LEVEL] = LEND[i].level;
		c[CP_TONE] = LEND[i].tone;
		c[CP_LENGTH] = LEND[i].len;
		c[CP_ECHO] = LEND[i].echo;
		c[CP_VERB] = LEND[i].verb;
		c[CP_CHAR] = 0.4f;
		c[CP_PAN] = 0.5f;
	} else {
		c[CP_CHAR] = ARP[vw.preset[0]].chr;
		if (!chr.cast[0])
			c[CP_ECHO] = ARP[vw.preset[0]].echo;
	}
}
void time_init(uint32_t seed)
{
	G.rng = seed ^ 0x6A09E667u;
	if (G.hold)
		gl_perform(GF_HOLD_ECHO, 0.0f);
	G.hold = 0;
	vw.stop = vw.stop_to = 0;
	vw.x8 = vw.frozen = 0;
	vw.guest = 0;
	G.side = 0;
	G.h = QD_NONE;
	clean();
	guest.thin = 1.0f;
	paces();
}

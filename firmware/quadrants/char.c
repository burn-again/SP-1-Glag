/* SPDX-License-Identifier: MIT
 * What sticks (HARBORS.md, 3b). A harbor's character is how it moves: how many steps its lines have, its
 * swing, the shape of its notes, its gate, its echo and what is thrown into it, its dropouts, its glue. It stays
 * with the sound until another harbor is entered; the sliders only bend it. */
#include <string.h>
#include "qd_core.h"

enum { SWELL, HOLD, STAB, BREATH, BACKWARDS };
enum { STILL, SNAP, CLOSES, OPENS, WAVE };
enum { UNGATED, THREES, EIGHTHS, OFFBEATS, FIVES };
enum { E4D, E2, E2D, E1, E1X2, E8, E8D, E4 };           /* Glag's echo lengths: a dotted quarter, a half ... */
#define A 1                             /* in a dropout: the arps, the drums, the pad with its texture */
#define D 2
#define P 12
#define ALL 15
#define S_ ALL
typedef struct {
	uint8_t arp[3], kit[3];         /* steps a line, 0 the preset's own; the kit's: kick, ghosts, hats */
	uint8_t even, swing;            /* the kit's hits spread evenly; where the off sixteenth falls, % of its pair */
	uint8_t env, filter, gate, echo, glue;
	uint8_t drop[8];                /* a bar of its own dropouts in eighths; the first 0: none */
} row;
static const row R[QD_HARBORS + 3] = {
	{{0}, {0}, 0, 50, SWELL, OPENS, UNGATED, E1, G_WASH, {0}},
	{{0}, {0}, 0, 50, SWELL, CLOSES, UNGATED, E2D, G_STOP, {S_, S_, S_, S_, 0, 0, 0, 0}},
	{{0}, {0}, 0, 50, SWELL, STILL, UNGATED, E2, G_FILTER, {0}},
	{{0}, {0}, 0, 50, BACKWARDS, CLOSES, UNGATED, E2, G_SLOWING, {S_, S_, S_, S_, S_, S_, 0, S_}},
	{{0}, {16, 7, 12}, 1, 54, HOLD, STILL, UNGATED, E8D, G_KIT, {S_, S_, S_, 0, S_, S_, 0, S_}},
	{{0}, {16, 11, 7}, 0, 50, STAB, SNAP, THREES, E8, G_STUTTER, {S_, 0, 0, S_, 0, 0, S_, 0}},
	{{0}, {16, 16, 16}, 0, 56, STAB, SNAP, UNGATED, E4D, G_THROW, {D | P, D | P, 0, 0, D | P, 0, 0, 0}},
	{{0}, {16, 16, 12}, 0, 52, HOLD, CLOSES, THREES, E2, G_ROOT, {P, P, 0, 0, D, D, D | P, 0}},
	{{16, 7, 5}, {0}, 0, 50, HOLD, SNAP, UNGATED, E8D, G_WASH, {S_, S_, S_, S_, S_, S_, S_, 0}},
	{{0}, {0}, 0, 50, HOLD, OPENS, UNGATED, E4, G_STOP, {S_, 0, 0, S_, 0, 0, S_, 0}},
	{{12, 12, 12}, {0}, 0, 50, BREATH, WAVE, UNGATED, E4D, G_FILTER, {A | P, A | P, A, A, A | P, A | P, P, P}},
	{{8, 5, 5}, {0}, 0, 50, BACKWARDS, CLOSES, UNGATED, E2D, G_SLOWING, {A, A, A, A, P, P, P, P}},
	{{12, 12, 12}, {12, 12, 12}, 0, 50, STAB, SNAP, EIGHTHS, E8D, G_KIT, {A | D, A | D, A, A, A | D, A | D, D, D}},
	{{8, 8, 8}, {16, 16, 16}, 0, 50, STAB, SNAP, UNGATED, E4, G_HITS, {A, D, P, A, D, P, A, D}},
	{{16, 16, 16}, {16, 16, 16}, 0, 58, STAB, SNAP, OFFBEATS, E8, G_VAMP, {S_, S_, S_, S_, S_, S_, 0, S_}},
	{{12, 12, 12}, {16, 16, 16}, 0, 50, BREATH, WAVE, FIVES, E4D, G_FILL, {S_, S_, S_, S_, S_, S_, S_, 0}},
	/* from Doom strums (1011) to Bouncing (1001), at 1/2, x1 and x2: the echo ever shorter; at x1 the first half of one's rests, the second of the other's */
	{{0}, {0}, 0, 50, BACKWARDS, CLOSES, UNGATED, E2, G_SLOWING, {A, A, A, A, P, P, P, P}},
	{{0}, {0}, 0, 50, HOLD, CLOSES, UNGATED, E4D, G_SLOWING, {A, A, A, A, 0, 0, S_, 0}},
	{{0}, {0}, 0, 50, HOLD, OPENS, UNGATED, E4, G_STOP, {S_, 0, 0, S_, 0, 0, S_, 0}},
};
/* a held note: seconds up, down, the level it stays at, seconds to nothing; its filter: 0 shut to 1 open, at its
 * start and later, and how long between */
static const float ENV[5][4] = {{2.5f, 1.0f, 1.0f, 4.0f}, {0.3f, 1.0f, 0.8f, 1.5f}, {0.01f, 0.25f, 0.35f, 0.25f}, {1.0f, 1.0f, 1.0f, 2.0f}, {2.0f, 1.0f, 0.7f, 0.25f}};
static const float FILTER[5][3] = {{0.7f, 0.7f, 1.0f}, {1.0f, 0.15f, 0.15f}, {1.0f, 0.2f, 3.0f}, {0.05f, 1.0f, 4.0f}, {0.6f, 0.6f, 1.0f}};
static const uint16_t GATE[5] = {0xFFFF, 0x5B5B, 0x5555, 0xCCCC, 0x6DB3};      /* open in these sixteenths */

struct chr_ chr;
static struct { float wave, to, in, out; uint8_t n; } C;
int qd_character(int h, int k)
{
	const row *r = &R[row_at(h & 15)];
	const int n[6] = {r->env, r->filter, r->gate, r->echo, r->glue, r->swing};
	return n[k < 0 || k > 5 ? 0 : k];
}
static const row *home(void) { return &R[row_at(chr.now)]; }

/* a sine for 2^32 a turn, -1..1 */
static float sine(uint32_t p)
{
	const float x = (float)(int32_t)p * (1.0f / 2147483648.0f), a = x < 0.0f ? -x : x;
	return 4.0f * x * (1.0f - a);
}
/* ---- its steps ---- */
int euclid(uint32_t s, int hits, int steps) { return (int)(s * (uint32_t)hits % (uint32_t)steps) < hits; }
/* the row a part's steps come from; 0 where the harbor has no such part: then the preset has its own */
static const row *row_of(int q)
{
	const int h = sea.at[q];
	return qd_harbor_at(h)->inst[q] == vw.preset[q] ? &R[row_at(h)] : 0;
}
int len_now(int l)
{
	if (guest.len[l])
		return guest.len[l];
	if (open_.len[l] && row_of(l / QD_LANES))
		return open_.len[l];
	const int q = l / QD_LANES;
	const row *r = row_of(q);
	const int n = !r ? 0 : q ? r->kit[l - QD_LANES] : r->arp[l];
	return n ? n : ld(l)->len;
}
int char_euclid(void) { const row *r = row_of(1); return r && r->even; }
int char_own(void) { return home()->drop[0] != 0; }
int char_drop(uint32_t e) { return home()->drop[e & 7u]; }
void cast(int h, int q, int ms)
{
	if (as_one(chr.now) != h || chr.glue)
		return;
	chr.cast[q] = (uint16_t)ms;
	patch_soon();
}

/* ---- the glue ---- */
static void done(void)
{
	chr.glue = chr.alone = chr.head = 0;
	chr.sink = 0.0f;
	chr.lean = 1.0f;
}
/* home's own bar before the arc's pause. (Never on the way into another harbor: that has no stops) */
void char_bar(void)
{
	if (chr.glue)
		done();
	if (drama_glue() && !noir.on && sea.to == QD_NONE && vw.due == QD_NONE && !side.busy && !side.soon) {
		chr.glue = home()->glue;
		patch_soon();
	}
	vw.glue = chr.glue;
}
/* one bar of glue: the parts (bits) that may sound in its sixteenth s, of those that are up. A glue whose part is
 * missing is a wash */
int char_glue(uint32_t s, int up)
{
	const int held = pad_holds();
	int g = chr.glue, open = 0;
	if (((g == G_KIT || g == G_FILL) && !(up & D)) || (g == G_VAMP && !(up & P)) || (g == G_ROOT && !(up & (P | A))))
		g = chr.glue = G_WASH;
	switch (g) {
	case G_STOP:
		if (s < 2u)
			open = ALL;
		drama.home = s == 0u;
		drama.lead = s == 0u ? ALL : 0;
		break;
	case G_HITS:
		if ((0x0C1Bu >> s) & 1u)
			open = ALL;
		drama.lead = s == 0u || s == 3u || s == 10u ? ALL : 0;
		break;
	case G_KIT:
	case G_FILL:
		open = D;
		break;
	case G_ROOT:
		if ((up & P) && held) {
			open = P;
			chr.alone = 1;
		} else if (s < 2u) {
			open = up & A ? A : P;
			drama.lead = s == 0u ? open : 0;
			drama.home = s == 0u;
		}
		break;
	case G_FILTER:
		open = ALL;
		chr.sink = s < 12u ? (float)(s + 1u) * (1.0f / 12.0f) : 0.0f;
		break;
	case G_SLOWING:
		open = ALL;
		chr.lean = 1.0f - 0.01f * (float)s;
		break;
	case G_STUTTER:                         /* (the beat before this bar, round and round) */
		chr.head = 1;
		break;
	case G_THROW:
		if (s < 2u)
			open = D | P;
		if (s == 0u) {
			drama.lead = P;
			chr.cast[1] = chr.cast[3] = 600;
		}
		break;
	case G_VAMP:
		if (s % 4u == 3u) {
			open = P;
			drama.lead = P;
		}
		break;
	default:
		break;
	}
	return open;
}

/* ---- the notes' shape: over two bars to the new one's. 50 times a second ---- */
static void ease(float *x, float to, float k) { *x += (to - *x) * k; }
static const float LEN[5] = {0.25f, 0.0f, -0.20f, 0.0f, 0.25f};         /* what the envelope does to the arps' lengths */
#ifdef QD_OPEN
/* between two harbors each setting is as much of one's as of the other's as the sliders are at them */
static struct { float e[4], f[3], len, gate, wave, swing; } N;
static void leaning(void)
{
	float all = 0.0f;
	for (int h = 0; h < QD_HARBORS; h++)
		all += sea_weight(h);
	const float home_ = joined(chr.now) ? sea_weight(9) + sea_weight(11) : sea_weight(chr.now);
	const int at = all < 0.5f || home_ > 0.999f;    /* (at the start none has any) */
	memset(&N, 0, sizeof N);
	for (int h = at ? chr.now : 0; h < (at ? chr.now + 1 : QD_HARBORS); h++) {
		const float w = at ? 1.0f : sea_weight(h);
		const row *r = &R[row_at(h)];
		if (w < 0.002f)
			continue;
		for (int i = 0; i < 4; i++)
			N.e[i] += w * ENV[r->env][i];
		for (int i = 0; i < 3; i++)
			N.f[i] += w * FILTER[r->filter][i];
		N.len += w * LEN[r->env];
		N.gate += r->gate ? w : 0.0f;
		N.wave += r->filter == WAVE ? w : 0.0f;
		N.swing += w * (float)(r->swing - 50);
	}
}
static const uint8_t GUESS[4] = {THREES, OFFBEATS, EIGHTHS, FIVES};
int char_gate(int h) { const row *r = &R[row_at(h)]; return r->gate ? r->gate : GUESS[as_one(h) % 4]; }
int char_beat(int g, uint32_t s) { return (GATE[g] >> (s & 15u)) & 1; }
int char_len(int h, int l)
{
	const int q = l / QD_LANES;
	const row *r = &R[row_at(h)];
	if (qd_harbor_at(h)->inst[q] == QD_NONE)
		return 0;
	const int n = q ? r->kit[l - QD_LANES] : r->arp[l], p = qd_harbor_at(h)->inst[q];
	return n ? n : (q ? PERC : ARP)[p].lane[l % QD_LANES].len;
}
#endif
static void shape(float k)
{
	const row *r = home();
#ifdef QD_OPEN
	leaning();
	const float *e = N.e, *f = N.f, hard = 1.0f, soft = 1.0f, shut = 1.0f, stay_ = 1.0f;
#else
	const float *e = ENV[r->env], *f = FILTER[r->filter];
#endif
	const int stop = stop_at(chr.now);
	const float slow = stop < 0 ? 1.5f : 1.0f;
	/* towards something percussive the chords are struck; towards anything else they come and go slower, their
	 * filter closing until a saw is nearly a triangle */
#ifndef QD_OPEN
	const float hard = 1.0f - 0.8f * sea.hard, soft = 1.0f + sea.soft, shut = 1.0f - 0.55f * sea.soft, stay_ = 1.0f - 0.4f * sea.hard;
#endif
	chr.back = (r->env == BACKWARDS || open_.back) && stop > -2;
	ease(&chr.a, chr.back ? 0.0068f * beat_ms() : e[0] * slow * hard * soft, k);  /* (rising until the chord is there: 8 sixteenths less a little) */
	ease(&chr.d, e[1], k);
	ease(&chr.s, stop <= -2 ? 0.9f : e[2] * stay_, k);
	ease(&chr.r, e[3] * hard * soft, k);
	ease(&chr.f0, f[0] * shut, k);
	ease(&chr.f1, f[1] * shut, k);
	ease(&chr.ft, f[2], k);
}
void char_tick(void)
{
	shape(vw.bpm * (0.02f / 60.0f * 0.5f));
#ifdef QD_OPEN
	sea.swing = (uint32_t)(N.swing * 256.0f + 0.5f) * (85899346u / 256u);
	C.wave = N.wave > 0.0f ? N.wave * sine(((vw.step - 1u) << 27) + (clock_ph >> 5)) : C.wave * 0.95f;
#else
	sea.swing = (uint32_t)(R[row_at(sea.at[1])].swing - 50) * 85899346u;    /* 2^32 / 50. (The kit's: it changes hands first) */
	C.wave = home()->filter == WAVE ? sine(((vw.step - 1u) << 27) + (clock_ph >> 5)) : C.wave * 0.95f;
#endif
	vw.chr = chr.now;
	vw.glue = chr.glue;
}
/* the pad's level: dropouts, 20 ms out and 60 in; the gate, 10 and 40; the breath; and a wash takes a bar to go. Where
 * to is worked out every 4 ms */
static void level(void)
{
	const row *r = home();
	const int stop = stop_at(chr.now);
	float to = 1.0f, in = 1.0f / 60.0f, out = 1.0f / 20.0f;
	if (!((vw.open >> 3) & 1)) {
		to = 0.0f;
		if (chr.glue == G_WASH)
			out = 1.0f / (16.0f * beat_ms());
	} else if (guest.gate >= 0.0f) {
		to = guest.gate;
		in = out = 1.0f / 12.0f;
	} else if (pad_holds() && stop > -2 && !chr.glue) {
		/* gated as home is, or towards something percussive as the harbor's own guess at it; towards anything else, less */
#ifdef QD_OPEN
		const float deep = N.gate > open_.groove ? N.gate : open_.groove;
		const int beat = N.gate > open_.groove && r->gate ? r->gate : open_.on ? open_.beat : char_gate(chr.now);
#else
		static const uint8_t OWN[4] = {THREES, OFFBEATS, EIGHTHS, FIVES};
		const float deep = r->gate ? 1.0f - sea.soft : ramp01(sea.hard, 0.15f, 0.8f);
		const int beat = r->gate ? r->gate : OWN[as_one(chr.now) % 4];
#endif
		if (deep > 0.02f) {
			const uint32_t s = stop > 0 ? (vw.step - 1u) << stop | clock_ph >> (32 - stop) : stop < 0 ? (vw.step - 1u) >> 1 : vw.step - 1u;
			to = (GATE[beat] >> (s & 15u)) & 1u ? 1.0f : 1.0f - 0.85f * deep;
			in = 1.0f / 40.0f;
			out = 1.0f / 10.0f;
		} else if (r->env == BREATH)    /* up on every half bar */
			to = 0.7f + 0.3f * sine(((vw.step - 1u) << 29 | clock_ph >> 3) + 0x40000000u);
	}
	C.to = to;
	C.in = in;
	C.out = out;
}
void char_ms(void)
{
	if (++C.n % 4u == 0u) {
		level();
		for (int q = 0; q < QD_QUADS; q++)
			if (chr.cast[q] && (chr.cast[q] = (uint16_t)(chr.cast[q] > 4u ? chr.cast[q] - 4u : 0u)) == 0)
				patch_soon();
	}
	const float g = gain[3], to = C.to;
	if (g != to)
		gain[3] = g < to ? (g + C.in > to ? to : g + C.in) : g - C.out < to ? to : g - C.out;
}
/* and in the patch, after the sliders' own */
static void add(float *x, float y) { *x = clamp01(*x + y); }
void char_patch(void)
{
	const row *r = home();
#ifdef QD_OPEN
	const float own = N.len, gate = N.gate;
#else
	const float own = LEN[r->env], gate = r->gate ? 1.0f : 0.0f;
#endif
	add(&pt.ch[0][CP_LENGTH], own - 0.30f * sea.hard + 0.25f * sea.soft);
	add(&pt.ch[0][CP_TONE], 0.18f * C.wave + 0.10f * sea.hard - 0.30f * sea.soft);
	add(&pt.ch[3][CP_TONE], 0.30f * C.wave - 0.20f * sea.soft);
	sea.kit_tone += 0.10f * sea.hard - 0.25f * sea.soft;
	sea.kit_len += 0.30f * sea.soft - 0.10f * sea.hard;
	for (int q = 0; q < QD_QUADS; q++) {
		if (chr.cast[q])
			pt.ch[q][CP_ECHO] = 0.95f;
		if (chr.sink > 0.0f)
			pt.ch[q][CP_TONE] *= 1.0f - 0.85f * chr.sink;
		if (chr.glue == G_WASH && q != 2)
			add(&pt.ch[q][CP_VERB], 0.35f);
	}
	/* the last beats of an instrument that is about to go: its tail lies across the change */
	if (sea.to != QD_NONE)
		for (int q = 0; q < QD_QUADS; q++)
			if (q != 2 && sea.at[q] != sea.to && fader[q] < 0.7f * fs[q] + 0.02f)
				add(&pt.ch[q][CP_VERB], 0.25f);
	sea.kit_tone -= 0.45f * chr.sink;
	if (gate > 0.0f && stop_at(chr.now) > -2)       /* (as loud as it is ungated) */
		pt.ch[3][CP_LEVEL] = clamp01((gate < 1.0f ? 1.0f + 0.3f * gate : 1.3f) * pt.ch[3][CP_LEVEL]);
	pt.space[GL_SP_ECHO] = guest.string ? GL_ECHO_STRING : r->echo;
}
void char_start(int h)
{
	vw.chr = chr.now = (uint8_t)h;
	done();
	shape(1.0f);
}
void char_init(void)
{
	static const struct chr_ Z;
	chr = Z;
	C.wave = 0.0f;
	C.to = 1.0f;
	C.in = C.out = 0.05f;
	C.n = 0;
	vw.changes = 0;
	char_start(0);
}

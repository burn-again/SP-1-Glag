/* SPDX-License-Identifier: MIT
 * Open water: a slider on its way from one harbor to the next (OPEN_WATER.md). In the test firmware only (with QD_OPEN).
 *
 * Home keeps its key, chords, tempo and tune until all four sliders are at another harbor. On the way there the players change
 * one at a time, at a bar line, the pulled slider's own first; every setting leans (char.c); and the middle has a glue.
 *
 * This file decides: whose version of each part plays, which glue, who sits a bar out, and what the four waves do. It changes
 * nothing itself but sea.at: the others look at open_. With all four sliders at an end, open_ is empty. */
#include <string.h>
#include "qd_core.h"
#ifdef QD_OPEN
#define NO QD_NONE

struct open_ open_;
typedef struct { uint8_t n, q[4]; float at[4]; } trip;  /* the parts in their order; and by part, where it changes: over 1 never */
static struct {
	trip t[4];                      /* a slider's: from home to the harbor it leads to */
	float p[4], w[4], was[4];       /* how far each is from home, 0..1; how near the middle; where it was */
	float wave[4], stir[4];         /* the waves, -1..1, as strong as they are now; and how much a pull has stirred each */
	float amt[8];                   /* each glue's strength, eased */
	uint32_t k0, in;                /* the bar line a change began on, and the one after the last change */
	uint8_t h, q, to, last;         /* home, when the trips were made; the part that is changing, or NO, and whose it will be; the last one */
	uint8_t fresh;                  /* that one came out of nothing */
	uint8_t bar, fills;             /* bars; pauses that were filled */
} O;

/* a sine for 2^32 a turn, -1..1 (two parabolas) */
static float sine(uint32_t p)
{
	const float x = (float)(int32_t)p * (1.0f / 2147483648.0f), a = x < 0.0f ? -x : x;
	return 4.0f * x * (1.0f - a);
}

/* ---- the trips ---- */
/* the glue between two harbors a slider apart, by the slider and the lower of the two */
static int glue_of(int h, int i)
{
	static const uint8_t E = O_ECHO, X = O_REMIX, S = O_SLICE, F = O_FROZEN, V = O_HELD, G = O_GRAINS, H = O_HAZE;
	const uint8_t with[4][8] = {{S, S, E, V, X, G, E, H}, {E, S, E, H, X, S, F, G}, {V, V, H, H, F, 0, F, G}, {V, V, S, E, S, V, X, G}};
	const int low = h & ~(8 >> i);
	return with[i][(low >> (4 - i)) << (3 - i) | (low & ((8 >> i) - 1))];
}
static int has(int h, int q) { return qd_harbor_at(h)->inst[q] != NO; }
/* the way from h by slider i: the slider's own part first, home's best-known voice last, a little before halfway to a little before the end */
static void way(int h, int i, trip *t)
{
	static const uint8_t KNOWN[QD_HARBORS] = {3, 3, 2, 3, 1, 1, 3, 3, 0, 0, 0, 0, 0, 0, 0, 0}, OWN[4] = {1, 2, 12, 0};     /* the part; bits */
	const int d = h ^ (8 >> i), known = KNOWN[h];
	int all = 0, mine = 0, n = 0, had = 0;
	t->n = 0;
	for (int q = 0; q < 4; q++) {
		t->at[q] = 2.0f;
		mine |= has(h, q) << q;
		all |= (has(h, q) || has(d, q)) << q;
		had += has(h, q);
	}
	if (joined(h) && joined(d))
		return;
	int own = OWN[i] & all;
	const int alone = had == 1 && ((own >> known) & 1) && !has(d, known);  /* its only part: something else comes first */
	if (alone)
		own &= ~(1 << known);
	const int last = (!alone && ((own >> known) & 1)) || !((all >> known) & 1) ? 0 : 1 << known;
	static const uint8_t OF[4] = {3, 2, 1, 0}, BY[4] = {0, 1, 2, 3};       /* (F3's: the pad before the texture) */
	for (int turn = 0; turn < 4; turn++)
		for (int j = 0; j < 4; j++) {
			const int q = turn ? BY[j] : OF[j], b = 1 << q;
			const int in = turn == 0 ? own & b : turn == 3 ? last & b : (all & ~own & ~last & b) && ((mine & b) != 0) == (turn == 1);
			if (in)
				t->q[n++] = (uint8_t)q;
		}
	t->n = (uint8_t)n;
	for (int j = 0; j < n; j++)
		t->at[t->q[j]] = n < 2 ? 0.5f : 0.38f + (float)j * 0.48f / (float)(n - 1);
}
static void ways(void)
{
	O.h = chr.now;
	for (int i = 0; i < 4; i++)
		way(O.h, i, &O.t[i]);
}
/* whose part q should be: home's, but that each slider past its place has taken it along. With a little play back. With more than one
 * slider away, a part is never taken to a harbor without it: the sliders least far along let go first */
static int whose(int q)
{
	int h = O.h, away = 0;
	for (int i = 0; i < 4; i++) {
		away += O.p[i] > 0.0f;
		const int b = 8 >> i, took = ((sea.at[q] ^ O.h) & b) != 0;
		if (O.t[i].n && O.p[i] > O.t[i].at[q] - (took ? 0.05f : 0.0f))
			h ^= b;
	}
	while (away > 1 && h != O.h && !has(h, q)) {
		int m = -1;
		for (int i = 0; i < 4; i++)
			if (((h ^ O.h) & (8 >> i)) && (m < 0 || O.p[i] < O.p[m]))
				m = i;
		h ^= 8 >> m;
	}
	return h;
}
static int lead(void)                   /* the slider nearest its middle; or the one furthest from home */
{
	int m = 0;
	for (int i = 1; i < 4; i++)
		if (O.w[i] > O.w[m] || (O.w[i] == O.w[m] && O.p[i] > O.p[m]))
			m = i;
	return m;
}

/* ---- 50 times a second: where they are, and the waves ---- */
static void clear(void)
{
	static const struct open_ Z;
	const uint8_t tape = open_.tape;
	open_ = Z;
	open_.tape = tape;                      /* (a glue's texture goes on until its part changes hands) */
	O.q = O.last = NO;
}
float open_stir(int i) { return O.stir[i]; }
void open_where(const float *v, const float *s)
{
	const int h = chr.now, out = sea.to != NO || noir.on || side.busy;
	float far = 0.0f, other = 0.0f;
	for (int i = 0; i < 4; i++) {
		const float p = (h & (8 >> i)) ? 1.0f - v[i] : v[i], d = v[i] - O.was[i];
		O.p[i] = out || p < 0.03f || (i == 2 && joined(h)) ? 0.0f : p;
		O.w[i] = 4.0f * O.p[i] * (1.0f - O.p[i]);
		O.was[i] = v[i];
		far += O.p[i];
		/* a pull stirs its wave; over eight bars at rest it settles */
		O.stir[i] = d > 0.002f || d < -0.002f ? clamp01(O.stir[i] + 0.04f) : O.stir[i] > 0.35f ? O.stir[i] - 0.65f * 20.0f / (128.0f * beat_ms()) : O.stir[i];
		other += O.w[i] * s[i];
	}
	for (int i = 0; i < 4; i++) {           /* each changes the others' depth (and their speed: harbor.c) */
		const float o = other - O.w[i] * s[i];
		O.wave[i] = O.w[i] * O.stir[i] * s[i] * (1.0f + 0.3f * (o > 1.0f ? 1.0f : o < -1.0f ? -1.0f : o));
	}
	int on_ = far > 0.0f;
	for (int q = 0; q < 4 && !out; q++)
		on_ |= sea.at[q] != h && !(joined(sea.at[q]) && joined(h));
	if (vw.due != NO && open_.on && !out)   /* (all four are there: as it is until the bar line) */
		on_ = 1;
	if (open_.on && !on_)
		clear();
	else if (on_ && !open_.on)
		ways();
	open_.on = (uint8_t)on_;
	for (int g = 1; g < 8; g++) {
		const float to = open_.glue == g ? clamp01((O.w[lead()] - 0.55f) * (1.0f / 0.45f)) : 0.0f;
		O.amt[g] += (to - O.amt[g]) * 0.02f;
	}
	open_.much = open_.glue ? O.amt[open_.glue] : 0.0f;
	open_.cut = open_.glue == O_REMIX || !on_ ? 1.0f : 0.4f;
	if (!on_)
		return;
	/* the groove comes before the drums, as gaps in the pad and accents in the notes; and stays when they have gone */
	const float at = O.t[1].at[1], p = O.p[1];
	const int here = has(h, 1), there = has(h ^ 4, 1);
	float g = !here && there ? (p < at ? ramp01(p, 0.0f, at) : 1.0f - ramp01(p, at, 1.0f)) : here && !there ? (p < at ? 0.5f * ramp01(p, 0.5f * at, at) : 1.0f - ramp01(p, at, 1.0f)) : 0.0f;
	open_.accent = here ? 0.0f : 0.8f * g;
	g = 0.75f * g + 0.4f * (O.wave[1] < 0.0f ? -O.wave[1] : O.wave[1]);
	open_.groove = g > 0.85f ? 0.85f : g;
	open_.thin = 0.3f * (O.wave[0] > 0.0f ? O.wave[0] : 0.0f);             /* drums leave gaps where the notes are busy */
	/* a chord on its way out thins to its root */
	open_.alone = sea.at[3] == h && has(h, 3) && !has(h ^ 2, 3) && O.p[2] > 0.65f * O.t[2].at[3];
}
/* what is left of a part's own level: less on its way out, not all of it at once on its way in, and over the bar it changes in */
float open_part(int q)
{
	const int from = ((sea.at[q] ^ O.h) & 15) != 0;
	float x = 1.0f, y;                      /* (of several sliders the one that leaves least) */
	for (int i = 0; i < 4; i++) {
		const float at = O.t[i].at[q], p = O.p[i];
		if (!O.t[i].n || at > 1.0f)
			continue;
		if ((sea.at[q] ^ O.h) & (8 >> i)) {     /* (out of nothing: a line, and then more of them) */
			const float least = has(O.h, q) ? 0.55f : q == 3 ? 0.35f : 0.20f;
			y = least + (1.0f - least) * ramp01(p, at, 1.0f);
			x = y < x ? y : x;
		}
		else if (p > 0.0f && !from) {
			const float r = p < at ? p / at : 1.0f;
			y = 1.0f - (has(O.h ^ (8 >> i), q) ? 0.30f : 0.45f) * r * r;
			x = y < x ? y : x;
		}
	}
	const float t = (float)(clock_ph >> 8) * (1.0f / 16777216.0f);
	if (O.q == q) {                         /* (the kit from the bar line on, the pad in the second half of the bar) */
		static const float OUT[4] = {4.0f, 0.0f, 2.0f, 8.0f};
		x *= 1.0f - (has(O.to, q) ? 0.8f : 0.4f) * ramp01((float)(vw.step - 1u - O.k0) + t, OUT[q], 15.0f);
	} else if (O.last == q) {
		const float in = (float)(int32_t)(vw.step - 1u - O.in) + t, over = O.fresh ? 24.0f : q == 3 ? 4.0f : 12.0f;
		x *= 0.2f + 0.8f * ramp01(in, 0.0f, over);
	}
	return x;
}

/* ---- each sixteenth ---- */
/* with one slider partway everybody plays, unless that is too much: then the two heaviest take turns, a bar each. With more, fewer
 * and fewer, in turn, until the glue and the room carry it */
static void rests(void)
{
	static const uint8_t MOST[5] = {4, 4, 3, 2, 1};
	int mid = 0, n = 0, up = sea_up(), part[4];
	for (int i = 0; i < 4; i++)
		mid += O.w[i] > 0.5f;
	for (int q = 0; q < 4; q++)
		if ((up >> q) & 1)
			part[n++] = q;
	open_.rest = 0;
	for (int j = MOST[mid]; j < n; j++)
		open_.rest |= (uint8_t)(1 << part[(O.bar + j) % n]);
	for (int again = 0; again < 2 && sea_over(); again++) {
		int a = -1, b = -1;
		for (int j = 0; j < n; j++) {
			const int q = part[j];
			if ((open_.rest >> q) & 1)
				continue;
			if (a < 0 || sea_part(q) > sea_part(a)) {
				b = a;
				a = q;
			} else if (b < 0 || sea_part(q) > sea_part(b))
				b = q;
		}
		if (b < 0)
			return;
		open_.rest |= (uint8_t)(1 << (O.bar & 1 ? a : b));
	}
}
/* the lines' lengths lean: from home's towards the other harbor's, where both have the part */
static void lens(void)
{
	for (int l = 0; l < 2 * QD_LANES; l++) {
		const int q = l / QD_LANES;
		float n = (float)char_len(sea.at[q], l), x = n;
		for (int i = 0; i < 4 && n > 0.0f; i++) {
			const int d = sea.at[q] ^ (8 >> i), took = ((sea.at[q] ^ O.h) & (8 >> i)) != 0, m = char_len(d, l);
			if (O.p[i] > 0.0f && m && O.t[i].n)
				x += ((float)m - n) * (took ? 1.0f - O.p[i] : O.p[i]);
		}
		/* and they slip against each other */
		x += O.wave[0] > 0.35f ? (l == 1 ? 1.0f : 0.0f) : O.wave[0] < -0.35f ? (l == 2 ? -1.0f : 0.0f) : 0.0f;
		const int len = (int)(x + 0.5f);
		open_.len[l] = (uint8_t)(n > 0.0f ? (len < 2 ? 2 : len > QD_MAXSTEPS ? QD_MAXSTEPS : len) : 0);
	}
}
static void bar(uint32_t k)
{
	const uint8_t half = open_.half;
	const float *w = O.wave;
	O.bar++;
	/* one player at a time: the next one in the leading slider's order */
	if (O.last != NO && k - O.in >= 16u)
		O.last = NO;
	O.q = NO;
	if (vw.due == NO)
		for (int j = 0, m = lead(); j < 4 && O.q == NO; j++) {
			int q = j < O.t[m].n ? O.t[m].q[j] : NO;
			if (q == NO)
				for (q = 0; q < 3 && whose(q) == sea.at[q]; q++)
					;
			if (whose(q) != sea.at[q]) {
				O.q = (uint8_t)q;
				O.to = (uint8_t)whose(q);
				O.k0 = k;
			}
		}
	/* the notes climb or fall by octaves; leaving, they go lower */
	const int leave = has(O.h, 0) && !has(O.h ^ 8, 0) && O.p[0] > 0.6f * O.t[0].at[0] && sea.at[0] == O.h;
	open_.oct[0] = (int8_t)(w[0] < -0.45f ? -12 : 0);
	open_.oct[1] = (int8_t)(leave ? -12 : w[0] > 0.45f || w[3] > 0.55f ? 12 : 0);
	open_.oct[2] = (int8_t)(leave ? -12 : 0);
	/* they move between the hits, or onto them; the kit turns a step a bar, and three when the drums come back from a rest; both may
	 * fall to half their speed */
	open_.turn[0] = w[1] > 0.4f ? 2 : 0;
	open_.turn[1] = (uint8_t)(w[1] > 0.25f || w[1] < -0.25f || w[3] > 0.35f ? (open_.turn[1] + (w[3] > 0.35f ? 3 : 1)) & 15 : 0);
	open_.half = (uint8_t)((w[3] < -0.5f ? 1 : 0) | (w[1] < -0.5f ? 2 : 0));
	open_.back = w[3] > 0.3f;
	open_.beat = (uint8_t)char_gate(O.h ^ 4);
	lens();
	rests();
	if (open_.half != half)
		paces_now();
}
void open_step(uint32_t k)
{
	const uint32_t s = k % 16u;
	if (!open_.on) {
		if (sea.to == NO && !noir.on)
			open_.tape = 0;
		return;
	}
	if (O.h != chr.now)
		ways();
	if (s == 0u)
		bar(k);
	open_.head = open_.hold = 0;
	if (s == 15u) {                         /* a sixteenth early: a voice takes 45 ms to change */
		const int m = lead(), g = glue_of(O.h, m);
		if (O.w[m] > (open_.glue == g ? 0.68f : 0.75f) && O.t[m].n)
			open_.glue = (uint8_t)g;
		else
			open_.glue = 0;
		open_.tape = (uint8_t)(open_.glue == O_GRAINS ? 1 : open_.glue == O_HAZE ? 2 : open_.glue == O_FROZEN ? 4 : 0);      /* (texs.c) */
		vw.water = open_.glue;
		if (O.q != NO && k - O.k0 >= 15u && whose(O.q) == O.to) {
			const int q = O.last = O.q;
			O.fresh = (uint8_t)!has(sea.at[q], q);
			O.in = k + 1u;
			sea.at[q] = O.to;
			const int p = sea_wanted(q);
			if (p != NO && swap_to(q, p))
				vw.swaps++;
			paces_now();
		}
		O.q = NO;
	}
	if (vw.due != NO)
		return;
	if (open_.glue == O_HELD) {             /* a chord is caught, and again after two bars, and let go for the next */
		const uint32_t t = (k - sea.from) % 32u;
		open_.hold = t >= (open_.much > 0.5f ? 6u : 14u) && t < 31u && sea.next - k > 1u;
	} else if (open_.glue == O_SLICE && s >= 12u && (O.bar & 1 || open_.much > 0.7f)) {     /* the last beat round and round, in slices */
		static const uint8_t LEN[4] = {4, 2, 3, 1};
		open_.head = 1;
		open_.slice = LEN[(O.bar >> 1) & 3];
	}
	/* a pause opens, and something happens in it: a repeat, a backwards swell, a frozen tail */
	if (O.w[3] > 0.3f && vw.arc == 7u && s >= 16u - drama_pause()) {
		O.fills += s == 16u - drama_pause();
		open_.head = O.fills % 3u == 0u ? 1 : O.fills % 3u == 1u ? 3 : 0;
		open_.slice = 2;
		open_.hold |= O.fills % 3u == 2u;
	}
}

/* ---- in the patch, after the sliders' and the character's ---- */
static void add(float *x, float y) { *x = clamp01(*x + y); }
void open_patch(void)
{
	const float *w = O.wave;
	const float e = O.amt[O_ECHO], sl = O.amt[O_SLICE], fr = O.amt[O_FROZEN], v = O.amt[O_HELD], gr = O.amt[O_GRAINS], h = O.amt[O_HAZE];
	const float two = sine(((vw.step - 1u) << 27) + (clock_ph >> 5));      /* two bars */
	if (!open_.on && e + sl + fr + v + gr + h < 0.01f)
		return;
	/* the glues take in what plays: the echo's in waves, and with a ceiling, so that it swells and never runs away */
	for (int q = 0; q < 4; q++) {
		add(&pt.ch[q][CP_ECHO], e * (0.24f + 0.12f * two) + 0.15f * sl + 0.20f * h);
		add(&pt.ch[q][CP_VERB], 0.20f * v + 0.18f * fr);
	}
	pt.g[GP_DELAY] += 0.20f * e + 0.08f * sl;
	if (open_.on) {
		const int a = O.h;
		/* F1 up: the notes grow out of what rings. Down: longer, lower and fewer, until they are part of the pad */
		const float n0 = O.t[0].at[0], p0 = O.p[0];
		if (n0 < 1.0f && !has(a, 0)) {
			const float r = p0 < n0 ? ramp01(p0, 0.0f, n0) : 1.0f - ramp01(p0, n0, 1.0f);
			add(&pt.ch[2][CP_ECHO], 0.25f * r);
			add(&pt.ch[3][CP_ECHO], 0.30f * r);
		} else if (n0 < 1.0f && !has(a ^ 8, 0)) {
			const float r = ramp01(p0, 0.0f, n0);
			add(&pt.ch[0][CP_LENGTH], 0.35f * r);
			add(&pt.ch[0][CP_TONE], -0.20f * r);
			add(&pt.ch[0][CP_ECHO], 0.25f * r);
		}
		/* F2 down: the hits get longer and darker and sink into the echo */
		if (has(a, 1) && !has(a ^ 4, 1)) {
			const float r = ramp01(O.p[1], 0.0f, O.t[1].at[1]);
			sea.kit_len += 0.35f * r;
			sea.kit_tone -= 0.30f * r;
			add(&pt.ch[1][CP_ECHO], 0.40f * r);
		}
		/* F3 up: the room holds on to what is played until it is a chord. Down: what is left of the chord is in the echo and the room,
		 * and then everything gets closer and drier */
		if (!has(a, 3) && has(a ^ 2, 3)) {
			const float r = ramp01(O.p[2], 0.0f, O.t[2].at[3]);
			add(&pt.ch[0][CP_VERB], 0.30f * r);
			add(&pt.ch[1][CP_VERB], 0.20f * r);
			pt.g[GP_REVERB] += 0.10f * O.w[2];
		} else if (has(a, 3) && !has(a ^ 2, 3)) {
			const float r = ramp01(O.p[2], 0.0f, O.t[2].at[3]);
			add(&pt.ch[3][CP_VERB], 0.30f * r);
			add(&pt.ch[3][CP_ECHO], 0.20f * r);
			pt.g[GP_REVERB] -= 0.15f * ramp01(O.p[2], O.t[2].at[3], 1.0f);
		}
		/* F4 down: one slow, steady swell */
		if (a & 1)
			pt.ch[3][CP_LEVEL] *= 1.0f - 0.25f * O.w[3] * (0.5f + 0.5f * sine((vw.step - 1u) << 26));
		/* what is about to go goes into the glue */
		if (O.q != NO) {
			add(&pt.ch[O.q][CP_ECHO], 0.20f);
			add(&pt.ch[O.q][CP_VERB], 0.25f);
		}
		/* the waves. The filter opens as the notes rise; longer, darker notes, longer and softer hits with more room; more hits into the
		 * echo; busy notes shorten it, and F4's feeds it back */
		const float b = w[2] < 0.0f ? -w[2] : w[2], up = w[1] > 0.0f ? w[1] : 0.0f;
		add(&pt.ch[3][CP_TONE], 0.20f * w[0] + 0.20f * w[2]);
		add(&pt.ch[0][CP_LENGTH], 0.30f * b);
		add(&pt.ch[0][CP_TONE], -0.20f * b);
		sea.kit_len += 0.25f * b;
		add(&pt.ch[1][CP_VERB], 0.20f * b);
		add(&pt.ch[1][CP_ECHO], 0.35f * up);
		pt.g[GP_DELAY] += -0.12f * w[0] + 0.15f * w[3];
	}
	pt.g[GP_DELAY] = pt.g[GP_DELAY] > 0.88f ? 0.88f : clamp01(pt.g[GP_DELAY]);
	pt.g[GP_REVERB] = clamp01(pt.g[GP_REVERB]);
}
int open_slider(void) { return open_.on ? lead() : NO; }
void open_init(void)
{
	memset(&O, 0, sizeof O);
	open_.tape = 0;
	clear();
	for (int i = 0; i < 4; i++)
		O.stir[i] = 0.35f;
	vw.water = 0;
}
#endif

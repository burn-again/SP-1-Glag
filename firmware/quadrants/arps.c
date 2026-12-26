/* SPDX-License-Identifier: MIT
 * Quadrant 1, the arps. Presets of three lines on one Glag channel, all walking the core's chords: one for each
 * harbor, on an instrument no other has. (The first eight harbors have theirs only when F1 comes up there.) F1 brings the lines in one after another, then makes them wilder. */
#include "qd_core.h"
#define f1s fs[0]

static int velocity(int l, float acc)
{
	const qd_lane_view *v = &vw.lane[l];
	return (int)(127.0f * ARP[vw.preset[0]].lane[l].vel * v->level * acc * (0.35f + 0.65f * v->lfo) + 0.5f);
}

/* the step of line l that its n-th one is: its loop, or in the rush only the last four of it */
static int lap(int l, uint32_t n)
{
	const int len = len_of(l), m = pace[0] >= 2 && len > 4 ? 4 : len;
	return len - m + (int)(n % (uint32_t)m);
}
/* ================================================================ 1: clashing loops
 * Three loops of 16, 7 and 5 steps on one clock: they line up again only every 560 sixteenths.
 * Each loop's slow wave is a whole number of its loops, so the waves clash as the loops do. A
 * wave moves its loop's loudness, how many of its steps play and, at its top, its octave.
 * F1: one sparse loop, then two, then three, then octave leaps and double hits. Glag's Seq. */
static const lane_def LOOPS[QD_LANES] = {
	{16, 1, 45, 7, 5, 10, 0.00f, 0.00f, 0.80f, 0.30f, 0.70f},
	{ 7, 1, 57, 8, 9, 9, 0.12f, 0.42f, 0.72f, 0.45f, 0.85f},
	{ 5, 2, 69, 7, 7, 8, 0.40f, 0.75f, 0.62f, 0.55f, 0.90f},
};
static void loops_rolled(void) { lp[0].tone[0] = ROOT; }
static void loops_step(uint32_t k)
{
	int cand[QD_LANES], cv[QD_LANES], n = 0;
	const float full[QD_LANES] = {dens(0), dens(1), dens(2)};
	for (int l = 0; l < QD_LANES; l++) {
		const lane_def *d = &LOOPS[l];
		qd_lane_view *v = &vw.lane[l];
		if (k % d->div)
			continue;
		const uint32_t q = k / d->div;
		const int s = lap(l, q);
		v->pos = (uint8_t)s;
		v->starts += s == 0;
		if (s == 0 && q)
			drift(l);
		if (lp[l].when[s] > full[l] || v->level < 0.02f)
			continue;
		const int vel = velocity(l, s == 0 ? 1.0f : 0.72f + 0.16f * lp[l].odd[s]);
		if (vel < 6)
			continue;
		cand[n] = l;
		cv[n++] = vel;
	}
	if (n == 3) {                           /* two at once at most: the quietest waits for its next step */
		const int q = cv[0] <= cv[1] && cv[0] <= cv[2] ? 0 : cv[1] <= cv[2] ? 1 : 2;
		for (int i = q; i < 2; i++) {
			cand[i] = cand[i + 1];
			cv[i] = cv[i + 1];
		}
		n = 2;
	}
	const float wild = ramp01(f1s, 0.60f, 1.0f);
	for (int i = 0; i < n; i++) {
		const int l = cand[i], s = vw.lane[l].pos;
		const float odd = lp[l].odd[s];
		int note = vw.lane[l].note[s];
		/* at the top of its wave, some of its steps leap an octave */
		if (lp[l].tone[s] != ROOT && vw.lane[l].lfo > 0.7f && odd < 0.45f * wild)
			note += 12;
		note = note > 100 ? note - 12 : note;
		on(l, note, cv[i], (int)(step_ms() * (float)(LOOPS[l].div * LOOPS[l].gate) * (guest.on == SLOW(8) ? 0.25f : 1.0f / 16.0f)));
		/* and others hit twice */
		if (odd > 1.0f - 0.30f * wild) {
			lp[l].again_ms = (int)(step_ms() * 0.5f * (float)LOOPS[l].div);
			lp[l].again_note = note;
			lp[l].again_vel = cv[i] * 5 / 8;
		}
	}
	for (int l = 0; l < QD_LANES; l++)
		for (int s = 0; s < len_of(l); s++)
			vw.lane[l].on[s] = lp[l].when[s] <= full[l] && vw.lane[l].level >= 0.02f ? 1 : 2;
}
static void loops_patch(float *c)
{
	c[CP_TONE] = clamp01(0.22f + 0.38f * f1s + 0.22f * (vw.lane[1].lfo - 0.5f));
	c[CP_LENGTH] = clamp01(0.37f - 0.25f * f1s + 0.20f * (vw.lane[2].lfo - 0.5f));   /* busier, shorter: a note still ringing costs 2 points */
	c[CP_PAN] = 0.5f + 0.16f * (vw.lane[0].lfo - 0.5f);
	gl_held(0, 0.012f, 0.5f, 0.75f, 1.5f, pace[0] > 0 ? 2 : 3);     /* (sped up, only two notes ring at once) */
}

/* ================================================================ 2: two players
 * Two players on one pattern, of twelve steps or as many as the harbor gives it. They start together. Then the second plays a hair
 * faster until it is one step ahead, locks there a while, and moves again; as many moves as
 * steps bring it home, and only there may the pattern change. A third line sounds an octave up wherever both
 * land on the same note, so its tune is made by how far apart they are.
 * F1: one player, then both, then the third line; and quicker moves, shorter waits. Marimba. */
static const lane_def PAIR[QD_LANES] = {
	{12, 1, 55, 8, 6, 9, 0.00f, 0.00f, 0.78f, 0.50f, 0.92f},
	{12, 1, 55, 8, 8, 9, 0.08f, 0.28f, 0.74f, 0.50f, 0.92f},
	{12, 1, 67, 8, 7, 9, 0.45f, 0.75f, 0.60f, 0.50f, 0.92f},
};
#define N ((uint32_t)len_of(0))
static struct { uint32_t frac; uint8_t lead, moving, at; int8_t hold; } b;   /* the second player: steps ahead */
static void pair_same(void)
{
	for (int l = 1; l < QD_LANES; l++)
		for (int s = 0; s < QD_MAXSTEPS; s++) {
			lp[l].tone[s] = lp[0].tone[s];
			lp[l].when[s] = lp[0].when[s];
		}
}
static void pair_rolled(void)
{
	pair_same();
	b.frac = 0;
	b.lead = b.moving = 0;
	b.at = 255;
	b.hold = 2;
}
static int pair_plays(int s) { return lp[0].when[s] <= guest.thin * (PAIR[0].dens0 + (PAIR[0].dens1 - PAIR[0].dens0) * f1s); }
static void pair_step(uint32_t k)
{
	const int n = len_of(0), s = lap(0, k);
	b.lead = (uint8_t)(b.lead % n);
	if (s == 0 && k) {
		if (!b.moving && vw.lane[1].level > 0.5f && --b.hold < 0)
			b.moving = 1;
		if (!b.moving && b.lead == 0) {
			drift(0);
			pair_same();
			notes_now();
		}
	}
	vw.lane[0].pos = vw.lane[2].pos = (uint8_t)s;
	vw.lane[0].starts += s == 0;
	vw.lane[2].starts += s == 0;
	if (pair_plays(s) && vw.lane[0].level >= 0.02f)
		on(0, vw.lane[0].note[s], velocity(0, s == 0 ? 1.0f : 0.70f + 0.20f * lp[0].odd[s]), (int)(step_ms() * 0.6f));
	for (int i = 0; i < n; i++) {
		const int j = (i + b.lead + (b.frac >= 0x80000000u)) % n;
		const int meet = lp[0].tone[i] == lp[0].tone[j] && pair_plays(i) && pair_plays(j) && (i != j || lp[2].odd[i] < 0.3f);
		vw.lane[0].on[i] = pair_plays(i) ? 1 : 2;
		vw.lane[1].on[i] = pair_plays(i) && vw.lane[1].level >= 0.02f ? 1 : 2;
		vw.lane[2].on[i] = meet && vw.lane[2].level >= 0.02f ? 1 : 2;
	}
	if (guest.on == FAST(10)) {             /* a third player, a chord tone above the first */
		if (pair_plays(s))
			on(2, tone_note(PAIR[0].base, (lp[0].tone[s] < 0 ? 0 : lp[0].tone[s]) + 2), velocity(0, 0.8f), (int)(step_ms() * 0.6f));
	} else if (vw.lane[2].on[s] == 1) {
		on(2, vw.lane[2].note[s], velocity(2, 0.9f), (int)(step_ms() * 0.6f));
		cast(10, 0, 150);
	}
}
static void pair_tick(uint32_t inc)
{
	if (b.moving) {
		const uint32_t was = b.frac;
		b.frac += inc / (uint32_t)((float)N * (8.0f - 6.0f * f1s));   /* a step gained over 8 .. 2 rounds */
		if (b.frac < was) {
			b.frac = 0;
			b.moving = 0;
			b.lead = (uint8_t)((b.lead + 1u) % N);
			b.hold = (int8_t)(4.5f - 4.0f * f1s);
		}
	}
	uint32_t ph;
	const uint32_t k = part_at(0, &ph), sum = ph + b.frac;
	const uint8_t s = (uint8_t)lap(0, k + b.lead + (sum < ph));
	if (s == b.at)
		return;
	b.at = s;
	vw.lane[1].pos = s;
	vw.lane[1].starts += s == 0;
	if (vw.lane[1].level < 0.02f || !pair_plays(s))
		return;
	/* (together, the two would only be twice as loud: the second holds back) */
	on(1, vw.lane[1].note[s], velocity(1, (b.lead || b.frac ? 1.0f : 0.6f) * (s == 0 ? 1.0f : 0.70f + 0.20f * lp[0].odd[s])), (int)(step_ms() * 0.6f));
}
static void pair_patch(float *c)
{
	c[CP_TONE] = clamp01(0.30f + 0.25f * f1s + 0.20f * (vw.lane[1].lfo - 0.5f));
	c[CP_LENGTH] = clamp01(0.52f - 0.14f * f1s + 0.20f * (vw.lane[0].lfo - 0.5f));
	c[CP_PAN] = 0.5f + 0.20f * (vw.lane[0].lfo - vw.lane[1].lfo);
}
#undef N

/* ================================================================ 3: bouncing
 * Three balls, dropped every 16, 14 and 20 sixteenths. A ball's first gap is on the grid and
 * each gap after is shorter by its own ratio, until it buzzes and stops. Some stay on one note,
 * some climb or fall through the chord. Its wave sets how high it is dropped from.
 * F1: one ball now and then, then three; then some run backwards, out of the buzz. Koto. */
static const lane_def BALLS[QD_LANES] = {
	{14, 1, 45, 6, 7, 8, 0.00f, 0.00f, 0.85f, 0, 0},
	{14, 1, 57, 7, 9, 8, 0.15f, 0.45f, 0.75f, 0, 0},
	{14, 1, 69, 6, 11, 8, 0.45f, 0.78f, 0.62f, 0, 0},
};
static const uint8_t EVERY[QD_LANES] = {16, 14, 20};
static struct { uint8_t live, n, back; int8_t dir; int t, drops; float gap, wait, r, v; } ball[QD_LANES];
static void balls_rolled(void)
{
	for (int l = 0; l < QD_LANES; l++)
		ball[l].live = 0, ball[l].drops = 0;
}
static void bounce(int l)
{
	const int i = ball[l].n, up = ball[l].dir * (i / 2), t = ball[l].t + up;
	const int note = tone_note(BALLS[l].base, t < 0 ? -t : t);
	vw.lane[l].pos = (uint8_t)i;
	vw.lane[l].note[i] = (uint8_t)note;
	vw.lane[l].on[i] = 1;
	on(l, note, velocity(l, ball[l].v), (int)(ball[l].gap * 0.6f));
	ball[l].wait += ball[l].gap;
	ball[l].gap *= ball[l].r;
	ball[l].v *= ball[l].back ? 1.12f : 0.87f;
	ball[l].v = ball[l].v > 1.0f ? 1.0f : ball[l].v;
	ball[l].n++;
	if (ball[l].n >= 14 || ball[l].gap < 34.0f || (ball[l].back && ball[l].gap > 4.0f * step_ms())) {
		ball[l].live = 0;
		cast(9, 0, 200);
	}
}
static void balls_step(uint32_t k)
{
	for (int l = 0; l < QD_LANES; l++) {
		const uint32_t every = EVERY[l] * (f1s < 0.35f ? 2u : 1u);
		if (k % every || vw.lane[l].level < 0.02f)
			continue;
		const int d = ball[l].drops++ % 14;
		const float odd = lp[l].odd[d], r = 0.72f + 0.13f * lp[l].when[d];
		if (d == 13)
			drift(l);
		ball[l].t = l == 0 && d % 4 == 0 ? ROOT : lp[l].tone[d];
		ball[l].dir = ball[l].t == ROOT || odd < 0.45f ? 0 : odd < 0.75f ? 1 : -1;
		ball[l].back = guest.on == FAST(9) || (f1s > 0.55f && lp[l].odd[(d + 5) % 14] < 0.9f * (f1s - 0.45f));
		ball[l].r = ball[l].back ? 1.0f / r : r;
		ball[l].gap = ball[l].back ? 42.0f : step_ms() * (float)(2 + (int)(2.5f * vw.lane[l].lfo));
		ball[l].v = ball[l].back ? 0.35f : 1.0f;
		ball[l].wait = 0.0f;
		ball[l].n = 0;
		ball[l].live = 1;
		vw.lane[l].starts++;
		for (int s = 0; s < 14; s++)
			vw.lane[l].on[s] = 2;
	}
}
static void balls_tick(uint32_t inc)
{
	(void)inc;
	for (int l = 0; l < QD_LANES; l++) {
		if (!ball[l].live)
			continue;
		if (ball[l].wait <= 0.0f)
			bounce(l);
		ball[l].wait -= 1.0f;
	}
}
static void balls_patch(float *c)
{
	c[CP_TONE] = clamp01(0.30f + 0.35f * f1s + 0.24f * (vw.lane[1].lfo - 0.5f));
	c[CP_LENGTH] = clamp01(0.40f - 0.22f * f1s + 0.20f * (vw.lane[2].lfo - 0.5f));
	c[CP_PAN] = 0.5f + 0.24f * (vw.lane[0].lfo - 0.5f);
}

/* ================================================================ 4: slow strums
 * The chord rolled over up to eight strings, each gap a little shorter than the last (going down,
 * a little longer). The wave sets how slowly and how many strings. A second hand answers halfway,
 * higher and the other way. Over them a loop of five high notes, one every dotted eighth.
 * F1: a strum every two bars, then every bar and the answer, then every half and the loop. Harp. */
static const lane_def HANDS[QD_LANES] = {
	{ 8, 2, 50, 8, 7, 8, 0.00f, 0.00f, 0.72f, 0, 0},
	{ 8, 2, 62, 8, 5, 8, 0.28f, 0.60f, 0.58f, 0, 0},
	{ 5, 3, 79, 5, 9, 8, 0.55f, 0.88f, 0.48f, 0.50f, 0.95f},
};
static struct { uint8_t live, i, n, down; int count; float wait, gap; } hand[2];
static void hands_rolled(void)
{
	for (int h = 0; h < 2; h++) {
		hand[h].live = 0;
		hand[h].count = 0;
		for (int s = 0; s < 8; s++)
			lp[h].tone[s] = (int8_t)(s == 0 && h == 0 ? ROOT : s - (h == 0));
	}
}
static void hands_step(uint32_t k)
{
	const uint32_t every = f1s < 0.25f || guest.on == SLOW(11) ? 32u : f1s < 0.72f ? 16u : 8u;
	for (int h = 0; h < 2; h++) {
		if (k % every != (h ? every / 2u : 0u) || vw.lane[h].level < 0.02f)
			continue;
		const int c = hand[h].count++;
		const float w = vw.lane[h].lfo;
		const int most = len_of(h), strings = (h ? 3 : 5) + (int)(3.4f * w);
		hand[h].n = (uint8_t)(strings > most ? most : strings);
		hand[h].down = lp[h].odd[c % 8] < 0.33f ? !h : h;
		hand[h].gap = step_ms() * (1.6f + 3.2f * w + 1.6f * (1.0f - f1s)) / (float)hand[h].n;
		if (guest.on == SLOW(11))       /* over a whole bar, until it is a tune */
			hand[h].gap = 16.0f * step_ms() / (float)hand[h].n;
		hand[h].wait = 0.0f;
		hand[h].i = 0;
		hand[h].live = 1;
		vw.lane[h].starts++;
		for (int s = 0; s < 8; s++)
			vw.lane[h].on[s] = s < hand[h].n ? 1 : 2;
	}
	if (k % 3u == 0u) {
		const int s = (int)(k / 3u % 5u);
		vw.lane[2].pos = (uint8_t)s;
		vw.lane[2].starts += s == 0;
		if (s == 0 && k)
			drift(2);
		if (vw.lane[2].level >= 0.02f && lp[2].when[s] <= dens(2))
			on(2, vw.lane[2].note[s], velocity(2, 0.75f + 0.25f * lp[2].odd[s]), (int)(step_ms() * 1.5f));
		for (int i = 0; i < 5; i++)
			vw.lane[2].on[i] = lp[2].when[i] <= dens(2) && vw.lane[2].level >= 0.02f ? 1 : 2;
	}
}
static void hands_tick(uint32_t inc)
{
	(void)inc;
	for (int h = 0; h < 2; h++) {
		if (!hand[h].live)
			continue;
		if (hand[h].wait <= 0.0f) {
			const int n = hand[h].n, i = hand[h].i, s = hand[h].down ? n - 1 - i : i;
			const float x = (float)i / (float)(n - 1), sway = hand[h].down ? 0.75f + 0.5f * x : 1.30f - 0.60f * x;
			vw.lane[h].pos = (uint8_t)s;
			on(h, vw.lane[h].note[s], velocity(h, 0.68f + 0.32f * (hand[h].down ? 1.0f - x : x)), (int)(step_ms() * 4.0f));
			hand[h].wait += hand[h].gap * sway;
			if (++hand[h].i >= n) {
				hand[h].live = 0;
				cast(11, 0, 300);
			}
		}
		hand[h].wait -= 1.0f;
	}
}
static void hands_patch(float *c)
{
	c[CP_TONE] = clamp01(0.28f + 0.30f * f1s + 0.24f * (vw.lane[1].lfo - 0.5f));
	c[CP_LENGTH] = clamp01(0.45f - 0.25f * f1s);
	c[CP_PAN] = 0.5f + 0.22f * (vw.lane[0].lfo - 0.5f);
	gl_harp_nail(0.0f);
}

/* ================================================================ 5: thumb pianos, between the skins
 * Twelve steps a bar. The two hands share seven of them, turn about, one low and one high; the five they leave are the
 * skins' (kits.c), so the two never sound together. Every other bar the tune runs backwards. Kalimba.
 * F1: a few of the seven, then all; then the octave on two of them. */
static const lane_def THUMBS[QD_LANES] = {
	{12, 1, 47, 8, 6, 9, 0.00f, 0.00f, 0.85f, 0.35f, 0.95f},
	{12, 1, 59, 8, 7, 9, 0.08f, 0.30f, 0.78f, 0.35f, 0.95f},
	{12, 1, 71, 8, 5, 9, 0.45f, 0.75f, 0.55f, 0.30f, 0.90f},
};
static uint8_t thumb;
static void thumbs_rolled(void)
{
	lp[0].tone[0] = ROOT;
	thumb = 255;
}
static void thumbs_step(uint32_t k) { (void)k; }
static void thumbs_tick(uint32_t inc)
{
	(void)inc;
	if (pace[0] == REST)                    /* (a visitor has the voice) */
		return;
	const int s = twelfth(0);
	if (s == thumb)
		return;
	thumb = (uint8_t)s;
	const uint32_t m = weave();
	const int odd = (int)((vw.step - 1u) / 16u & 1u);
	int nth = 0;
	for (int i = 0; i < 12; i++) {
		const int mine = m >> i & 1u, hand = nth & 1, t = odd ? 11 - i : i;
		for (int l = 0; l < QD_LANES; l++) {
			qd_lane_view *v = &vw.lane[l];
			const int me = mine && (l == 2 ? nth == 0 || nth == 4 : l == hand);
			v->on[i] = !me ? 0 : lp[l].when[t] <= dens(l) && v->level >= 0.02f ? 1 : 2;
			if (i == s) {
				v->pos = (uint8_t)s;
				v->starts += s == 0;
				if (v->on[i] == 1)
					on(l, vw.lane[l].note[t], velocity(l, nth == 0 ? 1.0f : 0.70f + 0.25f * lp[l].odd[t]), (int)(step_ms() * 1.8f));
			}
		}
		nth += mine;
	}
	if (s == 0)
		drift(ri(3));
}
static void thumbs_patch(float *c)
{
	c[CP_TONE] = clamp01(0.40f + 0.20f * f1s + 0.20f * (vw.lane[0].lfo - 0.5f));
	c[CP_LENGTH] = clamp01(0.45f + 0.20f * (vw.lane[1].lfo - 0.5f));
	c[CP_PAN] = 0.5f + 0.18f * (vw.lane[0].lfo - vw.lane[1].lfo);
}

/* ================================================================ 6 to 13: notes of their own
 * What F1 brings up in each harbor that has no arps, made out of what that harbor is: 0000 the drops sing, a music box;
 * 0001 an upright bass, a note every half bar; (0010, a tenor, is offworld.c's); 0011 a muted
 * trumpet, far off; 0100 lines as long as the kit's three, spread as evenly; 0101 each note a ratchet; 0110 an organ off the
 * beat; 0111 a bass that leaves the bar's first beat alone. And City pop's guitar, 1110, made the same way. */
typedef struct { uint8_t groove[QD_LANES][16], even, hits; float tone, more, len; } own_def;
static const lane_def OWN_LINES[8][QD_LANES] = {
	{{13, 1, 62, 6, 5, 40, 0.04f, 0.20f, 0.85f, 0.04f, 0.28f}, {11, 2, 74, 6, 6, 30, 0.20f, 0.55f, 0.75f, 0.08f, 0.40f}, { 7, 3, 81, 5, 7, 24, 0.50f, 0.85f, 0.60f, 0.10f, 0.50f}},
	{{ 4, 8, 40, 3, 4, 14, 0.04f, 0.20f, 0.95f, 0.15f, 0.80f}, { 3, 8, 52, 5, 5, 12, 0.20f, 0.55f, 0.80f, 0.20f, 0.90f}, { 5, 4, 64, 6, 4, 14, 0.50f, 0.85f, 0.65f, 0.15f, 0.70f}},
	{{ 5, 8, 59, 5, 3, 13, 0.04f, 0.20f, 1.00f, 0.25f, 0.70f}, { 3, 16, 54, 4, 4, 12, 0.30f, 0.60f, 0.75f, 0.20f, 0.75f}, { 7, 4, 64, 5, 4, 13, 0.55f, 0.85f, 0.60f, 0.06f, 0.35f}},
	{{16, 1, 55, 7, 5, 9, 0.04f, 0.20f, 0.85f, 0.15f, 0.50f}, { 7, 1, 67, 6, 7, 9, 0.20f, 0.55f, 0.75f, 0.20f, 0.60f}, {12, 1, 79, 5, 6, 9, 0.50f, 0.85f, 0.60f, 0.15f, 0.45f}},
	{{16, 1, 50, 6, 5, 6, 0.04f, 0.20f, 1.00f, 0.06f, 0.35f}, {11, 2, 62, 6, 6, 5, 0.20f, 0.55f, 0.95f, 0.08f, 0.45f}, { 7, 3, 74, 5, 5, 5, 0.50f, 0.85f, 0.80f, 0.10f, 0.50f}},
	{{16, 1, 57, 3, 5, 9, 0.04f, 0.20f, 0.85f, 0.15f, 0.80f}, {16, 1, 64, 4, 6, 7, 0.15f, 0.50f, 0.75f, 0.15f, 0.90f}, {16, 1, 76, 6, 4, 22, 0.55f, 0.85f, 0.60f, 0.05f, 0.60f}},
	{{16, 1, 33, 1, 5, 28, 0.04f, 0.20f, 1.00f, 0.15f, 0.85f}, {16, 1, 45, 4, 6, 14, 0.25f, 0.60f, 0.75f, 0.10f, 0.70f}, { 5, 3, 57, 5, 4, 12, 0.60f, 0.90f, 0.50f, 0.15f, 0.60f}},
	{{16, 1, 45, 5, 5, 6, 0.00f, 0.00f, 1.00f, 0.25f, 0.95f}, {16, 1, 62, 4, 7, 14, 0.06f, 0.24f, 1.00f, 0.25f, 0.95f}, {16, 1, 62, 6, 6, 14, 0.12f, 0.34f, 1.00f, 0.25f, 0.95f}},
};
static const own_def OWN[8] = {
	{{{0}}, 0, 1, 0.45f, 0.15f, 0.60f},
	{{{0}}, 0, 1, 0.35f, 0.15f, 0.65f},
	{{{0}}, 0, 1, 0.40f, 0.30f, 0.45f},
	{{{0}}, 1, 1, 0.45f, 0.20f, 0.40f},
	{{{0}}, 0, 4, 0.40f, 0.25f, 0.25f},
	{{{99, 99, 0, 99, 99, 99, 10, 99, 99, 99, 0, 99, 99, 99, 10, 99}, {99, 99, 99, 15, 99, 99, 99, 30, 99, 99, 99, 15, 99, 99, 99, 30}, {99, 99, 99, 99, 99, 99, 99, 99, 99, 40, 99, 20, 0, 99, 99, 35}}, 0, 1, 0.40f, 0.20f, 0.30f},
	{{{99, 99, 99, 99, 35, 99, 10, 99, 0, 99, 99, 45, 99, 99, 20, 60}, {99, 99, 99, 30, 99, 50, 99, 99, 99, 99, 10, 99, 30, 99, 99, 99}, {0}}, 0, 1, 0.35f, 0.25f, 0.55f},
	/* the guitar: a muted line, and chops of two strings between the beats */
	{{{5, 99, 35, 60, 99, 45, 10, 99, 5, 99, 70, 25, 99, 50, 15, 80}, {99, 99, 20, 65, 99, 99, 5, 99, 99, 40, 99, 10, 99, 75, 30, 99}, {99, 99, 20, 65, 99, 99, 5, 99, 99, 40, 99, 10, 99, 75, 30, 99}}, 0, 1, 0.45f, 0.25f, 0.35f},
};
#define OWN0 5
enum { RELAY_ = 13, GUITAR_, ADDING_ };
#define OWN_N (vw.preset[0] == GUITAR_ ? 7 : vw.preset[0] - OWN0 - (vw.preset[0] > OFF_LINES))
static struct { uint8_t left, l; int note, vel, ms; float gap, wait; } run;
static void own_rolled(void)
{
	const own_def *d = &OWN[OWN_N];
	for (int l = 0; l < QD_LANES; l++)
		for (int s = 0; s < 16; s++) {
			if (ld(l)->span == 1)
				lp[l].tone[s] = ROOT;
			if (d->groove[l][0])
				lp[l].when[s] = d->groove[l][s] == 99 ? 2.0f : 0.01f * (float)d->groove[l][s];
		}
	lp[0].tone[0] = ROOT;
	run.left = 0;
	if (vw.preset[0] == GUITAR_)            /* its chops: the same two strings for half a bar, two tones apart */
		for (int s = 0; s < 16; s++) {
			lp[1].tone[s] = lp[1].tone[s & 8];
			lp[2].tone[s] = (int8_t)(lp[1].tone[s & 8] + 2);
		}
}
static void own_step(uint32_t k)
{
	const own_def *d = &OWN[OWN_N];
	for (int l = 0; l < QD_LANES; l++) {
		int s = turn(l, k);
		if (d->even) {                          /* spread evenly, as many as the line is dense */
			const int n = len_of(l), hits = 1 + (int)(dens(l) * (float)n * 0.9f);
			s = (int)(k % (uint32_t)n);
			for (int i = 0; i < n; i++)
				vw.lane[l].on[i] = vw.lane[l].level >= 0.02f && euclid((uint32_t)i, hits > n ? n : hits, n) ? 1 : 2;
			s = vw.lane[l].on[s] == 1 ? s : -1;
		}
		if (s < 0)
			continue;
		const int ms_ = (int)(step_ms() * (float)(ld(l)->div * ld(l)->gate) * (1.0f / 16.0f)), v = velocity(l, s == 0 ? 1.0f : 0.70f + 0.25f * lp[l].odd[s]);
		if (v < 5)
			continue;
		if (l == 0 && vw.preset[0] == GUITAR_ && k % 64u >= 60u)
			cast(14, 0, 200);               /* (a phrase's last notes) */
		on(l, vw.lane[l].note[s], v, ms_);
		if (d->hits > 1 && !run.left) {         /* the same note again, each time sooner */
			run.left = (uint8_t)(d->hits - 1 + (int)(3.0f * lp[l].odd[s]));
			run.l = (uint8_t)l;
			run.note = vw.lane[l].note[s];
			run.vel = v;
			run.gap = run.wait = step_ms() * (0.8f + 0.6f * lp[l].odd[(s + 3) % 7]);
		}
	}
}
static void own_tick(uint32_t inc)
{
	(void)inc;
	if (!run.left || (run.wait -= 1.0f) > 0.0f)
		return;
	run.left--;
	run.gap *= 0.80f;
	run.wait += run.gap < 30.0f ? 30.0f : run.gap;
	run.vel = run.vel * 9 / 10;
	on(run.l, run.note, run.vel, 40);
}
static void own_patch(float *c)
{
	const own_def *d = &OWN[OWN_N];
	c[CP_TONE] = clamp01(d->tone + d->more * f1s + 0.20f * (vw.lane[1].lfo - 0.5f));
	c[CP_LENGTH] = clamp01(d->len + 0.15f * (vw.lane[2].lfo - 0.5f));
	c[CP_PAN] = 0.5f + 0.18f * (vw.lane[0].lfo - 0.5f);
	if (ARP[vw.preset[0]].voice == GV_SEQ)
		gl_held(0, 0.05f, 0.8f, 0.6f, 2.0f, pace[0] > 0 ? 2 : 3);
}

/* ================================================================ 14: handed on
 * One tune of eight tones, handed from line to line. In each eighth one line has it, for two notes: it begins on the tone
 * the last line stopped at, an octave higher or two octaves lower, and stops on the next. Where the harbor's parts take
 * turns, that is one line a bar. When all eight have gone round, one of them may change, for all three.
 * F1: one line, two, three; then notes that hit twice. Glag's electric piano. */
static const lane_def RELAY[QD_LANES] = {
	{8, 1, 48, 7, 9, 14, 0.00f, 0.00f, 0.90f, 0.45f, 1.00f},
	{8, 1, 60, 7, 7, 14, 0.08f, 0.30f, 0.82f, 0.45f, 1.00f},
	{8, 1, 72, 7, 8, 14, 0.38f, 0.68f, 0.68f, 0.45f, 1.00f},
};
static void relay_rolled(void)
{
	for (int l = 1; l < QD_LANES; l++)
		for (int s = 0; s < QD_MAXSTEPS; s++) {
			lp[l].tone[s] = lp[0].tone[s];
			lp[l].when[s] = lp[0].when[s];
		}
}
static void relay_step(uint32_t k)
{
	const uint32_t e = k >> 1;
	const int n = len_of(0), s = (int)((e + (k & 1u)) % (uint32_t)n);
	const int lines = vw.lane[2].level > 0.05f ? 3 : vw.lane[1].level > 0.05f ? 2 : 1, l = (int)(e % (uint32_t)lines);
	if (s == 0 && !(k & 1u)) {
		drift(0);
		relay_rolled();
		notes_now();
	}
	for (int i = 0; i < QD_LANES; i++) {
		qd_lane_view *v = &vw.lane[i];
		v->pos = (uint8_t)s;
		v->starts += s == 0 && !(k & 1u);
		for (int j = 0; j < n; j++)
			v->on[j] = i < lines && lp[0].when[j] <= dens(i) + 0.15f ? 1 : 2;
	}
	const int v = velocity(l, (k & 1u) ? 0.72f + 0.20f * lp[0].odd[s] : 1.0f);
	if (lp[0].when[s] > dens(l) + 0.15f || v < 6)
		return;
	const int note = vw.lane[l].note[s];
	on(l, note, v, (int)(step_ms() * ((k & 1u) ? 1.7f : 0.9f)));
	if (lp[0].odd[s] > 1.0f - 0.35f * ramp01(f1s, 0.60f, 1.0f)) {
		lp[l].again_ms = (int)(step_ms() * 0.5f);
		lp[l].again_note = note;
		lp[l].again_vel = v * 5 / 8;
	}
}
static void relay_patch(float *c)
{
	gl_held(0, 0.012f, 0.5f, 0.75f, 1.5f, pace[0] > 0 || vw.x[2] > 0.35f ? 2 : 3);     /* (sped up, or under a texture, two notes ring at once) */
	c[CP_TONE] = clamp01(0.34f + 0.28f * f1s + 0.20f * (vw.lane[1].lfo - 0.5f));
	c[CP_LENGTH] = clamp01(0.36f - 0.14f * f1s + 0.15f * (vw.lane[0].lfo - 0.5f));
	c[CP_PAN] = 0.5f + 0.20f * (vw.lane[0].lfo - vw.lane[2].lfo);
}

/* ================================================================ 16: adding up
 * One figure of up to twelve tones. It begins as its first three; each time it has been played twice it takes in the next
 * one, up to four or, with F1 up, twelve, and then gives them back. So where it begins moves against the bar. The second
 * line plays the same figure half as fast, an octave up, and the third only marks where the first begins again. All start
 * over with the chord. Glag's piano. */
static const lane_def ADDING[QD_LANES] = {
	{12, 1, 57, 9, 5, 12, 0.00f, 0.00f, 0.85f, 1.00f, 1.00f},
	{12, 2, 69, 9, 4, 14, 0.10f, 0.35f, 0.70f, 1.00f, 1.00f},
	{12, 1, 81, 4, 7, 24, 0.40f, 0.70f, 0.60f, 1.00f, 1.00f},
};
static struct { uint8_t n, at, slow, twice, chord; int8_t by; } add_;
static void adding_rolled(void)
{
	/* (a figure that goes somewhere: no tone twice running) */
	for (int s = 1; s < 12; s++)
		if (lp[0].tone[s] == lp[0].tone[s - 1])
			lp[0].tone[s] = (int8_t)(lp[0].tone[s] + (lp[0].odd[s] < 0.5f && lp[0].tone[s] > 0 ? -1 : 1));
	for (int l = 1; l < QD_LANES; l++)
		for (int s = 0; s < QD_MAXSTEPS; s++)
			lp[l].tone[s] = l == 1 ? lp[0].tone[s] : (int8_t)(s % 4);
	add_.n = 3;
	add_.at = add_.slow = add_.twice = 0;
	add_.by = 1;
	add_.chord = 9;
}
static void adding_step(uint32_t k)
{
	const int most = guest.len[0] ? guest.len[0] : 4 + (int)(8.0f * f1s + 0.3f);
	if (add_.chord != vw.chord) {
		add_.chord = vw.chord;
		add_.at = add_.slow = add_.twice = 0;
	}
	if (guest.len[0])
		add_.n = guest.len[0];
	const int s = add_.at < add_.n ? add_.at : 0, marks = s == 0 && lp[2].odd[k / 8u % 16u] < 0.35f + 0.6f * f1s;
	for (int l = 0; l < QD_LANES; l++) {
		qd_lane_view *v = &vw.lane[l];
		v->pos = (uint8_t)(l == 1 ? add_.slow : s);
		v->starts += v->pos == 0 && (l != 1 || !(k & 1u));
		for (int j = 0; j < 12; j++)
			v->on[j] = v->level >= 0.02f && (l == 2 ? j == 0 : j < add_.n) ? 1 : 2;
	}
	const float thin = guest.thin * (0.75f + 0.25f * f1s) - 0.25f * sea.soft;
	if (s == 0 || lp[0].when[s] < thin)
		on(0, vw.lane[0].note[s], velocity(0, s == 0 ? 1.0f : 0.66f + 0.18f * lp[0].odd[s]), (int)(step_ms() * 0.8f));
	if (!(k & 1u)) {
		const int j = add_.slow < add_.n ? add_.slow : 0;
		if (vw.lane[1].level >= 0.02f && s != 0)
			on(1, vw.lane[1].note[j], velocity(1, j == 0 ? 1.0f : 0.75f), (int)(step_ms() * 1.8f));
		add_.slow = (uint8_t)(j + 1 < add_.n ? j + 1 : 0);
	}
	if (marks && vw.lane[2].level >= 0.02f)
		on(2, tone_note(81, lp[0].tone[0] < 0 ? 0 : lp[0].tone[0] % 5), velocity(2, 1.0f), (int)(step_ms() * 3.0f));
	add_.at = (uint8_t)(s + 1);
	if (add_.at < add_.n)
		return;
	add_.at = 0;
	if ((add_.twice ^= 1) || guest.len[0])
		return;
	add_.by = add_.n >= most ? -1 : add_.n <= 3 ? 1 : add_.by;
	add_.n = (uint8_t)(add_.n + add_.by);
}
static void adding_patch(float *c)
{
	c[CP_TONE] = clamp01(0.36f + 0.24f * f1s + 0.20f * (vw.lane[1].lfo - 0.5f));
	c[CP_LENGTH] = clamp01(0.34f - 0.12f * f1s + 0.15f * (vw.lane[0].lfo - 0.5f));
	c[CP_PAN] = 0.5f + 0.20f * (vw.lane[0].lfo - vw.lane[1].lfo);
}

/* ================================================================ 17: strums that fall
 * Between slow strums and bouncing, for the harbor that is both: a chord that is let fall like a ball. 1/2: Doom's strum and its
 * answer, and the last string of each goes on, struck again and again, each gap shorter. x1: the whole strum falls: each time it
 * lands it is two strings shorter, until one is left. x2: bouncing's three balls, each landing first as a strum of three.
 * F1 does what it does to the one that is nearer; Doom's high loop is there up to x1. Harp, plucked harder at each stop: at x4 it is a koto. */
static const lane_def FALLS[QD_LANES] = {
	{14, 1, 50, 8, 7, 8, 0.00f, 0.00f, 0.78f, 0, 0},
	{14, 1, 62, 8, 8, 8, 0.22f, 0.52f, 0.66f, 0, 0},
	{14, 1, 79, 5, 10, 8, 0.50f, 0.83f, 0.54f, 0.50f, 0.95f},
};
static struct {
	uint8_t live, how, all, n, i, landed, down, back;       /* how: at which stop it began, 1 to 3; the strings of its first strum, of this one, and the next */
	int8_t t, dir;
	int drops;
	float gap, roll, spent, wait, r, v;
} fall[QD_LANES];
static int between(void) { return vw.stop < 0 ? 1 : vw.stop == 0 ? 2 : 3; }
static void falls_rolled(void)
{
	for (int l = 0; l < QD_LANES; l++)
		fall[l].live = 0, fall[l].drops = 0;
}
static void let_fall(int l, int how)
{
	const int d = fall[l].drops++ % 14;
	const float w = vw.lane[l].lfo, odd = lp[l].odd[d], r = 0.72f + 0.13f * lp[l].when[d];
	if (d == 13)
		drift(l);
	fall[l].how = (uint8_t)how;
	fall[l].back = 0;
	fall[l].r = r;
	fall[l].v = 1.0f;
	if (how < 3) {
		const int most = l ? 5 : 8, strings = (l ? 3 : 5) + (int)(3.4f * w);
		fall[l].all = (uint8_t)(strings > most ? most : strings);
		fall[l].down = lp[l].odd[d % 8] < 0.33f ? !l : l;
		fall[l].gap = step_ms() * (float)(how == 1 ? 1 + (int)(1.5f * w) : 2 + (int)(2.5f * w));
		fall[l].roll = how == 1 ? step_ms() * (1.6f + 3.2f * w + 1.6f * (1.0f - f1s)) / (float)fall[l].all : 0.7f * fall[l].gap / (float)fall[l].all;
	} else {
		fall[l].t = l == 0 && d % 4 == 0 ? ROOT : lp[l].tone[d];
		fall[l].dir = fall[l].t == ROOT || odd < 0.45f ? 0 : odd < 0.75f ? 1 : -1;
		fall[l].back = guest.on == FAST(9) || (f1s > 0.55f && lp[l].odd[(d + 5) % 14] < 0.9f * (f1s - 0.45f));
		fall[l].all = fall[l].back ? 1 : 3;
		fall[l].down = 0;
		fall[l].r = fall[l].back ? 1.0f / r : r;
		fall[l].gap = fall[l].back ? 42.0f : step_ms() * (float)(2 + (int)(2.5f * w));
		fall[l].v = fall[l].back ? 0.35f : 1.0f;
		fall[l].roll = 0.18f * fall[l].gap;
	}
	fall[l].n = fall[l].all;
	fall[l].i = fall[l].landed = 0;
	fall[l].spent = fall[l].wait = 0.0f;
	fall[l].live = 1;
	vw.lane[l].starts++;
	for (int s = 0; s < 14; s++)
		vw.lane[l].on[s] = 2;
}
static void one_string(int l)
{
	const int how = fall[l].how, n = fall[l].n, i = fall[l].i, all = fall[l].all, last = i + 1 == n;
	const float x = n > 1 ? (float)i / (float)(n - 1) : 1.0f, up = fall[l].down ? 1.0f - x : x;
	int t, base, at;
	if (how < 3) {
		at = fall[l].down ? n - 1 - i : all - n + i;
		t = l ? at : at - 1;            /* (the root, then the chord from there up) */
		base = FALLS[l].base;
	} else {
		const int up_ = fall[l].dir * (fall[l].landed / 2);
		t = fall[l].t + up_;
		t = (t < 0 ? -t : t) - (n - 1 - i);
		t = t < 0 ? ROOT : t;
		base = BALLS[l].base;
		at = fall[l].landed ? fall[l].landed + 2 : i;
	}
	const int note = tone_note(base, t);
	vw.lane[l].pos = (uint8_t)at;
	vw.lane[l].note[at] = (uint8_t)note;
	vw.lane[l].on[at] = 1;
	on(l, note, velocity(l, fall[l].v * (n > 1 ? 0.68f + 0.32f * up : 1.0f)), (int)(last ? 0.6f * fall[l].gap : 4.0f * fall[l].roll));
	if (!last) {
		const float g = fall[l].roll * (how > 1 ? 1.0f : fall[l].down ? 0.75f + 0.5f * x : 1.30f - 0.60f * x);
		fall[l].wait += g;
		fall[l].spent += g;
		fall[l].i++;
		return;
	}
	/* it has landed. (1/2: the strum takes its own time, and its last string falls from there) */
	if (how == 1 && !fall[l].landed)
		cast(as_one(chr.now), 0, 300);
	fall[l].wait += fall[l].gap - (how == 1 ? 0.0f : fall[l].spent);
	fall[l].gap *= fall[l].r;
	fall[l].roll *= fall[l].r;
	fall[l].v *= fall[l].back ? 1.12f : 0.87f;
	fall[l].v = fall[l].v > 1.0f ? 1.0f : fall[l].v;
	fall[l].n = (uint8_t)(how == 2 && n > 3 ? n - 2 : 1);
	fall[l].i = 0;
	fall[l].spent = 0.0f;
	fall[l].landed++;
	if (fall[l].landed >= 11 || fall[l].gap < 34.0f || (fall[l].back && fall[l].gap > 4.0f * step_ms())) {
		fall[l].live = 0;
		cast(as_one(chr.now), 0, 200);
	}
}
static void falls_step(uint32_t k)
{
	const int how = between();
	for (int l = 0; l < QD_LANES; l++) {
		if (l == 2 && how < 3)
			break;
		const uint32_t every = how == 1 ? f1s < 0.25f ? 32u : f1s < 0.72f ? 16u : 8u : EVERY[l] * (f1s < 0.35f ? 2u : 1u);
		if (k % every == (how == 1 && l ? every / 2u : 0u) && vw.lane[l].level >= 0.02f)
			let_fall(l, how);
	}
	if (how == 3 || k % 3u)
		return;
	const int s = (int)(k / 3u % 5u);
	vw.lane[2].pos = (uint8_t)s;
	vw.lane[2].starts += s == 0;
	if (s == 0 && k)
		drift(2);
	for (int i = 0; i < 14; i++)
		vw.lane[2].on[i] = i > 4 ? 0 : lp[2].when[i] <= dens(2) && vw.lane[2].level >= 0.02f ? 1 : 2;
	if (vw.lane[2].on[s] == 1)
		on(2, tone_note(79, lp[2].tone[s]), velocity(2, 0.75f + 0.25f * lp[2].odd[s]), (int)(step_ms() * 1.5f));
}
static void falls_tick(uint32_t inc)
{
	(void)inc;
	for (int l = 0; l < QD_LANES; l++) {
		if (!fall[l].live)
			continue;
		if (fall[l].wait <= 0.0f)
			one_string(l);
		fall[l].wait -= 1.0f;
	}
}
static void falls_patch(float *c)
{
	const float u = 0.25f * (float)between();
	c[CP_TONE] = clamp01(0.28f + 0.02f * u + (0.30f + 0.05f * u) * f1s + 0.24f * (vw.lane[1].lfo - 0.5f));
	c[CP_LENGTH] = clamp01(0.45f - 0.05f * u - (0.25f - 0.03f * u) * f1s + 0.20f * u * (vw.lane[2].lfo - 0.5f));
	c[CP_PAN] = 0.5f + 0.23f * (vw.lane[0].lfo - 0.5f);
	gl_harp_nail(u);
}

#define OWN_OF(n, voice, level, chr, echo, verb) {voice, level, chr, echo, verb, OWN_LINES[n], own_rolled, own_step, own_tick, own_patch}
const preset_def ARP[QD_PRESETS] = {
	{GV_SEQ, 0.80f, 0.5f, 0.48f, 0.42f, LOOPS, loops_rolled, loops_step, 0, loops_patch},
	{GV_MARIMBA, 0.70f, 0.6f, 0.30f, 0.45f, PAIR, pair_rolled, pair_step, pair_tick, pair_patch},
	{GV_KOTO, 0.98f, 0.3f, 0.40f, 0.45f, BALLS, balls_rolled, balls_step, balls_tick, balls_patch},
	{GV_HARP, 0.74f, 0.5f, 0.42f, 0.55f, HANDS, hands_rolled, hands_step, hands_tick, hands_patch},
	{GV_KALIMBA, 1.0f, 0.5f, 0.28f, 0.40f, THUMBS, thumbs_rolled, thumbs_step, thumbs_tick, thumbs_patch},
	OWN_OF(0, GV_MBOX, 0.60f, 0.4f, 0.50f, 0.60f), OWN_OF(1, GV_UPRIGHT, 0.75f, 0.4f, 0.45f, 0.45f),
	{GV_SAX, 0.60f, 0.4f, 0.45f, 0.60f, TENOR, tenor_rolled, tenor_step, tenor_tick, tenor_patch},  /* (offworld.c) */
	OWN_OF(2, GV_TRUMPET, 0.70f, 0.35f, 0.40f, 0.60f),
	OWN_OF(3, GV_VIBES, 0.90f, 0.3f, 0.30f, 0.35f), OWN_OF(4, GV_PIZZ, 1.00f, 0.4f, 0.35f, 0.30f), OWN_OF(5, GV_ORGAN, 0.95f, 0.4f, 0.40f, 0.35f), OWN_OF(6, GV_BASS, 0.65f, 0.05f, 0.08f, 0.10f),
	{GV_EP, 0.62f, 0.6f, 0.40f, 0.35f, RELAY, relay_rolled, relay_step, 0, relay_patch},
	OWN_OF(7, GV_GUITAR, 0.88f, 0.4f, 0.25f, 0.25f),
	{GV_PIANO, 0.70f, 0.4f, 0.35f, 0.40f, ADDING, adding_rolled, adding_step, 0, adding_patch},
	{GV_HARP, 0.74f, 0.5f, 0.41f, 0.50f, FALLS, falls_rolled, falls_step, falls_tick, falls_patch},
};

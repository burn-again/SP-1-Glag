/* SPDX-License-Identifier: MIT
 * Quadrant 2, percussion. Five presets here, each three lines on one Glag channel, tuned to the chords
 * the arps play; the light drums' are in kits.c. F2 at the bottom is silence; then the lines come in one after another, and the
 * upper half makes them stranger. */
#include "qd_core.h"
#define F fs[1]
#define A 3                             /* its three lines' numbers */
#define B 4
#define C 5

/* ---- hits wait their turn, one every 2 ms, the first 2 ms after the arps' notes: setting several
 * up in one block would make it a long one ---- */
static struct { uint8_t l, what; gl_hit h; int ms; } queue[6];
static uint8_t waiting, cool;
enum { KIT, KNOCK, GONGS };
static void put_off(int l, int what, gl_hit h, int ms)
{
	if (h.vel < 0.05f || waiting >= 6 || !may(1))
		return;
	if (!waiting && !cool)
		cool = 2;
	queue[waiting].l = (uint8_t)l;
	queue[waiting].what = (uint8_t)what;
	queue[waiting].h = h;
	queue[waiting++].ms = ms;
}
static void play_next(void)
{
	if (cool)
		cool--;
	if (cool || !waiting)
		return;
	/* how loud each sound is made, so that the three lines of a preset sit together: the kit's
	 * lanes; wood, a log drum, a tabla, glass */
	static const float KG[11] = {0.60f, 1.10f, 1.0f, 2.0f, 1.6f, 1.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.9f}, PG[4] = {3.0f, 1.0f, 1.7f, 2.2f};
	gl_hit h = queue[0].h;
	h.vel *= guest.soft;
	const int l = queue[0].l, v = (int)(127.0f * clamp01(h.vel));
	if (queue[0].what == KIT) {
		h.vel *= KG[h.lane];
		gl_kit_hit(1, &h);
	} else if (queue[0].what == KNOCK)
		gl_perc_hit(1, h.note, h.vel * PG[h.lane], h.lane);
	else
		gl_gong_hit(1, h.lane, h.note, h.vel);
	shown(l, h.note, v, queue[0].ms);
	waiting--;
	for (int i = 0; i < waiting; i++)
		queue[i] = queue[i + 1];
	cool = 2;
}
/* a hit on Glag's kit; a knock on its struck wood, skin or glass */
static void hit(int l, int lane, int odd, int note, float vel, float tone, float len, float chr, int ms)
{
	put_off(l, KIT, (gl_hit){(uint8_t)lane, (uint8_t)(odd != 0), note, vel, clamp01(tone + sea.kit_tone), clamp01(len + sea.kit_len), clamp01(chr)}, ms);
}
static void knock(int l, int note, float vel, int material, int ms)
{
	put_off(l, KNOCK, (gl_hit){(uint8_t)material, 0, note, vel, 0, 0, 0}, ms);
}
/* a hit because it is the percussion's turn (home: the return, a kick on the root) */
void perc_lead(int home)
{
	if (F < 0.05f || (waiting && !home))
		return;
	const float v = F < 0.4f ? 0.5f + F : 0.9f;
	const int root = tone_note(40, ROOT);
	if (vw.preset[1] >= QD_HEAVY) {
		if (vw.preset[1] == QD_HEAVY && !home)
			return;                         /* (Bells and skins: the bars have that step) */
		light_drum(home || ri(3) ? 0 : 1, home ? root : root + 12, home ? 1.0f : v);
		return;
	}
	if (vw.preset[1] == 2)
		put_off(A, GONGS, (gl_hit){0, 0, root, v, 0, 0, 0}, 1500);
	else if (vw.preset[1] == 3)
		knock(A, root + 24, v, home ? 1 : 0, 60);
	else if (home || ri(3))
		hit(A, 0, 0, root, home ? 1.0f : v, 0.4f, home ? 0.5f : 0.3f, 0.3f, 120);
	else
		hit(B, 1, 0, tone_note(52, ROOT), v, 0.45f, 0.2f, 0.3f, 90);
}
/* one drum, for a glue or a visitor; and a gong for one, on the arps' channel */
void perc_drum(int lane, int note, float vel, float len)
{
	if (vw.preset[1] >= QD_HEAVY)
		light_drum(lane, note, vel);
	else if (vw.preset[1] != 2 && vw.preset[1] != 3)
		put_off(lane == 0 ? A : lane == 2 ? C : B, KIT, (gl_hit){(uint8_t)lane, 0, note, vel, 0.42f, len, 0.3f}, 90);
}
void perc_ring(int note, float vel, int ms)
{
	static uint8_t slot;
	slot ^= 1;
	gl_gong_hit(0, slot, note, vel);
	shown(slot, note, (int)(127.0f * clamp01(vel)), ms);
}
/* the bar before a pause: from its middle, toms down the chord, closer together and louder. In a glue, all of it */
void perc_roll(uint32_t k)
{
	const int s = (int)(k % 16u);
	if (F < 0.2f || vw.preset[1] == 2 || vw.preset[1] == 3 || s < (chr.glue ? 0 : 6) || (s < 10 && s % 2))
		return;
	if (vw.preset[1] >= QD_HEAVY) {
		light_drum(s % 4 == 3 ? 1 : 10, tone_note(45, (15 - s) / 2), F * (0.35f + 0.045f * (float)(s - 2)));
		return;
	}
	hit(B, s % 4 == 3 ? 1 : 10, 0, tone_note(45, (15 - s) / 2), F * (0.35f + 0.045f * (float)(s - 2)), 0.45f, 0.16f, 0.2f, 80);
}
/* ================================================================ 1: ratchets and zaps
 * A low thump on the chord's root. Over it bursts of three to eleven hits on a tuned string drum,
 * or on the snare's wires, each gap shorter than the last, some climbing or falling through the
 * chord. Then zaps: a synced saw sweeping down.
 * F2: the thump, the bursts, the zaps; then longer bursts, some of them slowing down instead, and
 * zaps that break up into a rungler's noise. */
static const lane_def RATCHET[QD_LANES] = {
	{16, 1, 40, 4, 5, 0, 0.04f, 0.10f, 1.00f, 0.16f, 0.40f},
	{11, 2, 50, 8, 6, 0, 0.14f, 0.42f, 0.90f, 0.30f, 0.75f},
	{ 7, 3, 38, 6, 7, 0, 0.42f, 0.72f, 0.75f, 0.35f, 0.80f},
};
static struct { uint8_t n, i, wires; int8_t dir; int tone; float gap, r, wait, v; } burst;
static void ratchet_rolled(void)
{
	for (int s = 0; s < 16; s++)
		lp[A].tone[s] = ROOT;
	burst.n = burst.i = 0;
	waiting = 0;
	gl_kit_map(-1.0f, 0.0f, 0);        /* (Glag's own kit again, after the fifth preset) */
}
static void ratchet_step(uint32_t k)
{
	int s = turn(A, k);
	if (s >= 0)
		hit(A, 0, 0, vw.lane[A].note[s], loud(A, s == 0 ? 1.0f : 0.62f + 0.25f * lp[A].odd[s]), 0.35f + 0.3f * F, 0.12f + 0.12f * vw.lane[A].lfo, 0.4f, 90);
	s = turn(B, k);
	if (s >= 0) {
		const float o = lp[B].odd[s], w = vw.lane[B].lfo, r = 0.84f - 0.12f * o;
		const int slows = F > 0.5f && lp[B].odd[(s + 3) % 11] < 1.1f * (F - 0.45f);
		burst.n = (uint8_t)(3 + (int)(3.0f * o + 5.0f * F * w));
		burst.r = slows ? 1.0f / r : r;
		float sum = 0.0f, g = 1.0f;
		for (int i = 0; i < burst.n; i++, g *= burst.r)
			sum += g;
		burst.gap = step_ms() * (1.0f + 2.0f * w + (o > 0.6f ? 1.0f : 0.0f)) / sum;
		burst.dir = o < 0.35f ? 0 : o < 0.7f ? 1 : -1;
		burst.wires = lp[B].odd[(s + 5) % 11] < 0.35f;
		burst.tone = lp[B].tone[s];
		burst.v = loud(B, s == 0 ? 1.0f : 0.8f);
		burst.wait = 0.0f;
		burst.i = 0;
	}
	s = turn(C, k);
	if (s >= 0) {
		const float w = vw.lane[C].lfo;
		const int breaks = lp[C].odd[s] < 1.3f * (F - 0.55f);
		cast(5, 1, 200);
		hit(C, 5, breaks, vw.lane[C].note[s], loud(C, s == 0 ? 1.0f : 0.75f), 0.35f + 0.35f * w, 0.04f + 0.22f * w * lp[C].odd[s], 0.15f + 0.75f * lp[C].odd[(s + 2) % 7], 140);
	}
}
static void ratchet_tick(uint32_t inc)
{
	(void)inc;
	play_next();
	if (burst.i >= burst.n)
		return;
	if (burst.wait <= 0.0f) {
		const int i = burst.i++, t = burst.tone + burst.dir * i;
		const float x = (float)i / (float)(burst.n - 1), v = burst.v * (burst.r < 1.0f ? 0.5f + 0.5f * x : 1.0f - 0.45f * x);
		hit(B, 1, !burst.wires, tone_note(ld(B)->base, t < 0 ? -t : t), v * (burst.wires ? 0.8f : 1.0f), 0.3f + 0.5f * vw.lane[B].lfo, burst.wires ? 0.0f : 0.10f, 0.25f * F, (int)(burst.gap * 0.8f));
		burst.wait += burst.gap;
		burst.gap *= burst.r;
		if (burst.gap < 24.0f)          /* (closer than that is a tone, not a ratchet) */
			burst.gap = 24.0f;
	}
	burst.wait -= 1.0f;
}
static void still(float *c) { c[CP_PAN] = 0.5f + 0.18f * (vw.lane[B].lfo - 0.5f); }

/* ================================================================ 2: tissue and clank
 * A struck pipe in seven eighths on chord tones, each step with its own metal. Tissue paper
 * stroked over a microphone, each stroke held for up to six sixteenths. A soft tuned skin every
 * dotted eighth, in five.
 * F2: the pipe, the paper, the skin; then a shaker between the strokes, and some of the pipe's
 * notes turned to one-bit pulses. */
static const lane_def METAL[QD_LANES] = {
	{ 7, 2, 48, 8, 6, 0, 0.04f, 0.10f, 0.78f, 0.35f, 0.80f},
	{16, 1, 60, 5, 4, 0, 0.14f, 0.42f, 1.00f, 0.20f, 0.50f},
	{ 5, 3, 43, 5, 9, 0, 0.42f, 0.75f, 0.85f, 0.45f, 0.90f},
};
static uint8_t stroke;                      /* sixteenths left of the one sounding */
static void metal_rolled(void)
{
	stroke = waiting = 0;
	gl_kit_map(-1.0f, 0.0f, 0);
}
static void metal_tick(uint32_t inc)
{
	(void)inc;
	play_next();
}
static void metal_step(uint32_t k)
{
	int s = turn(A, k);
	if (s >= 0) {
		const float o = lp[A].odd[s], w = vw.lane[A].lfo;
		const int bit = lp[A].odd[(s + 3) % 7] < 1.2f * (F - 0.6f);
		hit(A, 3, bit, vw.lane[A].note[s], loud(A, s == 0 ? 1.0f : 0.6f + 0.3f * o) * (bit ? 0.8f : 1.0f), 0.15f + 0.35f * w + 0.2f * F, s == 0 ? 0.45f : 0.05f + 0.3f * o * w, (float)(int)(4.0f * o) * 0.25f + 0.1f, 160);
	}
	if (stroke)
		stroke--;
	s = turn(B, k);
	if (s >= 0 && !stroke) {
		const float o = lp[B].odd[s], w = vw.lane[B].lfo;
		stroke = (uint8_t)(1 + (int)(5.99f * o * w));
		const float ms = step_ms() * (float)stroke * 0.85f;
		hit(B, 4, 0, vw.lane[B].note[s], loud(B, 0.7f + 0.3f * o), 0.15f + 0.6f * lp[B].when[s], (ms * 0.001f - 0.05f) * (1.0f / 1.5f), 0.1f + 0.7f * w, (int)ms);
	} else if (!stroke && lp[B].odd[k % 16u] < 1.1f * (F - 0.55f))
		hit(B, 4, 1, vw.lane[B].note[k % 16u], loud(B, k % 4u == 2u ? 0.8f : 0.5f), 0.4f, 0.04f, 0.5f, 60);
	s = turn(C, k);
	if (s >= 0)
		hit(C, 10, 0, vw.lane[C].note[s], loud(C, s == 0 ? 1.0f : 0.7f + 0.2f * lp[C].odd[s]), 0.3f, 0.1f + 0.3f * vw.lane[C].lfo, 0.0f, 150);
}

/* ================================================================ 3: sparse gongs
 * A low gong on the chord's root, at most once a bar in a loop of four, and a higher one at most
 * every dotted half in a loop of five: the pair repeats only every sixty bars. Now and then a
 * grace note a step above leads into the high one.
 * F2: the low gong, the high one; then rolls with soft mallets that swell into the low gong's
 * next strike. Its metal is one of four, from the roll. */
static const lane_def GONG[QD_LANES] = {
	{ 4, 16, 40, 4, 5, 0, 0.04f, 0.10f, 1.00f, 0.10f, 0.60f},
	{ 5, 12, 50, 6, 4, 0, 0.14f, 0.42f, 0.75f, 0.30f, 0.80f},
	{12,  1, 40, 1, 9, 0, 0.45f, 0.75f, 0.85f, 0, 0},
};
static struct { uint8_t n, i; float gap, wait; int note, grace; float v; } mallet;
static void gong_rolled(void)
{
	for (int s = 0; s < 4; s++)
		lp[A].tone[s] = ROOT;
	for (int s = 0; s < 12; s++)
		lp[C].tone[s] = ROOT;
	mallet.i = mallet.n = 0;
	mallet.grace = 0;
	waiting = 0;
}
static void gong(int l, int slot, int note, float vel, int ms)
{
	put_off(l, GONGS, (gl_hit){(uint8_t)slot, 0, note, vel, 0, 0, 0}, ms);
}
static void gong_step(uint32_t k)
{
	int s = turn(A, k);
	if (s >= 0)
		gong(A, 0, vw.lane[A].note[s], loud(A, s == 0 ? 1.0f : 0.75f), 1500);
	s = turn(B, k);
	if (s >= 0) {
		mallet.note = vw.lane[B].note[s];
		mallet.v = loud(B, 0.7f + 0.3f * lp[B].odd[s]);
		if (lp[B].odd[s] < 0.3f) {
			gong(B, 1, mallet.note + 2, mallet.v * 0.4f, 60);
			mallet.grace = 70;
		} else
			gong(B, 1, mallet.note, mallet.v, 1000);
	}
	/* eight sixteenths before a bar the low gong opens */
	if (k % 16u == 8u && vw.lane[C].level >= 0.02f && lp[A].when[(k / 16u + 1u) % 4u] <= dens(A) &&
	    lp[C].odd[k / 16u % 12u] < 0.35f + 0.5f * F) {
		mallet.n = 12;
		mallet.i = 0;
		mallet.gap = step_ms() * 1.12f;     /* (1.12 (1 - 0.9^12) / 0.1 = 8 sixteenths) */
		mallet.wait = 0.0f;
		vw.lane[C].starts++;
		for (int i = 0; i < 12; i++)
			vw.lane[C].on[i] = 2;
	}
}
static void gong_tick(uint32_t inc)
{
	(void)inc;
	play_next();
	if (mallet.grace && --mallet.grace == 0)
		gong(B, 1, mallet.note, mallet.v, 1000);
	if (mallet.i >= mallet.n)
		return;
	if (mallet.wait <= 0.0f) {
		const int i = mallet.i++;
		vw.lane[C].pos = (uint8_t)i;
		vw.lane[C].on[i] = 1;
		gong(C, 0, tone_note(ld(C)->base, ROOT), ld(C)->vel * vw.lane[C].level * (0.12f + 0.05f * (float)i), (int)(mallet.gap * 0.7f));
		mallet.wait += mallet.gap;
		mallet.gap *= 0.9f;
	}
	mallet.wait -= 1.0f;
}
static void gong_patch(float *c)
{
	c[CP_CHAR] = (float)(int)(4.0f * lp[A].odd[1]) * 0.25f + 0.1f;
	c[CP_TONE] = clamp01(0.25f + 0.35f * F + 0.2f * (vw.lane[B].lfo - 0.5f));
	c[CP_LENGTH] = 0.42f - 0.25f * F;
	c[CP_PAN] = 0.5f + 0.2f * (vw.lane[A].lfo - 0.5f);
}

/* ================================================================ 4: chaotic clicks
 * The rhythm is a number that keeps being turned into the next one, x = r x (1 - x), once a
 * sixteenth. Where it lands decides whether the wood clicks, how high and how hard. F2 is r: low
 * down the number alternates between two values, so a steady pulse; higher it takes four, then
 * eight; past two fifths it stops repeating at all, and near four fifths it falls for a while
 * into threes. A second number, every third sixteenth, plays a tabla; a glass rings where the
 * two come close. The rows show the last sixteen steps.
 * F2 also brings in the tabla and the glass, then pushes clicks off the grid and doubles some. */
static const lane_def CHAOS[QD_LANES] = {
	{16, 1, 60, 9, 5, 0, 0.04f, 0.10f, 0.95f, 0, 0},
	{16, 3, 48, 7, 4, 0, 0.14f, 0.42f, 0.95f, 0, 0},
	{16, 1, 64, 7, 7, 0, 0.42f, 0.72f, 0.60f, 0, 0},
};
static struct { float x[2]; int near, late[2], more, note[2]; float v[2]; } ch;
static void chaos_rolled(void)
{
	ch.x[0] = 0.2f + 0.6f * rf();
	ch.x[1] = 0.2f + 0.6f * rf();
	ch.near = ch.late[0] = ch.late[1] = ch.more = 0;
	waiting = 0;
	for (int l = A; l <= C; l++)
		for (int s = 0; s < 16; s++)
			lp[l].tone[s] = 0;
}
static float next(float x, float r)
{
	x = r * x * (1.0f - x);
	return x < 0.02f || x > 0.998f ? 0.37f : x;
}
/* a step on a row: the number as a height, lit when it plays */
static int put(int l, int s, float x, int plays)
{
	qd_lane_view *v = &vw.lane[l];
	lp[l].tone[s] = (int8_t)((float)ld(l)->span * x);
	v->note[s] = (uint8_t)tone_note(ld(l)->base, lp[l].tone[s]);
	v->pos = (uint8_t)s;
	v->starts += s == 0;
	v->on[s] = plays && v->level >= 0.02f ? 1 : 2;
	return v->on[s] == 1;
}
static void chaos_step(uint32_t k)
{
	const float r = 3.30f + 0.69f * F, wild = ramp01(F, 0.55f, 1.0f);
	const int s = (int)(k % 16u);
	float x = ch.x[0] = next(ch.x[0], r);
	if (put(A, s, x, x > 0.58f)) {
		ch.note[0] = vw.lane[A].note[s];
		ch.v[0] = loud(A, 0.25f + 0.75f * x);
		ch.late[0] = 1 + (int)(wild * 0.5f * step_ms() * (1.0f - x) * 2.0f);
		ch.more = x > 0.95f - 0.12f * wild && wild > 0.0f ? 1 + (int)(2.99f * wild * lp[A].odd[s]) : 0;
	}
	if (k % 3u == 0u) {
		const int t = (int)(k / 3u % 16u);
		const float y = ch.x[1] = next(ch.x[1], r - 0.04f);
		if (put(B, t, y, y > 0.5f)) {
			ch.note[1] = vw.lane[B].note[t];
			ch.v[1] = loud(B, 0.3f + 0.7f * y);
			ch.late[1] = 1 + (int)(wild * 0.5f * step_ms() * (1.0f - y) * 2.0f);
		}
	}
	const float d = x - ch.x[1];
	const int near = d < 0.07f && d > -0.07f;
	if (put(C, s, x, near && !ch.near))
		knock(C, vw.lane[C].note[s], loud(C, 0.9f), 3, 300);
	ch.near = near;
}
static void chaos_tick(uint32_t inc)
{
	(void)inc;
	play_next();
	if (ch.late[0] && --ch.late[0] == 0) {
		knock(A, ch.note[0], ch.v[0], 0, 40);
		if (ch.more) {
			ch.more--;
			ch.v[0] *= 0.75f;
			ch.late[0] = 28 + (int)(30.0f * ch.x[0]);
		}
	}
	if (ch.late[1] && --ch.late[1] == 0)
		knock(B, ch.note[1], ch.v[1], 2, 120);
}
static void chaos_patch(float *c)
{
	c[CP_TONE] = 0.5f;
	c[CP_LENGTH] = clamp01(0.30f + 0.3f * vw.lane[B].lfo - 0.15f * F);
	c[CP_PAN] = 0.5f + 0.3f * (vw.lane[A].lfo - 0.5f);
}

/* ================================================================ 5: the rotating kit
 * Kick, snare with its ghosts, hats. For a bar now and then the three trade places: the
 * kick's rhythm on the snare, the snare's on the hat, the hat's on the kick, or the other way round.
 * The hats and the ghosts may run in loops of their own (char.c). F1 and F3 also move the whole kit about
 * Glag's map of four.
 * F2: the kick, the hats, the snare; then the ghosts, more of everything, and the turned bars. */
static const lane_def KITS[QD_LANES] = {
	{16, 1, 40, 1, 5, 0, 0.04f, 0.10f, 1.00f, 0.15f, 0.80f},
	{16, 1, 52, 1, 6, 0, 0.18f, 0.40f, 0.95f, 0.10f, 0.85f},
	{16, 1, 60, 1, 4, 0, 0.08f, 0.30f, 0.80f, 0.25f, 0.85f},
};
/* how full the bar must be before each step plays: 99 hardly ever. The snare's own two, then its ghosts */
static const uint8_t GROOVE[3][16] = {
	{0, 99, 99, 60, 99, 99, 42, 99, 50, 99, 20, 99, 99, 70, 85, 99}, {99, 90, 60, 99, 0, 99, 88, 35, 99, 50, 99, 80, 0, 99, 72, 45}, {0, 70, 0, 60, 10, 80, 0, 55, 0, 70, 0, 60, 10, 75, 0, 50}};
static struct { uint8_t turned, wait; float x, y; } kit;
static void kit_weights(int l, int s) { lp[l].when[s] = 0.01f * (float)GROOVE[l - A][s] + (GROOVE[l - A][s] ? 0.22f * (rf() - 0.5f) : 0.0f); }
static void kit_rolled(void)
{
	for (int l = A; l <= C; l++)
		for (int s = 0; s < 16; s++)
			lp[l].tone[s] = ROOT;
	kit.turned = kit.wait = 0;
	waiting = 0;
	for (int l = A; l <= C; l++)
		for (int s = 0; s < 16; s++)
			kit_weights(l, s);
}
/* one of the three, on whichever drum this bar gives it */
static void drum(int l, int s, int ghost)
{
	static const uint8_t LANE[3] = {0, 1, 2};
	const int w = l - A, i = (w + kit.turned) % 3;
	const float o = lp[l].odd[s], f = vw.lane[l].lfo;
	const float v = loud(l, ghost ? 0.30f + 0.2f * o : w == 2 ? (s % 4 == 2 ? 0.85f : 0.55f + 0.25f * o) : s % 8 == 0 || w == 1 ? 1.0f : 0.72f + 0.15f * o);
	const int note = tone_note(ld(l)->base, ROOT);
	if (i == 0)                             /* the kick: under the hats' rhythm, softer */
		hit(l, LANE[0], 0, tone_note(40, ROOT), v * (w == 2 ? 0.62f : 1.0f), 0.38f, w == 2 ? 0.12f : 0.34f, 0.3f, 120);
	else if (i == 1)
		hit(l, ghost || w == 2 ? 7 : LANE[1], 0, note, v, 0.42f + 0.15f * f, 0.22f, 0.3f, 90);
	else
		hit(l, LANE[2], 0, note, v, 0.45f + 0.25f * f, o > 0.82f && s % 4 == 2 ? 0.55f : 0.10f + 0.12f * f, 0.4f, 50);
}
static void kit_step_(uint32_t k)
{
	const int s = (int)(k % 16u);
	if (s == 0) {
		const int bar = (int)(k / 16u % 4u), l = A + ri(3), t = 1 + ri(15);
		kit_weights(l, t);              /* (one step leans another way) */
		const float r = rf();
		kit.turned = guest.on == FAST(4) ? (uint8_t)(k / 16u % 3u) : F >= 0.55f && (bar == 3 || (F > 0.85f && bar == 1)) ? (r < 0.5f ? 1 : 2) : 0;
	}
	const int even = char_euclid();
	for (int l = A; l <= C; l++) {
		qd_lane_view *v = &vw.lane[l];
		const float most = v->level >= 0.02f ? dens(l) : -1.0f;
		const int n = len_of(l), t = (int)(k % (uint32_t)n), own = l == B && GROOVE[1][s] == 0;
		/* spread evenly, as many as the line is dense: the kick a little under half of that */
		const int hits = (int)((l == A ? 0.45f : 1.0f) * most * (float)n + 0.5f);
		v->pos = (uint8_t)t;
		v->starts += t == 0;
		for (int i = 0; i < n; i++)
			v->on[i] = most >= 0.0f && (even ? euclid((uint32_t)i, hits < 1 ? 1 : hits, n) : l == B && n < 16 && GROOVE[1][i] == 0 ? 0 : lp[l].when[i] <= most) ? 1 : 2;
		const int go = own ? most >= 0.0f : v->on[t] == 1;
		if (go) {
			drum(l, own ? s : t, l == B && !own);
			if (l == B && !own && s >= 12)
				cast(4, 1, 150);
		}
	}
	if (s % 4 == 3 && F > 0.02f)
		kit.wait = 24;                  /* the map, once the hits are out, a little each ms */
}
static void kit_tick_(uint32_t inc)
{
	(void)inc;
	play_next();
	if (kit.wait == 16) {
		kit.x = clamp01(vw.x[0] + 0.3f * (vw.lane[A].lfo - 0.5f));
		kit.y = clamp01(vw.x[2] + 0.3f * (vw.lane[C].lfo - 0.5f));
	}
	if (kit.wait && kit.wait-- <= 16)
		gl_kit_map(kit.x, kit.y, kit.wait);
}

#define KIT_OF(n, level, echo, verb) {GV_MARIMBA, level, 0.5f, echo, verb, KIT_LINES[n], light_rolled, light_step, light_tick, light_patch}
const preset_def PERC[QD_PRESETS] = {
	{GV_KIT, 0.80f, 0.5f, 0.30f, 0.26f, RATCHET, ratchet_rolled, ratchet_step, ratchet_tick, still},
	{GV_KIT, 0.88f, 0.5f, 0.28f, 0.42f, METAL, metal_rolled, metal_step, metal_tick, still},
	{GV_GONG, 0.72f, 0.1f, 0.16f, 0.50f, GONG, gong_rolled, gong_step, gong_tick, gong_patch},
	{GV_PERC, 0.80f, 0.1f, 0.45f, 0.36f, CHAOS, chaos_rolled, chaos_step, chaos_tick, chaos_patch},
	{GV_KIT, 0.88f, 0.5f, 0.18f, 0.24f, KITS, kit_rolled, kit_step_, kit_tick_, still},
	/* the light ones (kits.c; their own channel of Glag's is silent): bells and skins, a rungler, shaped noise, an automaton,
	 * hands on skins, a clean machine; then the harbors without drums, 0000 0001 0010 0011 1000 1001 1010 1011 */
	KIT_OF(0, 0.90f, 0.2f, 0.3f), KIT_OF(1, 0.80f, 0.2f, 0.3f), KIT_OF(2, 0.80f, 0.2f, 0.3f), KIT_OF(3, 0.90f, 0.2f, 0.3f),
	KIT_OF(4, 0.72f, 0.2f, 0.3f), KIT_OF(5, 0.80f, 0.2f, 0.3f), KIT_OF(6, 0.95f, 0.2f, 0.3f), KIT_OF(7, 0.55f, 0.2f, 0.3f),
	KIT_OF(8, 0.90f, 0.2f, 0.3f), KIT_OF(9, 0.42f, 0.2f, 0.3f), KIT_OF(10, 0.98f, 0.2f, 0.3f), KIT_OF(11, 0.85f, 0.2f, 0.3f),
	KIT_OF(12, 0.90f, 0.2f, 0.3f), KIT_OF(13, 0.85f, 0.2f, 0.3f),
};

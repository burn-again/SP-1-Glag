/* SPDX-License-Identifier: MIT
 * The panel: every gesture on the sliders and buttons (HARBORS.md, 4 to 6 and 10). All it is given is time,
 * the four sliders and which buttons are down; the page, the checks and the firmware all go through here.
 *
 * There are two sets of sliders. The real ones are where the hands left them; the sound follows the virtual
 * ones, which this file moves: with the hands, to a saved place and back, or round a recorded mix.
 *
 *   T tapped              the virtual sliders glide to its place over two bars; tapped again, back
 *   T held 1.5 s          they are saved there
 *   PLAY held, T's        each T starts a glide and is recorded; PLAY let go: the moves loop, a mix
 *   PLAY tapped           start, stop          PLAY held 0.6 s, no T: the last mix off or on
 *   RWD, FFWD tapped      time a stop slower, faster (rocker.c)   held: the record drags; a build, and let go, the drop
 *   "••" + RWD, FFWD      the key a fifth down, up
 *   "••" + T, held        the echo repeats, the tape stops, the echo runs backwards, the reverb freezes
 *   "••" + PLAY           new lines
 *   "••" tapped twice     the other side of the harbor (side.c). T1 to T4 save the side with the place
 *   T1 + T2, T3 + T4      the load, average and worst (on the SP-1)
 * The real sliders can't be read on the SP-1 while a T or PLAY is down: here they hold still then. */
#include "qd_core.h"

#define TS 15u
#define DT 4u                           /* ms between looks */
#define TAP 400u
#define ROCK 350u
#define SAVE 1500u
#define HANDS (-1)
#define POINT (-2)                      /* a glide that began on the way somewhere else */
#define MOVES 32
#define LONGEST 256u                    /* beats: 64 bars */

static struct {
	uint32_t now, b;                /* ms; the buttons at the last look */
	float real[4], ref[4], place[4][4];
	/* the path: with the hands, at a place, on the way, or round the mix */
	int8_t to, from_k;              /* a place, HANDS or POINT */
	uint8_t mix;
	float from[4], u;               /* how far along the glide, 0..1; at 1 it is there */
	float off[4], join;             /* a mix joined from elsewhere: the difference, let go of as join runs from 1 to 0 */
	uint8_t mine;                   /* the sliders a hand has taken back */
	float own[4], catch_[4];        /* where each was then, and how far it has caught up */
	/* the T under a finger */
	int8_t key, last;               /* last: the T last pressed under PLAY */
	uint8_t dead, saved;            /* this press can no longer be a tap; which light flashes for a save */
	uint32_t t0, saved_at;
	uint32_t play0;
	uint8_t play_used, play_began, play_down;
	uint32_t rock0;
	uint8_t rock;                   /* the rocker's side held, 1 RWD, 2 FFWD; past ROCK it is doing something: + 4 */
	/* the mix, and the one being made; in beats from its first press */
	struct mix_ { uint16_t at[MOVES], len; uint8_t place[MOVES], n; } loop, rec;
	uint32_t rec0, mix0;            /* the sixteenth each began on */
	uint8_t recording;
	uint8_t entries;
	uint32_t flash;                 /* when a harbor was entered */
	uint32_t tapped;                /* the rocker, or 0 */
	/* the side wanted now, the hands' own, and each saved place's; the one the mix last headed to */
	uint8_t side, hand_side, place_side[4], mix_to;
	uint32_t fn0, fn1, flip;        /* "••": when it went down, when it was last tapped, and tapped twice */
	uint8_t fn_used;
} P;

static float smooth(float x) { return x * x * (3.0f - 2.0f * x); }
/* beats since sixteenth t */
static float beats(uint32_t t) { return ((float)(int32_t)(tick - 1u - t) + (float)(clock_ph >> 8) * (1.0f / 16777216.0f)) * 0.25f; }

int panel_side(void) { return P.side; }
static void side_of(int k) { P.side = k < 0 ? P.hand_side : P.place_side[k & 3]; }
/* ---- where the virtual sliders are ---- */
static float aim(int k, int i) { return k == HANDS ? P.real[i] : P.place[k & 3][i]; }
/* the mix's move under way: from which place to which, how far along, and in how many beats */
static float the_move(int *from, int *to, float *len)
{
	const struct mix_ *m = &P.loop;
	const float at = beats(P.mix0);
	int k = m->n - 1;
	while (k > 0 && (float)m->at[k] > at)
		k--;
	const float a = m->at[k], z = k + 1 < m->n ? m->at[k + 1] : m->len;
	*from = m->place[k];
	*to = m->place[(k + 1) % m->n];
	*len = z - a;
	return clamp01((at - a) / (z - a));
}
static float round_the_mix(int i)
{
	int a, b;
	float len;
	const float u = the_move(&a, &b, &len), x = P.place[a][i];
	return x + (P.place[b][i] - x) * smooth(u);
}
static float path(int i)
{
	if (P.mix)
		return clamp01(round_the_mix(i) + P.off[i] * smooth(P.join));
	return P.from[i] + (aim(P.to, i) - P.from[i]) * smooth(P.u);
}
static void leave_from(void)            /* a new path begins here, and the hands' sliders are let go */
{
	for (int i = 0; i < 4; i++) {
		P.from[i] = vw.v[i];
		P.ref[i] = P.real[i];
	}
	P.mine = 0;
}
static void glide_to(int k)
{
	leave_from();
	P.from_k = (int8_t)(P.mix || P.u < 1.0f ? POINT : P.to);
	P.to = (int8_t)k;
	P.u = 0.0f;
	P.mix = 0;
	side_of(k);
}
/* back the way it came, in as long as it took to get here (from part way to somewhere else: to the hands).
 * The path is the one through this very point, so that nothing jumps */
static void turn_round(void)
{
	const int8_t back = P.from_k == POINT ? HANDS : P.from_k;
	const float u = 1.0f - P.u, s = smooth(u);
	for (int i = 0; i < 4; i++) {
		const float v = path(i);
		P.from[i] = s < 0.98f ? (v - aim(back, i) * s) / (1.0f - s) : v;
	}
	P.from_k = P.to;
	P.to = back;
	P.u = u;
	side_of(back);
}
static void tap(int k)
{
	if (P.mix)
		glide_to(k);
	else if (P.u < 1.0f && (P.to == k || P.from_k == k))
		turn_round();
	else
		glide_to(P.to == k ? HANDS : k);
}
static void move_sliders(void)
{
	const float beat = vw.bpm * gl_speed * ((float)DT / 60000.0f);
	if (P.u < 1.0f) {
		P.u += beat * 0.125f;           /* two bars */
		if (P.u >= 1.0f)
			P.u = 1.0f;
	}
	if (P.join > 0.0f)
		P.join = clamp01(P.join - beat * 0.25f);
	if (P.mix)
		while (beats(P.mix0) >= (float)P.loop.len)
			P.mix0 += 4u * P.loop.len;
	if (P.mix) {                            /* (the side goes over as the mix sets out for a place) */
		int from, to;
		float len;
		the_move(&from, &to, &len);
		if (to != P.mix_to)
			side_of(to);
		P.mix_to = (uint8_t)to;
	}
	const int hands = !P.mix && P.to == HANDS && P.u >= 1.0f;
	for (int i = 0; i < 4; i++) {
		const uint8_t bit = (uint8_t)(1u << i);
		const float d = P.real[i] - P.ref[i];
		if (!hands && !(P.mine & bit) && (d > 0.04f || d < -0.04f)) {
			P.mine |= bit;
			P.own[i] = vw.v[i];
			P.catch_[i] = 0.0f;
		}
		if (P.mine & bit) {
			P.catch_[i] = clamp01(P.catch_[i] + beat);
			vw.v[i] = P.own[i] + (P.real[i] - P.own[i]) * smooth(P.catch_[i]);
		} else
			vw.v[i] = path(i);
	}
	if (P.mine == TS && !P.mix && P.catch_[0] * P.catch_[1] * P.catch_[2] * P.catch_[3] >= 1.0f) {
		P.to = HANDS;                   /* all four are the hands' again */
		P.hand_side = P.side;
		P.u = 1.0f;
		P.mine = 0;
	}
}

/* where the sliders are headed: a glide's end; in a mix, just where they are */
void panel_aim(float v[4])
{
	for (int i = 0; i < 4; i++)
		v[i] = P.mix ? vw.v[i] : (P.mine >> i) & 1 ? P.real[i] : aim(P.to, i);
}

/* ---- mixes ---- */
static void mix_on(uint32_t from)
{
	leave_from();
	P.mix0 = from;
	P.mix = 1;
	P.mix_to = QD_NONE;
	P.u = 1.0f;
	P.join = 0.0f;
	while (beats(P.mix0) >= (float)P.loop.len)
		P.mix0 += 4u * P.loop.len;
	for (int i = 0; i < 4; i++)
		P.off[i] = vw.v[i] - path(i);
	P.join = 1.0f;
}
static uint32_t nearest(uint32_t every)         /* the sixteenth of the nearest beat (4) or bar (16) */
{
	if (every == 4u)
		return (tick - 1u + 2u) / 4u * 4u;
	/* (a drop moves the bar lines, and always onto a beat) */
	const uint32_t into = (vw.step - 1u) % 16u, bar = tick - 1u - into;
	return into >= 8u ? bar + 16u : bar;
}
static void record(int k)
{
	struct mix_ *m = &P.rec;
	const uint32_t t = nearest(4u);
	if (!P.recording) {
		P.recording = 1;
		m->n = 0;
		P.rec0 = t;
	}
	const uint32_t at = (t - P.rec0) / 4u;
	if (at >= LONGEST)
		return;
	if (m->n && m->at[m->n - 1] == at)
		m->n--;                         /* (two in one beat: the later) */
	if (m->n < MOVES) {
		m->at[m->n] = (uint16_t)at;
		m->place[m->n++] = (uint8_t)k;
	}
}
static void record_end(void)
{
	struct mix_ *m = &P.rec;
	P.recording = 0;
	if (m->n < 2)
		return;
	uint32_t end = nearest(16u);
	while ((int32_t)(end - P.rec0) <= 4 * (int32_t)m->at[m->n - 1])
		end += 16u;
	const uint32_t len = (end - P.rec0) / 4u;
	m->len = (uint16_t)(len > LONGEST ? LONGEST : len);
	P.loop = *m;
	mix_on(P.rec0);
}

/* ---- the buttons ---- */
static int one_t(uint32_t b)            /* which T, if exactly one is down, else -1 */
{
	switch (b & TS) {
	case 1: return 0;
	case 2: return 1;
	case 4: return 2;
	case 8: return 3;
	default: return -1;
	}
}
static void the_ts(uint32_t b, uint32_t dn)
{
	const int k = one_t(b);
	if (!(b & TS)) {
		if (P.key >= 0 && !P.dead && P.now - P.t0 < TAP)
			tap(P.key);
		P.key = -1;
		P.dead = 0;
		return;
	}
	if (P.key < 0) {
		P.key = (int8_t)(k < 0 ? 0 : k);
		P.dead = (uint8_t)(k < 0);
		P.t0 = P.now;
	}
	if (k != P.key || (b & (QB_PLAY | QB_FN)) || (dn & QB_PLAY))
		P.dead = 1;                     /* (two at once, or with another button: not a tap, not a save) */
	if (!P.dead && P.now - P.t0 >= SAVE) {
		for (int i = 0; i < 4; i++)
			P.place[P.key][i] = vw.v[i];
		P.place_side[P.key] = P.side;
		P.saved = (uint8_t)(1 + P.key);
		P.saved_at = P.now;
		P.dead = 1;
	}
}
static void play(uint32_t b, uint32_t dn)
{
	if (dn & QB_PLAY) {
		if (b & QB_FN) {
			qd_seed(vw.seed * 1664525u + 1013904223u + P.now);
			return;
		}
		P.play_down = 1;
		P.play0 = P.now;
		P.play_used = 0;
		P.play_began = !vw.playing;
		P.last = -1;
		if (!vw.playing)
			qd_play(1);
	}
	if (!P.play_down)
		return;
	if (b & QB_PLAY) {
		const int k = one_t(b);
		if (k >= 0 && k != P.last) {
			P.play_used = 1;
			P.last = (int8_t)k;
			glide_to(k);
			record(k);
		} else if (!(b & TS))
			P.last = -1;
		if (P.recording && beats(P.rec0) < (float)LONGEST)
			return;
		if (!P.recording)
			return;
	}
	P.play_down = 0;
	const uint32_t held = P.now - P.play0;
	if (P.play_used)
		record_end();
	else if (held < ROCK) {
		if (!P.play_began)
			qd_play(0);
	} else if (held >= 600u) {
		if (P.mix)
			glide_to(HANDS);
		else
			mix_on(nearest(16u));
	}
}
static void rocker(uint32_t b, uint32_t dn)
{
	const uint8_t way = b & QB_RWD ? 1 : b & QB_FFWD ? 2 : 0;
	if ((b & QB_FN) && (dn & (QB_RWD | QB_FFWD))) {
		if (side.on)
			side.fifth = (uint8_t)((side.fifth + (dn & QB_FFWD ? 7 : 5)) % 12);
		else
			sea_fifth(dn & QB_FFWD ? 7 : 5);
		P.rock = 8;                     /* (nothing more from this press) */
		return;
	}
	if (way && !P.rock && (dn & (QB_RWD | QB_FFWD))) {
		P.rock = way;
		P.rock0 = P.now;
	} else if (!way) {
		if (P.rock == 1 || P.rock == 2)
			time_tap(P.rock == 2 ? 1 : -1), P.tapped = P.now | 1u;
		else if (P.rock == 5) {
			gl_slow(0);
			ds_slow(0);
		} else if (P.rock == 6)
			sea_build(0);
		P.rock = 0;
	} else if ((P.rock == 1 || P.rock == 2) && P.now - P.rock0 >= ROCK) {
		P.rock = (uint8_t)(P.rock + 4);
		if (P.rock == 5) {
			gl_slow(1);
			ds_slow(1);
		} else
			sea_build(1);
	}
}

/* "••" alone: tapped twice, the other side */
void qd_flip(void)
{
	P.side ^= 1u;
	if (!P.mix && P.to == HANDS)
		P.hand_side = P.side;
	P.flip = P.now | 1u;
}
static void other_side(uint32_t b, uint32_t dn)
{
	if (dn & QB_FN) {
		P.fn0 = P.now;
		P.fn_used = 0;
	}
	if (b & QB_FN)
		P.fn_used |= (uint8_t)((b & ~(uint32_t)QB_FN) != 0u);
	else if (P.fn0) {
		if (P.fn_used || P.now - P.fn0 >= TAP)
			P.fn1 = 0;
		else if (P.fn1 && P.now - P.fn1 < 2u * TAP) {
			P.fn1 = 0;
			qd_flip();
		} else
			P.fn1 = P.now;
		P.fn0 = 0;
	}
}

/* ---- the lights: 0..3 above T1 to T4, 4..7 on the side from the "••" end ---- */
static void lights(void)
{
	const float beat = beats(0u), in = beat - (float)(int)beat;     /* into the beat, 0..1 */
	const int k = P.mix ? P.loop.place[0] : P.to;
	int going = -1;
	float near_ = 0.0f;
	if (P.mix) {                            /* where the mix is headed */
		int from;
		float len;
		near_ = the_move(&from, &going, &len);
	} else if (k >= 0 && P.u < 1.0f) {
		going = k;
		near_ = P.u;
	}
	static uint32_t ph;
	ph += (uint32_t)((1.0f + 5.0f * near_) * 85899346.0f);          /* 1 to 6 a second, at 50 looks a second */
	const float wave = ph < 0x80000000u ? 1.0f : 0.12f;
	for (int i = 0; i < 4; i++) {
		float y = 0.10f;
		if (going == i)
			y = 0.15f + 0.85f * wave;
		else if (going < 0 && k == i)
			y = 1.0f;
		if (P.key == i && !P.dead && P.now - P.t0 >= TAP)
			y = (float)(P.now - P.t0) / (float)SAVE;
		if (P.saved == 1 + i) {
			const uint32_t t = P.now - P.saved_at;
			y = t / 80u & 1u ? 0.0f : 1.0f;
			if (t >= 480u)
				P.saved = 0;
		}
		vw.led[i] = (uint8_t)(255.0f * clamp01(y));
	}
	if (P.entries != vw.entries) {
		P.entries = vw.entries;
		P.flash = P.now;
	}
	if (vw.entries && P.now - P.flash < 200u)
		for (int i = 0; i < 4; i++)
			vw.led[i] = 255;
	if (P.flip && P.now - P.flip < 1000u)   /* T1 and T2 for side A, T3 and T4 for side B */
		for (int i = 0; i < 4; i++)
			vw.led[i] = i / 2 == P.side ? 255 : 0;
	for (int i = 0; i < 4; i++) {
		float y = vw.v[i];
		y = y * (0.25f + 0.75f * y) * (vw.playing && in < 0.2f ? 0.35f : 1.0f);
		if (P.recording)
			y = 1.0f - 0.9f * in;
		if (P.tapped && P.now - P.tapped < 1000u)       /* the stop: one light the drone, all four the rush */
			y = vw.stop_to == 3 ? (float)(P.now / 125u & 1u) : 1.0f + 0.6f * (float)(vw.stop_to + 3) - (float)i;    /* (x8: all four, blinking) */
		vw.led[4 + i] = (uint8_t)(255.0f * clamp01(y));
	}
	if (!vw.playing)
		for (int i = 0; i < 8; i++)
			vw.led[i] >>= 2;
}

/* ---- */
static uint32_t down_now;
void qd_buttons(uint32_t down) { down_now = down; }
void panel_ms(void)
{
	if (++P.now % DT)
		return;
	const uint32_t b = down_now, dn = b & ~P.b;
	P.b = b;
	if (!(b & (TS | QB_PLAY)))
		for (int i = 0; i < 4; i++)
			P.real[i] = vw.real[i];
	the_ts(b, dn);
	play(b, dn);
	rocker(b, dn);
	other_side(b, dn);
	const int k = one_t(b);
	sea.punch = (uint8_t)((b & QB_FN) && !(b & QB_PLAY) && k >= 0 ? 1 + k : 0);
	vw.ask = (uint8_t)(b & (QB_FN | QB_PLAY) ? 0 : (b & TS) == 3u ? 1 : (b & TS) == 12u ? 2 : 0);
	move_sliders();
	vw.path = (uint8_t)(P.mix ? QP_MIX : P.u < 1.0f ? QP_GLIDE : P.to == HANDS ? QP_HANDS : QP_PLACE);
	vw.place = (uint8_t)(P.to < 0 ? QD_NONE : P.to);
	vw.mine = P.mine;
	vw.moves = P.recording ? P.rec.n : P.loop.n;
	vw.recording = P.recording;
	vw.flipped = P.side;
	if (P.now % 20u == 0u)
		lights();
}
/* as at power-on: the sliders where they are, and what T1 to T4 and the mix begin as */
void panel_init(void)
{
	static const struct mix_ FIRST = {{0, 32, 64, 96}, 128, {0, 1, 3, 2}, 4};
	static const uint8_t AT[4] = {0x2, 0x6, 0x3, 0xE};      /* Off-world, Dub, Doom, City pop */
	for (int k = 0; k < 4; k++)
		for (int i = 0; i < 4; i++)
			P.place[k][i] = AT[k] & (8 >> i) ? 1.0f : 0.0f;
	P.loop = FIRST;
	P.now = P.b = down_now = 0;
	P.rock = P.saved = P.play_down = P.recording = 0;
	P.tapped = 0;
	for (int k = 0; k < 4; k++)
		P.place_side[k] = 0;
	panel_start();
}
void panel_start(void)
{
	for (int i = 0; i < 4; i++)
		P.real[i] = P.ref[i] = P.from[i] = vw.v[i] = vw.real[i];
	P.to = P.from_k = HANDS;
	P.u = 1.0f;
	P.join = 0.0f;
	P.mix = P.mine = P.dead = 0;
	P.key = P.last = -1;
	P.side = P.hand_side = P.fn_used = 0;
	P.fn0 = P.fn1 = P.flip = 0;
	P.entries = vw.entries;
	P.flash = P.now - 1000u;
}
void qd_hands(void) { if (P.mix || P.to != HANDS) glide_to(HANDS); }
float qd_place(int k, int i) { return P.place[k & 3][i & 3]; }

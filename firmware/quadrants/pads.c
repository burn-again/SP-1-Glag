/* SPDX-License-Identifier: MIT
 * Part 4, the pads, on Glag channel 3. Four that hold their notes (a drone, five saws, strings, a soft
 * pad) and two on the Rhodes that strike them: a dub stab off the beat, and a comp.
 *
 * One line is one voice. The first holds the chord's root, low; the others the chord's colours (its
 * third, seventh, ninth: not the bare fifth), each going to the nearest one there is, so a note two
 * chords share stays where it is. A note that has to go is let go before the chord changes, and the
 * new one starts from the bar line: Glag has only as many voices as there are notes, and none is cut. */
#include "qd_core.h"
#define A 9
enum { DRONE, SUPER, STRINGS, SOFT, STABS, COMP };
#define KIND (vw.preset[3])
#define HELD (KIND <= SOFT)

static struct {
	int want[QD_LANES], plan[QD_LANES];     /* each voice's note, 0 none; the next chord's */
	uint32_t sig;                           /* the chord want is for */
	uint32_t plan_sig;                      /* and plan */
	uint8_t planned, parked, cool, len;     /* len: the Rhodes' next notes, in quarters of a sixteenth */
	uint8_t todo;                           /* ms until the next chord is worked out */
	uint8_t wait[QD_LANES];                 /* ms before a voice's new note, while its old one dies */
	uint8_t shape;                          /* the release in use: 0 a stop's, 1 a chord change's, 2 a hurry's */
	int woke, thrown;                       /* ms: Glag's voice coming back; the stab going into the echo */
} P;
static uint32_t sig(int key, const chord_def *c) { return (uint32_t)(c - &PROG[0][0]) * 12u + (uint32_t)key + 1u; }
static int count(void)
{
	static const uint8_t N[6] = {2, 3, 3, 3, 3, 2};
	const int n = KIND == SOFT && vw.near_ == 15 ? 2 : N[KIND];
	return vw.lean >= 2 && n > 2 ? 2 : n;
}
/* the note of pitch class pc nearest to m, from lo to lo + 23 */
static int nearest(int pc, int m, int lo)
{
	int n = lo + ((pc - lo) % 12 + 12) % 12;
	return n + 12 <= lo + 23 && m - n > 6 ? n + 12 : n;
}
/* the chord in the voices, from where they are */
static void voicing(int key, const chord_def *c, const int *was, int *out)
{
	const int root = (key + c->root) % 12, n = count(), low = vw.x[3] > 0.5f && vw.x[0] < 0.5f && HELD;
	int pc[5], np = 0, up = 0;
	for (int i = 0; i < 5; i++) {
		const int x = (key + c->pc[i]) % 12;
		if (x != root && x != (root + 7) % 12)
			pc[np++] = x;
	}
	out[0] = out[1] = out[2] = 0;
	if (HELD) {
		const int b = KIND == DRONE || low ? 36 : 41;
		out[up++] = b + ((root - b) % 12 + 12) % 12;
	}
	if (KIND == DRONE) {
		out[1] = out[0] + 7;
		return;
	}
	const int lo = HELD ? (low ? 50 : 55) : 57;
	static const int HOME[2][3] = {{0, 5, 11}, {5, 10, 15}};        /* over lo, for a voice with nothing before it */
	int best = 1 << 20;
	const int m = n - up;                   /* two or three of them, or one */
	for (int i = 0; i < np; i++)
		for (int j = 0; j < np; j++)
			for (int h = 0; h < np; h++) {
				const int t[3] = {i, j, h};
				int o[3], s = 0;
				if ((m < 2 && j) || (m < 3 && h) || (m > 1 && i == j) || (m > 2 && (h == i || h == j)))
					continue;
				for (int v = 0; v < m; v++) {
					const int w = was[up + v] ? was[up + v] : lo + HOME[HELD][v];
					o[v] = nearest(pc[t[v]], w, lo);
					s += o[v] > w ? o[v] - w : w - o[v];
					for (int u = 0; u < v; u++) {
						const int d = o[v] - o[u];
						s += d < 0 ? 12 : d < 3 ? 8 : 0;        /* (in order, and not rubbing) */
					}
				}
				if (s < best) {
					best = s;
					for (int v = 0; v < m; v++)
						out[up + v] = o[v];
				}
			}
}
static void show(int i, int note)               /* a voice's row: a step for each of the four chords */
{
	qd_lane_view *v = &vw.lane[A + i];
	v->pos = vw.chord;
	v->note[vw.chord] = (uint8_t)note;
	for (int s = 0; s < 4; s++)
		v->on[s] = v->note[s] ? 1 : 2;
}
static void now_(void)                          /* the notes of the chord that is on */
{
	const chord_def *c = &PROG[vw.prog][vw.chord];
	const uint32_t s = sig(vw.key, c);
	if (P.planned && P.plan_sig == s)
		for (int i = 0; i < QD_LANES; i++)
			P.want[i] = P.plan[i];
	else {
		const int was[3] = {P.want[0], P.want[1], P.want[2]};
		voicing(vw.key, c, was, P.want);
	}
	P.sig = s;
	P.planned = P.shape = 0;
	if (HELD)
		for (int i = 0; i < QD_LANES; i++) {
			show(i, P.want[i]);
			vw.lane[A + i].starts++;
		}
}
static float change_s(void) { return 1.0f + 0.8f * vw.x[2]; }   /* a leaving note's seconds to -60 dB */
static void held_step(uint32_t k)
{
	const chord_def *c = &PROG[vw.prog][vw.chord];
	if (P.sig != sig(vw.key, c))
		now_();
	if (count() < 3)
		P.want[2] = 0;
	else if (!P.want[2] && !P.planned) {
		int o[3];
		voicing(vw.key, c, P.want, o);          /* (room for three again) */
		P.want[2] = o[2];
	}
	uint32_t left;
	int key;
	const chord_def *next = sea_ahead(k, &left, &key);
	if (P.planned && P.plan_sig != sig(key, next))
		P.planned = 0;                          /* (another harbor has come up since) */
	if (!P.planned && (float)left * step_ms() <= 700.0f * change_s())
		P.todo = 14;
}
/* the next chord's voices, a moment after the notes that start with the sixteenth */
static void plan(void)
{
	if (!P.todo || --P.todo)
		return;
	uint32_t left;
	int key;
	const chord_def *next = sea_ahead(vw.step - 1u, &left, &key);
	voicing(key, next, P.want, P.plan);
	P.plan_sig = sig(key, next);
	P.planned = P.shape = 1;
}
/* one voice at a time, a few ms apart, away from the arps' and the drums' own */
static void held_tick(uint32_t inc)
{
	(void)inc;
	plan();
	if (P.woke)
		P.woke--;
	if (P.cool) {
		P.cool--;
		return;
	}
	for (int i = 0; i < QD_LANES; i++) {
		loop_t *p = &lp[A + i];
		const int on_ = p->off_ms > 0;
		if (P.wait[i]) {
			P.wait[i]--;
			continue;
		}
		const int go = P.planned ? P.plan[i] == P.want[i] ? P.want[i] : 0 : P.want[i];
		if (on_ && (p->off_note != go || P.parked || sea.hold_pad)) {
			if (!P.planned && go) {         /* a change nobody saw coming: quickly */
				P.shape = 2;
				P.wait[i] = 180;
			}
			let_go(A + i);
			P.cool = 1;
			return;
		}
		if (!on_ && go && !P.parked && !P.woke && !sea.hold_pad && may(3)) {
			P.shape = P.shape == 2 ? 0 : P.shape;
			on(A + i, go, i ? 84 : 92, 1 << 29);
			P.cool = 3;
			return;
		}
	}
}
/* ---- the Rhodes ---- */
static void struck(uint32_t k, float vel, float sixteenths)
{
	(void)k;
	for (int i = 0; i < count(); i++)
		if (P.want[i])
			P.wait[i] = (uint8_t)(1 + 2 * i);
	P.woke = (int)(127.0f * vel);
	P.len = (uint8_t)(sixteenths * 4.0f);
}
static void rhodes_tick(uint32_t inc)
{
	(void)inc;
	plan();
	if (P.thrown)
		P.thrown--;
	for (int i = 0; i < QD_LANES; i++)
		if (P.wait[i] && --P.wait[i] == 0 && !P.parked && P.want[i] && vw.lane[A + i].level >= 0.02f)
			on(A + i, P.want[i], P.woke - 8 * i, (int)((float)P.len * 0.25f * step_ms()));
}
static void row(uint32_t k, int plays)
{
	const int s = (int)(k % 16u);
	for (int i = 0; i < count(); i++) {
		qd_lane_view *v = &vw.lane[A + i];
		v->pos = (uint8_t)s;
		v->starts += s == 0;
		v->note[s] = (uint8_t)P.want[i];
		v->on[s] = plays && P.want[i] ? 1 : 2;
	}
}
static void rhodes_chord(uint32_t k)
{
	uint32_t left;
	int key;
	if (P.sig != sig(vw.key, &PROG[vw.prog][vw.chord]))
		now_();
	if (count() < 3)
		P.want[2] = 0;
	sea_ahead(k, &left, &key);
	if (left <= 1u)
		P.todo = 14;
}
/* off the beat: the second half of beats two and four always, the others as F3 rises; one in four is
 * thrown into the echo */
static void stab_step(uint32_t k)
{
	rhodes_chord(k);
	const uint32_t s = k % 16u;
	int go = 0;
	if (s % 4u == 2u) {
		go = s % 8u == 6u || rf() < 0.15f + 0.45f * fs[3];
		if (go)
			struck(k, 0.62f + 0.2f * rf(), 1.1f);
		if (go && rf() < 0.25f)
			P.thrown = 230;
	}
	row(k, go);
}
static void comp_step(uint32_t k)
{
	static const struct { uint8_t at, len, vel; } C[4][4] = {
		{{0, 3, 80}, {6, 2, 60}, {11, 3, 72}, {99, 0, 0}},
		{{2, 2, 60}, {6, 3, 80}, {10, 1, 55}, {14, 2, 70}},
		{{0, 2, 80}, {3, 3, 62}, {8, 3, 72}, {14, 2, 60}},
		{{4, 2, 70}, {7, 4, 80}, {14, 1, 50}, {99, 0, 0}}};
	static uint8_t which;
	rhodes_chord(k);
	const uint32_t s = k % 16u;
	if (s == 0u)
		which = (uint8_t)ri(4);
	int go = 0;
	for (int i = 0; i < 4; i++)
		if (C[which][i].at == s) {
			go = 1;
			struck(k, (float)C[which][i].vel * 0.01f, (float)C[which][i].len);
		}
	row(k, go);
}

/* ---- */
static const lane_def HOLD[QD_LANES] = {
	{4, 16, 0, 1, 1, 0, 0.02f, 0.05f, 1.0f, 0, 0}, {4, 16, 0, 1, 1, 0, 0.02f, 0.05f, 1.0f, 0, 0}, {4, 16, 0, 1, 1, 0, 0.02f, 0.05f, 1.0f, 0, 0}};
static const lane_def STRIKE[QD_LANES] = {
	{16, 1, 0, 1, 1, 0, 0.02f, 0.05f, 1.0f, 0, 0}, {16, 1, 0, 1, 1, 0, 0.02f, 0.05f, 1.0f, 0, 0}, {16, 1, 0, 1, 1, 0, 0.02f, 0.05f, 1.0f, 0, 0}};
static void rolled(void)
{
	for (int i = 0; i < QD_LANES; i++) {
		P.want[i] = P.plan[i] = P.wait[i] = 0;
		for (int s = 0; s < 16; s++)
			vw.lane[A + i].note[s] = 0;
	}
	P.sig = 0;
	P.planned = P.shape = P.cool = P.len = P.todo = 0;
	P.woke = P.thrown = 0;
}
static void patch(float *c)
{
	const float a = vw.x[0], b = vw.x[1], x = vw.x[2], d = vw.x[3];
	/* silent, its last note gone: the channel waits on a voice that costs nothing */
	const int out = fs[3] < 0.02f && fader[3] < 0.02f;
	if (out != P.parked) {
		P.parked = (uint8_t)out;
		if (!out) {
			pt.voice[3] = PAD[KIND].voice;
			if (HELD)
				P.woke = 45;
		}
	}
	if (out && lp[A].off_ms + lp[A + 1].off_ms + lp[A + 2].off_ms == 0)
		pt.voice[3] = GV_MARIMBA;
	/* swells alone, stabs over breaks */
	const float att = 0.05f + 2.5f * x * (1.0f - 0.95f * b);
	gl_held(3, att, P.shape == 0 ? 1.0f + 3.0f * x : P.shape == 1 ? change_s() : 0.25f, count());
	c[CP_LEVEL] = PAD[KIND].level * fs[3];
	c[CP_TONE] = clamp01((HELD ? 0.55f : 0.45f) + 0.15f * a - 0.25f * d);
	c[CP_LENGTH] = KIND == STABS ? 0.25f : 0.5f;
	c[CP_ECHO] = P.thrown ? 0.95f : PAD[KIND].echo;
	c[CP_PAN] = 0.5f;
}
const preset_def PAD[QD_PRESETS] = {
	{GV_DRONE, 0, 0.32f, 0.4f, 0.30f, 0.55f, HOLD, rolled, held_step, held_tick, patch},
	{GV_SUPER, 0, 0.27f, 0.5f, 0.40f, 0.60f, HOLD, rolled, held_step, held_tick, patch},
	{GV_STRINGS, 0, 0.32f, 0.5f, 0.35f, 0.55f, HOLD, rolled, held_step, held_tick, patch},
	{GV_PAD, 0, 0.32f, 0.3f, 0.35f, 0.50f, HOLD, rolled, held_step, held_tick, patch},
	{GV_RHODES, 0, 0.62f, 0.4f, 0.25f, 0.40f, STRIKE, rolled, stab_step, rhodes_tick, patch},
	{GV_RHODES, 0, 0.50f, 0.5f, 0.20f, 0.30f, STRIKE, rolled, comp_step, rhodes_tick, patch},
};

/* SPDX-License-Identifier: MIT
 * Part 4, the pads: one for each harbor. Four are held and one is struck on Glag's voices, on its channel 3 (a drone,
 * five saws, strings, a soft pad; the Rhodes). Eleven are made in airs.c, and Off-world's saws in offworld.c.
 *
 * One line is one voice. The first holds the chord's root, low; the others the chord's colours (its
 * third, seventh, ninth: not the bare fifth), each going to the nearest one there is, so a note two
 * chords share stays where it is. A note that has to go is let go before the chord changes, and the
 * new one starts from the bar line: Glag has only as many voices as there are notes, and none is cut. */
#include "qd_core.h"
#define A 9
enum { DRONE, SUPER, STRINGS, SOFT, STABS, COMP, HUM, IRON, CHOIR, WIND, WAVES, REED, FLUTES, BOWS, GLASS, TONES, TURNS, SAWS, KINDS };
#define KIND (vw.preset[3])
#define HELD (KIND != STABS && KIND != COMP && KIND != TURNS)
/* its voices; the lowest note its root may have (0: no voice for the root) and the others; a harbor with F4 up and F1
 * down has some of them lower */
static const struct { uint8_t n, root, lo, air, deep; } RANGE[KINDS] = {
	[DRONE] = {2, 36, 55, 0, 0}, [SUPER] = {3, 41, 55, 0, 1}, [STRINGS] = {3, 41, 55, 0, 1}, [SOFT] = {3, 41, 55, 0, 1},
	[STABS] = {3, 0, 57, AIR_CHORD, 0}, [COMP] = {2, 0, 57, 0, 0},
	[HUM] = {3, 36, 62, AIR_HUM, 0}, [IRON] = {2, 36, 55, AIR_IRON, 0}, [CHOIR] = {3, 41, 55, AIR_CHOIR, 1}, [WIND] = {3, 48, 62, AIR_WIND, 0},
	[WAVES] = {3, 41, 55, AIR_WAVE, 0}, [REED] = {3, 53, 62, AIR_REED, 0}, [FLUTES] = {3, 48, 60, AIR_FLUTES, 0}, [BOWS] = {3, 36, 48, AIR_BOWS, 0},
	[GLASS] = {3, 55, 67, AIR_GLASS, 0}, [TONES] = {3, 41, 55, AIR_TONES, 0}, [TURNS] = {3, 0, 57, 0, 0},
	[SAWS] = {3, 0, 0, 0, 0}};
int pad_air(void) { return RANGE[KIND].air; }
#ifdef QD_OPEN
int pad_airs(int p) { return RANGE[p].air; }
#endif
int pad_holds(void) { return HELD; }
void pads_worn(void)
{
	air_wear(RANGE[KIND].air);
	if (KIND != SAWS)
		saws_end(1.5f);
}

static struct {
	int want[QD_LANES], plan[QD_LANES];     /* each voice's note, 0 none; the next chord's */
	uint32_t sig;                           /* the chord want is for */
	uint32_t plan_sig;                      /* and plan */
	uint8_t planned, parked, cool, len;     /* len: the Rhodes' next notes, in quarters of a sixteenth */
	uint8_t todo;                           /* ms until the next chord is worked out */
	uint8_t wait[QD_LANES];                 /* ms before a voice's new note, while its old one dies */
	uint8_t second;                         /* Off-world's bass: the second of a pair, which may be the fifth */
	uint8_t shape;                          /* the release in use: 0 a stop's, 1 a chord change's, 2 a hurry's */
	int woke;                               /* ms: Glag's voice coming back */
} P;
static uint32_t sig(int key, const chord_def *c, int half) { return ((uint32_t)(c - CHORDS) * 12u + (uint32_t)key) * 2u + (uint32_t)half + 1u; }
static int count(void)
{
	/* (with F3 on its way down, a chord thins) */
	const int n = RANGE[KIND].n > 2 && vw.x[2] < 0.35f && qd_harbor_at(sea.at[3])->inst[3] != QD_NONE && (as_one(sea.at[3]) & 2) ? 2 : RANGE[KIND].n;
	return vw.lean >= 2 && n > 2 ? 2 : n;
}
/* the note of pitch class pc nearest to m, from lo to lo + 23 */
static int nearest(int pc, int m, int lo)
{
	int n = lo + ((pc - lo) % 12 + 12) % 12;
	return n + 12 <= lo + 23 && m - n > 6 ? n + 12 : n;
}
/* the chord in the voices, from where they are */
static void voicing(int key, const chord_def *c, int half, const int *was, int *out)
{
	const int root = (key + c->root) % 12, n = count(), low = RANGE[KIND].deep && vw.x[3] > 0.5f && vw.x[0] < 0.5f;
	int pc[5], np = 0, up = 0;
	for (int i = 0; i < 5; i++) {
		const int x = (key + c->pc[i]) % 12;
		if (x != root && x != (root + 7) % 12)
			pc[np++] = x;
	}
	out[0] = out[1] = out[2] = 0;
	if (KIND == HUM && chord_drawn(c, key, half, out)) {
		if (n < 3)
			out[2] = 0;
		return;
	}
	if (np < 2) {                           /* (a plain triad) */
		pc[np++] = (root + 7) % 12;
		pc[np++] = root;
	}
	if (HELD) {
		const int b = low ? 36 : RANGE[KIND].root;
		out[up++] = b + ((root - b) % 12 + 12) % 12;
	}
	if (KIND == DRONE || KIND == IRON) {
		out[1] = out[0] + 7;
		return;
	}
	if (KIND == BOWS && row_at(sea.at[3]) == 17 && n > 2)        /* (halfway to Bouncing: the bows have its drone's two notes, and one of the chord's) */
		out[up++] = out[0] + 7;
	const int lo = low ? 50 : RANGE[KIND].lo;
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
static void show(int i, int note, int half)     /* a voice's row: a step for each chord; in Room tone a phrase, six chords in two halves */
{
	qd_lane_view *v = &vw.lane[A + i];
	const int room = vw.prog == QD_ROOM, n = room ? 12 : CHORDS_IN(vw.prog), at = room ? vw.chord % 6 * 2 + half : vw.chord;
	v->len = (uint8_t)n;
	v->pos = (uint8_t)at;
	if (room && at == 0)
		for (int s = 0; s < n; s++)
			v->note[s] = 0;
	v->note[at] = (uint8_t)note;
	for (int s = 0; s < n; s++)
		v->on[s] = v->note[s] ? 1 : 2;
}
static int halves(void) { return KIND == HUM ? chord_drawn(&PROG(vw.prog)[vw.chord], 0, 0, 0) : 0; }
/* The hum's notes have shapes of their own, as long as the notes are: between struck, with its loudest at once and then falling, and
 * swelling. Its first voice is nearer the one, from the bottom note up, and its second nearer the other; how near, each chord decides */
static float manner[2];
static void own(int two, int i, float secs)
{
	const float u = manner[two], a = secs * (0.015f + 0.40f * u * u) * (two ? 1.0f : 0.7f + 0.35f * (float)i) * chr.a * (1.0f / 2.5f);
	air_own(two ? QD_LANES + i : i, a > 6.0f ? 6.0f : a < 0.04f ? 0.04f : a, secs * (0.9f + 0.6f * u), (0.28f + 0.4f * u) * chr.s);
}
static struct { uint32_t from, next; uint8_t at, turn, slow, cool, todo; uint8_t want[QD_LANES], on[QD_LANES]; } B;    /* the second voice, below */
/* ---- Room tone's octaves on the move, when asked (qd_evolve). After two to four loops of the second voice the two swap for one: it
 * plays an octave lower and the first an octave higher. The first's chords don't begin where that loop does, so one is up if a third of
 * it or more lies in the swap, and never changes on the way. And one chord in six is lifted an octave by itself: another each time
 * round the second's loop and in each phrase of the first's, and there not in a swap. Or, the second way, whatever goes up goes up an
 * octave, a fifth or a seventh, never what that voice went up by the last time. (In steps of the scale, so that it stays in the key.)
 * It has dice of its own: all else stays as it was ---- */
#define NONE 6u
static struct { uint32_t dice; uint8_t on, swap, wait, lift, pick, phrase, up, plan_up, lift_up, last[2]; } E;       /* up: by how many steps of the scale; last: each voice's last */
#define OCTAVE 7u
void pads_init(uint32_t seed)
{
	E.dice = seed ^ 0x51ED270Bu;
	E.on = E.swap = E.up = E.plan_up = E.lift_up = E.last[0] = E.last[1] = 0;
	E.wait = 1;
	E.lift = E.pick = NONE;
	E.phrase = 255;
	vw.evolve = vw.lift = 0;
}
void qd_evolve(int how)
{
	if (!how)
		E.swap = 0;
	else if (!E.on) {
		E.wait = 1;
		E.phrase = 255;
	}
	E.on = (uint8_t)how;
}
void qd_swap(void)
{
	if (E.on && !E.swap)
		E.wait = 1;
}
static int toss(int n)
{
	E.dice = E.dice * 1664525u + 1013904223u;
	return (int)((E.dice >> 16) * (uint32_t)n >> 16);
}
static uint8_t another(int from, int last)      /* a chord of six, from this one on, and not the last one lifted */
{
	const int n = 6 - from, x = from + toss(n);
	return (uint8_t)(x != last ? x : n < 2 ? (int)NONE : from + (x - from + 1 + toss(n - 1)) % n);
}
static uint8_t how_far(int voice)
{
	static const uint8_t UP[3] = {OCTAVE, 4, 6};
	if (E.on < 2)
		return OCTAVE;
	int i = toss(3);
	if (UP[i] == E.last[voice])
		i = (i + 1 + toss(2)) % 3;
	return UP[i];
}
/* a note that many steps up the scale, D Dorian or as it is in another key */
static int up_by(int note, int key, unsigned steps)
{
	static const uint8_t DORIAN[7] = {0, 2, 3, 5, 7, 9, 10};
	const int pc = (note - key + 120) % 12;
	unsigned d = 0;
	if (!steps)
		return note;
	while (d < 6 && DORIAN[d] < pc)
		d++;
	return note - pc + DORIAN[(d + steps) % 7u] + 12 * (int)((d + steps) / 7u);
}
static uint32_t second_end(void) { return B.from + ((uint32_t)second_steps(B.at, 6, B.turn) << B.slow); }
#define LOOP (92u << B.slow)            /* (or 91) */
/* a chord of the first voice's that begins at sixteenth k: how far up is it? */
static uint8_t raised(const chord_def *c, uint32_t k)
{
	const int i = (int)(c - PROG(QD_ROOM));
	if (!E.on || i < 0 || i >= CHORDS_IN(QD_ROOM))
		return 0;
	if (i / 6 != E.phrase) {
		E.phrase = (uint8_t)(i / 6);
		E.pick = another(i % 6, E.pick);
	}
	if (B.next && (E.swap || E.wait == 1)) {
		const uint32_t e = second_end(), len = (uint32_t)drawn_steps(c, 0) << B.slow;
		const uint32_t a = E.swap || k > e ? k : e, b = E.swap ? e : e + LOOP, z = k + len < b ? k + len : b;
		if (z > a && 3u * (z - a) >= len)
			return how_far(0);
	}
	return !E.swap && i % 6 == E.pick ? how_far(0) : 0;
}
static void evolve(void)                        /* the second voice's loop begins */
{
	if (!E.on) {
		E.lift = NONE;
		return;
	}
	if (E.swap) {
		E.swap = 0;
		E.wait = (uint8_t)(2 + toss(3));
	} else if (--E.wait == 0)
		E.swap = 1;
	E.lift = another(0, E.lift);
	E.lift_up = E.last[1] = how_far(1);
}
static void now_as(int key, const chord_def *c, int half)       /* this chord's notes, from now on */
{
	const uint32_t s = sig(key, c, half);
	if (P.planned && P.plan_sig == s) {
		for (int i = 0; i < QD_LANES; i++)
			P.want[i] = P.plan[i];
		E.up = E.plan_up;
	} else {
		const int was[3] = {P.want[0], P.want[1], P.want[2]};
		voicing(key, c, half, was, P.want);
		if (halves()) {
			E.up = !half ? raised(c, vw.step - 1u) : E.on ? E.up : 0;
			for (int i = 0; i < QD_LANES; i++)
				P.want[i] = P.want[i] ? up_by(P.want[i], key, E.up) : 0;
		}
	}
	if (E.up)
		E.last[0] = E.up;
	P.sig = s;
	P.planned = P.shape = 0;
	if (KIND == HUM && open_.on && !halves())
		manner[0] = 1.0f;               /* (nearly held: there is nothing else to fill it) */
	if (halves()) {
		manner[0] = 0.55f + 0.45f * rf();
		for (int i = 0; i < QD_LANES; i++)
			if (lp[A + i].off_ms > 0 && lp[A + i].off_note == P.want[i])
				let_go(A + i);          /* (drawn as two notes: struck again) */
	}
	if (HELD)
		for (int i = 0; i < QD_LANES; i++) {
			show(i, P.want[i], half);
			vw.lane[A + i].starts++;
		}
}
/* Room tone's chords fall an octave halfway through, and to the hum each half is a chord of its own: how many it has, whether
 * this is the second, and its seconds */
static int half_now(uint32_t k) { return halves() == 2 && k - sea.from >= sea.mid; }
static float half_s(void) { return 0.001f * beat_ms() * (float)(sea.next - sea.from) / (float)halves(); }
/* what comes next, and in how many sixteenths */
static const chord_def *ahead(uint32_t k, uint32_t *left, int *key, int *half)
{
	const chord_def *c = sea_ahead(k, left, key);
	const uint32_t mid = sea.from + sea.mid;
	*half = 0;
	if (halves() == 2 && k < mid && mid - k < *left) {
		*left = mid - k;
		*key = vw.key;
		*half = 1;
		return &PROG(vw.prog)[vw.chord];
	}
	return c;
}
/* a leaving note's seconds to -60 dB, on a change of chord; and a new one's to its loudest. (Room tone's shorter ones are quicker) */
static float at_most(float x, float y) { return x > y ? y : x; }
static float change_s(void)
{
	const float r = halves() ? at_most(0.45f * chr.r, 0.22f * half_s()) : 0.45f * chr.r;
	return r < 0.25f ? 0.25f : r;
}
static float rise_s(void) { return halves() ? at_most(chr.a, 0.3f * half_s()) : chr.a; }
#define EARLY 8u                        /* sixteenths before its bar line that a chord begins to swell */
static void held_step(uint32_t k)
{
	const chord_def *c = &PROG(vw.prog)[vw.chord];
	uint32_t left;
	int key, half;
	const chord_def *next = ahead(k, &left, &key, &half);
	const uint32_t early = chr.back && !chr.glue && !halves() ? EARLY : 0u;
	const int now = half_now(k);
	if (left <= early && P.planned)         /* backwards: the next chord already */
		now_as(key, next, half);
	else if (left > early && P.sig != sig(vw.key, c, now))
		now_as(vw.key, c, now);
	if (count() < 3) {
		if (P.want[2] && vw.lean >= 2)          /* (the processor is full: at once) */
			P.shape = 2;
		P.want[2] = 0;
	} else if (!P.want[2] && !P.planned) {
		int o[3];
		voicing(vw.key, c, now, P.want, o);     /* (room for three again) */
		P.want[2] = halves() ? up_by(o[2], vw.key, E.up) : o[2];
	}
	if (P.planned && P.plan_sig != sig(key, next, half))
		P.planned = 0;                          /* (another harbor has come up since) */
	if (!P.planned && left > early && (float)(left - early) * beat_ms() <= 700.0f * change_s())
		P.todo = 14;
}
/* the next chord's voices, a moment after the notes that start with the sixteenth */
static void plan(void)
{
	if (!P.todo || --P.todo)
		return;
	uint32_t left;
	int key, half;
	const chord_def *next = ahead(vw.step - 1u, &left, &key, &half);
	voicing(key, next, half, P.want, P.plan);
	if (halves()) {
		E.plan_up = !half ? raised(next, vw.step - 1u + left) : E.on ? E.up : 0;
		for (int i = 0; i < QD_LANES; i++)
			P.plan[i] = P.plan[i] ? up_by(P.plan[i], key, E.plan_up) : 0;
	}
	P.plan_sig = sig(key, next, half);
	P.planned = P.shape = 1;
}
/* one voice at a time, a few ms apart, away from the arps' and the drums' own */
static void second_tick(void);
static void held_tick(uint32_t inc)
{
	(void)inc;
	plan();
	second_tick();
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
		int go = P.planned ? P.plan[i] == P.want[i] ? P.want[i] : 0 : P.want[i];
		if ((chr.alone || open_.alone) && i)
			go = 0;                 /* (a glue: the root alone) */
		go -= go ? guest.sink : 0;
		if (on_ && (p->off_note != go || P.parked || sea.hold_pad)) {
			if (!P.planned && go && !(open_.rest & 8)) {    /* a change nobody saw coming: quickly */
				P.shape = 2;
				P.wait[i] = 180;
			}
			let_go(A + i);
			P.cool = 1;
			return;
		}
		if (!on_ && go && !P.parked && !P.woke && !sea.hold_pad && may(3)) {
			P.shape = P.shape == 2 ? 0 : P.shape;
			if (halves())
				own(0, i, half_s());
			else if (KIND == HUM && open_.on)       /* (with another harbor's chords: a chord long) */
				own(0, i, 0.001f * beat_ms() * (float)(sea.next - sea.from));
			on(A + i, go, i ? 84 : 92, 1 << 29);
			if (!i)
				cast(3, 3, 1500);
			P.cool = 3;
			return;
		}
	}
}
/* ---- the hum's second voice: the second of Room tone's two rolls, six chords of a quarter of the length, round and round over the
 * first's and at its own length, so that the two never lie the same way twice in 16 minutes. Nothing falls between its notes ---- */
static uint32_t second_len(void) { return (uint32_t)second_steps(B.at, B.at + 1, B.turn) << B.slow; }
static void second_ends(void)
{
	for (int i = 0; i < QD_LANES; i++) {
		if (B.on[i])
			second(i, 0);
		B.on[i] = 0;
	}
}
static void second_told(uint32_t k)     /* what the page says of it */
{
	vw.evolve = (uint8_t)(!E.on ? 0u : 1u | (unsigned)E.swap << 1 | (unsigned)E.up << 2);
	vw.lift = (uint8_t)(E.on && E.lift < NONE ? (E.lift + 1u) | (unsigned)E.lift_up << 3 : 0u);
	vw.evolve_s = !E.on || !B.next ? 0.0f : 0.001f * beat_ms() * (float)(second_end() - k + (E.swap ? 0u : (E.wait - 1u) * LOOP));
}
static void second_beat(uint32_t k)
{
	const uint8_t slow = vw.stop <= -3 ? 2 : vw.stop == -2 ? 1 : 0;
	if (halves() != 2) {
		second_ends();
		B.next = 0;
		return;
	}
	if (!B.next) {
		B.at = B.turn = E.swap = 0;
		E.wait = (uint8_t)(E.on ? 3 + toss(3) : 1);
	} else {
		B.todo = 1;                     /* (the processor may have taken a note, or given it back) */
		if (slow != B.slow) {
			B.slow = slow;
			B.next = B.from + second_len();
		}
		if (k < B.next && k >= B.from)
			return;
		B.at = (uint8_t)((B.at + 1) % 6);
		B.turn = (uint8_t)((B.turn + !B.at) % 7);
	}
	B.slow = slow;
	B.from = k;
	B.next = k + second_len();
	int n[3];
	if (!B.at)
		evolve();
	chord_drawn(&PROG(QD_SECOND)[B.at], vw.key, 0, n);
	const unsigned up = E.on && B.at == E.lift ? E.lift_up : 0u;
	const int down = E.on && E.swap ? 12 : 0;
	B.todo = 1;
	manner[1] = 0.45f * rf();
	for (int i = 0; i < QD_LANES; i++) {
		B.want[i] = (uint8_t)(up_by(n[i], vw.key, up) - down);
		B.on[i] = 0;                    /* (struck again, from where it is) */
	}
}
static void second_tick(void)
{
	if (!B.next || (!B.todo && !(P.parked || sea.hold_pad || chr.alone)))
		return;
	if (P.parked || sea.hold_pad || chr.alone) {
		second_ends();
		B.todo = 1;
		return;
	}
	if (B.cool) {
		B.cool--;
		return;
	}
	if (count() < 3 && B.on[2]) {
		second(2, 0);
		B.on[2] = 0;
	}
	for (int i = 0; i < count(); i++) {
		const int go = B.want[i] - guest.sink;
		if (B.on[i] != go && !P.woke && may(3)) {
			own(1, i, 0.001f * beat_ms() * (float)(B.next - B.from));
			second(i, go);
			B.on[i] = (uint8_t)go;
			B.cool = 4;
			return;
		}
	}
	B.todo = P.woke > 0 || !may(3);
}
/* ---- the ones that are struck ---- */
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
	for (int i = 0; i < QD_LANES; i++)
		if (P.wait[i] && --P.wait[i] == 0 && !P.parked && P.want[i] && vw.lane[A + i].level >= 0.02f)
			on(A + i, P.want[i], P.woke - 8 * i, (int)((float)P.len * 0.25f * (vw.stop < -1 ? beat_ms() : step_ms())));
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
	if (P.sig != sig(vw.key, &PROG(vw.prog)[vw.chord], 0))
		now_as(vw.key, &PROG(vw.prog)[vw.chord], 0);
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
	const uint32_t s = k % 16u;
	int go = 0;
	if (s % 4u == 2u) {
		go = s % 8u == 6u || rf() < 0.15f + 0.45f * fs[3];
		if (go)
			struck(k, 0.62f + 0.2f * rf(), 1.1f);
		if (go && rf() < 0.25f)
			cast(6, 3, 230);
	}
	row(k, go);
}
/* the pad's own two eighths of each bar where the parts take turns, struck anew in each */
static void turns_step(uint32_t k)
{
	const uint32_t s = k % 16u;
	const int go = s == 4u || s == 10u;
	if (go)
		struck(k, s == 4u ? 0.78f : 0.68f, 1.8f);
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
	const uint32_t s = k % 16u;
	if (noir.on)
		return;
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

/* ---- Off-world's twenty saws (offworld.c): their notes are never let go, they slide. The rows show the root, the third and
 * the seventh; the fifth is there too. Under them the bass: the root for seven beats of every eight, and every second time
 * it may be the fifth below, as in The Living LFO ---- */
static void saws_beat(uint32_t k)
{
	const chord_def *c = &PROG(vw.prog)[vw.chord];
	const int slow = vw.stop <= -3 ? 2 : vw.stop == -2 ? 1 : 0, out = P.parked || sea.hold_pad;
	const uint32_t at = chord_at(k), half = 32u << slow, s = sig(vw.key, c, 0) + 65536u * guest.sink;
	saws_how(chr.alone || open_.alone, vw.lean >= 2);
	if (out)
		return;
	if (P.sig != s) {
		int n[7];
		chord_seven(c, vw.key, n);
		const int four[4] = {n[0] - 12 - guest.sink, n[4] - 12 - guest.sink, n[2] - guest.sink, n[6] - guest.sink};
		saws_chord(four);
		for (int i = 0; i < QD_LANES; i++) {
			P.want[i] = four[i ? i + 1 : 0];
			show(i, P.want[i], 0);
			vw.lane[A + i].starts++;
			shown(A + i, P.want[i], i ? 80 : 92, 1 << 29);
		}
		P.sig = s;
	}
	if (at % half == 0u) {
		P.second = !(vw.chord == 0 && at == 0u) && !P.second;
		if (may(3) && !chr.glue)
			saws_bass(P.second && rf() < 0.5f, (int)(0.875f * (float)half * beat_ms()));
	}
}
static void saws_tick(uint32_t inc)
{
	(void)inc;
	if ((P.parked || sea.hold_pad) && P.sig) {
		P.sig = 0;
		saws_end(sea.hold_pad && !(open_.rest & 8) ? 0.25f : 1.5f);
		for (int i = 0; i < QD_LANES; i++)
			let_go(A + i);
	}
}

/* ---- */
void pads_beat(uint32_t k)
{
	if (noir.on && sea.at[3] == chr.now)
		return;                         /* (Glag's comping has the chords) */
	if (KIND == SAWS)
		saws_beat(k);
	else if (HELD) {
		held_step(k);
		second_beat(k);
		if (E.on || vw.evolve)
			second_told(k);
	} else
		rhodes_chord(k);
}
void pads_lead(void)
{
	if (HELD || P.parked)
		return;
	struck(0, 0.72f, KIND == STABS ? 1.1f : 2.0f);
	row(vw.step - 1u, 1);
}
static void nothing(uint32_t k) { (void)k; }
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
	P.woke = 0;
	second_ends();
	B.next = 0;
}
static void patch(float *c)
{
	const float a = vw.x[0], d = vw.x[3];
	/* silent, its last note gone: the channel waits on a voice that costs nothing */
	const int out = fs[3] < 0.02f && fader[3] < 0.02f;
	if (out != P.parked) {
		P.parked = (uint8_t)out;
		if (!out) {
			pt.voice[3] = PAD[KIND].voice;  /* (a light one leaves the channel to a voice that costs nothing) */
			if (HELD)
				P.woke = 45;
		}
	}
	if (KIND == SAWS || (out && lp[A].off_ms + lp[A + 1].off_ms + lp[A + 2].off_ms == 0))
		pt.voice[3] = GV_MARIMBA;
	/* the character's envelope and filter (char.c) */
	const float r = P.shape == 0 ? chr.r : P.shape == 1 ? change_s() : 0.25f;
	if (pad_air())
		air_shape(rise_s(), r);
	else if (KIND != SAWS) {
		gl_held(3, chr.a, chr.d, chr.s, r, count());
		gl_held_tone(3, chr.f0, chr.f1, chr.ft);
	}
	/* (Doom strums' bows are 5 dB louder than Bouncing's drone: a stop at a time they come down to it, and it up to them) */
	const float even = !joined(sea.at[3]) ? 1.0f : KIND == BOWS ? 1.0f - 0.6f * sea_mix() : 1.0f + 1.2f * (1.0f - sea_mix());
	c[CP_LEVEL] = PAD[KIND].level * fs[3] * even;
	c[CP_TONE] = clamp01((HELD ? 0.55f : 0.45f) + 0.15f * a - 0.25f * d);
	c[CP_LENGTH] = KIND == STABS ? 0.25f : 0.5f;
	c[CP_ECHO] = PAD[KIND].echo;
	c[CP_VERB] = PAD[KIND].verb;
	c[CP_PAN] = 0.5f;
}
const preset_def PAD[QD_PRESETS] = {
	{GV_DRONE, 0.32f, 0.4f, 0.30f, 0.55f, HOLD, rolled, nothing, held_tick, patch},
	{GV_SUPER, 0.27f, 0.5f, 0.40f, 0.60f, HOLD, rolled, nothing, held_tick, patch},
	{GV_STRINGS, 0.45f, 0.5f, 0.35f, 0.55f, HOLD, rolled, nothing, held_tick, patch},
	{GV_PAD, 0.32f, 0.3f, 0.35f, 0.50f, HOLD, rolled, nothing, held_tick, patch},
	{GV_MARIMBA, 0.50f, 0.4f, 0.30f, 0.40f, STRIKE, rolled, stab_step, rhodes_tick, patch},
	{GV_RHODES, 0.50f, 0.5f, 0.20f, 0.30f, STRIKE, rolled, comp_step, rhodes_tick, patch},
#define AIR(level, echo, verb) {GV_MARIMBA, level, 0.5f, echo, verb, HOLD, rolled, nothing, held_tick, patch}
	AIR(0.30f, 0.20f, 0.45f),               /* the hum */
	AIR(0.42f, 0.25f, 0.60f),               /* bowed iron */
	AIR(0.29f, 0.30f, 0.60f),               /* the choir */
	AIR(0.24f, 0.30f, 0.45f),               /* the turning wind */
	AIR(0.95f, 0.30f, 0.35f),               /* the wandering wave */
	AIR(0.26f, 0.35f, 0.30f),               /* the melodica */
	AIR(0.21f, 0.30f, 0.50f),               /* tape flutes */
	AIR(0.30f, 0.30f, 0.50f),               /* low bows */
	AIR(0.62f, 0.30f, 0.60f),               /* rubbed glass */
	AIR(0.22f, 0.35f, 0.50f),               /* overtones */
	{GV_PAD, 1.00f, 0.3f, 0.35f, 0.50f, STRIKE, rolled, turns_step, rhodes_tick, patch},
	{GV_MARIMBA, 0.30f, 0.5f, 0.30f, 0.60f, HOLD, rolled, nothing, saws_tick, patch},     /* Off-world's */
};

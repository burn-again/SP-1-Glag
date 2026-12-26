/* SPDX-License-Identifier: MIT
 * Side B: another harbor at each of the sixteen places (SIDE_B.md). "••" tapped twice flips the one you are in, over
 * four bars and two pivot chords, with the echo and the reverb wide open. The side then stays as you move.
 *
 * One small player, and a row of settings for each harbor (sides.h). A row is up to ten lines. A line goes round a loop
 * of its own length, which need not be a whole number of bars, and writes down what it will play each time that begins.
 * The notes go to Glag's four channels, one light pad (airs.c) and the light drums (drums.c). Nothing makes a sound of
 * its own here but the dirt.
 *
 * While side B is on, none of side A's sequencer runs (quadrants.c, ms_b()). Until the first flip nothing here does. */
#include <string.h>
#include "qd_core.h"
#define NO QD_NONE
#define U 60                            /* a sixteenth, in a loop's units */
#define S(x) (uint16_t)((x) * 60.0f + 0.5f)
#define LINES 10
#define EVENTS 16
#define SOUND 16                        /* notes sounding at once */
#define PIV 2                           /* the pivots' channel */

enum { K0, K1, K2, K3, AIR, KIT };      /* where a line sounds */
enum { ONE, CHORD, PHRASE, HITS, CHANCE, ANSWER, WALK, SET_OFF, TABLE };        /* how it is written: write_() */
enum { NOTHING, LOCK, LOCK_GAP, EAT, SWELLS, SINK, CHOP, ROLL, ANEW, GAP, LATER, CANON, BOW, WALKS, FAR, CUT };         /* what a stop does besides its pace */
#define ALWAYS 4
#define ROOTLESS 8

typedef struct { uint16_t at, len; uint8_t note, vel, chord, first; } ev;       /* chord: 1 + the one that begins with it, or 0 */
typedef struct { uint16_t at; uint8_t note, vel; } hit;                /* the last one's vel is 0 */
typedef struct {
	uint8_t at, how, f, row;        /* the slider that brings it, or ALWAYS; its row in the view */
	uint8_t enter;                  /* where on that slider it starts to come in, % */
	uint8_t lo, hi, vel, gate;      /* its range; how loud, 0 to 127; how much of its time a note lasts, % */
	uint16_t len, off;              /* its loop, and when it first begins, in units */
	uint8_t a, b, c, d;             /* its own */
	const void *t;
} line_def;
typedef struct { uint8_t voice; float level, tone, wander, len, chr, echo, verb, pan; } ch_row;
typedef struct {
	uint16_t off;                   /* the lines (bits) that rest */
	int8_t up;                      /* semitones the others move, but the bass */
	uint8_t keep, late, ring;       /* % of their notes that play; ms behind; how long those last, in quarters of what is written */
	uint8_t fx, arg;
} move;
typedef struct {
	const char *name, *scale;
	uint8_t key, prog, bpm, n;
	uint16_t mask;                  /* its scale, a bit for each semitone over the key; 0: the chord that is on is the scale */
	uint8_t lead, every;            /* the line that moves the chords, or NO; and bars a chord, where there is none (0: it stays) */
	uint16_t bass;                  /* its bass lines (bits): they are the clearest, and rest for nothing */
	uint8_t air, echo, gaps;        /* the light pad; Glag's echo length; now and then a whole bar rests */
	uint8_t late, calm;             /* ms every hit is behind; 1: the slow stops slow it less */
	float delay, verb, room, hammer, dirt;   /* room: what F3 adds to the reverb */
	uint8_t ds, key2;               /* 1 + the descent it is (descents.c); the key that lands in, and its scale */
	uint16_t mask2;
	const line_def *line;
	ch_row ch[GL_NCH];
	float bus[QD_LANES][4];         /* the light drums': left, right, echo, reverb */
	move at[5];                     /* at 1/8, 1/4, 1/2, x2, x4 */
} side_row;
#include "sides.h"
#ifndef QD_DESCENTS                     /* (a second Glag plays them, which only the page has) */
struct ds_ ds;
#define DESCENT(r) 0
#define OVER_A(h) ((void)(h), (const side_row *)0)
#else
#define DESCENT(r) ((r)->ds)
#define OVER_A(h) ((h) == 6 ? &AT_A[0] : (h) == 7 ? &AT_A[1] : 0)
#endif
/* the row that plays harbor h on side b, or 0: side A's own parts do */
static const side_row *row_of(int b, int h) { return b && SIDES[h].bpm ? &SIDES[h] : OVER_A(h); }

struct side_ side = {.a = 1.0f};
typedef struct {
	uint32_t pos, len;              /* into its loop, and the loop: 1/65536 of a unit */
	int32_t wait;                   /* until it first begins, 1/256 of a unit */
	uint8_t n, i, turn;             /* its events, the next one; times round */
	uint8_t last;                   /* the note its last phrase ended on */
	float level;
	ev e[EVENTS];
} line;
static struct {
	const side_row *r;
	line l[LINES];
	struct { uint8_t l, at, note; uint16_t left; } s[SOUND];
	struct { uint32_t ph; float rate, to, x; uint8_t shake; } w[GL_NCH];    /* each voice's filter, wandering */
	uint32_t rng, seed;
	uint8_t h, to, to_side;         /* the harbor; the one on its way in, and on which side */
	uint8_t was[4];                 /* the last chord, note by note: the next one moves as little as it can */
	uint8_t stop, fx, arg;          /* 0..4 for 1/8 .. x4, or NO; its move */
	uint8_t bar, bars;              /* bars since that began; and since the harbor did */
	uint8_t head, build;            /* the punch-in Glag has; FFWD is held */
	uint8_t shift;                  /* semitones the key is up */
	uint8_t own;                    /* the pivots' channel is the harbor's */
	uint8_t steps, leans;           /* how far the last lean went; 1 + the line of single notes that leans now */
	uint8_t again;                  /* everything begins again on the next bar line */
	uint32_t drop, back;            /* the sixteenths the parts drop out on, and return */
	float sl[4];                    /* the sliders, as heard */
	float dry, eat, chop, sink, b0; /* b0: the tempo it left */
	float swell[GL_NCH], gain[GL_NCH], len[GL_NCH];
	uint16_t sw_at[GL_NCH], sw_len[GL_NCH];  /* ms into a chord that is all swell, and how long it is */
	uint16_t redo;                  /* lines whose loops are to be written again */
	uint8_t piv[4], piv_n;          /* a pivot chord on its way in, a note at a time */
	float piv_vel;
	uint16_t thrown;                /* ms the drums go on into the echo */
	const side_row *next;           /* what comes in, or 0: side A's own parts */
} B;
static uint8_t held_;                   /* some note is held */
chord_def pivot_[2];
static char pname[2][14];
static const move STILL = {0, 0, 100, 0, 4, NOTHING, 0};

static uint32_t dice_(void) { return (B.rng = B.rng * 1664525u + 1013904223u) >> 8; }
static int dice(int n) { return (int)(dice_() % (uint32_t)n); }
static float unit(void) { return (float)dice_() * (1.0f / 16777216.0f); }
static uint32_t hash(uint32_t x) { x = (x ^ (x >> 15)) * 2246822519u; x = (x ^ (x >> 13)) * 3266489917u; return x ^ (x >> 16); }
static float sine(uint32_t p)
{
	const float x = (float)(int32_t)p * (1.0f / 2147483648.0f), a = x < 0.0f ? -x : x;
	return 4.0f * x * (1.0f - a);
}
static float ease(float x, float to, float most) { return x < to - most ? x + most : x > to + most ? x - most : to; }

int side_has(int h) { return SIDES[h & 15].bpm != 0; }
int side_over(int h) { return OVER_A(h) != 0; }
static const side_row *named_(int h) { const side_row *r = row_of(h < 16, h & 15); return r ? r : SIDES; }
int qd_side_has(int h) { return h < 16 ? side_has(h) : side_over(h & 15); }
const char *qd_side_name(int h, int scale_) { return scale_ ? named_(h)->scale : named_(h)->name; }
int qd_side_number(int h, int k)
{
	const side_row *r = named_(h);
	return k == 0 ? r->key : k == 1 ? r->prog : k == 2 ? r->bpm : r->n;
}

/* ---- notes ---- */
static int key_(void) { return (B.r->key + B.shift) % 12; }
static int shifted(int note) { return note + (B.shift > 6 ? B.shift - 12 : B.shift); }
static const chord_def *chord(int i) { return &PROG(B.r->prog)[(unsigned)i % (unsigned)CHORDS_IN(B.r->prog)]; }
static const chord_def *chord_now(void) { return chord(vw.prog == B.r->prog ? vw.chord : 0); }
static uint16_t scale(void)
{
	static const chord_def *of;             /* (kept: every note asks) */
	static uint16_t m;
	if (B.r->mask)
		return B.r->mask;
	const chord_def *c = chord_now();
	if (c != of) {
		of = c;
		m = 0;
		for (int i = 0; i < 5; i++)
			m |= (uint16_t)(1u << c->pc[i]);
	}
	return m;
}
static int up_scale(int note, int steps)
{
	const uint16_t m = scale();
	const int d = steps < 0 ? -1 : 1;
	int p = (note + 120 - key_()) % 12;
	for (int n = steps * d; n > 0;) {
		note += d;
		p = p + d < 0 ? 11 : p + d > 11 ? 0 : p + d;
		n -= m >> p & 1;
	}
	return note;
}
static int near_scale(int note)
{
	const uint32_t m = scale(), p = (uint32_t)(note + 120 - key_()) % 12u + 12u;
	for (int d = 0; d < 6; d++) {
		if (m >> (p - (uint32_t)d) % 12u & 1u)
			return note - d;
		if (m >> (p + (uint32_t)d) % 12u & 1u)
			return note + d;
	}
	return note;
}
static int into(int note, int lo, int hi)
{
	while (note > hi)
		note -= 12;
	while (note < lo)
		note += 12;
	return note;
}
static int root_of(const chord_def *c, int lo, int hi) { return into(key_() + c->root, lo, hi); }
/* n notes of a chord from lo to hi, each as near as it can be to where that voice was */
static void voicing(const chord_def *c, int key, int lo, int hi, int n, int rootless, int *out)
{
	uint8_t used = 0;
	int last = lo - 3;
	for (int v = 0; v < n; v++) {
		const int at = lo + (hi - lo) * (2 * v + 1) / (2 * n), was = B.was[v] ? B.was[v] : at;
		int best = 999, pick = -1, note = last + 3;
		for (int i = 0; i < 5; i++) {
			if ((used >> i & 1) || (rootless && c->pc[i] == c->root))
				continue;
			for (int x = last + 3 + (key + c->pc[i] + 120 - last - 3) % 12; x <= hi; x += 12) {
				const int d = 2 * (x > at ? x - at : at - x) + (x > was ? x - was : was - x);
				if (d < best || (d == best && x < note)) {
					best = d;
					pick = i;
					note = x;
				}
			}
		}
		for (int i = 0; i < 5 && pick >= 0; i++)
			used |= (uint8_t)((c->pc[i] == c->pc[pick]) << i);
		last = pick >= 0 ? note : last;
		out[v] = pick >= 0 ? note : 0;
	}
	for (int v = 0; v < n; v++)
		B.was[v] = (uint8_t)out[v];
}
/* how far this lean goes, in steps of the scale: an octave, a seventh or a fifth, never the same twice running */
static int lean_(void)
{
	static const uint8_t HOW[3] = {7, 4, 6};
	int s;
	do
		s = HOW[dice(3)];
	while (s == B.steps);
	B.steps = (uint8_t)s;
	return s;
}

/* ---- sounding ---- */
/* whose a channel of Glag's is, 0 to 3, by what plays there: the arp's, the drums', the texture's and bass's, or the pad's */
static int part_of(int c)
{
	const int voice = pt.voice[c];         /* (a glue's kit may be on any of them) */
	if (voice == GV_KIT || voice == GV_BRUSH)
		return 1;
	for (int i = 0; i < B.r->n && (c != PIV || B.own); i++)
		if (B.r->line[i].at == c)
			return B.r->line[i].row / QD_LANES;
	return 3;
}
static void ended(int j)
{
	const int l = B.s[j].l, at = B.s[j].at, note = B.s[j].note;
	B.s[j].left = 0;
	if (at <= K3)
		gl_midi_note(at, note, 0);
	else
		air_end(j);
	if (qd_note_hook)
		qd_note_hook(l < LINES ? B.r->line[l].row : 6 + j % QD_LANES, note, 0, qd_now());
}
static void all_off(int pivots_too)
{
	for (int j = 0; j < SOUND; j++)
		if (B.s[j].left && (pivots_too || B.s[j].l < LINES))
			ended(j);
}
static int sounding(int l0, int l1)
{
	int n = 0;
	for (int j = 0; j < SOUND; j++)
		n += B.s[j].left && B.s[j].l >= l0 && B.s[j].l <= l1;
	return n;
}
static void start(int l, int at, int note, float vel, float ms)
{
	const int v = (int)(127.0f * clamp01(vel));
	int j = -1;
	if (v < 2 || note < 1)
		return;
	for (int i = 0; i < SOUND; i++)
		if (B.s[i].left && B.s[i].at == at && B.s[i].note == note)
			ended(i);
	/* (the light pad's three voices are the first three places) */
	for (int i = at == AIR ? 0 : QD_LANES; i < (at == AIR ? QD_LANES : SOUND); i++) {
		if (!B.s[i].left) {
			j = i;
			break;
		}
		if (j < 0 || B.s[i].left < B.s[j].left)
			j = i;
	}
	if (B.s[j].left)
		ended(j);
	B.s[j].l = (uint8_t)l;
	B.s[j].at = (uint8_t)at;
	B.s[j].note = (uint8_t)note;
	held_ = 1;
	B.s[j].left = (uint16_t)(ms < 30.0f ? 30.0f : ms > 60000.0f ? 60000.0f : ms);
	if (at <= K3)
		gl_midi_note(at, note, v);
	else
		air_note(j, note, v);
	const int row = l < LINES ? B.r->line[l].row : 6 + j % QD_LANES;
	vw.lane[row].glow = 1.0f;
	if (qd_note_hook && !UNHEARD(row / QD_LANES))
		qd_note_hook(row, note, v, qd_now());
#ifdef QD_DESCENTS
	beyond_note(at <= K3 ? part_of(at) : 3, note, v);
#endif
}
/* a chord's shape: between struck and swelling, whichever it is this time; a long one swells for longer */
static void shape(int at, float secs)
{
	const float x = unit(), a = 0.02f + 0.35f * x * x * secs, r = 0.5f + 0.35f * secs, up = a > 4.0f ? 4.0f : a, down = r > 4.0f ? 4.0f : r;
	if (at == AIR) {
		chr.d = 1.5f + 0.4f * secs;
		chr.s = 0.35f + 0.6f * x;
		chr.f0 = 1.0f - 0.7f * x;
		chr.f1 = 0.4f + 0.5f * x;
		chr.ft = 0.5f * secs;
		air_shape(up, down);
	} else {
		gl_held(at, up, 1.0f + 0.4f * secs, 0.35f + 0.6f * x, down, 4);
		gl_held_tone(at, 1.0f - 0.65f * x, 0.45f + 0.5f * x, 0.5f * secs);
		B.len[at] = x - 0.5f;
	}
}

/* ---- a line writes what it will play, as its loop begins ---- */
static ev *put(line *l, float at, float len, int note, int vel, int chord_)
{
	static ev none;
	if (l->n >= EVENTS || at < 0.0f || vel < 1 || note < 0)
		return &none;
	int i = l->n++;
	for (; i > 0 && (float)l->e[i - 1].at > at; i--)
		l->e[i] = l->e[i - 1];
	l->e[i] = (ev){(uint16_t)at, (uint16_t)(len > 65000.0f ? 65000.0f : len), (uint8_t)note, (uint8_t)(vel > 127 ? 127 : vel), (uint8_t)chord_, chord_ != 0};
	return &l->e[i];
}
/* one to a notes (b: always a), then nothing until it comes round. It starts on the chord, ends on its colour, and does
 * not come home. Where it goes round again, half the time it is the one before with a note changed */
static void phrase(line *l, const line_def *d)
{
	static const uint8_t LONG[8] = {4, 6, 3, 8, 6, 4, 10, 5};
	static const int8_t MOVE[8] = {1, -1, 1, -2, 2, -1, 3, -1};
	if (l->turn && l->n && dice(2)) {
		ev *e = &l->e[dice(l->n)];
		const int n = up_scale(e->note, dice(2) ? 1 : -1);
		if (n >= d->lo && n <= d->hi)
			e->note = (uint8_t)n;
		return;
	}
	const chord_def *c = chord_now();
	const int n = d->b ? d->a : 1 + dice(d->a);
	int note = l->last ? l->last : (d->lo + d->hi) / 2;
	float at = 0.0f;
	l->n = 0;
	for (int i = 0; i < n; i++) {
		const float len = (float)(LONG[dice(8)] * d->c) * (0.25f * (float)U) * (i == n - 1 ? 1.6f : 1.0f);
		if (i == 0 || i == n - 1) {
			int best = 99, pick = note;
			for (int x = d->lo; x <= d->hi; x++)
				for (int k = 0; k < 5; k++)
					if ((x + 120 - key_() - c->pc[k]) % 12 == 0 && !(i && c->pc[k] == c->root)) {
						const int far = (x > note ? x - note : note - x) + dice(4) + 2 * (x == note);
						if (far < best) {
							best = far;
							pick = x;
						}
					}
			note = pick;
		} else {
			const int x = up_scale(note, MOVE[dice(8)]);
			note = x < d->lo || x > d->hi ? up_scale(note, x < d->lo ? 1 : -1) : x;
		}
		put(l, at, 0.01f * (float)d->gate * len, note, d->vel - 14 + dice(20), 0)->first = 1;
		at += len;
	}
	l->last = (uint8_t)note;
}
static int is_lead(int i);
static void write_(int i)
{
	line *l = &B.l[i];
	const line_def *d = &B.r->line[i];
	const float len = (float)(l->len >> 16), gate = 0.01f * (float)d->gate;
	const int quick = d->len <= S(32);      /* two bars or less: it leans each time round. A longer one may come round the same */
	if (d->how != PHRASE)
		l->n = 0;
	switch (d->how) {
	case ONE: {                             /* one note: a its number, or 0 the chord's root. c: it may lean */
		int note = d->a;
		if (B.leans == 1 + i)
			B.leans = 0;
		else if (d->c && !B.leans && l->turn && dice(4) == 0) {
			const int x = up_scale(note, lean_());
			if (x <= 74) {
				note = x;
				B.leans = (uint8_t)(1 + i);
			}
		}
		put(l, 0.0f, gate * len, note, d->vel - (quick || d->c ? dice(18) : 0), 0)->first = 1;
		break;
	}
	case CHORD: {                           /* a of them a loop, b notes each; d of the row's in turn, from the c'th (d 0: the one that is on) */
		const int n = d->b & 7, up = d->a > 1 ? dice(d->a) : l->turn & 1 ? 0 : -1;
		const float swells = B.fx == SWELLS ? 0.5f : 1.0f, between = B.fx == SWELLS && !is_lead(i) ? 0.5f : 0.0f;
		const float most = 0.85f * len / (float)d->a, own = gate * (float)d->len / (float)d->a;
		for (int g = 0; g < d->a; g++) {
			const int ci = d->c + (l->turn * d->a + g) % (d->d ? d->d : 1);
			const chord_def *c = d->d ? chord(ci) : chord_now();
			int o[4], top = 0;
			voicing(c, key_(), d->lo, d->hi, n, d->b & ROOTLESS, o);
			for (int v = 0; v < n; v++)
				top = o[v] > top ? o[v] : top;
			int s = g == up ? lean_() : 0;
			s = s && up_scale(top, s) <= 74 ? s : 0;
			for (int v = 0; v < n; v++)
				if (o[v]) {
					ev *e = put(l, len * ((float)g + between) / (float)d->a + (float)(v * 3), gate > 1.0f ? swells * gate * len / (float)d->a : own < most ? own : most,
						    s ? up_scale(o[v], s) : o[v], d->vel, v ? 0 : 1 + ci % CHORDS_IN(B.r->prog));
					e->first = v == 0;
				}
		}
		break;
	}
	case PHRASE:                            /* (c: how slow) */
		phrase(l, d);
		break;
	case HITS:                              /* a table, a little off it each time. d, bits: 1 it may roll, 2 it goes no slower than half */
		for (const hit *h = d->t; h->vel; h++)
			if ((float)h->at < len && !(quick && h->at && dice(9) == 0))
				put(l, (float)h->at + (h->at ? (float)dice(9) : 0.0f), (float)U, h->note, (int)h->vel * d->vel / 100 * (dice(4) ? 10 : 7) / 10, 0);
		if (B.fx == ROLL && (d->d & 1)) {
			l->n = 0;
			for (float at = 0.0f; at < len; at += (float)(B.arg * U))
				put(l, at + (float)dice(5), (float)U, 2, (int)((0.62f + 0.38f * sine((uint32_t)(at / len * 4294967040.0f))) * 0.7f * (float)d->vel) - dice(12), 0);
		}
		break;
	case CHANCE: {                          /* a steps, b % of them play; c 1: notes, wandering; 0: a drum, d->lo, now and then d->hi. Every few turns it rests */
		static const int8_t MOVE[8] = {2, -1, 1, -2, 3, -3, 1, -1};
		const uint32_t s0 = B.seed * 2654435761u + (uint32_t)i * 977u + (B.fx == ANEW ? B.arg * 7919u : 0u);
		const int lean = dice(d->a), rest = 3 + (int)(hash(s0 ^ 0x55u) % 3u);
		int note = near_scale((d->lo + d->hi) / 2);
		if (l->turn % rest == rest - 1)
			break;
		for (int s = 0; s < d->a; s++) {
			const uint32_t x = hash(s0 + (uint32_t)s);
			int play_ = (int)(x % 100u) < d->b, n = (x >> 12 & 3u) ? d->lo : d->hi;
			if (d->c) {
				const int y = up_scale(note, MOVE[x >> 8 & 7u]);
				n = note = y < d->lo || y > d->hi ? up_scale(note, -MOVE[x >> 8 & 7u]) : y;
			}
			if (s == lean && l->turn)
				play_ ^= 1;
			if (play_)              /* (a drum's first is always the drum itself) */
				put(l, len * (float)s / (float)d->a, gate * len / (float)d->a, d->c || l->n ? n : d->lo, d->vel - 22 + (int)(x >> 16 & 31u), 0)->first = 1;
		}
		break;
	}
	case ANSWER: {                          /* line a's last b notes, c semitones down, or turned over */
		const line *f = &B.l[d->a];
		const int over = dice(3) == 0, n = f->n < d->b ? f->n : d->b, j = f->n - n, late = B.fx == LATER || B.fx == CANON ? B.arg * U : 0, hi = d->hi - (B.fx == LATER ? B.arg / 2 : 0);
		for (int x = 0; x < n; x++) {
			const ev *e = &f->e[j + x], *z = &f->e[j];
			const int note = over ? 2 * z->note - e->note : e->note;
			put(l, (float)(e->at - z->at + late), gate * 4.0f * (float)U, near_scale(into(up_scale(near_scale(note), B.fx == CANON) - d->c, d->lo, hi)), d->vel, 0)->first = 1;
		}
		break;
	}
	case WALK: {                            /* a chords, d of the row's in turn: each one's root, and (b) two steps into the next */
		const float each = len / (float)d->a;
		for (int g = 0; g < d->a; g++) {
			const int ci = (l->turn * d->a + g) % d->d, r0 = root_of(chord(ci), d->lo, d->hi), r1 = root_of(chord((ci + 1) % d->d), d->lo, d->hi), from = r1 > r0 ? -1 : 1;
			const float at = (float)g * each;
			if (B.fx == WALKS) {    /* in two, in four */
				const int x[4] = {r0, near_scale(r0 + (r1 - r0) / 3 + (r1 - r0 < 3 && r1 - r0 > -3 ? 4 : 0)), up_scale(near_scale(r1), 2 * from), r1 + from};
				for (int s = 0; s < 4; s++)
					put(l, at + each * 0.25f * (float)s, 0.21f * each, x[s], d->vel - (s ? 16 : 0), s ? 0 : 1 + ci);
				continue;
			}
			put(l, at, gate * each, r0, d->vel, 1 + ci);
			if (dice(3) == 0)       /* its fifth, late and soft */
				put(l, at + 0.5f * each, 0.2f * each, into(r0 + 7, d->lo, d->hi + 5), d->vel - 26, 0);
			if (d->b) {
				put(l, at + each - 7.8f * (float)U, 3.4f * (float)U, up_scale(near_scale(r1), 2 * from), d->vel - 18, 0);
				put(l, at + each - 3.8f * (float)U, 3.2f * (float)U, r1 + from, d->vel - 12, 0);
			}
		}
		break;
	}
	default:
		break;
	}
}
/* its row in the view: sixteen places for the whole loop */
static void show(int i)
{
	const line_def *d = &B.r->line[i];
	const line *l = &B.l[i];
	qd_lane_view *v = &vw.lane[d->row];
	const ev *e = d->how == TABLE ? d->t : l->e;
	v->starts++;
	for (int s = 0; s < QD_MAXSTEPS; s++) {
		v->on[s] = 0;
		v->note[s] = 60;
	}
	for (int n = 0; n < l->n; n++) {
		const unsigned s = (unsigned)e[n].at * 16u / ((l->len >> 16) + 1u);
		if (s < 16u) {
			v->on[s] = 1;
			v->note[s] = e[n].note ? e[n].note : 40;
		}
	}
}
/* a line's loop begins: the row's length, or what the rocker's stop has made of it */
static void begin(int i)
{
	line *l = &B.l[i];
	const line_def *d = &B.r->line[i];
	uint32_t len = d->len;
	const uint32_t arg = B.arg;
	if (B.fx == GAP && (d->how == CHORD || d->how == HITS))
		len = arg * 16u * U * (d->how == CHORD ? d->a : 1u);
	else if (B.fx == SWELLS && d->how == CHORD)
		len = 2u * arg * U * d->a;      /* (one line's swells between the other's) */
	else if (B.fx == ANEW && d->how == CHANCE)
		len = len / d->a * (3u + hash(B.seed + (uint32_t)i * 31u + arg) % 11u);
	else if (B.fx == CANON && d->how == ANSWER)
		len = B.r->line[d->a].len;
	else if (B.fx == WALKS && d->how == WALK)
		len = (4u * arg * U + U / 3u) * d->a;
	else if (B.fx == CUT && d->how == TABLE)
		len = arg * U;
	else if (B.fx == ROLL && (d->d & 1) && d->how == HITS)
		len = 16u * arg * U;
	l->len = len << 16;
	l->i = 0;
	if (d->how == TABLE)
		l->n = d->a;
	else
		write_(i);
	show(i);
}

/* ---- playing ---- */
static const move *now_(void) { return B.stop == NO ? &STILL : &B.r->at[B.stop]; }
static int is_lead(int i) { return i == B.r->lead; }
/* a line's own pace, in sixteenths of x1: the stop's; but the chords change no slower than at 1/4 and no faster than at
 * x1. A harbor that is sparse already slows less. (Where the stop's move sets the time itself, it is that) */
static int pace_(int i)
{
	static const uint8_t N[2][5] = {{2, 4, 8, 32, 64}, {6, 8, 11, 32, 64}};
	const line_def *d = &B.r->line[i];
	const int n = B.stop == NO ? 16 : N[B.r->calm][B.stop];
	if (B.fx == GAP || B.fx == SWELLS || B.fx == WALKS)
		return 16;
	if (B.fx == CUT)
		return n / 2;
	if (d->how == CHORD || is_lead(i))
		return n < 4 ? 4 : n > 16 ? 16 : n;
	return d->how == HITS && (d->d & 2) && n < 8 ? 8 : d->how == ANSWER && n < 11 ? 11 : n;
}
static float slower(int i) { return 16.0f / (float)pace_(i); }
static int resting(void) { return tick - B.drop < B.back - B.drop; }
/* what another line's note sets off: a its number, b how often, c 0 a note, 1 a chord (d: how many notes), 2 the root */
static void set_off(int by, float vel)
{
	for (int i = 0; i < B.r->n; i++) {
		const line_def *d = &B.r->line[i];
		if (d->how != SET_OFF || d->a != by || B.l[i].level < 0.03f || (now_()->off >> i & 1) || dice(100) >= d->b)
			continue;
		const float ms = (B.fx == SWELLS ? (float)(B.arg * U) : (float)d->len) * (1.0f / (float)U) * beat_ms() * 0.25f * (float)now_()->ring * (B.r->lead == by ? slower(by) : 1.0f);
		const float v = (1.0f / 127.0f) * (float)d->vel;
		if (d->c == 1) {
			int o[4];
			if (sounding(i, i))
				continue;
			voicing(chord_now(), key_(), d->lo, d->hi, d->d & 7, d->d & ROOTLESS, o);
			shape(d->at, 0.001f * ms);
			for (int n = 0; n < (d->d & 7); n++)
				start(i, d->at, o[n], v, ms);
		} else
			start(i, d->at, d->c == 2 ? root_of(chord_now(), d->lo, d->hi) : near_scale(d->lo + dice(d->hi - d->lo)), v * (0.6f + 0.4f * vel), ms);
	}
}
static void play(int i, const ev *e)
{
	const line_def *d = &B.r->line[i];
	const move *m = now_();
	const int bass = B.r->bass >> i & 1, table = d->how == TABLE;
	const float ms = (float)e->len * (1.0f / (float)U) * beat_ms() * slower(i) * 0.25f * (float)m->ring;
	float vel = (float)(table ? e->vel * d->vel / 100 : e->vel) * (1.0f / 127.0f);
	if (is_lead(i) && e->chord) {           /* the harmony moves, whether the line is heard or not */
		vw.chord = (uint8_t)(e->chord - 1);
		if (side.out > 0.0f)
			set_off(i, vel);
	}
	if (B.l[i].level < 0.03f || (m->off >> i & 1) || side.out <= 0.0f || (resting() && !is_lead(i) && !bass && !table))
		return;
	if (m->keep < 100 && dice(100) >= m->keep && !(bass && e->first))
		return;
	if (tick - B.back < 2u && B.back != B.drop)
		vel *= 1.15f;                   /* (the return) */
	if (B.stop == 3 || B.stop == 4)         /* more of them, each softer */
		vel *= B.stop == 3 ? 0.85f : 0.70f;
	if (d->at == KIT) {
		for (int k = e->note; k; k = DR[k].with)
			drum_hit(d->row % QD_LANES, &DR[k], 0.0f, vel * B.l[i].level, 0.25f * (float)m->ring, 1.0f);
		vw.lane[d->row].glow = 1.0f;
		if (qd_note_hook && !UNHEARD(1)) {
			qd_note_hook(d->row, 35 + e->note, (int)(127.0f * clamp01(vel)), qd_now());
			qd_note_hook(d->row, 35 + e->note, 0, qd_now() + 60u);
		}
	} else {
		const uint8_t voice = d->at <= K3 ? B.r->ch[d->at].voice : 0;
		int note = e->note ? e->note : root_of(chord_now(), d->lo, d->hi);
		if (voice != GV_BRUSH && voice != GV_KIT) {
			if (table || (d->how == ONE && e->note))
				note = shifted(note);
			note += (bass ? 0 : m->up) + (table ? d->c : 0);
			/* two that are too low together: this one goes up an octave */
			for (int j = 0; j < SOUND && !bass && !table && note < 52; j++)
				if (B.s[j].left && B.s[j].l != i && B.s[j].note != note && B.s[j].note < 52 && note - B.s[j].note < 7 && B.s[j].note - note < 7)
					note += 12;
			while (!table && note > 74)
				note -= 12;
		} else if (voice == GV_KIT && vel > 0.5f && dice(4) == 0)
			B.thrown = 300;
		if (d->how == ONE && d->c && sounding(0, 6) >= (B.fx == LOCK ? 7 : 4 + (int)(3.0f * B.sl[2] + 0.2f)))
			return;                 /* (Long Notes: four of its seven at once; more with F3) */
		if (e->first && (d->how == CHORD || (d->how == ONE && !bass))) {
			shape(d->at, 0.001f * ms);
			if (d->gate > 100 && d->at <= K3) {
				B.sw_at[d->at] = 0;
				B.sw_len[d->at] = (uint16_t)(ms > 60000.0f ? 60000.0f : ms);
			}
		}
		start(i, d->at, note, d->at == AIR ? vel * B.l[i].level : vel, table && d->d && ms > 100.0f * (float)d->d ? 100.0f * (float)d->d : ms);
	}
	if (!is_lead(i))
		set_off(i, vel);
}
/* a ms of the clock's: u units at x1, in 1/65536 */
void side_play(uint32_t u)
{
	if (side.busy && side.t < 48)
		return;
	for (int i = 0; i < B.r->n; i++) {
		line *l = &B.l[i];
		const line_def *d = &B.r->line[i];
		if (d->how == SET_OFF)
			continue;
		if (l->wait > 0) {
			if (side.busy && d->how != HITS && d->how != CHANCE && (side.t < 52 || (d->at == PIV && side.t < 60)))
				continue;       /* (the drums come in under the second pivot, the rest as it fades) */
			l->wait -= (int32_t)(u >> 8);
			if (l->wait > 0)
				continue;
			l->pos = 0;
			begin(i);
			l->turn++;
		}
		l->pos += (uint32_t)((uint64_t)u * (uint32_t)pace_(i) >> 4);
		const ev *e = d->how == TABLE ? d->t : l->e;
		const uint32_t late = B.r->bass >> i & 1 ? 0u : (uint32_t)((float)((now_()->late + B.r->late) * U) / beat_ms()) << 16;
		while (l->i < l->n && ((uint32_t)e[l->i].at << 16) + late <= l->pos)
			play(i, &e[l->i++]);
		if (l->pos >= l->len && !((B.fx == LOCK || B.fx == LOCK_GAP) && !is_lead(i))) {
			l->pos -= l->len;
			begin(i);
			l->turn += l->turn < 240 ? 1 : -119;    /* (a loop's own count of chords goes on evenly) */
		}
	}
}
/* everything begins again on this bar line, one line so many sixteenths after another */
static void together(int gap)
{
	for (int i = 0; i < B.r->n; i++)
		if (!is_lead(i) || B.fx == SWELLS) {
			B.l[i].wait = 1 + i * (gap * U + 1) * 256;   /* (a few ms between them at least) */
			B.l[i].i = B.l[i].n;
		}
}
/* a line that has another length now goes on from as far in as it was */
static void again(int i)
{
	line *l = &B.l[i];
	const line_def *d = &B.r->line[i];
	if (d->how == SET_OFF || l->wait > 0)
		return;
	const float in = (float)l->pos / (float)l->len;
	l->turn--;
	begin(i);
	l->turn++;
	l->pos = d->how == TABLE ? l->pos % l->len : (uint32_t)(in * (float)l->len);
	const ev *e = d->how == TABLE ? d->t : l->e;
	while (l->i < l->n && ((uint32_t)e[l->i].at << 16) < l->pos)
		l->i++;
}
/* with F4 up: do two loops end within two bars, and together? Then the rest drops out before it, and returns on it */
static void meeting(void)
{
	const float d = B.sl[3];
	if (d < 0.35f || B.fx != NOTHING || (int32_t)(B.back - tick) > 0 || tick - B.back < 64u)
		return;
	for (int i = 0; i < B.r->n; i++)
		for (int j = i + 1; j < B.r->n; j++) {
			const line *a = &B.l[i], *b = &B.l[j];
			if (B.r->line[i].how == SET_OFF || B.r->line[j].how == SET_OFF || a->level < 0.1f || b->level < 0.1f || a->wait > 0 || b->wait > 0)
				continue;
			const float x = (float)((a->len - a->pos) >> 16) * (1.0f / (float)U), y = (float)((b->len - b->pos) >> 16) * (1.0f / (float)U);
			if (x - y < 1.6f && y - x < 1.6f && x > 12.0f && x < 32.0f) {
				B.back = tick + (uint32_t)(x < y ? x : y);
				B.drop = B.back - (uint32_t)(4.0f + 8.0f * d);
				return;
			}
		}
}

/* ---- the way over: four bars ---- */
static uint16_t turned(uint16_t m, int key) { return (uint16_t)((m << key | (m & 0xFFFu) >> (12 - key)) & 0xFFFu); }
static uint16_t notes_of(const side_row *r, int h)      /* a harbor's scale, over C */
{
	const int p = r ? r->prog : qd_harbor_at(h)->prog;
	uint16_t m = r ? r->mask : 0;
	for (int c = 0; c < CHORDS_IN(p) && !(r && r->mask); c++)
		for (int i = 0; i < 5; i++)
			m |= (uint16_t)(1u << PROG(p)[c].pc[i]);
	return turned(m, r ? r->key : qd_harbor_at(h)->key);
}
static uint16_t notes_now_(void)        /* and those of the one that plays */
{
	if (side.on && DESCENT(B.r) && ds.st > DS_LEAVING)      /* (down in the dark) */
		return turned(B.r->mask2, ds.key);
	return notes_of(side.on ? B.r : 0, side.on ? B.h : chr.now);
}
static int bits(uint16_t m) { int n = 0; for (; m; m &= (uint16_t)(m - 1)) n++; return n; }
/* the first belongs to both keys, as far as it can; the second leads into the new one: its fifth, suspended, if that is in it */
static void pivots(uint16_t from, uint16_t next, int key)
{
	static const uint8_t KIND[4][5] = {{0, 2, 3, 7, 10}, {0, 2, 4, 7, 11}, {0, 3, 5, 7, 10}, {0, 2, 5, 7, 10}};
	static const char *const ON[12] = {"I", "\xe2\x99\xad" "II", "II", "\xe2\x99\xad" "III", "III", "IV", "\xe2\x99\xaf" "IV", "V", "\xe2\x99\xad" "VI", "VI", "\xe2\x99\xad" "VII", "VII"};
	static const char *const AS[4] = {"m9", "maj9", "m11", "9sus"};
	static const uint8_t LIKES[2][12] = {{0, 2, 3, 2, 1, 4, 0, 1, 4, 2, 3, 0}, {0, 5, 0, 0, 0, 2, 0, 12, 0, 0, 6, 0}};
	int first = -1;
	for (int p = 0; p < 2; p++) {
		int best = -1, at = 0;
		for (int n = 0; n < 48; n++) {
			uint16_t m = 0;
			for (int i = 0; i < 5; i++)
				m |= (uint16_t)(1u << (key + n / 4 + KIND[n % 4][i]) % 12);
			const int x = (p ? 0 : 8 * bits(m & from)) + 8 * bits(m & next) + LIKES[p][n / 4];
			if (x > best && n != first) {
				best = x;
				at = n;
			}
		}
		first = at;
		chord_def *c = &pivot_[p];
		c->root = (uint8_t)(at / 4);
		for (int i = 0; i < 5; i++)
			c->pc[i] = (uint8_t)((at / 4 + KIND[at % 4][i]) % 12);
		char *t = pname[p];
		for (const char *s = ON[at / 4]; *s;)
			*t++ = *s++;
		for (const char *s = AS[at % 4]; *s;)
			*t++ = *s++;
		*t = 0;
		c->name = pname[p];
		c->bars = 2;
	}
}
static void pivot(int p, float vel)
{
	int o[4];
	memset(B.was, 0, sizeof B.was);
	voicing(&pivot_[p], side.key, 48, 69, 4, 0, o);
	for (int v = 0; v < 4; v++)             /* (rolled: one every 5 ms) */
		B.piv[v] = (uint8_t)o[v];
	B.piv_vel = vel;
	B.piv_n = 1;
}
static void pivot_row(float x)
{
	static const float ROW[GL_NCP] = {[CP_LEVEL] = 0.55f, [CP_TONE] = 0.34f, [CP_LENGTH] = 0.7f, [CP_ACTIVITY] = 0.5f, [CP_REGISTER] = 0.5f, [CP_CHAR] = 0.3f, [CP_ECHO] = 0.75f, [CP_VERB] = 0.75f, [CP_PAN] = 0.5f};
	pt.voice[PIV] = GV_RHODES;
	for (int i = 0; i < GL_NCP; i++)
		pt.ch[PIV][i] = ROW[i];
	pt.ch[PIV][CP_LEVEL] *= x;
}
/* a harbor or a side is wanted that is not here. The harbor is the corner the sliders are at or on their way to; one a
 * mix has touched counts, though it is off again */
static int wanted(void)
{
	const int c = sea_corner(), here = side.on ? B.h : chr.now;
	if (c >= 0)
		side.at = (uint8_t)c;
	else if (vw.path != QP_MIX || side.at == NO)
		side.at = (uint8_t)here;
	const side_row *r = row_of(panel_side(), side.at);
	/* (and a descent that has let go begins again once the rocker is back) */
	return side.on ? r != B.r || (DESCENT(B.r) && ds.on && ds.st != DS_BRIGHT && vw.stop > -2) : r != 0;
}
static void go(uint32_t k)
{
	const int h = side.at;
	const side_row *r = B.next = row_of(panel_side(), h);
	side.key = r ? r->key : qd_harbor_at(h)->key;
	pivots(notes_now_(), notes_of(r, h), side.key);
	side.busy = 1;
	side.soon = 0;
	side.k0 = k;
	side.t = 0;
	B.to = vw.to = (uint8_t)h;
	B.to_side = r != 0;
	vw.side_to = r == &SIDES[h];
	B.b0 = vw.bpm;
	vw.due = NO;
	vw.turn = 1;
	if (side.on) {
		vw.key = side.key;
		vw.prog = QP_PIVOT;
		vw.chord = 0;
	}
	pivot(0, 0.62f);
}
static void middle(void)                /* the new key */
{
	vw.key = side.key;
	vw.prog = QP_PIVOT;
	vw.chord = 1;
	pivot(1, 0.58f);
}
static void load(int h)
{
	all_off(0);
	ds_leave();
	const side_row *r = B.r = B.next;
	vw.side = r == &SIDES[h];
	B.h = vw.chr = vw.harbor = chr.now = (uint8_t)h;
	vw.entries++;
	memset(B.l, 0, sizeof B.l);
	for (int l = 0; l < QD_ALL; l++) {
		memset(&vw.lane[l], 0, sizeof vw.lane[l]);
		vw.lane[l].len = QD_MAXSTEPS;
		vw.lane[l].div = 1;
	}
	for (int i = 0; i < r->n; i++) {
		B.l[i].wait = 1 + r->line[i].off * 256;
		B.l[i].len = (uint32_t)r->line[i].len << 16;
	}
	for (int c = 0; c < GL_NCH; c++) {
		if (c != PIV)
			pt.voice[c] = r->ch[c].level > 0.0f ? r->ch[c].voice : GV_MARIMBA;
		B.sw_len[c] = 0;
		B.swell[c] = 1.0f;
		B.len[c] = 0.0f;
		gl_held(c, 0.012f, 0.5f, 0.75f, 1.5f, 4);
		gl_held_tone(c, 1.0f, 1.0f, 1.0f);
	}
	air_wear(r->air);
	B.own = B.shift = B.leans = B.bars = 0;
	side.fifth = 0;
	B.drop = B.back = tick - 100u;
	memset(B.was, 0, sizeof B.was);
}
static void to_stop(void)               /* the rocker has moved */
{
	const int s = vw.stop, was = B.fx;
	B.stop = (uint8_t)(s == 0 ? NO : s < 0 ? s + 3 : s + 2);
	B.fx = now_()->fx;
	B.arg = now_()->arg;
	B.bar = 0;
	B.again = B.fx == LOCK || B.fx == LOCK_GAP || B.fx == SWELLS || was == LOCK || was == LOCK_GAP;
	if (B.own && B.r->ch[PIV].level > 0.0f)
		pt.voice[PIV] = B.fx == BOW ? GV_CELLO : B.r->ch[PIV].voice;
	B.redo = (uint16_t)((1u << B.r->n) - 1u);
	ds_rock(s);
}
/* side A's step, before anything else of it: is there a flip? */
void side_a(uint32_t k)
{
	const uint32_t s = k % 16u;
	if (!side.busy) {
		if (s == 12u && !side.soon && sea.to == NO && !chr.glue && !drama_waits() && wanted()) {
			side.soon = 1;          /* (the pivots' voice takes a sixteenth to change) */
			gl_held(PIV, 0.012f, 0.5f, 0.75f, 1.5f, 4);
			patch_soon();
			if (noir.on)
				gl_cross_give(1 << PIV);
		} else if (s == 0u && side.soon) {
			if (wanted())
				go(k);
			side.soon = 0;
		}
		return;
	}
	side.t = (int)(k - side.k0);
	vw.turn = (uint8_t)(side.t >= 48 ? 4 : 1 + side.t / 16);
	if (B.to_side) {
		if (side.t == 22)
			pivot(0, 0.34f);
		side.take = side.t >= 32;
	} else if (side.t >= 72) {              /* (A is back, and whole) */
		side.busy = 0;
		side.a = 1.0f;
		vw.to = vw.side_to = NO;
		vw.turn = 0;
		vw.changes++;
		part_again(PIV);
	}
}
static void take_(void)
{
	side.take = 0;
	parts_off();
	guest_leave();
	noir_init();
	saws_end(1.0f);
	drama_init(vw.seed);
	gl_world(GW_PUMP, 0.0f);
	for (int q = 0; q < QD_QUADS; q++) {
		fs[q] = fader[q] = 0.0f;
		gain[q] = 1.0f;
	}
	sea.hammer = 0.0f;
	vw.glue = vw.guest = vw.noir = vw.lean = 0;
	side.on = 1;
	side.out = B.dry = B.chop = B.eat = 1.0f;
	B.head = B.build = 0;
	B.sink = 0.0f;
	B.seed += 7919u + vw.seed;
	B.rng = hash(B.seed) | 1u;
	for (int c = 0; c < GL_NCH; c++) {
		B.w[c].ph = dice_() << 8;
		B.w[c].rate = B.w[c].to = 0.08f;
		B.gain[c] = 1.0f;
	}
	for (int i = 0; i < 4; i++)
		B.sl[i] = vw.x[i];
	load(B.to);
	to_stop();
}
void side_take(void)                    /* and now it is side B's */
{
	take_();
	middle();
}
/* the instrument begins in harbor h: at once, if that is one of side A's that this plays */
int side_begin(int h)
{
	const side_row *r = OVER_A(h);
	if (!r || row_of(panel_side(), h) != r)
		return 0;
	B.next = r;
	B.to = side.at = (uint8_t)h;
	take_();
	B.own = 1;
	vw.key = r->key;
	vw.prog = r->prog;
	vw.chord = 0;
	vw.bpm = (float)r->bpm;
	ds_enter(r->ds - 1, vw.bpm);
	return 1;
}
#ifdef QD_DESCENTS
static void ds_heard(int ch, int note, int vel, int kind);
#endif
static void hand_back(void)             /* Glag's channels, as side A expects them */
{
	for (int c = 0; c < GL_NCH; c++) {
		gl_held(c, 0.012f, 0.5f, 0.75f, 1.5f, 4);
		gl_held_tone(c, 1.0f, 1.0f, 1.0f);
		gl_ch_gain(c, 1.0f);
		gl_ch_dry(c, 1.0f);
	}
	if (B.head)
		gl_perform(B.head == 4 ? GF_HOLD_VERB : GF_HEAD, 0.0f);
	B.head = 0;
	ds_head(0);
	ds_leave();
	side.on = vw.side = 0;
	side.dirt = 0.0f;
}
/* the power is back on after standby, or for the first time: side A, whole */
void side_init(void)
{
	if (side.on || side.busy) {
		all_off(1);
		hand_back();
		for (int q = 0; q < QD_QUADS; q++)
			part_again(q);
	}
	ds_off();
	side.busy = side.soon = side.take = 0;
	side.a = 1.0f;
	vw.side = 0;
	vw.side_to = side.at = NO;
	B.r = SIDES;
#ifdef QD_DESCENTS
	ds_note = ds_heard;
#endif
}
void side_seed(uint32_t seed)           /* "••" + PLAY: every line anew, in its own voice and range */
{
	B.seed = hash(seed);
	B.rng = B.seed | 1u;
	for (int i = 0; i < B.r->n; i++) {
		B.l[i].n = 0;
	}
	B.redo = (uint16_t)((1u << B.r->n) - 1u);
	if (DESCENT(B.r))
		ds_roll(B.seed);
}
/* a sixteenth begins on side B */
void side_step(uint32_t k)
{
	const uint32_t s = k % 16u;
	const side_row *r = B.r;
	if (s % 4u == 0u && time_due()) {
		time_take();
		to_stop();
	}
	if (side.busy) {
		side.t = (int)(k - side.k0);
		vw.turn = (uint8_t)(side.t >= 48 ? 4 : 1 + side.t / 16);
		if (side.t == 22)
			pivot(0, 0.34f);
		if (side.t == 32) {
			if (B.to_side) {
				load(B.to);
				to_stop();
			}
			middle();
		}
		if (side.t == 42)
			pivot(1, 0.40f);
		if (side.t == 47 && !B.to_side) {       /* back to side A, from the next bar line */
			all_off(0);
			hand_back();
			side.a = 0.0f;
			sea_land(B.to, k + 1u);
			return;
		}
		if (side.t == 47 && DESCENT(r))         /* (its first note falls a sixteenth later) */
			ds_enter(r->ds - 1, (float)r->bpm);
		if (side.t == 58 && B.to_side) {        /* (the second pivot has rung out) */
			for (int j = 0; j < SOUND; j++)
				if (B.s[j].left && B.s[j].l == LINES)
					ended(j);
			B.own = 1;
			pt.voice[PIV] = r->ch[PIV].level > 0.0f ? B.fx == BOW ? GV_CELLO : r->ch[PIV].voice : GV_MARIMBA;
		}
		if (side.t >= 64) {
			side.busy = 0;
			vw.to = vw.side_to = NO;
			vw.turn = 0;
			vw.changes++;
			vw.key = DESCENT(r) ? ds.key : (uint8_t)key_();
			vw.prog = r->prog;
			vw.chord = 0;
		}
		return;
	}
	if (s == 12u) {
		side.soon = (uint8_t)wanted();
		vw.due = side.soon ? side.at : NO;
	} else if (s == 14u && side.soon) {
		B.own = 0;
		pt.voice[PIV] = GV_RHODES;
	} else if (s == 0u) {
		if (side.soon && wanted()) {
			go(k);
			return;
		}
		if (side.soon) {
			side.soon = 0;
			vw.due = NO;
			B.own = 1;
			pt.voice[PIV] = r->ch[PIV].level > 0.0f ? r->ch[PIV].voice : GV_MARIMBA;
		}
		B.bar++;
		if (r->every && ++B.bars >= r->every) {
			B.bars = 0;
			vw.chord = (uint8_t)((vw.chord + 1) % CHORDS_IN(r->prog));
		}
		B.shift = side.fifth;
		vw.key = DESCENT(r) ? ds.key : (uint8_t)key_();
		if (r->gaps && dice(r->gaps) == 0 && B.fx == NOTHING) {
			B.drop = tick;
			B.back = tick + 8u + 8u * (uint32_t)dice(2);
		}
		if (!DESCENT(r))
			meeting();
		if (B.again || ((B.fx == LOCK || B.fx == LOCK_GAP) && B.bar % (B.arg >> 4) == 0)) {
			if (B.again)
				B.bar = 0;
			if (!(B.fx == LOCK_GAP && B.bar % 4u == 3u))
				together(B.fx == LOCK || B.fx == LOCK_GAP ? B.arg & 15 : 0);
			B.again = 0;
		}
	}
	if (B.build != vw.build) {              /* FFWD let go: a beat of nothing, then every loop from its start */
		B.build = vw.build;
		if (!B.build) {
			B.drop = tick;
			B.back = tick + 4u;
			for (int i = 0; i < r->n; i++) {
				B.l[i].wait = 1 + 4 * U * 256;
				B.l[i].i = B.l[i].n;
			}
		}
	}
	room_step(r->hammer * B.sl[1]);
}

/* ---- each ms, and 50 times a second ---- */
void side_held(void)                    /* the notes run out (on side A too, on the way: the pivots) */
{
	int any = 0;
	const int wait = !vw.playing && stay < 1.0f;    /* (after a stop the pads and basses wait, unheard, for PLAY) */
	for (int j = 0; j < SOUND && held_; j++)
		if (B.s[j].left && (any = 1, !(wait && (B.s[j].l >= LINES || B.r->line[B.s[j].l].row >= 2 * QD_LANES))) && --B.s[j].left == 0)
			ended(j);
	held_ = (uint8_t)any;
	if (B.piv_n && B.piv_n++ % 5u == 1u) {
		const int v = B.piv_n / 5;
		start(LINES, PIV, B.piv[v], B.piv_vel - 0.05f * (float)v, 26.0f * beat_ms());
		if (v == 3)
			B.piv_n = 0;
	}
	if (B.redo && side.on)                  /* (one line a ms: all of them at once would be too much for 2 ms) */
		for (int i = 0; i < LINES; i++)
			if (B.redo >> i & 1) {
				B.redo &= (uint16_t)~(1u << i);
				again(i);
				break;
			}
}
void side_hush(void)
{
	B.piv_n = 0;
	all_off(1);
}
void side_ms(void)
{
	side_held();
	for (int i = 0; i < 4; i++)
		B.sl[i] += (vw.x[i] - B.sl[i]) * 0.002f;
	static uint8_t lamp;
	if (!(++lamp & 3u))                     /* (the view's: a ms in four is plenty) */
		for (int l = 0; l < QD_ALL; l++)
			vw.lane[l].glow *= 0.941f;
	if (sea.punch != B.head) {              /* the punch-ins, as drama.c has them */
		if (B.head)
			gl_perform(B.head == 4 ? GF_HOLD_VERB : GF_HEAD, 0.0f);
		if (sea.punch) {
			gl_head_len(0.0f, 1.0f);
			gl_perform(sea.punch == 4 ? GF_HOLD_VERB : GF_HEAD, sea.punch == 4 ? 1.0f : (float)sea.punch);
		}
		ds_head(sea.punch);
		B.head = sea.punch;
	}
	B.dry = ease(B.dry, B.head ? 0.15f : 1.0f, 0.0425f);
	drama.dry = B.dry * side.out;
	if (DESCENT(B.r))                       /* (nothing of the one that goes, once the other is on its way) */
		ds_hands(B.sl, side.busy && side.t >= 28 && side.t < 47 ? 0.0f : drama.dry, side.fifth, resting());
	/* chopped before the echo and the reverb, which ring on over it: in sixteenths, then in thirty-seconds */
	const uint32_t s = vw.step - 1u, n = B.arg > 1 ? s << 1 | clock_ph >> 31 : s;
	B.chop = ease(B.chop, B.fx == CHOP && !((B.arg > 1 ? 0x5B6Du : 0x3737u) >> (n & 15u) & 1u) ? 0.0f : 1.0f, 0.2f);
	for (int c = 0; c < GL_NCH; c++) {
		const int piv = c == PIV && !B.own;
		const float most = B.r->ch[c].level;
		float g = B.dry * (piv ? 1.0f : most > 1.0f ? side.out * most : side.out);      /* (a voice too quiet at its loudest) */
		if (B.sw_len[c] && !piv) {      /* a chord that is all swell: up to its middle, and down again */
			const float x = (float)B.sw_at[c] / (float)B.sw_len[c], y = 4.0f * x * (1.0f - x);
			B.sw_at[c] += B.sw_at[c] < B.sw_len[c];
			B.swell[c] = ease(B.swell[c], 0.05f + 0.95f * y * y, 0.004f);
			g *= B.swell[c];
		}
		if (c >= 2 && !piv)
			g *= B.chop;
		if (stay < 1.0f && part_of(c) >= 2)     /* (basses are held too) */
			g *= stay;
#ifdef QD_DESCENTS
		g *= bey.part[part_of(c)];
#endif
		if (g != B.gain[c]) {
			B.gain[c] = g;
			gl_ch_gain(c, g);
		}
	}
}
/* sixteenths into the four bars */
static float along(void) { return (float)(int32_t)(vw.step - 1u - side.k0) + (float)(clock_ph >> 8) * (1.0f / 16777216.0f); }
/* how far open the space is on the way */
static float over(float t) { return side.busy ? ramp01(t, 0.0f, 10.0f) * (1.0f - ramp01(t, 44.0f, 63.0f)) : 0.0f; }
float side_bpm(void)
{
	const float to = B.next ? (float)B.next->bpm : (float)qd_harbor_at(B.to)->bpm;
	return B.b0 + (to - B.b0) * clamp01(along() * (1.0f / 64.0f));
}
/* side A, on the way: how loud it still is, or is again */
void side_tick_a(void)
{
	if (side.busy)
		side.a = B.to_side ? (1.0f - ramp01(along(), 0.0f, 30.0f)) * (1.0f - 0.4f * over(along())) : ramp01(along(), 48.0f, 72.0f);     /* (less of it as the echo opens: no swell) */
}
static void wash(float w)
{
	pt.g[GP_DELAY] += (0.60f - pt.g[GP_DELAY]) * w;
	pt.g[GP_REVERB] += (0.64f - pt.g[GP_REVERB]) * w;
}
void side_patch_a(void)
{
	if (!side.busy && !side.soon)
		return;
	const float t = along(), w = over(t);
	pivot_row(side.busy ? 1.0f - ramp01(t, 54.0f, 66.0f) : 0.0f);
	for (int c = 0; c < GL_NCH && side.busy; c++)
		if (c != PIV && B.to_side)
			pt.ch[c][CP_ECHO] += (0.85f - pt.ch[c][CP_ECHO]) * w;
	wash(w);
}
void side_tick(void)
{
	const side_row *r = B.r;
	const float t = along();
	const move *m = now_();
	const float b = (side.busy ? side_bpm() : DESCENT(r) && ds.on ? ds.bpm : (float)r->bpm) * drama_push();
	vw.bpm += (b - vw.bpm) * 0.1f;
	vw.bpm = vw.bpm < (float)QD_BPM_LO ? (float)QD_BPM_LO : vw.bpm > (float)QD_BPM_HI ? (float)QD_BPM_HI : vw.bpm;
	side.out = !side.busy ? 1.0f : t < 32.0f ? 1.0f - ramp01(t, 0.0f, 28.0f) : B.to_side ? 0.5f + 0.5f * ramp01(t, 48.0f, 64.0f) : 0.0f;
	sea.hard = sea.soft = sea.remix = vw.hard = vw.soft = vw.remix = 0.0f;
	int drums = X8;                         /* (at x8, a harbor with nothing but drums at home: its other lines come in) */
	for (int i = 0; i < r->n; i++)
		drums &= r->line[i].row / QD_LANES == 1 || (r->line[i].f != ALWAYS && !(B.h >> (3 - r->line[i].f) & 1));
	/* a slider the harbor has up thins its lines as it comes down; one it has down brings them in */
	for (int i = 0; i < r->n; i++) {
		const line_def *d = &r->line[i];
		const float e = 0.01f * (float)d->enter;
		float x = d->f == ALWAYS ? 1.0f : ramp01(B.sl[d->f], e, e + 0.4f);
		if (d->f != ALWAYS && (B.h >> (3 - d->f) & 1))
			x = 0.3f + 0.7f * x;
		if (drums && d->row / QD_LANES != 1 && x < 0.7f)
			x = 0.7f;
		if (DESCENT(r) && d->at == K0 && ds.st > DS_BRIGHT)     /* (in the dark its own band has that voice) */
			x = 0.0f;
		B.l[i].level = x;
		qd_lane_view *v = &vw.lane[d->row];
		v->level = m->off >> i & 1 ? 0.0f : x;
		const uint32_t pos = B.l[i].pos / ((B.l[i].len >> 4) + 1u);
		v->pos = (uint8_t)(pos > 15u ? 15u : pos);
	}
	/* the filters, each at its own pace, which changes; now and then one sputters for a second */
	for (int c = 0; c < GL_NCH; c++) {
		if (dice(150) == 0)
			B.w[c].to = 0.02f + 0.20f * unit() * unit();
		if (dice(900) == 0)
			B.w[c].shake = (uint8_t)(30 + dice(50));
		B.w[c].rate += (B.w[c].to - B.w[c].rate) * 0.02f;
		B.w[c].ph += (uint32_t)(B.w[c].rate * 85899346.0f);
		float x = sine(B.w[c].ph);
		if (B.w[c].shake)
			x += 0.5f * sine((uint32_t)B.w[c].shake-- * 480000000u);
		B.w[c].x += (x - B.w[c].x) * 0.35f;
	}
	for (int l = 0; l < QD_ALL; l++)
		vw.lane[l].lfo = clamp01(0.5f + 0.5f * B.w[l / QD_LANES].x);
	B.sink += ((B.fx == SINK ? (float)B.arg : 0.0f) - B.sink) * 0.05f;
	side.dirt = r->dirt * (1.0f + 0.4f * B.sink) * side.out;
	/* the hits as they are struck; their echoes stay */
	B.eat = ease(B.eat, B.fx == EAT ? 0.01f * (float)B.arg : 1.0f, 0.04f);
	gl_ch_dry(PIV, B.own ? B.eat : 1.0f);
	const float g = drama.dry * B.eat;
	for (int l = 0; l < QD_LANES; l++)
		drum_bus(l, g * r->bus[l][0], g * r->bus[l][1], side.out * r->bus[l][2], side.out * r->bus[l][3]);
	vw.open = 15;
	if (DESCENT(r) && ds.on && !side.busy) {
		for (int l = 0; l < QD_ALL; l++)
			if (l != 7 && l != 8)
				vw.lane[l].level = 1.0f;
		/* (out of its seven eighths it lands on a bar line of its own: from there that is everybody's) */
		const uint8_t off = (uint8_t)((ds.pos - vw.step) & 15u);
		if (ds.st > DS_LEAVING && off && !side.soon && clock_ph >> 30 == 1u)
			vw.step += off;
	}
}
/* what a descent plays, for the view: a line in the arps' rows, the bass in its own, a chord over the pads' three */
#ifdef QD_DESCENTS
static void ds_heard(int ch, int note, int vel, int kind)
{
	static struct { uint8_t ch, note; uint32_t at; } on_[QD_ALL];
	const int from = kind == 0 ? 0 : kind == 1 ? QD_LANES : kind == 2 ? 2 * QD_LANES : 3 * QD_LANES, to = kind == 2 ? from + 1 : from + QD_LANES;
	int row = -1;
	if (kind == 1)
		row = note == 36 ? 3 : note == 38 || note == 37 || note == 39 || note == 40 ? 4 : 5;
	else if (vel) {
		for (int l = from; l < to; l++)
			if (row < 0 || (!on_[l].note && on_[row].note) || (!on_[l].note == !on_[row].note && on_[l].at < on_[row].at))
				row = l;
		if (on_[row].note && qd_note_hook)
			qd_note_hook(row, on_[row].note, 0, qd_now());
		on_[row].ch = (uint8_t)ch;
		on_[row].note = (uint8_t)note;
		on_[row].at = qd_now();
	} else
		for (int l = 0; l < QD_ALL; l++)        /* (note 0: all of that channel's) */
			if (on_[l].note && on_[l].ch == ch && (!note || on_[l].note == note)) {
				if (qd_note_hook)
					qd_note_hook(l, on_[l].note, 0, qd_now());
				on_[l].note = 0;
			}
	if (vel && row >= 0) {
		vw.lane[row].glow = 1.0f;
		if (qd_note_hook && !UNHEARD(row / QD_LANES))
			qd_note_hook(row, note, vel, qd_now());
		beyond_note(row / QD_LANES, note, vel);
	}
}
#endif
void side_patch(void)
{
	const side_row *r = B.r;
	const float t = along(), w = over(t), d = B.sl[3];
	const float far = B.fx == FAR ? 0.01f * (float)B.arg : 0.0f, thrown = B.thrown ? 0.6f : 0.0f;
	for (int c = 0; c < GL_NCH; c++) {
		const ch_row *h = &r->ch[c];
		float *p = pt.ch[c], in = 0.0f;
		for (int i = 0; i < r->n; i++)
			if (r->line[i].at == c || (c == K3 && r->line[i].at == AIR))
				in = B.l[i].level > in ? B.l[i].level : in;
		const float f = c == 0 ? far : 0.0f, open = r->room * B.sl[2], bow = c == PIV && B.fx == BOW ? 0.30f : 1.0f;
		p[CP_LEVEL] = (h->level > 1.0f ? 1.0f : h->level) * in * (1.0f - 0.55f * f) * bow;
		p[CP_TONE] = clamp01(h->tone + h->wander * B.w[c].x + 0.08f * d - 0.25f * f);
		p[CP_LENGTH] = clamp01(h->len + (now_()->ring > 4 ? 0.25f : 0.0f) + 0.4f * B.len[c]);
		p[CP_CHAR] = h->chr;
		p[CP_ECHO] = clamp01(h->echo + 0.12f * d + 0.4f * w + 0.3f * f + (h->voice == GV_KIT ? thrown : 0.0f));
		p[CP_VERB] = clamp01(h->verb + 0.10f * d + 0.15f * w + 0.4f * f + open);
		p[CP_PAN] = clamp01(h->pan + 0.06f * B.w[(c + 1) & 3].x);
		p[CP_ACTIVITY] = p[CP_REGISTER] = 0.5f;
	}
	if (!B.own)
		pivot_row(!side.busy ? 0.0f : t < 32.0f ? 1.0f : 1.0f - ramp01(t, 48.0f, 57.0f));
	B.thrown = B.thrown > 20 ? B.thrown - 20 : 0;
	pt.g[GP_DELAY] = r->delay + 0.12f * d;
	pt.g[GP_REVERB] = r->verb + 0.10f * d + r->room * B.sl[2];
	wash(w);
	pt.space[GL_SP_ECHO] = r->echo;
}
void side_room(void) { room_ms(B.r->hammer * B.sl[1] * side.out); }
/* the dirt: the middle of what sounds, by itself, bent and laid under it. The bass stays clean */
void side_mix(float *hl, float *hr)
{
	static float lo, hi;
	const float k = 1.4f * side.dirt;
	for (int i = 0; i < 24; i++) {
		const float x = 0.5f * (hl[i] + hr[i]);
		lo += 0.100f * (x - lo);        /* 400 Hz */
		hi += 0.340f * (x - lo - hi);   /* 1600 */
		const float y = hi * (12.0f / 1.0f), z = y / (1.0f + (y < 0.0f ? -y : y)) * 0.05f * k;
		hl[i] += z;
		hr[i] += z;
	}
}

/* SPDX-License-Identifier: MIT
 * The tour of open water: Quadrants plays itself between its harbors, with several sliders partway, and writes down how hard each place is to
 * play, how loud it is, and what caused every hiccup. For the test firmware with QD_OPEN only; host/water.c runs the same code on a computer.
 * (qd_tour.h is the tour of the harbors, in the test firmware without it.)
 *
 * It moves what a hand would: the sliders, and the rocker, tapped; and "••" with one of T1 to T4 for the punch-ins. That goes to the instrument
 * alone: the power gestures read the real button, which nothing here presses. Never VOL or PLAY. It runs with the controls, on the main thread;
 * only water_load(), water_sound(), water_work() and water_audio() are the audio thread's.
 *
 * Five parts, 29 minutes, all at x1, and then again:
 *   1 places   forty, the heaviest, loudest, quietest and furthest from home of 960 played on a computer (sidec/water/sweep.c)
 *   2 drift    eight harbors, all four sliders each on a slow wave of its own, three quarters of a minute each
 *   3 hands    sliders thrown, shaken, thrown all at once, out again on the way into a harbor, the side turned over, frozen, the punch-ins
 *   4 pairs    the twelve pairs of glues, whatever they cost, on two harbors
 *   5 ladder   empty work on top, twelve points and three more every four seconds, until the sound is 6 ms behind or the load is 92 %
 *
 * T4 tapped keeps the place that plays, whoever found it; T3 writes down the last five seconds; T1 plays the kept ones, a tap each, and 60 s after
 * the last touch the tour goes on. The kept ones are lost when the power goes; their codes (QZ1) are in the log. (T1 to T4 with "••", or two at
 * once, are what they always are.) A hand on a slider or any other button has the instrument at once; that goes on 30 s after the last touch.
 *
 * Include it once, after quadrants.h, with TOUR_PRINTF set to the log's printf (no %f), TOUR_LOCK and TOUR_UNLOCK to what keeps the audio thread
 * out for a moment, TOUR_SPIN(us) to what wastes that much time, TOUR_LATE() to how late side C's notes were, ms, and TOUR_VERSION to a string. */
#ifndef QD_WATER_H
#define QD_WATER_H
#include <string.h>
#include "quadrants.h"

#ifndef TOUR_HAND
#define TOUR_HAND "12"                  /* ms of sound waiting (CONFIG_I2S_NRFX_TX_BLOCK_COUNT and one, 2 ms each) */
#endif
#define TOUR_QUIET 30000u               /* ms from the last touch until it goes on; */
#define TOUR_KEPT 60000u                /* after T1 */
#define KEPT_MOST 16
enum { WK_PLACE, WK_DRIFT, WK_THROW, WK_SHAKE, WK_ALL, WK_OUT, WK_OVER, WK_FROZEN, WK_PUNCH, WK_PAIR, WK_LADDER, WK_KEPT };
/* how long each is measured, how long it has to have been as it should first (ms), and the rocker's stop */
static const struct { const char *name; uint8_t secs; uint16_t settle; int8_t stop; } WATER_KIND[] = {
	{"place", 5, 3000, 0}, {"drift", 45, 100, 0}, {"thrown", 8, 1500, 0}, {"shaken", 8, 1500, 0}, {"all thrown", 8, 1500, 0}, {"out again", 14, 1500, 0},
	{"turned over", 12, 3000, 0}, {"frozen", 7, 4000, -4}, {"punch-ins", 16, 1500, 0}, {"pair", 6, 3000, 0}, {"ladder", 90, 500, 0}, {"kept", 0, 1000, 0}};
/* the steps: the harbor, side C or not, the sliders in hundredths, how, and with what */
typedef struct { uint8_t h : 4, side : 1, f[4], kind, a; } water_step;
#define P(h, c, f1, f2, f3, f4) {h, c, {f1, f2, f3, f4}, WK_PLACE, 0}
#define D(h, c) {h, c, {0, 0, 0, 0}, WK_DRIFT, 0}
#define R(h, c, k, a) {h, c, {60, 45, 65, 40}, WK_##k, a}
/* a pair: 1 + a texture (grains, haze, frozen) x 4 + a room or an echo (swell, remix, slice, held) */
#define PAIRS(h, c) G(h, c, 0), G(h, c, 1), G(h, c, 2), G(h, c, 3), G(h, c, 4), G(h, c, 5), G(h, c, 6), G(h, c, 7), G(h, c, 8), G(h, c, 9), G(h, c, 10), G(h, c, 11)
#define G(h, c, n) {h, c, {(h) & 8 ? 60 : 40, (h) & 4 ? 100 : 0, (h) & 2 ? 60 : 40, (h) & 1 ? 100 : 0}, WK_PAIR, n}
#define L(h, c) {h, c, {(h) & 8 ? 100 : 0, (h) & 4 ? 100 : 0, (h) & 2 ? 100 : 0, (h) & 1 ? 100 : 0}, WK_LADDER, 0}
static const water_step WATER[] = {
	/* made by sidec/water/pick.py */
	P(0, 0, 47, 22, 56, 0),    /* loud */
	P(1, 0, 33, 64, 55, 36),    /* loud */
	P(3, 0, 0, 58, 100, 34),    /* heavy */
	P(2, 0, 0, 28, 100, 33),    /* quiet */
	P(6, 0, 42, 35, 76, 73),    /* heavy */
	P(6, 0, 0, 33, 100, 0),    /* quiet */
	P(7, 0, 41, 24, 69, 33),    /* heavy */
	P(7, 0, 0, 100, 62, 58),    /* far */
	P(5, 0, 47, 45, 50, 28),    /* loud */
	P(5, 0, 0, 100, 0, 45),    /* quiet */
	P(4, 0, 0, 35, 46, 0),    /* heavy */
	P(4, 0, 56, 26, 0, 74),    /* quiet */
	P(4, 0, 76, 100, 0, 0),    /* far */
	P(4, 0, 0, 56, 67, 21),    /* far */
	P(12, 0, 59, 35, 71, 44),    /* loud */
	P(12, 0, 47, 100, 0, 0),    /* far */
	P(13, 0, 64, 52, 39, 24),    /* heavy */
	P(11, 0, 44, 0, 100, 60),    /* heavy */
	P(11, 0, 100, 30, 77, 38),    /* heavy */
	P(8, 0, 80, 44, 60, 24),    /* heavy */
	P(0, 1, 0, 57, 55, 0),    /* quiet */
	P(0, 1, 0, 63, 0, 47),    /* quiet */
	P(3, 1, 25, 58, 25, 48),    /* heavy */
	P(3, 1, 0, 63, 29, 100),    /* heavy */
	P(3, 1, 33, 70, 79, 68),    /* loud */
	P(3, 1, 78, 71, 48, 74),    /* loud */
	P(3, 1, 38, 76, 54, 53),    /* quiet */
	P(2, 1, 0, 36, 28, 58),    /* loud */
	P(2, 1, 0, 0, 35, 35),    /* loud */
	P(4, 1, 61, 52, 44, 0),    /* heavy */
	P(15, 1, 100, 100, 70, 100),    /* heavy */
	P(10, 1, 100, 74, 100, 66),    /* heavy */
	P(10, 1, 42, 72, 37, 44),    /* heavy */
	P(10, 1, 76, 78, 78, 63),    /* far */
	P(10, 1, 37, 73, 70, 25),    /* far */
	P(11, 1, 32, 73, 100, 100),    /* heavy */
	P(11, 1, 80, 69, 34, 100),    /* heavy */
	P(9, 1, 71, 39, 37, 49),    /* quiet */
	P(9, 1, 24, 44, 28, 32),    /* far */
	P(9, 1, 21, 38, 0, 100),    /* far */
	D(2, 0), D(10, 0), D(14, 0), D(15, 0), D(15, 1), D(10, 1), D(9, 1), D(4, 1),
	R(4, 1, THROW, 0), R(4, 1, SHAKE, 1), R(4, 1, ALL, 0), R(4, 1, FROZEN, 0), R(4, 1, OUT, 5), R(4, 1, OVER, 0),
	R(15, 0, THROW, 0), R(15, 0, SHAKE, 0), R(15, 0, ALL, 0), R(15, 0, FROZEN, 0), R(15, 0, PUNCH, 0), R(15, 0, OUT, 10), R(15, 0, OVER, 0),
	PAIRS(4, 1), PAIRS(15, 0),
	L(10, 0), L(15, 1)};
#undef P
#undef D
#undef R
#undef G
#undef L
#define WATER_ROWS ((int)(sizeof WATER / sizeof *WATER))
#define WATER_PARTS 5
static const uint8_t WATER_PART[WATER_PARTS + 1] = {0, 40, 48, 61, 85, 87};
_Static_assert(sizeof WATER / sizeof *WATER == 87, "the tour's parts");
static const char *const WATER_GLUE[8] = {"-", "echo", "remix", "slice", "frozen", "held", "grains", "haze"};
static const char *const WATER_PIECE[16] = {"room tone", "", "wind", "Geiger", "umbrella", "dripping", "glass", "aurora", "monolith", "fog", "tide", "off-world", "lamplight", "", "", "full bloom"};

typedef struct {
	uint16_t plan, avg, worst, way; /* tenths; way: the worst on the way there */
	uint8_t late;                   /* blocks over their time (255: as many or more) */
	uint8_t behind;                 /* the furthest it fell behind, in tenths of a ms: the sound breaks up at TOUR_HAND */
	int8_t lev, against;            /* dB; and against home */
	uint8_t glue : 3, glue2 : 3, done : 1;
	uint8_t rest : 4, lean : 3;     /* parts that sat a bar out */
	uint8_t marks;
} water_row;
static water_row water_rows[WATER_ROWS];
static qd_zone water_at[40];            /* the places, as they were when they were measured */
static qd_zone water_kept[KEPT_MOST];
/* what happens, for a hiccup's line: the last dozen changes; and the last five seconds, for T3's */
enum { CH_PART, CH_CHORD, CH_GLUE, CH_REST, CH_HARBOR, CH_IN, CH_SIDE, CH_STOP, CH_SLIDER, CH_LEAN, CH_KINDS };
static const char *const CHANGE[CH_KINDS] = {"a part changed hands", "chord", "glue", "rest", "on the way into a harbor", "in a harbor", "side", "stop", "slider", "lean"};
typedef struct { uint32_t ms; uint8_t what, n; } water_change;
typedef struct { uint8_t avg, worst; } water_tenth;     /* a tenth of a second's load, %; */
typedef struct {
	water_tenth t[50];
	uint8_t f[10][4];               /* the sliders every half second, hundredths */
	uint32_t ms;                    /* when it ends */
	uint8_t at, half;
} water_past;
static water_past PAST, HEARD;          /* as it goes; and as T3 found it */
static struct { float sum, worst, plan, behind, most, e; uint32_t n, m, late; uint8_t lean, glue, glue2, rest; } water_acc;    /* the audio thread's, taken under the lock */
static struct { float sum, worst; uint32_t n; } water_ten;
/* a hiccup: written by the audio thread while `is` is 0, read by the main one while it is 1 */
static struct { uint8_t is, load[9], behind, side, home, glue, glue2; uint16_t f[4]; uint32_t missed; } HIC;
static uint8_t water_loads[8], water_load_at;
/* asked of the audio thread, between two blocks */
static volatile uint8_t water_ask_hands, water_ask_keep, water_ask_again;     /* keep: 1 asked, 2 done; again: 1 at home, 2 at the place */
static qd_zone water_z, water_to;       /* the one just taken; the one to play */
static volatile uint16_t water_empty;   /* us of empty work a block; */
static volatile uint8_t water_choked;   /* it is over: 6 ms behind */

static struct {
	uint16_t row;                   /* the step, */
	uint8_t round;                  /* and which time round, from 1 */
	uint8_t phase;                  /* 0 to its harbor, 1 home measured, 2 to its place, 3 being measured */
	uint8_t paused, armed, caught, waiting;
	uint32_t now, was, since, good, quiet, tap, bar0;
	float f[4];
	int16_t print, from, to;        /* the table's next line, or -1; the lines it has */
	uint8_t gap, marks, known, turned, out;
	int8_t home_lev;                /* the home it is at was so loud; `known`: 1 + 16 x side + harbor, for which */
	uint16_t way;
	/* the buttons that are this firmware's own */
	uint8_t key, keys, kept, next, play, listen, flash, heard, want;
	uint32_t key_at, flash_at, wait;
	/* what changes */
	water_change last[12];
	uint32_t part;                  /* (when a part changed last) */
	uint8_t c_at, swaps, chord, glue, glue2, rest, to_, harbor, side, lean;
	int8_t stop;
	float v[4];
	uint32_t half, hic;
	/* the ladder */
	uint32_t step_at;
	uint8_t steps;
	/* a hand */
	float avg[4], ref[4];
	uint8_t away[4], warm;
} TR = {.round = 1, .print = -1};

/* ---- the audio thread's ---- */
static void water_audio(void)                   /* before each block */
{
	if (water_ask_hands) {
		water_ask_hands = 0;
		qd_hands();                     /* (from a place T1 to T4 has, or a mix, back to the sliders) */
	}
	if (water_ask_keep == 1) {
		qd_keep(&water_z);
		water_ask_keep = 2;
	}
	if (water_ask_again) {
		qd_again(&water_to, water_ask_again == 2);
		water_ask_again = 0;
	}
}
static void water_sound(const int16_t *b, int n, float gain)    /* after it: how loud, every 16th sample */
{
	float e = 0.0f;
	for (int i = 0; i < 2 * n; i += 17)     /* (left and right in turn) */
		e += (float)b[i] * (float)b[i];
	if (gain > 0.1f) {
		water_acc.e += e / (gain * gain);
		water_acc.m += (uint32_t)(2 * n + 16) / 17u;
	}
}
static void water_work(void) { if (water_empty) TOUR_SPIN(water_empty); }      /* the ladder's */
static uint8_t water_pc(float x) { return (uint8_t)(x > 2.54f ? 255.0f : 100.0f * x + 0.5f); }
static void water_load(float load)              /* after each 2 ms block: the share of its time it took */
{
	const qd_view *v = qd_look();
	water_acc.sum += load;
	water_acc.plan += v->cost;
	water_acc.worst = load > water_acc.worst ? load : water_acc.worst;
	water_acc.late += load > 1.0f;
	water_acc.behind = water_acc.behind + load > 1.0f ? water_acc.behind + load - 1.0f : 0.0f;     /* (in blocks: what one takes too long, the next ones make up for) */
	water_acc.most = water_acc.behind > water_acc.most ? water_acc.behind : water_acc.most;
	water_acc.lean = v->lean > water_acc.lean ? v->lean : water_acc.lean;
	if (v->water2 || (v->water && !water_acc.glue2)) {      /* (a pair, if there was one) */
		water_acc.glue = v->water;
		water_acc.glue2 = v->water2;
	}
	water_acc.rest |= v->rest;
	water_acc.n++;
	water_ten.sum += load;
	water_ten.worst = load > water_ten.worst ? load : water_ten.worst;
	water_ten.n++;
	if (water_empty && water_acc.behind >= 3.0f) {
		water_empty = 0;
		water_choked = 1;
	}
	if (load > 1.0f || water_acc.behind > 2.0f) {
		if (HIC.is)
			HIC.missed++;
		else {
			for (int i = 0; i < 8; i++)
				HIC.load[i] = water_loads[(water_load_at + i) & 7];
			HIC.load[8] = water_pc(load);
			HIC.behind = (uint8_t)(water_acc.behind > 12.7f ? 255.0f : 20.0f * water_acc.behind + 0.5f);
			HIC.side = v->side;
			HIC.home = v->harbor;
			HIC.glue = v->water;
			HIC.glue2 = v->water2;
			for (int i = 0; i < 4; i++)
				HIC.f[i] = (uint16_t)(1000.0f * v->v[i] + 0.5f);
			HIC.is = 1;
		}
	}
	water_loads[water_load_at] = water_pc(load);
	water_load_at = (water_load_at + 1u) & 7u;
}

/* ---- the lines ---- */
static const char *water_bits(int h)
{
	static char s[5];
	for (int i = 0; i < 4; i++)
		s[i] = (char)('0' + (h >> (3 - i) & 1));
	return s;
}
static const char *water_name(int h, int side) { return side && *WATER_PIECE[h] ? WATER_PIECE[h] : qd_harbor_at(h)->name; }
static int water_part(int r) { int p = 0; while (r >= WATER_PART[p + 1]) p++; return p; }
static unsigned at_s(uint32_t ms) { return (unsigned)(ms / 1000u); }
static void water_code(const char *what, const qd_zone *z)      /* QZ1: a place, to be played again (host/zone.c) */
{
	TOUR_PRINTF("%s QZ1|%s%c|f=%u,%u,%u,%u|stop=%d", what, water_bits(z->home), z->side ? 'C' : 'A', z->f[0], z->f[1], z->f[2], z->f[3], z->stop);
	if (z->side)                            /* (a piece of side C has a key and chords of its own) */
		TOUR_PRINTF("|key=-");
	else
		TOUR_PRINTF("|key=%u.%u.%u", z->key, z->prog, z->chord);
	TOUR_PRINTF("|bpm=%u.%u|seed=%08x", z->bpm / 10u, z->bpm % 10u, (unsigned)z->seed);
	TOUR_PRINTF("|at=%u,%u,%u,%u|glue=%s,%s|w=%u,%u,%u,%u,%u,%u,%u,%u", z->at[0], z->at[1], z->at[2], z->at[3], WATER_GLUE[z->glue & 7u], WATER_GLUE[z->glue2 & 7u], z->wave[0], z->wave[1], z->wave[2], z->wave[3],
	            z->stir[0], z->stir[1], z->stir[2], z->stir[3]);
	if (z->lev != -128)
		TOUR_PRINTF("|lev=%d,%d", z->lev, z->against == -128 ? 0 : z->against);
	TOUR_PRINTF("\n");
}
static void water_line(int r)
{
	const water_row *w = &water_rows[r];
	const water_step *s = &WATER[r];
	char how[20] = "";
	if (s->kind == WK_PAIR) {
		strcpy(how, WATER_GLUE[s->a < 4 ? 6 : s->a < 8 ? 7 : 4]);
		strcat(how, "+");
		strcat(how, WATER_GLUE[(const uint8_t[4]){1, 2, 3, 5}[s->a & 3]]);
	} else
		strcpy(how, WATER_KIND[s->kind].name);
	TOUR_PRINTF("QUAD %s %c %-21s %-13s %3u %3u %3u %3u  plan %u.%u  avg %u.%u%%  max %u.%u%%  way max %u.%u%%  late %u, behind %u.%u ms", water_bits(s->h), s->side ? 'C' : 'A', water_name(s->h, s->side), how, s->f[0], s->f[1], s->f[2], s->f[3],
	            w->plan / 10u, w->plan % 10u, w->avg / 10u, w->avg % 10u, w->worst / 10u, w->worst % 10u, w->way / 10u, w->way % 10u, w->late, w->behind / 10u, w->behind % 10u);
	TOUR_PRINTF("  lev %d dB", w->lev);
	if (w->against != -128)
		TOUR_PRINTF(" (home %+d)", w->against);
	TOUR_PRINTF("  glue %s,%s", WATER_GLUE[w->glue], WATER_GLUE[w->glue2]);
	if (w->lean)
		TOUR_PRINTF("  lean %u", w->lean);
	if (w->rest)
		TOUR_PRINTF("  sat out:%s%s%s%s", w->rest & 1 ? " arp" : "", w->rest & 2 ? " drums" : "", w->rest & 4 ? " texture" : "", w->rest & 8 ? " pad" : "");
	if (w->marks)
		TOUR_PRINTF("  kept %u", w->marks);
	TOUR_PRINTF("\n");
}
static void water_changes(uint32_t now, uint32_t back)  /* what changed in so many ms before */
{
	int n = 0;
	for (int i = 0; i < 12; i++) {
		const water_change *c = &TR.last[(TR.c_at + i) % 12];
		if (!c->ms || now - c->ms > back)
			continue;
		TOUR_PRINTF("%s%s", n++ ? ", " : "", CHANGE[c->what]);
		if (c->what == CH_GLUE)
			TOUR_PRINTF(" %s,%s", WATER_GLUE[c->n & 7u], WATER_GLUE[c->n >> 3 & 7u]);
		else if (c->what == CH_SLIDER)
			TOUR_PRINTF(" F%u", c->n);
		else if (c->what == CH_HARBOR || c->what == CH_IN)
			TOUR_PRINTF(" %s", water_bits(c->n));
		TOUR_PRINTF(" %u ms ago", (unsigned)(now - c->ms));
	}
	if (!n)
		TOUR_PRINTF("nothing");
}
static void water_go(int r)
{
	TR.row = (uint16_t)r;
	TR.phase = 0;
	TR.since = TR.good = TR.now;
}
static uint16_t water_tenths(float x) { return (uint16_t)(x < 0.0f ? 0.0f : x > 6500.0f ? 65000.0f : 10.0f * x + 0.5f); }
static int8_t water_db(float e)                 /* of a mean square, 1 full scale; to a quarter of a dB before it is rounded */
{
	if (!(e > 1e-9f))
		return -90;
	union { float f; uint32_t u; } x = {e};
	const float m = (float)(x.u & 0x7FFFFFu) * (1.0f / 8388608.0f), l = (float)((int)(x.u >> 23) - 127) + m + 0.34f * m * (1.0f - m);
	const float d = 3.0103f * l;
	return (int8_t)(d < 0.0f ? d - 0.5f : d + 0.5f);
}
/* what the audio thread has counted, and from the beginning again. keep: into this step's row */
static int8_t water_take(int keep)
{
	TOUR_LOCK();
	const float sum = water_acc.sum, worst = water_acc.worst, plan = water_acc.plan, most = water_acc.most, e = water_acc.e;
	const uint32_t n = water_acc.n, m = water_acc.m, late = water_acc.late;
	const uint8_t lean = water_acc.lean, glue = water_acc.glue, glue2 = water_acc.glue2, rest = water_acc.rest;
	water_acc.sum = water_acc.worst = water_acc.plan = water_acc.most = water_acc.e = 0.0f;
	water_acc.n = water_acc.m = water_acc.late = 0;
	water_acc.lean = water_acc.glue = water_acc.glue2 = water_acc.rest = 0;
	TOUR_UNLOCK();
	const int8_t lev = m ? water_db(e / (float)m * (1.0f / 1073741824.0f)) : -90;
	if (!keep || !n) {
		TR.way = water_tenths(100.0f * worst);
		TR.marks = 0;
		return lev;
	}
	water_row *w = &water_rows[TR.row];
	w->plan = water_tenths(plan / (float)n);
	w->avg = water_tenths(100.0f * sum / (float)n);
	w->worst = water_tenths(100.0f * worst);
	w->way = TR.way;
	w->late = (uint8_t)(late > 255u ? 255u : late);
	w->behind = (uint8_t)(most > 12.7f ? 255.0f : 20.0f * most + 0.5f);
	w->lev = lev;
	w->against = TR.known == 1u + 16u * WATER[TR.row].side + WATER[TR.row].h ? (int8_t)(lev - TR.home_lev) : -128;
	w->lean = lean & 7u;
	w->glue = glue & 7u;
	w->glue2 = glue2 & 7u;
	w->rest = rest & 15u;
	w->done = 1;
	w->marks = TR.marks;
	return lev;
}

/* ---- the table, a line at a time: a burst would be lost on its way out. After it the kept places, and T3's lines ---- */
static void water_table(int from, int to) { TR.print = TR.from = (int16_t)from; TR.to = (int16_t)to; TR.gap = 0; }
static int water_heard(void)                    /* T3's, a line a time */
{
	const int i = TR.heard - 1;
	const water_past *p = &HEARD;
	if (i == 0) {
		TOUR_PRINTF("QUAD heard: the five seconds up to %u s. Changes: ", at_s(p->ms));
		water_changes(p->ms, 5000u);
		TOUR_PRINTF("\n");
	} else if (i <= 5) {
		TOUR_PRINTF("QUAD heard  %d s: load avg/max", i - 6);
		for (int j = 0; j < 10; j++) {
			const water_tenth *t = &p->t[(p->at + 10 * (i - 1) + j) % 50];
			TOUR_PRINTF(" %u/%u", t->avg, t->worst);
		}
		TOUR_PRINTF("  sliders");
		for (int j = 0; j < 2; j++) {
			const uint8_t *f = p->f[(p->half + 2 * (i - 1) + j) % 10];
			TOUR_PRINTF("%s %u %u %u %u", j ? " |" : "", f[0], f[1], f[2], f[3]);
		}
		TOUR_PRINTF("\n");
	} else
		return 0;
	TR.heard++;
	return 1;
}
static void water_print(void)                   /* every tick */
{
	if (++TR.gap < 3u)
		return;
	TR.gap = 0;
	if (TR.heard) {
		if (!water_heard())
			TR.heard = 0;
		return;
	}
	if (TR.print < 0)
		return;
	int r = TR.print;
	if (r >= WATER_ROWS) {                  /* the codes: of the places, if they are in it, and of the kept ones */
		for (r -= WATER_ROWS; r < 40 && (TR.from || !water_rows[r].done); r++)
			;
		if (r < 40)
			water_code("QUAD place", &water_at[r]);
		else if (r - 40 < TR.kept && r - 40 < KEPT_MOST)
			water_code("QUAD kept", &water_kept[r - 40]);
		else {
			TR.print = -1;
			TOUR_PRINTF("QUAD ==== end ====\n");
			return;
		}
		TR.print = (int16_t)(WATER_ROWS + r + 1);
		return;
	}
	if (r == TR.from) {
		int have = 0;
		for (int i = TR.from; i < TR.to; i++)
			have += water_rows[i].done;
		TOUR_PRINTF("QUAD ==== " TOUR_VERSION ", round %d, ", TR.round);
		if (TR.to - TR.from < WATER_ROWS)
			TOUR_PRINTF("part %d of %d: ", water_part(TR.from) + 1, WATER_PARTS);
		TOUR_PRINTF("%d of %d places ====\n", have, TR.to - TR.from);
	}
	while (r < TR.to && !water_rows[r].done)
		r++;
	if (r < TR.to) {
		water_line(r);
		TR.print = (int16_t)(r + 1);
		if (r + 1 < TR.to)
			return;
	}
	TR.print = WATER_ROWS;
	int a = -1, m = -1, b = -1;
	uint32_t late = 0;
	for (int i = TR.from; i < TR.to; i++) {
		if (!water_rows[i].done || WATER[i].kind == WK_LADDER)
			continue;
		a = a < 0 || water_rows[i].avg > water_rows[a].avg ? i : a;
		m = m < 0 || water_rows[i].worst > water_rows[m].worst ? i : m;
		b = b < 0 || water_rows[i].behind > water_rows[b].behind ? i : b;
		late += water_rows[i].late;
	}
	if (a >= 0) {
		TOUR_PRINTF("QUAD (without the ladder) worst avg %u.%u%% at %s %c %s", water_rows[a].avg / 10u, water_rows[a].avg % 10u, water_bits(WATER[a].h), WATER[a].side ? 'C' : 'A', WATER_KIND[WATER[a].kind].name);
		TOUR_PRINTF(", worst max %u.%u%% at %s %c %s, late %u in all, behind %u.%u ms at most (the sound breaks up at " TOUR_HAND ")", water_rows[m].worst / 10u, water_rows[m].worst % 10u, water_bits(WATER[m].h), WATER[m].side ? 'C' : 'A', WATER_KIND[WATER[m].kind].name, late, water_rows[b].behind / 10u, water_rows[b].behind % 10u);
	} else
		TOUR_PRINTF("QUAD nothing measured yet");
	tour_end();                             /* (the device's own: the stream, the stack) */
}

/* ---- what changes, and the hiccups: every tick, whoever plays ---- */
static void water_note(int what, int n)
{
	TR.last[TR.c_at] = (water_change){TR.now ? TR.now : 1u, (uint8_t)what, (uint8_t)n};
	TR.c_at = (uint8_t)((TR.c_at + 1) % 12);
}
static void water_watch(void)
{
	const qd_view *v = qd_look();
	const uint32_t now = TR.now;
	if (v->swaps != TR.swaps) {
		water_note(CH_PART, 0);
		TR.part = now;
	}
	if (v->chord != TR.chord) water_note(CH_CHORD, v->chord);
	if (v->water != TR.glue || v->water2 != TR.glue2) water_note(CH_GLUE, v->water | v->water2 << 3);
	if (v->rest != TR.rest) water_note(CH_REST, v->rest);
	if (v->to != TR.to_ && v->to != QD_NONE) water_note(CH_HARBOR, v->to);
	if (v->harbor != TR.harbor) water_note(CH_IN, v->harbor);
	if (v->side != TR.side) water_note(CH_SIDE, v->side);
	if (v->stop_to != TR.stop) water_note(CH_STOP, 0);
	if (v->lean != TR.lean) water_note(CH_LEAN, v->lean);
	TR.swaps = v->swaps, TR.chord = v->chord, TR.glue = v->water, TR.glue2 = v->water2, TR.rest = v->rest, TR.to_ = v->to, TR.harbor = v->harbor, TR.side = v->side, TR.stop = v->stop_to, TR.lean = v->lean;
	if (now - TR.half >= 100u) {
		TR.half = now;
		TOUR_LOCK();
		const float sum = water_ten.sum, worst = water_ten.worst;
		const uint32_t n = water_ten.n;
		water_ten.sum = water_ten.worst = 0.0f;
		water_ten.n = 0;
		TOUR_UNLOCK();
		PAST.t[PAST.at] = (water_tenth){water_pc(n ? sum / (float)n : 0.0f), water_pc(worst)};
		if (PAST.at % 5u == 4u) {
			for (int i = 0; i < 4; i++) {
				const float d = v->v[i] - TR.v[i];
				if (d > 0.15f || d < -0.15f)
					water_note(CH_SLIDER, i + 1);
				TR.v[i] = v->v[i];
				PAST.f[PAST.half][i] = (uint8_t)(100.0f * v->v[i] + 0.5f);
			}
			PAST.half = (uint8_t)((PAST.half + 1) % 10);
		}
		PAST.at = (uint8_t)((PAST.at + 1) % 50);
	}
	if (HIC.is && now - TR.hic >= 1000u) {  /* one a second at most */
		TR.hic = now;
		TOUR_PRINTF("QUAD hiccup at %u s: %s %c, sliders %u %u %u %u, glue %s,%s, behind %u.%u ms, blocks", at_s(now), water_bits(HIC.home), HIC.side ? 'C' : 'A', HIC.f[0], HIC.f[1], HIC.f[2], HIC.f[3], WATER_GLUE[HIC.glue & 7u], WATER_GLUE[HIC.glue2 & 7u],
		            HIC.behind / 10u, HIC.behind % 10u);
		for (int i = 0; i < 9; i++)
			TOUR_PRINTF(i == 8 ? " > %u%%" : " %u", HIC.load[i]);
		TOUR_PRINTF("%s. In the last bar: ", water_empty || water_choked ? " (the ladder)" : "");
		water_changes(now, v->bpm > 20.0f ? (uint32_t)(240000.0f / v->bpm) : 4000u);
		TOUR_LOCK();
		const uint32_t missed = HIC.missed;
		HIC.missed = 0;
		HIC.is = 0;
		TOUR_UNLOCK();
		if (missed)
			TOUR_PRINTF("; %u more blocks not written", (unsigned)missed);
		TOUR_PRINTF("\n");
	}
}

/* ---- a hand on the controls: Glag's hardware test has the same rule (glt_touch in its glag_test.h). A slider counts
 * when its average has sat more than 8% from where it rested for three ticks: noise never does that ---- */
static uint32_t water_touch(const float *hand, uint32_t buttons)
{
	uint32_t why = buttons;
	for (int f = 0; f < 4; f++)
		TR.avg[f] = TR.warm ? TR.avg[f] + 0.25f * (hand[f] - TR.avg[f]) : hand[f];
	if (TR.warm < 40u) {
		TR.warm++;
		for (int f = 0; f < 4; f++)
			TR.ref[f] = TR.avg[f];
		return why;
	}
	for (int f = 0; f < 4; f++) {
		const float d = TR.avg[f] - TR.ref[f];
		if (d < 0.08f && d > -0.08f)
			TR.away[f] = 0;
		else if (++TR.away[f] >= 3u) {
			why |= 1u << (16 + f);
			TR.ref[f] = TR.avg[f];
			TR.away[f] = 0;
		}
	}
	return why;
}
/* T1, T3 and T4 by themselves are this firmware's: let go within a second, nothing else down in between. Returns the buttons that are left */
static uint32_t water_keys(uint32_t b)
{
	const uint32_t own = QB_T1 | QB_T3 | QB_T4;
	if (!b) {
		const uint32_t k = TR.keys && TR.now - TR.key_at < 1000u ? TR.key : 0u;
		TR.key = TR.keys = 0;
		if (k)
			TR.wait = TR.now;
		if (k == QB_T4) {
			TR.want = 1;
			if (water_ask_keep == 0)
				water_ask_keep = 1;
		} else if (k == QB_T3) {
			HEARD = PAST;
			HEARD.ms = TR.now;
			TR.heard = 1;
			TR.flash = QB_T3;
			TR.flash_at = TR.now;
		} else if (k == QB_T1) {
			const int n = TR.kept < KEPT_MOST ? TR.kept : KEPT_MOST;
			TR.flash = QB_T1;
			TR.flash_at = TR.now;
			if (!n)
				TOUR_PRINTF("QUAD nothing kept yet (T4 keeps what plays)\n");
			else {
				TR.play = (uint8_t)(1 + TR.next % n);
				TR.next = (uint8_t)(TR.play % n);
				water_to = water_kept[TR.play - 1];
				TR.paused = TR.waiting = 0;
				qd_glues[0] = qd_glues[1] = 0;
				water_empty = 0;
				TR.phase = 0;
				TR.since = TR.good = TR.now;
				TOUR_PRINTF("QUAD playing kept %u of %d\n", TR.play, n);
			}
		}
		return 0;
	}
	if (!TR.key && !TR.keys && (b == QB_T1 || b == QB_T3 || b == QB_T4)) {
		TR.key = (uint8_t)b;
		TR.keys = 1;
		TR.key_at = TR.now;
	} else if (b != TR.key)
		TR.keys = 0, TR.key = 255;      /* (something else as well: all of it is the instrument's) */
	return TR.keys && (b & own) == b ? 0 : b;
}
static void water_how_loud(qd_zone *z)          /* so far, since it is measured */
{
	TOUR_LOCK();
	const float e = water_acc.e;
	const uint32_t m = water_acc.m;
	TOUR_UNLOCK();
	if (!m)
		return;
	z->lev = water_db(e / (float)m * (1.0f / 1073741824.0f));
	if (TR.known == 1 + 16 * z->side + z->home)
		z->against = (int8_t)(z->lev - TR.home_lev);
}
static void water_kept_now(void)                /* the audio thread has taken it */
{
	if (water_ask_keep != 2)
		return;
	if (TR.listen == 2)                     /* a place's: its level comes when it is over */
		water_at[TR.row] = water_z;
	else
		water_how_loud(&water_z);
	if (TR.listen == 1)
		water_code("QUAD drift", &water_z);
	if (TR.want) {                          /* T4's */
		water_kept[TR.kept % KEPT_MOST] = water_z;
		TR.kept = (uint8_t)(TR.kept < 200 ? TR.kept + 1 : 200 - KEPT_MOST + 1);
		TR.marks += TR.marks < 255u;
		TR.flash = QB_T4;
		TR.flash_at = TR.now;
		TOUR_PRINTF("QUAD kept %u, at %u s (%s)\n", TR.kept, at_s(TR.now), TR.paused ? "a hand's" : TR.play ? "a kept one, again" : "the tour's");
		water_code("QUAD kept", &water_z);
	}
	TR.want = TR.listen = 0;
	water_ask_keep = 0;
}

/* on, or on again after standby: from the step it was in, with the sliders there at once */
static const water_step *water_now(void) { static water_step k; if (!TR.play) return &WATER[TR.row]; k = (water_step){.h = water_to.home & 15u, .side = water_to.side & 1u, .kind = WK_KEPT}; return &k; }
static float water_end(int h, int i) { return h & (8 >> i) ? 1.0f : 0.0f; }
static void water_enter(void)
{
	TR.play = 0;
	for (int i = 0; i < 4; i++)
		TR.f[i] = water_end(WATER[TR.row].h, i);
	TR.phase = TR.paused = TR.armed = TR.warm = TR.caught = TR.waiting = TR.key = TR.keys = TR.known = 0;
	TR.good = TR.since = TR.was;
	qd_glues[0] = qd_glues[1] = 0;
	water_empty = 0;
}
/* a sine of x turns, -1..1 (two parabolas) */
static float water_sine(float x) { x -= (float)(int)x; x = x > 0.5f ? x - 1.0f : x; return 8.0f * x * (1.0f - 2.0f * (x < 0.0f ? -x : x)); }
/* where slider i belongs, t ms into the phase; fast: at once */
static float water_slider(const water_step *s, int i, uint32_t t, int *fast)
{
	const float home = water_end(s->h, i), f = s->kind == WK_KEPT ? 0.001f * (float)water_to.f[i] : 0.01f * (float)s->f[i];
	if (TR.phase < 2)
		return home;
	if (s->kind == WK_DRIFT) {              /* out from home, and round: 47, 31, 59 and 37 s */
		static const float TURN[4] = {47000.0f, 31000.0f, 59000.0f, 37000.0f};
		const float x = 0.5f - 0.42f * water_sine((TR.phase == 3 ? (float)t : 0.0f) / TURN[i] + 0.25f);
		return home > 0.5f ? 1.0f - x : x;
	}
	if (TR.phase < 3)
		return f;
	*fast = 1;
	switch (s->kind) {
	case WK_THROW:                          /* one after another, half a second each way */
		return (int)(t / 1000u & 3u) == i ? (t % 1000u < 500u ? 1.0f - home : home) : f;
	case WK_SHAKE: {                        /* over a part's change, four times a second */
		const float x = (t / 125u) & 1u ? 0.60f : 0.30f;
		return i == s->a ? (home > 0.5f ? 1.0f - x : x) : f;
	}
	case WK_ALL:
		return (t / 1000u) & 1u ? (f > 0.5f ? 0.08f : 0.92f) : f;
	case WK_OUT:                            /* into a harbor, and a bar and a half later out again */
		return TR.out ? f : water_end(s->a, i);
	default:
		*fast = 0;
		return f;
	}
}
static void water_next(void)
{
	const int r = (TR.row + 1) % WATER_ROWS, p = water_part(TR.row);
	qd_glues[0] = qd_glues[1] = 0;
	water_empty = 0;
	if (r == WATER_PART[p + 1] || !r)
		water_table(WATER_PART[p], WATER_PART[p + 1]);
	if (!r) {
		TOUR_PRINTF("QUAD round %u done, %u s since power-on\n", TR.round, at_s(TR.now));
		TR.round += TR.round < 255u;
	}
	const int same = WATER[r].h == WATER[TR.row].h && WATER[r].side == WATER[TR.row].side && WATER[TR.row].kind != WK_OUT && WATER[TR.row].kind != WK_OVER && WATER[r].kind != WK_LADDER;
	water_go(r);
	TR.phase = same ? 2 : 0;                /* (nowhere to go first) */
}
/* the ladder: 1, it is over. Nothing on top first, then 12 points, and 3 more every four seconds */
#define LADDER(n) ((n) < 2u ? 0u : 6u + 3u * (n))
static int water_ladder(uint32_t in)
{
	if (!TR.steps || TR.now - TR.step_at >= 4000u || water_choked) {
		TOUR_LOCK();
		const float sum = water_acc.sum, worst = water_acc.worst, most = water_acc.most;
		const uint32_t n = water_acc.n, late = water_acc.late;
		TOUR_UNLOCK();
		const float avg = n && TR.steps ? sum / (float)n : 0.0f;
		if (TR.steps)
			TOUR_PRINTF("QUAD ladder %s %c +%u points: avg %u%%  max %u%%  late %u, behind %u.%u ms, side C's notes late %u ms%s\n", water_bits(WATER[TR.row].h), WATER[TR.row].side ? 'C' : 'A', LADDER(TR.steps), water_pc(avg), water_pc(worst),
			            (unsigned)late, (unsigned)(20.0f * most + 0.5f) / 10u, (unsigned)(20.0f * most + 0.5f) % 10u, (unsigned)TOUR_LATE(), water_choked ? "  over: 6 ms behind" : avg >= 0.92f ? "  over: 92%" : "");
		if (water_choked || avg >= 0.92f || in > 1000u * WATER_KIND[WK_LADDER].secs)
			return 1;
		if (TR.steps)                   /* (the row keeps the last one) */
			water_take(0);
		TR.steps++;
		TR.step_at = TR.now;
		water_empty = (uint16_t)(20u * LADDER(TR.steps));
	}
	return 0;
}
/* every tick, before the engine is given its sliders and buttons: hand, the real sliders; buttons, the real buttons (VOL
 * left out); f, what the engine gets. Returns the buttons it gets */
static uint32_t water_tick(uint32_t now, const float *hand, uint32_t buttons, float *f)
{
	const qd_view *v = qd_look();
	const float dt = 0.001f * (float)(now - TR.was < 50u ? now - TR.was : 50u);
	TR.now = TR.was = now;
	water_watch();
	water_kept_now();
	if (!TR.armed)                          /* (the "••" that turned it on doesn't count) */
		TR.armed = !buttons;
	else
		buttons = water_keys(buttons);
	const uint32_t touch = TR.armed ? water_touch(hand, buttons) : 0u;
	if (touch) {
		if (!TR.paused) {
			TOUR_PRINTF("QUAD paused: a hand on %s (on again 30 s after the last touch)\n", touch & 0xFFFFu ? "a button" : "a slider");
			TR.caught = 0;
		}
		TR.paused = 1;
		TR.play = TR.waiting = 0;
		TR.quiet = now;
		qd_glues[0] = qd_glues[1] = 0;
		water_empty = 0;
	}
	if (TR.play && now - TR.wait >= TOUR_KEPT) {
		TR.play = 0;
		TOUR_PRINTF("QUAD on again\n");
		water_go(TR.row);
	}
	if (TR.paused && now - TR.quiet >= TOUR_QUIET) {
		if (v->playing) {
			TR.paused = 0;
			TOUR_PRINTF("QUAD on again\n");
			water_go(TR.row);
		} else if (!TR.waiting) {
			TR.waiting = 1;
			TOUR_PRINTF("QUAD waiting: PLAY has it stopped\n");
		}
	}
	if (TR.paused) {                        /* the hands' sliders: there in a quarter of a second, and then theirs */
		int all = 1;
		for (int i = 0; i < 4; i++) {
			const float d = hand[i] - TR.f[i], most = 4.0f * dt;
			TR.f[i] = TR.caught || (d < most && d > -most) ? hand[i] : TR.f[i] + (d > 0.0f ? most : -most);
			all &= TR.f[i] == hand[i];
			f[i] = TR.f[i];
		}
		TR.caught |= (uint8_t)all;
		return buttons;
	}

	/* the sliders and the rocker, to where this step has them: a whole throw takes a second and a half */
	/* (first its harbor, at x1; from one of side C's to the next without going over) */
	const water_step *s = water_now();
	const int k = s->kind, h = s->h;
	const uint32_t in = now - TR.since;
	const int side = TR.phase == 3 && k == WK_OVER ? !s->side : s->side;
	const int stop = v->side != side ? 3 : TR.phase < 2 ? 0 : k == WK_KEPT ? water_to.stop : WATER_KIND[k].stop;
	int there = 1;
	for (int i = 0; i < 4; i++) {
		int fast = 0;
		const float x = water_slider(s, i, in, &fast), d = x - TR.f[i], most = dt * (fast ? 1.0f / 0.06f : 1.0f / 1.5f);
		TR.f[i] += d > most ? most : d < -most ? -most : d;
		there &= d <= most && d >= -most;
		f[i] = TR.f[i];
	}
	qd_glues[0] = (uint8_t)(TR.phase > 1 && k == WK_PAIR ? (const uint8_t[4]){1, 2, 3, 5}[s->a & 3] : 0u);
	qd_glues[1] = (uint8_t)(TR.phase > 1 && k == WK_PAIR ? (s->a < 4 ? 6 : s->a < 8 ? 7 : 4) : 0);
	uint32_t press = 0;
	if (TR.phase == 3 && k == WK_PUNCH && in < 1000u * WATER_KIND[k].secs) { /* each of the four */
		const uint32_t u = in % 4000u;
		return (u < 3000u ? QB_FN : 0u) | (u >= 300u && u < 2700u ? (uint32_t)QB_T1 << (in / 4000u & 3u) : 0u);
	}
	if (now - TR.tap < 100u)
		press = TR.tap & 1u ? QB_FFWD : QB_RWD;         /* (which way is in its lowest bit) */
	else if (now - TR.tap > 300u && v->stop_to != stop) {
		TR.tap = (now & ~1u) | (v->stop_to < stop);
		press = TR.tap & 1u ? QB_FFWD : QB_RWD;
	}
	if (v->path != QP_HANDS && v->path != QP_GLIDE)
		water_ask_hands = 1;

	if (TR.phase == 3) {
		if (k == WK_KEPT)                       /* (until it is touched, or for 60 s) */
			return press;
		if (k == WK_OUT && !TR.out && ((v->to != QD_NONE && TR.bar0 && now - TR.bar0 > 360000u / (uint32_t)(v->bpm < 40.0f ? 40.0f : v->bpm)) || in > 9000u))
			TR.out = 1;
		if (k == WK_OUT && !TR.bar0 && v->to != QD_NONE)
			TR.bar0 = now;
		if (k == WK_DRIFT && in / 10000u != TR.turned && !water_ask_keep) {     /* every ten seconds, a code */
			TR.turned = (uint8_t)(in / 10000u);
			TR.listen = 1;
			water_ask_keep = 1;
		}
		if (k == WK_PLACE && in >= 1000u * WATER_KIND[k].secs - 200u && !TR.turned && !water_ask_keep) {
			TR.turned = 1;
			TR.listen = 2;
			water_ask_keep = 1;
		}
		if (k == WK_LADDER ? !water_ladder(in) : in < 1000u * WATER_KIND[k].secs)
			return press;
		water_empty = 0;
		water_take(1);
		if (k == WK_PLACE) {
			water_at[TR.row].lev = water_rows[TR.row].lev;
			water_at[TR.row].against = water_rows[TR.row].against;
			water_code("QUAD place", &water_at[TR.row]);
		}
		water_line(TR.row);
		water_next();
		return press;
	}
	/* is it as it should be? */
	const int ok = there && v->path == QP_HANDS && v->side == side && v->stop_to == stop && v->stop == (stop < -3 ? -3 : stop) && v->frozen == (stop < -3) && v->harbor == h && v->to == QD_NONE && v->due == QD_NONE && (side || TR.phase < 2 || v->noir == 0);
	if (!ok)
		TR.good = now;
	const uint32_t settle = TR.phase == 0 ? 300u : TR.phase == 1 ? 4000u : WATER_KIND[k].settle;
	/* (the parts change one a bar: a place is measured when a bar and a quarter has brought no more, or after ten seconds) */
	const int more = TR.phase == 2 && k == WK_PLACE && in < 10000u && now - TR.part < (uint32_t)(300000.0f / (v->bpm < 40.0f ? 40.0f : v->bpm));
	if (now - TR.good < settle || !ok || more) {
		if (in < 1000u * (TR.phase ? 40u : 120u))
			return press;
		TOUR_PRINTF("QUAD %s %c %s: waited %u s (harbor %u to %u, stop %d, side %u, noir %u), measured as it is\n", water_bits(h), s->side ? 'C' : 'A', WATER_KIND[k].name, at_s(in), v->harbor, v->to, v->stop, v->side, v->noir);
	}
	if (TR.phase == 0 && k == WK_KEPT)
		water_ask_again = 1;
	if (TR.phase == 1) {
		TR.home_lev = water_take(0);
		TR.known = (uint8_t)(1 + 16 * s->side + h);
	}
	if (TR.phase == 2 && k == WK_KEPT)
		water_ask_again = 2;
	TR.phase++;
	TR.since = TR.good = now;
	if (TR.phase == 1) {
		water_take(0);
		if (k == WK_KEPT)
			TR.phase = 2;
	}
	if (TR.phase == 3) {
		water_take(0);
		TR.turned = TR.out = TR.steps = 0;
		TR.bar0 = 0;
		water_choked = 0;
	}
	return press;
}
/* the light above a button that was one of this firmware's own: as for a saved place. -1: not now */
static int water_light(int i)
{
	const uint32_t t = TR.now - TR.flash_at;
	if (!TR.flash || t >= 480u)
		return -1;
	return TR.flash & (QB_T1 << i) ? (t / 80u & 1u ? 0 : 255) : -1;
}
#endif

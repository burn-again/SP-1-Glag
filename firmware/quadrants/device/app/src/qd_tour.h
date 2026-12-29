/* SPDX-License-Identifier: MIT
 * The tour: Quadrants plays itself through its harbors and writes down how hard each place is to play. For the test
 * firmware only (cmake -DQD_TOUR=1); host/tour.c runs the same code with the engine on a computer.
 *
 * It moves what a hand would: the sliders, and the rocker, tapped. Never VOL, PLAY or T1 to T4 by themselves, so never a
 * save. With QD_OPEN it also holds FFWD, for the build, and "••" with one of T1 to T4, for the punch-ins; that goes to the
 * instrument alone: the power gestures read the real button, which nothing here presses. It runs with the controls, on
 * the main thread; only tour_load() and tour_audio() are the audio thread's.
 *
 * Three parts, and then again. First what is hardest to play: four of side C's pieces and four places on side A. Then
 * side C's twelve pieces, each at x1, x4, 1/8 and frozen, turned over to and back again. Last side A, at x1 and frozen,
 * and the two places between harbors where the higher limit lets more play.
 *
 * With QD_OPEN there are five: side C's thirteen at x1, gone to one from the other; at x4 and 1/8, turned over to; three places
 * on side A, whose sine table is in flash now; the trip on which both of Glag's string blocks sound; and five trips on side C,
 * at 25, 50 and 75 %, with their glue. A line's "way max" is the worst block on the way to it: turning over, and arriving.
 *
 * After each part, its table. T4 marks the place that is playing, and the tour goes on. A hand on a slider or another
 * button (VOL aside) has the instrument at once, as if there were no tour; that goes on 30 s after the last touch, with
 * the step it was in from the start. With PLAY stopped it waits.
 *
 * Include it once, after quadrants.h, with TOUR_PRINTF set to the log's printf (no %f), TOUR_LOCK and TOUR_UNLOCK to
 * what keeps the audio thread out for a moment, and TOUR_VERSION to a string. */
#ifndef QD_TOUR_H
#define QD_TOUR_H
#include <string.h>
#include "quadrants.h"

#ifndef TOUR_HAND
#define TOUR_HAND "12"                  /* ms of sound waiting (CONFIG_I2S_NRFX_TX_BLOCK_COUNT and one, 2 ms each) */
#endif
#define TOUR_QUIET 30000u               /* ms from the last touch until it goes on */
enum { TK_X1, TK_X4, TK_EIGHTH, TK_FROZEN, TK_WAY, TK_MIDDLE, TK_Q25, TK_Q50, TK_Q75, TK_SWEEP, TK_BUILD, TK_PUNCH, TOUR_KINDS };
static const uint8_t TOUR_AT[16] = {0, 1, 3, 2, 6, 7, 5, 4, 12, 13, 15, 14, 10, 11, 9, 8};
/* what a step is: the rocker's stop (-4: frozen), how long it is measured, how long it must have been as it should first, and the
 * longest wait for that (ms) */
static const struct { const char *name; int8_t stop; uint16_t secs, settle, most; } TOUR_KIND[TOUR_KINDS] = {
	{"x1", 0, 12, 1500, 60}, {"x4", 2, 10, 500, 40}, {"1/8", -3, 8, 500, 60}, {"frozen", -4, 8, 6000, 60}, {"x1", 0, 10, 3000, 60}, {"x1", 0, 20, 4000, 60},
	{"x1", 0, 5, 4000, 30}, {"x1", 0, 5, 2500, 30}, {"x1", 0, 5, 2500, 30}, {"x1", 0, 16, 1500, 30}, {"x1", 0, 16, 1500, 30}, {"x1", 0, 16, 1500, 30}};
#ifdef QD_OPEN
#define TOUR_LONG 20u                   /* s: the first part's places */
#else
#define TOUR_LONG 30u
#endif
/* the steps, part by part: where, how (TK_), and side C or not. (1001 and 1011 are one harbor on side A, measured at 1011) */
#define TA(h, k) {h, TK_##k, 0, 0}
#define TC(h, k) {h, TK_##k, 1, 0}
#define TC4(h) TC(h, X1), TC(h, X4), TC(h, EIGHTH), TC(h, FROZEN)
#define TA2(h) TA(h, X1), TA(h, FROZEN)
#ifdef QD_OPEN
/* a slider's way out of a harbor, F1 to F4 */
#define TW(h, side, f) {h, TK_Q25, side, f}, {h, TK_Q50, side, f}, {h, TK_Q75, side, f}
#define TC2(h) TC(h, X4), TC(h, EIGHTH)
#endif
static const struct { uint8_t h, kind, side, f; } TOUR_STEP[] = {
#ifdef QD_OPEN
	TC(0, X1), TC(3, X1), TC(2, X1), TC(6, X1), TC(7, X1), TC(5, X1), TC(4, X1), TC(12, X1), TC(15, X1), TC(10, X1), TC(11, X1), TC(9, X1), TC(8, X1),
	TC2(0), TC2(3), TC2(2), TC2(6), TC2(7), TC2(5), TC2(4), TC2(12), TC2(15), TC2(10), TC2(11), TC2(9), TC2(8),
	TA(4, X1), TA(15, X1), TA(15, X4), TW(11, 0, 4),
	TW(15, 1, 1), TW(11, 1, 2), TW(4, 1, 2), TW(10, 1, 4), TW(9, 1, 3)};
#else
	TC(4, X1), TC(4, X4), TC(15, X1), TC(15, X4), TC(9, X1), TC(9, X4), TC(8, X1), TC(8, X4), TA(0, EIGHTH), TA(14, X4), TA(15, X4), TA(10, X4),
	TC4(0), TC4(3), TC4(2), TC4(6), TC4(7), TC4(5), TC4(4), TC4(12), TC4(15), TC4(11), TC4(9), TC4(8),
	TA2(0), TA2(1), TA2(3), TA2(2), TA2(6), TA2(7), TA2(5), TA2(4), TA2(12), TA2(13), TA2(15), TA2(14), TA2(10), TA(10, WAY), TA2(11), TA2(8), TA(8, MIDDLE)};
#endif
#define TOUR_ROWS ((int)(sizeof TOUR_STEP / sizeof *TOUR_STEP))
#ifdef QD_OPEN
#define TOUR_PARTS 5
static const uint16_t TOUR_PART[TOUR_PARTS + 1] = {0, 13, 39, 42, 45, TOUR_ROWS};
static const uint8_t TOUR_STAYS[TOUR_PARTS] = {1, 0, 0, 0, 1};    /* from one piece of side C's to the next, not by way of side A */
_Static_assert(sizeof TOUR_STEP / sizeof *TOUR_STEP == 60, "the tour's parts");
static const char *const TOUR_GLUE[8] = {"", "echo swell", "remix", "echo slice", "frozen chord", "held reverb", "grains", "tape haze"};
#else
#define TOUR_PARTS 3
static const uint16_t TOUR_PART[TOUR_PARTS + 1] = {0, 12, 60, TOUR_ROWS};
static const uint8_t TOUR_STAYS[TOUR_PARTS] = {1, 0, 0};
#endif
static const char *const TOUR_PIECE[16] = {"room tone", "", "wind", "Geiger", "umbrella", "dripping", "glass", "aurora", "monolith", "fog", "tide", "off-world", "lamplight", "", "", "full bloom"};

typedef struct {
	uint16_t plan, avg, worst, way; /* tenths; way: the worst on the way there */
	uint8_t late, marks;            /* (255: as many or more) */
	uint8_t behind;                 /* the furthest it fell behind, in tenths of a ms: the sound breaks up at TOUR_HAND */
	uint8_t done : 1, lean : 3, guest : 1, noir : 3;        /* done 0: not measured yet */
#ifdef QD_OPEN
	uint8_t glue : 3, rest : 4;     /* the glue, and which parts sat a bar out */
#endif
} tour_row;
static tour_row tour_rows[TOUR_ROWS];
static struct { float sum, worst, plan, behind, most; uint32_t n, late; uint8_t lean, guest, glue, rest; } tour_acc;   /* the audio thread's, taken under the lock */
static volatile uint8_t tour_ask_hands;
static struct {
	uint16_t row;                   /* the step, */
	uint8_t round;                  /* and which time round, from 1 */
	uint8_t phase;                  /* 0 to its harbor, 1 to its place, 2 being measured */
	uint8_t paused, armed, caught, waiting;
	uint32_t was, since, good, quiet, tap, said;
	float f[4];
	int16_t print;                  /* the table's next line, or -1; */
	int16_t from, to;               /* the lines it has */
	uint8_t gap, marks, t4;
	uint16_t way;
	/* a hand */
	float avg[4], ref[4];
	uint8_t away[4], warm;
} TR = {.round = 1, .print = -1};

/* ---- the audio thread's ---- */
static void tour_load(float load)               /* after each 2 ms block: the share of its time it took */
{
	const qd_view *v = qd_look();
	tour_acc.sum += load;
	tour_acc.plan += v->cost;
	tour_acc.worst = load > tour_acc.worst ? load : tour_acc.worst;
	tour_acc.late += load > 1.0f;
	tour_acc.behind = tour_acc.behind + load > 1.0f ? tour_acc.behind + load - 1.0f : 0.0f;        /* (in blocks: what one takes too long, the next ones make up for) */
	tour_acc.most = tour_acc.behind > tour_acc.most ? tour_acc.behind : tour_acc.most;
	tour_acc.lean = v->lean > tour_acc.lean ? v->lean : tour_acc.lean;
	tour_acc.guest |= v->guest != 0;
	tour_acc.glue = v->water ? v->water : tour_acc.glue;
	tour_acc.rest |= v->rest;
	tour_acc.n++;
}
static void tour_audio(void)                    /* before each block */
{
	if (tour_ask_hands) {
		tour_ask_hands = 0;
		qd_hands();                     /* (from a place T1 to T4 has, or a mix, back to the sliders) */
	}
}

/* ---- the steps ---- */
static int tour_kind(int r) { return TOUR_STEP[r].kind; }
static int tour_harbor(int r) { return TOUR_STEP[r].h; }
static int tour_side(int r) { return TOUR_STEP[r].side; }
static int tour_part(int r) { int p = 0; while (r >= TOUR_PART[p + 1]) p++; return p; }
static int tour_next(int h)                     /* the harbor after h */
{
	for (int i = 0; i < 16; i++)
		if (TOUR_AT[i] == h)
			return TOUR_AT[(i + 1) % 16];
	return 0;
}
/* the same piece at another stop, or further on the same way. (Another way out of a harbor: home first) */
static int tour_same(int a, int b) { return TOUR_STEP[a].h == TOUR_STEP[b].h && TOUR_STEP[a].side == TOUR_STEP[b].side && TOUR_STEP[a].f == TOUR_STEP[b].f; }
static float tour_slider(int r, int phase, int i)
{
	const int h = tour_harbor(r), k = tour_kind(r), bit = 8 >> i;
	if (phase && (k == TK_MIDDLE || (k == TK_WAY && ((h ^ tour_next(h)) & bit))))
		return 0.5f;
	if (phase && k >= TK_Q25 && k <= TK_Q75 && TOUR_STEP[r].f == i + 1) {
		const float x = 0.25f * (float)(k - TK_Q25 + 1);
		return h & bit ? 1.0f - x : x;
	}
	return h & bit ? 1.0f : 0.0f;
}
static const char *tour_bits(int h)
{
	static char s[5];
	for (int i = 0; i < 4; i++)
		s[i] = (char)('0' + (h >> (3 - i) & 1));
	return s;
}
static void tour_line(int r)
{
	const tour_row *w = &tour_rows[r];
	const int h = tour_harbor(r), k = tour_kind(r);
	char way[40] = "";
	if (k == TK_WAY) {
		const int to = tour_next(h);
		const char *n = qd_harbor_at(to)->name;
		way[0] = 'F';
		way[1] = (char)((h ^ to) == 8 ? '1' : (h ^ to) == 4 ? '2' : (h ^ to) == 2 ? '3' : '4');
		strcpy(way + 2, " 50% to ");
		strncat(way, n, sizeof way - 12u);
	} else if (k == TK_MIDDLE)
		strcpy(way, "all four at 50%");
	else if (k >= TK_Q25 && k <= TK_Q75) {
		const int f = TOUR_STEP[r].f, to = h ^ (16 >> f);
		way[0] = 'F';
		way[1] = (char)('0' + f);
		strcpy(way + 2, k == TK_Q25 ? " 25% to " : k == TK_Q50 ? " 50% to " : " 75% to ");
		strncat(way, tour_side(r) && *TOUR_PIECE[to] ? TOUR_PIECE[to] : qd_harbor_at(to)->name, sizeof way - 12u);
	} else if (k == TK_SWEEP)
		strcpy(way, "all four swept");
	else if (k == TK_BUILD)
		strcpy(way, "the build");
	else if (k == TK_PUNCH)
		strcpy(way, "the punch-ins");
	TOUR_PRINTF("QUAD %s %c %-21s %-32s %-6s  plan %u.%u  avg %u.%u%%  max %u.%u%%  way max %u.%u%%  late %u, behind %u.%u ms  lean %u%s%s", tour_bits(h), tour_side(r) ? 'C' : 'A', tour_side(r) ? TOUR_PIECE[h] : qd_harbor_at(h)->name, way,
	            TOUR_KIND[k].name, w->plan / 10u, w->plan % 10u, w->avg / 10u, w->avg % 10u, w->worst / 10u, w->worst % 10u, w->way / 10u, w->way % 10u, w->late, w->behind / 10u, w->behind % 10u, w->lean,
	            w->guest ? "  visitor" : "", w->noir == 0 ? "" : w->noir == 1 ? "  noir: dub" : w->noir == 2 ? "  noir: drift" : w->noir == 3 ? "  noir: band" : "  noir: up");
#ifdef QD_OPEN
	if (w->glue)
		TOUR_PRINTF("  %s", TOUR_GLUE[w->glue]);
	if (w->rest)
		TOUR_PRINTF("  sat out:%s%s%s%s", w->rest & 1 ? " arp" : "", w->rest & 2 ? " drums" : "", w->rest & 4 ? " texture" : "", w->rest & 8 ? " pad" : "");
#endif
	if (w->marks)
		TOUR_PRINTF("  marked %u", w->marks);
	TOUR_PRINTF("\n");
}
static void tour_go(int r, uint32_t now)
{
	TR.row = (uint16_t)r;
	TR.phase = 0;
	TR.since = TR.good = now;
}
static uint16_t tour_tenths(float x) { return (uint16_t)(x < 0.0f ? 0.0f : x > 6500.0f ? 65000.0f : 10.0f * x + 0.5f); }
static void tour_take(int keep)
{
	TOUR_LOCK();
	const float sum = tour_acc.sum, worst = tour_acc.worst, plan = tour_acc.plan, most = tour_acc.most;
	const uint32_t n = tour_acc.n, late = tour_acc.late;
	const uint8_t lean = tour_acc.lean, guest = tour_acc.guest;
#ifdef QD_OPEN
	const uint8_t glue = tour_acc.glue, rest = tour_acc.rest;
#endif
	tour_acc.sum = tour_acc.worst = tour_acc.plan = tour_acc.most = 0.0f;
	tour_acc.n = tour_acc.late = 0;
	tour_acc.lean = tour_acc.guest = tour_acc.glue = tour_acc.rest = 0;
	TOUR_UNLOCK();
	if (!keep || !n) {
		TR.way = tour_tenths(100.0f * worst);
		TR.marks = 0;
		return;
	}
	tour_row *w = &tour_rows[TR.row];
	w->plan = tour_tenths(plan / (float)n);
	w->avg = tour_tenths(100.0f * sum / (float)n);
	w->worst = tour_tenths(100.0f * worst);
	w->way = TR.way;
	w->late = (uint8_t)(late > 255u ? 255u : late);
	w->behind = (uint8_t)(most > 12.7f ? 255.0f : 20.0f * most + 0.5f);
	w->lean = lean & 7u;
	w->guest = guest & 1u;
	w->noir = qd_look()->noir & 7u;
#ifdef QD_OPEN
	w->glue = glue & 7u;
	w->rest = rest & 15u;
#endif
	w->done = 1;
	w->marks = TR.marks;
}

/* ---- the table, a line at a time: a burst would be lost on its way out ---- */
static void tour_table(int from, int to) { TR.print = TR.from = (int16_t)from; TR.to = (int16_t)to; TR.gap = 0; }
static void tour_print(void)                    /* every tick */
{
	if (TR.print < 0 || ++TR.gap < 3u)
		return;
	TR.gap = 0;
	int r = TR.print;
	if (r == TR.from) {
		int have = 0;
		for (int i = TR.from; i < TR.to; i++)
			have += tour_rows[i].done;
		TOUR_PRINTF("QUAD ==== " TOUR_VERSION ", round %d, ", TR.round);
		if (TR.to - TR.from < TOUR_ROWS)
			TOUR_PRINTF("part %d of %d: ", tour_part(TR.from) + 1, TOUR_PARTS);
		TOUR_PRINTF("%d of %d places ====\n", have, TR.to - TR.from);
	}
	while (r < TR.to && !tour_rows[r].done)
		r++;
	if (r < TR.to) {
		tour_line(r);
		TR.print = (int16_t)(r + 1);
		return;
	}
	TR.print = -1;
	int a = -1, m = -1, b = -1;
	uint32_t late = 0;
	for (int i = TR.from; i < TR.to; i++) {
		if (!tour_rows[i].done)
			continue;
		a = a < 0 || tour_rows[i].avg > tour_rows[a].avg ? i : a;
		m = m < 0 || tour_rows[i].worst > tour_rows[m].worst ? i : m;
		b = b < 0 || tour_rows[i].behind > tour_rows[b].behind ? i : b;
		late += tour_rows[i].late;
	}
	if (a >= 0) {
		TOUR_PRINTF("QUAD worst avg %u.%u%% at %s %c %s", tour_rows[a].avg / 10u, tour_rows[a].avg % 10u, tour_bits(tour_harbor(a)), tour_side(a) ? 'C' : 'A', TOUR_KIND[tour_kind(a)].name);
		TOUR_PRINTF(", worst max %u.%u%% at %s %c %s, late %u in all, behind %u.%u ms at most (the sound breaks up at " TOUR_HAND ")", tour_rows[m].worst / 10u, tour_rows[m].worst % 10u, tour_bits(tour_harbor(m)), tour_side(m) ? 'C' : 'A', TOUR_KIND[tour_kind(m)].name, late, tour_rows[b].behind / 10u, tour_rows[b].behind % 10u);
	} else
		TOUR_PRINTF("QUAD nothing measured yet");
	tour_end();                             /* (the device's own: the stream, the stack) */
	TOUR_PRINTF("QUAD ==== end ====\n");
}

/* ---- a hand on the controls: Glag's hardware test has the same rule (glt_touch in its glag_test.h). A slider counts
 * when its average has sat more than 8% from where it rested for three ticks: noise never does that ---- */
static uint32_t tour_touch(const float *hand, uint32_t buttons)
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
/* on, or on again after standby: from the step it was in, with the sliders there at once */
static void tour_enter(void)
{
	for (int i = 0; i < 4; i++)
		TR.f[i] = tour_slider(TR.row, 0, i);
	TR.phase = TR.paused = TR.armed = TR.warm = TR.caught = TR.waiting = 0;
	TR.good = TR.since = TR.was;
}
/* every tick, before the engine is given its sliders and buttons: hand, the real sliders; buttons, the real buttons (VOL
 * left out); f, what the engine gets. Returns the buttons it gets */
static uint32_t tour_tick(uint32_t now, const float *hand, uint32_t buttons, float *f)
{
	const qd_view *v = qd_look();
	const float dt = 0.001f * (float)(now - TR.was < 50u ? now - TR.was : 50u);
	TR.was = now;
	const uint32_t t4 = buttons == QB_T4;
	if (t4 && !TR.t4 && TR.armed && !TR.paused) {   /* a mark; with a hand on it T4 is its own again */
		TR.marks += TR.marks < 255u;
		TOUR_PRINTF("QUAD mark: %s %c %s, %u s into it\n", tour_bits(tour_harbor(TR.row)), tour_side(TR.row) ? 'C' : 'A', TOUR_KIND[tour_kind(TR.row)].name, (unsigned)((now - TR.since) / 1000u));
	}
	TR.t4 = (uint8_t)t4;
	if (!TR.paused && t4)
		buttons = 0;
	uint32_t touch = tour_touch(hand, buttons);
	if (!TR.armed) {                        /* (the "••" that turned it on doesn't count) */
		TR.armed = !buttons;
		touch = 0;
	}
	if (touch) {
		if (!TR.paused)
			TOUR_PRINTF("QUAD paused: a hand on %s (on again 30 s after the last touch)\n", touch & 0xFFFFu ? "a button" : "a slider");
		if (!TR.paused)
			TR.caught = 0;
		TR.paused = 1;
		TR.waiting = 0;
		TR.quiet = now;
	}
	if (TR.paused && now - TR.quiet >= TOUR_QUIET) {
		if (v->playing) {
			TR.paused = 0;
			TOUR_PRINTF("QUAD on again\n");
			tour_go(TR.row, now);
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
	/* (first its harbor, on side A at x1; the hard ones of side C are gone to from each other) */
	const int k = tour_kind(TR.row), h = tour_harbor(TR.row), side = TR.phase || (v->side && TOUR_STAYS[tour_part(TR.row)]) ? tour_side(TR.row) : 0;
	const int stop = v->side != side ? 3 : TR.phase ? TOUR_KIND[k].stop : 0;
	int there = 1;
	for (int i = 0; i < 4; i++) {
		const float d = tour_slider(TR.row, TR.phase, i) - TR.f[i], most = dt * (1.0f / 1.5f);
		TR.f[i] += d > most ? most : d < -most ? -most : d;
		there &= d <= most && d >= -most;
		f[i] = TR.f[i];
	}
	uint32_t press = 0;
	const uint32_t in = now - TR.since;
	if (TR.phase == 2 && k == TK_SWEEP) {   /* each slider to and fro at its own pace; F1 never quite to an end, so home stays home */
		static const uint16_t THROW[4] = {550, 850, 1150, 1450};        /* ms, one way */
		for (int i = 0; i < 4; i++) {
			const uint32_t u = in % (2u * THROW[i]);
			const float x = (float)(u < THROW[i] ? u : 2u * THROW[i] - u) / (float)THROW[i], y = i ? x : 0.08f + 0.84f * x;
			f[i] = TR.f[i] = h & (8 >> i) ? 1.0f - y : y;
		}
	}
	if (TR.phase == 2 && k == TK_BUILD && in < 1000u * TOUR_KIND[k].secs && in % 8000u < 4800u)     /* two builds and drops */
		return QB_FFWD;
	if (TR.phase == 2 && k == TK_PUNCH && in < 1000u * TOUR_KIND[k].secs) { /* each of the four */
		const uint32_t u = in % 4000u;
		return (u < 3000u ? QB_FN : 0u) | (u >= 300u && u < 2700u ? QB_T1 << (in / 4000u & 3u) : 0u);
	}
	if (now - TR.tap < 100u)
		press = TR.tap & 1u ? QB_FFWD : QB_RWD;         /* (which way is in its lowest bit) */
	else if (now - TR.tap > 300u && v->stop_to != stop) {
		TR.tap = (now & ~1u) | (v->stop_to < stop);
		press = TR.tap & 1u ? QB_FFWD : QB_RWD;
	}
	if (v->path != QP_HANDS && v->path != QP_GLIDE)
		tour_ask_hands = 1;

	/* is it as it should be? */
	int ok = there && v->path == QP_HANDS && v->side == side && v->stop_to == stop && v->stop == (stop < -3 ? -3 : stop) && v->frozen == (stop < -3) && v->harbor == h && v->to == QD_NONE && v->due == QD_NONE;
	if (TR.phase && !side)
		ok = ok && (k == TK_FROZEN || (k == TK_EIGHTH && h == 14) || (v->noir == 0 && (k == TK_X4 || k == TK_EIGHTH ? v->guest != 0 : v->guest == 0)));
	if (TR.phase == 2) {
		if (now - TR.since < 1000u * (tour_part(TR.row) ? TOUR_KIND[k].secs : TOUR_LONG))
			return press;
		tour_take(1);
		tour_line(TR.row);
		const int r = (TR.row + 1) % TOUR_ROWS, p = tour_part(TR.row);
		if (r == TOUR_PART[p + 1] || !r)
			tour_table(TOUR_PART[p], TOUR_PART[p + 1]);
		if (!r) {
			TOUR_PRINTF("QUAD round %u done\n", TR.round);
			TR.round += TR.round < 255u;
		}
		const int on = tour_same(r, TR.row);    /* (nowhere to go first) */
		tour_go(r, now);
		TR.phase = (uint8_t)on;
		return press;
	}
	if (!ok)
		TR.good = now;
	if (now - TR.good < (TR.phase ? TOUR_KIND[k].settle : 16u) || (!TR.phase && !ok)) {
		if (now - TR.since < 1000u * (TR.phase ? TOUR_KIND[k].most : 120u))
			return press;
		TOUR_PRINTF("QUAD %s %c %s: waited %u s (harbor %u to %u, stop %d, side %u, visitor %u, noir %u), measured as it is\n", tour_bits(h), tour_side(TR.row) ? 'C' : 'A', TOUR_KIND[k].name,
		            (unsigned)((now - TR.since) / 1000u), v->harbor, v->to, v->stop, v->side, v->guest, v->noir);
	}
	TR.phase++;
	TR.since = TR.good = now;
	if (TR.phase == 2)
		tour_take(0);
	return press;
}
#endif

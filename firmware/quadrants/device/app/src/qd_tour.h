/* SPDX-License-Identifier: MIT
 * The tour: Quadrants plays itself through its harbors and writes down how hard each place is to play. For the test
 * firmware only (cmake -DQD_TOUR=1); host/tour.c runs the same code with the engine on a computer.
 *
 * It moves what a hand would: the sliders, and the rocker, tapped. Never "••", VOL, T1 to T4 or PLAY, so never a power
 * gesture and never a save. It runs with the controls, on the main thread; only tour_load() and tour_audio() are the
 * audio thread's.
 *
 * Sixteen harbors, each one slider from the last. In each: x1, x4 and 1/8 with their visitors, then the slider on its
 * way to the next one rests at 50%. Last, all four at 50%. Then again. A hand on a slider or a button (VOL aside) has
 * the instrument at once, as if there were no tour; that goes on 30 s after the last touch, with the step it was in
 * from the start. With PLAY stopped it waits.
 *
 * Include it once, after quadrants.h, with TOUR_PRINTF set to the log's printf (no %f), TOUR_LOCK and TOUR_UNLOCK to
 * what keeps the audio thread out for a moment, and TOUR_VERSION to a string. */
#ifndef QD_TOUR_H
#define QD_TOUR_H
#include <string.h>
#include "quadrants.h"

#define TOUR_QUIET 30000u               /* ms from the last touch until it goes on */
enum { TK_X1, TK_X4, TK_HALF, TK_EIGHTH, TK_WAY, TOUR_KINDS };
#define TOUR_ROWS (16 * TOUR_KINDS + 1) /* (the last: all four at 50%) */
#define TOUR_MIDDLE (TOUR_ROWS - 1)
static const uint8_t TOUR_AT[16] = {0, 1, 3, 2, 6, 7, 5, 4, 12, 13, 15, 14, 10, 11, 9, 8};
/* what a step is: the rocker's stop, how long it is measured, how long it must have been as it should first, and the
 * longest wait for that (ms) */
static const struct { const char *name; int8_t stop; uint16_t secs, settle, most; } TOUR_KIND[TOUR_KINDS + 1] = {
	{"x1", 0, 16, 2000, 60}, {"x4", 2, 10, 500, 40}, {"1/2", -1, 10, 500, 120}, {"1/8", -3, 12, 500, 60}, {"x1", 0, 10, 3000, 60}, {"x1", 0, 20, 4000, 60}};

typedef struct { uint16_t plan, avg, worst, late; uint8_t lean, guest, noir, round; } tour_row;     /* tenths; round 0: not measured yet */
static tour_row tour_rows[TOUR_ROWS];
static struct { float sum, worst, plan; uint32_t n, late; uint8_t lean, guest; } tour_acc;   /* the audio thread's, taken under the lock */
static volatile uint8_t tour_ask_hands;
static struct {
	uint8_t row, round;             /* the step, and which time round, from 1 */
	uint8_t phase;                  /* 0 to its harbor, 1 to its place, 2 being measured */
	uint8_t paused, armed, caught, waiting;
	uint32_t was, since, good, quiet, tap, said;
	float f[4];
	int16_t print;                  /* the table's next line, or -1 */
	uint8_t gap;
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
	tour_acc.lean = v->lean > tour_acc.lean ? v->lean : tour_acc.lean;
	tour_acc.guest |= v->guest != 0;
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
static int tour_kind(int r) { return r == TOUR_MIDDLE ? TOUR_KINDS : r % TOUR_KINDS; }
static int tour_harbor(int r) { return TOUR_AT[r == TOUR_MIDDLE ? 15 : r / TOUR_KINDS]; }
static int tour_has(int r)
{
	const int h = tour_harbor(r), k = tour_kind(r);
	if (k == TK_HALF)
		return h == 14;                 /* City pop's own way down: 1/2 is as far as the noir band, 1/8 the drift */
	return h != 9 || k >= TK_WAY;           /* (1001 and 1011 are one harbor, measured at 1011) */
}
static int tour_next(int h)                     /* the harbor after h */
{
	for (int i = 0; i < 16; i++)
		if (TOUR_AT[i] == h)
			return TOUR_AT[(i + 1) % 16];
	return 0;
}
static float tour_slider(int r, int phase, int i)
{
	const int h = tour_harbor(r), k = tour_kind(r), bit = 8 >> i;
	if (phase && (k == TOUR_KINDS || (k == TK_WAY && ((h ^ tour_next(h)) & bit))))
		return 0.5f;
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
	} else if (k == TOUR_KINDS)
		strcpy(way, "all four at 50%");
	TOUR_PRINTF("QUAD %s %-21s %-32s %-3s  plan %u.%u  avg %u.%u%%  max %u.%u%%  late %u  lean %u%s%s\n", tour_bits(h), qd_harbor_at(h)->name, way,
	            TOUR_KIND[k].name, w->plan / 10u, w->plan % 10u, w->avg / 10u, w->avg % 10u, w->worst / 10u, w->worst % 10u, w->late, w->lean,
	            w->guest ? "  visitor" : "", w->noir == 0 ? "" : w->noir == 1 ? "  noir: dub" : w->noir == 2 ? "  noir: drift" : w->noir == 3 ? "  noir: band" : "  noir: up");
}
static void tour_go(int r, uint32_t now)
{
	TR.row = (uint8_t)r;
	TR.phase = 0;
	TR.since = TR.good = now;
}
static uint16_t tour_tenths(float x) { return (uint16_t)(x < 0.0f ? 0.0f : x > 6500.0f ? 65000.0f : 10.0f * x + 0.5f); }
static void tour_take(int keep)
{
	TOUR_LOCK();
	const float sum = tour_acc.sum, worst = tour_acc.worst, plan = tour_acc.plan;
	const uint32_t n = tour_acc.n, late = tour_acc.late;
	const uint8_t lean = tour_acc.lean, guest = tour_acc.guest;
	tour_acc.sum = tour_acc.worst = tour_acc.plan = 0.0f;
	tour_acc.n = tour_acc.late = 0;
	tour_acc.lean = tour_acc.guest = 0;
	TOUR_UNLOCK();
	if (!keep || !n)
		return;
	tour_row *w = &tour_rows[TR.row];
	w->plan = tour_tenths(plan / (float)n);
	w->avg = tour_tenths(100.0f * sum / (float)n);
	w->worst = tour_tenths(100.0f * worst);
	w->late = (uint16_t)(late > 65535u ? 65535u : late);
	w->lean = lean;
	w->guest = guest;
	w->noir = qd_look()->noir;
	w->round = TR.round;
}

/* ---- the table, a line at a time: a burst would be lost on its way out ---- */
static void tour_table(void) { TR.print = 0; TR.gap = 0; }
static void tour_print(void)                    /* every tick */
{
	if (TR.print < 0 || ++TR.gap < 3u)
		return;
	TR.gap = 0;
	int r = TR.print;
	if (r == 0) {
		int have = 0, all = 0, round = TR.round;
		for (int i = 0; i < TOUR_ROWS; i++) {
			have += tour_rows[i].round == round;
			all += tour_has(i);
		}
		if (!have && round > 1) {               /* (this round has none yet: the whole of the last one) */
			round--;
			have = all;
		}
		TOUR_PRINTF("QUAD ==== " TOUR_VERSION ", round %d: %d of %d places%s ====\n", round, have, all, have < all && round > 1 ? ", the others from the round before" : "");
	}
	while (r < TOUR_ROWS && !tour_rows[r].round)
		r++;
	if (r < TOUR_ROWS) {
		tour_line(r);
		TR.print = (int16_t)(r + 1);
		return;
	}
	TR.print = -1;
	int a = -1, m = -1;
	uint32_t late = 0;
	for (int i = 0; i < TOUR_ROWS; i++) {
		if (!tour_rows[i].round)
			continue;
		a = a < 0 || tour_rows[i].avg > tour_rows[a].avg ? i : a;
		m = m < 0 || tour_rows[i].worst > tour_rows[m].worst ? i : m;
		late += tour_rows[i].late;
	}
	if (a >= 0) {
		TOUR_PRINTF("QUAD worst avg %u.%u%% at %s %s", tour_rows[a].avg / 10u, tour_rows[a].avg % 10u, tour_bits(tour_harbor(a)), TOUR_KIND[tour_kind(a)].name);
		TOUR_PRINTF(", worst max %u.%u%% at %s %s, late %u in all", tour_rows[m].worst / 10u, tour_rows[m].worst % 10u, tour_bits(tour_harbor(m)), TOUR_KIND[tour_kind(m)].name, late);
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
	const int k = tour_kind(TR.row), h = tour_harbor(TR.row), stop = TR.phase ? TOUR_KIND[k].stop : 0;
	int there = 1;
	for (int i = 0; i < 4; i++) {
		const float d = tour_slider(TR.row, TR.phase, i) - TR.f[i], most = dt * (1.0f / 1.5f);
		TR.f[i] += d > most ? most : d < -most ? -most : d;
		there &= d <= most && d >= -most;
		f[i] = TR.f[i];
	}
	uint32_t press = 0;
	if (now - TR.tap < 100u)
		press = TR.tap & 1u ? QB_FFWD : QB_RWD;         /* (which way is in its lowest bit) */
	else if (now - TR.tap > 300u && v->stop_to != stop) {
		TR.tap = (now & ~1u) | (v->stop_to < stop);
		press = TR.tap & 1u ? QB_FFWD : QB_RWD;
	}
	if (v->path != QP_HANDS && v->path != QP_GLIDE)
		tour_ask_hands = 1;

	/* is it as it should be? */
	int ok = there && v->path == QP_HANDS && v->stop == stop && v->stop_to == stop && v->harbor == h && v->to == QD_NONE && v->due == QD_NONE;
	if (TR.phase) {
		if (k == TK_HALF)
			ok = ok && v->noir == 3;
		else if (k == TK_EIGHTH && h == 14)
			ok = ok && v->noir == 2;
		else
			ok = ok && v->noir == 0 && (k == TK_X4 || k == TK_EIGHTH ? v->guest != 0 : v->guest == 0);
	}
	if (TR.phase == 2) {
		if (now - TR.since < 1000u * TOUR_KIND[k].secs)
			return press;
		tour_take(1);
		tour_line(TR.row);
		int r = TR.row;
		do
			r = (r + 1) % TOUR_ROWS;
		while (!tour_has(r));
		if (r < TR.row) {
			tour_table();
			TOUR_PRINTF("QUAD round %u done\n", TR.round);
			TR.round += TR.round < 255u;
		}
		tour_go(r, now);
		return press;
	}
	if (!ok)
		TR.good = now;
	if (now - TR.good < (TR.phase ? TOUR_KIND[k].settle : 16u) || (!TR.phase && !ok)) {
		if (now - TR.since < 1000u * (TR.phase ? TOUR_KIND[k].most : 120u))
			return press;
		TOUR_PRINTF("QUAD %s %s: waited %u s (harbor %u to %u, stop %d, visitor %u, noir %u), measured as it is\n", tour_bits(h), TOUR_KIND[k].name,
		            (unsigned)((now - TR.since) / 1000u), v->harbor, v->to, v->stop, v->guest, v->noir);
	}
	TR.phase++;
	TR.since = TR.good = now;
	if (TR.phase == 2)
		tour_take(0);
	return press;
}
#endif

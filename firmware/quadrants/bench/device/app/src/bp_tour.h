/* SPDX-License-Identifier: MIT
 * The tour: the bench plays its settings by itself and writes down how hard each is to play. First each as it was saved, 40 s; then each at the other
 * stops of the rocker, and with the four sliders all up and all down. About a quarter of an hour, once. Then it prints "the end" and is an instrument.
 *
 * A hand on a slider or a button (not VOL) has the instrument at once; the tour goes on two minutes after the last touch, with the step it was in from the
 * start. "••" + PLAY turns it off, or on again. It never touches the power gesture, VOL or anything stored.
 *
 * It runs with the controls, on the main thread. Only tour_load() is the audio thread's. Include it once, after bp.h, with TOUR_PRINTF (no %f), TOUR_LOCK,
 * TOUR_UNLOCK, TOUR_VERSION, and TOUR_ASK and TOUR_HOLD, which hand bp_ask and bp_hold over to the audio thread. */
#ifndef BP_TOUR_H
#define BP_TOUR_H
#include <string.h>
#include "bp.h"
#define TOUR_QUIET 120000u
enum { TS_UP = 7, TS_DOWN, TS_PER };            /* a setting's places: the rocker at -3 to 3 (0 to 6), the sliders up, and down */
#define TOUR_ROWS (TEN_N * TS_PER)
typedef struct { uint16_t avg, worst; uint8_t late, behind, peak, done, ease; int8_t level; } tour_row;       /* tenths; behind: tenths of a ms; peak: hundredths; level: dB */
static tour_row tour_rows[TOUR_ROWS];
static struct { float sum, worst, behind, most, level, peak; uint32_t n, late; } tour_acc;
static struct {
	uint8_t on, over, part, phase, set, place, warm, paused, armed, fnplay, seen_at;
	int8_t seen_rock;
	uint32_t since, good, quiet, said, end;
	uint16_t hop;                   /* the worst block on the way from one place to the next */
	int16_t print;
	uint8_t gap;
	float avg[4], ref[4];
	uint8_t away[4];
} TR = {.on = 1, .print = -1, .seen_at = 255};

static void tour_load(float load)               /* after each block: the share of its time it took */
{
	tour_acc.sum += load;
	tour_acc.worst = load > tour_acc.worst ? load : tour_acc.worst;
	tour_acc.late += load > 1.0f;
	tour_acc.behind = tour_acc.behind + load > 1.0f ? tour_acc.behind + load - 1.0f : 0.0f;
	tour_acc.most = tour_acc.behind > tour_acc.most ? tour_acc.behind : tour_acc.most;
	tour_acc.level += bp_look.level;
	tour_acc.peak = bp_look.peak > tour_acc.peak ? bp_look.peak : tour_acc.peak;
	tour_acc.n++;
}
static uint16_t tour_tenths(float x) { return (uint16_t)(x < 0 ? 0 : x > 6500 ? 65000 : 10 * x + 0.5f); }
static int tour_db(float x)                     /* 10 log10, to the nearest */
{
	union { float f; uint32_t u; } v = {.f = x + 1e-10f};
	const int e = (int)(v.u >> 23) - 127;
	v.u = (v.u & 0x7FFFFFu) | 0x3F800000u;
	const float l = 3.0103f * ((float)e + (v.f - 1.0f) * (1.3465f - 0.3465f * v.f));
	return (int)(l < 0 ? l - 0.5f : l + 0.5f);
}
static tour_row tour_take(void)
{
	tour_row w = {0};
	TOUR_LOCK();
	const float sum = tour_acc.sum, worst = tour_acc.worst, most = tour_acc.most, level = tour_acc.level, peak = tour_acc.peak;
	const uint32_t n = tour_acc.n, late = tour_acc.late;
	tour_acc.sum = tour_acc.worst = tour_acc.most = tour_acc.level = tour_acc.peak = 0;
	tour_acc.n = tour_acc.late = 0;
	TOUR_UNLOCK();
	if (!n)
		return w;
	w.avg = tour_tenths(100.0f * sum / (float)n);
	w.worst = tour_tenths(100.0f * worst);
	w.late = (uint8_t)(late > 255u ? 255u : late);
	w.behind = (uint8_t)(most > 12.7f ? 255.0f : 20.0f * most + 0.5f);
	w.level = (int8_t)tour_db(level / (float)n);
	w.peak = (uint8_t)(peak > 2.5f ? 250 : 100.0f * peak + 0.5f);
	w.done = 1;
	w.ease = bp_look.ease;
	return w;
}
static const char *tour_stop(int r) { static const char *const S[7] = {"-3", "-2", "-1", "0", "+1", "+2", "+3"}; return S[r + 3]; }
static void tour_say(const char *who, int set, const char *what, const tour_row *w)
{
	static const char *const EASED[4] = {"", "  EASED: last filter in one channel", "  EASED: last filter left out", "  TOO MUCH: blocks left out"};
	TOUR_PRINTF("BENCH %s%2d %-34s %-20s avg %2u.%u%%  max %2u.%u%%  late %u, behind %u.%u ms  level %d dB, peak 0.%02u%s\n", who, set + 1, TEN[set].name, what, w->avg / 10u, w->avg % 10u, w->worst / 10u,
	            w->worst % 10u, w->late, w->behind / 10u, w->behind % 10u, w->level, w->peak > 99 ? 99 : w->peak, EASED[w->ease & 3]);
}
static void tour_line(int i)
{
	static char what[24];
	const int s = i / TS_PER, p = i % TS_PER;
	if (p < TS_UP) {
		strcpy(what, "rocker ");
		strcat(what, tour_stop(p - 3));
		if (p - 3 == TEN[s].rock)
			strcat(what, ", as saved");
	} else
		strcpy(what, p == TS_UP ? "sliders all up" : "sliders all down");
	tour_say("", s, what, &tour_rows[i]);
}
static void tour_table(void) { TR.print = 0; TR.gap = 0; }
/* the table, a line at a time: a burst would be lost on its way out. Every tick */
static void tour_print(void)
{
	if (TR.print < 0 || ++TR.gap < 3u)
		return;
	TR.gap = 0;
	int i = TR.print, have = 0;
	if (!i) {
		for (int k = 0; k < TOUR_ROWS; k++)
			have += tour_rows[k].done;
		TOUR_PRINTF("BENCH ==== " TOUR_VERSION ": %d of %d places measured%s ====\n", have, TOUR_ROWS, TR.over ? ", all done" : TR.on ? ", not done yet" : ", the tour is off");
	}
	while (i < TOUR_ROWS && !tour_rows[i].done)
		i++;
	if (i < TOUR_ROWS) {
		tour_line(i);
		TR.print = (int16_t)(i + 1);
		return;
	}
	TR.print = -1;
	int a = -1, m = -1, b = -1;
	uint32_t late = 0;
	for (int k = 0; k < TOUR_ROWS; k++)
		if (tour_rows[k].done) {
			a = a < 0 || tour_rows[k].avg > tour_rows[a].avg ? k : a;
			m = m < 0 || tour_rows[k].worst > tour_rows[m].worst ? k : m;
			b = b < 0 || tour_rows[k].behind > tour_rows[b].behind ? k : b;
			late += tour_rows[k].late;
		}
	if (a >= 0) {
		const tour_row *A = &tour_rows[a], *M = &tour_rows[m], *B = &tour_rows[b];
		TOUR_PRINTF("BENCH highest average %u.%u%% (setting %d), highest block %u.%u%% (setting %d), between places %u.%u%%\n", A->avg / 10u, A->avg % 10u, a / TS_PER + 1, M->worst / 10u, M->worst % 10u, m / TS_PER + 1, TR.hop / 10u,
		            TR.hop % 10u);
		TOUR_PRINTF("BENCH late %u in all, behind %u.%u ms at most (the sound breaks up at 12)\n", (unsigned)late, B->behind / 10u, B->behind % 10u);
	}
	tour_end();                             /* (the device's own line: the stream, the stack) */
	TOUR_PRINTF(TR.over ? "BENCH ==== the end: that is everything, copy it all ====\n" : "BENCH ==== so far ====\n");
}
/* the next place: part 0 every setting as saved, part 1 all else, setting by setting */
static int tour_next(void)
{
	if (!TR.part) {
		if (++TR.set < TEN_N)
			return 1;
		TR.part = 1;
		TR.set = 0;
		TR.place = 255;
	}
	for (;;) {
		if (++TR.place >= TS_PER) {
			TR.place = 0;
			if (++TR.set >= TEN_N)
				return 0;
		}
		if (TR.place != TEN[TR.set].rock + 3)
			return 1;
	}
}
static void tour_go(uint32_t now, int fresh)
{
	const int p = TR.part ? TR.place : TEN[TR.set].rock + 3, r = p < TS_UP ? p - 3 : TEN[TR.set].rock;
	for (int f = 0; f < 4; f++)
		TOUR_HOLD(f, p == TS_UP ? 1.0f : p == TS_DOWN ? 0.0f : -1.0f);
	TOUR_ASK(fresh ? TR.set : -1, r);
	TR.phase = 0;
	TR.since = TR.good = now;
	(void)tour_take();
}
static void tour_start(uint32_t now) { TR.part = TR.set = TR.over = 0; TR.on = 1; TR.place = 0; TR.paused = 0; tour_go(now, 1); }
/* a hand on the controls. A slider counts when its average has sat more than 8% from where it rested for three ticks: noise never does that */
static uint32_t tour_touch(const float *hand, uint32_t down)
{
	uint32_t why = down;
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
static void tour_enter(uint32_t now)            /* on, or on again after standby */
{
	TR.warm = TR.armed = TR.paused = 0;
	if (TR.on && !TR.over)
		tour_go(now, 1);
}
/* every tick, before the engine is given its buttons. Returns the ones it gets */
static uint32_t tour_tick(uint32_t now, const float *hand, uint32_t down)
{
	uint32_t touch = tour_touch(hand, down);
	if (!TR.armed) {                        /* (the "••" that turned it on doesn't count) */
		TR.armed = !down;
		touch = 0;
		down = 0;
	}
	const int both = (down & (BB_FN | BB_PLAY)) == (BB_FN | BB_PLAY);
	if (both && !TR.fnplay) {
		if (TR.on && !TR.over) {
			TR.on = 0;
			for (int f = 0; f < 4; f++)
				TOUR_HOLD(f, -1.0f);
			TOUR_PRINTF("BENCH tour off: it is yours (the two dots and PLAY start it again)\n");
			(void)tour_take();
			TR.said = now;
		} else {
			TOUR_PRINTF("BENCH tour on\n");
			memset(tour_rows, 0, sizeof tour_rows);
			TR.hop = 0;
			tour_start(now);
		}
	}
	TR.fnplay = both || (TR.fnplay && (down & BB_PLAY));
	if (TR.fnplay)                          /* (that press is not PLAY's) */
		return down & ~(uint32_t)BB_PLAY;
	const int mine = TR.on && !TR.over;
	if (touch && !(touch == BB_FN)) {
		if (mine && !TR.paused) {
			TR.paused = 1;
			for (int f = 0; f < 4; f++)
				TOUR_HOLD(f, -1.0f);
			TOUR_PRINTF("BENCH paused: a hand on %s (the tour goes on 2 minutes after the last touch)\n", touch & 0xFFFFu ? "a button" : "a slider");
			(void)tour_take();
			TR.said = now;
		}
		TR.quiet = now;
	}
	if (!mine || TR.paused) {               /* yours: what it costs, every ten seconds and at each change */
		const int at = bp_look.at, rock = bp_look.rock;
		if (bp_look.ready && (at != TR.seen_at || rock != TR.seen_rock || now - TR.said >= 10000u)) {
			const tour_row w = tour_take();
			if (now - TR.said >= 2000u && TR.seen_at < TEN_N && bp_look.playing) {
				static char what[24];
				strcpy(what, "rocker ");
				strcat(what, tour_stop(TR.seen_rock));
				tour_say("by hand ", TR.seen_at, what, &w);
			}
			TR.seen_at = (uint8_t)at;
			TR.seen_rock = (int8_t)rock;
			TR.said = now;
		}
		if (mine && now - TR.quiet >= TOUR_QUIET) {
			if (!bp_look.playing)
				TR.quiet = now;         /* (stopped: it waits) */
			else {
				TR.paused = 0;
				TOUR_PRINTF("BENCH on again\n");
				tour_go(now, 1);
			}
		}
		return down;
	}
	/* the tour's own: there, settled, measured */
	const int p = TR.part ? TR.place : TEN[TR.set].rock + 3;
	const int there = bp_look.ready && bp_look.at == TR.set && bp_look.rock == (p < TS_UP ? p - 3 : TEN[TR.set].rock);
	if (!TR.phase) {
		if (!there)
			TR.good = now;
		if (now - TR.good >= 1000u) {
			const tour_row w = tour_take();
			TR.hop = w.worst > TR.hop ? w.worst : TR.hop;
			TR.phase = 1;
			TR.since = now;
		}
	} else if (now - TR.since >= (TR.part ? 5000u : 40000u)) {
		const int i = TR.set * TS_PER + p, was = TR.set, part = TR.part;
		tour_rows[i] = tour_take();
		tour_line(i);
		if (tour_next())
			tour_go(now, TR.set != was || TR.part != part);
		else {
			TR.over = 1;
			TR.end = now;
			TR.set = TR.part = 0;
			for (int f = 0; f < 4; f++)
				TOUR_HOLD(f, -1.0f);
			TOUR_ASK(0, 9);
			tour_table();
		}
	}
	return 0;
}
/* the lights it wants: 1 the one next to PLAY, while it measures; 2 all, one after the other, when it is done */
static int tour_lights(uint32_t now) { return TR.over ? (now - TR.end < 6000u ? 2 : 0) : TR.on && !TR.paused && (now & 1023u) < 512u; }
#endif

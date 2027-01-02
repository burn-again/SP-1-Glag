/* SPDX-License-Identifier: MIT
 * The tour: the SP-1 sails itself through everything it has and writes down what each place takes and whether the sound held.
 *   Places 1 to 128     every harbor once: as written, then the other six stops of the rocker, then out over open water to the next
 *   Place 129           the middle of all four sliders
 *   Places 130 to 145   the sixteen crossings that are left
 *   Places 146 to 148   the middle again, at rocker +2 and -2, and the sliders thrown about
 * The glues are dealt at random everywhere, as they are by hand: on each way out, each time the rocker moves, and in the middles others every eight seconds.
 * Each line says which were heard, and after the table comes what the ways under each of them took.
 * Then it prints the whole table and "the end", and is an instrument. It starts at the harbor the sliders are at.
 *
 * A hand on a slider or a button (not VOL) stops it where it is, and the sound is yours from there; it goes on two minutes after the last touch, with the
 * place it was at from the start. "••" + PLAY turns it off, or on again from place 1. It never touches the power gesture, VOL or anything stored.
 *
 * It runs with the controls, on the main thread. Only tour_load() is the audio thread's. Include it once, after hb.h, with TOUR_PRINTF (no %f), TOUR_LOCK,
 * TOUR_UNLOCK, TOUR_VERSION, tour_end(), and TOUR_GO(to, seconds, stop, all), which hands hb_glide, hb_ask and hb_all over to the audio thread. */
#ifndef HB_TOUR_H
#define HB_TOUR_H
#include <string.h>
#include "hb.h"
enum { TOUR_ROWS = 148, TOUR_QUIET = 120000, TOUR_LAST = 30000 };       /* ms: how long a hand has it; the longest wait for a place to settle */
enum { TK_STOP, TK_LEG, TK_MID, TK_THROW };
/* glue: which were heard, a bit each; avg, worst: tenths; behind: tenths of a ms; peak: hundredths; level: dB; at: how far over it was in the longest block, hundredths; in: who played in it */
typedef struct { uint16_t avg, worst, in; uint8_t late, behind, peak, rest, at, done; int8_t level; uint16_t glue; } tour_row;
static tour_row tour_rows[TOUR_ROWS];
static struct { float sum, worst, behind, most, level, peak; uint32_t n, late; uint16_t in, glue; uint8_t at, rest; } tour_acc;
static struct { float worst, most; uint16_t late, in, glue; float s[4]; uint8_t home, lines; int8_t stop; uint32_t said; } tour_hic;
static volatile int8_t tour_f = -1;     /* the slider that is on its way */
static struct {
	uint8_t on, over, phase, base, warm, paused, armed, fnplay, gap, throws, was_at;
	int16_t step, print;
	uint32_t since, good, quiet, end, began;
	uint16_t hop, hopglue;          /* the longest block between places; and the glues there */
	float avg[4], ref[4];
	uint8_t away[4];
} TR = {.on = 1, .print = -1};

/* the slider each crossing moves: round all sixteen harbors, and round again by the other sixteen ways. And the rocker on each */
static const uint8_t TOUR_F[32] = {0, 2, 1, 3, 1, 2, 0, 1, 0, 3, 0, 2, 3, 1, 3, 2, 3, 2, 0, 3, 0, 1, 0, 2, 1, 3, 1, 2, 0, 2, 3, 1};
static const int8_t TOUR_R[32] = {0, 2, 0, -2, 0, 1, 0, -3, 0, 3, 0, -1, 0, 2, 0, -2, 0, 0, 0, 0, 0, 0, 0, 0, 2, 2, 2, 2, -2, -2, -2, -2};
typedef struct { uint8_t kind, from, to, f; int8_t stop; uint16_t ms; } tour_place;
static int tour_corner(int leg)         /* where a crossing starts */
{
	int h = TR.base;
	for (int i = 0; i < leg; i++)
		h ^= 8 >> TOUR_F[i];
	return h;
}
static tour_place tour_at(int i)
{
	static const int8_t STOPS[7] = {0, 1, 2, 3, -1, -2, -3};
	tour_place p = {TK_STOP, 0, 0, 0, 0, 6000};
	if (i < 128 && i % 8 < 7) {
		p.from = p.to = (uint8_t)tour_corner(i / 8);
		p.stop = STOPS[i % 8];
		p.ms = p.stop ? 6000 : 16000;
	} else if (i < 128 || (i > 128 && i < 145)) {
		const int l = i < 128 ? i / 8 : i - 129 + 16;
		p.kind = TK_LEG;
		p.f = TOUR_F[l];
		p.from = (uint8_t)tour_corner(l);
		p.to = (uint8_t)(p.from ^ 8 >> p.f);
		p.stop = TOUR_R[l];
	} else {
		p.kind = i == 147 ? TK_THROW : TK_MID;
		p.from = p.to = TR.base;
		p.stop = i == 145 ? 2 : i == 146 ? -2 : 0;
		p.ms = i == 128 ? 33000 : i < 147 ? 25000 : 15000;
	}
	return p;
}

/* ---- the audio thread: after each block, the share of its time it took ---- */
static uint16_t tour_glue(void)         /* the glues there are now */
{
	const int a = hb_look.glue, b = hb_look.glue2;
	return (uint16_t)(hb_look.glued < 0.3f ? 0 : (a < 0 ? 0 : 1u << a) | (b < 0 ? 0 : 1u << b));
}
static void tour_load(float load)
{
	tour_acc.glue |= tour_glue();
	tour_acc.sum += load;
	if (load > tour_acc.worst) {
		tour_acc.worst = load;
		tour_acc.in = hb_look.in;
		tour_acc.at = tour_f < 0 ? 0 : (uint8_t)(100.0f * hb_look.s[tour_f & 3]);
	}
	const int late = load > 1.0f;
	tour_acc.late += (uint32_t)late;
	tour_acc.behind = tour_acc.behind + load > 1.0f ? tour_acc.behind + load - 1.0f : 0.0f;
	tour_acc.most = tour_acc.behind > tour_acc.most ? tour_acc.behind : tour_acc.most;
	tour_acc.level += hb_look.level;
	tour_acc.peak = hb_look.peak > tour_acc.peak ? hb_look.peak : tour_acc.peak;
	tour_acc.rest = hb_look.eased > tour_acc.rest ? hb_look.eased : tour_acc.rest;
	tour_acc.n++;
	if (late) {                             /* (a long block: where it was) */
		tour_hic.late++;
		tour_hic.most = tour_acc.behind > tour_hic.most ? tour_acc.behind : tour_hic.most;
		if (load > tour_hic.worst) {
			tour_hic.worst = load;
			tour_hic.in = hb_look.in;
			tour_hic.glue = tour_glue();
			tour_hic.home = hb_look.home;
			tour_hic.stop = hb_look.stop;
			for (int f = 0; f < 4; f++)
				tour_hic.s[f] = hb_look.s[f];
		}
	}
}

/* ---- the lines ---- */
static uint16_t tour_tenths(float x) { return (uint16_t)(x < 0 ? 0 : x > 6500 ? 65000 : 10 * x + 0.5f); }
static int tour_db(float x)             /* 10 log10, to the nearest */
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
	w.in = tour_acc.in;
	w.at = tour_acc.at;
	w.rest = tour_acc.rest;
	w.glue = tour_acc.glue;
	tour_acc.glue = 0;
	tour_acc.sum = tour_acc.worst = tour_acc.most = tour_acc.level = tour_acc.peak = 0;
	tour_acc.n = tour_acc.late = tour_acc.rest = 0;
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
	return w;
}
static const char *tour_harbor(char *b, int h)
{
	for (int f = 0; f < 4; f++)
		b[f] = (char)('0' + (h >> (3 - f) & 1));
	b[4] = 0;
	return b;
}
/* who plays, the ten lines of a piece: Kit, second kit, Bass, Arp, second arp, Loop, Tune, aNswer, Pad, Wind and noise */
static const char *tour_who(char *b, uint16_t in)
{
	static const char L[] = "KkBAaLTNPW";
	for (int i = 0; i < 10; i++)
		b[i] = in >> i & 1 ? L[i] : '-';
	b[10] = 0;
	return b;
}
static const char *tour_stop(int r) { static const char *const S[7] = {"-3", "-2", "-1", " 0", "+1", "+2", "+3"}; return S[r + 3]; }
static void tour_line(int i)
{
	const tour_row *w = &tour_rows[i];
	const tour_place p = tour_at(i);
	char what[40], a[5], who[11], with[72];
	tour_harbor(a, p.from);
	strcpy(what, p.kind == TK_MID ? "the middle of everything" : p.kind == TK_THROW ? "sliders thrown about" : a);
	if (p.kind == TK_LEG) {
		strcat(what, " to ");
		strcat(what, tour_harbor(a, p.to));
		strcat(what, " by F");
		const char d[2] = {(char)('1' + p.f), 0};
		strcat(what, d);
	}
	TOUR_PRINTF("TOUR %3d of %d  %-24s rocker %s  avg %2u.%u%%  max %2u.%u%%  late %u, behind %u.%u ms  level %d dB, peak 0.%02u  %s  glue %s%s", i + 1, TOUR_ROWS, what, tour_stop(p.stop), w->avg / 10u, w->avg % 10u,
	            w->worst / 10u, w->worst % 10u, w->late, w->behind / 10u, w->behind % 10u, w->level, w->peak > 99 ? 99 : w->peak, tour_who(who, w->in), (hb_glues(with, w->glue), with), p.kind == TK_LEG ? "" : "\n");
	if (p.kind == TK_LEG)
		TOUR_PRINTF("  longest at F%d .%02u\n", p.f + 1, w->at > 99 ? 99 : w->at);
	if (w->rest)
		TOUR_PRINTF("TOUR   EASED: %u of them rested there, too much for the chip\n", w->rest);
}
static void tour_hiccup(uint32_t now)   /* at once, one a second at most: where a block took longer than it lasts */
{
	if (!tour_hic.late || now - tour_hic.said < 1000u)
		return;
	TOUR_LOCK();
	const uint16_t late = tour_hic.late, in = tour_hic.in, glue = tour_hic.glue;
	const float worst = tour_hic.worst, most = tour_hic.most;
	float s[4];
	memcpy(s, tour_hic.s, sizeof s);
	const int home = tour_hic.home, stop = tour_hic.stop;
	tour_hic.late = 0;
	tour_hic.worst = tour_hic.most = 0;
	TOUR_UNLOCK();
	tour_hic.said = now;
	if (tour_hic.lines >= 120u)
		return;
	tour_hic.lines++;
	char a[5], who[11], with[72];
	hb_glues(with, glue);
	const uint32_t w = tour_tenths(100.0f * worst), b = (uint32_t)(20.0f * most + 0.5f);
	TOUR_PRINTF("TOUR   HICCUP by %s rocker %s, sliders .%02d .%02d .%02d .%02d: %u long blocks, longest %u.%u%%, behind %u.%u ms  %s  glue %s\n", tour_harbor(a, home), tour_stop(stop), (int)(99.0f * s[0]), (int)(99.0f * s[1]),
	            (int)(99.0f * s[2]), (int)(99.0f * s[3]), late, (unsigned)(w / 10u), (unsigned)(w % 10u), (unsigned)(b / 10u), (unsigned)(b % 10u), tour_who(who, in), with);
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
		TOUR_PRINTF("TOUR ==== " TOUR_VERSION ": %d of %d places measured%s ====\n", have, TOUR_ROWS, TR.over ? ", all done" : TR.on ? ", not done yet" : ", the tour is off");
	}
	while (i < TOUR_ROWS && !tour_rows[i].done)
		i++;
	if (i < TOUR_ROWS) {
		tour_line(i);
		TR.print = (int16_t)(i + 1);
		return;
	}
	if (i < TOUR_ROWS + 12) {               /* what the crossings and middles under each glue took */
		uint32_t n = 0, sum = 0, late = 0, top = 0, where = 0;
		for (int k = 0; k < TOUR_ROWS; k++)
			if (tour_rows[k].done && tour_rows[k].glue >> (i - TOUR_ROWS) & 1 && tour_at(k).kind != TK_STOP) {
				n++;
				sum += tour_rows[k].avg;
				late += tour_rows[k].late;
				if (tour_rows[k].worst > top)
					top = tour_rows[k].worst, where = (uint32_t)k + 1u;
			}
		char with[72];
		hb_glues(with, 1u << (i - TOUR_ROWS));
		if (n)
			TOUR_PRINTF("TOUR glue %-8s on %2u ways and middles  avg %2u.%u%%  max %2u.%u%% (place %u)  late %u\n", with, (unsigned)n, (unsigned)(sum / n / 10u), (unsigned)(sum / n % 10u),
			            (unsigned)(top / 10u), (unsigned)(top % 10u), (unsigned)where, (unsigned)late);
		TR.print = (int16_t)(i + 1);
		return;
	}
	TR.print = -1;
	int a = -1, m = -1, b = -1, rest = 0;
	uint32_t late = 0;
	for (int k = 0; k < TOUR_ROWS; k++)
		if (tour_rows[k].done) {
			a = a < 0 || tour_rows[k].avg > tour_rows[a].avg ? k : a;
			m = m < 0 || tour_rows[k].worst > tour_rows[m].worst ? k : m;
			b = b < 0 || tour_rows[k].behind > tour_rows[b].behind ? k : b;
			late += tour_rows[k].late;
			rest += tour_rows[k].rest > 0;
		}
	if (a >= 0) {
		const tour_row *A = &tour_rows[a], *M = &tour_rows[m], *B = &tour_rows[b];
		TOUR_PRINTF("TOUR highest average %u.%u%% (place %d), longest block %u.%u%% (place %d), between places %u.%u%%; a part had to rest at %d places\n", A->avg / 10u, A->avg % 10u, a + 1, M->worst / 10u, M->worst % 10u,
		            m + 1, TR.hop / 10u, TR.hop % 10u, rest);
		TOUR_PRINTF("TOUR late %u in all, behind %u.%u ms at most (the sound breaks up at 12)\n", (unsigned)late, B->behind / 10u, B->behind % 10u);
	}
	tour_end();                             /* (the device's own line: the stream, the stack) */
	TOUR_PRINTF(TR.over ? "TOUR ==== the end: that is everything, copy it all ====\n" : "TOUR ==== so far ====\n");
}

/* ---- from place to place ---- */
static void tour_to(float *s, int h)
{
	for (int f = 0; f < 4; f++)
		s[f] = (float)(h >> (3 - f) & 1);
}
static void tour_go(uint32_t now)
{
	const tour_place p = tour_at(TR.step);
	float s[4];
	tour_to(s, p.from);
	TOUR_GO(s, 2.0f, p.stop, 1);
	tour_f = -1;
	TR.phase = TR.throws = 0;
	TR.since = TR.good = now;
	const tour_row w = tour_take();
	(void)w;
}
static void tour_start(uint32_t now)
{
	TR.on = 1;
	TR.step = TR.paused = TR.over = 0;
	TR.hop = 0;
	TR.base = 0;
	for (int f = 0; f < 4; f++)
		TR.base |= (uint8_t)((hb_look.s[f] > 0.5f) << (3 - f));
	TR.began = now;
	memset(tour_rows, 0, sizeof tour_rows);
	tour_hic.lines = 0;
	TOUR_PRINTF("TOUR on: " TOUR_VERSION ", %d places, about 40 minutes. Hands off and it does the rest\n", TOUR_ROWS);
	TOUR_PRINTF("TOUR (sliders F1 F2 F3 F4, 1 is up; who plays: Kit k Bass Arp a Loop Tune aNswer Pad Wind)\n");
	tour_go(now);
}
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
static void tour_enter(uint32_t now, int first)         /* on, or on again after standby */
{
	TR.warm = TR.armed = TR.paused = 0;
	if (first)
		tour_start(now);
	else if (TR.on && !TR.over)
		tour_go(now);
}
static void tour_kept(void)             /* T1 to T4 held: the place is written down too */
{
	if (hb_look.at && hb_look.at != TR.was_at && !hb_look.going) {
		char a[5], with[72];
		float s[4];
		for (int f = 0; f < 4; f++)
			s[f] = hb_look.s[f];
		hb_glues(with, tour_glue());
		TOUR_PRINTF("TOUR   AT T%d: near %s rocker %s, sliders .%02d .%02d .%02d .%02d  glue %s\n", hb_look.at, tour_harbor(a, hb_look.home), tour_stop(hb_look.stop), (int)(99.0f * s[0]), (int)(99.0f * s[1]), (int)(99.0f * s[2]),
		            (int)(99.0f * s[3]), with);
	}
	TR.was_at = hb_look.at;
}
/* every tick, before the player is given its buttons. Returns the ones it gets */
static uint32_t tour_tick(uint32_t now, const float *hand, uint32_t down)
{
	uint32_t touch = tour_touch(hand, down);
	tour_hiccup(now);
	tour_kept();
	if (!TR.armed) {                        /* (the "••" that turned it on doesn't count) */
		TR.armed = !down;
		touch = 0;
		down = 0;
	}
	const int both = (down & (BB_FN | BB_PLAY)) == (BB_FN | BB_PLAY);
	if (both && !TR.fnplay) {
		if (TR.on && !TR.over) {
			TR.on = 0;
			TOUR_GO(0, 2.0f, 9, 1);
			TOUR_PRINTF("TOUR off: it is yours (the two dots and PLAY start it again, from place 1)\n");
		} else
			tour_start(now);
	}
	TR.fnplay = both || (TR.fnplay && (down & BB_PLAY));
	if (TR.fnplay)                          /* (that press is not PLAY's) */
		return down & ~(uint32_t)BB_PLAY;
	const int mine = TR.on && !TR.over;
	if (touch && touch != BB_FN) {
		if (mine && !TR.paused) {
			TR.paused = 1;
			tour_f = -1;
			float s[4];
			for (int f = 0; f < 4; f++)
				s[f] = hb_look.s[f];
			TOUR_GO(s, 0.1f, 9, 0);         /* (where it is, until a slider is moved) */
			TOUR_PRINTF("TOUR paused: a hand on %s (it goes on 2 minutes after the last touch)\n", touch & 0xFFFFu ? "a button" : "a slider");
		}
		TR.quiet = now;
	}
	if (!mine)
		return down;
	if (TR.paused) {
		if (!hb_look.playing)
			TR.quiet = now;                 /* (stopped: it waits) */
		if (now - TR.quiet >= TOUR_QUIET) {
			TR.paused = 0;
			TOUR_PRINTF("TOUR on again\n");
			tour_go(now);
		}
		return down;
	}
	/* there, settled, measured */
	const tour_place p = tour_at(TR.step);
	const uint32_t t = now - TR.since;
	float s[4];
	int done = 0;
	if (!TR.phase) {
		if (!(hb_look.still && hb_look.home == p.from && hb_look.stop == p.stop))
			TR.good = now;
		if (now - TR.good < 400u && t < TOUR_LAST)
			return 0;
		const tour_row w = tour_take();
		TR.hop = w.worst > TR.hop ? w.worst : TR.hop;
		TR.hopglue = p.kind == TK_STOP ? w.glue : 0;
		TR.throws = 0;
		TR.phase = 1;
		TR.since = now;
		tour_to(s, p.from);
		if (p.kind == TK_LEG) {
			s[p.f] = 0.5f;
			tour_f = (int8_t)p.f;
			TOUR_GO(s, 4.0f, 9, 0);
		} else if (p.kind == TK_MID) {
			s[0] = s[1] = s[2] = s[3] = 0.5f;
			TOUR_GO(s, 5.0f, 9, 0);
		}
		return 0;
	}
	if (p.kind == TK_STOP)
		done = t >= p.ms;
	else if (p.kind == TK_LEG) {            /* four seconds out, six in the middle, four on, and until the next piece is all there */
		if (TR.phase == 1 && t >= 10000u) {
			tour_to(s, p.to);
			TOUR_GO(s, 4.0f, 9, 0);
			TR.phase = 2;
			TR.good = now;
		} else if (TR.phase == 2) {
			if (!(hb_look.still && hb_look.home == p.to))
				TR.good = now;
			done = now - TR.good >= 400u || t >= 10000u + TOUR_LAST;
		}
	} else if (p.kind == TK_MID) {
		if (TR.phase == 1 && t >= 12000u) {
			const tour_row w = tour_take();
			TR.hop = w.worst > TR.hop ? w.worst : TR.hop;
			TR.phase = 2;
		}
		if (TR.phase == 2 && t >= 12000u + 8000u * (TR.throws + 1u)) {
			TR.throws++;
			hb_deal();              /* (others) */
		}
		done = t >= 12000u + p.ms;
	} else {                                /* thrown: another corner every second and a half */
		if (t >= 1500u * (TR.throws + 1u)) {
			static const uint8_t TO[9] = {15, 6, 9, 0, 11, 4, 13, 2, 15};
			tour_to(s, TO[TR.throws % 9u]);
			TOUR_GO(s, 0.25f, 9, 0);
			TR.throws++;
		}
		done = t >= p.ms;
	}
	if (!done)
		return 0;
	tour_rows[TR.step] = tour_take();
	tour_rows[TR.step].glue |= TR.hopglue;
	tour_f = -1;
	tour_line(TR.step);
	if (!(TR.step % 16))
		TOUR_PRINTF("TOUR   %u minutes so far, %d places to go\n", (unsigned)((now - TR.began) / 60000u), TOUR_ROWS - 1 - TR.step);
	if (++TR.step < TOUR_ROWS)
		tour_go(now);
	else {
		TR.over = 1;
		TR.end = now;
		TOUR_GO(0, 3.0f, 0, 1);         /* (back under the hand) */
		tour_table();
	}
	return 0;
}
/* the lights it wants: 1 the one next to PLAY blinks, 2 all, one after the other, when it is done */
static int tour_lights(uint32_t now) { return TR.over ? (now - TR.end < 8000u ? 2 : 0) : TR.on && !TR.paused; }
#endif

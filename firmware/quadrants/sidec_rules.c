/* SPDX-License-Identifier: MIT
 * In the firmware only (with QD_SIDEC): side C's notes, made up as it plays (sidec_rules.h, RULES.md). The rules are The Living LFO's, as they are
 * (sidec/rules_v23.h, made by sidec/rules.py; sidec/rules_hand.h); here what they decide becomes what each piece's players are given:
 * who plays it, its key, how hard and how long, as the piece was tuned (sidec/parts.h, made by sidec/pack.py). */
#ifdef QD_SIDEC
#include <string.h>
#include "sidec_rules.h"
/* v23's parts, and what happens (as the tuner has them) */
enum { LG_PAD, LG_LOW, LG_ARP, LG_MEL, LG_ANS, LG_BASS, LG_COMP, LG_MORE, LG_DRUMS, LG_HATS, LG_WIND, LG_SIREN, LG_HAMMER, LG_N };
enum { LE_ON, LE_OFF, LE_DRUM, LE_HAT, LE_CHORD, LE_HAMMER, LE_STEP };
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-variable"
#include "sidec/rules_v23.h"
#include "sidec/rules_hand.h"
#pragma GCC diagnostic pop
typedef struct {                        /* one of v23's parts, in a piece */
	int8_t who, oct;                        /* its player, or -1; semitones up */
	uint8_t top;                            /* it is played no harder (the pad: as hard as this) */
	uint8_t many;                           /* the pad: so many notes of the chord */
	uint16_t least;                         /* ms */
	float longer, soft, low;                /* times as long; its level by this, and no less than that */
} sc_part;
typedef struct {
	uint8_t h, seed;
	int8_t echo;                            /* the echo's length, or -1: it follows v23's */
	uint8_t rot, knock;                     /* which drum is which; the hammer */
	uint8_t hit[3];                         /* the drums: no harder */
	uint32_t need;                          /* the movements it needs, bits */
	sc_part part[LG_WIND];
} sc_rules;
#include "sidec/parts.h"
#define RING 1024u                      /* bytes, a power of two */
#define AHEAD 400u                      /* ms the one that plays is composed ahead */
#define LAST 16
#define NONE 255
typedef struct {
	rules r;
	uint8_t ring[RING];
	volatile uint16_t head, tail;           /* bytes written, and read */
	volatile uint32_t upto, read, first;    /* composed to; read to; its first bar line, or 0. ms */
	uint32_t when;                          /* the last record read was for then */
	volatile uint8_t ask, took, h, ready;   /* the request, and the last one taken; the harbor, or NONE */
	volatile int8_t stop;                   /* where the rocker is */
	int8_t at;                              /* and what it composes for */
	uint8_t bar, echo, sent;                /* a bar line came in this tick */
	const sc_rules *p;
	uint32_t ms;
	float bpm, unit, was[STREAMS];
	struct { uint32_t no, from, to; uint8_t who; } last[LAST];
	uint8_t nl;
} set_;
static set_ S[2];
static set_ *C;
static uint8_t stage[256];              /* what the 40 ms have: the movements go before it */
static int staged;
static uint32_t tick_at;
#define BARRIER __asm__ volatile("" ::: "memory")

/* ---- the sound's side ---- */
void rules_ask(int set, int h, int stop)
{
	set_ *s = &S[set & 1];
	s->h = (uint8_t)h;
	s->stop = (int8_t)stop;
	s->ready = 0;
	BARRIER;
	s->ask++;
}
void rules_stop(int set, int stop) { S[set & 1].stop = (int8_t)stop; }
void rules_rest(int set) { S[set & 1].h = NONE; }
int rules_there(int set)
{
	const set_ *s = &S[set & 1];
	return s->h != NONE && s->ask == s->took && s->upto;
}
int rules_ready(int set) { return rules_there(set) && S[set & 1].ready; }
uint32_t rules_first_bar(int set) { return S[set & 1].first; }
uint32_t rules_upto(int set) { return rules_there(set) ? S[set & 1].upto : 0; }
int rules_byte(int set)
{
	set_ *s = &S[set & 1];
	const uint16_t t = s->tail;
	const int b = s->ring[t & (RING - 1u)];
	s->tail = (uint16_t)(t + 1u);
	return b;
}
int rules_due(int set, uint32_t ms)
{
	set_ *s = &S[set & 1];
	const uint16_t t = s->tail;
	s->read = ms;
	if (t == s->head)
		return 0;
	const uint16_t at = (uint16_t)(s->ring[t & (RING - 1u)] | s->ring[(t + 1u) & (RING - 1u)] << 8);
	if ((int16_t)(at - (uint16_t)ms) > 0)
		return 0;
	s->tail = (uint16_t)(t + 2u);
	s->when = ms - (uint16_t)((uint16_t)ms - at);
	return 1;
}
uint32_t rules_when(int set) { return S[set & 1].when; }

/* ---- the records ---- */
static void byte1(int b)
{
	if (staged < (int)sizeof stage)
		stage[staged++] = (uint8_t)b;
}
static void bytes2(uint32_t x) { byte1((int)(x & 255u)); byte1((int)(x >> 8 & 255u)); }
static void many_(uint32_t x)
{
	for (; x > 127u; x >>= 7)
		byte1((int)(x & 127u) | 128);
	byte1((int)x);
}
static int begins(int what, int more)   /* one more record, as of now. 0: no room (it never came to that) */
{
	if (staged > (int)sizeof stage - 24)
		return 0;
	bytes2(tick_at + (uint32_t)(R->now / 48));
	byte1(what << 5 | more);
	return 1;
}
static float top_(float x, float low) { return x < low ? low : x > 1.0f ? 1.0f : x; }
static int key_of(float midi, int oct)
{
	int n = (int)(midi + 0.5f) + oct;
	while (n > 108)
		n -= 12;
	while (n < 22)
		n += 12;
	return n;
}
static int div_of(float steps) { return steps < 2.5f ? 5 : steps < 3.5f ? 6 : steps < 5.0f ? 7 : steps < 7.0f ? 0 : 1; }       /* Glag's echo lengths */
static void struck(int role, int soft, int ring, float v)
{
	role = (role + C->p->rot) % 3;
	v = top_(v, 0.03f);
	const float most = (float)C->p->hit[role] * (1.0f / 255.0f);
	v = v > most ? most : v;
	if (begins(R_HIT, role | soft << 2 | ring << 3))
		bytes2((uint32_t)(4095.0f * v + 0.5f));
}
/* v23 decides something */
static void out_(int kind, int g, float a, float b, float c, float v, uint32_t no, int wait)
{
	static const uint8_t ROLE[9] = {0, 1, 1, 2, 2, 2, 1, 1, 1};
	const sc_rules *p = C->p;
	const uint32_t now = tick_at + (uint32_t)(R->now / 48);
	(void)v;
	switch (kind) {
	case LE_STEP:
		if (no % C->bar == 0u) {
			if (!C->first)
				C->first = now ? now : 1u;
			begins(R_MARK, 1);
			C->sent = 1;
		}
		break;
	case LE_ON: {
		const sc_part *q = &p->part[g];
		if (q->who < 0)
			break;
		int ms = (int)(1000.0f * c);
		ms = (int)((float)(ms < q->least ? q->least : ms) * q->longer);
		ms = ms < 25 ? 25 : ms;
		int vel = (int)(127.0f * top_(b * q->soft, q->low));
		vel = vel > q->top ? q->top : vel < 1 ? 1 : vel;
		if (!begins(R_NOTE, q->who))
			break;
		byte1(key_of(a, q->oct));
		byte1(vel);
		byte1((int)(no & 255u));
		many_((uint32_t)(wait > 0 ? wait / 48 : 0));
		many_((uint32_t)ms);
		C->last[C->nl].no = no;
		C->last[C->nl].from = now + (uint32_t)(wait > 0 ? wait / 48 : 0);
		C->last[C->nl].to = C->last[C->nl].from + (uint32_t)ms;
		C->last[C->nl].who = (uint8_t)q->who;
		C->nl = (uint8_t)((C->nl + 1u) % LAST);
		break;
	}
	case LE_OFF:                            /* before its time */
		for (int i = 0; i < LAST; i++)
			if (C->last[i].no == no && C->last[i].to > now) {
				C->last[i].to = 0;
				if (begins(R_LET, C->last[i].who))
					byte1((int)(no & 255u));
			}
		break;
	case LE_DRUM: {
		const sc_part *q = &p->part[LG_DRUMS];
		const int d = (int)a % 9;
		if (q->who >= 0)
			struck(ROLE[d], d > 5, d == 4 || d == 5, b * q->soft * (d == 5 ? 0.7f : 1.0f));
		break;
	}
	case LE_HAT: {
		const sc_part *q = &p->part[LG_HATS];
		if (q->who >= 0)
			struck(a == 1.0f ? 1 : 2, a != 0.0f, 0, b * q->soft);
		break;
	}
	case LE_CHORD: {
		const sc_part *q = &p->part[LG_PAD];
		const int most = clampf(2.0f * R->snd[S_PAD_EXT], 0.0f, 1.0f) > 0.3f ? 4 : 3, n = q->many < most ? q->many : most;
		begins(R_MARK, 0);
		if (q->who < 0 || !begins(R_CHORD, q->who))
			break;
		byte1(n);
		byte1(q->top);
		for (int i = 0; i < n; i++)
			byte1(key_of((float)R->pad_m[i], q->oct));
		break;
	}
	case LE_HAMMER:
		if (p->knock && begins(R_KNOCK, 0)) {
			bytes2((uint32_t)(16.0f * a + 0.5f));
			bytes2((uint32_t)(4095.0f * (b > 1.0f ? 1.0f : b) + 0.5f));
		}
		break;
	default:
		break;
	}
}
/* the tempo, and how long its bar is: as many of its steps as come to 4 s at most */
static void tempo(int always)
{
	const float bpm = 15.0f / (R->grid > 0.01f ? R->grid : 0.25f), d = bpm - C->bpm;
	if (!always && d < 0.002f * bpm && d > -0.002f * bpm)
		return;
	C->bpm = bpm;
	C->unit = 240000.0f / bpm;
	C->bar = 16;
	while (C->unit > 4000.0f && C->bar > 1) {
		C->unit *= 0.5f;
		C->bar >>= 1;
	}
	if (begins(R_MARK, 2)) {
		union { float f; uint8_t b[4]; } u = {bpm};
		byte1(C->at);
		for (int i = 0; i < 4; i++)
			byte1(u.b[i]);
	}
}
static void put_(set_ *s, const uint8_t *b, int n)
{
	uint16_t h = s->head;
	for (int i = 0; i < n; i++)
		s->ring[h++ & (RING - 1u)] = b[i];
	BARRIER;
	s->head = h;
}
static void frame(set_ *s, int start)
{
	uint8_t mv[6 * STREAMS];
	int n = 0;
	const uint32_t from = s->ms;
	C = s;
	R = &s->r;
	staged = 0;
	for (int i = 0; i < 4; i++) {
		tick_at = s->ms;
		s->sent = 0;
		rules_tick();
		if (start && !i)
			R->now = 0;
		tempo(start && !i);
		if (s->sent && s->at != s->stop) {      /* a bar has begun: at the rocker's stop from here on */
			s->at = s->stop;
			R->E.out.time_scale = p2((float)s->at);
			R->now = 0;
			tempo(1);
		}
		s->ms += 10u;
	}
	const int e = s->p->echo >= 0 ? s->p->echo : div_of(moves_(18));
	if (e != s->echo || start) {
		s->echo = (uint8_t)e;
		R->now = 0;
		begins(R_MARK, 16 | e);
	}
	for (int k = 0; k < STREAMS; k++) {
		if (!(s->p->need >> k & 1u))
			continue;
		const float x = moves_(k), d = x - s->was[k], ad = d < 0.0f ? -d : d, a = x < 0.0f ? -x : x;
		if (!start && ad < (k == 1 || k == 14 ? 0.08f : k == 4 ? 0.03f * a : 0.004f + 0.015f * a))
			continue;
		s->was[k] = x;
		const float y = clampf((x - SPAN[k].lo) / SPAN[k].by, 0.0f, 1.0f);
		const uint32_t u = (uint32_t)(65535.0f * y + 0.5f);
		mv[n++] = (uint8_t)from;
		mv[n++] = (uint8_t)(from >> 8);
		mv[n++] = (uint8_t)((start ? R_SET : R_MOVE) << 5 | k);
		mv[n++] = (uint8_t)u;
		mv[n++] = (uint8_t)(u >> 8);
	}
	put_(s, mv, n);
	put_(s, stage, staged);
	BARRIER;
	s->upto = s->ms;
}
static void begin_(set_ *s, int took)
{
	C = s;
	R = &s->r;
	s->p = 0;
	for (unsigned i = 0; i < sizeof RULES / sizeof *RULES; i++)
		if (RULES[i].h == s->h)
			s->p = &RULES[i];
	s->head = s->tail = 0;
	s->upto = s->read = s->first = s->ms = 0;
	s->ready = 0;
	s->bpm = s->unit = 0.0f;
	s->bar = 16;
	memset(s->last, 0, sizeof s->last);
	s->at = s->stop;
	if (s->p) {
		rules_begin(s->p->h, s->p->seed, p2((float)s->at));
		frame(s, 1);
	}
	BARRIER;
	s->took = (uint8_t)took;
}
/* The one that plays first. What waits to begin is composed two bars ahead, or as far as the ring goes */
static int turn_of(set_ *s)
{
	const int ask = s->ask;
	if (s->h == NONE || !ask)
		return 0;
	if (ask != s->took) {
		begin_(s, ask);
		return 1;
	}
	if (!s->p)
		return 0;
	const uint16_t room = (uint16_t)(RING - (uint16_t)(s->head - s->tail));
	const uint32_t lead = s->upto - s->read, bars = s->first + (uint32_t)(2.0f * s->unit);
	if (!s->ready && ((s->first && s->upto >= bars) || room < sizeof stage + 6 * STREAMS))
		s->ready = 1;
	if (room < sizeof stage + 6 * STREAMS || (s->ready && lead >= AHEAD))
		return 0;
	frame(s, 0);
	return 1;
}
static uint32_t lead_(const set_ *s) { return s->ask == s->took ? s->upto - s->read : AHEAD; }
int sidec_compose(void)
{
	const int first = S[1].h != NONE && S[1].ask && (S[0].h == NONE || !S[0].ask || lead_(&S[1]) < lead_(&S[0]));
	return turn_of(&S[first]) || turn_of(&S[first ^ 1]);
}
#endif

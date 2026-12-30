/* SPDX-License-Identifier: MIT
 * In the firmware only (with QD_SIDEC): side C, thirteen pieces of The Living LFO's. Its rules make up their notes as they play (sidec_rules.c,
 * RULES.md), and up to seven players play them, each as it was tuned: four on Glag's channels, three small ones (sidec_hits.h), a light
 * pad, a light kit, and the wind and the hammer.
 *
 * It is past the rocker's x4. On the way over what plays goes in 45 ms, just before the bar line; the players change
 * instruments in the next 45; and the other side begins on the line. The echo and the room ring on for a second more, and only then, when there is
 * nothing left of them to be heard, are they the new side's. */
#ifdef QD_SIDEC
#include <string.h>
#include "qd_core.h"
#include "sidec_rules.h"
#define NO QD_NONE
typedef struct {
	uint8_t kind, ch, poly, move, pad;      /* ch: 0..3 Glag's, 4..6 a small one's, 7 the light pad; move: the stream its level follows */
	float ref, gain, lp, hp, tone, echo, verb;
	float tn, len, e0, v0, pan, chr;        /* as Glag's channel has them */
	float we, wv, a, d, s, r;               /* its way with the sends; a key's shape, seconds */
} sc_player;
typedef struct { uint8_t how, kit, ch, move; float gain, lp, hp, echo, verb; } sc_kit;  /* how: 1 Glag's (it is one of the players too), 2 a light one */
typedef struct { float gain, hz, echo, verb; } sc_copy;
typedef struct {
	uint8_t h, first, n;
	int8_t room;                            /* one of Glag's four, 4 the small one, 9 none, -1 the Chamber */
	uint8_t no_echo;
	float echo, verb, size, tail, level;
	sc_kit kit;
	sc_copy wind, hammer;
} sc_piece;
#include "sidec/rows.h"
#define PIECES ((int)(sizeof PIECE / sizeof *PIECE))
/* what a piece takes at x1, hundredths of the SP-1's processor, on the model (sidec/README.md) */
static const float TAKES[PIECES] = {42.4f, 38.9f, 36.2f, 48.2f, 35.0f, 37.1f, 38.3f, 38.4f, 40.9f, 43.0f, 43.4f, 36.5f, 47.6f};

#include "cuts.h"
#include "sidec_hits.h"
#ifndef QD_OPEN
#define OW_SLICE 0.0f
#endif

#define MOST 32                         /* notes held or waiting */
#ifdef QD_OPEN
#define SEVEN 12                        /* (sidec_open.h: with the next piece's) */
#else
#define SEVEN 7
#endif
#define OUT 45                          /* ms: what plays goes; and then the players change */
#define IN 45
#define RING 1200                       /* ms the old echo and room are still heard */
#define ANEW (RING + 24)                /* the new ones are there, */
#define COMES 40                        /* and in so many ms heard */
struct sidec_ sidec = {.a = 1.0f, .out = 1.0f};
static struct {
	const sc_piece *p, *next;               /* next: the one on its way in, or 0: the sequencer */
	const sc_player *pl;                    /* its players */
	uint8_t set;                            /* which of the two sets of rules makes up its notes (sidec_rules.h) */
	uint8_t asked, second;                  /* the harbor whose piece is made up meanwhile, or NO: from side A; from here (the other set) */
	int8_t want;                            /* the rocker's stop, for the rules */
	uint8_t line;                           /* a bar has begun */
	uint32_t ms, age;                       /* into the piece; since the players were put on */
	uint32_t late;                          /* ms its notes weren't there yet */
	float bpm;                              /* its sixteenths a minute */
	float unit, at, bar;                    /* a bar of its own, ms; the next one's start, and this one's */
	float frac;                             /* the clock's, when it is slowed */
	uint16_t go;                            /* ms until the change, and 1 */
	uint16_t lead;                          /* ms until it begins */
	uint8_t echo, head, hush;       /* echo: the tape's length, one of Glag's */
	uint8_t froze;                          /* frozen */
	uint8_t hold;                           /* and the echo held */
	uint32_t life, fed;                     /* ms played since the players were put on; and at which of them the held echo began to fill */
	float dry, near, slow;                  /* under a punch-in; what is heard of it past the room and the echo; tide's level at its slow stops */
	float dyn[SEVEN], kit;                  /* the levels as they move */
	struct { float now, step, to; uint32_t left; } s[STREAMS];
} G;
/* the space on its way from one side's to the other's */
static struct {
	uint16_t t;                             /* ms into it, and 1 */
	uint8_t echo, room, mute;               /* which of the two; the room was off */
	float over;                             /* what was heard is this much of what it would be now */
	float g[3];                             /* what the patch says of them till then: tempo, echo, reverb */
	uint8_t space[GL_NSP];
	float size, tail, level;
} T_;
typedef struct { uint8_t on, who, note, vel, chord, line, no; uint16_t at, wait; int32_t left; } held;     /* on: 1 waiting (its own wait: ms), 2 sounding; no: its number */
static held H[MOST];
static uint16_t clock_;
static uint8_t line_[3];                /* the light pad's notes: whose, and 1 */
static float air_[GL_NCP];
static float we_[TP], wv_[TP];
static struct {
	uint32_t rn;
	float lp[2], bp[2], g, a1, a2, a3;      /* the wind */
	float ph, env, low, vel, f, h1;         /* the hammer */
	int n;
} X;

#ifdef QD_OPEN
static float ow_cost(void);
#endif
static float clampf_(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static const sc_piece *piece_of(int h)
{
	for (int i = 0; i < PIECES; i++)
		if (PIECE[i].h == h)
			return &PIECE[i];
	return 0;
}
float sidec_fall(float x)
{
	const int n = (int)x - 1;
	const float f = x - (float)n;
	union { float f; int32_t i; } u;
	u.i = (n + 127) << 23;
	return u.f * (1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * 0.0096181f))));
}
int sidec_has(int h) { return piece_of(h) != 0; }
#ifdef QD_OPEN
float sidec_cost(void) { return G.p ? ow_cost() : 0.0f; }
#else
float sidec_cost(void) { return G.p ? TAKES[G.p - PIECE] : 0.0f; }
#endif

/* ---- who plays: the piece's own; or on the way to another, some of that one's (sidec_open.h) ---- */
#ifdef QD_OPEN
#include "sidec_open.h"
#else
#define KIT (G.p->kit)
#define WIND (G.p->wind)
#define HAMMER (G.p->hammer)
#define MANY (G.p->n)
#define AWAY(i) 0
#define SHARE(i) 1.0f
#define QUIET(i) 0
#define KIT_SHARE 1.0f
#define WIND_SHARE 1.0f
#define KNOCK_SHARE 1.0f
#define MOVES_(j) G.s[j].now
#define KIT_NOW G.s[KIT.move].now
#define MORE_ECHO(i) 0.0f
#define MORE_VERB(i) 0.0f
#define MORE_TONE(i) 0.0f
#define NOW_OF(i, j) G.s[j].now
#endif

/* ---- the notes held ---- */
static void key(int ch, int note, int vel)
{
	if (ch < 4)
		gl_midi_note(ch, note, vel);
	else if (vel)
		tiny_note(&tiny[ch - 4], note, 0.3f + 0.7f * (float)vel * (1.0f / 127.0f));
	else
		tiny_let(&tiny[ch - 4], note);
}
static int same(const held *h)          /* that note sounds for another on that channel */
{
	const int c = G.pl[h->who].ch;
	for (int i = 0; i < MOST; i++)
		if (&H[i] != h && H[i].on == 2 && H[i].note == h->note && G.pl[H[i].who].ch == c)
			return 1;
	return 0;
}
static void seen(const held *h, int vel)
{
	if (qd_note_hook)
		qd_note_hook(h->chord ? 9 + (h->who + h->note) % 3 : h->who % 3, h->note, vel, qd_now());
}
static void end_(held *h)
{
	if (h->on == 2) {
		const int c = G.pl[h->who].ch;
		if (c < 7) {
			if (!same(h))
				key(c, h->note, 0);
		} else if (line_[h->line] == (uint8_t)(h - H) + 1) {
			air_end(h->line);
			line_[h->line] = 0;
		}
		seen(h, 0);
	}
	h->on = 0;
}
static void begin(held *h)
{
	const sc_player *p = &G.pl[h->who];
	int n = 0, old = -1;                    /* no more at once than it was given: the oldest gives way */
	for (int i = 0; i < MOST; i++)
		if (H[i].on == 2 && H[i].who == h->who) {
			n++;
			old = old < 0 || (int16_t)(H[i].at - H[old].at) < 0 ? i : old;
		}
	if (n >= p->poly && old >= 0)
		end_(&H[old]);
	if (p->ch < 7) {
		if (same(h))
			key(p->ch, h->note, 0);
		key(p->ch, h->note, h->vel);
	} else {
		int l = -1;
		for (int i = 0; i < 3; i++)
			l = l < 0 && !line_[i] ? i : l;
		if (l < 0) {
			l = 0;
			for (int i = 1; i < 3; i++)
				l = (int16_t)(H[line_[i] - 1].at - H[line_[l] - 1].at) < 0 ? i : l;
			H[line_[l] - 1].on = 0;
		}
		line_[l] = (uint8_t)(h - H) + 1;
		h->line = (uint8_t)l;
		air_note(l, h->note, h->vel);
	}
	h->on = 2;
	h->at = ++clock_;
	seen(h, h->vel);
}
static void put(int who, int note, int vel, int left, int chord, int no, int wait)
{
	int k = 0;
	if (AWAY(who))
		return;
	for (int i = 0; i < MOST; i++) {
		if (!H[i].on) {
			k = i;
			break;
		}
		k = (int16_t)(H[i].at - H[k].at) < 0 ? i : k;
	}
	if (H[k].on)
		end_(&H[k]);
	H[k] = (held){.on = 1, .who = (uint8_t)who, .note = (uint8_t)note, .vel = (uint8_t)vel, .chord = (uint8_t)chord, .no = (uint8_t)no, .wait = (uint16_t)wait, .at = clock_, .left = left};
}
static void let_all(int chords)         /* every note let go, and the chord's too */
{
	for (int i = 0; i < MOST; i++)
		if (H[i].on && (chords || !H[i].chord))
			end_(&H[i]);
}

/* ---- the notes as the rules make them up: the records of one ms (sidec_rules.h) ---- */
static int rd_;                         /* from which set */
static uint32_t byte_(void) { return (uint32_t)rules_byte(rd_); }
static uint32_t many(void)              /* a number, seven bits a byte, the lowest first */
{
	uint32_t x = 0, b;
	int n = 0;
	do {
		b = byte_();
		x |= (b & 127u) << n;
		n += 7;
	} while (b & 128u);
	return x;
}
static uint32_t two(void) { const uint32_t x = byte_(); return x | byte_() << 8; }
static float value(int s) { return SPAN[s].lo + (float)two() * (1.0f / 65535.0f) * SPAN[s].by; }        /* a movement's */
static float bpm_(void)
{
	union { float f; uint8_t b[4]; } u;
	for (int i = 0; i < 4; i++)
		u.b[i] = (uint8_t)byte_();
	return u.f;
}
static float unit_(float bpm)           /* a bar, or as much of it as comes to 4 s: ms */
{
	float u = 240000.0f / bpm;
	while (u > 4000.0f)
		u *= 0.5f;
	return u;
}
static void let_(int who, int no)       /* that note let go before its time */
{
	for (int i = 0; i < MOST; i++)
		if (H[i].on && !H[i].chord && H[i].who == who && H[i].no == no)
			end_(&H[i]);
}
static void hit(int b, float vel)
{
	const int role = b & 3, soft = b >> 2 & 1;
	const float ring = b & 8 ? 1.6f : 1.0f;
	if (!KIT.how || QUIET(SEVEN))           /* (a kit there was no channel for) */
		return;
	if (qd_note_hook)
		qd_note_hook(3 + role, role == 0 ? 36 : role == 1 ? 50 : 74, 1 + (int)(126.0f * vel), qd_now());
	if (KIT.how == 2)
		side_drum(KIT.kit, role, soft, vel, ring);
	else if (gl_ready(KIT.ch, GV_KIT)) {
		static const float KG[11] = {0.60f, 1.10f, 1.0f, 2.0f, 1.6f, 1.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.9f};      /* (percs.c) */
		gl_hit h = {(uint8_t)(role == 0 ? 0 : role == 2 ? (ring > 1.2f ? 6 : 2) : soft ? 7 : 1), 0, role == 0 ? 36 : role == 1 ? 50 : 74, vel, role == 0 ? 0.40f : 0.45f, role == 0 ? 0.35f : role == 1 ? 0.22f : 0.12f, 0.3f};
		h.vel = clampf_(h.vel * KG[h.lane], 0.0f, 0.98f);
		gl_kit_hit(KIT.ch, &h);
	}
}
static void hold(int on_)
{
	if (G.hold != on_)
		gl_perform(GF_HOLD_ECHO, on_ ? 1.0f : 0.0f);
	G.hold = (uint8_t)on_;
}
static void moves(float now, float *s_now, float *step, float *to, uint32_t *left) { *to = now; *left = R_FRAME; *step = (*to - *s_now) * (1.0f / (float)R_FRAME); }
static void tempo_(int stop, float bpm)
{
	G.bpm = bpm;
	G.unit = unit_(bpm);
	vw.stop = (int8_t)stop;
	vw.bpm = bpm;
	while (vw.bpm < 45.0f)
		vw.bpm *= 2.0f;
#ifdef QD_OPEN
	ow_rate();
#endif
}
static void record(void)
{
	const int b = (int)byte_(), x = b & 31;
	switch (b >> 5) {
	case R_NOTE: {
		const int note = (int)byte_(), vel = (int)byte_(), no = (int)byte_(), wait = (int)many(), ms = (int)many();
#ifdef QD_OPEN
		if (ow_note(x, note, vel, ms, no, wait))
			break;
#endif
		put(x, note, vel, ms, 0, no, wait);
		break;
	}
	case R_LET:
		let_(x, (int)byte_());
		break;
	case R_HIT: {
		const float v = (float)two() * (1.0f / 4095.0f);
#ifdef QD_OPEN
		if (ow_note(255, x, (int)(255.0f * v), 0, 0, 0))
			break;
#endif
		if (!G.froze)
			hit(x, v);
		break;
	}
	case R_CHORD: {
		const int n = (int)byte_(), vel = (int)byte_();
		for (int i = 0; i < MOST; i++)
			if (H[i].on && H[i].chord)
				end_(&H[i]);
#ifdef QD_OPEN
		ow_chord();
#endif
		for (int j = 0; j < n; j++)
			put(x, (int)byte_(), vel, 1 << 28, 1, 0, 0);
		break;
	}
	case R_KNOCK: {
		const float hz = (float)two() * (1.0f / 16.0f), v = (float)two() * (1.0f / 4095.0f);
		if (G.froze)
			break;
		X.env = 1.0f;
		X.ph = 0.0f;
		X.n = 0;
		X.f = hz * HAMMER.hz;
		X.vel = v;
		break;
	}
	case R_MOVE:
		moves(value(x), &G.s[x].now, &G.s[x].step, &G.s[x].to, &G.s[x].left);
		break;
	case R_SET:
		G.s[x].now = value(x);
		G.s[x].left = 0;
		break;
	default:
		if (x & 16)
			G.echo = (uint8_t)(x & 15);
		else if (x == 2) {
			const int stop = (int)(int8_t)byte_();
			tempo_(stop, bpm_());
			G.at = G.bar + G.unit;
		} else if (x == 1) {            /* a bar begins */
			G.bar = (float)G.ms;
			G.at = G.bar + G.unit;
			G.line = 1;
		} else if (G.froze) {           /* another chord: the held echo is made anew */
			hold(0);
			G.fed = G.life;
		}
		break;
	}
}
static void glide_(void)
{
	for (int s = 0; s < STREAMS; s++)
		if (G.s[s].left) {
			G.s[s].now += G.s[s].step;
			if (--G.s[s].left == 0)
				G.s[s].now = G.s[s].to;
		}
}
uint32_t sidec_late(void) { return G.late; }
/* a ms of the clock's */
static void play(void)
{
	if (G.ms >= rules_upto(G.set)) {        /* (they are not there yet: it waits) */
		G.late++;
		return;
	}
	rd_ = G.set;
	while (rules_due(G.set, G.ms))
		record();
	if (!G.ms)
		gl_room_begin();
	G.ms++;
	G.life++;
	if ((float)G.ms >= G.at + 4.0f) {       /* (the rules say when a bar begins: this is only when they don't) */
		G.bar = G.at;
		G.at += G.unit;
	}
	glide_();
}
static void notes_ms(void)              /* the held ones: a chord begins all at once, and what waits for an instrument waits */
{
	for (int i = 0; i < MOST; i++) {
		held *h = &H[i];
		if (!h->on)
			continue;
		const sc_player *p = &G.pl[h->who];
		if (QUIET(h->who)) {            /* (what is held longer waits for it to come back) */
			if (h->on == 2) {
				const held was = *h;
				end_(h);
				*h = was;
				h->on = 1;
			}
			if (--h->left <= 400)
				h->on = 0;
		} else if (h->on == 1) {
			if (h->wait)
				h->wait--;
			else if ((p->ch > 3 || gl_ready(p->ch, p->kind)) && sea.punch != 4)
				begin(h);
			else if (h->left < 400 && --h->left <= 25)
				h->on = 0;
		} else if (--h->left <= 0)
			end_(h);
	}
}

/* ---- Glag's patch, and the others' dials ---- */
static float tone_of(int i)
{
	const sc_player *p = &G.pl[i];
	return p->tone + clampf_(p->pad ? 0.10f * (NOW_OF(i, 1) - 3.5f) : 0.08f * NOW_OF(i, 14), -0.4f, 0.35f) + MORE_TONE(i);
}
static float echo_bpm(float x)          /* as Glag's tempo has it: 20 to 120 */
{
	while (x > 120.0f)
		x *= 0.5f;
	while (x < 20.0f)
		x *= 2.0f;
	return x;
}
/* what the space is to be: a room only makes sense with its size and tail */
static void space_want(float g[3], uint8_t *space, float *size, float *tail, float *level)
{
	if (!sidec.on) {                        /* (side A's own: what the patch has, and its Chamber. Taken when side C's room has faded: space_ms) */
		*size = *tail = *level = 1.0f;
		space[GL_SP_REVERB] = GR_CHAMBER;
		return;
	}
	const sc_piece *p = G.p;
	const float d = clamp01(0.15f + 0.9f * G.s[16].now + 0.4f * (G.s[17].now - 0.5f)), r = clamp01(0.15f + 0.8f * G.s[19].now);
	const int small = p->room == GR_SMALL && !G.froze;
	g[0] = clamp01((echo_bpm(G.bpm) - 20.0f) * 0.01f);
	g[1] = p->no_echo ? 0.0f : clamp01(d + p->echo);
	g[2] = clamp01(small ? r : r + p->verb);
	*size = p->size;
	*tail = p->tail;
	*level = small ? 1.0f + p->verb * (1.0f / 0.6f) : 1.0f;
	space[GL_SP_REVERB] = (uint8_t)(p->room >= 0 && p->room <= GR_SMALL ? p->room : GR_CHAMBER);
	space[GL_SP_ECHO] = G.echo;
	space[GL_SP_FLAGS] = GL_FLAG_PINGPONG;
#ifdef QD_OPEN
	ow_space(g, size, tail, level);
#endif
	if (G.froze) {                          /* a longer room, and nothing but it */
		space[GL_SP_REVERB] = GR_CHAMBER;
		g[2] = clamp01(0.70f + 0.25f * r);
		*size = 1.0f;
		*tail = 1.5f;
	}
}
static void space_patch(void)
{
	static const uint8_t AT[3] = {GP_TEMPO, GP_DELAY, GP_REVERB};
	float g[3] = {pt.g[AT[0]], pt.g[AT[1]], pt.g[AT[2]]}, size, tail, level;
	uint8_t sp[GL_NSP];
	memcpy(sp, pt.space, sizeof sp);
	space_want(g, sp, &size, &tail, &level);
	if (T_.t && T_.t <= RING + 2) {         /* (the old one's, as long as it is heard) */
		if (T_.echo) {
			g[0] = T_.g[0];
			g[1] = T_.g[1];
			sp[GL_SP_ECHO] = T_.space[GL_SP_ECHO];
			sp[GL_SP_FLAGS] = T_.space[GL_SP_FLAGS];
		}
		if (T_.room) {
			g[2] = T_.g[2];
			sp[GL_SP_REVERB] = T_.space[GL_SP_REVERB];
			sp[GL_SP_SHIMMER] = T_.space[GL_SP_SHIMMER];
			size = T_.size;
			tail = T_.tail;
			level = T_.level;
		}
	} else {
		T_.size = size;
		T_.tail = tail;
		T_.level = level;
	}
	for (int i = 0; i < 3; i++)
		pt.g[AT[i]] = g[i];
	memcpy(pt.space, sp, sizeof sp);
	gl_rooms(size, tail, level);
}
static int roomless(void) { return sidec.on && G.p->room == 9 && !G.froze; }
static void space_ms(int on);
static void turn_over(int echo, int room, float over)
{
	if (!T_.t) {
		T_.echo = T_.room = 0;
		T_.over = 1.0f;
		T_.mute = (uint8_t)roomless();  /* (a room that wasn't heard: nothing of it now either) */
	} else {                                  /* (on its way already: from where it is) */
		const float x = 1.0f - (float)T_.t * (1.0f / RING);
		T_.over = T_.t < RING ? T_.over * x * x : T_.t > ANEW ? (float)(T_.t - ANEW) * (1.0f / COMES) : 0.0f;
	}
	T_.g[0] = pt.g[GP_TEMPO];
	T_.g[1] = pt.g[GP_DELAY];
	T_.g[2] = pt.g[GP_REVERB];
	memcpy(T_.space, pt.space, sizeof T_.space);
	T_.echo |= (uint8_t)echo;
	T_.room |= (uint8_t)room;
	T_.over *= over;
	gl_out_over(over);
	T_.t = 1;
	space_ms(0);                            /* (this ms already: its loudness changes with the output's) */
}
static void space_ms(int on)
{
	if (!T_.t)
		return;
	const float x = 1.0f - (float)T_.t * (1.0f / RING), y = T_.t < RING ? T_.over * x * x : 0.0f, z = roomless() ? 0.0f : 1.0f;
	if (T_.t == RING + 2) {                 /* silent: from here on the new one's (its patch has 20 ms to be there) */
		T_.t = 0;
		space_patch();
		gl_post_patch(&pt);
		T_.t = RING + 3;
	} else if (T_.t == RING + 5)
		gl_space_new(T_.echo, T_.room);
	else if (T_.t >= ANEW) {                /* (the room has something in it by now) */
		const int n = T_.t - ANEW + 1;      /* (never 0: the room would stand still) */
		gl_space_turn(1.0f, 1.0f, T_.room ? z * (float)n * (1.0f / COMES) : z);
		T_.t = n >= COMES ? 0 : (uint16_t)(T_.t + on);
		return;
	}
	gl_space_turn(T_.echo ? 0.0f : 1.0f, T_.echo ? y : 1.0f, T_.room ? (T_.mute ? 0.0f : y) : z);
	T_.t += on;
}
void sidec_patch(void)                  /* side A's patch is made: the space as it is on the way */
{
	if (!sidec.on && T_.t && T_.t <= RING + 2)
		space_patch();
}
static void patch(void)
{
	for (int c = 0; c < GL_NCH; c++) {
		pt.voice[c] = GV_MARIMBA;               /* (silent, it costs nothing) */
		pt.ch[c][CP_LEVEL] = 0.0f;
	}
	pt.g[GP_FILTER] = 0.5f;
	for (int i = 0; i < MANY; i++) {
		const sc_player *q = &G.pl[i];
		const float tone = tone_of(i), echo = q->echo + MORE_ECHO(i), verb = q->verb + MORE_VERB(i);
		if (AWAY(i))
			continue;
		if (q->ch < 4) {
			float *c = pt.ch[q->ch];
			pt.voice[q->ch] = q->kind;
			c[CP_LEVEL] = 0.7f;
			c[CP_ACTIVITY] = c[CP_REGISTER] = 0.5f;
			c[CP_TONE] = q->tn;
			c[CP_LENGTH] = q->len;
			c[CP_ECHO] = q->e0;
			c[CP_VERB] = q->v0;
			c[CP_PAN] = q->pan;
			c[CP_CHAR] = q->chr;
			gl_dials(q->ch, q->gain, q->lp, q->hp, tone, echo, verb, q->we, q->wv);
		} else if (q->ch < 7) {
			tiny_t *t = &tiny[q->ch - 4];
			t->len = q->len;
			t->chr = q->chr;
			t->pan = q->pan;
			t->tone = clamp01(q->tn + tone);
			t->echo = clamp01(q->e0 + echo);
			t->verb = clamp01(q->v0 + verb);
			cut_set(&t->q, q->gain, q->lp, q->hp);
		} else {
			air_[CP_TONE] = clamp01(q->tn + tone);
			air_[CP_ECHO] = clamp01(q->e0 + echo);
			air_[CP_VERB] = clamp01(q->v0 + verb);
		}
	}
	space_patch();
	static gl_patch was;
	if (G.age <= 1u || memcmp(&was, &pt, sizeof was)) {
		was = pt;
		gl_post_patch(&pt);
	}
}
/* one player put on */
static void dress(int i)
{
	const sc_player *q = &G.pl[i];
	if (q->ch < 4)
		gl_held(q->ch, q->a, q->d, q->s, q->r, 4);
	else if (q->ch < 7) {
		tiny_t *t = &tiny[q->ch - 4];
		for (int j = 0; j < TV; j++)
			t->v[j].on = t->v[j].key = 0;
		t->on = 1;
		t->kind = q->kind;
		t->dc = t->was = t->host = 0.0f;
		t->ka = 0.001f / q->a;
		t->ks = q->s;
		t->kd = t_near(-0.00996578f / q->d);
		t->kr = t_near(-0.00996578f / q->r);
		we_[q->ch - 4] = q->we;
		wv_[q->ch - 4] = q->wv;
	} else {
		chr.d = 2.5f;
		chr.s = 0.8f;
		chr.f0 = 0.5f;
		chr.f1 = 0.85f;
		chr.ft = 1.2f;
		air_wear(q->kind);
		air_shape(q->a, q->r);
		air_[CP_LEVEL] = 0.3f;
		air_[CP_PAN] = 0.5f;
		air_dials = air_;
	}
}
/* the players put on */
static void wear(const sc_piece *p)
{
	G.p = p;
#ifdef QD_OPEN
	ow_home(p);
#else
	G.pl = &PLAYER[p->first];
#endif
	G.age = 0;
	G.kit = 0.0f;
	G.life = G.fed = 0;
	G.froze = 0;
	memset(G.dyn, 0, sizeof G.dyn);
	memset(H, 0, sizeof H);
	memset(line_, 0, sizeof line_);
	X.g = X.env = 0.0f;
	for (int c = 0; c < GL_NCH; c++) {
		gl_ch_gain(c, 0.0f);
		gl_ch_dry(c, 1.0f);
		gl_dials(c, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f);
		gl_held_tone(c, 1.0f, 1.0f, 1.0f);
	}
	for (int i = 0; i < TP; i++)
		tiny[i].on = tiny[i].q.on = 0;
	air_wear(0);
	air_dials = 0;
	for (int i = 0; i < p->n; i++)
		dress(i);
	if (p->kit.how == 1)
		pt.space[GL_SP_KIT] = p->kit.kit;
	else if (p->kit.how == 2)
		side_drums(p->kit.kit, 0.7f, p->kit.echo, p->kit.verb);
	for (int i = 0; i < STREAMS; i++)
		G.s[i].left = 0;
}

/* ---- the wind and the hammer, v23's own, at half the rate ---- */
static inline float white_(void) { X.rn = X.rn * 1664525u + 1013904223u; return (float)(int32_t)X.rn * (1.0f / 2147483648.0f); }
static inline float sine_(float p)      /* a turn is 1 */
{
	const float x = 2.0f * (p - (float)(int)p) - 1.0f, y = 4.0f * x * (1.0f - __builtin_fabsf(x));
	return -y * (0.775f + 0.225f * __builtin_fabsf(y));
}
static float all_(void) { return G.dry * stay * (G.go && G.go <= OUT + 1 ? (float)(G.go - 1) * (1.0f / OUT) : 1.0f); }
static void copies(float *hl, float *hr, float *e, float *v)
{
	const float to = WIND.gain > 0.0f && !G.hush ? MOVES_(3) * WIND.gain * WIND_SHARE * all_() : 0.0f, dw = (to - X.g) * (1.0f / 24.0f);
	if (to > 1e-5f || X.g > 1e-5f) {
		const float hz = clampf_(MOVES_(4) * WIND.hz, 30.0f, 9000.0f), w = cut_tan(hz * (3.14159265f / 24000.0f)), k = 1.2f;
		const float a1 = 1.0f / (1.0f + w * (w + k)), a2 = w * a1, a3 = w * a2, low = MOVES_(5), band = MOVES_(6);
		const float vs = WIND.verb, es = WIND.echo;
		float g = X.g;
		for (int i = 0; i < 24; i++) {
			g += dw;
			float o[2];
			for (int j = 0; j < 2; j++) {
				const float x = 0.8f * white_(), v3 = x - X.lp[j], v1 = a1 * X.bp[j] + a2 * v3, v2 = X.lp[j] + a2 * X.bp[j] + a3 * v3;
				X.bp[j] = 2.0f * v1 - X.bp[j];
				X.lp[j] = 2.0f * v2 - X.lp[j];
				o[j] = (low * v2 + band * v1) * g;
			}
			hl[i] += o[0];
			hr[i] += o[1];
			v[i] += vs * (o[0] + o[1]);
			e[i] += es * (o[0] + o[1]);
		}
	}
	X.g = to;
	if (X.env > 1e-4f) {
		const float g = X.vel * HAMMER.gain * KNOCK_SHARE * all_();
		for (int i = 0; i < 24; i++) {
			X.ph += X.f * (1.0f + 0.8f * X.env * X.env) * (1.0f / 24000.0f);
			X.ph -= X.ph >= 1.0f ? 1.0f : 0.0f;
			X.low += (white_() - X.low) * 0.154f;
			X.h1 += ((sine_(X.ph) * X.env + 0.6f * X.low * (X.n < 200 ? 1.0f : 0.0f)) * g - X.h1) * 0.23f;
			const float y = X.h1;
			X.env *= 0.99885f;
			X.n++;
			hl[i] += 0.3f * y;
			hr[i] += 0.3f * y;
			v[i] += HAMMER.verb * y;
			e[i] += HAMMER.echo * y;
		}
	}
}
/* all that is not on Glag's channels, into its mix before its echo and room */
static void via(void (*mix)(float *, float *, float *, float *), const float g[4], float *hl, float *hr, float *e, float *v)
{
	float t[4][24], *const to[4] = {hl, hr, e, v};
	memset(t, 0, sizeof t);
	mix(t[0], t[1], t[2], t[3]);
	for (int j = 0; j < 4; j++)
		for (int i = 0; i < 24; i++)
			to[j][i] += g[j] * t[j][i];
}
HOT void sidec_mix(float *hl, float *hr, float *e, float *v)
{
	const float all = all_();
	if (air_dials) {
		int i = 0;
		while (G.pl[i].ch != 7 && i < MANY - 1)
			i++;
		const float g = G.pl[i].gain * G.dyn[i] * all, d = G.froze && !G.pl[i].pad ? 0.0f : g;
		via(airs_mix, (const float[4]){d, d, g * G.pl[i].we, g * G.pl[i].wv}, hl, hr, e, v);
	}
	if (drums_busy()) {
		const float g = KIT.gain * G.kit * KIT_SHARE * all;
		via(drums_mix, (const float[4]){g, g, g, g}, hl, hr, e, v);
	}
	tiny_mix(hl, hr, e, v, we_, wv_);
	copies(hl, hr, e, v);
}

/* ---- over, and back ---- */
static void silence(void)               /* what plays has been faded out: nothing of it is left */
{
	air_cut();
	drums_cut();
#ifdef QD_OPEN
	tex_init();
#endif
	for (int c = 0; c < GL_NCH; c++)
		gl_ch_anew(c);
}
/* its notes from here on: from the beginning; or (on_: it has played along with the piece before it) from where it is */
static void start(int set, int on_)
{
	G.set = (uint8_t)set;
	G.asked = G.second = NO;
	G.slow = 1.0f;
	G.want = (int8_t)(vw.stop_to < -3 ? -3 : vw.stop_to);
	G.ms = 0;
	G.bar = 0.0f;
	G.line = 0;
#ifdef QD_OPEN
	if (on_) {
		ow_goes_on();
		return;
	}
#endif
	(void)on_;
	rd_ = set;
	while (rules_due(set, 0))
		record();
	G.at = (float)rules_first_bar(set);
}
/* harbor h's piece is wanted next: its beginning is composed meanwhile */
static void second_(int h)
{
	if (G.second == h)
		return;
	G.second = (uint8_t)h;
	rules_ask(G.set ^ 1, h, G.want);
}
static void take(const sc_piece *p)
{
	const float was = sidec.out;
	const int set = sidec.on ? G.set ^ 1 : G.set;   /* (what plays has the other one) */
	int on_ = 0;
	if (!sidec.on) {
		vw.stop_to = 0;
		parts_off();
		guest_leave();
		noir_init();
		drama_init(vw.seed);
		saws_init(vw.seed);
		room_init(vw.seed);
		tex_init();
		gl_world(GW_PUMP, 0.0f);
		sea.punch = 0;
		G.head = 0;
	} else {
		let_all(1);
		hold(0);
	}
#ifdef QD_OPEN
	on_ = sidec.on && ow_on(p);
#endif
	silence();
	turn_over(1, 1, was / p->level);
	sidec.on = 1;
	sidec.at = p->h;
	sidec.a = 1.0f;
	sidec.out = p->level;
	gl_out_side(1);                   /* (what rings on is as loud as it was: turn_over) */
	wear(p);
	start(set, on_);
	vw.frozen = 0;
	vw.side = 1;
	vw.harbor = vw.chr = chr.now = p->h;
	vw.lean = vw.guest = vw.glue = vw.noir = vw.build = 0;
	vw.due = vw.to = NO;
	vw.open = 15;
	vw.entries++;
	G.go = 0;
#ifdef QD_OPEN
	ow_taken();
#endif
	G.lead = IN;
	G.dry = G.near = 1.0f;
	G.hush = 0;
}
static void give_back(void)             /* Glag's channels, as the sequencer expects them */
{
	let_all(1);
	hold(0);
	if (G.head)
		gl_perform(G.head == 4 ? GF_HOLD_VERB : GF_HEAD, 0.0f);
	G.head = 0;
	silence();
	air_dials = 0;
	air_wear(0);
	for (int c = 0; c < GL_NCH; c++) {
		gl_held(c, 0.012f, 0.5f, 0.75f, 1.5f, 4);
		gl_held_tone(c, 1.0f, 1.0f, 1.0f);
		gl_ch_gain(c, 0.0f);
		gl_ch_dry(c, 1.0f);
		gl_dials(c, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f);
	}
	sidec.empty = 3;                        /* (not heard until Glag has emptied them, in its next ms: drama.c) */
	turn_over(1, 1, sidec.out);
	gl_out_side(0);
	pt.space[GL_SP_KIT] = 0;
	sidec.out = 1.0f;
	sidec.on = 0;
	G.asked = G.second = NO;
	vw.side = 0;
#ifdef QD_OPEN
	ow_left();
#endif
	G.p = 0;
	G.go = 0;
}
void sidec_init(void)
{
	if (sidec.on) {
		give_back();
		for (int q = 0; q < QD_QUADS; q++)
			part_again(q);
	}
	X.rn = vw.seed ^ 0x5BD1E995u;
	tiny_rn = vw.seed ^ 0x9E3779B9u;
	T_.t = 0;
	T_.size = T_.tail = T_.level = 1.0f;
	gl_rooms(1.0f, 1.0f, 1.0f);
	gl_space_turn(1.0f, 1.0f, 1.0f);
	gl_out_side(0);
	G.go = 0;
	G.p = G.next = 0;
	G.asked = G.second = NO;
	sidec.a = sidec.out = 1.0f;
}
/* the harbor the sliders are at, if that is another one */
static int elsewhere(void)
{
	const int c = sea_corner();
	return c >= 0 && c != sidec.at ? c : -1;
}
static float left_(void) { return (1.0f - (float)(clock_ph >> 8) * (1.0f / 16777216.0f)) * beat_ms(); }        /* ms of this sixteenth */
static void ms_a(void)
{
	int over = vw.stop_to == 3 && sidec_has(chr.now) ? chr.now : -1;
#ifdef QD_OPEN
	const int again = ow_again();           /* (from side C into a harbor without one, and on: side C again) */
	over = again >= 0 ? again : over;
#endif
	if (over >= 0 && !G.go && G.asked != over) {    /* its piece is made up from now on; it waits for a bar line with two bars there */
		G.asked = (uint8_t)over;
		rules_ask(G.set, over, 0);
	}
#ifdef QD_OPEN
	if (again >= 0 && !G.go && rules_ready(G.set) && vw.playing && vw.step % 16u == 0u && vw.step && !drama_waits() && left_() <= (float)(OUT + IN)) {
		G.next = piece_of(again);
		G.go = OUT + 1;
	}
#endif
	if (sidec.empty)
		sidec.empty--;
	if (sidec.moved)
		sidec.moved--;
	if (sidec.a < 1.0f && !G.go) {          /* back again: it comes in over two seconds */
		sidec.a = sidec.a > 0.9997f ? 1.0f : sidec.a + 0.0003f;
		sidec.moved = 2;
	}
	if (!G.go) {
		/* past x4, and in the bar's last sixteenth */
		if (vw.playing && vw.stop_to == 3 && vw.step % 16u == 0u && vw.step && sea.to == NO && vw.due == NO && !drama_waits() && left_() <= (float)(OUT + IN) && G.asked == chr.now && rules_ready(G.set) && (G.next = piece_of(chr.now)) != 0)
			G.go = OUT + 1;
		return;
	}
	sidec.a = (float)(G.go - 1) * (1.0f / OUT);
	sidec.moved = 2;
	if (--G.go == 0)
		take(G.next);
}
static int land(int h)                  /* the sequencer again, on the next bar line */
{
#ifdef QD_OPEN
	ow_land(h);
#endif
	give_back();
	vw.step = (vw.step + 15u) & ~15u;
	sidec.a = 0.4f;
	sidec.moved = 2;
	sea_land(h, vw.step);
	return 1;
}
/* does it go somewhere, and is it about time? */
static void due_(void)
{
	const float to = G.at - (float)G.ms;
	const int h = elsewhere(), froze = vw.stop_to < -3, want = froze ? -3 : vw.stop_to, line = G.line;
	const sc_piece *const p = h >= 0 && vw.stop_to != 3 ? piece_of(h) : 0;
	G.line = 0;
	if (p)
		second_(h);
	if (vw.stop_to == 3 || h >= 0) {
		if (to <= (float)(OUT + IN) && to > (float)(OUT + IN) - 2.0f && (!p || rules_ready(G.set ^ 1))) {      /* (not there yet: it goes on for another bar) */
			G.next = p;
			G.go = OUT + 1;
		}
		if (vw.stop_to == 3)
			return;
	}
	if (want != G.want) {                   /* the rules change their step at their next bar line */
		G.want = (int8_t)want;
		rules_stop(G.set, want);
		if (G.second != NO)
			rules_stop(G.set ^ 1, want);
	}
	if (line && froze != G.froze && (!froze || vw.stop == -3)) {
		vw.frozen = (uint8_t)froze;
		turn_over(0, 1, 1.0f);
		if (T_.mute && T_.t == 1)       /* (nothing to wait for) */
			T_.t = RING;
		G.froze = vw.frozen;
		G.fed = G.life;
		hold(0);
	}
}
/* each ms, before Glag's. 1: the sequencer is to begin (quadrants.c) */
int sidec_ms(void)
{
#ifndef SIDEC_BELOW                     /* (in the firmware a thread below the sound's does it: device/app/src/qd_dev.c) */
	sidec_compose();
#endif
	space_ms(1);
	if (!sidec.on) {
		ms_a();
		return 0;
	}
#ifdef QD_OPEN
	ow_tex();
#endif
#ifdef QD_OPEN
	const uint8_t head = sea.punch ? sea.punch : ow_head(), sliced = !sea.punch;
#else
	const uint8_t head = sea.punch, sliced = 0;
#endif
	if (head != G.head) {                   /* the punch-ins, as drama.c has them */
		if (G.head)
			gl_perform(G.head == 4 ? GF_HOLD_VERB : GF_HEAD, 0.0f);
		if (head) {
			gl_head_len(sliced ? OW_SLICE : 0.0f, 1.0f);
			gl_perform(head == 4 ? GF_HOLD_VERB : GF_HEAD, head == 4 ? 1.0f : (float)head);
		}
		G.head = head;
	}
	const float dry = !G.head ? 1.0f : !sliced ? 0.15f : head == 4 ? 1.0f : 0.5f;
	G.dry = G.dry < dry - 0.0425f ? G.dry + 0.0425f : G.dry > dry + 0.0425f ? G.dry - 0.0425f : dry;
	if (G.go && --G.go == 0) {
		const int h = elsewhere();
		if (!G.next)
			return land(h >= 0 ? h : sidec.at);
		take(G.next);
	}
	if (vw.playing) {
		const uint32_t was = clock_ph;
		clock_ph += (uint32_t)(vw.bpm * 286331.0f * gl_speed);          /* (for the lights, and the mixes) */
		if (clock_ph < was) {
			vw.step++;
			tick++;
#ifdef QD_OPEN
			ow_step();
#endif
		}
		G.frac += gl_speed;
		if (G.frac >= 1.0f) {
			G.frac = G.frac >= 2.0f ? 0.0f : G.frac - 1.0f;
			if (G.lead) {
				if (--G.lead == 0) {
					clock_ph = 0;
					vw.step = (vw.step + 15u) & ~15u;
				}
			} else {
				if (!G.go)
					due_();
				play();
#ifdef QD_OPEN
				ow_ms();
#endif
			}
		}
	}
	if (G.froze && !G.hold && (float)(G.life - G.fed) > 2.0f * G.unit)
		hold(1);
	if (G.age++ % 20u == 0u) {
#ifdef QD_OPEN
		ow_tick();
#endif
		vw.cost = sidec_cost();
		patch();
	}
	/* (tide's chords overlap in full when they are slow, and add up: 0.9, 1.6 and 2.7 dB less, over a second or so) */
	G.slow += ((G.p->h == 10 && vw.stop < 0 ? vw.stop == -1 ? 0.90f : vw.stop == -2 ? 0.83f : 0.73f : 1.0f) - G.slow) * 0.002f;
	const float all = all_() * G.slow, near = G.froze ? 0.0f : 1.0f;
	G.near = G.near < near - 0.03f ? G.near + 0.03f : G.near > near + 0.03f ? G.near - 0.03f : near;
	for (int i = 0; i < MANY; i++) {        /* each one's level, and frozen, only what it leaves in the room */
		const sc_player *p = &G.pl[i];
		if (AWAY(i))
			continue;
		const float d = (p->pad ? NOW_OF(i, 0) * p->ref : NOW_OF(i, p->move)) * SHARE(i);
		G.dyn[i] += ((d > 2.0f ? 2.0f : d) - G.dyn[i]) * 0.12f;
		if (p->ch < 4) {
			gl_ch_gain(p->ch, G.dyn[i] * all * (p->lp > 0.0f || p->hp > 0.0f ? 1.0f : p->gain));
			gl_ch_dry(p->ch, p->pad ? 1.0f : G.near);
		} else if (p->ch < 7) {
			tiny[p->ch - 4].host = G.dyn[i] * all;
			tiny[p->ch - 4].dry = p->pad ? 1.0f : G.near;
		}
	}
	if (KIT.how == 2)
		G.kit += (KIT_NOW - G.kit) * 0.12f;
	if (vw.playing && !G.lead)
		notes_ms();
	return 0;
}
void sidec_hush(void)
{
	let_all(1);
	G.hush = 1;
}
#endif

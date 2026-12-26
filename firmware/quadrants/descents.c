/* SPDX-License-Identifier: MIT
 * The descents, on the page: a second Glag, whole, with its pieces (GL_DEMO_PIECES), and beside its own conductor
 * (descent.h) what the sliders, the rocker and the clock of Quadrants do to it.
 *
 * With the sliders where the harbor is and the rocker at x1, a descent's first half plays as it was written. At 1/4 and
 * 1/8 it lets go and falls into its dark room, and stays there. 1/2, x2 and x4 are moves of its own (hand_()). */
#define GL_DEMO_PIECES
#define GL_NOTE_LOG
#define GL_HOST_DESCENTS
#include "descents_names.h"
#include "qd_glag.c"
#include "descents.h"
#include "descent.h"
#include "beyond.h"
enum { FERRY, SEQUENCER, DUB, TOWER, CANVAS, RAIN };
#ifndef DS_VOL
#define DS_VOL 1.0f
#endif
#define FREE 4                          /* no slider's */
typedef struct {
	uint8_t n;                      /* which it is */
	uint32_t seed;
	uint8_t f[2][4];                /* which slider has each channel: in the first half, and in the dark */
	uint8_t at;                     /* where the sliders are at home, a bit each, F1 the highest */
	uint8_t left;                   /* the channels that are left at 1/8 (bits) */
	float level;                    /* so that it is as loud as its neighbours */
	uint8_t row[2][4];              /* what each channel is: 0 a line, 1 drums, 2 the bass, 3 chords */
} ds_home;
static const ds_home DS_HOME[] = {       /* 0 to 5 on side B; then the two that are on side A as well, at 0111 and 0110 */
	[FERRY] = {FERRY, 4258188276u, {{1, FREE, 0, 2}, {1, FREE, 2, 0}}, 0xF, 0x7, 1.0f, {{1, 2, 0, 3}, {1, 2, 3, 0}}},
	[SEQUENCER] = {SEQUENCER, 1985u, {{0, 2, 2, FREE}, {0, 2, 0, FREE}}, 0xB, 0x6, 1.0f, {{0, 3, 3, 2}, {0, 3, 0, 2}}},
	[DUB] = {DUB, 303u, {{1, 0, 2, FREE}, {1, 0, 2, FREE}}, 0xE, 0xC, 1.0f, {{1, 0, 3, 2}, {1, 0, 3, 2}}},
	[TOWER] = {TOWER, 303u, {{0, 0, 0, 2}, {FREE, 0, 2, 2}}, 0xA, 0xA, 1.0f, {{0, 0, 0, 3}, {2, 0, 3, 3}}},
	[CANVAS] = {CANVAS, 303u, {{1, 2, FREE, 2}, {1, 2, FREE, 0}}, 0x6, 0x3, 1.0f, {{1, 3, 2, 3}, {1, 3, 2, 0}}},
	[RAIN] = {RAIN, 5150u, {{0, 0, 1, 2}, {0, FREE, 1, 2}}, 0xC, 0xC, 1.0f, {{0, 0, 1, 3}, {0, 2, 1, 3}}},
	[6] = {FERRY, 4258188276u, {{1, FREE, 0, 2}, {1, FREE, 2, 0}}, 0x7, 0x7, 1.0f, {{1, 2, 0, 3}, {1, 2, 3, 0}}},
	[7] = {TOWER, 303u, {{0, 0, 1, 2}, {FREE, 0, 1, 2}}, 0x6, 0xA, 1.0f, {{0, 0, 0, 3}, {2, 0, 3, 3}}},
};
struct ds_ ds;
void (*ds_note)(int ch, int note, int vel, int kind);
typedef struct { float t; uint8_t ch, how; int16_t note; uint32_t step; float vel; } later;     /* how: 0 its player's step, 1 this note */
static struct {
	const ds_home *home;
	uint8_t n, head, playing, free, half;   /* free: on its own clock (host/descents.c) */
	int8_t stop, was;
	uint8_t since, fifth, ringing, brushed, echoed;
	uint8_t by;                     /* the channels (bits) whose steps come from here */
	uint8_t every[4], times[4];
	uint32_t mask[4], seen, rng;
	float scatter[4], g[4], gt[4], duck[4], sl[4], loud, gate, post, postt, far, close, idle;
	later q[32];
	uint8_t waits;                  /* some of them may be waiting */
	float dip, dipped;              /* how far down it is while the light way takes over, or gives back; and a ms ago */
	int16_t out[96];
	uint8_t open[4][3];             /* the notes that sound, for the view */
} E = {.home = DS_HOME};
static float e_rnd(void) { E.rng = E.rng * 1664525u + 1013904223u; return (float)(E.rng >> 8) * (1.0f / 16777216.0f); }
static int dark(void) { return D.st >= DS_DRIFT; }
static float step_s(void) { return 15.0f / (ds.bpm > 20.0f ? ds.bpm : 20.0f); }

/* ---- the rocker ---- */
static void mine(int c, uint32_t mask, int every, int times)    /* channel c's steps come from here */
{
	E.by |= (uint8_t)(1u << c);
	E.mask[c] = mask;
	E.every[c] = (uint8_t)every;
	E.times[c] = (uint8_t)times;
	cp2_mute[c] = 1;
}
static void queue(int c, float t, int how, uint32_t step, int note, float vel)
{
	for (int i = 0; i < 32; i++)
		if (E.q[i].t <= 0.0f) {
			E.q[i] = (later){t > 0.001f ? t : 0.001f, (uint8_t)c, (uint8_t)how, (int16_t)note, step, vel};
			E.waits = 1;
			return;
		}
}
static void hand_off(void)              /* its channels are its own again */
{
	const ds_def *d = D.d;
	for (int c = 0; c < 4; c++) {
		if (E.by >> c & 1)
			cp2_mute[c] = 0;
		E.scatter[c] = 0.0f;
		E.gt[c] = 1.0f;
	}
	E.by = 0;
	memset(E.q, 0, sizeof E.q);
	if (CH[0].voice == GV_KIT)
		CH[0].kt.rot_r = 0;
	if (E.brushed && D.st == DS_A) {
		ds_voice(d->dr, D.pa.voice[d->dr], D.pa.ch[d->dr], D.pa.chx[d->dr]);
		D.gt[d->dr] = d->trim;
	}
	E.brushed = 0;
	if (E.echoed) {
		P.space[GL_SP_ECHO] = D.pa.space[GL_SP_ECHO];
		cp2_spd = 1;
		E.echoed = 0;
	}
}
/* each bar, and as the rocker moves: what this stop does to the first half */
static void hand_(void)
{
	static const uint16_t LESS[4] = {0x0FFF, 0x007F, 0x0007, 0x0007};
	const int n = E.n, s = E.stop, b = E.since;
	if (D.st != DS_A || s == 0 || s < -1)
		return;
	switch (n) {
	case CANVAS:
		if (s == -1 && !E.brushed) {            /* the sticks turn to brushes */
			const float g = D.g[0];
			f2_quiet(0);
			D.swapped &= (uint8_t)~1u;
			ds_swap_in(0);
			D.g[0] = 0.5f * g;
			D.gt[0] = 0.9f * D.d->btrim;
			E.brushed = 1;
		}
		break;                                  /* (x2 and x4: ds_hand_tick()) */
	case TOWER:
		if (s == -1) {                          /* the lines go dark one by one */
			E.gt[0] = 0.0f;
			E.gt[1] = b < 2 ? 1.0f : 0.0f;
			mine(2, b < 2 ? 0xFFFF : b < 4 ? 0x5555 : b < 6 ? 0x1111 : 0x0101, 1, 1);
		} else
			mine(2, 0xFFFF, 1, s);          /* (and the two Glows after it: heard()) */
		break;
	case SEQUENCER:
		if (s == -1)                            /* it loses steps */
			mine(0, LESS[b / 2 < 3 ? b / 2 : 3], 1, 1);
		else
			mine(0, 0xFFFF, 1, s == 2 ? 2 : 1);
		break;
	case RAIN:
		if (s == -1) {                          /* they scatter off the grid */
			mine(1, 0xFFFF, 1, 1);
			mine(2, 0xFFFF, 1, 1);
			E.scatter[1] = b < 1 ? 0.7f : b < 3 ? 1.6f : 3.0f;
			E.scatter[2] = b < 1 ? 0.5f : b < 3 ? 1.2f : 2.4f;
		} else {                                /* they fall into line: three against four */
			mine(1, 0xFFFF, 3, s);
			mine(2, s == 1 ? 0x1111 : 0x5555, 1, 1);
		}
		break;
	case DUB:
		if (s > 0) {
			E.by |= 0xC;                    /* the bass and the stabs: ds_hand_tick() */
			cp2_mute[2] = cp2_mute[3] = 1;
			P.space[GL_SP_ECHO] = 5;        /* an eighth */
			cp2_spd = 1;
			E.echoed = 1;
		}
		break;
	}
}
static void ds_hand_bar(void)
{
	const int root = (D.root + E.fifth) % 12;
	if (root != stepped(P.g[GP_ROOT], 12)) {
		P.g[GP_ROOT] = Pb.g[GP_ROOT] = (float)root / 11.0f;
		harmony_update();
	}
	if (D.st != DS_A && E.by)
		hand_off();
	hand_();
	E.since += E.since < 200;
}
static nvoice *fresh_note(int c)        /* the voice that has just been struck there */
{
	for (int i = 0; i < NV; i++)
		if (CH[c].v[i].stage == ST_ATT && CH[c].v[i].t == 0.0f)
			return &CH[c].v[i];
	return 0;
}
static void strike(int c, int note, float vel)
{
	chan *ch = &CH[c];
	nvoice *v = alloc(ch, 3);
	if (!sounding(v))
		make_room(v);
	nv_trigger(v, (float)note, vel, 1.0f, (int)(E.rng >> 20 & 1u));
	ch->glow = vel;
}
static void ds_hand_tick(uint32_t pos)
{
	const float dt = 0.002f;
	const int s = E.stop, bright = D.st == DS_A && s != 0;
	if (step_n != E.seen) {                 /* a sixteenth has begun */
		const uint32_t k = step_n - 1u;
		E.seen = step_n;
		for (int c = 0; c < 4 && bright; c++) {
			if (!(E.by >> c & 1) || !E.times[c] || !(E.mask[c] >> (k & 15u) & 1u) || E.n == DUB)
				continue;
			for (uint32_t i = 0; i < E.times[c]; i++) {
				const uint32_t hk = k * E.times[c] + i;
				if (hk % E.every[c] == 0u)
					queue(c, step_s() * ((float)i / (float)E.times[c] + E.scatter[c] * e_rnd()), 0, hk / E.every[c], 0, 0.0f);
			}
		}
		if (bright && E.n == CANVAS && s > 0 && CH[0].voice == GV_KIT) {        /* the drums trade places */
			static const uint8_t TURN[8] = {1, 2, 0, 1, 2, 0, 2, 1};
			CH[0].kt.rot_r = s == 1 ? 1 + (k >> 4 & 1u) : TURN[k >> 2 & 7u];
		}
		if (bright && E.n == DUB && s > 0 && !(k & (s == 1 ? 3u : 1u))) {       /* the bass and the stabs in turn */
			const uint32_t i = s == 1 ? k >> 2 : k >> 1;
			if (!(i & 1u)) {
				const int root = i & 3u ? (chord_pc[0] + 7) % 12 : chord_pc[0];
				dbass_fire(&CH[3], 3, place(root, 38.0f, 31, 43), i & 3u ? 0.65f : 0.85f, 0.6f * step_s() * (s == 1 ? 4.0f : 2.0f), 0.0f, 0.0f);
			} else if (s == 1 || (i & 7u) != 3u)
				for (int j = 0; j < 3 && j + 1 < chord_n; j++)
					strike(2, place(chord_pc[j + 1], 60.0f + 4.0f * (float)j, 55, 72), 0.62f - 0.06f * (float)j);
		}
	}
	const int waits = E.waits;
	E.waits = 0;
	for (int i = 0; i < 32 && waits; i++)
		if (E.q[i].t > 0.0f && (E.waits = 1, E.q[i].t -= dt) <= 0.0f) {
			const later *q = &E.q[i];
			chan *ch = &CH[q->ch];
			E.q[i].t = 0.0f;
			if (ch->fading || !E.playing || !bright)
				continue;
			if (q->how) {
				strike(q->ch, q->note, q->vel);
				continue;
			}
			chan_step(ch, q->ch, q->step);
			if (E.n == SEQUENCER && s > 0) {        /* the accents move: three, three, two, a step on each bar */
				nvoice *v = fresh_note(0);
				const uint32_t a = (q->step + 3u * E.since) % 8u;
				if (v)
					v->vel = a == 0u || a == 3u || a == 6u ? 0.95f : 0.48f;
			}
		}
	/* the levels: half a second; the cuts, which are before the echo and the reverb: a few ms */
	const uint32_t two = 2u * (step_n - 1u) + (step_acc >= 0.5f);
	const int cut = bright && E.n == FERRY && s > 0 && !(s == 1 ? 0x3737u >> ((step_n - 1u) & 15u) & 1u : 0x5B6Du >> (two & 15u) & 1u);
	for (int c = 0; c < 4; c++) {
		float gone = E.gt[c];
		if (dark() && s == -3)                  /* its last voices; the Ferry's bass and the Sequencer's cello softer */
			gone = !(E.home->left >> c & 1) ? 0.0f : (E.n == FERRY && c == 1) || (E.n == SEQUENCER && c == 2) ? 0.55f : 1.0f;
		else if (bright && s > 0 && (E.n == TOWER || E.n == DUB))       /* (more notes, no louder) */
			gone *= s == 1 ? 0.86f : 0.72f;
		E.g[c] += (gone - E.g[c]) * 0.004f;
		const float to = cut && c ? 0.0f : 1.0f;
		E.duck[c] = E.duck[c] < to - 0.25f ? E.duck[c] + 0.25f : E.duck[c] > to + 0.25f ? E.duck[c] - 0.25f : to;
	}
	/* at 1/8 the Ferry's floor is bowed: the cello of the band it lands in */
	if (E.n == FERRY && D.st == DS_DARK) {
		const int m = D.d->map[2], bow = s == -3;
		if (bow && P.voice[2] == GV_PROPHET)
			ds_voice(2, D.pb.voice[m], D.pb.ch[m], D.pb.chx[m]);
		else if (!bow && P.voice[2] != GV_PROPHET)
			ds_voice(2, GV_PROPHET, DS_PRO, 0);
	}
	/* the Ferry's brass, farther over the water; the Dub's lowpass */
	const float far = bright && E.n == FERRY && s == -1 ? 1.0f : 0.0f, close = E.n == DUB && D.st < DS_DRIFT && s < 0 ? 1.0f : 0.0f;
	if (E.far != far || far > 0.0f) {
		E.far += (far - E.far) * 0.0006f;
		E.far = E.far < 0.002f && far == 0.0f ? 0.0f : E.far;
		for (int c = 0; c < 4 && D.st == DS_A; c++)
			if (c != D.d->ba) {
				P.ch[c][CP_VERB] = clampf(D.pa.ch[c][CP_VERB] + 0.55f * E.far, 0.0f, 1.0f);
				P.ch[c][CP_TONE] = clampf(D.pa.ch[c][CP_TONE] - 0.30f * E.far, 0.0f, 1.0f);
			}
	}
	if (E.close != close || close > 0.0f) {
		E.close += (close - E.close) * (close > 0.0f ? 0.0005f : 0.003f);
		E.close = E.close < 0.002f && close == 0.0f ? 0.0f : E.close;
		if (D.st < DS_DRIFT)
			P.g[GP_FILTER] = Pb.g[GP_FILTER] = D.pa.g[GP_FILTER] + (0.20f - D.pa.g[GP_FILTER]) * E.close;
	}
	(void)pos;
}
/* ---- the sliders ---- */
static float ds_hand_gain(int c)
{
	const ds_home *h = E.home;
	const int f = h->f[dark()][c];
	float g = E.g[c] * E.duck[c] * E.loud * E.gate * bey.part[h->row[dark()][c]] * (h->row[dark()][c] >= 2 ? stay : 1.0f) * (c == D.d->ba || !E.far ? 1.0f : 1.0f - 0.72f * E.far);
	if (f < 4) {
		const float x = E.sl[f];
		g *= h->at >> (3 - f) & 1 ? 0.3f + 0.7f * clampf(2.5f * x, 0.0f, 1.0f) : 1.0f + 0.6f * x;
	}
	return g;
}
static float room_(void) { return E.sl[3] - (E.home->at & 1 ? 1.0f : 0.0f); }         /* F4: from where it is at home */
static float ds_hand_verb(void) { return 0.18f * room_() + (E.home->at >> 1 & 1 ? 0.0f : 0.12f * E.sl[2]) + 0.15f * E.far; }
static float ds_hand_echo(void) { return 0.18f * room_(); }

/* ---- what it plays, for the view ---- */
static void heard(void)
{
	const ds_home *h = E.home;
	for (int i = 0; i < nl_n; i++) {
		const int c = (int)(nl_i[i] & 255u), note = (int)(nl_i[i] >> 8 & 255u), vel = (int)(nl_i[i] >> 16 & 255u), kind = (int)(nl_i[i] >> 24);
		if (kind == 2)
			continue;
		/* the Tower's lines, a step apart: each Glow takes some of the pattern's notes, after it */
		if (kind == 1 && E.n == TOWER && c == 2 && E.stop > 0 && D.st == DS_A) {
			static uint32_t w;
			const int up = note < 57 ? note + 12 : note;
			w++;
			if (w % 3u == 0u)
				queue(1, step_s(), 1, 0, up > 74 ? up - 12 : up, 0.62f);
			if (w % (E.stop == 2 ? 3u : 5u) == 1u)
				queue(0, step_s() * (E.stop == 2 ? 1.5f : 2.0f), 1, 0, up > 74 ? up - 12 : up, 0.55f);
		}
		if (ds_note)
			ds_note(c, note, kind == 0 ? 0 : vel, kind == 3 ? 1 : h->row[dark()][c]);
	}
	nl_n = nl_sn = 0;
}
static int named(void)                  /* the chord as a number, from the key it is in: its root, third, fifth and top */
{
#define OVER(i, no) (chord_n > (i) ? (chord_pc[i] - chord_pc[0] + 24) % 12 : (no))
	const int third = OVER(1, 0), top = OVER(3, 0);
	return (chord_pc[0] - root_pc + 24) % 12 + 12 * (third == 3 ? 1 : third == 5 ? 2 : 0) + 36 * (OVER(2, 7) == 6) + 72 * (top == 11 ? 1 : top == 10 ? 2 : top == 9 ? 3 : 0);
}
const char *ds_chord(int chord)
{
	static const char *const ON[12] = {"I", "\xe2\x99\xad" "II", "II", "\xe2\x99\xad" "III", "III", "IV", "\xe2\x99\xaf" "IV", "V", "\xe2\x99\xad" "VI", "VI", "\xe2\x99\xad" "VII", "VII"};
	static const char *const TOP[4] = {"", "maj7", "7", "6"};
	static char name[24];
	const char *const part[4] = {ON[chord % 12], chord / 36 & 1 ? "\xc2\xb0" : "", TOP[chord / 72 & 3], chord / 12 % 3 == 2 ? "sus" : ""};
	char *t = name;
	for (int i = 0; i < 4; i++)
		for (const char *p = part[i]; *p; p++)
			*t++ = i == 0 && chord / 12 % 3 == 1 && *p >= 'A' && *p <= 'Z' ? (char)(*p + 32) : *p;
	*t = 0;
	return name;
}

/* ---- the calls ---- */
static uint8_t lean_to;
static int lean_here(void) { return lean_to && E.home >= DS_HOME + 6; }     /* (side A's two alone) */
void ds_lean(int on) { lean_to = (uint8_t)(on != 0); }
static void through(float *hl, float *hr, float *e, float *v, int n)       /* (at x8: beyond.c) */
{
	float d[4][24];
	const float *from[4] = {hl, hr, e, v};
	if (!bey.busy || n != 24)
		return;
	for (int c = 0; c < 4; c++)
		for (int i = 0; i < 24; i++)
			d[c][i] = from[c][i];
	beyond_mix(1, (const float (*)[24])d, hl, hr, e, v);
}
void ds_enter(int place, float bpm)
{
	const ds_home *home = &DS_HOME[place];
	const int n = home->n;
	static int8_t lead[40], resp[40];
	static uint8_t once;
	if (!once) {
		once = 1;
		gl_init(1234);
		gl_rv_fixed(1);
		gl_out_fixed(1);
		gl_ext_pre = through;
		memcpy(lead, C_LEAD, sizeof lead);
		memcpy(resp, C_RESP, sizeof resp);
	}
	memcpy(C_LEAD, lead, sizeof lead);
	memcpy(C_RESP, resp, sizeof resp);
	for (int c = 0; c < 4; c++) {
		cp2_mute[c] = 0;
		w_act[c] = 1.0f;
	}
	const uint8_t head = E.head, fifth = E.fifth;
	const int8_t stop = E.stop;
	ds_off();
	memset(&E, 0, sizeof E);
	E.stop = E.was = stop;
	E.fifth = fifth;
	E.head = head;
	E.n = (uint8_t)n;
	E.home = home;
	E.rng = home->seed;
	gl_lean = (uint8_t)lean_here();
	E.playing = 1;
	E.loud = E.gate = E.post = E.postt = 1.0f;
	E.seen = ~0u;
	for (int c = 0; c < 4; c++) {
		E.g[c] = E.gt[c] = E.duck[c] = 1.0f;
		E.sl[c] = home->at >> (3 - c) & 1 ? 1.0f : 0.0f;
	}
	ds_start(n, home->seed);
	gl_nlog(1);
	ds.on = 1;
	ds.bpm = bpm;
	ds.st = 0;
	D.fall = stop < -1;
}
void ds_off(void)
{
	if (ds.on && ds_note)
		for (int c = 0; c < 4; c++)
			ds_note(c, 0, 0, E.home->row[dark()][c]);
	ds.on = 0;
	E.post = E.postt = 0.0f;
	memset(E.out, 0, sizeof E.out);
	gl_ext_tk = 1.0f;
}
void ds_leave(void) { E.postt = 0.0f; }
void ds_roll(uint32_t seed) { rng = seed | 1u; E.rng = seed * 2654435761u + 1u; }
void ds_rock(int stop)
{
	if (stop == E.stop)
		return;
	E.was = E.stop;
	E.stop = (int8_t)stop;
	E.since = 0;
	if (!ds.on)
		return;
	hand_off();
	if (stop < -1)
		D.fall = 1;
	else if (D.st == DS_A) {                /* (it had begun to let go) */
		D.fall = D.eased = 0;
		D.wett = 0.0f;
		for (int c = 0; c < 4; c++)
			D.gt[c] = D.d->trim;
	}
	hand_();
}
void ds_hands(const float *slider, float loud, int fifth, int gap)
{
	for (int i = 0; i < 4; i++)
		E.sl[i] = slider[i];
	E.loud = loud;
	E.fifth = (uint8_t)fifth;
	E.gate = gap ? 0.0f : 1.0f;
	ds_arc = dark() && !(E.home->at >> 3 & 1) ? 0.3f * slider[0] : 0.0f;
}
void ds_head(int p)
{
	if (E.head)
		gl_perform(E.head == 4 ? GF_HOLD_VERB : GF_HEAD, 0.0f);
	if (p) {
		gl_head_len(0.0f, 1.0f);
		gl_perform(p == 4 ? GF_HOLD_VERB : GF_HEAD, p == 4 ? 1.0f : (float)p);
	}
	E.head = (uint8_t)p;
}
void ds_slow(int on) { gl_slow(on); }
void ds_ms(int playing_, float bpm, uint32_t phase)
{
	static uint32_t chord_seen, named_;
	if (!ds.on)
		return;
	if (playing_ != E.playing) {
		E.playing = (uint8_t)playing_;
		gl_play(playing_);
	}
	E.dipped = E.dip;
	if (gl_lean != lean_here()) {           /* (out in 12 ms, over, and back in in 12) */
		if (E.dip >= 1.0f)
			gl_lean ^= 1;
		else
			E.dip = clampf(E.dip + 1.0f / 12.0f, 0.0f, 1.0f);
	} else if (E.dip > 0.0f)
		E.dip = clampf(E.dip - 1.0f / 12.0f, 0.0f, 1.0f);
	if (!E.half)
		ds_tick();
	const float own = gl_tempo_bpm(P.g[GP_TEMPO]) * cp2_tk;
	ds.bpm = own * (dark() && E.stop == -3 ? 0.86f : 1.0f);
	if (!E.free && cmd_fresh == seen_fresh) {       /* its steps on the instrument's */
		float e = (float)(phase >> 8) * (1.0f / 16777216.0f) - step_acc;
		e -= e > 0.5f ? 1.0f : e < -0.5f ? -1.0f : 0.0f;
		gl_ext_tk = bpm / own * (1.0f + 0.4f * e);
	}
	const int fresh = cmd_fresh != seen_fresh;
	gl_render(E.out, 48, DS_VOL);
	if (fresh)                              /* (the last one's, not this one's) */
		nl_n = nl_sn = 0;
	heard();
	E.half ^= 1;
	ds.st = D.st;
	ds.bar = D.bar;
	ds.of = D.st == DS_PIV ? 4 : D.st == DS_DRIFT ? D.d->drift : 0;
	ds.key = (uint8_t)root_pc;
	ds.pos = (uint8_t)(step_n & 15u);
	if (chord_seen != chord_count || fresh || !(++named_ & 63u)) {
		chord_seen = chord_count;
		ds.chord = (uint16_t)named();
	}
	E.post -= E.post > E.postt ? 0.0007f : 0.0f;
	if (E.postt == 0.0f && E.post < 0.001f)
		ds_off();
}
void ds_add(int16_t *lr, float gain)
{
	if (!ds.on)
		return;
	const float g = gain * E.post * E.home->level;
	const float d = (E.dip - E.dipped) * (1.0f / 48.0f);
	for (int i = 0; i < 96; i++) {
		const float x = (float)lr[i] + g * (1.0f - E.dipped - d * (float)(i >> 1)) * (float)E.out[i];
		lr[i] = (int16_t)(x > 32767.0f ? 32767 : x < -32768.0f ? -32768 : (int)x);
	}
}

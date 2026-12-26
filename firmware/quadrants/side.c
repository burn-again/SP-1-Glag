/* SPDX-License-Identifier: MIT
 * On the page only (with QD_DESCENTS): the two harbors that a second Glag plays (descents.c), Glass Tower, Lamp Lit at
 * 0110 and Last Ferry Home at 0111. They were written in Glag's own form, and the sequencer has no part in them.
 *
 * It takes four bars and two pivot chords to get into one or out of it, with the echo and the reverb wide open. While
 * one plays (side.on), none of the sequencer runs (quadrants.c, ms_b()), and the first Glag plays nothing but the pivots.
 * Until then nothing here does anything. */
#ifdef QD_DESCENTS
#include <string.h>
#include "qd_core.h"
#define NO QD_NONE
#define SOUND 16                        /* the pivots' notes sounding at once */
#define PIV 2                           /* their channel */

typedef struct {
	const char *name, *scale;
	uint8_t key, bpm, ds;           /* ds: which descent it is */
	uint16_t mask, mask2;           /* its scale, a bit for each semitone over the key; and that of the key it lands in */
} side_row;
static const side_row ROWS[] = {
	{"Glass Tower, Lamp Lit", "Ionian", 2, 112, DS_TOWER, 0xAB5, 0x5AD},
	{"Last Ferry Home", "Aeolian", 7, 75, DS_FERRY, 0x5AD, 0x5AD},
};
/* the row that plays harbor h, or 0: the sequencer does */
static const side_row *row_of(int h) { return h == 6 ? &ROWS[0] : h == 7 ? &ROWS[1] : 0; }

struct side_ side = {.a = 1.0f};
static struct {
	const side_row *r, *next;       /* next: what comes in, or 0: the sequencer */
	struct { uint8_t note; uint16_t left; } s[SOUND];
	struct { uint32_t ph; float rate, to, x; uint8_t shake; } w[GL_NCH];    /* for the view: a wave to each part */
	uint32_t rng, seed;
	uint8_t h, to;                  /* the harbor; the one on its way in */
	uint8_t head, build;            /* the punch-in Glag has; FFWD is held */
	uint8_t own;                    /* the pivots are over */
	uint32_t drop, back;            /* the sixteenths the parts drop out on, and return */
	float sl[4];                    /* the sliders, as heard */
	float dry, b0;                  /* b0: the tempo it left */
	float gain[GL_NCH];
	uint8_t piv[4], piv_n;          /* a pivot chord on its way in, a note at a time */
	float piv_vel;
} B;
static uint8_t held_;                   /* some note is held */
chord_def pivot_[2];
static char pname[2][14];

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

int side_over(int h) { return row_of(h) != 0; }
const char *qd_side_name(int h, int scale) { const side_row *r = row_of(h); return !r ? "" : scale ? r->scale : r->name; }
int qd_side_number(int h, int k) { const side_row *r = row_of(h); return !r ? 0 : k ? r->bpm : r->key; }

/* ---- the pivots ---- */
static void ended(int j)
{
	B.s[j].left = 0;
	gl_midi_note(PIV, B.s[j].note, 0);
	if (qd_note_hook)
		qd_note_hook(6 + j % QD_LANES, B.s[j].note, 0, qd_now());
}
static void all_off(void)
{
	for (int j = 0; j < SOUND; j++)
		if (B.s[j].left)
			ended(j);
}
static void start(int note, float vel, float ms)
{
	const int v = (int)(127.0f * clamp01(vel));
	int j = -1;
	if (v < 2 || note < 1)
		return;
	for (int i = 0; i < SOUND; i++)
		if (B.s[i].left && B.s[i].note == note)
			ended(i);
	for (int i = QD_LANES; i < SOUND; i++) {
		if (!B.s[i].left) {
			j = i;
			break;
		}
		if (j < 0 || B.s[i].left < B.s[j].left)
			j = i;
	}
	if (B.s[j].left)
		ended(j);
	B.s[j].note = (uint8_t)note;
	held_ = 1;
	B.s[j].left = (uint16_t)(ms < 30.0f ? 30.0f : ms > 60000.0f ? 60000.0f : ms);
	gl_midi_note(PIV, note, v);
	const int row = 6 + j % QD_LANES;
	vw.lane[row].glow = 1.0f;
	if (qd_note_hook && !UNHEARD(row / QD_LANES))
		qd_note_hook(row, note, v, qd_now());
	beyond_note(3, note, v);
}
/* four notes of a chord from 48 to 69, spread out */
static void voicing(const chord_def *c, int key, int *out)
{
	const int lo = 48, hi = 69;
	uint8_t used = 0;
	int last = lo - 3;
	for (int v = 0; v < 4; v++) {
		const int at = lo + (hi - lo) * (2 * v + 1) / 8;
		int best = 999, pick = -1, note = last + 3;
		for (int i = 0; i < 5; i++) {
			if (used >> i & 1)
				continue;
			for (int x = last + 3 + (key + c->pc[i] + 120 - last - 3) % 12; x <= hi; x += 12) {
				const int d = 3 * (x > at ? x - at : at - x);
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
}
static uint16_t turned(uint16_t m, int key) { return (uint16_t)((m << key | (m & 0xFFFu) >> (12 - key)) & 0xFFFu); }
static uint16_t notes_of(const side_row *r, int h)      /* a harbor's scale, over C */
{
	if (r)
		return turned(r->mask, r->key);
	const int p = qd_harbor_at(h)->prog;
	uint16_t m = 0;
	for (int c = 0; c < CHORDS_IN(p); c++)
		for (int i = 0; i < 5; i++)
			m |= (uint16_t)(1u << PROG(p)[c].pc[i]);
	return turned(m, qd_harbor_at(h)->key);
}
static uint16_t notes_now_(void)        /* and those of the one that plays */
{
	if (side.on && ds.st > DS_LEAVING)      /* (down in the dark) */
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
	voicing(&pivot_[p], side.key, o);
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

/* ---- the way over: four bars ---- */
/* is a harbor wanted that is not here, on the way into one of these or out of it? It is the corner the sliders are at or
 * on their way to; one a mix has touched counts, though it is off again */
static int wanted(void)
{
	const int c = sea_corner(), here = side.on ? B.h : chr.now;
	if (c >= 0)
		side.at = (uint8_t)c;
	else if (vw.path != QP_MIX || side.at == NO)
		side.at = (uint8_t)here;
	const side_row *r = row_of(side.at);
	/* (and a descent that has let go begins again once the rocker is back) */
	return side.on ? r != B.r || (ds.on && ds.st != DS_BRIGHT && vw.stop > -2) : r != 0;
}
static void go(uint32_t k)
{
	const int h = side.at;
	const side_row *r = B.next = row_of(h);
	side.key = r ? r->key : qd_harbor_at(h)->key;
	pivots(notes_now_(), notes_of(r, h), side.key);
	side.busy = 1;
	side.soon = 0;
	side.k0 = k;
	side.t = 0;
	B.to = vw.to = (uint8_t)h;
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
	ds_leave();
	B.r = B.next;
	B.h = vw.chr = vw.harbor = chr.now = (uint8_t)h;
	vw.entries++;
	for (int l = 0; l < QD_ALL; l++) {
		memset(&vw.lane[l], 0, sizeof vw.lane[l]);
		vw.lane[l].len = QD_MAXSTEPS;
		vw.lane[l].div = 1;
	}
	for (int c = 0; c < GL_NCH; c++) {
		if (c != PIV)
			pt.voice[c] = GV_MARIMBA;       /* (it costs nothing, and here it is silent) */
		gl_held(c, 0.012f, 0.5f, 0.75f, 1.5f, 4);
		gl_held_tone(c, 1.0f, 1.0f, 1.0f);
	}
	air_wear(0);
	B.own = 0;
	side.fifth = 0;
	B.drop = B.back = tick - 100u;
	ds_rock(vw.stop);
}
/* the sequencer's step, before anything else of it: is one of these wanted? */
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
	if (B.next) {
		if (side.t == 22)
			pivot(0, 0.34f);
		side.take = side.t >= 32;
	} else if (side.t >= 72) {              /* (the sequencer is back, and whole) */
		side.busy = 0;
		side.a = 1.0f;
		vw.to = NO;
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
	side.out = B.dry = 1.0f;
	B.head = B.build = 0;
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
}
void side_take(void)                    /* and now it has the players */
{
	take_();
	middle();
}
/* the instrument begins in harbor h: at once, if it is one of these */
int side_begin(int h)
{
	const side_row *r = row_of(h);
	if (!r)
		return 0;
	B.next = r;
	B.to = side.at = (uint8_t)h;
	take_();
	B.own = 1;
	vw.key = r->key;
	vw.prog = 0;
	vw.chord = 0;
	vw.bpm = (float)r->bpm;
	ds_enter(r->ds, vw.bpm);
	return 1;
}
static void ds_heard(int ch, int note, int vel, int kind);
static void hand_back(void)             /* Glag's channels, as the sequencer expects them */
{
	for (int c = 0; c < GL_NCH; c++) {
		gl_held(c, 0.012f, 0.5f, 0.75f, 1.5f, 4);
		gl_held_tone(c, 1.0f, 1.0f, 1.0f);
		gl_ch_gain(c, 1.0f);
	}
	if (B.head)
		gl_perform(B.head == 4 ? GF_HOLD_VERB : GF_HEAD, 0.0f);
	B.head = 0;
	ds_head(0);
	ds_leave();
	side.on = 0;
}
/* the power is back on after standby, or for the first time: the sequencer, whole */
void side_init(void)
{
	if (side.on || side.busy) {
		all_off();
		hand_back();
		for (int q = 0; q < QD_QUADS; q++)
			part_again(q);
	}
	ds_off();
	side.busy = side.soon = side.take = 0;
	side.a = 1.0f;
	side.at = NO;
	B.r = ROWS;
	ds_note = ds_heard;
}
void side_seed(uint32_t seed)           /* "••" + PLAY: every line anew, in its own voice and range */
{
	B.seed = hash(seed);
	B.rng = B.seed | 1u;
	ds_roll(B.seed);
}
void side_fifth(int up) { side.fifth = (uint8_t)((side.fifth + up) % 12); }
/* a sixteenth begins in one of these */
void side_step(uint32_t k)
{
	const uint32_t s = k % 16u;
	if (s % 4u == 0u && time_due()) {
		time_take();
		ds_rock(vw.stop);
	}
	if (side.busy) {
		side.t = (int)(k - side.k0);
		vw.turn = (uint8_t)(side.t >= 48 ? 4 : 1 + side.t / 16);
		if (side.t == 22)
			pivot(0, 0.34f);
		if (side.t == 32) {
			if (B.next)
				load(B.to);
			middle();
		}
		if (side.t == 42)
			pivot(1, 0.40f);
		if (side.t == 47 && !B.next) {          /* back to the sequencer, from the next bar line */
			hand_back();
			side.a = 0.0f;
			sea_land(B.to, k + 1u);
			return;
		}
		if (side.t == 47)                       /* (its first note falls a sixteenth later) */
			ds_enter(B.r->ds, (float)B.r->bpm);
		if (side.t == 58 && B.next) {           /* (the second pivot has rung out) */
			all_off();
			B.own = 1;
			pt.voice[PIV] = GV_MARIMBA;
		}
		if (side.t >= 64) {
			side.busy = 0;
			vw.to = NO;
			vw.turn = 0;
			vw.changes++;
			vw.key = ds.key;
			vw.prog = 0;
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
			pt.voice[PIV] = GV_MARIMBA;
		}
		vw.key = ds.key;
	}
	if (B.build != vw.build) {              /* FFWD let go: a beat of nothing */
		B.build = vw.build;
		if (!B.build) {
			B.drop = tick;
			B.back = tick + 4u;
		}
	}
}

/* ---- each ms, and 50 times a second ---- */
void side_held(void)                    /* the pivots' notes run out (with the sequencer too, on the way) */
{
	int any = 0;
	const int wait = !vw.playing && stay < 1.0f;    /* (after a stop they wait, unheard, for PLAY) */
	for (int j = 0; j < SOUND && held_; j++)
		if (B.s[j].left && (any = 1, !wait) && --B.s[j].left == 0)
			ended(j);
	held_ = (uint8_t)any;
	if (B.piv_n && B.piv_n++ % 5u == 1u) {
		const int v = B.piv_n / 5;
		start(B.piv[v], B.piv_vel - 0.05f * (float)v, 26.0f * beat_ms());
		if (v == 3)
			B.piv_n = 0;
	}
}
void side_hush(void)
{
	B.piv_n = 0;
	all_off();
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
	/* (nothing of the one that goes, once the other is on its way) */
	ds_hands(B.sl, side.busy && side.t >= 28 && side.t < 47 ? 0.0f : drama.dry, side.fifth, tick - B.drop < B.back - B.drop);
	for (int c = 0; c < GL_NCH; c++) {
		const float g = B.dry * (c == PIV && !B.own ? 1.0f : side.out) * stay * bey.part[3];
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
/* the sequencer, on the way: how loud it still is, or is again */
void side_tick_a(void)
{
	if (side.busy)
		side.a = B.next ? (1.0f - ramp01(along(), 0.0f, 30.0f)) * (1.0f - 0.4f * over(along())) : ramp01(along(), 48.0f, 72.0f);     /* (less of it as the echo opens: no swell) */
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
		if (c != PIV && B.next)
			pt.ch[c][CP_ECHO] += (0.85f - pt.ch[c][CP_ECHO]) * w;
	wash(w);
}
void side_tick(void)
{
	const float t = along();
	const float b = (side.busy ? side_bpm() : ds.on ? ds.bpm : (float)B.r->bpm) * drama_push();
	vw.bpm += (b - vw.bpm) * 0.1f;
	vw.bpm = vw.bpm < (float)QD_BPM_LO ? (float)QD_BPM_LO : vw.bpm > (float)QD_BPM_HI ? (float)QD_BPM_HI : vw.bpm;
	side.out = !side.busy ? 1.0f : t < 32.0f ? 1.0f - ramp01(t, 0.0f, 28.0f) : B.next ? 0.5f + 0.5f * ramp01(t, 48.0f, 64.0f) : 0.0f;
	sea.hard = sea.soft = sea.remix = vw.hard = vw.soft = vw.remix = 0.0f;
	/* the view's waves, each at its own pace, which changes; now and then one sputters for a second */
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
	for (int l = 0; l < QD_LANES; l++)
		drum_bus(l, 0.0f, 0.0f, 0.0f, 0.0f);
	vw.open = 15;
	if (ds.on && !side.busy) {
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
void side_patch(void)
{
	const float t = along(), w = over(t), d = B.sl[3];
	for (int c = 0; c < GL_NCH; c++) {
		float *p = pt.ch[c];
		p[CP_LEVEL] = 0.0f;
		p[CP_TONE] = clamp01(0.5f + 0.08f * d);
		p[CP_LENGTH] = p[CP_ACTIVITY] = p[CP_REGISTER] = 0.5f;
		p[CP_PAN] = 0.5f + 0.06f * B.w[(c + 1) & 3].x;  /* (what still rings of the voices that were here) */
		p[CP_CHAR] = 0.3f;
		p[CP_ECHO] = clamp01(0.12f * d + 0.4f * w);
		p[CP_VERB] = clamp01(0.10f * d + 0.15f * w);
	}
	if (!B.own)
		pivot_row(!side.busy ? 0.0f : t < 32.0f ? 1.0f : 1.0f - ramp01(t, 48.0f, 57.0f));
	pt.g[GP_DELAY] = 0.45f + 0.12f * d;
	pt.g[GP_REVERB] = 0.50f + 0.10f * d;
	wash(w);
	pt.space[GL_SP_ECHO] = 6;
}
#endif

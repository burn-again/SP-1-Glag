/* SPDX-License-Identifier: MIT
 * What sticks (HARBORS.md, 3b). A harbor's character is how it moves: how many steps its lines have, its
 * swing, the shape of its notes, its gate, its echo and what is thrown into it, its dropouts. It stays with
 * the sound after the harbor is left and changes at halfway to the next one, under one bar of that one's own
 * glue; the bar after, everything lands together, its lines from their first steps. The key waits for the
 * harbor to be entered. */
#include "qd_core.h"

enum { SWELL, HOLD, STAB, BREATH, BACKWARDS };
enum { STILL, SNAP, CLOSES, OPENS, WAVE };
enum { UNGATED, THREES, EIGHTHS, OFFBEATS, FIVES };
enum { E4D, E2, E2D, E1, E1X2, E8, E8D, E4 };           /* Glag's echo lengths: a dotted quarter, a half ... */
#define A 1                             /* in a dropout: the arps, the drums, the pad with its texture */
#define D 2
#define P 12
#define ALL 15
#define S_ ALL
typedef struct {
	uint8_t arp[3], kit[3];         /* steps a line, 0 the preset's own; the kit's: kick, ghosts, hats */
	uint8_t even, swing;            /* the kit's hits spread evenly; where the off sixteenth falls, % of its pair */
	uint8_t env, filter, gate, echo, glue;
	uint8_t drop[8];                /* a bar of its own dropouts in eighths; the first 0: none */
} row;
static const row R[QD_HARBORS] = {
	{{0}, {0}, 0, 50, SWELL, OPENS, UNGATED, E1, G_WASH, {0}},
	{{0}, {0}, 0, 50, SWELL, CLOSES, UNGATED, E2D, G_STOP, {S_, S_, S_, S_, 0, 0, 0, 0}},
	{{0}, {0}, 0, 50, SWELL, WAVE, UNGATED, E2, G_FILTER, {S_, S_, S_, S_, S_, S_, S_, 0}},
	{{0}, {0}, 0, 50, BACKWARDS, CLOSES, UNGATED, E2, G_SLOWING, {S_, S_, S_, S_, S_, S_, 0, S_}},
	{{0}, {16, 7, 12}, 1, 54, HOLD, STILL, UNGATED, E8D, G_KIT, {S_, S_, S_, 0, S_, S_, 0, S_}},
	{{0}, {16, 11, 7}, 0, 50, STAB, SNAP, THREES, E8, G_STUTTER, {S_, 0, 0, S_, 0, 0, S_, 0}},
	{{0}, {16, 6, 16}, 0, 56, STAB, SNAP, UNGATED, E4D, G_THROW, {D | P, D | P, 0, 0, D | P, 0, 0, 0}},
	{{0}, {16, 5, 12}, 0, 52, HOLD, CLOSES, THREES, E2, G_ROOT, {D, D, P, P, 0, 0, D | P, 0}},
	{{16, 7, 5}, {0}, 0, 50, HOLD, SNAP, UNGATED, E8D, G_WASH, {S_, S_, S_, S_, S_, S_, S_, 0}},
	{{0}, {0}, 0, 50, HOLD, OPENS, UNGATED, E4, G_STOP, {S_, 0, 0, S_, 0, 0, S_, 0}},
	{{12, 12, 12}, {0}, 0, 50, BREATH, WAVE, UNGATED, E4D, G_FILTER, {A | P, A | P, A, A, A | P, A | P, P, P}},
	{{8, 5, 5}, {0}, 0, 50, BACKWARDS, CLOSES, UNGATED, E2D, G_SLOWING, {A, A, A, A, P, P, P, P}},
	{{10, 10, 10}, {16, 5, 10}, 1, 50, STAB, SNAP, EIGHTHS, E8D, G_KIT, {A | D, A, A | D, D, A | D, A, A | D, D}},
	{{16, 8, 4}, {16, 8, 16}, 0, 50, STAB, SNAP, UNGATED, E4, G_HITS, {A, D, P, A, D, P, A, D}},
	{{16, 16, 8}, {16, 16, 16}, 0, 58, STAB, SNAP, OFFBEATS, E8, G_VAMP, {S_, S_, S_, S_, S_, S_, 0, S_}},
	{{14, 14, 14}, {16, 5, 7}, 1, 50, BREATH, WAVE, FIVES, E4D, G_FILL, {S_, S_, S_, S_, S_, S_, S_, 0}},
};
/* a held note: seconds up, down, the level it stays at, seconds to nothing; its filter: 0 shut to 1 open, at its
 * start and later, and how long between */
static const float ENV[5][4] = {{2.5f, 1.0f, 1.0f, 4.0f}, {0.3f, 1.0f, 0.8f, 1.5f}, {0.01f, 0.25f, 0.35f, 0.25f}, {1.0f, 1.0f, 1.0f, 2.0f}, {2.0f, 1.0f, 0.7f, 0.25f}};
static const float FILTER[5][3] = {{0.7f, 0.7f, 1.0f}, {1.0f, 0.15f, 0.15f}, {1.0f, 0.2f, 3.0f}, {0.05f, 1.0f, 4.0f}, {0.6f, 0.6f, 1.0f}};
static const uint16_t GATE[5] = {0xFFFF, 0x5B5B, 0x5555, 0xCCCC, 0x6DB3};      /* open in these sixteenths */

struct chr_ chr;
static struct { uint32_t landed; float wave, to, in, out; uint8_t fresh, n, brief; } C;
int qd_character(int h, int k)
{
	const row *r = &R[h & 15];
	const int n[6] = {r->env, r->filter, r->gate, r->echo, r->glue, r->swing};
	return n[k < 0 || k > 5 ? 0 : k];
}
static const row *home(void) { return &R[chr.glue ? chr.to : chr.now]; }

/* a sine for 2^32 a turn, -1..1 */
static float sine(uint32_t p)
{
	const float x = (float)(int32_t)p * (1.0f / 2147483648.0f), a = x < 0.0f ? -x : x;
	return 4.0f * x * (1.0f - a);
}
/* ---- its steps ---- */
int euclid(uint32_t s, int hits, int steps) { return (int)(s * (uint32_t)hits % (uint32_t)steps) < hits; }
/* the row a part's steps come from: where the harbor has no such part, the one with its slider up as well */
static const row *row_of(int q)
{
	const int h = chr.glue ? chr.to : chr.now, i = qd_harbor_at(h)->inst[q] == QD_NONE ? h | (q ? 4 : 8) : h;
	return qd_harbor_at(i)->inst[q] == vw.preset[q] ? &R[i] : 0;
}
int len_now(int l)
{
	if (guest.len[l])
		return guest.len[l];
	const int q = l / QD_LANES;
	const row *r = row_of(q);
	const int n = !r ? 0 : q ? r->kit[l - QD_LANES] : r->arp[l];
	return n ? n : ld(l)->len;
}
int char_euclid(void) { const row *r = row_of(1); return r && r->even; }
int char_own(void) { return R[chr.now].drop[0] != 0; }
int char_drop(uint32_t e) { return R[chr.now].drop[e & 7u]; }
void cast(int h, int q, int ms)
{
	if (chr.now != h || chr.glue)
		return;
	chr.cast[q] = (uint16_t)ms;
	patch_soon();
}

/* ---- the change-over ---- */
static void begin(int to, int glue)
{
	chr.to = (uint8_t)to;
	chr.glue = (uint8_t)glue;
	chr.swap = 0;
	vw.glue = chr.glue;
	patch_soon();
}
static void done(void)
{
	chr.glue = chr.alone = chr.head = chr.swap = 0;
	chr.sink = 0.0f;
	chr.lean = 1.0f;
}
/* the harbor whose character it should be, and whether that can wait for its eight bars */
static int wanted(int *now)
{
	float in;
	const int h = panel_ahead(&in);         /* a glide's or a mix's middle is known: the glue's bar line is the nearest to it */
	*now = h >= 0 || sea_there() > 0.9f;
	return h < 0 ? vw.near_ : in > 8.0f ? chr.now : h;
}
int char_wait(void) { return !chr.glue && vw.due != QD_NONE && vw.due != chr.now; }
int char_bar(uint32_t k)
{
	if (chr.glue) {
		const int new_ = chr.to != chr.now;
		done();
		vw.glue = 0;
		if (new_) {
			vw.chr = chr.now = chr.to;
			C.landed = k;
			C.fresh = 0;
			vw.changes++;
			parts_from(k);
			return 1;
		}
	}
	int hurry;
	const int to = wanted(&hurry);
	C.brief = 0;
	if (to != chr.now && (hurry || C.fresh || k - C.landed >= 128u)) {
		C.brief = !C.fresh && k - C.landed < 64u;       /* (a mix that moves every two bars would be half glue) */
		begin(to, R[to].glue);
	}
	else if (drama_glue())                  /* the arc's seventh bar */
		begin(chr.now, R[chr.now].glue);
	return 0;
}
/* one bar of glue: the parts (bits) that may sound in its sixteenth s, of those that are up. A glue whose part is
 * missing is a wash. Under four bars after the last change-over there is only a beat of silence at the bar's end */
int char_glue(uint32_t s, int up)
{
	const int held = vw.preset[3] < 4;      /* (the pad holds its notes; the others are the Rhodes') */
	int g = chr.glue, open = 0;
	if (C.brief)
		return s < 12u ? ALL : 0;
	if (((g == G_KIT || g == G_FILL) && !(up & D)) || (g == G_VAMP && !(up & P)) || (g == G_ROOT && !(up & (P | A))))
		g = chr.glue = G_WASH;
	switch (g) {
	case G_STOP:
		if (s < 2u)
			open = ALL;
		drama.home = s == 0u;
		drama.lead = s == 0u ? ALL : 0;
		break;
	case G_HITS:
		if ((0x0C1Bu >> s) & 1u)
			open = ALL;
		drama.lead = s == 0u || s == 3u || s == 10u ? ALL : 0;
		break;
	case G_KIT:
		open = D;
		break;
	case G_FILL:
		open = D;
		drama.roll = 1;
		break;
	case G_ROOT:
		if ((up & P) && held) {
			open = P;
			chr.alone = 1;
		} else if (s < 2u) {
			open = up & A ? A : P;
			drama.lead = s == 0u ? open : 0;
			drama.home = s == 0u;
		}
		break;
	case G_FILTER:
		open = ALL;
		chr.sink = s < 12u ? (float)(s + 1u) * (1.0f / 12.0f) : 0.0f;
		break;
	case G_SLOWING:
		open = ALL;
		chr.lean = 1.0f - 0.01f * (float)s;
		break;
	case G_STUTTER:                         /* (the beat before this bar, round and round) */
		chr.head = 1;
		break;
	case G_THROW:
		if (s < 2u)
			open = D | P;
		if (s == 0u) {
			drama.lead = P;
			chr.cast[1] = chr.cast[3] = 600;
		}
		break;
	case G_VAMP:
		if (s % 4u == 3u) {
			open = P;
			drama.lead = P;
		}
		break;
	default:
		break;
	}
	return open & ~chr.swap & ~(chr.swap & P ? P : 0);
}

/* ---- the notes' shape: over two bars to the new one's. 50 times a second ---- */
static void ease(float *x, float to, float k) { *x += (to - *x) * k; }
static void shape(float k)
{
	const row *r = home();
	const float *e = ENV[r->env], *f = FILTER[r->filter];
	const float slow = vw.stop < 0 ? 1.5f : 1.0f;
	chr.back = r->env == BACKWARDS && vw.stop > -2;
	ease(&chr.a, chr.back ? 0.0068f * beat_ms() : e[0] * slow, k);  /* (rising until the chord is there: 8 sixteenths less a little) */
	ease(&chr.d, e[1], k);
	ease(&chr.s, vw.stop <= -2 ? 0.9f : e[2], k);
	ease(&chr.r, e[3], k);
	ease(&chr.f0, f[0], k);
	ease(&chr.f1, f[1], k);
	ease(&chr.ft, f[2], k);
}
void char_tick(void)
{
	shape(vw.bpm * (0.02f / 60.0f * 0.5f));
	sea.swing = (uint32_t)(home()->swing - 50) * 85899346u;         /* 2^32 / 50 */
	C.wave = home()->filter == WAVE ? sine(((vw.step - 1u) << 27) + (clock_ph >> 5)) : C.wave * 0.95f;
	vw.chr = chr.now;
	vw.glue = chr.glue;
}
/* the pad's level: dropouts, 20 ms out and 60 in; the gate, 10 and 40; the breath; and a wash takes a bar to go. Where
 * to is worked out every 4 ms */
static void level(void)
{
	const row *r = home();
	float to = 1.0f, in = 1.0f / 60.0f, out = 1.0f / 20.0f;
	if (!((vw.open >> 3) & 1)) {
		to = 0.0f;
		if (chr.glue == G_WASH && !C.brief)
			out = 1.0f / (16.0f * beat_ms());
	} else if (guest.gate >= 0.0f) {
		to = guest.gate;
		in = out = 1.0f / 12.0f;
	} else if (vw.preset[3] < 4 && vw.stop > -2 && !chr.glue) {
		if (r->gate) {
			const uint32_t s = vw.stop > 0 ? (vw.step - 1u) << vw.stop | clock_ph >> (32 - vw.stop) : vw.stop < 0 ? (vw.step - 1u) >> 1 : vw.step - 1u;
			to = (GATE[r->gate] >> (s & 15u)) & 1u ? 1.0f : 0.15f;
			in = 1.0f / 40.0f;
			out = 1.0f / 10.0f;
		} else if (r->env == BREATH)    /* up on every half bar */
			to = 0.7f + 0.3f * sine(((vw.step - 1u) << 29 | clock_ph >> 3) + 0x40000000u);
	}
	C.to = to;
	C.in = in;
	C.out = out;
}
void char_ms(void)
{
	if (++C.n % 4u == 0u) {
		level();
		for (int q = 0; q < QD_QUADS; q++)
			if (chr.cast[q] && (chr.cast[q] = (uint16_t)(chr.cast[q] > 4u ? chr.cast[q] - 4u : 0u)) == 0)
				patch_soon();
	}
	const float g = gain[3], to = C.to;
	if (g != to)
		gain[3] = g < to ? (g + C.in > to ? to : g + C.in) : g - C.out < to ? to : g - C.out;
}
/* and in the patch, after the sliders' own */
static void add(float *x, float y) { *x = clamp01(*x + y); }
void char_patch(void)
{
	static const float LEN[5] = {0.25f, 0.0f, -0.20f, 0.0f, 0.25f};
	const row *r = home();
	add(&pt.ch[0][CP_LENGTH], LEN[r->env]);
	add(&pt.ch[0][CP_TONE], 0.18f * C.wave);
	add(&pt.ch[3][CP_TONE], 0.30f * C.wave);
	for (int q = 0; q < QD_QUADS; q++) {
		if (chr.cast[q])
			pt.ch[q][CP_ECHO] = 0.95f;
		if (chr.sink > 0.0f)
			pt.ch[q][CP_TONE] *= 1.0f - 0.85f * chr.sink;
		if (chr.glue == G_WASH && !C.brief && q != 2)
			add(&pt.ch[q][CP_VERB], 0.35f);
	}
	sea.kit_tone -= 0.45f * chr.sink;
	if (r->gate && vw.stop > -2)            /* (as loud as it is ungated) */
		pt.ch[3][CP_LEVEL] = clamp01(1.3f * pt.ch[3][CP_LEVEL]);
	pt.space[GL_SP_ECHO] = guest.string ? GL_ECHO_STRING : r->echo;
}
void char_start(int h)
{
	vw.chr = chr.now = chr.to = (uint8_t)h;
	done();
	shape(1.0f);
}
void char_init(void)
{
	static const struct chr_ Z;
	chr = Z;
	C.landed = 0;
	C.fresh = 1;
	C.wave = 0.0f;
	C.to = 1.0f;
	C.brief = 0;
	C.in = C.out = 0.05f;
	C.n = 0;
	vw.changes = 0;
	char_start(0);
}

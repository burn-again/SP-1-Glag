/* SPDX-License-Identifier: MIT
 * The harbors and the sea between them (HARBORS.md). Four sliders, a b c d, each 0 to 1. All four at an
 * end is a harbor. The last one entered is home: its key, chords, tempo, instruments and character stay, and
 * the sliders remix it, until all four are at another. Then the new one comes in over four bars, a part at a
 * time, with nothing stopped. */
#include "qd_core.h"

/* the parts' presets, as their files number them */
enum { LOOPS_, PAIR_, BALLS_, STRUMS_, THUMBS_, DROPS_, PIANO_, TENOR_, DEEP_, EVEN_, RUNS_, ORGAN_, BASS_, RELAY_, GUITAR_, ADDING_, FALLS_ };
enum { RATCHETS_, TISSUE_, GONGS_, CLICKS_, TURNING_, SKINS_, RUNGLED_, NOISES_, CELLS_, HANDS_, MACHINE_, DRIPS_, IRON_, BREATHS_, SLOW_, TICKS_, LANDINGS_, BELLS_, RAKES_ };
enum { GRAINS_, HAZE_, RAIN_, FROZEN_, BOX_ };
enum { DRONE_, SUPER_, STRINGS_, PADV_, STABS_, COMP_, HUM_, IRONS_, CHOIR_, WIND_, WAVES_, REED_, FLUTES_, BOWS_, GLASS_, TONES_, TURNS_, SAWS_ };
enum { AEOLIAN, IONIAN, VAMP, HARMONIC, PHRYGIAN, LYDIAN, DOOM, DUB, DARKDUB, BERLIN, ROYAL, FALL, RAIN, PINES, ROOM = QD_ROOM, HALF_ = 19, ONE_, TWO_ };
#define NO QD_NONE
#define POP_ 14                         /* City pop: noir.c */

#define BOTH "Doom strums, bouncing"
#define ROWS (QD_HARBORS + 3)           /* (and that one's at 1/2, x1 and x2: joined()) */
static const qd_harbor H[ROWS] = {
	/* name, scale, key, chords, BPM, bars a chord, {arp, kit, texture, pad} */
	{"Room tone", "Dorian", 2, ROOM, 90, 4, {NO, NO, RAIN_, HUM_}},
	{"Hammer room", "Phrygian", 4, PHRYGIAN, 52, 2, {NO, NO, NO, IRONS_}},
	{"Off-world", "Lydian", 11, RAIN, 60, 4, {NO, NO, BOX_, SAWS_}},
	{"Doom", "Aeolian", 4, DOOM, 48, 2, {NO, NO, FROZEN_, CHOIR_}},
	{"Rotating kit", "Dorian", 7, VAMP, 92, 4, {NO, TURNING_, NO, NO}},
	{"Cut-up kit", "Phrygian", 2, PHRYGIAN, 96, 4, {NO, RATCHETS_, NO, NO}},
	{"Dub", "minor pentatonic", 9, DUB, 74, 2, {NO, HANDS_, HAZE_, STABS_}},
	{"Heavy dub", "Aeolian", 2, DARKDUB, 70, 2, {NO, NOISES_, HAZE_, REED_}},
	{"Clashing loops", "Dorian", 9, VAMP, 96, 4, {LOOPS_, NO, NO, NO}},
	{BOTH, "harmonic minor", 4, HARMONIC, 88, 4, {BALLS_, NO, NO, DRONE_}},
	{"Lush arps", "Ionian", 2, IONIAN, 76, 4, {PAIR_, NO, FROZEN_, STRINGS_}},
	{BOTH, "Aeolian", 11, DOOM, 54, 2, {STRUMS_, NO, NO, BOWS_}},
	{"Bells and skins", "Aeolian", 4, BERLIN, 96, 4, {THUMBS_, SKINS_, NO, NO}},
	{"Parts taking turns", "Aeolian", 9, AEOLIAN, 104, 4, {RELAY_, RUNGLED_, NO, TURNS_}},
	{"City pop", "Ionian", 7, ROYAL, 108, 2, {GUITAR_, MACHINE_, NO, COMP_}},
	{"Everything", "Ionian", 0, FALL, 100, 2, {ADDING_, CELLS_, GRAINS_, TONES_}},
	{BOTH, "Aeolian", 11, HALF_, 61, 2, {FALLS_, NO, NO, BOWS_}},
	{BOTH, "Aeolian", 11, ONE_, 69, 2, {FALLS_, NO, NO, BOWS_}},
	{BOTH, "Aeolian", 11, TWO_, 78, 2, {FALLS_, NO, NO, DRONE_}},
};
/* where a harbor leaves a part out, its own version of one: what a slider brings up there. Nothing borrowed from the
 * harbor the slider points to. (Off-world, Doom and the rest have no other pad or texture to bring) */
static const uint8_t OWN[ROWS][QD_QUADS] = {
	{DROPS_, DRIPS_, NO, NO}, {PIANO_, IRON_, GRAINS_, NO}, {TENOR_, BREATHS_, NO, NO}, {DEEP_, SLOW_, NO, NO},
	{EVEN_, NO, GRAINS_, WIND_}, {RUNS_, NO, GRAINS_, WAVES_}, {ORGAN_, NO, NO, NO}, {BASS_, NO, NO, NO},
	{NO, TICKS_, HAZE_, FLUTES_}, {NO, LANDINGS_, NO, NO}, {NO, BELLS_, NO, NO}, {NO, RAKES_, NO, NO},
	{NO, NO, HAZE_, GLASS_}, {NO, NO, HAZE_, NO}, {NO, NO, NO, NO}, {NO, NO, NO, NO},
	{NO, RAKES_, NO, NO}, {NO, LANDINGS_, NO, NO}, {NO, LANDINGS_, NO, NO}};
/* ---- the harbor that is two ---- */
int joined(int h) { return h == 9 || h == 11; }
int as_one(int h) { return !joined(h) ? h : vw.stop > 0 || X8 ? 9 : 11; }
int row_at(int h) { return !joined(h) ? h : vw.stop <= -2 ? 11 : vw.stop >= 2 || X8 ? 9 : 17 + vw.stop; }
static const qd_harbor *at_(int h) { return &H[row_at(h)]; }
const qd_harbor *qd_harbor_at(int h) { return at_(h & 15); }
static const float LOG_BPM[ROWS] = {      /* log2 of each tempo */
	6.491853f, 5.700440f, 5.906891f, 5.584963f, 6.523562f, 6.584963f, 6.209453f, 6.129283f,
	6.584963f, 6.459432f, 6.247928f, 5.754888f, 6.584963f, 6.700440f, 6.754888f, 6.643856f,
	5.930737f, 6.108524f, 6.285402f};
/* the pad's level with F3 down, for the harbors that have one there; how far the texture's own fader
 * goes: past a half its presets leave the original behind, which not every harbor wants */
static const float FLOOR[ROWS] = {0.75f, 0.85f, 0, 0, 0, 0, 0, 0, 0, 0.6f, 0, 0, 0, 0.8f, 0, 0, 0, 0, 0.6f};
static const float DEPTH[QD_HARBORS] = {0.35f, 0, 0.75f, 0.60f, 0, 0, 0.80f, 0.95f, 0, 0, 0.75f, 0, 0, 0, 0, 1.0f};

/* how percussive each harbor is, 0 to 1. A slider on its way to a percussive one makes home more so; to one that
 * isn't, home gets softer, slower and darker */
static const float HARD[QD_HARBORS] = {0.2f, 0.7f, 0.0f, 0.1f, 1.0f, 1.0f, 0.8f, 0.8f, 0.4f, 0.8f, 0.2f, 0.2f, 1.0f, 0.9f, 0.9f, 0.9f};

/* ---- the CPU, in points: 1 % of the 64 MHz, on the model (host/measure.sh). The sum of what is
 * about to play stays under LIMIT; it comes from this table and never from the live load, so that
 * the page and the SP-1 choose alike ---- */
#ifndef LIMIT                             /* (measure.sh finds the table's figures with it out of the way) */
#ifdef QD_OPEN
#define LIMIT 75.0f                     /* (an SP-1 reads about what the model says) */
#else
#define LIMIT 66.0f                     /* (set when an SP-1 seemed to read 1.10 times the model, 1.16 in the worst places) */
#endif
#endif
#define SPACE 33.0f
static const float C_GLUE[8] = {0, 0, 0, 1.4f, 4.0f, 5.3f, 7.0f, 7.5f};     /* (O_: the glues between two harbors) */
#define C_GUEST 7.0f                    /* a slow visitor's voice, or room for it; Doom's bass is more */
#define C_FAST 4.0f                     /* x2 and x4: more notes */
static const float C_ARP[17] = {8.4f, 6.9f, 10.2f, 12.0f, 5.7f, 9.4f, 5.6f, 5.5f, 9.2f, 9.7f, 3.6f, 5.8f, 5.6f, 8.7f, 12.0f, 6.9f, 12.0f}, C_TEX = 5.0f, C_BOX = 3.5f;
static const float C_KIT[QD_HEAVY + QD_LIGHT] = {8.7f, 6.5f, 7.0f, 4.4f, 8.6f, 5.0f, 6.8f, 6.0f, 4.3f, 5.7f, 4.4f, 4.2f, 7.6f, 6.8f, 7.1f, 5.0f, 5.0f, 6.7f, 7.7f};
static const float C_PAD[18] = {5.4f, 15.6f, 10.9f, 7.5f, 6.6f, 5.2f, 9.4f, 6.8f, 8.4f, 6.9f, 7.8f, 8.3f, 8.4f, 8.4f, 8.3f, 8.6f, 8.6f, 12.0f}, C_PAD2[18] = {5.4f, 10.4f, 7.3f, 5.0f, 5.2f, 5.2f, 8.0f, 6.8f, 7.0f, 5.5f, 6.4f, 6.9f, 7.0f, 7.0f, 6.9f, 7.2f, 6.1f, 10.7f};      /* all its notes; two */

struct sea_ sea;
static struct {
	uint32_t ph[4], rng;            /* the drift's waves; the dice for small things */
	float v[4];                     /* the sliders as the sound follows them: a whole throw takes a bar */
	float wt[QD_HARBORS];           /* each harbor's weight */
	float tempo;                    /* log2 of it, smoothed */
	float free;                     /* how much the sliders remix home: 1, and 0 on the way into another */
	float lv[QD_QUADS];             /* each part's level before the arc's */
	uint8_t shift;                  /* semitones the key goes up at the next bar line */
	uint8_t visits;                 /* to Off-world, over */
	struct { uint8_t up, prog; } home, was; /* City pop's other homes: the one wanted, and the one that is on */
	uint8_t root, base;             /* its key and its chords, as they were when it was entered */
	/* the harbor that is two: how far the rocker has it from Doom strums, 0, to Bouncing, 1, two bars a stop; and how much F3 is folded for it */
	float mix, fold;
	uint32_t spare;                 /* the step since which there has been room to bring something back */
	uint8_t fresh, up;              /* up: which sliders are past the middle */
	uint8_t held[QD_QUADS];         /* the page's choice for a part, or NO */
	uint8_t still[QD_QUADS];        /* ticks a part has been silent, to 100: two seconds */
	/* the four bars into another harbor */
	uint32_t k0;                    /* the bar line they began on */
	uint8_t old, turned;            /* the harbor left; its key has given way */
	float t0;                       /* log2 of the tempo it was at */
	uint8_t when[QD_QUADS], same;   /* the sixteenth each part changes hands in; those (bits) that keep their instrument */
	float from[QD_QUADS];           /* and its level at the start */
} S;

static float dice(void)
{
	S.rng = S.rng * 1664525u + 1013904223u;
	return (float)(S.rng >> 8) * (1.0f / 16777216.0f);
}
int sea_leap(void) { return dice() < sea.leap; }
/* a sine for 2^32 a turn, -1..1 (two parabolas) */
static float swing(uint32_t p)
{
	const float x = (float)(int32_t)p * (1.0f / 2147483648.0f), a = x < 0.0f ? -x : x;
	return 4.0f * x * (1.0f - a);
}

/* ---- which instruments ---- */
/* the preset a part should play: its harbor's, or where that one leaves the part out, one made for it */
static int own(int h, int q) { return H[h].inst[q] != NO ? H[h].inst[q] : OWN[h][q]; }
int qd_own(int h, int q) { const int p = own(row_at(h & 15), q & 3); return p == NO ? -1 : p; }
int qd_hard(int h) { return (int)(100.0f * HARD[h & 15] + 0.5f); }
static int wanted(int q)
{
	const int stop = stop_at(sea.at[q]);
	int p = own(row_at(sea.at[q]), q);
	if (S.held[q] != NO)
		return S.held[q];
	if (q == 2 && open_.tape)               /* (the glue between two harbors) */
		return open_.tape - 1;
	if (open_.on)                           /* (there, only what a harbor has itself) */
		p = at_(sea.at[q])->inst[q];
	if (q == 3 && stop <= -2) {          /* slow, something always holds */
		if (p == NO)
			return DRONE_;
	}
	if (q == 3 && vw.lean >= 3 && (p == SUPER_ || p == STRINGS_))
		p = PADV_;
	return p;
}
int sea_wanted(int q) { return wanted(q); }
static float c_part(int q, int p)
{
	return q == 0 ? C_ARP[p] : q == 1 ? C_KIT[p] : q == 2 ? 0.0f : C_PAD[p];
}
/* one part at a time, a bar line each, whatever gets lighter first. It is done in the bar's last sixteenth:
 * Glag takes 30 ms to fade the old voice, and the new one plays from the bar line on. A part that has been
 * silent for a while needn't wait for its turn (heard 0) */
static void swap_one(int heard)
{
	int best = -1, to = 0;
	float least = 1e9f;
	for (int q = 0; q < QD_QUADS; q++) {
		const int p = wanted(q);
		if (p == NO || p == vw.preset[q] || (S.still[q] < 100) != heard)
			continue;
		const float more = c_part(q, p) - c_part(q, vw.preset[q]);
		if (more < least) {
			least = more;
			best = q;
			to = p;
		}
	}
	if (best >= 0 && swap_to(best, to))
		vw.swaps += (uint8_t)heard;
}

/* ---- what it costs ---- */
#define C_PIVOT 8.5f
#define SLOW_BOUNCING (joined(chr.now) ? 6.0f : 0.0f)   /* (as an SP-1 measured it) */
static float cost(int lean)
{
	/* (the dropouts, where they are thick, take a third off the arps and the kit) */
	const float gaps = 1.0f - 0.35f * ramp01(vw.x[1] * (0.5f + 0.5f * vw.x[3]), 0.45f, 1.0f);
	const int stop = stop_at(chr.now);
	float c = SPACE;
	if (noir.on)
		return c + noir_cost() - (sea.punch == 4 ? 4.0f : 0.0f);       /* (what rests under a punch-in pays for it) */
	const float arps = open_.rest & 1 ? 0.0f : C_ARP[vw.preset[0]] * ramp01(S.lv[0], 0.04f, 0.30f) * gaps, kit = open_.rest & 2 ? 0.0f : C_KIT[vw.preset[1]] * ramp01(S.lv[1], 0.04f, 0.30f) * gaps;
	if (stop <= -2)                         /* slow: hardly any notes, but room is kept for the visitor */
		c += (chr.now == 3 ? 10.0f : C_GUEST) + SLOW_BOUNCING + (stop == -2 ? 0.5f * arps + 0.3f * kit : 0.0f);
	else
		c += arps + kit + (stop >= 1 ? (vw.preset[0] == LOOPS_ ? 0.5f : 1.0f) * C_FAST * ramp01(arps + kit, 0.0f, 6.0f) : 0.0f);
	if (chr.now == 13 && stop >= 2)         /* (they do take turns: measured on an SP-1) */
		c = c > SPACE + 15.0f ? c - 15.0f : SPACE;
	if ((S.lv[2] > 0.02f || open_.tape) && (lean < 1 || vw.preset[2] == BOX_) && !(open_.rest & 4))
		c += open_.tape ? C_GLUE[O_TEXTURE(open_.glue) ? open_.glue : open_.glue2] : vw.preset[2] == BOX_ ? C_BOX : C_TEX;       /* (the box is part of the tune: it stays) */
	if (sea.punch)                          /* (the reverb frozen: the pad has let go for it) */
		c += sea.punch == 4 ? 4.1f : 0.7f;
	if (open_.on)
		c += (O_TEXTURE(open_.glue) && open_.tape ? 0.0f : C_GLUE[open_.glue]) + (O_TEXTURE(open_.glue2) && open_.tape ? 0.0f : C_GLUE[open_.glue2]);
	if ((open_.on ? !(open_.rest & 8) : !sea.hold_pad) && (fader[3] > 0.02f || fs[3] > 0.02f)) {
		const int p = vw.preset[3];
		c += lean >= 3 && (p == SUPER_ || p == STRINGS_) ? C_PAD2[PADV_] : lean >= 2 ? C_PAD2[p] : C_PAD[p];
	}
	if (vw.x[1] * vw.x[3] > 0.034f)
		c += 0.7f;                      /* the pump */
	if (side.soon || (side.busy && side.a > 0.0f))          /* the pivots' Rhodes, on the way to side.c's two or back */
		c += C_PIVOT;
	return c + (sea.hammer > 0.05f ? 0.8f : 0.0f);
}
#ifdef QD_OPEN
float sea_weight(int h) { return S.wt[h]; }
int sea_up(void)
{
	int up = 0;
	for (int q = 0; q < QD_QUADS; q++)
		up |= (S.lv[q] > 0.05f && !(q == 2 && open_.tape)) << q;
	return up;
}
float sea_plan(void) { return cost(0); }
float sea_part(int q) { return q == 2 ? vw.preset[2] == BOX_ ? C_BOX : C_TEX : c_part(q, vw.preset[q]); }
#endif
static void budget(void)
{
	int need = 0;
	while (need < 3 && (cost(need) > LIMIT || (need < 2 && (side.soon || side.busy))))
		need++;
	if (need >= vw.lean) {
		vw.lean = (uint8_t)need;
		S.spare = vw.step;
	} else if (cost(vw.lean - 1) > LIMIT - 1.0f)
		S.spare = vw.step;
	else if (vw.step - S.spare >= 32u) {
		vw.lean--;
		S.spare = vw.step;
	}
	vw.cost = cost(vw.lean);
}

/* ---- where the sliders are ---- */
#define COMING (vw.due != NO || sea.to != NO)
static float ahead(float x, float to, float most) { return x < to - most ? x + most : x > to + most ? x - most : to; }
/* F3 there: Doom strums has it up at home and Bouncing down, and either end is home. So what counts is how far it is from the nearer end */
static float folded(float v)
{
	const float in = v < 0.5f ? v : 1.0f - v;
	return 1.0f - in + S.mix * (2.0f * in - 1.0f);
}
/* where the rocker has it: exactly there once it has arrived */
static float mix_to(void) { return vw.stop <= -2 ? 0.0f : vw.stop >= 2 || X8 ? 1.0f : 0.25f * (float)(vw.stop + 2); }
float sea_mix(void) { return S.mix; }
static float log_bpm(int h)
{
	return joined(h) && S.mix != mix_to() ? 5.754888f + 0.704544f * S.mix : LOG_BPM[row_at(h)];
}
static void where(int at_once)
{
	/* a whole throw takes a bar to be heard; on the way into another harbor, the four */
	const float most = at_once ? 1.0f : 20.0f / ((COMING ? 64.0f : 16.0f) * beat_ms());
	float w[4], sw[4], far = 0.0f;
	for (int i = 0; i < 4; i++) {
		const float v = S.v[i] = ahead(S.v[i], vw.v[i], most);
		w[i] = 4.0f * v * (1.0f - v);
		far += w[i];
		sw[i] = swing(S.ph[i]);
	}
#ifdef QD_OPEN
	static const uint32_t TURN[4] = {1827645u, 6607641u, 965161u, 2770946u};    /* 2^32 / (50 x 47, 13, 89, 31 s) */
#else
	static const uint32_t TURN[4] = {3734780u, 2770965u, 2095120u, 1455931u};   /* 2^32 / (50 x 23, 31, 41, 59 s) */
#endif
	float mid = 0.0f;
	for (int i = 0; i < 4; i++) {
		/* the other three bend its speed, as far as they are wild */
		float o = 0.0f;
		for (int j = 0; j < 4; j++)
			if (j != i)
				o += w[j] * sw[j];
		if (far > 0.0f)
			S.ph[i] += (uint32_t)((float)TURN[i] * (1.0f + 0.2f * o));
		vw.x[i] = clamp01(S.v[i] + 0.15f * w[i] * sw[i] * open_stir(i));
		const float m = 4.0f * vw.x[i] * (1.0f - vw.x[i]);
		mid = m > mid ? m : mid;
		const uint8_t bit = (uint8_t)(8 >> i);
		if (vw.x[i] > (at_once ? 0.5f : 0.54f))
			S.up |= bit;
		else if (vw.x[i] < (at_once ? 0.5f : 0.46f))
			S.up &= (uint8_t)~bit;
	}
	vw.near_ = S.up;
	const int two = joined(chr.now);
	S.mix = at_once || !two ? mix_to() : ahead(S.mix, mix_to(), 20.0f * 0.25f / (32.0f * beat_ms()));
	S.fold = at_once ? (float)two : ahead(S.fold, two && !COMING ? 1.0f : 0.0f, 20.0f / (16.0f * beat_ms()));
	if (S.fold > 0.0f)
		vw.x[2] += S.fold * (folded(vw.x[2]) - vw.x[2]);
	open_where(S.v, sw);
	const float a = vw.x[0], b = vw.x[1], c = vw.x[2], d = vw.x[3];
	const float ab[4] = {(1.0f - a) * (1.0f - b), (1.0f - a) * b, a * (1.0f - b), a * b};
	const float cd[4] = {(1.0f - c) * (1.0f - d), (1.0f - c) * d, c * (1.0f - d), c * d};
	float hard = 0.0f, away = 0.0f;
	for (int h = 0; h < QD_HARBORS; h++) {
		S.wt[h] = ab[h >> 2] * cd[h & 3];
		if (h != chr.now && !(two && joined(h))) {
			away += S.wt[h];
			hard += S.wt[h] * HARD[h];
		}
	}
	S.free = at_once ? 1.0f : ahead(S.free, COMING ? 0.0f : 1.0f, 20.0f / (16.0f * beat_ms()));
	sea.hard = S.free * hard;
	sea.soft = S.free * (away - hard);
	sea.remix = S.free * mid * open_.cut;
	vw.hard = sea.hard;
	vw.soft = sea.soft;
	vw.remix = sea.remix;
}
/* sixteenths into the four bars */
static float along(void) { return (float)(vw.step - 1u - S.k0) + (float)(clock_ph >> 8) * (1.0f / 16777216.0f); }
/* log2, near 1 (from a half to 2, within 0.002) */
static float log2_(float x)
{
	const float y = (x - 1.0f) / (x + 1.0f);
	return 2.8853f * y * (1.0f + 0.3650f * y * y);
}
/* the tempo is home's, and goes over to the new harbor's all through the four bars */
static void tempo(int at_once)
{
	if (side.busy) {                        /* (over to one of side.c's two, or back) */
		vw.bpm = side_bpm();
		S.tempo = log_bpm(chr.now);
		return;
	}
	float t = log_bpm(chr.now);
	if (sea.to != NO)
		t = S.t0 + (LOG_BPM[row_at(sea.to)] - S.t0) * clamp01(along() * (1.0f / 64.0f));
	else if (noir.on)
		t += log2_(noir_tempo());
	S.tempo += (t - S.tempo) * (at_once ? 1.0f : 0.04f);
	const float b = exp2_(S.tempo) * drama_push() * chr.lean;
	vw.bpm = b < (float)QD_BPM_LO ? (float)QD_BPM_LO : b > (float)QD_BPM_HI ? (float)QD_BPM_HI : b;
}
/* the level part q has in harbor h with the sliders at x. What home has never goes silent there: it thins, down to
 * a line, a note of the chord */
#define LEAST 0.18f
static float level_in(int q, int h, const float *x)
{
	const int r = row_at(h), has = H[r].inst[q] != NO;
	const int bare = X8 && H[r].inst[0] == NO && H[r].inst[3] == NO;        /* (nothing there but drums, and x8 has none: its own arp and pad) */
	switch (q) {
	case 0: case 1:
		if (bare && q == 0)
			return x[0] > 0.6f ? x[0] : 0.6f;
		return has ? LEAST + (1.0f - LEAST) * x[q] : x[q];
	case 2:
		if (wanted(2) == NO || (open_.tape && sea.to != NO && !has))    /* (a glue, on the way into a harbor without a texture) */
			return 0.0f;
		if (S.held[2] != NO)
			return ramp01(x[2], 0.60f, 0.90f);
		return h == 0 ? DEPTH[0] : has ? DEPTH[h] * (0.35f + 0.65f * ramp01(x[2], 0.30f, 0.90f)) : 0.6f * ramp01(x[2], 0.50f, 0.90f);
	default: {
		const float up = ramp01(joined(h) && x == vw.v ? folded(x[2]) : x[2], 0.04f, 0.30f), least = !has ? 0.0f : FLOOR[r] > 0.0f ? FLOOR[r] : 0.35f;
		return !has && (stop_at(h) <= -2 || bare) && up < 0.8f ? 0.8f : up > least ? up : least;
	}
	}
}
/* a part's level t sixteenths into the four bars: a its own at the start, b what it has in the new harbor. The old
 * instrument goes and the new one comes, the kit in bars one and two, the texture and the pad about the key's
 * bar line in the middle, the arps in bars three and four. One that has no successor goes slowly all the way through */
static float across(int q, float t, float a, float b)
{
	static const uint8_t OUT[QD_QUADS] = {32, 0, 16, 22}, IN[QD_QUADS] = {14, 14, 14, 1};
	const float at = (float)S.when[q];
	if (b < 0.02f)
		return a * (1.0f - ramp01(t, 0.0f, 56.0f));
	if ((S.same >> q) & 1)
		return a + (b - a) * ramp01(t, 0.0f, 64.0f);
	return t < at + 1.0f ? a * (1.0f - ramp01(t, (float)OUT[q], at)) : b * ramp01(t, at + 1.0f, at + 1.0f + (float)IN[q]);
}
#ifdef QD_OPEN
/* on the way between two harbors: what the part has in the harbor it is from, with the sliders there, and as much of it as open.c says */
static float level_open(int q)
{
	const int h = sea.at[q];
	if (S.held[q] != NO)
		return level_in(q, chr.now, vw.x);
	if (q == 2 && open_.tape)
		return open_.ice ? ICE_F : 0.30f + 0.55f * open_.much;
	if (at_(h)->inst[q] == NO && !(q == 3 && stop_at(h) <= -2))
		return 0.0f;
	const float x[4] = {h & 8 ? 1.0f : 0.0f, h & 4 ? 1.0f : 0.0f, joined(h) ? 1.0f - S.mix : h & 2 ? 1.0f : 0.0f, h & 1 ? 1.0f : 0.0f};
	return level_in(q, h, x) * open_part(q);
}
#endif
/* each part's fader from the four */
static void faders(void)
{
	const float grow = noir.on ? 1.0f : drama_grow(), quick = 20.0f / (6.0f * beat_ms());
	const float t = sea.to != NO ? along() : 0.0f;
	for (int q = 0; q < QD_QUADS; q++) {
		if (sea.to != NO)
			S.lv[q] = ahead(S.lv[q], across(q, t, S.from[q], level_in(q, sea.to, vw.v)), quick);
#ifdef QD_OPEN
		else if (open_.on && vw.due == NO && !S.fresh && !noir.on) {
			const float to = level_open(q);         /* (what has no successor goes over two bars) */
			S.lv[q] = ahead(S.lv[q], to, q == 2 && open_.ice ? 0.05f : to > 0.0f ? quick : 20.0f / (28.0f * beat_ms()));
		}
#endif
		else if (vw.due == NO || S.fresh)       /* (all four at another harbor: as it was, until the bar line) */
			S.lv[q] = S.fresh ? level_in(q, chr.now, vw.x) : noir.on ? noir_level(q, S.lv[q], level_in(q, POP_, vw.x)) :
				ahead(S.lv[q], level_in(q, chr.now, vw.x), quick);
		/* (a more percussive remix plays more notes: they come down, to stay as loud) */
		fader[q] = S.lv[q] * grow * (q ? 1.0f : 1.0f - 0.35f * sea.hard) * side.a;
	}
	if (!open_.ice && ((vw.lean >= 1 && vw.preset[2] != BOX_) || sea.punch))        /* (a punch-in all but mutes the texture: it sits out) */
		fader[2] = 0.0f;
	for (int q = 0; q < QD_QUADS; q++)
		if (fs[q] > 0.03f || fader[q] > 0.03f)
			S.still[q] = 0;
		else if (S.still[q] < 100)
			S.still[q]++;
}

/* ---- into another harbor ---- */
/* the harbor all four sliders are at, within 3 %, or the one a glide is taking them to. -1: at sea. (The drift is
 * left out of this, and is nothing there) */
static int corner(void)
{
	float v[4];
	int h = 0;
	panel_aim(v);
	for (int i = 0; i < 4; i++) {
		if (v[i] >= 0.97f)
			h |= 8 >> i;
		else if (v[i] > 0.03f)
			return -1;
	}
	return h;
}
int sea_corner(void) { return corner(); }
/* the same, but that the harbor that is two is one: from its one place to its other is no way at all */
static int there(void)
{
	const int h = corner();
	if (h < 0 || !joined(h))
		return h;
	if (sea.to != NO)
		return joined(sea.to) ? sea.to : joined(S.old) ? S.old : h;
	if (joined(chr.now) && h != chr.now) {          /* (from one of its two places to the other) */
		for (int q = 0; q < QD_QUADS; q++)
			sea.at[q] = (uint8_t)h;
		vw.chr = vw.harbor = chr.now = (uint8_t)h;
	}
	return h;
}
/* when each part changes hands */
static void hands_at(void)
{
	static const uint8_t AT[QD_QUADS] = {47, 15, 31, 31};
	S.same = 0;
	for (int q = 0; q < QD_QUADS; q++) {
		const int p = S.held[q] != NO ? S.held[q] : at_(sea.to)->inst[q];
		S.when[q] = p == NO ? 64 : S.from[q] < 0.02f && q == 0 ? 31 : AT[q];
		S.same |= (uint8_t)((p == vw.preset[q] && S.from[q] >= 0.02f) << q);
	}
}
static void arrive(uint32_t k)
{
	sea.to = vw.to = vw.due;
	vw.due = NO;
	S.old = chr.now;
	S.t0 = noir.on ? S.tempo : log_bpm(S.old);
	S.k0 = k;
	S.turned = 0;
	for (int q = 0; q < QD_QUADS; q++)
		S.from[q] = S.lv[q];
	hands_at();
}
static void entered(void)
{
	const int h = there(), mix = vw.path == QP_MIX;        /* (a harbor a mix has touched counts, though it is off again) */
	if (sea.to == NO) {
		if (h >= 0)
			vw.due = h == chr.now ? NO : (uint8_t)h;
		else if (!mix)
			vw.due = NO;
	} else if (!S.turned && vw.step - 1u - S.k0 < 15u && !mix) {    /* in the first bar it can be taken back */
		if (h < 0 || h == S.old)
			sea.to = vw.to = NO;
		else if (h != sea.to) {
			sea.to = vw.to = (uint8_t)h;
			hands_at();
		}
	} else if (h >= 0)                      /* and after it, the next one waits for the end */
		vw.due = h == sea.to ? NO : (uint8_t)h;
	else if (!mix)
		vw.due = NO;
	vw.turn = (uint8_t)(sea.to == NO ? 0 : 1u + (vw.step - 1u - S.k0) / 16u);
}
void sea_where(void)
{
	if (!S.fresh)
		where(0);
}
void sea_tick(void)
{
	if (S.fresh)
		return;
	if (!side.busy)
		entered();
	side_tick_a();
	tempo(0);
	faders();
	noir_tick(sea.to != NO ? along() : side.busy ? (float)side.t : 0.0f);
	budget();
	char_tick();
}

/* ---- the chords' own clock ---- */
static uint32_t chord_len(void)
{
	const chord_def *c = &PROG(vw.prog)[vw.chord];
	const int n = c->bars ? c->bars : at_(vw.harbor)->bars, stop = stop_at(vw.harbor), slow = stop <= -3 ? 2 : stop == -2 ? 1 : 0;
	sea.mid = vw.prog == ROOM ? (uint32_t)drawn_steps(c, 1) << slow : 0;
	return (uint32_t)(vw.prog == ROOM ? drawn_steps(c, 0) : n * 16) << slow;
}
/* Off-world has two progressions and takes them in turn, one a visit */
static int prog_of(int h) { const int p = at_(h)->prog; return p == RAIN && (S.visits & 1) ? PINES : p; }
static void chord(uint32_t k, int n)
{
	vw.chord = (uint8_t)(n % CHORDS_IN(vw.prog));
	sea.from = k;
	sea.next = k + chord_len();
}
static void take_key(int h, uint32_t k)
{
	S.visits += H[vw.harbor].prog == RAIN && h != vw.harbor;
	vw.harbor = (uint8_t)h;
	vw.key = S.root = at_(h)->key;
	vw.prog = S.base = (uint8_t)prog_of(h);
	S.shift = 0;
	S.was.up = 0;
	S.was.prog = NO;
	chord(k, 0);
	notes_now();
}
/* slow, a chord lasts two or four times as long: the rocker has moved */
void sea_long(void)
{
	const uint32_t k = vw.step - 1u;
	sea.next = sea.from + chord_len();
	if (sea.next <= k)
		sea.next = (k / 16u + 1u) * 16u;
}
void sea_back(int key, uint32_t k)
{
	vw.key = (uint8_t)key;
	vw.prog = (uint8_t)prog_of(vw.harbor);
	S.home.up = S.was.up = 0;
	S.home.prog = S.was.prog = NO;
	chord(k, 2);
	drama_restart();
	notes_now();
}
int sea_plain(void) { return !S.shift && S.home.prog == NO && S.was.prog == NO && !drama_waits(); }
float sea_level(int q, int h) { return level_in(q, h, vw.x); }
int sea_home(int up, int prog)
{
	S.home.up = (uint8_t)up;
	S.home.prog = prog < 0 ? NO : (uint8_t)prog;
	return S.home.prog != S.was.prog;
}
#ifdef QD_OPEN
uint32_t *sea_waves(void) { return S.ph; }
void sea_key(int key, int prog)
{
	if (key != vw.key || prog != vw.prog)
		sea_home((key + 12 - vw.key + S.was.up) % 12, prog == S.base ? -1 : prog);
}
#endif
/* and for the harbor that is two, those the rocker's stop has */
void sea_stop(void)
{
	const qd_harbor *r = at_(vw.harbor);
	if (r->prog == S.base)
		sea_home(0, -1);
	else
		sea_home((r->key + 12 - S.root) % 12, r->prog);
}
/* the key and the chords from the next bar line on */
static int next_key(int *prog)
{
	*prog = S.home.prog == S.was.prog ? vw.prog : S.home.prog == NO ? S.base : S.home.prog;
	return (vw.key + S.shift + 12 - S.was.up + S.home.up) % 12;
}
const chord_def *sea_ahead(uint32_t k, uint32_t *left, int *key)
{
	const uint32_t bar = 16u - k % 16u, end = sea.next - k;
	int prog;
	*key = next_key(&prog);
	*left = S.shift || S.home.prog != S.was.prog ? bar : end;
	if (end < bar) {                        /* (Room tone's, between the bar lines) */
		*left = end;
		*key = vw.key;
		prog = vw.prog;
	}
	if (sea.to != NO && !S.turned && S.k0 + 32u - k <= *left) {
		*left = S.k0 + 32u - k;
		*key = at_(sea.to)->key;
		return PROG(prog_of(sea.to));
	}
	if (sea.to == NO && noir_ends(key)) {
		*left = bar;
		return &PROG(prog_of(vw.harbor))[2];
	}
	return &PROG(prog)[(vw.chord + (*left == end)) % CHORDS_IN(prog)];
}
void sea_fifth(int up) { S.shift = (uint8_t)((S.shift + up) % 12); }
/* sixteenth k of the way into another harbor. (A drop can jump some of them) */
static void crossing(uint32_t k)
{
	const uint32_t t = k - S.k0;
	for (int q = 0; q < QD_QUADS; q++)
		if (sea.at[q] != sea.to && t >= S.when[q]) {
			sea.at[q] = sea.to;
#ifdef QD_OPEN
			if (q == 2)
				open_.tape = 0;
#endif
			const int p = wanted(q);
			if (p != NO && swap_to(q, p))
				vw.swaps++;
			paces_now();
		}
	noir_leave(t);
	if (t >= 32u && !S.turned) {            /* the middle: its key, chords, envelopes and echo */
		S.turned = 1;
		vw.chr = chr.now = sea.to;
		take_key(sea.to, k);
		drama_restart();
		vw.entries++;
	}
	if (t >= 64u) {
		sea.to = vw.to = NO;
		vw.changes++;
	}
}
void sea_step(uint32_t k)
{
	const uint32_t s = k % 16u;
	side_a(k);
	if (s == 0u) {
		vw.arc = (uint8_t)((vw.arc + (k != 0u)) % 8u);
		char_bar();
		if (drama_lands()) {
			vw.arc = 0;
			vw.chord = (uint8_t)(vw.prog == ROOM ? vw.chord / 6 * 6 + 5 : CHORDS_IN(vw.prog) - 1);     /* (Room tone goes on to its next phrase) */
			sea.next = k;
		}
	}
	if (sea.to != NO)
		crossing(k);
	if (s == 0u) {
		if (sea.to == NO && vw.due != NO && !chr.glue && !side.busy && !side_over(vw.due)) {   /* (side.c's come in its own way) */
			arrive(k);
			crossing(k);
		}
		if (noir.on)
			sea.next = k + 256u;            /* (its chords are noir.c's; a fifth waits for City pop) */
		else if (k >= sea.next) {
			chord(k, vw.chord + 1);
			notes_now();
		}
		if (!noir.on && (S.shift || S.home.prog != S.was.prog)) {
			int prog;
			vw.key = (uint8_t)next_key(&prog);
			vw.prog = (uint8_t)prog;
			S.shift = 0;
			S.was = S.home;
			if (joined(vw.harbor))
				sea_long();             /* (a chord of the one lasts longer than the other's) */
			notes_now();
		}
	}
	else if (vw.prog == ROOM && k >= sea.next && !noir.on) {        /* (its chords keep times of their own) */
		chord(k, vw.chord + 1);
		notes_now();
	}
	open_step(k);
	if (s == 15u && sea.to == NO && !side.busy)
		swap_one(1);
	else if (s % 4u == 2u && !side.busy)
		swap_one(0);
	time_step(k);
	noir_step(k);
	drama_step(k);
}

/* ---- the coupling: every slider on every part, on top of the presets' own ---- */
static void add(float *x, float y) { *x = clamp01(*x + y); }
#ifdef QD_OPEN                            /* (these too go with the sliders) */
#define OFF_TAIL 0.25f * S.wt[2]
#define HAMMERS vw.frozen ? 0.0f : (S.wt[0] + S.wt[1] + S.wt[3]) * (0.35f + 0.65f * d) * side.a;
#else
#define OFF_TAIL (chr.now == 2 ? 0.25f : 0.0f)
#define HAMMERS chr.now > 3 || chr.now == 2 || vw.frozen ? 0.0f : (1.0f - a) * (1.0f - b) * (0.35f + 0.65f * d) * side.a;
#endif
void sea_patch(void)
{
	if (S.fresh)
		return;
	const float a = vw.x[0], b = vw.x[1], c = vw.x[2], d = vw.x[3];
	add(&pt.ch[0][CP_LENGTH], 0.30f * c * (1.0f - 0.5f * b) - 0.10f * a);
	const float up = 0.6f * (drama_grow() - 1.0f) + (vw.build ? 0.2f : 0.0f);       /* the arc: darker at its start */
	add(&pt.ch[0][CP_TONE], 0.10f * d - 0.20f * c + up);
	add(&pt.ch[3][CP_TONE], up);
	sea.leap = stop_at(chr.now) > 0 ? 0.0f : 0.25f * d;
	sea.kit_len = 0.35f * c - 0.25f * a;
	sea.kit_tone = -0.30f * c;
	if (pt.voice[1] == GV_KIT)                  /* (its hits carry their own) */
		pt.ch[1][CP_LENGTH] = pt.ch[1][CP_TONE] = 0.5f;
	else {
		add(&pt.ch[1][CP_LENGTH], sea.kit_len);
		add(&pt.ch[1][CP_TONE], sea.kit_tone);
	}
	/* a part on its own comes forward: a quarter louder */
	for (int q = 0; q < 2; q++) {
		const float o = fs[1 - q] > fs[3] ? fs[1 - q] : fs[3];
		if (pt.ch[q][CP_LEVEL] > 0.0f)
			pt.ch[q][CP_LEVEL] = clamp01((q ? PERC : ARP)[vw.preset[q]].level * (1.25f - 0.25f * o));
	}
	pt.ch[1][CP_VERB] = clamp01(PERC[vw.preset[1]].verb + 0.30f * c);
	pt.g[GP_REVERB] = 0.30f + 0.20f * c + 0.20f * d + OFF_TAIL;        /* (Off-world: a longer tail) */
	pt.g[GP_DELAY] = 0.35f + 0.15f * b + 0.25f * d;
	sea.hammer = HAMMERS        /* (three harbors have one) */
	const float p = 0.6f * b * d;
	gl_world(GW_PUMP, p > 0.02f && !beyond_ducks() ? p : 0.0f);
	char_patch();
	open_patch();
	guest_patch();
	noir_patch();
}

/* ---- the start ---- */
void sea_seed(uint32_t seed)
{
	S.rng = seed ^ 0x9E3779B9u;
}
void sea_init(uint32_t seed)
{
	static const struct sea_ Z;
	sea = Z;
	sea_seed(seed);
	drama_init(seed);
	char_init();
	time_init(seed);
	noir_init();
	open_init();
	for (int i = 0; i < 4; i++) {
		dice();
		S.ph[i] = S.rng;
	}
	for (int q = 0; q < QD_QUADS; q++) {
		S.held[q] = NO;
		S.still[q] = 100;
	}
	S.shift = S.visits = 0;
	S.root = S.base = 0;
	S.mix = S.fold = 0.0f;
	S.home.up = S.was.up = 0;
	S.home.prog = S.was.prog = NO;
	S.fresh = 1;
	S.spare = 0;
	S.turned = 0;
	S.free = 1.0f;
	sea.to = vw.to = vw.due = QD_NONE;
	vw.turn = 0;
	vw.lean = vw.entries = vw.swaps = 0;
	gl_world(GW_PUMP, 0.0f);
}
int sea_begin(void)
{
	if (!S.fresh)
		return 0;
	panel_start();
	where(1);
	chr.now = S.up;
	for (int q = 0; q < QD_QUADS; q++)
		sea.at[q] = S.up;
	where(1);                               /* (again, seen from home) */
	tempo(1);
	char_start(S.up);
	take_key(S.up, vw.step);
	for (int q = 0; q < QD_QUADS; q++) {
		const int p = wanted(q);
		if (p != NO)
			swap_to(q, p);
	}
	deal_all();
	lens_now();
	faders();
	S.fresh = 0;
	budget();
	return 1;
}
/* back from one of side.c's two: as at the start, but that the clock and the hands go on, and that it fades in (side.a) */
void sea_land(int h, uint32_t k)
{
	where(1);
	drama_init(vw.seed);
	time_init(vw.seed + (uint32_t)vw.stop_to);
	S.home.up = S.was.up = 0;
	S.home.prog = S.was.prog = NO;
	sea.to = vw.to = vw.due = NO;
	S.free = 1.0f;
	S.spare = k;
	for (int q = 0; q < QD_QUADS; q++)
		sea.at[q] = (uint8_t)h;
	char_start(h);
	if (joined(h))
		where(1);                       /* (again, as at the start) */
	take_key(h, k);
	vw.entries++;
	parts_from(k);
	deal_all();
	deal_later(1);                          /* (it is silent for another 45 ms) */
	for (int q = 0; q < QD_QUADS; q++) {
		const int p = wanted(q);
		if (p == NO || !swap_to(q, p))
			part_again(q);
		fs[q] = fader[q] = 0.0f;
		S.lv[q] = level_in(q, h, vw.x);
	}
	deal_later(0);
	lens_now();
	paces_now();
	budget();
}
void sea_hold(int q, int p)
{
	S.held[q] = p < 0 ? NO : (uint8_t)(p % qd_presets(q));
}

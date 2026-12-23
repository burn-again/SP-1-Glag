/* SPDX-License-Identifier: MIT
 * The harbors and the sea between them (HARBORS.md). Four sliders, a b c d, each 0 to 1. All four at an
 * end is a harbor: it sets the key, the scale and the chords, and they stay until another harbor is
 * entered. Everywhere every slider pushes every part, a place in the middle keeps moving by itself,
 * and each part plays the instrument of the nearest harbor. */
#include "qd_core.h"

/* the parts' presets, as their files number them */
enum { LOOPS_, PAIR_, BALLS_, STRUMS_ };
enum { RATCHETS_, TISSUE_, GONGS_, CLICKS_, TURNING_ };
enum { GRAINS_, HAZE_, RAIN_, FROZEN_ };
enum { DRONE_, SUPER_, STRINGS_, PADV_, STABS_, COMP_ };
enum { AEOLIAN, IONIAN, VAMP, HARMONIC, PHRYGIAN, LYDIAN, DOOM, DUB, DARKDUB, BERLIN, ROYAL, FALL };
#define NO QD_NONE

static const qd_harbor H[QD_HARBORS] = {
	/* name, scale, key, chords, BPM, bars a chord, {arp, kit, texture, pad} */
	{"Room tone", "Dorian", 2, VAMP, 60, 4, {NO, NO, RAIN_, DRONE_}},
	{"Hammer room", "Phrygian", 4, PHRYGIAN, 52, 2, {NO, NO, NO, DRONE_}},
	{"Lush synths", "Lydian", 0, LYDIAN, 60, 2, {NO, NO, HAZE_, SUPER_}},
	{"Doom", "Aeolian", 4, DOOM, 48, 2, {NO, NO, FROZEN_, SUPER_}},
	{"Rotating kit", "Dorian", 7, VAMP, 92, 4, {NO, TURNING_, NO, NO}},
	{"Cut-up kit", "Phrygian", 2, PHRYGIAN, 96, 4, {NO, RATCHETS_, NO, NO}},
	{"Dub", "minor pentatonic", 9, DUB, 74, 2, {NO, TURNING_, HAZE_, STABS_}},
	{"Heavy dub", "Aeolian", 2, DARKDUB, 70, 2, {NO, TURNING_, HAZE_, STRINGS_}},
	{"Clashing loops", "Dorian", 9, VAMP, 96, 4, {LOOPS_, NO, NO, NO}},
	{"Bouncing, with stops", "harmonic minor", 4, HARMONIC, 88, 4, {BALLS_, NO, NO, DRONE_}},
	{"Lush arps", "Ionian", 2, IONIAN, 76, 4, {PAIR_, NO, FROZEN_, STRINGS_}},
	{"Doom strums", "Aeolian", 11, DOOM, 54, 2, {STRUMS_, NO, NO, STRINGS_}},
	{"Two players and kit", "Aeolian", 4, BERLIN, 96, 4, {PAIR_, TURNING_, NO, NO}},
	{"Parts taking turns", "Aeolian", 9, AEOLIAN, 104, 4, {LOOPS_, TURNING_, NO, PADV_}},
	{"City pop", "Ionian", 7, ROYAL, 108, 2, {LOOPS_, TURNING_, NO, COMP_}},
	{"Everything", "Ionian", 0, FALL, 100, 2, {PAIR_, TURNING_, GRAINS_, PADV_}},
};
const qd_harbor *qd_harbor_at(int h) { return &H[h & 15]; }
static const float LOG_BPM[QD_HARBORS] = {      /* log2 of each tempo */
	5.906891f, 5.700440f, 5.906891f, 5.584963f, 6.523562f, 6.584963f, 6.209453f, 6.129283f,
	6.584963f, 6.459432f, 6.247928f, 5.754888f, 6.584963f, 6.700440f, 6.754888f, 6.643856f};
/* the pad's level with F3 down, for the harbors that have one there; how far the texture's own fader
 * goes: past a half its presets leave the original behind, which not every harbor wants */
static const float FLOOR[QD_HARBORS] = {0.75f, 0.85f, 0, 0, 0, 0, 0, 0, 0, 0.6f, 0, 0, 0, 0.8f, 0, 0};
static const float DEPTH[QD_HARBORS] = {0.35f, 0, 0.75f, 0.60f, 0, 0, 0.80f, 0.95f, 0, 0, 0.75f, 0, 0, 0, 0, 1.0f};

/* ---- the CPU, in points: 1 % of the 64 MHz, on the model (host/measure.sh). The sum of what is
 * about to play stays under LIMIT; it comes from this table and never from the live load, so that
 * the page and the SP-1 choose alike ---- */
#ifndef LIMIT                             /* (measure.sh finds the table's figures with it out of the way) */
#define LIMIT 57.5f
#endif
#define SPACE 33.0f
#define C_GUEST 7.0f                    /* a slow visitor's voice, or room for it; Doom's bass is more */
#define C_FAST 4.0f                     /* x2 and x4: more notes */
static const float C_ARP[4] = {8.4f, 6.7f, 10.2f, 12.0f}, C_KIT[5] = {8.7f, 6.5f, 7.0f, 4.4f, 8.6f}, C_TEX = 5.0f;
static const float C_PAD[6] = {5.4f, 15.6f, 10.9f, 7.5f, 4.5f, 5.2f}, C_PAD2[6] = {5.4f, 10.4f, 7.3f, 5.0f, 3.5f, 5.2f};      /* all its notes; two */

struct sea_ sea;
static struct {
	uint32_t ph[4], rng;            /* the drift's waves; the dice for small things */
	float w[4], wt[QD_HARBORS];     /* each slider's wildness; each harbor's weight */
	float tempo;                    /* log2 of it, smoothed */
	uint8_t shift;                  /* semitones the key goes up at the next bar line */
	struct { uint8_t up, prog; } home, was; /* City pop's other homes: the one wanted, and the one that is on */
	uint32_t spare;                 /* the step since which there has been room to bring something back */
	uint8_t fresh, up;              /* up: which sliders count as up, for the instruments */
	uint8_t held[QD_QUADS];         /* the page's choice for a part, or NO */
	uint8_t still[QD_QUADS];        /* ticks a part has been silent, to 100: two seconds */
	float depth;                    /* how far the texture playing goes */
	float tex;                      /* its fader, whether there is room for it or not */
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
/* the preset a part should play: the nearest harbor's. Where that one leaves the part out but its slider
 * is on the way up, that of the harbor with the slider up */
static int wanted(int q)
{
	static const uint8_t OWN[QD_QUADS] = {8, 4, 0, 2};
	const int at = chr.glue ? chr.to : chr.now;     /* (the instruments are part of the character) */
	int p = H[at].inst[q];
	if (S.held[q] != NO)
		return S.held[q];
	if (q == 3 && vw.stop <= -2) {          /* slow, something always holds */
		if (p == NO)
			return DRONE_;
		if (p == COMP_ && vw.stop == -3)
			return PADV_;
	}
	if (p == NO)
		p = H[at | OWN[q]].inst[q];
	if (q == 3 && vw.lean >= 3 && (p == SUPER_ || p == STRINGS_))
		p = PADV_;
	return p;
}
int sea_wanted(int q) { return wanted(q); }
float sea_there(void) { return S.wt[S.up]; }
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
static float cost(int lean)
{
	/* (the dropouts, where they are thick, take a third off the arps and the kit) */
	const float gaps = 1.0f - 0.35f * ramp01(vw.x[1] * (0.5f + 0.5f * vw.x[3]), 0.45f, 1.0f);
	float c = SPACE;
	const float arps = C_ARP[vw.preset[0]] * ramp01(vw.x[0], 0.04f, 0.30f) * gaps, kit = C_KIT[vw.preset[1]] * ramp01(vw.x[1], 0.04f, 0.30f) * gaps;
	if (vw.stop <= -2)                      /* slow: hardly any notes, but room is kept for the visitor */
		c += (chr.now == 3 ? 10.0f : C_GUEST) + (vw.stop == -2 ? 0.5f * arps + 0.3f * kit : 0.0f);
	else
		c += arps + kit + (vw.stop >= 1 ? (vw.preset[0] == LOOPS_ ? 0.5f : 1.0f) * C_FAST * ramp01(arps + kit, 0.0f, 6.0f) : 0.0f);
	if (lean < 1 && S.tex > 0.02f)
		c += C_TEX;
	if (sea.punch)                          /* (the reverb frozen: the pad has let go for it) */
		c += sea.punch == 4 ? 4.1f : 0.7f;
	if (!sea.hold_pad && (fader[3] > 0.02f || fs[3] > 0.02f)) {
		const int p = vw.preset[3];
		c += lean >= 3 && (p == SUPER_ || p == STRINGS_) ? C_PAD2[PADV_] : lean >= 2 ? C_PAD2[p] : C_PAD[p];
	}
	if (vw.x[1] * vw.x[3] > 0.034f)
		c += 0.7f;                      /* the pump */
	return c + (sea.hammer > 0.05f ? 0.8f : 0.0f);
}
static void budget(void)
{
	int need = 0;
	while (need < 3 && cost(need) > LIMIT)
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
static void where(int at_once)
{
	float far = 0.0f;
	for (int i = 0; i < 4; i++) {
		const float v = vw.v[i];
		S.w[i] = 4.0f * v * (1.0f - v);
		far += S.w[i];
	}
	static const uint32_t TURN[4] = {3734780u, 2770965u, 2095120u, 1455931u};   /* 2^32 / (50 x 23, 31, 41, 59 s) */
	float sw[4];
	for (int i = 0; i < 4; i++)
		sw[i] = swing(S.ph[i]);
	for (int i = 0; i < 4; i++) {
		/* the other three bend its speed, as far as they are wild */
		float o = 0.0f;
		for (int j = 0; j < 4; j++)
			if (j != i)
				o += S.w[j] * sw[j];
		if (far > 0.0f)
			S.ph[i] += (uint32_t)((float)TURN[i] * (1.0f + 0.2f * o));
		vw.x[i] = clamp01(vw.v[i] + 0.15f * S.w[i] * sw[i]);
		const uint8_t bit = (uint8_t)(8 >> i);
		if (vw.x[i] > (at_once ? 0.5f : 0.54f))
			S.up |= bit;
		else if (vw.x[i] < (at_once ? 0.5f : 0.46f))
			S.up &= (uint8_t)~bit;
	}
	vw.near_ = S.up;
	const float a = vw.x[0], b = vw.x[1], c = vw.x[2], d = vw.x[3];
	const float ab[4] = {(1.0f - a) * (1.0f - b), (1.0f - a) * b, a * (1.0f - b), a * b};
	const float cd[4] = {(1.0f - c) * (1.0f - d), (1.0f - c) * d, c * (1.0f - d), c * d};
	for (int h = 0; h < QD_HARBORS; h++)
		S.wt[h] = ab[h >> 2] * cd[h & 3];
}
static void tempo(int at_once)
{
	float t = 0.0f;
	for (int h = 0; h < QD_HARBORS; h++)
		t += S.wt[h] * LOG_BPM[h];
	S.tempo += (t - S.tempo) * (at_once ? 1.0f : 0.02f);
	const float b = exp2_(S.tempo) * drama_push() * chr.lean;
	vw.bpm = b < (float)QD_BPM_LO ? (float)QD_BPM_LO : b > (float)QD_BPM_HI ? (float)QD_BPM_HI : b;
}
/* each part's fader from the four */
static void faders(void)
{
	const float *x = vw.x;
	const float grow = drama_grow();
	fader[0] = x[0] * grow;
	fader[1] = x[1] * grow;
	/* the texture: only the nearest harbor's own, and Room tone's rain, which plays with F3 down */
	const int tex = wanted(2), at = chr.glue ? chr.to : chr.now;
	if (tex == vw.preset[2])
		S.depth = S.held[2] == NO ? DEPTH[at] : 1.0f;
	const float t = tex == NO ? 0.0f : at == 0 ? DEPTH[0] * ramp01(S.wt[0], 0.35f, 0.90f) : S.depth * ramp01(x[2], 0.60f, 0.90f);
	S.tex = t;
	fader[2] = vw.lean >= 1 || sea.punch ? 0.0f : t * grow; /* (a punch-in all but mutes it: it sits out) */
	float pad = 0.0f;
	for (int h = 0; h < QD_HARBORS; h++)
		pad += S.wt[h] * FLOOR[h];
	if (vw.stop <= -2 && H[at].inst[3] == NO)
		pad = 0.8f;
	const float up = ramp01(x[2], 0.04f, 0.30f);
	fader[3] = (pad > up ? pad : up) * grow;
	for (int q = 0; q < QD_QUADS; q++)
		if (fs[q] > 0.03f || fader[q] > 0.03f)
			S.still[q] = 0;
		else if (S.still[q] < 100)
			S.still[q]++;
}
/* a harbor is entered: all four virtual sliders within 3 % of its ends. Its key waits for the bar line.
 * (The drift is left out of this, and is nothing there) */
static void entered(void)
{
	int h = 0;
	for (int i = 0; i < 4; i++) {
		if (vw.v[i] >= 0.97f)
			h |= 8 >> i;
		else if (vw.v[i] > 0.03f)
			return;
	}
	vw.due = h == vw.harbor ? QD_NONE : (uint8_t)h;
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
	entered();
	tempo(0);
	faders();
	budget();
	char_tick();
}

/* ---- the chords' own clock ---- */
static uint32_t chord_len(void) { return (uint32_t)H[vw.harbor].bars * 16u << (vw.stop <= -3 ? 2 : vw.stop == -2 ? 1 : 0); }
static void chord(uint32_t k, int n)
{
	vw.chord = (uint8_t)(n & 3);
	sea.from = k;
	sea.next = k + chord_len();
}
static void take_key(int h, uint32_t k)
{
	vw.harbor = (uint8_t)h;
	vw.key = H[h].key;
	vw.prog = H[h].prog;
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
int sea_home(int up, int prog)
{
	S.home.up = (uint8_t)up;
	S.home.prog = prog < 0 ? NO : (uint8_t)prog;
	return S.home.prog != S.was.prog;
}
/* the key and the chords from the next bar line on */
static int next_key(int *prog)
{
	*prog = S.home.prog == S.was.prog ? vw.prog : S.home.prog == NO ? H[vw.harbor].prog : S.home.prog;
	return (vw.key + S.shift + 12 - S.was.up + S.home.up) % 12;
}
const chord_def *sea_ahead(uint32_t k, uint32_t *left, int *key)
{
	const uint32_t bar = 16u - k % 16u, end = sea.next - k;
	if (vw.due != QD_NONE) {
		*left = drama_wait(k);
		*key = H[vw.due].key;
		return &PROG[H[vw.due].prog][0];
	}
	int prog;
	*key = next_key(&prog);
	*left = S.shift || S.home.prog != S.was.prog ? bar : end;
	return &PROG[prog][(vw.chord + (*left == end)) & 3];
}
void sea_fifth(int up) { S.shift = (uint8_t)((S.shift + up) % 12); }
void sea_step(uint32_t k)
{
	const uint32_t s = k % 16u;
	int landed = 0;
	if (s == 0u) {
		const int now = k == 0u || drama_wait(k - 1u) == 1u;
		vw.arc = (uint8_t)((vw.arc + (k != 0u)) % 8u);
		landed = char_bar(k);
		if (landed)
			drama_restart();
		if (drama_lands()) {
			vw.arc = 0;
			vw.chord = 3;
			sea.next = k;
		}
		if (vw.due != QD_NONE && (landed || (now && !chr.glue))) {
			take_key(vw.due, k);
			drama_restart();
			vw.due = QD_NONE;
			vw.entries++;
		} else if (k >= sea.next) {
			chord(k, vw.chord + 1);
			notes_now();
		}
		if (S.shift || S.home.prog != S.was.prog) {
			int prog;
			vw.key = (uint8_t)next_key(&prog);
			vw.prog = (uint8_t)prog;
			S.shift = 0;
			S.was = S.home;
			notes_now();
		}
	}
	/* under a glue the instruments change with the rest, in its last beat, one a sixteenth; they are silent then */
	if (chr.glue && chr.to != chr.now) {
		const int q = (int)s - 12;
		for (int i = 0; i < QD_QUADS && s == 12u; i++)
			if (wanted(i) != NO && wanted(i) != vw.preset[i])
				chr.swap |= (uint8_t)(1u << i);
		if (q >= 0 && (chr.swap >> q) & 1)
			swap_to(q, wanted(q));
	} else if (s == 15u)
		swap_one(1);
	else if (s % 4u == 2u)
		swap_one(0);
	time_step(k);
	drama_step(k, vw.due != QD_NONE ? drama_wait(k) : 99u, landed);
}

/* ---- the coupling: every slider on every part, on top of the presets' own ---- */
static void add(float *x, float y) { *x = clamp01(*x + y); }
void sea_patch(void)
{
	if (S.fresh)
		return;
	const float a = vw.x[0], b = vw.x[1], c = vw.x[2], d = vw.x[3];
	add(&pt.ch[0][CP_LENGTH], 0.30f * c * (1.0f - 0.5f * b) - 0.10f * a);
	const float up = 0.6f * (drama_grow() - 1.0f) + (vw.build ? 0.2f : 0.0f);       /* the arc: darker at its start */
	add(&pt.ch[0][CP_TONE], 0.10f * d - 0.20f * c + up);
	add(&pt.ch[3][CP_TONE], up);
	sea.leap = vw.stop > 0 ? 0.0f : 0.25f * d;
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
	pt.g[GP_REVERB] = 0.30f + 0.20f * c + 0.20f * d;
	pt.g[GP_DELAY] = 0.35f + 0.15f * b + 0.25f * d;
	sea.hammer = (1.0f - a) * (1.0f - b) * (0.35f + 0.65f * d);
	const float p = 0.6f * b * d;
	gl_world(GW_PUMP, p > 0.02f ? p : 0.0f);
	char_patch();
	guest_patch();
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
	for (int i = 0; i < 4; i++) {
		dice();
		S.ph[i] = S.rng;
	}
	for (int q = 0; q < QD_QUADS; q++) {
		S.held[q] = NO;
		S.still[q] = 100;
	}
	S.shift = 0;
	S.home.up = S.was.up = 0;
	S.home.prog = S.was.prog = NO;
	S.fresh = 1;
	S.spare = 0;
	vw.due = QD_NONE;
	vw.lean = vw.entries = vw.swaps = 0;
	gl_world(GW_PUMP, 0.0f);
}
int sea_begin(void)
{
	if (!S.fresh)
		return 0;
	S.fresh = 0;
	panel_start();
	where(1);
	tempo(1);
	char_start(S.up);
	take_key(S.up, vw.step);
	for (int q = 0; q < QD_QUADS; q++) {
		const int p = wanted(q);
		if (p != NO)
			swap_to(q, p);
	}
	lens_now();
	faders();
	budget();
	return 1;
}
void sea_hold(int q, int p)
{
	S.held[q] = p < 0 ? NO : (uint8_t)(p % qd_presets(q));
}

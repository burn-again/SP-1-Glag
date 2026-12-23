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
#define LIMIT 57.5f
#define SPACE 32.0f
static const float C_ARP[4] = {8.7f, 6.4f, 9.9f, 11.6f}, C_KIT[5] = {6.8f, 5.9f, 5.9f, 3.5f, 7.6f}, C_TEX = 5.0f;

struct sea_ sea;
static struct {
	uint32_t ph[4], rng;            /* the drift's waves; the dice for small things */
	float w[4], wt[QD_HARBORS];     /* each slider's wildness; each harbor's weight */
	float tempo, bend, fade;        /* log2 of the tempo, smoothed; the rocker's BPM, and what is left of its fade */
	uint8_t shift;                  /* semitones the key goes up at the next bar line */
	uint32_t spare;                 /* the step since which there has been room to bring something back */
	uint8_t fresh, up;              /* up: which sliders count as up, for the instruments */
	uint8_t held[QD_QUADS];         /* the page's choice for a part, or NO */
	uint8_t still[QD_QUADS];        /* ticks a part has been silent, to 100: two seconds */
	float depth;                    /* how far the texture playing goes */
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
	int p = H[S.up].inst[q];
	if (S.held[q] != NO)
		return S.held[q];
	if (p == NO)
		p = H[S.up | OWN[q]].inst[q];
	return p == NO ? NO : p < qd_presets(q) ? p : 0;
}
static float c_part(int q, int p)
{
	return q == 0 ? C_ARP[p] : q == 1 ? C_KIT[p] : 0.0f;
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
	float c = SPACE;
	c += C_ARP[vw.preset[0]] * ramp01(vw.x[0], 0.04f, 0.30f);
	c += C_KIT[vw.preset[1]] * ramp01(vw.x[1], 0.04f, 0.30f);
	if (lean < 1 && fader[2] > 0.02f)
		c += C_TEX;
	return c;
}
static void budget(void)
{
	int need = 0;
	while (need < 3 && cost(need) > LIMIT)
		need++;
	if (need >= vw.lean) {
		vw.lean = (uint8_t)need;
		S.spare = vw.step;
	} else if (cost(vw.lean - 1) > LIMIT - 2.0f)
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
	for (int h = 0; h < QD_HARBORS; h++) {
		float w = 1.0f;
		for (int i = 0; i < 4; i++)
			w *= h & (8 >> i) ? vw.x[i] : 1.0f - vw.x[i];
		S.wt[h] = w;
	}
}
static void tempo(int at_once)
{
	float t = 0.0f;
	for (int h = 0; h < QD_HARBORS; h++)
		t += S.wt[h] * LOG_BPM[h];
	S.tempo += (t - S.tempo) * (at_once ? 1.0f : 0.02f);
	/* (the rocker's share fades over two bars once a harbor has been entered) */
	if (S.fade > 0.0f) {
		const float was = S.fade;
		S.fade = clamp01(was - vw.bpm * gl_speed * (0.02f / 60.0f * 0.125f));
		S.bend *= S.fade / was;
	}
	const float b = exp2_(S.tempo) + S.bend;
	vw.bpm = b < (float)QD_BPM_LO ? (float)QD_BPM_LO : b > (float)QD_BPM_HI ? (float)QD_BPM_HI : b;
}
/* each part's fader from the four */
static void faders(void)
{
	const float *x = vw.x;
	fader[0] = x[0];
	fader[1] = x[1];
	/* the texture: only the nearest harbor's own, and Room tone's rain, which plays with F3 down */
	const int tex = wanted(2);
	if (tex == vw.preset[2])
		S.depth = S.held[2] == NO ? DEPTH[S.up] : 1.0f;
	const float t = tex == NO ? 0.0f : S.up == 0 ? DEPTH[0] * ramp01(S.wt[0], 0.35f, 0.90f) : S.depth * ramp01(x[2], 0.60f, 0.90f);
	fader[2] = vw.lean >= 1 ? 0.0f : t;
	float pad = 0.0f;
	for (int h = 0; h < QD_HARBORS; h++)
		pad += S.wt[h] * FLOOR[h];
	const float up = ramp01(x[2], 0.04f, 0.30f);
	fader[3] = pad > up ? pad : up;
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
void sea_tick(void)
{
	if (S.fresh)
		return;
	where(0);
	entered();
	tempo(0);
	faders();
	budget();
}

/* ---- the chords' own clock ---- */
static void take_key(int h, uint32_t k)
{
	vw.harbor = (uint8_t)h;
	vw.key = H[h].key;
	vw.prog = H[h].prog;
	vw.chord = 0;
	sea.next = k + H[h].bars * 16u;
	S.shift = 0;
	S.fade = S.bend != 0.0f ? 1.0f : 0.0f;
	notes_now();
}
void sea_bend(float bpm)
{
	S.bend += bpm;
	S.bend = S.bend > 24.0f ? 24.0f : S.bend < -24.0f ? -24.0f : S.bend;
	S.fade = 0.0f;
}
void sea_fifth(int up) { S.shift = (uint8_t)((S.shift + up) % 12); }
void sea_build(int on_) { (void)on_; }
void sea_step(uint32_t k)
{
	const uint32_t s = k % 16u;
	if (s == 0u) {
		if (vw.due != QD_NONE) {
			take_key(vw.due, k);
			vw.due = QD_NONE;
			vw.entries++;
		} else if (k >= sea.next) {
			vw.chord = (uint8_t)((vw.chord + 1u) % 4u);
			sea.next = k + H[vw.harbor].bars * 16u;
			notes_now();
		}
		if (S.shift) {
			vw.key = (uint8_t)((vw.key + S.shift) % 12u);
			S.shift = 0;
			notes_now();
		}
	}
	/* before a new key, with F4 up, a beat of nothing: the tails ring into it */
	vw.open = s >= 12u && vw.due != QD_NONE && vw.v[3] > 0.3f ? 0 : 15;
	if (s == 15u)
		swap_one(1);
	else if (s % 4u == 2u)
		swap_one(0);
}

/* ---- the coupling: every slider on every part, on top of the presets' own ---- */
static void add(float *x, float y) { *x = clamp01(*x + y); }
void sea_patch(void)
{
	if (S.fresh)
		return;
	const float a = vw.x[0], b = vw.x[1], c = vw.x[2], d = vw.x[3];
	add(&pt.ch[0][CP_LENGTH], 0.30f * c - 0.10f * a);
	add(&pt.ch[0][CP_TONE], 0.10f * d - 0.20f * c);
	sea.leap = 0.25f * d;
	sea.kit_len = 0.35f * c - 0.25f * a;
	sea.kit_tone = -0.30f * c;
	if (pt.voice[1] == GV_KIT)                  /* (its hits carry their own) */
		pt.ch[1][CP_LENGTH] = pt.ch[1][CP_TONE] = 0.5f;
	else {
		add(&pt.ch[1][CP_LENGTH], sea.kit_len);
		add(&pt.ch[1][CP_TONE], sea.kit_tone);
	}
	pt.ch[1][CP_VERB] = clamp01(PERC[vw.preset[1]].verb + 0.30f * c);
	pt.g[GP_REVERB] = 0.30f + 0.20f * c + 0.20f * d;
	pt.g[GP_DELAY] = 0.35f + 0.15f * b + 0.25f * d;
	const float p = 0.6f * b * d;
	gl_world(GW_PUMP, p > 0.02f ? p : 0.0f);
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
	for (int i = 0; i < 4; i++) {
		dice();
		S.ph[i] = S.rng;
	}
	for (int q = 0; q < QD_QUADS; q++) {
		S.held[q] = NO;
		S.still[q] = 100;
	}
	S.bend = S.fade = 0.0f;
	S.shift = 0;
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
	take_key(S.up, vw.step);
	for (int q = 0; q < QD_QUADS; q++) {
		const int p = wanted(q);
		if (p != NO)
			swap_to(q, p);
	}
	faders();
	budget();
	return 1;
}
void sea_hold(int q, int p)
{
	S.held[q] = p < 0 ? NO : (uint8_t)(p % qd_presets(q));
}

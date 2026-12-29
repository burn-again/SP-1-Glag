/* SPDX-License-Identifier: MIT
 * Quadrants, the core: the clock, the chords, each line's slow wave, notes on and off, and
 * Glag's patch. What a preset plays is in its part's file (arps.c, percs.c, texs.c), and which
 * presets, keys and tempo in harbor.c. */
#include <string.h>
#include "qd_core.h"

void (*qd_note_hook)(int lane, int note, int vel, uint32_t ms) = 0;

#define FLAT "\xe2\x99\xad"
#define SHARP "\xe2\x99\xaf"
#define DIM "\xc2\xb0"
/* (the first four are what a roll draws from, outside the sea: their order is the seeds') */
#define NONE_ , 0, {0}
const chord_def CHORDS[] = {
	{{0, 2, 3, 7, 10}, 0, "i9" NONE_}, {{0, 3, 7, 8, 10}, 8, FLAT "VImaj9" NONE_}, {{2, 3, 5, 7, 10}, 3, FLAT "IIImaj9" NONE_}, {{0, 3, 5, 8, 10}, 10, FLAT "VII11" NONE_},          /* aeolian */
	{{0, 2, 4, 7, 11}, 0, "Imaj9" NONE_}, {{2, 4, 7, 9, 11}, 4, "iii11" NONE_}, {{0, 4, 7, 9, 11}, 9, "vi9" NONE_}, {{0, 4, 5, 7, 9}, 5, "IVmaj9" NONE_},                           /* ionian */
	{{0, 3, 5, 7, 10}, 0, "i11" NONE_}, {{0, 3, 5, 7, 9}, 5, "IV9" NONE_}, {{0, 2, 3, 7, 10}, 0, "i9" NONE_}, {{0, 2, 5, 9, 10}, 10, FLAT "VIImaj9" NONE_},                         /* vamp */
	{{0, 2, 3, 7, 11}, 0, "i(maj9)" NONE_}, {{0, 3, 5, 7, 8}, 5, "iv9" NONE_}, {{0, 2, 3, 7, 8}, 8, FLAT "VImaj7" SHARP "11" NONE_}, {{0, 2, 5, 7, 8}, 7, "V7sus" FLAT "9" NONE_},  /* harmonic */
	{{0, 3, 5, 7, 10}, 0, "i11" NONE_}, {{0, 1, 3, 5, 8}, 1, FLAT "IImaj9" NONE_}, {{0, 3, 5, 7, 10}, 0, "i11" NONE_}, {{0, 1, 5, 8, 10}, 10, FLAT "vii9" NONE_},                   /* phrygian */
	{{0, 4, 6, 7, 11}, 0, "Imaj7" SHARP "11" NONE_}, {{2, 4, 6, 9, 11}, 2, "II6/9" NONE_}, {{2, 4, 7, 9, 11}, 4, "iii11" NONE_}, {{0, 4, 7, 9, 11}, 9, "vi9" NONE_},                /* lydian */
	{{0, 2, 3, 7, 10}, 0, "i9" NONE_}, {{3, 6, 8, 10, 11}, 8, FLAT "vi9" NONE_}, {{0, 3, 5, 7, 8}, 5, "iv9" NONE_}, {{0, 2, 5, 7, 10}, 7, "v11" NONE_},                             /* doom */
	{{0, 3, 5, 7, 10}, 0, "i11" NONE_}, {{0, 3, 5, 7, 10}, 0, "i11" NONE_}, {{0, 3, 5, 7, 10}, 5, "IV9sus" NONE_}, {{0, 3, 5, 7, 10}, 5, "IV9sus" NONE_},                           /* dub */
	{{0, 2, 3, 7, 10}, 0, "i9" NONE_}, {{0, 2, 3, 7, 10}, 0, "i9" NONE_}, {{0, 3, 7, 8, 10}, 8, FLAT "VImaj9" NONE_}, {{0, 2, 5, 7, 10}, 7, "v11" NONE_},                           /* dark dub */
	{{0, 2, 3, 7, 10}, 0, "i9" NONE_}, {{2, 3, 5, 7, 10}, 3, FLAT "IIImaj9" NONE_}, {{0, 3, 5, 8, 10}, 10, FLAT "VII11" NONE_}, {{0, 3, 5, 7, 8}, 5, "iv9" NONE_},                  /* berlin */
	{{0, 4, 5, 7, 9}, 5, "IVmaj9" NONE_}, {{2, 5, 7, 9, 11}, 7, "V9" NONE_}, {{2, 4, 7, 9, 11}, 4, "iii11" NONE_}, {{0, 4, 7, 9, 11}, 9, "vi9" NONE_},                              /* royal road */
	{{2, 4, 7, 9, 11}, 4, "iii11" NONE_}, {{0, 4, 7, 9, 11}, 9, "vi9" NONE_}, {{0, 2, 4, 5, 9}, 2, "ii9" NONE_}, {{0, 2, 5, 7, 9}, 7, "V9sus" NONE_},                               /* the fall */
	/* rain, The Living LFO's: IV, I, twice, then the long turn home */
	{{0, 4, 5, 7, 9}, 5, "IVmaj9" SHARP "11", 4, {5, 7, 9, 11, 12, 14, 16}}, {{0, 2, 4, 7, 11}, 0, "Imaj9", 4, {0, 2, 4, 4, 7, 9, 11}},
	{{0, 4, 5, 7, 9}, 5, "IVmaj9" SHARP "11", 4, {5, 7, 9, 11, 12, 14, 16}}, {{0, 2, 4, 7, 11}, 0, "Imaj9", 4, {0, 2, 4, 4, 7, 9, 11}},
	{{0, 2, 4, 5, 9}, 2, "ii9", 2, {2, 4, 5, 7, 9, 9, 12}}, {{2, 4, 5, 8, 11}, 4, "III7" FLAT "9", 2, {4, 5, 8, 8, 11, 11, 14}},
	{{0, 4, 7, 9, 11}, 9, "vi9", 2, {-3, -1, 0, 2, 4, 4, 7}}, {{0, 3, 6, 9, 9}, 9, "vi" DIM "7", 2, {-3, -3, 0, 0, 3, 3, 6}},
	{{0, 2, 5, 9, 10}, 10, FLAT "VIImaj9", 2, {-2, 0, 2, 2, 5, 7, 9}}, {{2, 4, 5, 7, 11}, 7, "V13", 2, {-5, -3, -1, -1, 2, 4, 5}},
	{{0, 2, 4, 7, 11}, 0, "Imaj9", 4, {0, 2, 4, 4, 7, 9, 11}},
	/* pines, too: I, vi, IV, V */
	{{0, 2, 4, 7, 11}, 0, "Imaj9", 4, {0, 2, 4, 4, 7, 9, 11}}, {{0, 4, 7, 9, 11}, 9, "vi9", 4, {-3, -1, 0, 2, 4, 4, 7}},
	{{0, 4, 5, 7, 9}, 5, "IVmaj9" SHARP "11", 4, {5, 7, 9, 11, 12, 14, 16}}, {{0, 2, 5, 7, 9}, 7, "V9sus", 2, {-5, -3, 0, 0, 2, 2, 5}},
	{{2, 7, 7, 9, 11}, 7, "Vadd9", 2, {-5, -3, -1, -1, 2, 4, 7}},
	/* City pop's way down (noir.c), Glag's: the pivot seen from the major key; the noir's line; the pivot back, from the minor one */
	{{0, 4, 7, 9, 11}, 9, "vi9", 2, {-3, -1, 0, 2, 4, 4, 7}}, {{2, 4, 5, 8, 11}, 4, "III7" FLAT "9", 2, {4, 5, 8, 8, 11, 11, 14}},
	{{0, 2, 3, 7, 7}, 0, "i(add9)", 2, {0, 2, 3, 5, 7, 7, 12}}, {{0, 2, 3, 7, 11}, 0, "i(maj9)", 2, {0, 2, 3, 5, 7, 7, 11}},
	{{0, 2, 3, 7, 10}, 0, "i9", 2, {0, 2, 3, 5, 7, 7, 10}}, {{0, 2, 3, 7, 9}, 0, "i6/9", 2, {0, 2, 3, 5, 7, 9, 9}},
	{{0, 3, 5, 7, 8}, 5, "iv9", 2, {5, 7, 8, 10, 12, 12, 15}}, {{2, 5, 7, 8, 11}, 7, "V7" FLAT "9", 2, {-5, -4, -1, -1, 2, 2, 5}},
	{{0, 3, 5, 7, 10}, 0, "i11", 4, {0, 2, 3, 5, 7, 7, 10}}, {{0, 3, 7, 8, 10}, 8, FLAT "VImaj9", 4, {-4, -2, 0, 0, 3, 3, 7}},
	{{0, 3, 5, 7, 8}, 5, "iv9", 2, {5, 7, 8, 10, 12, 12, 15}}, {{2, 7, 7, 9, 11}, 7, "V(add9)", 2, {-5, -3, -1, -1, 2, 2, 7}},
	{{0, 3, 7, 8, 10}, 8, FLAT "VImaj9", 2, {-4, -2, 0, 0, 3, 5, 7}}, {{0, 2, 7, 8, 10}, 10, FLAT "VII13", 2, {-2, 0, 2, 2, 5, 7, 8}},
	/* Room tone's, given as two piano rolls: ii bIII i bIII v bIII; i ii bVII ii IV ii; IV v bIII v bVII v; bIII IV ii IV vi dim IV; then
	 * the second roll, IV v bIII v bVII v. (Plain triads: the root and the fifth are there twice. Where the notes go: chord_drawn) */
	{{2, 2, 5, 9, 9}, 2, "ii", 4, {2, 2, 5, 5, 9, 9, 14}}, {{3, 3, 7, 10, 10}, 3, FLAT "III", 2, {3, 3, 7, 7, 10, 10, 15}}, {{0, 0, 3, 7, 7}, 0, "i", 1, {0, 0, 3, 3, 7, 7, 12}},
	{{3, 3, 7, 10, 10}, 3, FLAT "III", 1, {3, 3, 7, 7, 10, 10, 15}}, {{2, 2, 7, 7, 10}, 7, "v", 4, {7, 7, 10, 10, 14, 14, 19}}, {{3, 3, 7, 10, 10}, 3, FLAT "III", 4, {3, 3, 7, 7, 10, 10, 15}},
	{{0, 0, 3, 7, 7}, 0, "i", 4, {0, 0, 3, 3, 7, 7, 12}}, {{2, 2, 5, 9, 9}, 2, "ii", 2, {2, 2, 5, 5, 9, 9, 14}}, {{2, 5, 5, 10, 10}, 10, FLAT "VII", 1, {-2, -2, 2, 2, 5, 5, 10}},
	{{2, 2, 5, 9, 9}, 2, "ii", 1, {2, 2, 5, 5, 9, 9, 14}}, {{0, 0, 5, 5, 9}, 5, "IV", 4, {5, 5, 9, 9, 12, 12, 17}}, {{2, 2, 5, 9, 9}, 2, "ii", 4, {2, 2, 5, 5, 9, 9, 14}},
	{{0, 0, 5, 5, 9}, 5, "IV", 4, {5, 5, 9, 9, 12, 12, 17}}, {{2, 2, 7, 7, 10}, 7, "v", 2, {7, 7, 10, 10, 14, 14, 19}}, {{3, 3, 7, 10, 10}, 3, FLAT "III", 1, {3, 3, 7, 7, 10, 10, 15}},
	{{2, 2, 7, 7, 10}, 7, "v", 1, {7, 7, 10, 10, 14, 14, 19}}, {{2, 5, 5, 10, 10}, 10, FLAT "VII", 4, {10, 10, 14, 14, 17, 17, 22}}, {{2, 2, 7, 7, 10}, 7, "v", 4, {7, 7, 10, 10, 14, 14, 19}},
	{{3, 3, 7, 10, 10}, 3, FLAT "III", 4, {3, 3, 7, 7, 10, 10, 15}}, {{0, 0, 5, 5, 9}, 5, "IV", 2, {5, 5, 9, 9, 12, 12, 17}}, {{2, 2, 5, 9, 9}, 2, "ii", 1, {2, 2, 5, 5, 9, 9, 14}},
	{{0, 0, 5, 5, 9}, 5, "IV", 1, {5, 5, 9, 9, 12, 12, 17}}, {{0, 3, 3, 9, 9}, 9, "vi" DIM, 4, {9, 9, 12, 12, 15, 15, 21}}, {{0, 0, 5, 5, 9}, 5, "IV", 4, {5, 5, 9, 9, 12, 12, 17}},
	{{0, 0, 5, 5, 9}, 5, "IV", 4, {5, 5, 9, 9, 12, 12, 17}}, {{2, 2, 7, 7, 10}, 7, "v", 2, {7, 7, 10, 10, 14, 14, 19}}, {{3, 3, 7, 10, 10}, 3, FLAT "III", 1, {3, 3, 7, 7, 10, 10, 15}},
	{{2, 2, 7, 7, 10}, 7, "v", 1, {7, 7, 10, 10, 14, 14, 19}}, {{2, 5, 5, 10, 10}, 10, FLAT "VII", 4, {10, 10, 14, 14, 17, 17, 22}}, {{2, 2, 7, 7, 10}, 7, "v", 4, {7, 7, 10, 10, 14, 14, 19}},
	/* from Doom strums' four to Bouncing's, in Doom strums' key, a chord exchanged at each stop of the rocker: 1/2, x1, x2. Each lasts as long
	 * as where it is from (harbor.c) */
	{{0, 2, 3, 7, 10}, 0, "i9", 2, {0, 2, 3, 3, 7, 7, 10}}, {{3, 6, 8, 10, 11}, 8, FLAT "vi9", 2, {-4, -2, -1, -1, 3, 3, 6}}, {{0, 3, 5, 7, 8}, 5, "iv9", 2, {5, 7, 8, 8, 12, 12, 15}}, {{0, 1, 5, 7, 10}, 0, "I7sus" FLAT "9", 4, {0, 1, 5, 5, 7, 7, 10}},
	{{0, 2, 3, 7, 10}, 0, "i9", 2, {0, 2, 3, 3, 7, 7, 10}}, {{0, 1, 5, 8, 10}, 10, FLAT "vii9", 4, {-2, 0, 1, 1, 5, 5, 8}}, {{0, 3, 5, 7, 8}, 5, "iv9", 2, {5, 7, 8, 8, 12, 12, 15}}, {{0, 1, 5, 7, 10}, 0, "I7sus" FLAT "9", 4, {0, 1, 5, 5, 7, 7, 10}},
	{{0, 2, 3, 7, 10}, 0, "i9", 2, {0, 2, 3, 3, 7, 7, 10}}, {{0, 1, 5, 8, 10}, 10, FLAT "vii9", 4, {-2, 0, 1, 1, 5, 5, 8}}, {{0, 1, 5, 7, 8}, 1, FLAT "IImaj7" SHARP "11", 4, {1, 1, 5, 7, 8, 8, 12}}, {{0, 1, 5, 7, 10}, 0, "I7sus" FLAT "9", 4, {0, 1, 5, 5, 7, 7, 10}},
};
const uint8_t PROG_AT[QD_PROGS + 1] = {0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 59, 64, 66, 76, 78, 102, 108, 112, 116, 120};

loop_t lp[QD_ALL];
qd_view vw;
float fader[QD_QUADS], fs[QD_QUADS], gain[QD_QUADS], stay;
uint32_t clock_ph, tick;
static uint32_t rng[QD_QUADS], now_ms, last_hit;
static float stays;
static uint8_t stopped;                 /* PLAY is off */
static uint8_t qn;                      /* the quadrant at work: whose dice */
static uint8_t start_now, wait_ms;
static uint8_t hush[QD_QUADS];          /* ms until a part may start notes: its new voice is still coming in */
static uint8_t rest_[QD_QUADS];         /* it sits this sixteenth out: the next is its first */
static uint8_t began;                   /* parts (bits) with a note begun in this sixteenth */
static uint8_t since, jobs;             /* ms since a sixteenth began; due: 1 and 2 the sea's sums, 4 the patch, 8 handing it to Glag */
static uint8_t moved = 1;               /* new lines: how far in each is, worked out again */
gl_patch pt;
static const preset_def *const QUAD[QD_QUADS] = {ARP, PERC, TEX, PAD};
static const uint8_t COUNT[QD_QUADS] = {17, QD_HEAVY + QD_LIGHT, 5, 18};
static const preset_def *ps[QD_QUADS] = {ARP, PERC, TEX, PAD};
int qd_presets(int q) { return COUNT[q & 3]; }
const lane_def *ld(int l) { return &ps[l / QD_LANES]->lane[l % QD_LANES]; }

static uint32_t r32(void)
{
	uint32_t x = rng[qn];
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	return rng[qn] = x;
}
float rf(void) { return (float)(r32() >> 8) * (1.0f / 16777216.0f); }
int ri(int n) { return (int)((r32() >> 8) % (uint32_t)n); }
float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }
float ramp01(float x, float a, float b) { return b <= a ? (x >= a ? 1.0f : 0.0f) : clamp01((x - a) / (b - a)); }
/* a sine for 2^32 a turn, as 0..1 (two parabolas: within 6 % of the sine, the same everywhere) */
static float wave(uint32_t p)
{
	const float x = (float)(int32_t)p * (1.0f / 2147483648.0f), a = x < 0.0f ? -x : x;
	return 0.5f + 2.0f * x * (1.0f - a);
}
/* 2^x, to 1 part in 5 million */
float exp2_(float x)
{
	const int n = (int)(x < 0.0f ? x - 1.0f : x);
	const float f = x - (float)n;
	union { uint32_t u; float f; } e;
	e.u = (uint32_t)(n + 127) << 23;
	return e.f * (1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * (0.0013334f + f * 0.0001540f))))));
}

/* ---- notes on the chord ---- */
static int above(int base, int pc) { return base + (((pc - base) % 12) + 12) % 12; }
/* the chord's five tones from the base up, in order, and its root below them */
static void tones_of(const chord_def *c, int key, int base, int n[5], int *root)
{
	*root = above(base - 7, key + c->root);
	for (int i = 0; i < 5; i++) {
		int x = above(base, key + c->pc[i]), j = i;
		for (; j > 0 && n[j - 1] > x; j--)
			n[j] = n[j - 1];
		n[j] = x;
	}
}
static void tones(int base, int n[5], int *root) { tones_of(&PROG(vw.prog)[vw.chord], vw.key, base, n, root); }
int tone_note(int base, int t)
{
	int n[5], root;
	tones(base, n, &root);
	return t == ROOT ? root : n[t % 5] + 12 * (t / 5);
}
void chord_seven(const chord_def *c, int key, int n[7])
{
	const int base = 45 + (key + 3) % 12;
	int8_t own[7];
	const int8_t *t = c->seven;
	if (!c->bars) {                         /* a chord of the others': its third or what stands for it, and so on */
		const int r = c->root > 6 ? c->root - 12 : c->root;
		unsigned has = 0;
		for (int i = 0; i < 5; i++)
			has |= 1u << (c->pc[i] - r + 12) % 12;
#define HAS(x) (has >> (x) & 1u)
		const int third = HAS(4) ? 4 : HAS(3) ? 3 : HAS(5) ? 5 : 2, fifth = HAS(7) || !(HAS(6) || HAS(8)) ? 7 : HAS(6) ? 6 : 8;
		const int seventh = HAS(10) ? 10 : HAS(11) ? 11 : HAS(9) ? 9 : 12;
		const int at[7] = {0, HAS(2) && third > 2 ? 2 : HAS(1) ? 1 : 0, third, HAS(5) && third < 5 ? 5 : HAS(6) && fifth > 6 ? 6 : third, fifth,
			HAS(9) && seventh > 9 ? 9 : HAS(8) && fifth < 8 ? 8 : fifth, seventh};
		for (int i = 0; i < 7; i++)
			own[i] = (int8_t)(r + at[i]);
		t = own;
	}
	for (int i = 0; i < 7; i++)
		n[i] = base + t[i];
}
/* Room tone's chords, note for note: the fifth at the bottom, the third, the root on top, a sixth between each; for the second
 * half of its time each is an octave lower, and the second of each phrase then lies close. The second roll's stand on their roots and stay;
 * they are played over the first's, and an octave up from where they were drawn, or the two would growl */
int chord_drawn(const chord_def *c, int key, int half, int out[3])
{
	const int i = (int)(c - PROG(QD_ROOM));
	int n[7];
	if (i < 0 || i >= CHORDS_IN(QD_ROOM) + CHORDS_IN(QD_SECOND))
		return 0;
	if (!out)
		return i < 24 ? 2 : 1;          /* (in how many halves) */
	chord_seven(c, key, n);
	const int close = half && c->bars == 2, d = half ? 12 : 0;
	out[0] = i >= 24 ? n[0] - 12 : n[4] - 24 - d;
	out[1] = i >= 24 ? n[4] - 12 : close ? n[0] - 24 : n[2] - 12 - d;
	out[2] = i >= 24 ? n[2] : close ? n[2] - 24 : n[0] - d;
	return 1;
}
/* when they change, in sixteenths from the chord's start: at its half, or its end. The rolls' own times at 90 BPM, off the bar lines as
 * they are there, to the nearest sixteenth: their shortest chord is 8/7 of a bar in the first and 5/14 in the second */
static const uint8_t DRAWN[7] = {0, 8, 12, 14, 16, 24, 32};     /* in half chords */
static int drawn(int a, int b, int m) { return (b * m + 3) / 7 - (a * m + 3) / 7; }
int drawn_steps(const chord_def *c, int half)
{
	const int i = (int)(c - PROG(QD_ROOM)), p = i / 6 * 32, a = p + DRAWN[i % 6], b = p + DRAWN[i % 6 + 1];
	return drawn(a, half ? (a + b) / 2 : b, 64);
}
int second_steps(int chord, int to, int turn) { return drawn(turn % 7 * 32 + DRAWN[chord], turn % 7 * 32 + DRAWN[to], 20); }
int in_chord(int note)
{
#ifdef QD_OPEN
	if (sidec.on)
		return sidec_chord(2, note);
#endif
	const chord_def *c = &PROG(vw.prog)[vw.chord];
	for (int i = 0; i < 5; i++)
		if ((note + 120 - vw.key - c->pc[i]) % 12 == 0)
			return 1;
	return 0;
}
/* every step of every line, on a new chord (the tones put in order once a line, not once a step) */
#define NLINES (3 * QD_LANES)           /* (the pads keep their own) */
static void line_notes(int l, const chord_def *c, int key, uint8_t *to)
{
	int n[5], root;
	if (!ld(l)->base)
		return;
	tones_of(c, key, ld(l)->base, n, &root);
	for (int i = 0; i < QD_MAXSTEPS; i++) {
		const int t = lp[l].tone[i];
		to[i] = (uint8_t)(t == ROOT ? root : n[t % 5] + 12 * (t / 5));
	}
}
/* in the sea they are worked out in the sixteenth before the chord, a line a ms: all at once, along
 * with the notes that start there, they would make the longest block of all */
static struct { uint8_t note[NLINES][QD_MAXSTEPS]; const chord_def *c; int key; uint8_t line, wait; } soon;
static void soon_ms(void)
{
	if (!soon.wait || --soon.wait)
		return;
	uint32_t left;
	int key;
	const chord_def *c = sea_ahead(vw.step - 1u, &left, &key);
	if (soon.line == 0u) {
		soon.c = c;
		soon.key = key;
	} else if (soon.c != c || soon.key != key)
		return;
	line_notes(soon.line, c, key, soon.note[soon.line]);
	soon.wait = ++soon.line < NLINES;
}
void notes_now(void)
{
	const chord_def *c = &PROG(vw.prog)[vw.chord];
	const int ready = soon.line == NLINES && soon.c == c && soon.key == vw.key;
	for (int l = 0; l < NLINES; l++)
		if (!ready)
			line_notes(l, c, vw.key, vw.lane[l].note);
		else if (ld(l)->base)
			memcpy(vw.lane[l].note, soon.note[l], QD_MAXSTEPS);
	soon.line = soon.wait = 0;
}
static void part_notes(int q)
{
	for (int l = q * QD_LANES; l < (q + 1) * QD_LANES && l < NLINES; l++)
		line_notes(l, &PROG(vw.prog)[vw.chord], vw.key, vw.lane[l].note);
	soon.line = 0;
}

/* ---- rolling the loops ---- */
int walk(int t, int span)
{
	static const int8_t MOVE[8] = {1, 1, 2, -1, -1, -2, 3, -3};
	t = (t < 0 ? 0 : t) + MOVE[ri(8)];
	t = t < 0 ? -t : t >= span ? 2 * span - 2 - t : t;
	return span < 2 || t < ROOT ? 0 : t;    /* (a step wider than the line) */
}
/* a line from its part's dice (qn) */
static uint32_t one_line(int l, uint32_t more)
{
	const int n = ld(l)->len;
	int t = ri(3);
	for (int i = 0; i < n; i++) {
		t = walk(t, ld(l)->span);
		lp[l].tone[i] = (int8_t)t;
		/* steps on the beat come in first, then the eighths, then the rest */
		lp[l].when[i] = clamp01((i % 4 == 0 ? 0.0f : i % 2 == 0 ? 0.2f : 0.4f) + 0.55f * rf());
		lp[l].odd[i] = rf();
	}
	/* a harbor may give the line more steps than its own: from other dice, so that these stay as they were */
	const uint32_t mine = rng[qn];
	rng[qn] = more | 1u;
	for (int i = n; i < QD_MAXSTEPS; i++) {
		t = walk(t, ld(l)->span);
		lp[l].tone[i] = (int8_t)t;
		lp[l].when[i] = clamp01((i % 4 == 0 ? 0.0f : i % 2 == 0 ? 0.2f : 0.4f) + 0.55f * rf());
		lp[l].odd[i] = rf();
	}
	more = rng[qn];
	rng[qn] = mine;
	lp[l].when[0] = 0.0f;           /* the first step always: it is what shows the length */
	lp[l].phase = 0x40000000u + (uint32_t)(l % QD_LANES) * 0x55555555u;   /* the first loop's wave starts at its top */
	lp[l].again_ms = 0;
	for (int i = 0; i < QD_MAXSTEPS; i++)
		vw.lane[l].on[i] = 2;
	vw.lane[l].len = (uint8_t)(l < 2 * QD_LANES ? len_now(l) : ld(l)->len);
	vw.lane[l].div = ld(l)->div;
	vw.lane[l].pos = 0;
	return more;
}
/* a quadrant's three lines, all at once; or a ms each, for a part that changes while the others play */
static struct { uint8_t at, q, later, wait; uint32_t more; } deal;       /* (wait: the parts whose turn is still to come) */
static void lines(int q, uint32_t seed_)
{
	qn = (uint8_t)q;
	uint32_t more = seed_ * 2654435761u + (uint32_t)q;
	for (int l = q * QD_LANES; l < (q + 1) * QD_LANES; l++)
		more = one_line(l, more);
	if (ps[q]->rolled)
		ps[q]->rolled();
}
static void deal_from(int q)
{
	deal.q = (uint8_t)q;
	deal.more = vw.seed * 2654435761u + (uint32_t)q;
	deal.at = 1;
}
static void deal_one(void)
{
	const uint8_t was = qn;
	qn = deal.q;
	if (deal.at <= QD_LANES)
		deal.more = one_line(deal.q * QD_LANES + deal.at - 1, deal.more);
	else if (deal.at == QD_LANES + 1) {
		if (ps[qn]->rolled)
			ps[qn]->rolled();
	} else
		part_notes(qn);
	deal.at = deal.at < QD_LANES + 2 ? deal.at + 1 : 0;
	if (!deal.at && deal.wait) {
		int q = 0;
		while (!(deal.wait >> q & 1u))
			q++;
		deal.wait &= (uint8_t)~(1u << q);
		deal_from(q);
	}
	qn = was;
}
/* from here on the parts' lines wait for each other, a ms each: for when nothing plays yet; until deal_later(0) */
void deal_later(int on_) { deal.later = (uint8_t)on_; }
void deal_all(void)
{
	while (deal.at)
		deal_one();
}
static void dice(int q, uint32_t seed)
{
	qn = (uint8_t)q;
	rng[q] = seed ? seed : 1u;
	for (int i = 0; i < 8; i++)
		r32();
}
/* a part's dice, from the seed. The arps' first draw a key and a progression: the sea has its
 * own, but without the draws every seed's arps would be others. The other parts' dice start
 * elsewhere */
static void ready(int q, uint32_t seed)
{
	static const uint32_t FROM[QD_QUADS] = {0, 0x51ED270Bu, 0x2C1B3C6Du, 0x7A3D11E5u};
	dice(q, q ? seed * 2654435761u + FROM[q] : seed);
	if (q == 0) {
		ri(12);
		ri(4);
	}
}
static void roll(uint32_t seed)
{
	vw.seed = seed;
	deal.at = deal.wait = 0;
	for (int q = 0; q < QD_QUADS; q++) {
		ready(q, seed);
		lines(q, seed);
	}
	notes_now();
}
/* as a loop turns over, now and then one of its steps moves on: it is never the same for long */
void drift(int l)
{
	if (pace[qn] > 0 || rf() > 0.22f)       /* (in double time it repeats exactly) */
		return;
	const int s = 1 + ri(len_of(l) - 1);
	if (rf() < 0.7f && ld(l)->span > 1)     /* (a line of one note keeps it) */
		lp[l].tone[s] = (int8_t)walk(lp[l].tone[s], ld(l)->span);
	else
		lp[l].when[s] = clamp01(0.1f + 0.85f * rf());
	if (ld(l)->base)
		vw.lane[l].note[s] = (uint8_t)tone_note(ld(l)->base, lp[l].tone[s]);
}

/* ---- playing ---- */
static void off(int l)
{
	if (!lp[l].off_ms)
		return;
	lp[l].off_ms = 0;
	if (l >= 3 * QD_LANES && pad_air())
		air_end(l - 3 * QD_LANES);
	else if (lp[l].sent)
		gl_midi_note(l / QD_LANES, lp[l].off_note, 0);
	if (qd_note_hook)
		qd_note_hook(l, lp[l].off_note, 0, now_ms);
}
void let_go(int l) { off(l); }
uint32_t qd_now(void) { return now_ms; }
void second(int i, int note)
{
	static uint8_t was[QD_LANES];
	if (note)
		air_note(QD_LANES + i, note, i ? 84 : 92);
	else
		air_end(QD_LANES + i);
	if (qd_note_hook) {
		if (was[i])
			qd_note_hook(QD_ALL + i, was[i], 0, now_ms);
		if (note)
			qd_note_hook(QD_ALL + i, note, i ? 84 : 92, now_ms);
	}
	if (note)
		beyond_note(3, note, i ? 84 : 92);
	was[i] = (uint8_t)note;
}
void patch_soon(void) { jobs |= 4; }
void lent(int l, int note, int vel, int ms)
{
	off(l);
	gl_midi_note(0, note, vel);
	shown(l, note, vel, ms);
	lp[l].sent = 1;
}
void arps_back(void)
{
	for (int l = 0; l < QD_LANES; l++) {
		off(l);
		lp[l].again_ms = 0;
	}
	hush[0] = 45;
}
void lens_now(void)
{
	for (int l = 0; l < 2 * QD_LANES; l++)
		vw.lane[l].len = (uint8_t)len_now(l);
}
int may(int q) { return !hush[q] && ((vw.open >> q) & 1); }
void on(int l, int note, int vel, int ms)
{
	if (vw.frozen && l < 2 * QD_LANES)      /* (past 1/8 nothing is struck) */
		return;
	if (!may(l / QD_LANES))
		return;
	const int tune = l < QD_LANES && vw.preset[0] != OFF_LINES;     /* (the tenor's phrases stay in its range) */
	if (tune && sea.leap > 0.0f && note <= 88 && sea_leap())
		note += 12;
	if (tune && note + drama.lift <= 100)
		note += drama.lift;
	began |= (uint8_t)(1u << l / QD_LANES);
	if (l < QD_LANES && open_.on) {
		if (tune && note + open_.oct[l] >= 36 && note + open_.oct[l] <= 84)
			note += open_.oct[l];
		if (open_.accent > 0.0f && !char_beat(open_.beat, vw.step - 1u))
			vel = (int)((float)vel * (1.0f - 0.5f * open_.accent));
	}
	if (l < QD_LANES) {
		vel = (int)((float)vel * guest.soft);
		note += note + guest.lift <= 100 ? guest.lift : 0;
		if (guest.on == FAST(12))       /* the kit takes the players' rhythm */
			perc_drum(l ? 2 : 10, note - 12, 0.006f * (float)vel, l ? 0.08f : 0.16f);
		perc_tap(l, (float)vel * (1.0f / 127.0f));
	}
	off(l);
	if (l >= 3 * QD_LANES && pad_air())
		air_note(l - 3 * QD_LANES, note, vel);
	else
		gl_midi_note(l / QD_LANES, note, vel);
	shown(l, note, vel, ms);
	lp[l].sent = 1;
}
void shown(int l, int note, int vel, int ms)
{
	off(l);
	if (l / QD_LANES == 1)
		last_hit = now_ms;
	lp[l].sent = 0;
	lp[l].off_ms = ms < 20 ? 20 : ms;
	lp[l].off_note = note;
	vw.lane[l].glow = 1.0f;
	if (qd_note_hook && !UNHEARD(l / QD_LANES))         /* (its drums play on unheard) */
		qd_note_hook(l, note, vel, now_ms);
	if (l == QD_LANES)
		beyond_kick(vel);
	if (l / QD_LANES != 2 || vw.preset[2] == OFF_BOX)       /* (the other textures' are not notes) */
		beyond_note(l / QD_LANES, note, vel);
}
/* (more of them towards something percussive, fewer towards anything else) */
float dens(int l) { return (l < QD_LANES ? guest.thin : 1.0f) * clamp01(ld(l)->dens0 + (ld(l)->dens1 - ld(l)->dens0) * fs[l / QD_LANES] + 0.35f * (vw.lane[l].lfo - 0.5f) + 0.25f * sea.hard - 0.20f * sea.soft - (l / QD_LANES == 1 ? open_.thin : 0.0f)); }

float loud(int l, float accent)
{
	const qd_lane_view *v = &vw.lane[l];
	return clamp01(ld(l)->vel * v->level * accent * (0.45f + 0.55f * v->lfo));
}
int turn(int l, uint32_t k)
{
	const lane_def *d = ld(l);
	qd_lane_view *v = &vw.lane[l];
	if (k % d->div)
		return -1;
	const int len = len_of(l), s = (int)(k / d->div % (uint32_t)len);
	v->pos = (uint8_t)s;
	v->starts += s == 0;
	if (s == 0 && k)
		drift(l);
	const float most = v->level >= 0.02f ? dens(l) : -1.0f;
	for (int i = 0; i < len; i++)
		v->on[i] = lp[l].when[i] <= most ? 1 : 2;
	return v->on[s] == 1 ? s : -1;
}
#ifdef QD_OPEN
int chord_steps(void) { return sidec.on ? sidec_chord(0, 0) : (int)(sea.next - sea.from); }
uint32_t chord_at(uint32_t k) { return sidec.on ? (uint32_t)sidec_chord(1, 0) : k - sea.from; }
#else
int chord_steps(void) { return (int)(sea.next - sea.from); }
uint32_t chord_at(uint32_t k) { return k - sea.from; }
#endif

/* ---- the parts' own time (rocker.c): 2^pace of a part's steps to a sixteenth, or REST, none ---- */
int8_t pace[QD_QUADS];
static uint32_t from_, at_k[QD_QUADS];  /* the sixteenth the lines began on; the step each part is on */
static uint8_t due[QD_QUADS];           /* ms until it takes it, and 1 */
uint32_t part_at(int q, uint32_t *ph)
{
	const uint32_t k = vw.step - 1u - from_;
	const int p = pace[q] == REST ? 0 : pace[q];
	if (p == 0) {
		*ph = clock_ph;
		return k;
	}
	*ph = p > 0 ? clock_ph << p : k << (32 + p) | clock_ph >> -p;
	return p > 0 ? k << p | clock_ph >> (32 - p) : k >> -p;
}
void parts_from(uint32_t k)
{
	from_ = k;
	for (int q = 0; q < QD_QUADS; q++)
		at_k[q] = QD_NONE_K;
}
void part_pace(int q, int p)
{
	if (pace[q] == p)
		return;
	pace[q] = (int8_t)p;
	uint32_t ph;
	const uint32_t k = part_at(q, &ph);
	at_k[q] = ph < 0x10000000u ? QD_NONE_K : k;     /* (in the middle of a slow step: the next one is its first) */
	due[q] = 0;
}
float beat_ms(void) { return 15000.0f / (vw.bpm * gl_speed); }
float step_ms(void)
{
	static const float LONG[7] = {8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.125f};
	return beat_ms() * (pace[qn] == REST ? 1.0f : LONG[pace[qn] + 3]);
}
#ifdef QD_OPEN
/* a step of the textures, or (QD_NONE_K) a ms of them, from outside the parts' round (side C's crossings): the third part's dice, in the bar's own
 * time */
void tex_turn(uint32_t k)
{
	const uint8_t was = qn;
	const int8_t p = pace[2];
	qn = 2;
	pace[2] = 0;
	if (k != QD_NONE_K)
		ps[2]->step(k);
	else if (ps[2]->tick)
		ps[2]->tick((uint32_t)(vw.bpm * 286331.0f * gl_speed));
	pace[2] = p;
	qn = was;
}
#endif
/* a part whose turn it is plays something, if its lines have nothing just then */
static void arps_lead(int home)
{
	int l = 0;
	for (int i = 1; i < QD_LANES; i++)
		if (vw.lane[i].level * ld(i)->vel > 1.2f * vw.lane[l].level * ld(l)->vel)
			l = i;
	if (fs[0] < 0.05f || vw.preset[0] == OFF_LINES || (vw.preset[0] == 4 && !home)) /* (the tenor has its phrases; thumbs keep to their own steps) */
		return;
	const int note = home ? tone_note(ld(0)->base, ROOT) : vw.lane[l].note[vw.lane[l].pos];
	const int v = (int)(127.0f * loud(l, 1.0f));
	on(l, note, v < 50 ? 50 : v, (int)(step_ms() * 1.6f));
}

/* the middle of a slider is a remix: the arps' bar and the kit's are cut into eighths, and the nearer the middle
 * the more of them play out of order. Drawn again every two bars; the first eighth stays where it is */
static uint8_t cut[2][8];
static uint32_t scissors;
static uint32_t snip(uint32_t n) { return ((scissors = scissors * 1664525u + 1013904223u) >> 12) % n; }
static void recut(void)
{
	const int moved_ = (int)(6.0f * sea.remix + 0.4f);
	for (int q = 0; q < 2; q++) {
		for (int e = 0; e < 8; e++)
			cut[q][e] = (uint8_t)e;
		const uint32_t how = snip(4);
		for (int i = 0; i < moved_; i++) {
			const uint32_t e = 1u + snip(7);
			/* the one before again, the other half's, the bar backwards, or any */
			cut[q][e] = (uint8_t)(how == 0u ? cut[q][e - 1u] : how == 1u ? e ^ 4u : how == 2u ? 8u - e : snip(8));
		}
	}
}
/* (between two harbors the bar may be turned, too) */
static uint32_t remixed(int q, uint32_t k)
{
	if (q > 1)
		return k;
	k = (k & ~15u) | ((k + open_.turn[q]) & 15u);
	return (k & ~15u) | (uint32_t)cut[q][(k >> 1) & 7u] << 1 | (k & 1u);
}

int remix_beat(int q, int b) { return cut[q & 1][2 * (b & 3)] >> 1; }

/* what each part does as a sixteenth begins, whatever its own time: one after another, 2 ms apart, each in a
 * block of its own */
static const uint8_t AFTER[QD_QUADS] = {0, 2, 5, 4};
static void beat_of(int q, uint32_t k)
{
	switch (q) {
	case 0:
		if ((drama.lead & 1) && !(began & 1))
			arps_lead(drama.home);
		break;
	case 1:
		if (drama.lead & 2)
			perc_lead(drama.home);
		if (drama.home && fs[1] < 0.3f)
			room_hit(1.3f);
		break;
	case 2:
		if (!rest_[2])
			ps[2]->step(k);
		break;
	default:
		pads_beat(k);
		if (drama.lead & 4)
			pads_lead();
		room_step(vw.open ? sea.hammer : 0.0f);
	}
	guest_beat(q, k);
}
static void parts(void)
{
	for (int q = 0; q < QD_QUADS; q++) {
		qn = (uint8_t)q;
		if (q != 2 && pace[q] != REST) {
			uint32_t ph = clock_ph, k = pace[q] ? part_at(q, &ph) : vw.step - 1u - from_;
			if ((k & 1u) && ph < sea.swing)
				k--;                    /* the off step comes late */
			if (k != at_k[q]) {
				at_k[q] = k;
				due[q] = AFTER[q] + 1;
			}
			if (due[q] && --due[q] == 0 && !rest_[q])
				ps[q]->step(remixed(q, k));
		}
		if (since == AFTER[q]) {
			beat_of(q, vw.step - 1u);
			rest_[q] = 0;
		}
	}
}
static void sixteenth(void)
{
	if (drama_lands())                      /* the drop: this is a bar line */
		vw.step = (vw.step + 15u) & ~15u;
	const uint32_t k = vw.step;
	vw.step = k + 1u;
	tick++;
	began = 0;
	since = 0;
	sea_step(k);
	lens_now();
	if (k % (O_IS(O_REMIX) ? 16u : 32u) == 0u)
		recut();
	if (k % 16u == 15u) {
		uint32_t left;
		int key;
		sea_ahead(k, &left, &key);
		soon.line = 0;
		soon.wait = left <= 1u ? 24 : 0;
	}
}

/* the patch, 50 times a second */
static void patch(void)
{
	for (int q = 0; q < QD_QUADS; q++)
		ps[q]->patch(pt.ch[q]);
	/* the percussion's channel is let go when its fader is down and its last hit has rung out */
	pt.ch[1][CP_LEVEL] = fs[1] > 0.02f || now_ms - last_hit < 12000u ? ps[1]->level : 0.0f;
	sea_patch();
	side_patch_a();
	pt.g[GP_TEMPO] = vw.bpm < 120.0f ? (vw.bpm - 20.0f) * 0.01f : 1.0f;
	sidec_patch();
}
static void post(void)
{
	patch();
	gl_post_patch(&pt);
}

/* a ms of side.c's two harbors: the same clock and the same jobs, but a second Glag has the notes */
static void ms_b(void)
{
	side_ms();
	if (wait_ms)
		wait_ms--;
	else if (vw.playing) {
		const uint32_t inc = (uint32_t)(vw.bpm * 286331.0f * gl_speed), was = clock_ph;
		clock_ph += inc;
		if (clock_ph < was) {
			const uint32_t k = vw.step;
			vw.step = k + 1u;
			tick++;
			since = 0;
			side_step(k);
			if (!side.on) {         /* (it is over) */
				now_ms++;
				return;
			}
		}
		room_ms(0.0f);                  /* (what is left of the hammer's roll goes by, unheard) */
	}
	jobs |= now_ms % 20u == 0u ? 3 : now_ms % 20u == 10u ? 4 : 0;
	since += since < 9;
	if (since > 3 && jobs) {
		const uint8_t job = jobs & (uint8_t)-jobs;
		jobs ^= job;
		if (job == 1)
			sea_where();
		else if (job == 2)
			side_tick();
		else if (job == 4) {
			side_patch();
			pt.g[GP_TEMPO] = vw.bpm < 120.0f ? (vw.bpm - 20.0f) * 0.01f : 1.0f;
			jobs |= 8;
		} else
			gl_post_patch(&pt);
	}
	now_ms++;
}
static HOT void ms(void)
{
	panel_ms();
	/* a held note's end is counted in the beat's time, which stands still after a stop: so its level goes, in two seconds,
	 * and PLAY brings it back in 0.4 */
	if (stays != (stopped ? 0.0f : 1.0f)) {
		stays = clamp01(stays + (stopped ? -1.0f / 2000.0f : 1.0f / 400.0f));
		stay = stays * stays;
	}
	if (sidec_ms()) {                       /* side C has let go: the sequencer, from a bar line on */
		wait_ms = 45;
		start_now = 1;
		clock_ph = 0;
	}
	if (sidec.on) {
		now_ms++;
		return;
	}
	if (side.on) {
		ms_b();
		return;
	}
	if (side.busy)
		side_held();
	for (int q = 0; q < QD_QUADS; q++) {
		const float was = fs[q];
		fs[q] += (fader[q] - was) * 0.01f;
		if (moved || (fs[q] != was && ((now_ms ^ (uint32_t)q) & 3u) == 0u)) {  /* (every fourth ms does) */
			for (int l = q * QD_LANES; l < (q + 1) * QD_LANES; l++)
				vw.lane[l].level = ramp01(fs[q], ld(l)->enter, ld(l)->full);
			if (q == 0)             /* (the arps too go silent at the bottom) */
				vw.lane[0].level *= ramp01(fs[0], 0.04f, 0.12f);
		}
		if (hush[q])
			hush[q]--;
		/* the parts that hold their sound go under a dropout: out in 20 ms, in in 60 */
		if (q == 2 && gain[2] != ((vw.open >> 2) & 1 ? 1.0f : 0.0f))
			gain[2] = clamp01(gain[2] + ((vw.open >> 2) & 1 ? 1.0f / 60.0f : -1.0f / 20.0f));
	}
	char_ms();
	drama_ms();
	noir_ms();
	moved = 0;
	/* (the textures' lines move slowly: every fourth ms does for their waves and lights) */
	const int slow = now_ms % 4u == 0u;
	for (int l = 2 * QD_LANES; l < 3 * QD_LANES && slow; l++) {
		vw.lane[l].lfo = wave(lp[l].phase);
		vw.lane[l].glow *= 0.941f;
		if (lp[l].off_ms && (lp[l].off_ms -= 4) <= 0) {
			lp[l].off_ms = 1;
			off(l);
		}
	}
	for (int l = 0; l < QD_ALL; l += l == 2 * QD_LANES - 1 ? 1 + QD_LANES : 1) {
		loop_t *p = &lp[l];
		qd_lane_view *v = &vw.lane[l];
		if ((now_ms ^ (uint32_t)l) & 1u) {      /* (a line's wave moves every other ms) */
			v->lfo = wave(p->phase);
			v->glow *= 0.970f;
		}
		if (p->off_ms && --p->off_ms == 0) {
			p->off_ms = 1;
			off(l);
		}
		if (p->again_ms && --p->again_ms == 0 && vw.playing)
			on(l, p->again_note, p->again_vel, 40);
	}
	if (sea_begin()) {
		wait_ms = 45;
		start_now = 1;
		post();
		if (side_begin(chr.now)) {
			start_now = 0;
			now_ms++;
			return;
		}
	}
	if (wait_ms)
		wait_ms--;
	else if (vw.playing) {
		const uint32_t inc = (uint32_t)(vw.bpm * 286331.0f * gl_speed);         /* 2^32 / 15000: a sixteenth a turn */
		const uint32_t was = clock_ph;
		clock_ph += inc;
		if (start_now || clock_ph < was) {
			start_now = 0;
			sixteenth();
			if (side.take) {        /* the second Glag has it from here */
				side_take();
				now_ms++;
				return;
			}
		}
		parts();
		for (qn = 0; qn < QD_QUADS; qn++) {
			const uint32_t own = pace[qn] == REST ? inc >> 2 : pace[qn] < 0 ? inc >> -pace[qn] : inc << pace[qn];
			for (int l = qn * QD_LANES; l < (qn + 1) * QD_LANES && qn != 3 && (qn != 2 || slow); l++)
				lp[l].phase += (qn < 2 ? own : 4u * own) / (uint32_t)(ld(l)->len * ld(l)->div * ld(l)->cycles);
			if (ps[qn]->tick && !(qn == 0 && pace[0] == REST) && !(deal.at && deal.q == qn))
				ps[qn]->tick(own);
		}
		guest_ms();
		room_ms(vw.open ? sea.hammer : 0.0f);
	}
	/* (each in a block of its own, and not one where a sixteenth began) */
	jobs |= now_ms % 20u == 0u ? 3 : now_ms % 20u == 10u ? 4 : 0;
	since += since < 9;
	if (since > 7 && jobs && !(now_ms & 1u)) {
		const uint8_t job = jobs & (uint8_t)-jobs;
		jobs ^= job;
		if (job == 1)
			sea_where();
		else if (job == 2)
			sea_tick();
		else if (job == 4) {
			patch();
			jobs |= 8;
		} else
			gl_post_patch(&pt);
	}
	soon_ms();
	if (deal.at)
		deal_one();
	now_ms++;
}

/* ---- the calls ---- */
static void wear(int q, int p)
{
	const preset_def *d = ps[q] = &QUAD[q][p];
	vw.preset[q] = (uint8_t)p;
	pt.voice[q] = d->voice;
	pt.ch[q][CP_LEVEL] = d->level;
	pt.ch[q][CP_CHAR] = d->chr;
	pt.ch[q][CP_ECHO] = d->echo;
	pt.ch[q][CP_VERB] = d->verb;
	if (q == 3)
		pads_worn();
	moved = 1;
}
#ifdef QD_OPEN
/* the texture of a glue on side C, its lines with it */
void tex_wear(int p)
{
	const uint8_t was = qn;
	for (int l = 2 * QD_LANES; l < 3 * QD_LANES; l++)
		off(l);
	wear(2, p);
	ready(2, vw.seed);
	lines(2, vw.seed);
	qn = was;
}
#endif
void qd_init(uint32_t seed)
{
	static const gl_patch Z;
	gl_init(seed ? seed : 1u);
	pt = Z;
	/* (the textures' channel holds a light voice, silent; so does the pads' while they rest) */
	for (int c = 0; c < GL_NCH; c++) {
		pt.ch[c][CP_ACTIVITY] = pt.ch[c][CP_TONE] = pt.ch[c][CP_REGISTER] = 0.5f;
		pt.ch[c][CP_LENGTH] = pt.ch[c][CP_PAN] = pt.ch[c][CP_CHAR] = 0.5f;
		pt.ch[c][CP_LEVEL] = 0.0f;
	}
	pt.g[GP_DELAY] = 0.45f;
	pt.g[GP_REVERB] = 0.45f;
	pt.g[GP_FILTER] = 0.5f;
	pt.g[GP_ROOT] = pt.g[GP_MODE] = pt.g[GP_DRIFT] = pt.g[GP_MOTION] = 0.0f;
	pt.space[GL_SP_REVERB] = GR_CHAMBER;
	pt.space[GL_SP_ECHO] = 6;               /* a dotted eighth */
	pt.space[GL_SP_FLAGS] = GL_FLAG_PINGPONG;
	gl_midi_keep(0xF);                      /* every channel plays only what it is sent */
	now_ms = 0;
	vw.bpm = 96.0f;
	vw.playing = 1;
	stays = stay = 1.0f;
	stopped = 0;
	vw.open = 15;
	fader[0] = fs[0] = 0.45f;
	for (int q = 0; q < QD_QUADS; q++) {
		gain[q] = 1.0f;
		hush[q] = rest_[q] = 0;
		if (q)
			fader[q] = fs[q] = 0.0f;
	}
	qd_light(1);
	tex_init();
	beyond_init();
	room_init(seed);
	drums_init(seed);
	airs_init(seed);
	pads_init(seed);
	saws_init(seed);
	for (int c = 0; c < GL_NCH; c++)
		gl_ch_gain(c, 1.0f);
	for (int l = 0; l < QD_ALL; l++)
		lp[l].off_ms = 0;
	last_hit = 0u - 60000u;
	for (int q = 0; q < QD_QUADS; q++)
		wear(q, 0);
	tick = 0;
	side_init();
	sidec_init();
	scissors = seed ^ 0x1F83D9ABu;
	sea_init(seed);
	recut();
	panel_init();
	vw.step = 0;
	clock_ph = 0;
	start_now = 1;
	parts_from(0);
	roll(seed);
	post();
	gl_play(1);
	gl_fresh(seed ? seed : 1u);
}
void qd_seed(uint32_t seed)
{
	if (sidec.on) {                         /* (its notes are stored) */
		vw.seed = seed;
		return;
	}
	if (side.on) {
		vw.seed = seed;
		side_seed(seed);
		return;
	}
	for (int l = 0; l < QD_ALL; l++)
		off(l);
	roll(seed);                             /* (the key, the chord and the clock go on) */
	sea_seed(seed);
}
void qd_wake(uint32_t seed)
{
	side_init();
	sidec_init();
	qd_seed(seed);
	gl_slow(0);
	ds_slow(0);
	sea_init(seed);
	qd_play(1);
}
void parts_off(void)
{
	for (int l = 0; l < QD_ALL; l++) {
		off(l);
		lp[l].again_ms = 0;
	}
	for (int i = 0; i < QD_LANES; i++)
		second(i, 0);
}
void part_again(int q)
{
	const int p = vw.preset[q];
	if (q == 2)
		wear(q, p);
	else {
		for (int l = q * QD_LANES; l < (q + 1) * QD_LANES; l++)
			off(l);                 /* (while it is still known what they are on) */
		vw.preset[q] = QD_NONE;
		swap_to(q, p);
	}
}
int swap_to(int q, int p)
{
	if (p >= COUNT[q] || p == vw.preset[q])
		return 0;
	if (!deal.later)
		deal_all();
	for (int l = q * QD_LANES; l < (q + 1) * QD_LANES; l++)
		off(l);
	wear(q, p);
	const uint8_t was = qn;
	ready(q, vw.seed);
	qn = was;
	if (deal.at)                            /* (its lines in the next five ms, while it is hushed) */
		deal.wait |= (uint8_t)(1u << q);
	else
		deal_from(q);
	hush[q] = 45;                           /* Glag fades the old voice out over 30 ms */
	rest_[q] = 1;
	return 1;
}
void qd_preset(int q, int p)
{
	if ((unsigned)q < QD_QUADS)
		sea_hold(q, p);
}
void gl_rv_fixed(int on);               /* (glag_space.h, with GL_RV_FIXED) */
void gl_out_fixed(int on);              /* (glag_engine.c, with GL_OUT_FIXED) */
void qd_light(int on_)
{
	vw.light = (uint8_t)(on_ != 0);
	gl_rv_fixed(on_);
	gl_out_fixed(on_);
}
void qd_fader(int f, float v)
{
	if ((unsigned)f >= 4u)
		return;
	vw.real[f] = clamp01(v);
}
void qd_play(int on_)
{
	vw.playing = (uint8_t)(on_ != 0);
	stopped = !vw.playing;
	if (noir.on)
		gl_play(vw.playing);            /* (its players hold their own notes) */
	for (int l = 0; l < QD_ALL && !on_; l++)
		lp[l].again_ms = 0;
	if (!on_)
		guest_leave();                  /* (a held echo rings out) */
}
void qd_hush(void)
{
	qd_play(0);
	stopped = stays < 1.0f;                 /* (their own ends, not the stop's; but what a stop has let fade stays down) */
	if (sidec.on)
		sidec_hush();
	else if (side.on)
		side_hush();
	else
		parts_off();
	saws_end(1.0f);
	vw.open &= (uint8_t)~4u;                /* (the textures go, in 20 ms) */
}
void qd_render(int16_t *lr, uint32_t n, float gain)
{
	for (; n >= GL_SUB; n -= GL_SUB, lr += 2u * GL_SUB) {
		ms();
		beyond_ms(1);
		ds_ms(vw.playing, vw.bpm, clock_ph);
		gl_render(lr, GL_SUB, gain * (sidec.on ? sidec.out : open_.lift));
		if (ds.on)
			ds_add(lr, gain);
	}
}
void qd_skip(uint32_t n)
{
	noir.mute = 1;                          /* (Glag's clock would stand still) */
	while (n--) {
		ms();
		beyond_ms(0);
		ds_ms(vw.playing, vw.bpm, clock_ph);
	}
	noir.mute = 0;
}
const qd_view *qd_look(void) { return &vw; }
static const chord_def *chord_of(int prog, int chord) { const unsigned p = prog == QP_PIVOT ? QP_PIVOT : (unsigned)prog % QD_PROGS; return &PROG(p)[(unsigned)chord % (unsigned)CHORDS_IN(p)]; }
const char *qd_chord_name(int prog, int chord) { return chord_of(prog, chord)->name; }
int qd_chords(int prog) { const unsigned p = prog == QP_PIVOT ? QP_PIVOT : (unsigned)prog % QD_PROGS; return CHORDS_IN(p); }
int qd_chord_bars(int prog, int chord) { return chord_of(prog, chord)->bars; }

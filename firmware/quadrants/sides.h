/* SPDX-License-Identifier: MIT
 * Side B's harbors, a row each (side.c). First pass: rough on purpose. To roll one again is to write it another row.
 * S(x) is x sixteenths. */

/* ---- drums ---- */
enum { DR_NONE, MUTED, MUTED_BODY, GHOST, KICK_SOFT, G_KICK, G_SNARE, G_SNARE_BODY, G_SNARE_2, G_HAT, G_OPEN, G_TOM_LOW, G_TOM_MID, G_TOM_HIGH, G_TOM_TOP };
static const drum_def DR[] = {
	/* kind, which, with, Hz, level, ring, rise, hold, a, b, c, hit */
	/* heard from the next room */
	[MUTED] = {NOISE_, 0, MUTED_BODY, 0, 0.90f, 0.10f, 0.002f, 0.015f, 900.0f, 0.5f, 0.9f, 0},
	[MUTED_BODY] = {BODY_, 0, 0, 158.0f, 0.60f, 0.13f, 0, 0, 0.4f, 0.012f, 0, 0},
	[GHOST] = {NOISE_, 0, 0, 0, 0.70f, 0.06f, 0.003f, 0, 750.0f, 0.4f, 0.9f, 0},
	[KICK_SOFT] = {BODY_, 0, 0, 46.0f, 1.10f, 0.42f, 0, 0, 0.7f, 0.03f, 0, 0.03f},
	/* Off-Kilter City's: dry, even, nothing over 4.5 kHz */
	[G_KICK] = {BODY_, 0, 0, 52.0f, 1.20f, 0.16f, 0, 0, 1.5f, 0.015f, 0, 0.08f},
	[G_SNARE] = {NOISE_, 1, G_SNARE_BODY, 0, 0.42f, 0.04f, 0, 0.045f, 1700.0f, 0, 0.9f, 0},
	[G_SNARE_BODY] = {BODY_, 0, 0, 180.0f, 0.55f, 0.09f, 0, 0, 0.5f, 0.01f, 0, 0},
	[G_SNARE_2] = {NOISE_, 1, 0, 0, 0.45f, 0.05f, 0, 0.02f, 1300.0f, 0, 0.8f, 0},
	[G_HAT] = {NOISE_, 1, 0, 0, 0.17f, 0.025f, 0, 0, 3900.0f, 0, 1.1f, 0},
	[G_OPEN] = {NOISE_, 1, 0, 0, 0.13f, 0.16f, 0.002f, 0.02f, 3700.0f, 0, 1.1f, 0},
	[G_TOM_LOW] = {BODY_, 0, 0, 87.0f, 0.95f, 0.26f, 0, 0, 0.5f, 0.03f, 0, 0.05f},
	[G_TOM_MID] = {BODY_, 0, 0, 110.0f, 0.90f, 0.23f, 0, 0, 0.5f, 0.03f, 0, 0.05f},
	[G_TOM_HIGH] = {BODY_, 0, 0, 147.0f, 0.85f, 0.20f, 0, 0, 0.5f, 0.03f, 0, 0.05f},
	[G_TOM_TOP] = {BODY_, 0, 0, 175.0f, 0.80f, 0.18f, 0, 0, 0.5f, 0.03f, 0, 0.05f},
};
/* the brushes, by Glag's numbers: a soft kick, a tap, a circle */
#define KK 36
#define TP 38
#define CI 41
#define END {0, 0, 0}
#define NONE_AT {{0, 0, 100, 0, 4, NOTHING, 0}, {0, 0, 100, 0, 4, NOTHING, 0}, {0, 0, 100, 0, 4, NOTHING, 0}, {0, 0, 100, 0, 4, NOTHING, 0}, {0, 0, 100, 0, 4, NOTHING, 0}}
#define SILENT {GV_MARIMBA, 0, 0.5f, 0, 0.5f, 0.3f, 0, 0, 0.5f}
#define B_(n) (1u << (n))

/* ---- 0000 Long Notes: seven single notes, each alone on its own loop of 17 to 32 seconds ---- */
static const line_def LONG_NOTES[] = {
	/* where, how, slider, row, enter; lo, hi, vel, gate; loop, first; a, b, c, d; table */
	{K3, ONE, ALWAYS, 9, 0, 0, 0, 84, 42, S(78.7f), S(0), 53, 0, 1, 0, 0},
	{K3, ONE, ALWAYS, 6, 0, 0, 0, 78, 44, S(95.9f), S(9), 64, 0, 1, 0, 0},
	{K3, ONE, ALWAYS, 10, 0, 0, 0, 80, 40, S(113.7f), S(21), 48, 0, 1, 0, 0},
	{AIR, ONE, ALWAYS, 7, 0, 0, 0, 76, 46, S(70.3f), S(34), 59, 0, 1, 0, 0},
	{K3, ONE, ALWAYS, 11, 0, 0, 0, 74, 44, S(104.3f), S(47), 67, 0, 1, 0, 0},
	{AIR, ONE, ALWAYS, 8, 0, 0, 0, 80, 42, S(86.1f), S(58), 57, 0, 1, 0, 0},
	{AIR, ONE, ALWAYS, 5, 0, 0, 0, 70, 38, S(126.2f), S(66), 72, 0, 1, 0, 0},
	{K0, PHRASE, 0, 0, 5, 60, 74, 66, 95, S(88.6f), S(4), 4, 0, 6, 0, 0},
};
/* ---- 0001 Two Hits and a Room: a bass note every 11 beats, a muted snare every 17 ---- */
static const hit ONE_SNARE[] = {{0, MUTED, 100}, END}, GHOSTS[] = {{S(6), GHOST, 60}, {S(7.6f), GHOST, 40}, {S(19), GHOST, 70}, {S(29.5f), GHOST, 45}, END};
static const line_def TWO_HITS[] = {
	{K2, ONE, ALWAYS, 6, 0, 31, 42, 108, 34, S(44), S(0), 0, 0, 0, 0, 0},
	{KIT, HITS, ALWAYS, 3, 0, 0, 0, 100, 0, S(68), S(7), 0, 0, 0, 0, ONE_SNARE},
	{KIT, HITS, 1, 4, 5, 0, 0, 80, 0, S(41.3f), S(16), 0, 0, 0, 0, GHOSTS},
	{K0, PHRASE, 0, 0, 5, 51, 67, 74, 80, S(59.3f), S(12), 3, 1, 4, 0, 0},
	{K3, CHORD, 2, 9, 5, 48, 63, 78, 72, S(117.7f), S(0), 2, 3, 0, 4, 0},
};
/* ---- 0010 Tide: two loops of chords, 46 and 29 seconds, that are all swell; and what is under them ---- */
static const hit FAR_BRUSH[] = {{0, CI, 100}, {S(8.4f), CI, 70}, {S(16.9f), CI, 90}, END};
static const line_def TIDE[] = {
	{K3, CHORD, 2, 9, 0, 46, 65, 92, 112, S(171.7f), S(0), 2, 4, 0, 4, 0},
	{K2, CHORD, 2, 6, 0, 55, 72, 80, 112, S(108.2f), S(14), 2, 3, 1, 4, 0},
	{AIR, SET_OFF, ALWAYS, 10, 0, 32, 43, 62, 0, S(80), 0, 0, 100, 2, 0, 0},
	{K0, PHRASE, 0, 0, 5, 46, 63, 82, 96, S(97.3f), S(8), 4, 0, 9, 0, 0},
	{K1, HITS, 1, 3, 5, 0, 0, 74, 0, S(53.5f), S(5), 0, 0, 0, 0, FAR_BRUSH},
};
/* ---- 0011 Murk: a call and a lower answer, seven bars and nine ---- */
static const hit ONE_KICK[] = {{0, KICK_SOFT, 100}, END};
static const line_def MURK[] = {
	{K3, CHORD, 2, 9, 0, 42, 58, 96, 40, S(112), S(0), 2, 3, 0, 4, 0},
	{K2, CHORD, 2, 6, 0, 36, 51, 88, 32, S(144), S(23), 2, 2, 0, 0, 0},
	{K0, PHRASE, 0, 0, 5, 46, 62, 84, 92, S(83.3f), S(10), 4, 0, 6, 0, 0},
	{KIT, HITS, 1, 3, 5, 0, 0, 100, 0, S(32), S(0), 0, 0, 0, 0, ONE_KICK},
};
/* ---- 0100 Brush Hands: a circle, taps and a soft kick, on loops of 16, 13 and 21 beats ---- */
static const hit CIRCLES[] = {{0, CI, 100}, {S(8), CI, 80}, {S(16), CI, 96}, {S(24), CI, 76}, {S(32), CI, 100}, {S(40), CI, 80}, {S(48), CI, 96}, {S(56), CI, 70}, END};
static const hit TAPS[] = {{S(4), TP, 92}, {S(10.7f), TP, 38}, {S(12), TP, 80}, {S(20), TP, 96}, {S(26.7f), TP, 34}, {S(28), TP, 84}, {S(36), TP, 90}, {S(43), TP, 40}, {S(44), TP, 82}, {S(50.7f), TP, 44}, END};
static const hit FELT[] = {{0, KK, 96}, {S(14.6f), KK, 58}, {S(32), KK, 90}, {S(48), KK, 74}, {S(58.7f), KK, 54}, {S(64), KK, 88}, END};
static const line_def BRUSH_HANDS[] = {
	{K1, HITS, 1, 3, 0, 0, 0, 84, 0, S(64), S(0), 0, 0, 0, 2, CIRCLES},
	{K1, HITS, 1, 4, 0, 0, 0, 92, 0, S(52), S(0), 0, 0, 0, 1, TAPS},
	{K1, HITS, 1, 5, 0, 0, 0, 96, 0, S(84), S(0), 0, 0, 0, 0, FELT},
	{K2, WALK, 0, 6, 5, 33, 44, 100, 42, S(140), S(0), 4, 0, 0, 4, 0},
	{K3, CHORD, 2, 9, 5, 50, 65, 72, 75, S(37.3f), S(6), 1, 3 | ROOTLESS, 0, 0, 0},
};
/* ---- 0101 Geiger: the Kit by chance, in 5, 7 and 11 ---- */
static const line_def GEIGER[] = {
	{K1, CHANCE, 1, 3, 0, 36, 45, 104, 50, S(10), S(0), 5, 44, 0, 0, 0},
	{K1, CHANCE, 1, 4, 0, 39, 38, 84, 50, S(14), S(0), 7, 32, 0, 0, 0},
	{K1, CHANCE, 1, 5, 0, 42, 44, 72, 50, S(11), S(0), 11, 24, 0, 0, 0},
	{K0, SET_OFF, 0, 0, 5, 40, 57, 100, 0, S(4), 0, 0, 62, 0, 0, 0},
	{K3, SET_OFF, 2, 9, 5, 50, 69, 84, 0, S(22), 0, 2, 45, 1, 4, 0},
};
/* ---- 0111 Black Hour: brushes in circles, a chord with no root, and whole bars of nothing ---- */
static const hit TWO_BARS[] = {{0, CI, 100}, {S(8), CI, 74}, {S(16), CI, 88}, {S(24), CI, 60}, END};
static const line_def BLACK_HOUR[] = {
	{K3, CHORD, 2, 9, 0, 48, 65, 84, 62, S(192), S(0), 4, 4 | ROOTLESS, 0, 4, 0},
	{K1, HITS, 1, 3, 0, 0, 0, 80, 0, S(48), S(0), 0, 0, 0, 0, TWO_BARS},
	{K2, SET_OFF, 0, 6, 5, 31, 42, 104, 0, S(27), 0, 0, 100, 2, 0, 0},
	{K0, PHRASE, 0, 0, 30, 55, 72, 74, 94, S(101.3f), S(8), 4, 0, 5, 0, 0},
};
/* ---- 1000 Glass, Lower: vibes in 11 and 17 eighths, and a ribbon two octaves under them ---- */
static const hit SLOW_BRUSH[] = {{0, CI, 100}, {S(10), CI, 76}, {S(12), TP, 50}, {S(20), CI, 90}, {S(30.7f), TP, 44}, END};
static const line_def GLASS[] = {
	{K0, CHANCE, 0, 0, 0, 52, 67, 92, 220, S(22), S(0), 11, 42, 1, 0, 0},
	{K0, CHANCE, 0, 1, 0, 55, 71, 80, 220, S(34), S(6), 17, 32, 1, 0, 0},
	{K2, ANSWER, 0, 6, 0, 33, 50, 100, 85, S(57.3f), S(26), 0, 3, 24, 0, 0},
	{K1, HITS, 1, 3, 5, 0, 0, 80, 0, S(40.7f), S(0), 0, 0, 0, 0, SLOW_BRUSH},
	{K3, CHORD, 2, 9, 5, 52, 66, 76, 70, S(46.7f), S(0), 1, 3, 0, 0, 0},
};
/* ---- 1001 Upright, Alone: it walks into each chord, on a loop of eight bars and a third ---- */
static const hit ONE_CIRCLE[] = {{0, CI, 100}, END};
static const line_def UPRIGHT[] = {
	{K2, WALK, ALWAYS, 6, 0, 28, 40, 108, 56, S(133.333f), S(0), 4, 1, 0, 4, 0},
	{K0, PHRASE, 0, 0, 0, 56, 71, 76, 92, S(176), S(18), 5, 0, 5, 0, 0},
	{K1, HITS, 1, 3, 5, 0, 0, 76, 0, S(61.3f), S(4), 0, 0, 0, 0, ONE_CIRCLE},
	{K3, CHORD, 2, 9, 5, 49, 63, 64, 85, S(47.3f), S(9), 1, 3 | ROOTLESS, 0, 0, 0},
};
/* ---- 1101 Off-Kilter City: a groove that was given, note for note. Its notes are in groove.h ---- */
#include "groove.h"
static const line_def CITY[] = {
	/* (b: how loud, % ; c: semitones; d: a note's longest, in tenths of a second) */
	{K2, TABLE, ALWAYS, 6, 0, 0, 0, 100, 0, S(129.333f), S(0), sizeof G_BASS / sizeof *G_BASS, 0, 0, 0, G_BASS},
	{K1, TABLE, ALWAYS, 7, 0, 0, 0, 62, 0, S(129.333f), S(0), sizeof G_BASS / sizeof *G_BASS, 0, 12, 2, G_BASS},
	{KIT, TABLE, 1, 3, 0, 0, 0, 100, 0, S(80), S(0), sizeof G_DRUMS / sizeof *G_DRUMS, 0, 0, 0, G_DRUMS},
	{K0, TABLE, 0, 0, 0, 0, 0, 90, 0, S(160), S(77.7f), sizeof G_FLUTE / sizeof *G_FLUTE, 0, 0, 0, G_FLUTE},
};

/* ---- the descents (descents.c) play themselves; these are what a slider brings ---- */
static const line_def FAR_TRUMPET[] = {{K0, PHRASE, 0, 0, 5, 52, 67, 72, 94, S(101.3f), S(8), 4, 0, 5, 0, 0}};
static const line_def A_CIRCLE[] = {{K1, HITS, 1, 3, 5, 0, 0, 78, 0, S(53.5f), S(5), 0, 0, 0, 0, FAR_BRUSH}};

#define LINES_OF(x) sizeof x / sizeof *x, x
static const side_row SIDES[QD_HARBORS] = {
	[0x0] = {.name = "Long Notes", .scale = "Lydian", .key = 5, .prog = 19, .bpm = 60, .n = 8, .line = LONG_NOTES, .lead = NO, .air = AIR_CHOIR, .echo = 1,
		.delay = 0.42f, .calm = 1, .verb = 0.66f, .hammer = 0.8f, .mask = 0xAD5,
		.ch = {{GV_VIBES, 0.50f, 0.34f, 0.15f, 0.8f, 0.3f, 0.35f, 0.60f, 0.60f}, SILENT, SILENT, {GV_CHOIR, 0.46f, 0.24f, 0.18f, 0.8f, 0.3f, 0.20f, 0.75f, 0.62f}},
		.at = {{B_(2) | B_(3) | B_(4) | B_(5) | B_(6) | B_(7), -12, 100, 0, 8, NOTHING, 0}, {B_(3) | B_(4) | B_(6), 0, 100, 0, 4, NOTHING, 0}, {B_(4), 0, 100, 0, 4, NOTHING, 0},
			{0, 0, 100, 0, 4, LOCK, 2 << 4 | 4}, {0, 0, 100, 0, 5, LOCK, 1 << 4 | 0}}},
	[0x1] = {.name = "Two Hits and a Room", .scale = "Aeolian", .key = 0, .prog = 8, .bpm = 58, .n = 5, .line = TWO_HITS, .lead = 4, .bass = B_(0), .echo = GL_ECHO_STRING,
		.delay = 0.62f, .calm = 1, .verb = 0.52f, .hammer = 0, .mask = 0x5AD,
		.ch = {{GV_EP, 0.34f, 0.34f, 0.15f, 0.6f, 0.3f, 0.35f, 0.55f, 0.58f}, SILENT, {GV_UPRIGHT, 0.95f, 0.45f, 0.08f, 0.6f, 0.4f, 0.55f, 0.35f, 0.5f}, {GV_SWELL, 0.24f, 0.16f, 0.12f, 0.6f, 0.3f, 0.10f, 0.60f, 0.46f}},
		.bus = {{0.40f, 0.48f, 0.80f, 0.60f}, {0.34f, 0.24f, 0.50f, 0.55f}, {0}},
		.at = {{0, 0, 100, 0, 4, EAT, 0}, {0, 0, 100, 0, 4, EAT, 22}, {0, 0, 100, 0, 4, EAT, 55}, {0, 0, 100, 0, 4, NOTHING, 0}, {0, 0, 100, 0, 4, LOCK_GAP, 1 << 4 | 0}}},
	[0x2] = {.name = "Tide", .scale = "Aeolian", .key = 3, .prog = 0, .bpm = 56, .n = 5, .line = TIDE, .lead = 0, .bass = B_(2), .air = AIR_GLASS, .echo = 3,
		.delay = 0.35f, .calm = 1, .verb = 0.55f, .mask = 0x5AD,
		.ch = {{GV_CELLO, 0.50f, 0.34f, 0.15f, 0.7f, 0.4f, 0.20f, 0.50f, 0.42f}, {GV_BRUSH, 0.90f, 0.30f, 0.10f, 0.6f, 0.4f, 0.10f, 0.85f, 0.60f}, {GV_PROPHET, 0.55f, 0.34f, 0.20f, 0.6f, 0.4f, 0.25f, 0.50f, 0.36f}, {GV_PROPHET, 0.70f, 0.30f, 0.20f, 0.7f, 0.4f, 0.15f, 0.45f, 0.62f}},
		.at = {{B_(0) | B_(1) | B_(3) | B_(4), 0, 100, 0, 4, NOTHING, 0}, {B_(1) | B_(3) | B_(4), 0, 60, 0, 4, NOTHING, 0}, {B_(1), 0, 100, 0, 4, NOTHING, 0},
			{0, 0, 100, 0, 4, SWELLS, 32}, {0, 0, 100, 0, 4, SWELLS, 16}}},
	[0x3] = {.name = "Murk", .scale = "Hungarian minor", .key = 6, .prog = 20, .bpm = 50, .n = 4, .line = MURK, .lead = 0, .echo = 2,
		.delay = 0.35f, .calm = 1, .verb = 0.46f, .mask = 0x9CD, .dirt = 0.35f,
		.ch = {{GV_SAX, 0.30f, 0.28f, 0.12f, 0.6f, 0.4f, 0.35f, 0.55f, 0.56f}, SILENT, {GV_PROPHET, 1.10f, 0.16f, 0.10f, 0.5f, 0.4f, 0.15f, 0.40f, 0.38f}, {GV_PROPHET, 1.15f, 0.20f, 0.12f, 0.5f, 0.4f, 0.20f, 0.42f, 0.60f}},
		.bus = {{0.50f, 0.50f, 0.05f, 0.25f}, {0}, {0}},
		.at = {{0, -2, 100, 0, 5, SINK, 3}, {0, -1, 100, 0, 5, SINK, 2}, {0, -1, 100, 0, 4, SINK, 1}, {0, 0, 100, 0, 5, CHOP, 1}, {0, 0, 100, 0, 6, CHOP, 2}}},
	[0x4] = {.name = "Brush Hands", .scale = "Aeolian", .key = 10, .prog = 22, .bpm = 62, .n = 5, .line = BRUSH_HANDS, .lead = 3, .bass = B_(3), .echo = 0, .late = 14,
		.delay = 0.25f, .verb = 0.40f, .mask = 0x5AD,
		.ch = {SILENT, {GV_BRUSH, 2.90f, 0.42f, 0.12f, 0.5f, 0.4f, 0.08f, 0.32f, 0.54f}, {GV_UPRIGHT, 0.85f, 0.42f, 0.08f, 0.6f, 0.4f, 0.0f, 0.20f, 0.5f}, {GV_RHODES, 0.55f, 0.28f, 0.14f, 0.7f, 0.3f, 0.15f, 0.42f, 0.40f}},
		.at = {{B_(1) | B_(2) | B_(3) | B_(4), 0, 100, 66, 4, NOTHING, 0}, {B_(2), 0, 100, 44, 4, NOTHING, 0}, {0, 0, 100, 22, 4, NOTHING, 0}, {0, 0, 100, 0, 4, ROLL, 2}, {0, 0, 100, 0, 4, ROLL, 1}}},
	[0x5] = {.name = "Geiger", .scale = "Phrygian", .key = 11, .prog = 4, .bpm = 100, .n = 5, .line = GEIGER, .lead = NO, .every = 8, .echo = 6, .gaps = 5,
		.delay = 0.48f, .calm = 1, .verb = 0.38f, .mask = 0x5AB,
		.ch = {{GV_KOTO, 0.45f, 0.30f, 0.14f, 0.5f, 0.3f, 0.30f, 0.32f, 0.44f}, {GV_KIT, 0.60f, 0.40f, 0.12f, 0.45f, 0.5f, 0.12f, 0.24f, 0.52f}, SILENT, {GV_PAD, 0.30f, 0.34f, 0.20f, 0.6f, 0.3f, 0.20f, 0.50f, 0.5f}},
		.at = {{0, 0, 22, 0, 16, NOTHING, 0}, {0, 0, 40, 0, 12, NOTHING, 0}, {0, 0, 65, 0, 8, NOTHING, 0}, {0, 0, 50, 0, 4, ANEW, 1}, {0, 0, 34, 0, 4, ANEW, 2}}},
	[0x7] = {.name = "Black Hour", .scale = "Aeolian", .key = 7, .prog = 6, .bpm = 44, .n = 4, .line = BLACK_HOUR, .lead = 0, .bass = B_(2), .echo = 1, .late = 10,
		.delay = 0.30f, .verb = 0.46f,
		.ch = {{GV_TRUMPET, 0.36f, 0.26f, 0.12f, 0.6f, 0.4f, 0.35f, 0.80f, 0.64f}, {GV_BRUSH, 1.80f, 0.36f, 0.10f, 0.5f, 0.4f, 0.0f, 0.36f, 0.56f}, {GV_UPRIGHT, 0.90f, 0.40f, 0.08f, 0.6f, 0.4f, 0.0f, 0.20f, 0.5f}, {GV_RHODES, 0.78f, 0.28f, 0.14f, 0.8f, 0.3f, 0.12f, 0.45f, 0.42f}},
		.at = {{0, 0, 100, 0, 4, GAP, 6}, {0, 0, 100, 0, 4, GAP, 5}, {0, 0, 100, 0, 4, GAP, 4}, {0, 0, 100, 0, 4, GAP, 2}, {0, 0, 100, 0, 4, GAP, 1}}},
	[0x8] = {.name = "Glass, Lower", .scale = "Hiraj\xc5\x8dshi", .key = 4, .prog = 21, .bpm = 72, .n = 5, .line = GLASS, .lead = NO, .every = 12, .echo = 0,
		.delay = 0.40f, .calm = 1, .verb = 0.48f,
		.ch = {{GV_VIBES, 0.72f, 0.32f, 0.14f, 0.7f, 0.3f, 0.28f, 0.45f, 0.58f}, {GV_BRUSH, 1.60f, 0.36f, 0.10f, 0.5f, 0.4f, 0.0f, 0.40f, 0.46f}, {GV_RIBBON, 0.90f, 0.22f, 0.12f, 0.6f, 0.4f, 0.25f, 0.35f, 0.42f}, {GV_GLOW, 0.45f, 0.26f, 0.14f, 0.7f, 0.3f, 0.25f, 0.55f, 0.5f}},
		.at = {{B_(0) | B_(1), 0, 100, 0, 8, LATER, 12}, {0, 0, 80, 0, 5, LATER, 8}, {0, 0, 100, 0, 4, LATER, 4}, {0, 0, 100, 0, 4, CANON, 4}, {0, 0, 100, 0, 4, CANON, 2}}},
	[0x9] = {.name = "Upright, Alone", .scale = "Aeolian", .key = 1, .prog = 23, .bpm = 48, .n = 4, .line = UPRIGHT, .lead = 0, .bass = B_(0), .echo = 1, .late = 8,
		.delay = 0.28f, .calm = 1, .verb = 0.44f, .mask = 0x5AD,
		.ch = {{GV_TRUMPET, 0.36f, 0.24f, 0.12f, 0.6f, 0.4f, 0.35f, 0.85f, 0.66f}, {GV_BRUSH, 1.60f, 0.34f, 0.10f, 0.5f, 0.4f, 0.0f, 0.42f, 0.40f}, {GV_UPRIGHT, 1.00f, 0.44f, 0.10f, 0.7f, 0.4f, 0.0f, 0.24f, 0.5f}, {GV_RHODES, 0.50f, 0.24f, 0.14f, 0.8f, 0.3f, 0.20f, 0.55f, 0.40f}},
		.at = {{0, 0, 100, 0, 8, BOW, 0}, {0, 0, 100, 0, 8, NOTHING, 0}, {0, 0, 100, 0, 6, NOTHING, 0}, {0, 0, 100, 0, 4, WALKS, 8}, {0, 0, 100, 0, 4, WALKS, 4}}},
#ifdef QD_DESCENTS
#define BARE {SILENT, SILENT, SILENT, SILENT}
#define SPACE .lead = NO, .echo = 6, .delay = 0.45f, .verb = 0.50f, .at = NONE_AT
	[0x6] = {.name = "Canvas Room at Closing", .scale = "Dorian", .key = 2, .prog = 0, .bpm = 84, .mask = 0x6AD, .ds = 1 + 4, .key2 = 9, .mask2 = 0x6AD, SPACE, .n = 1, .line = FAR_TRUMPET,
		.ch = {{GV_TRUMPET, 0.70f, 0.26f, 0.12f, 0.6f, 0.4f, 0.40f, 0.80f, 0.62f}, SILENT, SILENT, SILENT}},
	[0xA] = {.name = "Glass Tower, Lamp Lit", .scale = "Ionian", .key = 2, .prog = 0, .bpm = 112, .mask = 0xAB5, .ds = 1 + 3, .key2 = 11, .mask2 = 0x5AD, SPACE, .n = 1, .line = A_CIRCLE,
		.ch = {SILENT, {GV_BRUSH, 2.40f, 0.32f, 0.10f, 0.6f, 0.4f, 0.10f, 0.75f, 0.60f}, SILENT, SILENT}},
	[0xB] = {.name = "The Sequencer Sleeps", .scale = "Phrygian", .key = 4, .prog = 0, .bpm = 104, .mask = 0x5AB, .ds = 1 + 1, .key2 = 9, .mask2 = 0x5AD, SPACE, .hammer = 1.7f, .ch = BARE},
	[0xC] = {.name = "Rain Comes In", .scale = "Dorian", .key = 5, .prog = 0, .bpm = 96, .mask = 0x6AD, .ds = 1 + 5, .key2 = 0, .mask2 = 0x5AD, SPACE, .ch = BARE},
	[0xE] = {.name = "Dub Goes Under", .scale = "Aeolian", .key = 9, .prog = 0, .bpm = 74, .mask = 0x5AD, .ds = 1 + 2, .key2 = 5, .mask2 = 0x5AD, SPACE, .ch = BARE},
	[0xF] = {.name = "Last Ferry Home", .scale = "Aeolian", .key = 7, .prog = 0, .bpm = 75, .mask = 0x5AD, .ds = 1 + 0, .key2 = 7, .mask2 = 0x5AD, SPACE, .ch = BARE},
#endif
	[0xD] = {.name = "Off-Kilter City", .scale = "Aeolian", .key = 9, .prog = 0, .bpm = 102, .n = 4, .line = CITY, .lead = NO, .bass = B_(0) | B_(1), .echo = 7,
		.delay = 0.20f, .verb = 0.34f, .room = 0.30f, .mask = 0x5AD,
		.ch = {{GV_FLUTE, 0.26f, 0.55f, 0.15f, 0.6f, 0.7f, 0.15f, 0.62f, 0.56f}, {GV_UPRIGHT, 0.34f, 0.60f, 0.10f, 0.3f, 0.5f, 0.0f, 0.10f, 0.5f}, {GV_UPRIGHT, 0.75f, 0.46f, 0.08f, 0.6f, 0.4f, 0.0f, 0.10f, 0.5f}, SILENT},
		.bus = {{0.225f, 0.225f, 0.0f, 0.02f}, {0}, {0}},
		.at = {{B_(2) | B_(3) | B_(1), 0, 100, 0, 5, FAR, 100}, {B_(2), 0, 100, 0, 4, FAR, 100}, {0, 0, 100, 0, 4, FAR, 60}, {0, 0, 100, 0, 4, CUT, 64}, {0, 0, 100, 0, 4, CUT, 32}}},
};
#ifdef QD_DESCENTS
/* side A's harbors that a descent plays, in place of their own parts: 0110 (Dub before) and 0111 (Heavy dub) */
static const side_row AT_A[] = {
	{.name = "Glass Tower, Lamp Lit", .scale = "Ionian", .key = 2, .prog = 0, .bpm = 112, .mask = 0xAB5, .ds = 1 + 7, .key2 = 11, .mask2 = 0x5AD, SPACE, .ch = BARE},
	{.name = "Last Ferry Home", .scale = "Aeolian", .key = 7, .prog = 0, .bpm = 75, .mask = 0x5AD, .ds = 1 + 6, .key2 = 7, .mask2 = 0x5AD, SPACE, .ch = BARE},
};
#endif

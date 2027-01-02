/* SPDX-License-Identifier: MIT
 * The kits made of light drums (drums.c): one for each of six harbors with drums, and one for each harbor without, for
 * when F2 comes up there. A kit is a preset of the percussion's like any other (percs.c has the rest): three lines, F2
 * bringing them in one after another. No two share a rhythm, and hardly any a sound.
 *
 * A groove's numbers say how full the bar must be before a step plays: 0 always and hard, 1 to 98, 99 never; 100 more,
 * the same with the line's softer sound. */
#include "qd_core.h"
#ifdef QD_TUNE
#include "tune.h"
#endif
#define F fs[1]
#define A 3

/* ---- the sounds ---- */
enum { NO_, KICK_LOW, SKIN_LOW, SKIN_HIGH, SKIN_SOFT, LITTLE_BELL, KICK_HARD, RUNG, RUNG_LONG, SIZZLE, THUMP, GATED, SNAP_, HISS, BACKWARDS_HISS,
       BEADS, CRACK, TWANG, GROWL, HEART, HEART_SOFT, HAND, HAND_HIGH, MARACA, MARACA_SOFT, KICK_CLEAN, SNARE_BODY, SNARE, SNARE_SOFT, HAT,
       TAMBOURINE, DRIP, DRIP_LONG, BLOW, IRON, IRON_SMALL, SCRAPE, BREATH, WAVES, DUST, LOW_DRUM, SWELL, TICK_SKIN, TICK_BELL,
       LAND, LAND_HIGH, TAP_SOFT, BELL, JINGLE, STRING_DRUM, STRING_LOW, BRUSH };
enum { SKIN, BAR, BELLS, METAL };
enum { LOW, BAND, HIGH };
static const drum_def SND[] = {
	/* kind, which, with, Hz (0: the note), level, ring, rise, hold, a, b, c, hit */
	/* Bells and skins */
	[KICK_LOW] = {BODY_, 0, 0, 0, 0.81f, 0.45f, 0, 0, 0.9f, 0.03f, 0, 0.10f},
	[SKIN_LOW] = {MODES_, SKIN, 0, 0, 0.945f, 0.50f, 0, 0, 0.75f, 0, 0, 0.22f},
	[SKIN_HIGH] = {MODES_, SKIN, 0, 0, 0.769f, 0.20f, 0, 0, 0.95f, 0, 0, 0.30f},
	[SKIN_SOFT] = {MODES_, SKIN, 0, 0, 0.52f, 0.12f, 0, 0, 0.6f, 0, 0, 0.15f},
	[LITTLE_BELL] = {MODES_, BELLS, 0, 0, 0.216f, 1.10f, 0, 0, 0.7f, 0, 0, 0.05f},
	/* Parts taking turns: a rungler */
	[KICK_HARD] = {BODY_, 0, 0, 0, 1.29f, 0.24f, 0, 0, 3.5f, 0.012f, 0, 0.35f},
	[RUNG] = {RUNGLER_, 0, 0, 0, 1.12f, 0.20f, 0, 0, 1.37f, 7.0f, 0.35f, 0},
	[RUNG_LONG] = {RUNGLER_, 0, 0, 0, 1.09f, 0.55f, 0, 0, 0.71f, 11.0f, 0.22f, 0},
	[SIZZLE] = {NOISE_, HIGH, 0, 0, 0.056f, 0.05f, 0, 0.004f, 5200.0f, 0, 1.0f, 0},
	/* Heavy dub: noise and nothing else */
	[THUMP] = {NOISE_, LOW, 0, 0, 8.67f, 0.012f, 0, 0.004f, 1.0f, 0.8f, 0.055f, 0},
	[GATED] = {NOISE_, BAND, 0, 0, 0.832f, 0.045f, 0, 0.105f, 1250.0f, 0.5f, 0.85f, 0},
	[SNAP_] = {NOISE_, BAND, 0, 0, 1.33f, 0.05f, 0, 0, 1900.0f, 0.6f, 0.7f, 0},
	[HISS] = {NOISE_, HIGH, 0, 0, 0.224f, 0.045f, 0, 0, 4800.0f, 0, 0.9f, 0},
	[BACKWARDS_HISS] = {NOISE_, HIGH, 0, 0, 0.0832f, 0.012f, 0.16f, 0, 3400.0f, 0.5f, 0.8f, 0},
	/* Everything: eight of them, one for each neighbourhood of a cell */
	[BEADS] = {SHAKER_, 0, 0, 0, 0.15f, 0.06f, 0.01f, 0.01f, 2600.0f, 4300.0f, 0.93f, 0},
	[CRACK] = {NOISE_, BAND, 0, 0, 0.79f, 0.13f, 0, 0.004f, 2100.0f, 0.5f, 0.8f, 0},
	[TWANG] = {STRING_, 0, 0, 0, 0.81f, 0.35f, 0, 0, 0.80f, 0, 0, 0},
	[GROWL] = {GENDY_, 0, 0, 0, 0.93f, 0.30f, 0, 0, 0.35f, 0, 0, 0},
	/* Dub: hands on skins */
	[HEART] = {BODY_, 0, HAND, 0, 1.15f, 0.55f, 0, 0, 0.35f, 0.04f, 0, 0.04f},
	[HEART_SOFT] = {BODY_, 0, 0, 0, 0.90f, 0.30f, 0, 0, 0.25f, 0.03f, 0, 0.02f},
	[HAND] = {MODES_, SKIN, 0, 0, 0.55f, 0.26f, 0, 0, 0.65f, 0, 0, 0.12f},
	[HAND_HIGH] = {MODES_, SKIN, 0, 0, 0.48f, 0.13f, 0, 0, 1.0f, 0, 0, 0.35f},
	[MARACA] = {SHAKER_, 0, 0, 0, 0.074f, 0.05f, 0.012f, 0.012f, 3400.0f, 5200.0f, 0.88f, 0},
	[MARACA_SOFT] = {SHAKER_, 0, 0, 0, 0.071f, 0.04f, 0.02f, 0.008f, 2400.0f, 5000.0f, 0.88f, 0},
	/* City pop: a clean machine */
	[KICK_CLEAN] = {BODY_, 0, 0, 51.0f, 1.60f, 0.26f, 0, 0, 1.8f, 0.018f, 0, 0.12f},
	[SNARE_BODY] = {BODY_, 0, 0, 186.0f, 0.63f, 0.11f, 0, 0, 0.5f, 0.01f, 0, 0},
	[SNARE] = {NOISE_, BAND, SNARE_BODY, 0, 0.42f, 0.03f, 0, 0.085f, 2500.0f, 0, 1.1f, 0},
	[SNARE_SOFT] = {NOISE_, BAND, 0, 0, 0.64f, 0.05f, 0, 0, 2700.0f, 0, 1.0f, 0},
	[HAT] = {NOISE_, HIGH, 0, 0, 0.080f, 0.028f, 0, 0, 5500.0f, 0, 1.0f, 0},
	[TAMBOURINE] = {SHAKER_, 0, 0, 0, 0.34f, 0.10f, 0.004f, 0.02f, 900.0f, 7600.0f, 0.95f, 0},
	/* Room tone: drops of water */
	[DRIP] = {BODY_, 0, 0, 0, 0.64f, 0.11f, 0, 0, -0.55f, 0.022f, 0, 0},
	[DRIP_LONG] = {BODY_, 0, 0, 0, 0.53f, 0.28f, 0, 0, -0.40f, 0.05f, 0, 0},
	/* Hammer room: iron answers */
	[BLOW] = {BODY_, 0, IRON, 0, 0.80f, 0.40f, 0, 0, 0.8f, 0.03f, 0, 0.25f},
	[IRON] = {MODES_, METAL, 0, 0, 0.14f, 1.50f, 0, 0, 0.95f, 0, 0, 0.10f},
	[IRON_SMALL] = {MODES_, METAL, 0, 0, 0.17f, 0.80f, 0, 0, 1.0f, 0, 0, 0.12f},
	[SCRAPE] = {NOISE_, BAND, 0, 0, 0.16f, 0.10f, 0.09f, 0, 2300.0f, 0.7f, 0.25f, 0},
	/* Off-world: breath */
	[BREATH] = {NOISE_, BAND, 0, 0, 0.21f, 1.10f, 0.80f, 0.10f, 2.0f, 0, 0.10f, 0},
	[WAVES] = {SHAKER_, 0, 0, 0, 0.092f, 0.90f, 0.70f, 0, 1300.0f, 3600.0f, 0.90f, 0},
	[DUST] = {SHAKER_, 0, 0, 0, 0.71f, 0.05f, 0, 0.01f, 500.0f, 6200.0f, 0.95f, 0},
	/* Doom: one low drum, and a cymbal that swells into the bar */
	[LOW_DRUM] = {BODY_, 0, 0, 0, 1.06f, 1.50f, 0, 0, 0.5f, 0.07f, 0, 0.06f},
	[SWELL] = {NOISE_, HIGH, 0, 0, 0.070f, 1.40f, 2.3f, 0, 2600.0f, 0.6f, 0.6f, 0},
	/* Clashing loops: each loop has something to tick on */
	[TICK_SKIN] = {MODES_, SKIN, 0, 0, 0.69f, 0.09f, 0, 0, 0.9f, 0, 0, 0.20f},
	[TICK_BELL] = {MODES_, BELLS, 0, 0, 0.32f, 0.16f, 0, 0, 0.9f, 0, 0, 0},
	/* Bouncing: the balls land */
	[LAND] = {MODES_, SKIN, 0, 0, 0.76f, 0.28f, 0, 0, 0.8f, 0, 0, 0.25f},
	[LAND_HIGH] = {MODES_, SKIN, 0, 0, 0.65f, 0.15f, 0, 0, 0.9f, 0, 0, 0.30f},
	/* Lush arps: bells and a tambourine */
	[TAP_SOFT] = {MODES_, SKIN, 0, 0, 0.86f, 0.22f, 0, 0, 0.45f, 0, 0, 0.05f},
	[BELL] = {MODES_, BELLS, 0, 0, 0.18f, 1.40f, 0, 0, 0.75f, 0, 0, 0.03f},
	[JINGLE] = {SHAKER_, 0, 0, 0, 0.77f, 0.14f, 0.01f, 0.02f, 420.0f, 6800.0f, 0.97f, 0},
	/* Doom strums: the strum raked over drums strung like harps */
	[STRING_DRUM] = {STRING_, 0, 0, 0, 0.87f, 0.80f, 0, 0, 0.93f, 0, 0, 0},
	[STRING_LOW] = {STRING_, 0, 0, 0, 0.96f, 0.70f, 0, 0, 0.72f, 0, 0, 0},
	[BRUSH] = {NOISE_, BAND, 0, 0, 0.21f, 0.35f, 0.30f, 0, 1500.0f, 0.8f, 0.7f, 0},
};

/* ---- the kits ---- */
enum { GROOVE_, DICE_, WEAVE_, CELLS_, FOLLOW_ };
typedef struct {
	uint8_t how, bar;               /* what decides its hits; steps a bar */
	struct {
		uint8_t snd, other;     /* its sound, and the softer one */
		uint8_t hits, gap;      /* each hit so many, the first gap in ms */
		float left, right, echo, verb;
	} lane[QD_LANES];
	uint8_t groove[QD_LANES][16];
} kit_def;
#define SOME 100
const lane_def KIT_LINES[QD_LIGHT][QD_LANES] = {
	{{12, 1, 45, 1, 5, 0, 0.04f, 0.10f, 1.00f, 0.20f, 0.90f}, {12, 1, 57, 5, 6, 0, 0.14f, 0.40f, 0.90f, 0.20f, 0.95f}, {12, 1, 84, 5, 7, 0, 0.45f, 0.75f, 0.80f, 0.10f, 0.80f}},
	{{16, 1, 36, 1, 5, 0, 0.04f, 0.10f, 1.00f, 0.15f, 0.75f}, {16, 1, 45, 5, 6, 0, 0.10f, 0.35f, 0.95f, 0.15f, 0.80f}, {16, 1, 60, 1, 4, 0, 0.30f, 0.60f, 0.85f, 0.15f, 0.70f}},
	{{16, 1, 36, 1, 5, 0, 0.04f, 0.10f, 1.00f, 0.10f, 0.70f}, {16, 1, 48, 1, 6, 0, 0.12f, 0.35f, 1.00f, 0.05f, 0.75f}, {12, 1, 60, 1, 4, 0, 0.25f, 0.60f, 0.85f, 0.15f, 0.75f}},
	{{16, 1, 45, 1, 5, 0, 0.04f, 0.10f, 1.00f, 0.25f, 0.85f}, {16, 1, 57, 5, 6, 0, 0.14f, 0.42f, 0.90f, 0.20f, 0.80f}, {16, 1, 72, 5, 4, 0, 0.35f, 0.70f, 0.80f, 0.15f, 0.70f}},
	{{16, 1, 36, 1, 5, 0, 0.04f, 0.10f, 1.00f, 0.15f, 0.70f}, {16, 1, 57, 3, 6, 0, 0.12f, 0.40f, 0.95f, 0.15f, 0.75f}, {16, 1, 60, 1, 4, 0, 0.25f, 0.55f, 0.80f, 0.30f, 0.90f}},
	{{16, 1, 36, 1, 5, 0, 0.04f, 0.10f, 1.00f, 0.15f, 0.75f}, {16, 1, 52, 1, 6, 0, 0.12f, 0.35f, 0.95f, 0.05f, 0.70f}, {16, 1, 60, 1, 4, 0, 0.08f, 0.35f, 0.80f, 0.35f, 0.95f}},
	/* and the harbors without drums */
	{{ 7, 3, 67, 6, 5, 0, 0.04f, 0.20f, 0.85f, 0.15f, 0.70f}, {11, 2, 76, 6, 6, 0, 0.20f, 0.55f, 0.80f, 0.15f, 0.65f}, {13, 1, 57, 5, 4, 0, 0.50f, 0.85f, 0.80f, 0.05f, 0.40f}},
	{{12, 1, 40, 1, 5, 0, 0.04f, 0.20f, 1.00f, 0.10f, 0.80f}, {12, 1, 64, 5, 6, 0, 0.20f, 0.55f, 0.85f, 0.15f, 0.80f}, {12, 1, 60, 1, 4, 0, 0.50f, 0.85f, 0.75f, 0.10f, 0.60f}},
	{{ 4, 8, 60, 5, 3, 0, 0.04f, 0.25f, 0.90f, 0.35f, 0.90f}, { 3, 16, 60, 1, 4, 0, 0.20f, 0.60f, 0.90f, 0.40f, 0.90f}, { 7, 2, 60, 1, 5, 0, 0.50f, 0.85f, 0.80f, 0.15f, 0.70f}},
	{{ 4, 8, 33, 1, 3, 0, 0.04f, 0.20f, 1.00f, 0.10f, 0.60f}, { 2, 16, 60, 1, 4, 0, 0.20f, 0.60f, 0.85f, 0.30f, 0.90f}, { 5, 8, 36, 1, 5, 0, 0.50f, 0.85f, 0.80f, 0.20f, 0.60f}},
	{{16, 1, 57, 5, 5, 0, 0.04f, 0.15f, 0.95f, 0.30f, 1.00f}, { 7, 1, 69, 5, 6, 0, 0.20f, 0.55f, 0.90f, 0.40f, 1.00f}, { 5, 2, 81, 5, 4, 0, 0.50f, 0.85f, 0.85f, 0.40f, 1.00f}},
	{{14, 1, 45, 3, 5, 0, 0.04f, 0.15f, 1.00f, 0.60f, 1.00f}, {14, 1, 57, 3, 6, 0, 0.20f, 0.55f, 0.90f, 0.60f, 1.00f}, {14, 1, 69, 3, 4, 0, 0.50f, 0.85f, 0.80f, 0.60f, 1.00f}},
	{{12, 1, 45, 1, 5, 0, 0.04f, 0.20f, 0.95f, 0.10f, 0.75f}, {12, 1, 79, 5, 6, 0, 0.20f, 0.60f, 0.85f, 0.10f, 0.80f}, {12, 1, 60, 1, 4, 0, 0.35f, 0.75f, 0.80f, 0.20f, 0.85f}},
	{{ 4, 8, 47, 7, 5, 0, 0.04f, 0.20f, 0.95f, 0.15f, 0.90f}, { 3, 8, 40, 1, 6, 0, 0.25f, 0.60f, 0.90f, 0.20f, 0.80f}, { 5, 4, 60, 1, 4, 0, 0.50f, 0.85f, 0.75f, 0.15f, 0.70f}},
};
static const kit_def KIT_[QD_LIGHT] = {
	/* 1100, bells and skins: twelve steps a bar. The bars (the arps' part) play seven of them, the skins only the five between */
	{WEAVE_, 12, {{SKIN_LOW, SKIN_LOW, 1, 0, 0.55f, 0.50f, 0.08f, 0.22f}, {SKIN_HIGH, SKIN_SOFT, 1, 0, 0.35f, 0.60f, 0.10f, 0.22f}, {LITTLE_BELL, LITTLE_BELL, 1, 0, 0.60f, 0.40f, 0.25f, 0.40f}}, {{0}}},
	/* 1101, a rungler between a hard kick and a sizzle, on the eighths that are the drums' turn */
	{GROOVE_, 16, {{KICK_HARD, KICK_HARD, 1, 0, 0.55f, 0.55f, 0.02f, 0.05f}, {RUNG, RUNG_LONG, 1, 0, 0.60f, 0.45f, 0.22f, 0.16f}, {SIZZLE, SIZZLE, 1, 0, 0.40f, 0.65f, 0.06f, 0.10f}},
	 {{0, 99, 99, 60, 99, 99, 35, 99, 5, 99, 99, 99, 99, 50, 99, 99}, {99, 99, 0, 130, 99, 20, 99, 145, 99, 10, 99, 99, 150, 99, 0, 125}, {99, 115, 10, 99, 20, 130, 10, 99, 99, 115, 10, 99, 20, 130, 5, 140}}},
	/* 0111, filtered noise: a one-drop, kick and snare together on the third beat, the bar's first beat all but empty */
	{GROOVE_, 16, {{THUMP, THUMP, 1, 0, 0.55f, 0.55f, 0.03f, 0.10f}, {GATED, SNAP_, 1, 0, 0.55f, 0.50f, 0.10f, 0.45f}, {HISS, BACKWARDS_HISS, 1, 0, 0.62f, 0.42f, 0.18f, 0.20f}},
	 {{45, 99, 99, 99, 99, 99, 99, 99, 0, 99, 99, 50, 99, 99, 25, 99}, {99, 99, 99, 99, 99, 99, 99, 170, 0, 99, 99, 99, 130, 99, 99, 145}, {10, 99, 20, 130, 10, 99, 20, 99, 10, 99, 20, 125}}},
	/* 1111, a row of sixteen cells, a new generation each bar: a cell and its neighbours pick one of five drums, or none */
	{CELLS_, 16, {{KICK_LOW, TWANG, 1, 0, 0.55f, 0.55f, 0.05f, 0.10f}, {CRACK, SKIN_HIGH, 1, 0, 0.45f, 0.60f, 0.12f, 0.18f}, {NO_, BEADS, 1, 0, 0.60f, 0.40f, 0.22f, 0.20f}}, {{0}}},
	/* 0110, hands on skins: a heartbeat, a soft beat before each of its two; a high drum talking over it; maracas */
	{GROOVE_, 16, {{HEART, HEART_SOFT, 1, 0, 0.55f, 0.55f, 0.03f, 0.12f}, {HAND, HAND_HIGH, 1, 0, 0.62f, 0.40f, 0.20f, 0.25f}, {MARACA, MARACA_SOFT, 1, 0, 0.38f, 0.62f, 0.05f, 0.10f}},
	 {{20, 99, 99, 99, 99, 99, 115, 99, 0, 99, 99, 99, 99, 99, 115, 99}, {99, 170, 10, 99, 99, 155, 20, 145, 99, 185, 10, 160, 99, 140, 20, 130}, {120, 150, 0, 140, 120, 150, 0, 140, 120, 150, 0, 140, 120, 150, 0, 140}}},
	/* 1110, a clean machine: kick on one, before three and after it, a gated snare on two and four, sixteenths, a tambourine */
	{GROOVE_, 16, {{KICK_CLEAN, KICK_CLEAN, 1, 0, 0.55f, 0.55f, 0.0f, 0.03f}, {SNARE, SNARE_SOFT, 1, 0, 0.55f, 0.52f, 0.04f, 0.20f}, {TAMBOURINE, HAT, 1, 0, 0.42f, 0.62f, 0.03f, 0.08f}},
	 {{0, 99, 99, 99, 99, 99, 55, 10, 99, 99, 5, 99, 99, 99, 99, 45}, {99, 99, 99, 99, 0, 99, 99, 160, 99, 145, 99, 99, 0, 99, 99, 150}, {110, 130, 10, 130, 110, 130, 10, 130, 110, 130, 10, 130, 110, 130, 10, 130}}},
	/* 0000, drops of water in loops of 21, 22 and 13 */
	{DICE_, 16, {{DRIP_LONG, DRIP, 1, 0, 0.45f, 0.30f, 0.35f, 0.40f}, {DRIP, DRIP, 1, 0, 0.25f, 0.45f, 0.40f, 0.40f}, {TICK_SKIN, SKIN_SOFT, 1, 0, 0.35f, 0.35f, 0.30f, 0.45f}}, {{0}}},
	/* 0001, the hammer's three blows in the time of four beats, and iron between them */
	{GROOVE_, 12, {{BLOW, BLOW, 1, 0, 0.45f, 0.45f, 0.08f, 0.40f}, {IRON_SMALL, IRON_SMALL, 1, 0, 0.55f, 0.35f, 0.30f, 0.45f}, {SCRAPE, SCRAPE, 1, 0, 0.30f, 0.55f, 0.15f, 0.40f}},
	 {{0, 99, 99, 99, 15, 99, 99, 99, 10, 99, 99, 99}, {99, 99, 20, 99, 99, 99, 5, 99, 99, 99, 30, 160}, {99, 45, 99, 99, 99, 20, 99, 70, 99, 30, 99, 99}}},
	/* 0010, breath on the chord's notes, each swelling over half a bar, and waves of beads */
	{DICE_, 16, {{BREATH, BREATH, 1, 0, 0.60f, 0.35f, 0.25f, 0.45f}, {WAVES, WAVES, 1, 0, 0.35f, 0.60f, 0.10f, 0.35f}, {DUST, DUST, 1, 0, 0.50f, 0.50f, 0.35f, 0.35f}}, {{0}}},
	/* 0011, one low drum, a cymbal that swells for half a bar into the next, a growl */
	{DICE_, 16, {{LOW_DRUM, LOW_DRUM, 1, 0, 0.55f, 0.55f, 0.05f, 0.25f}, {SWELL, SWELL, 1, 0, 0.45f, 0.45f, 0.05f, 0.35f}, {GROWL, GROWL, 1, 0, 0.40f, 0.50f, 0.25f, 0.35f}}, {{0}}},
	/* 1000, every note of the low and the high loop ticks on a drum of its own */
	{FOLLOW_, 16, {{TICK_SKIN, TICK_SKIN, 1, 0, 0.60f, 0.40f, 0.10f, 0.15f}, {NO_, NO_, 1, 0, 0.38f, 0.60f, 0.15f, 0.15f}, {TICK_BELL, TICK_BELL, 1, 0, 0.50f, 0.50f, 0.25f, 0.25f}}, {{0}}},
	/* 1001, the balls land on skins */
	{FOLLOW_, 16, {{LAND, LAND, 1, 0, 0.55f, 0.50f, 0.10f, 0.25f}, {LAND_HIGH, LAND_HIGH, 1, 0, 0.35f, 0.60f, 0.15f, 0.25f}, {LAND_HIGH, LAND_HIGH, 1, 0, 0.60f, 0.35f, 0.20f, 0.25f}}, {{0}}},
	/* 1010, bells and a tambourine in the players' twelve */
	{GROOVE_, 16, {{TAP_SOFT, TAP_SOFT, 1, 0, 0.50f, 0.50f, 0.08f, 0.25f}, {BELL, BELL, 1, 0, 0.60f, 0.38f, 0.30f, 0.45f}, {JINGLE, JINGLE, 1, 0, 0.38f, 0.60f, 0.10f, 0.25f}},
	 {{0, 99, 99, 99, 99, 99, 30, 99, 99, 99, 99, 60}, {99, 99, 99, 20, 99, 99, 99, 60, 99, 5, 99, 99}, {140, 99, 10, 99, 130, 99, 15, 99, 130, 99, 0, 150}}},
	/* 1011, the strum raked over drums with strings */
	{DICE_, 16, {{STRING_DRUM, STRING_DRUM, 5, 110, 0.60f, 0.42f, 0.20f, 0.30f}, {STRING_LOW, STRING_LOW, 1, 0, 0.45f, 0.55f, 0.10f, 0.25f}, {BRUSH, BRUSH, 1, 0, 0.40f, 0.60f, 0.10f, 0.30f}}, {{0}}},
};
#define LIGHT ((int)vw.preset[1] - QD_HEAVY)
#define KD (&KIT_[LIGHT])

static struct {
	uint8_t twelfth;                /* the step of twelve it is on */
	uint32_t thrown;                /* the step of the last hit into the echo */
	uint16_t row;                   /* the automaton's cells, and its rule */
	uint8_t rule, n, lean;          /* (lean: the next lane whose steps wait for their dice) */
	struct { uint8_t left, l; float gap, wait, v; int t; } rake;
} K;

/* as loud, and as far into the echo and the reverb, as the patch has the part */
static void levels(void)
{
	TUNE(if (tune_kit() >= 0) return;)
	const float c = pt.ch[1][CP_LEVEL] * (noir.on ? noir.level : 1.0f), g = c * drama.dry, e = 0.9f * (TUNE(tune_ch(1)) NOTUNE(pt.ch[1])[CP_ECHO] - PERC[vw.preset[1]].echo), r = 0.6f * (TUNE(tune_ch(1)) NOTUNE(pt.ch[1])[CP_VERB] - PERC[vw.preset[1]].verb);
	for (int i = 0; i < QD_LANES; i++)
		drum_bus(i, g * KD->lane[i].left, g * KD->lane[i].right, c * clamp01(KD->lane[i].echo + e), c * clamp01(KD->lane[i].verb + r));
}

/* ---- one hit ---- */
static void strike(int l, int snd, int note, float vel)
{
	if (!snd || !may(1) || vel < 0.03f || (noir.on && noir.sparse && noir.kit && l != A))
		return;
	if (!drums_busy())
		levels();
	/* (at x2 and x4 the hits come closer, and ring shorter: as clear, and no more of them at once) */
	const float ring = exp2_(2.4f * sea.kit_len) * (stop_at(sea.at[1]) > 0 ? 0.6f : 1.0f), bright = exp2_(1.6f * sea.kit_tone);
	vel *= guest.soft;
	TUNE(if (LIGHT >= 0 && tune_strike(l, LIGHT, snd == KD->lane[l - A].other && snd != KD->lane[l - A].snd, note, vel, ring, bright)) {
		shown(l, note, (int)(127.0f * clamp01(vel)), 70);
		return;
	})
	for (int s = snd; s; s = SND[s].with)
		drum_hit(l - A, &SND[s], (float)note, vel, ring, bright);
	shown(l, note, (int)(127.0f * clamp01(vel)), 70);
}
static int note_of(int l, int s) { return vw.lane[l].note[s]; }
static void play(int l, int s, int soft, float accent)
{
	const int i = l - A, hits = KD->lane[i].hits;
	const float v = loud(l, accent * (soft ? 0.75f : 1.0f));
	strike(l, soft ? KD->lane[i].other : KD->lane[i].snd, note_of(l, s), v);
	if (hits > 1) {                         /* and the rest of a rake, up the chord */
		K.rake.left = (uint8_t)(hits - 1);
		K.rake.l = (uint8_t)l;
		K.rake.gap = K.rake.wait = (float)KD->lane[i].gap;
		K.rake.v = v;
		K.rake.t = lp[l].tone[s];
	}
	if (rf() < 0.125f && (soft ? KD->lane[i].other : KD->lane[i].snd))
		cast(15, 1, 150);
}

/* ---- what decides them ---- */
/* the bell pattern of West Africa, seven of twelve; every eight bars it turns by seven, and so moves by one note */
uint32_t weave(void)
{
	const uint32_t n = (vw.step - 1u) / 128u * 7u % 12u, m = 0xAB5u;        /* 0 2 4 5 7 9 11 */
	return (m << n | m >> (12u - n)) & 0xFFFu;
}
static void leaning(int l, int s)               /* how full the bar must be for a step, give or take */
{
	const int g = KD->groove[l - A][s], w = g % SOME;
	lp[l].when[s] = g == 99 ? 2.0f : 0.01f * (float)w + (w ? 0.20f * (rf() - 0.5f) : 0.0f);
}
static void groove(int s, uint32_t k)
{
	const int bar = KD->bar;
	if (s == 0)
		leaning(A + ri(3), 1 + ri(bar - 1));
	for (int l = A; l < A + QD_LANES; l++) {
		qd_lane_view *v = &vw.lane[l];
		const uint8_t *g = KD->groove[l - A];
		const int n = len_of(l), t = bar == 12 ? s % n : (int)(k % (uint32_t)n);
		const float most = v->level >= 0.02f ? dens(l) : -1.0f;
		v->pos = (uint8_t)t;
		v->starts += t == 0;
		const int all = (t % 3) == l - A;       /* (this step; and all of one line, the lines in turn: they are only to look at) */
		for (int i = all ? 0 : t; i < (all ? n : t + 1); i++)
			v->on[i] = lp[l].when[i] > 1.5f ? 0 : lp[l].when[i] <= most ? 1 : 2;
		if (v->on[t] != 1)
			continue;
		const int hard = g[t] % SOME < 8;
		play(l, t, g[t] >= SOME, hard ? 1.0f : 0.72f + 0.2f * lp[l].odd[t]);
		if (chr.now == 7 && l == A + 1 && g[t] == 0 && may(1) && k - K.thrown >= 48u) {
			K.thrown = k;                   /* Heavy dub's snare, now and then */
			cast(7, 1, 300);
		}
	}
}
static void rolled_dice(uint32_t k)
{
	/* (a cymbal starts half a bar early, to land on the line) */
	for (int l = A; l < A + QD_LANES; l++) {
		const int early = KD->lane[l - A].snd == SWELL ? 8 : 0, s = turn(l, k + (uint32_t)early);
		if (s >= 0)
			play(l, s, lp[l].odd[s] > 0.7f, s == 0 ? 1.0f : 0.70f + 0.25f * lp[l].odd[s]);
	}
}
/* the skins, in the steps the bars leave */
static void between(int s)
{
	const uint32_t m = weave();
	int gap = 0, gaps = 0;
	for (int i = 0; i < 12; i++)
		if (!(m >> i & 1u)) {
			gap += i < s;
			gaps++;
		}
	static const uint8_t WHO[5] = {0, 1, 0, 1, 1};
	static const float NEEDS[5] = {0.0f, 0.10f, 0.30f, 0.0f, 0.55f};
	const int mine = !(m >> s & 1u), odd = (int)((vw.step - 1u) / 16u & 1u);
	for (int l = A; l < A + QD_LANES; l++) {
		qd_lane_view *v = &vw.lane[l];
		const float most = v->level >= 0.02f ? dens(l) : -1.0f;
		v->pos = (uint8_t)s;
		v->starts += s == 0;
		int g = 0;
		for (int i = 0; i < 12; i++) {
			const int skin = !(m >> i & 1u), me = l == A + 2 ? !skin && i == (odd ? 7 : 0) : skin && WHO[g % 5] == l - A;
			const float need = l == A + 2 ? 0.2f : NEEDS[g % 5];
			v->on[i] = !me ? 0 : need <= most ? 1 : 2;
			g += skin;
		}
		if (v->on[s] == 1)
			play(l, s, l == A + 1 && gap == gaps - 1, (mine && gap == 0) || !mine ? 1.0f : 0.70f + 0.2f * lp[l].odd[s]);
	}
}
/* the automaton: 1111's */
static void cells(uint32_t k)
{
	const int s = (int)(k % (uint32_t)(guest.len[A] ? guest.len[A] : 16));  /* (a visitor may shorten the ring) */
	static const uint8_t RULE[4] = {30, 90, 110, 150};
	if (k % 16u == 0u) {
		uint16_t next = 0;
		for (int i = 0; i < 16; i++) {
			const int n = (K.row >> ((i + 15) & 15) & 1) << 2 | (K.row >> i & 1) << 1 | (K.row >> ((i + 1) & 15) & 1);
			next |= (uint16_t)((K.rule >> n & 1) << i);
		}
		if (next == 0 || next == 0xFFFFu || next == K.row)
			next ^= (uint16_t)(1u << ri(16) | 1u << ri(16));        /* (it has died) */
		K.row = next;
		if (++K.n % 8u == 0u)
			K.rule = RULE[ri(4)];
	}
	/* a cell and its two neighbours, 0 to 7: which line, and which of its two drums. 0 and 7 rest */
	static const struct { int8_t l; uint8_t soft; } WHAT[8] = {{-1, 0}, {0, 0}, {1, 1}, {2, 0}, {0, 1}, {2, 1}, {1, 0}, {-1, 0}};
	for (int l = A; l < A + QD_LANES; l++) {
		qd_lane_view *v = &vw.lane[l];
		const float most = v->level >= 0.02f ? dens(l) : -1.0f;
		v->pos = (uint8_t)s;
		v->starts += s == 0;
		int soft = 0, now = 0;
		/* (this step; and all sixteen of one line, the lines in turn: they are only to look at) */
		const int all = (s % 3) == l - A;
		for (int i = all ? 0 : s; i < (all ? 16 : s + 1); i++) {
			const int n = (K.row >> ((i + 15) & 15) & 1) << 2 | (K.row >> i & 1) << 1 | (K.row >> ((i + 1) & 15) & 1);
			const int one = i == 0 && l == A, me = one || (WHAT[n].l == l - A && !(i == 0));
			const int on = !me ? 0 : one ? (most >= 0.0f ? 1 : 2) : lp[l].when[i] <= most ? 1 : 2;
			v->on[i] = (uint8_t)(l == A + 2 && !WHAT[n].soft ? 0 : on);      /* (its line's first drum is none) */
			if (i == s) {
				soft = !one && WHAT[n].soft;
				now = on == 1;
			}
		}
		if (now)
			play(l, s, soft, s % 4 == 0 ? 1.0f : 0.65f + 0.3f * lp[l].odd[s]);
	}
}

/* ---- the preset ---- */
void light_rolled(void)
{
	K.twelfth = 255;
	K.thrown = 0;
	K.n = 0;
	K.row = (uint16_t)(1u + (unsigned)ri(65534));
	K.rule = 30;
	K.rake.left = 0;
	for (int l = A; l < A + QD_LANES; l++)
		for (int s = 0; s < 16; s++) {
			if (ld(l)->span == 1)
				lp[l].tone[s] = ROOT;
		}
	K.lean = KD->how == GROOVE_ ? A : 0;    /* (in the next three ms, a lane in each) */
}
void light_step(uint32_t k)
{
	if (KD->bar != 16)
		return;
	if (KD->how == GROOVE_)
		groove((int)(k % 16u), k);
	else if (KD->how == DICE_)
		rolled_dice(k);
	else if (KD->how == CELLS_)
		cells(k);
}
/* the step of twelve a part is on, by its own time, and how it is cut on the way through the middle of a slider */
int twelfth(int q)
{
	uint32_t ph;
	const uint32_t k = part_at(q, &ph) % 16u;
	const int s = (int)((3u * k + (uint32_t)(((uint64_t)ph * 3u) >> 32)) / 4u);
	return 3 * remix_beat(q, s / 3) + s % 3;
}
__attribute__((noinline)) static void light_ms(void)
{
	if (K.lean) {
		for (int s = 0; s < 16; s++)
			leaning(K.lean, s);
		K.lean = K.lean < A + 2 ? K.lean + 1 : 0;
	}
	if (KD->bar == 12 && pace[1] != REST && F > 0.01f) {
		const int s = twelfth(1);
		if (s != K.twelfth) {
			K.twelfth = (uint8_t)s;
			if (KD->how == WEAVE_)
				between(s);
			else
				groove(s, vw.step - 1u);
		}
	}
	if (K.rake.left && (K.rake.wait -= 1.0f) <= 0.0f) {
		K.rake.left--;
		K.rake.t = (K.rake.t < 0 ? 0 : K.rake.t) + 1;
		K.rake.gap *= 0.88f;
		K.rake.wait += K.rake.gap;
		K.rake.v *= 0.93f;
		strike(K.rake.l, KD->lane[K.rake.l - A].snd, tone_note(ld(K.rake.l)->base, K.rake.t), K.rake.v);
	}
	static uint8_t n;
	if ((++n & 3u) == 0u && drums_busy())
		levels();
}
void light_tick(uint32_t inc)
{
	(void)inc;
	if (F > 0.004f || K.lean || drums_busy())       /* (silent, it costs next to nothing) */
		light_ms();
}

/* ---- from the others ---- */
/* one of the kit's drums, now, for a glue or a visitor: 0 a kick, 1 a snare, 2 a hat, 7 a ghost, 10 a tom */
void light_drum(int lane, int note, float vel)
{
	const int l = lane == 0 ? A : lane == 2 ? A + 2 : A + 1;
	if (lane == 10)
		strike(l, SKIN_LOW, note, vel);
	else
		strike(l, lane == 7 ? KD->lane[l - A].other : KD->lane[l - A].snd, ld(l)->span == 1 ? tone_note(ld(l)->base, ROOT) : note, vel);
}
/* a note of the arps' line l: some kits play along; and where home has no drums, a slider on its way to a percussive
 * harbor makes the notes knock */
void perc_tap(int l, float vel)
{
	if (LIGHT < 0)
		return;
	const int mine = KD->how == FOLLOW_ && F > 0.02f;
	const float v = mine ? loud(A + l, 0.5f + 0.5f * vel) : 0.0f, w = qd_harbor_at(chr.now)->inst[1] == QD_NONE && vw.lean < 2 ? 0.8f * ramp01(sea.hard, 0.15f, 0.8f) * vel : 0.0f;
	qd_lane_view *to = &vw.lane[A + l];
	const qd_lane_view *from = &vw.lane[l];
	if (KD->how == FOLLOW_) {
		to->pos = (uint8_t)(from->pos % ld(A + l)->len);
		for (int i = 0, n = from->pos % 4 == 0 ? ld(A + l)->len : 0; i < n; i++)
			to->on[i] = i < from->len && KD->lane[l].snd ? from->on[i] : 0;
	}
	if (v > w ? lp[A + l].odd[from->pos & 15] <= dens(A + l) : w > 0.03f)
		strike(A + l, KD->how == FOLLOW_ ? KD->lane[l].snd : l == 0 ? SKIN_SOFT : l == 1 ? NO_ : TICK_SKIN, tone_note(l == 2 ? 72 : l ? 64 : 52, from->pos % 5), v > w ? v : w);
}
void light_patch(float *c)
{
	c[CP_TONE] = c[CP_LENGTH] = c[CP_PAN] = 0.5f;
}

#ifdef QD_TUNE
/* ---- for the tuning page: any kit's sounds under any harbor's rhythm; and some small kits of its own, after Glag's
 * Lich tunings, from the same eight kinds of light drum ---- */
enum { T_NO, T_CANVAS, T_CANVAS_WIRES, T_CANVAS_SOFT, T_CANVAS_HAT, T_STR_KICK, T_STR_SNARE, T_STR_SOFT, T_STR_HAT, T_BIT_KICK, T_BIT_SNARE, T_BIT_SOFT, T_BIT_HAT,
       T_BEAD_KICK, T_BEAD_SNARE, T_BEAD_SOFT, T_BEAD_HAT, T_BR_KICK, T_BR_SNARE, T_BR_SOFT, T_BR_HAT, T_DR_KICK, T_DR_SNARE, T_DR_SOFT, T_DR_HAT, T_DR_OPEN,
       T_FE_KICK, T_FE_SNARE, T_FE_SOFT, T_FE_HAT, T_GE_KICK, T_GE_SNARE, T_GE_SOFT, T_GE_HAT };
static const drum_def SND_T[] = {
	[T_CANVAS] = {BODY_, 0, 0, 49.0f, 1.25f, 0.34f, 0, 0, 1.1f, 0.030f, 0, 0.18f},
	[T_CANVAS_WIRES] = {NOISE_, BAND, T_CANVAS_SOFT, 0, 0.62f, 0.09f, 0, 0.004f, 1500.0f, 0.35f, 0.9f, 0},
	[T_CANVAS_SOFT] = {BODY_, 0, 0, 158.0f, 0.55f, 0.10f, 0, 0, 0.35f, 0.012f, 0, 0.10f},
	[T_CANVAS_HAT] = {NOISE_, HIGH, 0, 0, 0.10f, 0.035f, 0, 0, 3600.0f, 0.2f, 0.9f, 0},
	[T_STR_KICK] = {STRING_, 0, 0, 0, 0.98f, 0.42f, 0, 0, 0.62f, 0, 0, 0},
	[T_STR_SNARE] = {STRING_, 0, T_STR_SOFT, 0, 0.72f, 0.22f, 0, 0, 0.92f, 0, 0, 0},
	[T_STR_SOFT] = {NOISE_, BAND, 0, 0, 0.42f, 0.05f, 0, 0, 1700.0f, 0.4f, 0.8f, 0},
	[T_STR_HAT] = {SHAKER_, 0, 0, 0, 0.085f, 0.05f, 0.006f, 0.01f, 3000.0f, 5400.0f, 0.90f, 0},
	[T_BIT_KICK] = {RUNGLER_, 0, 0, 0, 1.20f, 0.16f, 0, 0, 0.50f, 3.0f, 0.10f, 0},
	[T_BIT_SNARE] = {RUNGLER_, 0, 0, 0, 0.86f, 0.12f, 0, 0, 2.61f, 23.0f, 0.55f, 0},
	[T_BIT_SOFT] = {RUNGLER_, 0, 0, 0, 0.62f, 0.06f, 0, 0, 2.61f, 31.0f, 0.50f, 0},
	[T_BIT_HAT] = {NOISE_, HIGH, 0, 0, 0.085f, 0.022f, 0, 0.006f, 4600.0f, 0, 1.0f, 0},
	[T_BEAD_KICK] = {BODY_, 0, 0, 46.0f, 1.10f, 0.30f, 0, 0, 0.7f, 0.035f, 0, 0.05f},
	[T_BEAD_SNARE] = {SHAKER_, 0, 0, 0, 0.40f, 0.13f, 0.004f, 0.03f, 1100.0f, 2900.0f, 0.95f, 0},
	[T_BEAD_SOFT] = {SHAKER_, 0, 0, 0, 0.22f, 0.07f, 0.01f, 0.01f, 1000.0f, 2500.0f, 0.93f, 0},
	[T_BEAD_HAT] = {SHAKER_, 0, 0, 0, 0.080f, 0.05f, 0.01f, 0.01f, 2600.0f, 4600.0f, 0.90f, 0},
	[T_BR_KICK] = {BODY_, 0, 0, 44.0f, 0.95f, 0.26f, 0, 0, 0.4f, 0.035f, 0, 0.03f},
	[T_BR_SNARE] = {NOISE_, BAND, 0, 0, 0.42f, 0.16f, 0.010f, 0.01f, 1900.0f, 0.5f, 0.6f, 0},
	[T_BR_SOFT] = {NOISE_, BAND, 0, 0, 0.22f, 0.22f, 0.12f, 0, 1500.0f, 0.7f, 0.6f, 0},
	[T_BR_HAT] = {NOISE_, HIGH, 0, 0, 0.060f, 0.06f, 0.004f, 0, 4200.0f, 0.2f, 0.8f, 0},
	[T_DR_KICK] = {BODY_, 0, 0, 41.0f, 1.20f, 0.80f, 0, 0, 2.6f, 0.022f, 0, 0.10f},
	[T_DR_SNARE] = {NOISE_, BAND, 0, 0, 1.05f, 0.11f, 0, 0.004f, 1700.0f, 0.55f, 0.8f, 0},
	[T_DR_SOFT] = {NOISE_, BAND, 0, 0, 0.62f, 0.04f, 0, 0, 2100.0f, 0.4f, 0.7f, 0},
	[T_DR_HAT] = {NOISE_, HIGH, 0, 0, 0.12f, 0.024f, 0, 0, 5000.0f, 0, 1.0f, 0},
	[T_FE_KICK] = {BODY_, 0, 0, 43.0f, 1.10f, 0.45f, 0, 0, 0.30f, 0.045f, 0, 0.02f},
	[T_FE_SNARE] = {NOISE_, LOW, 0, 0, 1.90f, 0.07f, 0.002f, 0.006f, 0.9f, 0.5f, 0.10f, 0},
	[T_FE_SOFT] = {NOISE_, LOW, 0, 0, 1.10f, 0.04f, 0.002f, 0.004f, 0.9f, 0.5f, 0.08f, 0},
	[T_FE_HAT] = {NOISE_, BAND, 0, 0, 0.12f, 0.035f, 0.002f, 0, 2400.0f, 0.3f, 0.6f, 0},
	[T_GE_KICK] = {BODY_, 0, 0, 47.0f, 1.20f, 0.36f, 0, 0, 1.4f, 0.025f, 0, 0.14f},
	[T_GE_SNARE] = {GENDY_, 0, 0, 0, 0.80f, 0.18f, 0, 0, 0.80f, 0, 0, 0},
	[T_GE_SOFT] = {GENDY_, 0, 0, 0, 0.50f, 0.08f, 0, 0, 0.60f, 0, 0, 0},
	[T_GE_HAT] = {SHAKER_, 0, 0, 0, 0.30f, 0.04f, 0, 0.008f, 900.0f, 6000.0f, 0.95f, 0},
};
/* a kit: its kick, snare and hat, each with its softer sound; where a tuned one sits */
static const struct { uint8_t snd[3][2], lo[3]; } TINY[TN_TINY] = {
	{{{T_CANVAS, T_CANVAS}, {T_CANVAS_WIRES, T_CANVAS_SOFT}, {T_CANVAS_HAT, T_CANVAS_HAT}}, {36, 52, 72}},
	{{{T_STR_KICK, T_STR_KICK}, {T_STR_SNARE, T_STR_SOFT}, {T_STR_HAT, T_STR_HAT}}, {33, 45, 72}},
	{{{T_BIT_KICK, T_BIT_KICK}, {T_BIT_SNARE, T_BIT_SOFT}, {T_BIT_HAT, T_BIT_HAT}}, {30, 43, 72}},
	{{{T_BEAD_KICK, T_BEAD_KICK}, {T_BEAD_SNARE, T_BEAD_SOFT}, {T_BEAD_HAT, T_BEAD_HAT}}, {36, 52, 72}},
	{{{T_BR_KICK, T_BR_KICK}, {T_BR_SNARE, T_BR_SOFT}, {T_BR_HAT, T_BR_HAT}}, {36, 52, 72}},
	{{{T_DR_KICK, T_DR_KICK}, {T_DR_SNARE, T_DR_SOFT}, {T_DR_HAT, T_DR_HAT}}, {36, 52, 72}},
	{{{T_FE_KICK, T_FE_KICK}, {T_FE_SNARE, T_FE_SOFT}, {T_FE_HAT, T_FE_HAT}}, {36, 52, 72}},
	{{{T_GE_KICK, T_GE_KICK}, {T_GE_SNARE, T_GE_SOFT}, {T_GE_HAT, T_GE_HAT}}, {36, 43, 72}},
};
static const float SPOT[3][4] = {{0.55f, 0.55f, 0.03f, 0.08f}, {0.55f, 0.50f, 0.12f, 0.25f}, {0.40f, 0.62f, 0.10f, 0.14f}};
void tune_light(int kit, int role, int soft, int note, float vel, float ring, float bright)
{
	if (kit >= QD_LIGHT) {
		const int k = (kit - QD_LIGHT) % TN_TINY, lo = TINY[k].lo[role];
		for (int s = TINY[k].snd[role][soft]; s; s = SND_T[s].with)
			drum_hit(role, &SND_T[s], (float)(lo + ((note - lo) % 12 + 12) % 12), vel, ring, bright);
		return;
	}
	const kit_def *d = &KIT_[kit];
	int s = soft ? d->lane[role].other : d->lane[role].snd;
	const int lo = KIT_LINES[kit][role].base;
	if (!s)
		s = d->lane[role].other ? d->lane[role].other : TICK_SKIN;
	for (; s; s = SND[s].with)
		drum_hit(role, &SND[s], (float)(lo + ((note - lo) % 12 + 12) % 12), vel, ring, bright);
}
/* how loud, and how far into the echo and the reverb: level g over its channel's */
void tune_light_levels(int kit, const float *ch, float g)
{
	const float c = (ch[CP_LEVEL] > 0.0f ? ch[CP_LEVEL] : 1.0f) * g, dry = c * drama.dry;
	const float e = ch[CP_LEVEL] > 0.0f ? 0.9f * (ch[CP_ECHO] - 0.25f) : 0.5f * ch[CP_ECHO], r = ch[CP_LEVEL] > 0.0f ? 0.6f * (ch[CP_VERB] - 0.30f) : 0.5f * ch[CP_VERB];
	for (int i = 0; i < QD_LANES; i++) {
		const float *w = kit >= QD_LIGHT ? SPOT[i] : &KIT_[kit].lane[i].left;
		drum_bus(i, dry * w[0], dry * w[1], c * clamp01(w[2] + e), c * clamp01(w[3] + r));
	}
}
#endif

/* SPDX-License-Identifier: MIT
 * Living LFO engine. See living_lfo.h for what it is and README.md for how it was decided.
 *
 * Float only (build with -Wdouble-promotion), no libm in the tick, no malloc, no hardware.
 */
#include "living_lfo.h"
#include "ll_zeta_table.h"

/* ============================================================================================
 * CONFIG BLOCK. Every default the engine uses. Each can be overridden with -D at build time,
 * or changed at run time in ll_config (the ones that are in it). Anything marked "guess" has
 * not been listened to yet.
 * ========================================================================================== */

/* -- controls -- */
#ifndef LL_TICK_HZ
#define LL_TICK_HZ        100.0f   /* control tick                                           */
#endif
#ifndef LL_SNAP
#define LL_SNAP           0.03f    /* bottom and top 3 % of travel snap to the rails: the
                                    * SP-1's faders read true, so a harbor is its last 3 %     */
#endif
#ifndef LL_SMOOTH
#define LL_SMOOTH         0.25f    /* fader one-pole per tick (~40 ms at 100 Hz)             */
#endif
#ifndef LL_JITTER
#define LL_JITTER         0.001f   /* fader jitter at full wildness, std, fraction of travel.
                                    * Made here, seeded, rather than taken from the ADC: Glag's
                                    * own fader path holds faders still inside 0.4 %, and a made
                                    * jitter behaves the same in the simulator and the device.  */
#endif
#ifndef LL_MEM_TAU
#define LL_MEM_TAU        20.0f    /* fader memory lag, s (guess)                            */
#endif
#ifndef LL_MEM_AMOUNT
#define LL_MEM_AMOUNT     0.5f     /* how far memory pulls the blend, scaled by wildness     */
#endif
#ifndef LL_KICK_TAU
#define LL_KICK_TAU       1.5f     /* a kick's rate boost decays over this, s                */
#endif
#ifndef LL_KICK_BOOST
#define LL_KICK_BOOST     3.0f     /* rate x (1 + this) right after a kick                   */
#endif

/* -- coupling -- */
#ifndef LL_COUPLING
#define LL_COUPLING       0.6f     /* rate nudge from the other three, x wildness            */
#endif
#ifndef LL_DEPTH_COUPLING
#define LL_DEPTH_COUPLING 0.5f     /* depth nudge from the other three, x wildness           */
#endif
#ifndef LL_SRC_COUPLING
#define LL_SRC_COUPLING   0.5f     /* each voice's slewed note source nudges its modulator   */
#endif
#ifndef LL_CHAOS
#define LL_CHAOS          1.0f     /* coupled-LFO terms on the live parameters               */
#endif

/* -- notes -- */
#ifndef LL_LAMBDA_LO
#define LL_LAMBDA_LO      2.9f     /* lambda = LO + SPAN * w2: rails settle, centre is chaos */
#endif
#ifndef LL_LAMBDA_SPAN
#define LL_LAMBDA_SPAN    1.09f
#endif
#ifndef LL_NOREPEAT_W
#define LL_NOREPEAT_W     0.05f    /* no-repeat above this Notes (F2) wildness               */
#endif
#ifndef LL_KEY
#define LL_KEY            50       /* D3                                                     */
#endif
#ifndef LL_SCALE
#define LL_SCALE          1        /* Dorian                                                 */
#endif
#ifndef LL_CHORD_S
#define LL_CHORD_S        45.0f    /* mean seconds between chord moves (x time scale)        */
#endif
#ifndef LL_FAMILY
#define LL_FAMILY         0        /* the major modes (ll_family)                            */
#endif
#ifndef LL_HARBOR_MODES
#define LL_HARBOR_MODES   0        /* 1: each harbor its own mode and progression; 2: key too */
#endif

/* -- the latch (cfg.latch_s): a harbor is hit when its blend weight passes LATCH_ON, and
 *    left (so that coming back is a new hit) when it falls under LATCH_OFF. The SP-1's faders
 *    read true, so a hit is all four in the snap at the harbor's corner (weight 1); leaning
 *    toward another harbor plays its sound without taking its harmony. 0.85 is one fader
 *    about 15 % out, or all four about 4 % each. -- */
#ifndef LL_LATCH_S
#define LL_LATCH_S        0.0f     /* 0: the nearest harbor sets the harmony                 */
#endif
#ifndef LL_LATCH_ON
#define LL_LATCH_ON       0.999f   /* at the harbor: all four faders in its last 3 % (snapped) */
#endif
#ifndef LL_LATCH_OFF
#define LL_LATCH_OFF      0.85f    /* left: about a tenth of the way out on one fader        */
#endif
#ifndef LL_ROLL
#define LL_ROLL           0        /* 1: each hit rolls the motion                           */
#endif
#ifndef LL_TIME_SHAPES
#define LL_TIME_SHAPES    0        /* 1: time also thins (slow) or loops (fast) the arp       */
#endif
#ifndef LL_GRID_LOCK
#define LL_GRID_LOCK      0        /* 1: a steady pulse; the gap generators count its steps  */
#endif
#ifndef LL_PHRASING
#define LL_PHRASING       0        /* 1: phrases and breaths where a harbor asks              */
#endif
#ifndef LL_GCHORDS
#define LL_GCHORDS        0        /* 1: Glag's chromatic progressions where a harbor has one */
#endif
#ifndef LL_MELODY
#define LL_MELODY         0        /* 1 (v5): the lead sings phrases where a harbor asks      */
#endif

/* -- sources -- */
#ifndef LL_ZETA_SPEED
#define LL_ZETA_SPEED     0.15f    /* t per second along the critical line: a zero every
                                    * ~15 s near t = 100 (guess)                              */
#endif
#ifndef LL_ZETA_THIN
#define LL_ZETA_THIN      0.6f     /* |zeta| under this thins the arp...                     */
#endif
#ifndef LL_ZETA_FLOOR
#define LL_ZETA_FLOOR     0.2f     /* ...and under this it is silent: about a second of
                                    * silence at each zero, at LL_ZETA_SPEED (guess)          */
#endif

/* -- rhythm -- */
#ifndef LL_RATCHET_P
#define LL_RATCHET_P      0.25f    /* ratchet chance per note at full wildness               */
#endif
#ifndef LL_SWING
#define LL_SWING          0.33f    /* swing at full wildness, fraction of the arp period     */
#endif
#ifndef LL_JIT_MS
#define LL_JIT_MS         12.0f    /* late-only timing jitter at full wildness, ms           */
#endif
#ifndef LL_CHOP_P
#define LL_CHOP_P         0.15f    /* drone chop chance per note at full wildness            */
#endif
#ifndef LL_CRACKLE_HZ
#define LL_CRACKLE_HZ     14.0f    /* crackle rate at LP_CRACKLE = 1 (Poisson)                */
#endif
#ifndef LL_MIN_GAP
#define LL_MIN_GAP        0.03f    /* no arp gap shorter than this, s                         */
#endif

/* -- spread -- */
#ifndef LL_SPREAD_THRESHOLD
#define LL_SPREAD_THRESHOLD 0.85f
#endif
#ifndef LL_STAGGER_MS
#define LL_STAGGER_MS     8.0f     /* unison stagger at the threshold; 0 with all at the top */
#endif

/* Base modulator rates (Hz), one per role, before the fader and the time scale:
 * Body breathes over ~47 s, Notes ~13 s, Brightness ~89 s (tide: a sweep over minutes),
 * Space ~31 s. Unequal, so they rarely line up (guess, by analogy with Glag's pad). */
static const float LFO_RATE[LL_NV] = {1.0f / 47.0f, 1.0f / 13.0f, 1.0f / 89.0f, 1.0f / 31.0f};

/* Who pulls whom. Row i: how the outputs of the other three nudge modulator i's rate (CR)
 * and depth (CD). Asymmetric on purpose: a symmetric matrix tends to lock. */
static const float CR[LL_NV][LL_NV] = {
	{ 0.0f,  0.9f, -0.6f,  0.4f},
	{-0.7f,  0.0f,  0.8f, -0.5f},
	{ 0.5f, -0.9f,  0.0f,  0.7f},
	{-0.4f,  0.6f, -0.8f,  0.0f},
};
static const float CD[LL_NV][LL_NV] = {
	{ 0.0f, -0.5f,  0.7f,  0.3f},
	{ 0.6f,  0.0f, -0.4f,  0.8f},
	{-0.3f,  0.7f,  0.0f, -0.6f},
	{ 0.8f, -0.4f,  0.5f,  0.0f},
};

/* Chaos terms: each live parameter takes the modulators that are NOT its own role's,
 * weighted, times SPAN, times global wildness (so exactly 0 at every corner). */
static const float CH_MIX[LL_NP][LL_NV] = {
	/*          body    notes   bright  space */
	[LP_BODY]     = { 0.0f,  0.6f, -0.3f,  0.4f},
	[LP_DETUNE]   = { 0.0f, -0.4f,  0.5f,  0.6f},
	[LP_ARP_PROB] = { 0.5f,  0.0f,  0.4f, -0.5f},
	[LP_ARP_RATE] = {-0.6f,  0.0f,  0.5f,  0.3f},
	[LP_MORPH]    = { 0.4f,  0.6f,  0.0f, -0.4f},
	[LP_RES]      = {-0.5f,  0.4f,  0.0f,  0.5f},
	[LP_REVERB]   = { 0.5f, -0.4f,  0.4f,  0.0f},
	[LP_CRACKLE]  = {-0.3f,  0.6f,  0.5f,  0.0f},
	[LP_NOISE]    = { 0.4f,  0.3f, -0.6f,  0.0f},
	[LP_SWEEP]    = { 0.3f, -0.5f,  0.0f,  0.4f},
	[LP_DECAY]    = { 0.5f,  0.0f, -0.4f,  0.6f},
	[LP_SWING]    = { 0.3f, -0.4f,  0.5f,  0.0f},
	[LP_CHORD]    = { 0.0f,  0.0f,  0.0f,  0.0f},     /* the harmony's pace: no chaos */
};
static const float CH_SPAN[LL_NP] = {
	[LP_BODY] = 0.25f, [LP_DETUNE] = 2.0f, [LP_ARP_PROB] = 0.3f, [LP_ARP_RATE] = 2.5f,
	[LP_MORPH] = 0.35f, [LP_RES] = 0.25f, [LP_REVERB] = 0.25f, [LP_CRACKLE] = 0.2f,
	[LP_NOISE] = 0.15f, [LP_SWEEP] = 0.15f, [LP_DECAY] = 1.0f, [LP_SWING] = 0.08f,
	[LP_CHORD] = 0.0f,
};
static const float P_MIN[LL_NP] = {0, 1, 0, 0.25f, 0, 0, 0, 0, 0, 0, 0.05f, 0, 1.0f};
static const float P_MAX[LL_NP] = {1, 7, 1, 12.0f, 1, 1, 1, 1, 1, 1, 8.0f, 0.45f, 90.0f};

/* Scale degrees from each voice's note source are moved by these (scale steps), so the four
 * voices sit in their own registers and a unison at rest is a root-position chord:
 * bass an octave down, the lead at the key, a third and a fifth an octave up. */
static const int VOICE_OFFSET[LL_NV] = {-7, 0, 9, 11};

/* Dyad intervals in scale steps, stable to tense: octave, fifth, third, seventh, ninth. */
static const int DYAD[5] = {7, 4, 2, 6, 8};

/* Tonal gravity over the 14 degrees of two octaves above the chord root: root and fifth
 * heaviest, then the third. Flattened toward 1 as wildness rises. */
static const float GRAVITY[7] = {4.0f, 1.0f, 2.0f, 1.0f, 3.0f, 1.0f, 1.0f};

/* The seven-note families, from their first mode; mode m is the rotation from degree m. */
static const uint8_t PARENT[LL_FAM_PENT][7] = {
	{0, 2, 4, 5, 7, 9, 11},          /* major                                             */
	{0, 2, 3, 5, 7, 9, 11},          /* melodic minor                                     */
	{0, 2, 3, 5, 7, 8, 11},          /* harmonic minor                                    */
	{0, 2, 4, 5, 7, 8, 11},          /* harmonic major                                    */
	{0, 1, 4, 5, 7, 8, 11},          /* double harmonic                                   */
};
/* The pentatonics' five modes in seven degrees: the two missing ones take a neighbour's note,
 * the second the next note up (so a nudge off the root moves), the fourth and seventh the third
 * and sixth (major) or the fourth and seventh (minor) */
static const uint8_t PENT[5][7] = {
	{0, 2, 4, 4, 7, 9, 9},           /* major pentatonic                                  */
	{0, 2, 5, 5, 7, 10, 10},         /* suspended                                         */
	{0, 3, 3, 5, 8, 8, 10},          /* blues minor (man gong)                            */
	{0, 2, 5, 5, 7, 9, 9},           /* yo                                                */
	{0, 3, 3, 5, 7, 10, 10},         /* minor pentatonic                                  */
};
/* v6: the Japanese ones, the same way (the 4th and 7th degrees a neighbour's note) */
static const uint8_t JAPAN[5][7] = {
	{0, 2, 3, 3, 7, 8, 8},           /* hirajoshi                                         */
	{0, 1, 5, 5, 7, 8, 8},           /* in (miyako-bushi)                                 */
	{0, 1, 5, 5, 7, 10, 10},         /* insen                                             */
	{0, 1, 5, 5, 6, 10, 10},         /* iwato                                             */
	{0, 2, 3, 3, 7, 9, 9},           /* kumoi                                             */
};

/* Spread presets: the rule for 0, 1, 2, 3 and 4 faders up. */
const uint8_t LL_SPREAD_PRESET[LL_NSPREAD][LL_NV + 1] = {
	[LL_SPREAD_BRIEF] = {LL_SPREAD_ROBIN_ALL, LL_SPREAD_SINGLE, LL_SPREAD_ROBIN_UP,
		LL_SPREAD_ROBIN_UP, LL_SPREAD_UNISON},
	[LL_SPREAD_ROUND] = {LL_SPREAD_ROBIN_ALL, LL_SPREAD_ROBIN_ALL, LL_SPREAD_ROBIN_ALL,
		LL_SPREAD_ROBIN_ALL, LL_SPREAD_ROBIN_ALL},
	[LL_SPREAD_LEAD] = {LL_SPREAD_ROBIN_HIGH, LL_SPREAD_ROBIN_HIGH, LL_SPREAD_ROBIN_HIGH,
		LL_SPREAD_ROBIN_HIGH, LL_SPREAD_UNISON},
	[LL_SPREAD_CHORDS] = {LL_SPREAD_ROBIN_HIGH, LL_SPREAD_SINGLE, LL_SPREAD_ROBIN_UP,
		LL_SPREAD_UNISON, LL_SPREAD_UNISON},
};
const char *const LL_SPREAD_NAME[LL_NSPREAD] = {"brief", "round", "lead", "chords"};

/* Loop lengths a roll picks from (arp ticks): the odd ones drift against the drums' bar. */
static const uint8_t PAT_LEN[7] = {5, 6, 7, 8, 8, 12, 16};

/* ============================================================================================
 * THE HARBOR TABLE. Row c = corner c, c = F1<<3 | F2<<2 | F3<<1 | F4 (1 = fader up).
 * The brief's eight columns, then five added ones:
 *   noise  wind is "filtered noise"; crackle (sparse impulses) could not also be steady noise.
 *   sweep  tide, wind and off-world sweep and glass must not; one modulator depth cannot do both.
 *   decay  raindrops, glass and the sequencer are dry and short, fog and monolith ring on: the
 *          brief's decay-to-gap ratio, made a harbor property.
 *   swing  the jazz and city pop harbors swing at rest (wildness adds its own on top).
 *   chord  seconds per chord, with harbor_modes: a bar or two in the grooves, a minute in wind.
 * Crackle is a Poisson density, independent of wildness, so Geiger can sputter at a corner
 * where wildness (and with it every jitter gesture) is zero.
 * The arp rate is the grid's: the harbors with drums (the page's synth) count it as their
 * sixteenths (sequencer 112 BPM, full bloom 100) or swung eighths (embers 42 and fog 45, as
 * Glag's Rain Window and its noir pieces at 40-45; lamplight a ballad at 66). The swing is
 * Glag's: the boogie's 0.06, city pop D's lean in the sequencer.
 * ========================================================================================== */
const float LL_HARBOR[16][LL_NP] = {
	/*         body  detune arp   rate   morph res   verb  crk   noise sweep decay swing chord */
	/* 0000 */ {0.16f, 1.0f, 0.00f, 1.00f, 0.05f, 0.05f, 0.70f, 0.06f, 0.06f, 0.00f, 1.00f, 0.00f, 60.0f},
	/* 0001 */ {0.25f, 2.0f, 0.15f, 1.40f, 0.15f, 0.15f, 0.80f, 0.45f, 0.05f, 0.00f, 2.00f, 0.30f, 8.0f},
	/* 0010 */ {0.04f, 1.0f, 0.00f, 0.50f, 0.50f, 0.60f, 0.35f, 0.00f, 0.75f, 0.35f, 1.00f, 0.00f, 12.0f},
	/* 0011 */ {0.00f, 1.0f, 0.25f, 8.00f, 0.75f, 0.40f, 0.75f, 0.85f, 0.00f, 0.10f, 0.15f, 0.00f, 16.0f},
	/* 0100 */ {0.35f, 3.0f, 0.30f, 3.20f, 0.30f, 0.40f, 0.70f, 0.00f, 0.00f, 0.10f, 2.00f, 0.00f, 8.0f},   /* (v15: Berlin, 96) */
	/* 0101 */ {0.00f, 1.0f, 0.35f, 2.47f, 0.40f, 0.35f, 0.55f, 0.05f, 0.00f, 0.05f, 0.25f, 0.10f, 8.0f},   /* (v15: 74, asked) */
	/* 0110 */ {0.00f, 1.0f, 0.30f, 4.00f, 0.25f, 0.25f, 0.45f, 0.00f, 0.00f, 0.05f, 0.35f, 0.00f, 12.0f},
	/* 0111 */ {0.00f, 1.0f, 0.22f, 2.00f, 0.60f, 0.30f, 0.95f, 0.05f, 0.04f, 0.20f, 2.00f, 0.00f, 20.0f},
	/* 1000 */ {0.95f, 6.0f, 0.00f, 1.00f, 0.05f, 0.30f, 0.40f, 0.00f, 0.03f, 0.05f, 4.00f, 0.00f, 16.0f},
	/* 1001 */ {0.45f, 3.0f, 0.35f, 1.50f, 0.25f, 0.20f, 0.80f, 0.04f, 0.08f, 0.10f, 3.00f, 0.32f, 8.0f},
	/* 1010 */ {0.95f, 4.0f, 0.00f, 4.00f, 0.50f, 0.45f, 0.50f, 0.00f, 0.10f, 0.20f, 3.00f, 0.00f, 20.0f},
	/* 1011 */ {0.95f, 7.0f, 0.00f, 1.00f, 0.80f, 0.40f, 0.95f, 0.05f, 0.05f, 0.30f, 4.00f, 0.00f, 16.0f},
	/* 1100 */ {0.00f, 2.0f, 0.30f, 1.60f, 0.30f, 0.25f, 0.50f, 0.05f, 0.00f, 0.05f, 2.00f, 0.30f, 8.0f},
	/* 1101 */ {0.60f, 3.0f, 0.12f, 2.00f, 0.10f, 0.35f, 0.70f, 0.03f, 0.04f, 0.10f, 2.00f, 0.08f, 12.0f},
	/* 1110 */ {0.45f, 2.0f, 0.85f, 7.47f, 0.70f, 0.35f, 0.15f, 0.00f, 0.00f, 0.00f, 0.45f, 0.15f, 2.14f},
	/* 1111 */ {0.75f, 3.0f, 0.55f, 6.67f, 0.50f, 0.30f, 0.60f, 0.00f, 0.00f, 0.05f, 1.20f, 0.06f, 2.4f},
};
/* With harbor_modes: each harbor's key, scale and progression (degrees of its mode). After
 * Glag's pieces: fog is Bohren's i, bVI, iv, v; embers the noir i, iv, i, V in harmonic minor;
 * sequencer city pop's royal road (IV, V, iii, vi); full bloom its fall (IV, iii, vi, ii, V, I);
 * lamplight the lesnoto's i, iv, V7 in G harmonic minor (v5: in four, a noir ballad); off-world
 * Vangelis's Lydian I and II; monolith doom in Phrygian dominant (I, bII, I, vii).
 *   0000 room tone   D  Dorian              1000 monolith      C#  Phrygian dominant
 *   0001 embers      C  harmonic minor      1001 fog           Bb  Aeolian
 *   0010 wind        E  Lydian (v11)        1010 tide          F# Aeolian (v16)
 *   0011 Geiger      F# altered             1011 off-world     B   Lydian
 *   0100 umbrella    E  Aeolian (v15)       1100 lamplight     G   Aeolian (v16)
 *   0101 dripping    A  minor pentatonic    1101 submerged     E   Hungarian minor
 *   0110 glass       F  hirajoshi (v6)      1110 sequencer     Eb  Ionian
 *   0111 aurora      Ab Mixolydian b6       1111 full bloom    Db  Ionian                  */
const uint8_t LL_HARBOR_FAMILY[16] = {
	LL_FAM_MAJOR, LL_FAM_HARMONIC, LL_FAM_MAJOR, LL_FAM_MELODIC,
	LL_FAM_MAJOR, LL_FAM_PENT, LL_FAM_JAPAN, LL_FAM_MELODIC,
	LL_FAM_HARMONIC, LL_FAM_MAJOR, LL_FAM_MAJOR, LL_FAM_MAJOR,   /* (v16: tide F# minor) */
	LL_FAM_MAJOR, LL_FAM_DOUBLE, LL_FAM_MAJOR, LL_FAM_MAJOR,   /* (v16: lamplight G Aeolian) */
};
const uint8_t LL_HARBOR_MODE[16] = {1, 0, 3, 6, 5, 4, 0, 4, 4, 5, 5, 3, 5, 3, 0, 0};
const uint8_t LL_HARBOR_KEY[16] = {2, 0, 4, 6, 4, 9, 5, 8, 1, 10, 6, 11, 7, 4, 3, 1};
const int8_t LL_HARBOR_PROG[16][8] = {
	{0, -1}, {0, 3, 0, 4, -1}, {0, 1, 5, 1, 2, 1, -1}, {0, 1, -1},
	{0, 5, 6, 0, -1}, {0, 3, -1}, {0, 4, 1, 0, -1}, {0, 6, 3, 0, -1},
	{0, 1, 3, 1, 0, 5, 6, 1}, {0, 5, 3, 4, -1}, {4, 3, 5, 2, 4, 3, 0, 2}, {0, 1, -1},
	{0, 0, 3, 4, -1}, {0, 5, 6, 0, -1}, {3, 4, 2, 5, -1}, {3, 2, 5, 1, 4, 0, -1},
};
/* ============================================================================================
 * Glag's progressions (glag_new2.h, the noir side's and city pop's), for cfg.gchords. A chord:
 * its root in semitones above the key, its tones above the root, its colours (bits above the
 * root: 2 the ninth, 1 the flat ninth, 5 the eleventh, 6 the sharp eleventh, 9 the thirteenth,
 * 11 the major seventh), its bars. Glag's comments name what each is after; the chords are as
 * Glag writes them.
 * ========================================================================================== */
typedef struct { int8_t root; uint8_t n; int8_t iv[4]; uint16_t col; uint8_t bars; } gstep;
#define G9 (1u << 2)
#define G11 (1u << 5)
#define GS11 (1u << 6)
#define G13 (1u << 9)
#define GM7 (1u << 11)
#define GB9 (1u << 1)
#define MJ7 4, {0, 4, 7, 11}
#define DM7 4, {0, 4, 7, 10}
#define MN7 4, {0, 3, 7, 10}
#define SUS 4, {0, 5, 7, 10}
#define DIM 4, {0, 3, 6, 9}
#define MI6 4, {0, 3, 7, 9}
#define HDM 4, {0, 3, 6, 10}
#define MMJ 4, {0, 3, 7, 11}
#define MIN 3, {0, 3, 7, 0}
#define MAJ 3, {0, 4, 7, 0}
static const gstep GP_LIFT[] = {{0, MN7, G9 | G11, 4}, {10, DM7, G9 | G13, 4}};
static const gstep GP_RAIN[] = {{5, MJ7, G9 | GS11, 2}, {0, MJ7, G9 | G13, 2}, {5, MJ7, G9 | GS11, 2},
	{0, MJ7, G9 | G13, 2}, {2, MN7, G9 | G11, 1}, {4, DM7, GB9, 1}, {9, MN7, G9, 1}, {9, DIM, 0, 1},
	{10, MJ7, G9, 1}, {7, DM7, G9 | G13, 1}, {0, MJ7, G9 | G13, 2}};
static const gstep GP_PINES[] = {{0, MJ7, G9, 2}, {9, MN7, G9, 2}, {5, MJ7, G9 | GS11, 2}, {7, SUS, G9, 1},
	{7, MAJ, G9, 1}};
static const gstep GP_DOOM[] = {{0, MIN, G9, 4}, {8, MIN, G9, 4}, {5, MN7, G9, 4}, {7, MIN, G9 | G11, 4}};
static const gstep GP_CLICHE[] = {{0, MIN, G9, 2}, {0, MMJ, G9, 2}, {0, MN7, G9, 2}, {0, MI6, G9, 2},
	{5, MN7, G9, 2}, {7, DM7, GB9, 2}};
static const gstep GP_WALL[] = {{0, MAJ, G9 | GM7, 4}, {8, MAJ, G9 | GM7, 4}, {10, MAJ, G9, 4},
	{0, MIN, G9, 4}, {5, MIN, G9, 4}};
static const gstep GP_BALLAD[] = {{0, MJ7, G9 | G13, 2}, {9, MN7, G9, 2}, {2, MN7, G9 | G11, 2},
	{7, DM7, G9 | G13, 2}, {4, MN7, G11, 2}, {9, DM7, G9, 2}, {2, MN7, G9 | G11, 2}, {7, DM7, G9 | G13, 2}};
static const gstep GP_CLICHE2[] = {{0, MIN, G9, 2}, {0, MMJ, G9, 2}, {0, MN7, G9, 2}, {0, MI6, G9, 2},
	{5, MN7, G9, 2}, {7, DM7, GB9, 2}, {0, MN7, G9 | G11, 4}, {8, MJ7, G9, 4}, {5, MN7, G9, 2},
	{7, MAJ, G9, 2}};
static const gstep GP_ROYAL[] = {{5, MJ7, G9, 2}, {7, DM7, G9 | G13, 2}, {4, MN7, G11, 2}, {9, MN7, G9, 2}};
static const gstep GP_MARUSA[] = {{5, MJ7, G9, 2}, {4, DM7, GB9, 2}, {9, MN7, G9 | G11, 2}, {7, MN7, G9, 1},
	{0, DM7, G9 | G13, 1}};
static const gstep GP_TURN[] = {{0, MJ7, G9, 2}, {9, DM7, GB9, 2}, {2, MN7, G9 | G11, 2}, {7, DM7, G9 | G13, 2}};
static const gstep GP_VAMP[] = {{0, MN7, G9 | G11, 2}, {5, DM7, G9 | G13, 2}};
static const gstep GP_COAST[] = {{0, MJ7, G9 | GS11, 2}, {10, MJ7, G9, 2}, {5, MJ7, G9 | G13, 2}, {7, SUS, G9, 2}};
static const gstep GP_LETTER[] = {{0, MJ7, G9, 2}, {4, MN7, G11, 2}, {5, MJ7, G9, 2}, {5, MI6, G9, 2},
	{4, MN7, G9, 1}, {9, DM7, GB9, 1}, {2, MN7, G9 | G11, 2}, {7, DM7, G9 | G13, 2}};
static const gstep GP_FALL[] = {{5, MJ7, G9, 2}, {4, MN7, G11, 2}, {9, DM7, GB9, 2}, {2, MN7, G9, 2},
	{7, SUS, G9, 2}, {0, MJ7, G9 | G13, 2}};
static const gstep GP_CIRCLE[] = {{5, MN7, G9, 2}, {10, DM7, G9 | G13, 2}, {3, MJ7, G9, 2},
	{8, MJ7, G9 | GS11, 2}, {2, HDM, 0, 1}, {7, DM7, GB9, 1}, {0, MN7, G9 | G11, 2}};
static const gstep GP_TWOFIVE[] = {{2, MN7, G9, 2}, {7, DM7, G9, 2}, {4, MN7, G11, 2}, {9, MN7, G9, 2},
	{5, DM7, G9, 2}, {10, MJ7, G9, 2}, {4, MN7, G9, 1}, {9, DM7, GB9, 1}};
static const gstep GP_DIMBALLAD[] = {{0, MJ7, G9, 2}, {1, DIM, 0, 2}, {2, MN7, G9, 2}, {7, DM7, G9 | G13, 2},
	{4, MN7, G11, 2}, {3, DIM, 0, 2}, {2, MN7, G9 | G11, 2}, {7, SUS, G9, 2}};
static const gstep GP_WALKDOWN[] = {{5, MJ7, G9, 2}, {4, MN7, G11, 2}, {2, MN7, G9, 2}, {0, MJ7, G9 | G13, 2}};
static const gstep GP_SOPH[] = {{0, MJ7, G9, 1}, {9, MN7, G9, 1}, {2, MN7, G9, 1}, {7, DM7, G9 | G13, 1}};
static const gstep GP_TRAVEL[] = {{0, MJ7, G9, 2}, {11, DM7, GB9, 1}, {4, MN7, G9, 1}, {9, DM7, 0, 1},
	{2, MN7, G9, 1}, {7, DM7, G9 | G13, 2}};
static const gstep GP_WIST[] = {{5, MJ7, G9, 1}, {4, DM7, GB9, 1}, {9, MN7, G9, 1}, {2, MN7, G9, 1}};
static const gstep GP_INTER[] = {{0, MJ7, G9, 1}, {5, MJ7, G9, 1}, {5, MI6, G9, 1}, {0, MJ7, G9 | G13, 1}};
static const gstep GP_JTTOX[] = {{5, MJ7, G9, 1}, {4, DM7, GB9, 1}, {9, MN7, G9, 1}, {2, MN7, G9, 1},
	{7, DM7, G9 | G13, 2}, {0, MJ7, G9, 2}};
static const gstep GP_RECIPE[] = {{0, MJ7, G9, 1}, {4, DM7, GB9, 1}, {9, MN7, G9, 1}, {2, DM7, G9 | G13, 1},
	{2, MN7, G9, 1}, {7, DM7, G9 | G13, 1}, {0, MJ7, G9, 1}, {9, MN7, 0, 1}};
static const gstep GP_PRE1[] = {{2, MN7, G9, 1}, {4, MN7, G11, 1}, {5, MJ7, G9, 1}, {7, SUS, G9, 1}};
static const gstep GP_PRE2[] = {{4, MN7, G11, 1}, {9, DM7, GB9, 1}, {2, MN7, G9, 1}, {7, DM7, GB9, 1}};
static const gstep GP_PRE3[] = {{5, MJ7, G9, 1}, {6, DIM, 0, 1}, {7, DM7, G13, 1}, {7, SUS, G9, 1}};
static const gstep GP_BR1[] = {{8, MJ7, G9, 2}, {10, DM7, G9, 2}, {4, MN7, G11, 2}, {9, DM7, GB9, 2}};
/* Glag's World piece Lesnoto Brass (its progressions 63 and 75): i two bars, iv, V7; the
 * bridge III, VII, i, V7. (v5: in four, lamplight's; its 7/8 is gone, its melodies kept) */
static const gstep GP_LESNOTO[] = {{0, MIN, 0, 2}, {5, MIN, 0, 1}, {7, DM7, 0, 1}};
static const gstep GP_LESBR[] = {{3, MAJ, 0, 1}, {10, MAJ, 0, 1}, {0, MIN, 0, 1}, {7, DM7, 0, 1}};
/* v5: Glag's minor ones (its 32-34, 37, 38, 41, 52, 55): the minor i m11, iv m9, bVII13,
 * bIIImaj9, its chorus and pre-chorus; a minor ballad and its chorus; Dorian's bridge; the
 * lounge giallo's minor bossa; the teen melodrama's minor (i, bVI, bVII, i, iv, V7b9) */
static const gstep GP_MINV[] = {{0, MN7, G9 | G11, 1}, {5, MN7, G9, 1}, {10, DM7, G9 | G13, 1}, {3, MJ7, G9, 1}};
static const gstep GP_MINC[] = {{8, MJ7, G9, 1}, {10, DM7, G9, 1}, {7, MN7, G11, 1}, {0, MN7, G9, 1}};
static const gstep GP_MINP[] = {{2, HDM, 0, 2}, {7, DM7, GB9, 2}};
static const gstep GP_MINB[] = {{0, MN7, G9, 1}, {8, MJ7, G9, 1}, {5, MN7, G9, 1}, {7, DM7, GB9, 1}};
static const gstep GP_MINC2[] = {{3, MJ7, G9, 1}, {8, MJ7, G9 | GS11, 1}, {2, HDM, 0, 1}, {7, DM7, GB9, 1}};
static const gstep GP_DORB[] = {{8, MJ7, G9 | GS11, 2}, {10, DM7, G9, 2}, {0, MN7, G9, 4}};
static const gstep GP_BOSSA[] = {{0, MI6, G9, 2}, {5, MN7, G9, 2}, {10, DM7, G9 | G13, 1}, {3, MJ7, G9, 1},
	{8, MJ7, GS11, 2}, {2, HDM, 0, 1}, {7, DM7, GB9, 1}, {0, MMJ, G9, 2}};
static const gstep GP_LAMENT[] = {{0, MIN, 0, 2}, {8, MAJ, 0, 2}, {10, MAJ, 0, 2}, {0, MIN, 0, 2}, {5, MIN, 0, 2},
	{7, DM7, GB9, 2}};
/* v9: embers' darker chords (Bohren's): the minor with its major seventh, bVI with the sharp
 * eleventh, iv9, V7b9; and the Neapolitan: i9, bII maj7#11, V7b9, i(maj7), bVI maj9 */
static const gstep GP_EMBERS[] = {{0, MMJ, G9, 4}, {8, MJ7, G9 | GS11, 4}, {5, MN7, G9, 4}, {7, DM7, GB9, 4}};
static const gstep GP_NEAP[] = {{0, MN7, G9, 4}, {1, MJ7, GS11, 2}, {7, DM7, GB9, 2}, {0, MMJ, G9, 4},
	{8, MJ7, G9, 4}};
/* v11: umbrella's wistful city pop: IVmaj9 to the borrowed iv6 (the minor iv, the sigh), iii,
 * vi, ii; and IVmaj7, V/vi (III7b9), vi9, the turn through bVII9 to Isus */
static const gstep GP_UMBR[] = {{5, MJ7, G9 | G13, 2}, {5, MI6, G9, 2}, {4, MN7, G11, 2}, {9, MN7, G9, 1},
	{2, MN7, G9, 1}};
static const gstep GP_UMBR2[] = {{5, MJ7, G9, 2}, {4, DM7, GB9, 2}, {9, MN7, G9, 2}, {10, DM7, G9 | G13, 1},
	{0, SUS, G9, 1}};
/* v15: umbrella as the Berlin School (asked: Tangerine Dream's and Schulze's sequencer years):
 * minor triads held four bars under the sequence, i, bVI, bVII, i; i held long, iv, v; i, bIII,
 * bVII, iv9 */
static const gstep GP_BERLIN[] = {{0, MIN, G9, 4}, {8, MAJ, 0, 4}, {10, MAJ, 0, 4}, {0, MIN, 0, 4}};
static const gstep GP_BERLIN2[] = {{0, MIN, G9, 8}, {5, MIN, 0, 4}, {7, MIN, G11, 4}};
static const gstep GP_BERLIN3[] = {{0, MIN, G9, 4}, {3, MAJ, G9, 4}, {10, MAJ, 0, 4}, {5, MN7, G9, 4}};
/* v16, tide (asked: thicker, F# minor, the progression pasted, 90 bpm at x8): eight bars of
 * thirty-two beats, the changes pushed an eighth early; GB_8 marks a length in eighths, not
 * bars (the chord moves off the bar line): v (6 beats), iv (2), VI (5.5), III over its third
 * (2), v over its third (2), iv (6.5), i (3), III (5) */
#define GB_8 0x80u
static const gstep GP_TIDE[] = {{7, MIN, G9, GB_8 | 12}, {5, MIN, 0, GB_8 | 4}, {8, MAJ, G9, GB_8 | 11},
	{7, 3, {0, 3, 8, 0}, 0, GB_8 | 4}, {10, 3, {0, 4, 9, 0}, 0, GB_8 | 4}, {5, MIN, G11, GB_8 | 13},
	{0, MIN, G9, GB_8 | 6}, {3, MAJ, G9, GB_8 | 10}};
#define GP(a) {a, (uint8_t)(sizeof a / sizeof a[0])}
static const struct { const gstep *s; uint8_t n; } GPROG[LL_NPROG] = {
	GP(GP_LIFT), GP(GP_RAIN), GP(GP_PINES), GP(GP_DOOM), GP(GP_CLICHE), GP(GP_WALL), GP(GP_BALLAD),
	GP(GP_CLICHE2), GP(GP_ROYAL), GP(GP_MARUSA), GP(GP_TURN), GP(GP_VAMP), GP(GP_COAST),
	GP(GP_LETTER), GP(GP_FALL), GP(GP_CIRCLE), GP(GP_TWOFIVE), GP(GP_DIMBALLAD), GP(GP_WALKDOWN),
	GP(GP_SOPH), GP(GP_TRAVEL), GP(GP_WIST), GP(GP_INTER), GP(GP_JTTOX), GP(GP_RECIPE),
	GP(GP_PRE1), GP(GP_PRE2), GP(GP_PRE3), GP(GP_BR1), GP(GP_LESNOTO), GP(GP_LESBR),
	GP(GP_MINV), GP(GP_MINC), GP(GP_MINP), GP(GP_MINB), GP(GP_MINC2), GP(GP_DORB), GP(GP_BOSSA),
	GP(GP_LAMENT), GP(GP_EMBERS), GP(GP_NEAP), GP(GP_UMBR), GP(GP_UMBR2),
	GP(GP_BERLIN), GP(GP_BERLIN2), GP(GP_BERLIN3), GP(GP_TIDE),
};
const char *const LL_PROG_NAME[LL_NPROG] = {
	"lift: i, bVII7", "rain: IV, I, the long turn home", "pines: I, vi, IV, V",
	"doom: i, bvi, iv, v", "line cliche", "the wall: I, bVI, bVII, i, iv", "ballad",
	"line cliche, then away", "royal road: IV, V, iii, vi", "marusa: IV, III7, vi, v, I7",
	"turnaround: I, VI7, ii, V", "Dorian vamp: i, IV9", "the coast: I#11, bVII, IV, Vsus",
	"summer letter: with the minor iv", "the fall: IV, iii, VI7, ii, Vsus, I",
	"minor circle", "two-five: ii, V, iii, vi, IV7, bVII", "diminished ballad",
	"walk down: IV, iii, ii, I", "sophisticated: I, vi, ii, V", "travelling: secondary dominants",
	"wistful: IV, III7, vi, ii", "interchange: I, IV, iv, I", "two of us: IV, III7, vi, ii, V, I",
	"blueprint: I, III7, vi, II, ii, V", "pre-chorus: ii, iii, IV, Vsus",
	"pre-chorus: iii, VI7, ii, V7", "pre-chorus: IV, #iv dim, V", "bridge: bVI, bVII, iii, VI7",
	"lesnoto: i, iv, V7", "lesnoto bridge: III, VII, i, V7",
	"minor: i11, iv9, bVII13, bIII9", "minor chorus: bVI9, bVII9, v, i", "minor pre-chorus: ii half-dim, V7b9",
	"minor ballad: i9, bVI9, iv9, V7b9", "its chorus: bIII9, bVI#11, ii half-dim, V7b9",
	"Dorian bridge: bVI#11, bVII9, i9", "minor bossa", "lament: i, bVI, bVII, i, iv, V7b9",
	"embers: i(maj7), bVI#11, iv9, V7b9", "Neapolitan: i9, bII#11, V7b9, i(maj7), bVI9",
	"umbrella: IV9, iv6, iii, vi, ii", "umbrella: IV, III7, vi9, bVII9, Isus",
	"Berlin: i, bVI, bVII, i", "Berlin: i held, iv, v", "Berlin: i, bIII, bVII, iv9",
	"the tide: v, iv, VI, III/3, v/3, iv, i, III",
};
const char *const LL_GLUE_NAME[LL_NGLUE] = {
	"the drums alone", "the bass alone", "stop time", "kime", "ritardando", "wash",
	"filter sweep", "dub", "half-time vamp",
};
/* The harbors with progressions after Glag's: embers and fog its noir side (Bohren's pages
 * turning, the line cliche, Ascenseur's i and bVII7; v5: its minor ballads, the bossa, the
 * lament), off-world Vangelis's, lamplight the lesnoto's and the noir's minor, the sequencer
 * and full bloom city pop. A hit picks one (full bloom two: a verse and a chorus, in a song
 * form). */
const int8_t LL_HARBOR_GPROG[16][7] = {
	{-1}, {LL_PROG_EMBERS, LL_PROG_NEAP, LL_PROG_DOOM, LL_PROG_CLICHE, LL_PROG_MINB, LL_PROG_LAMENT,
	-1}, {-1}, {-1},
	{LL_PROG_BERLIN, LL_PROG_BERLIN2, LL_PROG_BERLIN3, -1},
	{-1}, {-1}, {-1},
	{-1}, {LL_PROG_CLICHE2, LL_PROG_DOOM, LL_PROG_WALL, LL_PROG_CLICHE, LL_PROG_LAMENT, LL_PROG_MINC, -1},
	{LL_PROG_TIDE, -1},
	{LL_PROG_RAIN, LL_PROG_PINES, -1},
	{LL_PROG_DOOM, LL_PROG_LIFT, LL_PROG_CLICHE2, LL_PROG_LAMENT, LL_PROG_MINB, LL_PROG_LESNOTO,
	-1}, {-1},   /* (v16, lamplight after the noir guide: pages turning, Elevator, the line cliche) */
	{LL_PROG_ROYAL, LL_PROG_FALL, LL_PROG_COAST, LL_PROG_TWOFIVE, LL_PROG_WALKDOWN, -1},
	{LL_PROG_JTTOX, LL_PROG_MARUSA, LL_PROG_RECIPE, LL_PROG_TRAVEL, LL_PROG_TURN, LL_PROG_SOPH, -1},
};
/* Grid steps to a progression's bar: the city pop harbors' grid is in sixteenths, the others'
 * in eighths (v5: the lesnoto's 7/8 gone) */
static const uint8_t HARBOR_BAR[16] = {8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 16, 16};
/* v7: full bloom's noir counts eighths, as Glag's noir does (its brushes, the upright in two,
 * the melody's eighths), the step twice as long */
static int hbar(const ll_out *o, int h)
{
	return h == 15 && o->world == 1 ? 8 : HARBOR_BAR[h];
}
/* a kime's figure: in 16ths the hook's dotted push (X..X..X...X.X...), in 8ths the 3 + 3 + 2 */
static int kime_on(int bar, int k)
{
	if (bar == 16)
		return (0x1449u >> k) & 1u;
	return k == 0 || k == 3 || k == 6;
}
/* Song forms (Glag's), for full bloom. A section plays its progression
 * through until it has its bars (a glue: just its bars). The glue between big sections is
 * drawn from the harbor's list, never the same twice running, each once before any again;
 * the last chorus is a notch up (full bloom's a semitone, as Glag's city pop lifts it). */
enum { SEC_VERSE, SEC_PRE, SEC_CHORUS, SEC_BRIDGE, SEC_GLUE };
typedef struct { uint8_t sec, bars; } fsec;
typedef struct { const fsec *f; uint8_t n; int8_t bridge, lift_k; const char *glue; } hform;
static const fsec FORM_BLOOM[] = {{SEC_VERSE, 8}, {SEC_PRE, 4}, {SEC_CHORUS, 8}, {SEC_GLUE, 2},
	{SEC_VERSE, 8}, {SEC_PRE, 4}, {SEC_CHORUS, 8}, {SEC_BRIDGE, 8}, {SEC_GLUE, 2}, {SEC_CHORUS, 8}};
/* glue letters as Glag's: D the drums alone, B the bass, S stop time, K kime, R ritardando,
 * W wash, F filter sweep, U dub, H the half-time vamp. Full bloom's from city pop's list (v5:
 * stop time in the ritardando's place: a slowing grid dragged the whole band) */
static const hform HF_BLOOM = {FORM_BLOOM, 10, LL_PROG_BR1, 1, "HWUKFSD"};
static const hform *form_of(int h) { return h == 15 ? &HF_BLOOM : 0; }
/* How much each harbor's arp plays in phrases (cfg.phrasing): embers and fog as Glag's noir
 * leads, off-world's tenor, the ballads' singing leads a little */
const float LL_HARBOR_PHRASE[16] = {0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.35f, 0.5f, 0.85f,   /* (v14: dripping) */   /* (v10: glass in phrases) */
	0.4f, 0.85f, 0.0f, 0.6f, 0.35f, 0.3f, 0.0f, 0.3f};

/* v14: the harbors the melody review's lessons are for (0001 0100 0101 0110 0111 1000 1001
 * 1100); the others stay as they were at home and only stray in the bolder times round */
#define LL_WORK_MASK ((1u << 1) | (1u << 4) | (1u << 5) | (1u << 6) | (1u << 7) | (1u << 8) | \
	(1u << 9) | (1u << 12))
#define LL_WORK(h) ((h) >= 0 && (h) < 16 && ((LL_WORK_MASK >> (h)) & 1u))
/* a deal that changes nothing (the harbors as they were) */
static const ll_deal D_PLAIN = {.arc = 0, .reg = 0, .kmove = 0, .sthr = 0.6f, .mret = 0.0f,
	.home_p = -1.0f, .space_k = 1.0f, .sparse_k = 1.0f, .arp_arc = 0.0f, .ga = -1, .gb = -1};
/* how bold each time round the arc is: home, then bolder, boldest, home again */
static const float ADV[4] = {0.0f, 0.35f, 0.7f, 1.0f};

const char *const LL_HARBOR_NAME[16] = {
	"room tone", "embers", "wind", "Geiger", "umbrella", "dripping", "glass", "aurora",
	"monolith", "fog", "tide", "off-world", "lamplight", "submerged", "sequencer",
	"full bloom",
};
const char *const LL_PARAM_NAME[LL_NP] = {
	"body", "detune", "arp_prob", "arp_rate", "morph", "res", "reverb", "crackle", "noise",
	"sweep", "decay", "swing", "chord_s",
};
const char *const LL_SOURCE_NAME[LL_NSRC] = {"logistic", "sine", "riemann", "zeta"};

/* ============================================================================================
 * small maths, no libm
 * ========================================================================================== */
static inline uint32_t xs32(uint32_t *s)
{
	uint32_t x = *s;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	return *s = x;
}
static inline float runi(uint32_t *s) { return (float)(xs32(s) >> 8) * (1.0f / 16777216.0f); }
static inline float rbip(uint32_t *s) { return runi(s) * 2.0f - 1.0f; }
static inline float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline float wild(float x) { return 4.0f * x * (1.0f - x); }
static inline float fsqrt(float x) { return x > 0.0f ? __builtin_sqrtf(x) : 0.0f; }   /* VSQRT */
static inline float smoothstep(float x) { x = clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }

/* log2 of x > 0 (+-0.005) and 2^x (|x| < 24), no libm */
static float flog2(float x)
{
	float l = 0.0f;
	if (!(x > 1e-12f))
		return -40.0f;
	while (x >= 2.0f) {
		x *= 0.5f;
		l += 1.0f;
	}
	while (x < 1.0f) {
		x *= 2.0f;
		l -= 1.0f;
	}
	return l + (-0.34484843f * x + 2.02466578f) * x - 1.67487759f;
}
static float fexp2(float x)
{
	x = clampf(x, -24.0f, 24.0f);
	int i = (int)x;
	if ((float)i > x)
		i--;
	const float f = x - (float)i;
	float y = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * 0.0096181f)));
	for (; i > 0; i--)
		y *= 2.0f;
	for (; i < 0; i++)
		y *= 0.5f;
	return y;
}

float ll_sin_turns(float t)
{
	t -= (float)(int32_t)t;            /* (-1, 1) */
	if (t < 0.0f)
		t += 1.0f;                     /* [0, 1)  */
	if (t > 0.75f)
		t -= 1.0f;                     /* sin(2 pi (t - 1)) */
	else if (t > 0.25f)
		t = 0.5f - t;                  /* sin(2 pi (1/2 - t)) */
	const float x = t * 6.28318531f, x2 = x * x;   /* |x| <= pi/2: Taylor to x^9, err < 4e-6 */
	return x * (1.0f + x2 * (-1.66666667e-1f + x2 * (8.33333333e-3f +
		x2 * (-1.98412698e-4f + x2 * 2.75573192e-6f))));
}

/* (2/pi) asin(sqrt(x)): the logistic map's invariant density at lambda = 4 is the arcsine
 * law, piled up at 0 and 1; this spreads it evenly so tonal gravity, not the map's density,
 * decides which degrees come up. Abramowitz & Stegun 4.4.45, |err| < 7e-5. */
static float uniformize(float x)
{
	const float s = fsqrt(clampf(x, 0.0f, 1.0f));
	const float a = 1.5707288f + s * (-0.2121144f + s * (0.0742610f - s * 0.0187293f));
	return 1.0f - 0.63661977f * fsqrt(1.0f - s) * a;
}

void ll_morph_gains(float morph, float *lp, float *bp, float *hp)
{
	morph = clampf(morph, 0.0f, 1.0f);
	if (morph < 0.5f) {                /* low-pass to band-pass, equal power */
		const float a = morph * 0.5f;  /* quarter turn over the half */
		*lp = ll_sin_turns(a + 0.25f);
		*bp = ll_sin_turns(a);
		*hp = 0.0f;
	} else {
		const float a = (morph - 0.5f) * 0.5f;
		*lp = 0.0f;
		*bp = ll_sin_turns(a + 0.25f);
		*hp = ll_sin_turns(a);
	}
}

/* ============================================================================================
 * set-up
 * ========================================================================================== */
void ll_config_default(ll_config *c)
{
	c->tick_hz = LL_TICK_HZ;
	c->shape = LL_SHAPE_SINE;
	c->lambda_mode = LL_LAMBDA_WILD;
	c->source_shared = 0;
	c->gapgen = LL_GAP_LOGISTIC;
	c->dyads = 1;
	c->snap = LL_SNAP;
	c->smooth = LL_SMOOTH;
	c->jitter = LL_JITTER;
	c->mem_tau = LL_MEM_TAU;
	c->mem_amount = LL_MEM_AMOUNT;
	c->spread_threshold = LL_SPREAD_THRESHOLD;
	/* 0 up: the brief does not say; open water plays round-robin over all four.
	 * 1 up: one voice, the bass. 2-3: round-robin over the up ones. 4: unison. */
	c->spread_rule[0] = LL_SPREAD_ROBIN_ALL;
	c->spread_rule[1] = LL_SPREAD_SINGLE;
	c->spread_rule[2] = LL_SPREAD_ROBIN_UP;
	c->spread_rule[3] = LL_SPREAD_ROBIN_UP;
	c->spread_rule[4] = LL_SPREAD_UNISON;
	c->stagger_ms = LL_STAGGER_MS;
	c->norepeat_w = LL_NOREPEAT_W;
	c->coupling = LL_COUPLING;
	c->depth_coupling = LL_DEPTH_COUPLING;
	c->chaos = LL_CHAOS;
	c->ratchet_p = LL_RATCHET_P;
	c->swing = LL_SWING;
	c->jit_ms = LL_JIT_MS;
	c->chop_p = LL_CHOP_P;
	c->crackle_hz = LL_CRACKLE_HZ;
	c->zeta_speed = LL_ZETA_SPEED;
	c->zeta_thin = LL_ZETA_THIN;
	c->zeta_floor = LL_ZETA_FLOOR;
	c->chord_s = LL_CHORD_S;
	c->scale = LL_SCALE;
	c->family = LL_FAMILY;
	c->key = LL_KEY;
	c->harbor_modes = LL_HARBOR_MODES;
	c->latch_s = LL_LATCH_S;
	c->roll = LL_ROLL;
	c->time_shapes = LL_TIME_SHAPES;
	c->grid_lock = LL_GRID_LOCK;
	c->phrasing = LL_PHRASING;
	c->gchords = LL_GCHORDS;
	c->melody = LL_MELODY;
}

void ll_init(ll_engine *e, const ll_config *cfg, uint32_t seed)
{
	uint8_t *p = (uint8_t *)e;
	for (unsigned i = 0; i < sizeof *e; i++)
		p[i] = 0;
	if (cfg)
		e->cfg = *cfg;
	else
		ll_config_default(&e->cfg);
	seed = seed ? seed : 0x9E3779B9u;
	e->rng_main = seed;
	e->rng_jit = seed ^ 0x6C8E9CF5u;
	e->rng_crk = seed ^ 0x2545F491u;
	if (!e->rng_jit)
		e->rng_jit = 1;
	if (!e->rng_crk)
		e->rng_crk = 2;
	for (int k = 0; k < 8; k++)
		(void)xs32(&e->rng_main);
	for (int i = 0; i <= LL_NV; i++) {
		e->lx[i] = 0.2f + 0.6f * runi(&e->rng_main);
		e->sph[i] = runi(&e->rng_main);
		e->last_v[i] = e->last_v2[i] = 0.5f;
	}
	for (int i = 0; i < LL_NV; i++) {
		e->ph[i] = runi(&e->rng_main);
		e->out.smooth_src[i] = 0.5f;
		e->out.lfo[i] = ll_sin_turns(e->ph[i]);
	}
	e->gx = 0.31f;
	e->gap_ball = 0.0f;
	e->countdown = 0.5f;
	e->last_note = -1000;
	for (int i = 0; i < LL_NV; i++)
		e->voice_last[i] = -1000;
	e->last_interval = 0;
	e->robin_dir = 1;
	e->last_voice = -1;
	e->chord_left = e->cfg.chord_s;
	e->zero_i = 4;
	e->out.time_scale = 1.0f;
	e->out.playing = 1;
	e->src_type = LL_SRC_LOGISTIC;
	e->out.harbor = -1;
	e->out.scale = e->cfg.scale;
	e->out.family = e->cfg.family;
	e->out.key = e->cfg.key;
	e->out.latched = -1;
	e->out.harmony = -1;
	e->out.spread = -1;
	for (int k = 0; k < LL_NSPREAD; k++) {
		int same = 1;
		for (int i = 0; i <= LL_NV; i++)
			same &= LL_SPREAD_PRESET[k][i] == e->cfg.spread_rule[i];
		if (same)
			e->out.spread = k;
	}
	e->out.pat_len = 8;
	e->out.every = 1;
	e->v_h = -1;
	e->d_home = e->d = D_PLAIN;
	e->out.arc_s = 240.0f;
	e->out.tf = 1.0f;
	e->out.world = 0;
	e->out.wglue = 0;
	e->out.mutate = 1.0f;
	e->rng_roll = seed ^ 0x8F1BBCDCu;
	if (!e->rng_roll)
		e->rng_roll = 3;
	e->seed = seed;
	e->grid_left = 0.5f;
	e->m_to = -2;
	e->at = -1;
	e->out.scene_at = -1;
	e->out.scene_to = -2;
	e->out.prog = -1;
	e->out.section = -1;
	e->out.glue = -1;
	e->out.mel_part = -1;
	e->m_wait = 1;
	e->out.rit = 1.0f;
	e->out.bar_len = 8;
	e->glue_last = -1;
	e->glue_ext = 0;
	e->out.next_root = -99;
}

void ll_faders(ll_engine *e, const float raw[LL_NV])
{
	for (int i = 0; i < LL_NV; i++)
		e->hand[i] = clampf(raw[i], 0.0f, 1.0f);       /* (the engine's raw: scene_tick) */
	if (!e->have_faders) {
		for (int i = 0; i < LL_NV; i++) {
			e->raw[i] = e->hand[i];
			e->sm[i] = e->raw[i];
			e->out.mem[i] = -1.0f;       /* taken from the first conditioned value */
		}
		e->have_faders = 1;
	}
}

void ll_kick(ll_engine *e, int v)
{
	if (v < 0 || v >= LL_NV)
		return;
	e->kick[v] = 1.0f;
	e->ph[v] += 0.25f;
	if (e->ph[v] >= 1.0f)
		e->ph[v] -= 1.0f;
	e->gap_ball = 0.0f;                  /* the bouncing ball starts again */
}

void ll_freeze(ll_engine *e, int v)
{
	if (v >= 0 && v < LL_NV)
		e->frozen[v] = !e->frozen[v];
}

void ll_time_step(ll_engine *e, int dir)
{
	const float k = dir > 0 ? 1.41421356f : 0.70710678f;
	e->out.time_scale = clampf(e->out.time_scale * k, 0.125f, 8.0f);
	if (e->m_to != -2) {                             /* a morph: both its ends move */
		e->ts_from = clampf(e->ts_from * k, 0.125f, 8.0f);
		e->ts_to = clampf(e->ts_to * k, 0.125f, 8.0f);
	}
}

void ll_time_set(ll_engine *e, float ts) { e->out.time_scale = clampf(ts, 0.125f, 8.0f); }

void ll_source_cycle(ll_engine *e, int dir)
{
	e->src_type = (e->src_type + (dir < 0 ? LL_NSRC - 1 : 1)) % LL_NSRC;
}

void ll_source_set(ll_engine *e, int s)
{
	if (s >= 0 && s < LL_NSRC)
		e->src_type = s;
}

void ll_play(ll_engine *e, int on) { e->out.playing = on ? 1 : 0; }

/* ============================================================================================
 * notes
 * ========================================================================================== */
int ll_scale_step(int family, int mode, int i)
{
	if (family == LL_FAM_JAPAN)
		return JAPAN[(mode < 0 ? 0 : mode) % 5][i];
	if (family >= LL_FAM_PENT || family < 0)
		return PENT[(mode < 0 ? 0 : mode) % 5][i];
	mode = (mode < 0 ? 0 : mode) % 7;
	const int j = mode + i;
	return j < 7 ? PARENT[family][j] - PARENT[family][mode] :
		PARENT[family][j - 7] + 12 - PARENT[family][mode];
}

int ll_key_midi(int pc)
{
	pc %= 12;
	if (pc < 0)
		pc += 12;
	return 45 + (pc + 3) % 12;          /* A2 .. G#3: D is 50, the brief's D3 */
}

static int midi_of(const ll_engine *e, int d)
{
	int oct = d >= 0 ? d / 7 : -((-d + 6) / 7);
	int idx = d - 7 * oct;
	if (e->out.gchord)                               /* a chromatic chord's own seven */
		return e->out.key + 12 * oct + e->out.mel[idx];
	return e->out.key + 12 * oct + ll_scale_step(e->out.family, e->out.scale, idx);
}

int ll_midi(const ll_engine *e, int degree) { return midi_of(e, degree); }

/* One step to the key's tonic: degrees 1-3 down, 4-6 up (to the tonic an octave above).
 * The tonic itself cannot move toward itself, so it goes up a step. */
static int nudge(int d)
{
	int m = d % 7;
	if (m < 0)
		m += 7;
	if (m == 0)
		return d + 1;
	return m <= 3 ? d - 1 : d + 1;
}

/* Source value (0..1) to a degree 0..13 above the chord root, by weighted probability. */
static int gravity(float v, float w)
{
	float wt[14], sum = 0.0f;
	for (int k = 0; k < 14; k++) {
		wt[k] = GRAVITY[k % 7] + w * (1.0f - GRAVITY[k % 7]);
		sum += wt[k];
	}
	float target = clampf(v, 0.0f, 0.99999f) * sum;
	for (int k = 0; k < 14; k++) {
		target -= wt[k];
		if (target < 0.0f)
			return k;
	}
	return 13;
}

static void zeta_at(float t, float *re, float *im)
{
	float f = t * (1.0f / LL_ZETA_STEP);
	if (f < 0.0f)
		f = 0.0f;
	int i = (int)f;
	if (i >= LL_ZETA_N - 1) {
		i = LL_ZETA_N - 2;
		f = (float)(LL_ZETA_N - 1);
	}
	const float a = f - (float)i, k = LL_ZETA_SCALE / 32767.0f;
	*re = k * ((float)ll_zeta_tab[i][0] + a * (float)(ll_zeta_tab[i + 1][0] - ll_zeta_tab[i][0]));
	*im = k * ((float)ll_zeta_tab[i][1] + a * (float)(ll_zeta_tab[i + 1][1] - ll_zeta_tab[i][1]));
}

/* Step source s (a voice, or LL_NV for the shared one). Two values when the source has them. */
static void src_step(ll_engine *e, int s, float *v1, float *v2, int *has2)
{
	const float w = e->out.wg;
	*has2 = 0;
	*v2 = 0.5f;
	switch (e->src_type) {
	case LL_SRC_LOGISTIC: {
		float x = e->out.lambda * e->lx[s] * (1.0f - e->lx[s]);
		if (!(x > 1e-6f && x < 0.999999f))          /* fell onto 0 or 1, or NaN: re-seed */
			x = 0.2f + 0.6f * runi(&e->rng_main);
		e->lx[s] = x;
		*v1 = uniformize(x);
		break;
	}
	case LL_SRC_SINE:
		e->sph[s] += 0.071f + 0.21f * w;
		if (e->sph[s] >= 1.0f)
			e->sph[s] -= 1.0f;
		*v1 = 0.5f + 0.5f * ll_sin_turns(e->sph[s]);
		*v2 = 0.5f + 0.5f * ll_sin_turns(e->sph[s] + 0.25f);
		*has2 = 1;
		break;
	case LL_SRC_RIEMANN: {
		/* sph in turns: x = 2 pi sph, and sin(n^2 x) = sin_turns(n^2 sph), all 1-periodic */
		e->sph[s] += 0.049f + 0.143f * w;           /* 0.31 .. 1.21 rad a step */
		if (e->sph[s] >= 1.0f)
			e->sph[s] -= 1.0f;
		const float t = e->sph[s];
		const float r = ll_sin_turns(t) + 0.25f * ll_sin_turns(4.0f * t) +
			(1.0f / 9.0f) * ll_sin_turns(9.0f * t) + 0.0625f * ll_sin_turns(16.0f * t);
		*v1 = 0.5f + 0.5f * r * (1.0f / 1.4236111f);
		break;
	}
	default: {                                       /* LL_SRC_ZETA: shared t */
		float re, im;
		zeta_at(e->out.zeta_t, &re, &im);
		*v1 = 0.5f + 0.5f * clampf(re * 0.4f, -1.0f, 1.0f);
		*v2 = 0.5f + 0.5f * clampf(im * 0.4f, -1.0f, 1.0f);
		*has2 = 1;
		break;
	}
	}
	e->last_v[s] = *v1;
	e->last_v2[s] = *v2;
	e->last_has2[s] = *has2;
}

/* ============================================================================================
 * the queue: events wait here for their tick, in time order
 * ========================================================================================== */
static void q_push(ll_engine *e, const ll_event *ev)
{
	if (e->nq >= LL_QUEUE) {
		e->dropped++;
		return;
	}
	int i = e->nq++;
	while (i > 0 && (e->q[i - 1].tick > ev->tick ||
		(e->q[i - 1].tick == ev->tick && e->q[i - 1].frac > ev->frac))) {
		e->q[i] = e->q[i - 1];
		i--;
	}
	e->q[i] = *ev;
}

/* An event at this tick's fraction frac, delayed by d seconds. */
static void at_time(const ll_engine *e, ll_event *ev, float frac, float d)
{
	float f = frac + d * e->cfg.tick_hz;
	uint32_t whole = (uint32_t)f;
	float rest = f - (float)whole;
	if (rest > 0.999f) {             /* within 10 us of the next tick: that tick's start */
		whole++;
		rest = 0.0f;
	}
	ev->tick = e->tick + whole;
	ev->frac = rest;
}

/* ============================================================================================
 * one arp tick
 * ========================================================================================== */
static float next_gap(ll_engine *e, float g0)
{
	float gap = g0;
	switch (e->cfg.gapgen) {
	case LL_GAP_LOGISTIC: {
		const float lam = LL_LAMBDA_LO + LL_LAMBDA_SPAN * e->out.wg;
		e->gx = lam * e->gx * (1.0f - e->gx);
		if (!(e->gx > 1e-6f && e->gx < 0.999999f))
			e->gx = 0.31f;
		gap = g0 * (e->cfg.grid_lock ? 0.5f + 3.0f * e->gx : 0.35f + 1.3f * e->gx);
		break;
	}
	case LL_GAP_ZETA: {
		/* consecutive zero spacing over the local mean spacing (8 either side): mean 1 */
		int z = e->zero_i;
		const float local = (ll_zeta_zeros[z + 4] - ll_zeta_zeros[z - 4]) * 0.125f;
		gap = g0 * (ll_zeta_zeros[z + 1] - ll_zeta_zeros[z]) / local * (e->cfg.grid_lock ? 1.5f : 1.0f);
		e->zero_i = z + 1 >= LL_ZETA_NZEROS - 5 ? 4 : z + 1;
		break;
	}
	case LL_GAP_BALL:
		/* each gap 0.8 of the last; a kick starts it again, and so does reaching the floor
		 * (the brief resets it only on a button; without a floor it would buzz forever) */
	{
		/* (grid_lock: from a half note down to sixteenths, 8 6 6 4 3 3 2 2 1 1 steps) */
		const float top = e->cfg.grid_lock ? 8.0f : 2.0f, floor = e->cfg.grid_lock ? 0.9f : 0.12f;
		e->gap_ball = e->gap_ball <= 0.0f ? top * g0 : e->gap_ball * 0.8f;
		if (e->gap_ball < floor * g0)
			e->gap_ball = top * g0;
	}
		gap = e->gap_ball;
		break;
	default:                                         /* LL_GAP_CROSS: the grid, see arp() */
		break;
	}
	/* At the rails the gap snaps to the steady grid; the generator has it only in open water.
	 * Faster times (time_shapes) pull it toward the grid too. */
	float pull = e->out.wg;
	if (e->cfg.time_shapes && e->out.tpos > 0.0f)
		pull *= 1.0f - 0.8f * clampf(e->out.tpos * (1.0f / 3.0f), 0.0f, 1.0f);
	gap = g0 + pull * (gap - g0);
	return gap < LL_MIN_GAP ? LL_MIN_GAP : gap;
}

/* Which voices this event reaches. Returns how many, in vs[]. */
static int spread(ll_engine *e, int vs[LL_NV])
{
	const ll_out *o = &e->out;
	int rule = e->cfg.spread_rule[o->up];
	if (rule == LL_SPREAD_SINGLE) {
		vs[0] = 0;
		return 1;
	}
	if (rule == LL_SPREAD_UNISON) {
		for (int i = 0; i < LL_NV; i++)
			vs[i] = i;
		return LL_NV;
	}
	int cand[LL_NV], n = 0;
	for (int i = 0; i < LL_NV; i++)
		if (rule == LL_SPREAD_ROBIN_ALL || (rule == LL_SPREAD_ROBIN_HIGH && i > 0) ||
			(rule == LL_SPREAD_ROBIN_UP && o->x[i] > e->cfg.spread_threshold))
			cand[n++] = i;
	if (n < 2) {                                     /* nothing to rotate: all four */
		n = 0;
		for (int i = 0; i < LL_NV; i++)
			cand[n++] = i;
	}
	/* where the last voice sits among the candidates (or the start) */
	int at = -1;
	for (int k = 0; k < n; k++)
		if (cand[k] == e->last_voice)
			at = k;
	if (runi(&e->rng_main) < 0.10f * o->wg)
		e->robin_dir = -e->robin_dir;                /* an occasional reverse */
	int step = e->robin_dir;
	if (runi(&e->rng_main) < 0.15f * o->wg)
		step *= 2;                                   /* an occasional skip */
	int k = at < 0 ? 0 : ((at + step) % n + n) % n;
	if (cand[k] == e->last_voice)                    /* never the same voice twice running */
		k = (k + 1) % n;
	vs[0] = cand[k];
	return 1;
}

static void ev_clear(ll_event *ev)
{
	ev->tick = 0;
	ev->frac = 0.0f;
	ev->type = LL_EV_NOTE;
	ev->voice = 0;
	ev->flags = 0;
	ev->source = 0;
	ev->degree = 0;
	ev->note = -1;
	ev->note2 = -1;
	ev->interval = 0;
	ev->vel = 0.0f;
	ev->length = 0.0f;
	ev->gap = 0.0f;
	ev->value = 0.0f;
}

/* ============================================================================================
 * the latch: which harbor sets the harmony, and what a hit rolls
 * ========================================================================================== */
/* any of n but cur */
static int other(uint32_t *r, int cur, int n)
{
	if (cur < 0 || cur >= n)
		return (int)(xs32(r) % (uint32_t)n);
	return (cur + 1 + (int)(xs32(r) % (uint32_t)(n - 1))) % n;
}

void ll_spread_set(ll_engine *e, int preset, float threshold)
{
	if (preset < 0 || preset >= LL_NSPREAD)
		return;
	for (int i = 0; i <= LL_NV; i++)
		e->cfg.spread_rule[i] = LL_SPREAD_PRESET[preset][i];
	e->cfg.spread_threshold = clampf(threshold, 0.05f, 0.99f);
	e->out.spread = preset;
}

/* A new note source, modulator shape, gap generator and spread, each a different one, and a
 * loop length: from the seed's own roll generator, so a patch code plays the same rolls. */
static void roll(ll_engine *e)
{
	uint32_t *r = &e->rng_roll;
	e->src_type = other(r, e->src_type, LL_NSRC);
	e->cfg.shape = other(r, e->cfg.shape, LL_NSHAPE);
	e->cfg.gapgen = other(r, e->cfg.gapgen, LL_NGAP);
	const int sp = other(r, e->out.spread, LL_NSPREAD);   /* in order: C leaves arguments' */
	ll_spread_set(e, sp, 0.4f + 0.45f * runi(r));          /* order open                   */
	e->out.pat_len = PAT_LEN[xs32(r) % 7u];
	e->gap_ball = 0.0f;
	e->out.rolls++;
}

static void latch_event(ll_engine *e)
{
	ll_event ev;
	ev_clear(&ev);
	ev.type = LL_EV_LATCH;
	ev.degree = (int16_t)e->out.latched;
	ev.value = (float)e->out.rolls;
	at_time(e, &ev, 0.0f, 0.0f);
	q_push(e, &ev);
}

/* ---- Glag's progressions (cfg.gchords) ---- */
/* is st (semitones above the key) in the harbor's scale */
static int scale_has(const ll_engine *e, int st)
{
	st %= 12;
	if (st < 0)
		st += 12;
	for (int i = 0; i < 7; i++)
		if (ll_scale_step(e->out.family, e->out.scale, i) % 12 == st)
			return 1;
	return 0;
}
/* the tension between two chord tones lo and hi (above root r): the chord's colour if it has
 * one there, else a note of the scale a whole tone clear of both, else lo again (doubled) */
static int tension(const ll_engine *e, int r, int lo, int hi, int col, int c1, int c2)
{
	if (col > lo && col < hi)
		return col;
	const int c[2] = {c1, c2};
	for (int k = 0; k < 2; k++)
		if (c[k] - lo >= 2 && hi - c[k] >= 2 && scale_has(e, r + c[k]))
			return c[k];
	return lo;
}
/* the progression of section sec at place fi of form F */
/* v18, the score review's rule 1 (asked, for embers, fog and lamplight): the progression is the
 * harbor's, never the seed's: the first at home, the second in the bolder rounds (as a verse and
 * a chorus); the seed varies only the performance */
static int r18_noir(int h) { return h == 1 || h == 9 || h == 12; }
static int r18_all(int h) { return r18_noir(h) || h == 8 || h == 13; }
static const int8_t R18_PROG[16][2] = {
	[1] = {LL_PROG_NEAP, LL_PROG_DOOM}, [9] = {LL_PROG_CLICHE2, LL_PROG_MINC},
	[12] = {LL_PROG_LESNOTO, LL_PROG_MINB},
};
static int sec_prog(const ll_engine *e, const hform *F, int sec, int fi)
{
	if ((sec == SEC_PRE || sec == SEC_BRIDGE) && e->out.harmony == 15 && e->out.world == 1) {
		/* v17 (asked: full bloom's noir, doom jazz, no happy notes): its pre-chorus and bridge
		 * were the city's (IV, #iv dim, V; ii, iii, IV, Vsus; bVI, bVII, iii, VI7): now noir's
		 * own, never the verse's or the chorus's */
		static const int8_t NPRE[3] = {LL_PROG_DOOM, LL_PROG_LAMENT, LL_PROG_CLICHE2};
		static const int8_t NBRI[3] = {LL_PROG_MINB, LL_PROG_EMBERS, LL_PROG_NEAP};
		const int8_t *L = sec == SEC_PRE ? NPRE : NBRI;
		const uint32_t k0 = (e->seed >> 3) + (uint32_t)fi + e->out.rolls;
		for (uint32_t k = 0; k < 3; k++) {
			const int p = L[(k0 + k) % 3u];
			if (p != e->gprog_a && p != e->gprog_b)
				return p;
		}
		return L[k0 % 3u];
	}
	if (sec == SEC_PRE)
		return LL_PROG_PRE1 + (int)(((e->seed >> 3) + (uint32_t)fi + e->out.rolls) % 3u);
	if (sec == SEC_BRIDGE)
		return F->bridge;
	return sec == SEC_CHORUS ? e->gprog_b : e->gprog_a;
}
/* where in the progression and the form: now, and after this chord */
typedef struct { int gstep, gpass, form_i, prog, section, kshift; } gpos;
/* v16: a chord's length: bars (in grid steps by the bar), or eighths (GB_8: tide's pasted
 * progression, its changes off the bar line) */
static float gsteps_of(const gstep *g, int bar)
{
	return g->bars & GB_8 ? (float)(g->bars & 0x7Fu) * (float)bar * 0.125f : (float)(g->bars * bar);
}
static int gbars(const gstep *g)
{
	return g->bars & GB_8 ? ((g->bars & 0x7F) + 7) / 8 : g->bars;
}
static void gpos_now(const ll_engine *e, gpos *p)
{
	p->gstep = e->gstep;
	p->gpass = e->gpass;
	p->form_i = e->form_i;
	p->prog = e->out.prog < 0 ? 0 : e->out.prog;
	p->section = e->out.section;
	p->kshift = e->out.kshift;
}
static void gpos_next(const ll_engine *e, gpos *p)
{
	const hform *F = form_of(e->out.harmony);
	const int n = GPROG[p->prog].n;
	p->gpass += gbars(&GPROG[p->prog].s[p->gstep % n]);
	p->gstep++;
	if (F && p->section >= 0 && p->gpass >= F->f[p->form_i].bars + (F->f[p->form_i].sec == SEC_GLUE ? e->glue_ext : 0) &&
		(p->gstep >= n || F->f[p->form_i].sec == SEC_GLUE)) {
		p->form_i = (p->form_i + 1) % F->n;
		p->gpass = 0;
		p->gstep = 0;
		p->section = F->f[p->form_i].sec;
		p->kshift = p->form_i == F->n - 1 ? F->lift_k : 0;
		p->prog = sec_prog(e, F, p->section, p->form_i);
		/* (v16: the form going round: the verse comes in part way through its progression,
		 * off the home chord, so the song carries on and does not end and start again) */
		if (p->form_i == 0 && GPROG[p->prog].n > 2)
			p->gstep = GPROG[p->prog].n / 2;
	} else if (p->gstep >= n)
		p->gstep = 0;
}
/* a glue from the harbor's list: never the last one again, each once before any repeats */
static int glue_draw(ll_engine *e, const hform *F)
{
	int ng = 0;
	while (F->glue[ng])
		ng++;
	int pick = -1;
	for (int t = 0; t < 32 && pick < 0; t++) {
		const int j = (int)(xs32(&e->rng_main) % (uint32_t)ng);
		if ((j != e->glue_last || ng == 1) && (!((e->glue_used >> j) & 1u) || t >= 16))
			pick = j;
	}
	if (pick < 0)
		pick = 0;
	e->glue_used |= 1u << pick;
	if ((e->glue_used & ((1u << ng) - 1u)) == (1u << ng) - 1u)
		e->glue_used = 1u << pick;                   /* (all used: a new pass) */
	e->glue_last = pick;
	switch (F->glue[pick]) {
	case 'D': return LL_GLUE_DRUMS;
	case 'B': return LL_GLUE_BASS;
	case 'K': return LL_GLUE_KIME;
	case 'R': return LL_GLUE_RIT;
	case 'W': return LL_GLUE_WASH;
	case 'F': return LL_GLUE_FILT;
	case 'U': return LL_GLUE_DUB;
	case 'H': return LL_GLUE_VAMP;
	default: return LL_GLUE_STOP;
	}
}
static const gstep *gnow(const ll_engine *e)
{
	const int p = e->out.prog < 0 ? 0 : e->out.prog;
	return &GPROG[p].s[e->gstep % GPROG[p].n];
}
/* the chord's tones, colours and the seven notes the arp takes from it */
/* v8: full bloom toward the noir's crossing borrows from Aeolian: iv, bVI, bVII, the minor v */
static const gstep BORROW[4] = {{5, MN7, G9, 2}, {8, MJ7, G9 | GS11, 2}, {10, DM7, G9 | G13, 2}, {7, MN7, G11, 2}};
static void gchord_build(ll_engine *e)
{
	ll_out *o = &e->out;
	const gstep *g = gnow(e);
	gstep gb;
	if (o->harmony == 15 && o->world == 0 && o->dusk > 0.3f) {
		uint32_t x = (o->chord_count + 1u) * 0x9E3779B9u ^ e->seed;
		x ^= x >> 13;
		x *= 0x85EBCA6Bu;
		x ^= x >> 16;
		if ((float)(x & 0xFFFFu) * (1.0f / 65536.0f) < 0.25f + 0.6f * o->dusk) {
			gb = BORROW[(x >> 16) & 3u];
			gb.bars = g->bars;
			g = &gb;
		}
	}
	/* v18, the review's rule 2 (embers, fog, lamplight): noir keeps to the minor family: a plain
	 * major triad is a colour chord here, the V a V7b9, the others a major ninth */
	if (r18_noir(o->harmony) && g->n == 3 && g->iv[1] == 4) {
		static const gstep V7B9 = {7, DM7, GB9, 0}, MAJ9 = {0, MJ7, G9, 0};
		const int root = g->root, bars = g->bars;
		gb = g->root == 7 ? V7B9 : MAJ9;
		gb.root = (int8_t)root;
		gb.bars = (uint8_t)bars;
		g = &gb;
	}
	int r = (g->root + o->kshift) % 12;
	if (r > 6)
		r -= 12;                                     /* nearest the key: registers kept */
	o->chord_root = r;
	o->chord_n = g->n;
	for (int k = 0; k < 4; k++)
		o->chord_iv[k] = g->iv[k];
	o->chord_col = g->col;
	int cs[7];
	cs[0] = 0;
	cs[2] = g->iv[1];
	cs[4] = g->iv[2];
	cs[6] = g->n >= 4 ? g->iv[3] : (g->col & GM7) ? 11 : 12;   /* a triad: the octave */
	cs[1] = tension(e, r, 0, cs[2], (g->col & GB9) ? 1 : (g->col & G9) ? 2 : -1, 2, 1);
	cs[3] = tension(e, r, cs[2], cs[4], (g->col & GS11) ? 6 : (g->col & G11) ? 5 : -1, 5, 6);
	cs[5] = tension(e, r, cs[4], cs[6], (g->col & G13) ? 9 : -1, 9, 8);
	for (int k = 0; k < 7; k++)
		o->mel[k] = (int8_t)(r + cs[k]);
	o->gchord = 1;
	/* the next chord's root, for the bass to walk to: the progression's next, or the next
	 * section's first */
	gpos p;
	gpos_now(e, &p);
	gpos_next(e, &p);
	int nr = (GPROG[p.prog].s[p.gstep].root + p.kshift) % 12;
	o->next_root = nr > 6 ? nr - 12 : nr;
}
/* the progression's next chord (start: its first, a section's first) */
static void gchord_move(ll_engine *e, int start)
{
	ll_out *o = &e->out;
	const int h = o->harmony < 0 ? 0 : o->harmony;
	const hform *F = form_of(h);                     /* full bloom, Lesnoto: a song form */
	const int was = o->section;
	if (start) {
		e->gstep = 0;
		e->gpass = 0;
		e->form_i = 0;
		o->kshift = 0;
		o->section = F ? F->f[0].sec : -1;
		o->prog = F ? sec_prog(e, F, o->section, 0) : e->gprog_a;
	} else {
		gpos p;
		gpos_now(e, &p);
		gpos_next(e, &p);
		e->gstep = p.gstep;
		e->gpass = p.gpass;
		e->form_i = p.form_i;
		o->prog = p.prog;
		o->section = p.section;
		o->kshift = p.kshift;
	}
	if (o->section == SEC_GLUE && (start || was != SEC_GLUE)) {
		o->glue = glue_draw(e, F);
		/* v16 (asked: at /2 and slower, the drums or the glue alone now and then three bars,
		 * a chill break after a busy section): after a chorus or the bridge, half the time,
		 * a glue of three bars, one of the quiet ones */
		e->glue_ext = 0;
		if (o->harmony == 15 && e->cfg.time_shapes && o->tpos <= -0.9f &&
			(was == SEC_CHORUS || was == SEC_BRIDGE) && (xs32(&e->rng_main) & 1u)) {
			static const int8_t CHILL[4] = {LL_GLUE_DRUMS, LL_GLUE_BASS, LL_GLUE_WASH, LL_GLUE_VAMP};
			e->glue_ext = 1;
			o->glue = CHILL[xs32(&e->rng_main) & 3u];
		}
	} else if (o->section != SEC_GLUE) {
		o->glue = -1;
		e->glue_ext = 0;
	}
	o->lift = F && e->form_i == F->n - 1;
	gchord_build(e);
	{
		/* (v16: tide's eighths: what the last chord ran over is taken off the next) */
		const float carry = (gnow(e)->bars & GB_8) && e->gsteps_left < 0.0f && e->gsteps_left > -4.0f ? e->gsteps_left : 0.0f;
		e->gsteps_left = gsteps_of(gnow(e), hbar(&e->out, h)) + carry;
	}
	o->chord = 0;                                    /* degree 0 is the chord's root now */
	e->chord = 0;
}
/* a harbor's progressions: one (a verse and a chorus for a song form), by the seed and the rolls */
/* v6: full bloom's other worlds: the noir's minor progressions (Glag's shift presets'), the
 * brighter city pop's */
static const int8_t FB_WORLD[2][7] = {
	/* (v16, asked: the noir doom jazz, some notes too happy: the vamp's bVII13 and bIII maj7
	 * and the bossa's bright turn out, embers' dark chords and the Neapolitan in) */
	{LL_PROG_MINB, LL_PROG_CLICHE2, LL_PROG_LAMENT, LL_PROG_DOOM, LL_PROG_EMBERS, LL_PROG_NEAP, -1},
	{LL_PROG_COAST, LL_PROG_PINES, LL_PROG_ROYAL, LL_PROG_INTER, LL_PROG_SOPH, -1},
};
static int gprog_list(const ll_engine *e, int h, const int8_t **Lp)
{
	const int8_t *L = h == 15 && e->out.world ? FB_WORLD[e->out.world - 1] : LL_HARBOR_GPROG[h];
	int n = 0;
	while (n < 7 && L[n] >= 0)
		n++;
	*Lp = L;
	return n;
}
static void gprog_pick(ll_engine *e, int h)
{
	const int8_t *L;
	const int n = gprog_list(e, h, &L);
	uint32_t x = e->seed ^ (e->out.rolls * 0x9E3779B9u) ^ ((uint32_t)h * 0x85EBCA6Bu);
	x ^= x >> 15;
	x *= 0x2C1B3C6Du;
	x ^= x >> 12;
	const int a = (int)(x % (uint32_t)n);
	const int b = n > 1 ? (a + 1 + (int)((x >> 8) % (uint32_t)(n - 1))) % n : a;
	e->gprog_a = L[a];
	e->gprog_b = L[b];
	if (r18_noir(h)) {
		e->gprog_a = R18_PROG[h][0];
		e->gprog_b = R18_PROG[h][1];
	}
}

/* The latched harbor's harmony (or cfg's), its progression from the start, the first chord on
 * the next step. */
static void apply_harmony(ll_engine *e)
{
	ll_out *o = &e->out;
	const ll_config *c = &e->cfg;
	const int h = o->latched < 0 ? 0 : o->latched;
	if (c->harbor_modes) {
		o->family = LL_HARBOR_FAMILY[h];
		o->scale = LL_HARBOR_MODE[h];
		o->key = c->harbor_modes >= 2 ? ll_key_midi(LL_HARBOR_KEY[h]) : c->key;
		if (h != 15)
			o->world = 0;
		if (h == 15 && o->world == 1) {              /* (v6: noir: the relative minor) */
			o->key = ll_key_midi((o->key + 9) % 12);
			o->family = LL_FAM_MAJOR;
			o->scale = 5;
		} else if (h == 15 && o->world == 2) {
			o->family = LL_FAM_MAJOR;
			o->scale = 3;                            /* (bright: Lydian) */
		}
		o->harmony = h;
		e->prog_i = 0;
		e->jp_step = 0;
		e->chord_due = 1;
		e->chord_now = 1;
		e->gact = c->gchords && LL_HARBOR_GPROG[h][0] >= 0;
		o->gchord = 0;
		o->prog = -1;
		o->section = -1;
		o->glue = -1;
		o->lift = 0;
		o->kshift = 0;
		o->next_root = -99;
		e->glue_used = 0;
		if (e->gact) {
			gprog_pick(e, h);
			gchord_move(e, 1);                       /* its notes now; its event on the step */
		}
	} else {
		o->family = c->family;
		o->scale = c->scale;
		o->key = c->key;
	}
	e->harm_due = 0;
}


/* ============================================================================================
 * v14: the visit. Arriving at a harbor deals its home: what the roll drew (the source, the
 * shape, the gaps, the spread, the loop, the progressions) and, where the review's lessons
 * are, the arc's shape, the lead's register, how often a phrase opens on the visit's motif,
 * how often an answer comes home, the manner's space. The arc (four minutes at x1, longer at
 * slower times, shorter at faster) starts again. Each time round deals bolder: some of it
 * drawn afresh, the more the bolder (0.35, 0.7, 1: other progressions, another source, the
 * lead higher or lower, at the boldest the key a fourth or a fifth away), then home again
 * exactly. After two rounds home a new home is dealt (a roll, the harmony again). Leaving
 * for less than half a minute (scaled as the arc) and coming back carries on where it was.
 * The deals come from the seed, the rolls, the harbor and the round, so a patch plays them
 * again; nothing here draws from the roll's own generator.
 * ========================================================================================== */
static uint32_t deal_seed(const ll_engine *e, uint32_t round)
{
	uint32_t x = e->seed ^ (e->out.rolls * 0x9E3779B9u) ^ ((uint32_t)(e->v_h + 1) * 0x85EBCA6Bu) ^
		(e->v_n * 0xC2B2AE35u) ^ ((round + 1u) * 0x27D4EB2Fu);
	x ^= x >> 16;
	x *= 0x7FEB352Du;
	x ^= x >> 15;
	x *= 0x846CA68Bu;
	x ^= x >> 16;
	return x ? x : 1u;
}
/* the arc's rate: the square root of the time (x8: 85 s; /8: 11.3 min) */
static float arc_rate(const ll_engine *e)
{
	return fsqrt(clampf(e->out.time_scale, 0.125f, 8.0f));
}
static void deal_apply(ll_engine *e, const ll_deal *d)
{
	ll_out *o = &e->out;
	e->d = *d;
	e->src_type = d->src;
	e->cfg.shape = d->mshape;
	e->cfg.gapgen = d->gap;
	if (d->spread < LL_NSPREAD)
		ll_spread_set(e, d->spread, d->sthr);
	if (d->pat_len)
		o->pat_len = d->pat_len;
	if (e->gact && d->ga >= 0) {
		e->gprog_a = d->ga;
		e->gprog_b = d->gb;
	}
	const int k = d->kmove ? ll_key_midi((((e->v_key + d->kmove) % 12) + 12) % 12) : e->v_key;
	if (k != o->key) {
		o->key = k;
		if (e->gact)
			gchord_build(e);
	}
	o->kmove = d->kmove;
	o->arc_shape = d->arc;
}
static void deal_home(ll_engine *e)
{
	ll_out *o = &e->out;
	ll_deal *d = &e->d_home;
	*d = D_PLAIN;
	d->src = (uint8_t)e->src_type;
	d->mshape = (uint8_t)e->cfg.shape;
	d->gap = (uint8_t)e->cfg.gapgen;
	d->spread = (uint8_t)(o->spread < 0 ? 255 : o->spread);
	d->sthr = e->cfg.spread_threshold;
	d->pat_len = (uint8_t)o->pat_len;
	d->ga = e->gact ? e->gprog_a : -1;
	d->gb = e->gact ? e->gprog_b : -1;
	e->v_key = o->key;
	if (LL_WORK(e->v_h)) {
		uint32_t r = deal_seed(e, 0u);
		const float u = runi(&r);
		d->arc = (uint8_t)(u < 0.5f ? 0 : u < 0.75f ? 1 : 2);
		d->mret = 0.25f + 0.35f * runi(&r);
		d->home_p = 0.12f + 0.13f * runi(&r);
		d->space_k = 0.85f + 0.35f * runi(&r);
		d->sparse_k = 0.85f + 0.35f * runi(&r);
		d->reg = (int8_t)((int)(xs32(&r) % 5u) - 2);
		d->arp_arc = e->v_h >= 5 && e->v_h <= 8 ? 1.0f : 0.0f;
	}
	deal_apply(e, d);
}
/* this time round: home, or home with some of it drawn afresh, the more the bolder */
static void deal_round(ll_engine *e)
{
	ll_out *o = &e->out;
	const float a = ADV[e->v_loop & 3];
	ll_deal d = e->d_home;
	if (a > 0.0f) {
		uint32_t r = deal_seed(e, (uint32_t)e->v_loop);
		if (runi(&r) < 0.6f * a)
			d.src = (uint8_t)other(&r, d.src, LL_NSRC);
		if (runi(&r) < 0.6f * a)
			d.mshape = (uint8_t)other(&r, d.mshape, LL_NSHAPE);
		if (runi(&r) < 0.6f * a)
			d.gap = (uint8_t)other(&r, d.gap, LL_NGAP);
		if (runi(&r) < 0.5f * a) {
			d.spread = (uint8_t)other(&r, d.spread < LL_NSPREAD ? d.spread : -1, LL_NSPREAD);
			d.sthr = 0.4f + 0.45f * runi(&r);
		}
		if (runi(&r) < 0.5f * a)
			d.pat_len = PAT_LEN[xs32(&r) % 7u];
		if (e->gact && runi(&r) < 0.6f * a) {      /* other progressions of the harbor's */
			const int8_t *L;
			const int n = gprog_list(e, e->v_h < 0 ? 0 : e->v_h, &L);
			if (n > 1) {
				const int i = (int)(xs32(&r) % (uint32_t)n);
				d.ga = L[i];
				d.gb = L[(i + 1 + (int)(xs32(&r) % (uint32_t)(n - 1))) % n];
			}
		}
		if (runi(&r) < 0.7f * a)
			d.arc = (uint8_t)other(&r, d.arc, 3);
		if (runi(&r) < a) {                          /* the lead higher or lower */
			const int st = 2 + (int)(3.0f * a * runi(&r));
			d.reg = (int8_t)(d.reg + ((xs32(&r) & 1u) ? st : -st));
		}
		const float km = a >= 0.99f ? 0.6f : a >= 0.69f ? 0.25f : 0.0f;
		if (runi(&r) < km) {                         /* the key away, a fourth, a fifth, a tone */
			static const int8_t KM[4] = {5, 7, 2, -2};
			d.kmove = KM[xs32(&r) & 3u];
		}
		/* (v18, the review's rules 1 and 3, in the five it is for: the harbor's own second
		 * progression from the bolder round's middle on, and never the key away) */
		if (e->v_h >= 0 && r18_all(e->v_h))
			d.kmove = 0;
		if (e->gact && e->v_h >= 0 && r18_noir(e->v_h)) {
			d.ga = R18_PROG[e->v_h][a >= 0.69f ? 1 : 0];
			d.gb = R18_PROG[e->v_h][1];
		}
		d.space_k *= 1.0f + 0.6f * a * (runi(&r) - 0.5f);
		d.sparse_k *= 1.0f + 0.6f * a * (runi(&r) - 0.5f);
		if (LL_WORK(e->v_h))
			d.mret = clampf(d.mret + 0.3f * a * runi(&r), 0.0f, 0.8f);
	}
	deal_apply(e, &d);
	o->adventure = a;
}
/* the arc came round again */
static void arc_round(ll_engine *e)
{
	if (e->v_h < 0)
		return;                                      /* (no visit: the arc only goes round) */
	e->v_loop++;
	if (e->v_loop >= 8) {                            /* two rounds home: a new home */
		e->v_loop = 0;
		e->v_n++;
		if (e->cfg.roll)
			roll(e);
		e->deal_due = 1;
		if (!e->out.locked && e->cfg.harbor_modes)
			e->harm_due = 1;
		e->out.adventure = 0.0f;
		return;
	}
	deal_round(e);
}
/* a new visit (or none: back within half a minute, carry on) */
static int visit(ll_engine *e, int h)
{
	const int back = h == e->v_h && e->away_t < 30.0f / arc_rate(e);
	e->away_t = 0.0f;
	if (back)
		return 0;
	e->v_h = h;
	e->v_n = 0;
	e->v_loop = 0;
	e->m_arc_t = 0.0f;
	e->deal_due = 1;
	e->out.adventure = 0.0f;
	return 1;
}

static void latch(ll_engine *e, int h)
{
	ll_out *o = &e->out;
	o->latched = h;
	e->latch_left = e->cfg.latch_s;
	e->away = 0;
	if (!visit(e, h)) {                              /* (v14: back soon: as it was) */
		latch_event(e);
		return;
	}
	if (e->cfg.roll)
		roll(e);
	if (!o->locked)
		e->harm_due = 1;
	latch_event(e);
}

void ll_latch_to(ll_engine *e, int h, int key, int family, int mode)
{
	if (h < 0 || h > 15)
		return;
	ll_out *o = &e->out;
	o->latched = h;
	e->latch_left = e->cfg.latch_s;
	e->away = 0;
	e->away_t = 1e9f;
	(void)visit(e, h);
	apply_harmony(e);
	o->key = key;
	o->family = family < 0 || family >= LL_NFAM ? 0 : family;
	o->scale = mode < 0 ? 0 : mode % 7;
	if (e->gact)
		gchord_build(e);                             /* its tensions from this scale */
	latch_event(e);
}

void ll_retune(ll_engine *e)
{
	if (!e->out.locked)
		e->harm_due = 1;
}

/* a roll draws six numbers (see roll()) */
void ll_rolls_set(ll_engine *e, uint32_t n)
{
	for (uint32_t i = 0; i < 6u * n; i++)
		(void)xs32(&e->rng_roll);
	e->out.rolls = n;
}

void ll_hold(ll_engine *e, int on) { e->out.held = on ? 1 : 0; }

void ll_reroll(ll_engine *e)
{
	roll(e);
	latch_event(e);
}

void ll_lock(ll_engine *e, int on)
{
	e->out.locked = on ? 1 : 0;
	if (!on && e->out.harmony != e->out.latched)
		e->harm_due = 1;                             /* catch up with where you are */
}

/* An arp tick at this tick's fraction frac. g0 is the grid's gap, gap the one just chosen. */
/* One note for voice v at scale degree d, with its dyad (dy scale steps up, 0 none) and nrat
 * ratchets after it. */
#ifndef LL_NO_UNRES10
#define LL_NO_UNRES10 0
#endif
/* v18, the score review's rule 7 (Glag's mel_mask) for the parts besides the lead, in the five
 * harbors it was asked for: a note a semitone above a chord tone (not itself a chord tone, not
 * one of Glag's colours, not a dominant's flat ninth) is avoided; it falls the semitone to the
 * chord tone under it */
static int r7_avoid(const ll_engine *e, int m)
{
	const ll_out *o = &e->out;
	int t[7];
	for (int k = 0; k < 7; k++)
		t[k] = o->gchord ? o->key + o->mel[k] : midi_of(e, o->chord + k);
	const int four = o->gchord ? o->chord_n >= 4 || (o->chord_col & GM7) : 1;
	uint16_t ch = 0, col = 0;
	for (int k = 0; k < 7; k += 2)
		if (k < 6 || four)
			ch |= (uint16_t)(1u << (((t[k] % 12) + 12) % 12));
	if (o->gchord)
		for (int k = 1; k < 7; k += 2)
			col |= (uint16_t)(1u << (((t[k] % 12) + 12) % 12));
	const int p = ((m % 12) + 12) % 12, below = (p + 11) % 12;
	if (((ch | col) >> p) & 1u)
		return 0;
	if (!((ch >> below) & 1u))
		return 0;
	const int r = ((t[0] % 12) + 12) % 12;
	const int dom = four && ((t[2] - t[0] + 24) % 12) == 4 && ((t[6] - t[0] + 24) % 12) == 10;
	return !(dom && p == (r + 1) % 12);
}
int ll_r7_fix(const ll_engine *e, int m) { return r7_avoid(e, m) ? m - 1 : m; }

static void emit(ll_engine *e, int v, int d, int dy, float vel, uint16_t flags, float frac,
	float t0, float len, float gap, int nrat, float value)
{
	/* v10: glass, aurora and tide leave their lines open as the noir does: a note that ends a
	 * phrase or rings into a long gap is never the chord's root; it lifts to the ninth, falls
	 * to the seventh or reaches the sixth */
	{
		const int h = e->out.harmony;
		if (!LL_NO_UNRES10 && v != 0 && (h == 6 || h == 7 || h == 10) && ((flags & LL_EVF_PHRASE) || gap > 0.6f)) {
			const int home = midi_of(e, e->out.chord) % 12;
			static const int8_t TRY[3][3] = {{1, -1, 5}, {-1, 5, 1}, {5, 1, -1}};
			const int8_t *t = TRY[xs32(&e->rng_main) % 3u];
			for (int k = 0; k < 3 && midi_of(e, d) % 12 == home; k++)
				if (midi_of(e, d + t[k]) % 12 != home)
					d += t[k];
		}
	}
	/* v10: monolith's voices never land where they last were (Glag's walk never repeats):
	 * within a semitone of its last note a voice moves a third, toward the middle */
	if (e->out.harmony == 8 && v < LL_NV && !(flags & LL_EVF_RATCHET)) {
		const int m0 = midi_of(e, d), last = e->m8_last[v];
		if (last > 0 && m0 - last <= 1 && last - m0 <= 1)
			d += m0 > 60 + 6 * v ? -2 : 2;
		e->m8_last[v] = midi_of(e, d);
	}
	ll_event ev;
	ev_clear(&ev);
	ev.type = LL_EV_NOTE;
	ev.voice = (uint8_t)v;
	ev.source = (uint8_t)e->src_type;
	ev.value = value;
	ev.degree = (int16_t)d;
	ev.note = (int16_t)midi_of(e, d);
	ev.vel = vel;
	ev.length = len;
	ev.gap = gap;
	if (dy) {
		ev.interval = (int16_t)dy;
		ev.note2 = (int16_t)midi_of(e, d + dy);
		ev.flags |= LL_EVF_DYAD;
	}
	/* v18, rule 7 on the arps: in embers, fog and lamplight every note; in monolith and
	 * submerged (meant strange) the held ones only, a quarter note or longer: the short ones
	 * pass as they were */
	if (r18_all(e->out.harmony)) {
		const float g0 = 1.0f / (e->out.p[LP_ARP_RATE] * e->out.rit * e->out.tf);
		if (r18_noir(e->out.harmony) || len >= 2.0f * g0 - 1e-4f) {
			ev.note = (int16_t)ll_r7_fix(e, ev.note);
			if (dy)
				ev.note2 = (int16_t)ll_r7_fix(e, ev.note2);
		}
	}
	ev.flags |= flags;
	at_time(e, &ev, frac, t0);
	q_push(e, &ev);

	float t = t0, sp = clampf(0.6f * gap / (float)(nrat + 1), 0.015f, 0.09f);
	const int even = e->cfg.grid_lock && e->rat_sp > 0.0f;   /* even repeats, inside the gap */
	if (even) {
		sp = e->rat_sp;
		while (nrat > 0 && (float)nrat * sp > gap - 0.2f * sp)
			nrat--;
	}
	ll_event r = ev;
	r.flags |= LL_EVF_RATCHET;
	for (int j = 0; j < nrat; j++) {
		t += sp;
		r.vel *= 0.82f;
		r.length = len < 1.5f * sp ? len : 1.5f * sp;
		at_time(e, &r, frac, t);
		q_push(e, &r);
		if (!even)
			sp *= 0.72f;
	}
	e->voice_last[v] = ev.note;
	e->last_note = ev.note;
	e->last_voice = v;
	e->flash[v] = 0.06f;
}

/* One step of the grid: a chord move on the bar, the step's event. sw: its swing. */
static void arp_grid(ll_engine *e, float frac, float sw, float g0)
{
	ll_out *o = &e->out;
	if (!o->playing)
		return;
	if (e->harm_due)
		apply_harmony(e);
	if (e->gact) {
		/* Glag's progressions: each chord its bars (longer at slower times), moving on a bar */
		const int bar = hbar(o, o->harmony < 0 ? 0 : o->harmony);
		int move = e->chord_due;                     /* a new harmony's first chord: now */
		if (!move) {
			/* (v16, asked: tide at x8 90 bpm: its grid an eighth a second at every time, its
			 * chords' clock by the square root of the time, three eighths a second at x8; its
			 * grid four steps a second, an eighth a step) */
			if (o->harmony == 10 && e->gprog_a == LL_PROG_TIDE)
				e->gsteps_left -= (e->cfg.time_shapes ? 1.06f * fsqrt(clampf(o->time_scale, 0.125f, 8.0f)) : 1.0f) * 0.25f;
			else
			e->gsteps_left -= e->cfg.time_shapes && o->time_scale < 1.0f && o->harmony != 15 ?
				((o->harmony == 10 || o->harmony == 5) && o->time_scale < 0.25f ? 0.25f : o->time_scale) : 1.0f;
			if (e->gsteps_left <= 0.0f && (e->step_n % (uint32_t)bar == 0u || (gnow(e)->bars & GB_8))) {
				gchord_move(e, 0);
				move = 1;
			}
		}
		if (move) {
			e->chord_due = 0;
			e->chord_now = 0;
			o->chord_count++;
			ll_event ce;
			ev_clear(&ce);
			ce.type = LL_EV_CHORD;
			ce.degree = 0;
			ce.note = (int16_t)midi_of(e, 0);
			ce.value = (float)o->chord_count;
			at_time(e, &ce, frac, sw);
			q_push(e, &ce);
		}
		o->chord_steps = e->gsteps_left;
		const hform *F = form_of(o->harmony);
		if (F && o->section >= 0) {
			const float B = (float)bar;
			const float in = gsteps_of(gnow(e), bar) - e->gsteps_left;
			o->sec_pos = clampf(((float)e->gpass * B + in) / ((float)F->f[e->form_i].bars * B), 0.0f, 1.0f);
			gpos p;
			gpos_now(e, &p);
			gpos_next(e, &p);
			o->sec_last = p.form_i != e->form_i;
		} else {
			o->sec_pos = 0.0f;
			o->sec_last = 0;
		}
	} else if (e->cfg.harbor_modes && e->chord_due && (e->chord_now || (e->step_n & 7u) == 0u ||
		o->harmony == 2)) {   /* (v9: wind's chords on the step: they follow the time) */
		/* with harbor_modes a chord move waits for the bar, eight steps; a new harmony's
		 * first chord comes on the next step */
		const int8_t *pg = LL_HARBOR_PROG[o->harmony < 0 ? 0 : o->harmony];
		int len = 0;
		while (len < 8 && pg[len] >= 0)
			len++;
		int pick = pg[e->prog_i % len];
		if (!e->chord_now && len > 1 && runi(&e->rng_main) < o->wg)   /* open water: any */
			pick = pg[xs32(&e->rng_main) % (uint32_t)len];
		e->prog_i = (e->prog_i + 1) % len;
		/* v11, wind: each pass of its progression Lydian and Ionian take turns (only the
		 * fourth moves: v9's key a major third up each pass was discordant) */
		if (o->harmony == 2 && e->prog_i == 0 && !e->chord_now)
			o->scale = o->scale == 3 ? 0 : 3;
		/* v11, glass: F throughout, the scale moving a note or two each pass: hirajoshi,
		 * in (its rotation: four notes shared with insen), insen, in, hirajoshi. Root and
		 * fifth stay; hirajoshi's sad E-flat and A-flat colours give way to insen's stark
		 * suspension one step at a time */
		if (o->harmony == 6 && e->prog_i == 0 && !e->chord_now) {
			static const uint8_t JP_PATH[4] = {0, 1, 2, 1};
			e->jp_step = (e->jp_step + 1) & 3;
			o->scale = JP_PATH[e->jp_step];
		}
		e->chord_due = 0;
		e->chord_now = 0;
		e->chord_left = o->p[LP_CHORD];
		e->chord = pick;
		o->chord = pick;
		o->chord_count++;
		ll_event ce;
		ev_clear(&ce);
		ce.type = LL_EV_CHORD;
		ce.degree = (int16_t)pick;
		ce.note = (int16_t)midi_of(e, pick);
		ce.value = (float)o->chord_count;
		at_time(e, &ce, frac, sw);
		q_push(e, &ce);
	}
	if (e->g_tier != o->tier && e->step_n % (uint32_t)(o->bar_len > 0 ? o->bar_len : 8) == 0u) {
		/* v8: Geiger's new tier on the bar: its loop's length, the loop drawn afresh (in
		 * the key: the source's next notes) */
		static const uint8_t TIER_LEN[7] = {8, 6, 5, 7, 9, 11, 13};
		o->tier = e->g_tier;
		o->pat_len = TIER_LEN[o->tier];
		for (int k = 0; k < LL_PAT_MAX; k++)
			e->pat[k].valid = 0;
		e->pat_pos = 0;
	}
	ll_event st;
	ev_clear(&st);
	st.type = LL_EV_STEP;
	st.value = (float)e->step_n;
	st.degree = (int16_t)o->chord;
	st.gap = g0;
	at_time(e, &st, frac, sw);
	q_push(e, &st);
	e->step_n++;
	if (e->ph_left > 0)
		e->ph_left--;                                /* a phrase's breath, in steps */
}

/* An arp tick's notes (with grid_lock: a step the gap generator asked for). gap: to the next. */
static void arp_notes(ll_engine *e, float frac, float sw, float g0, float gap)
{
	ll_out *o = &e->out;
	const float w = o->wg;
	float pr = o->p[LP_ARP_PROB];
	if (e->src_type == LL_SRC_ZETA)                  /* near a zero the arp thins and vanishes */
		pr *= smoothstep((o->zeta_mag - e->cfg.zeta_floor) / (e->cfg.zeta_thin - e->cfg.zeta_floor));
	if (e->cfg.time_shapes && pr > 0.02f && o->tpos > 0.0f)
		pr += 0.35f * (o->tpos * (1.0f / 3.0f)) * (1.0f - pr);   /* faster: busier */
	if (!o->playing)
		return;
	if (o->glue == LL_GLUE_DRUMS || o->glue == LL_GLUE_BASS)
		return;                                      /* (a glue: the drums, or the bass, alone) */
	/* slower times: only every 2nd, 4th or 8th step */
	if (o->every > 1 && (e->step_n - 1u) % (uint32_t)o->every)
		return;

	/* the loop: the last pat_len arp ticks, each a rest or its notes. Held, it repeats
	 * exactly; at faster times it replays, each tick played afresh with chance mutate;
	 * otherwise it only records, so a hold always has the last few to repeat. */
	const int pl = o->pat_len < 1 ? 1 : o->pat_len > LL_PAT_MAX ? LL_PAT_MAX : o->pat_len;
	ll_pstep *ps = &e->pat[e->pat_pos % (uint32_t)pl];
	e->pat_pos++;
	const float len = o->p[LP_DECAY] * gap * (float)o->every;
	if ((o->held || o->mutate < 1.0f) && ps->valid &&
		(o->held || runi(&e->rng_main) >= o->mutate)) {
		if (!ps->on)
			return;
		int nv = 0;
		for (int v = 0; v < LL_NV; v++)
			nv += (ps->vmask >> v) & 1;
		const float delay = sw + runi(&e->rng_main) * e->cfg.jit_ms * 0.001f * w;
		const float stagger = nv > 1 ? e->cfg.stagger_ms * 0.001f : 0.0f;
		e->rat_sp = e->cfg.grid_lock ? 0.5f * g0 : 0.0f;
		for (int v = 0, k = 0; v < LL_NV; v++) {
			if (!((ps->vmask >> v) & 1u))
				continue;
			emit(e, v, o->chord + ps->rel[v], e->cfg.dyads ? ps->dy[v] : 0, ps->vel[v],
				(uint8_t)(LL_EVF_LOOP | (nv > 1 ? LL_EVF_UNISON : 0)), frac,
				delay + stagger * (float)k, len, gap, ps->nrat, 0.5f);
			k++;
		}
		return;
	}
	ps->valid = 1;
	ps->on = 0;
	ps->vmask = 0;
	/* phrases (cfg.phrasing): a few notes, the last held, then a breath of a few steps (now
	 * and then a bar or two); a little behind the beat, leaning into the last note */
	float hold = 1.0f, lean = 1.0f, late = 0.0f;
	const int phr = e->cfg.phrasing && o->phrase > 0.01f;
	const float aa = o->harbor == e->v_h ? e->d.arp_arc : 0.0f;   /* (v14) */
	if (phr) {
		const float ph = o->phrase;
		/* v14: where the deal asks (dripping, glass, aurora, monolith), the review's arc: at
		 * its bottom short phrases and long rests, near its top fuller ones and hardly a rest */
		if (!e->ph_in && e->ph_left <= 0 && ((e->step_n - 1u) & 1u) == 0u) {
			static const uint8_t NLEN[3][8] = {{1, 1, 2, 2, 2, 3, 3, 4}, {1, 1, 1, 2, 2, 2, 3, 2},
				{3, 4, 4, 5, 3, 4, 5, 3}};
			const int set = aa > 0.5f ? (o->arc_p < 0.35f ? 1 : o->arc_p > 0.62f ? 2 : 0) : 0;
			e->ph_in = 1;
			e->ph_k = 0;
			e->ph_n = NLEN[set][xs32(&e->rng_main) & 7u];
		}
		if (!e->ph_in) {
			/* (between phrases: hardly a note at the arc's bottom, a few at its top) */
			const float hush = aa * (o->arc_p < 0.35f ? 1.0f : o->arc_p > 0.62f ? 0.4f : 0.7f);
			if (runi(&e->rng_main) < ph + (1.0f - ph) * hush)
				return;                              /* breathing */
		} else {
			if (pr < 0.9f)
				pr += ph * (0.9f - pr);
			late = ph * (0.015f + 0.045f * runi(&e->rng_main));
			lean = 0.88f + 0.12f * (float)e->ph_k / (float)e->ph_n;
		}
	}
	if (o->mel_part >= 0)
		pr *= 1.0f - 0.85f * clampf(o->melody, 0.0f, 1.0f);
	if (runi(&e->rng_main) >= pr)
		return;
	uint8_t pflag = 0;
	if (phr && e->ph_in && ++e->ph_k >= e->ph_n) {   /* the phrase's last: held, then a breath */
		hold = 1.0f + 2.5f * o->phrase;
		lean += 0.06f;
		pflag = LL_EVF_PHRASE;
		e->ph_in = 0;
		e->ph_left = runi(&e->rng_main) < 0.3f * o->phrase ? 8 + (int)(xs32(&e->rng_main) % 9u) :
			2 + (int)(xs32(&e->rng_main) % 5u);
		if (aa > 0.5f) {                             /* v14: the rest by the arc, in bars */
			const int b = hbar(o, o->harbor < 0 ? 0 : o->harbor);   /* (steps, as ph_left counts) */
			e->ph_left = o->arc_p > 0.62f ? b / 2 + (int)(xs32(&e->rng_main) % (uint32_t)(b / 2 + 1)) :
				o->arc_p < 0.35f ? (2 + (int)(xs32(&e->rng_main) % 3u)) * b :
				(1 + (int)(xs32(&e->rng_main) % 2u)) * b;
		}
	}

	int vs[LL_NV];
	int nv = spread(e, vs);
	if (o->mel_part >= 0) {                          /* v5: voice 1 sings; the arp plays around it */
		int j = 0;
		for (int k = 0; k < nv; k++)
			if (vs[k] != 1)
				vs[j++] = vs[k];
		nv = j;
		if (!nv)
			return;
	}
	const int unison = nv > 1;
	/* No immediate repeat once the Notes fader is off its rails; at the rails a note may
	 * repeat and hold (the logistic map's fixed point is one note, by design). */
	const int norepeat = o->w[1] > e->cfg.norepeat_w;

	/* when: swing on odd notes and late-only jitter, both by wildness; a unison staggered,
	 * the stagger shrinking to nothing as the faders reach the top */
	float delay = sw + late, stagger = 0.0f;
	delay += runi(&e->rng_main) * e->cfg.jit_ms * 0.001f * w;
	if (unison) {
		float m = 0.0f;
		for (int i = 0; i < LL_NV; i++)
			m += clampf((o->x[i] - e->cfg.spread_threshold) /
				(1.0f - e->cfg.spread_threshold), 0.0f, 1.0f);
		stagger = e->cfg.stagger_ms * 0.001f * (1.0f - 0.25f * m);
	}

	/* ratchet: 2-6 quick repeats after the note, each gap 0.72 of the last */
	int nrat = 0;
	if (runi(&e->rng_main) < e->cfg.ratchet_p * w)
		nrat = 2 + (int)(xs32(&e->rng_main) % 5u);
	e->rat_sp = 0.0f;
	if (nrat && e->cfg.grid_lock) {
		/* on the grid: one to three even repeats, halves or thirds of a step, before the next */
		const float sub = (xs32(&e->rng_main) & 1u) ? 0.5f * g0 : g0 * (1.0f / 3.0f);
		const int fit = (int)((gap - 0.25f * g0) / sub);
		nrat = 1 + nrat % 3;
		if (nrat > fit)
			nrat = fit < 0 ? 0 : fit;
		e->rat_sp = sub;
	}
	ps->on = 1;
	ps->nrat = (uint8_t)nrat;

	for (int k = 0; k < nv; k++) {
		const int v = vs[k];
		const int s = e->cfg.source_shared ? LL_NV : v;
		float v1, v2;
		int has2;
		uint8_t flags = unison ? LL_EVF_UNISON : 0u;
		if (e->frozen[v]) {                          /* frozen: the voice holds its value */
			v1 = e->last_v[s];
			v2 = e->last_v2[s];
			has2 = e->last_has2[s];
			flags |= LL_EVF_FROZEN;
		} else if (e->cfg.source_shared && k > 0) {  /* a shared source steps once an event */
			v1 = e->last_v[s];
			v2 = e->last_v2[s];
			has2 = e->last_has2[s];
		} else {
			src_step(e, s, &v1, &v2, &has2);
		}
		const int g = gravity(v1, w);
		int d = o->chord + g + VOICE_OFFSET[v];
		/* the stream's last note for one voice; for one of a unison, that voice's own */
		const int last = unison ? e->voice_last[v] : e->last_note;
		if (norepeat && !(flags & LL_EVF_FROZEN) && midi_of(e, d) == last) {
			int d2 = nudge(d);
			if (midi_of(e, d2) == last)              /* a pentatonic's doubled degree */
				d2 += d2 > d ? 1 : -1;
			d = d2;
			flags |= LL_EVF_NUDGED;
		}
		const float vel = clampf((0.6f + 0.25f * (1.0f - (float)g * (1.0f / 13.0f)) +
			0.15f * w * rbip(&e->rng_main)) * lean, 0.05f, 1.0f);
		int dy = 0;
		if (e->cfg.dyads && has2) {
			/* value 2 picks the interval; wildness opens the tenser ones */
			const int cap = 1 + (int)(w * 4.999f);
			int idx = (int)(v2 * (float)cap);
			idx = idx < 0 ? 0 : idx >= cap ? cap - 1 : idx;
			if (norepeat && !(flags & LL_EVF_FROZEN) && DYAD[idx] == e->last_interval && cap > 1)
				idx = idx > 0 ? idx - 1 : 1;
			dy = DYAD[idx];
			e->last_interval = dy;
		}
		ps->vmask |= (uint8_t)(1u << v);
		ps->rel[v] = (int8_t)clampf((float)(d - o->chord), -60.0f, 60.0f);
		ps->dy[v] = (int8_t)dy;
		ps->vel[v] = vel;
		const float t0 = delay + stagger * (float)k;
		emit(e, v, d, dy, vel, (uint16_t)(flags | pflag), frac, t0, len * hold, gap, nrat, v1);
	}

	/* chopped drone: the drone muted for part of the gap */
	if (o->p[LP_BODY] > 0.05f && runi(&e->rng_main) < e->cfg.chop_p * w) {
		ll_event ev;
		ev_clear(&ev);
		ev.type = LL_EV_CHOP;
		ev.length = gap * (0.25f + 0.5f * runi(&e->rng_main));
		ev.gap = gap;
		at_time(e, &ev, frac, delay);
		q_push(e, &ev);
		e->chop_left = delay + ev.length;
	}
}

/* ============================================================================================
 * v5: the melody writer (cfg.melody), after Glag's noir and city pop phrase writers. Where a
 * harbor asks (LL_HARBOR_MELODY), the lead's voice (voice 1) stops being an arp and sings: a
 * motif of a few notes leaning into a long tone (the chord's third, seventh, fifth or a
 * colour, approached by a sigh, an arch, a turn or a rise), the motif again on the chord then
 * (whole, cut short and held, a beat late, landing on another colour, or a neighbour leaning
 * in), an answer (down to the root or fifth, up to a colour, one long tone, or none: the space
 * is the answer), then a breath. The rhythms are Glag's: the noir's in eighths (its phrase
 * writers' A and B), city pop's in sixteenths (City Pop II's singer, halved). A noir part
 * starts a little behind the beat. The arc (Glag's C: sparse, filling, pulling back, fullest,
 * a coda, over four minutes, the lead's modulator in it) decides how full the rhythms are, how
 * long the breaths, how often the comping answers. The responder (the comping: LL_EVF_ANSWER)
 * answers in the gap at the next bar with the phrase's last notes, lower, and the lead waits
 * for it. Lamplight's trumpet keeps the lesnoto's ornaments: a grace from above crushed into a
 * long note, a mordent on a short one. The voice's source picks the motif and its long tone,
 * so a harbor's source still shapes what it sings.
 * ========================================================================================== */
typedef struct { uint8_t space, glacial, sparse, hook, orn, answer, lag, floor; int8_t lo, hi; } manner;
/* By harbor: Glag's PH_MANNER for its pieces (embers its Rain Window, fog Velvet Doom, lamplight
 * Last Ferry's with the lesnoto's ornaments, off-world Neon Rain, the sequencer City Pop II,
 * full bloom Shibuya's hook): space, glacial and sparse in per cent, the hook, ornaments and
 * answers per cent, the lag behind the beat (ms), the arc's floor (per cent), the range (Glag's:
 * the sax 46-65, the trumpet 53-69, the Rhodes and vibes 53-74) */
static const manner MANNER[16] = {
	[1] = {75, 25, 60, 0, 6, 55, 60, 20, 46, 65},
	[9] = {85, 50, 70, 0, 4, 70, 80, 25, 46, 63},
	[4] = {70, 55, 65, 0, 0, 20, 0, 15, 48, 64},    /* (v15: the Berlin lead: long tones over the sequence) */
	[11] = {60, 25, 85, 0, 0, 75, 40, 20, 50, 70},  /* (v6: the low voice answers more) */
	[12] = {85, 45, 75, 0, 10, 60, 60, 20, 53, 69},   /* (v8: Chet's and Badalamenti's space; v9: more) */
	[14] = {45, 10, 45, 0, 0, 35, 0, 15, 55, 74},
	[15] = {45, 10, 45, 1, 0, 40, 0, 15, 55, 74},
};
/* v8: how unresolved each noir lead is (Chet Baker's and Badalamenti's lines in Glag: the
 * long tones on the seventh and the colours, the answer seldom home): umbrella and lamplight
 * most, embers and fog a little */
static const float UNRES[16] = {[1] = 0.4f, [4] = 0.3f, [9] = 0.4f, [11] = 0.3f, [12] = 0.8f};
const float LL_HARBOR_MELODY[16] = {0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f,
	0.0f, 1.0f, 0.0f, 0.6f, 1.0f, 0.0f, 0.5f, 0.8f};
/* noir rhythms in eighths: B's sparest (one and two notes), B's fuller, A's (PH_RHY); the
 * last a long tone */
static const uint8_t RN[14][6] = {{6}, {2, 6}, {1, 7}, {4, 8}, {3, 1, 6}, {1, 1, 6}, {2, 2, 8},
	{1, 1, 2, 6}, {1, 1, 2, 6}, {2, 2, 8}, {1, 1, 1, 1, 8}, {3, 1, 8}, {2, 1, 1, 2, 6}, {4, 2, 8}};
/* city pop in sixteenths (City Pop II's, from 32nds): low, middle, top; the hook (PD_HOOK) */
static const uint8_t RC[18][7] = {{4, 12}, {2, 2, 12}, {3, 5, 8}, {2, 6, 8},
	{2, 2, 2, 2, 8}, {3, 1, 2, 2, 8}, {2, 1, 1, 4, 8}, {1, 1, 2, 4, 8}, {3, 3, 2, 8}, {2, 2, 4, 8},
	{4, 2, 2, 8}, {2, 1, 1, 2, 2, 8}, {1, 1, 1, 1, 4, 8},
	{1, 1, 1, 1, 12}, {2, 1, 1, 2, 10}, {1, 1, 2, 2, 10}, {3, 1, 3, 1, 8}, {1, 1, 1, 3, 10}};
static const uint8_t R_HOOK[4] = {3, 3, 2, 8};
/* where after the bar a line starts (Glag's PD_OFF): on 1, the e, the and, the a, 2 ... */
static const uint8_t M_OFF[8] = {0, 0, 1, 2, 3, 4, 6, 7};
/* the arc: Glag's C over 240 s */
static const float ARC_X[7] = {0.0f, 35.0f, 75.0f, 110.0f, 150.0f, 195.0f, 240.0f};
/* (v14: and two more a deal can draw: a slow build to a late top, an early top and a long
 * valley with a late swell) */
/* (v16: asked, the endings too obvious, as if each round ended and began again: a round ends
 * part way, 0.45, not in a coda, and the next starts where it ended; only a visit's first round
 * starts low) */
static const float ARC_Y[3][7] = {{0.2f, 0.45f, 0.85f, 0.5f, 0.95f, 0.35f, 0.45f},
	{0.15f, 0.25f, 0.4f, 0.55f, 0.75f, 0.95f, 0.45f}, {0.3f, 0.9f, 0.6f, 0.3f, 0.25f, 0.55f, 0.45f}};

typedef struct { uint16_t set, chord, beauty, home, scale; uint16_t role[4]; int root; } msets;
static int pc_has(uint16_t s, int m)
{
	m %= 12;
	return (s >> (m < 0 ? m + 12 : m)) & 1;
}
static uint16_t pcbit(int m)
{
	m %= 12;
	return (uint16_t)(1u << (m < 0 ? m + 12 : m));
}
/* from m, n steps through the set (up if n > 0); m need not be in it */
static int set_step(uint16_t s, int m, int n)
{
	for (; n > 0; n--)
		for (int k = 0; k < 12 && !pc_has(s, ++m); k++)
			;
	for (; n < 0; n++)
		for (int k = 0; k < 12 && !pc_has(s, --m); k++)
			;
	return m;
}
/* the note of set s nearest m within lo..hi (below first on a tie); m if none */
static int nearest_in(uint16_t s, int m, int lo, int hi)
{
	for (int d = 0; d < 12; d++) {
		if (m - d >= lo && m - d <= hi && pc_has(s, m - d))
			return m - d;
		if (m + d <= hi && m + d >= lo && pc_has(s, m + d))
			return m + d;
	}
	return m;
}
/* the chord now: its tones, its colours, the melody's set (the scale less the notes a semitone
 * off a chord tone, with the chord and its colours), its beauty (third, fifth, seventh,
 * colours: role 0 the third, 1 the seventh, 2 the fifth, 3 the colours), its homes (root, fifth) */
static void mel_sets(const ll_engine *e, msets *s)
{
	const ll_out *o = &e->out;
	int t[7];
	for (int k = 0; k < 7; k++)
		t[k] = o->gchord ? o->key + o->mel[k] : midi_of(e, o->chord + k);
	const int four = o->gchord ? o->chord_n >= 4 || (o->chord_col & GM7) : 1;
	s->chord = (uint16_t)(pcbit(t[0]) | pcbit(t[2]) | pcbit(t[4]) | (four ? pcbit(t[6]) : 0));
	uint16_t col = (uint16_t)((pcbit(t[1]) | pcbit(t[3]) | pcbit(t[5])) & ~s->chord);
	uint16_t scale = 0, avoid = 0;
	for (int p = 0; p < 12; p++)
		if (scale_has(e, p - o->key))
			scale |= pcbit(p);
	for (int p = 0; p < 12; p++)
		if ((s->chord & (pcbit(p + 1) | pcbit(p - 1))) && !(s->chord & pcbit(p)))
			avoid |= pcbit(p);
	col &= (uint16_t)~(avoid & ~(o->gchord ? col : 0));   /* (Glag's colours stay, the scale's must fit) */
	s->set = (uint16_t)((scale & ~avoid) | s->chord | col);
	s->scale = (uint16_t)(scale | s->chord | col);
	s->role[0] = pcbit(t[2]);
	s->role[1] = four ? pcbit(t[6]) : pcbit(t[2]);
	s->role[2] = pcbit(t[4]);
	s->role[3] = col ? col : pcbit(t[2]);
	s->beauty = (uint16_t)(s->role[0] | s->role[1] | s->role[2] | col);
	s->home = (uint16_t)(pcbit(t[0]) | pcbit(t[4]));
	s->root = t[0];
}
/* the harbor whose manner sings: the harmony's if it has one, else the nearest that does */
static int mel_harbor(const ll_out *o)
{
	if (o->harmony >= 0 && LL_HARBOR_MELODY[o->harmony] > 0.0f)
		return o->harmony;
	int best = -1;
	float bw = 0.0f;
	for (int h = 0; h < 16; h++)
		if (o->wt[h] * LL_HARBOR_MELODY[h] > bw) {
			bw = o->wt[h] * LL_HARBOR_MELODY[h];
			best = h;
		}
	return best;
}
/* how unresolved the lead is; v16: full bloom's noir as embers', and more (doom jazz) */
static float unres_of(const ll_out *o)
{
	const int h = mel_harbor(o) & 15;
	return h == 15 && o->world == 1 ? 0.5f : UNRES[h];
}
/* a note by its MIDI number (a melody's notes need not be the mode's) */
static void emit_midi(ll_engine *e, int v, int m, float vel, uint16_t flags, float frac, float t0,
	float len, float gap)
{
	ll_event ev;
	ev_clear(&ev);
	ev.type = LL_EV_NOTE;
	ev.voice = (uint8_t)v;
	ev.source = (uint8_t)e->src_type;
	ev.degree = (int16_t)e->out.chord;
	ev.note = (int16_t)m;
	ev.vel = clampf(vel, 0.05f, 1.0f);
	ev.length = len;
	ev.gap = gap;
	ev.value = 0.5f;
	ev.flags = (uint16_t)(flags | LL_EVF_MELODY);
	at_time(e, &ev, frac, t0);
	q_push(e, &ev);
	if (!(flags & LL_EVF_ANSWER)) {
		e->voice_last[v] = m;
		e->flash[v] = 0.06f;
	}
}
/* a part's rhythm into m_rhy (n notes), by the arc and the manner */
static int mel_rhythm(ll_engine *e, const manner *M, int city, float arc, float u)
{
	const uint8_t *r;
	int cap = 6;
	if (city) {
		const int k = arc < 0.35f ? (int)(u * 3.999f) : arc > 0.75f ? 13 + (int)(u * 4.999f) :
			4 + (int)(u * 8.999f);
		r = RC[k];
		cap = 7;
	} else {
		int k;
		if (arc > 0.62f)
			k = 8 + (int)(u * 5.999f);              /* toward the top: A's fullest */
		else if (arc < 0.35f || runi(&e->rng_main) < 0.5f * M->sparse * 0.01f)
			k = (int)(u * 3.999f);                  /* the sparest: one and two notes */
		else
			k = runi(&e->rng_main) < (arc - 0.35f) * 3.7f ? 4 + (int)(u * 3.999f) : (int)(u * 3.999f);
		r = RN[k];
	}
	int n = 0;
	while (n < cap && r[n])
		n++;
	for (int k = 0; k < n; k++)
		e->m_rhy[k] = r[k];
	/* (v18, the review's rule 9 in embers, fog, lamplight: long tones; an eighth only as the
	 * phrase's pickup, every other note a quarter or longer) */
	if (!city && r18_noir(mel_harbor(&e->out)))
		for (int k = 1; k < n; k++)
			if (e->m_rhy[k] < 2)
				e->m_rhy[k] = 2;
	return n;
}
/* the motif: its long tone (by role, near where the source points) and the steps into it */
static void mel_motif(ll_engine *e, const manner *M, const msets *S, int city, float arc, float u)
{
	const int hook = M->hook && e->m_have;
	if (hook) {                                      /* the hook comes back as it was */
		e->m_n = e->m_mn;
		for (int k = 0; k < e->m_n; k++) {
			e->m_rhy[k] = e->m_mrhy[k];
			e->m_off[k] = e->m_moff[k];
		}
	} else if (M->hook && city) {
		e->m_n = 4;
		for (int k = 0; k < 4; k++)
			e->m_rhy[k] = R_HOOK[k];
	} else
		e->m_n = mel_rhythm(e, M, city, arc, u);
	/* the long tone: the third, the seventh, the fifth or a colour (Glag's beauty); a hook's
	 * the same role, as near the last as the chord lets it */
	const int lo = M->lo + 3, hi = M->hi - 2;
	if (hook) {
		e->m_tone = nearest_in(S->role[e->m_role], e->m_tone, lo, hi);
		return;
	}
	const float r = runi(&e->rng_main);
	const float un = city ? 0.0f : unres_of(&e->out);
	e->m_role = r < 0.35f - 0.2f * un ? 0 : r < 0.6f - 0.05f * un ? 1 : r < 0.72f - 0.1f * un ? 2 : 3;
	const int want = lo + (int)(u * (float)(hi - lo));
	e->m_tone = nearest_in(S->role[e->m_role], want, lo, hi);
	/* the steps into it: a sigh (down), an arch (a leap up, then down), a turn, a rise */
	const int m = e->m_n - 1;
	const float sh = runi(&e->rng_main);
	int shape = sh < (city ? 0.3f : 0.4f) ? 0 : sh < (city ? 0.55f : 0.7f) ? 1 : sh < 0.85f ? 2 : 3;
	/* v14: where the review's lessons are, Glag's B's five (glag doc 8.3): a question 25 %
	 * (up each note, the last up two), an arch 25 % (a leap of three or four, then down), a
	 * turn 15 %, the same note then a leap of three and down 20 %, a sigh 15 % */
	if (LL_WORK(mel_harbor(&e->out)) && !city)
		shape = sh < 0.25f ? 4 : sh < 0.5f ? 5 : sh < 0.65f ? 2 : sh < 0.85f ? 6 : 0;
	for (int j = 0; j < m; j++) {
		int off;
		switch (shape) {
		case 0: off = m - j; break;
		case 1: off = j == 0 && m > 1 ? -2 : m - j; break;
		case 2: off = ((m - j) & 1) ? 1 : -1; break;
		case 4: off = j - m - 1; break;             /* question: below, rising, up two last */
		case 5: off = j == 0 && m > 1 ? -1 : (m - j > 4 ? 4 : m - j); break;   /* arch */
		case 6: off = m == 1 ? -3 : m == 2 ? -3 : j < 2 ? m - 5 : (m - 5) + 3 - (j - 2); break;
		default: off = j - m; break;
		}
		e->m_off[j] = (int8_t)off;
	}
	e->m_off[m] = 0;
	/* out of range: the shape mirrored (a sigh a rise), else the tone an octave in */
	int mx = 0, mn = 0;
	for (int j = 0; j < m; j++) {
		mx = e->m_off[j] > mx ? e->m_off[j] : mx;
		mn = e->m_off[j] < mn ? e->m_off[j] : mn;
	}
	if (set_step(S->set, e->m_tone, mx) > M->hi + 2 || set_step(S->set, e->m_tone, mn) < M->lo - 2) {
		const int flip_hi = set_step(S->set, e->m_tone, -mn), flip_lo = set_step(S->set, e->m_tone, -mx);
		if (flip_hi <= M->hi + 2 && flip_lo >= M->lo - 2)
			for (int j = 0; j < m; j++)
				e->m_off[j] = (int8_t)-e->m_off[j];
		else if (set_step(S->set, e->m_tone, mx) > M->hi + 2 && e->m_tone - 12 >= M->lo)
			e->m_tone -= 12;
		else if (e->m_tone + 12 <= M->hi)
			e->m_tone += 12;
	}
	e->m_mn = (uint8_t)e->m_n;
	for (int k = 0; k < e->m_n; k++) {
		e->m_mrhy[k] = e->m_rhy[k];
		e->m_moff[k] = e->m_off[k];
	}
	e->m_have = 1;
}
/* v14: the visit's motif comes back to open a phrase, changed in one thing (Glag's
 * ph_mutate: one length or one step), its long tone the same role on the chord now */
static void mel_return(ll_engine *e, const manner *M, const msets *S)
{
	e->m_n = e->m_mn;
	for (int k = 0; k < e->m_n; k++) {
		e->m_rhy[k] = e->m_mrhy[k];
		e->m_off[k] = e->m_moff[k];
	}
	e->m_tone = nearest_in(S->role[e->m_role], e->m_tone, M->lo + 3, M->hi - 2);
	if (e->m_n < 2)
		return;
	const int k = (int)(xs32(&e->rng_main) % (uint32_t)(e->m_n - 1));
	const int up = xs32(&e->rng_main) & 1u;
	if (runi(&e->rng_main) < 0.5f) {
		const int r = e->m_rhy[k] + (up ? 1 : -1);
		e->m_rhy[k] = (uint8_t)(r < 1 ? 2 : r > 7 ? 6 : r);
	} else
		e->m_off[k] = (int8_t)(e->m_off[k] + (up ? 1 : -1));
}
/* the motif again, on the chord now: whole, cut short and held, a beat late, landing on another
 * colour, or a neighbour leaning in (Glag's B) */
static void mel_again(ll_engine *e, const msets *S, const manner *M, int city)
{
	e->m_n = e->m_mn;
	for (int k = 0; k < e->m_n; k++) {
		e->m_rhy[k] = e->m_mrhy[k];
		e->m_off[k] = e->m_moff[k];
	}
	e->m_tone = nearest_in(S->role[e->m_role], e->m_tone, M->lo, M->hi);
	const float r = runi(&e->rng_main);
	if (r < 0.3f || M->hook)
		return;
	if (r < 0.5f && e->m_n > 2) {                   /* cut short: the last step and the tone, held */
		int held = 0;
		for (int k = 0; k < e->m_n - 2; k++)
			held += e->m_rhy[k];
		e->m_rhy[0] = e->m_rhy[e->m_n - 2];
		e->m_off[0] = e->m_off[e->m_n - 2];
		e->m_rhy[1] = (uint8_t)(e->m_rhy[e->m_n - 1] + held);
		e->m_off[1] = 0;
		e->m_n = 2;
	} else if (r < 0.7f) {
		e->m_late = city ? 4 : 2;                    /* a beat late */
	} else if (r < 0.85f) {                         /* another colour */
		e->m_role = (e->m_role + 1 + (int)(runi(&e->rng_main) * 2.999f)) & 3;
		e->m_tone = nearest_in(S->role[e->m_role], e->m_tone, M->lo, M->hi);
	} else if (e->m_n > 1) {                        /* a neighbour leaning into the tone */
		e->m_off[e->m_n - 2] = (int8_t)(e->m_off[e->m_n - 2] == 1 ? -1 : 1);
	}
}
/* the answer: down to a home, up to a colour, one long tone, or none */
static void mel_answer(ll_engine *e, const msets *S, const manner *M, float arc, int city)
{
	/* v12: Glag's own forms (ph_fit_b, glag_new2.h:2958-2990): a hook on the home chord always
	 * home to the tonic; else down home 20 %, up to a colour 30 %, one long tone, or none (C:
	 * 0.25 (1.2 - arc)). The noir's unresolved leads (v8, UNRES) go down home less */
	const float none = 0.25f * (1.2f - arc);
	const float q = runi(&e->rng_main);
	const int last = e->m_last > 0 ? e->m_last : e->m_tone;
	const float un = unres_of(&e->out);
	const int home_hook = M->hook && e->out.gchord && e->out.chord_root == 0;
	e->m_home = 0;
	if (!home_hook && q >= 1.0f - none) {
		e->m_n = 0;                                  /* "no answer: the space is the answer" */
		return;
	}
	/* v14: the review's: about one answer in five (as dealt) home, to the root itself */
	const int hh = mel_harbor(&e->out);
	const int work = LL_WORK(hh) && !city && hh == e->v_h && e->d.home_p >= 0.0f;
	/* (the unresolved leads less: umbrella about 0.7 of it, lamplight 0.6, embers and fog 0.8) */
	const float homep = work ? e->d.home_p * (1.0f - 0.5f * un) : 0.2f * (1.0f - 0.75f * un);
	if (home_hook || q < homep) {                     /* down, to the root or the fifth */
		uint16_t home = work ? pcbit(S->root) : S->home;
		e->m_home = work;
		if (home_hook)
			home = pcbit(e->out.key);               /* the hook on the home chord: the tonic */
		const int t = nearest_in(home, last - 3, M->lo, last - 1);
		const int three = home_hook || runi(&e->rng_main) < 0.5f;   /* (the home: 2 2 8, AR[0]) */
		e->m_n = three ? 3 : 2;
		e->m_rhy[0] = 2;
		e->m_rhy[1] = (uint8_t)(three ? 2 : 8);
		e->m_rhy[2] = 8;
		e->m_tone = t;
		e->m_off[0] = (int8_t)(three ? 2 : 1);
		e->m_off[1] = (int8_t)(three ? 1 : 0);
		e->m_off[2] = 0;
	} else if (q < homep + 0.3f) {                  /* up, to the third or a colour */
		const int t = nearest_in((uint16_t)(S->role[0] | S->role[3]), last + 3, last + 1, M->hi);
		e->m_n = 2;
		e->m_rhy[0] = 2;
		e->m_rhy[1] = 8;
		e->m_tone = t;
		e->m_off[0] = -1;
		e->m_off[1] = 0;
	} else {                                        /* one long tone */
		e->m_n = 1;
		e->m_rhy[0] = 8;
		e->m_tone = nearest_in(un > 0.3f ? S->beauty : (uint16_t)(S->home | S->beauty), last, M->lo, M->hi);
		e->m_off[0] = 0;
	}
	if (city)                                        /* (Glag's in eighths, H; the city's steps sixteenths) */
		for (int k = 0; k < e->m_n; k++)
			e->m_rhy[k] = (uint8_t)(e->m_rhy[k] * 2);
}
/* v8: Glag's B and C: the breath inside a phrase, chosen afresh each time it is played: after
 * the first note (or the second), three to seven eighths, at times a bar or two; none near the
 * arc's top, always near its bottom */
static void mel_split(ll_engine *e, const manner *M, float arc)
{
	e->m_split = e->m_gap = 0;
	float space = arc > 0.7f ? 0.0f : arc < 0.35f ? 1.0f : M->space * 0.01f * (1.4f - arc);
	const float glac = arc < 0.35f ? M->glacial * 0.015f : arc < 0.55f ? M->glacial * 0.005f : 0.0f;
	if (M->hook)
		space = 0.0f;
	if (e->m_n >= 2 && runi(&e->rng_main) < space) {
		e->m_split = e->m_n >= 3 && runi(&e->rng_main) < 0.55f ? 2 : 1;
		e->m_gap = runi(&e->rng_main) < glac ? 8 + (int)(xs32(&e->rng_main) % 9u) :
			3 + (int)(xs32(&e->rng_main) % 5u);
	}
}
/* a breath, in steps: split (3-7 eighths, 4-8 sixteenths) or glacial; shorter the fuller the arc */
static int mel_breath(ll_engine *e, const manner *M, int city, float arc)
{
	int b;
	if (runi(&e->rng_main) < M->glacial * 0.01f * (1.2f - arc))
		b = city ? 12 + (int)(xs32(&e->rng_main) % 5u) : 8 + (int)(xs32(&e->rng_main) % 9u);
	else
		b = city ? 4 + (int)(xs32(&e->rng_main) % 5u) : 3 + (int)(xs32(&e->rng_main) % 5u);
	return (int)((float)b * (1.3f - 0.6f * arc) + 0.5f);
}
/* the responder: the phrase's last notes, lower, at the next bar; the lead waits for it */
static int mel_respond(ll_engine *e, const manner *M, float frac, float g0, float sw_amt, int pos, int bar)
{
	if (e->m_hn < 2 || runi(&e->rng_main) >= M->answer * 0.01f * (0.6f + 0.4f * e->out.arc))
		return 0;
	const int n = e->m_hn > 3 ? 3 : e->m_hn;
	int at = bar - pos;                              /* steps to the next bar */
	if (at < 2)
		at += bar;
	int total = 0;
	for (int k = e->m_hn - n; k < e->m_hn; k++) {
		const int i = k & 3;
		int m = e->m_hist[i] - 12;
		/* (v18, the review's rule 3 in embers, fog, lamplight: an octave under the lead's
		 * notes, above the bass: at least a sixth over its root; rule 7 on it) */
		int br = midi_of(e, e->out.chord - 7);
		while (br > 45)
			br -= 12;
		const int afl = r18_noir(e->out.harmony) && br + 8 > 43 ? br + 8 : 43;
		while (m < afl)
			m += 12;
		if (r18_noir(e->out.harmony))
			m = ll_r7_fix(e, m);
		const int st = at + total;
		const float t0 = (float)st * g0 + (((uint32_t)(pos + st) & 1u) ? sw_amt : 0.0f);
		const int d = e->m_hrhy[i] > 6 ? 6 : e->m_hrhy[i];
		emit_midi(e, 2, m, 0.5f + 0.1f * e->out.arc, LL_EVF_ANSWER, frac, t0, (float)d * g0 * 0.9f,
			(float)d * g0);
		total += d;
	}
	return at + total + 1;
}
/* one grid step (the slow grid's at slower times) */
static void mel_step(ll_engine *e, float frac, float g0)
{
	ll_out *o = &e->out;
	const int h = mel_harbor(o);
	const int every = o->every > 1 ? o->every : 1;
	if (!e->cfg.melody || !o->playing || o->melody < 0.3f || h < 0 || o->glue == LL_GLUE_DRUMS ||
		o->glue == LL_GLUE_BASS) {
		o->mel_part = -1;
		e->m_part = 0;
		e->m_wait = 1;
		e->m_k = 0;
		e->m_n = 0;
		return;
	}
	if ((e->step_n - 1u) % (uint32_t)every)
		return;
	/* v6: full bloom's noir sings as embers' sax; its bright world higher, hooked, fuller */
	static const manner M_BRIGHT = {35, 5, 35, 1, 0, 45, 0, 25, 60, 79};
	/* (v16, asked: the noir world doom jazz, the high notes watched: Velvet Doom's manner,
	 * the sax low, its top an F4, never dealt higher) */
	static const manner M_NOIR = {80, 40, 65, 0, 4, 60, 70, 35, 44, 60};
	const manner *M0 = h == 15 && o->world == 1 ? &M_NOIR : h == 15 && o->world == 2 ? &M_BRIGHT :
		&MANNER[h];
	/* v14: the visit's deal: the lead's register, the manner's space and sparseness */
	manner Mx = *M0;
	if (h == e->v_h) {
		const int rg = h == 15 && o->world == 1 && e->d.reg > 0 ? 0 : e->d.reg;
		const int lo = Mx.lo + rg, hi = Mx.hi + rg;
		/* (v18, the review's rule 3: embers' and fog's sax, lamplight's trumpet, never dealt
		 * out of the instrument's range: tenor 46-65, muted trumpet 53-69) */
		const int ilo = h == 12 ? 53 : r18_noir(h) ? 46 : 36, ihi = h == 12 ? 69 : r18_noir(h) ? 65 : 86;
		if (lo >= ilo && hi <= ihi) {
			Mx.lo = (int8_t)lo;
			Mx.hi = (int8_t)hi;
		}
		Mx.space = (uint8_t)clampf((float)Mx.space * e->d.space_k, 0.0f, 95.0f);
		Mx.sparse = (uint8_t)clampf((float)Mx.sparse * e->d.sparse_k, 0.0f, 95.0f);
	}
	const manner *M = &Mx;
	const int bar = hbar(o, h);
	const int city = bar == 16;
	const int work = LL_WORK(h) && h == e->v_h && !city;
	const int pos = (int)(((e->step_n - 1u) / (uint32_t)every) % (uint32_t)bar);
	const float arc = o->arc;
	const float gs = g0 * (float)every;              /* a melody step, seconds */
	const float sw_amt = clampf(e->cfg.swing * o->wg + o->p[LP_SWING], 0.0f, 0.45f) * g0;
	if (o->mel_part < 0)
		o->mel_part = 0;
	if (--e->m_wait > 0)
		return;
	if (e->m_k >= e->m_n) {
		/* the part is over: the next one */
		msets S;
		mel_sets(e, &S);
		const int s = e->cfg.source_shared ? LL_NV : 1;
		float v1, v2;
		int has2;
		src_step(e, s, &v1, &v2, &has2);
		const float u = clampf(0.7f * v1 + 0.3f * runi(&e->rng_main), 0.0f, 0.999f);
		e->m_late = 0;
		e->m_k = 0;
		switch (e->m_part) {
		case 0:                                      /* after a breath: a motif, on its place in the bar */
			e->m_part = 1;
			e->m_hn = 0;
			if (work && e->m_have && runi(&e->rng_main) < e->d.mret)
				mel_return(e, M, &S);
			else
				mel_motif(e, M, &S, city, arc, u);
			if (!city)
				mel_split(e, M, arc);
			e->m_lag = M->lag * 0.001f * (0.25f + 0.75f * runi(&e->rng_main));
			{
				int to = (int)M_OFF[xs32(&e->rng_main) & 7u] * (city ? 1 : 1);
				if (!city && to > 3)
					to = to & 3;
				int w = (to - pos + 2 * bar) % bar;
				if (w > bar / 2 + 1)
					w -= bar / 2;                    /* (not more than about half a bar's wait) */
				if (w > 0) {
					e->m_wait = w;
					o->mel_part = 1;
					return;
				}
			}
			break;
		case 1: {
			/* v8: the noir, as Glag's C: the motif again, or straight to its answer, or
			 * nothing, by the arc (near its bottom mostly nothing) */
			const float again = arc > 0.6f ? 1.0f : arc < 0.35f ? 0.35f : 0.75f;
			const float ansp = arc > 0.6f ? 1.0f : arc < 0.35f ? 0.3f : 0.7f;
			/* (v12: the city's too: Glag's C decides so for every piece, glag_new2.h:3250) */
			if (runi(&e->rng_main) >= again) {
				if (runi(&e->rng_main) < ansp)
					goto answer;
				goto breath;
			}
			e->m_part = 2;
			mel_again(e, &S, M, city);
			if (!city)
				mel_split(e, M, arc);
			break;
		}
		case 2:
			if (runi(&e->rng_main) >= (arc > 0.6f ? 1.0f : arc < 0.35f ? 0.3f : 0.7f))
				goto breath;
		answer:
			e->m_part = 3;
			e->m_split = e->m_gap = 0;
			mel_answer(e, &S, M, arc, city);
			if (e->m_n > 0)
				break;
			goto breath;                             /* (no answer: the space is the answer) */
		default:
		breath: {
			int br = mel_breath(e, M, city, arc);
			if (!city) {
				/* v8: Glag's noir rests whole bars between phrases: near the arc's top
				 * a bar at most, at its bottom two to four, else one or two; a
				 * spacious manner one more now and then */
				int bars = arc > 0.7f ? (int)(xs32(&e->rng_main) % 2u) :
					arc < 0.35f ? 2 + (int)(xs32(&e->rng_main) % 3u) : 1 + (int)(xs32(&e->rng_main) % 2u);
				if (M->space > 60 && runi(&e->rng_main) < 0.5f)
					bars++;
				if (bars < 1 && r18_noir(h))
					bars = 1;                    /* (v18, rule 9: a bar's breath at least) */
				if (bars > 0)
					br = bars * bar + (bar - pos) % bar;
			} else {
				/* v12: Glag's C rests whole bars between phrases in every piece (glag_new2.h:
				 * 3259): near the arc's top a bar at most, at its bottom two to four, else one or
				 * two; City Pop II's singer (the sequencer's manner) a breath, at most a bar */
				const int bars = h == 14 ? (arc > 0.6f ? 0 : (int)(xs32(&e->rng_main) % 2u)) :
					arc > 0.7f ? (int)(xs32(&e->rng_main) % 2u) :
					arc < 0.35f ? 2 + (int)(xs32(&e->rng_main) % 3u) : 1 + (int)(xs32(&e->rng_main) % 2u);
				if (bars > 0)
					br = bars * bar + (bar - pos) % bar;
			}
			const int resp = mel_respond(e, M, frac, gs, sw_amt, pos, bar);
			e->m_part = 0;
			e->m_n = 0;
			e->m_split = e->m_gap = 0;
			e->m_wait = resp > br ? resp : br;
			o->mel_part = resp ? 4 : 0;
			return;
		}
		}
		/* v8: in the noir each part comes in on a bar (or an eighth or a quarter after it),
		 * as Glag's do: the room between them is the music */
		if (!city && e->m_part >= 2) {
			int w = (bar - pos) % bar;
			if (w > 0) {
				const float r = runi(&e->rng_main);
				w += r < 0.5f ? 0 : r < 0.8f ? 1 : 2;
				e->m_late = w > e->m_late ? w : e->m_late;
			}
		}
		/* v18, the review's rule 3 (embers, fog, lamplight): never under the bass's root
		 * and a minor seventh: a part that would cross it goes up an octave whole, where the
		 * instrument has the room (single notes are never moved: the phrase would break) */
		if (r18_noir(h) && e->m_n > 0) {
			int br = midi_of(e, o->chord - 7);
			while (br > 45)
				br -= 12;                            /* (the upright's roots, as the synth's) */
			const int fl = br + 10, ihi = h == 12 ? 69 : 65;
			int lo = 999, hi = -999;
			for (int k = 0; k < e->m_n; k++) {
				const int x = k == e->m_n - 1 ? e->m_tone : set_step(S.set, e->m_tone, e->m_off[k]);
				lo = x < lo ? x : lo;
				hi = x > hi ? x : hi;
			}
			if (lo < fl && hi + 12 <= ihi + 1)
				e->m_tone += 12;
		}
		o->mel_part = e->m_part;
		if (e->m_late > 0) {
			e->m_wait = e->m_late;
			e->m_late = 0;
			return;
		}
	}
	/* v8: the breath inside the phrase, before its note */
	if (e->m_gap > 0 && e->m_k == e->m_split && e->m_k > 0) {
		e->m_wait = e->m_gap;
		e->m_gap = -1;                               /* (v14: the note after it a little up) */
		return;
	}
	/* the part's next note */
	msets S;
	mel_sets(e, &S);
	const int k = e->m_k;
	const int last = k == e->m_n - 1;
	int m;
	if (last && e->m_part == 3 && e->m_home)
		m = nearest_in(pcbit(S.root), e->m_tone, M->lo, M->hi);   /* (v14: home, the root) */
	else if (last)
		m = nearest_in(e->m_part == 3 ? (!city && UNRES[h] > 0.3f ? S.beauty : (uint16_t)(S.home | S.beauty)) :
			S.role[e->m_role], e->m_tone,
			M->lo, M->hi);                           /* the long tone, on the chord now */
	else
		m = set_step(S.set, e->m_tone, e->m_off[k]);
	if (m < M->lo - 2)
		m += 12;
	if (m > M->hi + 2)
		m -= 12;
	if (r18_noir(h)) {                               /* (v18: the instrument's range, rule 3) */
		const int ilo = h == 12 ? 53 : 46, ihi = h == 12 ? 69 : 65;
		while (m < ilo)
			m += 12;
		while (m > ihi)
			m -= 12;
	}
	const int d = e->m_rhy[k] > 0 ? e->m_rhy[k] : 1;
	const float leg = city ? 0.78f : 0.95f;
	float len = (float)d * gs * (last ? 1.0f + 0.4f * M->space * 0.01f : leg);
	float vel = (0.6f + 0.15f * arc + (last ? 0.08f : 0.0f)) * (0.55f + 0.45f * clampf(o->melody, 0.0f, 1.0f));
	if (k == 0 && e->m_part == 1)
		vel *= 0.88f;                                /* after a breath: from soft */
	if (work)                                        /* v14: Glag's B: rising through the part */
		vel = (0.5f + 0.22f * (float)k / (float)(e->m_n > 1 ? e->m_n - 1 : 1) + 0.1f * arc +
			(last ? 0.08f : 0.0f) + (e->m_gap < 0 ? 0.05f : 0.0f)) *
			(0.6f + 0.4f * clampf(o->melody, 0.0f, 1.0f)) * 0.98f;
	if (e->m_gap < 0)
		e->m_gap = 0;
	float t0 = e->m_lag + (((e->step_n - 1u) & 1u) ? sw_amt : 0.0f);
	/* the lesnoto's ornaments: a grace from above crushed into a long tone, a mordent on a
	 * short one */
	if (M->orn && runi(&e->rng_main) < M->orn * 0.01f) {
		const int up = set_step(S.scale, m, 1);   /* (the next note of the mode above) */
		if (last || d >= 4) {
			emit_midi(e, 1, up, vel * 0.7f, LL_EVF_ORN, frac, t0, 0.05f, gs);
			t0 += 0.055f;
		} else if (d >= 2) {
			emit_midi(e, 1, m, vel, 0, frac, t0, 0.3f * gs, gs);
			emit_midi(e, 1, up, vel * 0.8f, LL_EVF_ORN, frac, t0 + 0.33f * gs, 0.3f * gs, gs);
			emit_midi(e, 1, m, vel * 0.9f, LL_EVF_ORN, frac, t0 + 0.66f * gs, len - 0.66f * gs, gs);
			goto played;
		}
	}
	emit_midi(e, 1, m, vel, last && e->m_part != 3 ? LL_EVF_PHRASE : 0, frac, t0, len, (float)d * gs);
played:
	e->m_last = m;
	e->m_hist[e->m_hn & 3] = (int16_t)m;
	e->m_hrhy[e->m_hn & 3] = (uint8_t)d;
	e->m_hn++;
	e->m_k++;
	e->m_wait = d;
	o->mel_part = e->m_part;
}

/* The brief's arp tick: the grid steps with the gap generator (free gaps). */
static void arp(ll_engine *e, float frac, float g0, float gap)
{
	ll_out *o = &e->out;
	e->arp_n++;
	/* swing: every other grid tick late, by the harbor's swing and more in open water */
	float sw = (e->arp_n & 1u) ? clampf(e->cfg.swing * o->wg + o->p[LP_SWING], 0.0f, 0.45f) * g0 : 0.0f;
	if (sw > 0.6f * gap)
		sw = 0.6f * gap;                             /* never past the next tick's note */
	arp_grid(e, frac, sw, g0);
	arp_notes(e, frac, sw, g0, gap);
}

/* cfg.grid_lock: a steady pulse at the grid's period; the gap generator says how many steps
 * to the next note (1, 2, 3, 4, 6 or 8: sixteenths to half notes, dotted ones for the 3 + 3 +
 * 2 lilt), and two oscillators crossing give a note on the next step */
static int quant_steps(float r)
{
	return r < 1.4142f ? 1 : r < 2.4495f ? 2 : r < 3.4641f ? 3 : r < 4.899f ? 4 : r < 6.9282f ? 6 : 8;
}
static void grid_arp(ll_engine *e, float dt, float g0)
{
	ll_out *o = &e->out;
	const ll_config *c = &e->cfg;
	if (c->gapgen == LL_GAP_CROSS) {
		e->cross_a += o->p[LP_ARP_RATE] * (0.61f + 0.3f * o->lfo[1]) * dt;
		e->cross_b += o->p[LP_ARP_RATE] * (0.47f + 0.3f * o->lfo[2]) * dt;
		if (e->cross_a >= 1.0f)
			e->cross_a -= 1.0f;
		if (e->cross_b >= 1.0f)
			e->cross_b -= 1.0f;
		const float dl = ll_sin_turns(e->cross_a) - ll_sin_turns(e->cross_b);
		if ((dl > 0.0f) != (e->cross_prev > 0.0f) && runi(&e->rng_main) < o->wg)
			e->cross_pend = 1;
		e->cross_prev = dl;
	}
	e->grid_left -= dt;
	while (e->grid_left <= 0.0f) {
		const float frac = clampf(1.0f + e->grid_left / dt, 0.0f, 1.0f);
		e->grid_left += g0;
		const float sw = (e->step_n & 1u) ?
			clampf(c->swing * o->wg + o->p[LP_SWING], 0.0f, 0.45f) * g0 : 0.0f;
		arp_grid(e, frac, sw, g0);
		mel_step(e, frac, g0);                       /* (v5: the lead's melody, on the grid) */
		if (!o->playing)
			continue;
		if (e->arp_wait > 0)
			e->arp_wait--;
		const int due = c->gapgen == LL_GAP_CROSS ? e->cross_pend || runi(&e->rng_main) >= o->wg :
			e->arp_wait <= 0;
		if (!due || (o->every > 1 && (e->step_n - 1u) % (uint32_t)o->every))
			continue;                                /* (slow times: the slow grid's step) */
		/* a kime's notes on its figure */
		const int pos = (int)((e->step_n - 1u) % (uint32_t)o->bar_len);
		if (o->glue == LL_GLUE_KIME && !kime_on(o->bar_len, pos))
			continue;
		const int n = c->gapgen == LL_GAP_CROSS ? 1 : quant_steps(next_gap(e, g0) / g0);
		e->arp_wait = n;
		e->cross_pend = 0;
		arp_notes(e, frac, sw, g0, (float)n * g0);
	}
}

/* ---- scenes ---- */
static void snap(const ll_engine *e, ll_scene *s)
{
	const ll_out *o = &e->out;
	s->valid = 1;
	for (int i = 0; i < LL_NV; i++)
		s->x[i] = e->raw[i];
	s->ts = o->time_scale;
	s->harbor = (int8_t)o->latched;
	s->harmony = (int8_t)o->harmony;
	s->key = (int16_t)o->key;
	s->family = (uint8_t)o->family;
	s->mode = (uint8_t)o->scale;
	s->src = (uint8_t)e->src_type;
	s->shape = (uint8_t)e->cfg.shape;
	s->gap = (uint8_t)e->cfg.gapgen;
	s->spread = (int8_t)o->spread;
	s->thr = e->cfg.spread_threshold;
	s->pat_len = (uint8_t)o->pat_len;
	s->held = (uint8_t)o->held;
	s->locked = (uint8_t)o->locked;
	s->rolls = o->rolls;
	s->prog_a = (int8_t)e->gprog_a;
	s->prog_b = (int8_t)e->gprog_b;
	for (int k = 0; k < LL_PAT_MAX; k++)
		s->pat[k] = e->pat[k];
	s->pat_pos = e->pat_pos;
}
/* a scene's harmony, motion and loop take over (k: which, -1 the faders') */
static void unsnap(ll_engine *e, const ll_scene *s, int k)
{
	ll_out *o = &e->out;
	if (s->harmony >= 0 && e->cfg.harbor_modes) {
		o->latched = s->harmony;
		apply_harmony(e);
		if (e->gact && s->prog_a >= 0 && s->prog_a < LL_NPROG) {
			e->gprog_a = s->prog_a;
			e->gprog_b = s->prog_b >= 0 && s->prog_b < LL_NPROG ? s->prog_b : s->prog_a;
		}
	} else {
		apply_harmony(e);
	}
	o->key = s->key;
	o->family = s->family < LL_NFAM ? s->family : 0;
	o->scale = s->mode % 7;
	if (e->gact)
		gchord_move(e, 1);
	o->latched = s->harbor;
	e->latch_left = e->cfg.latch_s;
	e->away = 0;
	e->src_type = s->src < LL_NSRC ? s->src : 0;
	e->cfg.shape = s->shape < LL_NSHAPE ? s->shape : 0;
	e->cfg.gapgen = s->gap < LL_NGAP ? s->gap : 0;
	if (s->spread >= 0)
		ll_spread_set(e, s->spread, s->thr);
	else
		e->cfg.spread_threshold = s->thr;
	o->pat_len = s->pat_len ? s->pat_len : 8;
	o->held = s->held;
	o->locked = s->locked;
	for (int j = 0; j < LL_PAT_MAX; j++)
		e->pat[j] = s->pat[j];
	e->pat_pos = s->pat_pos;
	e->gap_ball = 0.0f;
	ll_event ev;
	ev_clear(&ev);
	ev.type = LL_EV_SCENE;
	ev.note = (int16_t)k;
	ev.degree = (int16_t)s->harbor;
	ev.value = (float)s->rolls;
	at_time(e, &ev, 0.0f, 0.0f);
	q_push(e, &ev);
}
/* a morph from what sounds now to scene `to` (-1: the faders) */
static void scene_start(ll_engine *e, int to)
{
	if (e->m_to == -2 && e->at < 0)
		snap(e, &e->home);                           /* leaving the faders: their state */
	e->m_from = e->m_to == -2 ? e->at : -3;          /* -3: from part way through a morph */
	snap(e, &e->orig);
	for (int i = 0; i < LL_NV; i++) {
		e->from[i] = e->raw[i];
		e->hand_ref[i] = e->hand[i];
	}
	e->ts_from = e->out.time_scale;
	e->ts_to = to >= 0 ? e->scene[to].ts : e->home.valid ? e->home.ts : e->out.time_scale;
	e->mdur = clampf(6.0f / fsqrt(e->out.time_scale), 1.5f, 24.0f);   /* 6 s at x1 */
	e->mu = 0.0f;
	e->m_dir = 1;
	e->m_to = to;
	e->m_switched = 0;
	e->took = 0;
}
void ll_scene_save(ll_engine *e, int k)
{
	if (k < 0 || k >= LL_NSCENE)
		return;
	snap(e, &e->scene[k]);
	e->out.scenes |= (uint8_t)(1u << k);
}
void ll_scene_clear(ll_engine *e, int k)
{
	if (k < 0 || k >= LL_NSCENE)
		return;
	e->scene[k].valid = 0;
	e->out.scenes &= (uint8_t)~(1u << k);
}
const ll_scene *ll_scene_get(const ll_engine *e, int k)
{
	return k >= 0 && k < LL_NSCENE ? &e->scene[k] : 0;
}
void ll_scene_put(ll_engine *e, int k, const ll_scene *s)
{
	if (k < 0 || k >= LL_NSCENE || !s)
		return;
	e->scene[k] = *s;
	e->scene[k].valid = 1;
	e->out.scenes |= (uint8_t)(1u << k);
}
void ll_scene_go(ll_engine *e, int k)
{
	if (k < 0 || k >= LL_NSCENE || !e->scene[k].valid)
		return;
	if (e->m_to == k) {
		if (e->m_from >= -1)
			e->m_dir = -e->m_dir;                    /* going there: turn back (or on again) */
		else
			scene_start(e, -1);                      /* (from part way: back to the faders) */
		return;
	}
	if (e->m_to == -2 && e->at == k) {
		scene_start(e, -1);                          /* at it: back to the faders */
		return;
	}
	scene_start(e, k);
}
void ll_scene_home(ll_engine *e)
{
	if (e->m_to != -1 && (e->at >= 0 || e->m_to != -2))
		scene_start(e, -1);
}
/* scenes hold the harmony: no hits while one sounds untouched or a morph runs */
static int scene_hold(const ll_engine *e) { return e->m_to != -2 || (e->at >= 0 && !e->took); }
static void scene_tick(ll_engine *e, float dt)
{
	ll_out *o = &e->out;
	if (e->m_to == -2 && e->at < 0) {
		for (int i = 0; i < LL_NV; i++)
			e->raw[i] = e->hand[i];                  /* the faders' own */
	} else {
		for (int i = 0; i < LL_NV; i++) {            /* a fader moved by hand: the hand's again */
			const float d = e->hand[i] - e->hand_ref[i];
			if (d > 0.04f || d < -0.04f)
				e->took |= (uint8_t)(1u << i);
		}
		if (e->m_to != -2) {
			e->mu += (float)e->m_dir * dt / e->mdur;
			if (e->m_dir > 0 && e->mu >= 0.5f && !e->m_switched) {
				unsnap(e, e->m_to >= 0 ? &e->scene[e->m_to] : &e->home, e->m_to);
				e->m_switched = 1;
			} else if (e->m_dir < 0 && e->mu < 0.5f && e->m_switched) {
				unsnap(e, &e->orig, e->m_from);
				e->m_switched = 0;
			}
			const float s = smoothstep(e->mu);
			for (int i = 0; i < LL_NV; i++) {
				const float tg = e->m_to >= 0 ? e->scene[e->m_to].x[i] : e->hand[i];
				if (!((e->took >> i) & 1u))
					e->raw[i] = e->from[i] + (tg - e->from[i]) * s;
			}
			if (e->ts_from > 0.0f && e->ts_to > 0.0f)
				o->time_scale = clampf(e->ts_from * fexp2(s * (flog2(e->ts_to) - flog2(e->ts_from))),
					0.125f, 8.0f);
			if (e->mu >= 1.0f) {
				e->mu = 1.0f;
				e->at = e->m_to;
				e->m_to = -2;
				if (e->at < 0)
					e->took = 0;
			} else if (e->mu <= 0.0f) {
				e->mu = 0.0f;
				e->at = e->m_from;
				e->m_to = -2;
				for (int i = 0; i < LL_NV; i++)
					e->hand_ref[i] = e->hand[i];
			}
		} else if (e->at >= 0) {
			for (int i = 0; i < LL_NV; i++)
				if (!((e->took >> i) & 1u))
					e->raw[i] = e->scene[e->at].x[i];
		}
		/* the taken faders glide to the hand at the morph's pace */
		int all = 1;
		const float stp = dt / (e->mdur > 0.0f ? e->mdur : 6.0f);
		for (int i = 0; i < LL_NV; i++) {
			if ((e->took >> i) & 1u) {
				const float d = e->hand[i] - e->raw[i];
				e->raw[i] += d > stp ? stp : d < -stp ? -stp : d;
				if (d > 0.002f || d < -0.002f)
					all = 0;
			} else {
				all = 0;
			}
		}
		if (all && e->m_to == -2) {                  /* every fader back with the hand */
			e->at = -1;
			e->took = 0;
		}
	}
	for (int i = 0; i < LL_NV; i++)
		o->sound_x[i] = e->raw[i];
	o->scene_at = e->at;
	o->scene_to = e->m_to;
	o->morph = e->mu;
	o->morph_dir = e->m_dir;
	o->morph_s = e->mdur;
	o->took = e->took;
}

/* ============================================================================================
 * the tick
 * ========================================================================================== */
static void blend(const float x[LL_NV], float out[LL_NP], float wts[16])
{
	for (int k = 0; k < LL_NP; k++)
		out[k] = 0.0f;
	for (int c = 0; c < 16; c++) {
		float wt = 1.0f;
		for (int i = 0; i < LL_NV; i++)
			wt *= ((c >> (3 - i)) & 1) ? x[i] : 1.0f - x[i];
		wts[c] = wt;
		if (wt == 0.0f)                              /* exact at the corners, and cheaper */
			continue;
		for (int k = 0; k < LL_NP; k++)
			out[k] += wt * LL_HARBOR[c][k];
	}
}

int ll_tick(ll_engine *e, ll_event *evs, int max)
{
	const ll_config *c = &e->cfg;
	ll_out *o = &e->out;
	const float dt = 1.0f / c->tick_hz;
	scene_tick(e, dt);
	/* v7: tide at its slowest keeps the pace of a quarter (the notes, the chords, the
	 * envelopes as at /4) */
	/* v8: and dripping's dub (its slowest felt as /4, not a crawl) */
	const float ts = c->time_shapes && (o->harmony == 10 || o->harmony == 5) && o->time_scale < 0.25f ? 0.25f :
		o->time_scale;

	/* 0. time: log2 of the time scale, -3 (slowest) .. 3; with time_shapes, slower times thin
	 *    the arp to every 2nd, 4th or 8th step and faster ones loop it, mutating less the
	 *    faster (and the calmer) it goes; a hold loops it exactly */
	{
		o->tpos = flog2(clampf(ts, 0.125f, 8.0f));
		const float slow = c->time_shapes ? clampf(-o->tpos * (1.0f / 3.0f), 0.0f, 1.0f) : 0.0f;
		const float fast = c->time_shapes ? clampf(o->tpos * (1.0f / 3.0f), 0.0f, 1.0f) : 0.0f;
		o->every = slow < 0.3f ? 1 : slow < 0.6f ? 2 : slow < 0.9f ? 4 : 8;
		o->mutate = fast > 0.01f ? 1.0f - fast * (0.9f - 0.5f * o->wg) : 1.0f;
		/* v6: full bloom keeps time as Glag's city pop crosses to its noir: the band plays on
		 * (no thinning), the tempo eases down to 0.78 of itself at the slowest (Glag's shifts
		 * 0.72-0.86) and up to 1.18 at the fastest, gliding; past a half of the rocker's
		 * way it crosses: slower, to the noir (the relative minor, its minor progressions,
		 * the horns, upright and brushes); faster, to a brighter world (Lydian, the brighter
		 * progressions, the melody higher, hooked) */
		const int fb = c->time_shapes && o->harmony == 15;
		int w = o->world;
		if (!fb)
			w = 0;
		else if (w != 1 && o->tpos <= -1.5f)
			w = 1;
		else if (w == 1 && o->tpos > -0.5f)
			w = 0;
		else if (w != 2 && o->tpos >= 1.5f)
			w = 2;
		else if (w == 2 && o->tpos < 0.5f)
			w = 0;
		/* v7: the crossing waits for a bar's line; into the noir as Glag's shift goes: the
		 * tempo halfway there at once (0.70 of the song's, the eighths near 70 bpm), the
		 * rest gliding */
		/* v9: full bloom glues its worlds together over three bars (thinning, a wash, a
		 * fill), the tempo gliding across them; a change of mind on the way calls it off */
		int go = w != o->world && !fb;
		/* v10: embers, dripping, fog and submerged glue their changes of pace the same way:
		 * the arp's and groove's every-nth step held for three bars (thinning, a wash, a fill)
		 * before the new one comes in */
		const int gl = c->time_shapes && (o->harmony == 1 || o->harmony == 3 || o->harmony == 5 ||
			o->harmony == 9 || o->harmony == 13 || o->harmony == 14);   /* (v11: Geiger, the sequencer) */
		if (!fb && !gl) {
			o->wglue = 0;
			e->ev_held = 0;
		}
		if (gl) {
			const int want = o->every;
			if (e->ev_held == 0 || e->ev_harm != o->harmony) {
				e->ev_held = want;
				e->ev_harm = o->harmony;
				o->wglue = 0;
			}
			if (want == e->ev_held)
				o->wglue = 0;
			else {
				const uint32_t bl = 8u * (uint32_t)(e->ev_held < 2 ? e->ev_held : 2);
				if (e->step_n % bl == 0u && e->step_n != e->glue_seen) {
					e->glue_seen = e->step_n;
					if (o->wglue == 0 || o->wglue_to != 10 + want) {
						o->wglue = 3;
						o->wglue_to = 10 + want;
					} else if (--o->wglue == 0)
						e->ev_held = want;
				}
			}
			o->every = e->ev_held;
		}
		if (fb) {
			const uint32_t bl = (uint32_t)hbar(o, 15);
			const int line = e->step_n % bl == 0u && e->step_n != e->glue_seen;
			if (w == o->world || (o->wglue > 0 && w != o->wglue_to))
				o->wglue = 0;
			else if (line) {
				e->glue_seen = e->step_n;
				if (o->wglue == 0) {
					o->wglue = 3;
					o->wglue_to = w;
				} else if (--o->wglue == 0)
					go = 1;
			}
		}
		if (go) {
			const int into = w == 1;
			o->world = w;
			if (fb && !o->locked)
				e->harm_due = 1;
			if (fb)
				o->tf = 0.5f * (o->tf + (into ? 0.70f : fexp2(o->tpos * (o->tpos < 0.0f ? 0.12f : 0.08f))));
		}
		if (fb)
			o->every = 1;
		/* v8: full bloom's dusk: from /2 toward the noir's crossing the band thins and the
		 * chords borrow from Aeolian, so the crossing is a step, not a cliff */
		{
			const float dk = fb && o->world == 0 ? smoothstep((-o->tpos - 0.6f) * (1.0f / 0.9f)) : 0.0f;
			o->dusk += (dk - o->dusk) * dt * 0.5f;
		}
		/* v8: Geiger's tiers: each half-octave of time past x1 its own groove and pattern,
		 * taken up on the next bar's line (arp_grid) */
		if (c->time_shapes && o->harmony == 3 && o->tpos > 0.0f) {
			int t = (int)(2.0f * o->tpos + 0.5f);
			e->g_tier = t > 6 ? 6 : t;
		} else
			e->g_tier = 0;
		o->tier_next = e->g_tier;
		if (o->harmony != 3)
			o->tier = 0;
		float tft = fb && o->world == 1 ? 0.70f :
			fb ? fexp2(o->tpos * (o->tpos < 0.0f ? 0.12f : 0.08f)) : 1.0f;
		if (fb && o->wglue > 0) {                      /* (v9: across the glue, toward the next) */
			const float to = o->wglue_to == 1 ? 0.70f : fexp2(o->tpos * (o->tpos < 0.0f ? 0.12f : 0.08f));
			tft += (to - tft) * (float)(4 - o->wglue) * 0.25f;
		}
		o->tf += (tft - o->tf) * dt * (1.0f / 6.0f);
	}

	/* 1. faders: smooth; snap the ends to the rails and stretch the middle over 0..1; a
	 *    little made jitter in the middle (none at the rails); memory; wildness */
	float wsum = 0.0f, xe[LL_NV], xclean[LL_NV];
	for (int i = 0; i < LL_NV; i++) {
		e->sm[i] += c->smooth * (e->raw[i] - e->sm[i]);
		const float y = e->sm[i];
		float x = y <= c->snap ? 0.0f : y >= 1.0f - c->snap ? 1.0f :
			(y - c->snap) / (1.0f - 2.0f * c->snap);
		xclean[i] = x;
		if (x > 0.0f && x < 1.0f && c->jitter > 0.0f) {
			/* AR(1) noise, std ~0.13 of its input; 7.55 makes cfg.jitter its std */
			e->jn[i] += 0.1f * (rbip(&e->rng_jit) - e->jn[i]);
			x = clampf(x + c->jitter * 7.55f * wild(x) * e->jn[i], 0.0f, 1.0f);
		}
		o->x[i] = x;
		if (o->mem[i] < 0.0f)
			o->mem[i] = x;
		o->mem[i] += (x - o->mem[i]) * dt / c->mem_tau;
		o->w[i] = wild(x);
		wsum += o->w[i];
	}
	o->wg = wsum * 0.25f;
	/* the blend's coordinates, pulled toward each fader's memory by its wildness: the same
	 * position sounds different by how you got there, and exactly the same at the rails */
	for (int i = 0; i < LL_NV; i++)
		xe[i] = clampf(o->x[i] + o->w[i] * c->mem_amount * (o->mem[i] - o->x[i]), 0.0f, 1.0f);
	o->lambda = LL_LAMBDA_LO + LL_LAMBDA_SPAN *
		(c->lambda_mode == LL_LAMBDA_MONO ? o->x[1] : o->w[1]);

	/* 2. the four modulators, each nudged by the other three (and by its own voice's note
	 *    source, slewed) in rate and depth, all of it scaled by global wildness */
	float prev[LL_NV], nsum = 0.0f;
	for (int i = 0; i < LL_NV; i++) {
		prev[i] = o->lfo[i];
		const int s = c->source_shared ? LL_NV : i;
		o->smooth_src[i] += 0.02f * (e->last_v[s] - o->smooth_src[i]);
	}
	for (int i = 0; i < LL_NV; i++) {
		float nr = 0.0f, nd = 0.0f;
		for (int j = 0; j < LL_NV; j++) {
			nr += CR[i][j] * prev[j];
			nd += CD[i][j] * prev[j];
		}
		nsum += nr < 0.0f ? -nr : nr;
		nr += LL_SRC_COUPLING * (2.0f * o->smooth_src[i] - 1.0f);
		const float base = LFO_RATE[i] * (0.5f + xe[i]) * ts;
		float r = base * (1.0f + c->coupling * o->wg * nr) * (1.0f + LL_KICK_BOOST * e->kick[i]);
		if (r < 0.1f * base)
			r = 0.1f * base;
		if (e->frozen[i])
			r = 0.0f;
		const float d = clampf((0.5f + 0.5f * xe[i]) * (1.0f + c->depth_coupling * o->wg * nd),
			0.0f, 1.0f);
		e->ph[i] += r * dt;
		if (e->ph[i] >= 1.0f)
			e->ph[i] -= 1.0f;
		e->kick[i] *= 1.0f - dt * (1.0f / LL_KICK_TAU);
		o->rate[i] = r;
		o->depth[i] = d;
		o->phase[i] = e->ph[i];
		const float sn = ll_sin_turns(e->ph[i]);
		float out, q = 0.0f;
		switch (c->shape) {
		case LL_SHAPE_QUAD:
			out = d * sn;
			q = d * ll_sin_turns(e->ph[i] + 0.25f);
			break;
		case LL_SHAPE_CHEB2:
			out = d * (2.0f * sn * sn - 1.0f);
			break;
		case LL_SHAPE_CHEB3: {
			const float y = d * sn;
			out = y * (4.0f * y * y - 3.0f);
			break;
		}
		case LL_SHAPE_FOLD: {
			const float k = 1.0f + 4.0f * xe[i];
			out = d * ll_sin_turns(k * sn * 0.15915494f);
			break;
		}
		default:
			out = d * sn;
			break;
		}
		o->lfo[i] = out;
		o->lfo_q[i] = q;
	}
	o->coupling = clampf(o->wg * nsum * (1.0f / 7.8f), 0.0f, 1.0f);

	/* 3. live parameters: the harbor blend, the harbor's own motion (calm, uncoupled at the
	 *    corners), and the coupled-LFO chaos terms (exactly 0 at the corners) */
	blend(xe, o->base, o->wt);
	{
		/* the nearest harbor, held until another is clearly nearer */
		int best = 0;
		for (int h = 1; h < 16; h++)
			if (o->wt[h] > o->wt[best])
				best = h;
		if (o->harbor < 0 || o->wt[best] > o->wt[o->harbor] + 0.08f)
			o->harbor = best;
		/* the latch: a harbor hit keeps the harmony for latch_s and until another is hit, so
		 * the faders can lean toward other harbors' sounds without leaving its key. Leaving
		 * it and coming back is a new hit. Without latch_s, the nearest harbor sets it. */
		if (c->latch_s > 0.0f && !scene_hold(e)) {
			e->latch_left -= dt;
			if (e->latch_left < 0.0f)
				e->latch_left = 0.0f;
			if (o->latched >= 0 && o->wt[o->latched] < LL_LATCH_OFF)
				e->away = 1;
			if (o->latched < 0)
				latch(e, best);
			else if (e->latch_left <= 0.0f && o->wt[best] >= LL_LATCH_ON &&
				(best != o->latched || e->away))
				latch(e, best);
		} else if (c->latch_s <= 0.0f && c->harbor_modes && o->harbor != o->latched && !scene_hold(e)) {
			latch(e, o->harbor);
		}
		/* v14: how long the faders have been away from the visit's harbor */
		if (e->v_h >= 0 && o->wt[e->v_h] < LL_LATCH_OFF)
			e->away_t += dt;                         /* (back to 0 when it latches again) */
		/* phrases: how much the harbors here ask for them */
		float ph = 0.0f;
		if (c->phrasing)
			for (int h = 0; h < 16; h++)
				ph += o->wt[h] * LL_HARBOR_PHRASE[h];
		o->phrase = ph;
		if (ph <= 0.01f)
			e->ph_in = 0;
		o->in_phrase = e->ph_in;
		/* v5: how much the lead sings here; the arc (Glag's C, over four minutes of playing,
		 * the lead's modulator in it), from the singing harbor's floor */
		float mw = 0.0f;
		if (c->melody)
			for (int h = 0; h < 16; h++)
				mw += o->wt[h] * LL_HARBOR_MELODY[h];
		o->melody = mw;
		/* v14: the arc at the square root of the time; round again, the next deal */
		if (e->deal_due && !e->harm_due) {
			e->deal_due = 0;
			deal_home(e);
			e->out.adventure = 0.0f;
		}
		if (o->playing)
			e->m_arc_t += dt * fsqrt(ts);
		if (e->m_arc_t >= 240.0f) {
			e->m_arc_t -= 240.0f;
			arc_round(e);
		}
		o->arc_pos = e->m_arc_t * (1.0f / 240.0f);
		o->arc_loop = e->v_loop;
		o->arc_s = 240.0f / fsqrt(ts);
		const float at = e->m_arc_t;
		const float *AY = ARC_Y[e->d.arc < 3 ? e->d.arc : 0];
		int ak = 1;
		while (ak < 6 && at > ARC_X[ak])
			ak++;
		const float ax = smoothstep((at - ARC_X[ak - 1]) / (ARC_X[ak] - ARC_X[ak - 1]));
		const float y0 = ak == 1 && e->v_loop > 0 ? 0.45f : AY[ak - 1];   /* (v16: carried on) */
		const float ap = y0 + (AY[ak] - y0) * ax;
		const int mh = mel_harbor(o);
		const float fl = mh >= 0 ? MANNER[mh].floor * 0.01f : 0.2f;
		o->arc = fl + (1.0f - fl) * (0.8f * ap + 0.2f * (0.5f + 0.5f * o->lfo[1]));
		o->arc_p = ap;
		o->latch_left = e->latch_left;
		if (e->harm_due && !o->playing)
			apply_harmony(e);                        /* stopped: no step to wait for */
	}
	for (int k = 0; k < LL_NP; k++) {
		float m = 0.0f;
		for (int j = 0; j < LL_NV; j++)
			m += CH_MIX[k][j] * o->lfo[j];
		o->chaos[k] = o->wg * c->chaos * CH_SPAN[k] * m;
	}
	for (int k = 0; k < LL_NP; k++) {
		float v = o->base[k] + o->chaos[k];
		if (k == LP_MORPH)
			v += o->base[LP_SWEEP] * o->lfo[2];      /* tide, wind, off-world sweep */
		else if (k == LP_BODY)
			v += 0.15f * o->base[LP_BODY] * o->lfo[0];   /* the drone breathes */
		else if (k == LP_ARP_PROB)
			v += 0.1f * o->base[LP_ARP_PROB] * o->lfo[1];
		else if (k == LP_REVERB)
			v += 0.05f * o->lfo[3];
		o->p[k] = clampf(v, P_MIN[k], P_MAX[k]);
	}

	/* 4. the chord drifts: I, IV, V or vi of the key, a move every chord_s or so. With
	 *    harbor_modes the harbor's progression instead, each move on a bar (see arp()) */
	e->chord_left -= dt * ts;
	if (c->harbor_modes) {
		if (e->chord_left <= 0.0f && !e->gact)
			e->chord_due = 1;
	} else if (e->chord_left <= 0.0f) {
		static const int MOVE[4] = {0, 3, 4, 5};
		static const float WT[4] = {2.0f, 2.0f, 3.0f, 1.0f};
		float sum = 0.0f;
		for (int k = 0; k < 4; k++)
			sum += MOVE[k] == e->chord ? 0.0f : WT[k];
		float r = runi(&e->rng_main) * sum;
		int pick = e->chord;
		for (int k = 0; k < 4; k++) {
			if (MOVE[k] == e->chord)
				continue;
			r -= WT[k];
			pick = MOVE[k];
			if (r < 0.0f)
				break;
		}
		e->chord = pick;
		e->chord_left = c->chord_s * (0.7f + 0.6f * runi(&e->rng_main));
		o->chord_count++;
		ll_event ev;
		ev_clear(&ev);
		ev.type = LL_EV_CHORD;
		ev.value = (float)o->chord_count;
		ev.degree = (int16_t)pick;
		ev.note = (int16_t)midi_of(e, pick);
		at_time(e, &ev, 0.0f, 0.0f);
		q_push(e, &ev);
	}
	o->chord = e->chord;

	/* 5. the zeta source walks along the critical line from where the Notes fader puts it.
	 *    The jitter-free position: F2 x 190 would turn 0.1 % of jitter into a wobble of 0.2
	 *    in t, enough to flicker across a zero. */
	e->zeta_walk += c->zeta_speed * ts * dt;
	if (e->zeta_walk >= LL_ZETA_TMAX)
		e->zeta_walk -= LL_ZETA_TMAX;
	float zt = xclean[1] * (LL_ZETA_TMAX - 10.0f) + e->zeta_walk;
	if (zt >= LL_ZETA_TMAX)
		zt -= LL_ZETA_TMAX;
	o->zeta_t = zt;
	{
		float re, im;
		zeta_at(zt, &re, &im);
		o->zeta_mag = fsqrt(re * re + im * im);
	}

	/* 6. the arp */
	int up = 0;
	for (int i = 0; i < LL_NV; i++)
		up += o->x[i] > c->spread_threshold;
	o->up = up;
	/* the meter here (v5: no ritardando: the grid keeps its tempo) */
	o->bar_len = c->harbor_modes && o->harmony >= 0 ? hbar(o, o->harmony) : 8;
	o->rit = 1.0f;
	o->bar_pos = (float)(e->step_n % (uint32_t)o->bar_len) / (float)o->bar_len;
	const float g0 = (o->bar_len == 8 && o->harmony == 15 ? 2.0f : 1.0f) /
		(o->p[LP_ARP_RATE] * o->rit * o->tf);
	if (!c->grid_lock)
		o->mel_part = -1;                            /* (the melody writes on the grid only) */
	if (c->grid_lock)
		grid_arp(e, dt, g0);
	else if (c->gapgen == LL_GAP_CROSS) {
		/* two oscillators near the arp rate, pulled by the Notes and Brightness modulators;
		 * where they cross, a note (in open water; the grid below at the rails) */
		e->cross_a += o->p[LP_ARP_RATE] * (0.61f + 0.3f * o->lfo[1]) * dt;
		e->cross_b += o->p[LP_ARP_RATE] * (0.47f + 0.3f * o->lfo[2]) * dt;
		if (e->cross_a >= 1.0f)
			e->cross_a -= 1.0f;
		if (e->cross_b >= 1.0f)
			e->cross_b -= 1.0f;
		const float dl = ll_sin_turns(e->cross_a) - ll_sin_turns(e->cross_b);
		if ((dl > 0.0f) != (e->cross_prev > 0.0f) && runi(&e->rng_main) < o->wg) {
			const float f = clampf(e->cross_prev / (e->cross_prev - dl), 0.0f, 1.0f);
			arp(e, f, g0, g0);
		}
		e->cross_prev = dl;
	}
	if (!c->grid_lock)
		e->countdown -= dt;
	while (!c->grid_lock && e->countdown <= 0.0f) {
		/* where in this tick it fell; 1.0 (exactly on the next tick's start) is moved there */
		const float frac = clampf(1.0f + e->countdown / dt, 0.0f, 1.0f);
		const float gap = next_gap(e, g0);
		e->countdown += gap;
		if (c->gapgen != LL_GAP_CROSS || runi(&e->rng_main) >= o->wg)
			arp(e, frac, g0, gap);
	}

	/* 7. crackle: a Poisson process at the harbor's density, wildness or not */
	if (o->playing && runi(&e->rng_crk) < c->crackle_hz * o->p[LP_CRACKLE] * dt *
		(c->time_shapes ? ts : 1.0f)) {                /* (time_shapes: slower, sparser) */
		ll_event ev;
		ev_clear(&ev);
		ev.type = LL_EV_CRACKLE;
		ev.voice = 3;
		ev.vel = 0.3f + 0.7f * runi(&e->rng_crk);
		ev.length = 0.002f + 0.02f * runi(&e->rng_crk);
		at_time(e, &ev, runi(&e->rng_crk), 0.0f);
		q_push(e, &ev);
	}

	/* 8. drone chop, lights */
	e->chop_left -= dt;
	o->drone_mute = e->chop_left > 0.0f;
	const float c4 = o->coupling * 4.0f;
	for (int i = 0; i < LL_NV; i++) {
		e->flash[i] = e->flash[i] > dt ? e->flash[i] - dt : 0.0f;
		o->led_track[i] = e->flash[i] > 0.0f ? 255u :
			(uint8_t)(24.0f + 100.0f * (0.5f + 0.5f * ll_sin_turns(e->ph[i])));
		o->led_side[i] = (uint8_t)(255.0f * clampf(c4 - (float)i, 0.0f, 1.0f));
	}

	/* 9. hand over what is due */
	int n = 0;
	while (e->nq > 0 && e->q[0].tick <= e->tick && n < max) {
		evs[n++] = e->q[0];
		for (int i = 1; i < e->nq; i++)
			e->q[i - 1] = e->q[i];
		e->nq--;
	}
	e->tick++;
	return n;
}

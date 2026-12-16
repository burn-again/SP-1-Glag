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
#define LL_SNAP           0.10f    /* bottom and top 10 % of travel snap to the rails         */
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
#ifndef LL_HARBOR_MODES
#define LL_HARBOR_MODES   0        /* 1: each harbor its own mode and progression            */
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

static const uint8_t MODES[7][7] = {
	{0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 9, 10}, {0, 1, 3, 5, 7, 8, 10}, {0, 2, 4, 6, 7, 9, 11},
	{0, 2, 4, 5, 7, 9, 10}, {0, 2, 3, 5, 7, 8, 10}, {0, 1, 3, 5, 6, 8, 10},
};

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
 * sixteenths (sequencer 112 BPM, full bloom 100) or swung eighths (fog and embers 60).
 * ========================================================================================== */
const float LL_HARBOR[16][LL_NP] = {
	/*         body  detune arp   rate   morph res   verb  crk   noise sweep decay swing chord */
	/* 0000 */ {0.12f, 1.0f, 0.00f, 1.00f, 0.05f, 0.05f, 0.25f, 0.06f, 0.06f, 0.00f, 1.00f, 0.00f, 60.0f},
	/* 0001 */ {0.25f, 2.0f, 0.15f, 2.00f, 0.15f, 0.15f, 0.80f, 0.45f, 0.05f, 0.00f, 2.00f, 0.30f, 8.0f},
	/* 0010 */ {0.04f, 1.0f, 0.00f, 0.50f, 0.50f, 0.60f, 0.35f, 0.00f, 0.75f, 0.35f, 1.00f, 0.00f, 40.0f},
	/* 0011 */ {0.00f, 1.0f, 0.25f, 8.00f, 0.75f, 0.40f, 0.75f, 0.85f, 0.00f, 0.10f, 0.15f, 0.00f, 16.0f},
	/* 0100 */ {0.00f, 1.0f, 0.30f, 3.00f, 0.35f, 0.20f, 0.10f, 0.00f, 0.00f, 0.00f, 0.30f, 0.00f, 30.0f},
	/* 0101 */ {0.00f, 1.0f, 0.35f, 2.00f, 0.40f, 0.35f, 0.55f, 0.05f, 0.00f, 0.05f, 0.25f, 0.10f, 8.0f},
	/* 0110 */ {0.00f, 1.0f, 0.55f, 5.00f, 0.95f, 0.55f, 0.35f, 0.00f, 0.00f, 0.05f, 0.35f, 0.00f, 12.0f},
	/* 0111 */ {0.00f, 1.0f, 0.45f, 3.00f, 0.60f, 0.30f, 0.95f, 0.05f, 0.08f, 0.20f, 2.00f, 0.00f, 20.0f},
	/* 1000 */ {0.95f, 6.0f, 0.00f, 1.00f, 0.05f, 0.30f, 0.40f, 0.00f, 0.03f, 0.05f, 4.00f, 0.00f, 24.0f},
	/* 1001 */ {0.45f, 3.0f, 0.35f, 2.00f, 0.25f, 0.20f, 0.80f, 0.15f, 0.08f, 0.10f, 3.00f, 0.32f, 8.0f},
	/* 1010 */ {0.80f, 4.0f, 0.00f, 1.00f, 0.50f, 0.45f, 0.50f, 0.00f, 0.10f, 0.50f, 3.00f, 0.00f, 20.0f},
	/* 1011 */ {0.75f, 7.0f, 0.00f, 1.00f, 0.80f, 0.40f, 0.95f, 0.05f, 0.05f, 0.30f, 4.00f, 0.00f, 16.0f},
	/* 1100 */ {0.60f, 3.0f, 0.45f, 2.67f, 0.35f, 0.25f, 0.55f, 0.00f, 0.00f, 0.05f, 1.50f, 0.08f, 6.0f},
	/* 1101 */ {0.70f, 4.0f, 0.30f, 2.00f, 0.05f, 0.50f, 0.80f, 0.10f, 0.10f, 0.15f, 2.00f, 0.15f, 12.0f},
	/* 1110 */ {0.45f, 2.0f, 0.85f, 7.47f, 0.70f, 0.35f, 0.15f, 0.00f, 0.00f, 0.00f, 0.45f, 0.05f, 2.14f},
	/* 1111 */ {0.75f, 3.0f, 0.55f, 6.67f, 0.50f, 0.30f, 0.60f, 0.00f, 0.00f, 0.05f, 1.20f, 0.10f, 2.4f},
};
/* With harbor_modes: each harbor's mode and progression (degrees of its mode). After Glag's
 * pieces: fog is Bohren's i, bVI, iv, v; embers the noir i, iv, i, v; sequencer city pop's
 * royal road (IV, V, iii, vi); full bloom its fall (IV, iii, vi, ii, V, I); bells over pad a
 * ballad (I, iii, IV, ii, V); off-world Vangelis's Lydian I and II; monolith Phrygian doom. */
const uint8_t LL_HARBOR_MODE[16] = {
	/* 0000 Dorian   0001 Aeolian  0010 Lydian   0011 Phrygian */ 1, 5, 3, 2,
	/* 0100 Ionian   0101 Dorian   0110 Lydian   0111 Mixolyd. */ 0, 1, 3, 4,
	/* 1000 Phrygian 1001 Aeolian  1010 Dorian   1011 Lydian   */ 2, 5, 1, 3,
	/* 1100 Ionian   1101 Aeolian  1110 Ionian   1111 Ionian   */ 0, 5, 0, 0,
};
const int8_t LL_HARBOR_PROG[16][8] = {
	{0, -1}, {0, 3, 0, 4, -1}, {0, 1, -1}, {0, 1, -1},
	{0, 3, -1}, {0, 3, -1}, {0, 4, 1, 0, -1}, {0, 6, 3, 0, -1},
	{0, 1, 0, 6, -1}, {0, 5, 3, 4, -1}, {0, 3, -1}, {0, 1, -1},
	{0, 2, 3, 1, 4, -1}, {0, 5, 6, 0, -1}, {3, 4, 2, 5, -1}, {3, 2, 5, 1, 4, 0, -1},
};
const char *const LL_HARBOR_NAME[16] = {
	"room tone", "embers", "wind", "Geiger", "raindrops", "dripping", "glass", "aurora",
	"monolith", "fog", "tide", "off-world", "bells over pad", "submerged", "sequencer",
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
	c->key = LL_KEY;
	c->harbor_modes = LL_HARBOR_MODES;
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
	e->chord_due = e->cfg.harbor_modes;          /* the first bar starts the harbor's progression */
}

void ll_faders(ll_engine *e, const float raw[LL_NV])
{
	for (int i = 0; i < LL_NV; i++)
		e->raw[i] = clampf(raw[i], 0.0f, 1.0f);
	if (!e->have_faders) {
		for (int i = 0; i < LL_NV; i++) {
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
	float ts = e->out.time_scale * (dir > 0 ? 1.41421356f : 0.70710678f);
	e->out.time_scale = clampf(ts, 0.125f, 8.0f);
}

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
static int midi_of(const ll_engine *e, int d)
{
	int oct = d >= 0 ? d / 7 : -((-d + 6) / 7);
	int idx = d - 7 * oct;
	return e->cfg.key + 12 * oct + MODES[e->out.scale % 7][idx];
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
		gap = g0 * (0.35f + 1.3f * e->gx);
		break;
	}
	case LL_GAP_ZETA: {
		/* consecutive zero spacing over the local mean spacing (8 either side): mean 1 */
		int z = e->zero_i;
		const float local = (ll_zeta_zeros[z + 4] - ll_zeta_zeros[z - 4]) * 0.125f;
		gap = g0 * (ll_zeta_zeros[z + 1] - ll_zeta_zeros[z]) / local;
		e->zero_i = z + 1 >= LL_ZETA_NZEROS - 5 ? 4 : z + 1;
		break;
	}
	case LL_GAP_BALL:
		/* each gap 0.8 of the last; a kick starts it again, and so does reaching the floor
		 * (the brief resets it only on a button; without a floor it would buzz forever) */
		e->gap_ball = e->gap_ball <= 0.0f ? 2.0f * g0 : e->gap_ball * 0.8f;
		if (e->gap_ball < 0.12f * g0)
			e->gap_ball = 2.0f * g0;
		gap = e->gap_ball;
		break;
	default:                                         /* LL_GAP_CROSS: the grid, see arp() */
		break;
	}
	/* At the rails the gap snaps to the steady grid; the generator has it only in open water. */
	gap = g0 + e->out.wg * (gap - g0);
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
		if (rule == LL_SPREAD_ROBIN_ALL || o->x[i] > e->cfg.spread_threshold)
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

/* An arp tick at this tick's fraction frac. g0 is the grid's gap, gap the one just chosen. */
static void arp(ll_engine *e, float frac, float g0, float gap)
{
	ll_out *o = &e->out;
	const float w = o->wg;
	float pr = o->p[LP_ARP_PROB];
	if (e->src_type == LL_SRC_ZETA)                  /* near a zero the arp thins and vanishes */
		pr *= smoothstep((o->zeta_mag - e->cfg.zeta_floor) / (e->cfg.zeta_thin - e->cfg.zeta_floor));
	e->arp_n++;
	/* swing: every other grid tick late, by the harbor's swing and more in open water */
	float sw = (e->arp_n & 1u) ? clampf(e->cfg.swing * w + o->p[LP_SWING], 0.0f, 0.45f) * g0 : 0.0f;
	if (sw > 0.6f * gap)
		sw = 0.6f * gap;                             /* never past the next tick's note */
	if (o->playing) {
		/* with harbor_modes a chord move waits for the bar: eight steps */
		if (e->cfg.harbor_modes && e->chord_due && (e->step_n & 7u) == 0u) {
			const int8_t *pg = LL_HARBOR_PROG[o->harbor < 0 ? 0 : o->harbor];
			int len = 0;
			while (len < 8 && pg[len] >= 0)
				len++;
			int pick = pg[e->prog_i % len];
			if (len > 1 && runi(&e->rng_main) < o->wg)    /* open water: any of them */
				pick = pg[xs32(&e->rng_main) % (uint32_t)len];
			e->prog_i = (e->prog_i + 1) % len;
			e->chord_due = 0;
			e->chord_left = o->p[LP_CHORD];
			e->chord = pick;
			o->chord = pick;
			ll_event ce;
			ev_clear(&ce);
			ce.type = LL_EV_CHORD;
			ce.degree = (int16_t)pick;
			ce.note = (int16_t)midi_of(e, pick);
			at_time(e, &ce, frac, sw);
			q_push(e, &ce);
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
	}
	if (!o->playing || runi(&e->rng_main) >= pr)
		return;

	int vs[LL_NV];
	const int nv = spread(e, vs);
	const int unison = nv > 1;
	/* No immediate repeat once the Notes fader is off its rails; at the rails a note may
	 * repeat and hold (the logistic map's fixed point is one note, by design). */
	const int norepeat = o->w[1] > e->cfg.norepeat_w;

	/* when: swing on odd notes and late-only jitter, both by wildness; a unison staggered,
	 * the stagger shrinking to nothing as the faders reach the top */
	float delay = sw, stagger = 0.0f;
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
	const float len = o->p[LP_DECAY] * gap;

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
			d = nudge(d);
			flags |= LL_EVF_NUDGED;
		}
		ll_event ev;
		ev_clear(&ev);
		ev.type = LL_EV_NOTE;
		ev.voice = (uint8_t)v;
		ev.source = (uint8_t)e->src_type;
		ev.value = v1;
		ev.degree = (int16_t)d;
		ev.note = (int16_t)midi_of(e, d);
		ev.vel = clampf(0.6f + 0.25f * (1.0f - (float)g * (1.0f / 13.0f)) +
			0.15f * w * rbip(&e->rng_main), 0.05f, 1.0f);
		ev.length = len;
		ev.gap = gap;
		if (e->cfg.dyads && has2) {
			/* value 2 picks the interval; wildness opens the tenser ones */
			const int cap = 1 + (int)(w * 4.999f);
			int idx = (int)(v2 * (float)cap);
			idx = idx < 0 ? 0 : idx >= cap ? cap - 1 : idx;
			if (norepeat && !(flags & LL_EVF_FROZEN) && DYAD[idx] == e->last_interval && cap > 1)
				idx = idx > 0 ? idx - 1 : 1;
			ev.interval = (int16_t)DYAD[idx];
			ev.note2 = (int16_t)midi_of(e, d + DYAD[idx]);
			ev.flags |= LL_EVF_DYAD;
			e->last_interval = DYAD[idx];
		}
		ev.flags |= flags;
		const float t0 = delay + stagger * (float)k;
		at_time(e, &ev, frac, t0);
		q_push(e, &ev);

		float t = t0, sp = clampf(0.6f * gap / (float)(nrat + 1), 0.015f, 0.09f);
		ll_event r = ev;
		r.flags |= LL_EVF_RATCHET;
		for (int j = 0; j < nrat; j++) {
			t += sp;
			r.vel *= 0.82f;
			r.length = len < 1.5f * sp ? len : 1.5f * sp;
			at_time(e, &r, frac, t);
			q_push(e, &r);
			sp *= 0.72f;
		}
		e->voice_last[v] = ev.note;
		e->last_note = ev.note;
		e->last_voice = v;
		e->flash[v] = 0.06f;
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
	const float ts = o->time_scale;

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
		/* the nearest harbor, held until another is clearly nearer: with harbor_modes it sets
		 * the mode, and a new one starts its progression on the next bar */
		int best = 0;
		for (int h = 1; h < 16; h++)
			if (o->wt[h] > o->wt[best])
				best = h;
		if (o->harbor < 0 || o->wt[best] > o->wt[o->harbor] + 0.08f) {
			if (o->harbor >= 0 && o->harbor != best && c->harbor_modes) {
				e->prog_i = 0;
				e->chord_due = 1;
			}
			o->harbor = best;
		}
		o->scale = c->harbor_modes ? LL_HARBOR_MODE[o->harbor] : c->scale;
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
		if (e->chord_left <= 0.0f)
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
		ll_event ev;
		ev_clear(&ev);
		ev.type = LL_EV_CHORD;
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
	const float g0 = 1.0f / o->p[LP_ARP_RATE];
	if (c->gapgen == LL_GAP_CROSS) {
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
	e->countdown -= dt;
	while (e->countdown <= 0.0f) {
		/* where in this tick it fell; 1.0 (exactly on the next tick's start) is moved there */
		const float frac = clampf(1.0f + e->countdown / dt, 0.0f, 1.0f);
		const float gap = next_gap(e, g0);
		e->countdown += gap;
		if (c->gapgen != LL_GAP_CROSS || runi(&e->rng_main) >= o->wg)
			arp(e, frac, g0, gap);
	}

	/* 7. crackle: a Poisson process at the harbor's density, wildness or not */
	if (o->playing && runi(&e->rng_crk) < c->crackle_hz * o->p[LP_CRACKLE] * dt) {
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

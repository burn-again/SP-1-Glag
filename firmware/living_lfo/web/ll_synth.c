/* SPDX-License-Identifier: MIT
 * Living LFO: the browser page's sound, v2 (see ll_synth.h). 48 kHz, stereo, float, no libm.
 *
 *   drone (pad, sub) ----------------------+-- chorus --+
 *   arp: lead (voices 2-4), bass (voice 1) -+            |
 *   groove: bass line, Rhodes comping -----+-- delay ---+-- reverb --+-- wow, drive, lo-fi,
 *   drums (Glag's Lite Kit, a ride, brushes)+            |            |   a soft compressor,
 *   wind, crackle -------------------------+-- dry -----+------------+   out
 *
 * Once a millisecond: the engine's live parameters and the sound table's blend, smoothed; the
 * filters' coefficients; glides. The groove plays on the engine's grid (LL_EV_STEP); which
 * hits fall where is a hash of the step's number, so a seed plays the same every time.
 */
#include "ll_synth.h"
#include "ll_glag.h"

#ifdef LL_LEAN                /* (v22, lean: the synth's textures at 24 kHz, Glag's rate, straight into its mix) */
#define SR 24000.0f
#define SUB 24
#else
#define SR ((float)LS_SR)
#define SUB 48              /* control sub-block: 1 ms */
#endif
#ifdef LL_DEVICE
#define NSLOT 4             /* (device: Glag's voices play the notes; the slots never sound) */
#else
#define NSLOT 16            /* notes at once (v5: 28; each kind capped, see grab()) */
#endif
#define NCRK 16             /* crackles (v6: and the trap's rolls) */
#define PADT 5              /* drone chord tones: root, fifth, third, seventh, ninth */
#define PADV 5              /* detuned oscillators per tone (v5: 7) */

static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float absf(float x) { return x < 0.0f ? -x : x; }
static inline int roundi(float x) { return (int)(x < 0.0f ? x - 0.5f : x + 0.5f); }
static inline float sinv(float t) { return ll_sin_turns(t); }

/* 2^x, relative error about 2e-6 over a unit; for |x| <= 60 */
static float p2(float x)
{
	if (x < -60.0f)
		return 0.0f;
	if (x > 60.0f)
		x = 60.0f;
	int i = (int)x;
	if ((float)i > x)
		i--;
	const float f = x - (float)i;
	const float m = 1.0f + f * (0.69314718f + f * (0.24022651f + f * (0.05550411f +
		f * (0.00961813f + f * 0.00133336f))));
	union { float f; uint32_t u; } u;
	u.f = m;
	u.u += (uint32_t)i << 23;
	return u.f;
}

/* log2, to about 0.01 (the glue's decibels) */
static float lg2(float x)
{
	union { float f; uint32_t i; } u = {x};
	const float e = (float)(int)((u.i >> 23) & 255u) - 128.0f;
	u.i = (u.i & 0x007FFFFFu) | 0x3F800000u;
	const float m = u.f;
	return e + (-0.34484843f * m + 2.02466578f) * m - 0.67487759f;
}
static float mtof(float n) { return 440.0f * p2((n - 69.0f) * (1.0f / 12.0f)); }

/* an exponential decay per sample reaching 1/e after tau seconds */
static float decay(float tau) { return 1.0f - 1.0f / (clampf(tau, 0.0005f, 30.0f) * SR); }

static uint32_t rng = 0x1234567u, hseed, hseed0;
static inline float noise(void)
{
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return (float)(int32_t)rng * (1.0f / 2147483648.0f);
}

/* 0..1 from a step's number and a lane: the same for the same seed, every time */
static float h01(uint32_t a, uint32_t b)
{
	uint32_t x = a * 0x9E3779B1u ^ (b + 1u) * 0x85EBCA77u ^ hseed;
	x ^= x >> 15;
	x *= 0x2C1B3C6Du;
	x ^= x >> 12;
	x *= 0x297A2D39u;
	x ^= x >> 15;
	return (float)(x >> 8) * (1.0f / 16777216.0f);
}

/* a saw with its step smoothed (polyBLEP); ph in [0, 1), dt the phase step */
static inline float saw(float ph, float dt)
{
	float v = 2.0f * ph - 1.0f;
	if (ph < dt) {
		const float t = ph / dt;
		v -= t + t - t * t - 1.0f;
	} else if (ph > 1.0f - dt) {
		const float t = (ph - 1.0f) / dt;
		v -= t * t + t + t + 1.0f;
	}
	return v;
}
/* a triangle in phase with the sine */
static inline float tri(float ph)
{
	float t = ph + 0.25f;
	if (t >= 1.0f)
		t -= 1.0f;
	return 1.0f - 4.0f * absf(t - 0.5f);
}
/* a square in phase with the sine: two saws half a cycle apart */
static inline float sqr(float ph, float dt, float sa)
{
	float h = ph + 0.5f;
	if (h >= 1.0f)
		h -= 1.0f;
	return saw(h, dt) - sa;
}
/* tanh's shape: slope 1 at 0, flat by |x| = 3 */
static inline float sat(float x)
{
	x = clampf(x, -3.0f, 3.0f);
	return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

/* ---- the state-variable filter (topology-preserving): low, band and high-pass at once ---- */
typedef struct { float a1, a2, a3, k; } svf_c;
typedef struct { float ic1, ic2; } svf_s;

static void svf_set(svf_c *c, float fc, float k)
{
	fc = clampf(fc, 20.0f, 16000.0f);
	const float t = fc * (0.5f / SR);                   /* pi fc / fs, in turns */
	const float g = sinv(t) / sinv(0.25f - t);
	c->k = k;
	c->a1 = 1.0f / (1.0f + g * (g + k));
	c->a2 = g * c->a1;
	c->a3 = g * c->a2;
}

/* one sample; the three outputs mixed (band-pass normalised to unity at its peak) */
static inline float svf_run(svf_s *s, const svf_c *c, float x, float glp, float gbp, float ghp)
{
	const float v3 = x - s->ic2;
	const float v1 = c->a1 * s->ic1 + c->a2 * v3;
	const float v2 = s->ic2 + c->a2 * s->ic1 + c->a3 * v3;
	s->ic1 = 2.0f * v1 - s->ic1;
	s->ic2 = 2.0f * v2 - s->ic2;
	return glp * v2 + gbp * c->k * v1 + ghp * (x - c->k * v1 - v2);
}

static void pan_gains(float pan, float *l, float *r)
{
	const float a = (clampf(pan, -1.0f, 1.0f) + 1.0f) * 0.125f;   /* 0..1/4 turn */
	*l = sinv(a + 0.25f);
	*r = sinv(a);
}

/* ============================================================================================
 * the sound table: row c is harbor c (F1<<3 | F2<<2 | F3<<1 | F4), as the engine's; a column
 * left out is 0. The engine's own columns (body, morph, reverb, decay...) stay the engine's.
 * ========================================================================================== */
const float LS_SOUND[16][S_N] = {
	/* 0000 room tone: a hum and the engine's hiss and crackle, on old tape; v6: a room that
	 * comes and goes, the crackles taking a Euclidean form in it (5 in 16), little hisses as
	 * time slows */
	[0] = {[S_PAD_SINE] = 0.7f, [S_PAD_TRI] = 0.3f, [S_PAD_SUB] = 0.7f, [S_PAD_TREM] = 0.1f,
	       [S_LD_SINE] = 1.0f, [S_LD_OCT] = -12.0f, [S_LD_ATT] = 0.35f, [S_LD_LVL] = 0.8f,
	       [S_BS_SINE] = 1.0f, [S_HUM_MEL] = 1.0f, [S_HAMMER] = 1.0f,   /* (v8) */
	       [S_DLY_MIX] = 0.45f, [S_DLY_STEPS] = 6.0f, [S_DLY_FB] = 0.6f, [S_DLY_TONE] = 0.3f,
	       [S_DLY_PP] = 0.8f, [S_VERB_SIZE] = 0.8f, [S_VERB_PRE] = 0.1f, [S_WOW] = 0.35f, [S_LOFI] = 0.35f,
	       [S_CUT] = -0.5f,
	       [S_CRK_VINYL] = 1.0f, [S_CRK_GRID] = 0.9f, [S_CRK_EUC] = 5.0f, [S_CRK_FORM] = 1.0f,
	       [S_LD_CHR] = 0.4f, [S_GLUE] = 0.15f},
	/* 0001 embers: Glag's doom jazz (Velvet Doom, Rain Window): a tenor sax singing in phrases,
	 * the Rhodes comping and answering it (v5), the double bass walking to each chord, Glag's
	 * brushes, a small room (v15: no vinyl; the sax an octave down, darker, each note shaped) */
	[1] = {[S_LD_LATE] = 1.0f, [S_PAD_SINE] = 0.5f, [S_PAD_TRI] = 0.5f, [S_PAD_SUB] = 0.15f, [S_PAD_EXT] = 0.6f,
	       [S_PAD_SWELL] = 1.2f, [S_PAD_TREM] = 0.2f, [S_PAD_CHORUS] = 0.25f,
	       [S_LD_SAX] = 1.0f, [S_LD_OCT] = -24.0f, [S_LD_ATT] = 0.02f,   /* (v15: an octave down, shaped) */
	       [S_LD_PLUCK] = 0.15f, [S_LD_VIB] = 4.0f, [S_LD_LVL] = 1.15f, [S_LD_SHAPE] = 1.0f,
	       [S_BS_UPRIGHT] = 1.0f, [S_BS_LVL] = 0.8f, [S_CP_LVL] = 0.32f,
	       [S_DR_LVL] = 0.55f, [S_PAT_BRUSH] = 1.0f,
	       [S_KICK_TUNE] = -2.0f, [S_KICK_LEN] = 0.35f, [S_SNR_TONE] = 0.2f, [S_HAT_LEN] = 0.3f,
	       [S_BRUSH] = 1.0f,
	       [S_DLY_MIX] = 0.18f, [S_DLY_STEPS] = 3.0f, [S_DLY_FB] = 0.35f, [S_DLY_TONE] = 0.3f,
	       [S_DLY_PP] = 0.5f, [S_VERB_SIZE] = 0.42f, [S_VERB_PRE] = 0.25f, [S_WOW] = 0.15f,
	       [S_LOFI] = 0.08f, [S_DRIVE] = 0.08f, [S_CRK_OFF] = 1.0f,   /* (v15: no vinyl) */
	       [S_LD_CHR] = 0.45f, [S_GLUE] = 0.3f},
	/* 0010 wind: the engine's wind, a glassy triangle, echoes across (v11: an octave down, in
	 * Lydian and Ionian) */
	[2] = {[S_PAD_SINE] = 0.15f, [S_PAD_TRI] = 0.55f, [S_PAD_SAW] = 0.3f, [S_PAD_EXT] = 0.3f, [S_PAD_OCT] = 0.0f,
	       [S_PAD_CHORUS] = 0.7f, [S_RAIN] = 1.0f, [S_TOP_LP] = 1.0f, [S_WIND_LP] = 0.25f,   /* (v16: asked: not a
	       * pure sine, the top low-passed, rain at x4 and faster) */
	       [S_LD_TRI] = 1.0f, [S_LD_OCT] = -24.0f, [S_LD_ATT] = 0.2f, [S_LD_LVL] = 0.6f,
	       [S_BS_SINE] = 1.0f,
	       [S_DLY_MIX] = 0.25f, [S_DLY_STEPS] = 5.0f, [S_DLY_FB] = 0.55f, [S_DLY_TONE] = 0.5f,
	       [S_DLY_PP] = 1.0f, [S_VERB_SIZE] = 0.8f, [S_VERB_PRE] = 0.2f, [S_WOW] = 0.1f,
	       [S_CUT] = -0.6f, [S_GUST] = 1.0f},   /* (v8: the swell on tangled cosines, the chords gliding) */
	/* 0011 Geiger: a glitch kit, glow and triangle blips, crushed; v6: no woodblock, cowbell or
	 * harmonica (the square lead), the crackles as hats in the kit's gaps */
	[3] = {[S_PAD_TRI] = 1.0f,
	       [S_LD_TRI] = 0.5f, [S_LD_SINE] = 0.5f, [S_LD_OCT] = -12.0f, [S_LD_ATT] = 0.002f,
	       [S_LD_PLUCK] = 0.6f, [S_LD_LVL] = 0.75f, [S_CRK_GRID] = 1.0f,
	       [S_BS_SINE] = 0.5f, [S_BS_SQR] = 0.5f, [S_BS_LVL] = 0.45f,
	       [S_DR_LVL] = 0.55f, [S_PAT_GLITCH] = 1.0f,
	       [S_KICK_TUNE] = 5.0f, [S_KICK_LEN] = 0.15f, [S_SNR_TONE] = 0.9f, [S_HAT_LEN] = 0.1f,
	       [S_CRUNCH] = 0.4f,
	       [S_DLY_MIX] = 0.25f, [S_DLY_STEPS] = 3.0f, [S_DLY_FB] = 0.45f, [S_DLY_TONE] = 0.7f,
	       [S_DLY_PP] = 1.0f, [S_VERB_SIZE] = 0.25f, [S_LOFI] = 0.55f, [S_DRIVE] = 0.2f,
	       [S_XOR] = 0.55f, [S_FUZZ] = 0.3f, [S_GLUE] = 0.3f, [S_GKIT] = 1.0f},
	/* 0100 umbrella (v15: the Nyman scrapped, asked for the Berlin School): a sequencer of saw
	 * sixteenths low through a resonant low-pass sweeping over sixteen bars (see berlin()), a
	 * string machine held under it on a wide chorus, a low root under each bar, a dark lead two
	 * octaves down singing long tones, a dotted echo and a big room, tape; no drums */
	[4] = {[S_LD_LATE] = 1.0f, [S_PAD_SAW] = 0.55f, [S_PAD_TRI] = 0.45f, [S_PAD_SUB] = 0.2f,
	       [S_PAD_EXT] = 0.3f, [S_PAD_SWELL] = 1.5f, [S_PAD_CHORUS] = 0.8f,
	       [S_LD_SAW] = 0.45f, [S_LD_SINE] = 0.35f, [S_LD_TRI] = 0.2f, [S_LD_OCT] = -24.0f,
	       [S_LD_ATT] = 0.08f, [S_LD_VIB] = 6.0f, [S_LD_LVL] = 0.8f, [S_LD_CHR] = 0.3f, [S_LD_TOP] = 67.0f,
	       [S_BS_SINE] = 0.6f, [S_BS_SAW] = 0.4f, [S_BS_LVL] = 0.4f,
	       [S_DLY_MIX] = 0.48f, [S_DLY_STEPS] = 3.0f, [S_DLY_FB] = 0.6f, [S_DLY_TONE] = 0.25f,   /* (v17: more echo, asked) */
	       [S_DLY_PP] = 1.0f, [S_VERB_SIZE] = 0.75f, [S_VERB_PRE] = 0.2f, [S_WOW] = 0.12f,
	       [S_CUT] = -0.3f, [S_CRK_OFF] = 1.0f, [S_GLUE] = 0.2f},
	/* 0101 dripping: dub; a one drop, a skank, a sub bass, long ping-pong */
	/* (v6: the bass heavier, a muted snare for the woodblock; v7: the snare heard, the bass
	 * thrown into the echo now and then, a deeper echo: dub) */
	[5] = {[S_PAD_SINE] = 0.5f, [S_PAD_TRI] = 0.5f,
	       [S_LD_FLUTE] = 0.6f, [S_LD_BREATH] = 0.4f, [S_LD_OCT] = -12.0f,   /* (v11: Glag's) */
	       [S_LD_PLUCK] = 0.15f, [S_LD_LVL] = 0.8f, [S_LD_CHR] = 0.45f, [S_LD_VIB] = 4.0f,
	       [S_BS_SINE] = 1.0f, [S_BS_LVL] = 1.0f, [S_FUZZ] = 0.22f, [S_CP_LVL] = 0.35f,   /* (v18: 0.12) */
	       [S_DR_LVL] = 0.55f, [S_PAT_DUB] = 1.0f, [S_SNR_MUTE] = 0.45f,
	       [S_KICK_TUNE] = -4.0f, [S_KICK_LEN] = 0.6f, [S_SNR_TONE] = 0.5f, [S_HAT_LEN] = 0.25f,
	       [S_CRUNCH] = 0.1f,
	       [S_DLY_MIX] = 0.6f, [S_DLY_STEPS] = 3.0f, [S_DLY_FB] = 0.68f, [S_DLY_TONE] = 0.3f,
	       [S_DLY_PP] = 1.0f, [S_VERB_SIZE] = 0.5f, [S_VERB_PRE] = 0.2f, [S_WOW] = 0.1f,
	       [S_CUT] = -0.3f, [S_DUB_THROW] = 1.0f,
	       [S_GLUE] = 0.3f},
	/* 0110 glass: v6, the glow in a Japanese scale (hirajoshi), a dotted echo, no drums, no
	 * bells; v7: vibes for the koto, sparser */
	/* (v8: Glag's vibes where Glag plays them, two octaves down, the filter low-passing (it
	 * was nearly all high-pass: the harsh bells), the 4th soft; the dotted echo darker, longer) */
	[6] = {[S_LD_VIBE] = 0.85f, [S_LD_SINE] = 0.15f, [S_LD_OCT] = -24.0f, [S_LD_ATT] = 0.003f,
	       [S_LD_PLUCK] = 0.08f, [S_LD_LVL] = 0.9f, [S_LD_CHR] = 0.25f,
	       [S_BS_SINE] = 0.6f, [S_BS_TRI] = 0.4f,
	       [S_DLY_MIX] = 0.6f, [S_DLY_STEPS] = 3.0f, [S_DLY_FB] = 0.58f, [S_DLY_TONE] = 0.35f,
	       [S_DLY_PP] = 0.85f, [S_VERB_SIZE] = 0.55f, [S_VERB_PRE] = 0.1f, [S_WOW] = 0.08f, [S_CUT] = -1.2f},
	/* 0111 aurora: sine ghosts swelling in, a long echo, a huge room (v7: the glow and a triangle
	 * together; the wind soft and low-passed) */
	[7] = {[S_PAD_SINE] = 1.0f, [S_PAD_CHORUS] = 0.5f,
	       [S_LD_SINE] = 0.55f, [S_LD_TRI] = 0.45f, [S_LD_OCT] = -36.0f, [S_LD_ATT] = 0.3f,
	       [S_LD_VIB] = 10.0f, [S_LD_LVL] = 0.7f, [S_LD_CHR] = 0.5f,   /* (v6: two octaves down) */
	       [S_BS_SINE] = 1.0f,
	       [S_DLY_MIX] = 0.5f, [S_DLY_STEPS] = 6.0f, [S_DLY_FB] = 0.62f, [S_DLY_TONE] = 0.4f,   /* (v15: 0.7 ran) */
	       [S_DLY_PP] = 1.0f, [S_VERB_SIZE] = 1.0f, [S_VERB_PRE] = 0.6f, [S_WIND_LP] = 1.0f,
	       [S_CRK_OFF] = 1.0f},   /* (v11: no crackle; the ribbon's answers, see step()) */
	/* 1000 monolith: a doom drone of saws and sub, a kick a bar or so, tape, driven */
	[8] = {[S_PAD_SAW] = 1.0f, [S_PAD_SUB] = 0.8f, [S_PAD_TREM] = 0.05f, [S_PAD_CHORUS] = 0.2f,
	       [S_LD_SAW] = 1.0f, [S_LD_OCT] = -24.0f, [S_LD_LVL] = 0.7f,
	       [S_BS_SINE] = 0.5f, [S_BS_SAW] = 0.5f, [S_BS_LVL] = 0.5f,
	       [S_DR_LVL] = 0.6f, [S_PAT_DOOM] = 0.6f,
	       [S_KICK_TUNE] = -6.0f, [S_KICK_LEN] = 1.0f, [S_SNR_TONE] = 0.1f, [S_HAT_LEN] = 0.5f,
	       [S_CRUNCH] = 0.2f,
	       [S_DLY_MIX] = 0.1f, [S_DLY_STEPS] = 8.0f, [S_DLY_FB] = 0.4f, [S_DLY_TONE] = 0.2f,
	       [S_VERB_SIZE] = 0.7f, [S_VERB_PRE] = 0.2f, [S_WOW] = 0.45f, [S_LOFI] = 0.1f,
	       [S_DRIVE] = 0.45f,
	       [S_RIDE_NOISE] = 1.0f, [S_FUZZ] = 0.45f, [S_GLUE] = 0.5f},
	/* 1001 fog: Glag's noir at its doom end (after Bohren): a kick a bar, the snare on 3, the
	 * sax low with a shimmer of vibes, the Rhodes answering, double bass, brushes, a minor
	 * ninth horn pad swelling on each chord, a long room */
	[9] = {[S_LD_LATE] = 1.0f, [S_PAD_TRI] = 0.45f, [S_PAD_SAW] = 0.35f, [S_PAD_SQR] = 0.2f, [S_PAD_SUB] = 0.2f,
	       [S_PAD_EXT] = 1.0f, [S_PAD_SWELL] = 1.5f, [S_PAD_TREM] = 0.15f, [S_PAD_CHORUS] = 0.35f,
	       [S_LD_SAX] = 0.8f, [S_LD_VIBE] = 0.2f, [S_LD_OCT] = -24.0f, [S_LD_CHR] = 0.5f,
	       [S_LD_ATT] = 0.012f, [S_LD_PLUCK] = 0.2f, [S_LD_VIB] = 3.0f, [S_LD_LVL] = 0.85f,
	       [S_BS_UPRIGHT] = 1.0f, [S_BS_LVL] = 0.8f, [S_CP_LVL] = 0.35f,
	       [S_DR_LVL] = 0.5f, [S_PAT_DOOM] = 1.0f, [S_PAT_BRUSH] = 0.3f,
	       [S_KICK_TUNE] = -3.0f, [S_KICK_LEN] = 0.5f, [S_SNR_TONE] = 0.15f, [S_HAT_LEN] = 0.5f,
	       [S_BRUSH] = 0.85f,
	       [S_DLY_MIX] = 0.18f, [S_DLY_STEPS] = 3.0f, [S_DLY_FB] = 0.35f, [S_DLY_TONE] = 0.3f,
	       [S_DLY_PP] = 0.7f, [S_VERB_SIZE] = 0.7f, [S_VERB_PRE] = 0.4f, [S_WOW] = 0.2f,
	       [S_LOFI] = 0.1f, [S_DRIVE] = 0.1f, [S_CUT] = -0.5f, [S_CRK_VINYL] = 1.0f,
	       [S_CRK_GRID] = 1.0f, [S_RIDE_OCT] = -2.0f, [S_RIDE_NOISE] = 0.8f, [S_GLUE] = 0.3f},   /* (v11: the ride two down, 80 % of its ring gone) */
	/* 1010 tide: a sweeping ensemble pad over a sub */
	/* (v16, asked: thicker across the board: a square under the saws, more of the chord's
	 * colours, wider, the cutoff higher; the lead a triangle with a saw in it) */
	/* (v20, asked: thick like off-world, its own character: the saws fuller over a stronger
	 * sub, slow swells, the cutoff down from 0.7 to 0.1 (v16's brightness read as thin), a held
	 * low bass under the chords, a bigger room and more echo, a touch of the exciter; the
	 * tangled filter waves and the saw chord underneath stay its own) */
	[10] = {[S_PAD_TRI] = 0.35f, [S_PAD_SAW] = 0.95f, [S_PAD_SQR] = 0.25f, [S_PAD_SUB] = 0.65f, [S_PAD_EXT] = 0.85f,
	        [S_PAD_SWELL] = 1.5f, [S_PAD_CHORUS] = 0.85f, [S_CUT] = 0.1f,
	        [S_LD_TRI] = 0.65f, [S_LD_SAW] = 0.35f, [S_LD_OCT] = -12.0f, [S_LD_LVL] = 0.7f, [S_LD_CHR] = 0.35f,
	        [S_BS_SINE] = 0.7f, [S_BS_TRI] = 0.3f, [S_BS_OCT] = -12.0f, [S_BS_LVL] = 0.34f, [S_PAT_DOOM] = 1.0f,
	        [S_DLY_MIX] = 0.26f, [S_DLY_STEPS] = 8.0f, [S_DLY_FB] = 0.5f, [S_DLY_TONE] = 0.4f,
	        [S_DLY_PP] = 1.0f, [S_VERB_SIZE] = 0.9f, [S_VERB_PRE] = 0.35f, [S_SWEEP_X] = 1.0f, [S_THICK] = 1.0f,
	        [S_CHEB] = 0.1f, [S_GLUE] = 0.2f},
	/* 1011 off-world: saw brass swelling on each chord, a tenor sax over it, wide chorus, a
	 * huge room */
	[11] = {[S_PAD_SAW] = 1.0f, [S_PAD_SUB] = 0.4f, [S_PAD_EXT] = 0.5f, [S_PAD_SWELL] = 2.5f,
	        [S_PAD_CHORUS] = 0.85f,
	        [S_LD_SINE] = 0.35f, [S_LD_SAW] = 0.3f, [S_LD_SAX] = 0.35f, [S_LD_OCT] = -12.0f,
	        [S_LD_ATT] = 0.2f, [S_LD_VIB] = 5.0f, [S_LD_LVL] = 0.7f,
	        [S_BS_SINE] = 0.6f, [S_BS_TRI] = 0.4f, [S_BS_OCT] = -12.0f,   /* (v7: low, warm, heard: */
	        [S_BS_LVL] = 0.38f, [S_PAT_DOOM] = 1.0f,   /* the root held through each bar, no drums; v17 quieter, held) */
	        [S_DLY_MIX] = 0.3f, [S_DLY_STEPS] = 4.0f, [S_DLY_FB] = 0.55f, [S_DLY_TONE] = 0.4f,
	        [S_DLY_PP] = 1.0f, [S_VERB_SIZE] = 1.0f, [S_VERB_PRE] = 0.5f, [S_WOW] = 0.05f,
	        [S_CUT] = -0.8f, [S_CHEB] = 0.15f, [S_LD_CHR] = 0.4f,   /* (v17: the drone fuller, under the bass's rests) */
	        [S_CRK_OFF] = 1.0f, [S_ANS_BASS] = 1.0f, [S_GLUE] = 0.2f, [S_TWINKLE] = 1.0f},
	/* 1100 lamplight (v5, where Lesnoto brass was: its melodies kept, its weight gone): a
	 * trumpet, muted and close, sings the lesnoto's line, ornamented, over Glag's minor noir;
	 * the double bass walks, Glag's brushes stir, the Rhodes answers; no drone, a small room */
	/* (v16, asked: not dark or mysterious enough, follow the noir guide: Elevator's open
	 * trumpet, dark (its filter low, a slow shaped attack, the vibrato late), the Rhodes far
	 * back in place of the vibes, the brushes circling, a hall's room and a long echo) */
	[12] = {[S_LD_LATE] = 1.0f, [S_LD_BRASS] = 0.8f, [S_LD_SINE] = 0.2f, [S_LD_OCT] = -12.0f, [S_LD_ATT] = 0.25f,
	        [S_LD_PLUCK] = 0.0f, [S_LD_VIB] = 3.5f, [S_LD_LVL] = 0.8f, [S_LD_SHAPE] = 1.0f,
	        [S_BS_UPRIGHT] = 1.0f, [S_BS_LVL] = 0.8f, [S_CP_LVL] = 0.24f,
	        [S_DR_LVL] = 0.42f, [S_PAT_BRUSH] = 1.0f,
	        [S_KICK_TUNE] = -2.0f, [S_KICK_LEN] = 0.35f, [S_SNR_TONE] = 0.25f, [S_HAT_LEN] = 0.3f,
	        [S_BRUSH] = 1.0f,
	        [S_DLY_MIX] = 0.22f, [S_DLY_STEPS] = 3.0f, [S_DLY_FB] = 0.42f, [S_DLY_TONE] = 0.25f,
	        [S_DLY_PP] = 0.5f, [S_VERB_SIZE] = 0.85f, [S_VERB_PRE] = 0.4f, [S_WOW] = 0.1f,
	        [S_LOFI] = 0.05f, [S_DRIVE] = 0.04f, [S_CUT] = -1.3f, [S_CRK_VINYL] = 1.0f,
	        [S_CRK_GRID] = 1.0f, [S_LD_CHR] = 0.3f, [S_GLUE] = 0.3f},
	/* 1101 submerged (v8, rolled again): the Hungarian minor in the murk. Two players on one
	 * figure, the second a hair slower, drifting apart and back (the phasing); a low plucked
	 * string and the glow, a dub's one drop on a muted snare, no hats, the echo sliding through
	 * Glag's dub glues (the steppers, one drop, dub space, the throw); a little fuzz on the
	 * bass, tape, the drone low-passed and slow */
	[13] = {[S_PAD_SINE] = 0.35f, [S_PAD_SAW] = 0.4f, [S_PAD_SQR] = 0.25f, [S_PAD_SUB] = 0.6f,
	        [S_PAD_EXT] = 0.5f, [S_PAD_TREM] = 0.12f, [S_PAD_CHORUS] = 0.7f,
	        [S_LD_SINE] = 0.6f, [S_LD_KOTO] = 0.4f, [S_LD_OCT] = -12.0f, [S_LD_ATT] = 0.003f,
	        [S_LD_PLUCK] = 0.35f, [S_LD_VIB] = 2.0f, [S_LD_LVL] = 0.75f,
	        [S_BS_SINE] = 0.7f, [S_BS_SAW] = 0.3f, [S_BS_LVL] = 0.8f,
	        [S_DR_LVL] = 0.5f, [S_PAT_DUB] = 1.0f, [S_PAT_HEART] = 0.25f, [S_KICK_TUNE] = -6.0f,
	        [S_KICK_LEN] = 0.7f, [S_SNR_TONE] = 0.3f, [S_SNR_MUTE] = 0.6f,
	        [S_DLY_MIX] = 0.45f, [S_DLY_STEPS] = 3.0f, [S_DLY_FB] = 0.62f, [S_DLY_TONE] = 0.25f,
	        [S_DLY_PP] = 1.0f, [S_VERB_SIZE] = 0.75f, [S_VERB_PRE] = 0.3f, [S_WOW] = 0.4f,
	        [S_LOFI] = 0.22f, [S_DRIVE] = 0.15f, [S_CUT] = -1.2f,
	        [S_XOR] = 0.08f, [S_FUZZ] = 0.3f, [S_CRK_OFF] = 1.0f, [S_GLUE] = 0.3f,
	        [S_DUB_THROW] = 0.8f, [S_LD_TOP] = 67.0f, [S_PHASE] = 1.0f},
	/* 1110 sequencer: disco and Glag's city pop D (the kick's push, ghosts, sixteenth hats
	 * soft and loud), octave bass, saw and square plucks, Rhodes stabs */
	[14] = {[S_PAD_TRI] = 0.5f, [S_PAD_SAW] = 0.5f, [S_PAD_EXT] = 0.5f, [S_PAD_CHORUS] = 0.5f,
	        [S_LD_SINE] = 0.45f, [S_LD_SAW] = 0.35f, [S_LD_SQR] = 0.2f, [S_LD_OCT] = -12.0f,
	        [S_LD_ATT] = 0.002f, [S_LD_PLUCK] = 0.6f, [S_LD_LVL] = 0.65f, [S_LD_TOP] = 76.0f,   /* (v9: less bright) */
	        [S_BS_TRI] = 0.6f, [S_BS_SQR] = 0.4f, [S_BS_LVL] = 0.7f,
	        [S_CP_LVL] = 0.4f,
	        [S_DR_LVL] = 0.6f, [S_PAT_FOUR] = 0.5f, [S_PAT_CITYD] = 0.8f,
	        [S_KICK_LEN] = 0.35f, [S_SNR_TONE] = 0.75f, [S_HAT_LEN] = 0.2f, [S_CRUNCH] = 0.05f,
	        [S_DLY_MIX] = 0.18f, [S_DLY_STEPS] = 3.0f, [S_DLY_FB] = 0.3f, [S_DLY_TONE] = 0.6f,
	        [S_DLY_PP] = 0.8f, [S_VERB_SIZE] = 0.4f, [S_VERB_PRE] = 0.15f, [S_DRIVE] = 0.1f,
	        [S_WEAVE] = 1.0f, [S_STUTTER] = 1.0f, [S_GLUE] = 0.6f},
	/* 1111 full bloom: Glag's city pop; the boogie, the funk bass writing a line on every
	 * chord, a Rhodes with ninths and thirteenths, a short plate, the echo up; in a song form
	 * (verse, pre-chorus, chorus, glue, bridge, the last chorus a semitone up) */
	[15] = {[S_PAD_SINE] = 0.2f, [S_PAD_TRI] = 0.4f, [S_PAD_SAW] = 0.4f, [S_PAD_EXT] = 1.0f,
	        [S_PAD_SWELL] = 0.2f, [S_PAD_CHORUS] = 0.6f,
	        [S_LD_TRI] = 0.15f, [S_LD_SAW] = 0.15f, [S_LD_EP] = 0.6f, [S_LD_BELL] = 0.1f,
	        [S_LD_OCT] = -12.0f, [S_LD_ATT] = 0.003f, [S_LD_PLUCK] = 0.35f, [S_LD_LVL] = 0.8f,
	        [S_BS_SINE] = 0.2f, [S_BS_TRI] = 0.5f, [S_BS_SAW] = 0.3f, [S_BS_LVL] = 0.75f,
	        [S_CP_LVL] = 0.45f,
	        [S_DR_LVL] = 0.65f, [S_PAT_CITY] = 1.0f,
	        [S_KICK_LEN] = 0.4f, [S_SNR_TONE] = 0.6f, [S_HAT_LEN] = 0.3f,
	        [S_DLY_MIX] = 0.28f, [S_DLY_STEPS] = 3.0f, [S_DLY_FB] = 0.35f, [S_DLY_TONE] = 0.5f,
	        [S_DLY_PP] = 0.7f, [S_VERB_SIZE] = 0.38f, [S_VERB_PRE] = 0.1f, [S_DRIVE] = 0.06f,
	        [S_GLUE] = 0.5f},
};

/* v6: full bloom's other worlds (the time rocker past half way). Glag's noir shift: the lead
 * a sax (or the trumpet, the cello), the upright, the Rhodes, brushes, the room 0.12 wetter;
 * the bright: the Rhodes and vibes up, the boogie, the echo up */
static const float FB_NOIR[S_N] = {[S_PAD_TRI] = 0.5f, [S_PAD_SAW] = 0.3f, [S_PAD_SINE] = 0.2f,
	[S_PAD_EXT] = 1.0f, [S_PAD_SWELL] = 1.2f, [S_PAD_CHORUS] = 0.35f,
	[S_LD_SAX] = 0.85f, [S_LD_VIBE] = 0.15f, [S_LD_OCT] = -24.0f, [S_LD_VIB] = 3.0f, [S_LD_LVL] = 0.85f,
	[S_LD_CHR] = 0.5f,
	[S_BS_UPRIGHT] = 1.0f, [S_BS_LVL] = 0.8f, [S_CP_LVL] = 0.35f,
	[S_DR_LVL] = 0.55f, [S_PAT_BRUSH] = 1.0f, [S_BRUSH] = 1.0f,
	[S_KICK_TUNE] = -2.0f, [S_KICK_LEN] = 0.35f, [S_SNR_TONE] = 0.2f, [S_HAT_LEN] = 0.3f,
	[S_DLY_MIX] = 0.25f, [S_DLY_STEPS] = 3.0f, [S_DLY_FB] = 0.4f, [S_DLY_TONE] = 0.3f,
	[S_DLY_PP] = 0.6f, [S_VERB_SIZE] = 0.55f, [S_VERB_PRE] = 0.2f, [S_WOW] = 0.12f,
	[S_LOFI] = 0.05f, [S_DRIVE] = 0.06f, [S_CUT] = -0.5f, [S_CRK_OFF] = 1.0f, [S_GLUE] = 0.35f};
static const float FB_BRIGHT[S_N] = {[S_PAD_SINE] = 0.3f, [S_PAD_TRI] = 0.4f, [S_PAD_SAW] = 0.3f,
	[S_PAD_EXT] = 1.0f, [S_PAD_SWELL] = 0.1f, [S_PAD_CHORUS] = 0.6f,
	[S_LD_EP] = 0.5f, [S_LD_VIBE] = 0.3f, [S_LD_TRI] = 0.2f, [S_LD_OCT] = -12.0f, [S_LD_ATT] = 0.003f,
	[S_LD_PLUCK] = 0.4f, [S_LD_LVL] = 0.8f, [S_LD_CHR] = 0.45f,
	[S_BS_SINE] = 0.2f, [S_BS_TRI] = 0.5f, [S_BS_SAW] = 0.3f, [S_BS_LVL] = 0.75f, [S_CP_LVL] = 0.45f,
	[S_DR_LVL] = 0.65f, [S_PAT_CITY] = 1.0f,
	[S_KICK_LEN] = 0.4f, [S_SNR_TONE] = 0.65f, [S_HAT_LEN] = 0.25f,
	[S_DLY_MIX] = 0.32f, [S_DLY_STEPS] = 3.0f, [S_DLY_FB] = 0.35f, [S_DLY_TONE] = 0.6f,
	[S_DLY_PP] = 0.8f, [S_VERB_SIZE] = 0.38f, [S_VERB_PRE] = 0.1f, [S_DRIVE] = 0.05f,
	[S_GLUE] = 0.5f};
static float fb_nw, fb_bw;            /* how far into the noir and the bright */

static const char NAMES[] =
	"pad sine\npad tri\npad saw\npad square\nsub\nchord ext\npad octave\nswell s\ntremolo\n"
	"chorus\nlead sine\nlead tri\nlead saw\nlead square\nRhodes\nvibes\nbell\nlead octave\n"
	"attack s\npluck\nvibrato c\nlead level\nbass sine\nbass tri\nbass saw\nbass square\n"
	"upright\nbass octave\nbass line\ncomping\ndrums\nfour\ncity\njazz\ndoom\nbreak\ndub\n"
	"glitch\nheart\nkick tune\nkick len\nsnare tone\nhat len\nbrushes\ncrunch\ndelay\n"
	"delay steps\nfeedback\ndelay tone\nping-pong\nroom size\npre-delay\nwow\nlo-fi\ndrive\n"
	"cutoff oct\nsax\ntrumpet\nbrushes kit\ncity pop D\n"
	"vinyl\nexciter\nfuzz\nXOR\nglue\n"
	"cello\nkoto\ncharacter\ncomp vibes\ncrackle grid\neuclid\nroom form\ntrap\nno crackle\n"
	"snare mute\nanswer low\nthick\nweave\nstutter\nwind low-pass\ndub throws\n"
	"hum melody\nhammer\ngust\ntwinkle\nphasing\n"
	"Geiger kit\nride bell oct\ncymbal noise\nlead top\ntangled sweep\n"
	"music box\nbreath\nflute\nribbon\nshimmer\ncomp organ\nfunk bass\n"
	"late vibrato\nshaped horn\nrain\ntop low-pass\n";

/* ============================================================================================
 * the grooves: 16 steps of the engine's grid (bit i is step i) for each lane
 * ========================================================================================== */
enum { L_KICK, L_SNARE, L_CLAP, L_HAT, L_OHAT, L_RIDE, L_RIM, L_TOM, L_BRUSH, L_BASS, L_COMP,
       NLANE };
enum { P_FOUR, P_CITY, P_JAZZ, P_DOOM, P_BREAK, P_DUB, P_GLITCH, P_HEART, P_BRUSH, P_CITYD,
       NPAT };
#define NDRUM 9

static const uint16_t PAT[NPAT][NLANE] = {
	/*            kick    snare   clap    hat     open    ride    rim     tom     brush   bass    comp */
	[P_FOUR]   = {0x1111, 0x0000, 0x1010, 0x1111, 0x4444, 0x0000, 0x0000, 0x0000, 0x0000, 0x5555, 0x0000},
	[P_CITY]   = {0x0141, 0x9010, 0x0000, 0x1555, 0x4000, 0x0000, 0x0800, 0x0000, 0x0000, 0x5555, 0x0A48},
	[P_JAZZ]   = {0x5555, 0x2828, 0x0000, 0x4444, 0x0000, 0xDDDD, 0x0000, 0x0000, 0x5555, 0x5555, 0x0909},
	[P_DOOM]   = {0x0101, 0x1010, 0x0000, 0x4444, 0x0000, 0x4040, 0x0000, 0x0000, 0x1111, 0x0101, 0x0101},
	[P_BREAK]  = {0x0425, 0x1010, 0x0000, 0x5555, 0x0000, 0x0000, 0x8080, 0x0000, 0x0000, 0x0401, 0x0000},
	/* (v6: the one drop on a muted snare, not the rim; the glitch kit without its woodblock,
	 * tom and cowbell-like open hat) */
	[P_DUB]    = {0x1010, 0x1010, 0x0000, 0x4444, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0909, 0x4444},
	[P_GLITCH] = {0x2109, 0x0410, 0x0000, 0xB6DB, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0009, 0x0000},
	[P_HEART]  = {0x0303, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0101, 0x0000},
	/* Glag's Brushes, in eighths (two bars): a circle of the brush every two beats, taps on 2
	 * and 4, a felt kick on the bar, the foot's hat on 2 and 4, ghost taps on the and of 4 */
	[P_BRUSH]  = {0x0101, 0xC4C4, 0x0000, 0x4444, 0x0000, 0x0000, 0x0000, 0x0000, 0x1111, 0x5555, 0x0909},
	/* Glag's city pop D: the kick on 1, the a of 2 and the and of 3; 2 and 4 with ghosts on the
	 * a of 2 and 4; sixteenth hats; the funk bass's line */
	[P_CITYD]  = {0x0481, 0x9090, 0x0000, 0xFFFF, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x4549, 0x2424},
};
/* the snare's ghosts in each groove (a third of its velocity) */
static const uint16_t GHOST[NPAT] = {[P_CITY] = 0x8000, [P_BRUSH] = 0x8080, [P_CITYD] = 0x8080};
/* each lane's velocity in each groove (the jazz kick feathered, its snare ghosts) */
static const float PVEL[NPAT][NLANE] = {
	[P_FOUR]   = {1.0f, 0.0f, 0.85f, 0.35f, 0.55f, 0.0f, 0.0f, 0.0f, 0.0f, 0.85f, 0.0f},
	[P_CITY]   = {1.0f, 0.9f, 0.0f, 0.45f, 0.5f, 0.0f, 0.165f, 0.0f, 0.0f, 0.85f, 0.7f},   /* (v11: the rim's pop, 70 % down) */
	[P_JAZZ]   = {0.22f, 0.2f, 0.0f, 0.45f, 0.0f, 0.6f, 0.0f, 0.0f, 0.5f, 0.8f, 0.6f},
	[P_DOOM]   = {0.9f, 0.55f, 0.0f, 0.3f, 0.0f, 0.4f, 0.0f, 0.0f, 0.6f, 0.9f, 0.5f},
	[P_BREAK]  = {1.0f, 0.95f, 0.0f, 0.5f, 0.0f, 0.0f, 0.55f, 0.0f, 0.0f, 0.85f, 0.0f},
	[P_DUB]    = {1.0f, 1.0f, 0.0f, 0.4f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.9f, 0.55f},
	[P_GLITCH] = {0.9f, 0.8f, 0.0f, 0.4f, 0.45f, 0.0f, 0.55f, 0.7f, 0.0f, 0.8f, 0.0f},
	[P_HEART]  = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.8f, 0.0f},
	[P_BRUSH]  = {0.35f, 0.7f, 0.0f, 0.25f, 0.0f, 0.0f, 0.0f, 0.0f, 0.8f, 0.8f, 0.55f},
	[P_CITYD]  = {1.0f, 0.9f, 0.0f, 0.45f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.85f, 0.65f},
};
/* how long the comping holds, in steps: stabs, the Charleston, a chord a bar, the skank */
static const float COMP_LEN[NPAT] = {1.2f, 1.2f, 1.6f, 12.0f, 1.0f, 0.55f, 1.0f, 4.0f, 2.5f, 1.0f};
/* brush sweeps, in steps */
static const float BRUSH_LEN[NPAT] = {2.0f, 2.0f, 2.0f, 4.0f, 2.0f, 2.0f, 1.0f, 4.0f, 4.0f, 2.0f};

/* ============================================================================================
 * notes: the arp's, the bass line's and the comping's
 * ========================================================================================== */
/* v6: the sine is Glag's Glow, the vibes, the double bass, the sax and the trumpet Glag's own
 * (glag_new2.h's horn_render, glag_engine.c's voices), and its cello is new */
enum { T_SINE, T_TRI, T_SAW, T_SQR, T_EP, T_VIBE, T_BELL, T_UPR, T_SAX, T_BRASS, T_CELLO,
       T_MBOX, T_BREATH, T_FLUTE, T_RIBBON, T_SHIMMER, T_ORGAN, T_FUNK, NT };   /* (v11: Glag's) */
enum { K_LEAD, K_ARPBASS, K_BASS, K_COMP, NK };
/* each timbre's level, so that a blend of them holds its loudness */
static const float T_GAIN[NT] = {1.0f, 1.1f, 0.62f, 0.45f, 0.9f, 0.9f, 0.8f, 0.85f, 1.25f, 1.05f, 1.3f,
	0.95f, 1.3f, 0.85f, 1.1f, 0.8f, 0.55f, 0.42f};

typedef struct {
	int on, kind, wait, attn;
	float w[NT];
	float ph, pm, inc, vibd, wait_vib;   /* (v14: wait_vib, samples before the late vibrato; <0 none) */
	float env, att, dec, menv, mdec;
	float sus, rel;                   /* sustain level after the decay; release, once gate ends */
	int gate;                         /* samples of decay and sustain before the release */
	float penv, thump, tlp, trem;     /* the double bass's pluck and finger; the vibes' motor */
	float tone, amp, gl, gr, f0, pluck, bright;
	float breath;                     /* the sax's breath, low-passed noise                  */
	float cdc;                        /* the exciter's octave term's mean, taken out         */
	float fzv;                        /* v20: a soft saturation in place of the fuzz, this note's drive (0 off) */
	int n;                            /* samples since it began (the sax's late vibrato)      */
	/* v6, Glag's horns and cello: the breath's or bow's two poles, the Harmon's or body's band,
	 * the brightness (once a ms), the late vibrato */
	int horn;                         /* T_SAX, T_BRASS, T_CELLO: the one that leads; or 0     */
	float hw, chr, y1, y2, hk, z1, z2, ba, bb, bg, bo, zg, scoop, vph, vdep, vstart;
	float gk2, gk3, gg;               /* the glow's 2nd and 3rd and its level, by the note     */
	float vk, vhold, zk;              /* the vibes' 4th and level by the note; the band's gain */
	float note;
	float shg, shdb, shl, shpk, vgrow;   /* v15: the shaped envelope's gain, its dB, the note's
	                                     * length (samples), the loud long note's fade; the
	                                     * vibrato's growth (samples) */
	int shc;                          /* v15: its contour (SH_*), or -1                       */
	int part, pmark;                  /* v21: its part on the roll (P_*); its instrument noted */
	float plp;                        /* v21: the part editor's low-pass state                   */
	int mvt;                          /* v20: fog's sax, the sample its long note moves on (0 none) */
	float mvd;                        /* ... by this many semitones */
	int ot;                           /* v15: its ornament (OR_*), or -1                      */
	float ol, onu, ond, osp, otr;     /* the note's length (s), the neighbours above and below
	                                   * (semitones), a turn's or mordent's note (s), a trill's span */
	float opo, orr, oa, ob, ovph;     /* the pitch offset (semitones, glided), its ratio, the
	                                   * level and brightness on the neighbour, the vibrato's phase */
	int sq;                           /* level is the envelope squared (Glag's horns, cello)   */
	float lastl, lastr;               /* v6: its last output, for the declicker on a steal     */
	float prevl, prevr;               /* v16: and the one before (the steal's ghost, below)     */
	float lowg;                       /* v16: aurora's and submerged's low lead notes softer     */
	int ef;                           /* v18: umbrella's, monolith's entrance: 1 new, 2 running  */
	float ek, el, eg, et, egk, ea, eak, ez;   /* its place in the entrance, how loud, gain, its aim and rate,
	                                   * its low-pass's coefficient, how fast it opens, state     */
	float lastcl, lastcr, lasts, lastd;   /* v12b: and what it sent the chorus, verb and echo */
	float thr;                        /* v7: a dub throw: this much of it into the echo        */
	svf_c fc;
	svf_s fs;
	uint32_t age;
	/* v12, Glag's voices as Glag runs them (ll_gv.h): which (or -1), its stage, envelope,
	 * modulation envelope, level and its ramp, index and its ramp, the buzz's index, the
	 * feedback, hold, time, note, bend, phases, filter states, the thump, noise, the stop
	 * by the next note, an echo's, the page's extra attack, Glag's velocity factor; its
	 * millisecond at 48 kHz and the half-band's history */
	int gv, gst, gfast, gecho;
	float genv, gmenv, gamp, gainc, gidx, giinc, gidx2, gfb, ghold, gt, gnote, gbend;
	float gp1, gp2, gp3, gf1, gf2, gf3, gf4, gth, gatt, gvk;
	uint32_t gnz, gq1, gq2, gq3;        /* (v12b: Glag's 32-bit phases) */
	float gbuf[48], ghb[11];
} slot;
static int pulse_n;                    /* v12b: the next note a pulse: no slow-time swell */
void (*ls_note_hook)(int kind, float midi, float length, float amp, int timbre);
static int force_t = -1;              /* v11: the next note on one timbre alone (a part's own voice) */
static int gv_echo_next;              /* v12: the next note is a shimmer's echo */
#include "ll_gv.h"

/* v15: Glag's shaped envelopes (glag doc 7), on the horn where a harbor asks (S_LD_SHAPE): each
 * note a contour that only takes level away (at most 6 dB, never faster than 9 dB a second),
 * chosen by how the note arrives: after a breath it blooms (or pushes), rising it pushes, blooms
 * or twists, falling it leans, sags or stays, a repeat twists or sags, a step sags, twists or
 * blooms; under 0.6 s none. A loud long note fades 2-4.5 dB after its peak. */
enum { SH_FLAT, SH_SAG, SH_BLOOM, SH_TWIST, SH_LEAN, SH_PUSH };
static int shp_arr = -1, shp_phr;     /* the next lead note's arrival (0 breath, 1 up, 2 down,
                                       * 3 repeat, 4 step) and whether it ends a phrase */
static uint32_t smp_clk, mel_end;     /* the sample clock; where the last melody note ended */
static float sh_db(int c, float u, float pk)
{
	u = clampf(u, 0.0f, 1.0f);
	float d = 0.0f;
	switch (c) {
	case SH_SAG: d = -3.0f * sinv(0.5f * u); break;                   /* (sinv in turns) */
	case SH_BLOOM: d = u < 0.6f ? -4.0f * (1.0f - u * (1.0f / 0.6f)) : 0.0f; break;
	case SH_TWIST: d = u < 0.3f ? -2.0f * (1.0f - u * (1.0f / 0.3f)) : -3.0f * (u - 0.3f) * (1.0f / 0.7f); break;
	case SH_LEAN: d = -4.5f * u; break;
	case SH_PUSH: d = -3.0f * (1.0f - u); break;
	default: break;
	}
	if (pk > 0.0f && u > 0.25f)
		d -= pk * (u - 0.25f) * (1.0f / 0.75f);
	return d < -6.0f ? -6.0f : d;
}

/* v15: the ornament lane (asked, after "The Nocturnal Ornamentation Field Guide"): an ornament
 * now and then on the melody, about one in four bars, never two running, placed where the guide
 * places them: a phrase's start (a crushed grace from above, a scoop up into the note, a slide
 * from below, or the note entering late), a long note (the slow mordent: straight, a lean into
 * the semitone above, back, vibrato only near the end, the tail dissolving; the stretched
 * neighbour, starting on the semitone above and resolving late; a delayed vibrato; a turn), the
 * phrase's peak (a mordent from above, a turn, a short trill) and its end (a fall-off, a mordent
 * from below, a delayed vibrato). Played as Glag's legato: the pitch moving inside the one note,
 * the neighbour a little softer, its filter a little more open. The neighbours are the scale's
 * (the semitone above for the slow ones; the leading tone below the key's root). Pitch moves
 * only on the page's own voices; on Glag's, only the late entrance. The roll can be turned off,
 * to hear the lines as v14 played them (ls_ornaments) */
enum { OR_ACC, OR_SCOOP, OR_SCHL, OR_LATE, OR_UMORD, OR_LMORD, OR_TURN, OR_TRILL, OR_SLOWM,
       OR_NEIGH, OR_FALL, OR_DVIB, OR_N };
static int orn_on = 1;                /* the roll: 1 the field guide's, 0 off (v14's lines)      */
static int orn_next = -1, orn_last = -1, orn_place = -1;
static float orn_nu, orn_nd;          /* the next note's neighbours (semitones)                 */
static uint32_t orn_cool, orn_at;     /* the sample clock it may come again at; the last's time  */
void ls_ornaments(int on) { orn_on = on ? 1 : 0; }
static void orn_eval(const slot *s, float t, float *po, float *a, float *b, float *vd)
{
	const float L = s->ol, u = s->onu, d = -s->ond, sp = s->osp;
	*po = 0.0f;
	*a = 1.0f;
	*b = 1.0f;
	*vd = 0.0f;
	switch (s->ot) {
	case OR_ACC:
		if (t < 0.045f) { *po = u; *a = 0.8f; *b = 1.3f; }
		break;
	case OR_SCOOP:
		if (t < 0.14f) { const float k = 1.0f - t * (1.0f / 0.14f); *po = -1.2f * k * k; }
		break;
	case OR_SCHL:
		*po = t < sp ? d : t < 2.0f * sp ? 0.0f : t < 3.0f * sp ? u : 0.0f;
		if (t >= 2.0f * sp && t < 3.0f * sp) { *a = 0.85f; *b = 1.3f; }
		break;
	case OR_UMORD:
		if (t >= sp && t < 2.0f * sp) { *po = u; *a = 0.85f; *b = 1.3f; }
		break;
	case OR_LMORD:
		if (t >= sp && t < 2.0f * sp) { *po = d; *a = 0.85f; }
		break;
	case OR_TURN:
		*po = t < sp ? u : t < 2.0f * sp ? 0.0f : t < 3.0f * sp ? d : 0.0f;
		if (t < sp) *b = 1.3f;
		break;
	case OR_TRILL:
		if (t < s->otr && ((int)(t / sp) & 1)) { *po = u; *b = 1.2f; *a = 0.9f; }
		break;
	case OR_SLOWM: {
		const float x = t / L;
		if (x >= 0.3f && x < 0.5f) { *po = u; *a = 0.85f; *b = 1.35f; }
		if (x > 0.72f) *vd = clampf((x - 0.72f) * 5.0f, 0.0f, 1.0f);
		if (x > 0.75f) *a = p2(-clampf(x - 0.75f, 0.0f, 0.4f) * 16.0f * (1.0f / 6.0206f));   /* (to -4 dB) */
		break;
	}
	case OR_NEIGH:
		if (t < clampf(0.35f * L, 0.12f, 0.6f)) { *po = u; *a = 0.8f; *b = 1.35f; }
		break;
	case OR_FALL: {
		const float f0 = L - clampf(0.3f * L, 0.12f, 0.35f);
		if (t > f0) {
			const float k = clampf((t - f0) / (L - f0 + 0.15f), 0.0f, 1.0f);
			*po = -5.0f * k * k;
			*a = 1.0f - 0.6f * k;
		}
		break;
	}
	case OR_DVIB:
		if (t > 0.55f * L) *vd = clampf((t / L - 0.55f) * 3.0f, 0.0f, 1.0f);
		break;
	default:
		break;
	}
}
/* which, by where the note falls (0 a phrase's start, 1 a long note, 2 its peak, 3 its end) and
 * how long it is; -1 none */
static int orn_pick(int place, float len, float sp, uint32_t h)
{
	static const int8_t P[4][4] = {{OR_ACC, OR_SCOOP, OR_LATE, OR_SCHL}, {OR_SLOWM, OR_NEIGH, OR_DVIB, OR_TURN},
		{OR_UMORD, OR_TURN, OR_TRILL, OR_UMORD}, {OR_FALL, OR_LMORD, OR_DVIB, OR_FALL}};
	static const float W[4][4] = {{0.3f, 0.6f, 0.85f, 1.0f}, {0.4f, 0.65f, 0.85f, 1.0f},
		{0.4f, 0.7f, 1.0f, 1.0f}, {0.4f, 0.65f, 1.0f, 1.0f}};
	const float r = h01(h, 551u);
	int k = 0;
	while (k < 3 && r >= W[place][k])
		k++;
	int t = P[place][k];
	const float need = t == OR_SLOWM ? 1.2f : t == OR_DVIB ? 1.0f : t == OR_TRILL || t == OR_NEIGH ? 0.5f :
		t == OR_FALL ? 0.35f : t == OR_TURN || t == OR_SCHL || t == OR_UMORD || t == OR_LMORD ? 3.0f * sp + 0.05f : 0.0f;
	if (len < need)
		t = len >= 2.0f * sp + 0.05f && place >= 2 ? OR_UMORD : place == 1 ? -1 : OR_ACC;
	return t;
}

/* a crackle: a click of noise; or (v4) a hat on the grid's half-steps, after Glag's Kit's: six
 * squares at a cymbal's ratios and noise, high-passed twice, short. v6: a click comes in over a
 * third of a millisecond through a low-pass (a step from silence was the pop); a ghost (on the
 * grid) is a soft brush of noise, a little hiss as time slows */
typedef struct { int on, wait, hat, ghost, ramp; float env, dec, amp, hz, gl, gr, h1, h2, lp, lk, send; } crackle;

/* per arp voice: filter brightness and pan */
static const float V_BRIGHT[LL_NV] = {0.8f, 1.0f, 1.2f, 1.4f};
static const float V_PAN[LL_NV] = {0.0f, -0.45f, 0.45f, 0.15f};

static slot sl[NSLOT];
static crackle ck[NCRK];
static uint32_t age;
static int bass_slot = -1, comp_slot[4] = {-1, -1, -1, -1};
static uint32_t bass_age, comp_age[4];

/* ---- live parameters, smoothed ---- */
static const ll_engine *eng;
static float tgt[LL_NP], cur[LL_NP];
static float snd_t[S_N], snd[S_N];
static int first;
static float tw[NK][NT];              /* the timbre of each kind of note, from the table */
static int gov_on = 1, shed, n_shed;  /* v5: the governor; the layers it shed (bit k: LS_LY_ k) */
static float ld[4 + LS_NLY];
static float vs_s[4];                 /* the notes' cost, smoothed: lead, bass, comping, second timbres */
static int gov_calm;                  /* ticks the governor has had room to take one back */
static uint16_t drop_lanes;           /* v5: the phrase's dropout bar and its lanes */
static int drop_bar = -1;
static int pend_ms[16];               /* v5: drum hits held back (city pop D's backbeat), ms */
static float pend_v[16], lazy_ph;
static float ride_nlp, ride_trem;   /* v16: fog's ride, its noise darker, its tremolo */
static float play_t, play_s;
static float vol_t = 0.7f, vol_s = 0.7f;
static float lg_w, lg_wt;                /* v19: harbor 0001's weight (Lesnoto Brass, ll_glag.c), glided */
static uint32_t lg_away;                 /* ... and how long it has been silent, samples */
/* v21: the parts as the roll draws them, what each last played, and the part editor's settings
 * per harbor (level dB, cutoff 0..1 with 1 open, envelope -1 plucked .. +1 swelling), blended by
 * the harbors' weights like the sound tables */
enum { P_V0, P_V1, P_V2, P_V3, P_MEL, P_ANS, P_BASS, P_COMP, P_OTHER, PN };
static int part_next = -1;
static int32_t part_tm[PN] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};
static float pe_set[16][PN][3];
static float pe_g[PN] = {1, 1, 1, 1, 1, 1, 1, 1, 1}, pe_k[PN] = {1, 1, 1, 1, 1, 1, 1, 1, 1}, pe_e[PN];
static int pe_any;
void ls_part_set(int h, int part, float db, float cut, float env)
{
	if (h < 0 || h > 15 || part < 0 || part >= PN)
		return;
	pe_set[h][part][0] = clampf(db, -40.0f, 12.0f);
	pe_set[h][part][1] = clampf(1.0f - cut, 0.0f, 1.0f);     /* (stored as how much closed: zero is no change) */
	pe_set[h][part][2] = clampf(env, -1.0f, 1.0f);
}
int ls_part_timbre(int part) { return part >= 0 && part < PN ? part_tm[part] : -1; }
#ifdef LL_LEAN
static float ln_l[48], ln_r[48], ln_e[48], ln_v[48], ln_z[4];   /* (lean: a millisecond for Glag's mix) */
static int ln_i, ln_playing = 1;
static void lgv_reset(void);
static void lean_feed(float *hl, float *hr, float *e, float *v, int n);
#endif
static float env_slow, env_fast;      /* the time rocker, 0..1 either side of x1 (time_shapes) */
static float mute_t[4] = {1, 1, 1, 1}, mute_g[4] = {1, 1, 1, 1};
static int drop_st;                   /* 0 in, 1 out, 2 waiting for the fill, 3 filling */
static int hush_bar = -1;             /* v8: the phrase's held breath (noir) or stop (dub) bar */
static int hush_now;                  /* v8: in it now */
static int dub_mode = -1, dub_riff;   /* v8, dripping: the section's dub (Glag's D+: the steppers, one
                                       * drop, dub space, the throw) and its bass riff */
static float dub_ks;                  /* v8: how far the snare and rim are thrown into the echo */
static float dub_hp_ph, dly_hpk = 0.0157f;   /* v18: dripping's echo, its high-pass ridden */
static float dub_spin = 1.0f;          /* v18: dripping's tape spun: the echo's time pushed, then back */
static int dub_spin_left;
static float dub_fb_t, dub_fb;        /* v15, dripping dubbier: the echo's feedback ridden up (and its
                                       * tone opened) in a held bar or a ridden one */
static int dub_ride;                  /* v15: the phrase's ridden bar, or -1 */
/* v8: dripping's riffs, two bars of eighths: degrees above the chord's root, -99 a rest */
#define R_ -99
static const int8_t DUB_RIFF[4][16] = {
	{0, R_, R_, 4, R_, R_, 7, R_, 0, R_, R_, 4, R_, 2, R_, R_},
	{0, R_, 0, R_, R_, R_, 4, 5, 7, R_, R_, R_, 6, R_, 4, R_},
	{0, R_, R_, R_, R_, R_, R_, -3, 0, R_, R_, 2, R_, R_, -1, R_},
	{R_, R_, 0, R_, 4, R_, R_, 2, R_, R_, 0, R_, 7, R_, 6, 4},
};
static const float DUB_STEPS[4] = {1.5f, 2.0f, 4.0f, 8.0f};   /* the echo: a dotted eighth .. a bar */
/* v8, Geiger: past x1 each tier its own kit, lanes cycling in their own lengths against the
 * bar (three against four, five, seven, nine, eleven, thirteen), parts dropping out */
typedef struct { uint8_t lane, len; uint16_t mask; float vel; } tlane;
#define TL_N 6
/* (v9: no pitched rim or tom: in Geiger's kit L_RIM is a ratchet, L_TOM a zap) */
static const tlane TIER[7][TL_N] = {
	{{0}},
	{{L_KICK, 8, 0x49, 1.0f}, {L_HAT, 3, 0x1, 0.4f}, {L_CLAP, 8, 0x10, 0.6f}, {L_BASS, 8, 0x41, 0.8f}},
	{{L_KICK, 5, 0x1, 0.95f}, {L_HAT, 4, 0x5, 0.4f}, {L_SNARE, 8, 0x10, 0.8f}, {L_RIM, 16, 0x8000, 0.55f},
	 {L_BASS, 5, 0x1, 0.8f}},
	{{L_KICK, 8, 0x41, 1.0f}, {L_HAT, 6, 0x1B, 0.38f}, {L_TOM, 7, 0x8, 0.5f}, {L_SNARE, 16, 0x1010, 0.75f},
	 {L_BASS, 8, 0x41, 0.8f}},
	{{L_KICK, 7, 0x11, 0.95f}, {L_HAT, 2, 0x1, 0.35f}, {L_CLAP, 8, 0x10, 0.7f}, {L_RIM, 12, 0x800, 0.5f},
	 {L_TOM, 5, 0x10, 0.4f}, {L_BASS, 7, 0x1, 0.8f}},
	{{L_KICK, 8, 0x49, 1.0f}, {L_HAT, 1, 0x1, 0.3f}, {L_OHAT, 5, 0x4, 0.4f}, {L_RIM, 7, 0x40, 0.5f},
	 {L_TOM, 11, 0x21, 0.45f}, {L_BASS, 8, 0x49, 0.8f}},
	{{L_KICK, 5, 0x9, 1.0f}, {L_SNARE, 7, 0x4, 0.75f}, {L_HAT, 3, 0x3, 0.35f}, {L_TOM, 9, 0x101, 0.45f},
	 {L_CLAP, 16, 0x1000, 0.7f}, {L_RIM, 13, 0x1000, 0.5f}},
};
/* v8: room tone's distant hammer (knocks in threes over the room's four, a sine falling and a
 * knock, nearly all of it in the reverb), its hum's slow melody */
static int hm_left, hm_next, hm_iv, hm_k;
static float hm_env, hm_ph, hm_f, hm_vel, hm_lp, hm_n;
/* v16, dripping after Jah Shaka: the siren, a sine whooping on its own slow wobble, into the echo */
static float sn_env, sn_t, sn_len, sn_ph, sn_f, sn_rate;
static int hum_deg, hum_wait;
/* v8: off-world's twinkles: a few notes after the theme, high, unresolved */
static int tw_left, tw_next, tw_iv, tw_k, tw_cool;
static int16_t tw_note[8], mel_hist[6];
static int tw_box, tw_auto = 3000;   /* v16: off-world's music box: a phrase at x1's pace, and the next one's wait (ms) */
static int mel_hn;
/* v8: submerged's phasing: one figure, two players, the second a little slower (Reich) */
static float ph_a, ph_b, ph_drift;
static int ph_sl[2] = {-1, -1};        /* v16: each player's last note (let go as the next comes) */
static uint32_t ph_ag[2];
static int ph_ia, ph_ib, ph_cc = -1;
static int8_t ph_fig[8];
/* v8: the wind's gust, on tangled cosines and a parabola */
static float gust_t, gust_g = 1.0f, gph, gc_t, gc_per;
static float tdx_t, tdx_hold, tdx_sh;   /* v9: tide's tangled sweep */
static int tdx_set = -1;
static uint32_t gc_last = 0xFFFFFFFFu;
/* v9: the fill's queue (see fill()) */
/* v11: the rule of three: three bars, then one that turns (thinned to a fill, a glue, half
 * time); Geiger's glue bar between tiers; lamplight's line cliche; the flute's echoes, the
 * ribbon's answers and the sequencer's two players (Glag's Phase) */
static int turn_now = -1, gg_left, lc_k;
static uint32_t lc_cc = 0xFFFFFFFFu;
#define EQN 12
static struct { int ms, t, echo; float m, vel, len, pan; } eq[EQN];   /* notes due on a voice of their own */
static int fe_cool, rb_cool;
static float gr_m[6];                 /* v15, glass: its last notes (sounding) and when (samples) */
static uint32_t gr_at[6];
static int gr_n, gr_cool;
static float rp_na, rp_nb, rp_off;
static int rp_ka, rp_kb, rp_lock, rp_sec, rp_on, rp_fig;
static int rp_sl[4] = {-1, -1, -1, -1};      /* v13: the music box's last notes (let go with the chord) */
static uint32_t rp_ag[4];
static float rp_lt;
#define FQN 12
static struct { int ms; uint8_t lane, tom; float vel; } fq[FQN];
static int fq_chord;
static float fill_step = 0.25f;               /* a groove step, seconds (set by step()) */

static int tier_was;                  /* v8: the tier the kit last played, and from which step */
static uint32_t tier_st0;
static uint32_t nb_seen = 0xFFFFFFFFu, nc_seen = 0xFFFFFFFFu;   /* v8: the chord the upright, the Rhodes last saw */
static int r18_cv[3];                  /* v18: the noir comping's last voicing (rule 8)           */
static uint32_t r18_cc = 0xFFFFFFFFu;  /* ... and the chord it was struck on                      */
static int r18_mel;                    /* v18: the note starting is embers', fog's, lamplight's lead */
static int r18_dlast = 99, r18_doff = 99;   /* v18: monolith's line: its last note, beat three's */
static float ent_loud = -1.0f;        /* v18: how loud the next note is, if its part knows (0..1) */
static float lv_mk = 1.0f;            /* v18: umbrella's level made up after the leveler */
static float lv_s, lv_l = -80.0f, lv_g = 1.0f, lv_gt = 1.0f, lv_a = 1.0f, lv_lp[2];   /* v18: the entrance
                                       * leveler (umbrella, monolith): its 0.15 s and 3 s levels,
                                       * its gain and aim, its low-pass and that's state          */
static float en_e, en_s, en_l;        /* v18: umbrella's, monolith's notes' energy this ms; over
                                       * 0.4 s and over 6 s                                       */
static float gl_last[4];               /* v18: glass's voices, the bar each last struck, and when */
static uint32_t gl_at[4];
static float info[16];
static int subpos;
static float grid = 0.25f;            /* the grid's period, seconds (from the last step) */
static int bar_steps = 16;            /* v20: steps in a bar, as the groove last had it */
static float fog_last_m = -1.0f;      /* v20: fog's sax, its last note (the line's direction) */
static int since_step;                /* samples since the last step */
static float ck_met[6];               /* the crackle hats' own metal */
static uint32_t cur_st;               /* v6: the grid's step now */
static uint16_t crk_mask = 0xFFFFu;   /* v6: where a ghost may fall: the groove's gaps */
static float crk_fph, crk_fu;         /* v6: the room that comes and goes, 0..1 */
static float env_slow_t, env_fast_t;  /* v6: the time rocker's targets (glided over a second) */
static float wv_t[4] = {1, 1, 1, 1}, wv_g[4] = {1, 1, 1, 1}, wv_ph[4], mg4[4] = {1, 1, 1, 1};
static float dens_g = 1.0f;           /* v15, aurora: the lead and arp lower the more of them sound
                                       * at once (asked: distorting when many notes play) */
#ifdef LL_LEAN
/* the lean build (for the SP-1: Glag's 189 KB leaves about 65 KB): the stutter's memory 16-bit
 * and 0.17 s (32 KB); its repeats clamped to it */
#ifdef LL_DEVICE
#define STN 4096                      /* (device: half, 8 KB) */
#else
#define STN 8192                      /* (its length in samples at 48 kHz; kept at 24 kHz, the pairs averaged: 16 KB) */
#endif
static int16_t st_buf[2][STN / 2];
static float st_hl, st_hr;
static inline int16_t st_w(float x) { x *= 8192.0f; return (int16_t)(x > 32767.0f ? 32767.0f : x < -32767.0f ? -32767.0f : x); }
#define ST_R(x) ((float)(x) * (1.0f / 8192.0f))
static inline float st_rd(int c, float q)   /* (q in 48 kHz samples) */
{
	const float h = q * 0.5f;
	const int i = (int)h, i2 = (i + 1) & (STN / 2 - 1);
	const float a = ST_R(st_buf[c][i]);
	return a + (h - (float)i) * (ST_R(st_buf[c][i2]) - a);
}
#else
#define STN 48000                     /* v6: the stutter's memory (v12b: a second) */
static float st_buf[2][STN];
#define st_w(x) (x)
#define ST_R(x) (x)
#endif
static int st_pos, st_len, st_left, st_from, st_i;
static float st_g, st_fi, st_rate = 1.0f;     /* (v8: the read's place and rate: half speed, backwards) */
static float dcl_l, dcl_r;            /* v6: a stolen note's last sample, let go over 3 ms */
static float dcl_cl, dcl_cr, dcl_s, dcl_d;   /* v12b: the same on the chorus, the verb, the echo */
static float dcl_sl, dcl_sr;          /* v12b: a lead's or comping's, in what the stutter keeps */
/* v16 (asked: popping in the bass, aurora and submerged): a stolen note's ghost. Its last two
 * samples start a resonator at its own pitch, dying over 10 ms: it goes on as the wave was going
 * (its level and its slope), where letting its last sample alone fall away turned a corner, a
 * pop the lower and louder the note. Too steep for its pitch (a saw's edge), the old way */
#define NGH 4
typedef struct { float c, l1, l2, r1, r2; int lead, n; } ghost;
static ghost gh[NGH];
static int gh_k;
static int ghost_add(const slot *s, int lead)
{
	const float hz = mtof(s->note > 1.0f ? s->note : 60.0f);
	if (hz > 0.1f * SR || hz < 15.0f)
		return 0;
	const float cw = sinv(hz / SR + 0.25f), sw = sinv(hz / SR);
	const float r = 0.99792f;                   /* (10 ms) */
	const float pk = absf(s->lastl) > absf(s->lastr) ? absf(s->lastl) : absf(s->lastr);
	/* (the amplitude the two samples imply: too much more than the wave reached, no ghost) */
	for (int c = 0; c < 2; c++) {
		const float y1 = c ? s->lastr : s->lastl, y2 = c ? s->prevr : s->prevl;
		const float q = (y1 * cw - y2) / (sw > 1e-4f ? sw : 1e-4f);
		if (y1 * y1 + q * q > 4.0f * (pk * pk + 1e-6f) && pk > 1e-4f)
			return 0;
	}
	ghost *g = &gh[gh_k++ % NGH];
	if (g->n > 0)                               /* (one still ringing: let it go the old way) */
		return 0;
	g->c = 2.0f * r * cw;
	g->l1 = s->lastl;
	g->l2 = s->prevl;
	g->r1 = s->lastr;
	g->r2 = s->prevr;
	g->lead = lead;
	g->n = (int)(0.06f * SR);
	return 1;
}
static float drum_out_g;              /* v12: the kit's level at the last sample (for its re-hits) */
static float now_t;                   /* for the log */

/* drone */
static const int PAD_DEG[PADT] = {-7, -3, 2, 6, 8};      /* root, fifth, third, 7th, 9th */
static const float PAD_TONE[PADT] = {1.0f, 0.7f, 0.45f, 0.4f, 0.35f};
static const float PAD_CENTS[PADV] = {0.0f, -11.0f, 11.0f, -21.0f, 21.0f};
static const float PAD_PAN[PADV] = {0.0f, -0.55f, 0.55f, 0.85f, -0.85f};
static int pad_chord, pad_have;
static float pad_cc = -1.0f;          /* the chord count last swelled for */
static float pad_ft[PADT], pad_f[PADT], sub_f;
static float tsub_ph[3], tsub_lp[2], tsub_w;   /* v17: tide's saw chord underneath */
static float pad_ph[PADT][PADV], sub_ph;
static float pad_inc[PADT][PADV], pad_wl[PADT][PADV], pad_wr[PADT][PADV], sub_inc, sub_g;
static float pad_w[4];                /* sine, triangle, saw, square */
static svf_c pad_c;
static svf_s pad_sl, pad_sr;
static int chop_n;
static int swell_dn;                  /* v7: ms left of the swell's dip (no step: no pop) */
static float pad_as;                  /* v7: the drone's level, smoothed by the sample */
static float thk_l, thk_r;            /* v8: the oscillators past the filter (tide's thick), one pole */
static float gate = 1.0f, swell = 1.0f, trem_ph, trem_inc, trem_d, pad_mk = 0.12f;

/* v16: wind's rain (the level's flutter) and its top's low-pass (v17: no droplets, asked) */
static float rn_g = 1.0f, rn_t = 1.0f, tlp_l[2], tlp_r[2];
static int rn_hold;
/* wind */
static svf_c wind_c;
static svf_s wind_sl, wind_sr;
static float wind_pk[2][3], wind_m;      /* v5: pink as time slows (Kellet's three poles), how far */

/* the morph: three gains (high-pass with a little make-up), cutoff tracking, a global shift */
static float key_track = 1.0f, g_lp, g_bp, g_hp, cutmul = 1.0f, fc_base;
static float um_ph, um_ph2;           /* v17: umbrella's own filter sweeps (low-pass, notch) */
static float vib_ph;

/* ---- drums ---- */
typedef struct {
	float env, dec, vel, ph, pe, a, b, y1, y2, c1, c2, f0, len, dir, env2, dec2;
	float drag, ddec;                 /* (brushes) the tap's drag off the head */
	int n, on;
	int gk, left, iv;                 /* v9, Geiger's kit: a ratchet's or zap's; hits left, apart */
	float lastl, lastr;               /* v12: its last sample (the kick's, the tom's), for a re-hit */
	int soft;                         /* v16: a felt hit (dripping's steppers: no click) */
	svf_c fc;
	svf_s fs;
} drum;
static drum dr[NDRUM];
static int dr_any = 1, ck_any = 1, sl_any = 1;      /* (v22: a drum or crackle sounding, or the stir: else their loops are skipped) */
static int kick_soft;                /* v16: the next kick a felt one */
static float met_ph[6];
static const float MET_HZ[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};
static svf_c hat_c, ride_c;
static svf_s hat_s, ride_s;
static float crunch_hold[2], crunch_ph;
static const float DR_PAN[NDRUM] = {0.0f, -0.1f, 0.05f, 0.35f, 0.35f, -0.35f, 0.3f, -0.25f, 0.0f};
static float dr_gl[NDRUM], dr_gr[NDRUM];

/* ---- effects ---- */
#ifdef LL_LEAN                          /* (lean: the chorus, echo, reverb and wow are Glag's) */
#define CHO_N 2
#define DLY_N 2
#define PRE_N 2
#define WOW_N 2
#define FDN_SUM 8
#else
#define CHO_N 2048
#define DLY_N 65536                     /* 1.36 s */
#define PRE_N 8192
#define WOW_N 1024
#define FDN_SUM (2203 + 2459 + 2687 + 2953 + 3191 + 3449 + 3709 + 3967)
#endif
static float cho_buf[2][CHO_N];
static int cho_pos;
static float cho_ph;

static float dly_buf[2][DLY_N];
static int dly_pos;
static float dly_s = 0.3f * SR, dly_t = 0.3f * SR, dly_lp[2], dly_hp[2], dly_a;

static float pre_buf[PRE_N];
static int pre_pos;
static float pre_d;

#define AP_N 4
#ifdef LL_LEAN                          /* (lean: the reverb is Glag's; these never run) */
static const int AP_LEN[AP_N] = {1, 1, 1, 1};
static float ap_buf[4];
#else
static const int AP_LEN[AP_N] = {155, 117, 413, 302};
static float ap_buf[155 + 117 + 413 + 302];
#endif
static int ap_pos[AP_N];
static const int FDN_LEN[8] = {2203, 2459, 2687, 2953, 3191, 3449, 3709, 3967};
static float fdn_buf[FDN_SUM];
static int fdn_pos[8];
static float fdn_lp[8], fdn_g[8], fdn_damp, wet_g, dry_g;

static float wow_buf[2][WOW_N];
static int wow_pos;
static float wow_ph, flut_ph;

static float lofi_ph, lofi_hold[2], lofi_lp[2];
static float glue_env, glue_g = 1.0f, glue_gt = 1.0f;   /* Glag's glue compressor */
static int32_t xor_prev[2];                             /* Glag's XOR, on the kit */
static float stir_a, stir_want, stir_y, stir_ph;        /* Glag's brushes' stir */
static float dcx[2], dcy[2], level, lim_env;

/* ---- the groove log ---- */
#ifdef LL_DEVICE                       /* (the device has no page to show the log to) */
#define LOGN 1
#else
#define LOGN 256
#endif
static float logb[LOGN * 5];
static int logn, glog_ok;
static void glog(int lane, float note, float vel, float len)
{
	glog_ok = logn < LOGN;
	if (!glog_ok)
		return;
	float *r = &logb[5 * logn++];
	r[0] = now_t;
	r[1] = (float)lane;
	r[2] = note;
	r[3] = vel;
	r[4] = len;
}
/* (a hit sounding later than now: the log says when it sounds) */
static void glog_late(float dt)
{
	if (glog_ok && logn > 0)
		logb[5 * (logn - 1)] += dt;
}

static void song_reset(void);
static void ny_reset(void);
void ls_init(uint32_t seed)
{
	uint8_t *z;
#define ZERO(x) do { z = (uint8_t *)&(x); for (unsigned i_ = 0; i_ < sizeof(x); i_++) z[i_] = 0; } while (0)
	ZERO(sl);
	ZERO(ck);
	ZERO(ld);
	ZERO(vs_s);
	ZERO(pend_ms);
	shed = n_shed = gov_calm = 0;
	drop_bar = -1;
	hush_bar = -1;
	hush_now = 0;
	hm_left = hm_next = hm_k = 0;
	hm_env = hm_ph = hm_lp = hm_n = 0.0f;
	hum_deg = 0;
	hum_wait = 0;
	tw_left = tw_next = tw_k = tw_cool = 0;
	tw_box = 0;
	tw_auto = 3000;
	for (int i = 0; i < FQN; i++)
		fq[i].ms = 0;
	fill_step = 0.25f;
	tdx_t = tdx_hold = tdx_sh = 0.0f;
	tdx_set = -1;
	mel_hn = 0;
	ph_a = ph_b = ph_drift = 0.0f;
	turn_now = -1;
	gg_left = lc_k = fe_cool = rb_cool = gr_n = gr_cool = 0;
	lc_cc = 0xFFFFFFFFu;
	for (int i = 0; i < EQN; i++)
		eq[i].ms = 0;
	rp_na = rp_nb = rp_off = rp_lt = 0.0f;
	rp_ka = rp_kb = rp_lock = rp_sec = rp_on = 0;
	for (int k = 0; k < 4; k++)
		rp_sl[k] = -1;
	ny_reset();
	ph_ia = ph_ib = 0;
	ph_cc = -1;
	gust_t = 0.0f;
	gust_g = 1.0f;
	gph = gc_t = gc_per = 0.0f;
	gc_last = 0xFFFFFFFFu;
	tier_was = 0;
	tier_st0 = 0;
	thk_l = thk_r = 0.0f;
	st_fi = 0.0f;
	st_rate = 1.0f;
	dub_mode = -1;
	dub_riff = 0;
	dub_ks = 0.0f;
	dub_fb = dub_fb_t = 0.0f;
	dub_hp_ph = 0.0f;
	dly_hpk = 0.0157f;
	dub_spin = 1.0f;
	dub_spin_left = 0;
	dub_ride = -1;
	nb_seen = nc_seen = 0xFFFFFFFFu;
	r18_cv[0] = r18_cv[1] = r18_cv[2] = 0;
	r18_cc = 0xFFFFFFFFu;
	r18_mel = 0;
	r18_dlast = r18_doff = 99;
	en_e = en_s = en_l = 0.0f;
	lg_w = lg_wt = 0.0f;
	lg_away = 0;
	lg_start();                          /* (v19: Lesnoto Brass from its first sample) */
#ifdef LL_LEAN
	lg_feed = lean_feed;
	lgv_reset();
	ln_i = 0;
	ln_z[0] = ln_z[1] = ln_z[2] = ln_z[3] = 0.0f;
#endif
	lv_s = lv_lp[0] = lv_lp[1] = 0.0f;
	lv_l = -80.0f;
	lv_g = lv_gt = lv_a = lv_mk = 1.0f;
	drop_lanes = 0;
	ZERO(dr);
	ZERO(pad_ph);
	ZERO(met_ph);
	ZERO(hat_s);
	ZERO(ride_s);
	ZERO(cho_buf);
	ZERO(dly_buf);
	ZERO(dly_lp);
	ZERO(dly_hp);
	ZERO(pre_buf);
	ZERO(ap_buf);
	ZERO(fdn_buf);
	ZERO(ap_pos);
	ZERO(fdn_pos);
	ZERO(fdn_lp);
	ZERO(wow_buf);
	ZERO(pad_sl);
	ZERO(pad_sr);
	ZERO(wind_sl);
	ZERO(gh);
	ZERO(tlp_l);
	ZERO(tlp_r);
	rn_g = rn_t = 1.0f;
	rn_hold = 0;
	ZERO(wind_sr);
	ZERO(wind_pk);
	sn_env = sn_t = sn_len = sn_ph = 0.0f;
	wind_m = 0.0f;
	ZERO(dcx);
	ZERO(dcy);
	ZERO(lofi_hold);
	ZERO(lofi_lp);
	ZERO(crunch_hold);
	ZERO(snd);
	ZERO(snd_t);
#undef ZERO
	rng = seed ? seed : 0x1234567u;
	hseed = hseed0 = seed * 0x2545F491u + 0x9E3779B9u;
	for (int k = 0; k < 4; k++)
		mute_t[k] = mute_g[k] = 1.0f;
	drop_st = 0;
	env_slow = env_fast = 0.0f;
	gv_init();                                   /* (v12b: Glag's sine table) */
	for (int t = 0; t < PADT; t++)
		for (int j = 0; j < PADV; j++)
			pad_ph[t][j] = (noise() + 1.0f) * 0.5f;
	for (int k = 0; k < 6; k++)
		met_ph[k] = (noise() + 1.0f) * 0.5f;
	for (int k = 0; k < LL_NP; k++)
		tgt[k] = cur[k] = 0.0f;
	tgt[LP_DETUNE] = cur[LP_DETUNE] = 1.0f;
	tgt[LP_DECAY] = cur[LP_DECAY] = 1.0f;
	for (int t = 0; t < PADT; t++)
		pad_f[t] = pad_ft[t] = 0.0f;
	sub_f = 0.0f;
	pad_have = 0;
	first = 1;
	play_t = play_s = 0.0f;
	chop_n = 0;
	gate = swell = 1.0f;
	swell_dn = 0;
	pad_as = 0.0f;
	subpos = 0;
	age = 0;
	level = 0.0f;
	lim_env = 0.0f;
	glue_env = 0.0f;
	glue_g = glue_gt = 1.0f;
	xor_prev[0] = xor_prev[1] = 0;
	stir_a = stir_want = stir_y = stir_ph = 0.0f;
	since_step = 0;
	for (int k = 0; k < 6; k++)
		ck_met[k] = (noise() + 1.0f) * 0.5f;
	pad_cc = -1.0f;
	song_reset();
	bass_slot = -1;
	for (int i = 0; i < 4; i++)
		comp_slot[i] = -1;
	cho_pos = dly_pos = pre_pos = wow_pos = 0;
	dly_s = dly_t = 0.3f * SR;
	grid = 0.25f;
	logn = 0;
	eng = 0;
	svf_set(&hat_c, 7500.0f, 1.0f);
	svf_set(&ride_c, 4800.0f, 1.4f);
	for (int d = 0; d < NDRUM; d++)
		pan_gains(DR_PAN[d], &dr_gl[d], &dr_gr[d]);
	svf_set(&dr[L_CLAP].fc, 1150.0f, 1.1f);
}

void ls_volume(float v) { vol_t = clampf(v, 0.0f, 1.0f); }
float ls_level(void) { return level; }
const float *ls_sound(void) { return snd_t; }
const char *ls_names(void) { return NAMES; }
void ls_mute(int layer, int on)
{
	if (layer >= 0 && layer < 4)
		mute_t[layer] = on ? 0.0f : 1.0f;
}
const float *ls_info(void)
{
	const float u = env_slow, v = env_fast;
	float a = snd[S_LD_ATT] > 0.002f ? snd[S_LD_ATT] : 0.002f;
	if (u > 0.0f)
		a += 1.5f * u * u;
	else
		a = a * (1.0f - v) + 0.001f * v;
	info[0] = a;
	info[1] = u > 0.0f ? 0.75f * clampf(2.0f * u, 0.0f, 1.0f) : 0.0f;
	info[2] = u > 0.0f ? 2.0f * (0.15f + 2.5f * u * u) : 0.0f;
	info[3] = u > 0.0f ? 1.0f + u : 1.0f - 0.55f * v;
	info[4] = (float)drop_st;
	for (int k = 0; k < 4; k++)
		info[5 + k] = mute_t[k];
	info[9] = (float)orn_last;                       /* (v15: the last ornament, where, how long ago) */
	info[10] = (float)orn_place;
	info[11] = orn_last >= 0 ? (float)(smp_clk - orn_at) * (1.0f / SR) : -1.0f;
	info[12] = (float)orn_on;
	return info;
}
const float *ls_log(void) { return logb; }
int ls_log_n(void) { return logn; }
/* the notes sounding now, by kind (K_LEAD, K_ARPBASS, K_BASS, K_COMP): for the load */
int ls_voices(int kind)
{
	int n = 0;
	for (int k = 0; k < NSLOT; k++)
		n += sl[k].on && sl[k].wait <= 0 && (kind < 0 || sl[k].kind == kind);
	return n;
}
void ls_log_clear(void) { logn = 0; }
void ls_clock(float t) { now_t = t; }

/* the timbres, normalised: a blend of the table's weights; a sine if none */
static void timbres(void)
{
	const float *s = snd_t;
	const float src[NK][NT] = {
		[K_LEAD] = {s[S_LD_SINE], s[S_LD_TRI], s[S_LD_SAW], s[S_LD_SQR], s[S_LD_EP],
			s[S_LD_VIBE], s[S_LD_BELL], s[S_LD_KOTO], s[S_LD_SAX], s[S_LD_BRASS], s[S_LD_CELLO],
			s[S_LD_MBOX], s[S_LD_BREATH], s[S_LD_FLUTE], s[S_LD_RIBBON], s[S_LD_SHIMMER]},
		[K_ARPBASS] = {s[S_BS_SINE], s[S_BS_TRI], s[S_BS_SAW], s[S_BS_SQR], 0.0f, 0.0f, 0.0f,
			s[S_BS_UPRIGHT], [T_FUNK] = s[S_BS_FUNK]},
		[K_BASS] = {s[S_BS_SINE], s[S_BS_TRI], s[S_BS_SAW], s[S_BS_SQR], 0.0f, 0.0f, 0.0f,
			s[S_BS_UPRIGHT], [T_FUNK] = s[S_BS_FUNK]},
		/* the comping is a Rhodes, with the lead's vibes where it has them (v6: or vibes;
		 * v11: or Glag's organ) */
		[K_COMP] = {0.0f, 0.0f, 0.0f, 0.0f, (1.0f - clampf(s[S_CP_VIBE], 0.0f, 1.0f)) *
			(1.0f - clampf(s[S_CP_ORGAN], 0.0f, 1.0f)),
			1.2f * s[S_LD_VIBE] + 2.0f * s[S_CP_VIBE], [T_ORGAN] = 2.0f * s[S_CP_ORGAN]},
	};
	for (int k = 0; k < NK; k++) {
		float sum = 0.0f;
		for (int t = 0; t < NT; t++)
			sum += src[k][t] > 0.0f ? src[k][t] : 0.0f;
		for (int t = 0; t < NT; t++)
			tw[k][t] = sum < 1e-3f ? (t == T_SINE ? 1.0f : 0.0f) :
				(src[k][t] > 0.01f * sum ? src[k][t] / sum : 0.0f);
	}
}

/* ============================================================================================
 * v5: the device's load, in Glag's model points (per cent of the M4F model; the README's table),
 * from Glag's own costs (GL_VCOST, half-points per sounding voice): each note now as Glag's
 * nearest voice, summed and smoothed over a fifth of a second as Glag's governor averages:
 * sine and triangle its Glow (1 a note), saw and square its Pulse (2), the Rhodes 1.5, its EP
 * 1, vibes 1, bells 4.5, the double bass 0.5, the sax and trumpet 1 each, a sawtooth bass its
 * Bass 3 (a sine's 1). The rest by layer: space and output
 * 42.5 (Chamber; Hall 49.5 for a room of 0.75 or more), the drone Glag's Pad 5, its Kit 14.5
 * (the sparse grooves its Lite Kit 3, brushes alone 0.5), the crackle's hats 1.5, the wind 2,
 * the Chebyshev 3, fuzz and XOR 2 each, the glue 1. A layer under 5 % of the blend is not
 * counted: the device would not render it. Over the budget (68, Shuffle's) the governor sheds,
 * cheapest to lose first, and takes one back only with 2 points to spare: two voices (the
 * lead's six to four, the comping's four to three, as Glag's governor caps voices first), the
 * wind, the shapers, the crackle's hats, every note's second timbre, the drone, the comping.
 * ========================================================================================== */
#define BUDGET 68.0f
/* (v11: Glag's GL_VCOST, a voice's share; v12b: where Glag's own model now measures a voice
 * (its cpu_count.py, the voice alone on a channel, over the all-muted floor): the music box
 * 2.5, the ribbon 1.3, the funk bass 1.9, the upright 2.6, a note each (they play one at a
 * time), the organ 8.9 a channel of chords, 2.2 a note; GL_VCOST had them at 1, 2, 1.5, 0.5
 * and 1.5 "estimates, not measured". The breath, flute and shimmer did not play in its harness
 * piece: Glag's estimates kept; the upright's 2.6 in note_cost, T_UPR's 0.5 being the page's
 * own double bass's) */
static const float T_COST[NT] = {1.0f, 1.0f, 2.0f, 2.0f, 1.0f, 1.0f, 4.5f, 0.5f, 1.0f, 1.0f, 1.0f,
	2.5f, 0.6f, 0.7f, 1.3f, 0.6f, 2.2f, 1.9f};
static const int SHED_ORDER[] = {LS_LY_POLY, LS_LY_HISS, LS_LY_SHAPE, LS_LY_HATS, LS_LY_LEAD2,
	LS_LY_DRONE, LS_LY_COMP};
#define NSHED ((int)(sizeof SHED_ORDER / sizeof SHED_ORDER[0]))
static float note_cost(const slot *s, int second)
{
	if (s->kind == K_BASS)
		return second ? 0.0f : s->gv == T_UPR ? 2.6f : s->gv >= 0 ? T_COST[s->gv] :   /* (v12b: Glag's, as measured) */
			s->w[T_UPR] >= 0.5f ? 0.5f : s->w[T_SAW] + s->w[T_SQR] >= 0.5f ? 3.0f : 1.0f;
	if (s->kind == K_COMP)
		return second ? (s->w[T_VIBE] > 0.0f ? 1.0f : 0.0f) : s->gv >= 0 ? T_COST[s->gv] : 1.5f;
	int t1 = 0;
	for (int t = 1; t < NT; t++)
		if (s->w[t] > s->w[t1])
			t1 = t;
	float c = 0.0f;
	for (int t = 0; t < NT; t++)
		if (s->w[t] > 0.0f && (t == t1) != second)
			c += second && t <= T_SQR && t1 <= T_SQR ? 0.0f : T_COST[t];   /* (two waves: one oscillator) */
	return c;
}
static void load_update(void)
{
	const float *s = snd_t;
	float c[LS_NLY] = {0}, v[4] = {0};
	int nl = 0, nc = 0;
	float cl = 0.0f, cc = 0.0f;
	for (int i = 0; i < NSLOT; i++) {
		const slot *q = &sl[i];
		if (!q->on || q->wait > 0)
			continue;
		const float a = note_cost(q, 0), b = note_cost(q, 1);
		v[q->kind == K_BASS ? 1 : q->kind == K_COMP ? 2 : 0] += a;
		v[3] += b;
		if (q->kind == K_LEAD) {
			nl++;
			cl = a + b;
		} else if (q->kind == K_COMP) {
			nc++;
			cc = a + b;
		}
	}
	for (int k = 0; k < 4; k++)
		vs_s[k] += (v[k] - vs_s[k]) * 0.05f;
	c[LS_LY_SPACE] = s[S_VERB_SIZE] >= 0.75f ? 49.5f : 42.5f;
	if (tgt[LP_BODY] >= 0.05f)
		c[LS_LY_DRONE] = 5.0f;
	c[LS_LY_LEAD] = vs_s[0];
	c[LS_LY_BASS] = vs_s[1];
	c[LS_LY_COMP] = vs_s[2];
	c[LS_LY_LEAD2] = vs_s[3];
	float full = 0.0f, lite = 0.0f, brush = 0.0f;
	const float pw[NPAT] = {s[S_PAT_FOUR], s[S_PAT_CITY], s[S_PAT_JAZZ], s[S_PAT_DOOM],
		s[S_PAT_BREAK], s[S_PAT_DUB], s[S_PAT_GLITCH], s[S_PAT_HEART], s[S_PAT_BRUSH],
		s[S_PAT_CITYD]};
	for (int p = 0; p < NPAT; p++)
		*(p == P_BRUSH ? &brush : p == P_DOOM || p == P_HEART || p == P_DUB ? &lite : &full) += pw[p];
	if (s[S_DR_LVL] >= 0.05f)
		c[LS_LY_KIT] = full >= 0.05f ? 14.5f : lite >= 0.05f ? 3.0f + (brush >= 0.05f ? 0.5f : 0.0f) :
			brush >= 0.05f ? 0.5f : 0.0f;
	if (tgt[LP_CRACKLE] >= 0.03f && s[S_CRK_VINYL] < 0.95f)
		c[LS_LY_HATS] = 1.5f;
	if (tgt[LP_NOISE] >= 0.05f)
		c[LS_LY_HISS] = 2.0f;
	c[LS_LY_SHAPE] = (s[S_CHEB] >= 0.01f && (nl || nc) ? 3.0f : 0.0f) +
		(s[S_FUZZ] >= 0.01f && c[LS_LY_BASS] > 0.0f ? 2.0f : 0.0f) +
		(s[S_XOR] >= 0.01f && c[LS_LY_KIT] > 0.0f ? 2.0f : 0.0f);
	if (s[S_GLUE] >= 0.01f)
		c[LS_LY_GLUE] = 1.0f;
	/* two voices fewer: what the notes past the lower caps cost (nothing, if none are) */
	const float poly = (nl > 4 ? (float)(nl - 4) * cl : 0.0f) + (nc > 3 ? cc : 0.0f);
	float total = 0.0f;
	for (int k = 0; k < LS_NLY; k++)
		total += c[k];
	/* how many to shed: enough to fit; one taken back only with 2 points to spare */
	const float save[LS_NLY] = {[LS_LY_POLY] = poly, [LS_LY_HISS] = c[LS_LY_HISS],
		[LS_LY_SHAPE] = c[LS_LY_SHAPE], [LS_LY_HATS] = c[LS_LY_HATS], [LS_LY_LEAD2] = c[LS_LY_LEAD2],
		[LS_LY_DRONE] = c[LS_LY_DRONE], [LS_LY_COMP] = c[LS_LY_COMP]};
	int need = 0, room = 0;
	float t = total;
	while (need < NSHED && t > BUDGET)
		t -= save[SHED_ORDER[need++]];
	t = total;
	while (room < NSHED && t > BUDGET - 2.0f)
		t -= save[SHED_ORDER[room++]];
	/* (one taken back only after a second and a half with room for it, as Glag's waits) */
	int keep = n_shed;
	if (room < n_shed && ++gov_calm >= 150) {
		keep = room;
		gov_calm = 0;
	} else if (room >= n_shed)
		gov_calm = 0;
	n_shed = !gov_on ? 0 : need > keep ? need : keep;
	shed = 0;
	for (int k = 0; k < n_shed; k++)
		shed |= 1 << SHED_ORDER[k];
	/* shed: the targets the layers glide to (the notes already sounding play out) */
	if (shed & (1 << LS_LY_HISS))
		tgt[LP_NOISE] = 0.0f;
	if (shed & (1 << LS_LY_SHAPE))
		snd_t[S_CHEB] = snd_t[S_FUZZ] = snd_t[S_XOR] = 0.0f;
	if (shed & (1 << LS_LY_HATS))
		snd_t[S_CRK_VINYL] = 1.0f;
	if (shed & (1 << LS_LY_DRONE))
		tgt[LP_BODY] = 0.0f;
	if (shed & (1 << LS_LY_COMP))
		snd_t[S_CP_LVL] = 0.0f;
	/* the load as the device would run it: the shed layers gone (the notes' part as it is now,
	 * which the caps and the single timbres bring down as notes turn over) */
	float after = total;
	int shown = 0;
	for (int k = 0; k < n_shed; k++) {
		const int j = SHED_ORDER[k];
		if (j != LS_LY_POLY && j != LS_LY_LEAD2)
			after -= c[j];
		if (save[j] > 0.0f)
			shown |= 1 << j;
	}
	ld[0] = after;
	ld[1] = BUDGET;
	ld[2] = (float)shown;
	ld[3] = total;
	for (int k = 0; k < LS_NLY; k++)
		ld[4 + k] = c[k];
}
const float *ls_load(void) { return ld; }
void ls_governor(int on) { gov_on = on; }

static void pad_targets(void)
{
	const float oct = 12.0f * (float)roundi(snd[S_PAD_OCT] * (1.0f / 12.0f));
	/* v10: tide never settles: its chords hang on the fourth or the second in place of the
	 * third, two in three of them, the ninth on top */
	const int sus = eng && eng->out.harmony == 10 ? (int)(h01((uint32_t)(pad_cc + 1.0f), 978u) * 2.999f) : 2;
	for (int t = 0; t < PADT; t++) {
		const int dg = t == 2 ? (sus == 0 ? 3 : sus == 1 ? 1 : 2) : PAD_DEG[t];
		pad_ft[t] = mtof((float)ll_midi(eng, pad_chord + dg) + oct);
		if (pad_f[t] == 0.0f)
			pad_f[t] = pad_ft[t];
	}
}

static void song_control(const ll_out *o);
void ls_control(const ll_engine *e)
{
	const ll_out *o = &e->out;
	eng = e;
	for (int k = 0; k < LL_NP; k++)
		tgt[k] = o->p[k];
	{
		const float tp = e->cfg.time_shapes ? o->tpos : 0.0f;
		/* (full bloom slows as Glag's noir does: the envelopes only a third as far) */
		env_slow_t = clampf(-tp * (1.0f / 3.0f), 0.0f, 1.0f) * (1.0f - 0.65f * o->wt[15]);
		env_fast_t = clampf(tp * (1.0f / 3.0f), 0.0f, 1.0f);
		/* v6: each step of the rocker glides over about a second */
		env_slow += (env_slow_t - env_slow) * (first ? 1.0f : 0.01f);
		env_fast += (env_fast_t - env_fast) * (first ? 1.0f : 0.01f);
	}
	play_t = o->playing ? 1.0f : 0.0f;
	/* v19: harbor 0001 is Lesnoto Brass, the Glag engine playing (ll_glag.c): its weight, the
	 * time rocker (slower: its tempo; faster from x1.41: wilder), PLAY */
	lg_wt = clampf(o->wt[1], 0.0f, 1.0f);
	pe_any = 0;                              /* (v21: the part editor, by the harbors' weights) */
	for (int p = 0; p < PN; p++) {
		float db = 0.0f, cl = 0.0f, en = 0.0f;
		for (int c = 0; c < 16; c++) {
			const float w = o->wt[c];
			if (w > 0.0f) {
				db += w * pe_set[c][p][0];
				cl += w * pe_set[c][p][1];
				en += w * pe_set[c][p][2];
			}
		}
		pe_g[p] = p2(db * (1.0f / 6.0206f));
		const float fc = 150.0f * p2(7.0f * (1.0f - cl));
		pe_k[p] = cl < 0.001f ? 1.0f : clampf(6.2831853f * fc / SR, 0.001f, 1.0f);
		pe_e[p] = en;
		pe_any |= db < -0.01f || db > 0.01f || cl > 0.001f;
	}
	lg_time(p2(clampf(o->tpos, -3.0f, 3.0f)));
#ifdef LL_LEAN
	ln_playing = o->playing;
#else
	lg_play(o->playing);
#endif
	/* v6: full bloom's worlds, crossing over about two seconds */
	fb_nw += ((o->world == 1 ? 1.0f : 0.0f) - fb_nw) * (first ? 1.0f : 0.005f);
	fb_bw += ((o->world == 2 ? 1.0f : 0.0f) - fb_bw) * (first ? 1.0f : 0.005f);
	int hc[16], nh = 0;                      /* (v23: the harbors with any weight; the same sums) */
	for (int c = 0; c < 16; c++)
		if (c != 1 && o->wt[c] != 0.0f)      /* (v19: 0001 is the Glag engine's, ls_render) */
			hc[nh++] = c;
	for (int k = 0; k < S_N; k++) {
		float v = 0.0f;
		for (int j = 0; j < nh; j++) {
			const int c = hc[j];
			v += o->wt[c] * (c == 15 ? LS_SOUND[15][k] + fb_nw * (FB_NOIR[k] - LS_SOUND[15][k]) +
				fb_bw * (FB_BRIGHT[k] - LS_SOUND[15][k]) : LS_SOUND[c][k]);
		}
		snd_t[k] = o->wt[1] < 0.999f ? v / (1.0f - o->wt[1]) : v;   /* (the others' sound, whole) */
	}
	{
		/* v9: the sequencer slower: its lead becomes Glag's glow, round and low, not bright */
		const float w = o->wt[14] * clampf(1.6f * env_slow_t, 0.0f, 1.0f);
		snd_t[S_LD_SINE] += w * 0.85f * (snd_t[S_LD_SAW] + snd_t[S_LD_SQR]);
		snd_t[S_LD_TRI] += w * 0.15f * (snd_t[S_LD_SAW] + snd_t[S_LD_SQR]);
		snd_t[S_LD_SAW] *= 1.0f - w;
		snd_t[S_LD_SQR] *= 1.0f - w;
		snd_t[S_LD_PLUCK] *= 1.0f - 0.7f * w;
	}
	if (first) {
		for (int k = 0; k < S_N; k++)
			snd[k] = snd_t[k];
		first = 0;
	}
	timbres();
	load_update();
	song_control(o);
	if (!pad_have || !o->playing) {
		pad_chord = o->chord;
		pad_have = 1;
	}
	pad_targets();
}

/* ---- notes ---- */
/* v5: each kind's polyphony, as Glag gives each instrument its voices: the lead's six (its
 * tails and a phrase's overlaps), the arp's low voice and the bass line two each, the comping
 * a chord and a note of the answer. Over its count a kind takes back its own quietest note. */
static const int K_MAX[NK] = {6, 2, 2, 4};
static int grab(int kind)
{
	int n = 0, best = 0, mine = -1;
	float bq = 1e9f, mq = 1e9f;
	for (int i = 0; i < NSLOT; i++) {
		/* a free one, else the quietest; one in its attack only if nothing else */
		/* (v12b: a Glag voice by its own level: it never runs the page's envelope, so its
		 * attack count never ran out and it was never the one taken) */
		/* (v12b: of those in their attack the oldest: 1e6 less a thousandth per note was
		 * below float's step there, all tied, and the first slot was taken every time, one
		 * note cutting off the one begun in the same tick) */
		const uint32_t da = age - sl[i].age;
		const float young = 1000.0f - (float)(da < 999u ? da : 999u);
		const float q = !sl[i].on ? -1.0f : sl[i].gv >= 0 ? (sl[i].wait > 0 || sl[i].gst == GST_ATT ?
			young : sl[i].gamp * sl[i].amp) :
			(sl[i].attn > 0 || sl[i].wait > 0) ? young : sl[i].env * sl[i].amp;
		if (sl[i].on && sl[i].kind == kind) {
			n++;
			if (q < mq) {
				mq = q;
				mine = i;
			}
		}
		if (q < bq) {
			bq = q;
			best = i;
		}
	}
	const int cap = K_MAX[kind] - ((shed >> LS_LY_POLY) & 1 ? (kind == K_LEAD ? 2 : kind == K_COMP ? 1 : 0) : 0);
	return n >= cap && mine >= 0 ? mine : best;
}

/* start a note: kind, MIDI note, velocity, length (s, to about -17 dB), pan, wait (samples) */
/* v18, umbrella's and monolith's entrances (asked): a note in an entrance at down to -7 dB,
 * through a low-pass from 700 Hz that opens over a third of a second; the loudest notes (level
 * over 0.55, leant on above it, a 0.45 slope; or as loud as their part says, -3.7 dB at most:
 * umbrella's sequencer by its brightness, a long bass or lead note by its length) their attack
 * slowed by up to 40 ms and darker, whenever they come */
static float ent_run(slot *s, float y)
{
	if (s->ef == 1) {
		const float k = s->ek, a = s->amp;
		const float la = clampf((a - 0.55f) * 2.5f, 0.0f, 1.0f);
		const float loud = s->el > la ? s->el : la;
		s->et = (0.45f + 0.55f * k) * (a > 0.55f ? (0.55f + 0.45f * (a - 0.55f)) / a : 1.0f) *
			(s->el >= 0.0f ? 1.0f - 0.35f * loud : 1.0f);
		s->eg = 0.0f;
		s->egk = 1.0f / ((0.003f + 0.07f * (1.0f - k) + 0.04f * loud) * SR);
		const float fc = (700.0f + 9000.0f * k) * (1.0f - 0.45f * loud);
		s->ea = clampf(6.2832f * fc * (1.0f / SR), 0.0f, 1.0f);
		s->eak = 1.0f / ((0.05f + 0.3f * (1.0f - k) + 0.25f * loud) * SR);
		s->ez = 0.0f;
		s->ef = 2;
	}
	s->ez += s->ea * (y - s->ez);
	s->ea += s->eak * (1.0f - s->ea);
	s->eg += s->egk * (s->et - s->eg);
	return s->ez * s->eg;
}

static float bass_att_add;             /* v20: added to the next bass note's attack (s) */

#ifdef LL_LEAN
#include "glag_engine.h"
/* v22, the device's shape: away from 0001 the harbor's notes are played by Glag's own voices
 * (24 kHz, in its four channels, as the SP-1 can afford), not the synth's. Each harbor a patch:
 * channel 0 the bass, 1 the chords (the drone's chord held, the comping), 2 the lead (the melody
 * and its answers), 3 a kit, or the arp's voices and the other lines. The synth keeps its noise
 * and textures (wind, rain, crackles, the hammer, the siren). */
typedef struct { uint8_t v[4], kit; } lgv_h;
static const lgv_h LGV[16] = {
	{{GV_BASS, GV_DRONE, GV_GLOW, GV_KALIMBA}, 0},      /* 0000 room tone */
	{{GV_BASS, GV_PAD, GV_SAX, GV_LITEKIT}, 1},         /* 0001 (Lesnoto plays itself) */
	{{GV_BASS, GV_SWELL, GV_FLUTE, GV_HARP}, 0},        /* 0010 wind */
	{{GV_FUNK, GV_SEQ, GV_CHIP, GV_KIT}, 1},            /* 0011 Geiger */
	{{GV_BASS, GV_STRINGS, GV_PROPHET, GV_SEQ}, 0},     /* 0100 umbrella: the Berlin School */
	{{GV_BASS, GV_ORGAN, GV_FLUTE, GV_LITEKIT}, 1},     /* 0101 dripping: dub */
	{{GV_BASS, GV_PAD, GV_VIBES, GV_RIBBON}, 0},        /* 0110 glass */
	{{GV_BASS, GV_PAD, GV_GLOW, GV_RIBBON}, 0},         /* 0111 aurora */
	{{GV_BASS, GV_STRINGS, GV_CELLO, GV_BRUSH}, 1},     /* 1000 monolith */
	{{GV_UPRIGHT, GV_RHODES, GV_SAX, GV_BRUSH}, 1},     /* 1001 fog */
	{{GV_BASS, GV_SUPER, GV_GLOW, GV_ARP}, 0},          /* 1010 tide */
	{{GV_BASS, GV_DRONE, GV_MBOX, GV_KALIMBA}, 0},      /* 1011 off-world */
	{{GV_UPRIGHT, GV_RHODES, GV_FLUTE, GV_BRUSH}, 1},   /* 1100 lamplight */
	{{GV_BASS, GV_PAD, GV_GLOW, GV_KOTO}, 0},           /* 1101 submerged */
	{{GV_BASS, GV_SEQ, GV_GLOW, GV_LITEKIT}, 1},        /* 1110 sequencer */
	{{GV_FUNK, GV_RHODES, GV_PROPHET, GV_KIT}, 1},      /* 1111 full bloom */
};
typedef struct { int32_t t; uint8_t ch, note, vel; } lgv_ev;
#define LGV_Q 128
static lgv_ev lgv_q[LGV_Q];
static int lgv_qn, lgv_hh = -1, lgv_was;
static int8_t lgv_pad[3];
static void lgv_add(int ch, int note, int vel, int32_t t)
{
	if (lgv_qn < LGV_Q) {
		lgv_q[lgv_qn].t = t;
		lgv_q[lgv_qn].ch = (uint8_t)ch;
		lgv_q[lgv_qn].note = (uint8_t)note;
		lgv_q[lgv_qn].vel = (uint8_t)vel;
		lgv_qn++;
	}
}
/* every note let go now, the ones waiting to start dropped */
static void lgv_flush(void)
{
	for (int i = 0; i < lgv_qn; i++)
		if (!lgv_q[i].vel)
			lg_midi(lgv_q[i].ch, lgv_q[i].note, 0);
	lgv_qn = 0;
	for (int k = 0; k < 3; k++) {
		if (lgv_pad[k] >= 0)
			lg_midi(1, lgv_pad[k], 0);
		lgv_pad[k] = -1;
	}
}
static int lgv_ftom(float f)
{
	if (f < 8.0f)
		return -1;
	float o = 0.0f, x = f * (1.0f / 440.0f);
	while (x >= 2.0f) { x *= 0.5f; o += 1.0f; }
	while (x < 1.0f) { x *= 2.0f; o -= 1.0f; }
	const float u = x - 1.0f;
	const int m = (int)(69.0f + 12.0f * (o + u * (1.4426950f - u * (0.7213475f - u * 0.2787f))) + 0.5f);
	return m < 12 ? 12 : m > 115 ? 115 : m;
}
static void lgv_patch(int h)
{
	static const float ECHO[4] = {0.12f, 0.22f, 0.35f, 0.25f}, VERB[4] = {0.2f, 0.45f, 0.4f, 0.35f},
		PAN[4] = {0.5f, 0.38f, 0.6f, 0.5f}, LVL[4] = {0.75f, 0.6f, 0.72f, 0.6f};
	static const gl_patch Z;
	gl_patch p = Z;
	for (int c = 0; c < 4; c++) {
		p.voice[c] = LGV[h].v[c];
		p.ch[c][CP_ACTIVITY] = 0.5f;
		p.ch[c][CP_TONE] = 0.5f;
		p.ch[c][CP_LENGTH] = 0.6f;
		p.ch[c][CP_REGISTER] = 0.5f;
		p.ch[c][CP_ECHO] = c == 3 && LGV[h].kit ? 0.1f : ECHO[c];
		p.ch[c][CP_VERB] = c == 3 && LGV[h].kit ? 0.2f : VERB[c];
		p.ch[c][CP_PAN] = PAN[c];
		p.ch[c][CP_CHAR] = 0.5f;
		p.ch[c][CP_LEVEL] = c == 3 && LGV[h].kit ? 0.7f : LVL[c];
	}
	lg_away_patch(&p);
}
/* a note for Glag: its channel by part, on after the wait, off after its length */
static int lgv_note(int part, float midi, float vel, float length, int wait)
{
	const int kit = LGV[lgv_hh < 0 ? 0 : lgv_hh].kit;
	const int ch = part == P_BASS ? 0 : part == P_COMP ? 1 : part == P_MEL || part == P_ANS ? 2 :
		part == P_OTHER ? (kit ? 2 : 3) : (kit ? 1 : 3);
	int m = (int)(midi + 0.5f);
	m = m < 12 ? 12 : m > 115 ? 115 : m;
	int v = (int)(vel * 127.0f);
	v = v < 8 ? 8 : v > 127 ? 127 : v;
	const int32_t t0 = (int32_t)(wait / SUB), len = (int32_t)(length * 1000.0f);
	lgv_add(ch, m, v, t0);
	lgv_add(ch, m, 0, t0 + (len < 40 ? 40 : len));
	return 1;
}
static void lgv_drum(int d, float vel)
{
	static const uint8_t DN[NDRUM] = {36, 38, 39, 42, 46, 46, 37, 41, 38};
	const int hh = lgv_hh < 0 ? 0 : lgv_hh;
	if (!LGV[hh].kit)
		return;
	const int n = d == L_RIDE && LGV[hh].v[3] == GV_BRUSH ? 42 : DN[d];
	int v = (int)(vel * 110.0f) + 10;
	v = v > 127 ? 127 : v;
	lgv_add(3, n, v, 0);
	lgv_add(3, n, 0, 120);
}
static void lgv_reset(void)
{
	lgv_qn = 0;
	lgv_hh = -1;
	lgv_was = 0;
	lgv_pad[0] = lgv_pad[1] = lgv_pad[2] = -1;
}
/* each millisecond: the harbor's patch, the waiting notes, the drone's chord held */
static void lgv_ms(void)
{
	const int mm = lg_midi_mode();
	if (!mm) {
		if (lgv_was)
			lgv_flush();
		lgv_was = 0;
	}
	if (eng) {                               /* (the harbor weighing most, 0001 aside) */
		int hh = 0;
		float best = -1.0f;
		for (int h = 0; h < 16; h++)
			if (h != 1 && eng->out.wt[h] > best) {
				best = eng->out.wt[h];
				hh = h;
			}
		if (hh != lgv_hh) {
			lgv_flush();
			lgv_hh = hh;
			lgv_patch(hh);
		}
	}
	if (!mm)
		return;
	lgv_was = 1;
	for (int i = 0; i < lgv_qn;) {
		if (lgv_q[i].t-- <= 0) {
			lg_midi(lgv_q[i].ch, lgv_q[i].note, lgv_q[i].vel);
			lgv_q[i] = lgv_q[--lgv_qn];
		} else
			i++;
	}
	const float body = clampf(cur[LP_BODY], 0.0f, 1.0f) * play_s;
	for (int k = 0; k < 3; k++) {
		const int want = body > 0.03f ? lgv_ftom(pad_ft[k]) : -1;
		if (want != lgv_pad[k]) {
			if (lgv_pad[k] >= 0)
				lg_midi(1, lgv_pad[k], 0);
			if (want >= 0)
				lg_midi(1, want, 20 + (int)(45.0f * body));
			lgv_pad[k] = (int8_t)want;
		}
	}
}
#endif

static int note_on(int kind, float midi, float vel, float length, float pan, int wait,
	float bright)
{
	const int i = grab(kind);
	slot *s = &sl[i];
	const int part_was = part_next;
	part_next = -1;
	if (s->on && s->wait <= 0) {                     /* (v6: a steal: no step where it stopped) */
		const int lead = s->kind == K_LEAD || s->kind == K_COMP;
		if (ghost_add(s, lead))
			;                                        /* (v16: its ghost goes on, below) */
		else if (lead) {
			dcl_sl += s->lastl;
			dcl_sr += s->lastr;
		} else {
			dcl_l += s->lastl;
			dcl_r += s->lastr;
		}
		dcl_cl += s->lastcl;
		dcl_cr += s->lastcr;
		dcl_s += s->lasts;
		dcl_d += s->lastd;
	}
	s->lastl = s->lastr = s->lastcl = s->lastcr = s->lasts = s->lastd = 0.0f;
	s->thr = 0.0f;
	if (kind == K_COMP && eng && eng->out.harmony == 5 && snd[S_DUB_THROW] > 0.01f &&
		h01(age, 531u) < 0.14f * snd[S_DUB_THROW])
		s->thr = 0.9f;                               /* (v15, dripping: a skank into the echo) */
	s->on = 1;
	sl_any = 1;
	s->kind = kind;
	s->age = age++;
	s->wait = wait;
	/* v5: the blend's two strongest timbres, renormalised (one if the governor shed the
	 * second): every timbre a note carries is computed every sample */
	{
		int t1 = 0, t2 = -1;
		for (int t = 1; t < NT; t++)
			if (tw[kind][t] > tw[kind][t1])
				t1 = t;
		for (int t = 0; t < NT; t++)
			if (t != t1 && tw[kind][t] > 0.0f && (t2 < 0 || tw[kind][t] > tw[kind][t2]))
				t2 = t;
		if (t2 >= 0 && (tw[kind][t2] < 0.25f || (kind == K_LEAD && (shed >> LS_LY_LEAD2) & 1)))
			t2 = -1;
		/* v12: a Glag voice is never blended (a Glag channel plays one voice): two of them,
		 * the note on one, chosen by their weights (the page's choice); one of them beside
		 * one of the page's, the stronger alone */
		if (t2 >= 0 && gv_is(t1, kind) && gv_is(t2, kind)) {
			if ((noise() + 1.0f) * 0.5f * (tw[kind][t1] + tw[kind][t2]) < tw[kind][t2])
				t1 = t2;
			t2 = -1;
		} else if (t2 >= 0 && (gv_is(t1, kind) || gv_is(t2, kind))) {
			t2 = -1;
		}
		if (force_t >= 0) {                          /* (v11: a part on its own voice) */
			t1 = force_t;
			t2 = -1;
			force_t = -1;
		}
		s->gv = t2 < 0 && gv_is(t1, kind) ? t1 : -1;
		const float a = tw[kind][t1], b = t2 >= 0 ? tw[kind][t2] : 0.0f;
		for (int t = 0; t < NT; t++)
			s->w[t] = 0.0f;
		s->w[t1] = t2 >= 0 ? a / (a + b) : 1.0f;
		if (t2 >= 0)
			s->w[t2] = b / (a + b);
	}
	const float *w = s->w;
	const float f = mtof(midi);
	s->f0 = f;
	s->inc = f * (1.0f / SR);
	s->ph = 0.0f;
	s->pm = 0.0f;
	s->fs.ic1 = s->fs.ic2 = 0.0f;
	s->env = 0.0f;
	s->menv = 1.0f;
	s->mdec = decay(0.32f);
	s->penv = 1.0f;
	s->breath = 0.0f;
	s->cdc = 0.6f;
	s->n = 0;
	s->thump = w[T_UPR] > 0.0f ? 1.0f : 0.0f;
	s->tlp = 0.0f;
	s->trem = (noise() + 1.0f) * 0.5f;
	s->tone = clampf(0.35f + 0.65f * vel, 0.0f, 1.0f);
	s->bright = bright;
	s->note = midi;
	s->lowg = kind == K_LEAD && eng && (eng->out.harmony == 7 || eng->out.harmony == 13 || eng->out.harmony == 4) && midi < 50.0f ?
		p2(-(50.0f - midi) * (0.5f / 12.0f)) : 1.0f;   /* (asked: blown out low: 3 dB an octave under D3) */
	s->ef = 0;
	s->el = -1.0f;
	if (eng && (eng->out.harmony == 4 || eng->out.harmony == 8)) {
		/* v18 (asked: umbrella and monolith "super loud when they come in"): a note struck
		 * while the last 0.4 s is quieter than the last 6 s by 12 dB or more (a dropout, a
		 * silence) is an entrance, by 20 dB all of it: softer and darker; see ent_run. The
		 * notes after it, the level back, come in as they were */
		const float dl = en_s > 1e-12f ? 3.0103f * lg2((en_l + 1e-12f) / en_s) : 99.0f;
		const float k = clampf(1.0f - (dl - 12.0f) * (1.0f / 8.0f), 0.0f, 1.0f);
		s->ef = 1;
		s->ek = k * k * (3.0f - 2.0f * k);
		s->el = ent_loud >= 0.0f ? ent_loud :
			(kind == K_LEAD || kind == K_BASS) && length > 1.0f ? 0.8f * clampf((length - 1.0f) * (1.0f / 3.0f), 0.0f, 1.0f) : -1.0f;
	}
	ent_loud = -1.0f;
	{
	}
	/* v6: Glag's voices. Its tone (0..1) is the velocity's here; its character the harbor's */
	const float tone = s->tone, chr = clampf(snd[S_LD_CHR], 0.0f, 1.0f);
	s->chr = chr;
	s->hw = w[T_SAX] + w[T_BRASS] + w[T_CELLO];
	s->horn = s->hw <= 0.0f ? 0 : w[T_CELLO] >= w[T_SAX] && w[T_CELLO] >= w[T_BRASS] ? T_CELLO :
		w[T_SAX] >= w[T_BRASS] ? T_SAX : T_BRASS;
	s->y1 = s->y2 = s->z1 = s->z2 = 0.0f;
	s->hk = 0.05f;
	s->sq = s->hw >= 0.5f;
	s->vph = 0.0f;
	s->vstart = 0.0f;
	s->vdep = 0.0f;
	s->scoop = 0.0f;
	s->zg = 0.0f;
	s->bo = 1.0f;
	if (s->horn) {
		/* the Harmon's band (900-1300 Hz) or the cello's body (450-1650 Hz): Glag's band_set */
		float bf = 0.0f, bw = 0.0f;
		if (s->horn == T_BRASS) {
			bf = 900.0f + 400.0f * chr;
			bw = 0.9f * bf;
			s->bo = 1.0f - 0.35f * chr;
			s->zg = 0.9f * chr;
			s->scoop = -0.12f;
			s->vdep = 0.0016f;
		} else if (s->horn == T_SAX) {
			s->scoop = -0.3f;
			s->vdep = 0.0028f;
		} else {
			bf = 450.0f + 1200.0f * chr;
			bw = 500.0f + 700.0f * chr;
			s->bo = 0.75f;
			s->zg = 1.2f;
			s->vdep = 0.0026f;
		}
		if (bf > 0.0f) {
			const float wv = bf * (1.0f / SR), r = p2(-1.442695f * 3.1415927f * bw / SR);
			const float cw = sinv(wv + 0.25f), c2 = sinv(2.0f * wv + 0.25f);
			s->ba = 2.0f * r * cw;
			s->bb = r * r;
			const float q = 1.0f - 2.0f * r * c2 + r * r;
			/* sqrt by two Newton steps from a good start */
			float sq = 0.5f * (1.0f + q);
			sq = 0.5f * (sq + q / sq);
			sq = 0.5f * (sq + q / sq);
			s->bg = (1.0f - r) * sq;
		}
		/* the vibrato only on long notes, from 0.9 s or half the note, growing over 1.5 s */
		s->vstart = (length * 0.5f > 0.9f ? length * 0.5f : 0.9f) * SR;
	}
	/* the glow's overtones and level, by the note: no 2nd or 3rd above about G3, half a
	 * decibel softer a semitone above E3 (v6: from C4, the page's levels kept) */
	{
		const float f2 = 2.0f * f, f3 = 3.0f * f;
		const float k2 = midi >= 48.0f ? clampf((800.0f - f2) * (1.0f / 200.0f), 0.0f, 1.0f) : 1.0f;
		const float k3 = midi >= 48.0f ? clampf((800.0f - f3) * (1.0f / 200.0f), 0.0f, 1.0f) : 1.0f;
		const float mm = (0.5f + 0.5f * chr) * (0.7f + 0.6f * tone);
		s->gk2 = k2 * mm * 0.3f * clampf((4000.0f - f2) * (1.0f / 1500.0f), 0.0f, 1.0f);
		s->gk3 = k3 * mm * 0.06f * clampf((3000.0f - f3) * (1.0f / 1500.0f), 0.0f, 1.0f);
		s->gg = p2(-clampf(midi - 60.0f, 0.0f, 36.0f) * (0.5f / 6.0206f));
	}
	/* the vibes' bar: its 4th fades faster and is less up high, the high bars softer */
	s->vk = (0.08f + 0.3f * tone) * clampf(p2(-(midi - 60.0f) * (1.0f / 18.0f)), 0.15f, 1.0f);
	s->vhold = clampf(1.0f - (midi - 64.0f) * 0.02f, 0.6f, 1.0f);
	s->zk = s->zg;
	if (w[T_UPR] >= 0.5f)
		s->mdec = decay(0.25f + 0.3f * tone);       /* (the upright's twelfth) */
	else if (w[T_VIBE] >= 0.5f)
		s->mdec = decay(0.35f);
	float att = 0.002f + 0.002f * w[T_EP] + 0.003f * w[T_VIBE] + 0.006f * w[T_UPR];
	if (kind != K_BASS)
		att += 0.068f * w[T_SINE];                   /* (the glow's 70 ms) */
	if (s->horn) {
		/* Glag's: the trumpet 0.22 s and the sax 0.28 s, the cello's bow 0.7 s, slower the
		 * softer; in a phrase never longer than the note wants */
		const float a0 = s->horn == T_BRASS ? 0.22f + 0.4f * (1.0f - tone) :
			s->horn == T_SAX ? 0.28f + 0.4f * (1.0f - tone) : 0.7f + 0.8f * (1.0f - tone);
		const float dat = 0.03f + 0.3f * length;
		att += s->hw * (a0 < dat ? a0 : dat);
	}
	if (kind == K_LEAD && snd[S_LD_ATT] > att)
		att = snd[S_LD_ATT];
	if (eng && eng->out.harmony == 8 && env_slow > 0.0f)
		att += (kind == K_BASS ? 0.35f : 0.25f) * env_slow;   /* (v11: monolith slower: every attack smooth) */
	if (kind == K_BASS)
		att += bass_att_add;                     /* (v20: dripping's bass, each hit its own attack) */
	s->fzv = 0.0f;
	/* the time rocker's envelope, on the arp and (half as far) the comping: slower, a swell,
	 * a sustain and a long release; faster, a click of an attack and a shorter note */
	s->sus = 0.0f;
	s->gate = 0x7fffffff;
	s->rel = 1.0f;
	const int pulse = pulse_n;
	pulse_n = 0;
	if (kind != K_BASS && !pulse) {
		const float u = env_slow, v = env_fast, k = kind == K_COMP ? 0.5f : 1.0f;
		if (u > 0.0f) {
			att += k * 1.5f * u * u;
			s->sus = k * 0.75f * clampf(2.0f * u, 0.0f, 1.0f);
			s->gate = (int)(clampf(length, 0.05f, 6.0f) * SR);
			s->rel = decay(0.15f + 2.5f * u * u * k);
		} else if (v > 0.0f) {
			att = att * (1.0f - v) + 0.001f * v;
			if (!r18_mel)                            /* (v18, rule 9: the noir's long tones kept) */
				length *= 1.0f - 0.55f * v;
		}
	}
	/* v6: Glag's sustains and releases: the horns hold at 0.8 and let go over 0.45 s and the
	 * note's length, the cello at 0.78 over 0.9 s; the bass and the vibes ring by themselves */
	if (s->horn && kind != K_BASS) {
		const float hs = s->horn == T_CELLO ? 0.78f : 0.8f;
		if (hs > s->sus)
			s->sus = hs;
		const int g = (int)(clampf(length, 0.05f, 8.0f) * SR);
		if (g < s->gate)
			s->gate = g;
		const float hr = decay((s->horn == T_CELLO ? 0.9f : 0.45f) * 0.6f + 0.25f * clampf(length, 0.0f, 2.0f));
		if (s->rel > 0.99999f || hr > s->rel)
			s->rel = hr;
	}
	if (kind == K_BASS && eng && eng->out.wt[11] > 0.5f) {
		/* v17 (asked: off-world's sound dropping out): its bass, held a bar, rang down 12 dB
		 * by the next and stood 15 dB over the rest, so all of it seemed to fall away each
		 * bar; now held at 0.85 through the note, let go over half a second */
		s->sus = 0.85f;
		const int g = (int)(clampf(length, 0.05f, 12.0f) * SR);
		if (g < s->gate)
			s->gate = g;
		s->rel = decay(0.5f);
	}
	s->attn = (int)(att * SR);
	if (s->attn < 1)
		s->attn = 1;
	s->att = 1.0f / (float)s->attn;
	s->dec = decay(clampf(0.5f * length, 0.006f, 12.0f));
	if (s->horn && s->hw >= 0.5f)
		s->dec = decay(0.12f);                       /* (to the sustain) */
	if (w[T_UPR] >= 0.5f)                            /* Glag's upright: 1.8 s, or its next note */
		s->dec = decay(clampf(0.5f * length, kind == K_LEAD ? 0.25f : 0.4f, kind == K_LEAD ? 1.1f : 1.8f));
	if (w[T_VIBE] >= 0.5f) {                         /* the bars ring 2.4 s, the low ones longer */
		const float ring = clampf(1.0f + (60.0f - midi) * 0.012f, 0.6f, 1.4f);
		const float vt = 2.4f * ring;
		s->dec = decay(0.5f * length > vt ? 0.5f * length : vt);
	}
	s->vibd = kind == K_LEAD ? snd[S_LD_VIB] * (1.0f / 1731.2f) : 0.0f;   /* cents to ratio */
	/* v14: where it asks (the noir leads), Glag's rule: the horns' own late vibrato only, the
	 * other leads' a late one on long notes, none on short ones (glag doc 6.1, 14.2) */
	s->wait_vib = -1.0f;
	if (kind == K_LEAD && snd[S_LD_LATE] > 0.5f) {
		if (s->horn || length < 1.2f)
			s->vibd = 0.0f;
		else {
			s->vibd *= 0.7f;
			s->wait_vib = (length * 0.5f > 0.9f ? length * 0.5f : 0.9f) * SR;
		}
	}
	/* v15, the horn shaped (see sh_db): a sax breathes, it does not drone: held no longer than
	 * 1.4 s (2.2 s at a phrase's end), then its release; the vibrato only on a hard note (from
	 * near its middle) or at the tail of a long one or a phrase's end (shallower, quicker) */
	s->shc = -1;
	s->shg = 1.0f;
	s->shdb = 0.0f;
	s->vgrow = 1.5f * SR;
	if (kind == K_LEAD && s->horn && snd[S_LD_SHAPE] > 0.5f) {
		const float cap = shp_phr ? 2.2f : 1.4f;
		const float gl = clampf(length < cap ? length : cap, 0.05f, 8.0f);
		if ((int)(gl * SR) < s->gate)
			s->gate = (int)(gl * SR);
		s->shl = gl * SR;
		int c = SH_FLAT;
		if (gl >= 0.6f) {
			const float r = h01(age, 517u);
			switch (shp_arr) {
			case 0: c = r < 0.6f ? SH_BLOOM : SH_PUSH; break;
			case 1: c = r < 0.4f ? SH_PUSH : r < 0.75f ? SH_BLOOM : SH_TWIST; break;
			case 2: c = r < 0.4f ? SH_LEAN : r < 0.75f ? SH_SAG : SH_FLAT; break;
			case 3: c = r < 0.5f ? SH_TWIST : SH_SAG; break;
			case 4: c = r < 0.4f ? SH_SAG : r < 0.7f ? SH_TWIST : SH_BLOOM; break;
			default: c = SH_SAG; break;
			}
		}
		s->shc = c;
		s->shpk = gl >= 1.5f && vel >= 0.6f ? 2.0f + 2.5f * h01(age, 519u) : 0.0f;
		s->shdb = sh_db(c, 0.0f, s->shpk);
		s->shg = p2(s->shdb * (1.0f / 6.0206f));
		if (vel >= 0.66f && gl >= 0.9f) {
			s->vstart = 0.45f * gl * SR;
			s->vgrow = 0.8f * SR;
		} else if (shp_phr || gl >= 1.3f) {
			s->vstart = 0.68f * gl * SR;
			s->vgrow = 0.3f * gl * SR;
			s->vdep *= 0.6f;
		} else {
			s->vstart = 1e9f;
		}
	}
	shp_arr = -1;
	shp_phr = 0;
	if (r18_mel && length < 6.0f * grid) {
		/* v18, the review's rule 9 (embers, fog, lamplight): vibrato only on a note of three
		 * beats or more */
		s->vdep = 0.0f;
		s->vibd = 0.0f;
		s->wait_vib = -1.0f;
		s->vstart = 1e9f;
	}
	/* v15: the ornament, on the page's own voices (Glag's keep their own pitch) */
	s->ot = -1;
	s->mvt = 0;
	s->mvd = 0.0f;
	s->opo = 0.0f;
	s->orr = 1.0f;
	s->oa = 1.0f;
	s->ob = 1.0f;
	s->ovph = 0.0f;
	if (kind == K_LEAD && orn_next >= 0 && s->gv < 0 && orn_next != OR_LATE) {
		s->ot = orn_next;
		s->ol = clampf(s->shc >= 0 ? s->shl * (1.0f / SR) : length, 0.1f, 8.0f);
		s->onu = orn_nu;
		s->ond = orn_nd;
		s->osp = clampf(0.25f * grid, 0.055f, 0.09f);
		s->otr = clampf(0.5f * s->ol, 0.25f, 0.5f);
		float po, a, b, vd;
		orn_eval(s, 0.0f, &po, &a, &b, &vd);
		s->opo = po;
		s->orr = p2(po * (1.0f / 12.0f));
		s->oa = a;
		s->ob = b;
	}
	if (kind == K_LEAD)
		orn_next = -1;
	s->pluck = kind == K_LEAD ? snd[S_LD_PLUCK] + 0.3f * env_fast :
		kind == K_ARPBASS ? 0.4f : 0.0f;
	s->amp = vel;
	pan_gains(pan, &s->gl, &s->gr);
	svf_set(&s->fc, f * 4.0f, 1.4f);
	/* v12: a Glag voice: its own envelope, its own filter (ll_gv.h); the page's extra slow
	 * attacks (the time rocker's, the monolith's) added to Glag's */
	if (s->gv >= 0) {
		float ga = 0.0f;
		if (eng && eng->out.harmony == 8 && env_slow > 0.0f)
			ga += (kind == K_BASS ? 0.35f : 0.25f) * env_slow;
		if (kind != K_BASS && env_slow > 0.0f && !pulse)
			ga += (kind == K_COMP ? 0.5f : 1.0f) * 1.5f * env_slow * env_slow;
		gv_start(s, s->gv, midi, length, ga, gv_echo_next);
		/* (v12b: nothing of this millisecond's block, which was the slot's last voice or an
		 * old one's: the new voice from the next block, the old one let go by the declick;
		 * its stale block played on and the new one stepped in: clicks) */
		for (int k = 0; k < SUB; k++)
			s->gbuf[k] = 0.0f;
		s->env = 1.0f;
		s->sq = 0;
	}
	/* v21: its part, and the part editor's envelope: plucked (attack, decay and release shorter,
	 * the sustain lower) or swelling (all longer), up to 5.7 times (Glag's voices keep theirs) */
	s->part = part_was >= 0 ? part_was : kind == K_BASS ? P_BASS : kind == K_COMP ? P_COMP :
		kind == K_ARPBASS ? P_V0 : P_OTHER;
	s->pmark = 0;
	s->plp = 0.0f;
	{
		const float e = pe_e[s->part];
		if (e < -0.01f || e > 0.01f) {
			const float f = p2(2.5f * e);
			s->attn = (int)((float)s->attn * f) + 1;
			s->att = 1.0f / (float)s->attn;
			s->dec = 1.0f - (1.0f - s->dec) / f;
			if (s->rel < 0.99999f)
				s->rel = 1.0f - (1.0f - s->rel) / f;
			if (e < 0.0f)
				s->sus *= 1.0f + 0.7f * e;
		}
	}
#ifdef LL_LEAN
	if (lg_midi_mode())                              /* (v22: Glag plays it; near 0001, Lesnoto alone) */
		lgv_note(s->part, midi, vel, length, wait);
	s->on = 0;
	return i;
#endif
	if (ls_note_hook) {                              /* (the study tool's: every note as it starts) */
		int t = 0;
		for (int k = 1; k < NT; k++)
			if (s->w[k] > s->w[t])
				t = k;
		ls_note_hook(kind, midi, length, s->amp, t);
	}
	return i;
}

/* a quick release: a bass line and comping are one instrument each, a new note stops the last */
static void damp(int i, uint32_t a)
{
	if (i >= 0 && sl[i].on && sl[i].age == a && sl[i].gv >= 0) {
		gv_stop(&sl[i]);                             /* (v12: Glag's finger, ll_gv.h) */
		return;
	}
	if (i >= 0 && sl[i].on && sl[i].age == a) {
		sl[i].rel = decay(0.012f);
		sl[i].gate = 0;
		sl[i].attn = 0;
	}
}

static void drum_hit(int d, float vel);

/* the semitone shift of each arp voice: the low voice the bass's octave; the two high voices
 * the lead's octave; the middle one an octave above that, never above where it was */
static float voice_shift(int v)
{
	if (v == 0)
		return 12.0f * (float)roundi(snd[S_BS_OCT] * (1.0f / 12.0f));
	const float lo = 12.0f * (float)roundi(snd[S_LD_OCT] * (1.0f / 12.0f));
	if (v >= 2)
		return lo;
	return clampf(lo + 12.0f, -12.0f, 0.0f);
}

/* the bass line's note (degrees from the chord root) and length (steps), by groove */
static void bass_line(int p, uint32_t st, int *deg, float *len)
{
	const int s16 = (int)(st & 15u);
	static const int8_t WALK[4][4] = {{0, 2, 4, -1}, {0, 4, 5, 1}, {0, 1, 2, 4}, {0, -3, -2, -1}};
	static const int8_t GL[5] = {0, 2, 4, 7, -7};
	*deg = 0;
	switch (p) {
	case P_FOUR:                                   /* disco: root on the beat, octave off it */
		*deg = (s16 & 2) ? 7 : 0;
		*len = 1.6f;
		break;
	case P_CITY:                                   /* root and octave, a fifth to turn round */
		*deg = (s16 & 2) ? 7 : 0;
		if (s16 == 14 && h01(st, 91u) < 0.5f)
			*deg = 4;
		*len = 1.5f;
		break;
	case P_JAZZ:                                   /* walking quarters, a walk a bar */
		*deg = WALK[(int)(h01(st >> 3, 92u) * 3.999f)][(s16 >> 1) & 3];
		*len = 1.9f;
		break;
	case P_DOOM:                                   /* the root, held; a fifth below at times */
		*deg = (s16 == 8 && h01(st, 93u) < 0.5f) ? -3 : 0;
		*len = 7.0f;
		if (eng && eng->out.harmony == 8) {
			/* v8: monolith's doom moves (Glag's Bohren, its line cliche): each bar a step
			 * of a falling or turning line under the chord, never the last bar's note */
			static const int8_t LINE[4][4] = {{0, -1, -2, -3}, {0, 4, 3, -1}, {0, -3, -2, -1}, {0, 2, -1, -3}};
			static int last = 99;
			const int L = (int)(h01(st >> 5, 94u) * 3.999f);
			int d = LINE[L][(st >> 3) & 3u];
			if (s16 == 8)
				d = LINE[L][((st >> 3) + 1u) & 3u] + (h01(st, 95u) < 0.5f ? 0 : 4);
			if (d == last)
				d = d == 0 ? 4 : 0;
			last = d;
			*deg = d;
		}
		break;
	case P_DUB:                                    /* the root, then a fifth or an octave */
		if ((s16 & 7) == 3)
			*deg = ((st >> 4) & 1u) ? 4 : 7;
		*len = (s16 & 7) ? 1.2f : 2.6f;
		break;
	case P_GLITCH:
		*deg = GL[(int)(h01(st, 94u) * 4.999f)];
		*len = 0.8f;
		break;
	case P_BREAK:
		*len = 1.5f;
		break;
	case P_BRUSH:                                  /* Glag's noir: the double bass walking */
		*deg = WALK[(int)(h01(st >> 3, 92u) * 3.999f)][(s16 >> 1) & 3];
		*len = 1.9f;
		break;
	case P_CITYD: {                                /* the funk bass: root, octave, fifth, the seventh */
		static const int8_t FUNK[16] = {0, 0, 0, 7, 0, 0, 0, 0, 4, 0, 7, 0, 0, 0, 6, 0};
		*deg = FUNK[s16];
		*len = s16 == 0 || s16 == 8 ? 1.6f : 0.8f;
		break;
	}
	default:                                       /* the heartbeat's: long roots */
		*len = 3.5f;
		break;
	}
}

static void comp_chord(int p, int chord, float vel);
static int r18_noir(void)
{
	return eng && (eng->out.harmony == 1 || eng->out.harmony == 9 || eng->out.harmony == 12);
}
/* v18, the score review's rule 8 (embers, fog, lamplight): the comping rootless (the bass has the
 * root): the third, the seventh (a triad's fifth) and the ninth, each voice moving to the nearest
 * note of the next chord; on the same chord again, another voicing of it (never the same struck
 * twice running) */
static void r18_voicing(int chord, int out[3])
{
	const ll_out *o = &eng->out;
	const int four = o->gchord ? o->chord_n >= 4 || (o->chord_col & (1u << 11)) : 1;
	const int dg[3] = {2, four ? 6 : 4, 8};
	int pc[3];
	for (int k = 0; k < 3; k++)
		pc[k] = ((ll_midi(eng, chord + dg[k]) % 12) + 12) % 12;
	{
		/* (a chord with no ninth of its own (lamplight's lesnoto): its ninth, a dominant's flat
		 * ninth, never the root doubled) */
		const int rp = ((ll_midi(eng, chord) % 12) + 12) % 12;
		const int dom = o->gchord && o->chord_n >= 4 && o->chord_iv[1] == 4 && o->chord_iv[3] == 10;
		if (pc[2] == rp)
			pc[2] = (rp + (dom ? 1 : 2)) % 12;
	}
	const int have = r18_cv[0] > 0, again = have && r18_cc == o->chord_count;
	int best[3] = {0, 0, 0};
	int bc = 1 << 30;
	/* each tone in 53..76 (two or three places each), all different, within an octave and a
	 * sixth; the cost: how far the voices move (sorted against the last), else from the middle */
	for (int a = 0; a < 3; a++)
		for (int b = 0; b < 3; b++)
			for (int c = 0; c < 3; c++) {
				int v[3] = {48 + pc[0] + 12 * a, 48 + pc[1] + 12 * b, 48 + pc[2] + 12 * c};
				int ok = 1;
				for (int k = 0; k < 3; k++)
					ok &= v[k] >= 53 && v[k] <= 76;
				if (!ok || v[0] == v[1] || v[1] == v[2] || v[0] == v[2])
					continue;
				for (int i = 0; i < 2; i++)          /* (sorted) */
					for (int j = 0; j < 2 - i; j++)
						if (v[j] > v[j + 1]) {
							const int t = v[j];
							v[j] = v[j + 1];
							v[j + 1] = t;
						}
				if (v[2] - v[0] > 21)
					continue;
				int cost = 0;
				for (int k = 0; k < 3; k++) {
					const int d = have ? v[k] - r18_cv[k] : v[k] - (58 + 5 * k);
					cost += d < 0 ? -d : d;
				}
				const int same = have && v[0] == r18_cv[0] && v[1] == r18_cv[1] && v[2] == r18_cv[2];
				if (again && same)
					continue;                        /* (the same chord: another voicing) */
				if (cost < bc) {
					for (int k = 0; k < 3; k++)
						best[k] = v[k];
					bc = cost;
				}
			}
	if (bc == 1 << 30)                               /* (none fits: the last again) */
		for (int k = 0; k < 3; k++)
			best[k] = have ? r18_cv[k] : 60 + 4 * k;
	for (int k = 0; k < 3; k++)
		out[k] = r18_cv[k] = best[k];
	r18_cc = o->chord_count;
}
static void comp_chord(int p, int chord, float vel)
{
	/* the chord without its root, from the bottom up: the third, the seventh and a ninth
	 * (a triad's third, fifth and octave where the drone has no extensions) */
	static const int RICH[3] = {2, 6, 8}, PLAIN[3] = {2, 4, 7};
	const int *dg = snd[S_PAD_EXT] >= 0.35f ? RICH : PLAIN;
	int r18v[3] = {0, 0, 0};
	const int r18 = r18_noir();
	if (r18)
		r18_voicing(chord, r18v);
	for (int i = 0; i < 4; i++)
		damp(comp_slot[i], comp_age[i]);
	const float len = COMP_LEN[p] * grid;
	/* (v8: lamplight's vibes in broken chords, Badalamenti's: each tone a good part of a beat
	 * after the last) */
	const float roll = p == P_DUB ? 0.002f : eng && eng->out.harmony == 12 && snd[S_CP_VIBE] >= 0.5f ?
		0.45f * grid : 0.011f;
	float lo = -1.0f;
	for (int k = 0; k < 3; k++) {
		float m = (float)ll_midi(eng, chord + dg[k]);
		while (m < 53.0f)
			m += 12.0f;
		while (m > 77.0f)
			m -= 12.0f;
		while (m <= lo)
			m += 12.0f;                         /* keep the roll going up */
		if (r18)
			m = (float)r18v[k];                  /* (v18: rootless, voice-led, sorted up) */
		lo = m;
		const int i = note_on(K_COMP, m, (0.75f + 0.25f * h01((uint32_t)k, (uint32_t)(chord + 40))) * vel,
			len, -0.3f + 0.3f * (float)k, (int)((float)k * roll * SR), 1.0f);
		sl[i].amp *= 0.42f * snd[S_CP_LVL];
		comp_slot[k] = i;
		comp_age[k] = sl[i].age;
		glog(L_COMP, m, vel, len);
		glog_late((float)k * roll);
	}
}

/* v9: the fills, after Glag's kit (glag_kit.h, kit_fill): a pool, one picked for each fill
 * and laid out over the bar's last four steps at once, on a little queue of hits; the toms
 * on the chord's root, third, fifth and the root up high. Under brushes only the soft ones */
static float fq_skip;
static void fq_add(int lane, int tom, float vel, float at_steps)
{
	at_steps -= fq_skip;
	if (at_steps < -0.01f)
		return;
	for (int i = 0; i < FQN; i++)
		if (fq[i].ms <= 0) {
			fq[i].ms = 1 + (int)(at_steps * fill_step * 1000.0f);
			fq[i].lane = (uint8_t)lane;
			fq[i].tom = (uint8_t)tom;
			fq[i].vel = vel;
			return;
		}
}
static void fq_fire(int i)
{
	const int lane = fq[i].lane;
	if (lane == L_TOM && eng) {
		static const int TD[4] = {0, 2, 4, 7};    /* the root, the third, the fifth, the root up */
		dr[L_TOM].f0 = mtof((float)ll_midi(eng, fq_chord + TD[fq[i].tom & 3]) - 12.0f);
	}
	drum_hit(lane, fq[i].vel);
	glog(lane, 0.0f, fq[i].vel, 0.0f);
}
static void fill(int s8, int chord)
{
	static uint32_t fill_at = 0xFFFFFFFFu;
	const uint32_t id = cur_st / (8u * (uint32_t)(fill_step / (grid > 0.01f ? grid : 0.01f) + 0.5f));
	if (snd[S_DR_LVL] < 0.01f || s8 < 4 || id == fill_at)
		return;
	fill_at = id;
	fq_chord = chord;
	fq_skip = (float)(s8 - 4);                     /* (a fill that starts late: its first hits gone) */
	/* Glag's 1-5, 7-10, 12, 16, 17 (its 11, 13-15, 18 are its clank, tissue and Nord) */
	static const uint8_t ALL[13] = {1, 2, 3, 4, 5, 7, 8, 9, 10, 12, 16, 17, 6};
	static const uint8_t SOFT[5] = {7, 12, 10, 17, 3};
	const int soft = snd[S_BRUSH] >= 0.5f;
	const float u = h01(cur_st, 410u);
	const int t = soft ? SOFT[(int)(u * 4.999f)] : ALL[(int)(u * 11.999f)];
	switch (t) {
	case 1:                                        /* toms down the chord */
		for (int i = 0; i < 4; i++)
			fq_add(L_TOM, 3 - i, 0.85f - 0.05f * (float)i, (float)i);
		break;
	case 2:                                        /* toms up the chord */
		for (int i = 0; i < 4; i++)
			fq_add(L_TOM, i, 0.7f + 0.06f * (float)i, (float)i);
		break;
	case 3:                                        /* the low tom in triplets, the high to land */
		for (int i = 0; i < 3; i++)
			fq_add(L_TOM, 0, 0.6f + 0.04f * (float)i, (float)i * 1.3333f);
		fq_add(L_TOM, 3, 0.48f, 3.6667f);
		break;
	case 4:                                        /* call and answer, high, low, swung */
		fq_add(L_TOM, 2, 0.8f, 0.0f);
		fq_add(L_TOM, 0, 0.85f, 1.5f);
		fq_add(L_TOM, 2, 0.65f, 2.5f);
		fq_add(L_TOM, 0, 0.9f, 3.0f);
		break;
	case 5:                                        /* snare and toms */
		fq_add(L_SNARE, 0, 0.6f, 0.0f);
		fq_add(L_TOM, 2, 0.8f, 1.0f);
		fq_add(L_SNARE, 0, 0.7f, 2.0f);
		fq_add(L_TOM, 0, 0.9f, 3.0f);
		break;
	case 7:                                        /* one low tom, left to ring */
		fq_add(L_TOM, 0, 0.9f, 2.0f);
		break;
	case 8:                                        /* a roll of ghosts into the low tom */
		for (int i = 0; i < 6; i++)
			fq_add(L_SNARE, 0, 0.25f + 0.07f * (float)i, (float)i * 0.5f);
		fq_add(L_TOM, 0, 0.9f, 3.0f);
		break;
	case 9:                                        /* half-time, up: the third, the root high */
		fq_add(L_TOM, 1, 0.8f, 0.0f);
		fq_add(L_TOM, 3, 0.85f, 2.0f);
		break;
	case 10:                                       /* a ripple of ghosts, then the high tom */
		for (int i = 0; i < 5; i++)
			fq_add(L_SNARE, 0, 0.3f + 0.06f * (float)i, (float)i * 0.5f);
		fq_add(L_TOM, 3, 0.75f, 3.0f);
		break;
	case 12:                                       /* the snare in triplets, rising */
		for (int i = 0; i < 3; i++)
			fq_add(L_SNARE, 0, 0.55f + 0.12f * (float)i, (float)i * 1.3333f);
		break;
	case 16:                                       /* kick, snare, hat in triplets */
		fq_add(L_KICK, 0, 0.8f, 0.0f);
		fq_add(L_SNARE, 0, 0.7f, 1.3333f);
		fq_add(L_HAT, 0, 0.75f, 2.6667f);
		break;
	case 17: {                                     /* the hats slowing, each gap a fifth longer */
		float at = 0.0f, gap = 0.6f;
		for (int i = 0; i < 6 && at < 3.8f; i++) {
			fq_add(L_HAT, 0, 0.7f - 0.05f * (float)i, at);
			at += gap;
			gap *= 1.2f;
		}
		break;
	}
	default:                                       /* (6) the open hat and the clap, swung */
		fq_add(L_OHAT, 0, 0.6f, 0.0f);
		fq_add(L_CLAP, 0, 0.7f, 1.5f);
		fq_add(L_OHAT, 0, 0.7f, 3.0f);
		break;
	}
}

void ls_drop(int on)
{
	if (on) {
		if (drop_st == 0) {                    /* out at once: the bass and comping cut short */
			damp(bass_slot, bass_age);
			for (int i = 0; i < 4; i++)
				damp(comp_slot[i], comp_age[i]);
		}
		drop_st = 1;
	} else if (drop_st == 1) {
		drop_st = 2;
	}
}

/* ---- the song: full bloom's form, arranged; the glue between sections ---- */
enum { SG_VERSE, SG_PRE, SG_CHORUS, SG_BRIDGE, SG_GLUE };
static float arr_t[5] = {1, 1, 1, 1, 1}, arr_g[5] = {1, 1, 1, 1, 1};   /* pad, lead, bass, drums, comping */
static float arr_dly_t, arr_dly, arr_wet_t, arr_wet, arr_cut_t, arr_cut, arr_fb_t, arr_fb;
static int arr_half, arr_glue = -1, arr_sec = -1, arr_song, seen_sec = -1;
static float arr_sw;                  /* how far the sounds are the song's harbors' */
static void song_reset(void)
{
	for (int k = 0; k < 5; k++)
		arr_t[k] = arr_g[k] = 1.0f;
	arr_dly_t = arr_dly = arr_wet_t = arr_wet = arr_cut_t = arr_cut = arr_fb_t = arr_fb = 0.0f;
	arr_half = arr_song = 0;
	arr_glue = arr_sec = seen_sec = -1;
	arr_sw = 0.0f;
}
/* a kime's figure, as the engine's: in 16ths the hook's dotted push, in 8ths 3 + 3 + 2 */
static int kime_on(int bar, int k)
{
	if (bar == 16)
		return (0x1449u >> k) & 1u;
	return k == 0 || k == 3 || k == 6;
}
static int fb_sec = -1, fb_drop, fb_cp, fb_v12;   /* v16: full bloom's section, octave drop, centerpiece, v12 pass */
static float fb_bpos;
static void song_control(const ll_out *o)
{
	float t[5] = {1, 1, 1, 1, 1}, dl = 0.0f, wt = 0.0f, cut = 0.0f, fb = 0.0f;
	int half = 0;
	const int song = o->section >= 0 && o->harmony == 15;
	const float sw = song ? clampf(2.0f * o->wt[15], 0.0f, 1.0f) : 0.0f;
	arr_song = song;
	arr_sw = sw;
	arr_sec = song ? o->section : -1;
	arr_glue = song && o->section == SG_GLUE ? o->glue : -1;
	if (song) {
		switch (o->section) {
		case SG_VERSE:
			t[0] = 1.0f - 0.25f * sw;
			break;
		case SG_PRE:                               /* the build: the filters opening */
			t[0] = 1.0f - 0.1f * sw;
			cut = -0.7f * sw * (1.0f - o->sec_pos);
			break;
		case SG_CHORUS:
			t[0] = 1.0f + 0.2f * sw;
			cut = (o->lift ? 0.35f : 0.1f) * sw;
			break;
		case SG_BRIDGE:
			t[0] = 1.0f + 0.1f * sw;
			dl = 0.08f * sw;
			break;
		default:
			/* the glue (the lead's part is the engine's: out in the drums' and the bass's) */
			switch (o->glue) {
			case LL_GLUE_DRUMS:
				t[0] = 0.25f;
				t[2] = 0.0f;
				t[4] = 0.0f;
				break;
			case LL_GLUE_BASS:
				t[0] = 0.25f;
				t[4] = 0.0f;
				break;
			case LL_GLUE_STOP:
			case LL_GLUE_KIME:
				t[0] = 0.4f;
				break;
			case LL_GLUE_WASH:                     /* the drums out, the space washing in */
				t[3] = 0.0f;
				t[0] = 1.3f;
				dl = 0.25f;
				wt = 0.3f;
				fb = 0.15f;
				break;
			case LL_GLUE_FILT:                     /* the band under the filter's sweep */
				cut = -2.2f * sinv(0.5f * o->sec_pos);
				break;
			case LL_GLUE_DUB:                      /* stabs and backbeats thrown into the echo */
				t[4] = 0.8f;
				dl = 0.35f;
				fb = 0.25f;
				break;
			case LL_GLUE_VAMP:
				half = 1;
				dl = 0.12f;
				break;
			default:
				break;
			}
			break;
		}
	}
	/* v16, full bloom (asked): now and then the high chorus an octave down for four or eight
	 * bars; the thick drone, its chords gliding, the centerpiece for three bars (the lead and
	 * comping back, the drone up and open); and now and then a whole pass of the form as v12
	 * played it, sad, wistful, unornamented (no ornaments, no drop, no centerpiece) */
	if (song) {
		const int bar_wrap = o->bar_pos < fb_bpos;
		fb_bpos = o->bar_pos;
		if (o->section != fb_sec) {
			const int was = fb_sec;
			fb_sec = o->section;
			const uint32_t a = o->chord_count * 31u + (uint32_t)o->section;
			if (o->section == SG_VERSE && was == SG_CHORUS)   /* (the form round again) */
				fb_v12 = h01(a, 561u) < 0.25f;
			if (!fb_v12 && o->section == SG_CHORUS && o->world != 1 && h01(a, 562u) < 0.35f)
				fb_drop = h01(a, 563u) < 0.5f ? 4 : 8;
			if (!fb_v12 && (o->section == SG_VERSE || o->section == SG_BRIDGE) && h01(a, 564u) < 0.22f)
				fb_cp = 3;
		} else if (bar_wrap) {
			if (fb_drop > 0)
				fb_drop--;
			if (fb_cp > 0)
				fb_cp--;
		}
		if (o->section != SG_CHORUS)
			fb_drop = 0;
		if (fb_cp > 0 && o->section != SG_GLUE) {
			t[0] *= 2.2f;
			t[1] *= 0.45f;
			t[4] *= 0.6f;
			cut += 0.35f * sw;
		}
	} else {
		fb_sec = -1;
		fb_drop = fb_cp = fb_v12 = 0;
	}
	for (int k = 0; k < 5; k++)
		arr_t[k] = t[k];
	arr_dly_t = dl;
	arr_wet_t = wt;
	arr_cut_t = cut;
	arr_fb_t = fb;
	arr_half = half;
}

/* the band's hit (stop time, a kime, a section's downbeat): the kick, a crash, a stab, the root */
static void band_hit(int chord, float vel)
{
	if (snd[S_DR_LVL] > 0.01f) {
		drum_hit(L_KICK, vel);
		drum_hit(L_OHAT, 0.85f * vel);
		dr[L_OHAT].dec = decay(0.55f);
		glog(L_KICK, 0.0f, vel, 0.0f);
		glog(L_OHAT, 0.0f, 0.85f * vel, 0.0f);
	}
	if (snd[S_CP_LVL] > 0.01f)
		comp_chord(P_BREAK, chord, vel);
	if (snd[S_BS_LVL] > 0.01f) {
		const float m = (float)ll_midi(eng, chord - 7) + voice_shift(0);
		damp(bass_slot, bass_age);
		bass_slot = note_on(K_BASS, m, vel, 1.5f * grid, 0.0f, 0, 1.0f);
		sl[bass_slot].amp *= 0.8f * snd[S_BS_LVL];
		bass_age = sl[bass_slot].age;
		glog(L_BASS, m, vel, 1.5f * grid);
	}
}

/* v5: Glag's noir drums (its Brushes and its Kit's director), in four-bar phrases: the accents
 * (the sweep on 1 leaning, on 3 back; the tap on 4 over the one on 2; the phrase's bars rising
 * and falling; its last backbeat an accent); ghost taps between, more on the and of 2 and 4;
 * now and then, late in a phrase, a dropout bar (the kick, or the hats, or all but the hats: a
 * pause the lead's inflection sits in), more of them the fuller the arc; the brushes following
 * the arc, their taps thinning and their level falling toward its sparest; city pop D's
 * backbeat a touch behind (3 to 9 ms, drifting). */
static float feel(const ll_out *o, int pick, int lane, int stp, int pb, int bar)
{
	float k = 1.0f;
	if (pick == P_BRUSH) {
		static const float PB[4] = {1.0f, 0.86f, 0.94f, 0.9f};
		const int b = stp % 8;
		k *= PB[pb];
		if (lane == L_BRUSH)
			k *= b == 0 ? 1.1f : b == 4 ? 0.8f : 1.0f;
		if (lane == L_SNARE)
			k *= b == 2 ? 0.82f : b == 6 ? 1.06f : 1.0f;
		if (lane == L_BRUSH || lane == L_SNARE)    /* the brushes with the arc */
			k *= 0.35f + 0.65f * clampf((o->arc - 0.15f) * 2.2f, 0.0f, 1.0f);
	}
	if (lane == L_SNARE && pb == 3 && stp % bar == bar - (bar == 16 ? 4 : 2))
		k *= 1.15f;                                /* the phrase's last backbeat */
	return k;
}
/* ---- v6: the crackles on the beat ---- */
/* a crackle: wait (samples), level, a hat or a ghost, its decay (s), pan */
static void crk_spawn(int wait, float amp, int hat, int ghost, float dec, float pan)
{
#ifdef LL_LEAN
	if (lg_midi_mode() && LGV[lgv_hh < 0 ? 0 : lgv_hh].kit)   /* (device: Glag's kit plays; no crackles) */
		return;
#endif
	int best = 0;
	for (int i = 0; i < NCRK; i++)
		if (!ck[i].on || (ck[i].wait <= 0 && ck[best].on && ck[i].env < ck[best].env))
			best = i;
	crackle *c = &ck[best];
	c->on = 1;
	ck_any = 1;
	c->hat = hat;
	c->ghost = ghost;
	c->wait = wait;
	c->env = 1.0f;
	c->ramp = 16;                                    /* (a third of a millisecond in) */
	c->hz = c->h1 = c->h2 = c->lp = 0.0f;
	c->dec = decay(dec);
	c->amp = amp;
	pan_gains(pan, &c->gl, &c->gr);
	/* a ghost: a brush of noise below 3 kHz, opening to a hiss above as time slows */
	c->lk = ghost ? 0.33f + 0.3f * env_slow : 0.4f;
	c->send = hat ? 0.3f : ghost ? 0.5f + 3.0f * crk_fu * snd[S_CRK_FORM] : 0.6f;
}
/* the next step after now that the mask allows, as a wait in samples (with the grid's swing);
 * -1 if none in a bar */
static int crk_wait(uint16_t mask, int *at)
{
	const int gs = (int)(grid * SR);
	if (gs <= 0 || !mask)
		return -1;
	const int cur = (int)(cur_st & 15u);
	for (int j = 1; j <= 16; j++) {
		const int b = (cur + j) & 15;
		if ((mask >> b) & 1u) {
			int w = j * gs - since_step;
			if ((b & 1) && eng)
				w += (int)(clampf(eng->out.p[LP_SWING], 0.0f, 0.45f) * (float)gs);
			*at = b;
			return w < 0 ? 0 : w;
		}
	}
	return -1;
}
/* already one waiting near then */
static int crk_near(int w, int tol)
{
	for (int i = 0; i < NCRK; i++)
		if (ck[i].on && ck[i].wait > 0 && ck[i].wait - w < tol && w - ck[i].wait < tol)
			return 1;
	return 0;
}
/* each step: where the ghosts may fall (a Euclidean rhythm, turned every four bars, or the
 * groove's gaps), and the trap's hats: eighths, a roll of sixteenths, triplets or 32nds at
 * times, the beats leaned on; a clap on 3 */
static void crk_step(uint32_t st)
{
	const int k = roundi(snd[S_CRK_EUC]);
	if (k > 0) {
		const int rot = (int)(h01(st >> 6, 320u) * 15.999f);
		uint16_t m = 0;
		for (int i = 0; i < 16; i++)
			if ((i * k) % 16 < k)
				m |= (uint16_t)(1u << ((i + rot) & 15));
		crk_mask = m;
	} else if (snd[S_DR_LVL] > 0.01f) {
		const float pw[NPAT] = {snd[S_PAT_FOUR], snd[S_PAT_CITY], snd[S_PAT_JAZZ], snd[S_PAT_DOOM],
			snd[S_PAT_BREAK], snd[S_PAT_DUB], snd[S_PAT_GLITCH], snd[S_PAT_HEART], snd[S_PAT_BRUSH],
			snd[S_PAT_CITYD]};
		int p = 0;
		for (int j = 1; j < NPAT; j++)
			if (pw[j] > pw[p])
				p = j;
		crk_mask = (uint16_t)~(PAT[p][L_KICK] | PAT[p][L_SNARE] | PAT[p][L_CLAP] | PAT[p][L_RIM]);
		if (!crk_mask)
			crk_mask = 0xAAAAu;
	} else
		crk_mask = 0xFFFFu;
	const float tr = snd[S_CRK_TRAP] * play_t;
	if (tr < 0.05f || snd[S_CRK_OFF] >= 0.5f)
		return;
	const int gs = (int)(grid * SR);
	const int stp = (int)(st & 15u);
	const float acc = (stp & 3) == 0 ? 1.0f : (stp & 1) ? 0.55f : 0.75f;
	const float hv = 0.16f * tr * acc * (0.85f + 0.3f * h01(st, 330u));
	crk_spawn(0, hv, 1, 0, 0.018f + 0.02f * snd[S_HAT_LEN], 0.3f);
	/* a roll: two, three or four in the step, louder or softer through it */
	if (h01(st, 331u) < 0.3f * tr && gs > 0) {
		const float u = h01(st, 332u);
		const int n = u < 0.45f ? 2 : u < 0.8f ? 3 : 4;
		const int up = h01(st, 333u) < 0.5f;
		for (int j = 1; j < n; j++) {
			const float g = up ? 0.6f + 0.4f * (float)j / (float)(n - 1) : 1.0f - 0.45f * (float)j / (float)n;
			crk_spawn(j * gs / n, hv * g, 1, 0, 0.012f, 0.3f + 0.1f * (float)j);
		}
	}
	if ((stp & 7) == 4 && snd[S_DR_LVL] > 0.01f && mute_t[3] > 0.5f) {
		drum_hit(L_CLAP, 0.55f * tr);
		glog(L_CLAP, 0.0f, 0.55f * tr, 0.0f);
	}
}

static void tw_start(int delay_ms);
/* v11: a note due later on a voice of its own (the flute's echoes, the ribbon's answers) */
static void eq_add(int t, float m, float amp, float len, float pan, int ms)
{
	for (int i = 0; i < EQN; i++)
		if (eq[i].ms <= 0) {
			eq[i].ms = ms < 1 ? 1 : ms;
			eq[i].t = t;
			eq[i].m = m;
			eq[i].vel = amp;
			eq[i].len = len;
			eq[i].pan = pan;
			eq[i].echo = gv_echo_next;
			gv_echo_next = 0;
			return;
		}
}
/* the scale degree (from the key's root) sounding nearest a MIDI note */
static int deg_near(float m)
{
	int best = 0;
	float bd = 1e9f;
	for (int d = -21; d <= 28; d++) {
		const float x = absf((float)ll_midi(eng, d) - m);
		if (x < bd) {
			bd = x;
			best = d;
		}
	}
	return best;
}
/* v11, lamplight: between its slow chords, the flute echoing the melody's last notes an
 * octave up, softly, a few steps apart, into the echo */
static void flute_echo(int n, int gap_steps)
{
	if (fe_cool > 0 || mel_hn < 2 || !eng)
		return;
	fe_cool = 9000;
	for (int k = 0; k < n && k < mel_hn && k < 6; k++) {
		float m = (float)mel_hist[(mel_hn - 1 - k + 60) % 6];
		/* (v20, asked: an octave lower, C4 to D5: up at C5 to D6 it was ear-splitting) */
		while (m < 60.0f)
			m += 12.0f;
		while (m > 74.0f)
			m -= 12.0f;
		eq_add(T_FLUTE, m, (0.2f - 0.04f * (float)k) * snd[S_LD_LVL], 1.6f * grid,
			k & 1 ? 0.5f : -0.5f, (int)((float)(gap_steps * (k + 1) + k) * grid * 1000.0f));
	}
}
/* v11, aurora: the ribbon answering the line in counterpoint: three notes below it, moving
 * against it (the line rose: the answer falls), never ending on the chord's root */
static void ribbon_answer(void)
{
	if (rb_cool > 0 || mel_hn < 2 || !eng)
		return;
	rb_cool = 7000;
	const float m0 = (float)mel_hist[(mel_hn - 1 + 60) % 6], m1 = (float)mel_hist[(mel_hn - 2 + 60) % 6];
	const int dir = m0 > m1 ? -1 : 1;
	float tgt = m0 - 7.0f;
	while (tgt > 70.0f)
		tgt -= 12.0f;
	while (tgt < 52.0f)
		tgt += 12.0f;
	int d = deg_near(tgt);
	const int root_pc = ll_midi(eng, pad_chord) % 12;
	for (int k = 0; k < 3; k++) {
		int dk = d + dir * (k == 2 ? 3 : k);
		if (k == 2 && ll_midi(eng, dk) % 12 == root_pc)
			dk += dir;
		const float m = (float)ll_midi(eng, dk);
		eq_add(T_RIBBON, m, (0.26f - 0.03f * (float)k) * snd[S_LD_LVL], (k == 2 ? 2.4f : 1.3f) * grid,
			0.45f, (int)((1.5f + 1.2f * (float)k) * grid * 1000.0f));
	}
}
/* v15, glass (asked): a ribbon two octaves under the vibes, at a phrase's end now and then,
 * plays back the notes just played, in their rhythm a little stretched: as they were (the
 * mimic), or turned upside down about the first (the inversion), each kept in the scale */
static void glass_ribbon(void)
{
	if (gr_cool > 0 || gr_n < 3 || !eng || h01((uint32_t)gr_n, 541u) >= 0.55f)
		return;
	const int n = gr_n < 4 ? gr_n : 4;
	const int inv = h01((uint32_t)gr_n, 542u) < 0.5f;
	float m[4];
	uint32_t at[4];
	for (int k = 0; k < n; k++) {
		const int j = (gr_n - n + k + 60) % 6;
		m[k] = gr_m[j];
		at[k] = gr_at[j];
		/* (the arp's voices sit an octave or two apart: each note brought within a tritone of
		 * the last, so the line's contour is what is played back) */
		while (k && m[k] - m[k - 1] > 6.0f)
			m[k] -= 12.0f;
		while (k && m[k - 1] - m[k] > 6.0f)
			m[k] += 12.0f;
	}
	float sh = -24.0f;                             /* (two octaves down, none under C2) */
	while (m[0] + sh < 36.0f)
		sh += 12.0f;
	/* (v16, asked: no echo on it (see the eq's playing); its notes held once, twice or three
	 * times as long as the ones it copies, the playback stretched to match; now and then one
	 * note given a mordent, upper or lower, from the field guide) */
	const float u = h01((uint32_t)gr_n, 543u);
	const float mul = u < 0.35f ? 1.0f : u < 0.75f ? 2.0f : 3.0f;
	const int orn_k = h01((uint32_t)gr_n, 544u) < 0.4f ? (int)(h01((uint32_t)gr_n, 545u) * ((float)n - 0.001f)) : -1;
	int ms = (int)(0.5f * grid * 1000.0f);
	for (int k = 0; k < n; k++) {
		float x = (inv ? 2.0f * m[0] - m[k] : m[k]) + sh;
		while (x < 36.0f)                          /* (kept between C2 and C4) */
			x += 12.0f;
		while (x > 60.0f)
			x -= 12.0f;
		const int dg = deg_near(x);
		const float t = (float)ll_midi(eng, dg);
		const float ioi = k + 1 < n ? (float)(at[k + 1] - at[k]) * (1.0f / SR) : 2.0f * grid;
		const float step_s = clampf(mul * ioi, 0.15f, 3.5f);
		const float len = clampf(0.95f * step_s, 0.25f, 4.0f);
		const float a = (0.5f - 0.04f * (float)k) * snd[S_LD_LVL];
		if (k == orn_k && step_s > 0.4f) {         /* (the main note, its neighbour, the main held) */
			const float nb = (float)ll_midi(eng, dg + (h01((uint32_t)gr_n, 546u) < 0.6f ? 1 : -1));
			eq_add(T_RIBBON, t, 0.9f * a, 0.08f, -0.35f, ms);
			eq_add(T_RIBBON, nb, 0.8f * a, 0.08f, -0.35f, ms + 75);
			eq_add(T_RIBBON, t, a, len - 0.15f, -0.35f, ms + 150);
		} else
			eq_add(T_RIBBON, t, a, len, -0.35f, ms);
		ms += (int)(step_s * 1000.0f);
	}
	gr_cool = ms + 4000;
}
/* the lead's and comping's retriggers: at fast times the stutter, at slow the weave (v12b: a
 * function, so Geiger's tiers, which leave step() early, have them too) */
static void retrig(uint32_t st0, float stut_w, float weave_w)
{
	/* v6: faster times, wilder: the stutter, now and then */
	const float stut = stut_w * env_fast;
	if (stut > 0.25f && st_left <= 0 && st_g < 0.01f && h01(st0, 340u) < 0.3f * stut) {
		const float gs = grid * SR;
		int len = (int)(gs * (h01(st0, 341u) < 0.5f ? 0.5f : 0.25f));
		len = len < 480 ? 480 : len > 6000 ? 6000 : len;
		int left = (int)(gs * (h01(st0, 342u) < 0.6f ? 1.0f : 2.0f));
		if (left > STN - len - 200)
			left = STN - len - 200;
		st_len = len;
		st_left = left;
		st_from = st_pos - len;
		if (st_from < 0)
			st_from += STN;
		st_i = 0;
		st_fi = 0.0f;
		st_rate = 1.0f;
	}
	/* v8: slower times, the sequencer as strange as at x8: a beat or two of the lead and comping
	 * again at half speed (an octave down), at three quarters, or backwards, smeared */
	const float sl8 = weave_w * env_slow;
	if (sl8 > 0.5f && st_left <= 0 && st_g < 0.01f && h01(st0, 343u) < 0.18f * sl8) {
		int len = (int)(grid * SR * (h01(st0, 344u) < 0.5f ? 1.0f : 2.0f));
		len = len < 2400 ? 2400 : len > STN - 2400 ? STN - 2400 : len;
		const float u = h01(st0, 345u);
		st_rate = u < 0.45f ? 0.5f : u < 0.7f ? 0.75f : -0.6f;
		/* (v12b: the loop and its playing within the memory, as the x8 stutter's are: a loop
		 * nearly the memory's length, played up to three times as long, was written over
		 * while it played, and the write's seam clicked) */
		const float k = (h01(st0, 346u) < 0.5f ? 1.0f : 1.6f) / (st_rate < 0.0f ? -st_rate : st_rate);
		const int lmax = (int)((float)(STN - 600) / (1.0f + k));
		if (len > lmax)
			len = lmax;
		st_len = len;
		st_left = (int)((float)len * k);
		st_from = st_pos - len;
		if (st_from < 0)
			st_from += STN;
		st_fi = st_rate < 0.0f ? (float)(len - 2) : 0.0f;
	}
}

/* v12b, Geiger and the sequencer learning from each other (the page's own idea, asked for):
 * the old trick of the kit's tracks rotating, the first to the second to the third to the fourth
 * and round (Geiger's kick, snare, ratchet, zap; the sequencer's kick, snare, hat, clap),
 * for a bar or two every few, in Geiger as soon as time runs past x1; at x8 and at /8 in both,
 * the rotation, a round robin on every drum (each hit a touch apart in level and tune, as a
 * sampler's alternate takes) and the sequencer's synth retriggers in Geiger too */
static int rot_k, rr_on, rr_n[L_COMP];
/* (Geiger's: the kick, the snare, the ratchet, the zap; its hats keep the time: with them in the
 * round, the hats' sixteenths fell on the ratchet's crushed noise, 3-6 dB brighter above 8 kHz) */
static const int ROT3[4] = {L_KICK, L_SNARE, L_RIM, L_TOM};
static const int ROT14[4] = {L_KICK, L_SNARE, L_HAT, L_CLAP};
static const float RR_V[3] = {1.0f, 0.88f, 0.95f}, RR_T[3] = {1.0f, 1.025f, 0.98f};
static void swaps(const ll_out *o, uint32_t st0)
{
	const int hm = o->harmony;
	const int edge = (env_fast > 0.85f || env_slow > 0.85f) && (hm == 3 || hm == 14);
	rr_on = edge;
	if (hm != 3 && !edge) {
		rot_k = 0;
		return;
	}
	if (st0 & 15u)
		return;
	const uint32_t br = st0 >> 4;
	if (hm == 3 && env_fast > 0.15f) {
		/* every eight bars, its last one or two (two or three at x8) rotated */
		const uint32_t n = 8u, blk = br / n, in = br % n;
		const uint32_t m = (env_fast > 0.85f ? 2u : 1u) + (h01(blk, 612u) < 0.5f ? 1u : 0u);
		rot_k = in >= n - m && h01(blk, 611u) < 0.5f + 0.5f * env_fast ?
			1 + (env_fast > 0.85f ? (int)(blk % 3u) : 0) : 0;
	} else if (edge) {
		const uint32_t blk = br / 4u, in = br % 4u;
		rot_k = in >= 2u + (h01(blk, 613u) < 0.5f ? 1u : 0u) && h01(blk, 614u) < 0.6f ? 1 : 0;
	} else
		rot_k = 0;
}
/* the drum a hit lands on, rotated */
static int rot_lane(int d)
{
	if (!rot_k || !eng)
		return d;
	const int *t = eng->out.harmony == 3 ? ROT3 : ROT14;
	for (int i = 0; i < 4; i++)
		if (t[i] == d)
			return t[(i + rot_k) & 3];
	return d;
}

/* v15, umbrella as the Berlin School (asked: the Nyman scrapped, "full Berlin School", lower and
 * low-passed): a sequencer in sixteenths through the chord's root, third and fifth over two
 * octaves, low (its root under A2), a saw through the page's resonant low-pass, plucked; its
 * pattern dealt on arrival from five of the school's shapes (the octave bounce, a pedal root with
 * the tones leaping off it, a turn, up and down, threes against the bar), a step of it changed
 * now and then at a chord, now and then a new shape; its filter sweeping slowly over sixteen
 * bars, opening with the arc; accents on the one and the three. At the arc's height a second
 * sequence an octave up in eighths, softer, across the stereo (Tangerine Dream's layering); a
 * long low root under each bar. Slower times halve it to eighths. Umbrella counts eighths: the
 * second sixteenth of each waits in ny_q */
#define NYQ 12
static struct { int ms, kind; float m, vel, len, pan, br; } ny_q[NYQ];
/* v16 (asked: one voice five notes long, one seven, one sixteen, changing chords together, the
 * time division of each rotating, the filters sweeping from halfway through the bar into the
 * next, the accents making a groove): three sequencers on the chord's tones, low, middle and
 * high, each its own loop length running across the bar lines (Schulze's and Tangerine Dream's
 * interlocking sequences), each in sixteenths, eighths or dotted eighths, the three divisions
 * passed round every four bars; each one's filter opening from halfway through its cycle (one,
 * two, four bars) to the next downbeat and closing after it; the accents on three, three, two */
static int8_t bs_pat[3][16];
static float bs_t[9];
static int bs_init, bs_bar, bs_rot;
static uint32_t bs_seen = 0xFFFFFFFFu, bs_n[3];
static const int BS_LEN[3] = {5, 7, 16};
static const int8_t BS_P5[3][5] = {{0, 3, 0, 2, 1}, {0, 2, 3, 1, 2}, {0, 0, 2, 3, 4}};
static const int8_t BS_P7[3][7] = {{0, 2, 4, 3, 1, 5, 2}, {3, 2, 0, 1, 2, 4, 5}, {0, 1, 2, 4, 2, 1, 3}};
static const int8_t BS_PAT[5][16] = {
	{0, 3, 1, 3, 2, 3, 1, 3, 0, 3, 1, 3, 2, 4, 1, 3},
	{0, 0, 3, 0, 2, 0, 4, 0, 0, 0, 3, 0, 5, 0, 4, 2},
	{0, 2, 3, 2, 1, 2, 3, 5, 0, 2, 3, 2, 4, 3, 2, 1},
	{0, 1, 2, 3, 4, 3, 2, 1, 0, 1, 2, 3, 5, 4, 3, 2},
	{0, 3, 2, 0, 3, 2, 0, 3, 2, 0, 3, 2, 0, 4, 1, 3},
};
static const uint16_t BS_ACC = 0x4949u;        /* (sixteenths 0, 3, 6, 8, 11, 14: three, three, two) */
static void bs_pluck(int kind, float m, float vel, float len, float pan, float br)
{
	force_t = T_SAW;
	pulse_n = 1;                                   /* (a sequencer's notes cannot swell) */
	/* v18 (asked: "super loud when they come in"): how loud it is, by its brightness (the
	 * downbeat's accent at the top of its filter's cycle the most; the top voice, through the
	 * lead's chain, the loudest of them at a third of the others' velocity) */
	ent_loud = clampf((br - 5.0f) * (1.0f / 8.0f), 0.0f, 1.0f);
	const int i = note_on(kind, m, vel, len, pan, 0, br);
	sl[i].pluck = 0.55f;
	sl[i].amp = 1.05f * vel * vel * (1.0f - 0.35f * env_slow);
	glog(L_COMP, m, vel, len);
}
static void ny_reset(void)
{
	for (int k = 0; k < NYQ; k++)
		ny_q[k].ms = 0;
	bs_seen = 0xFFFFFFFFu;
	bs_init = 0;
	bs_bar = 0;
	bs_rot = 0;
	bs_n[0] = bs_n[1] = bs_n[2] = 0;
}
static void bs_deal(int v, uint32_t a)
{
	const float u = h01(a, 527u + (uint32_t)v);
	for (int k = 0; k < BS_LEN[v]; k++)
		bs_pat[v][k] = v == 0 ? BS_P5[(int)(u * 2.999f)][k] : v == 1 ? BS_P7[(int)(u * 2.999f)][k] :
			BS_PAT[(int)(u * 4.999f)][k];
}
static void berlin(const ll_out *o, uint32_t st, int every, int hushed, int degree)
{
	const float act = 0.5f + 0.5f * env_fast - 0.45f * env_slow;
	const int slow = act < 0.3f ? 2 : 1;           /* (slower: every division doubled) */
	const int e8 = (int)(st & 7u);                 /* the eighth in the bar */
	const float s16 = 0.5f * grid * (float)every;   /* a sixteenth, s */
	if (!bs_init) {
		for (int v = 0; v < 3; v++)
			bs_deal(v, hseed ^ o->chord_count);
		bs_init = 1;
	}
	if (bs_seen != o->chord_count && (e8 & 1) == 0) {
		bs_seen = o->chord_count;
		const float r = h01(o->chord_count, 522u);
		const int v = (int)(h01(o->chord_count, 523u) * 2.999f);
		if (r < 0.1f)                              /* (one voice a new shape) */
			bs_deal(v, o->chord_count * 7u + 1u);
		else if (r < 0.45f) {                      /* (a step of one changed) */
			const int k = 1 + (int)(h01(o->chord_count, 524u) * ((float)BS_LEN[v] - 1.001f));
			bs_pat[v][k] = (int8_t)(h01(o->chord_count, 525u) * 5.999f);
		}
	}
	/* the chord's root, third and fifth over three octaves, the root under A2 */
	for (int oc = 0; oc < 3; oc++)
		for (int k = 0; k < 3; k++)
			bs_t[3 * oc + k] = (float)ll_midi(eng, degree + 2 * k + 7 * oc) - 12.0f;
	while (bs_t[0] > 45.0f)
		for (int k = 0; k < 9; k++)
			bs_t[k] -= 12.0f;
	while (bs_t[0] < 33.0f)
		for (int k = 0; k < 9; k++)
			bs_t[k] += 12.0f;
	if (e8 == 0) {
		bs_bar++;
		if ((bs_bar & 3) == 1 && bs_bar > 1)
			bs_rot++;                              /* (the divisions passed round) */
	}
	if (hushed)
		return;
	const float sw = 0.5f - 0.5f * sinv((float)(bs_bar & 15) * (1.0f / 16.0f) + 0.25f);   /* (0 to 1 to 0, 16 bars) */
	const float ap = clampf(o->arc_p, 0.0f, 1.0f);
	const float br0 = (1.4f + 3.0f * sw) * (0.7f + 0.5f * ap);
	/* the long low root under each bar */
	if (e8 == 0 && snd[S_BS_LVL] > 0.01f) {
		const float m = bs_t[0] - 12.0f < 28.0f ? bs_t[0] : bs_t[0] - 12.0f;
		damp(bass_slot, bass_age);
		bass_slot = note_on(K_BASS, m, 0.7f, 15.0f * s16, 0.0f, 0, 0.6f);
		sl[bass_slot].amp *= 0.7f * snd[S_BS_LVL];
		bass_age = sl[bass_slot].age;
		glog(L_BASS, m, 0.7f, 15.0f * s16);
	}
	static const int DIV[3] = {1, 2, 3};
	static const int CYC[3] = {1, 2, 4};
	static const int KIND[3] = {K_ARPBASS, K_COMP, K_LEAD};
	static const float LVL[3] = {0.82f, 0.66f, 0.5f};
	for (int h = 0; h < 2; h++) {
		const int q16 = 2 * e8 + h;
		const uint32_t g16 = (uint32_t)(bs_bar > 0 ? bs_bar - 1 : 0) * 16u + (uint32_t)q16;
		const int acc = (BS_ACC >> q16) & 1;
		for (int v = 0; v < 3; v++) {
			const int dv = DIV[(v + bs_rot) % 3] * slow;
			if (g16 % (uint32_t)dv)
				continue;
			if (v == 2 && ap < 0.25f && act < 0.55f && (g16 & 1u))
				continue;                          /* (the top thinner while the arc is low) */
			const int j = bs_pat[v][bs_n[v] % (uint32_t)BS_LEN[v]];
			bs_n[v]++;
			const float m = bs_t[(j < 6 ? j : 5) + 3 * (v == 2 ? 1 : 0)] + (v == 1 ? 12.0f : 0.0f);
			/* its filter: up from halfway through its cycle to the next downbeat, then down */
			const int T = 16 * CYC[v], p = (int)(((uint32_t)(bs_bar > 0 ? bs_bar - 1 : 0) % (uint32_t)CYC[v]) * 16u) + q16;
			const float fe = p >= T / 2 ? (float)(p - T / 2) / (float)(T / 2) :
				p < T / 8 ? 1.0f - (float)p / (float)(T / 8) : 0.0f;
			const float b = br0 * (0.8f + 2.6f * fe * fe) * (acc ? 1.2f : 1.0f);
			const float vel = LVL[v] * ((acc ? 0.9f : (q16 & 1) ? 0.5f : 0.62f) + 0.06f * h01(g16, 526u + (uint32_t)v)) *
				(v == 2 ? 0.75f + 0.25f * ap : 1.0f);
			const float len = clampf(0.6f * s16 * (float)dv, 0.05f, 0.8f);
			const float pan = v == 0 ? -0.1f : v == 1 ? ((bs_n[v] & 1u) ? 0.35f : 0.15f) : ((bs_n[v] & 1u) ? -0.5f : 0.5f);
			if (!h)
				bs_pluck(KIND[v], m, vel, len, pan, b);
			else
				for (int k = 0; k < NYQ; k++)
					if (ny_q[k].ms <= 0) {
						ny_q[k].ms = (int)(s16 * 1000.0f) > 1 ? (int)(s16 * 1000.0f) : 1;
						ny_q[k].kind = KIND[v];
						ny_q[k].m = m;
						ny_q[k].vel = vel;
						ny_q[k].len = len;
						ny_q[k].pan = pan;
						ny_q[k].br = b;
						break;
					}
		}
	}
}

/* v18, the score review's rules 4 and 6 (embers, fog, lamplight; asked): the upright patient,
 * and going somewhere.
 * - Every chord gets a first note the moment it comes (whatever the step): its root 84 % of the
 *   time, else its third or fifth.
 * - On one when the chord holds: again only now and then (the activity squared); lamplight's
 *   bar lines (below) every bar.
 * - On three (a strong beat): the fifth (0.6), a scale step toward the next chord's root (0.3,
 *   where it fits the chord), or the root; under a low lead the fifth goes below the root.
 * - A note outside the chord only on the last eighth before the chord moves: a semitone under
 *   the new root (0.6), a semitone over it or a tone under, an eighth long, into it.
 * - Lamplight (three chords, the bass must move): one of five bar lines, kept two bars (root
 *   held; root and fifth; root and a step toward the next; root twice; root, fifth and always
 *   the step in), never the old line cliche's semitones held half a bar. */
static void r18_bass(const ll_out *o, uint32_t st, int s8b, float act, int hushed, int every, int degree)
{
	const int h = o->harmony;
	/* (the upright's roots no higher than A2: lamplight's C3 left its trumpet no room over it) */
	float oct = voice_shift(0);
	while ((float)ll_midi(eng, degree - 7) + oct > 45.0f)
		oct -= 12.0f;
	const float root = (float)ll_midi(eng, degree - 7) + oct;
	const int fresh = nb_seen != o->chord_count;
	const int moving = o->gchord && o->next_root > -99 && o->next_root != o->chord_root;
	const int lpat = (int)(h01(st >> 4, 380u) * 4.999f);   /* (lamplight's line, two bars) */
	/* the lead now (for the fifth on three: never within a minor seventh of it) */
	const int lead_on = (int32_t)(mel_end - smp_clk) > 0 && mel_hn > 0;
	const float lead = lead_on ? (float)mel_hist[(mel_hn - 1) % 6] : 127.0f;
	float m = root, len = 7.2f, vel = 0.0f;
	int play = 0, approach = 0;
	if (fresh) {
		const float u = h01(st, 381u);
		play = 1;
		m = u < 0.84f ? root : (float)ll_midi(eng, degree - 7 + (u < 0.92f ? 2 : 4)) + oct;
		if (m + 10.0f > (h == 12 ? 53.0f : 46.0f) && m - 12.0f >= 28.0f)
			m -= 12.0f;                              /* (under the lead's floor, as the fifth on three) */
		if (m + 10.0f > lead)
			m = root;
		vel = 0.75f + 0.15f * h01(st, 93u);
	} else if (hushed) {
		return;
	} else if (s8b == 0) {
		play = h == 12 ? 1 : h01(st, 97u) < act * act;
		vel = 0.7f + 0.15f * h01(st, 93u);
	} else if (s8b == 4) {
		if (h == 12)
			play = lpat != 0;
		else if (h == 9)
			play = act > 0.55f && h01(st, 97u) < 0.2f;
		else
			play = act > 0.45f && h01(st, 97u) < act;
		len = 3.6f;
		vel = 0.55f + 0.15f * h01(st, 93u);
		const float u = h == 12 ? (lpat == 2 ? 0.7f : lpat == 3 ? 0.95f : 0.1f) : h01(st, 98u);
		const float fifth = (float)ll_midi(eng, degree - 7 + 4) + oct;
		/* (the fifth above the root only where it is a minor seventh under the lead's lowest
		 * note, the instrument's: rule 3's floor; else the fifth below) */
		const float lfl = h == 12 ? 53.0f : 46.0f;
		m = fifth + 10.0f > lead || fifth + 10.0f > lfl || h01(st, 383u) < 0.3f ? fifth - 12.0f : fifth;
		if (m < 28.0f)
			m += 12.0f;
		if (u >= 0.6f && u < 0.9f && moving) {
			float t = (float)(o->key + o->next_root);
			while (t - root > 6.0f)
				t -= 12.0f;
			while (root - t > 6.0f)
				t += 12.0f;
			/* (the step toward it where it is a chord tone (the third, the seventh): a note off
			 * the chord held through beat three is the half-bar semitone the review heard) */
			const int dir = t > root ? 1 : -1;
			for (int k = 1; k <= 2; k++) {
				const int dg = dir * k;
				const int pc = ((ll_midi(eng, degree + dg) % 12) + 12) % 12;
				int ct = 0;
				for (int c = 0; c < 7; c += 2)
					ct |= pc == ((ll_midi(eng, degree + c) % 12) + 12) % 12;
				const float pass = (float)ll_midi(eng, degree - 7 + dg) + oct;
				if (ct && pass + 10.0f <= lead && (dg == 2 || dg == -1 || dg == -2)) {
					m = pass;
					break;
				}
			}
		} else if (u >= 0.9f)
			m = root;
	} else if (s8b == 7 && moving && o->chord_steps > 0.5f * (float)every &&
		o->chord_steps <= 1.5f * (float)every &&
		h01(st, 94u) < (h == 12 ? (lpat == 4 ? 1.0f : 0.6f) : 0.4f + 0.3f * act)) {
		float t = (float)(o->key + o->next_root);
		while (t - root > 6.0f)
			t -= 12.0f;
		while (root - t > 6.0f)
			t += 12.0f;
		const float u = h01(st, 382u);
		m = u < 0.6f ? t - 1.0f : u < 0.8f ? t + 1.0f : t - 2.0f;
		play = 1;
		approach = 1;
		vel = 0.55f + 0.1f * h01(st, 93u);
	}
	if (!play)
		return;
	if (fresh)
		nb_seen = o->chord_count;
	vel *= PVEL[P_BRUSH][L_BASS];
	const float bl = approach ? 0.9f * (float)every : len * (1.0f + env_slow) * (float)every;
	damp(bass_slot, bass_age);
	bass_slot = note_on(K_BASS, m, vel, bl * grid, 0.0f, 0, 1.0f);
	sl[bass_slot].amp *= 0.8f * snd[S_BS_LVL];
	bass_age = sl[bass_slot].age;
	glog(L_BASS, m, vel, bl * grid);
}

/* v18, the score review on monolith (asked): its doom line kept (a step of a falling or turning
 * line each bar, never the last bar's note, sparse as before: six downbeats in ten), but the
 * floor first: every chord's first note its root, the moment the chord comes; a bar's line note
 * off the chord (its flat sixth, its fourth) moved to beat three, the downbeat taking the chord
 * tone beside it */
static void r18_doom(const ll_out *o, uint32_t st, int stp, int every, int degree, int glue)
{
	static const int8_t LINE[4][4] = {{0, -1, -2, -3}, {0, 4, 3, -1}, {0, -3, -2, -1}, {0, 2, -1, -3}};
	const int s8 = stp & 7;
	const int fresh = nb_seen != o->chord_count;
	int deg = 0, play = 0;
	float len = 7.0f;
	if (fresh) {
		play = 1;
		r18_doff = 99;
	} else if (glue) {
		return;
	} else if (s8 == 0) {
		const int L = (int)(h01(st >> 5, 94u) * 3.999f);
		int d = LINE[L][(st >> 3) & 3u];
		if (d == r18_dlast)
			d = d == 0 ? 4 : 0;
		r18_dlast = d;
		const int dm = ((d % 7) + 7) % 7;
		r18_doff = 99;
		if (dm == 1 || dm == 3 || dm == 5) {          /* (off the chord: to beat three) */
			r18_doff = d;
			d += 1;                                   /* (the flat sixth to the seventh, the fourth to the fifth) */
		}
		deg = d;
		play = h01(st, 384u) < 0.6f;
		if (!play)
			r18_doff = 99;
	} else if (s8 == 4 && r18_doff != 99) {
		deg = r18_doff;
		r18_doff = 99;
		play = h01(st, 385u) < 0.7f;
		len = 3.5f;
	}
	if (!play)
		return;
	if (fresh)
		nb_seen = o->chord_count;
	const float m = (float)ll_midi(eng, degree + deg - 7) + voice_shift(0);
	const float vel = 0.9f * (s8 == 4 ? 0.8f : 1.0f) * (0.9f + 0.2f * h01(st, 300u + (uint32_t)L_BASS));
	/* (the note off the chord no longer than its half bar, the slow time's stretch not on it) */
	const float bl = len * (s8 == 4 ? 1.0f : 1.0f + env_slow) * (float)every;
	damp(bass_slot, bass_age);
	bass_slot = note_on(K_BASS, m, vel, bl * grid, 0.0f, 0, 1.0f);
	sl[bass_slot].amp *= 0.8f * snd[S_BS_LVL];
	bass_age = sl[bass_slot].age;
	glog(L_BASS, m, vel, bl * grid);
}

static void step(const ll_event *ev)
{
	const uint32_t st0 = (uint32_t)ev->value;
	if (ev->gap > 0.0f)
		grid = ev->gap;
	since_step = 0;
	cur_st = st0;
	if (!eng)
		return;
	const ll_out *o = &eng->out;
	crk_step(st0);
	if (snd[S_TWINKLE] > 0.05f && env_slow > 0.45f && tw_left <= 0 && h01(st0, 393u) < 0.008f)
		tw_start(100);                             /* (v8: off-world's twinkles, now and then) */
	/* slower times: the groove at the engine's pace (half, quarter time); the vamp at half */
	int every = o->every > 1 ? o->every : 1;
	if (arr_half && every < 2)
		every = 2;
	if (st0 % (uint32_t)every)
		return;
	const uint32_t st = st0 / (uint32_t)every;
	const int stp = (int)(st & 15u);
	const int bar = o->bar_len > 0 ? o->bar_len : 8;
	const int pos = (int)(st0 % (uint32_t)bar);
	swaps(o, st0);
	if (o->harmony == 3 && rr_on)                  /* (Geiger at x8 and /8: the sequencer's retriggers) */
		retrig(st0, 1.0f, 1.0f);
	/* the drop: out until asked back, then a fill over the half bar before the next bar */
	const int s8 = (int)(st & 7u);
	fill_step = grid * (float)every;
	int landing = 0;
	if (drop_st == 2 && s8 == 4)
		drop_st = 3;
	else if (drop_st == 3 && s8 == 0) {
		drop_st = 0;
		landing = 1;
	}
	if (drop_st == 1 || drop_st == 2)
		return;
	if (drop_st == 3) {
		fill(s8, ev->degree);
		return;
	}
	/* the song's glue: stop time and kime are the band's hits, nothing between */
	if (arr_glue == LL_GLUE_STOP || arr_glue == LL_GLUE_KIME) {
		if (arr_glue == LL_GLUE_STOP ? pos == 0 : kime_on(bar, pos))
			band_hit(ev->degree, pos == 0 ? 1.0f : 0.8f);
		seen_sec = arr_sec;
		return;
	}
	/* a new section: a crash on its downbeat; its last chord's last four steps: a fill */
	if (arr_song && arr_sec != seen_sec) {
		seen_sec = arr_sec;
		landing = 1;
	}
	if (arr_song && o->sec_last && o->chord_steps <= 4.0f * (float)every && o->chord_steps > 0.0f &&
		arr_glue != LL_GLUE_WASH) {
		const int k = 8 - (int)(o->chord_steps / (float)every + 0.5f);
		if (k >= 4 && k <= 7) {
			fill(k, ev->degree);
			return;
		}
	}
	if (landing && snd[S_DR_LVL] > 0.01f) {    /* in: a kick and an open hat for a crash */
		drum_hit(L_KICK, 1.0f);
		drum_hit(L_OHAT, 0.9f);
		dr[L_OHAT].dec = decay(0.5f);
		glog(L_KICK, 0.0f, 1.0f, 0.0f);
		glog(L_OHAT, 0.0f, 0.9f, 0.0f);
	}
	/* v8: room tone faster: the hum finds a melody, a note now and then, gliding a step or
	 * two along the mode from the last */
	if (snd[S_HUM_MEL] > 0.05f && env_fast > 0.15f && --hum_wait <= 0) {
		hum_wait = 2 + (int)(h01(st0, 370u) * 2.999f);
		if (h01(st0, 371u) < 0.35f + 0.5f * env_fast) {
			const float u = h01(st0, 372u);
			hum_deg += u < 0.3f ? -1 : u < 0.6f ? 1 : u < 0.75f ? -2 : u < 0.9f ? 2 : 0;
			hum_deg = hum_deg < -2 ? -1 : hum_deg > 6 ? 5 : hum_deg;
			const float m = (float)ll_midi(eng, ev->degree + hum_deg);
			const int i = note_on(K_LEAD, m, 0.5f, 2.6f * grid, 0.15f * (float)(hum_deg & 1 ? 1 : -1), 0, 0.8f);
			sl[i].amp = 0.12f * snd[S_HUM_MEL] * env_fast * snd[S_LD_LVL];
		}
	}
	/* v8: the distant hammer: now and then a few knocks, three to a group, three of them in
	 * the time of the room's four beats: a rhythm, hidden */
	if (snd[S_HAMMER] > 0.05f && hm_left <= 0 && h01(st0, 380u) < 0.06f * snd[S_HAMMER]) {
		const float u = h01(st0, 381u);
		hm_left = u < 0.5f ? 3 : u < 0.8f ? 6 : 4;
		hm_iv = (int)(grid * (4.0f / 3.0f) * 1000.0f);
		hm_iv = hm_iv < 250 ? hm_iv * 2 : hm_iv > 1600 ? hm_iv / 2 : hm_iv;
		hm_next = (int)(h01(st0, 382u) * 300.0f);
		hm_k = 0;
	}
	/* v8: Geiger's tiers */
	if (o->harmony == 3 && (o->tier > 0 || tier_was > 0) && snd[S_DR_LVL] > 0.01f) {
		if (o->tier != tier_was) {
			const int was = tier_was;
			tier_was = o->tier;
			tier_st0 = st;
			/* v11: between two tiers, half the time a bar of glue first: the downbeat, a wash
			 * swelling away and a zap, a ratchet into the landing */
			if (o->tier > 0 && was > 0 && h01(st, 334u) < 0.5f) {
				gg_left = bar;
				tier_st0 = st + (uint32_t)bar;
			} else if (o->tier > 0) {
				drum_hit(L_KICK, 1.0f);                 /* (the new tier lands: kick and a crash) */
				drum_hit(L_OHAT, 0.7f);
				dr[L_OHAT].dec = decay(0.4f);
				glog(L_KICK, 0.0f, 1.0f, 0.0f);
				glog(L_OHAT, 0.0f, 0.7f, 0.0f);
				return;
			}
		}
		if (gg_left > 0 && o->tier > 0) {
			gg_left--;
			if (pos == 0) {
				drum_hit(L_KICK, 0.8f);
				drum_hit(L_OHAT, 0.4f);
				dr[L_OHAT].dec = decay(1.4f);
				drum_hit(L_TOM, 0.6f);
				glog(L_KICK, 0.0f, 0.8f, 0.0f);
				glog(L_OHAT, 0.0f, 0.4f, 0.0f);
			} else if (pos == bar - 2) {
				drum_hit(L_RIM, 0.85f);
				glog(L_RIM, 0.0f, 0.85f, 0.0f);
			}
			if (gg_left == 0) {
				drum_hit(L_KICK, 1.0f);
				drum_hit(L_OHAT, 0.7f);
				dr[L_OHAT].dec = decay(0.4f);
			}
			return;
		}
		if (o->tier > 0) {
			/* the bar before a change: the hats and the bass out for its second half */
			const int leaving = o->tier_next != o->tier && pos >= bar / 2;
			const uint32_t k = st - tier_st0;
			if (leaving && pos == bar - 1 && snd[S_GKIT] >= 0.5f) {
				drum_hit(L_RIM, 0.9f);                  /* (v9: a ratchet into the new tier) */
				glog(L_RIM, 0.0f, 0.9f, 0.0f);
			}
			/* v11: the rule of three in the tiers: each fourth bar, most times, turns: a bar of
			 * glue (the downbeat and a wash), the kick and bass out (the clicks alone), or the
			 * ratchets doubled */
			const uint32_t kb = k / (uint32_t)bar;
			int gt = -1;
			if ((kb & 3u) == 3u && !leaving && h01(kb >> 2, 335u + (uint32_t)o->tier) < 0.65f)
				gt = (int)(h01(kb >> 2, 336u) * 2.999f);
			if (gt == 0 && pos != 0) {
				if (pos == bar - 1) {
					drum_hit(L_RIM, 0.8f);
					glog(L_RIM, 0.0f, 0.8f, 0.0f);
				}
				return;
			}
			if (gt == 0) {
				drum_hit(L_KICK, 0.85f);
				drum_hit(L_OHAT, 0.4f);
				dr[L_OHAT].dec = decay(1.2f);
				glog(L_KICK, 0.0f, 0.85f, 0.0f);
				return;
			}
			if (gt == 2 && (pos & 3) == 2 && snd[S_GKIT] >= 0.5f) {
				drum_hit(L_RIM, 0.6f);
				glog(L_RIM, 0.0f, 0.6f, 0.0f);
			}
			for (int i = 0; i < TL_N; i++) {
				const tlane *t = &TIER[o->tier][i];
				if (!t->len || !((t->mask >> (k % t->len)) & 1u))
					continue;
				if (leaving && (t->lane == L_HAT || t->lane == L_OHAT || t->lane == L_BASS))
					continue;
				if (gt == 1 && (t->lane == L_KICK || t->lane == L_BASS))
					continue;
				const float vel = t->vel * (0.85f + 0.3f * h01(st, 360u + (uint32_t)i)) *
					((k % t->len) == 0 ? 1.0f : 0.85f);
				if (t->lane == L_BASS) {
					if (snd[S_BS_LVL] < 0.01f)
						continue;
					int deg;
					float len;
					bass_line(P_GLITCH, st, &deg, &len);
					const float m = (float)ll_midi(eng, ev->degree + deg - 7) + voice_shift(0);
					damp(bass_slot, bass_age);
					bass_slot = note_on(K_BASS, m, vel, 1.2f * grid, 0.0f, 0, 1.0f);
					sl[bass_slot].amp *= 0.8f * snd[S_BS_LVL];
					bass_age = sl[bass_slot].age;
					glog(L_BASS, m, vel, 1.2f * grid);
					continue;
				}
				if (t->lane == L_RIM || t->lane == L_TOM)
					dr[t->lane].f0 = mtof((float)ll_midi(eng, ev->degree + (int)(k % 5u)) +
						(t->lane == L_RIM ? 24.0f : -12.0f));
				drum_hit(t->lane, vel);
				glog(t->lane, 0.0f, vel, 0.0f);
			}
			return;
		}
	}
	if (o->harmony != 3) {
		tier_was = 0;
		gg_left = 0;
	}
	float pw[NPAT] = {snd[S_PAT_FOUR], snd[S_PAT_CITY], snd[S_PAT_JAZZ], snd[S_PAT_DOOM],
		snd[S_PAT_BREAK], snd[S_PAT_DUB], snd[S_PAT_GLITCH], snd[S_PAT_HEART], snd[S_PAT_BRUSH],
		snd[S_PAT_CITYD]};
	if (o->harmony == 15 && o->world == 0 && o->dusk > 0.01f) {
		/* v8: full bloom's dusk: the brushes coming in under city pop as it slows */
		pw[P_BRUSH] += 0.8f * o->dusk;
		pw[P_CITY] *= 1.0f - 0.55f * o->dusk;
		pw[P_CITYD] *= 1.0f - 0.55f * o->dusk;
	}
	if (arr_sec == SG_BRIDGE && o->harmony == 15) {   /* full bloom's bridge: city pop D */
		pw[P_CITYD] += arr_sw * pw[P_CITY];
		pw[P_CITY] *= 1.0f - arr_sw;
	}
	/* the phrase (four bars): a dropout bar drawn at its start */
	const int bar16 = bar == 16 ? 16 : 8;
	bar_steps = bar16;
	const int pb = (int)((st / (uint32_t)bar16) & 3u);
	/* v8: Glag's noir (embers, umbrella, fog, lamplight, full bloom's noir) and the dub */
	const int noir = o->harmony == 1 || o->harmony == 9 || o->harmony == 12 ||   /* (v11: umbrella city pop) */
		(o->harmony == 15 && o->world == 1);
	const int dub = o->harmony == 5 || o->harmony == 13;   /* (v8: dripping; submerged its dub glues) */
	if (!dub) {
		dub_mode = -1;
		dub_ks = 0.0f;
	}
	if (st % (uint32_t)(4 * bar16) == 0u) {
		/* v8: the held breath: a bar of the phrase where the band waits (the noir: only the
		 * brush's circle on the one; the dub: the band's downbeat, then the echo alone) */
		hush_bar = -1;
		if (dub) {
			dub_mode = (int)(h01(st, 320u) * 3.999f);
			dub_riff = (int)(h01(st, 321u) * 3.999f);
			dub_ks = dub_mode >= 2 ? 1.6f : dub_mode == 0 ? 0.6f : 0.25f;
			dub_ride = o->harmony == 5 && h01(st, 322u) < 0.45f ? (h01(st, 323u) < 0.6f ? 2 : 1) : -1;
		}
		if ((noir || dub) && !arr_song && h01(st, 305u) < (dub ? (o->harmony == 5 ? 0.5f : 0.4f) : 0.35f * (1.2f - 0.6f * o->arc)))
			hush_bar = h01(st, 306u) < 0.7f ? 3 : 1;
		drop_bar = -1;
		drop_lanes = 0;
		if (!arr_song && h01(st, 300u) < 0.45f * o->arc && h01(st, 303u) > 0.1f) {
			const float u = h01(st, 302u);
			drop_bar = h01(st, 301u) < 0.75f ? 3 : 2;
			drop_lanes = u < 0.4f ? (uint16_t)(1u << L_KICK) :
				u < 0.75f ? (uint16_t)((1u << L_HAT) | (1u << L_OHAT) | (1u << L_RIDE)) :
				(uint16_t)((1u << L_KICK) | (1u << L_SNARE) | (1u << L_CLAP) | (1u << L_RIM) |
					(1u << L_TOM) | (1u << L_BRUSH));
		}
	}
	const float stut = clampf(snd[S_STUTTER], 0.0f, 1.0f) * env_fast;
	retrig(st0, clampf(snd[S_STUTTER], 0.0f, 1.0f), clampf(snd[S_WEAVE], 0.0f, 1.0f));
	if (o->wglue > 0 && o->wglue < 3 && snd[S_DR_LVL] > 0.01f) {
		if (pos == 0) {
			/* (v9: the glue's wash, a cymbal swelling away; v10: under brushes the brush's
			 * slow circle and a soft ride; in the dub the snare thrown into the echo) */
			if (snd[S_BRUSH] >= 0.5f) {
				dr[L_BRUSH].len = 4.0f * grid * SR;
				drum_hit(L_BRUSH, 0.7f);
				drum_hit(L_RIDE, 0.3f);
				glog(L_BRUSH, 0.0f, 0.7f, 0.0f);
			} else if (o->harmony == 5 || o->harmony == 13) {
				dub_ks = 1.6f;
				drum_hit(L_SNARE, 0.75f);
				glog(L_SNARE, 0.0f, 0.75f, 0.0f);
			} else if (snd[S_GKIT] >= 0.5f) {         /* (v11: Geiger's: a zap and a ratchet) */
				drum_hit(L_TOM, 0.6f);
				drum_hit(L_OHAT, 0.35f);
				dr[L_OHAT].dec = decay(1.2f);
				glog(L_TOM, 0.0f, 0.6f, 0.0f);
			} else {
				drum_hit(L_OHAT, 0.45f);
				dr[L_OHAT].dec = decay(1.6f);
				drum_hit(L_RIDE, 0.5f);
				glog(L_OHAT, 0.0f, 0.45f, 0.0f);
			}
		}
		if (o->wglue == 1 && pos >= bar - 4) {     /* (and its fill, into the next world) */
			fill(4 + pos - (bar - 4), ev->degree);
			return;
		}
	}
	const int in_two = o->harmony == 15 && o->world == 1;
	const int hushed = pb == hush_bar;
	hush_now = hushed && (noir || dub);
	dub_fb_t = o->harmony != 5 ? 0.0f : hushed ? 0.14f : pb == dub_ride ? 0.1f : 0.0f;
	/* v11: the rule of three: in Geiger (below its tiers), dripping, submerged and the
	 * sequencer, most phrases' fourth bar turns: 0 thinned to the kick's downbeats and a fill,
	 * 1 a glue (the downbeat and a wash, then a fill), 2 half time. Submerged mostly glues */
	turn_now = -1;
	if (!arr_song && o->wglue == 0 && pb == 3 && pb != drop_bar && !hushed &&
		(o->harmony == 3 || o->harmony == 5 || o->harmony == 13 || o->harmony == 14)) {
		const uint32_t ph = st / (uint32_t)(4 * bar16);
		if (h01(ph, 330u) < (o->harmony == 13 ? 0.6f : 0.7f)) {
			const float u = h01(ph, 331u);
			turn_now = o->harmony == 13 ? (u < 0.75f ? 1 : 0) : o->harmony == 5 ? (u < 0.5f ? 0 : 1) :
				(u < 0.4f ? 0 : u < 0.7f ? 1 : 2);
		}
	}
	/* v18, the review's check 11 on submerged (asked): at the slow times its ostinato skipped
	 * the downbeats the chord moved on: now the root there, the ostinato on from the next step */
	int sub_hit = 0;
	if (o->harmony == 13 && snd[S_BS_LVL] > 0.01f && nb_seen != o->chord_count) {
		nb_seen = o->chord_count;
		const float m = (float)ll_midi(eng, ev->degree - 7) + voice_shift(0);
		const float bl = 2.6f * (1.0f + env_slow) * (float)every;
		damp(bass_slot, bass_age);
		bass_slot = note_on(K_BASS, m, 0.85f, bl * grid, 0.0f, 0, 1.0f);
		sl[bass_slot].amp *= 0.8f * snd[S_BS_LVL];
		bass_age = sl[bass_slot].age;
		glog(L_BASS, m, 0.85f, bl * grid);
		sub_hit = 1;
	}
	if (turn_now >= 0 && snd[S_DR_LVL] > 0.01f) {
		const int tp = (int)(st % (uint32_t)bar16);
		if (turn_now == 1 && tp == 0) {
			if (dub) {
				dub_ks = 1.6f;
				drum_hit(L_SNARE, 0.7f);
				glog(L_SNARE, 0.0f, 0.7f, 0.0f);
			} else if (snd[S_GKIT] >= 0.5f) {
				drum_hit(L_TOM, 0.6f);
				glog(L_TOM, 0.0f, 0.6f, 0.0f);
			} else {
				drum_hit(L_OHAT, 0.4f);
				dr[L_OHAT].dec = decay(1.4f);
				glog(L_OHAT, 0.0f, 0.4f, 0.0f);
			}
		}
		if (turn_now <= 1 && tp >= bar16 - 4) {
			fill(4 + tp - (bar16 - 4), ev->degree);
			return;
		}
	}
	if (o->harmony == 5 && snd[S_BS_LVL] > 0.01f && !(hushed && (stp & 7))) {
		/* v8: dripping's bass: the section's riff, each note held to the next; out for the
		 * section's last half bar (Glag's drop), back on the one */
		const int sec_pos = (int)(st % (uint32_t)(4 * bar16));
		/* (v11: in a turning bar, another riff, or the downbeat alone) */
		const int rf = turn_now == 0 ? (dub_riff + 2) & 3 : dub_riff;
		const int d = turn_now == 1 && stp ? R_ : DUB_RIFF[rf][stp];
		if (d != R_ && sec_pos < 4 * bar16 - 4) {
			int gap = 1;
			while (gap < 8 && DUB_RIFF[rf][(stp + gap) & 15] == R_)
				gap++;
			const float len = ((float)gap * 0.9f) * (1.0f + env_slow) * (float)every;
			/* (v20, asked: softer and not the same every hit: the level, the attack, the
			 * brightness and the saturation each drawn per note) */
			const float vel = ((stp & 7) == 0 ? 0.8f : 0.62f) * (0.75f + 0.4f * h01(st, 87u));
			float m = (float)ll_midi(eng, ev->degree + d - 7) + voice_shift(0);
			/* (v16, asked, after Jah Shaka: the bass low, the sub, never up in the high
			 * registers: folded into E1 to G2) */
			while (m > 43.0f)
				m -= 12.0f;
			while (m < 28.0f)
				m += 12.0f;
			/* (v18, asked: an octave lower again: C1 to B1, 33-62 Hz; a note that would go under
			 * C1 stays where it was. The fuzz a touch harder (0.12 to 0.22) so its overtones
			 * carry it on small speakers) */
			if (m - 12.0f >= 24.0f)
				m -= 12.0f;
			damp(bass_slot, bass_age);
			bass_att_add = 0.008f + 0.05f * h01(st, 88u);
			bass_slot = note_on(K_BASS, m, vel, len * grid, 0.0f, 0, 0.45f + 0.45f * h01(st, 89u));
			bass_att_add = 0.0f;
			sl[bass_slot].fzv = 0.15f + 0.45f * h01(st, 90u);
			sl[bass_slot].amp *= 0.8f * snd[S_BS_LVL];
			if (snd[S_DUB_THROW] > 0.01f && h01(st, 99u) < ((stp & 7) ? 0.4f : 0.12f) *
				(dub_mode >= 2 ? 1.5f : 1.0f) * snd[S_DUB_THROW])
				sl[bass_slot].thr = 1.4f * snd[S_DUB_THROW];
			bass_age = sl[bass_slot].age;
			glog(L_BASS, m, vel, len * grid);
		}
	}
	if (o->harmony == 5 && !hushed && dub_spin_left == 0 && pb == 3 && (st % (uint32_t)bar16) == 0u &&
		h01(st, 386u) < 0.4f) {
		dub_spin = h01(st, 387u) < 0.6f ? 1.5f : 0.667f;   /* (v18: the tape spun, see control) */
		dub_spin_left = (int)(0.5f * (float)bar16 * grid * (float)every * 1000.0f);   /* (ms) */
	}
	if (o->harmony == 5 && snd[S_DR_LVL] > 0.01f) {
		/* v16, after Jah Shaka: the steppers section, a kick on every beat under the one drop;
		 * now and then a siren at a phrase's start, whooping into the echo */
		if (dub_mode == 0 && !hushed && (stp & 3) == 0 && !((PAT[P_DUB][L_KICK] >> stp) & 1) &&
		    dr[L_KICK].env < 0.05f) {
			kick_soft = 1;                         /* (felt, no click: a thud under the one drop) */
			drum_hit(L_KICK, 0.78f);
			glog(L_KICK, 0.0f, 0.75f, 0.0f);
		}
		if (st % (uint32_t)(4 * bar16) == 2u && sn_t <= 0.0f && h01(st, 331u) < 0.3f) {
			sn_t = 0.001f;
			sn_len = (h01(st, 332u) < 0.5f ? 1.0f : 2.0f) * (float)bar16 * grid * (float)every;
			sn_f = mtof((float)ll_midi(eng, ev->degree + 7) + 12.0f);
			sn_rate = h01(st, 333u) < 0.5f ? 1.0f / (2.0f * grid * (float)every) : 1.0f / (grid * (float)every);
		}
	}
	if (o->harmony == 4 && !(arr_glue == LL_GLUE_STOP || arr_glue == LL_GLUE_KIME))
		berlin(o, st, every, hushed, ev->degree);
	if (noir) {
		/* v8: Glag's upright in the noir (upright_step): the root on the one when the chord
		 * has moved (else now and then), held most of the bar; on three, only when it is
		 * busier, the fifth, a passing note or the root; walking into a chord due. Bohren's
		 * (embers, fog) the slowest. Glag's Rhodes (rhodes_step): the chord on the one when
		 * it moves, now and then again; on three a softer touch, now and then */
		const int s8b = stp & 7;
		const float act = clampf((0.22f + 0.6f * o->arc) * (o->harmony == 1 || o->harmony == 9 ? 0.8f :
			o->harmony == 12 ? 0.5f : 1.0f), 0.0f, 1.0f);   /* (v9: lamplight sparest) */
		const int fresh_b = nb_seen != o->chord_count, fresh_c = nc_seen != o->chord_count;
		const int r18 = o->harmony == 1 || o->harmony == 9 || o->harmony == 12;
		if (r18 && snd[S_BS_LVL] > 0.01f)
			r18_bass(o, st, stp & 7, act, hushed, every, ev->degree);
		if (!r18 && snd[S_BS_LVL] > 0.01f && !(hushed && s8b != 0) && (s8b == 0 || s8b == 4)) {
			int play = 0, deg = 0;
			float len = 7.2f;
			if (s8b == 0)
				play = fresh_b || h01(st, 97u) < act * act;
			else if (act > 0.45f && h01(st, 97u) < act) {
				play = 1;
				len = 3.6f;
				deg = h01(st, 98u) < 0.5f ? 4 : h01(st, 96u) < 0.4f ? (h01(st, 95u) < 0.5f ? 1 : -1) : 0;
			}
			if (hushed)
				play = fresh_b;
			/* v11, fog: Glag's upright as it plays at an eighth of the time, sparse and pretty
			 * at every time: the root when the chord moves, let ring; the fifth on three only
			 * now and then, when it is busiest */
			if (o->harmony == 9) {
				play = s8b == 0 ? fresh_b : act > 0.55f && h01(st, 97u) < 0.2f;
				deg = s8b == 4 ? 4 : 0;
				len = s8b == 4 ? 3.6f : 7.2f;
			}
			/* v11, lamplight: the line cliche (Glag's, the noir's): the root when the chord
			 * moves, then each half bar a semitone down while it holds: root, major seventh,
			 * seventh, sixth */
			int lc = 0;
			if (o->harmony == 12) {
				if (s8b == 0 && fresh_b) {
					lc_k = 0;
					lc_cc = o->chord_count;
					play = 1;
				} else if (lc_cc == o->chord_count && lc_k < 3 && o->chord_steps > 1.5f * (float)every) {
					lc_k++;
					play = 1;
					lc = lc_k;
				} else
					play = 0;
				deg = 0;
				len = 3.8f;
			}
			if (play) {
				nb_seen = o->chord_count;
				float m = (float)ll_midi(eng, ev->degree + deg - 7) + voice_shift(0) - (float)lc;
				if (s8b == 4 && o->harmony != 12 && o->gchord && o->next_root > -99 && o->next_root != o->chord_root &&
					o->chord_steps > 0.5f * (float)every && o->chord_steps <= 4.5f * (float)every &&
					h01(st, 94u) < 0.6f) {
					const float root = (float)ll_midi(eng, ev->degree - 7) + voice_shift(0);
					float t = (float)(o->key + o->next_root);
					while (t - root > 6.0f)
						t -= 12.0f;
					while (root - t > 6.0f)
						t += 12.0f;
					m = t > root ? t - 1.0f : t + 1.0f;   /* a semitone into the next chord */
				}
				const float vel = (s8b == 0 ? 0.75f + 0.15f * h01(st, 93u) : 0.55f + 0.15f * h01(st, 93u)) *
					PVEL[P_BRUSH][L_BASS];
				const float bl = len * (1.0f + env_slow) * (float)every;
				damp(bass_slot, bass_age);
				bass_slot = note_on(K_BASS, m, vel, bl * grid, 0.0f, 0, 1.0f);
				sl[bass_slot].amp *= 0.8f * snd[S_BS_LVL];
				bass_age = sl[bass_slot].age;
				glog(L_BASS, m, vel, bl * grid);
			}
		}
		if (snd[S_CP_LVL] > 0.01f && !hushed && (s8b == 0 || s8b == 4)) {
			if (s8b == 0 && (fresh_c || h01(st, 92u) < 0.15f * act)) {
				nc_seen = o->chord_count;
				comp_chord(P_DOOM, ev->degree, 0.55f + 0.15f * h01(st, 91u));
			} else if (s8b == 4 && h01(st, 92u) < 0.45f * act)
				comp_chord(P_BRUSH, ev->degree, 0.35f + 0.1f * h01(st, 91u));
		}
	}
	if (o->harmony == 8 && snd[S_BS_LVL] > 0.01f)       /* (v18: monolith's bass, its own) */
		r18_doom(o, st, stp, every, ev->degree, o->wglue > 0 && o->wglue < 3 && pos != 0);
	for (int lane = 0; lane < NLANE; lane++) {
		const float lvl = lane == L_BASS ? snd[S_BS_LVL] : lane == L_COMP ? snd[S_CP_LVL] :
			snd[S_DR_LVL];
		if (lvl < 0.01f)
			continue;
		if (o->harmony == 13 && (lane == L_HAT || lane == L_OHAT || lane == L_RIDE))
			continue;                              /* (v8: submerged, no hats: the murk) */
		if (arr_glue == LL_GLUE_DUB && (lane == L_HAT || lane == L_OHAT || lane == L_RIDE || lane == L_CLAP))
			continue;                              /* (dub: the kick, the backbeat, the stabs) */
		if (pb == drop_bar && ((drop_lanes >> lane) & 1u))
			continue;                              /* (the dropout bar) */
		if ((noir && (lane == L_BASS || lane == L_COMP)) || (o->harmony == 5 && lane == L_BASS))
			continue;                              /* (v8: the noir's upright and Rhodes above) */
		if (((o->harmony == 4 || o->harmony == 8) || sub_hit) && lane == L_BASS)
			continue;                              /* (v15: umbrella's bass is berlin()'s; v18 monolith's above) */
		if (hushed && noir && !(lane == L_BRUSH && stp == 0) && !(lane == L_BRUSH && stp == 8))
			continue;                              /* (v8: the held breath: the brush's circle alone) */
		if (hushed && dub && ((stp & 7) != 0 || (lane != L_KICK && lane != L_BASS && lane != L_SNARE)))
			continue;                              /* (v8: the dub's stop: its downbeat, then the echo) */
		/* v7: Glag's noir: the upright in two (umbrella, full bloom's noir): the root on 1, on
		 * 3 the fifth or the root, mostly */
		if (lane == L_BASS && in_two && ((stp & 3) || ((stp & 7) == 4 && h01(st, 97u) >= 0.85f)))
			continue;
		float P = 0.0f;
		for (int p = 0; p < NPAT; p++)
			if ((PAT[p][lane] >> stp) & 1u)
				P += pw[p] > 0.0f ? pw[p] : 0.0f;
		/* the sections: the verse's hats closed and the comping sparer; the pre-chorus's snare
		 * building through its last quarter; the chorus's hats opening on the offbeats */
		if (arr_song && arr_sec == SG_VERSE) {
			if (lane == L_OHAT)
				P *= 1.0f - 0.7f * arr_sw;
			if (lane == L_COMP)
				P *= 1.0f - 0.3f * arr_sw;
		}
		if (arr_song && arr_sec == SG_PRE && lane == L_SNARE && o->sec_pos > 0.75f && !(stp & 1))
			P = 1.0f;
		if (arr_song && arr_sec == SG_CHORUS && lane == L_OHAT && o->harmony == 15 && (stp & 3) == 2)
			P += 0.6f * arr_sw;
		/* v8: dusk: hats, offbeat kicks and comping thinning */
		if (o->harmony == 15 && o->world == 0 && o->dusk > 0.01f) {
			if (lane == L_HAT || lane == L_OHAT)
				P *= 1.0f - 0.85f * o->dusk;
			else if (lane == L_COMP)
				P *= 1.0f - 0.6f * o->dusk;
			else if (lane == L_KICK && (stp & 7))
				P *= 1.0f - 0.7f * o->dusk;
		}
		/* v9: full bloom's glue between its worlds: the first bar thins (hats, the kick's
		 * offbeats, the comping), then only the downbeat's kick, bass and chord, the rest a
		 * wash; the third bar's last beat a fill */
		if (o->wglue > 0) {                        /* (v10: and the others' changes of pace) */
			if (o->wglue == 3) {
				if (lane == L_HAT || lane == L_OHAT || lane == L_RIDE || (lane == L_KICK && (stp & 7)))
					P *= 0.3f;
				else if (lane == L_COMP || lane == L_SNARE || lane == L_BRUSH)
					P *= 0.5f;
			} else if (pos != 0 || !(lane == L_KICK || lane == L_BASS || lane == L_COMP))
				P = 0.0f;
			else
				P = 1.0f;
		}
		if (turn_now == 0) {                       /* (v11: the turn, thinned) */
			if (lane == L_HAT || lane == L_OHAT || lane == L_RIDE || lane == L_CLAP)
				P *= 0.2f;
			else if (lane == L_KICK && (stp & 7))
				P = 0.0f;
			else if (lane == L_COMP)
				P *= 0.4f;
		} else if (turn_now == 1) {                /* (the turn, glued) */
			if ((stp & 7) != 0 || !(lane == L_KICK || lane == L_BASS || lane == L_COMP) ||
				(int)(st % (uint32_t)bar16) != 0)
				P = 0.0f;
			else
				P = 1.0f;
		} else if (turn_now == 2) {                /* (the turn, half time) */
			if (stp & 1)
				P = 0.0f;
			else if (lane == L_SNARE)
				P = (stp & 15) == 8 ? 1.0f : 0.0f;
			else if (lane == L_KICK)
				P = (stp & 15) == 0 ? 1.0f : P * 0.3f;
		}
		/* v11: submerged's chords sparse: a chord when it moves, now and then otherwise */
		if (o->harmony == 13 && lane == L_COMP) {
			if (nc_seen != o->chord_count && (stp & 7) == 4) {
				P = 1.0f;
				nc_seen = o->chord_count;
			} else
				P *= 0.2f;
		}
		/* v6: faster, the comping vamps: pushes on the a of each beat */
		if (lane == L_COMP && stut > 0.3f && (stp & 3) == 3)
			P += 0.6f * stut;
		/* the brushes' taps thin toward the arc's sparest */
		if (lane == L_SNARE && pw[P_BRUSH] > 0.0f && ((PAT[P_BRUSH][L_SNARE] >> stp) & 1u) &&
			!((GHOST[P_BRUSH] >> stp) & 1u))
			P *= clampf((noir ? 0.15f : 0.45f) + 0.9f * o->arc, 0.0f, 1.0f);   /* (v8: the noir's fade almost out) */
		if (o->harmony == 12 && (lane == L_HAT || lane == L_SNARE || lane == L_BRUSH))
			P *= lane == L_BRUSH ? 0.75f : 0.45f;         /* (v9: lamplight: the brushes barely there) */
		if (P < 0.01f || h01(st, (uint32_t)lane) >= P) {
			/* a ghost tap between (Glag's brushes: more on the and of 2 and 4) */
			if (lane == L_SNARE && (stp & 1) && pw[P_BRUSH] >= 0.3f) {
				const float act = clampf((noir ? 0.1f : 0.6f) + o->arc, 0.0f, 1.4f);
				const int ag = (stp % 8) == 3 || (stp % 8) == 7;
				if (h01(st, 310u) < (ag ? 0.22f : 0.05f) * act * pw[P_BRUSH]) {
					const float gv = (0.2f + (ag ? 0.06f : 0.0f)) * (0.9f + 0.2f * h01(st, 311u));
					drum_hit(L_SNARE, gv);
					glog(L_SNARE, 0.0f, gv, 0.0f);
				}
			}
			continue;
		}
		/* whose hit it is: by weight, among the grooves that have one here */
		float r = h01(st, (uint32_t)lane + 100u) * P;
		int pick = 0;
		for (int p = 0; p < NPAT; p++) {
			if (!((PAT[p][lane] >> stp) & 1u) || pw[p] <= 0.0f)
				continue;
			pick = p;
			r -= pw[p];
			if (r < 0.0f)
				break;
		}
		const int bit = stp;
		const float accent = (stp & 3) == 0 ? 1.0f : (stp & 1) ? 0.7f : 0.85f;
		float vel = (PVEL[pick][lane] > 0.0f ? PVEL[pick][lane] : 0.6f) * accent;
		if (pick == P_HEART && (stp & 1))
			vel *= 0.55f;                          /* lub-dub */
		if (lane == L_SNARE && ((GHOST[pick] >> bit) & 1u))
			vel *= 0.3f;                           /* a ghost */
		if (lane == L_SNARE && arr_sec == SG_PRE && o->sec_pos > 0.75f)
			vel = 0.3f + 2.4f * (o->sec_pos - 0.75f);
		vel *= 0.9f + 0.2f * h01(st, (uint32_t)lane + 200u);
		if (lane < NDRUM)
			vel *= feel(o, pick, lane, stp, pb, bar16);
		if (lane == L_BASS) {
			int deg;
			float len;
			bass_line(pick, st, &deg, &len);
			if (in_two) {
				deg = (stp & 7) == 4 && h01(st, 98u) < 0.6f ? 4 : 0;
				len = 3.6f;
			}
			len *= (1.0f + env_slow) * (float)every;
			float m = (float)ll_midi(eng, ev->degree + deg - 7) + voice_shift(0);
			/* walking into the next chord: its root a semitone away, on the chord's last note */
			const float lo = 0.5f;
			const float hi = in_two ? 4.5f : (pick == P_JAZZ || pick == P_BRUSH) ? 2.5f : 1.5f;
			if (o->gchord && o->next_root > -99 && o->next_root != o->chord_root &&
				o->chord_steps > lo * (float)every && o->chord_steps <= hi * (float)every &&
				pick != P_FOUR && pick != P_HEART && pick != P_DOOM) {
				const float root = (float)ll_midi(eng, ev->degree - 7) + voice_shift(0);
				float t = (float)(o->key + o->next_root);
				while (t - root > 6.0f)
					t -= 12.0f;
				while (root - t > 6.0f)
					t += 12.0f;
				m = t > root ? t - 1.0f : t + 1.0f;
			}
			damp(bass_slot, bass_age);
			bass_slot = note_on(K_BASS, m, vel, len * grid, 0.0f, 0, 1.0f);
			sl[bass_slot].amp *= 0.8f * snd[S_BS_LVL];
			/* v7: a dub throw: now and then a bass note (more often off the one) into the echo */
			if (snd[S_DUB_THROW] > 0.01f && h01(st, 99u) < (stp & 7 ? 0.4f : 0.12f) * snd[S_DUB_THROW])
				sl[bass_slot].thr = 1.4f * snd[S_DUB_THROW];
			bass_age = sl[bass_slot].age;
			glog(L_BASS, m, vel, len * grid);
		} else if (lane == L_COMP) {
			comp_chord(pick, ev->degree, vel);
		} else {
			if (lane == L_BRUSH) {
				dr[L_BRUSH].len = BRUSH_LEN[pick] * grid * (float)every * SR * (0.8f + 0.25f * h01(st, 77u));
				dr[L_BRUSH].dir = -dr[L_BRUSH].dir;
			}
			if (lane == L_RIM || lane == L_TOM)
				dr[lane].f0 = mtof((float)ll_midi(eng, ev->degree) + (lane == L_RIM ? 24.0f : -12.0f));
			if (pick == P_CITYD && lane == L_SNARE && vel > 0.5f) {
				/* the backbeat a touch behind, drifting (Glag's city pop D) */
				pend_ms[lane] = 3 + (int)(6.0f * (0.5f + 0.5f * sinv(lazy_ph)));
				pend_v[lane] = vel;
				lazy_ph += 0.013f;
				if (lazy_ph >= 1.0f)
					lazy_ph -= 1.0f;
			} else
				drum_hit(lane, vel);
			glog(lane, 0.0f, vel, 0.0f);
			if (pend_ms[lane] > 0)
				glog_late(0.001f * (float)pend_ms[lane]);
			/* full bloom's chorus: a clap doubling the backbeat */
			if (lane == L_SNARE && arr_sec == SG_CHORUS && o->harmony == 15 && vel > 0.5f &&
				arr_sw > 0.3f) {
				drum_hit(L_CLAP, 0.7f * vel * arr_sw);
				glog(L_CLAP, 0.0f, 0.7f * vel, 0.0f);
			}
		}
	}
}

/* v8: three to five of the theme's notes an octave or two up, a beat or so apart, never
 * landing home */
static void tw_start(int delay_ms)
{
	/* v9: a passing line that asks a question of the chord: three or four of its tones and
	 * colours, an octave over the middle (G4 to A5), rising to the ninth, the sixth or the
	 * fourth and left there; then a long quiet before the next (9-20 s) */
	static const int8_t FIG[5][4] = {{4, 6, 8, -1}, {2, 4, 5, -1}, {6, 4, 8, -1}, {4, 2, 3, -1},
		{7, 6, 4, 5}};
	if (tw_cool > 0)
		return;
	if (eng && eng->out.harmony == 11) {
		/* v16 (asked: no music box heard; the box at x1's pace while the drones are at /8):
		 * off-world's music box, a phrase of six to eight of the chord's tones and colours
		 * over G4, up and turning back, rising to a question; at x1's pace at every time,
		 * a note every 0.36 s (a touch of swing), heard over the drones */
		static const int8_t BOX[4][8] = {{0, 2, 4, 7, 8, 7, 4, 6}, {4, 2, 4, 6, 7, 6, 8, -1},
			{7, 4, 2, 4, 5, 4, 8, -1}, {2, 4, 6, 4, 7, 6, 5, -1}};
		const int f = (int)(h01((uint32_t)mel_hn + age, 389u) * 3.999f);
		int off = 0, n = 0;
		for (int k = 0; k < 8 && BOX[f][k] >= 0; k++) {
			const int raw = ll_midi(eng, pad_chord + BOX[f][k]);
			if (k == 0) {
				int m = raw;
				while (m < 67)
					m += 12;
				while (m > 76)
					m -= 12;
				off = m - raw;
			}
			int m = raw + off;
			while (m > 88)
				m -= 12;
			tw_note[n++] = (int16_t)m;
		}
		tw_left = n;
		tw_k = 0;
		tw_iv = 360;
		tw_box = 1;
		tw_next = delay_ms;
		tw_cool = 1500;
		return;
	}
	tw_box = 0;
	const int f = (int)(h01((uint32_t)mel_hn + age, 389u) * 4.999f);
	int off = 0, n = 0;
	for (int k = 0; k < 4 && FIG[f][k] >= 0; k++) {
		const int raw = ll_midi(eng, pad_chord + FIG[f][k]);
		if (k == 0) {
			int m = raw;
			while (m < 67)
				m += 12;
			while (m > 79)
				m -= 12;
			off = m - raw;
		}
		int m = raw + off;
		while (m > 84)
			m -= 12;
		tw_note[n++] = (int16_t)m;
	}
	tw_left = n;
	tw_k = 0;
	tw_iv = (int)(grid * 1500.0f);
	tw_iv = tw_iv < 350 ? 350 : tw_iv > 1100 ? 1100 : tw_iv;
	tw_next = delay_ms;
	tw_cool = 9000 + (int)(h01((uint32_t)mel_hn + age, 394u) * 11000.0f);
}
void ls_event(const ll_event *ev)
{
	switch (ev->type) {
	case LL_EV_CHOP:
		chop_n = (int)(ev->length * SR);
		return;
	case LL_EV_CHORD:
		/* (with Glag's chords the degree stays 0 and the chord's notes move: its count says) */
		if (eng && snd[S_TWINKLE] > 0.05f && env_slow > 0.45f && tw_left <= 0 &&
			h01((uint32_t)ev->value, 392u) < 0.3f)
			tw_start(600);                         /* (v8: and on a chord, now and then) */
		/* v11, lamplight: between its slow chords, now and then, the flute's echoes */
		if (eng && eng->out.harmony == 12 && h01((uint32_t)ev->value, 395u) < 0.4f)
			flute_echo(2, 3);
		if (ev->degree != pad_chord || ev->value != pad_cc) {
			/* v13, the sequencer slower: the phasing moves with the bass. The music box's
			 * tails of the last chord let go; a pair locked a pulse apart moves on to the
			 * next (a section's lock, or the unison's, was 6-14 s whatever the chords did:
			 * it sounded stuck); the weave's loop of the last chord let go */
			if (rp_on) {
				for (int k = 0; k < 4; k++)
					damp(rp_sl[k], rp_ag[k]);
				if (rp_lock && rp_lt > 1.0f)
					rp_lt = 1000.0f;
			}
			if (eng && eng->out.harmony == 14 && st_left > 0)
				st_left = 0;
			/* v8: a new figure for the phasing pair now and then (on every other chord) */
			if (ph_cc < 0 || ((int)ev->value & 1)) {
				static const int8_t FIG[4][8] = {{0, R_, 2, 4, R_, 1, 3, R_}, {0, 4, R_, 3, 1, R_, 2, R_},
					{4, R_, 0, 1, R_, 4, R_, 2}, {0, 2, 3, R_, 4, 3, R_, 1}};
				const int f = (int)(h01((uint32_t)ev->value, 388u) * 3.999f);
				for (int k = 0; k < 8; k++)
					ph_fig[k] = FIG[f][k];
				ph_cc = (int)ev->value;
			}
			pad_chord = ev->degree;
			pad_cc = ev->value;
			pad_have = 1;
			if (eng)
				pad_targets();
			if (snd[S_PAD_SWELL] > 0.01f || env_slow > 0.05f)
				swell_dn = eng && eng->out.harmony == 8 && env_slow > 0.05f ? 150 : 14;   /* the brass breathes in again */
		}
		return;
	case LL_EV_STEP:
		step(ev);
		return;
	case LL_EV_LATCH:                          /* a new roll: the grooves vary anew */
		hseed = hseed0 ^ ((uint32_t)ev->value * 0x9E3779B9u);
		return;
	case LL_EV_CRACKLE: {
		/* v6: none where a harbor wants none; a share of them on the grid as ghosts (where the
		 * groove leaves room, or a Euclidean rhythm; with the room that comes and goes, only
		 * as it comes), soft, a little hiss as time slows; the rest hats on the grid's
		 * half-steps (Geiger's, the trap's) or a vinyl click, soft, low-passed */
		if (snd[S_CRK_OFF] >= 0.5f)
			return;
		const int trap = snd[S_CRK_TRAP] >= 0.5f;
		const int hat = trap || 0.5f + 0.5f * noise() >= snd[S_CRK_VINYL];
		float gsh = clampf(snd[S_CRK_GRID], 0.0f, 1.0f);
		if (snd[S_CRK_FORM] > 0.01f)
			gsh *= crk_fu;
		if (0.5f + 0.5f * noise() < gsh) {
			int at = 0;
			const int w = crk_wait(crk_mask, &at);
			const int gs = (int)(grid * SR);
			if (w < 0 || crk_near(w, gs / 3 + 1))
				return;
			const int ag = (at & 7) == 3 || (at & 7) == 7;   /* (before the backbeat) */
			if (hat)
				crk_spawn(w, 0.12f * (0.45f + 0.55f * ev->vel) * (ag ? 1.0f : 0.7f), 1, 0,
					clampf(0.012f + 1.2f * ev->length * (0.6f + snd[S_HAT_LEN]), 0.01f, 0.05f),
					0.35f + 0.25f * noise());
			else
				crk_spawn(w, (0.05f - 0.015f * env_slow) * (0.6f + 0.4f * ev->vel) * (ag ? 1.3f : 1.0f),
					0, 1, 0.007f + 0.004f * ev->vel + 0.1f * env_slow * env_slow, 0.6f * noise());
			return;
		}
		if (hat) {
			/* on the next half-step of the grid, one a slot; louder on the step itself */
			const int half = (int)(0.5f * grid * SR);
			const int k = half > 0 ? since_step / half + 1 : 1;
			const int wait = k * half - since_step;
			if (crk_near(wait, 240))
				return;
			crk_spawn(wait, (trap ? 0.1f : 0.2f) * (0.45f + 0.55f * ev->vel) * ((k & 1) ? 0.6f : 1.0f), 1, 0,
				clampf(0.012f + 1.2f * ev->length * (0.6f + snd[S_HAT_LEN]), 0.01f, 0.06f),
				0.35f + 0.25f * noise());
		} else
			crk_spawn(0, 0.045f * ev->vel, 0, 0, clampf(0.5f * ev->length, 0.0005f, 0.02f), noise());
		return;
	}
	case LL_EV_NOTE:
		break;
	default:
		return;
	}
	const int v = ev->voice & 3;
	if (ev->flags & LL_EVF_ANSWER) {           /* v5: the responder's answer, on the comping */
		const float vel = ev->vel * ev->vel;
		if (snd[S_ANS_BASS] >= 0.5f) {
			/* v6: a soft low voice answering, a counterpoint: glow and triangle, an octave
			 * down if it is not low already */
			const float m = (float)ev->note - (ev->note > 47 ? 12.0f : 0.0f);
			part_next = P_ANS;
			const int i = note_on(K_COMP, m, ev->vel, ev->length * 1.5f, -0.25f, 0, 1.0f);
			for (int t = 0; t < NT; t++)
				sl[i].w[t] = 0.0f;
			sl[i].w[T_SINE] = 0.65f;
			sl[i].w[T_TRI] = 0.35f;
			sl[i].hw = 0.0f;
			sl[i].horn = 0;
			sl[i].sq = 0;
			sl[i].amp = 0.75f * vel;
			return;
		}
		/* (v18, rule 7 on the answer in embers, fog, lamplight: on the chord it lands on) */
		const float am = r18_noir() ? (float)ll_r7_fix(eng, ev->note) : (float)ev->note;
		part_next = P_ANS;
		const int i = note_on(K_COMP, am, ev->vel, ev->length, 0.3f, 0, 1.0f);
		sl[i].amp = 0.85f * vel * (snd[S_CP_LVL] > 0.25f ? snd[S_CP_LVL] : 0.25f);
		return;
	}
	const int mel = (ev->flags & LL_EVF_MELODY) != 0;   /* v5: the melody, near the middle */
	ll_event evd;
	if (mel && fb_drop > 0 && ev->note >= 60) {   /* v16: full bloom's chorus, an octave down */
		evd = *ev;
		evd.note -= 12;
		ev = &evd;
	}
	if (mel) {
		/* v15: how the note arrives, for the shaped horn: after a breath, up, down, again, a step */
		if (mel_hn == 0 || (int32_t)(smp_clk - mel_end) > (int32_t)(0.35f * SR))
			shp_arr = 0;
		else {
			const int dn = ev->note - mel_hist[(mel_hn - 1) % 6];
			shp_arr = dn == 0 ? 3 : dn > 2 ? 1 : dn < -2 ? 2 : 4;
		}
		shp_phr = (ev->flags & LL_EVF_PHRASE) != 0;
		/* v15: the ornament lane: where this note falls, and whether one comes (see orn_eval) */
		orn_next = -1;
		if (orn_on && !fb_v12 && eng && (int32_t)(smp_clk - orn_cool) >= 0) {
			int place = -1;
			const int peak = mel_hn >= 2 && ev->note > mel_hist[(mel_hn - 1) % 6] &&
				ev->note >= mel_hist[(mel_hn - 2) % 6];
			if (ev->flags & LL_EVF_PHRASE)
				place = 3;
			else if (shp_arr == 0)
				place = 0;
			else if (peak)
				place = 2;
			else if (ev->length >= 1.2f)
				place = 1;
			if (place >= 0 && h01((uint32_t)mel_hn, 552u) < 0.6f) {
				const float sp = clampf(0.25f * grid, 0.055f, 0.09f);
				orn_next = orn_pick(place, ev->length, sp, (uint32_t)mel_hn);
				if (orn_next >= 0) {
					const int d0 = deg_near((float)ev->note);
					const int m0 = ll_midi(eng, d0);
					const int up = ll_midi(eng, d0 + 1) - m0, dn = m0 - ll_midi(eng, d0 - 1);
					orn_nu = orn_next == OR_SLOWM || orn_next == OR_NEIGH ? 1.0f : (float)(up > 0 ? up : 1);
					orn_nd = (m0 - eng->out.key) % 12 == 0 ? 1.0f : (float)(dn > 0 ? dn : 1);
					orn_place = place;
					orn_last = orn_next;
					orn_at = smp_clk;
					const float bar = (float)(eng->out.bar_len > 0 ? eng->out.bar_len : 8) * grid;
					orn_cool = smp_clk + (uint32_t)(clampf(4.0f * bar, 4.0f, 30.0f) * SR);
				}
			}
		}
		mel_end = smp_clk + (uint32_t)(ev->length * SR);
		mel_hist[mel_hn % 6] = ev->note;
		mel_hn++;
		/* v8: off-world slower: after a melody note, now and then, the twinkles */
		if (snd[S_TWINKLE] > 0.05f && env_slow > 0.45f && tw_left <= 0 && mel_hn >= 2 &&
			h01((uint32_t)mel_hn, 391u) < 0.15f)
			tw_start((int)(clampf(ev->length * 0.35f, 0.3f, 2.5f) * 1000.0f));
		/* v11: a phrase's end answered: the flute's echoes (lamplight), the ribbon's
		 * counterpoint (aurora) */
		if (eng && (ev->flags & LL_EVF_PHRASE)) {
			if (eng->out.harmony == 12)
				flute_echo(3, 2);
			else if (eng->out.harmony == 7)
				ribbon_answer();
		}
	}
	if (eng && eng->out.harmony == 7 && !mel && (ev->gap > 0.45f || (ev->flags & LL_EVF_PHRASE)) &&
		h01((uint32_t)age, 396u) < 0.5f) {
		mel_hist[mel_hn % 6] = ev->note;           /* (aurora's arp leaves room: answered too) */
		mel_hn++;
		ribbon_answer();
	}
	if (eng && eng->out.harmony == 6 && !mel && v != 0) {
		gr_m[gr_n % 6] = (float)ev->note + voice_shift(v);   /* (v15: glass's notes, for its ribbon) */
		gr_at[gr_n % 6] = smp_clk;
		gr_n++;
		if ((ev->flags & LL_EVF_PHRASE) || ev->gap > 0.6f)
			glass_ribbon();
	}
	if (hush_now && eng && (eng->out.harmony == 5 || eng->out.harmony == 13) && !mel)
		return;                                /* (v8: the dub's stop: the echo alone) */
	if (eng && eng->out.harmony == 4 && !mel)
		return;                                /* (v15: umbrella's arp is the sequencer's) */
	const int kind = v == 0 ? K_ARPBASS : K_LEAD;
	const int n = ev->note2 >= 0 ? 2 : 1;
	/* (v18, the score review's rule 3, asked: embers' and fog's sax where the engine writes it,
	 * a tenor's 46-65; v15 had put it an octave under, 34-53, below the bass at times) */
	const int r18m = mel && eng && (eng->out.harmony == 1 || eng->out.harmony == 9 || eng->out.harmony == 12);
	const float shift = r18m && eng->out.harmony != 12 ? 0.0f : voice_shift(v);
	for (int d = 0; d < n; d++) {
		float m = (float)(d ? ev->note2 : ev->note) + shift;
		if (kind == K_LEAD && snd[S_LD_TOP] > 30.0f)   /* (v9: no whistles: folded below the top) */
			while (m > snd[S_LD_TOP])
				m -= 12.0f;
		const float vel = ev->vel * ev->vel;
		const int hm = eng ? eng->out.harmony : -1;
		if (hm == 6 && !mel) {
			/* v18 (asked: glass's vibes too high): no bar above E5 (MIDI 76): a note over it an
			 * octave down (8 to 11 notes in a hundred); landing on a bar another voice struck in
			 * the last beat, the next chord tone under it instead (the chord inverted downward) */
			int folded = 0;
			while (m > 76.0f) {
				m -= 12.0f;
				folded = 1;
			}
			if (folded) {
				for (int k = 0; k < 4; k++)
					if (k != v && gl_last[k] == m && (int32_t)(smp_clk - gl_at[k]) < (int32_t)(2.0f * grid * SR)) {
						int dg = deg_near(m) - 1;
						for (int j = 0; j < 7; j++, dg--) {
							const int pc = ((ll_midi(eng, dg) % 12) + 12) % 12;
							int ct = 0;
							for (int c = 0; c < 7; c += 2)
								ct |= pc == ((ll_midi(eng, pad_chord + c) % 12) + 12) % 12;
							if (ct)
								break;
						}
						m = (float)ll_midi(eng, dg);
						break;
					}
			}
			gl_last[v & 3] = m;
			gl_at[v & 3] = smp_clk;
		}
		/* v11, dripping: in a turning bar the line goes up an octave on Glag's breath, into
		 * the echo: the phrase's point */
		if (hm == 5) {
			/* v18 (asked): dripping's flute and breath an octave lower, none under C2 */
			m -= 12.0f;
			while (m < 36.0f)
				m += 12.0f;
		}
		const int drip_turn = hm == 5 && turn_now >= 0 && kind == K_LEAD;
		if (drip_turn) {
			force_t = T_BREATH;
			m += 12.0f;
			while (m > 79.0f)
				m -= 12.0f;
		}
		const int late = mel && !d && orn_next == OR_LATE ?     /* (v15: an entrance 60-130 ms late) */
			(int)((0.06f + 0.07f * h01((uint32_t)mel_hn, 553u)) * SR) : 0;
		/* v20 (asked, fog's sax): no note held a bar or more on one pitch. Longer than three
		 * quarters of a bar, it is cut to a bar and a half at most and moves a scale step at its
		 * middle (a whole or a half tone), on in the line's direction: up if it came up, down
		 * if it came down */
		float nlen = ev->length, mvd = 0.0f;
		const int fogm = hm == 9 && mel && !d && kind == K_LEAD;
		if (fogm) {
			const float bar_s = (float)bar_steps * grid;
			if (nlen > 1.5f * bar_s)
				nlen = 1.5f * bar_s;
			if (nlen >= 0.75f * bar_s) {
				const int dir = fog_last_m < 0.0f || m == fog_last_m ? (h01((uint32_t)mel_hn, 611u) < 0.5f ? 1 : -1) :
					m > fog_last_m ? 1 : -1;
				mvd = (float)ll_midi(eng, deg_near(m) + dir) - m;
				if (mvd * (float)dir < 1.0f || mvd * (float)dir > 2.0f)
					mvd = (float)dir * (h01((uint32_t)mel_hn, 612u) < 0.5f ? 1.0f : 2.0f);
			}
			fog_last_m = m + mvd;
		}
		r18_mel = r18m;
		part_next = mel ? P_MEL : v;
		const int i = note_on(kind, m, ev->vel, nlen,
			mel ? -0.1f : V_PAN[v] + (d ? -0.2f * V_PAN[v] : 0.0f), late, mel ? 1.1f : V_BRIGHT[v]);
		r18_mel = 0;
		if (fogm) {
			/* (v20, asked: a sax's envelope, not an organ's: it blooms, then sinks toward 65 %
			 * over the note, breathing; a long note's move re-tongued with a small dip) */
			sl[i].sus = 0.65f;
			sl[i].dec = decay(clampf(0.6f * nlen, 0.4f, 2.5f));
			if (mvd != 0.0f) {
				sl[i].mvt = (int)(0.5f * nlen * SR) + late;
				sl[i].mvd = mvd;
			}
		}
		sl[i].amp = 0.8f * vel * snd[S_LD_LVL] * (d ? 0.65f : 1.0f) * (mel ? 1.1f : 1.0f) *
			(ev->flags & LL_EVF_UNISON ? 0.45f : 1.0f) * (kind == K_ARPBASS ? 0.9f : 1.0f);
		if (hm == 5 && !drip_turn)                 /* (v11: dripping's melody before its arp) */
			sl[i].amp *= mel ? 1.25f : 0.7f;
		if (hm == 3 && env_slow > 0.0f) {
			/* v11, Geiger slower: its blips tamed, softer and shorter as time divides (the
			 * slow time's swell and sustain made them overbearing) */
			sl[i].amp *= 1.0f - 0.6f * env_slow;
			sl[i].sus *= 1.0f - 0.7f * env_slow;
			if (sl[i].gate != 0x7fffffff)
				sl[i].gate = (int)((float)sl[i].gate * (1.0f - 0.5f * env_slow));
		}
	}
}

/* ---- drums: Glag's Lite Kit, at 48 kHz, plus a ride and brushes ---- */
static void drum_hit(int d, float vel)
{
#ifdef LL_LEAN
	if (lg_midi_mode()) {                        /* (v22: Glag's kit, or none) */
		lgv_drum(d, vel);
		return;
	}
#endif
	const int d0 = d;
	d = rot_lane(d);
	if (d != d0) {
		/* (the rotated track: the hats' sixteenths softer on the kick or the clap, a backbeat
		 * softer on the hats, the kick's weight softer off the snare) */
		if (d0 == L_HAT)
			vel *= 0.6f;
		else if (d == L_HAT)                     /* (a backbeat's weight on the hats, softer) */
			vel *= 0.5f;
		else if (d0 == L_KICK)                   /* (the kick's weight, lighter on the snare or the rest) */
			vel *= d == L_SNARE ? 0.7f : 0.8f;
		if ((d == L_RIM || d == L_TOM) && dr[d0].f0 > 0.0f && (d0 == L_RIM || d0 == L_TOM))
			dr[d].f0 = dr[d0].f0;
	}
	/* v16 (asked): monolith's cymbal 70 % quieter, and some of its hits a brush as quiet; fog's
	 * now and then hit again on the next eighth (its tremolo and darker noise in drums()) */
	if (d == L_RIDE && eng && d0 != L_BRUSH) {
		if (eng->out.harmony == 8) {
			vel *= 0.3f;
			if (noise() > 0.2f) {                  /* (four in ten) */
				d = L_BRUSH;
				dr[L_BRUSH].len = 2.0f * grid * SR;
				vel *= 1.6f;
			}
		} else if (eng->out.harmony == 9 && pend_ms[L_RIDE] <= 0 && noise() > 0.6f) {
			pend_ms[L_RIDE] = (int)(grid * 1000.0f) > 1 ? (int)(grid * 1000.0f) : 1;   /* (fog counts eighths) */
			pend_v[L_RIDE] = 0.7f * vel;
		}
	}
	int rr = 0;
	if (rr_on && d < L_COMP) {
		rr = rr_n[d] % 3;
		rr_n[d]++;
		vel *= RR_V[rr];
	}
	drum *k = &dr[d];
	const float *s = snd;
	if (k->on && (d == L_KICK || d == L_TOM)) {
		/* v12: hit again while it rings: its sine starts over, so what it was playing is let go
		 * through the declicker (3 ms), not cut (the pops in full bloom's tom fills) */
		dcl_l += k->lastl;
		dcl_r += k->lastr;
	}
	k->lastl = k->lastr = 0.0f;
	k->soft = kick_soft && d == L_KICK;
	kick_soft = 0;
	k->on = 1;
	dr_any = 1;
	k->n = 0;
	k->vel = vel;
	k->env = 1.0f;
	switch (d) {
	case L_KICK:                       /* a sine falling from 160 to 46 Hz, a click on top */
		k->pe = 1.0f;
		k->ph = 0.0f;
		k->f0 = 46.0f * p2(s[S_KICK_TUNE] * (1.0f / 12.0f));
		k->dec = decay((0.12f + 0.6f * s[S_KICK_LEN]) * 0.4f);
		break;
	case L_SNARE:                      /* high-passed noise and a 185 Hz body; or a brush tap */
		k->dec = decay((0.12f + 0.2f * s[S_SNR_TONE]) * 0.4f * (1.0f - 0.65f * s[S_SNR_MUTE]));
		k->env2 = 1.0f;
		k->dec2 = decay(0.017f + 0.025f * s[S_SNR_MUTE]);   /* (v6: muted, more of its body) */
		k->ph = 0.0f;
		/* Glag's tap: the brush laid on the head (50-130 ms), then dragged off it (a softer
		 * tail, 180-330 ms), through a band at 1.7-2.8 kHz */
		k->drag = 0.38f;
		k->ddec = decay((0.18f + 0.15f * s[S_HAT_LEN]) * 0.4f);
		svf_set(&k->fc, 1700.0f + 1100.0f * s[S_SNR_TONE], 0.9f);
		break;
	case L_CLAP:                       /* three bursts 9 ms apart, then the tail */
		k->env2 = 0.0f;
		k->dec2 = decay((0.08f + 0.15f * s[S_SNR_TONE]) * 0.4f);
		break;
	case L_HAT:                        /* closes the open hat */
		k->dec = decay((0.025f + 0.09f * s[S_HAT_LEN]) * 0.4f);
		dr[L_OHAT].dec = decay(0.006f);
		break;
	case L_OHAT:
		k->dec = decay((0.25f + 0.5f * s[S_HAT_LEN]) * 0.4f);
		break;
	case L_RIDE:                       /* the wash and the bell's ping */
		k->dec = decay(0.5f + 0.9f * s[S_HAT_LEN]);
		k->env2 = 1.0f;
		k->dec2 = decay(0.12f);
		k->ph = 0.0f;
		break;
	case L_RIM:
		if (s[S_GKIT] >= 0.5f) {           /* v9, Geiger: a ratchet, 2-4 clicks of crushed noise
			                                * a 32nd or a triplet 16th apart, swelling */
			k->gk = 1;
			k->left = 2 + (int)(noise() * 1.49f + 1.5f) % 3;
			k->iv = (int)(grid * SR * (noise() > 0.0f ? 0.25f : 0.3333f));
			k->iv = k->iv < 480 ? 480 : k->iv > 6000 ? 6000 : k->iv;
			k->dec = decay(0.004f);
			k->a = 0.0f;
			k->b = 0.45f;
			break;
		}
		k->gk = 0;
		{                                  /* a resonator two octaves over the chord's root */
		const float f = clampf(k->f0, 200.0f, 3000.0f);
		const float r = 1.0f - 1.0f / (0.018f * SR);
		k->c1 = 2.0f * r * sinv(f * (1.0f / SR) + 0.25f);
		k->c2 = -r * r;
		k->y1 = k->y2 = 0.0f;
		k->a = sinv(f * (1.0f / SR));                  /* an impulse's gain, to unity */
		k->dec = decay(0.0015f);
		break;
	}
	case L_TOM:                        /* a sine falling from 1.5x to its note */
		if (s[S_GKIT] >= 0.5f) {           /* v9, Geiger: a zap, noise through a band falling
			                                * from 4.5 kHz to 180 Hz in 60-120 ms, no note */
			k->gk = 1;
			k->f0 = 4500.0f * (0.8f + 0.4f * (0.5f + 0.5f * noise()));
			k->pe = 1.0f - 1.0f / ((0.015f + 0.012f * (0.5f + 0.5f * noise())) * SR);
			k->dec = decay(0.05f);
			k->fs.ic1 = k->fs.ic2 = 0.0f;
			break;
		}
		k->gk = 0;
		k->f0 = clampf(k->f0, 60.0f, 300.0f) * p2(s[S_KICK_TUNE] * (1.0f / 24.0f));
		k->pe = 1.0f;
		k->ph = 0.0f;
		k->dec = decay(0.13f);
		break;
	case L_BRUSH:                      /* Glag's sweep: the brush going round the head */
		if (k->len < 0.1f * SR)
			k->len = 0.1f * SR;
		if (k->dir == 0.0f)
			k->dir = 1.0f;
		k->f0 = (1500.0f + 1300.0f * s[S_SNR_TONE]) * (0.85f + 0.3f * (0.5f + 0.5f * noise()));
		k->c1 = 0.5f + 0.5f * noise();                 /* where in the circle it starts */
		k->vel = vel * (0.8f + 0.4f * (0.5f + 0.5f * noise()));
		k->a = 0.0f;
		break;
	default:
		break;
	}
	if (rr && d == L_KICK)                           /* (the round robin's tune: the kick's, set each hit) */
		k->f0 *= RR_T[rr];
}

/* one sample of the kit, into l and r; the reverb and delay sends into *sv, *sd */
static void drums(float *l, float *r, float *sv, float *sd)
{
	float dl = 0.0f, dright = 0.0f, v = 0.0f, dd = 0.0f;
	const float brush = clampf(snd[S_BRUSH], 0.0f, 1.0f);

	drum *k = &dr[L_KICK];
	if (k->on) {
		k->pe *= 0.9992f;
		/* (under brushes Glag's felt kick: from 70 Hz to 46, no click; v11: monolith's felt
		 * too as time divides: no click, no snap; v12: every harbor's, as time divides: at /8
		 * the click read as a pop) */
		const float kb0 = env_slow > brush ? env_slow : brush;
		const float kbr = k->soft && kb0 < 0.85f ? 0.85f : kb0;
		const float f = k->f0 * (1.0f + (2.478f - 1.958f * kbr) * k->pe);
		k->ph += f * (1.0f / SR);
		if (k->ph >= 1.0f)
			k->ph -= 1.0f;
		float y = sinv(k->ph) * k->env;
		if (k->n < 96)
			y += 0.14f * noise() * (float)(k->n < 8 ? k->n : 8) * 0.125f *
				(1.0f - (float)k->n * (1.0f / 96.0f)) * (1.0f - 0.7f * kbr) *
				(kbr > brush ? 1.0f - kbr : 1.0f);   /* (v6: softer; v11: monolith slower, none) */
		if (kbr > brush && k->n < 240)
			y *= (float)k->n * (1.0f / 240.0f);     /* (and in over 5 ms) */
		y *= 1.3f * k->vel;                         /* (v6: 1.5 ran into the limiter) */
		k->env *= k->dec;
		k->n++;
		if (k->env < 1e-4f)
			k->on = 0;
		k->lastl = k->lastr = y * drum_out_g;
		dl += y;
		dright += y;
	}
	k = &dr[L_SNARE];
	if (k->on) {
		const float n0 = noise();
		k->a += 0.16f * (n0 - k->a);                   /* the noise high-passed */
		const float hp = n0 - k->a;
		k->b += (0.15f + 0.75f * snd[S_SNR_TONE]) * (1.0f - 0.7f * snd[S_SNR_MUTE]) * (hp - k->b);
		float stick = 0.0f, tap = 0.0f;
		if (brush < 0.99f) {
			k->ph += 185.0f * (1.0f / SR);
			if (k->ph >= 1.0f)
				k->ph -= 1.0f;
			stick = 0.8f * k->b * k->env + 0.6f * sinv(k->ph) * k->env2;
		}
		if (brush > 0.01f) {                         /* Glag's: laid on the head, dragged off */
			const float a = k->n < 120 ? (float)k->n * (1.0f / 120.0f) : 1.0f;
			tap = 1.1f * svf_run(&k->fs, &k->fc, n0, 0.0f, 1.0f, 0.0f) * a * (k->env * k->env + k->drag);
			k->drag *= k->ddec;
		}
		const float y = ((1.0f - brush) * stick + brush * tap) * k->vel;
		k->env *= k->dec;
		k->env2 *= k->dec2;
		k->n++;
		if (k->env < 1e-4f && k->drag < 1e-4f)
			k->on = 0;
		dl += y * dr_gl[L_SNARE];
		dright += y * dr_gr[L_SNARE];
		v += 0.3f * y;
		dd += 0.25f * (1.0f + dub_ks) * y;
	}
	k = &dr[L_CLAP];
	if (k->on) {
		float e;
		if (k->n < 1296) {
			e = p2(-(float)(k->n % 432) * (1.0f / 66.5f));
		} else {
			if (k->n == 1296)
				k->env2 = 0.8f;
			e = k->env2;
			k->env2 *= k->dec2;
			if (k->env2 < 1e-4f)
				k->on = 0;
		}
		const float y = svf_run(&k->fs, &k->fc, noise(), 0.0f, 1.0f, 0.0f) * e * 1.3f * k->vel;
		k->n++;
		dl += y * dr_gl[L_CLAP];
		dright += y * dr_gr[L_CLAP];
		v += 0.35f * y;
		dd += 0.4f * y;
	}
	/* hats and ride: six squares at a cymbal's ratios, and noise */
	drum *h = &dr[L_HAT], *o = &dr[L_OHAT], *rd = &dr[L_RIDE];
	if (h->on || o->on || rd->on) {
		float met = 0.0f;
		for (int j = 0; j < 6; j++) {
			met_ph[j] += MET_HZ[j] * 1.7f * (1.0f / SR);
			if (met_ph[j] >= 1.0f)
				met_ph[j] -= 1.0f;
			met += met_ph[j] < 0.5f ? 1.0f : -1.0f;
		}
		met *= (1.0f / 6.0f) * (1.0f - clampf(snd[S_RIDE_NOISE], 0.0f, 1.0f));   /* (v9: monolith's, noise) */
		const float n0 = noise();
		if (h->on || o->on) {
			const float e = h->env * h->vel + 0.9f * o->env * o->vel;
			const float y = svf_run(&hat_s, &hat_c, (0.6f * met + 0.5f * n0) * e, 0.0f, 0.0f, 1.0f) * 0.9f;
			h->env *= h->dec;
			o->env *= o->dec;
			if (h->env < 1e-4f)
				h->on = 0;
			if (o->env < 1e-4f)
				o->on = 0;
			dl += y * dr_gl[L_HAT];
			dright += y * dr_gr[L_HAT];
			v += 0.1f * y;
		}
		if (rd->on) {
			rd->ph += 2650.0f * p2(snd[S_RIDE_OCT]) * (1.0f / SR);   /* (v9: fog's an octave down) */
			if (rd->ph >= 1.0f)
				rd->ph -= 1.0f;
			const float rn = clampf(snd[S_RIDE_NOISE], 0.0f, 1.0f);
			const int fog = eng && eng->out.harmony == 9;
			float nz = n0;
			if (fog) {                             /* (v16: fog's, its noise a fifth low-passed) */
				ride_nlp += (n0 - ride_nlp) * 0.3f;
				nz = n0 + 0.2f * (ride_nlp - n0) * 2.5f;
				ride_trem += 5.3f / SR;            /* (and a slight tremolo) */
				if (ride_trem >= 1.0f)
					ride_trem -= 1.0f;
			}
			const float wash = svf_run(&ride_s, &ride_c, met + (0.3f + 0.5f * rn) * nz, 0.0f, 1.0f, 0.0f);
			float y = (0.3f * wash * rd->env + 0.12f * (1.0f - rn) * sinv(rd->ph) * rd->env2) * rd->vel;
			if (fog)
				y *= 1.0f - 0.2f * (0.5f + 0.5f * sinv(ride_trem));
			rd->env *= rd->dec;
			rd->env2 *= rd->dec2;
			if (rd->env < 1e-4f)
				rd->on = 0;
			dl += y * dr_gl[L_RIDE];
			dright += y * dr_gr[L_RIDE];
			v += 0.3f * y;
		}
	}
	k = &dr[L_RIM];
	if (k->on && k->gk) {
		if (k->n > 0 && k->n % k->iv == 0) {
			if (--k->left <= 0)
				k->on = 0;
			k->env = 1.0f;
			k->b += 0.25f;                      /* (each click louder: into the beat) */
		}
		const float n0 = noise();
		k->a += 0.35f * (n0 - k->a);
		const int ph = k->n % k->iv;
		const float ramp = ph < 24 ? (float)ph * (1.0f / 24.0f) : 1.0f;   /* (half a ms in) */
		const float out = 0.5f * (n0 - k->a) * k->env * k->b * k->vel * ramp;
		k->env *= k->dec;
		k->n++;
		dl += out * dr_gl[L_RIM];
		dright += out * dr_gr[L_RIM];
		v += 0.15f * out;
		dd += 0.35f * out;
	} else if (k->on) {
		const float x = (k->n == 0 ? k->a : 0.0f) + 0.15f * noise() * k->env;
		const float y = k->c1 * k->y1 + k->c2 * k->y2 + x;
		k->y2 = k->y1;
		k->y1 = y;
		k->env *= k->dec;
		k->n++;
		if (k->n > (int)(0.15f * SR))
			k->on = 0;
		const float out = 0.55f * y * k->vel;
		dl += out * dr_gl[L_RIM];
		dright += out * dr_gr[L_RIM];
		v += 0.4f * out;
		dd += 0.7f * (1.0f + dub_ks) * out;
	}
	k = &dr[L_TOM];
	if (k->on && k->gk) {
		if ((k->n & 31) == 0) {
			k->f0 = 180.0f + (k->f0 - 180.0f) * p2(32.0f * lg2(k->pe));
			svf_set(&k->fc, k->f0, 0.45f);
		}
		const float ramp = k->n < 96 ? (float)k->n * (1.0f / 96.0f) : 1.0f;   /* (2 ms in) */
		const float y = 0.8f * svf_run(&k->fs, &k->fc, noise(), 0.0f, 1.0f, 0.0f) * k->env * k->vel * ramp;
		k->env *= k->dec;
		k->n++;
		if (k->env < 1e-4f)
			k->on = 0;
		k->lastl = y * dr_gl[L_TOM] * drum_out_g;
		k->lastr = y * dr_gr[L_TOM] * drum_out_g;
		dl += y * dr_gl[L_TOM];
		dright += y * dr_gr[L_TOM];
		v += 0.2f * y;
		dd += 0.3f * y;
	} else if (k->on) {
		k->pe *= 0.9995f;
		k->ph += k->f0 * (1.0f + 0.5f * k->pe) * (1.0f / SR);
		if (k->ph >= 1.0f)
			k->ph -= 1.0f;
		const float y = 0.9f * sinv(k->ph) * k->env * k->vel;
		k->env *= k->dec;
		if (k->env < 1e-4f)
			k->on = 0;
		k->lastl = y * dr_gl[L_TOM] * drum_out_g;
		k->lastr = y * dr_gr[L_TOM] * drum_out_g;
		dl += y * dr_gl[L_TOM];
		dright += y * dr_gr[L_TOM];
		v += 0.2f * y;
	}
	k = &dr[L_BRUSH];
	if (k->on && brush > 0.01f) {
		const float pos = (float)k->n / k->len;
		if (pos >= 1.0f) {
			k->on = 0;
		} else {
			if ((k->n & 63) == 0) {
				/* round the head: nearer the rim brighter, across the field and back, the
				 * pressure swelling twice a circle */
				svf_set(&k->fc, k->f0 * (1.0f + 0.3f * sinv(pos + k->c1 + 0.25f)), 0.9f);
				pan_gains(k->dir * 0.52f * sinv(pos + k->c1), &dr_gl[L_BRUSH], &dr_gr[L_BRUSH]);
				const float half = sinv(0.5f * pos);
				k->a = half * half * (0.72f + 0.28f * sinv(2.0f * pos + 0.25f));
			}
			const float y = svf_run(&k->fs, &k->fc, noise(), 0.0f, 1.0f, 0.0f) *
				k->a * 0.42f * brush * k->vel;
			k->n++;
			dl += y * dr_gl[L_BRUSH];
			dright += y * dr_gr[L_BRUSH];
			v += 0.4f * y;
		}
	} else {
		k->on = 0;
	}

	/* crunch: driven, fewer samples and bits */
	const float c = snd[S_CRUNCH];
	if (c > 0.01f) {
		const float g = 1.0f + 6.0f * c, q = p2(13.0f - 9.0f * c);
		crunch_ph += 1.0f / (1.0f + 3.0f * c);
		if (crunch_ph >= 1.0f) {
			crunch_ph -= 1.0f;
			crunch_hold[0] = (float)roundi(sat(dl * g) * q) / q;
			crunch_hold[1] = (float)roundi(sat(dright * g) * q) / q;
		}
		const float m = 1.0f / (1.0f + 2.0f * c);
		dl = dl + c * (crunch_hold[0] * m * 1.6f - dl);
		dright = dright + c * (crunch_hold[1] * m * 1.6f - dright);
	}
	/* Glag's brushes' stir: a faint bed of low-passed noise, wandering */
	stir_a += (stir_want - stir_a) * 0.0002f;
	if (stir_a > 1e-5f) {
		stir_y += 0.2f * (noise() - stir_y);
		dl += stir_y * stir_a;
		dright += stir_y * stir_a;
	}
	/* Glag's XOR: crushed to fewer bits (11 down to 5), XORed with its own last sample */
	const float xa = snd[S_XOR];
	if (xa > 0.01f) {
		const int sh = 16 - (11 - (int)(6.0f * clampf(xa, 0.0f, 1.0f)));
		const float xm = 0.2f + 0.7f * clampf(xa, 0.0f, 1.0f), mk = 1.3f;
		const float wet = xm * mk * (1.0f / 32768.0f) * (float)(1 << sh), dk = (1.0f - xm) * mk;
		const int32_t ql = (int32_t)(clampf(dl, -1.0f, 1.0f) * 32767.0f) >> sh;
		const int32_t qr = (int32_t)(clampf(dright, -1.0f, 1.0f) * 32767.0f) >> sh;
		const float yl = (float)(ql ^ (xor_prev[0] >> 1)), yr = (float)(qr ^ (xor_prev[1] >> 1));
		xor_prev[0] = ql;
		xor_prev[1] = qr;
		dl = dl * dk + yl * wet;
		dright = dright * dk + yr * wet;
	}
	const float lv = snd[S_DR_LVL] * 0.6f * mg4[3] * arr_g[3];
	if (arr_glue == LL_GLUE_DUB)
		dd *= 3.0f;                                 /* (dub: the backbeat thrown into the echo) */
	drum_out_g = lv;
	*l += dl * lv;
	*r += dright * lv;
	*sv += v * lv;
	*sd += dd * lv;
}

/* v8: the hammer's knock */
static void hammer_hit(void)
{
	static const float ACC[3] = {1.0f, 0.62f, 0.75f};
	hm_env = 1.0f;
	hm_ph = 0.0f;
	hm_n = 0.0f;
	hm_f = 72.0f + 10.0f * h01(cur_st, 383u + (uint32_t)hm_k);
	hm_vel = ACC[hm_k % 3] * (0.85f + 0.3f * h01(cur_st, 384u + (uint32_t)hm_k));
	hm_k++;
}
/* ---- once a millisecond ---- */
static void control(void)
{
#ifdef LL_LEAN
	lgv_ms();
#endif
	/* v18: umbrella's, monolith's level, for their entrances (note_on, ent_run) */
	{
		const float e = en_e * (1000.0f / SR);
		en_e = 0.0f;
		en_s += (e - en_s) * (1.0f / 400.0f);
		en_l += (e - en_l) * (1.0f / 6000.0f);
		/* the leveler's aim: the last 0.1 s over the last 8 s (the mean of its decibels) by
		 * more than 4 dB, 0.7 of the rest taken off, 9 dB at most; its low-pass from 16 kHz
		 * down to 2.5 kHz with it */
		float gt = 1.0f;
		const float ds = 3.0103f * lg2(lv_s + 1e-8f);   /* (dB, -80 the floor) */
		lv_l += (ds - lv_l) * (1.0f / 8000.0f);
		if (eng && (eng->out.harmony == 4 || eng->out.harmony == 8)) {
			const float over = ds - lv_l - 4.0f;
			if (over > 0.0f)
				gt = p2(-(over * 0.7f < 9.0f ? over * 0.7f : 9.0f) * (1.0f / 6.0206f));
		}
		lv_gt = gt;
		/* (umbrella's level made up, +1.7 dB: the leveler and its low notes' trim took 2 dB
		 * off its median) */
		lv_mk += ((eng && eng->out.harmony == 4 ? 1.22f : 1.0f) - lv_mk) * 0.002f;
		const float red = 1.0f - lv_g;           /* (0 to 0.65) */
		lv_a = clampf(6.2832f * (16000.0f - 20000.0f * red) * (1.0f / SR), 0.3f, 1.0f);
	}
	/* v15: aurora's density: the lead's and arp's notes summed by their levels; past about one
	 * note at full level, down by its square root (to -8 dB), in 12 ms, back over 0.4 s */
	{
		float le = 0.0f;
		if (eng && eng->out.harmony == 7)
			for (int i = 0; i < NSLOT; i++) {
				const slot *q = &sl[i];
				if (q->on && (q->kind == K_LEAD || q->kind == K_ARPBASS))
					le += q->gv >= 0 ? q->gamp * q->amp : (q->sq ? q->env * q->env : q->env) * q->amp;
			}
		const float t = le > 0.5f ? clampf(p2(-0.5f * lg2(le * 2.0f)), 0.4f, 1.0f) : 1.0f;
		dens_g += (t - dens_g) * (t < dens_g ? 0.08f : 0.0025f);
	}
	/* v12: Glag's LFOs (ll_gv.h), a millisecond on */
	gv_vib += 5.1f * GV_DT;
	gv_vib -= (float)(int)gv_vib;
	gv_trem += 7.3f * GV_DT;
	gv_trem -= (float)(int)gv_trem;
	gv_les += (0.75f + 0.3f * GV_K[T_ORGAN].chr) * GV_DT;
	gv_les -= (float)(int)gv_les;
	gv_l0 = sinv(gv_les);
	{
		/* v9: the gust breathes once for every two chords, at every time: its phase follows
		 * the chord clock (a chord's seconds, the time rocker's scale), so the chords change
		 * twice as fast as the wind. Within a breath it is not a sine: a cosine bent by its own
		 * second and third (drifting on 37 s and 23 s), and a parabola's three arches */
		const float gs = clampf(snd[S_GUST], 0.0f, 1.0f);
		gust_t += 0.001f;
		if (gust_t > 7919.0f)
			gust_t -= 7919.0f;
		if (eng) {
			const ll_out *go = &eng->out;
			const float T = clampf(go->p[LP_CHORD], 1.0f, 120.0f) / p2(go->tpos);
			if (go->chord_count != gc_last) {
				if (gc_t > 0.5f && gc_last != 0xFFFFFFFFu)
					gc_per = gc_t;                     /* (the chords' own length, as they come) */
				gc_last = go->chord_count;
				gc_t = 0.0f;
			}
			const float Tm = gc_per > 0.5f ? gc_per : T;
			gc_t += 0.001f;
			const float tg = 0.5f * (float)(gc_last & 1023u) + 0.5f * clampf(gc_t / Tm, 0.0f, 1.0f);
			float e = tg - gph;
			if (e > 256.0f || e < -256.0f)
				gph = tg, e = 0.0f;
			gph += 0.002f * e;
		}
		float u = gph - (float)(int)gph;
		const float c1 = sinv(u + 0.25f);
		const float c2 = sinv(2.0f * u + 0.3f * sinv(gust_t * (1.0f / 37.0f)));
		const float c3 = sinv(3.0f * u + 0.2f * sinv(gust_t * (1.0f / 23.0f)) + 0.25f);
		float v3 = 3.0f * u;
		v3 -= (float)(int)v3;
		const float pa = 8.0f * v3 * (1.0f - v3) - 1.0f;
		const float g = clampf(0.5f - 0.5f * (0.6f * c1 + 0.2f * c1 * c2 + 0.12f * c3 + 0.12f * pa), 0.0f, 1.0f);
		/* (v16, asked: subtler, nothing coming in forcefully at x8: the swing narrows as
		 * time speeds up, and it rises no faster than about 6 dB a second) */
		const float gt = 1.0f + (0.35f + 1.1f * g * __builtin_sqrtf(g) - 1.0f) * (1.0f - 0.6f * env_fast);
		const float gw = 1.0f - gs + gs * gt;
		gust_g = gw > gust_g ? (gw - gust_g > 0.001f ? gust_g + 0.001f : gw) : gw;
	}
	if (hm_left > 0 && --hm_next <= 0) {
		hammer_hit();
		hm_left--;
		/* (now and then the third knock waits a beat longer: the man adjusting the nail) */
		hm_next = hm_iv + (hm_k % 3 == 2 && h01(cur_st, 385u) < 0.3f ? hm_iv / 2 : 0);
	}
	if (tw_cool > 0 && tw_left <= 0)
		tw_cool--;
	if (eng && eng->out.harmony == 11 && snd[S_TWINKLE] > 0.05f && play_s > 0.01f && tw_left <= 0 &&
		--tw_auto <= 0) {                          /* (v16: the box, its own clock) */
		tw_cool = 0;
		tw_start(0);
		tw_auto = 6000 + (int)(8000.0f * (0.5f + 0.5f * noise()));
	}
	if (tw_left > 0 && --tw_next <= 0 && eng) {
		const int m = tw_note[tw_k & 7];
		const int last = tw_left == 1;
		force_t = T_MBOX;                          /* (v11: on Glag's music box) */
		const int i = note_on(K_LEAD, (float)m, 0.45f, 1.0f, -0.6f + 1.2f * h01((uint32_t)tw_k, 386u), 0,
			tw_box ? 0.45f : 0.8f);   /* (v16: the box's softer, its edges rounder) */
		/* (v12: its envelope the music box's own, Glag's, ll_gv.h) */
		sl[i].amp = (tw_box ? 0.2f : 0.12f * env_slow) * snd[S_TWINKLE] * (last ? 0.85f : 1.0f);
#ifdef LL_DBG
		fprintf(stderr, "twinkle %d at %.2f\n", m, (double)now_t);
#endif
		tw_k++;
		tw_left--;
		tw_next = tw_box ? tw_iv + ((tw_k & 1) ? 40 : -40) :
			tw_iv * ((tw_k & 1) ? 1 : 2) / 2 + (int)(h01((uint32_t)tw_k, 387u) * (float)tw_iv * 0.8f);
	}
	for (int k = 0; k < NYQ; k++)                  /* (v13: umbrella's harpsichord, its second sixteenths) */
		if (ny_q[k].ms > 0 && --ny_q[k].ms == 0 && eng)
			bs_pluck(ny_q[k].kind, ny_q[k].m, ny_q[k].vel, ny_q[k].len, ny_q[k].pan, ny_q[k].br);
	/* v11: notes due on their own voices */
	if (fe_cool > 0)
		fe_cool--;
	if (rb_cool > 0)
		rb_cool--;
	if (gr_cool > 0)
		gr_cool--;
	for (int i = 0; i < EQN; i++)
		if (eq[i].ms > 0 && --eq[i].ms == 0 && eng && play_s > 0.01f) {
			force_t = eq[i].t;
			gv_echo_next = eq[i].echo;
			/* (v15: glass's ribbon on the comping's voices, which glass leaves free: on the
			 * lead's it took the vibes' slots and stole their ringing notes) */
			const int kk = eng->out.harmony == 6 && eq[i].t == T_RIBBON ? K_COMP : K_LEAD;
			/* (v18, rule 7 on lamplight's flute: no note a semitone over the chord now's tones) */
			const float em = eng->out.harmony == 12 ? (float)ll_r7_fix(eng, (int)eq[i].m) : eq[i].m;
			const int j = note_on(kk, em, 0.55f, eq[i].len, eq[i].pan, 0, 1.0f);
			gv_echo_next = 0;
			sl[j].amp = eq[i].vel;
			if (kk == K_COMP && eng->out.harmony == 6)
				sl[j].thr = -0.5f;                 /* (v16, asked: glass's ribbon kept out of the echo) */
			glog(L_COMP, eq[i].m, eq[i].vel, eq[i].len);
		}
	/* v11, the sequencer slower: Glag's Phase (Reich): two players on one twelve-note figure
	 * of the chord, the second a seventy-second faster until it is a pulse ahead, then locked
	 * there a while, then on to the next; after twelve, back in unison. The lead's voice and
	 * the music box, a pulse of a sixteenth (held to 0.12-0.28 s) */
	if (eng && eng->out.harmony == 14 && env_slow > 0.2f && play_s > 0.01f) {
		/* (v13: Piano Phase's own contour, its five notes the chord's root, third, fifth,
		 * octave and tenth: v11's figure had no third (root, ninth, eleventh, fifth, 13th),
		 * so a chord's change barely sounded in it while the bass walked on: it sat as if
		 * stuck in one key) */
		/* (v16, asked: at /8 it droned on: never two bars without a change: the second player
		 * a pulse ahead in a bar and a half, locked a bar, and every two bars (32 pulses) the
		 * figure turned to another of three contours, both players together) */
		static const int8_t E3F[3][12] = {{0, 2, 4, 7, 9, 2, 0, 7, 4, 2, 9, 7},
			{0, 4, 2, 7, 4, 9, 7, 2, 4, 0, 7, 9}, {7, 4, 2, 0, 2, 4, 9, 7, 4, 2, 0, 4}};
		const int8_t *E3 = E3F[rp_fig];
		const float pulse = clampf(0.5f * grid, 0.12f, 0.28f);
		const float lv = clampf((env_slow - 0.2f) * 1.6f, 0.0f, 1.0f) * snd[S_LD_LVL];
		if (!rp_on) {
			rp_on = 1;
			rp_na = 0.0f;
			rp_nb = 0.0f;
			rp_ka = rp_kb = rp_lock = rp_sec = rp_fig = 0;
			rp_off = rp_lt = 0.0f;
		}
		rp_na -= 0.001f;
		rp_nb -= 0.001f;
		if (rp_na <= 0.0f) {
			rp_na += pulse;
			const float m = (float)ll_midi(eng, pad_chord + E3[rp_ka % 12]) + 12.0f;
			/* (v12b: Reich's pulses stay pulses as time divides: with the slow time's 1.2 s
			 * swell no note was through its attack before the next took its slot: clicks) */
			pulse_n = 1;
			const int i = note_on(K_LEAD, m, 0.5f, 0.9f * pulse, -0.5f, 0, 0.9f);
			sl[i].amp = 0.2f * lv * (rp_ka % 12 == 0 ? 1.15f : 1.0f);
			rp_ka++;
			if (rp_ka % 32 == 0)
				rp_fig = (rp_fig + 1 + (h01((uint32_t)rp_ka, 398u) < 0.5f ? 1 : 0)) % 3;
		}
		if (rp_nb <= 0.0f) {
			const float sd = rp_lock ? pulse : pulse * (1.0f - 1.0f / 24.0f);
			rp_nb += sd;
			if (!rp_lock) {
				rp_off += pulse - sd;
				if (rp_off >= pulse) {               /* a pulse ahead: locked on A's beat */
					rp_off = 0.0f;
					rp_lock = 1;
					rp_lt = 0.0f;
					rp_sec++;
					rp_kb = rp_ka + rp_sec;
					rp_nb = rp_na;
				}
			}
			force_t = T_MBOX;
			pulse_n = 1;
			const float m = (float)ll_midi(eng, pad_chord + E3[rp_kb % 12]) + 12.0f;
			const int i = note_on(K_LEAD, m, 0.5f, 1.2f, 0.5f, 0, 1.0f);
			sl[i].amp = 0.24f * lv;
			rp_sl[rp_kb & 3] = i;
			rp_ag[rp_kb & 3] = sl[i].age;
			glog(L_COMP, m, 0.24f * lv, 1.2f);
			rp_kb++;
		}
		if (rp_lock) {
			rp_lt += 0.001f;
			if (rp_lt > 16.0f * pulse) {
				rp_lock = 0;                         /* on to the next */
				if (rp_sec >= 12) {
					rp_sec = 0;                      /* (back in unison) */
					rp_kb = rp_ka;
					rp_nb = rp_na;
					rp_lock = 1;
					rp_lt = -16.0f * pulse;
				}
			}
		}
	} else
		rp_on = 0;
	/* v8: the phasing pair: the figure's pulse a sixteenth (half a step); the second player
	 * slower by a drifting fraction, so it slides a pulse behind over ten to twenty seconds */
	if (eng && snd[S_PHASE] > 0.05f && play_s > 0.01f) {
		const float pulse = 0.5f * (grid > 0.05f ? grid : 0.05f);
		ph_drift += 0.001f / 31.0f;
		if (ph_drift >= 1.0f)
			ph_drift -= 1.0f;
		const float sl_b = 1.0f + 0.006f + 0.008f * (0.5f + 0.5f * sinv(ph_drift));
		ph_a += 0.001f / pulse;
		ph_b += 0.001f / (pulse * sl_b);
		for (int pl = 0; pl < 2; pl++) {
			float *ph = pl ? &ph_b : &ph_a;
			int *ix = pl ? &ph_ib : &ph_ia;
			if (*ph < 1.0f)
				continue;
			*ph -= 1.0f;
			const int d = ph_fig[*ix & 7];
			(*ix)++;
			if (d == R_)
				continue;
			float m = (float)ll_midi(eng, pad_chord + d) + voice_shift(1);
			/* (v18, the review on submerged, asked: its counter-line's notes a semitone over a
			 * chord tone (E and G over D#m6) moved to the chord tone; its rhythm as it was) */
			if (eng->out.harmony == 13)
				m = (float)ll_r7_fix(eng, (int)m);
			damp(ph_sl[pl], ph_ag[pl]);             /* (v16: its last let go, not stolen) */
			const int i = note_on(K_LEAD, m, 0.5f, 1.0f * pulse, pl ? 0.55f : -0.55f, 0, 0.9f);
			sl[i].amp = 0.2f * snd[S_PHASE] * snd[S_LD_LVL] * (d == ph_fig[0] ? 1.0f : 0.8f);
			ph_sl[pl] = i;
			ph_ag[pl] = sl[i].age;
		}
	}
	for (int i = 0; i < FQN; i++)                 /* (v9: the fill's hits) */
		if (fq[i].ms > 0 && --fq[i].ms == 0)
			fq_fire(i);
	for (int d = 0; d < NDRUM; d++)               /* (the backbeats held back) */
		if (pend_ms[d] > 0 && --pend_ms[d] == 0)
			drum_hit(d, pend_v[d]);
	for (int k = 0; k < LL_NP; k++)
		cur[k] += (tgt[k] - cur[k]) * 0.08f;
#ifdef LL_DEVICE
	{	/* (device: half the table each millisecond, each value every other, by 1 - 0.97^2) */
		static int half;
		half ^= 1;
		for (int k = half; k < S_N; k += 2)
			snd[k] += (snd_t[k] - snd[k]) * 0.0591f;
	}
#else
	for (int k = 0; k < S_N; k++)
		snd[k] += (snd_t[k] - snd[k]) * 0.03f;
#endif
	play_s += (play_t - play_s) * 0.004f;               /* about 0.25 s fade on PLAY */
	vol_s += (vol_t - vol_s) * 0.05f;

	/* the song's arrangement, gliding over about 70 ms; its effects over a beat or so */
	for (int k = 0; k < 5; k++)
		arr_g[k] += (arr_t[k] - arr_g[k]) * 0.015f;
	arr_dly += (arr_dly_t - arr_dly) * 0.004f;
	arr_wet += (arr_wet_t - arr_wet) * 0.003f;
	arr_cut += (arr_cut_t - arr_cut) * 0.01f;
	arr_fb += (arr_fb_t - arr_fb) * 0.004f;
	dub_fb += (dub_fb_t - dub_fb) * 0.002f;            /* (v15: half a second) */
	/* v6: slower times, the layers weave: each its own Euclidean rhythm (3 in 8, 5 in 13, 4 in
	 * 11, 5 in 9) at its own pace, so they cross-fade in and out of step with each other */
	{
		static const int WN[4] = {8, 13, 11, 9};
		static int WK[4] = {3, 5, 4, 5};
		static const float WP[4] = {2.0f, 1.5f, 2.5f, 1.25f};
		const float amt = clampf(snd[S_WEAVE], 0.0f, 1.0f) * env_slow;
		for (int k = 0; k < 4; k++) {
			/* (v8: slower the slower it goes, up to six times: tremolos over bars; each
			 * time round a layer's rhythm drawn again, 2 to 6 pulses) */
			wv_ph[k] += 0.001f / (WP[k] * (1.0f + 5.0f * env_slow) * (grid > 0.05f ? grid : 0.05f));
			if (wv_ph[k] >= (float)WN[k]) {
				wv_ph[k] -= (float)WN[k];
				WK[k] = 2 + (int)(h01(cur_st + (uint32_t)k, 347u) * 4.999f);
				if (WK[k] >= WN[k])
					WK[k] = WN[k] - 1;
			}
			const int i = (int)wv_ph[k];
			const int on = (i * WK[k]) % WN[k] < WK[k];
			wv_t[k] = amt < 0.01f ? 1.0f : on ? 1.0f : 1.0f - 0.85f * amt;
		}
	}
	/* v6: the room that comes and goes (room tone): about 26 s round, dry for most of it */
	crk_fph += 1.0f / (26.0f * 1000.0f);
	if (crk_fph >= 1.0f)
		crk_fph -= 1.0f;
	crk_fu = clampf(1.7f * (0.5f - 0.5f * sinv(crk_fph + 0.25f)) - 0.45f, 0.0f, 1.0f);
	/* Glag's brushes' stir: busier, a faint bed, wandering */
	stir_ph += 0.00013f;
	if (stir_ph >= 1.0f)
		stir_ph -= 1.0f;
	stir_want = 0.03f * clampf(snd[S_BRUSH], 0.0f, 1.0f) * clampf(snd[S_PAT_BRUSH], 0.0f, 1.0f) *
		(0.45f + 0.55f * sinv(stir_ph)) * arr_g[3] * play_t;
	/* Glag's glue: its gain from the peak, once a millisecond */
	{
		const float amt = clampf(0.1f + snd[S_GLUE], 0.0f, 1.0f);
		const float thr = -10.0f - 12.0f * amt, ratio = 1.5f + 4.5f * amt, knee = 6.0f;
		const float over = 6.0206f * lg2(glue_env + 1e-6f) - thr;
		float gr = over <= -knee ? 0.0f : over >= knee ? over : (over + knee) * (over + knee) / (4.0f * knee);
		gr *= 1.0f - 1.0f / ratio;
		const float mk = -thr * (1.0f - 1.0f / ratio) * 0.25f;
		glue_gt = p2((mk - gr) * 0.16610f);
	}

	const float morph = clampf(cur[LP_MORPH], 0.0f, 1.0f);
	const float res = clampf(cur[LP_RES], 0.0f, 1.0f);
	cutmul = p2(clampf(snd[S_CUT] + arr_cut, -4.0f, 3.0f));
	fc_base = 150.0f * p2(5.0f * morph) * cutmul;       /* 150 Hz dark .. 4.8 kHz thin */
	ll_morph_gains(morph, &g_lp, &g_bp, &g_hp);
	if (eng && eng->out.wt[10] + eng->out.wt[11] > 0.01f) {
		/* v16 (asked: tide and off-world thin all of a sudden; band-pass, notch, low-pass, not
		 * narrow): their morph low-pass to band-pass to notch (the low and high together, the
		 * middle out) and back to low-pass, never high-pass, never under half the low-pass */
		float a, b, c;
		if (morph < 0.4f) {
			const float q = morph * (0.25f / 0.4f);
			a = sinv(q + 0.25f), b = sinv(q), c = 0.0f;
		} else if (morph < 0.75f) {
			const float q = (morph - 0.4f) * (0.25f / 0.35f);
			a = 0.7f * sinv(q), b = sinv(q + 0.25f), c = 0.7f * sinv(q);
		} else {
			const float q = (morph - 0.75f) * (0.25f / 0.25f);
			a = 0.7f + 0.3f * sinv(q), b = 0.0f, c = 0.7f * sinv(q + 0.25f);
		}
		a = a < 0.5f ? 0.5f : a;
		const float w = clampf(eng->out.wt[10] + eng->out.wt[11], 0.0f, 1.0f);
		g_lp += w * (a - g_lp);
		g_bp += w * (b - g_bp);
		g_hp += w * (c - g_hp);
	}
	if (eng && eng->out.wt[4] > 0.01f) {
		/* v17 (asked: umbrella, more low-pass and notch sweeps): two slow sweeps of their own,
		 * the low-pass's cutoff over 19 s (down two octaves and back), and over 31 s a notch
		 * (the low and the high, the middle out) coming in and going */
		um_ph += 1.0f / (19.0f * 1000.0f);
		um_ph2 += 1.0f / (31.0f * 1000.0f);
		um_ph -= (float)(int)um_ph;
		um_ph2 -= (float)(int)um_ph2;
		const float w = clampf(eng->out.wt[4], 0.0f, 1.0f);
		const float tri = um_ph < 0.5f ? 2.0f * um_ph : 2.0f - 2.0f * um_ph;
		const float nt = 0.75f * clampf(sinv(um_ph2) * 1.4f, 0.0f, 1.0f);
		const float a = 1.0f - 0.2f * nt, b = 0.0f, c = 0.8f * nt;
		g_lp += w * (a - g_lp);
		g_bp += w * (b - g_bp);
		g_hp += w * (c - g_hp);
		fc_base *= p2(w * (-2.0f * tri * tri + 0.3f));
	}
	g_hp *= 1.8f;
	key_track = p2(-0.5f + 2.5f * morph);

#ifdef LL_LEAN
	const int mmc = lg_midi_mode();        /* (device: Glag plays the notes; no drone, slots or room to set) */
#else
	const int mmc = 0;
#endif
	if (!mmc) {
	/* drone: tones glide to the chord; the detune sets how many oscillators sound */
	for (int t = 0; t < PADT; t++)
		pad_f[t] += (pad_ft[t] - pad_f[t]) * 0.005f / (1.0f + 6.0f * env_slow + 10.0f * snd[S_GUST]);   /* (v8: the wind's chords glide) */
	float ws = 0.0f;
	const float pwv[4] = {snd[S_PAD_SINE], snd[S_PAD_TRI], snd[S_PAD_SAW], snd[S_PAD_SQR]};
	for (int j = 0; j < 4; j++)
		ws += pwv[j] > 0.0f ? pwv[j] : 0.0f;
	for (int j = 0; j < 4; j++)
		pad_w[j] = ws < 1e-3f ? (j == 2 ? 1.0f : 0.0f) :
			(pwv[j] > 0.01f * ws ? pwv[j] / ws * T_GAIN[j] : 0.0f);
	const float det = clampf(cur[LP_DETUNE], 1.0f, (float)PADV);
	float wsum = 0.0f, wv[PADV];
	for (int j = 0; j < PADV; j++) {
		wv[j] = clampf(det - (float)j, 0.0f, 1.0f);
		wsum += wv[j];
	}
	const float ext = clampf(snd[S_PAD_EXT], 0.0f, 1.0f);
	const float tone_w[PADT] = {1.0f, 1.0f, 1.0f, clampf(2.0f * ext, 0.0f, 1.0f),
		clampf(2.0f * ext - 1.0f, 0.0f, 1.0f)};
	float tsum = 0.0f;
	for (int t = 0; t < PADT; t++)
		tsum += tone_w[t] * PAD_TONE[t];
	const float norm = 2.15f / tsum / (1.0f + 0.5f * (wsum - 1.0f));
	for (int t = 0; t < PADT; t++)
		for (int j = 0; j < PADV; j++) {
			float l, r;
			pan_gains(PAD_PAN[j], &l, &r);
			const float w = wv[j] * PAD_TONE[t] * tone_w[t] * norm;
			pad_wl[t][j] = w * l;
			pad_wr[t][j] = w * r;
			pad_inc[t][j] = pad_f[t] * p2(PAD_CENTS[j] * (1.0f / 1200.0f)) * (1.0f / SR);
		}
	float sf = pad_f[0] * 0.5f;
	while (sf > 0.0f && sf < 36.0f)
		sf *= 2.0f;
	sub_f = sf;
	sub_inc = sub_f * (1.0f / SR);
	sub_g = 0.75f * clampf(snd[S_PAD_SUB], 0.0f, 1.0f);
	/* the swell: back in over S_PAD_SWELL seconds after each chord, the filter opening too */
	const float sw_s = snd[S_PAD_SWELL] * (1.0f + 2.0f * env_slow) + 2.5f * env_slow;
	if (swell_dn > 0) {                                /* (v7: down over a dozen ms, not at once) */
		swell_dn--;
		/* (v11: monolith's drone as time divides only leans back, over 0.15 s, and swells
		 * again: its chords never chop) */
		const int m8 = eng && eng->out.harmony == 8 && env_slow > 0.05f;
		swell += ((m8 ? 0.6f : 0.12f) - swell) * (m8 ? 0.02f : 0.2f);
	} else if (sw_s > 0.01f)
		swell += (1.0f - swell) * (3.0f / (sw_s * 1000.0f));
	else
		swell = 1.0f;
	/* v9, tide: the filter on tangled waves, not one sine: a long swell (19 s), a wave bent
	 * by a slower one (7.3 s by 41 s), a parabola's arches (11.3 s) and every few waves a
	 * set, bigger (a sample-and-hold, glided); all slower as time slows */
	float tdx = 0.0f;
	if (snd[S_SWEEP_X] > 0.01f) {
		tdx_t += 0.001f * (eng ? clampf(p2(eng->out.tpos), 0.25f, 4.0f) : 1.0f);
		if (tdx_t > 7919.0f)
			tdx_t -= 7919.0f;
		float u = tdx_t * (1.0f / 11.3f);
		u -= (float)(int)u;
		const int set = (int)(tdx_t * (1.0f / 31.0f));
		if (set != tdx_set) {
			tdx_set = set;
			tdx_hold = h01((uint32_t)set, 977u) * 2.0f - 1.0f;
		}
		tdx_sh += (tdx_hold - tdx_sh) * 0.0004f;
		tdx = 0.4f * sinv(tdx_t * (1.0f / 19.0f)) +
			0.25f * sinv(tdx_t * (1.0f / 7.3f) + 0.35f * sinv(tdx_t * (1.0f / 41.0f))) +
			0.15f * (8.0f * u * (1.0f - u) - 1.0f) + 0.3f * tdx_sh;
		tdx *= 1.8f * clampf(snd[S_SWEEP_X], 0.0f, 1.0f);
	}
	svf_set(&pad_c, pad_f[0] * p2(1.0f + 5.0f * morph + 1.5f * snd[S_THICK] * env_slow + tdx) * cutmul *
		(0.35f + 0.65f * swell),
		2.0f - 1.3f * res);
	trem_inc = clampf(0.5f * cur[LP_ARP_RATE], 0.6f, 6.0f) * (1.0f / SR);
	trem_d = clampf(snd[S_PAD_TREM], 0.0f, 1.0f);
	pad_mk = 0.12f * (1.0f + 2.5f * g_bp + 0.8f * g_hp);  /* band- and high-pass lose the body */
	tsub_w = eng ? clampf(eng->out.wt[10], 0.0f, 1.0f) : 0.0f;
	if (eng)                                       /* (v17: off-world's drone up, carrying the bass's rests) */
		pad_mk *= 1.0f + 1.2f * clampf(eng->out.wt[11], 0.0f, 1.0f);

	}
	/* wind: band-passed noise, its centre on the morph (the sweep moves it); v5: as time slows
	 * it mellows, pinker, its band down by up to 2.5 octaves and opening into a low-pass */
	wind_m += (env_slow_t - wind_m) * 0.001f;           /* (v6: over a second, every step) */
	svf_set(&wind_c, fc_base * 1.6f * p2(-2.5f * wind_m - 1.5f * snd[S_THICK] * wind_m -
		2.0f * clampf(snd[S_WIND_LP], 0.0f, 1.0f)),
		1.3f - 0.9f * res + 0.4f * wind_m);

	if (!mmc) {
	/* notes: each filter opens with its note */
	const float kl = 2.0f - 1.85f * res, kb = 1.5f - 0.6f * res;
	const float bass_b = p2(1.5f * (morph - 0.5f)) * cutmul, comp_b = p2(2.0f * morph - 0.5f) * cutmul;
	/* (v12b: the sequencer's square bass rounder as time divides: at slow time its raw edges
	 * clicked; the page's own choice, after monolith's) */
	const float seq_dark = eng && eng->out.harmony == 14 ? 1.0f - 0.6f * env_slow : 1.0f;
	for (int i = 0; i < NSLOT; i++) {
		slot *s = &sl[i];
		if (!s->on)
			continue;
		if (!s->pmark) {                         /* (v21: what the part plays, for the roll's key) */
			int t = 0, t2 = -1;
			for (int k = 1; k < NT; k++)
				if (s->w[k] > s->w[t])
					t = k;
			for (int k = 0; k < NT; k++)
				if (k != t && s->w[k] > 0.05f && (t2 < 0 || s->w[k] > s->w[t2]))
					t2 = k;
			int a = t, b = 31, pc = 100;
			if (s->gv >= 0 || s->horn)
				a = s->gv >= 0 ? s->gv : s->horn;
			else if (t2 >= 0) {
				b = t2;
				pc = (int)(100.0f * s->w[t] / (s->w[t] + s->w[t2]) + 0.5f);
			}
			part_tm[s->part] = (int32_t)(a | b << 5 | pc << 10);   /* (top timbre, the second (31 none), the top's share %) */
			s->pmark = 1;
		}
		if (s->gv >= 0) {
			/* v12: a Glag voice: its millisecond, as Glag makes it (ll_gv.h); no page filter */
			if (s->wait > 0) {
				for (int j = 0; j < SUB; j++)
					s->gbuf[j] = 0.0f;
			} else if (!gv_block(s, s->amp, i)) {
				s->on = 0;
			} else if (s->gv == T_SHIMMER && !s->gecho && s->gt < 0.0015f) {
				/* its echo an octave up, vel * 0.55, a dotted eighth later (glag_engine.c:
				 * 2456-2458; the page's beat is four of its grid's steps) */
				gv_echo_next = 1;
				eq_add(T_SHIMMER, s->gnote + 12.0f, 0.55f * s->amp, 1.0f, 0.0f, (int)(3.0f * grid * 1000.0f));
			}
			continue;
		}
		if (s->ot < 0 && s->mvt > 0) {
			/* (v20: fog's sax, its long note moving a step at its middle: slurred over ~15 ms,
			 * re-tongued with a dip of 30 % over 40 ms) */
			const int dn = s->n - s->mvt;
			s->opo += ((dn >= 0 ? s->mvd : 0.0f) - s->opo) * 0.07f;
			s->orr = p2(s->opo * (1.0f / 12.0f));
			const float u = dn < -960 || dn > 960 ? 1.0f : 1.0f - 0.3f * (1.0f - (float)(dn < 0 ? -dn : dn) * (1.0f / 960.0f));
			s->oa = u;
		}
		if (s->ot >= 0) {                          /* (v15: the ornament, this millisecond) */
			float po, a, b, vd;
			orn_eval(s, (float)s->n * (1.0f / SR), &po, &a, &b, &vd);
			s->opo += (po - s->opo) * 0.12f;        /* (a legato glide of about 8 ms) */
			s->ovph += 5.2f * 0.001f;
			if (s->ovph >= 1.0f)
				s->ovph -= 1.0f;
			const float x = s->opo + 0.22f * vd * sinv(s->ovph);
			s->orr = p2(x * (1.0f / 12.0f));
			s->oa += (a - s->oa) * 0.2f;
			s->ob = b;
		}
		/* (the horns carry their own filters: open over them) */
		const float gw = s->hw;
		switch (s->kind) {
		case K_LEAD:
		case K_ARPBASS:
			/* (the trumpet's and the sax's bell opening the louder it plays) */
			svf_set(&s->fc, s->f0 * key_track * s->bright * s->ob * cutmul * (1.0f + 10.0f * gw) *
				(0.7f + (0.3f + 3.0f * s->pluck) * s->env) * (s->kind == K_ARPBASS ? seq_dark : 1.0f), kl);
			break;
		case K_BASS:
			svf_set(&s->fc, s->f0 * (2.5f + 5.0f * s->env) * bass_b *
				(eng && eng->out.harmony == 8 ? 1.0f - 0.6f * env_slow : seq_dark), kb);   /* (v11: monolith slower, rounder) */
			break;
		default:
			svf_set(&s->fc, s->f0 * (2.0f + 3.0f * s->env) * (1.0f + 10.0f * gw) * comp_b, 1.4f);
			break;
		}
		if (s->horn) {
			/* Glag's: the two poles open with the level squared and the velocity, darker up
			 * the keyboard; the trumpet 950-2050 Hz at most, the sax 900-2100, the cello's
			 * 1000-2500 by its rosin */
			const float e2 = s->env * s->env, tone = s->tone;
			const float kt = clampf(p2(-(s->note - 48.0f) * (1.0f / 24.0f)), 0.35f, 1.3f);
			float fc;
			if (s->horn == T_CELLO) {
				fc = s->f0 * (1.6f + (1.5f + 5.0f * (0.3f + 0.7f * s->chr) * (0.4f + 0.6f * tone)) * e2) * kt;
				fc = clampf(fc, 80.0f, 1000.0f + 1500.0f * s->chr);
			} else {
				const float br = e2 * (0.6f + 0.4f * tone);
				fc = s->f0 * (1.05f + (0.8f + 2.2f * tone) * br) * kt;
				float cap = s->horn == T_BRASS ? 950.0f + 1100.0f * tone : 900.0f + 1200.0f * tone;
				if (s->shc >= 0) {
					/* v15: the shaped sax darker (asked: harsh up high): its cap 600-1300 Hz,
					 * darker again above C3 */
					cap = (600.0f + 700.0f * tone) * (s->note > 48.0f ? kt : 1.0f);
					fc *= 0.85f;
				}
				fc = clampf(fc < cap ? fc : cap, 60.0f, 3000.0f);
				s->zk = s->zg * (s->horn == T_BRASS ? 0.4f + 0.6f * br : 1.0f);
			}
			fc *= clampf(cutmul, 0.6f, 1.5f) * s->ob;
			s->hk = 1.0f - p2(-9.0647f * fc * (1.0f / SR));   /* (Glag's one pole: 1 - e^(-2 pi fc / sr)) */
			if (s->shc >= 0) {                     /* (v15: the contour, 9 dB a second at most) */
				const float t = sh_db(s->shc, (float)s->n / s->shl, s->shpk);
				s->shdb += clampf(t - s->shdb, -0.009f, 0.009f);
				s->shg = p2(s->shdb * (1.0f / 6.0206f));
			}
		}
	}

	}
	/* delay: steps of the grid, halved until it fits; the time glides like tape */
	float dt = clampf((float)roundi(snd[S_DLY_STEPS]), 1.0f, 8.0f) * grid;
	if (eng && (eng->out.harmony == 5 || eng->out.harmony == 13) && dub_mode >= 0)
		dt = DUB_STEPS[dub_mode] * grid;           /* (v8: the dub's echo, the tape sliding to it) */
	while (dt > 1.3f)
		dt *= 0.5f;
	{
		/* v18 (asked: dripping dubbier, weirder): the engineer at the desk. The echo's
		 * high-pass ridden slowly between 120 and 550 Hz (27 s round), so the repeats thin out
		 * and fill again; and now and then the tape spun: the echo's time pushed half as long
		 * again (or cut to two thirds) for half a bar and back, its repeats bending down (up)
		 * and returning as the tape slides */
		const float w5 = eng ? clampf(eng->out.wt[5], 0.0f, 1.0f) : 0.0f;
		if (dub_spin_left > 0 && --dub_spin_left == 0)
			dub_spin = 1.0f;
		dub_hp_ph += 0.001f / 27.0f;
		if (dub_hp_ph >= 1.0f)
			dub_hp_ph -= 1.0f;
		const float hf = 120.0f * p2(2.2f * w5 * (0.5f - 0.5f * sinv(dub_hp_ph + 0.25f)));
		dly_hpk = 6.2831853f * hf / SR;
		dt *= 1.0f + (dub_spin - 1.0f) * w5;
		while (dt > 1.3f)
			dt *= 0.5f;
	}
	dly_t = dt * SR;
	dly_a = clampf(6.2831853f * 600.0f * p2(4.5f * clampf(snd[S_DLY_TONE] + 2.0f * dub_fb, 0.0f, 1.0f)) / SR, 0.01f, 1.0f);

	/* reverb: the size sets the decay; the engine's reverb sets the level */
	const float verb = clampf(cur[LP_REVERB], 0.0f, 1.0f);
	const float size = clampf(snd[S_VERB_SIZE] + 0.35f * env_slow, 0.0f, 1.0f);
	const float rt = 0.6f + 9.4f * size * size;
	if (!mmc)
		for (int i = 0; i < 8; i++)
			fdn_g[i] = p2(-9.9657843f * (float)FDN_LEN[i] / (rt * SR));
	fdn_damp = clampf((0.15f + 0.6f * morph) * (0.6f + 0.6f * cutmul), 0.05f, 0.95f);
	wet_g = 0.9f * clampf(verb + arr_wet + 0.35f * snd[S_CRK_FORM] * crk_fu, 0.0f, 1.0f);
	dry_g = 1.0f - 0.45f * verb;
	pre_d = clampf(snd[S_VERB_PRE], 0.0f, 1.0f) * 0.15f * SR;
#ifdef LL_LEAN
	{	/* lean: the harbor's echo and reverb as Glag's amounts, its tempo and the echo's length
		 * in Glag's divisions (a dotted quarter, a half, -, -, -, an eighth, a dotted eighth, a
		 * quarter), the echo's steps read in sixteenths */
		const float m = clampf(snd[S_DLY_MIX] + arr_dly, 0.0f, 1.0f);
		const float fb = clampf(snd[S_DLY_FB] + 0.15f * env_slow + arr_fb + dub_fb, 0.0f, 0.85f);
		const float st = dt / (grid > 0.01f ? grid : 0.25f);
		const int ei = st < 2.5f ? 5 : st < 3.5f ? 6 : st < 5.0f ? 7 : st < 7.0f ? 0 : 1;
		lg_space(clampf(0.15f + 0.9f * m + 0.4f * (fb - 0.5f), 0.0f, 1.0f),
			clampf(0.15f + 0.8f * wet_g, 0.0f, 1.0f), 15.0f / (grid > 0.01f ? grid : 0.25f), ei);
	}
#endif
}

static inline float rd_frac(const float *b, int n, int pos, float d)
{
	float p = (float)pos - d;
	while (p < 0.0f)
		p += (float)n;
	int i = (int)p;
	if (i >= n)                          /* (v6: -1e-5 + n rounds to n in float: the pop) */
		i -= n;
	const float f = p - (float)(int)p;
	const int j = i + 1 == n ? 0 : i + 1;
	return b[i] + f * (b[j] - b[i]);
}

/* the drive, the lo-fi, the leveler and the glue (v20: one function, for the lean build too) */
static void post_dry(float *pl, float *pr)
{
	float l = *pl, r = *pr;
/* drive */
	{
		const float dv = clampf(snd[S_DRIVE], 0.0f, 1.0f);
		if (dv > 0.005f) {                         /* Glag's overdrive: soft saturation */
			const float g = 1.0f + 10.0f * dv, k = 1.0f / (0.75f + 0.3f * g), mx = clampf(3.0f * dv, 0.0f, 1.0f);
			const float vl = l * g, vr = r * g;
			l += mx * (vl / (1.0f + absf(vl)) * k - l);
			r += mx * (vr / (1.0f + absf(vr)) * k - r);
		}
	}
	/* lo-fi: fewer samples, fewer bits, darker */
	{
		const float lf = clampf(snd[S_LOFI], 0.0f, 1.0f);
		if (lf > 0.005f) {
			lofi_ph += 1.0f / (1.0f + 5.0f * lf);
			if (lofi_ph >= 1.0f) {
				lofi_ph -= 1.0f;
				const float q = p2(14.0f - 9.0f * lf);
				lofi_hold[0] = (float)roundi(l * q) / q;
				lofi_hold[1] = (float)roundi(r * q) / q;
			}
			const float a = 1.0f - 0.85f * lf;
			lofi_lp[0] += a * (lofi_hold[0] - lofi_lp[0]);
			lofi_lp[1] += a * (lofi_hold[1] - lofi_lp[1]);
			l += lf * (lofi_lp[0] - l);
			r += lf * (lofi_lp[1] - r);
		}
	}
	/* v18 (asked: umbrella and monolith "super loud when they come in"): the entrance
	 * leveler, parts coming in over the last few seconds' level pulled down in 10 ms and
	 * let back over 1.5 s, darker while it is; unity everywhere else */
	{
		const float e = l * l + r * r;
		lv_s += (e - lv_s) * (1.0f / (0.1f * SR));
		lv_g += (lv_gt - lv_g) * (lv_gt < lv_g ? 1.0f / (0.01f * SR) : 1.0f / (1.5f * SR));
		if (lv_g < 0.9999f || lv_a < 0.9999f) {
			lv_lp[0] += lv_a * (l - lv_lp[0]);
			lv_lp[1] += lv_a * (r - lv_lp[1]);
			l = lv_lp[0] * lv_g;
			r = lv_lp[1] * lv_g;
		} else {
			lv_lp[0] = l;
			lv_lp[1] = r;
		}
		l *= lv_mk;
		r *= lv_mk;
	}
	/* Glag's glue: both sides' peak, caught in 10 ms and let go over 250 ms; its gain is
	 * control()'s, gliding across the millisecond */
	{
		const float a = absf(l) > absf(r) ? absf(l) : absf(r);
		glue_env = a > glue_env ? glue_env + 0.00208f * (a - glue_env) : glue_env * 0.999917f;
		glue_g += (glue_gt - glue_g) * 0.02f;
		l *= glue_g;
		r *= glue_g;
	}
	*pl = l;
	*pr = r;
}

#ifdef LL_LEAN
/* the lean build: each millisecond Glag asks for it (lg_feed, inside its render, 24 kHz): the
 * synth's 48 samples, then each of the dry pair, the echo send and the reverb send through a
 * [1 2 1]/4 low-pass (zero at 24 kHz) and every other sample into Glag's mix */
#define lean_post post_dry
#ifdef LL_DEVICE
static int shed_tex;
void ls_shed(int on) { shed_tex = on != 0; }
#endif
#define LN_G 1.0f                          /* (the synth's level in Glag's mix) */
static void ls_core(float *L, float *R, int n);
static void lean_feed(float *hl, float *hr, float *e, float *v, int n)
{
	const float gs = sinv(0.25f + 0.25f * lg_w) * LN_G;
	if (gs < 1e-4f)                        /* (v22: held silent at 0001: not rendered at all) */
		return;
#ifdef LL_DEVICE
	if (shed_tex && lg_midi_mode()) {      /* (device, running hot: Glag's voices alone, the synth's
	                                        * textures out; its notes still scheduled) */
		smp_clk += (uint32_t)SUB;
		subpos = 0;
		control();
		return;
	}
#endif
	ln_i = 0;
	ls_core(0, 0, SUB);
	float *in[4] = {ln_l, ln_r, ln_e, ln_v}, *out[4] = {hl, hr, e, v};
	for (int c = 0; c < 4; c++)                /* (v22: already at 24 kHz) */
		for (int k = 0; k < n && k < SUB; k++)
			out[c][k] += gs * in[c][k];
}

void ls_render(float *L, float *R, int n)
{
	for (int i = 0; i < n; i++)
		lg_w += (lg_wt - lg_w) * 0.0005f;
	lg_weight(lg_w);
	lg_play(ln_playing && (lg_wt > 0.0f || lg_w > 0.01f || lg_midi_mode()));   /* (away: Glag's notes rest, its space rings; v22: or its voices play the harbor) */
	lg_render(L, R, n);
	const float g = vol_s * (1.0f / 0.7f);
	for (int i = 0; i < n; i++) {
		L[i] *= g;
		R[i] *= g;
	}
}
static void post_dry(float *pl, float *pr);
#endif
#ifdef LL_LEAN
static void ls_core(float *L, float *R, int n)
#else
void ls_render(float *L, float *R, int n)
#endif
{
	smp_clk += (uint32_t)n;
	for (int i = 0; i < n; i++) {
		if (subpos == 0) {
			control();
			/* (v22: the mutes and the weave glided once a millisecond, 48 samples' worth) */
			for (int k = 0; k < 4; k++) {
				mute_g[k] += (mute_t[k] - mute_g[k]) * 0.0015f * (float)SUB;    /* about 14 ms */
				wv_g[k] += (wv_t[k] - wv_g[k]) * (float)SUB * (0.0009f - 0.00075f * env_slow * snd[S_WEAVE]);   /* (the weave: 25 ms; v8: slow, 150 ms swells) */
				mg4[k] = mute_g[k] * wv_g[k] * (k == 1 || k == 2 ? dens_g : 1.0f);
			}
			int a = stir_a > 1e-5f || stir_want > 1e-5f;
			for (int k = 0; k < NSLOT; k++)
				a |= sl[k].on;
			sl_any = a;
			a = stir_a > 1e-5f || stir_want > 1e-5f;
			for (int k = 0; k < NDRUM; k++)
				a |= dr[k].on;
			dr_any = a;
			a = 0;
			for (int k = 0; k < NCRK; k++)
				a |= ck[k].on;
			ck_any = a;
		}
		const int sp = subpos;                       /* (v12: the sample in this millisecond) */
		subpos = subpos + 1 == SUB ? 0 : subpos + 1;
		float stl = 0.0f, str = 0.0f;                          /* (the lead and comping, dry) */

		float l = 0.0f, r = 0.0f, send = 0.0f, dsend = 0.0f, cl = 0.0f, cr = 0.0f;

		/* drone */
		const float body = clampf(cur[LP_BODY], 0.0f, 1.0f) * play_s;
		gate += ((chop_n > 0 ? 0.0f : 1.0f) - gate) * 0.01f;
		if (chop_n > 0)
			chop_n--;
		trem_ph += trem_inc;
		if (trem_ph >= 1.0f)
			trem_ph -= 1.0f;
#ifdef LL_LEAN
		if (body > 0.0005f && !lg_midi_mode()) {   /* (v22: away from 0001 Glag holds the chord) */
#else
		if (body > 0.0005f) {
#endif
			float pl = 0.0f, pr = 0.0f;
			for (int t = 0; t < PADT; t++)
				for (int j = 0; j < PADV; j++) {
					if (pad_wl[t][j] == 0.0f && pad_wr[t][j] == 0.0f)
						continue;
					const float dtp = pad_inc[t][j];
					float ph = pad_ph[t][j] + dtp;
					if (ph >= 1.0f)
						ph -= 1.0f;
					pad_ph[t][j] = ph;
					float v = 0.0f;
					if (pad_w[0] > 0.0f)
						v += pad_w[0] * sinv(ph);
					if (pad_w[1] > 0.0f)
						v += pad_w[1] * tri(ph);
					if (pad_w[2] > 0.0f || pad_w[3] > 0.0f) {
						const float sa = saw(ph, dtp);
						v += pad_w[2] * sa;
						if (pad_w[3] > 0.0f)
							v += pad_w[3] * sqr(ph, dtp, sa);
					}
					pl += v * pad_wl[t][j];
					pr += v * pad_wr[t][j];
				}
			sub_ph += sub_inc;
			if (sub_ph >= 1.0f)
				sub_ph -= 1.0f;
			const float sb = sub_g * sinv(sub_ph);
			const float ts = sinv(trem_ph);
			pad_as += (body * gate * swell * pad_mk * mg4[0] * arr_g[0] *
				(1.0f + 0.8f * snd[S_THICK] * env_slow) - pad_as) * 0.003f;   /* (v6: thicker as time slows) */
			const float a = pad_as;
			/* v8: as time slows, some of the oscillators get round the filter (low-passed
			 * once, softly), so its full sweep still has the thick synth under it */
			const float td = snd[S_THICK] * env_slow;
			thk_l += (pl - thk_l) * 0.2f;
			thk_r += (pr - thk_r) * 0.2f;
			const float dl = (svf_run(&pad_sl, &pad_c, pl, g_lp, g_bp, g_hp) * (1.0f - 0.3f * td) +
				0.45f * td * thk_l + sb) * a * (1.0f - trem_d * (0.5f + 0.5f * ts));
			const float drr = (svf_run(&pad_sr, &pad_c, pr, g_lp, g_bp, g_hp) * (1.0f - 0.3f * td) +
				0.45f * td * thk_r + sb) * a * (1.0f - trem_d * (0.5f - 0.5f * ts));
			const float ch = clampf(snd[S_PAD_CHORUS], 0.0f, 1.0f);
			l += dl * (1.0f - 0.5f * ch);
			r += drr * (1.0f - 0.5f * ch);
			cl += dl * ch;
			cr += drr * ch;
			send += 0.5f * (dl + drr);
			dsend += 0.3f * snd[S_CRK_FORM] * (dl + drr);   /* (v7: room tone's hum echoes) */
			/* v17 (asked: tide thin): a saw chord an octave under the drone's root, fifth and
			 * third, low-passed (two poles near 500 Hz), running underneath, its gliding the
			 * drone's */
			if (tsub_w > 0.01f) {
				float y = 0.0f;
				for (int k = 0; k < 3; k++) {
					tsub_ph[k] += 0.5f * pad_f[k] * (1.0f / SR) * (k == 1 ? 1.0007f : k == 2 ? 0.9994f : 1.0f);
					tsub_ph[k] -= (float)(int)tsub_ph[k];
					y += 2.0f * tsub_ph[k] - 1.0f;
				}
				tsub_lp[0] += (y - tsub_lp[0]) * 0.065f;
				tsub_lp[1] += (tsub_lp[0] - tsub_lp[1]) * 0.065f;
				const float z = tsub_lp[1] * a * tsub_w * 0.13f;
				l += z;
				r += z;
				send += 0.2f * z;
			}
		}

		/* wind */
		const float wind = clampf(cur[LP_NOISE], 0.0f, 1.0f) * play_s;
		if (wind > 0.0005f) {
			const float wlp = clampf(snd[S_WIND_LP], 0.0f, 1.0f);
			const float m = wind_m, a = wind * 0.3f * gust_g * mg4[0] * (1.0f - 0.25f * m) *
				(1.0f - 0.55f * snd[S_THICK] * m) * (1.0f - 0.6f * wlp);
			const float wlo = 0.4f + 0.45f * m + 0.4f * wlp, wbp = (0.75f - 0.35f * m) * (1.0f - 0.7f * wlp);
			float w[2];
			for (int c = 0; c < 2; c++) {
				const float x = noise();
				float *b = wind_pk[c];
				if (m > 0.001f) {                   /* white to pink */
					b[0] = 0.99765f * b[0] + x * 0.0990460f;
					b[1] = 0.96300f * b[1] + x * 0.2965164f;
					b[2] = 0.57000f * b[2] + x * 1.0526913f;
					w[c] = x + m * (0.22f * (b[0] + b[1] + b[2] + x * 0.1848f) - x);
				} else
					w[c] = x;
			}
			/* (v6: quieter, and as much low-pass as band from the start) */
			const float wl = svf_run(&wind_sl, &wind_c, w[0], wlo, wbp, 0.0f) * a;
			const float wr = svf_run(&wind_sr, &wind_c, w[1], wlo, wbp, 0.0f) * a;
			l += wl;
			r += wr;
			send += 0.3f * (wl + wr);
		}

		/* v16: wind's rain as time speeds up (x4 and faster): the drone and wind flutter, held
		 * a few tens of milliseconds at a time; then the top of it all low-passed (asked). v17
		 * (asked): no droplets; and past x1 the low-pass closes gradually, by x8 its cutoff 40 %
		 * lower and all of it through */
		{
			const float rn = clampf(snd[S_RAIN], 0.0f, 1.0f) * clampf((env_fast - 0.55f) * 3.0f, 0.0f, 1.0f) * play_s;
			if (rn > 0.001f) {
				if (--rn_hold <= 0) {
					const float u = 0.5f + 0.5f * noise(), u2 = 0.5f + 0.5f * noise();
					rn_hold = (int)(SR * (0.02f + 0.07f * u2));
					rn_t = u < 0.3f ? 0.3f : u < 0.5f ? 0.6f : 0.85f + 0.15f * u2;
				}
				rn_g += (rn_t - rn_g) * 0.005f;
				const float g = 1.0f - rn * (1.0f - rn_g);
				l *= g;
				r *= g;
			}
			const float tl = clampf(snd[S_TOP_LP], 0.0f, 1.0f);
			if (tl > 0.01f) {
				const float c = 0.37f * (1.0f - 0.4f * env_fast);   /* (two poles, about 3.5 kHz; v17: lower past x1) */
				const float bl = 0.7f + 0.3f * env_fast;
				tlp_l[0] += (l - tlp_l[0]) * c;
				tlp_l[1] += (tlp_l[0] - tlp_l[1]) * c;
				tlp_r[0] += (r - tlp_r[0]) * c;
				tlp_r[1] += (tlp_r[0] - tlp_r[1]) * c;
				const float mk = 1.0f + (0.35f + 0.25f * env_fast) * tl;   /* (what it takes away, back in level) */
				l = mk * (l + bl * tl * (tlp_l[1] - l));
				r = mk * (r + bl * tl * (tlp_r[1] - r));
			}
		}

		/* v16: dripping's siren */
		if (sn_t > 0.0f) {
			sn_t += 1.0f / SR;
			const float tgt = sn_t < sn_len ? 1.0f : 0.0f;
			sn_env += (tgt - sn_env) * (tgt > sn_env ? 0.0004f : 0.00015f);
			if (sn_t > sn_len + 1.5f)
				sn_t = sn_env = 0.0f;
			float u = sn_t * sn_rate;
			u -= (float)(int)u;
			const float f = sn_f * p2(0.7f * u * u);  /* (a whoop up, then back down: its wobble) */
			sn_ph += f * (1.0f / SR);
			if (sn_ph >= 1.0f)
				sn_ph -= 1.0f;
			const float y = (sinv(sn_ph) + 0.2f * sinv(2.0f * sn_ph)) * sn_env * 0.007f * mg4[0] * play_s;   /* (v17: 80 % quieter, asked) */
			l += 0.6f * y;
			r += 0.4f * y;
			dsend += 1.2f * y;
			send += 0.3f * y;
		}

		/* v8: the hammer, far off: a sine falling, a knock of noise, low-passed, mostly the room */
		if (hm_env > 1e-4f) {
			hm_ph += hm_f * (1.0f + 0.8f * hm_env * hm_env) * (1.0f / SR);
			if (hm_ph >= 1.0f)
				hm_ph -= 1.0f;
			hm_lp += (noise() - hm_lp) * 0.08f;
			const float y = (sinv(hm_ph) * hm_env + 0.6f * hm_lp * (hm_n < 400.0f ? 1.0f : 0.0f)) *
				hm_vel * snd[S_HAMMER] * play_s;
			hm_env *= 0.99965f;
			hm_n += 1.0f;
			l += 0.025f * y;
			r += 0.02f * y;
			send += 0.3f * y;
		}
		/* crackles, and the hats they became */
		since_step++;
		if (ck_any) {
			int hats = 0;
			for (int k = 0; k < NCRK; k++)
				hats |= ck[k].on && ck[k].hat && ck[k].wait <= 0;
			float met = 0.0f;
			if (hats) {
				for (int j = 0; j < 6; j++) {
					ck_met[j] += MET_HZ[j] * 2.3f * (1.0f / SR);
					if (ck_met[j] >= 1.0f)
						ck_met[j] -= 1.0f;
					met += ck_met[j] < 0.5f ? 1.0f : -1.0f;
				}
				met *= 1.0f / 6.0f;
			}
			for (int k = 0; k < NCRK; k++) {
				crackle *c = &ck[k];
				if (!c->on)
					continue;
				if (c->wait > 0) {
					c->wait--;
					continue;
				}
				const float x = noise();
				float y;
				float e = c->env;
				if (c->ramp > 0)                       /* (v6: in over 16 samples, never a step) */
					e *= 1.0f - (float)c->ramp-- * (1.0f / 17.0f);
				if (c->hat) {
					const float m = 0.55f * met + 0.5f * x;
					c->h1 += 0.55f * (m - c->h1);      /* two one-pole high-passes: above ~7 kHz */
					const float a = m - c->h1;
					c->h2 += 0.55f * (a - c->h2);
					y = (a - c->h2) * e * c->amp * 1.6f;
				} else if (c->ghost) {
					/* a brush: noise below 3 kHz; as time slows, more of what is above it */
					c->lp += c->lk * (x - c->lp);
					y = (c->lp + env_slow * 1.2f * (x - c->lp)) * e * c->amp;
				} else {
					c->lp += c->lk * ((x - c->hz) - c->lp);   /* (the click, low-passed) */
					c->hz = x;
					y = c->lp * e * c->amp;
				}
				c->env *= c->dec;
				if (c->env < 1e-4f)
					c->on = 0;
				const float mg = c->hat ? mg4[3] * arr_g[3] : mg4[3];   /* (v12b: the ghosts and vinyl too go with the groove's mute) */
				l += y * c->gl * mg;
				r += y * c->gr * mg;
				send += c->send * y;
				dsend += 0.6f * c->send * y;          /* (v7: the crackles echo too) */
			}
		}

		/* notes */
		vib_ph += 5.5f * (1.0f / SR);
		if (vib_ph >= 1.0f)
			vib_ph -= 1.0f;
		const float vib = sinv(vib_ph);
		const float ch = clampf(snd[S_PAD_CHORUS], 0.0f, 1.0f);
		if (sl_any)                                  /* (v22: none sounding, none looked at) */
		for (int k = 0; k < NSLOT; k++) {
			slot *s = &sl[k];
			if (!s->on)
				continue;
			if (s->wait > 0) {
				s->wait--;
				continue;
			}
			const float *w = s->w;
			float y;
			if (s->gv >= 0) {
				/* v12: a Glag voice, rendered in control() at 24 kHz and brought up by Glag's
				 * half-band: no page filter (Glag has none after its voices) */
				y = s->gbuf[sp] * GV_MIX[s->gv];
				goto gv_out;
			}
			if (s->attn > 0) {
				s->env += s->att;
				s->attn--;
			} else {
				if (s->gate > 0) {                         /* decay toward the sustain */
					s->env = s->sus + (s->env - s->sus) * s->dec;
					s->gate--;
				} else {                                   /* the release */
					s->env *= s->rel;
				}
				if (s->env < 1e-4f) {
					s->on = 0;
					continue;
				}
			}
			s->menv *= s->mdec;
			float inc = s->inc * s->orr;
			s->n++;
			if (s->horn && (float)s->n > s->vstart) {
				/* Glag's own vibrato: on long notes, late, growing over 1.5 s, 4.2 to 5.3 Hz */
				const float g = clampf(((float)s->n - s->vstart) / s->vgrow, 0.0f, 1.0f);
				s->vph += (4.2f + 1.1f * g) * (1.0f / SR);
				if (s->vph >= 1.0f)
					s->vph -= 1.0f;
				inc *= 1.0f + s->hw * s->vdep * g * sinv(s->vph);
			}
			if (s->vibd != 0.0f)
				inc *= 1.0f + s->vibd * vib * (s->wait_vib < 0.0f ? 1.0f :
					clampf(((float)s->n - s->wait_vib) * (1.0f / (1.5f * SR)), 0.0f, 1.0f));
			if (w[T_UPR] > 0.0f || s->scoop != 0.0f) {
				/* the upright's pluck sharp (0.12 semitones by the velocity, 2^-18t); the horns
				 * scooped up into the note (the sax 0.3 semitones, the trumpet 0.12, 2^-9t) */
				inc *= 1.0f + (0.0069f * s->tone * w[T_UPR] + 0.0578f * s->scoop * s->hw) * s->penv;
				s->penv *= s->scoop != 0.0f ? 0.99987f : 0.99974f;
			}
			float ph = s->ph + inc;
			if (ph >= 1.0f)
				ph -= 1.0f;
			s->ph = ph;
			const float s1 = sinv(ph);
			float x = 0.0f;
			if (w[T_TRI] > 0.0f)
				x += w[T_TRI] * T_GAIN[T_TRI] * tri(ph);
			if (w[T_SAW] > 0.0f || w[T_SQR] > 0.0f) {
				const float sa = saw(ph, inc);
				x += w[T_SAW] * T_GAIN[T_SAW] * sa;
				if (w[T_SQR] > 0.0f)
					x += w[T_SQR] * T_GAIN[T_SQR] * sqr(ph, inc, sa);
			}
			if (w[T_SINE] > 0.0f || w[T_EP] > 0.0f || w[T_VIBE] > 0.0f || w[T_UPR] > 0.0f) {
				const float c1 = sinv(ph + 0.25f), s2 = 2.0f * s1 * c1;
				const float s3 = s1 * (3.0f - 4.0f * s1 * s1);
				if (w[T_SINE] > 0.0f)                      /* Glag's Glow: sin, +2nd, -3rd */
					x += w[T_SINE] * s->gg * (s1 + s->gk2 * s2 - s->gk3 * s3);
				if (w[T_EP] > 0.0f) {                      /* Glag's Rhodes: FM 1:1, a bark */
					const float I = (0.12f + 0.75f * s->tone) * s->menv;
					x += w[T_EP] * T_GAIN[T_EP] * (sinv(ph + I * 0.15915494f * s1) + 0.06f * s2);
				}
				if (w[T_VIBE] > 0.0f) {                    /* Glag's vibes: the bar's 4th, the motor */
					const float c2 = 1.0f - 2.0f * s1 * s1, s4 = 2.0f * s2 * c2;
					float tr = 1.0f;
					if (s->chr > 0.2f) {
						const float u = (s->chr - 0.2f) * 1.25f;
						s->trem += (3.0f + 4.0f * u) * (1.0f / SR);
						if (s->trem >= 1.0f)
							s->trem -= 1.0f;
						tr = 1.0f - (0.15f + 0.4f * u) * 0.5f * (1.0f + sinv(s->trem));
					}
					x += w[T_VIBE] * T_GAIN[T_VIBE] * s->vhold * (s1 + s->menv * s->vk * s4) * tr;
				}
				if (w[T_UPR] > 0.0f) {                     /* Glag's upright: 2nd, 3rd, the finger */
					const float h2 = 0.42f + 0.25f * s->tone;
					const float h3 = (0.08f + 0.35f * s->tone) * (0.3f + 0.7f * s->menv);
					s->tlp += 0.0633f * (noise() - s->tlp);     /* (500 Hz) */
					s->thump *= 0.99896f;                       /* (20 ms) */
					x += w[T_UPR] * T_GAIN[T_UPR] * (s1 + h2 * s2 + h3 * s3 + 1.5f * s->thump * s->tlp);
				}
			}
			if (s->horn) {
				/* Glag's horns and cello: a saw (the sax's with its breath, the cello's with
				 * rosin) through two poles that open with the level; the Harmon's band or the
				 * cello's body beside it */
				const float sa = saw(ph, inc);
				float src = sa;
				if (w[T_SAX] > 0.0f) {
					const float nb = noise() * s->chr * 0.36f * (0.6f + 0.4f * sa);
					s->breath += 0.35f * (nb - s->breath);
					src += nb;
				}
				if (w[T_CELLO] > 0.0f)
					src += noise() * (0.015f + 0.03f * s->chr);
				const float k = s->hk;
				s->y1 += k * (src - s->y1);
				s->y2 += k * (s->y1 - s->y2);
				float hv = s->bo * s->y2;
				if (s->zk > 0.0f) {
					const float z = s->ba * s->z1 - s->bb * s->z2 + s->bg * s->y2;
					s->z2 = s->z1;
					s->z1 = z;
					hv += s->zk * z;
				}
				if (w[T_SAX] > 0.0f)
					hv += 0.2f * s->breath * k;
				x += s->hw * T_GAIN[s->horn] * hv;
			}
			if (w[T_BELL] > 0.0f) {                        /* FM 1:3.5, its index fading */
				float pm = s->pm + inc * 3.5f;
				pm -= (float)(int)pm;
				s->pm = pm;
				x += w[T_BELL] * T_GAIN[T_BELL] * sinv(ph + 0.25f * s->menv * sinv(pm));
			}
			if (s->kind == K_LEAD || s->kind == K_ARPBASS)
				y = svf_run(&s->fs, &s->fc, x, g_lp, g_bp, g_hp);
			else
				y = svf_run(&s->fs, &s->fc, x, 1.0f, 0.0f, 0.0f);
		gv_out:
			if (pe_any) {                            /* (v21: the part editor's level and low-pass) */
				const int pp = s->part;
				if (pe_k[pp] < 0.999f) {
					s->plp += pe_k[pp] * (y - s->plp);
					y = s->plp;
				}
				y *= pe_g[pp];
			}
			/* Glag's waveshapers, each note its own (so no two notes intermodulate): the
			 * Chebyshev exciter (the note brought to full scale by its own level, T2 the octave,
			 * T3 the twelfth, the level put back) on the lead and the comping; the fuzz (a
			 * biased hard clip, uneven halves) on the bass */
			if (s->kind == K_LEAD || s->kind == K_COMP) {
				const float a = snd[S_CHEB];
				if (a > 0.01f) {
					const float u = clampf(y * (1.0f / 1.3f), -1.0f, 1.0f), t2 = 2.0f * u * u;
					s->cdc += 0.002f * (t2 - s->cdc);
					y += 1.3f * a * (0.5f * (t2 - s->cdc) + 0.75f * u * (4.0f * u * u - 3.0f));
				}
			} else if (s->fzv > 0.0f) {
				/* v20 (asked: dripping's bass softer, less square, not the same every hit): a
				 * soft saturation, rounded, its drive drawn per note */
				const float d = 1.0f + 4.0f * s->fzv, z = y * d;
				y += s->fzv * (1.15f * z / (d * (1.0f + (z < 0.0f ? -z : z))) - y);   /* (unity for small notes) */
			} else {
				const float f = snd[S_FUZZ];
				if (f > 0.01f) {
					const float fz = (clampf(y * (3.0f + 22.0f * f) + 0.15f, -0.55f, 0.85f) - 0.15f) * 1.1f;
					y += f * (fz - y);
				}
			}
			y *= (s->sq ? s->env * s->env : s->env) * s->amp * s->shg * s->oa * s->lowg * mg4[s->kind == K_LEAD ? 1 : s->kind == K_COMP ? 3 : 2] *
				arr_g[s->kind == K_LEAD ? 1 : s->kind == K_COMP ? 4 : 2];
			if (s->ef) {
				y = ent_run(s, y);
				en_e += y * y;
			}
			float yl = y * s->gl, yr = y * s->gr;
			if (s->gv == T_ORGAN) {
				/* the Leslie: "the organ's level swaps between the sides" (glag_new.h:583,
				 * lsp 0.55, its phase once a block) */
				yl *= 1.0f + 0.55f * gv_l0;
				yr *= 1.0f - 0.55f * gv_l0;
			}
			/* (v12b: what it gives every bus, kept for a steal: before, only its dry sample
			 * was, and its chorus, verb and echo shares stopped dead and clicked through them) */
			float dl = yl, dr = yr, kc = 0.0f, ks, kd;
			switch (s->kind) {
			case K_LEAD:
				dl = yl * (1.0f - 0.3f * ch);
				dr = yr * (1.0f - 0.3f * ch);
				stl += dl;
				str += dr;
				kc = 0.4f * ch;
				ks = 1.0f;
				kd = 1.0f;
				break;
			case K_ARPBASS:
				ks = 0.5f;
				kd = 0.3f;
				break;
			case K_BASS:
				ks = 0.12f;
				kd = s->thr;
				break;
			default:
				dl = yl * (1.0f - 0.4f * ch);
				dr = yr * (1.0f - 0.4f * ch);
				stl += dl;
				str += dr;
				kc = 0.6f * ch;
				ks = 0.7f;
				kd = 0.5f + s->thr;                    /* (v15: a skank thrown) */
				break;
			}
			l += dl;
			r += dr;
			cl += kc * yl;
			cr += kc * yr;
			send += ks * y;
			dsend += kd * y;
			s->prevl = s->lastl;
			s->prevr = s->lastr;
			s->lastl = dl;
			s->lastr = dr;
			s->lastcl = kc * yl;
			s->lastcr = kc * yr;
			s->lasts = ks * y;
			s->lastd = kd * y;
		}
		/* (v12b: the lead's and comping's declick in their own dry sum, so the stutter keeps
		 * and replays it, and takes it out with them: kept outside it, the weave's loops at
		 * slow time replayed every steal's step, and let the declick through alone) */
		for (int k = 0; k < NGH; k++) {
			ghost *g = &gh[k];
			if (g->n <= 0)
				continue;
			g->n--;
			const float yl = g->c * g->l1 - 0.99584f * g->l2, yr = g->c * g->r1 - 0.99584f * g->r2;
			g->l2 = g->l1;
			g->l1 = yl;
			g->r2 = g->r1;
			g->r1 = yr;
			l += yl;
			r += yr;
			if (g->lead) {
				stl += yl;
				str += yr;
			}
		}
		l += dcl_sl;
		r += dcl_sr;
		stl += dcl_sl;
		str += dcl_sr;
		dcl_sl *= 0.993f;
		dcl_sr *= 0.993f;
		cl += dcl_cl;
		cr += dcl_cr;
		send += dcl_s;
		dsend += dcl_d;
		dcl_cl *= 0.993f;
		dcl_cr *= 0.993f;
		dcl_s *= 0.993f;
		dcl_d *= 0.993f;

		/* v6: the stutter: the lead's and comping's last eighth or sixteenth, again and again
		 * for a step or two, each pass faded in and out over 2 ms */
#ifdef LL_LEAN
		if (st_pos & 1) {
			st_buf[0][st_pos >> 1] = st_w(0.5f * (st_hl + stl));
			st_buf[1][st_pos >> 1] = st_w(0.5f * (st_hr + str));
		} else {
			st_hl = stl;
			st_hr = str;
		}
#else
		st_buf[0][st_pos] = st_w(stl);
		st_buf[1][st_pos] = st_w(str);
#endif
		if (st_left > 0 || st_g > 1e-4f) {
			st_g += ((st_left > 0 ? 1.0f : 0.0f) - st_g) * 0.01f;
			const int ip = (int)st_fi;
			int j = st_from + ip;
			if (j >= STN)
				j -= STN;
			const int j2 = j + 1 >= STN ? 0 : j + 1;
			const float fr = st_fi - (float)ip;
			const int a = ip, e = st_len - ip;
			const float wdw = a < 96 ? (float)a * (1.0f / 96.0f) : e < 96 ? (float)e * (1.0f / 96.0f) : 1.0f;
#ifdef LL_LEAN
			(void)j2;
			l += st_g * (wdw * st_rd(0, (float)j + fr) - stl);
			r += st_g * (wdw * st_rd(1, (float)j + fr) - str);
#else
			l += st_g * (wdw * (ST_R(st_buf[0][j]) + fr * (ST_R(st_buf[0][j2]) - ST_R(st_buf[0][j]))) - stl);
			r += st_g * (wdw * (ST_R(st_buf[1][j]) + fr * (ST_R(st_buf[1][j2]) - ST_R(st_buf[1][j]))) - str);
#endif
			st_fi += st_rate;
			if (st_fi >= (float)(st_len - 1))
				st_fi = 0.0f;
			else if (st_fi < 0.0f)
				st_fi = (float)(st_len - 2);
			if (st_left > 0)
				st_left--;
		}
		st_pos = st_pos + 1 == STN ? 0 : st_pos + 1;

		/* the kit */
		if (dr_any)
			drums(&l, &r, &send, &dsend);
		l += dcl_l;
		r += dcl_r;
		dcl_l *= 0.993f;
		dcl_r *= 0.993f;
#ifdef LL_LEAN
		/* lean: no chorus of its own (its share dry, a little to the reverb); the drive, the
		 * lo-fi, the leveler and the glue on the dry; then into Glag's mix (lean_feed) */
		l += cl;
		r += cr;
		send += 0.3f * (cl + cr);
		if (!lg_midi_mode())                 /* (v22: away from 0001, Glag's compressor alone on the textures) */
			lean_post(&l, &r);
		ln_l[ln_i] = l;
		ln_r[ln_i] = r;
		ln_e[ln_i] = dsend * (0.6f + 0.4f * clampf(snd[S_DLY_FB], 0.0f, 1.0f));
		ln_v[ln_i] = send * (0.2f + 0.5f * clampf(snd[S_VERB_SIZE], 0.0f, 1.0f));   /* (the bigger the room, the more in) */
		ln_i++;
		continue;
#endif

		/* chorus: two taps swaying 4..12 ms, a quarter cycle apart */
		cho_buf[0][cho_pos] = cl;
		cho_buf[1][cho_pos] = cr;
		cho_ph += 0.45f * (1.0f / SR);
		if (cho_ph >= 1.0f)
			cho_ph -= 1.0f;
		{
			const float d0 = (0.008f + 0.004f * sinv(cho_ph)) * SR;
			const float d1 = (0.008f + 0.004f * sinv(cho_ph + 0.25f)) * SR;
			const float ol = rd_frac(cho_buf[0], CHO_N, cho_pos, d0);
			const float orr = rd_frac(cho_buf[1], CHO_N, cho_pos, d1);
			l += ol;
			r += orr;
			send += 0.3f * (ol + orr);
		}
		cho_pos = cho_pos + 1 == CHO_N ? 0 : cho_pos + 1;

		/* delay: ping-pong, darkened and saturated in the loop */
		{
			dly_s += (dly_t - dly_s) * 0.00006f;
			const float ol = rd_frac(dly_buf[0], DLY_N, dly_pos, dly_s);
			const float orr = rd_frac(dly_buf[1], DLY_N, dly_pos, dly_s);
			const float fb = clampf(snd[S_DLY_FB] + 0.15f * env_slow + arr_fb + dub_fb, 0.0f, 0.85f);
			const float pp = clampf(snd[S_DLY_PP], 0.0f, 1.0f);
			float fl = fb * (pp * orr + (1.0f - pp) * ol);
			float fr = fb * (pp * ol + (1.0f - pp) * orr);
			const float xin = dsend;
			fl += xin;
			fr += (1.0f - pp) * xin;
			dly_lp[0] += dly_a * (fl - dly_lp[0]);
			dly_lp[1] += dly_a * (fr - dly_lp[1]);
			dly_hp[0] += dly_hpk * (dly_lp[0] - dly_hp[0]);    /* 120 Hz (v18: ridden in dripping) */
			dly_hp[1] += dly_hpk * (dly_lp[1] - dly_hp[1]);
			dly_buf[0][dly_pos] = sat(dly_lp[0] - dly_hp[0]);
			dly_buf[1][dly_pos] = sat(dly_lp[1] - dly_hp[1]);
			dly_pos = dly_pos + 1 == DLY_N ? 0 : dly_pos + 1;
			const float m = clampf(snd[S_DLY_MIX] + arr_dly, 0.0f, 1.0f);
			l += m * ol;
			r += m * orr;
			send += 0.5f * m * (ol + orr);
		}

		/* reverb: a pre-delay, four allpass diffusers, an eight-line feedback delay network */
		pre_buf[pre_pos] = send * 0.35f;
		float x = rd_frac(pre_buf, PRE_N, pre_pos, pre_d);
		pre_pos = pre_pos + 1 == PRE_N ? 0 : pre_pos + 1;
		{
			float *b = ap_buf;
			for (int a = 0; a < AP_N; a++) {
				const float vd = b[ap_pos[a]];
				const float v = x + 0.65f * vd;
				b[ap_pos[a]] = v;
				x = vd - 0.65f * v;
				if (++ap_pos[a] == AP_LEN[a])
					ap_pos[a] = 0;
				b += AP_LEN[a];
			}
		}
		float y[8];
		{
			float *b = fdn_buf;
			for (int j = 0; j < 8; j++) {
				y[j] = b[fdn_pos[j]];
				b += FDN_LEN[j];
			}
		}
		float m[8];
		for (int j = 0; j < 8; j++) {
			fdn_lp[j] += fdn_damp * (y[j] - fdn_lp[j]);
			m[j] = fdn_lp[j];
		}
		for (int h = 1; h < 8; h <<= 1)                     /* Hadamard: every line feeds all */
			for (int a = 0; a < 8; a += h << 1)
				for (int j = a; j < a + h; j++) {
					const float p = m[j], q = m[j + h];
					m[j] = p + q;
					m[j + h] = p - q;
				}
		{
			float *b = fdn_buf;
			for (int j = 0; j < 8; j++) {
				b[fdn_pos[j]] = 0.35355339f * m[j] * fdn_g[j] + ((j & 1) ? -x : x);
				if (++fdn_pos[j] == FDN_LEN[j])
					fdn_pos[j] = 0;
				b += FDN_LEN[j];
			}
		}
		const float wl = (y[0] - y[2] + y[4] - y[6]) * 0.5f;
		const float wr = (y[1] - y[3] + y[5] - y[7]) * 0.5f;
		l = l * dry_g + wl * wet_g;
		r = r * dry_g + wr * wet_g;

		/* tape: wow (0.55 Hz) and flutter (6 Hz) on a 5 ms delay */
		wow_buf[0][wow_pos] = l;
		wow_buf[1][wow_pos] = r;
		{
			const float wo = clampf(snd[S_WOW], 0.0f, 1.0f);
			wow_ph += 0.55f * (1.0f / SR);
			if (wow_ph >= 1.0f)
				wow_ph -= 1.0f;
			flut_ph += 6.1f * (1.0f / SR);
			if (flut_ph >= 1.0f)
				flut_ph -= 1.0f;
			const float d = 240.0f + wo * (110.0f * sinv(wow_ph) + 14.0f * sinv(flut_ph));
			l = rd_frac(wow_buf[0], WOW_N, wow_pos, d);
			r = rd_frac(wow_buf[1], WOW_N, wow_pos, d);
		}
		wow_pos = wow_pos + 1 == WOW_N ? 0 : wow_pos + 1;

		post_dry(&l, &r);

		/* out: DC blocked, the volume, a peak limiter (instant, 140 ms back) under the soft
		 * clip, so only a peak the limiter cannot catch in one sample reaches it */
		const float in2[2] = {l, r};
		float o2[2], vv[2];
		for (int c = 0; c < 2; c++) {
			dcy[c] = in2[c] - dcx[c] + 0.9987f * dcy[c];
			dcx[c] = in2[c];
			vv[c] = dcy[c] * vol_s * 1.4f;
		}
		{
			const float pk = absf(vv[0]) > absf(vv[1]) ? absf(vv[0]) : absf(vv[1]);
			lim_env = pk > lim_env ? pk : lim_env + (pk - lim_env) * 0.00015f;
			const float g = lim_env > 0.8f ? 0.8f / lim_env : 1.0f;
			vv[0] *= g;
			vv[1] *= g;
		}
		for (int c = 0; c < 2; c++) {
			/* (v16, asked: low notes blown out, popping in the bass: the old curve, 1.5 v -
			 * 0.5 v^3, bent every level, most the loud low sines that make the peaks; now
			 * straight (the same gain) to 0.75 and bending only above it, to the same top) */
			const float u = 1.5f * vv[c], au = absf(u);
			float y = u;
			if (au > 0.75f) {
				const float d = (au - 0.75f) * 4.0f;
				y = (0.75f + 0.25f * d / (1.0f + d)) * (u < 0.0f ? -1.0f : 1.0f);
			}
			o2[c] = y;
			const float av = absf(o2[c]);
			level = av > level ? av : level * 0.99995f;
		}
		/* v19: harbor 0001, the Glag engine's Lesnoto Brass, crossfaded in by its weight (equal
		 * power, over 40 ms), at the page's volume; held where it was while away, from the top
		 * after half a minute away */
		lg_w += (lg_wt - lg_w) * 0.0005f;
		if (lg_w > 1e-4f || lg_wt > 0.0f) {
			if (lg_away > (uint32_t)(30.0f * SR))
				lg_start();
			lg_away = 0;
			float ga, gb;
			lg_render(&ga, &gb, 1);
			const float gs = sinv(0.25f + 0.25f * lg_w), gg = sinv(0.25f * lg_w) * vol_s * (1.0f / 0.7f);
			L[i] = o2[0] * gs + ga * gg;
			R[i] = o2[1] * gs + gb * gg;
		} else {
			lg_away++;
			L[i] = o2[0];
			R[i] = o2[1];
		}
	}
}

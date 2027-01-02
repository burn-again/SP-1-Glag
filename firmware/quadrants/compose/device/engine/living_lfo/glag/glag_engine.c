/* SPDX-License-Identifier: MIT
 * Glag engine (glag_engine.h). One compilation unit; build it at -O2.
 *
 * Cost model (nRF52840, 64 MHz, 48 kHz: ~1333 cycles per stereo frame):
 *   - oscillators read a 1024-point sine table in RAM, phases are uint32 (wrap for free);
 *   - envelopes, indices and pitches are computed once per 24-sample sub-block and
 *     interpolated linearly inside it;
 *   - the echo runs at half rate and both delays store int16;
 *   - no double, no libm in the audio path.
 */
#include "glag_engine.h"
#include <string.h>

#define BARRIER() __asm__ volatile("" ::: "memory")

/* ================================================================ fast math */

/* 4096 points, read without interpolation: the error is harmonics ~60 dB down, and it is
 * three instructions instead of ten (16 KB of RAM well spent on this CPU). */
/* what runs every ms and is small: a host may give it a place in RAM, where the CPU needn't wait for the flash (quadrants/qd_glag.c) */
#ifndef GL_HOT
#define GL_HOT
#endif
#define TBL 4096
#define TBL_SHIFT 20
#ifdef GL_SIN_FLASH                              /* (or 0 KB: read from flash, for a little more time) */
#include "glag_sin.h"
#else
static float SIN[TBL + 1];
#endif

static inline float sin_u(uint32_t ph) { return SIN[ph >> TBL_SHIFT]; }   /* full turn = 2^32 */
const float *gl_sin_tab(void) { return SIN; }   /* (the Living LFO's lean build reads this table, not its own) */

/* 2^x, |x| < 60. Round-to-nearest split, 5th-order series on [-0.5, 0.5]: exact at 0, so
 * coefficients just below 1 come out right (a decay must not stop or grow). */
static GL_HOT float fexp2(float x)
{
	if (x < -125.0f)
		return 0.0f;                            /* (below 2^-125 the exponent would wrap: the shaped envelopes' room, long unused, went NaN) */
	int i = (int)(x + (x >= 0.0f ? 0.5f : -0.5f));
	float y = (x - (float)i) * 0.69314718f;
	float p = 1.0f + y * (1.0f + y * (0.5f + y * (0.16666667f + y * (0.04166667f + y * 0.00833333f))));
	union { float f; int32_t i; } u;
	u.f = p;
	u.i += i * (1 << 23);
	return u.f;
}
/* zeroing a big buffer, a word at a time, eight to a turn. The firmware's C library is built for
 * size and its memset stores a byte per loop (~6 cycles a byte): clearing the reverb's 32 KB took a
 * block and a half on the SP-1, and a piece change or a new reverb put a block past 200 % (seen on
 * hardware). n is in bytes, a multiple of 4, p word-aligned. (The loop is kept from being turned
 * back into a memset call.) */
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("no-tree-loop-distribute-patterns")))
#endif
static void clear32(void *p, uint32_t n)
{
	volatile uint32_t *w = (volatile uint32_t *)p;
	uint32_t k = n >> 2;
	for (; k >= 8u; k -= 8u, w += 8) {
		w[0] = 0u; w[1] = 0u; w[2] = 0u; w[3] = 0u;
		w[4] = 0u; w[5] = 0u; w[6] = 0u; w[7] = 0u;
	}
	for (; k; k--)
		*w++ = 0u;
}
static inline float mtof_calc(float m) { return 440.0f * fexp2((m - 69.0f) * (1.0f / 12.0f)); }
/* a note's frequency, remembered: most voices ask again every millisecond for a note that hasn't
 * moved. A small table keyed on the note's exact bits, so it returns exactly what the sum does */
static GL_HOT float mtof(float m)
{
	static uint32_t key[64];
	static float val[64];
	union { float f; uint32_t u; } b;
	b.f = m;
	const uint32_t h = (b.u ^ (b.u >> 11) ^ (b.u >> 19)) & 63u;
	if (key[h] == b.u + 1u)                      /* (+1: an empty slot never matches) */
		return val[h];
	const float v = mtof_calc(m);
	key[h] = b.u + 1u;
	val[h] = v;
	return v;
}
/* The instruments run at half rate (24 kHz) and are brought back up to 48 kHz after the mix:
 * nearly half the cost of every voice, for nothing above 12 kHz (heard in round 2 of the
 * reverb audition; only a fully buzzing Shimmer aliased noticeably, dry). */
#ifndef VOICE_HALF
#define VOICE_HALF 1                     /* 0: full rate, for measuring the half rate's cost on a computer */
/* the control layer (envelopes, notes, macros, song mode) runs once every GL_CTL_N sub-blocks, its
 * ramps spread over that many (2: every 2 ms, measured on the SP-1 at 6.5 points cheaper than every
 * millisecond and not heard); and the space mixed into the voices at 24 kHz, one half-band bringing
 * both up (1.5 points; its own converter's images gone). Both the default since 0.7 */
#ifndef GL_CTL_N
#define GL_CTL_N 2
#endif
#ifndef GL_SPACE24
#define GL_SPACE24 1
#endif
#define GL_SPACE24_DEF GL_SPACE24
#endif
#define VSUB (GL_SUB >> VOICE_HALF)
#ifdef GL_OUT_FIXED                      /* the busiest loops four at a time (the same sums, fewer branches) */
#define GL_UNROLL4 _Pragma("GCC unroll 4")
#else
#define GL_UNROLL4
#endif
#ifdef GL_HOST_PADS
#define GL_UNROLL_H GL_UNROLL4       /* (these loops unrolled only for a host that asks: the same sums) */
#else
#define GL_UNROLL_H
#endif
#if defined GL_HOST_CROSS || defined GL_HOST_DESCENTS
#define GL_UNROLL_X GL_UNROLL4       /* (and these) */
/* n zeros, a multiple of eight, eight to a turn */
#define GL_ZERO(x, n) for (float *z_ = (x), *e_ = z_ + (n); z_ < e_; z_ += 8) \
		z_[0] = z_[1] = z_[2] = z_[3] = z_[4] = z_[5] = z_[6] = z_[7] = 0.0f;
#else
#define GL_UNROLL_X
#endif
/* (runtime, so a test build can switch them while it plays: the control layer's period in
 * sub-blocks and its ramps' reciprocal length; and the space mixed in at 24 kHz) */
static uint8_t opt_ctl_n = GL_CTL_N, opt_space24 = GL_SPACE24_DEF;
#ifdef GL_HOST_DESCENTS
static uint32_t ctl_count;                      /* control()'s, counted */
static uint8_t gl_lean;                         /* the descents as an SP-1 could play them: the same notes, voices and room, worked out more cheaply */
/* what a saw's corner takes off, beside a wrap (blep_saw's own curve); r: 1 / ic */
static inline float saw_edge(uint32_t pc, uint32_t ic, float r)
{
	if (__builtin_expect(pc + ic >= 2u * ic, 1))
		return 0.0f;
	const float x = (float)(int32_t)pc * r;     /* -1 .. 0 before the wrap, 0 .. 1 after */
	return x < 0.0f ? x * x + x + x + 1.0f : x + x - x * x - 1.0f;
}
#define SAW_AT(pc) ((float)(int32_t)((pc) ^ 0x80000000u))       /* times 2^-31: the saw without its corners rounded */
#endif
static float ctl_inv = 1.0f / (float)(VSUB * GL_CTL_N);
#define VSR (GL_SR / (float)(1 << VOICE_HALF))
static inline uint32_t hz_inc(float hz) { return (uint32_t)(hz * (89478.485f * (float)(1 << VOICE_HALF))); }
static inline uint32_t hz_inc48(float hz) { return (uint32_t)(hz * 89478.485f); }   /* 2^32 / 48000 */
static inline float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
/* coefficient that falls by 60 dB over t seconds, applied every `dt` seconds */
static inline float dcoef_calc(float t, float dt) { return fexp2(-9.9658f * dt / t); }
#ifdef GL_HOST_DESCENTS
/* (nearly every envelope asks the same again each time: remembered by its two numbers, so it is the sum's own answer) */
static struct { float t, dt, k; } dc_mem[32];
static inline float dcoef(float t, float dt)
{
	union { float f; uint32_t u; } b;
	b.f = t;
	const uint32_t i = (b.u >> 16 ^ b.u >> 8) & 31u;
	if (__builtin_expect(dc_mem[i].t != t || dc_mem[i].dt != dt, 0)) {
		dc_mem[i].t = t;
		dc_mem[i].dt = dt;
		dc_mem[i].k = dcoef_calc(t, dt);
	}
	return dc_mem[i].k;
}
#else
#define dcoef dcoef_calc
#endif
#ifdef GL_HOST_DESCENTS                         /* (the same, for a t that never changes: worked out when dt does) */
#define DCOEF(t, dt) ({ static float d_ = -1.0f, k_; if (d_ != (dt)) { d_ = (dt); k_ = dcoef((t), d_); } k_; })
#else
#define DCOEF(t, dt) dcoef((t), (dt))
#endif
static inline float fmodf_pos(float x, float m) { x -= (float)(int)(x / m) * m; return x < 0.0f ? x + m : x; }
/* log2(x), x > 0: exponent from the bits, a cubic for the mantissa (control rate only) */
static float flog2(float x)
{
	union { float f; int32_t i; } u;
	u.f = x;
	float e = (float)(((u.i >> 23) & 255) - 128);
	u.i = (u.i & 0x007FFFFF) | 0x3F800000;                 /* mantissa in [1, 2) */
	float m = u.f;
	return e + (-0.34484843f * m + 2.02466578f) * m - 0.67487759f;   /* exponent - 128 + (log2 m + 1) */
}
/* lo..hi exponentially */
static inline float expmap(float v, float lo, float hi) { return lo * fexp2(v * flog2(hi / lo)); }
/* a phase increment per sub-block for `hz`, at the current speed */
static inline uint32_t sub_inc(float hz, float spd) { return hz_inc48(hz * spd) * GL_SUB; }
/* (the same for a phase the control layer moves, once every opt_ctl_n sub-blocks: before, those moved
 * a sub-block's step per tick, so with the control layer at 2 ms every vibrato and sway ran at half
 * its rate, 5.1 Hz heard as 2.55) */
#define ctl_inc(hz, spd) (sub_inc((hz), (spd)) * (uint32_t)opt_ctl_n)

/* ================================================================ random */

static uint32_t rng = 0x9E3779B9u;
static inline uint32_t rnd32(void)
{
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return rng;
}
static inline float rnd(void) { return (float)(rnd32() >> 8) * (1.0f / 16777216.0f); }
static inline int rndi(int n) { return (int)((rnd32() >> 8) % (uint32_t)n); }

/* ================================================================ names, steps */

const char *const GL_VOICE_NAME[GV_COUNT] = {"Pad", "Bells", "Bass", "Piano", "Marimba",
                                             "Drone", "Kalimba", "Flute", "Arp", "Swell",
                                             "EP", "Gong", "Pizz", "Shimmer", "Tails", "Pulse",
                                             "Strings", "Glow", "Seq", "Super",
                                             "Ribbon", "Funk", "Harp", "Harpsichord", "Kit",
                                             "Lite Kit", "Perc", "Organ", "Music Box", "Breath",
                                             "Chip", "Choir", "Koto", "Grains",
                                             "Trumpet", "Timpani", "Sax", "Cello", "Upright", "Haze", "Vibes", "Brushes", "Rhodes",
                                             "Guitar", "Prophet"};
const char *const GL_MODE_NAME[GL_NMODES] = {"Ionian", "Dorian", "Phrygian", "Lydian",
                                             "Mixolydian", "Aeolian", "Pent maj", "Pent min"};
static const uint16_t MODE_POOL[GL_NMODES] = {
	0xAB5, /* 0 2 4 5 7 9 11 */  0x6AD, /* 0 2 3 5 7 9 10 */  0x5AB, /* 0 1 3 5 7 8 10 */
	0xAD5, /* 0 2 4 6 7 9 11 */  0x6B5, /* 0 2 4 5 7 9 10 */  0x5AD, /* 0 2 3 5 7 8 10 */
	0x295, /* 0 2 4 7 9 */       0x4A9, /* 0 3 5 7 10 */
};

/* audition: twelve more scales, each carried by a preset (pieces 106 to 117, gl_piece) and not yet on the Mode
 * control (a saved patch keeps its mode as a place on that control) */
#define GL_NXSCALES 12
const char *const GL_XSCALE_NAME[GL_NXSCALES] = {"Harmonic minor", "Melodic minor", "Phrygian dominant", "Double harmonic", "Hungarian minor", "Lydian dominant", "Hirajoshi", "In-sen", "Whole tone", "Blues", "Octatonic", "Pelog"};
static const uint16_t XSCALE[GL_NXSCALES + 1] = {
	0x9AD, /* Harmonic minor: 0 2 3 5 7 8 11 */
	0xAAD, /* Melodic minor: 0 2 3 5 7 9 11 */
	0x5B3, /* Phrygian dominant: 0 1 4 5 7 8 10 */
	0x9B3, /* Double harmonic: 0 1 4 5 7 8 11 */
	0x9CD, /* Hungarian minor: 0 2 3 6 7 8 11 */
	0x6D5, /* Lydian dominant: 0 2 4 6 7 9 10 */
	0x18D, /* Hirajoshi: 0 2 3 7 8 */
	0x4A3, /* In-sen: 0 1 5 7 10 */
	0x555, /* Whole tone: 0 2 4 6 8 10 */
	0x4E9, /* Blues: 0 3 5 6 7 10 */
	0x6DB, /* Octatonic: 0 1 3 4 6 7 9 10 */
	0x18B, /* Pelog: 0 1 3 7 8 */
	0x6CD, /* (the world pieces' Ukrainian Dorian: 0 2 3 6 7 9 10; not one of the scale pieces') */
};
static uint8_t scale_x;                    /* 0 the Mode control's; n: XSCALE[n - 1] */
/* (audition: the noir songs' room and echo. REVERB's range was made for the ambient pieces, 5 to
 * 25 s, and the echo's feedback (0.45 to 0.85) for their slow bar-long repeats: at the noir side's
 * 42-58 bpm, a repeat every 2-3 s keeping 57 % of the last rang on for half a minute. There the
 * room's decay time is room_noir of the usual and the echo's feedback echo_noir of it (1, 1: the
 * old)) */
static float room_x = 1.0f, room_noir = 0.38f, echo_x = 1.0f, echo_noir = 0.62f;
/* (audition: the giallo and girl-group pieces, 171 on (glag_gg.h): which one (1..8, 0 none) and its
 * devices; the key lifted, the rounds played, the chorus's backbeat) */
static uint8_t gg_x, gg_f, gg_chorus, gg_rounds;
/* (audition: the world pieces, 179 on (glag_wm.h): which one (1..12, 0 none); the progression's bar
 * in pulses (a cycle or two of the piece's meter); each channel's detuning, semitones) */
#define WM_N 12
static uint8_t wm_x;
/* (audition: the outer album, 191 on (glag_xp.h): which piece (1..14, 0 none); each channel's device
 * (0: its voice plays); the echo's held loop worn each pass (Ferrite)) */
static uint8_t xp_x;
#ifdef GL_DEMO_PIECES
static uint8_t xp_dv[GL_NCH], xp_wear;
static float xp_trim = 1.0f;                 /* (the outer album: each track's level, matched) */
static int xp_render(int ch, float *A, float *B);
static float xp_wear_f(float y, uint32_t w);
#endif
#ifdef GL_DEMO_PIECES
static uint16_t wm_bar = 16;
static float wm_det[GL_NCH];
/* (World II, gl_world_style 1: asked for; on for the piece playing (its song form); each channel's
 * brightness as the section has it; a channel's own fuzz, 0 none) */
static uint8_t wm_v2, wm_sf;
static float wm_tone[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f}, wm_fz[GL_NCH];
#define WM_DET(ch) (wm_x ? wm_det[ch] : 0.0f)
#define WM_BAR0 (wm_x ? step_n % wm_bar == 0u : (step_n & 15) == 0)
#define WM_TONE(ch) (wm_sf ? wm_tone[ch] : 1.0f)
#define WM_SF wm_sf
#else
#define WM_DET(ch) 0.0f
#define WM_BAR0 ((step_n & 15) == 0)
#define WM_TONE(ch) 1.0f
#define WM_SF 0
#endif
static int8_t gg_key;
#define GGF_VOX 1u                         /* the choir on the lead's channel: one wordless soprano line */
#define GGF_BOX 2u                         /* the music box on the lead's channel: the phrases (a lullaby's hook) */
#define GGF_POUND 4u                       /* the piano pounds the chord in eighths, the left hand's root on 1 and 3 */
#define GGF_TRIP 8u                        /* ... in triplets (12/8) */
#define GGF_LIFT 16u                       /* the key up a semitone every third round, on round the twelve, never down */
#define GGF_SWOON 32u                      /* now and then the whole band sags in pitch and comes back (vertigo) */
#define GGF_DEEP 64u                       /* (the swoon deeper and more often) */
static void gg_round(void);
void gl_room_noir(float k, float e)
{
	room_noir = k > 0.05f ? k : 0.05f;
	echo_noir = clampf(e, 0.0f, 1.0f);
}

int gl_cp_steps(int cp) { return cp == CP_REGISTER ? 5 : 0; }
int gl_gp_steps(int gp) { return gp == GP_ROOT ? 12 : gp == GP_MODE ? GL_NMODES : 0; }
int gl_cp_centred(int cp) { return cp == CP_PAN; }
int gl_gp_centred(int gp) { return gp == GP_FILTER; }
float gl_tempo_bpm(float v) { return 20.0f + 100.0f * clampf(v, 0.0f, 1.0f); }
static int stepped(float v, int n) { int k = (int)(v * (float)(n - 1) + 0.5f); return k < 0 ? 0 : k >= n ? n - 1 : k; }

int gl_scale(int mode, int *pcs)
{
	int n = 0;
	uint16_t pool = MODE_POOL[(unsigned)mode < GL_NMODES ? mode : 0];
	for (int i = 0; i < 12; i++)
		if (pool & (1u << i))
			pcs[n++] = i;
	return n;
}

/* ================================================================ state */

volatile float gl_glow[GL_NCH];
volatile float gl_beat;
volatile uint8_t gl_chord_root;
volatile uint8_t gl_playing = 1, gl_frozen;
volatile float gl_speed = 1.0f;
/* Living LFO (harbor 0001): the clock slowed past the Tempo control's 20 BPM, 1 as Glag runs */
float gl_ext_tk = 1.0f;
/* (Living LFO: a hook on the dry instruments and the echo and reverb sends, 24 kHz, each 1 ms,
 * before the distortion and the effects: the page's stutters go in here) */
void (*gl_ext_pre)(float *hl, float *hr, float *e, float *v, int n) = 0;
volatile float gl_peak;

/* one oscillator voice: 2-op FM (or 1-op with feedback, or two carriers for the bass) */
typedef struct {
	uint32_t pc, pm, ic, im;       /* carrier / modulator phase and increment */
	float amp, ainc;               /* per-sample amplitude and its ramp */
	float idx, iinc;               /* per-sample modulation index (phase units) and ramp */
	float env, menv;               /* envelope states, per sub-block */
	float note, vel, ratio;
	uint8_t side;                  /* which half of the channel's stereo pair it plays in */
	float hold;                    /* flute: seconds left at full breath */
	float fb;                      /* flute: feedback memory */
	uint8_t stage;                 /* 0 idle, 1 attack, 2 decay / sustain, 3 release */
	/* the newer voices: a second carrier (swell) or modulator (EP's tine), its index, the
	 * seconds since the note began (gong, shimmer, tails) and a pitch bend in semitones */
	uint32_t pc2, pm2, ic2, im2;
	float idx2, iinc2, menv2, t, bend;
	/* the analog voices (strings, glow, seq, super): more saw phases, and a filter's states */
	uint32_t pc3, pc4, ic3, ic4;
	float f1, f2, fk, fq;
	uint8_t mnote;                 /* the MIDI note it is playing, + 1 (0: none) */
	float sfade;                   /* taken by the budget: fading out (1 .. 0; 0 not taken) */
	float gli;                     /* (city pop D: a slur's glide, semitones still to go to the note) */
} nvoice;
enum { ST_IDLE, ST_ATT, ST_DEC, ST_REL };

#define NV 4
/* plucked strings (Karplus-Strong), carved out of one buffer per channel: the kalimba's 3 of
 * 1024 samples, the harp's and the harpsichord's 8 of 384 (down to B1) */
#ifndef KS_N
#define KS_N 8
#endif
#define KS_BUF 3072
#define BELL_MAX 29
static const uint8_t BELL_LEN[4] = {13, 17, 23, 29};
static const float PAD_FACTOR[NV] = {1.0f, 1.31f, 1.62f, 1.93f};   /* unequal breaths */
/* Voices that spread their notes across two sides of the channel (pad, bells);
 * the rest are mono (their channel pan places them), which saves a buffer and half the mixing. SPREAD: how far each side sits
 * from the channel's pan. */
static const uint8_t STEREO[GV_COUNT] = {1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 1, 0, 0, 1,
                                        0, 0, 1, 1,
#ifdef GL_HOST_HITS
                                        0,             /* the kit: dry, one side */
#else
                                        1,
#endif
                                        1, 0, 1, 1, 0, 0, 1, 1, 1,     /* lite kit .. grains */
                                        0, 0, 0, 0, 0, 1, 1, 1, 1,    /* trumpet .. rhodes */
                                        1, 1};                        /* guitar, prophet */
static const float SPREAD[GV_COUNT] = {0.3f, 0.25f, 0.0f, 0.0f, 0.0f, 0.0f, 0.25f, 0.0f, 0.25f,
                                       0.35f, 0.0f, 0.0f, 0.0f, 0.3f, 0.3f, 0.2f, 0.35f, 0.0f, 0.0f, 0.4f,
                                       0.0f, 0.0f, 0.35f, 0.25f, 0.5f,
                                       0.3f, 0.0f, 0.4f, 0.25f, 0.0f, 0.0f, 0.35f, 0.3f, 0.45f,
                                       0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0.3f, 0.25f, 0.3f,
                                       0.25f, 0.4f};

/* the kit (glag_kit.h): a snare (also the roll's), and each sound's state */
typedef struct { float x1, y1, x2, y2, e1, e2, drop, dk, b, bk, n, nk, hp, l1, l2, lpk, nl, drive, lo; } kit_snare;
typedef struct {
	float k_x[5], k_y[5], k_e[5], k_amp[5], k_dec[5], k_glide, k_gk, k_att, k_ai, k_nz, k_nzk, k_lp, k_lpk;
	kit_snare sn;
	uint32_t h_ph[6];
	float h_a, h_k, h_s0, h_s1, h_t, h_len, h_f, h_grit, h_lpk, h_lp, h_lpe, h_fc0, h_fenv, h_lo, h_bp, h_hp, h_l2, h_l3;
	float ha_v[2][2], hb_v[2][2], h_ad, h_c, h_s;
	uint32_t d_ic, d_im, d_pc, d_pm;
	float d_index, d_ik, d_a, d_k, d_fb, d_m1, d_m2;
	int d_grit;
	float t_len, t_t, t_a, t_prob, t_bp, t_fc, t_prox, t_w0, t_w1, t_ph0, t_c, t_lo, t_b, t_hp, t_r1, t_r2;
	float n_f1, n_sweep, n_fm, n_md, n_menv, n_cut, n_a, n_ak, n_att, n_p1, n_p2, n_lo1, n_bp1, n_lo2, n_bp2, n_dc, n_pend;
	uint8_t r_n, r_i, r_mode, r_split;
	int8_t r_dir;
	float r_gap, r_accel, r_t, r_vel, r_hold, r_q, r_semis, r_acc, r_held;
	/* hits waiting a fraction of a step: off-grid slots, swing, triplets */
	float q_t[16], q_v[16];
	uint8_t q_l[16];
	/* the rotation (the macro's wildest trick): kick -> snare -> hat -> kick, a turn each segment */
	uint8_t rot_r, rot_left, rot_seg, rot_i;
	/* the colour after it (glag_kit.h): a comb or two (in the channel's string buffer), chord
	 * resonators, a through-zero FM sine, a soggy low-pass */
	uint16_t c_w;
	uint8_t c_sel;
	float c_d1, c_d2, c_lfo, c_lp1, c_lp2, c_t, c_tail, c_wl, c_wlp, c_roct, k_since;
	uint8_t vthr;
	float c_r1[3], c_r2[3], c_ra[3], c_rb[3], c_rg[3];   /* the resonators: states, coefficients, input gain */
	uint16_t c_rmask;              /* the chord they were set for */
	float c_ph, c_env, c_fast, c_s1, c_s2, c_relk, c_ceil, c_dc;
	uint8_t n_k, n_s, n_h;         /* hits counted, for the rule of threes */
	float up_prev, up_lp, c_l2, c_l3;     /* the last 12 kHz sample (for the 24 kHz rise); two more LFOs */
	uint8_t eo_k, eo_s, eo_h;      /* the euclidean rings turned by the macro */
	uint8_t r_tom;                 /* the roll's snare is playing toms */
	float e_lvl[8], e_t[8];        /* each sound's envelope (the tuning page's ADSR) */
	uint8_t e_st[8];
	float morph;                   /* the macro's morph (kit_macro) */
	/* the Lich models (after TINY): which are on for the hit sounding, and their states */
	uint8_t k_lich, h_lich, d_lich, t_lich, n_lich, ksd_on, rg_reg;
	uint16_t ksd_fill;              /* (audition: how much of the drum's burst is drawn) */
	uint8_t kc_play, kc_b;          /* (audition: the canvas kick played from its cache) */
	uint16_t kc_pos;
	float kc_g, kc_fr, kc_rate, kc_dk;
	float ksd_amp;
	uint16_t lf_reg, ksd_n, ksd_i;
	uint32_t kl_ph;
	float lf_cnt, lf_per, kl_f0, kl_fall, ksd_g, ksd_rough, ksd_env;
	float sh_e, sh_lvl, sh_p, rg_pa, rg_pb, rg_fa, rg_fb, rg_depth, rg_lp, lh_hp;
	/* evolving: the weird amount now (0 restrained .. 1 fully weird), the phrase's form, where it is */
	float weird;
	uint8_t ev_form, pos16, thr;   /* (thr: steps left of a delay throw) */
	kit_snare rs;
} kit_state;

typedef struct {
	uint8_t voice, want, fading;
	float fade;                    /* 0..1 switch fade */
	float lvl, lvl_inc;            /* level, interpolated */
	nvoice v[NV];
	uint8_t vnext;
	int last_note;
	/* pad */
	float cyc[NV], gap[NV];
	/* strings: the next voicing, chosen ahead in a quiet block (lead_voices) */
	int8_t lv_nt[3];
	uint8_t lv_ok, lv_differ, lv_stage;
	int lv_best;
	int lv_base;
	uint32_t lv_chord;
	float lv_from[3];
	/* bells */
	int8_t loop[4][BELL_MAX];
	uint8_t lpos[4];
	/* bass / drone */
	float glide_note, target_note, swell;
	/* arp */
	uint8_t arp_i, arp_dir;
	/* kalimba */
#ifndef GL_HOST_SMALL
	int16_t ks[KS_BUF];
#endif
	uint16_t ks_len[KS_N], ks_i[KS_N], ks_fill[KS_N];
	float ks_g[KS_N], ks_a[KS_N], ks_ea[KS_N], ks_elp[KS_N], ks_elp2[KS_N], ks_vel[KS_N];
	float ks_env[KS_N], ks_kd[KS_N];   /* an estimate of the string's level, for stopping it */
	/* harp, harpsichord: a tuning all-pass in the loop (its coefficient, memories), and how long
	 * until the damper falls (harpsichord) */
	float ks_c[KS_N], ks_x1[KS_N], ks_y1[KS_N], ks_hold[KS_N];
	uint8_t ks_next;
	/* harp: a rolled chord or a glissando, its notes waiting */
	int8_t hq[16];
	uint8_t hq_n, hq_i;
	float hq_t, hq_dt, hq_vel;
	float glow;
	uint32_t seen_chord;
	uint32_t lfo1, lfo2;           /* drone: index swell and breath */
	/* shimmer: the octave echo waiting to sound */
	float echo_at, echo_note, echo_vel;
	/* pulse: kick (phase, pitch, its fall's end, level, decay), shaker, click; a swung hit waiting */
	float pk_ph, pk_f, pk_fend, pk_a, pk_k, ps_a, ps_k, ps_x, pc_ph, pc_inc, pc_a;
	float ps_h, ps_y, ps_z, sn_m, sn_l;  /* the shaker's top, rolled off; the snare noise's filters */
	uint32_t pn;                   /* its own noise (xorshift): not the shared generator */
	float pc_k, sn_a, sn_k;        /* the click's decay; the snare's noise (grid mode) */
	float ps_p, sn_p;              /* (PULSE_SOFT audition) the shaker's and snare's level, rising to */
	float pend_t;
	uint8_t pend;                  /* (the mask fits: up to 127) */
	/* bells: a note waiting to sound, per loop */
	float bp_t[4], bp_note[4], bp_vel[4], bp_ratio[4];
	uint8_t bp_on, bp_fade;        /* (bp_fade: voices fading to make way for one) */
#ifndef GL_HOST_SMALL
	kit_state kt;                  /* the kit (glag_kit.h) */
#endif
} chan;

static gl_patch P;                         /* the patch the render plays */
static gl_patch post_buf[2];
static volatile uint32_t post_seq, post_seen = 0xFFFFFFFFu;

static volatile uint8_t cmd_play = 1, cmd_freeze, cmd_slow;
static volatile uint32_t cmd_next, cmd_panic, cmd_fresh, cmd_fresh_seed, cmd_crank;
static volatile uint8_t cmd_fresh_keep;   /* (the next fresh start leaves the space as it is: the noir album's changes) */
static uint32_t seen_crank, notes_fired;     /* the crank; notes begun (for it to find the next) */
static uint32_t seen_fresh;
static uint32_t seen_next, seen_panic;

/* harmony */
static int scale_pc[12], scale_n;          /* absolute pitch classes, ascending from the root */
static int root_pc, mode_cur = -1, root_cur = -1;
static int chord_deg, chord_pc[4], chord_n, chord_moves;
#ifdef GL_EXT_TEX
void (*gl_ext_tex)(float *HL, float *HR, float *V, uint32_t n, const int *chord, int nchord);
#endif
static uint32_t chord_count;
static uint16_t scale_mask, chord_mask;     /* bit pc: in the scale / in the chord */
static float chord_timer;
static uint8_t chord_pending;
/* audition: a piece's own chord progression (glag_new2.h) in place of the drift: which (0 none),
 * the chord in it, the bars it has had; and under it, the melody's notes (the scale with the
 * chord's own in place of their neighbours) and the chord's colour tones */
static uint8_t prog_x, prog_i, prog_bars;
static uint8_t prog_force;                 /* (the composer: a progression put on any piece, 1..78; 0 the piece's own) */
static int8_t scale_force = -1;            /* (the composer: -1 the piece's own scale, 0 the Mode control's, n XSCALE[n - 1]) */
/* city pop's D take (glag_new2.h has its phrasing): ph_d on; ph_slur_now the note being fired is
 * slurred. Its clock: a chord pushed ahead of the bar (d_push: this bar is its first), and in the
 * middle of a track now and then a bar of 7/8, one of 5/4 or two of 3/4 (d_odd the kind, d_odd_left
 * bars of it left, d_rep the 5/4's beat played twice, d_bar bars since the start, d_odd_at the
 * first bar another may come, d_odd_done how many so far) */
static uint8_t ph_d, ph_slur_now, d_push, d_odd, d_odd_left, d_rep, d_odd_done;
static uint16_t d_bar, d_odd_at;
/* City Pop II (163 on; its song form is glag_new2.h's): cp2_on; each channel's gain from the section
 * (gliding to cp2_gt) and whether it plays; the drums' fill into the next section, their hats opened,
 * a section's first downbeat marked; the lead's hook to state, its register, its phrase ends thrown
 * into the echo (cp2_thr: seconds of a throw left); the bass out for half a bar and a pickup; the
 * section's kind; the piece's bass a fretless or not, a disco octave line or not; the lead's arc */
static uint8_t cp2_on, cp2_mute[GL_NCH], cp2_fill, cp2_open, cp2_crash, cp2_hook, cp2_throw, cp2_drop, cp2_kind,
               cp2_fretless, cp2_disco, cp2_pc;
/* (its B: cp2_b on; the drums' adventure (a bridge, a break); the Rhodes played muted; the tempo's
 * give (a ritardando into the bridge's end and the last bars), glided to cp2_tkt) */
static uint8_t cp2_b, cp2_adv, cp2_epm;
static float cp2_tk = 1.0f, cp2_tkt = 1.0f;
/* (its C: cp2_c on (with B's ways under it); the space's wetness glided to cp2_wett (the drifts into
 * the echo and reverb); the master compressor set by C (cp2_comp, to undo it)) */
static uint8_t cp2_c, cp2_glue, cp2_dplus, cp2_spd;   /* (cp2_spd: D+, the space to be derived again) */   /* (cp2_dplus: D+, C+ with its drifts shaped) */
static float cp2_tf = 1.0f, cp2_wo;       /* (D+'s city-to-noir presets: the world's tempo, its added wetness) */
static float cp2_tft = 1.0f;              /* (... the tempo it glides to, slowly: from the pivot through the drift) */
static float cp2_sdl = -1.0f, cp2_srv = -1.0f, cp2_ex0 = -1.0f;   /* (D+: the amounts the space last read; the echo's own feedback before a dub) */
static uint8_t cp2_sn;
static float cp2_bin = 1.0f;              /* (D+: brushes coming in, 0 .. 1 over six seconds; their level its square) */
static uint8_t cp2_v0 = 255, cp2_m0;
/* (a test album's change of piece: the instruments faded without posting the patch again, and the
 * room's type held over from the last piece; 1 and -1, nothing, otherwise) */
static float inst_fade = 1.0f;
static int8_t room_lock = -1;     /* (... the drums' voice last control tick, and whether muted) */
static int cp2_key;                       /* (C+'s key change: semitones above the piece's key) */
static float filt_tgt;                    /* (the DJ filter's target, below; C+'s filter sweep moves it) */   /* (cp2_glue: C+, the glue between the moments; C as first made without it) */
#ifdef GL_DEMO_PIECES
static uint8_t cp2_comp;
#endif
static float cp2_wet, cp2_wett;
void gl_cp2_style(int b) { cp2_b = (uint8_t)(b >= 1); cp2_c = (uint8_t)(b >= 2); cp2_glue = (uint8_t)(b >= 3); cp2_dplus = (uint8_t)(b >= 4); }
static int8_t cp2_reg;
static float cp2_g[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f}, cp2_gt[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f}, cp2_thr[GL_NCH], cp2_p = 0.5f;
#ifdef GL_HOST_CROSS
/* (a host keeps the clock: glag_new2.h, gl_cross_begin; the channels it has, the sixteenths due) */
#define XC_UP 1.631f                              /* a level's: 8.5 dB, what the host's city pop is over this one's */
static uint8_t xc_on, xc_own, xc_due, xc_ring;
static float xc_lv[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f};
static float xc_heads = 1.0f;                    /* the echo's level, dipping while its heads change over */
static void xc_take(const gl_patch *q);
static void xc_tempo(float dt);
static void xc_tail(float dt);
void (*gl_cross_hook)(int ch, float note, float vel);
#define XC_PLAYS(c) (!xc_on || (c) || CH[0].voice == GV_BRUSH)     /* (the old drums are the host's) */
#else
#define XC_PLAYS(c) 1
#endif
static void cp2_tick(void);
static void f2_unison(int ch, int note, float vel, float hold);
static int f2_push_due(void);
static void f2_switch_early(void);
static void f2_reset(void);
static void room_clear(void);
#ifdef GL_NOTE_TRACE
float tr_nom[GL_NCH];                         /* (the test build's: where a waiting phrase note was written, in steps) */
#endif
/* audition: a space piece's tide (glag_new2.h): which (0 none), and each channel's activity under it */
static uint8_t tide_x;
static float tide_a[4] = {1.0f, 1.0f, 1.0f, 1.0f};
static float tide_d[4] = {1.0f, 1.0f, 1.0f, 1.0f};   /* (and its dry level: the sends left as they are) */
static float arc_d[4] = {1.0f, 1.0f, 1.0f, 1.0f};    /* (audition: the noir side's C take, a drum fading out and back) */
static uint16_t mel_mask, colour_mask;
static void prog_chord(void);
static int prog_len(void);
static int prog_bars_of(void);

/* time */
static float step_acc;                     /* 16ths */
/* Playworld's hooks (glag_play.h): per channel level and activity from the form, the pump, the
 * tape's ping-pong, the macros' shape, the key's travel */
static float w_lvl[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f}, w_act[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f};
/* song mode's drums: how they leave and come back (0 a fade over a bar and a half, 1 the same over
 * three, 2 the Kit peeling off sound by sound, the kick last, 3 that with a fill thrown into the
 * reverb as it starts); w_peel the Kit's place in it (1 all in) */
static uint8_t song_drums = 0;
static float w_peel[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f};
static uint8_t w_exit[GL_NCH];
void gl_song_drums(int style) { song_drums = (uint8_t)(style < 0 ? 0 : style > 3 ? 3 : style); }
static float pump_env, pump_tgt, sp_duck = 1.0f;
static float pump_prev[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f};   /* each channel's duck last block */
#ifdef GL_HOST_PADS
static float host_gain[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f};
void gl_ch_gain(int ch, float g) { host_gain[(unsigned)ch % GL_NCH] = g; }
#ifdef GL_HOST_SIDEC
static float host_dry[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f};       /* and what is heard of it past its sends to the echo and the reverb */
void gl_ch_dry(int ch, float g) { host_dry[(unsigned)ch % GL_NCH] = g; }
#define HOST_DRY(c) * host_dry[c]
#endif
#define OFF_ONE(x) ((x) != 1.0f)         /* (a host may turn a channel up as well) */
#else
#define OFF_ONE(x) ((x) < 1.0f)
#endif
#ifndef HOST_DRY
#define HOST_DRY(c)
#endif
static float str_up_prev[GL_NCH][2][3];      /* (Strings' light path: its upsampler's memory, each channel) */
static int w_pingpong, key_off, mode_swap, form_fill;
static float form_space = 1.0f, form_filt = -1.0f;
/* the master compressor: how much (0 off), its detector, the gain now and per sample */
static float comp_amt, comp_env, comp_g = 1.0f;
static uint8_t mac_shape[GL_NCH];
static uint32_t step_n;
static float speed = 1.0f, arc;
static float pbend = 1.0f;                 /* pitch only (Playworld's pump bends the notes as it ducks) */
static uint32_t lfo_vib, lfo_arc1, lfo_arc2, lfo_trem;
static uint8_t playing = 1, frozen, slowing;
static float freeze_in = 1.0f;             /* reverb input gain, ramps to 0 while frozen */
static float crank_open;                   /* a crank while frozen: the space open to it a moment */
static int tp_hold;                        /* frozen: the tape loop holds what it has */
static uint8_t rv_hold;                    /* the reverb held: frozen, or its hold alone (GF_HOLD_VERB) */

/* ================================================================ harmony */

static void harmony_update(void)
{
	int mode = stepped(P.g[GP_MODE], GL_NMODES);
	int root = (stepped(P.g[GP_ROOT], 12) + key_off + cp2_key + gg_key + 24) % 12;
	const int sx = scale_force >= 0 ? scale_force : scale_x;   /* (the composer may choose the scale) */
	if (mode_swap && !sx) {
		/* the relative major / minor: the same notes, another home. Where each mode sits in its
		 * major scale (Ionian .. Aeolian; the pentatonics as major and minor) */
		static const int8_t AT[8] = {0, 2, 4, 5, 7, 9, 0, 9};
		int maj = (root - AT[mode] + 12) % 12;
		if (mode == 6) { mode = 7; root = (maj + 9) % 12; }
		else if (mode == 7) { mode = 6; root = maj; }
		else if (mode == 0 || mode == 3 || mode == 4) { mode = 5; root = (maj + 9) % 12; }
		else { mode = 0; root = maj; }
	}
	if (sx)
		mode = 100 + sx;                  /* (an audition scale: the relative swap left alone) */
	if (mode == mode_cur && root == root_cur)
		return;
	int rel[12];
	if (sx) {
		scale_n = 0;
		for (int i = 0; i < 12; i++)
			if (XSCALE[sx - 1] & (1u << i))
				rel[scale_n++] = i;
	} else
		scale_n = gl_scale(mode, rel);
	scale_mask = 0;
	for (int i = 0; i < scale_n; i++) {
		scale_pc[i] = (rel[i] + root) % 12;
		scale_mask |= (uint16_t)(1u << scale_pc[i]);
	}
	mode_cur = mode;
	root_cur = root;
	root_pc = root;
	if (chord_deg >= scale_n)
		chord_deg = 0;
	chord_pending = prog_x ? 3 : 1;            /* rebuild the chord on the new scale now (a progression: the same chord) */
}

static void chord_build(void)
{
	if (prog_x) {
		prog_chord();
		return;
	}
	chord_n = (scale_n >= 7 && rnd() < 0.6f) ? 4 : 3;
	chord_mask = 0;
	for (int k = 0; k < chord_n; k++) {
		chord_pc[k] = scale_pc[(chord_deg + 2 * k) % scale_n];
		chord_mask |= (uint16_t)(1u << chord_pc[k]);
	}
	gl_chord_root = (uint8_t)chord_pc[0];
	chord_count++;
}

static void chord_next(void)
{
	/* a gentle walk: IV, V, vi, ii mostly, and home again after a few moves */
	static const int8_t MOVE[6] = {3, 4, 5, 1, -2, 2};
	static const uint8_t W[6] = {30, 22, 20, 14, 7, 7};
	if (prog_x) {                              /* the piece's progression: its next chord */
		prog_i = (uint8_t)((prog_i + 1) % prog_len());
		if (gg_x && prog_i == 0)
			gg_round();                        /* (the giallo and girl-group pieces: a round played) */
		chord_build();
		return;
	}
	if (chord_moves >= 3 && rnd() < 0.5f) {
		chord_deg = 0;
		chord_moves = 0;
	} else {
		int r = rndi(100), k = 0, acc = W[0];
		while (r >= acc && k < 5)
			acc += W[++k];
		chord_deg = (chord_deg + MOVE[k] + scale_n * 2) % scale_n;
		chord_moves = chord_deg ? chord_moves + 1 : 0;
	}
	chord_build();
}

static inline int in_chord(int pc) { return (chord_mask >> pc) & 1; }
/* (the city pop pieces' loops take the progression's notes, mel_mask: a borrowed chord's own in place
 * of the scale's that would rub against it; every other piece the scale as it was) */
static inline int in_scale(int pc) { return ((prog_x >= 9 ? mel_mask : scale_mask) >> pc) & 1; }

/* a melodic note in lo..hi: a chord tone with probability cb, else any scale tone;
 * mostly near the last note, never the same note twice */
static int pick_note(chan *c, int lo, int hi, float cb)
{
	int cand[48], n = 0, want_chord = rnd() < cb;
	int near = c->last_note >= lo && c->last_note <= hi && rnd() < 0.7f;
	for (int m = lo; m <= hi && n < 48; m++) {
		int pc = m % 12;
		if (!(want_chord ? in_chord(pc) : in_scale(pc)) || m == c->last_note)
			continue;
		if (near && (m - c->last_note > 7 || c->last_note - m > 7))
			continue;
		cand[n++] = m;
	}
	if (!n) {
		for (int m = lo; m <= hi && n < 48; m++)
			if (in_scale(m % 12))
				cand[n++] = m;
		if (!n)
			return lo;
	}
	int m = cand[rndi(n)];
	c->last_note = m;
	return m;
}

/* pitch class pc placed nearest to `from`, inside lo..hi (lo >= 0; hi - lo >= 11) */
static int place(int pc, float from, int lo, int hi)
{
	int m = lo + (pc - lo % 12 + 12) % 12;          /* the lowest pc in range */
	int f = (int)from;
	while (m + 12 <= hi && (m + 12 - f) * (m + 12 - f) <= (m - f) * (m - f))
		m += 12;
	return m;
}

/* ================================================================ per-voice ranges */

/* home note of each voice; REGISTER moves it by octaves (-2..+2) */
/* plucked or struck (bright into the reverb), rather than held */
static const uint8_t PLUCK[GV_COUNT] = {0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 0, 0, 0, 1, 0,
                                       0, 0, 1, 1, 1,
                                       1, 1, 0, 1, 0, 1, 0, 1, 0,
                                       0, 1, 0, 0, 1, 0, 1, 0, 1,
                                       1, 0,
#ifdef GL_HOST_TUNE
                                       1, 1, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 1, 0, 0, 1
#endif
                                       };
#ifndef GLOW_HOME
#define GLOW_HOME 69                       /* glow: A4, as it began (its top is cut instead) */
#endif
static const uint8_t HOME[GV_COUNT] = {57, 72, 38, 64, 72, 45, 72, 72, 67, 57, 60, 33, 67, 79, 64, 36, 57, GLOW_HOME, 55, 57,
                                      67, 40, 62, 60, 36,
                                      36, 60, 57, 72, 67, 67, 57, 62, 60,
                                      60, 41, 57, 50, 36, 60, 62, 36, 57,
                                      57, 57};

/* ---- the channel macro: a slow random glide pushing each voice's own controls around ----
 * Per voice, how far the macro moves:   tone  char  trem  oct   len   act */
static const uint8_t MW[GV_COUNT][6] = {
	{60, 50, 40,  0, 30, 20},   /* pad: brightness, detune, breathing tremolo */
	{50, 70,  0, 50, 30, 30},   /* bells: metal, octave leaps */
	{40, 60,  0, 30, 30, 20},   /* bass: glide and fifths, the odd octave */
	{60, 60, 20, 40, 40, 30},   /* piano: tine, octaves */
	{50, 80,  0, 50, 30, 40},   /* marimba: ratio, octaves */
	{80, 30, 30,  0,  0, 30},   /* drone: the index opens wider, interval shifts */
	{60, 60,  0, 50, 40, 40},   /* kalimba */
	{50, 80, 30, 30, 30, 20},   /* flute: vibrato */
	{50, 60, 20, 60, 40, 30},   /* arp: pattern, octave range */
	{60, 70, 30,  0, 30, 20},   /* swell: detune, vibrato */
	{60, 60, 60, 30, 30, 30},   /* ep: suitcase tremolo, tine */
	{50, 80,  0, 20, 30, 20},   /* gong: metal */
	{50, 60,  0, 60, 40, 40},   /* pizz: octave jumps */
	{50, 90, 30, 30, 30, 20},   /* shimmer: buzz */
	{50, 90,  0, 40, 40, 30},   /* tails: tail shape */
	{50, 60,  0,  0, 40, 50},   /* pulse: swing, brightness, hits */
	{80, 80, 30,  0, 40, 20},   /* strings: the filter swelling open and shut, the ensemble thickening */
	{60, 95, 50, 30, 40, 30},   /* glow: sine melting into triangle and back, a breathing tremolo */
	{95, 70,  0, 40, 70, 40},   /* seq: cutoff and decay swept wide (acid), the pattern turning */
	{85, 95, 20,  0, 30, 20},   /* super: the saws' spread breathing, the filter sweeping */
	{70, 70, 40, 30, 50, 30},   /* ribbon: the brass opening, brass to reed, longer phrases */
	{70, 80,  0, 30, 40, 60},   /* funk: fingers to slap, busier, more off the beat */
	{40, 90,  0, 40, 50, 40},   /* harp: plucks, rolled chords, glissandi */
	{40, 70,  0, 40, 50, 50},   /* harpsichord: the stops, the figures */
	{50, 90,  0,  0, 50, 50},   /* kit: the split (core -> tissue and Nord -> rolls), decays, hits */
	{50, 80,  0,  0, 50, 50},   /* lite kit: the groove, decays, hits */
	{50, 90,  0, 40, 40, 40},   /* perc: the material, octaves */
	{70, 60, 50,  0, 30, 20},   /* organ: the drawbars, a breathing swell */
	{50, 60,  0,  0, 40, 40},   /* music box (no leaps: nothing shrill) */
	{70, 70, 40, 30, 40, 30},   /* breath: tonal to airy */
	{60, 80,  0,  0, 50, 40},   /* chip: the width, into the arpeggio (no leaps) */
	{60, 90, 40,  0, 30, 20},   /* choir: the vowels */
	{50, 80,  0, 40, 50, 40},   /* koto: koto to sitar */
	{60, 90, 30, 40, 60, 50},   /* grains: their pitches, their length, how many */
	{50, 60,  0,  0, 40, 40},   /* trumpet: open to Harmon, phrases (no tremolo, no leaps) */
	{40, 70,  0,  0, 40, 40},   /* timpani: the mallets, rolls */
	{50, 70,  0,  0, 40, 40},   /* sax: breathier, phrases (no tremolo, no leaps) */
	{50, 60,  0,  0, 40, 30},   /* cello: tasto to ponticello (no tremolo) */
	{50, 70,  0,  0, 40, 40},   /* upright: walking more */
	{50, 90,  0,  0, 60, 50},   /* haze: how far back, how strange */
	{50, 70,  0,  0, 50, 40},   /* vibes: the motor, the pedal (no leaps) */
	{40, 60,  0,  0, 40, 40},   /* brushes: the ride, the taps */
	{50, 60,  0,  0, 40, 30},   /* rhodes: the bark, the tremolo */
	{50, 50,  0,  0, 40, 40},   /* guitar: the pick's brightness, the chorus */
	{60, 50, 20,  0, 40, 20},   /* prophet: the filter, the detune */
};
/* arp mode (glag_play.h): whether a channel is being played by it, and the held voices' short
 * envelope while it is */
static int arp_live(int ch);
static int midi_live(int ch);
static int arp_held(int voice);
static void arp_held_control(chan *c, int ch, float dt, float tone, float len);
/* audition only: another way to make a voice (0: as it is), to compare methods by ear */
/* the chosen ways (picked by ear from three each): Juno PWM strings, warm Glow, subtractive
 * Ribbon, the noise-plucked Harp */
static uint8_t alt_m[GV_COUNT] = {[GV_STRINGS] = 2, [GV_GLOW] = 2, [GV_RIBBON] = 1, [GV_HARP] = 1};
#define STR_ALT (gg_x ? 3 : alt_m[GV_STRINGS])   /* (the girl groups' strings: bowed) */
/* Strings, thinned (bits): 1 no chorus, 2 one filter for the chord, 4 a two-pole filter, 8 one saw
 * (no PWM), 16 two notes at most */
#ifdef GL_HOST_SMALL                             /* (never thinned, no shared chorus: their RAM goes with them) */
enum { str_thin = 0, cho_share = 0 };
void gl_str_thin(int mask) { (void)mask; }
void gl_cho_share(int m) { (void)m; }
#else
static uint8_t str_thin;
void gl_str_thin(int mask) { str_thin = (uint8_t)mask; }
#endif
/* audition: a cap on how many notes and hits start in one step (0 off); past it the least heard
 * give way (the Kit's ghosts, tissue, soft hats and clanks; the Strings' third note) */
static int drop_cap;
/* audition: one chorus for the Strings and the Kit (1 the Juno's way, 2 the Kit's two swaying taps),
 * fed from both channels after their levels, instead of one each */
#ifndef GL_HOST_SMALL
static uint8_t cho_share;
#endif
/* The light Strings and Super (on by default): the Strings' whole channel at 12 kHz (its notes,
 * filter and chorus; then back to 24), the Super's outer pair of saws plain (their steps not
 * smoothed: the same level, a little more alias under its filter). They cost 4.6 and 2.2 points
 * of a channel less. The full ones are kept: GL_LITE_DEFAULT=1 (or gl_lite(1)) brings them back,
 * gl_lite(0) uses the light ones only past the CPU budget (lite_update). (A light Kit was tried,
 * as it plays under the governor, and dropped: by ear it was much worse.) */
#ifndef GL_LITE_DEFAULT
#define GL_LITE_DEFAULT 2
#endif
static uint8_t lite_mask, lite_mode = GL_LITE_DEFAULT;   /* channels light; 0 by the budget, 1 never (the full ones), 2 every one it can */
void gl_lite(int mode) { lite_mode = (uint8_t)mode; }
int gl_lite_mask(void) { return lite_mask; }
int gl_lite_default(void) { return GL_LITE_DEFAULT; }
#define LITE(c) ((lite_mask >> (c)) & 1u)
#ifndef GL_HOST_SMALL
void gl_cho_share(int m) { cho_share = (uint8_t)m; }
#endif
static float shc_ring[512], shc_hp, shc_ph, shc_bus[GL_SUB];
static uint32_t shc_w;
static void shared_chorus(const float *in, float *L, float *R)
{
	if (cho_share == 1) {                         /* Juno: a triangle sweeping two taps in opposite directions */
		const float lo = 40.0f, span = 110.0f;
		float t0 = shc_ph < 0.5f ? 4.0f * shc_ph - 1.0f : 3.0f - 4.0f * shc_ph;
		shc_ph += 0.6f * (float)VSUB / VSR;
		shc_ph -= shc_ph >= 1.0f ? 1.0f : 0.0f;
		float t1 = shc_ph < 0.5f ? 4.0f * shc_ph - 1.0f : 3.0f - 4.0f * shc_ph;
		float dl = lo + span * (0.5f + 0.5f * t0), dr = lo + span * (0.5f - 0.5f * t0);
		const float dd = span * 0.5f * (t1 - t0) * (1.0f / VSUB);
		for (uint32_t i = 0; i < VSUB; i++) {
			float x = in[i];
			shc_hp += 0.039f * (x - shc_hp);
			shc_ring[shc_w] = x - shc_hp;
			float pl = (float)(shc_w + 512u) - dl, pr = (float)(shc_w + 512u) - dr;
			int il = (int)pl, ir = (int)pr;
			float fl = pl - (float)il, fr = pr - (float)ir;
			float a0 = shc_ring[il & 511], a1 = shc_ring[(il + 1) & 511], b0 = shc_ring[ir & 511], b1 = shc_ring[(ir + 1) & 511];
			L[i] += 0.42f * (a0 + fl * (a1 - a0));
			R[i] += 0.42f * (b0 + fr * (b1 - b0));
			dl += dd; dr -= dd;
			shc_w = (shc_w + 1u) & 511u;
		}
	} else {                                      /* the Kit's: two taps near 9 and 14 ms, swaying apart */
		shc_ph += 0.35f * (float)VSUB / VSR;
		shc_ph -= shc_ph >= 1.0f ? 1.0f : 0.0f;
		const float s = sin_u((uint32_t)(shc_ph * 4294967296.0f)), dp = 0.0025f * VSR;
		const float t1 = 0.009f * VSR + dp * s, t2 = 0.014f * VSR - dp * s;
		for (uint32_t i = 0; i < VSUB; i++) {
			shc_ring[shc_w] = in[i];
			float p1 = (float)(shc_w + 512u) - t1, p2 = (float)(shc_w + 512u) - t2;
			int i1 = (int)p1, i2 = (int)p2;
			float f1 = p1 - (float)i1, f2 = p2 - (float)i2;
			float a = shc_ring[i1 & 511] + f1 * (shc_ring[(i1 + 1) & 511] - shc_ring[i1 & 511]);
			float b = shc_ring[i2 & 511] + f2 * (shc_ring[(i2 + 1) & 511] - shc_ring[i2 & 511]);
			L[i] += 0.33f * (0.6f * a + 0.4f * b);
			R[i] += 0.33f * (0.4f * a + 0.6f * b);
			shc_w = (shc_w + 1u) & 511u;
		}
	}
}
static uint32_t step_nf0;
void gl_drop_cap(int n) { drop_cap = n; }
static inline int over_cap(void) { return drop_cap > 0 && (int)(notes_fired - step_nf0) >= drop_cap; }
/* audition: thinning by importance (after Grids). Past thin_cap starts in a step, a note or hit
 * plays only if it matters enough: where it falls in the bar, times what it is (bass and kick
 * anchor, held chords next, plucks and ornaments last), times how hard it is played. The least
 * important go first, whatever channel they are on; nothing changes below the cap */
static int thin_cap;
static float thin_thr = 0.35f;
static uint32_t thin_dropped;
void gl_thin(int cap, float thr) { thin_cap = cap; thin_thr = thr; }
uint32_t gl_thin_dropped(void) { return thin_dropped; }
static const float THIN_POS[16] = {1.0f, 0.15f, 0.4f, 0.2f, 0.7f, 0.15f, 0.45f, 0.25f,
	0.9f, 0.15f, 0.4f, 0.2f, 0.7f, 0.15f, 0.5f, 0.3f};
static inline int thin_drop(float what, float vel)
{
	if (thin_cap <= 0 || (int)(notes_fired - step_nf0) < thin_cap)
		return 0;
	const float v = vel < 0.0f ? 0.0f : vel > 1.0f ? 1.0f : vel;
	if (THIN_POS[step_n & 15u] * what * (0.6f + 0.4f * v) >= thin_thr)
		return 0;
	thin_dropped++;
	return 1;
}
static int voice_role(int v);
static int thin_note(const nvoice *v, float vel);
static float thin_what(int voice)
{
	const int r = voice_role(voice);
	return r == 2 ? 1.0f : r == 0 ? 0.8f : r == 3 ? 0.9f : 0.55f;   /* bass, held, drums, plucks */
}
void gl_alt(int voice, int method)
{
	if ((unsigned)voice < GV_COUNT)
		alt_m[voice] = (uint8_t)method;
}
static float mac_depth[GL_NCH], mac_period[GL_NCH] = {8.0f, 8.0f, 8.0f, 8.0f};
static float mac_user[GL_NCH];                  /* as set; song mode's randomness may add to it */
static float mac_pmul[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f};   /* song mode: each macro's pace varied */
static float mac_ph[GL_NCH][2], mac_from[GL_NCH][2], mac_to[GL_NCH][2], mac_u[GL_NCH][2];
static float mac_trem_ph[GL_NCH];
static gl_patch Pb;                    /* the patch as posted, before the macro moves it */
void gl_macro(int ch, float depth, float period_s)
{
	if ((unsigned)ch < GL_NCH) {
		mac_depth[ch] = depth;
		mac_user[ch] = depth;
		mac_period[ch] = period_s;
	}
}
#ifdef GL_HOST_DESCENTS
static int8_t seq_harp = -1;                         /* the channel whose sequencer plays the harp (Glass Tower's), or -1 */
#define REG_OF(c, ch) (seq_harp >= 0 && (ch) == seq_harp && (c)->voice == GV_HARP ? GV_SEQ : (c)->voice)      /* (its notes stay the sequencer's) */
#else
#define REG_OF(c, ch) (c)->voice
#endif
static GL_HOT int reg_base(const chan *c, int ch)
{
	int jump = 0;
	float d = mac_depth[ch];
	float pj = d * (1.0f + d) * MW[REG_OF(c, ch)][3] * 0.006f;   /* up to ~0.7 of notes leap at full */
	if (d > 0.0f && rnd() < pj) {
		jump = rnd() < 0.6f ? 12 : -12;
		if (d > 0.7f && rnd() < 0.4f)
			jump *= 2;                                       /* two octaves, near full */
	}
	return HOME[REG_OF(c, ch)] + 12 * (stepped(P.ch[ch][CP_REGISTER], 5) - 2) + jump;
}

static float eff_activity(int ch) { return clampf(P.ch[ch][CP_ACTIVITY] * w_act[ch] * tide_a[ch] * (1.0f + 0.6f * arc), 0.0f, 1.0f); }
/* the performance effects' state (glag_new.h, gl_perform), and their own dice */
static struct {
	float answer, memory, breathe, symb, regc;
	uint8_t hold_echo, hold_verb, head;
} pf;
static uint32_t pf_rng = 0x6C8E9CF5u;
#ifdef GL_HOST_TUNE
#include "../../quadrants/tune_glag.h"
#endif
static GL_HOT float eff_tone(int ch)
{
	float t = P.ch[ch][CP_TONE] * WM_TONE(ch) + 0.15f * arc;   /* (World II: darker or brighter by section) */
#ifdef GL_HOST_TUNE
	t += te_tone[ch];
#endif
	if (pf.regc > 0.0f)                   /* register as a coordinate: darker low, brighter high */
		t += pf.regc * 0.12f * (float)(stepped(P.ch[ch][CP_REGISTER], 5) - 2);
	return clampf(t, 0.0f, 1.0f);
}

/* ================================================================ note voices */

#define IDX_SCALE 683565275.6f            /* radians -> phase units */

static int chan_of(const nvoice *v);
static float ivl_note(int ch, float note);
#ifdef GL_NOTE_TRACE
void note_trace(int ch, float note, float vel, int kind);   /* (a test build's hook: each note as it starts; kind 1 a slur, 2 a slide) */
#endif
#ifdef GL_NOTE_LOG
/* the lab's note log (for a page's MIDI file; never in the firmware): each channel's notes as its voices
 * start and end them (watched each 16 samples: a voice into its attack, or onto another note, is a note
 * begun, out of it into its release or silence the note ended), the drums' hits as they fire (as General
 * MIDI drum notes), each channel's instrument as it changes, and the time of each step of the clock.
 * Events: the sample, then channel | note << 8 | velocity << 16 | kind << 24 (0 off, 1 on, 2 the
 * instrument (the note its voice), 3 a drum hit) */
#define NL_MAX 60000
#define NL_STEPS 12000
static uint32_t nl_t[NL_MAX], nl_i[NL_MAX], nl_st[NL_STEPS], nl_clock;
static int nl_n, nl_sn;
static uint8_t nl_on, nl_open[GL_NCH][NV], nl_ost[GL_NCH][NV], nl_voice[GL_NCH];
static uint8_t nl_hit[GL_NCH][NV];   /* (struck since the last look: a short attack, over before it, is still a note) */
static void nl_struck(const nvoice *v);
static uint8_t nl_kso[GL_NCH][KS_N];  /* (the strings: each one's note while it rings) */
static float nl_ksv[GL_NCH][KS_N];
static void nl_pluck(const chan *c, int k, float hz, float vel);
static void nl_add(int ch, int note, float vel, int kind)
{
	if (!nl_on || nl_n >= NL_MAX)
		return;
	const int n = note < 0 ? 0 : note > 127 ? 127 : note;
	int v = (int)(vel * 127.0f + 0.5f);
	v = v < 1 ? 1 : v > 127 ? 127 : v;
	nl_t[nl_n] = nl_clock;
	nl_i[nl_n++] = (uint32_t)ch | (uint32_t)n << 8 | (uint32_t)(kind == 0 ? 0 : v) << 16 | (uint32_t)kind << 24;
}
static void nl_drum(int ch, int gm, float vel) { nl_add(ch, gm, vel, 3); }
void gl_nlog(int on)
{
	nl_on = (uint8_t)(on != 0);
	nl_n = nl_sn = 0;
	nl_clock = 0;
	for (int c = 0; c < GL_NCH; c++) {
		nl_voice[c] = 255;
		for (int k = 0; k < NV; k++)
			nl_open[c][k] = nl_ost[c][k] = nl_hit[c][k] = 0;
		for (int k = 0; k < KS_N; k++)
			nl_kso[c][k] = 0;
	}
}
int gl_nlog_n(void) { return nl_n; }
const uint32_t *gl_nlog_t(void) { return nl_t; }
const uint32_t *gl_nlog_i(void) { return nl_i; }
int gl_nlog_sn(void) { return nl_sn; }
const uint32_t *gl_nlog_st(void) { return nl_st; }
#endif
static void nv_trigger(nvoice *v, float note, float vel, float ratio, int side)
{
	if (thin_cap > 0 && thin_note(v, vel))
		return;                                   /* (audition: thinned) */
#ifdef GL_NOTE_TRACE
	note_trace(chan_of(v), note, vel, 0);
#endif
#ifdef GL_HOST_CROSS
	if (xc_on && gl_cross_hook)
		gl_cross_hook(chan_of(v), note, vel);
#endif
	v->note = ivl_note(chan_of(v), note);
	v->mnote = 0;                  /* (MIDI tags its own notes after this) */
	v->sfade = 0.0f;               /* (taken and fading: a new note keeps it) */
	notes_fired++;
	v->vel = vel;
	v->ratio = ratio;
	v->side = (uint8_t)(side & 1);
#ifdef GL_NOTE_LOG
	nl_struck(v);
#endif
	v->stage = ST_ATT;
	v->menv = 1.0f;
	v->menv2 = 1.0f;
	v->t = 0.0f;
	v->bend = 0.0f;
	/* the index starts from nothing: a higher note must not inherit a lower one's brightness
	 * (for its first millisecond it would alias, a grinding edge on every strike) */
	v->idx = v->iinc = v->idx2 = v->iinc2 = 0.0f;
	/* and its pitch is the new note's from the first sample (the cap above reads it) */
	float hz = mtof(note) * speed * pbend;
	v->ic = hz_inc(hz);
	v->im = hz_inc(hz * ratio);
	/* the attack starts from where the amplitude is: no click on a retrigger */
	v->env = v->amp > 0.0f ? v->amp / (vel > 0.01f ? vel : 0.01f) : 0.0f;
	if (v->env > 1.0f)
		v->env = 1.0f;
	if (v->env < 0.0f)
		v->env = 0.0f;
}

/* ---- the voice budget: at most FM_CAP oscillator voices sound at once, across channels.
 * A new note past the cap fades out the quietest decaying note anywhere (over 1 ms); the
 * pad, the drone and the bass are never taken, but they count. This bounds the worst case
 * whatever four voices are chosen. */
/* Counted in half-voices: a 2-op voice is 2, the three-oscillator swell and EP are 3. The
 * distortion, when it is on, takes two voices' worth out of the budget. */
#ifndef FM_CAP
#ifndef GL_FM_CAP
#define FM_CAP 18
#else
#define FM_CAP GL_FM_CAP                  /* (the Living LFO's device build: fewer voices at once) */
#endif
#endif
#ifndef FM_DIST_CUT
#define FM_DIST_CUT 4
#endif
static int fm_cap = FM_CAP, fm_dist = FM_CAP;   /* the cap now; the cap the distortion leaves */
/* The load governor: the audio thread reports each block's share of its time (gl_load); past
 * 88 % the cap comes down a voice at a time (the quietest decaying notes give way), and after a
 * second under 72 % it goes back up. A safety net under the worst cases, never heard otherwise. */
static int gov_cap = FM_CAP, gov_cool;
static float gov_avg = 0.5f;            /* the load, averaged over ~16 blocks */
static uint8_t gov_lean;                    /* the governor's last resort (opts_eff, below) */
static uint16_t gov_hot, gov_calm;
/* Past the leanest step, the very last resort: while the load stays past 97 % on average with
 * everything already lean, the heaviest channel sounding fades out over 0.15 s (a silent channel's
 * voices are not rendered, so its whole cost goes), and another after it if that was not enough
 * (one always plays on). It comes back, fading in over 2 s, after 3 calm seconds and only if the
 * load has room for it; each time the same channel has to go again it waits twice as long (up to
 * 48 s), so a piece just past the line ducks a channel for good rather than in and out. A new
 * voice on a channel starts it afresh. What each voice costs (GL_VCOST, half-points of the CPU,
 * measured on the M4 model; gl_cost_est sums them) picks the channel. */
const uint8_t GL_VCOST[GV_COUNT] = {
	10, 9, 6, 2, 1, 8, 3, 2, 8,           /* pad bells bass piano marimba drone kalimba flute arp */
	10, 2, 5, 2, 3, 2, 4,                 /* swell ep gong pizz shimmer tails pulse */
	30, 2, 8, 22,                         /* strings glow seq super */
	4, 3, 10, 11, 29,                     /* ribbon funk harp harpsichord kit */
	6, 2, 3, 2, 2, 2, 4, 4, 2,            /* (estimates, not measured) lite kit perc organ music-box breath chip choir koto grains */
	2, 2, 2, 3, 1, 2, 2, 1, 3,            /* (estimates) trumpet timpani sax cello upright haze vibes brushes rhodes */
	4, 3                                  /* (estimates: their render loops timed on the host against the Sax's, three notes each) guitar prophet */
};
static float duck_g[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f};
static uint8_t duck_mask, duck_order[GL_NCH], duck_n, duck_strike[GL_NCH];
static uint16_t duck_hot;
static uint32_t duck_calm;
#ifdef GL_PROF
/* the hardware test's checks over a scenario (glag_test.h, gl_check_take) */
static gl_check_t chk = {.ig_min = 1.0f, .cap_min = 99};
static uint32_t chk_pw, chk_e[2], chk_last_cyc;   /* the last frame; the last two steps' energies */
#if defined(__ARM_FEATURE_SIMD32)
#include <arm_acle.h>
#define chk_qsub16(a, b) ((uint32_t)__qsub16((int16x2_t)(a), (int16x2_t)(b)))
#define chk_smuad(a, b) __smuad((int16x2_t)(a), (int16x2_t)(b))
#define chk_smlad(a, b, c) __smlad((int16x2_t)(a), (int16x2_t)(b), (c))
#define chk_smlald(a, b, c) ((uint64_t)__smlald((int16x2_t)(a), (int16x2_t)(b), (int64_t)(c)))
static inline uint32_t chk_max16(uint32_t a, uint32_t b) { (void)__ssub16((int16x2_t)a, (int16x2_t)b); return (uint32_t)__sel((uint8x4_t)a, (uint8x4_t)b); }
static inline uint32_t chk_min16(uint32_t a, uint32_t b) { (void)__ssub16((int16x2_t)b, (int16x2_t)a); return (uint32_t)__sel((uint8x4_t)a, (uint8x4_t)b); }
#else
static inline int32_t chk_lo(uint32_t w) { return (int16_t)(w & 0xFFFFu); }
static inline int32_t chk_hi(uint32_t w) { return (int16_t)(w >> 16); }
static inline uint32_t chk_pack(int32_t lo, int32_t hi) { return ((uint32_t)hi << 16) | ((uint32_t)lo & 0xFFFFu); }
static inline int32_t chk_sat(int32_t x) { return x > 32767 ? 32767 : x < -32768 ? -32768 : x; }
static inline uint32_t chk_qsub16(uint32_t a, uint32_t b) { return chk_pack(chk_sat(chk_lo(a) - chk_lo(b)), chk_sat(chk_hi(a) - chk_hi(b))); }
static inline int32_t chk_smuad(uint32_t a, uint32_t b) { return (int32_t)((uint32_t)(chk_lo(a) * chk_lo(b)) + (uint32_t)(chk_hi(a) * chk_hi(b))); }
static inline int32_t chk_smlad(uint32_t a, uint32_t b, int32_t c) { return c + chk_smuad(a, b); }
static inline uint64_t chk_smlald(uint32_t a, uint32_t b, uint64_t c) { return c + (uint64_t)((int64_t)chk_lo(a) * chk_lo(b) + (int64_t)chk_hi(a) * chk_hi(b)); }
static inline uint32_t chk_max16(uint32_t a, uint32_t b) { return chk_pack(chk_lo(a) > chk_lo(b) ? chk_lo(a) : chk_lo(b), chk_hi(a) > chk_hi(b) ? chk_hi(a) : chk_hi(b)); }
static inline uint32_t chk_min16(uint32_t a, uint32_t b) { return chk_pack(chk_lo(a) < chk_lo(b) ? chk_lo(a) : chk_lo(b), chk_hi(a) < chk_hi(b) ? chk_hi(a) : chk_hi(b)); }
#endif
static uint32_t chk_silent, chk_nf0, chk_notes0;
#define CHK(x) (x)
#else
#define CHK(x) ((void)0)
#endif
static float lvl_ch[GL_NCH];
static void duck_gov(void);
void gl_load(float frac)
{
#ifdef GL_PROF
	chk.loads++;
	chk.load_sum += frac;
	chk.load_worst = frac > chk.load_worst ? frac : chk.load_worst;
	chk.over90 += frac > 0.9f;
	chk.over100 += frac > 1.0f;
	chk.over150 += frac > 1.5f;
	chk.over200 += frac > 2.0f;
#endif
	/* on the load's ~32 ms average, not single blocks: one busy block is absorbed by the queue,
	 * and on hardware Garden, at 82 % on average, crossed 88 % in single blocks all the time,
	 * held the cap at its lowest and cut a ringing note every few seconds. Down a step while the
	 * average is past 88 % or when one block runs past its time; up a step after 0.4 s with the
	 * average under 84 % */
	gov_avg += 0.0625f * (frac - gov_avg);
	if (gov_avg > 0.88f || frac > 1.0f) {
		gov_cap = gov_cap - 2 > 8 ? gov_cap - 2 : 8;
		gov_cool = 0;
	} else if (gov_avg < 0.84f) {
		if (gov_cap < FM_CAP && ++gov_cool >= (int)(GL_SR / 240.0f)) {
			gov_cool = 0;
			gov_cap += 2;
		}
	} else
		gov_cool = 0;
	fm_cap = fm_dist < gov_cap ? fm_dist : gov_cap;
	/* the last resort: still over with the cap down, for 25 blocks (50 ms at 2 ms): a step leaner
	 * (taken at the start of the next block); 5 s under 0.7: a step back */
	if (gov_avg > 0.94f && gov_cap <= 12) {
		if (++gov_hot >= 25u) {
			gov_hot = 0;
			gov_calm = 0;
			if (gov_lean < 2)
				gov_lean++;
		}
	} else if (gov_hot)
		gov_hot--;
	if (gov_avg < 0.70f && gov_lean) {
		if (++gov_calm >= 2500u) {
			gov_calm = 0;
			gov_lean--;
		}
	} else
		gov_calm = 0;
	duck_gov();
#ifdef GL_PROF
	chk.lean_max = gov_lean > chk.lean_max ? gov_lean : chk.lean_max;
	chk.cap_min = gov_cap < chk.cap_min ? gov_cap : chk.cap_min;
#endif
}
static chan CH[GL_NCH];
#ifdef GL_HOST_SMALL
/* two blocks of strings and two Kits for the four channels (7 KB a pair), not one of each in every
 * channel: a channel is handed one the first time it needs it, all zeros as after a reset, and gives
 * it back when it is reset to another voice. With both out, one whose channel is silent is taken */
#define POOL_N 2
#ifdef CX_DEVICE
#define KT_POOL_N 1
#define KS_POOL_N 1                     /* (and the tiny strings': HT_KS. Nobody has both: ../../quadrants/compose/compose.c, deal()) */
#else
#define KT_POOL_N POOL_N
#define KS_POOL_N POOL_N
#endif
static int16_t ks_pool[KS_POOL_N][KS_BUF];
static kit_state kt_pool[KT_POOL_N];
static uint8_t ks_own[POOL_N], kt_own[POOL_N];    /* (whose: the channel + 1; 0 nobody's) */
static uint32_t pool_short;                       /* (how often one that still sounded had to be taken) */
uint32_t gl_pool_short(void) { return pool_short; }
_Static_assert(sizeof(kit_state) % 4u == 0u, "a Kit is cleared a word at a time");
static int pool_take(uint8_t *own, int n)
{
	int f = -1;
	const int most = own == ks_own ? KS_POOL_N : KT_POOL_N;
	for (int i = 0; i < most && f < 0; i++)
		f = own[i] ? f : i;
	for (int i = 0; i < most && f < 0; i++)
		f = CH[own[i] - 1].lvl > 1e-4f ? f : i;
	if (f < 0) {
		f = 0;
		pool_short++;
	}
	if (own[f] && own == ks_own)              /* (what still rang in it is over) */
		for (int k = 0; k < KS_N; k++)
			CH[own[f] - 1].ks_len[k] = 0;
	own[f] = (uint8_t)n;
	return f;
}
static int16_t *ks_of(const chan *c)
{
	const int n = (int)(c - CH) + 1;
	for (int i = 0; i < KS_POOL_N; i++)
		if (ks_own[i] == n)
			return ks_pool[i];
#ifdef CX_TRAP
	__builtin_trap();
#endif
	const int f = pool_take(ks_own, n);
	clear32(ks_pool[f], sizeof ks_pool[f]);
	return ks_pool[f];
}
static kit_state *kt_of(const chan *c)
{
	const int n = (int)(c - CH) + 1;
	for (int i = 0; i < KT_POOL_N; i++)
		if (kt_own[i] == n)
			return &kt_pool[i];
#ifdef CX_TRAP2
	__builtin_trap();
#endif
	const int f = pool_take(kt_own, n);
	clear32(&kt_pool[f], sizeof kt_pool[f]);
	return &kt_pool[f];
}
static void pool_back(const chan *c)
{
	const int n = (int)(c - CH) + 1;
	for (int i = 0; i < POOL_N; i++) {
		ks_own[i] = ks_own[i] == n ? 0 : ks_own[i];
		kt_own[i] = kt_own[i] == n ? 0 : kt_own[i];
	}
}
#define KS_OF(c) ks_of(c)
#define KT_OF(c) kt_of(c)
#else
#define KS_OF(c) ((c)->ks)
#define KT_OF(c) (&(c)->kt)
#endif
static int chan_of(const nvoice *v)
{
	for (int c = 0; c < GL_NCH; c++)
		if (v >= CH[c].v && v < CH[c].v + NV)
			return c;
	return -1;
}
#ifdef GL_NOTE_LOG
static void nl_struck(const nvoice *v)
{
	const int c = chan_of(v);
	if (c >= 0)
		nl_hit[c][v - CH[c].v] = 1;
}
/* a string plucked: its note begun (the last on that string ended); it ends when it has fallen
 * 24 dB or stopped */
static void nl_pluck(const chan *c, int k, float hz, float vel)
{
	const int ch = (int)(c - CH);
	const float sp = speed * pbend;
	if (!nl_on || ch < 0 || ch >= GL_NCH || sp <= 0.0f || hz <= 0.0f)
		return;
	if (nl_kso[ch][k])
		nl_add(ch, nl_kso[ch][k], 0.0f, 0);
	const float f = hz / sp;
	int nt = 1;                                    /* (the nearest note: no log here) */
	while (nt < 127 && mtof((float)nt + 0.5f) < f)
		nt++;
	nl_add(ch, nt, vel > 1.0f ? 1.0f : vel, 1);
	nl_kso[ch][k] = (uint8_t)nt;
	nl_ksv[ch][k] = vel;
}
#endif
static int thin_note(const nvoice *v, float vel) { return thin_drop(thin_what(CH[chan_of(v)].voice), vel); }
/* the channel's interval (GL_CHX_IVL): the note moved up that many steps of the scale, a third,
 * fifth, seventh or ninth above, so a channel can play the harmony line to another */
static float ivl_note(int ch, float note)
{
	static const int8_t STEPS[GL_NIVL] = {0, 2, 4, 6, 8};
	if (ch < 0 || scale_n <= 0)
		return note;
	int iv = (int)GL_CHX_IVL(P.chx[ch]);
	if (iv <= 0 || iv >= GL_NIVL)
		return note + WM_DET(ch);                   /* (the world pieces' detuning: 0 elsewhere) */
	int n = (int)(note + 0.5f);
	int pc = ((n - root_pc) % 12 + 12) % 12, k = 0;
	int rel[12];
	for (int i = 0; i < scale_n; i++)
		rel[i] = (scale_pc[i] - root_pc + 12) % 12;
	for (int i = 0; i < scale_n; i++)                /* its step in the scale (or the one below) */
		if (rel[i] <= pc)
			k = i;
	int st = scale_n == 7 ? STEPS[iv] : (STEPS[iv] * scale_n + 3) / 7;
	int at = k + st;
	int up = rel[at % scale_n] + 12 * (at / scale_n) - rel[k];
	return note + (float)up;
}
static int nslots(int voice)
{
	switch (voice) {
	case GV_PAD: return 3;
	case GV_BELLS: return 4;
	case GV_BASS: return 1;
	case GV_DRONE: return 2;
	case GV_KALIMBA: return 0;
	case GV_GONG: return 2;
	case GV_SHIMMER: return 4;
	case GV_PULSE: return 0;                  /* no FM voices: outside the budget */
	case GV_RIBBON: return alt_m[GV_RIBBON] == 3 ? 3 : 1;   /* one line (or a section's chord) */
	case GV_FUNK: return 1;
	case GV_HARP: return alt_m[GV_HARP] == 3 ? 4 : 0;
	case GV_HARPSI: return 0;                 /* strings: counted below */
	case GV_KIT: return 0;                    /* drums: outside the budget */
	case GV_LITEKIT: return 0;
	case GV_KOTO: return 0;                   /* strings: counted below */
	case GV_GRAINS: return 0;                 /* reads of the tape: outside the budget */
	case GV_HAZE: return 0;                   /* reads of the reverb's tail: the same */
	case GV_UPRIGHT: return 2;
	case GV_VIBES: return 4;
	case GV_RHODES: return 4;
	case GV_GUITAR: return 0;                 /* (not FM: outside the budget) */
	case GV_PROPHET: return 0;
	case GV_BRUSH: return 0;                  /* drums: outside the budget */
	default: return 3;
	}
}
static int weight(int voice)
{
	if (voice == GV_RIBBON && alt_m[GV_RIBBON] >= 2)
		return 2;                             /* FM brass */
	return voice == GV_SUPER || voice == GV_RIBBON ? 4 : voice == GV_SWELL || voice == GV_EP ? 3 :
	       voice == GV_GLOW ? 1 : 2;
}
static inline int sounding(const nvoice *v) { return v->stage != ST_IDLE || v->amp > 0.0001f; }
static int stealable(int voice)
{
	return voice == GV_BELLS || voice == GV_PIANO || voice == GV_MARIMBA || voice == GV_ARP ||
	       voice == GV_FLUTE || voice == GV_EP || voice == GV_GONG || voice == GV_PIZZ ||
	       voice == GV_SHIMMER || voice == GV_TAILS || voice == GV_GLOW || voice == GV_SEQ ||
	       voice == GV_PERC || voice == GV_MBOX || voice == GV_CHIP || voice == GV_TIMPANI || voice == GV_VIBES;
}
static int budget_used(void)
{
	int n = 0;
	for (int c = 0; c < GL_NCH; c++) {
		chan *ch = &CH[c];
		int ns = nslots(ch->voice), w = weight(ch->voice);
		for (int i = 0; i < ns; i++)
			if (sounding(&ch->v[i]))
				n += w;
		if (ch->voice == GV_KALIMBA)               /* a ringing string costs about a voice */
			for (int k = 0; k < 3; k++)
				n += ch->ks_len[k] ? 2 : 0;
		else if (ch->voice == GV_HARP || ch->voice == GV_HARPSI || ch->voice == GV_KOTO)   /* tuned strings: about half */
			for (int k = 0; k < KS_N; k++)
				n += ch->ks_len[k] ? 1 : 0;
	}
	return n;
}
/* a new note of weight w is about to sound in `keep`: fade the quietest stealable note out
 * if the budget would overflow */
static void make_room_w(const nvoice *keep, int w)
{
	int n = 0;
	nvoice *q = 0;
	float qa = 1e9f;
	for (int c = 0; c < GL_NCH; c++) {
		chan *ch = &CH[c];
		int ns = nslots(ch->voice), st = stealable(ch->voice), cw = weight(ch->voice);
		for (int i = 0; i < ns; i++) {
			nvoice *v = &ch->v[i];
			if (!sounding(v) || v->sfade > 0.0f)
				continue;                          /* (one already fading is as good as gone) */
			n += cw;
			if (st && v != keep && v->amp < qa) {
				qa = v->amp;
				q = v;
			}
		}
	}
	if (n + w > fm_cap && q) {
		/* with the CPU at ease (the cap at its top), a note still ringing past a quarter is
		 * left ringing and the new one plays a little over (a cap of FM_CAP + 4 at most): cut,
		 * even over 10 ms, a loud bell was the skip in Tears in Rain, whose Super and Strings
		 * fill the budget by themselves */
		if (q->amp > 0.25f && fm_cap >= FM_CAP && n + w <= FM_CAP + 4)
			return;
		q->sfade = 1.0f;                       /* fades out over 10 ms (steal_fade) */
		CHK(chk.steals++);
	}
}
static void make_room(const nvoice *keep) { make_room_w(keep, 2); }
/* a note the budget took: whatever its voice's control asked for this tick, scaled down, -60 dB
 * in 10 ms, then silent and free (taken in 1 ms, a loud note clicked) */
static void steal_fade(chan *c, float dt)
{
	for (int i = 0; i < NV; i++) {
		nvoice *v = &c->v[i];
		if (v->sfade <= 0.0f)
			continue;
		const float end = v->amp + v->ainc / ctl_inv;   /* where its control is taking it */
		v->sfade *= dcoef(0.010f, dt);
		if (v->sfade < 0.001f) {
			v->sfade = 0.0f;
			v->stage = ST_IDLE;
			v->env = 0.0f;
			v->ainc = -v->amp * ctl_inv;
		} else
			v->ainc = (end * v->sfade - v->amp) * ctl_inv;
	}
}

/* set this sub-block's ramps toward amplitude `a` and index `i`. A voice that has faded
 * is snapped to exactly zero, or float rounding would leave it rendering forever. */
/* An FM voice's partials reach about fc + (index + 1) fm (Carson). The voices run at 24 kHz,
 * so anything past 12 kHz would fold back down as aliasing (a grinding edge on high bells,
 * marimba, shimmer): cap each note's index so its partials stay under 10 kHz, with a sideband
 * to spare (Carson's rule leaves the next one only ~20 dB down). Low notes are never touched;
 * the highest, brightest ones lose only what would have aliased. */
#define HZ_PER_INC (1.0f / (89478.485f * (float)(1 << VOICE_HALF)))
#ifndef IDX_TOP
#define IDX_TOP (0.42f * VSR)                /* 10 kHz at half rate */
#endif
/* from the oscillators' increments (nv_trigger sets them for the new note at once, so a
 * strike never reads the last note's pitch); mult widens fm for a richer modulator */
static inline float idx_cap(const nvoice *v, float i, float mult)
{
	float fc = (float)v->ic * HZ_PER_INC, fm = (float)v->im * HZ_PER_INC * mult;
	if (fm < 1.0f)
		return i;
	float cap = ((IDX_TOP - fc) / fm - 2.0f) * IDX_SCALE;   /* Carson, plus a sideband to spare */
	cap = cap > 0.0f ? cap : 0.0f;
	return i < cap ? i : cap;
}

static inline void ramp(nvoice *v, float a, float i)
{
	i = idx_cap(v, i, 1.0f);
	if (a <= 0.0f && v->amp < 0.0002f && v->amp > -0.0002f)
		v->amp = v->ainc = 0.0f;
	else
		v->ainc = (a - v->amp) * ctl_inv;
	v->iinc = (i - v->idx) * ctl_inv;
}

static nvoice *alloc(chan *c, int n)
{
	nvoice *best = &c->v[0];
	for (int i = 0; i < n; i++)               /* an idle voice, else the quietest */
		if (c->v[i].stage == ST_IDLE)
			return &c->v[i];
	for (int i = 1; i < n; i++)
		if (c->v[i].amp < best->amp)
			best = &c->v[i];
	return best;
}

/* per sub-block: percussive envelope (attack `att` s, decay to -60 dB in `dec` s) */
static GL_HOT void nv_perc(nvoice *v, float att, float dec, float mdec, float imax, float dt)
{
	if (v->stage == ST_ATT) {
		v->env += dt / att;
		if (v->env >= 1.0f) {
			v->env = 1.0f;
			v->stage = ST_DEC;
		}
	} else if (v->stage == ST_DEC) {
		v->env *= dcoef(dec, dt);
		if (v->env < 0.0005f) {
			v->env = 0.0f;
			v->stage = ST_IDLE;
		}
	}
	v->menv *= dcoef(mdec, dt);
	float a = v->env * v->vel, i = clampf(imax * (0.15f + 0.85f * v->menv), 0.0f, 3.0f) * IDX_SCALE;
	ramp(v, a, i);
}

/* pitch for this sub-block (slowdown bends everything down together) */
static void nv_pitch(nvoice *v, float note)
{
	float hz = mtof(note) * speed * pbend;
	v->ic = hz_inc(hz);
	v->im = hz_inc(hz * v->ratio);
}

/* render one 2-op FM voice, adding into `out` (its side of the channel) */
static GL_HOT void nv_render(nvoice *v, float *out)
{
	uint32_t pc = v->pc, pm = v->pm, ic = v->ic, im = v->im;
	float amp = v->amp, ai = v->ainc, idx = v->idx, ii = v->iinc;
	GL_UNROLL_H
	for (uint32_t i = 0; i < VSUB; i++) {
		float m = SIN[pm >> TBL_SHIFT] * idx;
		out[i] += sin_u(pc + (uint32_t)(int32_t)m) * amp;
		pm += im;
		pc += ic;
		amp += ai;
		idx += ii;
	}
	v->pc = pc; v->pm = pm; v->amp = amp; v->idx = idx;
}

/* swell: one modulator shared by two detuned carriers (pc and pc2); (audition: the noir songs'
 * shaped envelopes take the second, which beats against the first, down to sw_b, made up by sw_g) */
static float sw_b = 1.0f, sw_g = 1.0f, sw_k[GL_NCH][NV];   /* (sw_k: each breath's share of the detune, 0 as written) */
static void nv_render_dual(nvoice *v, float *out)
{
	uint32_t pc = v->pc, pc2 = v->pc2, pm = v->pm, ic = v->ic, ic2 = v->ic2, im = v->im;
	float amp = v->amp, ai = v->ainc, idx = v->idx, ii = v->iinc;
	for (uint32_t i = 0; i < VSUB; i++) {
		uint32_t m = (uint32_t)(int32_t)(SIN[pm >> TBL_SHIFT] * idx);
		out[i] += (sin_u(pc + m) + sw_b * sin_u(pc2 + m)) * (amp * sw_g);
		pm += im;
		pc += ic;
		pc2 += ic2;
		amp += ai;
		idx += ii;
	}
	v->pc = pc; v->pc2 = pc2; v->pm = pm; v->amp = amp; v->idx = idx;
}

/* EP: the body modulator (1:1) and the tine (14:1) both modulating one carrier */
static void nv_render_ep(nvoice *v, float *out)
{
	uint32_t pc = v->pc, pm = v->pm, pm2 = v->pm2, ic = v->ic, im = v->im, im2 = v->im2;
	float amp = v->amp, ai = v->ainc, idx = v->idx, ii = v->iinc, idx2 = v->idx2, ii2 = v->iinc2;
	for (uint32_t i = 0; i < VSUB; i++) {
		float m = SIN[pm >> TBL_SHIFT] * idx + SIN[pm2 >> TBL_SHIFT] * idx2;
		out[i] += sin_u(pc + (uint32_t)(int32_t)m) * amp;
		pm += im;
		pm2 += im2;
		pc += ic;
		amp += ai;
		idx += ii;
		idx2 += ii2;
	}
	v->pc = pc; v->pm = pm; v->pm2 = pm2; v->amp = amp; v->idx = idx; v->idx2 = idx2;
}

/* shimmer: a modulator with self-feedback (the buzz, idx2) driving the carrier */
static void nv_render_shimmer(nvoice *v, float *out)
{
	uint32_t pc = v->pc, pm = v->pm, ic = v->ic, im = v->im;
	float amp = v->amp, ai = v->ainc, idx = v->idx, ii = v->iinc, fbk = v->idx2, fb = v->fb;
	for (uint32_t i = 0; i < VSUB; i++) {
		float mo = SIN[(pm + (uint32_t)(int32_t)(fb * fbk)) >> TBL_SHIFT];
		fb = mo;
		out[i] += sin_u(pc + (uint32_t)(int32_t)(mo * idx)) * amp;
		pm += im;
		pc += ic;
		amp += ai;
		idx += ii;
	}
	v->pc = pc; v->pm = pm; v->amp = amp; v->idx = idx; v->fb = fb;
}

/* an idle voice among v[from .. from+n-1], else the quietest of them */
static nvoice *alloc_from(chan *c, int from, int n)
{
	nvoice *best = &c->v[from];
	for (int i = from; i < from + n; i++)
		if (c->v[i].stage == ST_IDLE)
			return &c->v[i];
	for (int i = from + 1; i < from + n; i++)
		if (c->v[i].amp < best->amp)
			best = &c->v[i];
	return best;
}

/* ================================================================ channel: voice logic */

_Static_assert(sizeof(chan) % 4u == 0u, "chan is cleared a word at a time");
static void chan_reset(chan *c, int voice)
{
#ifdef GL_HOST_SMALL
	pool_back(c);
#endif
	clear32(c, sizeof *c);
	c->voice = c->want = (uint8_t)voice;
	c->fade = 0.0f;
	c->last_note = -1;
	for (int i = 0; i < NV; i++) {
		c->v[i].side = (uint8_t)(i & 1);
		c->v[i].ratio = 1.0f;
		c->v[i].pc = rnd32();
		c->v[i].pm = rnd32();
		c->v[i].pc2 = rnd32();
		c->v[i].pm2 = rnd32();
		c->gap[i] = 0.3f + 2.5f * (float)i * rnd();   /* the pad comes in one breath at a time */
	}
	c->glide_note = c->target_note = -1.0f;
	for (int k = 0; k < 4; k++)
		for (int s = 0; s < BELL_MAX; s++)
			c->loop[k][s] = -1;
}

/* ---- bells: four tape loops ---- */
static void bells_fill(chan *c, int ch)
{
	float act = P.ch[ch][CP_ACTIVITY];
	for (int k = 0; k < 4; k++) {
		/* AMB-1's density: 0 to 5 notes a loop, swelled and thinned by the arc */
		int len = BELL_LEN[k], have = 0;
		int want = (int)clampf(act * 5.0f * (1.0f + 0.8f * arc) + rnd(), 0.0f, 5.0f);
		for (int s = 0; s < len; s++)
			have += c->loop[k][s] >= 0;
		while (have < want) {
			int s = rndi(len);
			if (c->loop[k][s] < 0) {
				c->loop[k][s] = (int8_t)rndi(scale_n + 3);
				have++;
			}
		}
		while (have > want) {
			int s = rndi(len);
			if (c->loop[k][s] >= 0) {
				c->loop[k][s] = -1;
				have--;
			}
		}
	}
}

static const float BELL_RATIO[3][4] = {
	{2.0f, 3.0f, 4.0f, 1.0f},      /* harmonic */
	{3.5f, 2.76f, 4.2f, 1.41f},    /* bell */
	{5.19f, 7.1f, 3.14f, 6.3f},    /* glass */
};

static void bells_beat(chan *c, int ch)
{
	int base = reg_base(c, ch) - 12;
	/* CHARACTER: its lower half the ratio set (harmonic, bell, glass) on the beat, its upper half
	 * the same three in sixteenths, busier */
	float chr = P.ch[ch][CP_CHAR];
	int zone = stepped(chr > 0.5f ? (chr - 0.5f) * 2.0f : chr * 2.0f, 3);
	for (int k = 0; k < 4; k++) {
		int len = BELL_LEN[k];
		int8_t d = c->loop[k][c->lpos[k]];
		if (d >= 0 && rnd() < 0.6f + 0.4f * eff_activity(ch)) {
			int oct = d / scale_n, deg = d % scale_n;
			int note = base + 12 * oct + ((scale_pc[deg] - root_pc + 12) % 12) + root_pc % 12;
			while (note < base)
				note += 12;
			/* a human hand: each bell up to 60 ms late, as AMB-1's (it also keeps four loops
			 * landing on one beat from all starting in the same millisecond) */
			c->bp_t[k] = 0.06f * rnd();
			c->bp_note[k] = (float)note;
			c->bp_vel[k] = 0.45f + 0.35f * rnd();
			c->bp_ratio[k] = BELL_RATIO[zone][k];
			c->bp_on |= (uint8_t)(1u << k);
			notes_fired++;
		}
		if (++c->lpos[k] >= len) {
			c->lpos[k] = 0;
			/* evolve: now and then a loop changes one note */
			if (rnd() < 0.15f + 0.6f * P.g[GP_MOTION]) {
				int s = rndi(len);
				if (c->loop[k][s] >= 0)
					c->loop[k][s] = (int8_t)rndi(scale_n + 3);
			}
			bells_fill(c, ch);
		}
	}
}

/* ---- pulse: three euclidean rings of 16, 12 and 7 sixteenths ----
 * ACTIVITY the hits, TONE the shaker's and click's brightness, LENGTH the decays, REGISTER the
 * kick's pitch (half an octave a step), CHARACTER the swing (the off sixteenths up to half a
 * step late). The click's ring is turned a little against the others. */
static int euclid_hit(int k, int n, int i) { return k > 0 && ((i * k) % n) < k; }
/* mask: 1 kick, 2 shaker, 4 click, 8 the bar's accent, 16 a shaker accent, 32 snare,
 * 64 an open hat (a longer shaker) */
static void pulse_fire(chan *c, int ch, int mask)
{
	notes_fired++;
#if defined GL_HOST_DESCENTS && defined GL_NOTE_LOG
	if (mask & 1)
		nl_drum(ch, 36, mask & 8 ? 0.9f : 0.6f);
	if (mask & 2)
		nl_drum(ch, 42, mask & 16 ? 0.55f : 0.35f);
	if (mask & 32)
		nl_drum(ch, 38, 0.8f);
#endif
	float t = eff_tone(ch), l = P.ch[ch][CP_LENGTH];
	float kp = fexp2((float)(stepped(P.ch[ch][CP_REGISTER], 5) - 2) * 0.5f);
	if (mask & 1) {
		c->pk_a = (mask & 8 ? 1.0f : 0.7f) * (0.85f + 0.15f * rnd());
		c->pk_f = 120.0f * kp;
		c->pk_fend = 48.0f * kp;
		c->pk_ph = 0.0f;
		c->pk_k = fexp2(-9.9658f / ((0.12f + 0.33f * l) * VSR));
		pump_tgt = 1.0f;                          /* Playworld's pump */
		c->glow = 1.0f;
	}
	if (mask & 2) {
#ifdef PULSE_SOFT
		c->ps_p = (mask & 16 ? 0.6f : 0.35f) * (0.7f + 0.3f * rnd());
		if (c->ps_a < 1e-4f)
			c->ps_a = 1e-4f;                      /* (so it renders) */
#else
		c->ps_a = (mask & 16 ? 0.6f : 0.35f) * (0.7f + 0.3f * rnd());
#endif
		c->ps_k = fexp2(-9.9658f / ((mask & 64 ? 0.12f + 0.2f * l : 0.02f + 0.07f * l) * GL_SR));
	}
	if (mask & 4) {
		c->pc_a = 0.5f + 0.2f * rnd();
		c->pc_ph = 0.0f;
		c->pc_inc = (1100.0f + 1400.0f * t) / VSR;
		c->pc_k = 0.992f;                         /* ~15 ms */
#ifdef GL_HOST_DESCENTS
		c->pc_a = 0.0f;                           /* (Quadrants has no wood: its dice are thrown, and it stays silent) */
#endif
	}
	if (mask & 32) {                              /* the snare: a body near 190 Hz and a burst of noise */
		c->pc_a = 0.75f + 0.15f * rnd();
		c->pc_ph = 0.0f;
		c->pc_inc = (170.0f + 60.0f * t) / VSR;
		c->pc_k = fexp2(-9.9658f / (0.07f * VSR));
#ifdef PULSE_SOFT
		c->sn_p = 0.8f + 0.2f * rnd();
		if (c->sn_a < 1e-4f)
			c->sn_a = 1e-4f;
#else
		c->sn_a = 0.8f + 0.2f * rnd();
#endif
		c->sn_k = fexp2(-9.9658f / ((0.08f + 0.15f * l) * GL_SR));
		c->glow = 1.0f;
	}
}
static void pulse_step(chan *c, int ch, uint32_t step)
{
	float h = eff_activity(ch), chr = P.ch[ch][CP_CHAR];
	int mask, s16 = (int)(step % 16u);
	float swing;
	if (chr <= 0.5f) {
		/* the lower half: three euclidean rings of 16, 12 and 7 against each other, swung up to
		 * half a step */
		int kk = 1 + (int)(h * 3.0f + 0.5f), hk = 2 + (int)(h * 6.0f + 0.5f), ck = (int)(h * 3.0f + 0.5f);
		int s12 = (int)(step % 12u), s7 = (int)((step + 3u) % 7u);
		mask = (euclid_hit(kk, 16, s16) ? 1 : 0) | (euclid_hit(hk, 12, s12) ? 2 : 0) |
		       (euclid_hit(ck, 7, s7) ? 4 : 0) | (s16 == 0 ? 8 : 0) | (s12 & 1 ? 0 : 16);
		swing = chr;
	} else {
		/* the upper half: a 4/4 grid with a backbeat. Kick on 1 and 3, then a boom-bap kick
		 * (1, the "and" of 2, the "and" of 3), then four on the floor; the snare on 2 and 4;
		 * the hats in eighths, then sixteenths, then with open hats on the offbeats. Swing grows
		 * across the half, to half a step. */
		static const uint16_t KICK[3] = {0x0101, 0x0441, 0x1111};   /* bit n: step n */
		int lvl = h < 0.4f ? 0 : h < 0.75f ? 1 : 2;
		mask = (KICK[lvl] >> s16) & 1;
		if (s16 == 4 || s16 == 12)
			mask |= 32;
		if (h < 0.4f ? !(s16 & 1) : 1)
			mask |= 2 | (!(s16 & 1) ? 16 : 0);
		if (h >= 0.85f && (s16 & 3) == 2)
			mask |= 64 | 16;
		if (s16 == 0)
			mask |= 8;
		swing = (chr - 0.5f);
	}
	if (form_fill) {
		/* Playworld's form: the last bar of a build is a fill, hats on every sixteenth and a
		 * snare roll through its second half, every step in its last beat */
		mask |= 2 | (s16 & 1 ? 0 : 16);
		if (s16 >= 8 && (s16 >= 12 || !(s16 & 1)))
			mask |= 32;
	}
	if (!(mask & (1 | 2 | 4 | 32)))
		return;
	if ((step & 1u) && swing > 0.01f) {      /* an off sixteenth: late */
		float step_s = 15.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
		c->pend = (uint8_t)mask;
		c->pend_t = swing * step_s;
		return;
	}
	pulse_fire(c, ch, mask);
}

/* semitones from the chord's root up d steps of the scale (d counted in a seven-note scale: 2 the
 * third, 4 the fifth, 6 the seventh, 7 the octave; a pentatonic scale's nearest step) */
static int deg_semis(int d)
{
	int n = scale_n > 0 ? scale_n : 7, k = n == 7 ? d : (d * n + 3) / 7;
	int at = chord_deg + k;
	int r0 = (scale_pc[chord_deg % n] - root_pc + 12) % 12, r1 = (scale_pc[at % n] - root_pc + 12) % 12;
	return r1 + 12 * (at / n) - r0 - 12 * (chord_deg / n);
}

/* how much a channel's macro pushes its rhythm off the beat (strings, seq, glow): its depth,
 * swelling and waning with its glide */
static float syncopation(int ch)
{
	float d = mac_depth[ch];
	return d <= 0.0f ? 0.0f : clampf(d * (0.55f + 0.45f * mac_u[ch][1]), 0.0f, 1.0f);
}

/* ---- plucked strings (kalimba, harp, harpsichord) ---- */
/* the koto's nail: its excitation's low-pass (at TONE 0 and the rise to TONE 1), two poles, and the
 * level that keeps it as loud as the one-pole nail it replaced (Koto Rain: same RMS, no clicks) */
#ifndef KOTO_EA0
#define KOTO_EA0 0.2f
#define KOTO_EA1 0.35f
#define KOTO_COMP 1.25f
#endif
#ifdef GL_HOST_DESCENTS
#ifndef SEQ_STRINGS
#define SEQ_STRINGS 4                                /* that harp's strings: fewer, and long enough for its lowest notes */
#endif
#ifndef SEQ_LEAN
#define SEQ_LEAN 2                                   /* and in the light way, how many ring at a time */
#endif
static int ks_count(int voice) { return voice == GV_KALIMBA ? 3 : voice == GV_KOTO ? 4 : seq_harp >= 0 ? SEQ_STRINGS : KS_N; }
#else
static int ks_count(int voice) { return voice == GV_KALIMBA ? 3 : voice == GV_KOTO ? 4 : KS_N; }
#endif
/* string k plucked at hz: its excitation (noise through a one-pole low-pass, ea), the loop's
 * filter a (0.5: dark, toward 1: bright), -60 dB in T seconds. The excitation is written into
 * the string during its first period by the render, so a pluck costs no spike. tuned: an
 * all-pass in the loop takes up the fraction of a sample the length can't (the harp's and the
 * harpsichord's top would otherwise sit up to a third of a semitone off) */
static void ks_pluck(chan *c, int k, float hz, float vel, float ea, float a, float T, int tuned)
{
	const int room = KS_BUF / ks_count(c->voice);
	float D = VSR / hz, na = 1.0f - a;
	int len = tuned ? (int)(D + na - 0.15f) : (int)D;
	len = len >= room ? room - 1 : len < 8 ? 8 : len;
	if (tuned) {
		float d = clampf(D - ((float)len - na), 0.15f, 1.15f);
		c->ks_c[k] = (1.0f - d) / (1.0f + d);
		c->ks_x1[k] = c->ks_y1[k] = 0.0f;
	}
	c->ks_ea[k] = ea;
	c->ks_elp[k] = c->ks_elp2[k] = 0.0f;
	c->ks_vel[k] = vel;
	c->ks_fill[k] = (uint16_t)len;
	c->ks_len[k] = (uint16_t)len;
	c->ks_i[k] = 0;
	c->ks_g[k] = fexp2(-9.9658f * (float)len / (VSR * T));
	c->ks_env[k] = vel;
	c->ks_kd[k] = fexp2(-9.9658f * (float)GL_SUB / (GL_SR * T));
	c->ks_a[k] = a;
	c->ks_hold[k] = 0.0f;
	notes_fired++;
#ifdef GL_NOTE_LOG
	nl_pluck(c, k, hz, vel);
#endif
}
/* the quietest of the channel's strings (an idle one first); -1 if none is free and the budget
 * is full */
static int ks_take(chan *c)
{
	int best = 0;
#ifdef GL_HOST_DESCENTS
	if (seq_harp >= 0) {
		for (int k = 0; k < (gl_lean ? SEQ_LEAN : SEQ_STRINGS); k++) {
			if (!c->ks_len[k])
				return k;
			if (c->ks_env[k] < c->ks_env[best])
				best = k;
		}
		return best;
	}
#endif
	for (int k = 0; k < KS_N; k++) {
		if (!c->ks_len[k])
			return budget_used() + 1 > fm_cap ? -1 : k;
		if (c->ks_env[k] < c->ks_env[best])
			best = k;
	}
	return best;
}
#ifdef GL_HOST_NAIL
static float harp_nail;
void gl_harp_nail(float u) { harp_nail = u; }
#endif
/* the harp: a string plucked, a finger's softness (TONE), ringing LENGTH (1.5..9 s), less up high */
static void harp_pluck(chan *c, int ch, int note, float vel)
{
	int k = alt_m[GV_HARP] == 3 ? 0 : ks_take(c);
	if (k < 0)
		return;
	float n = ivl_note(ch, (float)note), tone = eff_tone(ch);
	float T = expmap(P.ch[ch][CP_LENGTH] * (arp_live(ch) ? 0.12f : 1.0f), 1.5f, 9.0f) * clampf(1.0f - (n - 60.0f) * 0.025f, 0.35f, 1.3f);
#ifdef GL_HOST_DESCENTS
	if (seq_harp != ch)                          /* (there it is the bass) */
#endif
	vel *= clampf(1.0f - (60.0f - n) * 0.035f, 0.45f, 1.0f);   /* low strings carry more: evened out */
	if (alt_m[GV_HARP] == 3) {                   /* audition: an FM harp (1:1, its index falling fast) */
		nvoice *v = alloc(c, 4);
		if (!sounding(v))
			make_room(v);
		nv_trigger(v, (float)note, vel * 0.6f, 1.0f, c->vnext++);
		v->hold = T;
		c->glow = vel;
		return;
	}
#ifdef GL_HOST_NAIL
	if (harp_nail > 0.0f) {                      /* on its way to the koto: its pluck, its string and its ring */
		const float u = harp_nail;
		T += u * (expmap(P.ch[ch][CP_LENGTH], 0.5f, 5.0f) - T);
		ks_pluck(c, k, mtof(n) * speed * pbend, vel * (2.0f - u), 0.07f + 0.25f * tone + u * (KOTO_EA0 - 0.07f + (KOTO_EA1 - 0.25f) * tone), 0.5f + 0.2f * tone + u * (0.12f + 0.13f * tone), T, 1);
		c->glow = vel;
		return;
	}
#endif
	ks_pluck(c, k, mtof(n) * speed * pbend, vel * (alt_m[GV_HARP] == 2 ? 0.45f : 2.0f), 0.07f + 0.25f * tone, 0.5f + 0.2f * tone, T, 1);
	if (alt_m[GV_HARP] == 2)
		c->ks_hold[k] = -1.0f;                   /* audition: a finger's pull, not a burst of noise */
	else if (alt_m[GV_HARP] == 1 && mac_depth[ch] > 0.0f)   /* its macro moves the pluck toward a finger */
		c->ks_hold[k] = -0.999f * mac_depth[ch] * (0.5f + 0.5f * mac_u[ch][0]) - 0.001f;
	c->glow = vel;
}
/* the harpsichord: a quill's bright pluck; CHARACTER the stops: the lute (buff, dark and short),
 * the 8', the 8' and the 4' an octave above. The damper falls after the note's length (LENGTH) */
static void harpsi_pluck(chan *c, int ch, int note, float vel, float hold)
{
	int stop = stepped(P.ch[ch][CP_CHAR], 3);
	float tone = eff_tone(ch);
	for (int o = 0; o < (stop == 2 ? 2 : 1); o++) {
		int k = ks_take(c);
		if (k < 0)
			return;
		float n = ivl_note(ch, (float)note) + 12.0f * (float)o;
		float T = (stop == 0 ? 1.2f : 4.0f) * clampf(1.0f - (n - 60.0f) * 0.02f, 0.4f, 1.4f);
		float a = stop == 0 ? 0.52f : 0.66f + 0.2f * tone;
		ks_pluck(c, k, mtof(n) * speed * pbend, vel * (o ? 0.5f : 1.0f), stop == 0 ? 0.25f : 0.35f + 0.35f * tone, a, T, 1);
		c->ks_hold[k] = hold;
	}
	c->glow = vel;
}
/* funk: a new bar's line of sixteenths. 0 root, 1 octave pop, 2 fifth, 3 seventh, 4 ghost (a
 * muted thump), 5 a step up from below; +8 accented. On the one, always; the rest live on
 * the sixteenths between the beats, more so as its macro pushes */
static void funk_fill(chan *c, int ch)
{
	float act = eff_activity(ch), syn = 0.4f + 0.6f * syncopation(ch), slap = P.ch[ch][CP_CHAR];
	int8_t *L = c->loop[0];
	L[0] = 8;
	for (int s = 1; s < 16; s++) {
		float p = (s & 1) ? (0.12f + 0.45f * act) * (0.4f + syn) :
		          (s & 2) ? (0.15f + 0.45f * act) * (1.1f - 0.4f * syn) : (0.1f + 0.4f * act) * (1.0f - 0.4f * syn);
		L[s] = -1;
		if (rnd() >= p)
			continue;
		float r = rnd();
		int k = r < 0.4f ? 0 : r < 0.4f + 0.12f + 0.15f * slap * (s & 1) ? 1 : r < 0.68f ? 2 : r < 0.78f ? 3 : 4;
		if (s >= 14 && rnd() < 0.35f)
			k = 5;
		L[s] = (int8_t)(k + ((s & 3) == 2 && k != 4 && rnd() < 0.5f ? 8 : 0));
	}
}
/* ribbon: a note of the line (glided to when it is already sounding, the ribbon's swoop in
 * from below, now and then from above, when it isn't); it holds for LENGTH */
static void ribbon_note(chan *c, int ch, int base)
{
	nvoice *v = &c->v[0];
	int note = pick_note(c, base - 5, base + 9, 0.65f);
	float n = ivl_note(ch, (float)note), len = P.ch[ch][CP_LENGTH];
	int on = v->stage == ST_ATT || v->stage == ST_DEC;
	if (!on) {
		if (!sounding(v))
			make_room_w(v, 4);
		c->glide_note = n;                      /* a muted horn: it starts on the note */
		if (v->amp < 0.01f)
			v->t = 0.0f;
		v->stage = ST_ATT;
		v->vel = 0.7f + 0.25f * rnd();
	} else
		v->t = v->t < 0.25f ? v->t : 0.25f;    /* the hand presses again: a little less aftertouch */
	c->target_note = n;
	v->note = n;
	v->hold = expmap(len, 0.5f, 4.0f) * (0.6f + 0.8f * rnd());
	c->glow = 0.8f;
}

static const int8_t GLOW_OCT[4] = {0, -12, -24, -12};

/* ================================================================ audition methods */

/* n moved k steps along the scale */
static int scale_step(int n, int k)
{
	int dir = k > 0 ? 1 : -1;
	for (int s = 0; s != k; s += dir) {
		do
			n += dir;
		while (!in_scale(((n % 12) + 12) % 12));
	}
	return n;
}
/* the chord tone nearest n */
static int nearest_chord(int n)
{
	int best = n, bd = 99;
	for (int k = 0; k < chord_n; k++) {
		int m = place(chord_pc[k], (float)n, n - 6, n + 6), d = m > n ? m - n : n - m;
		if (d < bd) {
			bd = d;
			best = m;
		}
	}
	return best;
}
/* three voices of the chord, each moved as little as it can from where it was (common tones
 * held), kept apart and near home: a keyboard player's voice leading */
/* the voicing search, over the chord shapes s0 .. s1-1 (of ns; *best carried between calls, so a
 * search split across blocks finds what one whole search does); returns ns */
static int lead_search(chan *c, int base, int *out, int differ, int s0, int s1, int *bestp)
{
	int ctr = base < 45 ? 45 : base > 62 ? 62 : base;
	int lo = ctr - 4, hi = ctr + 13;
	int sets[6][3], ns = 0, col[6];
	if (chord_n >= 4) {
		static const int8_t S[3][3] = {{0, 1, 2}, {1, 2, 3}, {0, 1, 3}};
		for (int i = 0; i < 3; i++, ns++) {
			for (int j = 0; j < 3; j++)
				sets[ns][j] = chord_pc[S[i][j]];
			col[ns] = 0;
		}
	} else {
		for (int j = 0; j < 3; j++)
			sets[0][j] = chord_pc[j % chord_n];
		col[0] = 0;
		ns = 1;
	}
	/* colours: the ninth for the root, the sixth for the fifth (a little dearer, so mostly used
	 * to keep a re-bowed chord from repeating) */
	int n9 = (chord_pc[0] + deg_semis(1) + 24) % 12, n6 = (chord_pc[0] + deg_semis(5) + 24) % 12;
	sets[ns][0] = n9; sets[ns][1] = chord_pc[1]; sets[ns][2] = chord_pc[2 % chord_n]; col[ns++] = 1;
	sets[ns][0] = chord_pc[0]; sets[ns][1] = chord_pc[1]; sets[ns][2] = n6; col[ns++] = 1;
	sets[ns][0] = n9; sets[ns][1] = chord_pc[1]; sets[ns][2] = n6; col[ns++] = 1;
	static const int8_t PERM[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
	int best = *bestp;
#ifdef GL_HOST_DESCENTS
	/* (the same search: each voice's way to each pitch class worked out once, and a voicing that has lost dropped early) */
	float from[3];
	int8_t at[3][12];
	for (int k = 0; k < 3; k++) {
		from[k] = c->v[k].note > 0.0f ? c->v[k].note : (float)(ctr + 4 * k);
		for (int j = 0; j < 12; j++)
			at[k][j] = 0;
	}
#endif
	for (int st = s0; st < (s1 < ns ? s1 : ns); st++)
		for (int pm = 0; pm < 6; pm++) {
			int cand[3], cost = 0;
#ifdef GL_HOST_DESCENTS
			for (int k = 0; k < 3; k++) {
				const int pc = sets[st][PERM[pm][k]];
				if ((unsigned)pc < 12u) {
					if (!at[k][pc])
						at[k][pc] = (int8_t)place(pc, from[k], lo, hi);
					cand[k] = at[k][pc];
				} else
					cand[k] = place(pc, from[k], lo, hi);
				const int d = cand[k] - (int)(from[k] + 0.5f);
				cost += d * d;
			}
#else
			for (int k = 0; k < 3; k++) {
				float from = c->v[k].note > 0.0f ? c->v[k].note : (float)(ctr + 4 * k);
				cand[k] = place(sets[st][PERM[pm][k]], from, lo, hi);
				int d = cand[k] - (int)(from + 0.5f);
				cost += d * d;
			}
#endif
			int mn = cand[0], mx = cand[0];
			for (int k = 1; k < 3; k++) {
				mn = cand[k] < mn ? cand[k] : mn;
				mx = cand[k] > mx ? cand[k] : mx;
			}
			if (cand[0] == cand[1] || cand[0] == cand[2] || cand[1] == cand[2])
				cost += 1000;
			if (mx - mn > 19)
				cost += 200;
			int dc = (mn + mx) / 2 - (ctr + 5);
			cost += dc * dc / 3 + col[st] * 14;
#ifdef GL_HOST_DESCENTS
			if (cost >= best)
				continue;                       /* (what is still to come only adds) */
#endif
			/* never a voicing it had lately: its last four are remembered (in loop[2]); the same
			 * notes again cost too much, the older the less */
			if (differ || c->v[0].note > 0.0f)
				for (int h = 0; h < 4; h++) {
					int same = c->loop[2][3 * h] > 0;
					for (int k = 0; k < 3; k++) {
						int x = cand[k], hit = 0;
						for (int j = 0; j < 3; j++)
							hit |= x == c->loop[2][3 * h + j];
						same &= hit;
					}
					if (same)
						cost += 5000 - 1000 * h;
				}
			if (cost < best) {
				best = cost;
				for (int k = 0; k < 3; k++)
					out[k] = cand[k];
			}
		}
	*bestp = best;
	return ns;
}
static void lead_choose(chan *c, int base, int *out, int differ)
{
	int best = 1 << 30;
	lead_search(c, base, out, differ, 0, 6, &best);
}
/* the voicing the strings (or the brass section) move to: chosen ahead in a quiet block when it
 * could be (lead_prepare), else now; then remembered, so the next one differs. The choice reads
 * only the chord, the base, the voices' notes and the remembered voicings, so one chosen ahead is
 * the one that would be chosen now */
static void lead_voices(chan *c, int base, int *out, int differ)
{
	int ok = c->lv_ok && c->lv_chord == chord_count && c->lv_base == base && c->lv_differ == (uint8_t)(differ != 0);
	for (int k = 0; k < 3 && ok; k++)
		ok = c->lv_from[k] == c->v[k].note;
	if (ok)
		for (int k = 0; k < 3; k++)
			out[k] = c->lv_nt[k];
	else
		lead_choose(c, base, out, differ);
	c->lv_ok = 0;
	c->lv_stage = 0;
	for (int i = 11; i >= 3; i--)                  /* remembered */
		c->loop[2][i] = c->loop[2][i - 3];
	for (int k = 0; k < 3; k++)
		c->loop[2][k] = (int8_t)out[k];
}
/* (a quiet moment: some 20 ms after the last step, the hits it started settled) */
static uint8_t blk_since_step;
static void lead_prepare(chan *c, int base)
{
	if (c->lv_ok || blk_since_step < 20 || chord_n < 1)
		return;
	const int fresh = c->seen_chord != chord_count || c->v[0].note <= 0.0f;
	int same = c->lv_stage > 0 && c->lv_chord == chord_count && c->lv_base == base && c->lv_differ == (uint8_t)!fresh;
	for (int k = 0; k < 3 && same; k++)
		same = c->lv_from[k] == c->v[k].note;
	if (!same) {                                  /* (a new search) */
		c->lv_stage = 0;
		c->lv_best = 1 << 30;
		c->lv_base = base;
		c->lv_differ = (uint8_t)!fresh;
		c->lv_chord = chord_count;
		for (int k = 0; k < 3; k++)
			c->lv_from[k] = c->v[k].note;
	}
	/* one chord shape a block (its six orders), so the search never weighs on one block */
	int out[3] = {c->lv_nt[0], c->lv_nt[1], c->lv_nt[2]};
	const int ns = lead_search(c, base, out, !fresh, c->lv_stage, c->lv_stage + 1, &c->lv_best);
	for (int k = 0; k < 3; k++)
		c->lv_nt[k] = (int8_t)out[k];
	if (++c->lv_stage >= ns)
		c->lv_ok = 1;
}

/* ---- strings, as a string machine is played: whole chords held, each new chord voice-led
 * (common tones held on), ACTIVITY re-bowing it on the bar, the half bar or the beat. No
 * syncopation. Methods: 1 Solina (8' and 4' saws, a 12 dB low-pass, the three-line ensemble),
 * 2 Juno PWM (a pulse whose width sways, 24 dB, the Juno's chorus), 3 bowed (two saws a few
 * cents apart, the filter opening slower than the bow, a late vibrato, the voices spread) */
#ifdef GL_HOST_DESCENTS
/* a chord nobody could look ahead to: its voicing found one shape every 2 ms, and bowed then, 12 ms late, with the same dice */
static struct { uint8_t on, rebow, stage; int8_t nt[3]; int base, best; float vel[3]; } str_late[GL_NCH];
static int strings_wait(chan *c, int ch, int base, int rebow)
{
	int ok = c->lv_ok && c->lv_chord == chord_count && c->lv_base == base && c->lv_differ == (uint8_t)(rebow != 0);
	for (int k = 0; k < 3 && ok; k++)
		ok = c->lv_from[k] == c->v[k].note;
	if (ok || !gl_lean)
		return 0;
	str_late[ch].on = 1;
	str_late[ch].rebow = (uint8_t)rebow;
	str_late[ch].stage = 0;
	str_late[ch].base = base;
	str_late[ch].best = 1 << 30;
	for (int k = 0; k < 3; k++)
		str_late[ch].vel[k] = 0.8f + 0.15f * rnd();
	return 1;
}
#endif
static void strings_step(chan *c, int ch, uint32_t step, float act, int base)
{
	/* even held, it moves on to another voicing every two bars: never one chord droning */
	int every = act < 0.35f ? 32 : act < 0.6f ? 16 : act < 0.82f ? 8 : 4;
	int fresh = c->seen_chord != chord_count || c->v[0].note <= 0.0f;
	if ((fresh && (step & 3u)) || !playing)
		return;                                   /* a new chord comes in on a beat */
	int rebow = !fresh && every && step % (uint32_t)every == 0u;
#ifdef GL_HOST_DESCENTS
	if (!str_late[ch].on)
#endif
	if (!fresh && !rebow)
		return;
	c->seen_chord = chord_count;
	int nt[3] = {0, 0, 0};
#ifdef GL_HOST_DESCENTS
	const int late = str_late[ch].on;
	if (late) {                                     /* (strings_control() has found it) */
		for (int k = 0; k < 3; k++)
			nt[k] = str_late[ch].nt[k];
		rebow = str_late[ch].rebow;
		str_late[ch].on = 0;
		c->lv_ok = 0;
		c->lv_stage = 0;
		for (int i = 11; i >= 3; i--)
			c->loop[2][i] = c->loop[2][i - 3];
		for (int k = 0; k < 3; k++)
			c->loop[2][k] = (int8_t)nt[k];
	} else if (strings_wait(c, ch, base, rebow))
		return;
	else
#endif
	lead_voices(c, base, nt, rebow);                /* a re-bow moves to another voicing too */
	for (int k = 0; k < 3; k++) {
		nvoice *v = &c->v[k];
		float n = ivl_note(ch, (float)nt[k]);
		int moved = n != v->note;
		if (v->note <= 0.0f)
			v->ratio = n;                         /* its gliding pitch */
		v->note = n;
#ifdef GL_HOST_DESCENTS
		float vel = late ? str_late[ch].vel[k] : 0.8f + 0.15f * rnd();
#else
		float vel = 0.8f + 0.15f * rnd();
#endif
		if (k == 2 && over_cap()) {                 /* (the step is full: the third note waits) */
			if (moved && v->stage != ST_IDLE)
				v->stage = ST_REL;
			continue;
		}
		if (moved || rebow || v->stage == ST_IDLE || v->stage == ST_REL) {
			v->hold = v->stage == ST_IDLE ? 0.0f : 0.035f;   /* a breath between bows */
			notes_fired++;
			v->stage = ST_ATT;
			v->vel = vel;
			v->t = 0.0f;
		}
	}
	c->glow = 0.8f;
}
static void strings_control(chan *c, int ch, float sdt, float tone, float len)
{
	const int m = STR_ALT;
	const float chr = P.ch[ch][CP_CHAR];
#ifdef GL_HOST_DESCENTS
	if (str_late[ch].on) {
		int out[3] = {str_late[ch].nt[0], str_late[ch].nt[1], str_late[ch].nt[2]};
		const int ns = lead_search(c, str_late[ch].base, out, str_late[ch].rebow, str_late[ch].stage, str_late[ch].stage + 1, &str_late[ch].best);
		for (int k = 0; k < 3; k++)
			str_late[ch].nt[k] = (int8_t)out[k];
		if (++str_late[ch].stage >= ns) {
			strings_step(c, ch, 0, 0.0f, str_late[ch].base);
			str_late[ch].on = 0;                /* (stopped meanwhile: not bowed) */
		}
	}
#endif
	const float att = 0.12f + 0.55f * len, rel = 0.8f + 2.2f * len;
	static const float GAIN[4] = {0.0f, 0.6f, 0.5f, 1.0f};
	if (m == 2)
		c->lfo2 += ctl_inc(0.37f + 0.3f * chr, speed);   /* the pulse width's sway */
	for (int k = 0; k < 3; k++) {
		nvoice *v = &c->v[k];
		if (!playing && v->stage != ST_IDLE)
			v->stage = ST_REL;
		if (v->stage == ST_ATT) {
			if (v->hold > 0.0f) {
				v->hold -= sdt;
				v->env *= dcoef(0.25f, sdt);
			} else {
				v->env += sdt / att;
				if (v->env >= 1.0f) {
					v->env = 1.0f;
					v->stage = ST_DEC;
				}
			}
		} else if (v->stage == ST_DEC) {
			v->env += (0.78f - v->env) * (1.0f - DCOEF(6.0f, sdt));   /* settles a little */
		} else if (v->stage == ST_REL) {
			v->env *= dcoef(rel, sdt);
			if (v->env < 0.0005f) {
				v->env = 0.0f;
				v->stage = ST_IDLE;
			}
		}
		v->t += sdt;
		if (v->note > 0.0f)
			v->ratio += (v->note - v->ratio) * (1.0f - DCOEF(0.06f, sdt));   /* a quick legato */
		float hz = mtof(v->ratio > 1.0f ? v->ratio : 60.0f) * speed * pbend, e = v->env;
		if (m == 1) {
			v->ic = hz_inc(hz);
			v->ic2 = hz_inc(hz * 2.0f);
			float fc = (900.0f + 1800.0f * tone) * fexp2((v->ratio - 60.0f) * (1.0f / 48.0f));
			v->fk = clampf(fc * (6.2832f / VSR), 0.05f, 0.85f);
		} else if (m == 2) {
			v->ic = hz_inc(hz);
			v->bend = 0.5f - (0.1f + 0.16f * chr) * (0.5f + 0.5f * sin_u(c->lfo2 + (uint32_t)k * 0x55555555u));
			/* a filter envelope: open for the first 100 ms of a bow, then closing over about a
			 * second and a half to a third of the way, so a held chord darkens instead of droning */
			float fe = v->t < 0.1f ? 1.0f : 0.3f + 0.7f * fexp2(-(v->t - 0.1f) * 1.4f);
			float fc = (350.0f + 2600.0f * tone * tone * fe) * fexp2((v->ratio - 60.0f) * (1.0f / 24.0f));
			fc = clampf(fc, 1.5f * hz, 5000.0f);
			v->fk = clampf(1.0f - fexp2(-fc * (9.0647f / VSR)), 0.01f, 0.8f);
			v->fq = 0.25f;
		} else {
			float late = clampf(v->t - 0.5f, 0.0f, 1.0f) * (v->stage == ST_REL ? 0.0f : 1.0f);
			float vib = 1.0f + (0.002f + 0.002f * chr) * late * sin_u(lfo_vib + (uint32_t)k * 0x40000000u);
			v->ic = hz_inc(hz * vib * 1.0035f);
			v->ic2 = hz_inc(hz * vib / 1.0035f);
			float bow = clampf(v->t / (att * 1.6f), 0.0f, 1.0f);
			float fc = (300.0f + 2600.0f * tone * tone * (0.35f + 0.65f * bow * e)) * fexp2((v->ratio - 60.0f) * (1.0f / 24.0f));
			fc = clampf(fc, 1.3f * hz, 5000.0f);
			v->fk = clampf(1.0f - fexp2(-fc * (9.0647f / VSR)), 0.01f, 0.8f);
			v->fq = 0.2f;
		}
		v->idx = v->iinc = 0.0f;
		float a = e * v->vel * GAIN[m];
		v->ainc = (a - v->amp) * ctl_inv;
		if (v->stage == ST_IDLE && v->amp < 0.0002f)
			v->amp = v->ainc = 0.0f;
	}
}

/* ---- ribbon as a muted brass. Methods 1 and 2 play phrases (two to four notes on the beat,
 * stepwise, ending on a chord tone, rests between): 1 subtractive (two saws through a 24 dB
 * low-pass whose cutoff follows the loudness, in harmonics of the note), 2 FM brass (carrier and
 * modulator 1:1, the index rising with the envelope, kept low: muted). 3 is a brass section:
 * the chord in three FM-brass voices, voice-led, held, re-blown on the bar or half bar */
static void ribbon_blow(chan *c, int ch, int note, float vel, float gate)
{
	f2_unison(ch, note, vel, gate);                /* (C+'s unison line: the bass and the comping voice with it) */
	nvoice *v = &c->v[0];
	float n = ivl_note(ch, (float)note);
	if (alt_m[GV_RIBBON] == 2) {
		if (!sounding(v))
			make_room_w(v, 2);
		nv_trigger(v, (float)note, vel, 1.0f, 0);
	} else {
		if (!sounding(v))
			make_room_w(v, 4);
#ifdef GL_NOTE_TRACE
		note_trace(chan_of(v), (float)note, vel, 0);
#endif
		v->note = n;
		v->vel = vel;
		v->stage = ST_ATT;
	}
	v->hold = gate;
	v->t = 0.0f;
	c->target_note = n;
	c->glide_note = n + (cp2_c ? 0.0f : 0.18f);  /* blown hard: a touch sharp for an instant (City Pop II's C: in tune) */
	c->glow = vel;
}
static void ribbon_step_d(chan *c, int ch, uint32_t step, float act, int base);   /* (city pop D: glag_new2.h) */
static void ribbon_step(chan *c, int ch, uint32_t step, float act, int base)
{
	const float step_s = 15.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
	if (alt_m[GV_RIBBON] == 3) {
		int every = act < 0.4f ? 0 : act < 0.75f ? 16 : 8;
		int fresh = c->seen_chord != chord_count || c->v[0].note <= 0.0f;
		if ((fresh && (step & 3u)) || !playing)
			return;
		int again = !fresh && every && step % (uint32_t)every == 0u;
		if (!fresh && !again)
			return;
		c->seen_chord = chord_count;
		int nt[3];
		if (fresh)
			lead_voices(c, base - 7, nt, 0);
		for (int k = 0; k < 3; k++) {
			nvoice *v = &c->v[k];
			if (!fresh)
				nt[k] = (int)(v->note + 0.5f);       /* (already moved by its interval) */
			if (!sounding(v))
				make_room_w(v, 2);
			float keep = v->note;
			nv_trigger(v, (float)nt[k], 0.75f + 0.15f * rnd(), 1.0f, k);
			if (!fresh)
				v->note = keep;
			v->hold = every ? (float)every * step_s * 0.9f : 64.0f * step_s;
		}
		c->glow = 0.8f;
		return;
	}
	if (ph_d) {
		ribbon_step_d(c, ch, step, act, base);
		return;
	}
	if (c->arp_i) {
		c->arp_i--;
		return;
	}
	if (c->hq_i >= c->hq_n) {                   /* no phrase: perhaps one starts, on the bar */
		if ((step & 15u) || !playing || rnd() >= 0.3f + 0.5f * act)
			return;
		static const int8_t RH[8][5] = {{8, 8, 0}, {4, 4, 8, 0}, {12, 4, 0}, {16, 0}, {4, 4, 4, 4, 0},
		                                {8, 4, 4, 0}, {8, 8, 16, 0}, {4, 4, 8, 16, 0}};
		const int8_t *rh = RH[rndi(8)];
		int lo = base - 5, hi = base + 9, n = 0;
		int cur = place(chord_pc[rndi(chord_n)], (float)(c->last_note > 0 ? c->last_note : base + 2), lo, hi);
		while (n < 5 && rh[n]) {
			if (n) {
				int dir = cur > base + 5 ? -1 : cur < base - 2 ? 1 : (rnd() < 0.5f ? -1 : 1);
				cur = scale_step(cur, dir * (rnd() < 0.7f ? 1 : 2));
				if (n == 4 || !rh[n + 1])
					cur = nearest_chord(cur);        /* the phrase ends on a chord tone */
			}
			c->hq[n] = (int8_t)cur;
			c->loop[1][n] = rh[n];
			n++;
		}
		c->last_note = cur;
		c->hq_n = (uint8_t)n;
		c->hq_i = 0;
	}
	int d = c->loop[1][c->hq_i], last = c->hq_i + 1 == c->hq_n;
	ribbon_blow(c, ch, c->hq[c->hq_i], c->hq_i == 0 ? 0.85f : 0.72f, (float)d * step_s * (last ? 0.9f : 0.8f));
	c->hq_i++;
	c->arp_i = (uint8_t)(d - 1);
}
static void ribbon_control(chan *c, int ch, float sdt, float tone, float len)
{
	const int m = alt_m[GV_RIBBON];
	const float chr = P.ch[ch][CP_CHAR];
	const float att = 0.05f + 0.12f * len, rel = 0.25f + 0.8f * len;
	static const float GAIN[4] = {0.0f, 0.8f, 0.38f, 0.18f};
	if (ph_d && c->echo_at > 0.0f) {
		/* city pop D: a note waiting its moment behind the beat; a long one now and then bent up into */
		c->echo_at -= sdt;
		if (c->echo_at <= 0.0f) {
			c->echo_at = 0.0f;
			ribbon_blow(c, ch, (int)c->echo_note, c->echo_vel, c->hq_dt);
			c->hq_t = 0.0f;
			if (c->hq_vel > 0.5f) {
				c->glide_note = c->target_note - 1.0f;
				c->hq_t = 0.16f;
#ifdef GL_NOTE_TRACE
				note_trace(ch, c->echo_note, c->echo_vel, 2);
#endif
			}
		}
	}
	c->glide_note += (c->target_note - c->glide_note) * (1.0f - dcoef(ph_d && c->hq_t > 0.0f ? c->hq_t : 0.06f, sdt));
	for (int k = 0; k < (m == 3 ? 3 : 1); k++) {
		nvoice *v = &c->v[k];
		if (v->stage == ST_IDLE && v->amp == 0.0f) {
			v->ainc = v->iinc = 0.0f;
			continue;
		}
		if (!playing && v->stage != ST_IDLE)
			v->stage = ST_REL;
		if (v->stage == ST_ATT) {
			v->env += sdt / att;
			if (v->env >= 1.0f) {
				v->env = 1.0f;
				v->stage = ST_DEC;
			}
		}
		if (v->stage == ST_ATT || v->stage == ST_DEC) {
			v->hold -= sdt;
			if (v->stage == ST_DEC)                  /* the breath giving out: a long note falls away */
				v->env += ((m == 1 ? 0.2f : 0.85f) - v->env) * (1.0f - dcoef(m == 1 ? 1.0f + 2.5f * len : 1.5f, sdt));
			if (v->hold <= 0.0f)
				v->stage = ST_REL;
		} else if (v->stage == ST_REL) {
			v->env *= dcoef(rel, sdt);
			if (v->env < 0.0005f) {
				v->env = 0.0f;
				v->stage = ST_IDLE;
			}
		}
		v->t += sdt;
		float e = v->env;
		float late = (ph_d ? clampf((v->t - 0.45f) * 1.25f, 0.0f, 1.0f) : clampf((v->t - 0.9f) * (1.0f / 1.2f), 0.0f, 1.0f)) * (v->stage == ST_REL ? 0.0f : 1.0f);
		float vib = 1.0f + (cp2_c ? 0.002f : ph_d ? 0.0035f : 0.0015f) * late * sin_u(lfo_vib + (uint32_t)k * 0x30000000u);   /* (D: a throat vibrato, sooner and deeper; City Pop II's C a little less) */
		float note = m == 3 ? v->note : c->glide_note;
		float hz = mtof(note) * speed * pbend * vib;
		if (m == 1) {
			v->ic = hz_inc(hz * 1.0012f);
			v->ic2 = hz_inc(hz / 1.0012f);
			float harm = 1.15f + (1.0f + 1.4f * tone + 1.6f * chr) * e;
			float fc = clampf(hz * harm * fexp2(-(note - 60.0f) * (1.0f / 60.0f)), 1.1f * hz, 3000.0f);
			v->fk = clampf(1.0f - fexp2(-fc * (9.0647f / VSR)), 0.005f, 0.8f);
			v->fq = 0.3f;
			v->idx = v->iinc = 0.0f;
			float a = e * v->vel * GAIN[1];
			v->ainc = (a - v->amp) * ctl_inv;
			if (v->stage == ST_IDLE && v->amp < 0.0002f)
				v->amp = v->ainc = 0.0f;
		} else {
			float idx = (0.25f + (0.7f + 1.0f * tone + 1.2f * chr) * e) * e;   /* index with the loudness */
			v->ic = hz_inc(hz);
			v->im = hz_inc(hz);
			ramp(v, e * v->vel * GAIN[m], idx * IDX_SCALE);
		}
	}
}

static void answer_call(void);
#ifdef GL_DEMO_PIECES
static void wm_kit(chan *c, int ch, uint32_t step);   /* (glag_wm.h: the world pieces' drums) */
static int wm_step(chan *c, int ch);
static int wm_vox_on(int ch);
#endif
#include "glag_kit.h"
/* (the shaped envelopes, glag_new2.h: asked for, and a piece of The Late Rooms) */
static uint8_t esh_on, esh_pc;
#define ESH_LIVE ((esh_on || cp2_on) && esh_pc)   /* (City Pop II: always) */
static float esh_rnd(void);
static void esh_note(int c, int note, float vel, float hold);
/* (shaped: each choir breath's own vibrato, as fast as written or slower: its pulse through the
 * formants varied) */
static uint32_t esh_vph[GL_NCH][3];
static float esh_vk[GL_NCH][3];
static void vox_fire(chan *c, int ch, int note, float vel, float hold, float emph);   /* (glag_gg.h) */
#include "glag_new.h"
#include "glag_new2.h"
#ifdef GL_DEMO_PIECES
#include "glag_gg.h"
#else
static void vox_fire(chan *c, int ch, int note, float vel, float hold, float emph) { (void)c; (void)ch; (void)note; (void)vel; (void)hold; (void)emph; }
static int gg_vox_on(int ch) { (void)ch; return 0; }
static int gg_step(chan *c, int ch, uint32_t step, float act, int base) { (void)c; (void)ch; (void)step; (void)act; (void)base; return 0; }
static void gg_piano_control(chan *c, int ch, float sdt) { (void)c; (void)ch; (void)sdt; }
static void vox_control(chan *c, int ch, float dt) { (void)c; (void)ch; (void)dt; }
static int vox_render(chan *c, float *A, float *B) { (void)c; (void)A; (void)B; return 0; }
static float gg_swoon(float dt) { (void)dt; return 1.0f; }
static void gg_fresh(void) {}
static void gg_round(void) {}
#endif

/* ---- the sixteenth-note step: every voice's sequencer ---- */
static void chan_step(chan *c, int ch, uint32_t step)
{
#ifdef GL_DEMO_PIECES
	if (wm_x && wm_step(c, ch))
		return;                               /* (the world pieces: their patterns and players) */
	if (xp_x)
		return;                               /* (the outer album: its own clock places every note) */
#endif
	float act = eff_activity(ch);
	int base = reg_base(c, ch);
	switch (c->voice) {
	case GV_BELLS:
		if (P.ch[ch][CP_CHAR] > 0.5f || (step & 3) == 0)
			bells_beat(c, ch);            /* quarter notes, as AMB-1's; or sixteenths */
		break;
	case GV_PULSE:
		pulse_step(c, ch, step);
		break;
	case GV_KIT:
		kit_step(c, ch, step);
		break;
	case GV_LITEKIT:
		lk_step(c, ch, step);
		break;
	case GV_GRAINS:
		grains_step(c, ch, step);
		break;
	case GV_HAZE:
		haze_step(c, ch, step);
		break;
	case GV_CHOIR:
		if (gg_vox_on(ch))
			phrase_step(c, ch, step, base);   /* (the giallo and girl-group pieces: the soprano's lines) */
		break;
	case GV_TRUMPET:
	case GV_SAX:
	case GV_CELLO:
		if (prog_x)
			phrase_step(c, ch, step, base);   /* the noir side: in phrases */
		else
			line_step(c, ch, step, base);     /* AMB-1's way: loops of unequal lengths */
		break;
	case GV_RHODES:
		rhodes_step(c, ch, step, act, base);
		break;
	case GV_GUITAR:
		guitar_step(c, ch, step, act, base);
		break;
	case GV_PROPHET:
		prophet_step(c, ch, step, act, base);
		break;
	case GV_TIMPANI:
		timp_step(c, ch, step, act, base);
		break;
	case GV_VIBES:
		if (prog_x)
			phrase_step(c, ch, step, base);   /* the noir side: broken chords in phrases */
		else if ((step & 3u) == 0u)
			bells_beat(c, ch);                /* the bells' four loops */
		break;
	case GV_BRUSH:
		br_step(c, ch, step);
		break;
	case GV_UPRIGHT:
		upright_step(c, ch, step, act, base);
		break;
	case GV_BASS: {
		if (ph_d && prog_x) {
			dbass_step(c, ch, step, act, base);   /* city pop D: a fretless's lines */
			break;
		}
		int bar = (step & 15) == 0;
		int every = act < 0.25f ? 64 : act < 0.5f ? 32 : act < 0.75f ? 16 : 8;
		if ((bar && ((step % (uint32_t)every) == 0 || c->seen_chord != chord_count)) || c->target_note < 0.0f) {
			c->seen_chord = chord_count;
			int fifth = rnd() < 0.5f * P.ch[ch][CP_CHAR];
			int pc = fifth ? (chord_pc[0] + 7) % 12 : chord_pc[0];
			int note = place(pc, (float)base, base - 6, base + 6);
			c->target_note = ivl_note(ch, (float)note);
			if (c->glide_note < 0.0f)
				c->glide_note = (float)note;
			nv_trigger(&c->v[0], (float)note, 0.8f, 0.5f, 0);
			c->glow = 1.0f;
		}
		break;
	}
	case GV_GONG: {
		/* a strike on each new chord's root (on the bar), and now and then between */
		int strike = (step & 15) == 0 && c->seen_chord != chord_count;
		if (!strike && rnd() >= act * act * 0.035f)
			break;
		c->seen_chord = chord_count;
		int pc = strike || rnd() < 0.6f ? chord_pc[0] : chord_pc[1 + rndi(chord_n - 1)];
		int note = place(pc, (float)base, base - 5, base + 7);
		nvoice *v = alloc(c, 2);
		if (!sounding(v))
			make_room(v);
		nv_trigger(v, (float)note, 0.75f + 0.2f * rnd(), 1.4f, 0);
		c->glow = 1.0f;
		break;
	}
	case GV_PIZZ: {
		int div = act < 0.25f ? 4 : act < 0.5f ? 3 : act < 0.75f ? 2 : 1;
		if (step % (uint32_t)div)
			break;
		/* up and down the chord over two octaves; CHARACTER adds octave jumps */
		int notes[8], n = 0;
		for (int o = 0; o < 2; o++)
			for (int k = 0; k < chord_n; k++)
				notes[n++] = place(chord_pc[k], (float)(base + 12 * o + 2 * k), base + 12 * o - 1, base + 12 * o + 11);
		int per = 2 * n - 2, q = c->arp_i % per, i = q < n ? q : per - q;
		int zone = stepped(P.ch[ch][CP_CHAR], 3), oct = 0;
		if (zone == 1)
			oct = (c->arp_i & 1) ? 12 : 0;
		else if (zone == 2) {
			static const int8_t JUMP[6] = {-12, 0, 0, 12, 12, 24};
			oct = JUMP[rndi(6)];
		}
		c->arp_i++;
		nvoice *v = alloc(c, 3);
		if (!sounding(v))
			make_room(v);
		nv_trigger(v, (float)(notes[i] + oct), (((step & 3) == 0 ? 0.85f : 0.6f) + 0.15f * rnd()) * 1.5f, 1.0f, 0);
		c->glow = 0.7f;
		break;
	}
	case GV_PIANO:
	case GV_MARIMBA:
	case GV_FLUTE:
	case GV_KALIMBA:
	case GV_EP:
	case GV_SHIMMER:
	case GV_GLOW:
	case GV_TAILS:
	case GV_PERC:
	case GV_MBOX:
	case GV_BREATH:
	case GV_CHIP:
	case GV_KOTO: {
		if (gg_x && gg_step(c, ch, step, act, base))
			break;                            /* (the giallo and girl-group pieces' piano and music box) */
		static const float PMAX[GV_COUNT] = {0, 0, 0, 0.14f, 0.2f, 0, 0.28f, 0.07f, 0,
		                                     0, 0.14f, 0, 0, 0.07f, 0.08f, 0, 0, 0.12f, 0, 0, 0, 0, 0, 0, 0,
		                                     0, 0.22f, 0, 0.14f, 0.06f, 0.24f, 0, 0.2f, 0,
		                                     0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
		float p = act * act * PMAX[c->voice];
		if (c->voice == GV_GLOW && (step & 15u) == 0u)
			c->arp_dir = (uint8_t)((c->arp_dir + 1u) & 3u);   /* full macro: a bar each at 0, -1, -2, -1 octaves */
		if (c->voice == GV_GLOW) {                    /* its macro leans it onto the off-beats */
			float syn = syncopation(ch);
			p *= (step & 1u) ? 1.0f + 1.5f * syn : (step & 2u) ? 1.0f : 1.0f - 0.6f * syn;
		}
		int note;
		if (pf.memory > 0.0f) {
			/* Memory: the decision of a bar before, or new dice (and remembered either way) */
			int mf, mn;
			if (mem_recall(ch, &mf, &mn)) {
				mem_store(ch, mf, mn);
				if (!mf)
					break;
				note = mn;
			} else {
				if (rnd() >= p) {
					mem_store(ch, 0, 0);
					break;
				}
				note = pick_note(c, base - 5, base + 12, 0.6f);
				mem_store(ch, 1, note);
			}
		} else {
			if (rnd() >= p)
				break;
			note = pick_note(c, base - 5, base + 12, 0.6f);
		}
		float vel = 0.55f + 0.45f * rnd();
		int vp = (int)(rnd32() & 1u);
		if (c->voice == GV_KOTO) {
			/* the harp's tuned strings, four of them, plucked with a nail (bright) */
			int k = c->ks_next;
			if (!c->ks_len[k] && budget_used() + 1 > fm_cap)
				break;
			c->ks_next = (uint8_t)((k + 1) % 4);
			float hz = mtof(ivl_note(ch, (float)note)) * speed * pbend;
			ks_pluck(c, k, hz, vel, KOTO_EA0 + KOTO_EA1 * eff_tone(ch), 0.62f + 0.33f * eff_tone(ch),
			         expmap(P.ch[ch][CP_LENGTH], 0.5f, 5.0f), 1);
		} else if (c->voice == GV_KALIMBA) {
			int k = c->ks_next;
			if (!c->ks_len[k] && budget_used() + 2 > fm_cap)
				break;                       /* no room: this pluck is skipped */
			c->ks_next = (uint8_t)((k + 1) % 3);
			float hz = mtof(ivl_note(ch, (float)note)) * speed * pbend;
			/* excitation: noise through a one-pole low-pass (TONE); -60 dB over LENGTH (0.4..6 s) */
			ks_pluck(c, k, hz, vel, 0.15f + 0.8f * eff_tone(ch), 0.5f + 0.45f * P.ch[ch][CP_CHAR],
			         expmap(P.ch[ch][CP_LENGTH], 0.4f, 6.0f), 0);
		} else if (c->voice == GV_SHIMMER) {
			/* a swoop up into the note, and its echo an octave higher a dotted eighth later */
			nvoice *v = alloc_from(c, 0, 2);
			if (!sounding(v))
				make_room(v);
			nv_trigger(v, (float)note, vel * 1.15f, 1.0f, 0);
			v->bend = -3.0f;
			c->echo_note = (float)(note + 12);
			c->echo_vel = vel * 0.55f;
			c->echo_at = 0.75f * 60.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
		} else if (c->voice == GV_TAILS) {
			/* each tail its own ratio; now and then an octave up */
			static const float TR[6] = {1.0f, 2.0f, 1.5f, 3.5f, 0.5f, 2.5f};
			nvoice *v = alloc(c, 3);
			if (!sounding(v))
				make_room(v);
			nv_trigger(v, (float)(note + (rnd() < 0.2f ? 12 : 0)), vel * 0.9f, TR[rndi(6)], vp);
		} else if (c->voice == GV_EP) {
			nvoice *v = alloc(c, 3);
			if (!sounding(v))
				make_room_w(v, 3);
			nv_trigger(v, (float)note, vel, 1.0f, vp);
		} else {
			nvoice *v = alloc(c, 3);
			if ((c->voice == GV_FLUTE || c->voice == GV_BREATH) && v->stage != ST_IDLE)
				break;                       /* a flute never cuts a breath short */
			float ratio = 1.0f;
			if (c->voice == GV_PIANO)
				ratio = (float)(1 + stepped(P.ch[ch][CP_CHAR], 3));
			else if (c->voice == GV_MARIMBA)
				ratio = 2.5f + 2.5f * P.ch[ch][CP_CHAR];
			if (c->voice == GV_GLOW && alt_m[GV_GLOW]) {
				note += GLOW_OCT[c->arp_dir & 3] * (mac_depth[ch] >= 0.99f);
				while (note > 79)
					note -= 12;                  /* a ceiling at G5 (784 Hz), leaps folded under it */
			}
			if (c->voice == GV_BREATH) {         /* its loop never past D5: above, a breath turns shrill */
				while (note > 74)
					note -= 12;
				vel *= clampf(1.0f - (float)(note - 67) * 0.03f, 0.8f, 1.0f);   /* (and the top of it softer) */
			}
			if (!sounding(v))
				make_room(v);
			nv_trigger(v, (float)note, c->voice == GV_FLUTE || c->voice == GV_BREATH ? vel : vel * 1.35f, ratio, vp);
			if (c->voice == GV_FLUTE || c->voice == GV_BREATH)
				v->hold = expmap(P.ch[ch][CP_LENGTH], 0.8f, 7.0f);
			if (c->voice == GV_BREATH)
				esh_note(ch, note, vel, v->hold);    /* (the shaped envelopes, if on) */
		}
		c->glow = vel;
		break;
	}
	case GV_STRINGS: {
		if (STR_ALT) {
			strings_step(c, ch, step, act, base);
			break;
		}
		/* a chord struck: on the bar, then (ACTIVITY) on the half bar, the beat, or eighths.
		 * Its macro adds syncopation: stabs on the off-beat (and the "and" after), some downbeats
		 * left out, as in dub chords. Each strike voiced afresh: an inversion, sometimes open
		 * (a tone an octave up), the seventh where there is one, now and then two notes; below C5 */
		/* syncopated by nature now (its macro pushes further), and a chord arp: each strike
		 * another voicing, never the last one again; often only two notes, sometimes rolled */
		int div = act < 0.3f ? 16 : act < 0.55f ? 8 : act < 0.8f ? 4 : 2;
		uint32_t ph = step % (uint32_t)div;
		float syn = 0.5f + 0.5f * syncopation(ch);
		int hit = ph == 0u;
		if (hit && rnd() < 0.35f * syn)
			hit = 0;
		if (!hit && div >= 4 &&
		    ((ph == (uint32_t)div / 2u && rnd() < 0.7f * syn) || (ph == (uint32_t)(3 * div) / 4u && rnd() < 0.3f * syn)))
			hit = 1;
		if (!hit)
			break;
		int top = base + 9 < 71 ? base + 9 : 71;
		int nn = rnd() < 0.45f ? 2 : 3, open = rnd() < 0.3f, roll = rnd() < 0.3f;
		if (str_thin & 16)
			nn = 2;
		int notes[3], sum = 0, inv = 0;
		for (int tries = 0; tries < 4; tries++) {
			/* walk the inversions (up, now and then back), a shape unlike the last */
			inv = (c->arp_i + 1 + (tries ? rndi(chord_n) : (rnd() < 0.25f ? chord_n - 2 : 0))) % chord_n;
			sum = 0;
			for (int k = 0; k < nn && k < chord_n; k++) {
				int idx = (k + inv) % chord_n;
				if (chord_n == 4 && k == nn - 1 && rnd() < 0.4f)
					idx = 3;                             /* the seventh for colour */
				int note = place(chord_pc[idx], (float)(base + 4 * k), base - 3, top);
				if (open && k == nn - 1 && note + 12 <= 71)
					note += 12;
				notes[k] = note;
				sum = sum * 131 + note;
			}
			if (sum != c->last_note)
				break;
		}
		c->arp_i = (uint8_t)inv;
		c->last_note = sum;
		float rdt = 15.0f / gl_tempo_bpm(P.g[GP_TEMPO]) * 0.25f;   /* a roll: a 64th apart */
		for (int k = 0; k < 3; k++) {
			nvoice *v = &c->v[k];
			if (k >= nn || k >= chord_n)
				continue;
			float n = ivl_note(ch, (float)notes[k]);
			v->vel = (ph == 0u ? 0.85f : 0.7f) + 0.2f * rnd();
			if (roll && k) {                             /* this one waits its turn */
				v->hold = n;
				c->cyc[k] = -rdt * (float)k;
				if (v->stage == ST_IDLE)
					v->stage = ST_REL;
				continue;
			}
			v->hold = 0.0f;
			v->note = n;
			v->menv = v->stage == ST_IDLE ? 0.0f : v->env;
			v->stage = ST_ATT;
			c->cyc[k] = 0.0f;
		}
		c->glow = 0.8f;
		break;
	}
	case GV_SEQ:
#ifdef GL_HOST_DESCENTS
	as_seq:
#endif
	{
		/* an analog arp. Its patterns (CHARACTER): octave bounce, broken thirds, a gallop, a
		 * wandering walk. Its macro syncopates: rests on the grid, notes pushed onto the
		 * sixteenth between */
		int div = act < 0.25f ? 8 : act < 0.5f ? 4 : act < 0.65f ? 3 : act < 0.8f ? 2 : 1;
		float syn = syncopation(ch);
		if (step % (uint32_t)div) {
			if (!(syn > 0.0f && div == 2 && rnd() < 0.3f * syn))
				break;
		} else if (syn > 0.0f && rnd() < 0.25f * syn)
			break;
		/* three octaves of the chord, from an octave below home */
		int notes[12], n = 0;
		for (int o = 0; o < 3; o++)
			for (int k = 0; k < chord_n; k++)
				notes[n++] = place(chord_pc[k], (float)(base - 12 + 12 * o + 2 * k), base - 13 + 12 * o, base - 1 + 12 * o);
		int pat = stepped(P.ch[ch][CP_CHAR], 4), q = c->arp_i++, note;
		if (pat == 0)                                /* each tone, then two octaves up */
			note = notes[(q >> 1) % chord_n] + ((q & 1) ? 24 : 0);
		else if (pat == 1)
			note = notes[((q >> 1) + (q & 1) * 2) % n];
		else if (pat == 2) {
			if ((q & 3) == 1)
				break;                           /* the gallop's rest: x . x x */
			note = notes[(q >> 2) % n];
		} else {
			int w = (int)c->arp_dir + (rnd() < 0.5f ? -1 : 1);
			w += rnd() < 0.25f ? (rnd() < 0.5f ? -2 : 2) : 0;   /* now and then a wider step */
			w = w < 0 ? 1 : w >= n ? n - 2 : w;
			c->arp_dir = (uint8_t)w;
			note = notes[w];
		}
#ifdef GL_HOST_DESCENTS
		if (c->voice == GV_HARP) {
			harp_pluck(c, ch, note, ((step & 15) == 0 ? 0.85f : 0.6f) + 0.15f * rnd());
			break;
		}
#endif
		nvoice *v = alloc(c, 3);
		if (!sounding(v))
			make_room(v);
		nv_trigger(v, (float)note, ((step & 15) == 0 ? 0.85f : 0.6f) + 0.15f * rnd(), 1.0f, 0);
		c->glow = 0.7f;
		break;
	}
	case GV_RIBBON: {
		if (alt_m[GV_RIBBON]) {
			ribbon_step(c, ch, step, act, base);
			break;
		}
		/* a CS-80 line: long notes, swooped into, held while the hand presses (aftertouch:
		 * brighter, more vibrato), sometimes glided straight on to the next (control) */
		nvoice *v = &c->v[0];
		if ((step & 1u) || v->stage == ST_ATT || v->stage == ST_DEC)
			break;
		float p = (0.04f + 0.3f * act * act) * ((step & 3u) == 0 ? 1.5f : 0.6f);
		if (rnd() < p)
			ribbon_note(c, ch, base);
		break;
	}
	case GV_FUNK: {
		/* a funk bassist: a bar of sixteenths written afresh on each new chord and now and then
		 * between, always on the one; ghost notes, octave pops, a step up into the root */
		uint32_t s = step & 15u;
		if (s == 0u && (c->seen_chord != chord_count || rnd() < 0.35f || c->loop[0][0] < 0)) {
			c->seen_chord = chord_count;
			funk_fill(c, ch);
		}
		int k = c->loop[0][s];
		if (k < 0)
			break;
		int acc = k >= 8;
		k &= 7;
		int root = place(chord_pc[0], (float)base, base - 5, base + 6), note = root;
		if (k == 1) note = root + 12;
		else if (k == 2) note = root + deg_semis(4);
		else if (k == 3) note = root + deg_semis(6);
		else if (k == 5) note = root - (in_scale((root + 11) % 12) ? 1 : 2);
		nvoice *v = &c->v[0];
		nv_trigger(v, (float)note, k == 4 ? 0.3f : (acc || s == 0u ? 0.95f : 0.75f) + 0.1f * rnd(), 1.0f, 0);
		v->hold = k == 4 ? 0.035f : expmap(P.ch[ch][CP_LENGTH], 0.07f, 0.6f) * (k == 1 ? 0.6f : 1.0f);
		v->bend = (k == 5 || (k == 0 && rnd() < 0.15f)) ? -1.0f : 0.0f;   /* slid into */
		v->ratio = k == 4 ? 0.0f : 1.0f;                                 /* a ghost: no quack */
		c->glow = k == 4 ? 0.3f : 0.9f;
		break;
	}
	case GV_HARP: {
#ifdef GL_HOST_DESCENTS
		if (seq_harp == ch)
			goto as_seq;
#endif
		/* CHARACTER: single plucks, rolled chords, glissandi up (or down) the scale; ACTIVITY
		 * how often. While a roll or a glissando runs (control), nothing new starts */
		if (c->hq_i < c->hq_n)
			break;
		int kind = stepped(clampf(P.ch[ch][CP_CHAR] + 0.3f * (rnd() - 0.5f), 0.0f, 1.0f), 3);
		float p = kind == 0 ? ((step & 1u) ? 0.0f : 0.03f + 0.3f * act * act) :
		          kind == 1 ? ((step & 3u) ? 0.0f : 0.06f + 0.35f * act * act) :
		                      ((step & 15u) ? ((step & 1u) ? 0.0f : 0.02f + 0.15f * act * act) : 0.2f + 0.5f * act);
		if (rnd() >= p)
			break;
		if (kind == 0 || (kind == 2 && (step & 15u))) {
			harp_pluck(c, ch, pick_note(c, base - 5, base + 12, 0.6f), 0.55f + 0.35f * rnd());
			break;
		}
		int n = 0;
		if (kind == 1) {                             /* rolled: the chord from the bottom, 4 to 6 notes */
			int cnt = 4 + rndi(3);
			for (int i = 0; i < cnt; i++)
				c->hq[n++] = (int8_t)place(chord_pc[i % chord_n], (float)(base - 7 + 4 * i), base - 9 + 4 * i, base + 3 + 4 * i);
			c->hq_dt = 0.03f + 0.04f * rnd();
		} else {                                    /* a glissando: the scale over an octave and a half */
			int down = rnd() < 0.3f, from = base - 5 + rndi(5), cnt = scale_n + scale_n / 2 + 1;
			for (int m = from; n < cnt && n < 16 && m < from + 30; m++)
				if (in_scale(((m % 12) + 12) % 12))
					c->hq[n++] = (int8_t)m;
			if (down)
				for (int i = 0; i < n / 2; i++) {
					int8_t t = c->hq[i];
					c->hq[i] = c->hq[n - 1 - i];
					c->hq[n - 1 - i] = t;
				}
			c->hq_dt = 0.028f + 0.02f * rnd();
		}
		if (alt_m[GV_HARP]) {
			/* audition: each strum its own speed, slow, middling or fast; a roll easing out, a
			 * glissando slower at its ends than its middle; now and then a roll comes down */
			float r = rnd();
			float sp = r < 0.3f ? 2.6f + 1.2f * rnd() : r < 0.7f ? 1.0f + 0.4f * rnd() : 0.4f + 0.15f * rnd();
			c->hq_dt = (kind == 1 ? 0.04f : 0.035f) * sp;
			c->arp_dir = (uint8_t)(kind == 1 ? 0 : 1);
			if (kind == 1 && rnd() < 0.3f)
				for (int i = 0; i < n / 2; i++) {
					int8_t t = c->hq[i];
					c->hq[i] = c->hq[n - 1 - i];
					c->hq[n - 1 - i] = t;
				}
		}
		c->hq_n = (uint8_t)n;
		c->hq_i = 0;
		c->hq_t = 0.0f;
		c->hq_vel = 0.5f + 0.3f * rnd();
		break;
	}
	case GV_HARPSI: {
		/* Nyman's harpsichord: a figure running through the chord, written afresh on each new
		 * chord (Alberti, up and down, rising groups of three, a ground of root and octave), a bass
		 * note on the bar. ACTIVITY: quarters, eighths, sixteenths */
		int div = act < 0.3f ? 4 : act < 0.62f ? 2 : 1;
		if (c->seen_chord != chord_count && (step & 3u) == 0) {
			c->seen_chord = chord_count;
			c->arp_dir = (uint8_t)rndi(4);
			c->arp_i = 0;
		}
		float step_s = 15.0f / gl_tempo_bpm(P.g[GP_TEMPO]);
		float hold = step_s * (float)div * (0.5f + 1.5f * P.ch[ch][CP_LENGTH]);
		if ((step & 15u) == 0u)
			harpsi_pluck(c, ch, place(chord_pc[0], (float)(base - 12), base - 18, base - 6), 0.8f, hold * 2.0f);
		if (step % (uint32_t)div)
			break;
		int t[8], n = 0;
		for (int o = 0; o < 2; o++)
			for (int k = 0; k < chord_n && k < 3; k++)
				t[n++] = place(chord_pc[k], (float)(base + 12 * o + 3 * k), base - 1 + 12 * o, base + 11 + 12 * o);
		int q = c->arp_i++, note;
		switch (c->arp_dir) {
		case 0: { static const int8_t AL[4] = {0, 2, 1, 2}; note = t[AL[q & 3]]; break; }
		case 1: { int per = 2 * n - 2, r = q % per; note = t[r < n ? r : per - r]; break; }
		case 2: note = t[((q / 3) + (q % 3)) % n]; break;
		default: note = (q & 1) ? t[n / 2 + (q >> 1) % (n - n / 2)] : t[0] + ((q & 2) ? 12 : 0); break;
		}
		harpsi_pluck(c, ch, note, ((q & 3) == 0 ? 0.8f : 0.6f) + 0.15f * rnd(), hold);
		break;
	}
	case GV_ARP: {
		int div = act < 0.25f ? 8 : act < 0.5f ? 4 : act < 0.65f ? 3 : act < 0.8f ? 2 : 1;
		if (step % (uint32_t)div)
			break;
		int pat = stepped(P.ch[ch][CP_CHAR], 7), note;
		float vel = 0.5f + 0.3f * rnd();
		if (pat >= 4) {
			/* a sequencer loop of 16, 7 or 5 steps on the chord's root, fifth, seventh and
			 * octave, as the Berlin school's: against the bar, the shorter ones turn over
			 * across it. The loop's first step is accented. */
			static const int8_t L16[16] = {0, 7, 4, 7, 6, 7, 4, 2, 0, 7, 4, 7, 9, 7, 4, 6};
			static const int8_t L7[7] = {0, 4, 7, 6, 4, 9, 7};
			static const int8_t L5[5] = {0, 4, 6, 7, 4};
			const int8_t *L = pat == 4 ? L16 : pat == 5 ? L7 : L5;
			int len = pat == 4 ? 16 : pat == 5 ? 7 : 5, q = c->arp_i % len;
			int root = place(chord_pc[0], (float)base, base - 6, base + 5);
			note = root + deg_semis(L[q]);
			vel = (q == 0 ? 0.8f : 0.5f) + 0.2f * rnd();
		} else {
			/* the chord over two octaves, walked by the CHARACTER pattern */
			int notes[8], n = 0;
			for (int o = 0; o < 2; o++)
				for (int k = 0; k < chord_n; k++)
					notes[n++] = place(chord_pc[k], (float)(base + 12 * o + 2 * k), base + 12 * o - 1, base + 12 * o + 11);
			int i;
			if (pat == 0)
				i = c->arp_i % n;
			else if (pat == 1) {
				int per = 2 * n - 2, q = c->arp_i % per;
				i = q < n ? q : per - q;
			} else if (pat == 2)
				i = rndi(n);
			else
				i = (c->arp_i & 1) ? (c->arp_i / 2) % n : 0;
			note = notes[i];
		}
		c->arp_i++;
		nvoice *v = alloc(c, 3);
		if (!sounding(v))
			make_room(v);
		nv_trigger(v, (float)note, vel, 3.5f, c->arp_i);
		c->glow = 0.7f;
		break;
	}
	default:
		break;
	}
}

/* ---- per sub-block: envelopes, indices, pitches ---- */
static void chan_control(chan *c, int ch, float dt)
{
	float tone = eff_tone(ch), len = P.ch[ch][CP_LENGTH];
	if (arp_live(ch))
		len *= 0.12f;                          /* arp mode: the shortest decay and sustain */
	float sdt = dt * speed;                   /* time runs slower while slowing */
	int base = reg_base(c, ch);
	if (c->bp_on)                              /* bells waiting for their moment */
		for (int k = 0; k < 4; k++)
			if (c->bp_on & (1u << k)) {
				c->bp_t[k] -= sdt;
				if (c->bp_t[k] <= 0.0f) {
					/* the quietest of the four voices takes it. Still ringing, it fades first
					 * (-60 dB in 12 ms, for up to 20 ms): retriggered as it rang, a bell jumped to
					 * the new note and lost its brightness in one sample, a skip (Night Bus's busy
					 * bells did it 30 times a minute) */
					int q = 0;
					for (int i = 0; i < 4; i++) {
						if (!sounding(&c->v[i])) {
							q = i;
							break;
						}
						if (c->v[i].amp < c->v[q].amp)
							q = i;
					}
					nvoice *v = &c->v[q];
					if (sounding(v) && v->amp > 0.02f && c->bp_t[k] > -0.02f) {
						c->bp_fade |= (uint8_t)(1u << q);
						continue;
					}
					c->bp_on &= (uint8_t)~(1u << k);
					c->bp_fade &= (uint8_t)~(1u << q);
					if (!sounding(v))
						make_room(v);
					nv_trigger(v, c->bp_note[k], c->bp_vel[k], c->bp_ratio[k], k);
					c->glow = 1.0f;
				}
			}
	if ((arp_live(ch) || midi_live(ch)) && arp_held(c->voice)) {   /* arp / MIDI: pads, strings... as notes */
		arp_held_control(c, ch, dt, tone, len);
		c->glow *= dcoef(0.4f, dt);
		return;
	}
	switch (c->voice) {
	case GV_PULSE:
		if (c->pend) {
			c->pend_t -= sdt;
			if (c->pend_t <= 0.0f) {
				pulse_fire(c, ch, c->pend);
				c->pend = 0;
			}
		}
		c->glow *= 0.95f;
		break;
	case GV_STRINGS: {
		if (STR_ALT) {
			strings_control(c, ch, sdt, tone, len);
			if (playing)
				lead_prepare(c, HOME[c->voice] + 12 * (stepped(P.ch[ch][CP_REGISTER], 5) - 2));   /* the next voicing, while it's quiet (no dice: an octave leap on the beat chooses then) */
			break;
		}
		/* Juno strings as chords, never held drones: each struck chord rises in 20 ms, falls in
		 * 50 ms to 60 %, holds a moment (LENGTH: 0.1 to 0.8 s), then rings away slowly
		 * (LENGTH: 1.5 to 5 s). One saw a side, the Juno's chorus swaying them. */
		const float chr = P.ch[ch][CP_CHAR];
		const float gate = 0.1f + 0.7f * len, rel = 1.5f + 3.5f * len;
		c->lfo1 += ctl_inc(0.5f + 0.35f * chr, speed);
		float depth = (0.0012f + 0.0026f * chr) * sin_u(c->lfo1);
		for (int i = 0; i < 3; i++) {
			nvoice *v = &c->v[i];
			float e;
			if (v->hold > 0.0f && c->cyc[i] + sdt >= 0.0f) {   /* a rolled note's turn */
				v->note = v->hold;
				v->hold = 0.0f;
				v->menv = v->stage == ST_IDLE ? 0.0f : v->env;
				v->stage = ST_ATT;
				c->cyc[i] = -sdt;
			}
			if (v->stage == ST_IDLE) {
				e = 0.0f;
				if (v->hold > 0.0f)
					c->cyc[i] += sdt;                    /* still waiting its turn */
			} else {
				float t = (c->cyc[i] += sdt);
				if (t < 0.0f || v->stage == ST_REL)
					t = gate + 1.0f;                     /* waiting, or ringing away */
				if (t < 0.02f)                           /* from where it was: a re-strike never dips */
					e = v->menv + (1.0f - v->menv) * t / 0.02f;
				else if (t < 0.07f)
					e = 1.0f - 0.4f * (t - 0.02f) / 0.05f;
				else if (t < gate)
					e = 0.6f;
				else {
					v->env *= dcoef(rel, sdt);                 /* the long release */
					e = v->env;
					if (e < 0.0005f) {
						v->stage = ST_IDLE;
						e = 0.0f;
					}
				}
				if (t < gate)
					v->env = e;
			}
			float hz0 = mtof(v->note) * speed * pbend;
			(void)depth;                                /* the chorus does the moving now */
			v->ic = hz_inc(hz0);
			/* a 24 dB low-pass (the Juno's), opening a little on the strike: no fizz above it */
			float fc = (350.0f + 2600.0f * tone * tone * (0.55f + 0.45f * e)) * fexp2((v->note - 60.0f) * (1.0f / 24.0f));
			fc = clampf(fc, 1.5f * hz0, 5000.0f);
			v->fk = clampf(1.0f - fexp2(-fc * (9.0647f / VSR)), 0.01f, 0.8f);
			v->fq = 0.25f;
			v->idx = v->iinc = 0.0f;
			float a = e * v->vel * 0.9f;
			v->ainc = (a - v->amp) * ctl_inv;
			if (a <= 0.0f && v->amp < 0.0002f)
				v->amp = v->ainc = 0.0f;
		}
		break;
	}
	case GV_PAD:
	case GV_SUPER:
	case GV_SWELL: {
		/* the swell is a pad that breathes like brass: a slow rise, a hold, a long fall, its
		 * brightness following its loudness, vibrato arriving late */
		const int an = c->voice == GV_SUPER;                              /* super: swell-shaped */
		const int sw = c->voice == GV_SWELL || an;
		const float chr = P.ch[ch][CP_CHAR];
		int nv = 2 + stepped(P.ch[ch][CP_ACTIVITY], 2);   /* 2 or 3 voices breathing */
		float cycle = sw ? 6.0f + 24.0f * len : 4.0f + 26.0f * len;
		if (an)
			c->lfo1 += ctl_inc(0.37f, speed);
		float ratio = sw ? 1.0f : (chr < 0.5f ? 1.0f : 2.0f);
		float detune = sw ? 0.0f : 0.12f * chr;
		float spread = fexp2((4.0f + 14.0f * chr) * (1.0f / 1200.0f));   /* swell's second carrier */
		for (int i = 0; i < NV; i++) {
			nvoice *v = &c->v[i];
			{	/* (frozen: the breaths under way finish; no new one starts) */
				if (v->stage == ST_IDLE) {
					c->gap[i] -= sdt;
					if (c->gap[i] <= 0.0f && playing && !frozen && i < nv &&
					    budget_used() + weight(c->voice) > fm_cap) {
						c->gap[i] = 0.5f;                /* no room: breathe a little later */
					} else if (c->gap[i] <= 0.0f && playing && !frozen && i < nv) {
						/* breathe in on this voice's tone of the chord */
						int pc = chord_pc[i % chord_n];
						float from = v->note > 0.0f ? v->note : (float)(base + 3 * i);
						v->note = ivl_note(ch, (float)place(pc, from, base - 2, base + 14));
						v->stage = ST_DEC;
						c->cyc[i] = 0.0f;
						v->vel = 0.5f + 0.2f * rnd();
						v->ratio = ratio;
						c->glow = 0.6f;
						/* (shaped: each breath its own beat, as fast as written or slower, to a third) */
						sw_k[ch][i] = ESH_LIVE && c->voice == GV_SWELL ? 0.33f + 0.67f * esh_rnd() : 0.0f;
					}
				} else {
					c->cyc[i] += sdt / (cycle * PAD_FACTOR[i]);
					if (c->cyc[i] >= 1.0f) {
						v->stage = ST_IDLE;
						c->cyc[i] = 0.0f;
						c->gap[i] = rnd() * (1.2f - P.ch[ch][CP_ACTIVITY]) * cycle * 0.5f;
					}
				}
			}
			float x = c->cyc[i], e, idx, vib = 1.0f;
			if (v->stage == ST_IDLE)
				e = 0.0f;
			else if (!sw) {
				float s = sin_u((uint32_t)(x * 2147483648.0f));
				e = s * s;
			} else if (x < 0.45f) {
				float u = x * (1.0f / 0.45f);
				e = u * u;
			} else if (x < 0.7f)
				e = 1.0f;
			else
				e = 0.5f + 0.5f * sin_u((uint32_t)((0.25f + (x - 0.7f) * (0.5f / 0.3f)) * 4294967296.0f));
			v->env = e;
			if (sw) {
				idx = (0.15f + 2.2f * tone) * e * (0.4f + 0.6f * e);
				float vd = clampf((x - 0.3f) * 3.0f, 0.0f, 1.0f) * (0.002f + 0.005f * chr);
				vib = 1.0f + vd * sin_u(lfo_vib + (uint32_t)i * 0x40000000u);
			} else
				idx = tone * 1.3f * (0.5f + 0.5f * e);
			if (an) {
				/* strings: two saws a little apart, a slow chorus between them (Solina); super:
				 * five saws spread wider. CHARACTER is the spread; the filter opens with TONE and
				 * the swell */
				float hz0 = mtof(v->note) * speed * pbend * vib;
				int sup = c->voice == GV_SUPER;
				float d1, d2;
				if (sup) {
					float cents = 6.0f + 40.0f * chr;
					float ch1 = 1.0f + 0.25f * sin_u(c->lfo1 + (uint32_t)i * 0x55555555u);
					d1 = fexp2(cents * ch1 * (1.0f / 1200.0f));
					d2 = fexp2(cents * 2.1f * (1.0f / 1200.0f));
				} else {
					/* the Juno's chorus: one saw per side, their pitch swaying opposite ways
					 * (CHARACTER from chorus I, slow and gentle, toward II, faster and deeper) */
					float depth = (0.0016f + 0.0034f * chr) * sin_u(c->lfo1);
					d1 = 1.0f + depth;
					d2 = 1.0f;
				}
				v->ic = hz_inc(hz0 * d1);
				v->ic2 = hz_inc(hz0 / d1);
				(void)d2;
				if (sup) {
					v->im = hz_inc(hz0);
					v->ic3 = hz_inc(hz0 * d2);
					v->ic4 = hz_inc(hz0 / d2);
				}
				/* half keyboard tracking (a Juno's KYBD): high notes keep their brightness */
				/* a quarter keyboard tracking and a ceiling, so its top is bright, not shrill */
				float fc = (250.0f + 6500.0f * tone * tone * (0.35f + 0.65f * e)) * fexp2((v->note - 60.0f) * (1.0f / 48.0f));
				fc = fc > 5200.0f ? 5200.0f : fc;
				v->fk = clampf(fc * (6.2832f / VSR), 0.02f, 0.9f);
				v->idx = v->iinc = 0.0f;
				/* level with the pad, a little less up high; super 4 dB under it: it overbears a mix */
				float a = e * v->vel * (sup ? 0.366f : 0.58f) * clampf(1.0f - (v->note - 72.0f) * 0.025f, 0.6f, 1.0f);
				v->ainc = (a - v->amp) * ctl_inv;
				if (a <= 0.0f && v->amp < 0.0002f)
					v->amp = v->ainc = 0.0f;
				continue;
			}
			ramp(v, e * v->vel * (sw ? 0.7f : 1.0f), clampf(idx, 0.0f, 3.0f) * IDX_SCALE);
			float hz = mtof(v->note + detune * (float)(i - 1)) * speed * pbend * vib;
			v->ic = hz_inc(hz);
			v->im = hz_inc(hz * ratio);
			v->ic2 = hz_inc(hz * (sw_k[ch][i] > 0.0f ? fexp2((4.0f + 14.0f * chr) * sw_k[ch][i] * (1.0f / 1200.0f)) : spread));
		}
		break;
	}
	case GV_BELLS:
		for (int k = 0; k < 4; k++) {
			nvoice *v = &c->v[k];
			/* as AMB-1's: a soft strike when dark (~50 ms, a slowed piano), sharp when bright
			 * (4 ms); low bells ring longer; the brightness fades on its own, longer when bright */
			float att = 0.004f + 0.046f * clampf(1.0f - 2.0f * tone, 0.0f, 1.0f);
			float ring = clampf(1.0f + (60.0f - v->note) * 0.015f, 0.5f, 1.6f);
			/* its macro, in the upper half of its glide, mutes the bell: a hand on it, a felt
			 * mallet: shorter, darker, a softer strike */
			float mu = mac_depth[ch] * clampf(mac_u[ch][1], 0.0f, 1.0f) *
			           clampf(0.15f + (v->note - 66.0f) * (1.0f / 18.0f), 0.15f, 1.0f);   /* mostly the high bells */
			nv_perc(v, att + 0.02f * mu, expmap(len, 1.0f, 10.0f) * ring * (1.0f - 0.8f * mu) / speed,
			        (0.35f + 1.5f * tone) * (1.0f - 0.6f * mu) / speed, (0.3f + 2.0f * tone) * (1.0f - 0.65f * mu), dt);
			if (c->bp_fade & (1u << k))
				v->env *= dcoef(0.012f, dt);         /* making way for the next bell */
			nv_pitch(v, v->note);
		}
		break;
	case GV_GLOW:
	case GV_SEQ: {
		/* glow: a soft sine-and-triangle tone (CHARACTER: how much triangle), through a gentle
		 * low-pass (TONE), a slow swell in, LENGTH long; seq: a snappy saw, its resonant filter
		 * opening on each note and closing over LENGTH, TONE the cutoff */
		const int sq = c->voice == GV_SEQ;
		float dec = sq ? expmap(len, 0.12f, 1.6f) : expmap(len, 0.8f, 8.0f);
		float mdec = sq ? expmap(len, 0.04f, 0.7f) : 1.0f;
#ifdef GL_HOST_DESCENTS
		const float kd = gl_lean ? dcoef(dec / speed, dt) : 0.0f, km = gl_lean ? dcoef(mdec / speed, dt) : 0.0f;
#endif
		for (int i = 0; i < 3; i++) {
			nvoice *v = &c->v[i];
			if (v->stage == ST_IDLE && v->amp == 0.0f) {
				v->ainc = v->iinc = 0.0f;
				continue;
			}
#ifdef GL_HOST_DESCENTS
			if (gl_lean) {                          /* (nv_perc's sums, the two decays once for all three voices) */
				if (v->stage == ST_ATT) {
					v->env += dt / (sq ? 0.002f : alt_m[GV_GLOW] ? 0.07f : 0.03f);
					if (v->env >= 1.0f) {
						v->env = 1.0f;
						v->stage = ST_DEC;
					}
				} else if (v->stage == ST_DEC && (v->env *= kd) < 0.0005f) {
					v->env = 0.0f;
					v->stage = ST_IDLE;
				}
				v->menv *= km;
				const float a = v->env * v->vel;
				if (a <= 0.0f && v->amp < 0.0002f && v->amp > -0.0002f)
					v->amp = v->ainc = 0.0f;
				else
					v->ainc = (a - v->amp) * ctl_inv;
			} else
#endif
			nv_perc(v, sq ? 0.002f : alt_m[GV_GLOW] ? 0.07f : 0.03f, dec / speed, mdec / speed, 1.0f, dt);
			float vib = sq ? 1.0f : 1.0f + 0.0025f * sin_u(lfo_vib + (uint32_t)i * 0x30000000u);
			v->ic = hz_inc(mtof(v->note) * speed * pbend * vib);
			v->idx = v->iinc = 0.0f;
			if (sq) {
				/* a polysynth's arp rather than a 303: the filter mostly open, a gentle snap,
				 * little resonance */
				float fc = (600.0f + 3400.0f * tone * tone + 1400.0f * v->menv * tone) * fexp2((v->note - 55.0f) * (1.0f / 24.0f));
				v->fk = clampf(2.0f * sin_u((uint32_t)(clampf(fc / VSR, 0.0f, 0.16f) * 2147483648.0f)), 0.01f, 0.9f);
				v->fq = 1.1f;                          /* resonance: a touch */
			} else {
				/* mostly triangle (CHARACTER: from half to all), a darker filter that closes a little
				 * as notes climb past C5, and a little quieter up there: soft, never shrill */
#ifdef GL_HOST_DESCENTS
				if (gl_lean && v->stage != ST_ATT && ((ctl_count + (uint32_t)i) & 7u))
					continue;                       /* (what follows moves with the knobs alone: an eighth of the time is enough) */
#endif
				if (alt_m[GV_GLOW]) {
					/* audition. 1 clean: the triangle's third and fifth, gone by 3 kHz; 2 warm: the
					 * second and third (an ocarina's roundness); 3 dark: a triangle through a fixed
					 * low-pass near 1 kHz that high notes fall into. All quieter as they climb */
					const int gm = alt_m[GV_GLOW];
					float f0 = mtof(v->note), chr = P.ch[ch][CP_CHAR];
					float mm = (0.5f + 0.5f * chr) * (0.7f + 0.6f * tone), w2 = 0.0f, w3, w5 = 0.0f, g;
					float up = clampf(v->note - 64.0f, 0.0f, 36.0f);
					if (gm == 1) {
						w3 = mm * (1.3f / 9.0f) * clampf((3000.0f - 3.0f * f0) * (1.0f / 1500.0f), 0.0f, 1.0f);
						w5 = mm * (1.3f / 25.0f) * clampf((3000.0f - 5.0f * f0) * (1.0f / 1500.0f), 0.0f, 1.0f);
						g = fexp2(-up * (0.5f / 6.0206f));
					} else if (gm == 2) {
						/* warm: the octave above (an even harmonic: round, not piercing) kept up to
						 * 4 kHz, a little third. Its macro, while its glide is in the upper half, blends
						 * up to 30 % of the breathy one in: the breath, and less of the octave */
						float b = 0.3f * mac_depth[ch] * clampf(mac_u[ch][1], 0.0f, 1.0f);
						/* and from C3 up its overtones fade away, gone by G3: up there it is the note
						 * alone, nothing to be shrill with */
						/* from C3 up, nothing above 800 Hz: each overtone fades out between 600 and 800 */
						const int cut = v->note >= 48.0f;
						const float k2 = cut ? clampf((800.0f - 2.0f * f0) * (1.0f / 200.0f), 0.0f, 1.0f) : 1.0f;
						const float k3 = cut ? clampf((800.0f - 3.0f * f0) * (1.0f / 200.0f), 0.0f, 1.0f) : 1.0f;
						w2 = k2 * (1.0f - b) * mm * 0.3f * clampf((4000.0f - 2.0f * f0) * (1.0f / 1500.0f), 0.0f, 1.0f);
						w3 = k3 * ((1.0f - b) * mm * 0.06f * clampf((3000.0f - 3.0f * f0) * (1.0f / 1500.0f), 0.0f, 1.0f) +
						     b * mm * (0.6f / 9.0f) * clampf((2500.0f - 3.0f * f0) * (1.0f / 1200.0f), 0.0f, 1.0f));
						v->bend = b * (0.02f + 0.04f * chr + 0.08f * v->menv) * (0.6f + 0.6f * tone);
						v->ratio = clampf(2.0f * sin_u((uint32_t)(clampf(f0 / VSR, 0.0f, 0.2f) * 2147483648.0f)), 0.01f, 1.2f);
						g = fexp2(-clampf(v->note - 52.0f, 0.0f, 36.0f) * (0.5f / 6.0206f));
					} else {
						/* breathy: a sine with breath around it (noise through a narrow band at the
						 * note, more on the attack), as a flute or ocarina stays sweet up high */
						w3 = mm * (0.6f / 9.0f) * clampf((2500.0f - 3.0f * f0) * (1.0f / 1200.0f), 0.0f, 1.0f);
						v->bend = (0.02f + 0.04f * chr + 0.08f * v->menv) * (0.6f + 0.6f * tone);   /* the breath's level */
						v->ratio = clampf(2.0f * sin_u((uint32_t)(clampf(f0 / VSR, 0.0f, 0.2f) * 2147483648.0f)), 0.01f, 1.2f);
						g = fexp2(-up * (0.5f / 6.0206f));
					}
					v->idx2 = w2;
					v->fq = w3;
					v->fk = w5;
					v->hold = g;
					continue;
				}
				/* a triangle's third and fifth (1/9, 1/25; CHARACTER and TONE from half to a little
				 * past them), each faded out as it climbs past 2.5 kHz and gone by 4 kHz, where the
				 * ear is keenest. And quieter as it climbs past E4, about 0.4 dB a semitone (the
				 * equal-loudness curves): a high note no longer stands out of the mix */
				float f0 = mtof(v->note), chr = P.ch[ch][CP_CHAR];
				float m = (0.5f + 0.5f * chr) * (0.7f + 0.6f * tone);
				float h3 = clampf((4000.0f - 3.0f * f0) * (1.0f / 1500.0f), 0.0f, 1.0f);
				float h5 = clampf((4000.0f - 5.0f * f0) * (1.0f / 1500.0f), 0.0f, 1.0f);
				v->fq = m * h3 * (1.0f / 9.0f) * 1.3f;
				v->fk = m * h5 * (1.0f / 25.0f) * 1.3f;
				v->hold = fexp2(-clampf(v->note - 64.0f, 0.0f, 36.0f) * (0.4f / 6.0206f));
			}
		}
		break;
	}
	case GV_RIBBON: {
		if (alt_m[GV_RIBBON]) {
			ribbon_control(c, ch, sdt, tone, len);
			break;
		}
		/* a muted brass (after the CS-80's soft brass): two saws a few cents apart through a
		 * 24 dB low-pass that sits low, about two to three harmonics up, and opens only a little
		 * as each note blows in, settling back as it holds (the brass "blat", kept gentle).
		 * CHARACTER lifts the mute: from nearly closed toward a brighter horn. Legato notes slide
		 * in a few hundredths of a second; a faint vibrato arrives late in long notes */
		nvoice *v = &c->v[0];
		const float chr = P.ch[ch][CP_CHAR];
		if (c->target_note < 0.0f) {
			v->ainc = 0.0f;
			break;
		}
		c->glide_note += (c->target_note - c->glide_note) * (1.0f - dcoef(0.12f, sdt));
		if (v->stage == ST_ATT) {
			v->env += sdt / (0.07f + 0.15f * len);
			if (v->env >= 1.0f) {
				v->env = 1.0f;
				v->stage = ST_DEC;
			}
		} else if (v->stage == ST_DEC) {
			v->hold -= sdt;
			if (v->hold <= 0.0f) {
				if (playing && rnd() < 0.25f + 0.3f * eff_activity(ch))
					ribbon_note(c, ch, base);          /* on to the next, legato */
				else
					v->stage = ST_REL;
			}
		} else if (v->stage == ST_REL || (!playing && v->stage != ST_IDLE)) {
			v->stage = ST_REL;
			v->env *= dcoef(0.35f + 1.2f * len, sdt);
			if (v->env < 0.0005f) {
				v->env = 0.0f;
				v->stage = ST_IDLE;
			}
		}
		v->t += sdt;
		/* the filter's own envelope: up quickly with the breath, back to 60 % over 0.4 s */
		float fe = v->stage == ST_REL ? v->env : v->t < 0.08f ? v->t * (1.0f / 0.08f) :
		           0.6f + 0.4f * fexp2(-(v->t - 0.08f) * 3.6f);
		float late = clampf((v->t - 0.8f) * (1.0f / 1.5f), 0.0f, 1.0f);
		c->lfo1 += ctl_inc(4.8f, speed);
		float vib = 1.0f + 0.0018f * late * (v->stage == ST_REL ? 0.0f : 1.0f) * sin_u(c->lfo1);
		float hz = mtof(c->glide_note) * speed * pbend * vib;
		v->ic = hz_inc(hz * 1.0017f);
		v->ic2 = hz_inc(hz * (1.0f / 1.0017f));
		/* cutoff in harmonics of the note (tracking a little under 1:1), capped low */
		float harm = (1.3f + 1.2f * chr) + (0.8f + 1.6f * chr + 1.2f * tone) * fe;
		float fc = hz * harm * fexp2(-(c->glide_note - 60.0f) * (1.0f / 72.0f));
		float cap = 1400.0f + 1800.0f * chr;
		cap = cap < 1.6f * hz ? 1.6f * hz : cap;           /* never below the note itself */
		fc = clampf(fc, 1.2f * hz, cap);
		v->fk = clampf(1.0f - fexp2(-fc * (9.0647f / VSR)), 0.005f, 0.8f);   /* 1 - e^(-2 pi fc / sr) */
		v->fq = 0.35f;                             /* a little resonance: a horn's body */
		float a = v->env * v->vel * 0.8f;
		v->ainc = (a - v->amp) * ctl_inv;
		if (v->stage == ST_IDLE && v->amp < 0.0002f)
			v->amp = v->ainc = 0.0f;
		break;
	}
	case GV_FUNK: {
		/* fingers to slap (CHARACTER): the envelope filter's quack, its resonance and sweep grow;
		 * TONE the filter's floor; each note held its length, then let go quickly */
		nvoice *v = &c->v[0];
		const float slap = P.ch[ch][CP_CHAR];
		if (v->stage == ST_IDLE && v->amp == 0.0f) {
			v->ainc = 0.0f;
			break;
		}
		if (v->stage == ST_ATT) {
			v->env += sdt / 0.003f;
			if (v->env >= 1.0f) {
				v->env = 1.0f;
				v->stage = ST_DEC;
			}
		} else if (v->stage == ST_DEC) {
			v->env += (0.7f - v->env) * (1.0f - dcoef(0.4f, sdt));
			v->hold -= sdt;
			if (v->hold <= 0.0f)
				v->stage = ST_REL;
		} else {
			v->env *= dcoef(0.12f, sdt);
			if (v->env < 0.0005f) {
				v->env = 0.0f;
				v->stage = ST_IDLE;
			}
		}
		v->menv *= dcoef(0.12f + 0.35f * (1.0f - slap), sdt);
		v->bend *= dcoef(0.12f, sdt);
		float hz = mtof(v->note + v->bend) * speed * pbend;
		v->ic = hz_inc(hz);
		float q = v->menv * v->vel * v->ratio;
		float fc = (120.0f + 700.0f * tone * tone + q * (250.0f + 3200.0f * slap)) * fexp2((v->note - 40.0f) * (1.0f / 24.0f));
		fc = clampf(fc, 1.2f * hz, 5000.0f);
		v->fk = 2.0f * sin_u((uint32_t)(clampf(fc / VSR, 0.0f, 0.16f) * 2147483648.0f));
		v->fq = 1.3f - 0.85f * slap;
		v->idx = v->iinc = 0.0f;
		float a = v->env * v->vel * 0.9f;
		v->ainc = (a - v->amp) * ctl_inv;
		if (v->stage == ST_IDLE && v->amp < 0.0002f)
			v->amp = v->ainc = 0.0f;
		break;
	}
	case GV_HARP:
		/* a roll or glissando under way: its next notes as their time comes */
		if (c->hq_i < c->hq_n) {
			c->hq_t -= sdt;
			while (c->hq_t <= 0.0f && c->hq_i < c->hq_n) {
				int last = c->hq_i + 1 == c->hq_n;
				harp_pluck(c, ch, c->hq[c->hq_i++], c->hq_vel * (last ? 1.0f : 0.75f + 0.2f * rnd()));
				float f = 1.0f;
				if (alt_m[GV_HARP]) {
					float x = c->hq_n > 1 ? (float)c->hq_i / (float)(c->hq_n - 1) : 0.0f;
					f = c->arp_dir ? 1.0f + 0.55f * sin_u((uint32_t)(x * 4294967296.0f) + 0x40000000u) : 1.0f + 0.25f * x;
				}
				c->hq_t += c->hq_dt * f;
			}
		}
		if (alt_m[GV_HARP] == 3)                     /* FM harp: the plucks as note voices */
			for (int i = 0; i < 4; i++) {
				nvoice *v = &c->v[i];
				if (v->stage == ST_IDLE && v->amp == 0.0f) {
					v->ainc = v->iinc = 0.0f;
					continue;
				}
				nv_perc(v, 0.002f, v->hold / speed, 0.16f / speed, 0.5f + 2.0f * tone, dt);
				nv_pitch(v, v->note);
			}
		break;
	case GV_HARPSI:
		/* the dampers falling on notes whose time is up */
		for (int k = 0; k < KS_N; k++)
			if (c->ks_len[k] && c->ks_hold[k] > 0.0f) {
				c->ks_hold[k] -= sdt;
				if (c->ks_hold[k] <= 0.0f) {
					c->ks_hold[k] = 0.0f;
					c->ks_g[k] = fexp2(-9.9658f * (float)c->ks_len[k] / (VSR * 0.15f));
					c->ks_kd[k] = fexp2(-9.9658f * (float)GL_SUB / (GL_SR * 0.15f));
				}
			}
		break;
	case GV_PIANO:
	case GV_MARIMBA:
	case GV_ARP: {
		if (gg_x && c->voice == GV_PIANO)
			gg_piano_control(c, ch, sdt);         /* (the girl groups' triplets, waiting their moment) */
		float dec, mdec, imax;
		if (c->voice == GV_PIANO) {
			dec = expmap(len, 0.8f, 8.0f);
			mdec = 0.35f;
			imax = 0.4f + 2.4f * tone;
		} else if (c->voice == GV_MARIMBA) {
			dec = expmap(len, 0.2f, 2.5f);
			mdec = 0.08f;
			imax = 0.3f + 2.2f * tone;
		} else {
			dec = expmap(len, 0.3f, 4.0f);
			mdec = 0.15f;
			imax = 0.2f + 1.8f * tone;
		}
		for (int i = 0; i < 3; i++) {
			nvoice *v = &c->v[i];
			if (v->stage == ST_IDLE && v->amp == 0.0f) {
				v->ainc = v->iinc = 0.0f;
				continue;
			}
			nv_perc(v, c->voice == GV_PIANO ? 0.002f : 0.001f, dec / speed, mdec / speed, imax, dt);
			nv_pitch(v, v->note);
		}
		break;
	}
	case GV_FLUTE:
		for (int i = 0; i < 3; i++) {
			nvoice *v = &c->v[i];
			float att = 0.4f + 1.2f * len;
			if (v->stage == ST_ATT) {
				v->env += sdt / att;
				if (v->env >= 1.0f) {
					v->env = 1.0f;
					v->stage = ST_DEC;
				}
			} else if (v->stage == ST_DEC) {
				v->hold -= sdt;
				if (v->hold <= 0.0f)
					v->stage = ST_REL;
			} else if (v->stage == ST_REL) {
				v->env *= dcoef(0.6f + 2.0f * len, sdt);
				if (v->env < 0.0005f) {
					v->env = 0.0f;
					v->stage = ST_IDLE;
				}
			}
			/* breath: the attack is breathier (less feedback) and brightens as it opens */
			float a = v->env * v->vel;
			float fbk = (0.1f + 1.1f * tone) * (0.4f + 0.6f * v->env);
			/* self-feedback is as rich as a saw: high notes get less, or it folds back */
			float top = (IDX_TOP / (mtof(v->note) * speed * pbend) - 1.0f) * 0.25f;
			fbk = fbk < top ? fbk : (top > 0.0f ? top : 0.0f);
			ramp(v, a, fbk * IDX_SCALE);
			float vib = 1.0f + (0.0015f + 0.006f * P.ch[ch][CP_CHAR]) * sin_u(lfo_vib + (uint32_t)i * 1000000000u);
			v->ic = hz_inc(mtof(v->note) * speed * pbend * vib);
		}
		break;
	case GV_BASS: {
		nvoice *v = &c->v[0];
		float fvib = 1.0f;
		if (ph_d && prog_x) {
			/* city pop D, the fretless: a slide only where the line asks (hq_t its time), a note let go
			 * when its length is up, and on a held one a vibrato swelling in after 0.35 s */
			if (c->target_note >= 0.0f)
				c->glide_note = c->hq_t > 0.0f ? c->glide_note + (c->target_note - c->glide_note) * (1.0f - dcoef(c->hq_t, sdt)) : c->target_note;
			v->t += sdt;
			if (v->hold > 0.0f) {
				v->hold -= sdt;
				if (v->hold <= 0.0f)
					v->hold = -1.0f;
				if (!cp2_on || cp2_fretless)
					fvib = 1.0f + (cp2_c ? 0.003f : 0.007f) * clampf((v->t - 0.35f) * 1.6f, 0.0f, 1.0f) * sin_u(lfo_vib);
			} else if (v->hold < 0.0f && v->stage == ST_DEC)
				v->env *= dcoef(0.09f, sdt);
		} else if (c->target_note >= 0.0f) {
			float g = 0.02f + 1.5f * P.ch[ch][CP_CHAR];          /* glide time */
			c->glide_note += (c->target_note - c->glide_note) * (1.0f - dcoef(g * 0.3f, sdt));
		}
		float dec = expmap(len, 1.5f, 30.0f);
		if (v->stage == ST_ATT) {
			v->env += sdt / 0.03f;
			if (v->env >= 1.0f) {
				v->env = 1.0f;
				v->stage = ST_DEC;
			}
		} else if (v->stage == ST_DEC) {
			v->env *= dcoef(playing && !frozen ? dec : 2.0f, sdt);
			if (v->env < 0.0005f) {
				v->env = 0.0f;
				v->stage = ST_IDLE;
			}
		}
		float a = v->env * v->vel;
		/* TONE: the sub-octave fades out and a little self-modulation (grit) comes in */
		ramp(v, a, (0.05f + 0.6f * tone) * IDX_SCALE);
		v->ratio = 1.0f - tone;                                /* sub mix */
		float hz = mtof(c->glide_note < 0.0f ? (float)base : c->glide_note) * speed * pbend * fvib;
		v->ic = hz_inc(hz);
		v->im = hz_inc(hz * 0.5f);
		break;
	}
	case GV_DRONE: {
		/* root and its interval, gliding to each new chord */
		static const float IVL[4] = {7.0f, 5.0f, 12.0f, 14.0f};
		if (c->seen_chord != chord_count || c->last_note != base) {
			c->seen_chord = chord_count;
			c->last_note = base;
			c->target_note = ivl_note(ch, (float)place(chord_pc[0], c->glide_note < 0.0f ? (float)base : c->glide_note, base - 5, base + 6));
		}
		if (c->glide_note < 0.0f)
			c->glide_note = c->target_note;
		c->glide_note += (c->target_note - c->glide_note) * (1.0f - dcoef(3.0f, sdt));
		float want = playing ? 1.0f : 0.0f;
		if (!frozen)
			c->swell += (want - c->swell) * (1.0f - dcoef(6.0f, sdt));
		float period = expmap(1.0f - P.ch[ch][CP_ACTIVITY], 12.0f, 80.0f);
		c->lfo1 += ctl_inc(1.0f / period, speed);
		c->lfo2 += ctl_inc(0.61f / period, speed);
		float breath = 1.0f - len * 0.6f * (0.5f - 0.5f * sin_u(c->lfo2));
		for (int k = 0; k < 2; k++) {
			nvoice *v = &c->v[k];
			float lfo = 0.5f - 0.5f * sin_u(c->lfo1 + (k ? 0x5EB851EBu : 0u));
			float idx = (0.2f + 2.3f * tone * lfo) * (k ? 0.75f : 1.0f);
			float a = c->swell * breath * (k ? 0.3f : 0.45f);
			ramp(v, a, clampf(idx, 0.0f, 3.0f) * IDX_SCALE);
			v->ratio = 2.0f + (k ? 0.0f : 0.003f);
			v->side = (uint8_t)k;
			nv_pitch(v, c->glide_note - 12.0f + (k ? IVL[stepped(P.ch[ch][CP_CHAR], 4)] : 0.0f));
			v->stage = c->swell > 0.0005f ? ST_DEC : ST_IDLE;
		}
		break;
	}
	case GV_EP:
		for (int i = 0; i < 3; i++) {
			nvoice *v = &c->v[i];
			if (v->stage == ST_IDLE && v->amp == 0.0f) {
				v->ainc = v->iinc = v->iinc2 = 0.0f;
				continue;
			}
			/* TONE: dull to bright, and harder notes are brighter, as on the DX7 */
			nv_perc(v, 0.002f, expmap(len, 1.0f, 10.0f) / speed, 0.6f / speed,
			        (0.3f + 2.2f * tone) * (0.5f + 0.6f * v->vel), dt);
			v->menv2 *= dcoef(0.09f / speed, dt);
			float i2 = idx_cap(v, P.ch[ch][CP_CHAR] * 2.6f * v->menv2 * v->vel * IDX_SCALE, 14.0f / (v->ratio > 0.1f ? v->ratio : 1.0f));
			v->iinc2 = (i2 - v->idx2) * ctl_inv;
			nv_pitch(v, v->note);
			v->im2 = hz_inc(mtof(v->note) * speed * pbend * 14.0f);
		}
		break;
	case GV_GONG: {
		static const float GR[4] = {1.4f, 1.73f, 2.76f, 3.14f};
		float ratio = GR[stepped(P.ch[ch][CP_CHAR], 4)];
		for (int k = 0; k < 2; k++) {
			nvoice *v = &c->v[k];
			if (v->stage == ST_IDLE && v->amp == 0.0f) {
				v->ainc = v->iinc = 0.0f;
				continue;
			}
			v->t += sdt;
			nv_perc(v, 0.003f, expmap(len, 4.0f, 25.0f) / speed, 1.0f, 1.0f, dt);
			/* the index blooms for 0.6 s after the strike, then fades over seconds */
			float b = v->t < 0.6f ? v->t * (1.0f / 0.6f)
			                      : fexp2(-clampf(v->t - 0.6f, 0.0f, 60.0f) * (1.4427f / 5.0f));
			float im = idx_cap(v, (0.4f + 2.4f * tone) * (0.25f + 0.75f * b) * IDX_SCALE, 1.0f);
			v->iinc = (im - v->idx) * ctl_inv;
			v->ratio = ratio;
			nv_pitch(v, v->note + 0.7f * fexp2(-clampf(v->t, 0.0f, 5.0f) * (1.4427f / 0.12f)));
		}
		break;
	}
	case GV_PIZZ:
		for (int i = 0; i < 3; i++) {
			nvoice *v = &c->v[i];
			if (v->stage == ST_IDLE && v->amp == 0.0f) {
				v->ainc = v->iinc = 0.0f;
				continue;
			}
			nv_perc(v, 0.0005f, expmap(len, 0.06f, 0.45f) / speed, 0.03f / speed, 0.6f + 2.0f * tone, dt);
			nv_pitch(v, v->note);
		}
		break;
	case GV_SHIMMER: {
		if (c->echo_at > 0.0f) {
			c->echo_at -= sdt;
			if (c->echo_at <= 0.0f && playing) {
				nvoice *v = alloc_from(c, 2, 2);
				if (!sounding(v))
					make_room(v);
				nv_trigger(v, c->echo_note, c->echo_vel, 1.0f, 1);
				v->bend = -2.0f;
				c->glow = 0.5f;
			}
		}
		float trem = 1.0f - 0.22f * (0.5f + 0.5f * sin_u(lfo_trem));
		float fbk = (0.4f + 1.4f * P.ch[ch][CP_CHAR]) * IDX_SCALE;
		for (int k = 0; k < 4; k++) {
			nvoice *v = &c->v[k];
			if (v->stage == ST_IDLE && v->amp == 0.0f) {
				v->ainc = v->iinc = 0.0f;
				continue;
			}
			v->t += sdt;
			nv_perc(v, 0.04f + 0.2f * len, expmap(len, 1.5f, 8.0f) / speed, 3.0f / speed, 1.0f, dt);
			/* the buzzing modulator is as wide as several of its harmonics: cap as if it were */
			float fbn = v->idx2 * (1.0f / IDX_SCALE);
			ramp(v, v->env * v->vel * trem, idx_cap(v, (0.3f + 1.8f * tone) * (0.4f + 0.6f * v->menv) * IDX_SCALE,
			                                       1.0f + 2.0f * fbn));
			v->bend *= dcoef(0.15f, sdt);
			float vib = 1.0f + 0.004f * sin_u(lfo_vib + (uint32_t)k * 0x40000000u);
			float hz = mtof(v->note + v->bend) * speed * pbend * vib;
			/* the buzz is a self-modulated modulator, as rich as a saw: less of it up high,
			 * where its harmonics would fold back */
			v->idx2 = fbk * clampf((3000.0f - hz) * (1.0f / 2200.0f), 0.1f, 1.0f);
			v->ic = hz_inc(hz);
			v->im = hz_inc(hz);
		}
		break;
	}
	case GV_TAILS: {
		int z = stepped(P.ch[ch][CP_CHAR], 3);
		float dec = expmap(len, 2.0f, 14.0f), tau = 0.35f * dec;
		for (int k = 0; k < 3; k++) {
			nvoice *v = &c->v[k];
			if (v->stage == ST_IDLE && v->amp == 0.0f) {
				v->ainc = v->iinc = 0.0f;
				continue;
			}
			v->t += sdt;
			nv_perc(v, 0.008f, dec / speed, 1.0f, 1.0f, dt);
			/* the index tail: falls (bright to pure), blooms (rises, then falls) or rises */
			float x = clampf(v->t / tau, 0.0f, 40.0f), sh;
			if (z == 0)
				sh = fexp2(-x * 1.4427f);
			else if (z == 1)
				sh = x < 0.5f ? x * 2.0f : fexp2(-(x - 0.5f) * 1.4427f * 1.5f);
			else
				sh = 1.0f - fexp2(-x * 1.4427f);
			float im = idx_cap(v, (0.1f + 2.6f * tone) * (0.08f + 0.92f * sh) * IDX_SCALE, 1.0f);
			v->iinc = (im - v->idx) * ctl_inv;
			nv_pitch(v, v->note);
		}
		break;
	}
	case GV_LITEKIT:
		lk_control(c, ch, dt);
		return;                                 /* (its glow kept its own way) */
	case GV_PERC:
		perc_control(c, ch, dt);
		break;
	case GV_MBOX:
		if (gg_x)
			ph_pending(c, ch, sdt);               /* (the giallo pieces' music box: a phrase's note due) */
		mbox_control(c, ch, dt);
		break;
	case GV_BREATH:
		breath_control(c, ch, dt);
		break;
	case GV_CHIP:
		chip_control(c, ch, dt);
		break;
	case GV_ORGAN:
	case GV_CHOIR:
		if (c->voice == GV_CHOIR && gg_vox_on(ch))
			vox_control(c, ch, dt);           /* (the giallo and girl-group pieces' soprano) */
		else
			held_control(c, ch, dt);
		break;
	case GV_TRUMPET:
	case GV_SAX:
		horn_control(c, ch, dt);
		break;
	case GV_TIMPANI:
		timp_control(c, ch, dt);
		break;
	case GV_CELLO:
		cello_control(c, ch, dt);
		break;
	case GV_UPRIGHT:
		upright_control(c, ch, dt);
		break;
	case GV_VIBES:
		vibes_control(c, ch, dt);
		break;
	case GV_RHODES:
		rhodes_control(c, ch, dt);
		break;
	case GV_GUITAR:
		guitar_control(c, ch, dt);
		break;
	case GV_PROPHET:
		prophet_control(c, ch, dt);
		break;
	case GV_KALIMBA:
	default:
		break;
	}
	c->glow *= dcoef(0.4f, dt);
}

/* ---- per sub-block: audio ---- */
/* the pulse's noise (hats, shakers, the snare's rattle), at 48 kHz: they need the top a 24 kHz
 * voice can't carry. Mono, added straight into OL and OR (GL_SUB samples) with the hats' and
 * the snare's gains each side (h, n: left, right), and into the sends at 24 kHz (E, V, scaled
 * by es and vs). (The kick and the click are in chan_render, at 24 kHz with the others.)
 *
 * White noise from the channel's own generator, through a high-pass (TONE: ~2 to ~4.5 kHz)
 * and two low-pass poles (TONE: ~14 to ~20 kHz), each with a zero at 24 kHz (a lone pole
 * there only takes 7 dB off): a hat's body in the 3-12 kHz, falling off above 14 rather than
 * stopping at 12. The snare's rattle is darker, ~0.5 to 4.5 kHz. */
static void pulse_noise(chan *c, float *OL, float *OR, const float *h, const float *n,
                        float *E, float *V, float es, float vs, int half)
{
	/* half: at 24 kHz instead (a second Pulse and on: half the cost, no top above 12 kHz),
	 * every coefficient converted so the decays and filters keep their times */
	float sa = c->ps_a, hl = c->ps_x, hp1 = c->ps_h, sy = c->ps_y, sz = c->ps_z;
	float na = c->sn_a, nm = c->sn_m, nl = c->sn_l;
	const float t = eff_tone((int)(c - CH));
	float sk = c->ps_k, nk = c->sn_k, kh = 0.25f + 0.2f * t, lk = 0.85f + 0.1f * t, kn = 0.45f, kl = 0.06f;
	uint32_t ns = GL_SUB;
	if (half) {
		sk *= sk;
		nk *= nk;
		kh = 1.0f - (1.0f - kh) * (1.0f - kh);
		lk = 1.0f - (1.0f - lk) * (1.0f - lk);
		kn = 1.0f - (1.0f - kn) * (1.0f - kn);
		kl = 1.0f - (1.0f - kl) * (1.0f - kl);
		ns = GL_SUB / 2;
	}
	const float hL = h[0], hR = h[1], nL = n[0], nR = n[1];
	const int snare = na > 1e-4f;
	uint32_t r = c->pn ? c->pn : 0x9E3779B9u;
	float acc = 0.0f;
	for (uint32_t i = 0; i < ns; i++) {
		r ^= r << 13;
		r ^= r >> 17;
		r ^= r << 5;
		float w = (float)(int32_t)r * (1.0f / 2147483648.0f);
		hl += kh * (w - hl);
		float hp = w - hl, sy1 = sy;
		sy += lk * (0.5f * (hp + hp1) - sy);
		sz += lk * (0.5f * (sy + sy1) - sz);
		hp1 = hp;
		float sh = sz * sa * 3.0f, sn = 0.0f;
#ifdef PULSE_SOFT
		if (c->ps_p > 0.0f) {                    /* rising over ~0.5 ms, then the decay */
			sa += 0.12f * (c->ps_p - sa);
			if (sa > 0.97f * c->ps_p)
				c->ps_p = 0.0f;
		} else
#endif
		sa *= sk;
		if (snare) {
			float nm1 = nm;
			nm += kn * (w - nm);
			float nb = 0.5f * (nm + nm1);
			nl += kl * (nb - nl);
			sn = (nb - nl) * na * 1.6f;
#ifdef PULSE_SOFT
			if (c->sn_p > 0.0f) {
				na += 0.12f * (c->sn_p - na);
				if (na > 0.97f * c->sn_p)
					c->sn_p = 0.0f;
			} else
#endif
			na *= nk;
		}
		OL[i] += sh * hL + sn * nL;
		OR[i] += sh * hR + sn * nR;
		acc += 1.7f * sh + 1.1f * sn;
		if (half) {
			E[i] += 2.0f * acc * es;
			V[i] += 2.0f * acc * vs;
			acc = 0.0f;
		} else if (i & 1) {
			E[i >> 1] += acc * es;
			V[i >> 1] += acc * vs;
			acc = 0.0f;
		}
	}
	c->pn = r;
	c->ps_a = sa; c->ps_x = hl; c->ps_h = hp1; c->ps_y = sy; c->ps_z = sz;
	c->sn_a = na; c->sn_m = nm; c->sn_l = nl;
}

/* ---- the analog voices ---- */
/* a saw with its step smoothed (PolyBLEP), so it does not alias at 24 kHz */
static inline float blep_saw(uint32_t ph, uint32_t inc)
{
	float t = (float)ph * (1.0f / 4294967296.0f), dt = (float)inc * (1.0f / 4294967296.0f);
	float s = 2.0f * t - 1.0f;
	if (t < dt) {
		float x = t / dt;
		s -= x + x - x * x - 1.0f;
	} else if (t > 1.0f - dt) {
		float x = (t - 1.0f) / dt;
		s -= x * x + x + x + 1.0f;
	}
	return s;
}
/* strings (2 saws) and super (5), through two low-pass poles */
static void nv_render_saws(nvoice *v, float *out, int five)
{
	uint32_t a = v->pc, b = v->pc2, c3 = v->pm, d = v->pc3, e = v->pc4;
	const uint32_t ia = v->ic, ib = v->ic2, ic = v->im, id = v->ic3, ie = v->ic4;
	float amp = v->amp, ai = v->ainc, f1 = v->f1, f2 = v->f2;
	const float k = v->fk;
	for (uint32_t i = 0; i < VSUB; i++) {
		float x = blep_saw(a, ia) + blep_saw(b, ib);
		a += ia;
		b += ib;
		if (five == 1) {
			x += blep_saw(c3, ic) + 0.8f * (blep_saw(d, id) + blep_saw(e, ie));
			c3 += ic;
			d += id;
			e += ie;
		} else if (five == 2) {                   /* light: the outer pair plain saws (their steps not smoothed) */
			x += blep_saw(c3, ic) + 0.8f * ((float)(int32_t)(d ^ 0x80000000u) + (float)(int32_t)(e ^ 0x80000000u)) * (1.0f / 2147483648.0f);
			c3 += ic;
			d += id;
			e += ie;
		}
		f1 += k * (x - f1);
		f2 += k * (f1 - f2);
		out[i] += f2 * amp;
		amp += ai;
	}
	v->pc = a; v->pc2 = b; v->pm = c3; v->pc3 = d; v->pc4 = e;
	v->amp = amp; v->f1 = f1; v->f2 = f2;
}
/* glow: built from its first three odd harmonics (a triangle's, softened), each weighed
 * per note (fq: the third's, fk: the fifth's), so nothing above them exists to alias or bite */
static void nv_render_glow(nvoice *v, float *out)
{
	uint32_t pc = v->pc;
	const uint32_t ic = v->ic;
	float amp = v->amp, ai = v->ainc;
	const float w2 = v->idx2, w3 = v->fq, w5 = v->fk, g = v->hold > 0.0f ? v->hold : 1.0f;
	for (uint32_t i = 0; i < VSUB; i++) {
		float x = sin_u(pc) + w2 * sin_u(2u * pc) - w3 * sin_u(3u * pc) + w5 * sin_u(5u * pc);
		pc += ic;
		out[i] += x * amp * g;
		amp += ai;
	}
	v->pc = pc; v->amp = amp;
}
#ifdef GL_HOST_DESCENTS
/* the same glow at 12 kHz, VSUB / 2 samples: its highest harmonic is far below 6 kHz */
static void nv_render_glow_half(nvoice *v, float *out)
{
	uint32_t pc = v->pc;
	const uint32_t ic = 2u * v->ic;
	const float g = v->hold > 0.0f ? v->hold : 1.0f, ai = 2.0f * v->ainc * g, w2 = v->idx2, w3 = v->fq, w5 = v->fk;
	float amp = v->amp * g;
	if (w3 == 0.0f && w5 == 0.0f) {             /* (from C3 up the warm one is the note, and at most the octave) */
		if (w2 == 0.0f) {
			GL_UNROLL4
			for (uint32_t i = 0; i < VSUB / 2u; i++) {
				out[i] += sin_u(pc) * amp;
				pc += ic;
				amp += ai;
			}
		} else {
			GL_UNROLL4
			for (uint32_t i = 0; i < VSUB / 2u; i++) {
				out[i] += (sin_u(pc) + w2 * sin_u(2u * pc)) * amp;
				pc += ic;
				amp += ai;
			}
		}
	} else
		for (uint32_t i = 0; i < VSUB / 2u; i++) {
			const float x = sin_u(pc) + w2 * sin_u(2u * pc) - w3 * sin_u(3u * pc) + w5 * sin_u(5u * pc);
			pc += ic;
			out[i] += x * amp;
			amp += ai;
		}
	v->pc = pc;
	v->amp += v->ainc * (float)VSUB;
}
#endif
/* seq: a saw through a resonant state-variable low-pass */
static void nv_render_seq(nvoice *v, float *out)
{
#ifdef GL_HOST_DESCENTS
	if (gl_lean) {                              /* (the same: each corner rounded only beside its wrap) */
		uint32_t pc = v->pc;
		const uint32_t ic = v->ic;
		const float r = 1.0f / (float)ic, ka = 0.75f / 2147483648.0f, kb = 0.35f / 2147483648.0f, f = v->fk, q = v->fq, ai = 1.5f * v->ainc;
		float amp = 1.5f * v->amp, lo = v->f1, bp = v->f2;
		GL_UNROLL_H
		for (uint32_t i = 0; i < VSUB; i++) {
			const uint32_t pd = pc + 0x80000000u;
			float x = ka * SAW_AT(pc) - kb * SAW_AT(pd);
			if (__builtin_expect((pc & 0x7FFFFFFFu) < ic || ((pc + ic) & 0x7FFFFFFFu) < ic, 0))
				x -= 0.75f * saw_edge(pc, ic, r) - 0.35f * saw_edge(pd, ic, r);
			pc += ic;
			lo += f * bp;
			bp += f * (x - lo - q * bp);
			out[i] += lo * amp;
			amp += ai;
		}
		v->pc = pc; v->amp += v->ainc * (float)VSUB; v->f1 = lo; v->f2 = clampf(bp, -4.0f, 4.0f);
		return;
	}
#endif
	uint32_t pc = v->pc;
	const uint32_t ic = v->ic;
	float amp = v->amp, ai = v->ainc, lo = v->f1, bp = v->f2;
	const float f = v->fk, q = v->fq;
	GL_UNROLL_H
	for (uint32_t i = 0; i < VSUB; i++) {
		/* a saw and a square (two saws half a cycle apart) half and half: rounder */
		float x = 0.75f * blep_saw(pc, ic) - 0.35f * blep_saw(pc + 0x80000000u, ic);
		pc += ic;
		lo += f * bp;
		float hi = x - lo - q * bp;
		bp += f * hi;
#ifndef GL_HOST_PADS
		bp = clampf(bp, -4.0f, 4.0f);
#endif
		out[i] += lo * amp * 1.5f;
		amp += ai;
	}
#ifdef GL_HOST_PADS
	bp = clampf(bp, -4.0f, 4.0f);                 /* (once a ms: it never gets there) */
#endif
	v->pc = pc; v->amp = amp; v->f1 = lo; v->f2 = bp;
}

/* a 24 dB low-pass: four one-poles with a little feedback (q) from the last; its states in
 * f1, f2, idx2, menv2 */
#define LADDER(x, y)                                     \
	do {                                                 \
		float u_ = (x) - q * l4;                         \
		l1 += g * (u_ - l1);                             \
		l2 += g * (l1 - l2);                             \
		l3 += g * (l2 - l3);                             \
		l4 += g * (l3 - l4);                             \
		(y) = l4 * (1.0f + 0.6f * q);                    \
	} while (0)
/* ribbon: two saws a few cents apart through the ladder */
static void nv_render_ribbon(nvoice *v, float *out)
{
	uint32_t a = v->pc, b = v->pc2;
	const uint32_t ia = v->ic, ib = v->ic2;
	float amp = v->amp, ai = v->ainc, l1 = v->f1, l2 = v->f2, l3 = v->idx2, l4 = v->menv2;
	const float g = v->fk, q = v->fq;
	for (uint32_t i = 0; i < VSUB; i++) {
		float x = 0.5f * (blep_saw(a, ia) + blep_saw(b, ib)), y;
		a += ia;
		b += ib;
		LADDER(x, y);
		out[i] += y * amp;
		amp += ai;
	}
	v->pc = a; v->pc2 = b; v->amp = amp; v->f1 = l1; v->f2 = l2; v->idx2 = l3; v->menv2 = l4;
}
/* strings: one saw a note through the ladder (the width comes from the chorus after) */
static void nv_render_str(nvoice *v, float *out)
{
	uint32_t a = v->pc;
	const uint32_t ia = v->ic;
	float amp = v->amp, ai = v->ainc, l1 = v->f1, l2 = v->f2, l3 = v->idx2, l4 = v->menv2;
	const float g = v->fk, q = v->fq;
	for (uint32_t i = 0; i < VSUB; i++) {
		float x = blep_saw(a, ia), y;
		a += ia;
		LADDER(x, y);
		out[i] += y * amp;
		amp += ai;
	}
	v->pc = a; v->amp = amp; v->f1 = l1; v->f2 = l2; v->idx2 = l3; v->menv2 = l4;
}
/* the Juno's chorus, on the strings channel: the mono strings through a short delay swept by a
 * triangle LFO (I: ~0.5 Hz, toward II: ~0.86 Hz and deeper), about 1.7 to 5.4 ms, the left and
 * right taps swept in opposite directions, each mixed with the dry. A gentle high-pass (about
 * 150 Hz) first, as the Juno's, so the chords never turn thick. The delay line is the channel's
 * string buffer, which the strings do not otherwise use */
static inline int16_t to16(float x);
/* audition strings: Solina (an 8' and a 4' saw through two poles) */
static void nv_render_sol(nvoice *v, float *out)
{
	uint32_t a = v->pc, b = v->pc2;
	const uint32_t ia = v->ic, ib = v->ic2;
	float amp = v->amp, ai = v->ainc, f1 = v->f1, f2 = v->f2;
	const float k = v->fk;
	for (uint32_t i = 0; i < VSUB; i++) {
		float x = blep_saw(a, ia) + 0.5f * blep_saw(b, ib);
		a += ia;
		b += ib;
		f1 += k * (x - f1);
		f2 += k * (f1 - f2);
		out[i] += f2 * amp;
		amp += ai;
	}
	v->pc = a; v->pc2 = b; v->amp = amp; v->f1 = f1; v->f2 = f2;
}
/* audition: the chord as one oscillator, after the Syntakt's SY CHORD: one cycle of a waveform
 * holding all the voiced notes (each a saw of a few partials, its interval tuned just so the cycle
 * repeats), drawn when the voicing changes, read by one phase, one envelope, one filter */
#define SYN 1024
static int16_t sy_tab[SYN];
static int sy_key = -1;
static uint32_t sy_ph, sy_D = 1;
static float sy_l[4];
static void sy_build(const int *nt, int n, float lhz)
{
	static const uint8_t JP[12] = {1, 16, 9, 6, 5, 4, 7, 3, 8, 5, 7, 15}, JQ[12] = {1, 15, 8, 5, 4, 3, 5, 2, 5, 3, 4, 8};
	uint32_t p[3], q[3], D = 1;
	for (int k = 0; k < n; k++) {
		int s = nt[k] - nt[0];
		p[k] = (uint32_t)JP[s % 12] << (s / 12);
		q[k] = JQ[s % 12];
		uint32_t a = D, b = q[k];
		while (b) { uint32_t t = a % b; a = b; b = t; }
		D = D / a * q[k];
	}
	uint32_t h[3], hmax = 1;
	for (int k = 0; k < n; k++) {
		h[k] = p[k] * D / q[k];
		hmax = h[k] > hmax ? h[k] : hmax;
	}
	int K = (int)(9000.0f / (lhz * (float)hmax / (float)D));
	int K2 = (int)((SYN / 2 - 1) / hmax);
	K = K < K2 ? K : K2;
	K = K < 1 ? 1 : K > 10 ? 10 : K;
	static float buf[SYN];
	float peak = 1e-6f;
	for (int i = 0; i < SYN; i++) {
		float x = 0.0f;
		for (int k = 0; k < n; k++)
			for (int j = 1; j <= K; j++)
				x += sin_u((uint32_t)(h[k] * (uint32_t)j * (uint32_t)i) << 22) / (float)j;
		buf[i] = x;
		const float ax = x < 0.0f ? -x : x;
		peak = ax > peak ? ax : peak;
	}
	for (int i = 0; i < SYN; i++)
		sy_tab[i] = (int16_t)(buf[i] / peak * 32000.0f);
	sy_D = D;
}
static void strings_chord_osc(chan *c, float *A)
{
	int nt[3], n = 0, low = -1;
	float amp = 0.0f, ai = 0.0f;
	for (int k = 0; k < 3; k++) {
		nvoice *v = &c->v[k];
		if (!(v->amp > 0.0f || v->ainc > 0.0f) || v->note <= 0.0f)
			continue;
		amp += v->amp;
		ai += v->ainc;
		nt[n++] = (int)(v->note + 0.5f);
		if (low < 0 || v->note < c->v[low].note)
			low = k;
	}
	if (!n)
		return;
	for (int a = 0; a < n; a++)                   /* (lowest first) */
		for (int b = a + 1; b < n; b++)
			if (nt[b] < nt[a]) { int t = nt[a]; nt[a] = nt[b]; nt[b] = t; }
	const int key = nt[0] | (n > 1 ? nt[1] : 0) << 7 | (n > 2 ? nt[2] : 0) << 14 | n << 21;
	if (key != sy_key) {
		sy_key = key;
		sy_build(nt, n, mtof((float)nt[0]));
	}
	const uint32_t inc = c->v[low].ic / sy_D;
	const float g = c->v[low].fk, q = c->v[low].fq;
	float l1 = sy_l[0], l2 = sy_l[1], l3 = sy_l[2], l4 = sy_l[3];
	uint32_t ph = sy_ph;
	const float lvl = 0.6f * 1.8f / (float)(n < 1 ? 1 : n);
	for (uint32_t i = 0; i < VSUB; i++) {
		const uint32_t i0 = ph >> 22, i1 = (i0 + 1u) & (SYN - 1);
		const float f = (float)(ph & 0x3FFFFFu) * (1.0f / 4194304.0f);
		const float x = ((float)sy_tab[i0] + f * (float)(sy_tab[i1] - sy_tab[i0])) * (1.0f / 32768.0f);
		ph += inc;
		float y;
		LADDER(x, y);
		A[i] += y * amp * lvl * (float)n;
		amp += ai;
	}
	sy_ph = ph;
	sy_l[0] = l1; sy_l[1] = l2; sy_l[2] = l3; sy_l[3] = l4;
	for (int k = 0; k < 3; k++)                   /* (each voice's envelope moves on as it would) */
		c->v[k].amp += c->v[k].ainc * (float)VSUB;
}
/* thinned strings: the oscillator alone (its envelope on), for one filter shared by the chord */
static void nv_render_pwm_raw(nvoice *v, float *out)
{
	uint32_t a = v->pc;
	const uint32_t ia = v->ic, w = (uint32_t)(v->bend * 4294967296.0f);
	float amp = v->amp, ai = v->ainc;
	const int one = str_thin & 8;
	for (uint32_t i = 0; i < VSUB; i++) {
		out[i] += (one ? 0.6f * blep_saw(a, ia) : 0.6f * (blep_saw(a, ia) - blep_saw(a + w, ia))) * amp;
		a += ia;
		amp += ai;
	}
	v->pc = a; v->amp = amp;
}
/* audition strings: Juno PWM (a pulse, two saws half a width apart, through the ladder) */
static void nv_render_pwm(nvoice *v, float *out)
{
	if (str_thin & 12) {                         /* thinned: one saw, and/or two poles */
		uint32_t a = v->pc;
		const uint32_t ia = v->ic, w = (uint32_t)(v->bend * 4294967296.0f);
		float amp = v->amp, ai = v->ainc, l1 = v->f1, l2 = v->f2, l3 = v->idx2, l4 = v->menv2;
		const float g = v->fk, q = v->fq;
		const int one = str_thin & 8, two = str_thin & 4;
		for (uint32_t i = 0; i < VSUB; i++) {
			float x = one ? 0.6f * blep_saw(a, ia) : 0.6f * (blep_saw(a, ia) - blep_saw(a + w, ia)), y;
			a += ia;
			if (two) {
				l1 += g * (x - 0.5f * q * l2 - l1);
				l2 += g * (l1 - l2);
				y = l2 * (1.0f + 0.3f * q);
			} else
				LADDER(x, y);
			out[i] += y * amp;
			amp += ai;
		}
		v->pc = a; v->amp = amp; v->f1 = l1; v->f2 = l2; v->idx2 = l3; v->menv2 = l4;
		return;
	}
	uint32_t a = v->pc;
	const uint32_t ia = v->ic, w = (uint32_t)(v->bend * 4294967296.0f);
	float amp = v->amp, ai = v->ainc, l1 = v->f1, l2 = v->f2, l3 = v->idx2, l4 = v->menv2;
	const float g = v->fk, q = v->fq;
	for (uint32_t i = 0; i < VSUB; i++) {
		float x = 0.6f * (blep_saw(a, ia) - blep_saw(a + w, ia)), y;
		a += ia;
		LADDER(x, y);
		out[i] += y * amp;
		amp += ai;
	}
	v->pc = a; v->amp = amp; v->f1 = l1; v->f2 = l2; v->idx2 = l3; v->menv2 = l4;
}
/* the Solina's ensemble: three short delay lines (about 4 ms) swept by a slow and a fast LFO,
 * each line a third of a turn from the next; left takes the first and half the second, right the
 * third and half the second, with a little of the dry. A gentle high-pass first */
static void solina_ensemble(chan *c, int ch, float *A, float *B)
{
	int16_t *rb = KS_OF(c);
	const float chr = P.ch[ch][CP_CHAR];
	const float ctr = 96.0f, ds = (18.0f + 14.0f * chr) * speed, df = 2.2f * speed;
	uint32_t s0 = c->lfo1, f0 = c->lfo2;
	c->lfo1 += sub_inc(0.6f + 0.25f * chr, speed);
	c->lfo2 += sub_inc(5.5f, speed);
	float d[3], dd[3];
	for (int j = 0; j < 3; j++) {
		uint32_t o = (uint32_t)j * 0x55555555u;
		d[j] = ctr + ds * sin_u(s0 + o) + df * sin_u(f0 + o);
		dd[j] = (ctr + ds * sin_u(c->lfo1 + o) + df * sin_u(c->lfo2 + o) - d[j]) * (1.0f / VSUB);
	}
	float hp = c->hq_vel;
	uint32_t w = c->hq_i;
	for (uint32_t i = 0; i < VSUB; i++) {
		float x = A[i];
		hp += 0.039f * (x - hp);
		x -= hp;
		rb[w] = to16(0.5f * x);
		float t[3];
		for (int j = 0; j < 3; j++) {
			float p = (float)(w + 256u) - d[j];
			int ip = (int)p;
			float f = p - (float)ip, a0 = rb[ip & 255], a1 = rb[(ip + 1) & 255];
			t[j] = a0 + f * (a1 - a0);
			d[j] += dd[j];
		}
		A[i] = 0.3f * x + (t[0] + 0.5f * t[1]) * (0.55f / 8192.0f);
		B[i] = 0.3f * x + (t[2] + 0.5f * t[1]) * (0.55f / 8192.0f);
		w = (w + 1u) & 255u;
	}
	c->hq_vel = hp;
	c->hq_i = (uint8_t)w;
}
static void juno_chorus(chan *c, int ch, float *A, float *B)
{
	int16_t *rb = KS_OF(c);                      /* 256 samples, 1.0 = 8192 */
	const float chr = P.ch[ch][CP_CHAR];
	const float rate = 0.51f + 0.35f * chr, lo = 40.0f, span = (90.0f + 40.0f * chr) * speed;
	/* the LFO once a block; the delays glide across it */
	float ph = c->hq_t, hp = c->hq_vel;
	float t0 = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
	ph += rate * (float)VSUB / VSR;
	ph -= ph >= 1.0f ? 1.0f : 0.0f;
	float t1 = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
	float dl = lo + span * (0.5f + 0.5f * t0), dr = lo + span * (0.5f - 0.5f * t0);
	const float dd = span * 0.5f * (t1 - t0) * (1.0f / VSUB);
	uint32_t w = c->hq_i;
	for (uint32_t i = 0; i < VSUB; i++) {
		float x = A[i];
		hp += 0.039f * (x - hp);                  /* ~150 Hz */
		x -= hp;
		rb[w] = to16(0.5f * x);
		float pl = (float)(w + 256u) - dl, pr = (float)(w + 256u) - dr;
		int il = (int)pl, ir = (int)pr;
		float fl = pl - (float)il, fr = pr - (float)ir;
		float a0 = rb[il & 255], a1 = rb[(il + 1) & 255], b0 = rb[ir & 255], b1 = rb[(ir + 1) & 255];
		A[i] = 0.7f * x + (a0 + fl * (a1 - a0)) * (0.7f / 8192.0f);
		B[i] = 0.7f * x + (b0 + fr * (b1 - b0)) * (0.7f / 8192.0f);
		dl += dd;
		dr -= dd;
		w = (w + 1u) & 255u;
	}
	c->hq_t = ph;
	c->hq_vel = hp;
	c->hq_i = (uint8_t)w;
}
/* the light Strings (LITE): a note at 12 kHz, VSUB / 2 samples. The same pulse; each pole of the
 * ladder takes the step two of its 24 kHz steps would (1 - (1 - g)^2), so the tone matches */
static void nv_render_pwm_half(nvoice *v, float *out)
{
	uint32_t a = v->pc;
	const uint32_t ia = 2u * v->ic, w = (uint32_t)(v->bend * 4294967296.0f);
	float amp = v->amp, l1 = v->f1, l2 = v->f2, l3 = v->idx2, l4 = v->menv2;
	const float ai = 2.0f * v->ainc, g1 = 1.0f - v->fk, g = 1.0f - g1 * g1, q = v->fq;
#ifdef GL_HOST_DESCENTS
	if (gl_lean) {
		const float r = 1.0f / (float)ia, k = 0.6f / 2147483648.0f, o = 1.0f + 0.6f * q;
		amp *= o;
		for (uint32_t i = 0; i < VSUB / 2u; i++) {
			const uint32_t b = a + w;
			const float x = k * (SAW_AT(a) - SAW_AT(b)) - 0.6f * (saw_edge(a, ia, r) - saw_edge(b, ia, r)) - q * l4;
			a += ia;
			l1 += g * (x - l1);
			l2 += g * (l1 - l2);
			l3 += g * (l2 - l3);
			l4 += g * (l3 - l4);
			out[i] += l4 * amp;
			amp += ai * o;
		}
		v->pc = a; v->amp += v->ainc * (float)VSUB; v->f1 = l1; v->f2 = l2; v->idx2 = l3; v->menv2 = l4;
		return;
	}
#endif
	for (uint32_t i = 0; i < VSUB / 2u; i++) {
		float x = 0.6f * (blep_saw(a, ia) - blep_saw(a + w, ia)), y;
		a += ia;
		LADDER(x, y);
		out[i] += y * amp;
		amp += ai;
	}
	v->pc = a; v->amp = amp; v->f1 = l1; v->f2 = l2; v->idx2 = l3; v->menv2 = l4;
}
/* and its chorus at 12 kHz: the Juno's, its delays in half as many samples */
static void juno_chorus_half(chan *c, int ch, float *A, float *B)
{
	int16_t *rb = KS_OF(c);
	const uint32_t n = VSUB / 2u;
	const float chr = P.ch[ch][CP_CHAR];
	const float rate = 0.51f + 0.35f * chr, lo = 20.0f, span = (45.0f + 20.0f * chr) * speed;
	float ph = c->hq_t, hp = c->hq_vel;
	float t0 = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
	ph += rate * (float)VSUB / VSR;
	ph -= ph >= 1.0f ? 1.0f : 0.0f;
	float t1 = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
	float dl = lo + span * (0.5f + 0.5f * t0), dr = lo + span * (0.5f - 0.5f * t0);
	const float dd = span * 0.5f * (t1 - t0) / (float)n;
	uint32_t w = c->hq_i;
	for (uint32_t i = 0; i < n; i++) {
		float x = A[i];
		hp += 0.0765f * (x - hp);                 /* ~150 Hz, at 12 kHz */
		x -= hp;
		rb[w] = to16(0.5f * x);
		float pl = (float)(w + 256u) - dl, pr = (float)(w + 256u) - dr;
		int il = (int)pl, ir = (int)pr;
		float fl = pl - (float)il, fr = pr - (float)ir;
		float a0 = rb[il & 255], a1 = rb[(il + 1) & 255], b0 = rb[ir & 255], b1 = rb[(ir + 1) & 255];
		A[i] = 0.7f * x + (a0 + fl * (a1 - a0)) * (0.7f / 8192.0f);
		B[i] = 0.7f * x + (b0 + fr * (b1 - b0)) * (0.7f / 8192.0f);
		dl += dd;
		dr -= dd;
		w = (w + 1u) & 255u;
	}
	c->hq_t = ph;
	c->hq_vel = hp;
	c->hq_i = (uint8_t)w;
}
/* 12 kHz back to 24: each sample two behind, and between it and the next a four-point (cubic)
 * half-way point, so little of the 12 kHz copy's image is left above 6 kHz. hist: the last three */
static void up2(const float *h, float *out, float *hist)
{
	float x3 = hist[0], x2 = hist[1], x1 = hist[2];
	for (uint32_t i = 0; i < VSUB / 2u; i++) {
		const float x0 = h[i];
		out[2u * i] = x2;
		out[2u * i + 1u] = 0.5625f * (x2 + x1) - 0.0625f * (x3 + x0);
		x3 = x2;
		x2 = x1;
		x1 = x0;
	}
	hist[0] = x3; hist[1] = x2; hist[2] = x1;
}

/* audition glow 3: a sine (a little third) and breath: noise from its own generator through a
 * narrow band-pass at the note (ratio: its coefficient; idx2: the breath's level) */
static void nv_render_glow3(nvoice *v, float *out)
{
	uint32_t pc = v->pc, r = v->pm | 1u;
	const uint32_t ic = v->ic;
	float amp = v->amp, ai = v->ainc, lo = v->f1, bp = v->f2, nl = v->menv2;
	const float w2 = v->idx2, w3 = v->fq, br = v->bend * 2.0f, f = v->ratio;
	const float g = (alt_m[GV_GLOW] == 3 ? 0.84f : 1.0f) * (v->hold > 0.0f ? v->hold : 1.0f);
	for (uint32_t i = 0; i < VSUB; i++) {
		r ^= r << 13;
		r ^= r >> 17;
		r ^= r << 5;
		float w = (float)(int32_t)r * (1.0f / 2147483648.0f);
		nl += 0.18f * (w - nl);                  /* soft air: nothing hissy above ~700 Hz of it */
		lo += f * bp;
		float hi = 2.0f * nl - lo - 0.2f * bp;
		bp += f * hi;
		float x = sin_u(pc) + w2 * sin_u(2u * pc) - w3 * sin_u(3u * pc) + br * bp;
		pc += ic;
		out[i] += x * amp * g;
		amp += ai;
	}
	v->pc = pc; v->pm = r; v->amp = amp; v->f1 = lo; v->f2 = bp; v->menv2 = nl;
}

#ifdef GL_KS_FIXED
/* a tuned string ringing on (its excitation over), in integers: what the float loop in chan_render
 * does, to a 16384th of a step, in about half the cycles on a Cortex-M4. Off unless asked for
 * (Quadrants does): the sound differs from the float loop's only in rounding, but it does differ.
 * Adds the string, 1024 a step, to sum[0..n). Returns where in the string it stopped */
static inline int32_t ks_mac(int32_t y, int32_t yj, int32_t w)      /* y and yj by w's two halves */
{
#if defined(__ARM_ARCH) && defined(__ARM_FEATURE_SIMD32)
	int32_t p;
	__asm__("pkhbt %0, %1, %2, lsl #16\n\tsmuad %0, %0, %3" : "=&r"(p) : "r"(y), "r"(yj), "r"(w) : "cc");
	return p;
#else
	return y * (int32_t)(int16_t)(w & 0xFFFF) + yj * (w >> 16);
#endif
}
static inline int16_t ks_trunc(int32_t ap)      /* toward zero, as a float's cast: the string dies away to nothing */
{
	ap += (int32_t)((uint32_t)(ap >> 31) >> 18);
#if defined(__ARM_ARCH) && defined(__ARM_FEATURE_SAT)
	int32_t r;
	__asm__("ssat %0, #16, %1, asr #14" : "=r"(r) : "r"(ap) : "cc");
	return (int16_t)r;
#else
	ap >>= 14;
	return (int16_t)(ap > 32767 ? 32767 : ap < -32768 ? -32768 : ap);
#endif
}
typedef struct { int32_t w, cc, lim, x1, y1, y; } ks_run_t;
/* n samples from b[0] on, each one's neighbour the next; *last: the last one's */
static inline __attribute__((always_inline)) void ks_run(ks_run_t *r, int16_t *q, const int16_t *last, int32_t *sum, uint32_t n, const int buzz)
{
	const int32_t w = r->w, cc = r->cc, lim = r->lim;
	int32_t x1 = r->x1, y1 = r->y1, y = r->y;
#define KS_ONE(o, from) do { \
		const int32_t yj = (from), nx = ks_mac(y, yj, w) >> 1; \
		y1 = x1 + (int32_t)(((int64_t)(nx - y1) * cc) >> 32) * 2; \
		if (buzz && __builtin_expect(y1 < lim, 0)) \
			y1 = lim + (int32_t)(((int64_t)(y1 - lim) * 1288490189) >> 32);     /* x 0.3 */ \
		x1 = nx; \
		q[o] = ks_trunc(y1); \
		sum[o] += y1 >> 4; \
		y = yj; \
	} while (0)
	for (; n > 4; n -= 4, q += 4, sum += 4) {
		KS_ONE(0, q[1]);
		KS_ONE(1, q[2]);
		KS_ONE(2, q[3]);
		KS_ONE(3, q[4]);
	}
	for (; n > 1; n--, q++, sum++)
		KS_ONE(0, q[1]);
	KS_ONE(0, *last);
#undef KS_ONE
	r->x1 = x1;
	r->y1 = y1;
	r->y = y;
}
static int ks_ring(chan *c, int k, int16_t *b, int i, int len, int32_t *sum, uint32_t n, float bz)
{
	const float g = c->ks_g[k] * 32768.0f, a = c->ks_a[k];
	ks_run_t r;
	r.w = (int32_t)(((uint32_t)(int32_t)(a * g) & 0xFFFFu) | ((uint32_t)(int32_t)((1.0f - a) * g) << 16));
	r.cc = (int32_t)(c->ks_c[k] * 2147483648.0f);
	r.lim = (int32_t)(-(0.5f - 0.42f * bz) * (16000.0f * 16384.0f));
	r.x1 = (int32_t)(c->ks_x1[k] * (16000.0f * 16384.0f));
	r.y1 = (int32_t)(c->ks_y1[k] * (16000.0f * 16384.0f));
	r.y = b[i];
	while (n) {                                     /* in runs that end where the string's memory wraps */
		uint32_t m = (uint32_t)(len - i);
		m = m > n ? n : m;
		const int e = i + (int)m == len ? 0 : i + (int)m;
		if (bz > 0.0f)
			ks_run(&r, b + i, b + e, sum, m, 1);
		else
			ks_run(&r, b + i, b + e, sum, m, 0);
		i = e;
		sum += m;
		n -= m;
	}
	c->ks_x1[k] = (float)r.x1 * (1.0f / (16000.0f * 16384.0f));
	c->ks_y1[k] = (float)r.y1 * (1.0f / (16000.0f * 16384.0f));
	return i;
}
#endif

#ifdef GL_HOST_DESCENTS
/* does its voice have two sides? (the sequencer's harp has one, as the sequencer has) */
static int two_sides(const chan *c) { return seq_harp >= 0 && c->voice == GV_HARP ? 0 : STEREO[c->voice]; }
#else
#define two_sides(c) STEREO[(c)->voice]
#endif
/* render the channel into its two sides, A and B; returns whether anything sounded */
static int chan_render(chan *c, float *A, float *B)
{
	int any = 0;
	if (!two_sides(c))
		B = A;                                  /* mono voice: both sides are one buffer */
#ifdef GL_DEMO_PIECES
	if (xp_x && xp_dv[c - CH])
		return xp_render((int)(c - CH), A, B);  /* (the outer album's devices, on the Haze's two sides) */
#endif
	switch (c->voice) {
	case GV_KIT:
		any = kit_render(c, A, B);
		break;
	case GV_PULSE:                              /* the kick and the click; its noise is in pulse_noise */
		if (c->pk_a > 1e-4f) {                    /* the kick: a sine whose pitch falls */
			any = 1;
			float kph = c->pk_ph, kf = c->pk_f, ka = c->pk_a;
			const float fend = c->pk_fend, kk = c->pk_k;
			for (uint32_t i = 0; i < VSUB; i++) {
				kph += kf * (1.0f / VSR);
				kph -= kph >= 1.0f ? 1.0f : 0.0f;
				kf += (fend - kf) * 0.0012f;
				A[i] += sin_u((uint32_t)(kph * 4294967296.0f)) * ka * 2.6f;
				ka *= kk;
			}
			c->pk_ph = kph; c->pk_f = kf; c->pk_a = ka;
		}
		if (c->pc_a > 1e-4f) {                    /* the click: ~15 ms of a high sine */
			any = 1;
			float cph = c->pc_ph, ca = c->pc_a;
			const float ci = c->pc_inc, ck = c->pc_k > 0.0f ? c->pc_k : 0.992f;
			for (uint32_t i = 0; i < VSUB; i++) {
				cph += ci;
				cph -= cph >= 1.0f ? 1.0f : 0.0f;
				B[i] += sin_u((uint32_t)(cph * 4294967296.0f)) * ca * 1.3f;
				ca *= ck;
			}
			c->pc_ph = cph; c->pc_a = ca;
		}
		break;
	case GV_PAD:
	case GV_BELLS:
		for (int i = 0; i < NV; i++)
			if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f)
				{
				nv_render(&c->v[i], c->v[i].side ? B : A);
				any = 1;
			}
		break;
	case GV_SWELL:
		for (int i = 0; i < 3; i++)
			if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f) {
				nv_render_dual(&c->v[i], c->v[i].side ? B : A);
				any = 1;
			}
		break;
	case GV_STRINGS: {
		const int m = STR_ALT;
		if (m == 2 && LITE(c - CH) && !str_thin && !cho_share) {
			float ha[VSUB / 2], hb[VSUB / 2];
			for (uint32_t i = 0; i < VSUB / 2u; i++)
				ha[i] = 0.0f;
			for (int i = 0; i < 3; i++)
				if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f)
					nv_render_pwm_half(&c->v[i], ha);
			juno_chorus_half(c, (int)(c - CH), ha, hb);
			up2(ha, A, str_up_prev[c - CH][0]);
			up2(hb, B, str_up_prev[c - CH][1]);
			any = 1;
			break;
		}
		float mid[VSUB];
		if (m == 3)
			for (uint32_t i = 0; i < VSUB; i++)
				mid[i] = 0.0f;
		if (m == 2 && (str_thin & 32))
			strings_chord_osc(c, A);
		else if (m == 2 && (str_thin & 2)) {
			/* one filter for the chord: the loudest note's cutoff and resonance */
			float raw[VSUB];
			for (uint32_t i = 0; i < VSUB; i++)
				raw[i] = 0.0f;
			int lead = 0;
			for (int i = 0; i < 3; i++)
				if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f) {
					nv_render_pwm_raw(&c->v[i], raw);
					if (c->v[i].amp > c->v[lead].amp)
						lead = i;
				}
			static float sl[GL_NCH][4];
			float *s4 = sl[c - CH];
			float l1 = s4[0], l2 = s4[1], l3 = s4[2], l4 = s4[3];
			const float g = c->v[lead].fk, q = c->v[lead].fq;
			for (uint32_t i = 0; i < VSUB; i++) {
				float y;
				if (str_thin & 4) {
					l1 += g * (raw[i] - 0.5f * q * l2 - l1);
					l2 += g * (l1 - l2);
					y = l2 * (1.0f + 0.3f * q);
				} else
					LADDER(raw[i], y);
				A[i] += y;
			}
			s4[0] = l1; s4[1] = l2; s4[2] = l3; s4[3] = l4;
		} else
		for (int i = 0; i < 3; i++)
			if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f) {
				if (m == 0)
					nv_render_str(&c->v[i], A);
				else if (m == 1)
					nv_render_sol(&c->v[i], A);
				else if (m == 2)
					nv_render_pwm(&c->v[i], A);
				else
					nv_render_ribbon(&c->v[i], i == 0 ? A : i == 1 ? B : mid);   /* bowed: spread */
			}
		/* the ensemble or chorus runs on (a few ms of tail, and its line kept flowing) */
		if (m == 1)
			solina_ensemble(c, (int)(c - CH), A, B);
		else if (m == 3)
			for (uint32_t i = 0; i < VSUB; i++) {
				A[i] += 0.7f * mid[i];
				B[i] += 0.7f * mid[i];
			}
		else if ((str_thin & 1) || cho_share)
			for (uint32_t i = 0; i < VSUB; i++)
				B[i] = A[i] = cho_share ? 0.7f * A[i] : A[i];   /* (no chorus of its own: one side, both ways) */
		else
			juno_chorus(c, (int)(c - CH), A, B);
		any = 1;
		break;
	}
	case GV_SUPER:
		for (int i = 0; i < 3; i++)
			if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f) {
				nv_render_saws(&c->v[i], (i & 1) ? B : A, LITE(c - CH) ? 2 : 1);
				any = 1;
			}
		break;
	case GV_RIBBON:
		if (alt_m[GV_RIBBON] >= 2) {
			for (int i = 0; i < (alt_m[GV_RIBBON] == 3 ? 3 : 1); i++)
				if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f) {
					nv_render(&c->v[i], A);
					any = 1;
				}
		} else if (c->v[0].amp > 0.0f || c->v[0].ainc > 0.0f) {
			nv_render_ribbon(&c->v[0], A);
			any = 1;
		}
		break;
	case GV_FUNK:
		if (c->v[0].amp > 0.0f || c->v[0].ainc > 0.0f) {
			nv_render_seq(&c->v[0], A);
			any = 1;
		}
		break;
	case GV_GLOW:
	case GV_SEQ:
#ifdef GL_HOST_DESCENTS
		if (gl_lean && c->voice == GV_GLOW && (alt_m[GV_GLOW] < 2 || (alt_m[GV_GLOW] == 2 && c->v[0].bend <= 0.0f && c->v[1].bend <= 0.0f && c->v[2].bend <= 0.0f))) {
			float ha[VSUB / 2], *hist = str_up_prev[c - CH][0];
			for (uint32_t i = 0; i < VSUB / 2u; i++)
				ha[i] = 0.0f;
			for (int i = 0; i < 3; i++)
				if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f) {
					nv_render_glow_half(&c->v[i], ha);
					any = 1;
				}
			if (any || hist[0] != 0.0f || hist[1] != 0.0f || hist[2] != 0.0f) {
				up2(ha, A, hist);
				any = 1;
			}
			break;
		}
#endif
		for (int i = 0; i < 3; i++)
			if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f) {
				if (c->voice == GV_GLOW && (alt_m[GV_GLOW] == 3 || (alt_m[GV_GLOW] == 2 && c->v[i].bend > 0.0f)))
					nv_render_glow3(&c->v[i], A);        /* (with breath in it) */
				else if (c->voice == GV_GLOW)
					nv_render_glow(&c->v[i], A);
				else
					nv_render_seq(&c->v[i], A);
				any = 1;
			}
		break;
	case GV_EP:
		for (int i = 0; i < 3; i++)
			if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f) {
				nv_render_ep(&c->v[i], A);
				any = 1;
			}
		break;
	case GV_SHIMMER:
		for (int i = 0; i < 4; i++)
			if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f) {
				nv_render_shimmer(&c->v[i], c->v[i].side ? B : A);
				any = 1;
			}
		break;
	case GV_GONG:
		for (int i = 0; i < 2; i++)
			if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f) {
				nv_render(&c->v[i], A);
				any = 1;
			}
		break;
	case GV_PIANO:
	case GV_MARIMBA:
	case GV_ARP:
	case GV_PIZZ:
	case GV_TAILS:
		for (int i = 0; i < 3; i++)
			if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f)
				{
				nv_render(&c->v[i], c->v[i].side ? B : A);
				any = 1;
			}
		break;
	case GV_DRONE:
		for (int i = 0; i < 2; i++)
			if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f)
				{
				nv_render(&c->v[i], c->v[i].side ? B : A);
				any = 1;
			}
		break;
	case GV_FLUTE:
		for (int k = 0; k < 3; k++) {
			nvoice *v = &c->v[k];
			if (!(v->amp > 0.0f || v->ainc > 0.0f))
				continue;
			any = 1;
			float *out = v->side ? B : A;
			uint32_t pc = v->pc, ic = v->ic;
			float amp = v->amp, ai = v->ainc, idx = v->idx, ii = v->iinc, fb = v->fb;
			for (uint32_t i = 0; i < VSUB; i++) {
				float o = sin_u(pc + (uint32_t)(int32_t)(fb * idx));
				fb = 0.5f * (fb + o);              /* the DX7's two-sample average */
				pc += ic;
				out[i] += o * amp;
				amp += ai;
				idx += ii;
			}
			v->pc = pc; v->amp = amp; v->idx = idx; v->fb = fb;
		}
		break;
	case GV_BASS: {
		nvoice *v = &c->v[0];
		if (!(v->amp > 0.0f || v->ainc > 0.0f))
			break;
		any = 1;
		/* the fundamental, the sub-octave (less as TONE rises) and, as AMB-1's bass has, a little
		 * of the octave above, so it carries on small speakers; 4 dB more than before */
		float sub = v->ratio, fund = 1.0f - 0.5f * sub;
		uint32_t pc = v->pc, pm = v->pm, ic = v->ic, im = v->im;
		float amp = v->amp * 1.6f, ai = v->ainc * 1.6f, idx = v->idx, ii = v->iinc, fb = v->fb;
		for (uint32_t i = 0; i < VSUB; i++) {
			float o = sin_u(pc + (uint32_t)(int32_t)(fb * idx));
			fb = o;
			A[i] += (o * fund + SIN[pm >> TBL_SHIFT] * (0.9f * sub) + SIN[(pc << 1) >> TBL_SHIFT] * 0.15f) * amp;
			pc += ic;
			pm += im;
			amp += ai;
			idx += ii;
		}
		amp *= 1.0f / 1.6f;
		v->pc = pc; v->pm = pm; v->amp = amp; v->idx = idx; v->fb = fb;
		break;
	}
	case GV_LITEKIT:
		any = lk_render(c, A, B);
		break;
	case GV_PERC:
		any = perc_render(c, A);
		break;
	case GV_MBOX:
		any = mbox_render(c, A, B);
		break;
	case GV_BREATH:
		any = breath_render(c, A);
		break;
	case GV_CHIP:
		any = chip_render(c, A);
		break;
	case GV_ORGAN:
	case GV_CHOIR:
		any = c->voice == GV_CHOIR && gg_vox_on((int)(c - CH)) ? vox_render(c, A, B) : held_render(c, A, B);
		break;
	case GV_GRAINS:
		any = grains_render(c, A, B);
		break;
#ifdef TN_HITS
	case GV_TINY: case GV_TINY_BAR: case GV_TINY_BELL: case GV_TINY_IRON: case GV_TINY_STRING: case GV_TINY_LOW: case GV_TINY_TRI: case GV_TINY_DROP:
	case GV_TINY_BREATH: case GV_TINY_BEADS: case GV_TINY_CLANK: case GV_TINY_CHIP: case GV_TINY_RUNG: case GV_TINY_GENDY: case GV_CAUGHT: case GV_CAUGHTKIT:
		any = hits_render(c, A);
		break;
#endif
	case GV_HAZE:
		any = haze_render(c, A, B);
		break;
	case GV_TRUMPET:
	case GV_SAX:
		any = horn_render(c, A);
		break;
	case GV_TIMPANI:
		any = timp_render(c, A);
		break;
	case GV_CELLO:
		any = cello_render(c, A, (int)(c - CH));
		break;
	case GV_UPRIGHT:
		any = upright_render(c, A);
		break;
	case GV_VIBES:
		any = vibes_render(c, A, B);
		break;
	case GV_BRUSH:
		any = br_render(c, A, B);
		break;
	case GV_RHODES:
		any = rhodes_render(c, A, B);
		break;
	case GV_GUITAR:
		any = guitar_render(c, A, B);
		break;
	case GV_PROPHET:
		any = prophet_render(c, A, B);
		break;
	case GV_KALIMBA:
	case GV_HARP:
	case GV_HARPSI:
	case GV_KOTO:
		if (c->voice == GV_HARP && alt_m[GV_HARP] == 3)
			for (int i = 0; i < 4; i++)
				if (c->v[i].amp > 0.0f || c->v[i].ainc > 0.0f) {
					nv_render(&c->v[i], c->v[i].side ? B : A);
					any = 1;
				}
#ifdef GL_KS_FIXED
		int32_t ks_sum[2][VSUB];
		int ks_any = 0;
#endif
		for (int k = 0, nk = ks_count(c->voice); k < nk; k++) {
			int len = c->ks_len[k];
			if (!len)
				continue;
			any = 1;
			int16_t *b = KS_OF(c) + k * (KS_BUF / nk);
			int i = c->ks_i[k];
			float g = c->ks_g[k] * (1.0f / 16000.0f), a = c->ks_a[k], na = 1.0f - a;
			float *out = (k & 1) ? B : A;
			uint32_t n = 0;
			if (c->ks_fill[k]) {
				float ea = c->ks_ea[k], lp = c->ks_elp[k], lp2 = c->ks_elp2[k], vel = c->ks_vel[k];
				uint32_t m = c->ks_fill[k] < VSUB ? c->ks_fill[k] : VSUB;
				/* the koto's nail through a second pole: one pole let a burst of noise near the
				 * top through, a click at every pluck (the device's click count, Koto Rain) */
				const int two = c->voice == GV_KOTO;
				const int shaped = c->ks_hold[k] < 0.0f;
				const int at = len - (int)c->ks_fill[k];
#ifdef GL_HOST_DESCENTS
				static uint32_t own = 77u;           /* (dice of its own: the other lines are what they were with the sequencer) */
				const uint32_t dice = rng;
				if (seq_harp >= 0)
					rng = own;
#endif
				for (; n < m; n++) {
					float src = rnd() * 2.0f - 1.0f;     /* (drawn even when shaped: the dice stay in step) */
					if (shaped) {                        /* the string pulled at a seventh of its length */
						float q = (float)(at + (int)n) / (float)len, fsh = -c->ks_hold[k];
						float sh = (q < 0.14f ? q * (1.0f / 0.14f) : (1.0f - q) * (1.0f / 0.86f)) * 2.0f - 1.0f;
						src = fsh > 0.995f ? sh : ((1.0f - fsh) * src + fsh * 0.225f * sh) *
						      (1.0f + 0.8f * fsh * (1.0f - fsh) * 4.0f);   /* (a blend, kept as loud) */
					}
					lp += ea * (src - lp);
					float x = lp * vel;                      /* the string's units: 1.0 = 16000 */
					if (two) {
						lp2 += ea * (lp - lp2);
						x = lp2 * vel * KOTO_COMP;
					}
#ifdef GL_HOST_NAIL
					else if (harp_nail > 0.0f && c->voice == GV_HARP) {
						lp2 += ea * (lp - lp2);
						x += harp_nail * (lp2 * vel * KOTO_COMP - x);
					}
#endif
					b[i] = (int16_t)(x * 16000.0f);
					out[n] += x * 1.8f;
					i = i + 1 == len ? 0 : i + 1;
				}
#ifdef GL_HOST_DESCENTS
				if (seq_harp >= 0) {
					own = rng;
					rng = dice;
				}
#endif
				c->ks_elp[k] = lp;
				c->ks_elp2[k] = lp2;
				c->ks_fill[k] = (uint16_t)(c->ks_fill[k] - m);
			}
#ifdef GL_KS_FIXED
			if (c->voice != GV_KALIMBA) {
				if (!ks_any) {
					memset(ks_sum, 0, sizeof ks_sum);
					ks_any = 1;
				}
				i = ks_ring(c, k, b, i, len, ks_sum[k & 1] + n, VSUB - n,
				            c->voice == GV_KOTO ? P.ch[(int)(c - CH)][CP_CHAR] :
#ifdef GL_HOST_NAIL
				            c->voice == GV_HARP ? 0.3f * harp_nail :
#endif
				            0.0f);
				n = VSUB;
			}
#endif
			float y = (float)b[i];                     /* carried: one load per sample */
			if (c->voice != GV_KALIMBA) {              /* tuned: the all-pass in the loop */
				float cc = c->ks_c[k], x1 = c->ks_x1[k], y1 = c->ks_y1[k];
				/* the koto's bridge (glag_new.h): one side of the string's swing flattened while
				 * it rings loud, a buzz that fades with it (CHARACTER: koto .. sitar) */
				const float bz = c->voice == GV_KOTO ? P.ch[(int)(c - CH)][CP_CHAR] : 0.0f;
				const float blim = 0.5f - 0.42f * bz;           /* (in the loop's units: 1.0 = full) */
				for (; n < VSUB; n++) {
					int j = i + 1 == len ? 0 : i + 1;
					float yj = (float)b[j];
					float nx = (a * y + na * yj) * g;
					float ap = cc * (nx - y1) + x1;
					if (bz > 0.0f && ap < -blim)
						ap = -blim + (ap + blim) * 0.3f;
					x1 = nx;
					y1 = ap;
					b[i] = (int16_t)(ap * 16000.0f);
					y = yj;
					i = j;
					out[n] += ap * 1.8f;
				}
				c->ks_x1[k] = x1;
				c->ks_y1[k] = y1;
			}
			for (; n < VSUB; n++) {
				int j = i + 1 == len ? 0 : i + 1;
				float yj = (float)b[j];
				float nx = (a * y + na * yj) * g;
				b[i] = (int16_t)(nx * 16000.0f);
				y = yj;
				i = j;
				out[n] += nx * 1.8f;
			}
			c->ks_i[k] = (uint16_t)i;
			/* the string's level, estimated once per block (its filter only makes it quieter
			 * sooner): below -70 dB it stops costing anything */
			c->ks_env[k] *= c->ks_kd[k];
			if (!c->ks_fill[k] && c->ks_env[k] < 0.0003f)
				c->ks_len[k] = 0;
		}
#ifdef GL_KS_FIXED
		if (ks_any)
			for (uint32_t n = 0; n < VSUB; n++) {
				A[n] += (float)ks_sum[0][n] * (1.8f / (16000.0f * 1024.0f));
				B[n] += (float)ks_sum[1][n] * (1.8f / (16000.0f * 1024.0f));
			}
#endif
		break;
	default:
		break;
	}
	return any;
}

/* ================================================================ effects */

/* ---- the space (echo and reverbs) is in glag_space.h, included after the distortion ---- */

static inline int16_t to16(float x)
{
	x *= 16384.0f;
#if defined(__ARM_ARCH) && defined(__ARM_FEATURE_SAT)
	return (int16_t)__builtin_arm_ssat((int32_t)x, 16);    /* VCVT saturates, SSAT clamps */
#else
	return (int16_t)(x > 32767.0f ? 32767.0f : x < -32767.0f ? -32767.0f : x);
#endif
}
static inline float from16(int16_t v) { return (float)v * (1.0f / 16384.0f); }

/* ---- DJ filter: TPT state-variable, stereo ---- */
static float svf_s[2][2], svf_a1, svf_a2, svf_a3, svf_k = 1.2f;
static float svf_mode;                         /* <0 low-pass, >0 high-pass, 0 through */
static float filt_v = 0.5f, filt_tgt = 0.5f;   /* the DJ filter's place as it glides, and where to */
static float svf_mix, svf_tap;                 /* how much of it is heard (0..1); the side its taps follow */
static uint8_t filt_snap = 1;                  /* a fresh start: straight there, as the renders always were */
static float dc_x[2], dc_y[2];                 /* DC blocker (feedback FM leaves an offset) */

static void filter_setup(float v)
{
	float fc;
	if (v < 0.47f) {
		fc = 18000.0f * fexp2(-(0.47f - v) / 0.47f * 9.0f);
		svf_mode = -1.0f;
	} else if (v > 0.53f) {
		fc = 18.0f * fexp2((v - 0.53f) / 0.47f * 9.6f);
		svf_mode = 1.0f;
	} else {
		fc = 18000.0f;
		svf_mode = 0.0f;
	}
	/* g = tan(pi fc / SR), from the sine table */
	uint32_t ph = (uint32_t)(fc * (0.5f / GL_SR) * 4294967296.0f);
	float g = sin_u(ph) / sin_u(ph + 0x40000000u);
	svf_k = svf_mode < 0.0f ? 1.1f : 1.3f;
	svf_a1 = 1.0f / (1.0f + g * (g + svf_k));
	svf_a2 = g * svf_a1;
	svf_a3 = g * svf_a2;
}

/* derived from the patch when it changes, not every millisecond (see derive()) */
static float d_drift = 60.0f;
static float k_freeze;
static void derive(void);
static void space_init(void);
static void space_settle(void);

/* ================================================================ main thread API */

void gl_init(uint32_t seed)
{
	kit_r2 ^= seed * 2654435761u;                 /* (the Kit's second dice: each seed its own) */
#ifndef GL_SIN_FLASH
	for (int i = 0; i <= TBL; i++) {
		/* sine without libm: a short Taylor series per point, then exact quarter symmetry */
		float x = (float)(i % (TBL / 2)) * (6.2831853f / TBL);
		float y = x > 1.5707963f ? 3.1415927f - x : x, y2 = y * y;
		float s = y * (1.0f - y2 / 6.0f * (1.0f - y2 / 20.0f * (1.0f - y2 / 42.0f * (1.0f - y2 / 72.0f * (1.0f - y2 / 110.0f)))));
		SIN[i] = (i % TBL) < TBL / 2 ? s : -s;
	}
	SIN[TBL] = SIN[0];
#endif
	rng = seed ? seed : 0x9E3779B9u;
	gl_piece(0, &P);
	post_buf[0] = post_buf[1] = P;
	space_init();
	mode_cur = root_cur = -1;
	chord_deg = 0;
	prog_i = prog_bars = 0;
	tide_reset();
	harmony_update();
	chord_build();
	chord_pending = 0;
	for (int c = 0; c < GL_NCH; c++) {
		chan_reset(&CH[c], P.voice[c]);
		if (CH[c].voice == GV_BELLS)
			bells_fill(&CH[c], c);
	}
	derive();
	space_settle();                        /* the tape at its length: no slide at the start */
	kit_boot_mark();                       /* (the Kit's dice as power-on leaves them, for each fresh start) */
#ifdef TN_HITS
	hits_init(seed);
#endif
}

void gl_crank(void) { cmd_crank++; }

void gl_inst_fade(float g) { inst_fade = g < 0.0f ? 0.0f : g > 1.0f ? 1.0f : g; }
void gl_room_lock(int type) { room_lock = (int8_t)(type < 0 ? -1 : type % GR_COUNT); }
void gl_fresh(uint32_t seed)
{
	cmd_fresh_seed = seed;
	cmd_fresh_keep = 0;
	cmd_fresh++;
}
/* the same, but the echo and the reverb left as they are, ringing on into the next piece */
void gl_fresh_keep(uint32_t seed)
{
	cmd_fresh_seed = seed;
	cmd_fresh_keep = 1;
	cmd_fresh++;
}

void gl_post_patch(const gl_patch *p)
{
	uint32_t s = post_seq + 1u;
	post_buf[s & 1u] = *p;
	BARRIER();
	post_seq = s;
}
void gl_play(int on) { cmd_play = (uint8_t)(on != 0); }
void gl_freeze(int on) { cmd_freeze = (uint8_t)(on != 0); }
void gl_slow(int on) { cmd_slow = (uint8_t)(on != 0); }
void gl_next_chord(void) { cmd_next++; }
void gl_panic(void) { cmd_panic++; }

/* ================================================================ distortion
 * Five cheap waveshapers, a few operations a sample each. Driven harder at each amount, then
 * brought back down so a step changes the colour more than the loudness. */
const char *const GL_DIST_NAME[GD_COUNT] = {"Chebyshev", "Overdrive", "Fuzz", "XOR"};
static volatile uint8_t cmd_dist_type, cmd_dist_amt, cmd_dist_post;
void gl_dist(int type, int amount, int post)
{
	cmd_dist_type = (uint8_t)((unsigned)type < GD_COUNT ? type : 0);
	cmd_dist_amt = (uint8_t)(amount < 0 ? 0 : amount > 4 ? 4 : amount);
	cmd_dist_post = (uint8_t)(post < 0 ? 0 : post > 3 ? 3 : post);
}

static struct {
	uint8_t type, amt, post;
	float g, mix, mk;          /* drive, how much of the shaped signal, make-up gain */
	int32_t prev[10];          /* XOR: the last crushed sample per path (L, R, echo, reverb, wet L, wet R, the drums' four) */
	float env[10];             /* Chebyshev: each path's level */
	float c2, c3;              /* Chebyshev: how much octave (T2) and twelfth (T3) */
} dist;

static void dist_setup(void)
{
	static const float DRIVE[GD_COUNT][4] = {
		{1.2f, 1.6f, 2.2f, 3.0f},      /* Chebyshev: T2 and T3 harmonics growing */
		{2.0f, 3.5f, 6.0f, 11.0f},     /* overdrive: soft saturation */
		{3.0f, 6.0f, 12.0f, 25.0f},    /* fuzz: biased hard clip */
		{1.0f, 1.0f, 1.0f, 1.0f},      /* XOR: crushed and XORed bits */
	};
	static const float MAKEUP[GD_COUNT][4] = {
		{1.209f, 1.524f, 1.677f, 1.446f},
		{0.42f, 0.307f, 0.238f, 0.188f},
		{0.162f, 0.111f, 0.093f, 0.087f},
		{1.333f, 1.952f, 2.26f, 1.839f},
	};
	dist.type = cmd_dist_type;
	dist.amt = cmd_dist_amt;
	dist.post = cmd_dist_post;
	fm_dist = FM_CAP - (dist.amt ? FM_DIST_CUT : 0);
	fm_cap = fm_dist < gov_cap ? fm_dist : gov_cap;
	static const float C2[4] = {0.12f, 0.22f, 0.35f, 0.5f}, C3[4] = {0.15f, 0.3f, 0.5f, 0.75f};
	if (dist.amt) {
		dist.c2 = C2[dist.amt - 1];
		dist.c3 = C3[dist.amt - 1];
		dist.g = DRIVE[dist.type][dist.amt - 1];
		dist.mk = MAKEUP[dist.type][dist.amt - 1];
		dist.mix = 0.35f + 0.65f * (float)dist.amt * 0.25f;
	}
}

/* shape a buffer in place; `path` keeps each signal's own memory (L, R, echo, reverb). One
 * loop per type with everything in locals: the type is decided once per buffer, not per sample. */
static void dist_block(float *x, uint32_t n, int path)
{
	const float mk = dist.mk, g = dist.g;
	switch (dist.type) {
	case GD_CHEBYSHEV: {
		/* A harmonic exciter: the signal is brought to full scale by its own level (T_n makes
		 * clean harmonics only there), T2 adds the octave and T3 the twelfth, and the level is
		 * put back. T2's offset is taken out by the output's high-pass. */
		/* c2 T2(u) + c3 T3(u) = 4 c3 u^3 + 2 c2 u^2 - 3 c3 u - c2, in Horner form */
		/* the level first, so the signal never passes full scale (that would be a hard clip):
		 * this block's peak, or the last level falling over ~50 ms, whichever is higher */
		float pk = 0.0f;
		for (uint32_t i = 0; i < n; i++) {
			float a = x[i] > 0.0f ? x[i] : -x[i];
			pk = a > pk ? a : pk;
		}
		float d = dist.env[path] * 0.98f, e = pk > d ? pk : d;
		dist.env[path] = e;
		if (e < 0.0005f)
			break;                                      /* silence: nothing to excite */
		const float inv = 1.0f / e;
		const float pa = 4.0f * dist.c3 * mk, pb = 2.0f * dist.c2 * mk, pc = -3.0f * dist.c3 * mk, pd = -dist.c2 * mk;
		for (uint32_t i = 0; i < n; i++) {
			float v = x[i], u = v * inv;
			x[i] = v * mk + e * (((pa * u + pb) * u + pc) * u + pd);
		}
		break;
	}
	case GD_OVERDRIVE: {
		const float k = mk * 1.6f;
		for (uint32_t i = 0; i < n; i++) {
			float v = x[i] * g;
			x[i] = v / (1.0f + (v > 0.0f ? v : -v)) * k;
		}
		break;
	}
	case GD_FUZZ: {
		const float k = mk * 2.2f;
		for (uint32_t i = 0; i < n; i++)                /* biased: uneven halves, a buzz */
			x[i] = (clampf(x[i] * g + 0.15f, -0.55f, 0.85f) - 0.15f) * k;
		break;
	}
	default: {
		/* crush to fewer bits, then XOR with the last crushed sample shifted down */
		static const uint8_t BITS[4] = {11, 9, 7, 5};
		static const float XMIX[4] = {0.2f, 0.4f, 0.65f, 0.9f};
		const int sh = 16 - BITS[dist.amt - 1];
		const float xm = XMIX[dist.amt - 1];
		const float wet = xm * mk * (1.0f / 32768.0f) * (float)(1 << sh), dk = (1.0f - xm) * mk;
		int32_t prev = dist.prev[path];
		for (uint32_t i = 0; i < n; i++) {
			int32_t q = (int32_t)(clampf(x[i], -1.0f, 1.0f) * 32767.0f) >> sh;
			int32_t y = q ^ (prev >> 1);
			prev = q;
			x[i] = x[i] * dk + (float)y * wet;
		}
		dist.prev[path] = prev;
		break;
	}
	}
}

/* the duck (above gl_load): which channel goes, and whether the last to go may come back */
static int duck_fading(void)
{
	for (int c = 0; c < GL_NCH; c++)
		if (duck_g[c] != ((duck_mask >> c) & 1u ? 0.0f : 1.0f))
			return 1;
	return 0;
}
static void duck_gov(void)
{
	int on = 0;
	for (int c = 0; c < GL_NCH; c++)
		on += !((duck_mask >> c) & 1u) && lvl_ch[c] > 0.0f;
	if (gov_lean >= 2 && gov_avg > 0.97f && on > 1 && !duck_fading()) {
		if (++duck_hot >= 50u) {                  /* 0.1 s of it */
			duck_hot = 0;
			duck_calm = 0;
			int best = -1;
			for (int c = 0; c < GL_NCH; c++)
				if (!((duck_mask >> c) & 1u) && lvl_ch[c] > 0.0f &&
				    (best < 0 || GL_VCOST[CH[c].voice] > GL_VCOST[CH[best].voice]))
					best = c;
			duck_mask |= (uint8_t)(1u << best);
			duck_order[duck_n++] = (uint8_t)best;
			if (duck_strike[best] < 4)
				duck_strike[best]++;
			CHK(chk.ducks++);
		}
	} else if (duck_hot)
		duck_hot--;
	if (duck_n && gov_avg < 0.80f && !duck_fading()) {
		const int c = duck_order[duck_n - 1];
		if (++duck_calm >= (1500u << (duck_strike[c] - 1u))) {   /* 3 s, 6, 12, 24 */
			duck_calm = 0;
			/* only if it fits: its cost, as a share of the block (the model's half-points, x1.3 on hardware) */
			if (gov_avg + (float)GL_VCOST[CH[c].voice] * 0.0065f < 0.88f) {
				duck_mask &= (uint8_t)~(1u << c);
				duck_n--;
			}
		}
	} else
		duck_calm = 0;
#ifdef GL_PROF
	chk.duck_max = duck_n > chk.duck_max ? duck_n : chk.duck_max;
#endif
}
/* a new voice on a channel: whatever its last voice did, it starts afresh */
static void duck_clear(int c)
{
	if (!((duck_mask >> c) & 1u)) {
		duck_strike[c] = 0;
		return;
	}
	duck_mask &= (uint8_t)~(1u << c);
	duck_strike[c] = 0;
	int k = 0;
	for (int i = 0; i < duck_n; i++)
		if (duck_order[i] != c)
			duck_order[k++] = duck_order[i];
	duck_n = (uint8_t)k;
}
int gl_ducked(void) { return duck_mask; }
void gl_duck_reset(void)
{
	duck_mask = duck_n = 0;
	duck_hot = 0;
	duck_calm = 0;
	for (int c = 0; c < GL_NCH; c++)
		duck_strike[c] = 0;
}

static void reverse_block(float *WL, float *WR, uint32_t n);
#include "glag_space.h"

/* ================================================================ render */


static void derive(void)
{
	const float dt = (float)GL_SUB / GL_SR;
	float bpm = gl_tempo_bpm(P.g[GP_TEMPO]);
	d_drift = expmap(1.0f - P.g[GP_DRIFT], 10.0f, 240.0f);
	space_derive(bpm);
	k_freeze = 1.0f - dcoef(0.08f, dt);
	filt_tgt = P.g[GP_FILTER];                     /* (glided to, a millisecond at a time: gl_render) */
	if (filt_snap) {
		filt_v = filt_tgt;
		filter_setup(filt_v);
		svf_mix = svf_mode != 0.0f ? 1.0f : 0.0f;
		svf_tap = svf_mode;
	}
}

static void macro_tick(float dt)
{
	static uint8_t was_on[GL_NCH];
	for (int c = 0; c < GL_NCH; c++) {
		const uint8_t *w = MW[CH[c].voice];
		float d = mac_depth[c];
		if (d <= 0.0f) {                      /* off: put the controls back once, then cost nothing */
			if (was_on[c]) {
				for (int p = 0; p < GL_NCP; p++)
					P.ch[c][p] = Pb.ch[c][p];
				was_on[c] = 0;
			}
#ifndef GL_HOST_SMALL                     /* (a channel that needs no Kit isn't given one for this) */
			CH[c].kt.morph = 0.0f;
#endif
			continue;
		}
		was_on[c] = 1;
		if (mac_shape[c] == 1) {
			/* steps: a new value for each on every bar, jumped to (a few ms of smoothing) */
			static uint32_t bar_seen[GL_NCH];
			if (step_n / 16u != bar_seen[c]) {
				bar_seen[c] = step_n / 16u;
				mac_to[c][0] = 2.0f * rnd() - 1.0f;
				mac_to[c][1] = 2.0f * rnd() - 1.0f;
			}
			for (int k = 0; k < 2; k++)
				mac_u[c][k] += (mac_to[c][k] - mac_u[c][k]) * 0.2f;
		} else if (mac_shape[c] == 2) {
			/* a long rise: from the bottom to the top over six glides, then back down in one */
			for (int k = 0; k < 2; k++) {
				mac_ph[c][k] += dt / (mac_period[c] * mac_pmul[c] * 7.0f * (k ? 1.1f : 1.0f));
				mac_ph[c][k] -= mac_ph[c][k] >= 1.0f ? 1.0f : 0.0f;
				float x = mac_ph[c][k] * 7.0f / 6.0f;
				mac_u[c][k] = x <= 1.0f ? -1.0f + 2.0f * x * x : 1.0f - 2.0f * (x - 1.0f) * 6.0f;
			}
		} else
		for (int k = 0; k < 2; k++) {
			/* a cosine glide from one random value to the next, once per (slightly uneven) period */
			mac_ph[c][k] += dt / (mac_period[c] * mac_pmul[c] * (k ? 1.37f : 1.0f));
			if (mac_ph[c][k] >= 1.0f) {
				mac_ph[c][k] -= 1.0f;
				mac_from[c][k] = mac_to[c][k];
				mac_to[c][k] = 2.0f * rnd() - 1.0f;
			}
			float x = 0.5f - 0.5f * sin_u((uint32_t)(mac_ph[c][k] * 2147483648.0f) + 0x40000000u);
			mac_u[c][k] = mac_from[c][k] + (mac_to[c][k] - mac_from[c][k]) * x;
		}
		float u1 = mac_u[c][0], u2 = mac_u[c][1];
		if (CH[c].voice == GV_KIT) {         /* the Kit: one movement (glag_kit.h) */
			kit_macro(c, d, u1);
			continue;
		}
		d *= 1.0f + d;                       /* gentle at the first steps, twice as wide at full */
		P.ch[c][CP_TONE] = clampf(Pb.ch[c][CP_TONE] + d * w[0] * 0.006f * u1, 0.0f, 1.0f);
		if (CH[c].voice == GV_PULSE) {
			/* its Character is two things: rings (lower half) or the 4/4 grid (upper), and the
			 * swing within each. The macro stays in the half it found and only swings it, gently
			 * until the last step (the depth squared): a beat that shuffles only when you ask */
			float b = Pb.ch[c][CP_CHAR], lo = b <= 0.5f ? 0.0f : 0.51f, hi = b <= 0.5f ? 0.5f : 1.0f;
			P.ch[c][CP_CHAR] = clampf(b + d * mac_depth[c] * w[1] * 0.005f * u2, lo, hi);
		} else
			P.ch[c][CP_CHAR] = clampf(Pb.ch[c][CP_CHAR] + d * w[1] * 0.007f * u2, 0.0f, 1.0f);
		P.ch[c][CP_LENGTH] = clampf(Pb.ch[c][CP_LENGTH] + d * w[4] * 0.005f * u2, 0.0f, 1.0f);
		P.ch[c][CP_ACTIVITY] = clampf(Pb.ch[c][CP_ACTIVITY] + d * w[5] * 0.005f * u1, 0.0f, 1.0f);
		mac_trem_ph[c] += dt * (3.0f + 2.0f * u2);   /* 1..5 Hz, wandering */
		if (mac_trem_ph[c] >= 1.0f)
			mac_trem_ph[c] -= 1.0f;
	}
}
static inline float macro_trem(int c)
{
	if (mac_depth[c] <= 0.0f)
		return 1.0f;
	float d = mac_depth[c] * (1.0f + mac_depth[c]) * 0.5f;
	float t = d * MW[CH[c].voice][2] * 0.01f;
	return 1.0f - t * 0.5f * (1.0f + sin_u((uint32_t)(mac_trem_ph[c] * 4294967295.0f)));
}

#include "glag_play.h"
#ifdef GL_DEMO_PIECES
#include "glag_wm.h"
#include "glag_xp.h"
#else
static void wm_fresh(void) {}
static void xp_fresh(void) {}
#endif

/* which channels play light (above, LITE): past the budget (the same 68 model points shuffle keeps
 * to, about 88 % of the device) the voice that saves most goes light first, then the next, until
 * the estimate fits or none is left that can. LITE_SAVE: what each saves, in half-points */
static const uint8_t LITE_SAVE[GV_COUNT] = {[GV_STRINGS] = 9, [GV_SUPER] = 4};   /* (measured: 4.6, 2.2) */
#define LITE_BUDGET 68.0f
static void lite_update(void)
{
	uint8_t m = 0;
	if (lite_mode == 2) {
		for (int c = 0; c < GL_NCH; c++)
			if (P.voice[c] < GV_COUNT && LITE_SAVE[P.voice[c]])
				m |= (uint8_t)(1u << c);
	} else if (lite_mode == 0) {
		float est = gl_cost_est(&P, dist.amt, W.tex, W.pump > 0.0f);
		while (est > LITE_BUDGET) {
			int best = -1;
			for (int c = 0; c < GL_NCH; c++)
				if (!((m >> c) & 1u) && P.voice[c] < GV_COUNT && LITE_SAVE[P.voice[c]] &&
				    P.ch[c][CP_LEVEL] > 0.01f && (best < 0 || LITE_SAVE[P.voice[c]] > LITE_SAVE[P.voice[best]]))
					best = c;
			if (best < 0)
				break;
			m |= (uint8_t)(1u << best);
			est -= 0.5f * (float)LITE_SAVE[P.voice[best]];
		}
	}
	lite_mask = m;
}

/* one sixteenth of the clock: the bar's chord, every channel's step (play: 1; 2, the crank's,
 * leaves the drums out: they add little to a frozen space and a tap on a hat is only a click) */
#ifdef GL_NOTE_TRACE
uint8_t tr_in_clock;                          /* (the test build's: a note traced inside the clock's step) */
#endif
static void clock_step(int play)
{
	blk_since_step = 0;
#ifdef GL_NOTE_TRACE
	tr_in_clock = 1;
#endif
#ifdef GL_PROF
	if (notes_fired - chk_nf0 > chk.step_notes_max)
		chk.step_notes_max = notes_fired - chk_nf0;     /* (the step before's, crank included) */
	chk_nf0 = notes_fired;
#endif
	step_nf0 = notes_fired;
	if ((step_n & 15) == 0 && tide_x)
		tide_bar();
	if ((step_n & 15) == 0 && d_push) {       /* (D: the chord came early; this bar is its first) */
		d_push = 0;
		prog_bars = 0;
	} else if (WM_BAR0 && prog_x && step_n && ++prog_bars >= prog_bars_of()) {
		prog_bars = 0;                        /* the progression: its chord's bars are up */
		chord_pending = 2;
	}
	if (ph_d && prog_x && !d_push && step_n >= 16 && (cp2_on ? f2_push_due() : prog_bars + 1 >= prog_bars_of())) {
		/* D: the change pushed, an eighth early a third of the time, else a sixteenth now and then
		 * (City Pop II: into the next section too, its first chord early) */
		const int s = (int)(step_n & 15);
		if ((s == 14 && rnd() < 0.35f) || (s == 15 && rnd() < 0.25f)) {
			d_push = 1;
			if (cp2_on && f2_push_due() == 2)
				f2_switch_early();
			else
				chord_next();
		}
	}
	if (cp2_on)
		cp2_tick();                           /* City Pop II: the song's form */
#ifdef GL_DEMO_PIECES
	if (wm_sf && play)
		wm_clock();                           /* (World II: the song's form) */
#endif
	if (WM_BAR0 && chord_pending == 2) {   /* drifted: on the bar (the world pieces: on their cycle) */
		chord_pending = 0;
		chord_next();
	}
	if (play)
		for (int c = 0; c < GL_NCH; c++)
			if (!CH[c].fading && !cp2_mute[c] && XC_PLAYS(c) && !(play == 2 && (CH[c].voice == GV_PULSE || CH[c].voice == GV_KIT))) {
				/* its time division: every step, or one in 2, 3 or 4, its patterns spread out */
				uint32_t dv = GL_CHX_DIV(P.chx[c]) + 1u;
				if (step_n % dv == 0u) {
					if (midi_live(c))
						;                                   /* MIDI plays it */
					else if (arp_live(c))
						arp_step(&CH[c], c, step_n / dv);   /* arp mode plays it */
					else
						chan_step(&CH[c], c, step_n / dv);
				}
			}
	if (play == 1)
		pump_step(step_n);                    /* Playworld's pump on its own clock */
	answer_tick();                            /* (Answer: nothing while none is waiting) */
	if ((step_n & 15u) == 0u)
		arp_bar();                            /* arp mode on or off: on the bar */
	if (ph_d && play == 1) {
		/* D: the odd bars, between a minute and three in, on a phrase's fourth bar, now and then (at
		 * most twice, twenty bars apart): 7/8 (the bar's last eighth left out), two of 3/4 (its last
		 * beat), 5/4 (its last beat played twice), two of 7/8 */
		const int s = (int)(step_n & 15);
		if (s == 0 && !cp2_on) {                 /* (City Pop II: its form places its one odd bar) */
			if (d_odd_left)
				d_odd_left--;
			if (!d_odd_left) {
				d_odd = 0;
				if ((d_bar & 3u) == 3u && d_bar >= 23 && d_bar <= 75 && d_odd_done < 2 && d_bar >= d_odd_at && rnd() < 0.22f) {
					static const uint8_t BARS[4] = {1, 2, 1, 2};
					d_odd = (uint8_t)(1 + rndi(4));
					d_odd_left = BARS[d_odd - 1];
					d_odd_done++;
					d_odd_at = (uint16_t)(d_bar + 20);
				}
			}
			d_rep = 0;
			d_bar++;
		}
		if ((d_odd == 1 || d_odd == 4) && s == 13)
			step_n += 2;                      /* 7/8 */
		else if (d_odd == 2 && s == 11)
			step_n += 4;                      /* 3/4 */
		else if (d_odd == 3 && s == 15 && !d_rep) {
			d_rep = 1;                        /* 5/4 */
			step_n -= 4;
		} else if (d_odd == 5 && s == 7)
			step_n += 8;                      /* 2/4 (City Pop II's surprise) */
	}
	step_n++;
#ifdef GL_NOTE_TRACE
	tr_in_clock = 0;
#endif
#ifdef GL_NOTE_LOG
	if (nl_on && nl_sn < NL_STEPS)
		nl_st[nl_sn++] = nl_clock;                     /* (the lab's note log: when each step fell) */
#endif
}

static void control(float dt)
{
	uint32_t s = post_seq;
#ifdef GL_DEMO_PIECES
	if (wm_x)
		wm_tick(dt);                          /* (the world pieces: notes waiting, the tempo's creep) */
	if (xp_x)
		xp_tick(dt);                          /* (the outer album: its clock, its sections, its devices) */
#endif
	if (blk_since_step < 255)
		blk_since_step++;
	if (cmd_fresh != seen_fresh) {
		/* the album: this piece from its start, exactly as rendered: the state of power-on with
		 * this seed (piece 1 loaded, its chord built, every channel reset, the space emptied),
		 * then the posted piece taken on top of it, as the renders take theirs */
		seen_fresh = cmd_fresh;
		filt_snap = 1;
		rng = cmd_fresh_seed ? cmd_fresh_seed : 0x9E3779B9u;
		step_n = 0;
		step_acc = 0.0f;
		d_push = d_odd = d_odd_left = d_rep = d_odd_done = 0;
		d_bar = d_odd_at = 0;
		f2_reset();
		chord_timer = 0.0f;
		chord_moves = 0;
		key_off = 0;
		mode_swap = 0;
		speed = 1.0f;
		arc = 0.0f;
		lfo_vib = lfo_trem = lfo_arc1 = lfo_arc2 = 0;
		for (int c = 0; c < GL_NCH; c++)
			for (int k = 0; k < 2; k++)
				mac_ph[c][k] = mac_from[c][k] = mac_to[c][k] = mac_u[c][k] = 0.0f;
		const int keep = cmd_fresh_keep;
		uint8_t sp_was[GL_NSP];
		float dl_was = P.g[GP_DELAY], rv_was = P.g[GP_REVERB];
		for (int k = 0; k < GL_NSP; k++)
			sp_was[k] = P.space[k];
		{
			const uint8_t sx = scale_x, px = prog_x, tx = tide_x, pp = ph_piece, pd = ph_d;   /* (the posted piece's scale, progression, tide and manner, kept across this reset) */
			const uint8_t gx = gg_x, gf = gg_f, wx = wm_x, xx = xp_x;
			const uint8_t c2 = cp2_on, c2f = cp2_fretless, c2d = cp2_disco, c2p = cp2_pc, c2m = cp2_epm;
			const float rx = room_x, ex = echo_x;
			const uint8_t epc = esh_pc;
#ifdef GL_DEMO_PIECES
			const uint8_t wsf = wm_sf;                /* (World II: the piece's songs, its fuzz) */
			float wfz[GL_NCH];
			for (int c = 0; c < GL_NCH; c++)
				wfz[c] = wm_fz[c];
#endif
			gl_piece(0, &P);
#ifdef GL_DEMO_PIECES
			wm_sf = wsf;
			for (int c = 0; c < GL_NCH; c++)
				wm_fz[c] = wfz[c];
#endif
			scale_x = sx;
			prog_x = px;
			tide_x = tx;
			ph_piece = pp;
			ph_d = pd;
			cp2_on = c2;
			cp2_fretless = c2f;
			cp2_disco = c2d;
			cp2_pc = c2p;
			cp2_epm = c2m;
			room_x = rx;
			echo_x = ex;
			esh_pc = epc;
			gg_x = gx;
			gg_f = gf;
			wm_x = wx;
			xp_x = xx;
		}
		gg_key = 0;                               /* (the giallo and girl-group pieces from their first round) */
		gg_rounds = gg_chorus = 0;
		gg_fresh();
		wm_fresh();                               /* (the world pieces: their cycle from its start) */
		xp_fresh();                               /* (the outer album: the piece from its start) */
		if (keep) {                               /* the space as it was: its room, echo and amounts, ringing */
			for (int k = 0; k < GL_NSP; k++)
				P.space[k] = sp_was[k];
			P.g[GP_DELAY] = dl_was;
			P.g[GP_REVERB] = rv_was;
		} else {
			room_clear();                         /* (the room as at power-on: nothing of the last piece in it) */
			space_init();
		}
		pump_env = pump_tgt = 0.0f;               /* (the pump and the meter: the piece's own, either way) */
		kit_pump = kit_pump_t = 0.0f;
		gl_peak = 0.0f;
		/* (and the players' own running state, as at power-on: the shaped envelopes, the Kit's
		 * chorus, each channel's activity, the arc and the conversation) */
		memset(esh, 0, sizeof esh);
		esh_rng = 0x9E3779B9u;
		kit_fresh();
		for (int c = 0; c < GL_NCH; c++)
			w_act[c] = 1.0f;
		ph_p = 0.5f;
		memset(&conv, 0, sizeof conv);
		blk_since_step = 1;                       /* (as at power-on: this block already counted) */
		memset(svf_s, 0, sizeof svf_s);
		memset(str_up_prev, 0, sizeof str_up_prev);
		mel_mask = colour_mask = 0;
		pg_kp = 0.0f;
		for (int c = 0; c < GL_NCH; c++)
			pump_prev[c] = 1.0f;
		memset(tide_cur, 0, sizeof tide_cur);   /* (the tide from its start: tide_reset below lets go of the rest) */
		memset(tide_tgt, 0, sizeof tide_tgt);
		tide_cdl = tide_crv = tide_tdl = tide_trv = tide_k = tide_head_t = tide_dt_acc = 0.0f;
		for (int c = 0; c < 4; c++)
			tide_f[c] = 1.0f;
		tide_s = tide_bars = tide_len = tide_swap = 0;   /* (tide_held: tide_reset lets go of what it holds) */
		tide_wdir = 1;
		mode_cur = root_cur = -1;
		chord_deg = 0;
		prog_i = prog_bars = 0;
		tide_reset();
		harmony_update();
		chord_build();
		chord_pending = 0;
		for (int c = 0; c < GL_NCH; c++) {
			chan_reset(&CH[c], P.voice[c]);
			if (CH[c].voice == GV_BELLS)
				bells_fill(&CH[c], c);
		}
		derive();
		if (!keep)
			space_settle();
		post_seen = s - 1u;                       /* and now the piece itself, as posted */
	}
#ifdef GL_HOST_CROSS
	if (s != post_seen && xc_on) {
		post_seen = s;
		xc_take(&post_buf[s & 1u]);
	}
#endif
	if (s != post_seen) {
		P = post_buf[s & 1u];
		Pb = P;
#ifdef GL_HOST_CROSS
		xc_tail(0.0f);
#endif
		post_seen = s;
		if (!kit_tune_lock && P.space[GL_SP_KIT] != kit_tune_cur)
			kit_tuning(P.space[GL_SP_KIT]);       /* the Kit's tuning, as the patch has it */
		harmony_update();
		derive();
	}
	playing = cmd_play;
	int freeze_changed = frozen != cmd_freeze;
	frozen = cmd_freeze;
	if (cmd_dist_type != dist.type || cmd_dist_amt != dist.amt || cmd_dist_post != dist.post)
		dist_setup();
	slowing = cmd_slow;
	macro_tick(dt);
	macro_couple(dt);                         /* (Symbiosis: nothing while it is at zero) */
	midi_tick(dt);
	world_tick();
	form_tick(dt);
	key_tick(dt);
	autof_tick();
	tide_control(dt);                         /* (a space piece's tide: nothing elsewhere) */
	esh_control(dt);                          /* (the noir songs' shaped envelopes, if on: nothing else) */
	if (cmd_panic != seen_panic) {
		seen_panic = cmd_panic;
		for (int c = 0; c < GL_NCH; c++) {
			chan_reset(&CH[c], P.voice[c]);
			if (CH[c].voice == GV_BELLS)
				bells_fill(&CH[c], c);
		}
	}
	if (cmd_next != seen_next) {
		seen_next = cmd_next;
		chord_pending = 1;
	}

	/* the slowdown: down to 10 BPM over 10 s, then back with a spring */
	float bpm = gl_tempo_bpm(P.g[GP_TEMPO]);
	float floor_ = 10.0f / bpm;
	if (slowing) {
		speed -= (1.0f - floor_) * dt / 10.0f;
		if (speed < floor_)
			speed = floor_;
	} else if (speed < 1.0f) {
		speed += (1.0f - speed) * (1.0f - dcoef(0.35f, dt)) + dt * 0.2f;
		if (speed > 1.0f)
			speed = 1.0f;
	}
	gl_speed = speed;
	lfo_vib += ctl_inc(5.1f, speed);
	lfo_trem += ctl_inc(7.3f, speed);
	lfo_arc1 += ctl_inc(1.0f / 170.0f, speed);
	lfo_arc2 += ctl_inc(1.0f / 47.0f, speed);

	/* the arc: a slow tide between sparse and full, as deep as MOTION */
	arc = P.g[GP_MOTION] * (0.65f * sin_u(lfo_arc1) + 0.35f * sin_u(lfo_arc2));

	/* chord drift: 10 s .. 4 min */
	if (!frozen && playing)
		chord_timer += dt * speed;
	if (chord_timer >= d_drift) {
		chord_timer = 0.0f;
		if (!prog_x)
			chord_pending = 2;
	}
	if (chord_pending == 1) {                  /* asked for: now */
		chord_pending = 0;
		chord_next();
	} else if (chord_pending == 3) {           /* the same chord on the new scale */
		chord_pending = 0;
		chord_build();
	}

	/* voice changes: fade the channel out, swap, fade in */
	for (int c = 0; c < GL_NCH; c++) {
		chan *ch = &CH[c];
		if (P.voice[c] < GV_COUNT && P.voice[c] != ch->voice && !ch->fading
#ifdef GL_HOST_CROSS
		    && !((xc_ring >> c) & 1u)
#endif
		    )
			ch->fading = 1;
		if (ch->fading) {
			ch->fade -= dt / 0.03f;
			if (ch->fade <= 0.0f) {
				chan_reset(ch, P.voice[c] < GV_COUNT ? P.voice[c] : GV_PAD);
				duck_clear(c);
				if (ch->voice == GV_BELLS)
					bells_fill(ch, c);
			}
		} else if (ch->fade < 1.0f) {
			ch->fade += dt / 0.03f;
			if (ch->fade > 1.0f)
				ch->fade = 1.0f;
		}
	}

	/* the clock: sixteenths, slowed with everything else */
	if (cp2_on) {                             /* (City Pop II's B: its tempo giving a little, and back) */
		if (cp2_tf != cp2_tft)
			cp2_tf += (cp2_tft - cp2_tf) * (1.0f - dcoef(40.0f, dt));
		cp2_tk += (cp2_tkt * cp2_tf - cp2_tk) * (1.0f - dcoef(cp2_glue ? 6.0f : 2.5f, dt));   /* (C+: the tempo eases more slowly) */
		if (cp2_c) {                          /* (C: the drifts into the echo and the reverb, the moments dry again) */
			cp2_wet += (cp2_wett - cp2_wet) * (1.0f - dcoef(cp2_glue ? 5.0f : 3.0f, dt));
			P.g[GP_REVERB] = clampf(Pb.g[GP_REVERB] + 0.2f * cp2_wet + cp2_wo, 0.0f, 1.0f);
			P.g[GP_DELAY] = clampf(Pb.g[GP_DELAY] + 0.22f * cp2_wet + 0.5f * cp2_wo, 0.0f, 1.0f);
			if (cp2_dplus) {
				/* D+: the echo's feedback and the reverb's tail follow those amounts as they move (and a
				 * dub's echo time), every 20 ms or so; C and C+ set them but the space read them only
				 * when a patch arrived */
				if (++cp2_sn >= 10 || cp2_spd) {
					cp2_sn = 0;
					const float ddl = P.g[GP_DELAY] - cp2_sdl, drv = P.g[GP_REVERB] - cp2_srv;
					if (cp2_spd || ddl > 0.004f || ddl < -0.004f || drv > 0.004f || drv < -0.004f) {
						cp2_spd = 0;
						cp2_sdl = P.g[GP_DELAY];
						cp2_srv = P.g[GP_REVERB];
						space_derive(gl_tempo_bpm(P.g[GP_TEMPO]));
					}
				}
			}
		}
	}
#ifdef GL_HOST_CROSS
	if (xc_on) {                              /* (the host's clock) */
		xc_tempo(dt);
		while (xc_due) {
			xc_due--;
			clock_step(playing && !frozen);
		}
	} else
		xc_tail(dt);
	if (!xc_on)
#endif
	step_acc += dt * speed * bpm * cp2_tk * gl_ext_tk * (4.0f / 60.0f);   /* (Living LFO: gl_ext_tk) */
	gl_beat = (float)(step_n & 3) * 0.25f + step_acc * 0.25f;
	while (step_acc >= 1.0f) {
		step_acc -= 1.0f;
		CHK(chk.steps++);                     /* (the tempo's steps; the crank's are its own) */
		clock_step(playing && !frozen);
	}
	/* the crank (RWD on Home while resting or frozen): on to the next step where something
	 * plays, a bar at most, played now */
	while (cmd_crank != seen_crank) {
		seen_crank++;
		crank_open = 0.5f;                    /* frozen: the space takes this note in, then holds again */
		uint32_t before = notes_fired;
		for (int k = 0; k < 16 && notes_fired == before; k++)
			clock_step(2);                    /* (not the drums) */
	}
	for (int c = 0; c < GL_NCH; c++) {
		chan_control(&CH[c], c, dt);
		steal_fade(&CH[c], dt);
		gl_glow[c] = CH[c].glow;
		float l = P.ch[c][CP_LEVEL];
		const float dg = (duck_mask >> c) & 1u ? -dt / 0.15f : dt / 2.0f;   /* the duck (duck_gov) */
		duck_g[c] = clampf(duck_g[c] + dg, 0.0f, 1.0f);
		if (cp2_on || WM_SF) {
			/* City Pop II (and World II): the section's gain, glided; a phrase end thrown into the echo for a moment */
			cp2_g[c] += (cp2_gt[c] - cp2_g[c]) * (1.0f - dcoef(cp2_glue ? 2.5f : 0.6f, dt));   /* (C+: the levels glide over a beat or two) */
			if (cp2_thr[c] > 0.0f) {
				cp2_thr[c] -= dt;
				P.ch[c][CP_ECHO] = cp2_thr[c] > 0.0f ? clampf(Pb.ch[c][CP_ECHO] + 0.45f, 0.0f, 1.0f) : Pb.ch[c][CP_ECHO];
			}
		}
		lvl_ch[c] = l * l * CH[c].fade * w_lvl[c] * duck_g[c] * (1.0f - esh[c].att) * cp2_g[c] * inst_fade;
#ifdef GL_HOST_CROSS
		if ((xc_own >> c) & 1u)
			lvl_ch[c] *= xc_lv[c];
#endif
		if (c == 0 && cp2_on && cp2_dplus) {
			/* D+: whenever brushes come in (in place of the Kit, or at the start), slowly: from nothing,
			 * their level rising over six seconds, gently at first */
			if (CH[0].voice == GV_BRUSH && (cp2_v0 != GV_BRUSH || (cp2_m0 && !cp2_mute[0])))
				cp2_bin = 0.0f;                        /* (in place of the Kit, or back after a drift's silence) */
			cp2_v0 = CH[0].voice;
			cp2_m0 = cp2_mute[0];
			if (cp2_bin < 1.0f)
				cp2_bin = cp2_bin + dt / 6.0f < 1.0f ? cp2_bin + dt / 6.0f : 1.0f;
			lvl_ch[0] *= cp2_bin * cp2_bin;
		}
	}

	/* the space (the patch-dependent parts are in derive()) */
	lite_update();
	{
		const uint8_t rh = (uint8_t)(frozen || pf.hold_verb);
		if (rh != rv_hold) {
			rv_hold = rh;
			freeze_changed = 1;
		}
	}
	space_control(dt, freeze_changed);
	if (crank_open > 0.0f)
		crank_open -= dt;
	tp_hold = (frozen && crank_open <= 0.0f) || pf.hold_echo;   /* the echo's loop held, as the reverb is (or alone) */
	freeze_in += (((frozen && crank_open <= 0.0f) || pf.hold_verb ? 0.0f : 1.0f) - freeze_in) * k_freeze;
	gl_playing = playing;
	gl_frozen = frozen;
}

#if VOICE_HALF
/* the upsampler: a 12-tap half-band (Kaiser-windowed sinc), 27 dB down by 15 kHz and 42 by 16,
 * where the 4-point it replaces managed 13 and 16: the images of bright partials no longer ring */
static float hb_l[11], hb_r[11];
static const float HB[6] = {0.619623f, -0.166023f, 0.062933f, -0.021032f, 0.004843f, -0.000343f};
#endif
static float vd_s[2];                     /* the dark send */
static float dc24_s[4];                   /* the DC blocker at 24 kHz: x and y, left and right */
/* a clean start (the album's: each piece exactly as it renders from power-on): the room's running
 * state as at power-on, besides what space_init sets. The reverb's state (its modulation, level
 * follower and filters; laid out and derived again after), the ring's write place, the tape's wow, the
 * filters around the tape and after the mix, and the reverse reverb's memory. Not on a start that
 * keeps the room ringing */
static void room_clear(void)
{
	memset(&rv, 0, sizeof rv);
	rw = 0;
	tp.wow = 0.0f;
	memset(sp_lp, 0, sizeof sp_lp);
	memset(hb_l, 0, sizeof hb_l);
	memset(hb_r, 0, sizeof hb_r);
	memset(vd_s, 0, sizeof vd_s);
	memset(dc24_s, 0, sizeof dc24_s);
	clear32(rvb, sizeof rvb);
	rvb_w = 0;
	rvb_g[0] = rvb_g[1] = rvb_k[0] = rvb_k[1] = rvb_on[0] = rvb_on[1] = 0.0f;
	rvb_pl = rvb_pr = rvb_ll = rvb_lr = 0.0f;
	clear32(hz_ring, sizeof hz_ring);
	hz_w = 0;
	freeze_in = 1.0f;
}
static float pu_l[GL_SUB], pu_r[GL_SUB];   /* the pulse's noise, at 48 kHz, added after the upsampling */
static int pu_on;

gl_scope_t gl_scope;
uint8_t gl_scope_on;
static uint32_t scope_fresh;
static void scope_fill(uint32_t n)
{
	gl_scope_t *o = &gl_scope;
	if (scope_fresh != seen_fresh) {
		scope_fresh = seen_fresh;
		o->t = 0.0f;
	}
	o->t += (float)n / GL_SR;
	o->bpm = gl_tempo_bpm(P.g[GP_TEMPO]) * speed;
	o->beat = gl_beat; o->arc = arc; o->space = form_space; o->duck = sp_duck; o->filt = form_filt;
	o->comp = comp_g; o->peak = gl_peak;
	o->reverb = P.g[GP_REVERB]; o->delay = P.g[GP_DELAY]; o->filter = P.g[GP_FILTER]; o->motion = P.g[GP_MOTION];
	o->autof = W.autof; o->tex_lvl = W.tex_lvl; o->pump = W.pump;
	o->chord = gl_chord_root; o->root = (uint8_t)root_pc; o->mode = (uint8_t)(mode_cur < 0 ? 0 : mode_cur);
	o->rv = (uint8_t)(rv.cur < 0 ? 0 : rv.cur); o->shim = (uint8_t)rv.shim;
	o->echo = P.space[GL_SP_ECHO]; o->flags = P.space[GL_SP_FLAGS];
	o->dist_type = dist.type; o->dist_amt = dist.amt; o->dist_post = dist.post;
	o->tex = (uint8_t)W.tex; o->song = W.form > 0.0f; o->kind = (uint8_t)W.kind_eff; o->ending = (uint8_t)W.ending;
	o->key_off = (uint8_t)(key_off + 12) % 12u; o->cap = (uint8_t)gov_cap;
	o->notes = notes_fired;
	for (int c = 0; c < GL_NCH; c++) {
		o->ch[c].lvl = lvl_ch[c]; o->ch[c].wlvl = w_lvl[c]; o->ch[c].wact = w_act[c];
		o->ch[c].act = eff_activity(c); o->ch[c].mac = mac_depth[c]; o->ch[c].tone = eff_tone(c);
		o->ch[c].chr = P.ch[c][CP_CHAR]; o->ch[c].len = P.ch[c][CP_LENGTH];
		o->ch[c].echo = P.ch[c][CP_ECHO]; o->ch[c].verb = P.ch[c][CP_VERB];
		o->ch[c].reg = P.ch[c][CP_REGISTER]; o->ch[c].pan = P.ch[c][CP_PAN];
		o->ch[c].glow = gl_glow[c]; o->ch[c].note = CH[c].last_note; o->ch[c].voice = (uint8_t)CH[c].voice;
	}
}

/* the cost of each part of a block, against the device's cycle counter (a test build's GL_PROF):
 * control, the voices (but the Kit), the Kit, the space, and the rest (mixing, rate conversion,
 * the output); sums and worsts over a window, and the flash cache's misses */
#ifdef GL_PROF
static volatile const uint32_t *prof_cyc, *prof_miss;
static uint32_t prof_sum[5], prof_max[5], prof_n, prof_miss_sum, prof_miss_max;
void gl_prof_hook(volatile const uint32_t *cycles, volatile const uint32_t *misses) { prof_cyc = cycles; prof_miss = misses; }
void gl_prof_take(uint32_t avg[5], uint32_t worst[5], uint32_t *miss_avg, uint32_t *miss_worst, uint32_t *blocks)
{
	const uint32_t n = prof_n ? prof_n : 1u;
	for (int i = 0; i < 5; i++) {
		avg[i] = prof_sum[i] / n;
		worst[i] = prof_max[i];
		prof_sum[i] = prof_max[i] = 0u;
	}
	*miss_avg = prof_miss_sum / n;
	*miss_worst = prof_miss_max;
	*blocks = prof_n;
	prof_n = prof_miss_sum = prof_miss_max = 0u;
}
#define PROF_NOW() (prof_cyc ? *prof_cyc : 0u)
#define PROF_MARK(v) const uint32_t v = PROF_NOW()
#define PROF_ADD(acc, v) (acc += PROF_NOW() - (v))
#else
#define PROF_MARK(v) do { } while (0)
#define PROF_ADD(acc, v) do { } while (0)
#endif
static volatile uint8_t pend_opts, pend_space24, pend_ctl_n;
static uint8_t user_space24 = GL_SPACE24_DEF, user_ctl_n = GL_CTL_N;
static uint32_t ctl_ph;
/* the governor's last resort (gl_load): when the voice cap is down and blocks still run over, the CPU
 * options come on by themselves (1: control every 2 ms and the space at 24 kHz, both all but
 * inaudible; 2: and the Hall on four of its own lines and the cheaper Kit), stepping back down
 * after 5 calm seconds. Better a leaner sound than a stream that runs dry */
static uint8_t lean_now;
static void rv_lean_set(int bits);
static void kit_lean_set(int bits);
static void opts_eff(void)
{
	opt_space24 = (uint8_t)(user_space24 || gov_lean >= 1);
	const uint8_t n = (uint8_t)(gov_lean >= 1 && user_ctl_n < 2 ? 2 : user_ctl_n);
	if (n != opt_ctl_n) {
		opt_ctl_n = n;
		ctl_inv = 1.0f / (float)(VSUB * opt_ctl_n);
		ctl_ph = 0;
	}
#ifdef GL_LEAN_ALWAYS                    /* (the Living LFO's device build: the governor's leanest room and kit, always) */
	rv_lean_set(13);
	kit_lean_set(3);
#else
	rv_lean_set(gov_lean >= 2 ? 13 : 0);
	kit_lean_set(gov_lean >= 2 ? 3 : 0);
#endif
}
void gl_gov_state(int *cap, int *lean) { *cap = gov_cap; *lean = gov_lean; }
/* (measured on the M4 model, each against Garden with the Hall: the 16 pieces come within about
 * 2.5 points of what they measure as they play) */
float gl_cost_est(const gl_patch *p, int dist, int tex, int pump)
{
	static const int8_t RV[GR_COUNT] = {0, -14, -3, -5};   /* hall, chamber, shimmer, bloom */
	static const uint8_t TX[5] = {0, 10, 0, 10, 18};       /* rain, (vinyl), tape hiss, surf */
	int h = 99 + RV[p->space[GL_SP_REVERB] < GR_COUNT ? p->space[GL_SP_REVERB] : 0];
	for (int c = 0; c < GL_NCH; c++)
		if (p->voice[c] < GV_COUNT && p->ch[c][CP_LEVEL] > 0.01f)
			h += GL_VCOST[p->voice[c]];
	h += p->space[GL_SP_FLAGS] & GL_FLAG_REVERSE ? 10 : 0;
	h += dist ? 12 : 0;
	h += tex > 0 && tex < 5 ? TX[tex] : 0;
	h += pump ? 4 : 0;
	return 0.5f * (float)h;
}
/* (taken at the start of the next block, so a change from another thread never lands mid-tick) */
void gl_cpu_opts(int space24, int ctl_n)
{
	pend_space24 = (uint8_t)(space24 != 0);
	pend_ctl_n = (uint8_t)(ctl_n < 1 ? 1 : ctl_n > 4 ? 4 : ctl_n);
	pend_opts = 1;
}
static void cpu_opts_take(void)
{
	if (lean_now != gov_lean) {
		lean_now = gov_lean;
		opts_eff();
	}
	if (!pend_opts)
		return;
	pend_opts = 0;
	user_space24 = pend_space24;
	user_ctl_n = pend_ctl_n;
	opts_eff();
}
#ifdef GL_PROF
/* the hardware test's checks on a block as it leaves (its own function: inlined, it changed how
 * the compiler laid out the rest of gl_render, the reverb's loops among it) */
static void __attribute__((noinline)) chk_block(const int16_t *lr, uint32_t n)
{
	/* what came out, before VOL: clicks, peak and clipping, DC, level, silence, NaN. A
	 * click: one step (the two sides' together, as energy) over 2000 with the steps either
	 * side of it under a quarter of it; a bright loud tone takes big steps too, but each
	 * like the last. A stereo frame is one word, its two sides handled at once (the M4's
	 * dual 16-bit instructions; the same sums in C elsewhere); DC and level from every fourth
	 * frame: ~1 % of a block */
	PROF_MARK(p_c);
	uint32_t pw = chk_pw, e1 = chk_e[0], e2 = chk_e[1], emax = 0, clicks = 0;
	uint32_t mx = 0x80008000u, mn = 0x7FFF7FFFu;
	for (uint32_t i = 0; i < n; i++) {               /* every frame: clicks, the peak */
		uint32_t w;
		__builtin_memcpy(&w, &lr[2u * i], 4);   /* (one load, even where memcpy is a call) */
		const uint32_t e0 = (uint32_t)chk_smuad(chk_qsub16(w, pw), chk_qsub16(w, pw));
		if (__builtin_expect(e1 > 4000000u, 0) && (e1 >> 4) > e0 && (e1 >> 4) > e2) {
			clicks++;
			emax = e1 > emax ? e1 : emax;
		}
		e2 = e1;
		e1 = e0;
		mx = chk_max16(w, mx);
		mn = chk_min16(w, mn);
		pw = w;
	}
	int32_t sl = 0, sr = 0;
	uint64_t sq = 0;
	for (uint32_t i = 0; i < n; i += 4) {            /* every fourth: DC and level */
		uint32_t w;
		__builtin_memcpy(&w, &lr[2u * i], 4);
		sl = chk_smlad(w, 0x00000001u, sl);
		sr = chk_smlad(w, 0x00010000u, sr);
		sq = chk_smlald(w, w, sq);
	}
	chk_pw = pw;
	chk_e[0] = e1;
	chk_e[1] = e2;
	int32_t big = (int16_t)mx;
	big = (int16_t)(mx >> 16) > big ? (int16_t)(mx >> 16) : big;
	big = -(int16_t)mn > big ? -(int16_t)mn : big;
	big = -(int16_t)(mn >> 16) > big ? -(int16_t)(mn >> 16) : big;
	if (big >= 32500)                          /* (rare: the exact count) */
		for (uint32_t i = 0; i < 2u * n; i++)
			chk.clips += lr[i] >= 32500 || lr[i] <= -32500;
	const float inv = 1.0f / (float)((n + 3u) >> 2 ? (n + 3u) >> 2 : 1u);   /* (the frames summed) */
	chk.blocks++;
	chk.samples += n;
	chk.jumps += clicks;
	chk.jump_max = emax > chk.jump_max ? emax : chk.jump_max;
	chk.dc[0] += (float)sl * inv;
	chk.dc[1] += (float)sr * inv;
	chk.ms += (float)sq * 0.5f * inv;
	chk.peak = (uint32_t)big > chk.peak ? (uint32_t)big : chk.peak;
	if (big < 8) {
		if (++chk_silent > chk.silent_max)
			chk.silent_max = chk_silent;
	} else
		chk_silent = 0;
	if (dc_y[0] != dc_y[0] || dc_y[1] != dc_y[1] || dc24_s[1] != dc24_s[1] || dc24_s[3] != dc24_s[3] ||
	    svf_s[0][0] != svf_s[0][0] || svf_s[1][0] != svf_s[1][0] || rv.ig != rv.ig)
		chk.nan++;
	chk.ig_min = rv.ig < chk.ig_min ? rv.ig : chk.ig_min;
	chk.beats += gl_tempo_bpm(P.g[GP_TEMPO]) * speed * (float)n * (1.0f / (60.0f * GL_SR));
	chk_last_cyc = PROF_NOW() - p_c;
	chk.cyc += chk_last_cyc;
}
#endif
#ifdef GL_OUT_FIXED
/* ---- the last stage in integers ----
 * gl_render's own, at half the cycles, while nothing works on the 48 kHz mix: no DJ filter, glue,
 * distortion after the effects, or Pulse. The DC blocker, the volume, then 16 bits; the half-band's
 * midpoints, two taps at a time; the same soft clip. What differs: rounding (about -90 dB), and a
 * mix past full scale is clamped before the half-band as well as after it. */
static uint8_t outf_on = 1, outf_was;
static int16_t outf_h[2][11];                    /* the half-band's memory, with the volume in it */
void gl_out_fixed(int on) { outf_on = (uint8_t)(on != 0); }
static int outf_takes(int dc24, int pulse, float gain)
{
	const int yes = outf_on && dc24 && !pulse && gain > 1e-6f && svf_mode == 0.0f && svf_mix == 0.0f && filt_v == filt_tgt &&
#ifdef GL_HOST_DESCENTS
	                (gl_lean || (comp_amt == 0.0f && comp_g == 1.0f));     /* (outf_glue() has the glue) */
#else
	                comp_amt == 0.0f && comp_g == 1.0f;
#endif
	if (yes != outf_was) {
#ifdef GL_HOST_DESCENTS
		const float k = gain * comp_g * 32768.0f, ik = gain > 1e-6f ? 1.0f / k : 0.0f;
#else
		const float k = gain * 32768.0f, ik = gain > 1e-6f ? 1.0f / k : 0.0f;
#endif
		for (int i = 0; i < 11; i++)
			if (yes) {
				outf_h[0][i] = (int16_t)rvf_sat((int32_t)(hb_l[i] * k), 0);
				outf_h[1][i] = (int16_t)rvf_sat((int32_t)(hb_r[i] * k), 0);
			} else {
				hb_l[i] = (float)outf_h[0][i] * ik;
				hb_r[i] = (float)outf_h[1][i] * ik;
			}
		outf_was = (uint8_t)yes;
	}
	return yes;
}
/* l (1.5 - l^2 / 2), 32000 at full scale */
static inline int16_t outf_clip(int32_t l) { return (int16_t)((l * (48000 - rvf_hi(l * l, 64000))) >> 15); }
#ifdef GL_HOST_SIDEC
/* without it, where the host has its levels right beforehand: only as much louder as the clip makes what is quiet, and clamped */
#define OUTF_LOUD (48000.0f / 32768.0f)
static uint8_t outf_plain;
void gl_out_side(int plain)
{
	const float k = outf_plain == (plain != 0) ? 1.0f : plain ? OUTF_LOUD : 1.0f / OUTF_LOUD;
	outf_plain = (uint8_t)(plain != 0);
	for (int i = 0; i < 22; i++)
		outf_h[i / 11][i % 11] = (int16_t)rvf_sat((int32_t)((float)outf_h[i / 11][i % 11] * k), 0);
}
/* the host's volume changes at once, and what rings on is scaled by k to be as loud as it was: so must be what the DC blocker remembers of it, or an
 * offset in the mix is a jump */
void gl_out_over(float k)
{
	for (int i = 0; i < 4; i++)
		dc24_s[i] *= k;
}
static GL_HOT __attribute__((noinline)) void outf_bare(const int16_t *q, int16_t *p)
{
	int32_t h0 = RVF_TAPS(-11, 159), h1 = RVF_TAPS(-689, 2062), h2 = RVF_TAPS(-5440, 20304);
	RVF_REG(h0);
	RVF_REG(h1);
	RVF_REG(h2);
	GL_UNROLL4
	for (uint32_t i = 0; i < VSUB; i++, q++, p += 4) {
		int32_t s = rvf_mad(16384, q, h0, 0);
		s = rvf_mad(s, q + 2, h1, 0);
		s = rvf_mad(s, q + 4, h2, 0);
		s = rvf_mad(s, q + 6, h2, 1);
		s = rvf_mad(s, q + 8, h1, 1);
		s = rvf_mad(s, q + 10, h0, 1);
		p[0] = (int16_t)rvf_sat(s, 15);
		p[2] = q[6];
	}
}
#endif
#ifdef GL_HOST_MONO
/* ---- for one loudspeaker ----
 * The middle of the image alone, half of each side: one channel through the last stage, not two. Its width goes and comes over 20 ms, and the second
 * channel stops 0.1 s after that, when what the DC blocker remembers of the two is the same too: going over makes no click. In mono only the left
 * samples are written: gl_out_is_mono() says so, and the host's volume writes them to both sides. */
static float mono_w = 1.0f;                      /* the width: 1 as made, 0 mono */
static uint8_t mono_to, mono_was, mono_wait;
void gl_out_mono(int on) { mono_to = (uint8_t)(on != 0); }
int gl_out_is_mono(void) { return mono_was; }    /* the last ms was */
static void mono_both(void)                      /* (the other side's memory with it, for when it comes back) */
{
	dc24_s[2] = dc24_s[0];
	dc24_s[3] = dc24_s[1];
	memcpy(outf_h[1], outf_h[0], sizeof outf_h[1]);
}
static GL_HOT void mono_mix(float *HL, float *HR)
{
	const float w0 = mono_w, w1 = clampf(w0 + (mono_to ? -0.05f : 0.05f), 0.0f, 1.0f);
	mono_wait = w0 == 0.0f && w1 == 0.0f ? (uint8_t)(mono_wait + (mono_wait < 100u)) : 0u;
	mono_was = mono_wait >= 100u;
	if (mono_was) {
		GL_UNROLL4
		for (uint32_t i = 0; i < VSUB; i++)
			HL[i] = 0.5f * (HL[i] + HR[i]);
		return;
	}
	mono_w = w1 < 0.01f ? 0.0f : w1 > 0.99f ? 1.0f : w1;
	const float dw = (mono_w - w0) * (1.0f / VSUB);
	float w = w0;
	for (uint32_t i = 0; i < VSUB; i++) {
		const float m = 0.5f * (HL[i] + HR[i]), s = 0.5f * (HL[i] - HR[i]) * (w += dw);
		HL[i] = m + s;
		HR[i] = m - s;
	}
}
#endif
static GL_HOT __attribute__((noinline)) void outf_block(const float *HL, const float *HR, float gain, int16_t *o, float *peak)
{
#ifdef GL_HOST_MONO
	const int sides = mono_was ? 1 : 2;
#else
	const int sides = 2;
#endif
	int16_t w[2][11 + VSUB];
#ifdef GL_HOST_SIDEC
	const float g = gain * (outf_plain ? OUTF_LOUD * 32768.0f : 32768.0f);
#else
	const float g = gain * 32768.0f;
#endif
	int32_t top = 0;
	int32_t h0 = RVF_TAPS(-11, 159), h1 = RVF_TAPS(-689, 2062), h2 = RVF_TAPS(-5440, 20304);   /* HB, in 32768ths */
	RVF_REG(h0);
	RVF_REG(h1);
	RVF_REG(h2);
	for (int c = 0; c < sides; c++) {
		const float *H = c ? HR : HL;
		int16_t *q = w[c], *p = o + c;
		float x = dc24_s[2 * c], y = dc24_s[2 * c + 1];
		for (int k = 0; k < 11; k++)
			q[k] = outf_h[c][k];
		GL_UNROLL4
		for (uint32_t i = 0; i < VSUB; i++) {
			const float l = H[i];
			y = l - x + 0.99740f * y;
			x = l;
			q[11 + i] = (int16_t)rvf_sat((int32_t)(y * g), 0);
		}
		dc24_s[2 * c] = x;
		dc24_s[2 * c + 1] = y;
#ifdef GL_HOST_SIDEC
		if (outf_plain)
			outf_bare(q, p);
		else
#endif
		GL_UNROLL4
		for (uint32_t i = 0; i < VSUB; i++, q++, p += 4) {
			int32_t s = rvf_mad(16384, q, h0, 0);
			s = rvf_mad(s, q + 2, h1, 0);
			s = rvf_mad(s, q + 4, h2, 0);
			s = rvf_mad(s, q + 6, h2, 1);
			s = rvf_mad(s, q + 8, h1, 1);
			s = rvf_mad(s, q + 10, h0, 1);
			p[0] = outf_clip(rvf_sat(s, 15));
			p[2] = outf_clip(q[6]);
		}
		for (int k = 0; k < 11; k++)
			outf_h[c][k] = w[c][VSUB + k];
		if (c == 0)
			for (uint32_t i = 11; i < 11 + VSUB; i += 4) {      /* a peak for the LEDs, sampled */
				const int32_t a = w[0][i] < 0 ? -w[0][i] : w[0][i];
				top = a > top ? a : top;
			}
	}
#ifdef GL_HOST_MONO
	if (sides == 1)
		mono_both();
#endif
	const float t = (float)top * (1.0f / 32768.0f);
	if (t > *peak)
		*peak = t;
}
#ifdef GL_HOST_DESCENTS
/* and with the master compressor (gl_render's own): it hears the 24 kHz samples, not the points between them, and its
 * gain is in the samples before the half-band */
#ifndef GL_GLUE_UNROLL
#define GL_GLUE_UNROLL _Pragma("GCC unroll 2")
#endif
static __attribute__((noinline)) void outf_glue(const float *HL, const float *HR, float gain, int16_t *o, float *peak)
{
#ifdef GL_HOST_MONO
	const int sides = mono_was ? 1 : 2;
#else
	const int sides = 2;
#endif
	float y[2][VSUB];
	int16_t w[2][11 + VSUB];
	for (int c = 0; c < sides; c++) {
		const float *H = c ? HR : HL;
		float x0 = dc24_s[2 * c], y0 = dc24_s[2 * c + 1];
		GL_UNROLL4
		for (uint32_t i = 0; i < VSUB; i++) {
			const float l = H[i];
			y0 = l - x0 + 0.99740f * y0;
			x0 = l;
			y[c][i] = y0;
		}
		dc24_s[2 * c] = x0;
		dc24_s[2 * c + 1] = y0;
	}
	float env = comp_env, top = 0.0f, tgt = 1.0f;
	const float *const yr = y[sides - 1];
	for (uint32_t i = 0; i < VSUB; i += 2) {
		const float a = y[0][i] > 0.0f ? y[0][i] : -y[0][i], b = yr[i] > 0.0f ? yr[i] : -yr[i], d = (a > b ? a : b) * gain;
		env = d > env ? env + 0.0083f * (d - env) : env * 0.99967f;
		top = d > top ? d : top;
	}
	comp_env = env;
	if (comp_amt > 0.0f) {
		const float thr = -10.0f - 12.0f * comp_amt, back = 1.0f - 1.0f / (1.5f + 4.5f * comp_amt), knee = 6.0f;
		const float over = 6.0206f * flog2(env + 1e-6f) - thr;
		const float gr = over <= -knee ? 0.0f : over >= knee ? over : (over + knee) * (over + knee) / (4.0f * knee);
		tgt = fexp2((-thr * 0.25f - gr) * back * 0.16610f);
	}
	const float g0 = gain * comp_g * 32768.0f, dg = (gain * tgt * 32768.0f - g0) * (1.0f / VSUB);
	comp_g = tgt;
	int32_t h0 = RVF_TAPS(-11, 159), h1 = RVF_TAPS(-689, 2062), h2 = RVF_TAPS(-5440, 20304);   /* HB, in 32768ths */
	RVF_REG(h0);
	RVF_REG(h1);
	RVF_REG(h2);
	for (int c = 0; c < sides; c++) {
		int16_t *q = w[c], *p = o + c;
		float g = g0;
		for (int k = 0; k < 11; k++)
			q[k] = outf_h[c][k];
		GL_UNROLL4
		for (uint32_t i = 0; i < VSUB; i++) {
			q[11 + i] = (int16_t)rvf_sat((int32_t)(y[c][i] * g), 0);
			g += dg;
		}
		GL_GLUE_UNROLL
		for (uint32_t i = 0; i < VSUB; i++, q++, p += 4) {
			int32_t s = rvf_mad(16384, q, h0, 0);
			s = rvf_mad(s, q + 2, h1, 0);
			s = rvf_mad(s, q + 4, h2, 0);
			s = rvf_mad(s, q + 6, h2, 1);
			s = rvf_mad(s, q + 8, h1, 1);
			s = rvf_mad(s, q + 10, h0, 1);
			p[0] = outf_clip(rvf_sat(s, 15));
			p[2] = outf_clip(q[6]);
		}
		for (int k = 0; k < 11; k++)
			outf_h[c][k] = w[c][VSUB + k];
	}
#ifdef GL_HOST_MONO
	if (sides == 1)
		mono_both();
#endif
	if (top > *peak)
		*peak = top;
}
#endif
#endif

#ifdef GL_HOST_DESCENTS
/* the light way's mixer: a channel's side is an input, and up to four go into the sums in one pass (each sum read and
 * written once, not once a channel). The plucked ones' reverb send is one sum, the held ones' another */
typedef struct { const float *x; float l, r, e, v; } mixin;
static float mix_buf[2 * GL_NCH][VSUB];
static mixin mix_in[2][2 * GL_NCH];
static uint8_t mix_c[2];
#define MX_G(k) const float *x##k = m[k].x; const float l##k = m[k].l, r##k = m[k].r, e##k = m[k].e, v##k = m[k].v;
#define MX_A(k) const float a##k = x##k[i];
#define MX_L(k) y += a##k * l##k;
#define MX_R(k) y += a##k * r##k;
#define MX_E(k) y += a##k * e##k;
#define MX_V(k) y += a##k * v##k;
#define MX_1(X) X(0)
#define MX_2(X) X(0) X(1)
#define MX_3(X) X(0) X(1) X(2)
#define MX_4(X) X(0) X(1) X(2) X(3)
#define MX_SUM(b, K, X) { float y = b[i]; K(X) b[i] = y; }
#define MX_AT(o, K) { const uint32_t i = o; K(MX_A) MX_SUM(HL, K, MX_L) MX_SUM(HR, K, MX_R) MX_SUM(E, K, MX_E) MX_SUM(V, K, MX_V) }
#define MX_ON(k) x##k += 4;
#define MX_FN(name, K)                                                                                      \
	static __attribute__((noinline)) void name(const mixin *m, float *HL, float *HR, float *E, float *V)    \
	{                                                                                                       \
		K(MX_G)                                                                                             \
		for (uint32_t j = 0; j < VSUB; j += 4, HL += 4, HR += 4, E += 4, V += 4) {                          \
			MX_AT(0, K) MX_AT(1, K) MX_AT(2, K) MX_AT(3, K)                                                 \
			K(MX_ON)                                                                                        \
		}                                                                                                   \
	}
MX_FN(mix_1, MX_1)
MX_FN(mix_2, MX_2)
MX_FN(mix_3, MX_3)
MX_FN(mix_4, MX_4)
static void mix_up(float *HL, float *HR, float *E, float *V, float *VD)
{
	static void (*const F[4])(const mixin *, float *, float *, float *, float *) = {mix_1, mix_2, mix_3, mix_4};
	for (int g = 0; g < 2; g++) {
		int n = mix_c[g];
		for (const mixin *m = mix_in[g]; n > 0; m += 4, n -= 4)
			F[n > 4 ? 3 : n - 1](m, HL, HR, E, g ? V : VD);
		mix_c[g] = 0;
	}
}
#endif
void gl_render(int16_t *lr, uint32_t n, float gain)
{
	const float dt = (float)GL_SUB / GL_SR;
	float peak = gl_peak * 0.9f;
	cpu_opts_take();
#ifdef GL_DEMO_PIECES
	if (xp_x)
		gain *= xp_trim;
#endif
#ifdef GL_PROF
	uint32_t p_ctl = 0, p_vox = 0, p_kit = 0, p_spc = 0;
	const uint32_t p_t0 = PROF_NOW(), m_t0 = prof_miss ? *prof_miss : 0u;
#endif
	for (uint32_t base = 0; base + GL_SUB <= n; base += GL_SUB) {
#ifdef GL_NOTE_LOG
		if (nl_on) {
			for (int c = 0; c < GL_NCH; c++) {
				const chan *C = &CH[c];
				if (C->voice != nl_voice[c]) {
					nl_voice[c] = C->voice;
					nl_add(c, C->voice, 1.0f, 2);
				}
				if (C->voice == GV_KIT || C->voice == GV_BRUSH)
					continue;                          /* (the drums: their hits, as they fire) */
				for (int k = 0; k < NV; k++) {
					const nvoice *v = &C->v[k];
					const int act = v->stage == ST_ATT || v->stage == ST_DEC;
					int nt = (int)(v->note + 0.5f);
					nt = nt < 1 ? 1 : nt > 127 ? 127 : nt;
					const int op = nl_open[c][k];
					const int hit = nl_hit[c][k];
					nl_hit[c][k] = 0;
					if (op && (!act || op != nt || hit || (v->stage == ST_ATT && nl_ost[c][k] != ST_ATT))) {
						nl_add(c, op, 0.0f, 0);
						nl_open[c][k] = 0;
					}
					if (!nl_open[c][k] && act && v->note > 0.0f) {
						nl_add(c, nt, v->vel, 1);
						nl_open[c][k] = (uint8_t)nt;
					}
					nl_ost[c][k] = v->stage;
				}
				for (int k = 0; k < KS_N; k++)
					if (nl_kso[c][k] && (!C->ks_len[k] || C->ks_env[k] < 0.063f * nl_ksv[c][k])) {
						nl_add(c, nl_kso[c][k], 0.0f, 0);
						nl_kso[c][k] = 0;
					}
			}
			nl_clock += GL_SUB;
		}
#endif
		PROF_MARK(p_a);
		if (ctl_ph == 0u) {
			control(dt * (float)opt_ctl_n);
#ifdef GL_HOST_DESCENTS
			ctl_count++;
#endif
			filt_snap = 0;
		}
		ctl_ph = ctl_ph + 1u >= (uint32_t)opt_ctl_n ? 0u : ctl_ph + 1u;
		PROF_ADD(p_ctl, p_a);
		/* The instruments at 24 kHz: the dry mix (HL, HR) and the sends. Plucked and struck
		 * voices go into the reverb bright; held ones go in through a dark send (AMB-1 darkens its
		 * pad the same way), and less of them the higher they sit above C4. */
		float L[GL_SUB], R[GL_SUB], E[GL_SUB / 2], V[GL_SUB / 2], VD[GL_SUB / 2], HL[VSUB], HR[VSUB];
#ifdef GL_ZERO
		GL_ZERO(E, GL_SUB / 2)
		GL_ZERO(V, GL_SUB / 2)
		GL_ZERO(VD, GL_SUB / 2)
		GL_ZERO(HL, VSUB)
		GL_ZERO(HR, VSUB)
#else
		for (uint32_t i = 0; i < GL_SUB / 2; i++)
			E[i] = V[i] = VD[i] = 0.0f;
		for (uint32_t i = 0; i < VSUB; i++)
			HL[i] = HR[i] = 0.0f;
#endif
		/* the sends run at 24 kHz: at full rate (a measuring build), pairs are averaged */
#define SI(i) ((i) >> (1 - VOICE_HALF))
		const float sk = VOICE_HALF ? 1.0f : 0.5f;
		int pulses = 0;
		const float pg = pump_gain(dt, gl_tempo_bpm(P.g[GP_TEMPO]) * speed);   /* Playworld's pump */
		if (gg_x)
			pbend *= gg_swoon(dt);                /* (the giallo pieces' swoon: the band's pitch sagging) */
		sp_duck = (1.0f - W.pspace * (1.0f - pg)) * form_space;
		PROF_MARK(p_v);
#ifdef CX_DEVICE
		const int one = mono_was;                       /* (one speaker: a voice's two sides are added up before anything else) */
		float e12[VSUB / 2], v12[VSUB / 2], d12[VSUB / 2];
		int in12 = 0;
#endif
		for (int c = 0; c < GL_NCH; c++) {
			/* the drums may be taken out while the pump goes on; bass and held voices spared */
			int ro = voice_role(CH[c].voice);
			float pc = ro == ROLE_BASS || ro == ROLE_HELD ? 1.0f - (1.0f - pg) * (1.0f - W.pspare) : pg;
			float g = lvl_ch[c] * 0.5f * macro_trem(c) * (CH[c].voice == GV_PULSE || CH[c].voice == GV_KIT ? W.pdr_s : 1.0f);
			if (CH[c].voice == GV_PULSE || CH[c].voice == GV_KIT)
				pc = 1.0f;
#ifdef GL_HOST_PADS
			pc *= host_gain[c];
#endif
#ifdef GL_HOST_TUNE
			te_g[c] = g * pc;
#endif
			if (g <= 0.0f)
				continue;                   /* silent: its envelopes still run in control() */
			int vo = CH[c].voice, st = two_sides(&CH[c]);
			if (vo == GV_PULSE && (CH[c].ps_a > 1e-4f || CH[c].sn_a > 1e-4f)) {
				/* its noise at 48 kHz, added in after the others come up (with distortion
				 * before the effects, in with them at 24 kHz instead, to be distorted); its
				 * kick and click go on below, at 24 kHz. Its two sides: the hats 1 and 0.7,
				 * the snare's rattle 0.55 each, either side of the pan. (The sends: the pair's
				 * sum, as twice the average a stereo voice sends.) */
				float pan = P.ch[c][CP_PAN], sp = SPREAD[vo];
				float p0 = clampf(pan - sp, 0.0f, 1.0f), p1 = clampf(pan + sp, 0.0f, 1.0f);
				float h[2] = {((1.0f - p0) + 0.7f * (1.0f - p1)) * g, (p0 + 0.7f * p1) * g};
				float nn[2] = {0.55f * ((1.0f - p0) + (1.0f - p1)) * g, 0.55f * (p0 + p1) * g};
				float es = P.ch[c][CP_ECHO] * g, vs = P.ch[c][CP_VERB] * g;
				/* the rule for more than one: the first Pulse's noise at 48 kHz, the rest at
				 * 24 kHz (half the cost each; four at once would overrun otherwise). With
				 * distortion before the effects, all at 24 kHz, in with the others */
				if (dist.amt && dist.post == 3) {
					/* the drums only: the noise shaped too, before its sends, so its reverb
					 * carries it shaped */
					float tl[GL_SUB], tr[GL_SUB], e0[GL_SUB / 2], v0[GL_SUB / 2];
					for (uint32_t i = 0; i < GL_SUB; i++)
						tl[i] = tr[i] = 0.0f;
					for (uint32_t i = 0; i < GL_SUB / 2; i++)
						e0[i] = v0[i] = 0.0f;
					pulse_noise(&CH[c], tl, tr, h, nn, e0, v0, 0.0f, 0.0f, 0);
					dist_block(tl, GL_SUB, 8);
					dist_block(tr, GL_SUB, 9);
					for (uint32_t i = 0; i < GL_SUB; i += 2) {
						float m = (tl[i] + tl[i + 1] + tr[i] + tr[i + 1]) / (g > 1e-6f ? g : 1.0f);
						E[i >> 1] += m * es;
						V[i >> 1] += m * vs;
					}
					for (uint32_t i = 0; i < GL_SUB; i++) {
						pu_l[i] += tl[i];
						pu_r[i] += tr[i];
					}
					pu_on = 1;
				} else if (VOICE_HALF && (pulses++ > 0 || (dist.amt && dist.post == 0)))
					pulse_noise(&CH[c], HL, HR, h, nn, E, V, es, vs, 1);
				else {
					pulse_noise(&CH[c], pu_l, pu_r, h, nn, E, V, es, vs, 0);
					pu_on = 1;
				}
			}
#ifdef GL_HOST_DESCENTS
			float *const ca = mix_buf[2 * c], *const cb = ca + VSUB;
			const int plk = PLUCK[vo] != 0;
#else
			float ca[VSUB], cb[VSUB];
#endif
#ifdef GL_ZERO
			GL_ZERO(ca, VSUB)
			if (st)
				GL_ZERO(cb, VSUB)
#else
			for (uint32_t i = 0; i < VSUB; i++)   /* (not memset: the M4's is byte by byte) */
				ca[i] = 0.0f;
			if (st)
				for (uint32_t i = 0; i < VSUB; i++)
					cb[i] = 0.0f;
#endif
#ifdef GL_PROF
			PROF_MARK(p_k);
			const int rendered = chan_render(&CH[c], ca, cb);
			if (CH[c].voice == GV_KIT)
				PROF_ADD(p_kit, p_k);
			if (!rendered) {
#else
			if (!chan_render(&CH[c], ca, cb)) {
#endif
#ifdef GL_HOST_TUNE
				te_there(&te_ch[c]);
#endif
				pump_prev[c] = pc;
				continue;
			}
#ifdef CX_DEVICE
			if (one) {
				tune_eq *const q = &te_ch[c];
				float es = (te_echo[c] != 0.0f ? clampf(P.ch[c][CP_ECHO] + te_echo[c], 0.0f, 1.0f) : P.ch[c][CP_ECHO]) * g, vs = (te_verb[c] != 0.0f ? clampf(P.ch[c][CP_VERB] + te_verb[c], 0.0f, 1.0f) : P.ch[c][CP_VERB]) * g;
				if (!in12)
					for (uint32_t i = 0; i < VSUB / 2; i++)
						e12[i] = v12[i] = d12[i] = 0.0f;
				in12 |= 1;
				if (!PLUCK[vo]) {
					static float dim[GL_NCH] = {1, 1, 1, 1};
					static uint8_t dim_hn[GL_NCH];
					const int hn = HOME[vo] + 12 * (stepped(P.ch[c][CP_REGISTER], 5) - 2);
					if (hn != dim_hn[c]) {
						dim_hn[c] = (uint8_t)hn;
						dim[c] = hn > 60 ? fexp2(-(float)(hn - 60) * (1.0f / 24.0f)) : 1.0f;
					}
					vs *= dim[c];
					in12 |= 2;
				}
				if (st) {
					GL_UNROLL_H
					for (uint32_t i = 0; i < VSUB; i++)
						ca[i] += cb[i];
					if (vo != GV_KIT)
						es *= 0.5f, vs *= 0.5f;
					if (q->warm[1]) {                /* (and so do their cuts) */
						q->s1[0] += q->s1[1], q->s2[0] += q->s2[1], q->l[0] += q->l[1];
						q->warm[1] = 0;
					}
					q->both = 1;
				}
				const int on = te_tick(q);
				float g0 = pump_prev[c], g1 = pc;
				pump_prev[c] = pc;
				if (on) {
					g0 *= q->g;
					te_done(q);
					g1 *= q->g;
				}
				te_into(q, on, ca, g0, (g1 - g0) * (1.0f / VSUB), g * tide_d[c] * arc_d[c] HOST_DRY(c), 4.0f * sk * es, 4.0f * sk * vs, HL, e12, PLUCK[vo] ? v12 : d12);
				continue;
			}
			if (st && te_ch[c].both) {               /* (headphones: two sides again) */
				tune_eq *const q = &te_ch[c];
				q->s1[1] = q->s1[0] *= 0.5f, q->s2[1] = q->s2[0] *= 0.5f, q->l[1] = q->l[0] *= 0.5f;
				q->warm[1] = q->warm[0];
				q->both = 0;
			}
#endif
#ifdef GL_HOST_TUNE
			if (te_tick(&te_ch[c])) {
				te_run(&te_ch[c], 0, ca, (int)VSUB);
				if (st)
					te_run(&te_ch[c], 1, cb, (int)VSUB);
				te_done(&te_ch[c]);
			}
			te_look(c, ca, (int)VSUB);
#endif
			if (OFF_ONE(pc) || OFF_ONE(pump_prev[c])) {
				/* the pump's duck, gliding sample by sample from the last block's: a duck in
				 * steps of a millisecond would click once the drums no longer cover it */
				float p0 = pump_prev[c], pd = (pc - p0) * (1.0f / VSUB);
				GL_UNROLL_H
				for (uint32_t i = 0; i < VSUB; i++) {
					p0 += pd;
					ca[i] *= p0;
					if (st)
						cb[i] *= p0;
				}
			}
			pump_prev[c] = pc;
#ifdef GL_DEMO_PIECES
			if (wm_fz[c] > 0.0f)
				wm_fuzz(c, ca, st ? cb : 0);    /* (World II: a channel's own fuzz, Karsilama's guitar) */
#endif
			if ((vo == GV_PULSE || vo == GV_KIT) && dist.amt && dist.post == 3) {   /* the drums only: kick and click */
				dist_block(ca, VSUB, 6);
				dist_block(cb, VSUB, 7);
			}
			float pan = P.ch[c][CP_PAN], es = P.ch[c][CP_ECHO] * g, vs = P.ch[c][CP_VERB] * g;
#ifdef GL_HOST_TUNE
			if (te_echo[c] != 0.0f)
				es = clampf(P.ch[c][CP_ECHO] + te_echo[c], 0.0f, 1.0f) * g;
			if (te_verb[c] != 0.0f)
				vs = clampf(P.ch[c][CP_VERB] + te_verb[c], 0.0f, 1.0f) * g;
#endif
			float *VV = V;
			if (!PLUCK[vo]) {
				int hn = HOME[vo] + 12 * (stepped(P.ch[c][CP_REGISTER], 5) - 2);
				if (hn > 60)
					vs *= fexp2(-(float)(hn - 60) * (1.0f / 24.0f));   /* -3 dB an octave */
				VV = VD;
			}
			if (!st) {
				const float gd = g * tide_d[c] * arc_d[c] HOST_DRY(c);   /* (the dry level; the sends go on at g) */
				float al = (1.0f - pan) * gd, ar = pan * gd;
#ifdef TN_HITS
				if (vo == GV_CAUGHT || vo == GV_CAUGHTKIT)
					hits_own(ca, al + ar);
#endif
#ifdef GL_HOST_CROSS
				if (es == 0.0f) {                /* (nothing for the echo: the same sums without it) */
					vs *= 4.0f * sk;
					GL_UNROLL_X
					for (uint32_t i = 0; i < VSUB; i++) {
						const float a0 = ca[i];
						HL[i] += a0 * al;
						HR[i] += a0 * ar;
						VV[SI(i)] += a0 * vs;
					}
					continue;
				}
#endif
#ifdef GL_HOST_DESCENTS
				if (gl_lean) {                   /* (added up below, all at once) */
					mix_in[plk][mix_c[plk]++] = (mixin){ca, al, ar, 4.0f * sk * es, 4.0f * sk * vs};
					continue;
				}
#endif
				GL_UNROLL_H
				for (uint32_t i = 0; i < VSUB; i++) {
					float a0 = ca[i];
					HL[i] += a0 * al;
					HR[i] += a0 * ar;
					E[SI(i)] += 4.0f * sk * a0 * es;   /* as loud in the sends as a stereo voice */
					VV[SI(i)] += 4.0f * sk * a0 * vs;
				}
				continue;
			}
			/* the two sides, spread either side of the channel's pan */
			float sp = SPREAD[vo];
			if (vo == GV_KIT)
				es *= 2.0f, vs *= 2.0f;                  /* (its sides at half: its sends as a mono voice's) */
			float pa = clampf(pan - sp, 0.0f, 1.0f), pb = clampf(pan + sp, 0.0f, 1.0f);
			const float gd = g * tide_d[c] * arc_d[c] HOST_DRY(c);
			float al = (1.0f - pa) * gd, ar = pa * gd, bl = (1.0f - pb) * gd, br = pb * gd;
#ifdef TN_HITS
			if (vo == GV_GRAINS) {
				hits_own(ca, al + ar);
				hits_own(cb, bl + br);
			}
#endif
#ifdef GL_HOST_DESCENTS
			if (gl_lean && !cho_share) {
				mix_in[plk][mix_c[plk]++] = (mixin){ca, al, ar, 2.0f * sk * es, 2.0f * sk * vs};
				mix_in[plk][mix_c[plk]++] = (mixin){cb, bl, br, 2.0f * sk * es, 2.0f * sk * vs};
				continue;
			}
#endif
#ifdef GL_HOST_CROSS
			if (es == 0.0f && !(cho_share && (vo == GV_STRINGS || vo == GV_KIT))) {
				vs *= 2.0f * sk;
				GL_UNROLL_X
				for (uint32_t i = 0; i < VSUB; i++) {
					const float a0 = ca[i], b0 = cb[i];
					HL[i] += a0 * al + b0 * bl;
					HR[i] += a0 * ar + b0 * br;
					VV[SI(i)] += (a0 + b0) * vs;
				}
				continue;
			}
#endif
			GL_UNROLL_H
			for (uint32_t i = 0; i < VSUB; i++) {
				float a0 = ca[i], b0 = cb[i];
				HL[i] += a0 * al + b0 * bl;
				HR[i] += a0 * ar + b0 * br;
				float m = 2.0f * sk * (a0 + b0);
				E[SI(i)] += m * es;
				VV[SI(i)] += m * vs;
			}
			if (cho_share && (vo == GV_STRINGS || vo == GV_KIT))
				for (uint32_t i = 0; i < VSUB; i++)
					shc_bus[i] += (ca[i] + cb[i]) * g;    /* (into the one chorus, after its level) */
		}
#ifdef GL_HOST_DESCENTS
		mix_up(HL, HR, E, V, VD);
#endif
#ifdef CX_DEVICE
		if (in12)
			for (uint32_t i = 0; i < VSUB / 2; i++) {
				E[2 * i] += e12[i], E[2 * i + 1] += e12[i];
				V[2 * i] += v12[i], V[2 * i + 1] += v12[i];
				if (in12 & 2)
					VD[2 * i] = VD[2 * i + 1] = d12[i];
			}
#endif
		if (cho_share) {
			shared_chorus(shc_bus, HL, HR);
			for (uint32_t i = 0; i < VSUB; i++)
				shc_bus[i] = 0.0f;
		}
		PROF_ADD(p_vox, p_v);
		texture_block(HL, HR, VSUB, VSR);           /* Playworld's bed, dry */
#ifdef GL_EXT_TEX
		if (gl_ext_tex)                              /* (audition builds: a texture from outside) */
			gl_ext_tex(HL, HR, V, VSUB, chord_pc, chord_n);
#endif
		{	/* the dark send: 12 dB an octave from 1.5 kHz */
			const float k = 0.3245f;              /* 1 - exp(-2 pi 1500 / 24000) */
			float d1 = vd_s[0], d2 = vd_s[1];
#ifdef GL_OUT_FIXED
			float in = d1 * d1 + d2 * d2;            /* (nothing held, and its filter run down: nothing to send) */
			for (uint32_t i = 0; i < GL_SUB / 2; i += 2)
				in += VD[i] * VD[i];
			if (in < 1e-12f)
				d1 = d2 = 0.0f;
			else
#endif
			GL_UNROLL_X
			for (uint32_t i = 0; i < GL_SUB / 2; i++) {
				d1 += k * (VD[i] - d1);
				d2 += k * (d1 - d2);
				V[i] += d2;
			}
			vd_s[0] = d1;
			vd_s[1] = d2;
		}
		if (gl_ext_pre)                              /* (Living LFO) */
			gl_ext_pre(HL, HR, E, V, (int)VSUB);
#if defined TN_HITS && !defined CX_DEVICE   /* (none of these pieces has a player that listens) */
		hits_hear(HL, HR);
#endif
		/* distortion before the effects: the dry mix and what goes into them, at 24 kHz. The
		 * middle of the image is distorted and the sides left clean: half the work, and
		 * instruments panned wide keep their spread. */
		if (dist.amt && dist.post == 0) {
			float M[VSUB];
			for (uint32_t i = 0; i < VSUB; i++)
				M[i] = 0.5f * (HL[i] + HR[i]);
			dist_block(M, VSUB, 0);
			for (uint32_t i = 0; i < VSUB; i++) {
				float sd = 0.5f * (HL[i] - HR[i]);
				HL[i] = M[i] + sd;
				HR[i] = M[i] - sd;
			}
			dist_block(E, GL_SUB / 2, 2);
			dist_block(V, GL_SUB / 2, 3);
		}
		if (VOICE_HALF && opt_space24) {
			PROF_MARK(p_s);
#ifdef GL_HOST_TUNE
			float dl[VSUB], dr[VSUB];
			for (uint32_t i = 0; i < VSUB && te_wipe; i++) {
				dl[i] = HL[i];
				dr[i] = HR[i];
			}
#endif
			space_block(E, V, HL, HR, 1);           /* the space into the mix, at 24 kHz */
#ifdef GL_HOST_TUNE
			if (te_wipe)
				te_wiped(dl, dr, HL, HR);
#endif
			PROF_ADD(p_spc, p_s);
		}
		/* the ~10 Hz high-pass (DC blocker) at 24 kHz, on everything but the Pulse's noise (no
		 * DC in it): half the work it took at 48 kHz. With distortion after the effects (it can
		 * make DC) or the space added at 48 kHz, it stays at 48 kHz below */
		const int dc24 = VOICE_HALF && opt_space24 && !(dist.amt && dist.post == 1);   /* (done as the half-band takes the samples in) */
		/* back up to 48 kHz: each sample, and a half-band midpoint before it */
#if !VOICE_HALF
		for (uint32_t i = 0; i < GL_SUB; i++) {
			L[i] = HL[i];
			R[i] = HR[i];
		}
#else
#ifdef GL_HOST_MONO
		if (mono_to || mono_w < 1.0f)
			mono_mix(HL, HR);
		else
			mono_was = 0;
#endif
#ifdef GL_OUT_FIXED
		if (outf_takes(dc24, pu_on, gain)) {
#ifdef GL_HOST_DESCENTS
			if (comp_amt > 0.0f || comp_g != 1.0f)
				outf_glue(HL, HR, gain, lr + 2u * base, &peak);
			else
#endif
			outf_block(HL, HR, gain, lr + 2u * base, &peak);
			continue;
		}
#endif
#ifdef GL_HOST_MONO
		if (mono_was)                           /* (this way takes both sides: they are the same) */
			for (uint32_t i = 0; i < VSUB; i++)
				HR[i] = HL[i];
#endif
		{	/* the last 11 samples and this block's 24, one window: no shifting */
			float wl[11 + VSUB], wr[11 + VSUB];
			for (int k = 0; k < 11; k++) {
				wl[k] = hb_l[k];
				wr[k] = hb_r[k];
			}
			if (dc24) {
				float xl = dc24_s[0], yl = dc24_s[1], xr = dc24_s[2], yr = dc24_s[3];
				for (uint32_t i = 0; i < VSUB; i++) {
					const float l = HL[i], r = HR[i];
					yl = l - xl + 0.99740f * yl; xl = l;
					yr = r - xr + 0.99740f * yr; xr = r;
					wl[11 + i] = yl;
					wr[11 + i] = yr;
				}
				dc24_s[0] = xl; dc24_s[1] = yl; dc24_s[2] = xr; dc24_s[3] = yr;
			} else {
				for (uint32_t i = 0; i < VSUB; i++) {
					wl[11 + i] = HL[i];
					wr[11 + i] = HR[i];
				}
			}
			for (uint32_t i = 0; i < VSUB; i++) {
				const float *a = wl + i, *b = wr + i;      /* a[0..11]: the 12 around this midpoint */
				L[2 * i] = HB[0] * (a[5] + a[6]) + HB[1] * (a[4] + a[7]) + HB[2] * (a[3] + a[8]) +
				           HB[3] * (a[2] + a[9]) + HB[4] * (a[1] + a[10]) + HB[5] * (a[0] + a[11]);
				R[2 * i] = HB[0] * (b[5] + b[6]) + HB[1] * (b[4] + b[7]) + HB[2] * (b[3] + b[8]) +
				           HB[3] * (b[2] + b[9]) + HB[4] * (b[1] + b[10]) + HB[5] * (b[0] + b[11]);
				L[2 * i + 1] = a[6];
				R[2 * i + 1] = b[6];
			}
			for (int k = 0; k < 11; k++) {
				hb_l[k] = wl[VSUB + k];
				hb_r[k] = wr[VSUB + k];
			}
		}
#endif
		if (pu_on) {
			for (uint32_t i = 0; i < GL_SUB; i++) {
				L[i] += pu_l[i];
				R[i] += pu_r[i];
				pu_l[i] = pu_r[i] = 0.0f;
			}
			pu_on = 0;
		}
		/* the space, at half rate; its output interpolated back up (and, with distortion on
		 * the reverb only, that happens in there) */
		if (!(VOICE_HALF && opt_space24)) {
			PROF_MARK(p_s);
			space_block(E, V, L, R, 0);
			PROF_ADD(p_spc, p_s);
		}
		/* ...or after them, on everything (the DJ filter below can tame it) */
		if (dist.amt && dist.post == 1) {
			dist_block(L, GL_SUB, 0);
			dist_block(R, GL_SUB, 1);
		}
		/* DJ filter, DC blocker, soft clip, out. The filter glides to the fader (~30 ms): set straight
		 * to a jump, its cutoff and its side (low-pass, off, high-pass) changed under the signal
		 * at once, a pop. Its sides meet at the centre (low-pass fully open, off, high-pass at
		 * its lowest), so a glide through the middle is seamless; switched back on, it starts
		 * fresh (the low-pass holding the signal, the high-pass at rest), not where it was left */
		if (filt_v != filt_tgt) {
			const float d = filt_tgt - filt_v;
			filt_v = d < 0.0005f && d > -0.0005f ? filt_tgt : filt_v + 0.08f * d;
			const float was = svf_mode;
			if (filt_v < 0.47f || filt_v > 0.53f)
				filter_setup(filt_v);
			else
				svf_mode = 0.0f;                    /* (off: its settings kept, to fade out on) */
			if (was == 0.0f && svf_mode != 0.0f && svf_mix == 0.0f) {   /* the low-pass already holding the signal */
				const int lp = svf_mode < 0.0f;
				svf_s[0][0] = svf_s[1][0] = 0.0f;
				svf_s[0][1] = lp ? L[0] : 0.0f;
				svf_s[1][1] = lp ? R[0] : 0.0f;
			}
		}
		float a1 = svf_a1, a2 = svf_a2, a3 = svf_a3, k = svf_k, md = svf_mode;
		float s0l = svf_s[0][0], s1l = svf_s[0][1], s0r = svf_s[1][0], s1r = svf_s[1][1];
		float xl = dc_x[0], yl = dc_y[0], xr = dc_x[1], yr = dc_y[1];
		if (md != 0.0f)
			svf_tap = md;
		const float mto = md != 0.0f ? 1.0f : 0.0f;
		if (mto == 1.0f && svf_mix == 1.0f) {
			for (uint32_t i = 0; i < GL_SUB; i++) {
				float l = L[i], r = R[i];
				float v3 = l - s1l, v1 = a1 * s0l + a2 * v3, v2 = s1l + a2 * s0l + a3 * v3;
				s0l = 2.0f * v1 - s0l;
				s1l = 2.0f * v2 - s1l;
				v3 = r - s1r;
				float w1 = a1 * s0r + a2 * v3, w2 = s1r + a2 * s0r + a3 * v3;
				s0r = 2.0f * w1 - s0r;
				s1r = 2.0f * w2 - s1r;
				L[i] = md < 0.0f ? v2 : l - k * v1 - v2;
				R[i] = md < 0.0f ? w2 : r - k * w1 - w2;
			}
		} else if (mto != svf_mix) {
			/* switched on or off: from the dry signal to the filtered one (or back) across the
			 * millisecond, the filter running on its last settings */
			const float tp = svf_tap, dm = (mto - svf_mix) * (1.0f / GL_SUB);
			float mx = svf_mix;
			for (uint32_t i = 0; i < GL_SUB; i++) {
				float l = L[i], r = R[i];
				float v3 = l - s1l, v1 = a1 * s0l + a2 * v3, v2 = s1l + a2 * s0l + a3 * v3;
				s0l = 2.0f * v1 - s0l;
				s1l = 2.0f * v2 - s1l;
				v3 = r - s1r;
				float w1 = a1 * s0r + a2 * v3, w2 = s1r + a2 * s0r + a3 * v3;
				s0r = 2.0f * w1 - s0r;
				s1r = 2.0f * w2 - s1r;
				const float fl = tp < 0.0f ? v2 : l - k * v1 - v2, fr = tp < 0.0f ? w2 : r - k * w1 - w2;
				mx += dm;
				L[i] = l + mx * (fl - l);
				R[i] = r + mx * (fr - r);
			}
			svf_mix = mto;
		}
		/* the master compressor (glue): both sides' peak, caught in 10 ms and let go over 250 ms,
		 * read once a millisecond; above the threshold (-10 to -22 dBFS) the ratio 1.5:1 to 6:1,
		 * a soft knee, a quarter of what it takes back made up. Its gain glides across the
		 * millisecond, so it costs a multiply a sample */
		float cg = comp_g, cgi = 0.0f;
		if (comp_amt > 0.0f || comp_g != 1.0f) {
			float env = comp_env;
			for (uint32_t i = 0; i < GL_SUB; i += 4) {
				float d = L[i] > 0.0f ? L[i] : -L[i], e = R[i] > 0.0f ? R[i] : -R[i];
				d = (d > e ? d : e) * gain;
				env = d > env ? env + 0.0083f * (d - env) : env * 0.99967f;
			}
			comp_env = env;
			float tgt = 1.0f;
			if (comp_amt > 0.0f) {
				float thr = -10.0f - 12.0f * comp_amt, ratio = 1.5f + 4.5f * comp_amt, knee = 6.0f;
				float over = 6.0206f * flog2(env + 1e-6f) - thr, gr;
				gr = over <= -knee ? 0.0f : over >= knee ? over : (over + knee) * (over + knee) / (4.0f * knee);
				gr *= 1.0f - 1.0f / ratio;
				float mk = -thr * (1.0f - 1.0f / ratio) * 0.25f;
				tgt = fexp2((mk - gr) * 0.16610f);
			}
			cgi = (tgt - cg) * (1.0f / GL_SUB);
			comp_g = tgt;
		}
		int16_t *o = lr + 2u * base;
		float gc = gain * cg;
		const float gci = gain * cgi;                /* (the volume and the compressor as one gain) */
		if (dc24) {
			for (uint32_t i = 0; i < GL_SUB; i++) {
				float l = clampf(L[i] * gc, -1.0f, 1.0f);
				float r = clampf(R[i] * gc, -1.0f, 1.0f);
				gc += gci;
				l *= 1.5f - 0.5f * l * l;             /* soft clip, 1.0 at full scale */
				r *= 1.5f - 0.5f * r * r;
				o[2u * i] = (int16_t)(l * 32000.0f);
				o[2u * i + 1u] = (int16_t)(r * 32000.0f);
			}
		} else {
			for (uint32_t i = 0; i < GL_SUB; i++) {
				float l = L[i], r = R[i];
				yl = l - xl + 0.9987f * yl; xl = l;  /* ~10 Hz high-pass */
				yr = r - xr + 0.9987f * yr; xr = r;
				l = clampf(yl * gc, -1.0f, 1.0f);
				r = clampf(yr * gc, -1.0f, 1.0f);
				gc += gci;
				l *= 1.5f - 0.5f * l * l;
				r *= 1.5f - 0.5f * r * r;
				o[2u * i] = (int16_t)(l * 32000.0f);
				o[2u * i + 1u] = (int16_t)(r * 32000.0f);
			}
		}
		for (uint32_t i = 0; i < GL_SUB; i += 8) {   /* a peak for the LEDs, sampled */
			float a = L[i] > 0.0f ? L[i] : -L[i];
			if (a * gain > peak)
				peak = a * gain;
		}
		svf_s[0][0] = s0l; svf_s[0][1] = s1l; svf_s[1][0] = s0r; svf_s[1][1] = s1r;
		dc_x[0] = xl; dc_y[0] = yl; dc_x[1] = xr; dc_y[1] = yr;
	}
	gl_peak = peak;
	if (gl_scope_on)
		scope_fill(n);
#ifdef GL_PROF
	if (prof_cyc) {
		const uint32_t tot = PROF_NOW() - p_t0, miss = prof_miss ? *prof_miss - m_t0 : 0u;
		const uint32_t vox = p_vox - p_kit, rest = tot - p_ctl - p_vox - p_spc;
		const uint32_t part[5] = {p_ctl, vox, p_kit, p_spc, rest};
		for (int i = 0; i < 5; i++) {
			prof_sum[i] += part[i];
			prof_max[i] = part[i] > prof_max[i] ? part[i] : prof_max[i];
		}
		prof_miss_sum += miss;
		prof_miss_max = miss > prof_miss_max ? miss : prof_miss_max;
		prof_n++;
	}
	chk_block(lr, n);
#endif
}
#ifdef GL_PROF
uint32_t gl_check_cost(void) { return chk_last_cyc; }
void gl_check_take(gl_check_t *o)
{
	*o = chk;
	o->notes = notes_fired - chk_notes0;
	chk_notes0 = notes_fired;
	const gl_check_t z = {.ig_min = 1.0f, .cap_min = 99};
	chk = z;
	chk_silent = 0;
}
#endif

/* ================================================================ pieces */

/* Sixteen recipes. Values are percent (0..100). Columns per channel:
 *   ACT TONE LEN REG ECHO VERB PAN CHAR LEVEL      REG: 0,25,50,75,100 = -2..+2 octaves
 * Globals: TEMPO DELAY REVERB FILTER ROOT(0..11) MODE(0..7) DRIFT MOTION */
typedef struct {
	const char *name;
	uint8_t voice[GL_NCH];
	uint8_t ch[GL_NCH][GL_NCP];
	uint8_t g[GL_NGP];
	uint8_t space[3];          /* reverb, shimmer interval, echo time (GL_ECHO_NAME) */
	uint8_t mac[GL_NCH];       /* the channel macros on load, in steps (0 off .. 4 full) */
	uint8_t mac_s;             /* their glide, in seconds (0: the usual 8) */
	uint8_t scene[GL_NCH];     /* the hidden macro scene (•• + FFWD held 3 s on Home brings it in) */
	uint8_t scene_s;
	uint8_t flags;             /* space[GL_SP_FLAGS]: reverse, ping-pong, key travel, macro shape */
	uint8_t chx[GL_NCH];       /* per channel: time division and interval */
	uint8_t ktune;             /* the Kit's tuning (glag_kit.h; 0 the firmware's) */
} recipe;

/* (four heavy pieces, named so the CPU test build can carry them too: GL_TEST_PIECES) */
#define R_SHIFTED_METAL {"Shifted Metal", {GV_KIT, GV_SEQ, GV_BASS, GV_STRINGS}, \
	 {{65, 60, 45, 50, 0, 0, 50, 55, 90}, {55, 45, 40, 50, 30, 35, 40, 45, 55}, \
	  {45, 35, 60, 50, 0, 10, 50, 40, 69}, {30, 35, 75, 50, 15, 55, 60, 30, 40}}, \
	 {75, 35, 50, 50, 9, 5, 15, 40}, {GR_HALL, GS_OCTAVE, 6}, {2, 1, 0, 1}, 8, {4, 3, 2, 2}, 8, 0, {0, 0, 0, 0}, 0}
#define R_WAREHOUSE {"Warehouse", {GV_KIT, GV_BASS, GV_STRINGS, GV_PAD}, \
	 {{60, 55, 35, 50, 0, 0, 50, 25, 71}, {50, 35, 45, 50, 0, 10, 50, 40, 49}, \
	  {55, 55, 30, 50, 20, 40, 45, 60, 35}, {35, 40, 70, 50, 10, 55, 60, 35, 27}}, \
	 {100, 30, 40, 50, 7, 5, 15, 35}, {GR_CHAMBER, GS_OCTAVE, 2}, {1, 1, 1, 0}, 8, {3, 2, 3, 2}, 8, 0, {20, 0, 0, 0}, 0}
#define R_STRING_DRUM_MASS {"String Drum Mass", {GV_KIT, GV_HARPSI, GV_STRINGS, GV_DRONE}, \
	 {{50, 45, 55, 50, 0, 0, 50, 40, 100}, {50, 45, 45, 50, 20, 45, 40, 45, 65}, \
	  {30, 35, 75, 50, 15, 60, 60, 30, 45}, {25, 30, 90, 25, 0, 45, 50, 30, 39}}, \
	 {50, 35, 60, 50, 2, 1, 20, 40}, {GR_HALL, GS_OCTAVE, 5}, {2, 1, 0, 1}, 8, {3, 2, 2, 2}, 8, 0, {0, 0, 0, 0}, 8}
#define R_HARPSI_DRILL {"Harpsi Drill", {GV_KIT, GV_HARPSI, GV_PIZZ, GV_BASS}, \
	 {{60, 50, 40, 50, 0, 0, 50, 40, 96}, {40, 50, 50, 50, 25, 40, 35, 40, 45}, \
	  {45, 45, 45, 50, 20, 40, 65, 40, 41}, {40, 30, 75, 50, 0, 10, 50, 40, 65}}, \
	 {50, 40, 45, 50, 1, 2, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 2}, {3, 1, 0, 0}, 8, {4, 2, 2, 1}, 8, 0, {8, 0, 0, 0}, 0}
static const recipe PIECES[GL_NPIECES] = {
	/* ---- after AMB-1's eight stock pieces (Charles Vestal), in Glag's voices: its pad, bells,
	 * bass and pulse are channels 1 to 4, its numbers mapped onto Glag's controls (the pad's
	 * breaths as long as AMB-1's: LENGTH = 0.12 x Swell / 26) ---- */
	/* Garden: everything, gently */
	{"Garden", {GV_PAD, GV_BELLS, GV_BASS, GV_PULSE},
	 {{75, 40, 28, 50, 27, 65, 50, 20, 60}, {40, 50, 55, 50, 45, 65, 50, 25, 65},
	  {35, 30, 85, 50, 9, 26, 50, 35, 45}, {35, 50, 40, 50, 14, 26, 50, 0, 40}},
	 {52, 45, 68, 50, 2, 1, 57, 52}, {GR_HALL, GS_OCTAVE, 3}, {0, 0, 0, 0}, 0, {2, 2, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Departures: slowed bells an octave down over a quiet pad, as 1/1 */
	{"Departures", {GV_PAD, GV_BELLS, GV_BASS, GV_PULSE},
	 {{75, 20, 25, 50, 18, 70, 50, 20, 35}, {35, 14, 55, 25, 30, 70, 50, 2, 75},
	  {35, 30, 85, 50, 6, 28, 50, 25, 0}, {0, 40, 40, 50, 9, 28, 50, 0, 0}},
	 {40, 30, 77, 50, 1, 0, 44, 45}, {GR_BLOOM, GS_OCTAVE, 3}, {0, 0, 0, 0}, 0, {2, 3, 0, 0}, 16, 0, {0, 0, 0, 0}, 0},
	/* Voices: only the sung pad on unequal loops and a low bass, as 2/1 */
	{"Voices", {GV_PAD, GV_BELLS, GV_BASS, GV_PULSE},
	 {{75, 67, 32, 50, 12, 80, 50, 70, 85}, {30, 34, 55, 50, 20, 80, 50, 15, 0},
	  {35, 30, 85, 25, 4, 32, 50, 30, 25}, {0, 40, 40, 50, 6, 32, 50, 0, 0}},
	 {36, 20, 85, 50, 5, 5, 36, 52}, {GR_SHIMMER, GS_FIFTH, 4}, {0, 0, 0, 0}, 0, {3, 0, 1, 0}, 16, 0, {0, 0, 0, 0}, 0},
	/* Afternoon: a bright pad, busier bells, a light pulse */
	{"Afternoon", {GV_PAD, GV_BELLS, GV_BASS, GV_PULSE},
	 {{75, 60, 23, 50, 30, 60, 50, 20, 50}, {55, 58, 55, 50, 50, 60, 50, 30, 65},
	  {35, 30, 85, 50, 10, 24, 50, 40, 35}, {30, 65, 40, 50, 15, 24, 50, 8, 25}},
	 {64, 50, 60, 50, 7, 3, 61, 60}, {GR_HALL, GS_OCTAVE, 2}, {0, 0, 0, 0}, 0, {1, 3, 1, 2}, 8, 0, {0, 0, 0, 0}, 0},
	/* Night Bus: the pulse forward, metallic bells, short echoes */
	{"Night Bus", {GV_PAD, GV_BELLS, GV_BASS, GV_PULSE},
	 {{75, 35, 18, 50, 33, 55, 50, 20, 45}, {45, 70, 55, 50, 55, 55, 50, 100, 55},
	  {35, 30, 85, 50, 11, 22, 50, 45, 55}, {55, 70, 40, 50, 16, 22, 50, 15, 60}},
	 {76, 55, 51, 50, 9, 5, 65, 70}, {GR_CHAMBER, GS_OCTAVE, 1}, {0, 0, 0, 0}, 0, {1, 2, 1, 3}, 6, 0, {0, 0, 0, 0}, 0},
	/* Shoreline: dark, round bells lost in long echoes, as 2/2 */
	{"Shoreline", {GV_PAD, GV_BELLS, GV_BASS, GV_PULSE},
	 {{75, 30, 37, 50, 51, 55, 50, 20, 40}, {30, 10, 55, 50, 85, 55, 50, 0, 60},
	  {35, 30, 85, 50, 17, 22, 50, 20, 30}, {0, 30, 40, 50, 26, 22, 50, 0, 0}},
	 {44, 85, 94, 50, 4, 6, 44, 72}, {GR_BLOOM, GS_OCTAVE, 4}, {0, 0, 0, 0}, 0, {2, 3, 1, 0}, 12, 0, {0, 0, 0, 0}, 0},
	/* Glass: clangy bells an octave up, dense */
	{"Glass", {GV_PAD, GV_BELLS, GV_BASS, GV_PULSE},
	 {{75, 55, 21, 50, 27, 65, 50, 20, 35}, {60, 82, 55, 75, 45, 65, 50, 45, 80},
	  {35, 30, 85, 75, 9, 26, 50, 30, 30}, {25, 85, 40, 50, 14, 26, 50, 5, 20}},
	 {56, 45, 68, 50, 3, 7, 57, 62}, {GR_SHIMMER, GS_OCTAVE, 2}, {0, 0, 0, 0}, 0, {1, 4, 1, 2}, 6, 0, {0, 0, 0, 0}, 0},
	/* Tides: the most changeable */
	{"Tides", {GV_PAD, GV_BELLS, GV_BASS, GV_PULSE},
	 {{75, 60, 28, 50, 30, 65, 50, 70, 55}, {45, 54, 55, 50, 50, 65, 50, 28, 60},
	  {35, 30, 85, 50, 10, 26, 50, 55, 40}, {40, 50, 40, 50, 15, 26, 50, 5, 35}},
	 {50, 50, 77, 50, 10, 4, 70, 95}, {GR_HALL, GS_OCTAVE, 3}, {0, 0, 0, 0}, 0, {4, 4, 4, 4}, 10, 0, {0, 0, 0, 0}, 0},
	/* ---- Glag's own ---- */
	{"Gate Seven", {GV_PAD, GV_PIANO, GV_DRONE, GV_BELLS},
	 {{40, 30, 75, 50, 20, 80, 50, 10, 60}, {35, 35, 60, 50, 55, 70, 45, 0, 65},
	  {40, 35, 30, 50, 0, 60, 50, 0, 45}, {25, 30, 70, 75, 50, 75, 50, 25, 50}},
	 {40, 50, 75, 50, 0, 0, 25, 40}, {GR_BLOOM, GS_OCTAVE, 3}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	{"Long Wait", {GV_DRONE, GV_FLUTE, GV_PAD, GV_KALIMBA},
	 {{30, 45, 50, 50, 10, 70, 50, 0, 60}, {25, 35, 80, 50, 60, 80, 40, 40, 55},
	  {30, 25, 90, 75, 10, 80, 50, 60, 45}, {30, 40, 40, 50, 60, 60, 65, 50, 45}},
	 {30, 55, 85, 50, 9, 5, 15, 55}, {GR_BLOOM, GS_OCTAVE, 4}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	{"Night Flight", {GV_PAD, GV_KALIMBA, GV_FLUTE, GV_DRONE},
	 {{45, 20, 85, 25, 20, 85, 50, 0, 60}, {40, 30, 60, 50, 65, 70, 35, 30, 50},
	  {20, 30, 90, 50, 60, 85, 65, 60, 50}, {25, 20, 40, 25, 0, 50, 50, 0, 40}},
	 {32, 60, 80, 50, 4, 7, 20, 45}, {GR_BLOOM, GS_OCTAVE, 3}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	{"Lounge", {GV_PIANO, GV_MARIMBA, GV_PAD, GV_FLUTE},
	 {{45, 30, 70, 50, 40, 60, 40, 0, 60}, {25, 25, 45, 75, 50, 70, 65, 70, 40},
	  {35, 40, 70, 25, 20, 70, 50, 30, 55}, {25, 50, 60, 75, 55, 75, 50, 50, 45}},
	 {42, 45, 70, 50, 5, 0, 30, 50}, {GR_CHAMBER, GS_OCTAVE, 3}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	{"Rain City", {GV_SWELL, GV_EP, GV_GONG, GV_SHIMMER},
	 {{45, 55, 75, 25, 25, 85, 50, 60, 65}, {35, 25, 55, 50, 50, 65, 40, 40, 60},
	  {30, 45, 70, 50, 10, 70, 50, 25, 55}, {25, 50, 60, 50, 70, 80, 60, 50, 45}},
	 {37, 60, 85, 50, 4, 5, 30, 55}, {GR_SHIMMER, GS_FIFTH, 3}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	{"Deep Water", {GV_SHIMMER, GV_TAILS, GV_GONG, GV_PAD},
	 {{35, 45, 70, 50, 75, 85, 40, 30, 55}, {35, 55, 70, 50, 50, 75, 60, 50, 55},
	  {25, 40, 80, 50, 15, 80, 50, 75, 50}, {40, 25, 85, 25, 15, 85, 50, 20, 50}},
	 {28, 65, 90, 50, 2, 1, 25, 60}, {GR_SHIMMER, GS_OCTAVE, 4}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	{"Lobby 84", {GV_EP, GV_PIZZ, GV_BASS, GV_SWELL},
	 {{45, 75, 55, 50, 40, 55, 45, 70, 75}, {45, 45, 30, 50, 45, 45, 60, 50, 70},
	  {40, 40, 50, 50, 5, 20, 50, 30, 65}, {40, 45, 60, 50, 20, 70, 50, 40, 60}},
	 {60, 40, 55, 50, 5, 0, 35, 45}, {GR_CHAMBER, GS_OCTAVE, 1}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	{"Long Haul", {GV_PIZZ, GV_TAILS, GV_SWELL, GV_GONG},
	 {{55, 40, 25, 75, 60, 55, 40, 100, 70}, {30, 50, 75, 50, 40, 75, 60, 50, 68},
	  {40, 40, 80, 25, 20, 80, 50, 70, 62}, {25, 45, 75, 50, 10, 70, 50, 0, 65}},
	 {50, 55, 75, 50, 9, 7, 40, 60}, {GR_CHAMBER, GS_OCTAVE, 3}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},   /* (on the Chamber: about 9 % less of the device than the Hall, which the first eight keep) */
#ifdef GL_DEMO_PIECES
	/* ---- audition only: six in styles (not in the firmware yet) ---- */
	/* Berlin school: three Arp loops against each other in sixteenths, on the chord's root,
	 * fifth, seventh and octave: 16 steps low (the bass sequence), 7 in the middle, 5 up high
	 * in eighths; a choir pad; dotted-quarter echoes; the chord moving every few bars */
	{"Sequencer Dawn", {GV_ARP, GV_ARP, GV_ARP, GV_PAD},
	 {{92, 30, 25, 0, 30, 35, 45, 67, 74}, {90, 45, 30, 50, 45, 50, 30, 83, 46},
	  {70, 55, 40, 75, 60, 60, 70, 100, 38}, {30, 30, 85, 50, 10, 75, 50, 70, 50}},
	 {98, 45, 70, 50, 4, 5, 20, 70}, {GR_HALL, GS_OCTAVE, 0}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	/* krautrock: a straight beat (kick on 1 and 3, snare on 2 and 4, soft dark eighth hats),
	 * an eighth-note pedal bass (the Arp's pedal pattern, low), an organ drone, a jangle in
	 * eighths up high, one chord */
	{"Motorik", {GV_PULSE, GV_ARP, GV_DRONE, GV_PIZZ},
	 {{30, 30, 20, 50, 0, 15, 50, 52, 66}, {72, 25, 30, 0, 0, 10, 50, 50, 82},
	  {40, 45, 50, 50, 10, 45, 45, 0, 50}, {60, 50, 30, 75, 40, 45, 70, 0, 48}},
	 {98, 25, 35, 50, 2, 4, 5, 40}, {GR_CHAMBER, GS_OCTAVE, 1}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	/* Tangerine Dream's slow space: dark, climbing */
	{"Dark Orbit", {GV_PAD, GV_TAILS, GV_SHIMMER, GV_GONG},
	 {{50, 30, 80, 25, 20, 80, 50, 40, 60}, {35, 50, 75, 50, 50, 75, 60, 50, 50},
	  {30, 45, 60, 25, 60, 80, 40, 40, 40}, {30, 40, 80, 50, 15, 70, 50, 50, 55}},
	 {36, 55, 85, 50, 2, 2, 25, 75}, {GR_SHIMMER, GS_FIFTH, 4}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	/* city pop: a root-and-octave bass in eighths (Pizz, low), four on the floor with the
	 * snare on 2 and 4 and sixteenth hats, string-and-brass swells on major sevenths, Rhodes
	 * fills up high; the chords moving every bar or two */
	{"Night Drive", {GV_PIZZ, GV_PULSE, GV_SWELL, GV_EP},
	 {{62, 45, 35, 0, 0, 10, 50, 50, 78}, {80, 45, 25, 50, 0, 15, 50, 58, 56},
	  {50, 60, 55, 50, 15, 50, 40, 50, 56}, {60, 60, 45, 75, 30, 45, 65, 50, 62}},
	 {84, 25, 45, 50, 5, 0, 75, 40}, {GR_CHAMBER, GS_OCTAVE, 1}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	/* lofi: dark Rhodes, a soft round bass, boom-bap drums swung hard, kalimba, the DJ
	 * filter half closed */
	{"Study Lamp", {GV_EP, GV_BASS, GV_PULSE, GV_KALIMBA},
	 {{45, 22, 70, 50, 35, 45, 45, 20, 72}, {70, 15, 55, 50, 0, 10, 50, 20, 70},
	  {60, 35, 45, 50, 10, 20, 50, 85, 62}, {30, 30, 50, 50, 45, 50, 65, 35, 40}},
	 {56, 35, 40, 36, 10, 1, 100, 35}, {GR_CHAMBER, GS_OCTAVE, 2}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	/* experimental: glass bells in sixteenths, wandering intervals, octave leaps, all moving */
	{"Static Garden", {GV_BELLS, GV_DRONE, GV_TAILS, GV_PIZZ},
	 {{30, 70, 50, 75, 60, 65, 40, 100, 50}, {40, 60, 50, 25, 10, 60, 50, 100, 45},
	  {45, 60, 55, 50, 55, 65, 60, 100, 50}, {40, 50, 30, 75, 55, 55, 65, 100, 40}},
	 {52, 60, 75, 50, 1, 7, 80, 95}, {GR_BLOOM, GS_OCTAVE, 2}, {0, 0, 0, 0}, 0, {0, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	/* ---- audition only: built around the channel macros at full ---- */
	/* four plucks whose metal, octave and density never sit still: glass in a kaleidoscope */
	{"Kaleidoscope", {GV_BELLS, GV_MARIMBA, GV_KALIMBA, GV_PIZZ},
	 {{60, 50, 45, 75, 35, 55, 30, 50, 66}, {60, 50, 40, 50, 30, 50, 70, 50, 72},
	  {55, 50, 50, 50, 40, 55, 45, 50, 66}, {55, 50, 30, 75, 40, 50, 60, 30, 55}},
	 {52, 40, 65, 50, 7, 3, 40, 60}, {GR_HALL, GS_OCTAVE, 1}, {4, 4, 4, 4}, 6, {4, 4, 4, 4}, 6, 0, {0, 0, 0, 0}, 0},
	/* held sounds turning slowly through brightness, detune and breath, like weather */
	{"Weather", {GV_PAD, GV_SWELL, GV_DRONE, GV_GONG},
	 {{40, 45, 85, 50, 15, 80, 40, 50, 58}, {35, 50, 70, 50, 20, 70, 60, 50, 50},
	  {40, 45, 60, 25, 10, 60, 50, 40, 45}, {30, 45, 80, 25, 15, 70, 50, 50, 45}},
	 {22, 35, 85, 50, 2, 1, 30, 60}, {GR_BLOOM, GS_OCTAVE, 3}, {4, 4, 4, 4}, 10, {4, 4, 4, 4}, 10, 0, {0, 0, 0, 0}, 0},
	/* fast glides: the Rhodes' tremolo, the flute's vibrato and the piano's tine all wobbling,
	 * a warped tape */
	{"Wobble Room", {GV_EP, GV_PIANO, GV_FLUTE, GV_TAILS},
	 {{70, 40, 50, 50, 35, 45, 40, 50, 78}, {55, 40, 55, 50, 30, 50, 60, 50, 68},
	  {45, 45, 50, 50, 35, 55, 55, 50, 55}, {45, 50, 60, 25, 45, 60, 50, 50, 55}},
	 {44, 50, 55, 40, 10, 5, 50, 50}, {GR_CHAMBER, GS_OCTAVE, 2}, {4, 4, 4, 4}, 4, {4, 4, 4, 4}, 4, 0, {0, 0, 0, 0}, 0},
	/* Sequencer Dawn's loops left to wander: the macros push the Arps between their loops and
	 * patterns, the bass between root and fifth, the pulse's hits and swing */
	{"Drift Sequencer", {GV_ARP, GV_ARP, GV_BASS, GV_PULSE},
	 {{85, 35, 25, 0, 30, 35, 45, 67, 70}, {75, 50, 30, 75, 50, 55, 65, 83, 45},
	  {20, 30, 85, 50, 0, 20, 50, 40, 60}, {45, 40, 30, 50, 10, 20, 50, 60, 50}},
	 {94, 40, 60, 50, 9, 5, 25, 60}, {GR_HALL, GS_OCTAVE, 0}, {4, 4, 2, 3}, 12, {4, 4, 2, 3}, 12, 0, {0, 0, 0, 0}, 0},
	/* quick glides on everything: euclidean hits thinning and crowding, buzzing swoops,
	 * bells leaping octaves over a breathing pad */
	{"Glitch Choir", {GV_PULSE, GV_SHIMMER, GV_BELLS, GV_PAD},
	 {{55, 50, 35, 50, 20, 25, 50, 30, 66}, {50, 50, 45, 50, 40, 60, 35, 50, 52},
	  {55, 50, 40, 75, 40, 50, 65, 75, 55}, {35, 40, 80, 50, 10, 70, 50, 50, 55}},
	 {70, 45, 60, 50, 4, 7, 50, 70}, {GR_SHIMMER, GS_FIFTH, 1}, {0, 0, 0, 0}, 3, {4, 4, 4, 4}, 3, 0, {0, 0, 0, 0}, 0},
	/* ---- audition only: nods to five records, with the new modes ---- */
	/* Autechre, Amber (1994): loop-built and simple, warm and melancholy. A detuned pad, a
	 * seven-step Arp loop as the lead, soft swung euclidean drums, a low bass; tape echo
	 * ping-ponging; macros breathing on pad and lead */
	{"Amber", {GV_PAD, GV_ARP, GV_PULSE, GV_BASS},
	 {{35, 40, 80, 50, 15, 75, 45, 70, 53}, {70, 30, 40, 50, 45, 50, 65, 83, 48},
	  {35, 30, 30, 50, 15, 25, 50, 30, 46}, {20, 25, 85, 50, 0, 20, 50, 40, 50}},
	 {72, 40, 60, 50, 5, 1, 30, 55}, {GR_HALL, GS_OCTAVE, 0}, {2, 3, 1, 0}, 12, {3, 4, 2, 1}, 10,
	 GL_FLAG_PINGPONG, {0, 0, 0, 0}, 0},
	/* Aphex Twin, Selected Ambient Works II, "Blue Calx": beatless, its melodic highlight. A dark
	 * pad, slow bells on the beat, a drone a fifth, tails; Bloom with reverse swells */
	{"Blue Calx", {GV_PAD, GV_BELLS, GV_DRONE, GV_TAILS},
	 {{35, 35, 85, 50, 15, 80, 50, 60, 67}, {45, 40, 60, 75, 45, 70, 40, 20, 61},
	  {40, 35, 60, 25, 10, 60, 50, 0, 55}, {30, 40, 70, 50, 50, 70, 60, 50, 49}},
	 {28, 45, 80, 50, 1, 5, 20, 65}, {GR_BLOOM, GS_OCTAVE, 1}, {1, 2, 0, 2}, 16, {3, 3, 2, 4}, 16,
	 GL_FLAG_REVERSE, {0, 0, 0, 0}, 0},
	/* SAW II again, "standing in a power station on acid": a drone in octaves, gongs, a deep
	 * pad, buzzing swoops, at 30 BPM in Phrygian; reverse swells and macros on a long rise */
	{"Power Station", {GV_DRONE, GV_GONG, GV_PAD, GV_SHIMMER},
	 {{50, 55, 60, 25, 10, 60, 50, 67, 60}, {30, 40, 85, 25, 20, 75, 40, 70, 55},
	  {40, 25, 90, 25, 10, 80, 55, 80, 55}, {25, 45, 50, 50, 40, 70, 60, 60, 39}},
	 {10, 45, 90, 50, 2, 2, 15, 75}, {GR_BLOOM, GS_OCTAVE, 4}, {2, 2, 2, 2}, 24, {4, 4, 4, 4}, 24,
	 GL_FLAG_REVERSE | (2u << 5), {0, 0, 0, 0}, 0},
	/* Michael Nyman, Drowning by Numbers, "Trysting Fields": all of it from Mozart's slow movement
	 * (K.364, C minor). Staccato strings in eighths (Pizz), an up-down Arp a third above them
	 * (Nyman's parallel thirds), sustained strings and saxes (Swell), a bass leaning on the fifth;
	 * the chords moving every bar or two */
	{"Trysting Fields", {GV_PIZZ, GV_ARP, GV_SWELL, GV_BASS},
	 {{62, 55, 25, 50, 10, 30, 35, 0, 79}, {70, 45, 35, 50, 15, 35, 65, 17, 56},
	  {45, 55, 60, 50, 15, 50, 50, 55, 62}, {30, 30, 70, 50, 0, 20, 50, 70, 65}},
	 {56, 25, 45, 50, 0, 5, 65, 35}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 2, 1}, 8,
	 0, {0, 1u << 2, 0, 0}, 0},
	/* Steve Reich, Music for 18 Musicians: a steady pulse in mallets and pianos, voices and
	 * clarinets swelling for a breath; chords moving by re-voicing and to their relative minor.
	 * Two Arp loops of 7 and 5 against each other in sixteenths, the second a third above (they
	 * phase), pulsing piano eighths (Pizz, low), breaths (Swell); key travel: relative */
	{"Eighteen", {GV_ARP, GV_ARP, GV_PIZZ, GV_SWELL},
	 {{88, 45, 25, 50, 10, 30, 35, 83, 67}, {88, 50, 25, 75, 10, 30, 65, 100, 55},
	  {70, 40, 25, 25, 5, 25, 50, 0, 67}, {50, 45, 70, 50, 10, 45, 50, 40, 64}},
	 {100, 15, 40, 50, 9, 0, 35, 30}, {GR_CHAMBER, GS_OCTAVE, 5}, {1, 1, 0, 1}, 8, {2, 2, 1, 3}, 8,
	 (3u << 2) | (1u << 5), {0, 1u << 2, 0, 0}, 0},
	/* ---- audition only: the four new voices, in several octaves ---- */
	/* Juno strings in the middle, a Glow lead an octave up, a round bass, soft swung rings */
	{"Juno Hours", {GV_STRINGS, GV_GLOW, GV_BASS, GV_PULSE},
	 {{35, 45, 50, 50, 15, 60, 50, 30, 66}, {45, 45, 55, 75, 40, 55, 60, 30, 60},
	  {20, 25, 80, 50, 0, 20, 50, 40, 60}, {30, 30, 30, 50, 10, 20, 50, 28, 51}},
	 {64, 35, 55, 50, 4, 1, 45, 50}, {GR_CHAMBER, GS_OCTAVE, 1}, {2, 3, 0, 0}, 10, {3, 4, 1, 1}, 10, 0, {0, 0, 0, 0}, 0},
	/* two Glows two octaves apart, the high one a fifth above, a pad and a kalimba between */
	{"Glow Garden", {GV_GLOW, GV_GLOW, GV_PAD, GV_KALIMBA},
	 {{40, 40, 70, 25, 30, 55, 35, 20, 77}, {40, 55, 60, 100, 45, 65, 65, 60, 56},
	  {30, 35, 85, 50, 10, 75, 50, 60, 63}, {35, 50, 50, 75, 40, 55, 45, 50, 60}},
	 {40, 45, 70, 50, 9, 3, 30, 60}, {GR_BLOOM, GS_OCTAVE, 2}, {2, 3, 0, 1}, 12, {3, 4, 2, 2}, 12,
	 GL_FLAG_PINGPONG, {0, 2u << 2, 0, 0}, 0},
	/* the Seq galloping low across three octaves, Juno strings high, a bass, a 4/4 pulse */
	{"Neon Ladder", {GV_SEQ, GV_STRINGS, GV_BASS, GV_PULSE},
	 {{75, 50, 40, 25, 35, 40, 45, 67, 57}, {30, 50, 55, 75, 20, 60, 55, 60, 47},
	  {25, 30, 80, 50, 0, 20, 50, 50, 51}, {55, 40, 25, 50, 10, 20, 50, 60, 47}},
	 {90, 40, 50, 50, 0, 5, 40, 55}, {GR_HALL, GS_OCTAVE, 5}, {3, 1, 0, 1}, 8, {4, 2, 1, 2}, 8, 0, {0, 0, 0, 0}, 0},
	/* the supersaw low and slow, a Glow above it, a drone, gongs: heavy, for a big moment */
	{"Supernova", {GV_SUPER, GV_GLOW, GV_DRONE, GV_GONG},
	 {{35, 45, 70, 25, 15, 70, 50, 50, 69}, {35, 50, 60, 75, 45, 65, 60, 40, 64},
	  {40, 40, 60, 25, 10, 60, 50, 0, 55}, {30, 40, 80, 25, 20, 75, 45, 60, 61}},
	 {30, 45, 80, 50, 2, 5, 25, 70}, {GR_BLOOM, GS_OCTAVE, 3}, {3, 2, 0, 1}, 16, {4, 3, 2, 2}, 16,
	 GL_FLAG_REVERSE | (2u << 5), {0, 0, 0, 0}, 0},
	/* strings two octaves apart (the high ones a third above), a Glow in the middle, bells */
	{"Strings at Night", {GV_STRINGS, GV_STRINGS, GV_GLOW, GV_BELLS},
	 {{30, 35, 60, 25, 10, 55, 40, 20, 73}, {30, 55, 50, 75, 20, 65, 60, 60, 54},
	  {40, 45, 55, 50, 35, 55, 50, 40, 61}, {35, 45, 55, 75, 40, 60, 55, 20, 51}},
	 {46, 40, 65, 50, 5, 0, 35, 55}, {GR_HALL, GS_OCTAVE, 1}, {2, 2, 2, 1}, 12, {3, 3, 3, 2}, 12, 0, {0, 1u << 2, 0, 0}, 0},
	/* ---- audition only: the new voices, after the artists we keep coming back to ---- */
	/* Eno (Thursday Afternoon, Music for Airports): a slow sparse Glow up high, rare Juno chords
	 * ringing out, a pad, kalimba; Bloom and two-bar echoes */
	{"Thursday", {GV_GLOW, GV_STRINGS, GV_PAD, GV_KALIMBA},
	 {{30, 35, 85, 75, 40, 70, 40, 15, 72}, {20, 35, 90, 50, 25, 70, 55, 25, 62},
	  {30, 30, 85, 50, 10, 80, 50, 60, 57}, {30, 45, 60, 75, 45, 60, 60, 50, 54}},
	 {24, 50, 80, 50, 2, 3, 20, 60}, {GR_BLOOM, GS_OCTAVE, 4}, {2, 1, 0, 1}, 16, {3, 2, 1, 2}, 16, 0, {0, 0, 0, 0}, 0},
	/* Tangerine Dream (Rubycon, Phaedra): the Seq bouncing octaves low in sixteenths, a slow
	 * supersaw underneath, Juno chords on the half bar, a drone; its macro on a long rise */
	{"Rubycon", {GV_SEQ, GV_SUPER, GV_STRINGS, GV_DRONE},
	 {{88, 45, 35, 25, 35, 40, 40, 0, 63}, {30, 35, 75, 25, 15, 70, 50, 45, 46},
	  {45, 40, 50, 50, 25, 55, 60, 40, 46}, {40, 40, 60, 25, 10, 60, 50, 0, 42}},
	 {84, 40, 70, 50, 4, 2, 30, 65}, {GR_HALL, GS_OCTAVE, 0}, {3, 1, 1, 0}, 12, {4, 2, 2, 1}, 12,
	 2u << 5, {0, 0, 0, 0}, 0},
	/* Autechre (Amber, Tri Repetae): a melancholy Glow, the Seq walking in eighths, swung
	 * euclidean rings, Juno chords on the beat; ping-pong */
	{"Repetae", {GV_GLOW, GV_SEQ, GV_PULSE, GV_STRINGS},
	 {{45, 45, 60, 50, 40, 50, 40, 40, 73}, {70, 40, 40, 50, 35, 40, 60, 100, 65},
	  {40, 30, 30, 50, 15, 25, 50, 30, 65}, {65, 40, 35, 50, 20, 50, 55, 30, 58}},
	 {76, 40, 55, 50, 5, 1, 35, 55}, {GR_CHAMBER, GS_OCTAVE, 0}, {2, 2, 1, 1}, 10, {3, 3, 2, 2}, 10,
	 GL_FLAG_PINGPONG, {0, 0, 0, 0}, 0},
	/* Aphex Twin (Avril 14th, SAW): a near-sine Glow an octave up, Juno chords on the bar
	 * ringing long, a dark pad, tails; reverse swells */
	{"Avril", {GV_GLOW, GV_STRINGS, GV_PAD, GV_TAILS},
	 {{50, 40, 65, 75, 30, 55, 45, 0, 61}, {25, 35, 85, 50, 20, 60, 55, 20, 51},
	  {30, 30, 85, 25, 10, 80, 50, 60, 47}, {30, 40, 70, 50, 45, 65, 60, 50, 41}},
	 {36, 40, 70, 50, 0, 0, 30, 55}, {GR_HALL, GS_OCTAVE, 2}, {1, 2, 0, 2}, 14, {2, 3, 1, 3}, 14,
	 GL_FLAG_REVERSE, {0, 0, 0, 0}, 0},
	/* Nyman and Reich: chugging Juno chords on every eighth, the Seq in broken thirds in
	 * sixteenths, a Glow a third above interlocking, a bass on the fifth */
	{"Chamber Pulse", {GV_STRINGS, GV_SEQ, GV_GLOW, GV_BASS},
	 {{88, 45, 25, 50, 10, 35, 40, 40, 60}, {88, 45, 30, 50, 15, 30, 60, 33, 47},
	  {60, 40, 45, 75, 20, 40, 55, 40, 45}, {35, 30, 70, 50, 0, 20, 50, 70, 58}},
	 {98, 20, 40, 50, 7, 5, 60, 35}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 1, 1, 0}, 8, {1, 2, 2, 1}, 8, 0, {0, 0, 1u << 2, 0}, 0},
	/* lofi, after Study Lamp: Juno chords on the beat, a Glow, a round bass, boom-bap drums
	 * swung hard, the DJ filter half closed */
	{"Juno Lamp", {GV_STRINGS, GV_GLOW, GV_BASS, GV_PULSE},
	 {{62, 30, 40, 50, 30, 45, 45, 30, 60}, {35, 35, 55, 75, 40, 50, 60, 30, 46},
	  {70, 15, 55, 50, 0, 10, 50, 20, 64}, {60, 35, 45, 50, 10, 20, 50, 85, 55}},
	 {56, 35, 40, 36, 10, 1, 70, 35}, {GR_CHAMBER, GS_OCTAVE, 2}, {1, 2, 0, 0}, 10, {2, 3, 1, 1}, 10, 0, {0, 0, 0, 0}, 0},
	/* ---- audition only: more uses for the new voices ---- */
	/* dub techno: Juno chord stabs syncopated by their macro, thrown into ping-pong echoes, a
	 * deep bass, a soft four-on-the-floor, a dark pad */
	{"Dub Stabs", {GV_STRINGS, GV_BASS, GV_PULSE, GV_PAD},
	 {{65, 30, 15, 50, 65, 45, 50, 40, 59}, {30, 20, 70, 50, 0, 15, 50, 30, 57},
	  {80, 30, 25, 50, 5, 20, 50, 56, 48}, {25, 25, 85, 25, 15, 70, 50, 60, 37}},
	 {100, 60, 55, 50, 5, 5, 25, 40}, {GR_CHAMBER, GS_OCTAVE, 0}, {3, 0, 0, 1}, 8, {4, 1, 1, 2}, 8,
	 GL_FLAG_PINGPONG, {0, 0, 0, 0}, 0},
	/* synthwave: a supersaw bed, the Seq bouncing octaves in sixteenths, a Glow lead, four on
	 * the floor with a snare on 2 and 4 */
	{"Outrun", {GV_SUPER, GV_SEQ, GV_GLOW, GV_PULSE},
	 {{35, 45, 70, 50, 15, 55, 50, 55, 63}, {90, 50, 35, 25, 25, 35, 45, 0, 77},
	  {50, 50, 55, 75, 35, 50, 60, 70, 69}, {80, 45, 25, 50, 5, 15, 50, 56, 74}},
	 {80, 35, 55, 50, 9, 5, 45, 45}, {GR_HALL, GS_OCTAVE, 0}, {1, 2, 2, 0}, 8, {2, 3, 3, 1}, 8, 0, {0, 0, 0, 0}, 0},
	/* Vangelis (Blade Runner): a low brassy supersaw, a Glow lead with vibrato above, high
	 * bells, rare Juno chords; a long hall */
	{"Tears in Rain", {GV_SUPER, GV_GLOW, GV_BELLS, GV_STRINGS},
	 {{30, 50, 80, 25, 20, 75, 50, 60, 63}, {40, 50, 70, 75, 45, 70, 55, 90, 63},
	  {30, 45, 70, 75, 40, 70, 40, 75, 48}, {15, 40, 85, 50, 25, 65, 60, 50, 52}},
	 {40, 50, 88, 50, 2, 5, 25, 55}, {GR_HALL, GS_OCTAVE, 1}, {2, 2, 0, 1}, 14, {3, 3, 1, 2}, 14, 0, {0, 0, 0, 0}, 0},
	/* Boards of Canada: wide Juno chords (chorus II) on the bar, a Glow, soft swung rings, a
	 * bass */
	{"Hazy Kodak", {GV_STRINGS, GV_GLOW, GV_PULSE, GV_BASS},
	 {{30, 30, 70, 50, 25, 55, 50, 100, 68}, {40, 40, 60, 50, 40, 55, 60, 70, 55},
	  {45, 30, 35, 50, 10, 20, 50, 35, 53}, {25, 20, 80, 50, 0, 15, 50, 40, 65}},
	 {62, 35, 55, 40, 4, 1, 35, 50}, {GR_CHAMBER, GS_OCTAVE, 2}, {2, 2, 1, 0}, 12, {3, 3, 2, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Jean-Michel Jarre (Oxygene): the Seq bouncing, Juno chords on the half bar, a supersaw
	 * swelling, soft euclidean rings; key travel in lifts */
	{"Oxygen", {GV_SEQ, GV_STRINGS, GV_SUPER, GV_PULSE},
	 {{85, 45, 35, 50, 35, 45, 40, 0, 66}, {45, 45, 60, 50, 25, 60, 60, 60, 54},
	  {30, 40, 75, 50, 20, 70, 50, 40, 48}, {40, 35, 30, 50, 15, 25, 50, 25, 54}},
	 {92, 40, 65, 50, 0, 5, 40, 60}, {GR_HALL, GS_OCTAVE, 0}, {2, 1, 1, 0}, 10, {3, 2, 2, 1}, 10,
	 GL_FLAG_PINGPONG | (2u << 2), {0, 0, 0, 0}, 0},
	/* ambient techno (after Gas): a soft four-on-the-floor kick, dark Juno chords off the beat,
	 * a pad and a drone, all in a foggy Bloom */
	{"Fog Machine", {GV_PULSE, GV_STRINGS, GV_PAD, GV_DRONE},
	 {{80, 20, 30, 50, 10, 45, 50, 53, 55}, {60, 25, 25, 50, 40, 60, 55, 40, 61},
	  {25, 25, 90, 50, 10, 85, 50, 60, 48}, {35, 30, 70, 25, 10, 70, 50, 0, 44}},
	 {98, 40, 75, 42, 7, 5, 20, 55}, {GR_BLOOM, GS_OCTAVE, 0}, {0, 4, 1, 0}, 8, {1, 4, 2, 1}, 8, 0, {0, 0, 0, 0}, 0},
	/* minimal (after Glass and Reich): two Glows a third apart in eighths, the Seq in broken
	 * thirds, Juno chords on the bar; one key, slowly turning */
	{"Glass Tower", {GV_GLOW, GV_GLOW, GV_SEQ, GV_STRINGS},
	 {{95, 45, 40, 75, 15, 40, 35, 60, 68}, {95, 45, 40, 75, 15, 40, 65, 60, 60},
	  {90, 45, 30, 50, 15, 35, 50, 33, 71}, {25, 40, 70, 50, 15, 55, 50, 40, 63}},
	 {92, 20, 45, 50, 2, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 5}, {1, 1, 1, 0}, 8, {2, 2, 2, 1}, 8, 0, {0, 1u << 2, 0, 0}, 0},
	/* a slow space: a supersaw two octaves down to one, a Glow far above, Juno chords ringing
	 * long, gongs; reverse swells, macros on a long rise */
	{"Low Orbit", {GV_SUPER, GV_GLOW, GV_STRINGS, GV_GONG},
	 {{30, 40, 80, 25, 15, 75, 50, 50, 74}, {30, 45, 75, 100, 45, 70, 60, 60, 60},
	  {15, 35, 90, 25, 25, 70, 45, 30, 63}, {30, 40, 80, 25, 20, 75, 50, 60, 65}},
	 {20, 45, 85, 50, 1, 2, 15, 75}, {GR_BLOOM, GS_OCTAVE, 4}, {3, 2, 1, 1}, 20, {4, 3, 2, 2}, 20,
	 GL_FLAG_REVERSE | (2u << 5), {0, 0, 0, 0}, 0},
	/* ---- the four newest voices, and the styles asked for ---- */
	/* Vangelis's CS-80 (Blade Runner): a Ribbon line swooping in, the hand pressing it brighter
	 * and into vibrato; low chords, a pad, glass bells; a long hall */
	{"Off-World", {GV_RIBBON, GV_STRINGS, GV_PAD, GV_BELLS},
	 {{45, 55, 70, 50, 35, 75, 50, 15, 72}, {25, 35, 70, 25, 15, 70, 50, 60, 61},
	  {40, 30, 80, 50, 10, 70, 50, 40, 55}, {40, 45, 75, 75, 40, 80, 60, 30, 55}},
	 {30, 45, 88, 50, 2, 5, 20, 45}, {GR_HALL, GS_OCTAVE, 1}, {2, 0, 1, 1}, 12, {4, 2, 3, 2}, 12, 0, {0, 0, 0, 0}, 0},
	/* the Ribbon as a reed, a harmonica's nasal pulse, over rolled harp chords and a drone */
	{"Harmonica Rain", {GV_RIBBON, GV_GLOW, GV_HARP, GV_DRONE},
	 {{50, 45, 55, 50, 40, 60, 45, 90, 100}, {60, 40, 60, 75, 45, 70, 65, 60, 95},
	  {60, 45, 60, 50, 30, 70, 35, 50, 100}, {30, 30, 50, 50, 0, 60, 50, 0, 55}},
	 {40, 40, 75, 50, 7, 4, 20, 40}, {GR_CHAMBER, GS_OCTAVE, 0}, {1, 1, 1, 0}, 10, {3, 3, 4, 1}, 10, 0, {0, 0, 0, 0}, 0},
	/* French house: a slapped Funk line, off-beat chord stabs, four on the floor, a Seq high up,
	 * ping-pong eighths (with the pump and the auto filter in the demo) */
	{"Disco Filter", {GV_FUNK, GV_STRINGS, GV_PULSE, GV_SEQ},
	 {{70, 40, 35, 50, 0, 10, 50, 55, 70}, {70, 55, 30, 50, 30, 40, 50, 70, 51},
	  {80, 55, 30, 50, 0, 15, 50, 60, 56}, {85, 40, 25, 75, 35, 30, 55, 0, 37}},
	 {100, 30, 40, 50, 9, 1, 10, 35}, {GR_CHAMBER, GS_OCTAVE, 5}, {1, 2, 0, 1}, 8, {3, 4, 2, 3}, 8,
	 GL_FLAG_PINGPONG, {0, 0, 0, 0}, 0},
	/* lo-fi house: dusty wide chords, a fingered Funk bass, a swung beat, an EP, the top rolled
	 * off */
	{"Lofi House", {GV_STRINGS, GV_FUNK, GV_PULSE, GV_EP},
	 {{50, 30, 45, 50, 35, 50, 50, 90, 55}, {45, 25, 50, 50, 0, 10, 50, 10, 69},
	  {78, 30, 35, 50, 0, 20, 50, 75, 55}, {35, 30, 60, 50, 40, 55, 60, 40, 40}},
	 {98, 35, 50, 40, 5, 1, 15, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {2, 1, 0, 1}, 10, {4, 2, 2, 3}, 10, 0, {0, 0, 0, 0}, 0},
	/* trap at half time: a low kick, sixteenth hats, the snare on the three; a long gliding 808,
	 * dark glass bells, a pad */
	{"Glass Trap", {GV_PULSE, GV_BASS, GV_BELLS, GV_PAD},
	 {{70, 60, 40, 25, 0, 15, 50, 55, 77}, {60, 10, 70, 50, 0, 5, 50, 60, 64},
	  {65, 35, 50, 50, 40, 55, 55, 45, 60}, {30, 25, 70, 50, 10, 60, 50, 30, 44}},
	 {50, 35, 55, 50, 1, 2, 15, 30}, {GR_HALL, GS_OCTAVE, 7}, {0, 1, 1, 0}, 8, {2, 3, 3, 2}, 8, 0, {0, 0, 0, 0}, 0},
	/* Burzum's dungeon ambient (Tomhet): a plain flute line again and again, a choir-like pad,
	 * the harpsichord's lute stop, a drone; dark, slow, in a cold hall (tape hiss in the demo) */
	{"Tomhet", {GV_FLUTE, GV_PAD, GV_HARPSI, GV_DRONE},
	 {{40, 35, 70, 50, 30, 75, 45, 20, 70}, {50, 25, 85, 50, 10, 70, 50, 50, 53},
	  {25, 30, 40, 50, 30, 65, 60, 0, 79}, {20, 25, 60, 50, 0, 50, 50, 0, 34}},
	 {25, 40, 85, 42, 9, 5, 10, 15}, {GR_HALL, GS_OCTAVE, 3}, {0, 1, 0, 0}, 20, {2, 3, 2, 1}, 20, 0, {0, 0, 0, 0}, 0},
	/* Autechre's All End: one smeared sound for a long time, feeding back on itself: a drone,
	 * shimmer and tails through the string echo into the Bloom, every macro slowly rising */
	{"All End", {GV_DRONE, GV_SHIMMER, GV_TAILS, GV_SWELL},
	 {{20, 50, 80, 50, 40, 80, 50, 25, 35}, {70, 40, 80, 50, 50, 90, 40, 50, 48},
	  {70, 35, 80, 50, 60, 85, 60, 60, 48}, {40, 35, 90, 25, 30, 80, 50, 50, 39}},
	 {10, 70, 92, 50, 4, 3, 30, 60}, {GR_BLOOM, GS_FIFTH, GL_ECHO_STRING}, {3, 3, 3, 3}, 30, {4, 4, 4, 4}, 40,
	 (2u << 5), {0, 0, 0, 0}, 0},
	/* Nyman (The Draughtsman's Contract) outdone: the harpsichord in sixteenths on 8' and 4',
	 * strings stabbing in eighths, the Ribbon as the band's brass, a ground bass; the macros
	 * moving in blocks, bar by bar */
	{"Draughtsman", {GV_HARPSI, GV_STRINGS, GV_RIBBON, GV_BASS},
	 {{90, 70, 35, 50, 15, 35, 40, 100, 60}, {85, 65, 25, 50, 10, 35, 60, 40, 55},
	  {60, 65, 45, 50, 15, 40, 50, 35, 55}, {80, 45, 30, 50, 0, 10, 50, 50, 66}},
	 {92, 30, 40, 50, 2, 5, 30, 40}, {GR_CHAMBER, GS_OCTAVE, 7}, {1, 1, 2, 0}, 6, {3, 4, 3, 2}, 6,
	 (1u << 5), {0, 0, 0, 0}, 0},
	/* more Nyman than Nyman: two harpsichords a third apart, one in sixteenths, one in
	 * eighths; strings driving in eighths, a running bass */
	{"Nyman Nyman", {GV_HARPSI, GV_HARPSI, GV_STRINGS, GV_BASS},
	 {{90, 70, 30, 50, 10, 35, 30, 50, 55}, {70, 60, 40, 50, 10, 35, 70, 100, 62},
	  {90, 60, 20, 50, 0, 30, 50, 30, 55}, {80, 50, 25, 50, 0, 10, 50, 70, 64}},
	 {100, 25, 35, 50, 9, 5, 40, 50}, {GR_CHAMBER, GS_OCTAVE, 5}, {1, 1, 2, 1}, 6, {4, 3, 4, 3}, 6,
	 (1u << 5), {0, 4, 0, 0}, 0},
	/* harp glissandi washing up and down a Lydian scale, a Glow above, a pad and a soft bass */
	{"Harp Lagoon", {GV_HARP, GV_GLOW, GV_PAD, GV_BASS},
	 {{55, 50, 70, 50, 30, 70, 45, 100, 74}, {60, 45, 60, 75, 45, 70, 65, 60, 60},
	  {45, 30, 80, 50, 10, 70, 50, 40, 54}, {30, 20, 70, 50, 0, 20, 50, 30, 66}},
	 {40, 40, 80, 50, 0, 3, 25, 45}, {GR_SHIMMER, GS_OCTAVE, 0}, {1, 1, 0, 0}, 10, {4, 3, 2, 1}, 10, 0, {0, 0, 0, 0}, 0},
	/* funk: a slapped line with the envelope filter's quack, a swung beat, chord stabs, the
	 * Ribbon as a lead synth up high */
	{"Funk Machine", {GV_FUNK, GV_PULSE, GV_STRINGS, GV_RIBBON},
	 {{80, 50, 30, 50, 0, 10, 50, 90, 75}, {70, 60, 35, 50, 0, 15, 50, 70, 60},
	  {75, 55, 25, 50, 20, 35, 55, 50, 50}, {55, 70, 40, 75, 25, 40, 45, 50, 66}},
	 {80, 30, 35, 50, 4, 1, 10, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {2, 0, 1, 1}, 8, {4, 3, 3, 3}, 8, 0, {0, 0, 0, 0}, 0},
	/* ---- the Kit (after the 1997 drum recipes): CHARACTER is its split, and the macro moves it;
	 * dry, as those records' drums are (no echo, no reverb on its channel) ---- */
	/* lofi: the core only (kick, R-8 snare, metal hat, clank), clean, with an EP and a pad */
	{"Canvas Room", {GV_KIT, GV_EP, GV_BASS, GV_PAD},
	 {{55, 45, 35, 50, 0, 0, 50, 15, 85}, {40, 45, 55, 50, 25, 45, 40, 40, 60},
	  {35, 30, 80, 50, 5, 15, 50, 30, 60}, {40, 30, 70, 50, 10, 60, 60, 30, 42}},
	 {64, 30, 45, 50, 2, 1, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {1, 1, 0, 0}, 8, {3, 2, 2, 1}, 8, 0, {0, 0, 0, 0}, 0},
	/* the shifted hats and the clank in front, a sequence and strings behind */
	R_SHIFTED_METAL,
	/* the whole kit: crunch, the Nord hits, rolls into each phrase, open hats; Phrygian */
	{"Crunch Roll", {GV_KIT, GV_GLOW, GV_DRONE, GV_SEQ},
	 {{75, 55, 55, 50, 0, 0, 50, 85, 98}, {35, 35, 65, 50, 30, 55, 35, 40, 53},
	  {30, 25, 90, 50, 0, 45, 50, 30, 39}, {50, 50, 35, 25, 35, 30, 65, 60, 50}},
	 {80, 40, 50, 50, 4, 2, 20, 45}, {GR_CHAMBER, GS_OCTAVE, 5}, {2, 1, 1, 1}, 8, {4, 2, 2, 3}, 8, 0, {0, 0, 0, 0}, 0},
	/* ambient: few hits, long ones (tissue strokes, long hats), bells and a shimmer in a hall */
	{"Tissue Hall", {GV_KIT, GV_BELLS, GV_PAD, GV_SHIMMER},
	 {{25, 40, 50, 50, 0, 0, 50, 60, 88}, {35, 45, 60, 50, 40, 60, 40, 30, 66},
	  {50, 30, 80, 50, 15, 70, 60, 30, 66}, {25, 40, 70, 50, 20, 60, 55, 40, 43}},
	 {50, 45, 70, 50, 7, 3, 25, 40}, {GR_HALL, GS_OCTAVE, 7}, {3, 1, 1, 0}, 10, {4, 2, 2, 2}, 10, 0, {0, 0, 0, 0}, 0},
	/* ---- the Kit's grooves (•• + FFWD on its channel), each at the tempo it has in mind ---- */
	/* UK garage two-step: 65 here, 130 felt; a swung kick that skips the 3, hats shuffling,
	 * the funk bass's sixteenths as garage eighths, EP chords */
	{"Two Step", {GV_KIT, GV_FUNK, GV_EP, GV_PAD},
	 {{55, 55, 35, 50, 0, 0, 50, 30, 90}, {55, 35, 40, 50, 0, 10, 50, 20, 62},
	  {45, 50, 45, 50, 25, 35, 40, 45, 50}, {35, 40, 60, 50, 10, 50, 60, 35, 35}},
	 {45, 30, 40, 50, 5, 1, 15, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {1, 1, 0, 0}, 8, {3, 2, 2, 1}, 8, 0, {4, 0, 0, 0}, 0},
	/* drill: 70 here, 140 felt; sliding bass (the bass's glide all the way), hats in triplet
	 * bursts, a snare on the 3, dark strings and low bells */
	{"Drill Night", {GV_KIT, GV_BASS, GV_STRINGS, GV_BELLS},
	 {{60, 60, 40, 50, 0, 0, 50, 45, 83}, {40, 25, 80, 50, 0, 5, 50, 85, 61},
	  {30, 35, 70, 50, 10, 45, 55, 30, 36}, {30, 40, 55, 25, 25, 50, 40, 40, 31}},
	 {50, 30, 45, 50, 1, 5, 10, 30}, {GR_CHAMBER, GS_OCTAVE, 4}, {1, 1, 0, 0}, 8, {3, 2, 2, 2}, 8, 0, {8, 0, 0, 0}, 0},
	/* jungle: 85 here, 170 felt; a chopped break, a sub an octave down, pads */
	{"Jungle Pressure", {GV_KIT, GV_BASS, GV_PAD, GV_GLOW},
	 {{70, 60, 40, 50, 0, 0, 50, 40, 74}, {35, 25, 85, 25, 0, 10, 50, 30, 54},
	  {40, 35, 75, 50, 15, 65, 50, 40, 31}, {35, 40, 60, 50, 30, 55, 35, 40, 28}},
	 {65, 40, 50, 50, 9, 5, 20, 45}, {GR_HALL, GS_OCTAVE, 5}, {2, 1, 1, 0}, 8, {4, 2, 2, 2}, 8, 0, {12, 0, 0, 0}, 0},
	/* downtempo: 85 in sixteenths, swung; a lazy kick, the snare on 2 and 4, an EP and Glow */
	{"Slow Smoke", {GV_KIT, GV_EP, GV_BASS, GV_GLOW},
	 {{50, 40, 40, 50, 0, 0, 50, 25, 89}, {40, 40, 55, 50, 25, 40, 40, 40, 51},
	  {35, 30, 80, 50, 0, 10, 50, 35, 56}, {30, 35, 70, 50, 30, 55, 60, 40, 34}},
	 {65, 35, 45, 50, 2, 1, 15, 35}, {GR_BLOOM, GS_OCTAVE, 3}, {1, 1, 0, 1}, 8, {3, 2, 2, 2}, 8, 0, {16, 0, 0, 0}, 0},
	/* house at 120: four on the floor, claps on 2 and 4, open hats on the off-beats, string stabs */
	R_WAREHOUSE,
	/* thrash at 95 (190 felt): the skank beat, double kicks into the turnaround, the kit's
	 * crunch, saws for the guitars */
	{"Thrash Hall", {GV_KIT, GV_SUPER, GV_BASS, GV_DRONE},
	 {{75, 70, 30, 50, 0, 0, 50, 70, 70}, {55, 60, 40, 50, 0, 20, 45, 70, 40},
	  {60, 40, 40, 25, 0, 5, 50, 30, 47}, {30, 40, 90, 50, 0, 30, 55, 30, 26}},
	 {75, 25, 35, 50, 4, 2, 10, 50}, {GR_CHAMBER, GS_OCTAVE, 1}, {1, 1, 0, 0}, 8, {4, 3, 2, 2}, 8, 0, {24, 0, 0, 0}, 0},
	/* reggaeton at 95: the dembow, a sub, plucks, a pad */
	{"Dembow", {GV_KIT, GV_BASS, GV_PIZZ, GV_PAD},
	 {{60, 55, 35, 50, 0, 0, 50, 20, 76}, {45, 30, 60, 25, 0, 5, 50, 30, 57},
	  {50, 55, 35, 50, 20, 35, 40, 45, 38}, {35, 40, 70, 50, 10, 55, 60, 35, 28}},
	 {75, 30, 40, 50, 2, 5, 15, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {1, 1, 0, 0}, 8, {3, 2, 2, 2}, 8, 0, {28, 0, 0, 0}, 0},
	/* cumbia at 95: the kick on 1 and 3, a scraped tissue for the guiro, a walking bass,
	 * the muted brass as an accordion, plucks */
	{"Cumbia Lamp", {GV_KIT, GV_FUNK, GV_RIBBON, GV_PIZZ},
	 {{55, 55, 30, 50, 0, 0, 50, 35, 86}, {45, 35, 40, 50, 0, 10, 50, 15, 65},
	  {45, 55, 40, 50, 20, 35, 40, 40, 46}, {45, 50, 35, 50, 20, 30, 60, 40, 42}},
	 {75, 30, 40, 50, 7, 4, 15, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {1, 0, 1, 0}, 8, {3, 2, 3, 2}, 8, 0, {32, 0, 0, 0}, 0},
	/* jazz at 70 (140 felt): a ride swung in triplets, ghosted comping on the snare, feathered
	 * kicks; an EP comping, a bass, a swell */
	{"Brush Club", {GV_KIT, GV_EP, GV_BASS, GV_SWELL},
	 {{50, 35, 40, 50, 0, 0, 50, 10, 100}, {45, 45, 50, 50, 20, 40, 40, 40, 70},
	  {50, 30, 55, 50, 0, 10, 50, 50, 77}, {25, 35, 70, 50, 15, 50, 60, 35, 35}},
	 {50, 30, 40, 50, 10, 1, 20, 40}, {GR_CHAMBER, GS_OCTAVE, 3}, {1, 1, 0, 0}, 8, {3, 2, 2, 2}, 8, 0, {36, 0, 0, 0}, 0},
	/* IDM at 90: ratchets, skipped slots, the whole kit, and its macro at full (so now and then it
	 * rotates: the kick's hits on the snare, the snare's on the hat...) */
	{"Glitch Garden", {GV_KIT, GV_SEQ, GV_BELLS, GV_PAD},
	 {{65, 60, 35, 50, 0, 0, 50, 75, 76}, {50, 50, 40, 50, 30, 35, 40, 50, 39},
	  {35, 45, 55, 50, 40, 55, 60, 35, 33}, {35, 40, 70, 50, 10, 60, 50, 35, 29}},
	 {70, 35, 45, 50, 1, 3, 20, 45}, {GR_HALL, GS_OCTAVE, 4}, {4, 1, 1, 0}, 8, {4, 3, 2, 2}, 8, 0, {40, 0, 0, 0}, 0},
	/* ---- the Kit, tuned by ear on the tuning page (tune/tunings.py): each piece the one it was
	 * tuned on, with the Kit channel as it was set there ---- */
	/* "Cumbia Bell": Cumbia Lamp at kit tuning 1 (heard at 24 kHz, with drive on the drums) */
	{"Cumbia Bell", {GV_KIT, GV_FUNK, GV_RIBBON, GV_PIZZ},
	 {{55, 55, 30, 50, 0, 0, 50, 35, 84}, {45, 35, 40, 50, 0, 10, 50, 15, 63},
	  {45, 55, 40, 50, 20, 35, 40, 40, 46}, {45, 50, 35, 50, 20, 30, 60, 40, 40}},
	 {75, 30, 40, 50, 7, 4, 15, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {0, 0, 1, 0}, 8, {3, 2, 3, 2}, 8, 0, {32, 0, 0, 0}, 1},
	/* "Brush Boom": Brush Club at kit tuning 2 (heard at 16 kHz, with drive on the drums) */
	{"Brush Boom", {GV_KIT, GV_EP, GV_BASS, GV_SWELL},
	 {{84, 0, 0, 50, 0, 0, 50, 10, 44}, {45, 45, 50, 50, 20, 40, 40, 40, 30},
	  {50, 30, 55, 50, 0, 10, 50, 50, 33}, {25, 35, 70, 50, 15, 50, 60, 35, 15}},
	 {50, 30, 40, 50, 10, 1, 20, 40}, {GR_CHAMBER, GS_OCTAVE, 3}, {4, 1, 0, 0}, 8, {3, 2, 2, 2}, 8, 0, {36, 0, 0, 0}, 2},
	/* "Brush Comb": Brush Club at kit tuning 3 (heard at 16 kHz, with fuzz on the drums) */
	{"Brush Comb", {GV_KIT, GV_EP, GV_BASS, GV_SWELL},
	 {{83, 100, 83, 25, 0, 0, 50, 100, 93}, {45, 45, 50, 50, 20, 40, 40, 40, 63},
	  {50, 30, 55, 50, 0, 10, 50, 50, 70}, {25, 35, 70, 50, 15, 50, 60, 35, 32}},
	 {50, 30, 40, 50, 10, 1, 20, 40}, {GR_CHAMBER, GS_OCTAVE, 3}, {0, 1, 0, 0}, 8, {3, 2, 2, 2}, 8, 0, {36, 0, 0, 0}, 3},
	/* "Brush Comb Wet": Brush Club at kit tuning 4 (heard at 16 kHz, with fuzz on the drums) */
	{"Brush Comb Wet", {GV_KIT, GV_EP, GV_BASS, GV_SWELL},
	 {{83, 100, 83, 25, 0, 0, 50, 100, 91}, {45, 45, 50, 50, 20, 40, 40, 40, 62},
	  {50, 30, 55, 50, 0, 10, 50, 50, 68}, {25, 35, 70, 50, 15, 50, 60, 35, 31}},
	 {50, 30, 40, 50, 10, 1, 20, 40}, {GR_CHAMBER, GS_OCTAVE, 3}, {0, 1, 0, 0}, 8, {3, 2, 2, 2}, 8, 0, {36, 0, 0, 0}, 4},
	/* "Drill Shimmer": Drill Night at kit tuning 5 (heard at 16 kHz) */
	{"Drill Shimmer", {GV_KIT, GV_BASS, GV_STRINGS, GV_BELLS},
	 {{60, 60, 40, 50, 0, 0, 50, 45, 96}, {40, 25, 80, 50, 0, 5, 50, 85, 72},
	  {30, 35, 70, 50, 10, 45, 55, 30, 42}, {30, 40, 55, 25, 25, 50, 40, 40, 36}},
	 {50, 30, 45, 50, 1, 5, 10, 30}, {GR_CHAMBER, GS_OCTAVE, 4}, {1, 1, 0, 0}, 8, {3, 2, 2, 2}, 8, 0, {8, 0, 0, 0}, 5},
	/* ---- the Lich suite: the Kit through TINY's models (an NES triangle kick, a Karplus-Strong drum,
	 * the NES noise register, 1-bit pulses, a PhISEM shaker, a rungler), each piece on its tuning ---- */
	/* chip: a triangle kick, 7-bit noise hats, a 1-bit clank, IDM; the macro at full */
	{"Chip Vespers", {GV_KIT, GV_SEQ, GV_BELLS, GV_DRONE},
	 {{65, 60, 40, 50, 0, 0, 50, 70, 76}, {55, 55, 35, 50, 30, 35, 40, 55, 43},
	  {35, 45, 60, 75, 40, 60, 60, 30, 38}, {30, 30, 90, 50, 0, 40, 50, 30, 29}},
	 {70, 40, 50, 50, 4, 2, 25, 45}, {GR_BLOOM, GS_OCTAVE, 4}, {4, 1, 1, 0}, 8, {4, 3, 2, 2}, 8, 0, {40, 0, 0, 0}, 7},
	/* a Karplus-Strong drum (toms and snare from one string) and a shaker, a harpsichord, strings */
	R_STRING_DRUM_MASS,
	/* the rungler in the Nord's place, long 15-bit hats swelling, a comb; downtempo, Lydian */
	{"Rungler Rain", {GV_KIT, GV_GLOW, GV_PAD, GV_SHIMMER},
	 {{45, 50, 50, 50, 0, 0, 50, 60, 86}, {35, 40, 60, 50, 30, 55, 35, 40, 38},
	  {45, 30, 80, 50, 15, 70, 60, 30, 43}, {25, 40, 70, 50, 20, 60, 55, 40, 32}},
	 {45, 45, 65, 50, 7, 3, 25, 40}, {GR_SHIMMER, GS_OCTAVE, 7}, {3, 1, 1, 0}, 8, {4, 2, 2, 2}, 8, 0, {16, 0, 0, 0}, 9},
	/* the shaker up front, a rough Karplus-Strong snare, soggy; cumbia */
	{"Bead Machine", {GV_KIT, GV_FUNK, GV_MARIMBA, GV_PAD},
	 {{60, 55, 40, 50, 0, 0, 50, 45, 92}, {50, 40, 40, 50, 0, 10, 50, 30, 64},
	  {45, 50, 50, 50, 25, 40, 40, 45, 52}, {35, 40, 70, 50, 10, 55, 60, 35, 35}},
	 {75, 30, 40, 50, 7, 4, 15, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {2, 1, 1, 0}, 8, {3, 2, 3, 2}, 8, 0, {32, 0, 0, 0}, 10},
	/* every Lich model at once, soggy and driven, a slow drill */
	{"1-bit Funeral", {GV_KIT, GV_BASS, GV_GONG, GV_DRONE},
	 {{55, 40, 50, 50, 0, 0, 50, 55, 73}, {40, 25, 80, 25, 0, 5, 50, 60, 55},
	  {25, 40, 70, 50, 20, 60, 40, 40, 32}, {25, 25, 90, 50, 0, 45, 50, 30, 27}},
	 {40, 30, 55, 50, 9, 5, 10, 30}, {GR_HALL, GS_OCTAVE, 6}, {2, 0, 1, 0}, 8, {3, 2, 2, 2}, 8, 0, {8, 0, 0, 0}, 11},
	/* 7-bit hats, the rungler, everything in threes, a shifting comb; the macro at full */
	{"Rule of Three", {GV_KIT, GV_ARP, GV_PIZZ, GV_TAILS},
	 {{70, 55, 40, 50, 0, 0, 50, 65, 100}, {50, 55, 40, 50, 30, 35, 40, 55, 61},
	  {50, 50, 35, 50, 20, 30, 60, 45, 61}, {25, 40, 70, 50, 20, 60, 55, 40, 46}},
	 {80, 40, 45, 50, 1, 7, 20, 45}, {GR_CHAMBER, GS_OCTAVE, 4}, {4, 1, 0, 1}, 8, {4, 3, 2, 2}, 8, 0, {0, 0, 0, 0}, 12},
	/* ---- lab pieces: a plain bed with one voice in front, to compare its methods ---- */
	{"Lab Strings", {GV_STRINGS, GV_BASS, GV_PULSE, GV_EP},
	 {{50, 45, 50, 50, 15, 60, 50, 50, 70}, {60, 30, 60, 50, 0, 15, 50, 30, 55},
	  {45, 40, 40, 50, 0, 20, 50, 20, 40}, {30, 30, 60, 50, 30, 50, 60, 30, 35}},
	 {64, 30, 60, 50, 2, 1, 20, 40}, {GR_HALL, GS_OCTAVE, 7}, {0, 0, 0, 0}, 0, {2, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	{"Lab Glow", {GV_GLOW, GV_GLOW, GV_PAD, GV_BASS},
	 {{55, 50, 55, 75, 35, 65, 40, 60, 100}, {35, 50, 55, 100, 40, 65, 60, 60, 80},
	  {40, 30, 80, 50, 10, 70, 50, 40, 24}, {40, 25, 70, 50, 0, 15, 50, 30, 32}},
	 {50, 40, 70, 50, 5, 0, 20, 40}, {GR_CHAMBER, GS_OCTAVE, 1}, {2, 2, 0, 0}, 8, {3, 3, 0, 0}, 8, 0, {0, 0, 0, 0}, 0},
	{"Lab Ribbon", {GV_RIBBON, GV_PAD, GV_BASS, GV_PULSE},
	 {{55, 45, 55, 50, 25, 55, 50, 25, 95}, {40, 30, 80, 50, 10, 70, 50, 40, 32},
	  {50, 25, 60, 50, 0, 15, 50, 30, 42}, {40, 35, 35, 50, 0, 15, 50, 15, 30}},
	 {56, 30, 65, 50, 9, 5, 20, 35}, {GR_HALL, GS_OCTAVE, 7}, {1, 0, 0, 0}, 8, {3, 0, 0, 0}, 8, 0, {0, 0, 0, 0}, 0},
	{"Lab Harp", {GV_HARP, GV_PAD, GV_BASS, GV_DRONE},
	 {{60, 45, 65, 50, 25, 70, 45, 60, 90}, {35, 30, 80, 50, 10, 70, 55, 40, 32},
	  {30, 20, 70, 50, 0, 20, 50, 30, 40}, {20, 25, 60, 50, 0, 50, 50, 0, 20}},
	 {44, 30, 75, 50, 7, 0, 25, 40}, {GR_HALL, GS_OCTAVE, 0}, {0, 0, 0, 0}, 0, {2, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	{"Lab Kit", {GV_KIT, GV_PAD, GV_BASS, GV_EP},
	 {{60, 50, 50, 50, 0, 0, 50, 50, 88}, {40, 30, 70, 50, 10, 60, 50, 30, 34},
	  {40, 30, 70, 50, 0, 15, 50, 30, 53}, {30, 40, 60, 50, 20, 45, 60, 30, 34}},
	 {70, 30, 50, 50, 0, 5, 15, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {0, 0, 0, 0}, 0, {4, 0, 0, 0}, 0, 0, {0, 0, 0, 0}, 0},
	/* ---- the Kit with the other voices: the restrained kit (its colour an octave down, moving now and
	 * then; interval hits; throws into the echo and, at bar 2's end, the reverb; the chorus first) ---- */
	/* downtempo: harp figures and a sine-and-triangle glow over a round bass; D Dorian, 80 */
	{"Glass Canvas", {GV_KIT, GV_HARP, GV_GLOW, GV_BASS},
	 {{55, 45, 40, 50, 0, 0, 50, 30, 90}, {35, 50, 60, 50, 30, 55, 35, 40, 51},
	  {30, 35, 75, 50, 10, 60, 65, 30, 40}, {35, 30, 80, 50, 0, 10, 50, 30, 61}},
	 {60, 40, 50, 50, 2, 1, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {2, 1, 0, 0}, 8, {3, 2, 1, 0}, 8, 0, {16, 0, 0, 0}, 0},
	/* euclidean: a kalimba, the glow and a drone, slow and wide; A Aeolian, 72, a bloom */
	{"Tuned Rain", {GV_KIT, GV_KALIMBA, GV_GLOW, GV_DRONE},
	 {{45, 40, 45, 50, 0, 0, 50, 40, 100}, {40, 45, 55, 50, 35, 60, 40, 35, 80},
	  {30, 30, 80, 50, 10, 65, 60, 30, 59}, {20, 25, 90, 25, 0, 40, 50, 20, 63}},
	 {52, 45, 60, 45, 9, 5, 25, 40}, {GR_BLOOM, GS_OCTAVE, 4}, {2, 1, 1, 0}, 12, {3, 2, 2, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* two-step: the supersaw low, a bass, the shimmer voice above; F minor, 120 */
	{"Night Chorus", {GV_KIT, GV_SUPER, GV_BASS, GV_SHIMMER},
	 {{65, 50, 35, 50, 0, 0, 50, 40, 86}, {35, 35, 70, 50, 15, 45, 50, 30, 36},
	  {45, 30, 70, 50, 0, 10, 50, 40, 58}, {25, 45, 80, 75, 25, 70, 50, 30, 30}},
	 {100, 35, 50, 50, 5, 5, 25, 40}, {GR_HALL, GS_FIFTH, 3}, {3, 1, 1, 0}, 8, {4, 2, 2, 1}, 8, 0, {4, 0, 0, 0}, 0},
	/* drill: harpsichord and pizzicato over a sliding bass; C# Phrygian, 70 */
	R_HARPSI_DRILL,
	/* house: marimba and an EP, four on the floor; G Mixolydian, 118 */
	{"Marimba House", {GV_KIT, GV_MARIMBA, GV_EP, GV_BASS},
	 {{65, 45, 35, 50, 0, 0, 50, 35, 78}, {45, 50, 45, 50, 30, 40, 40, 40, 39},
	  {35, 40, 60, 50, 20, 45, 60, 35, 37}, {45, 30, 65, 50, 0, 10, 50, 35, 54}},
	 {98, 40, 45, 50, 7, 4, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {2, 1, 0, 0}, 8, {3, 2, 2, 1}, 8, 0, {20, 0, 0, 0}, 0},
	/* jungle at half: a flute and the ribbon over a drone; E Dorian, 87 */
	{"Flute Jungle", {GV_KIT, GV_FLUTE, GV_RIBBON, GV_DRONE},
	 {{70, 50, 35, 50, 0, 0, 50, 45, 89}, {30, 45, 70, 50, 30, 55, 40, 35, 42},
	  {30, 40, 70, 50, 20, 55, 60, 35, 36}, {20, 25, 90, 25, 0, 40, 50, 20, 40}},
	 {67, 40, 55, 50, 4, 1, 25, 40}, {GR_HALL, GS_OCTAVE, 4}, {3, 1, 1, 0}, 8, {4, 2, 2, 1}, 8, 0, {12, 0, 0, 0}, 0},
	/* cumbia: the funk keys and a piano, a walking bass; A minor, 95 */
	{"Funk Cumbia", {GV_KIT, GV_FUNK, GV_PIANO, GV_BASS},
	 {{60, 50, 40, 50, 0, 0, 50, 40, 87}, {45, 45, 40, 50, 15, 30, 40, 40, 41},
	  {30, 40, 60, 50, 20, 50, 60, 30, 37}, {45, 30, 60, 50, 0, 10, 50, 40, 60}},
	 {75, 35, 40, 50, 9, 5, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 2}, {2, 1, 0, 0}, 8, {3, 2, 1, 1}, 8, 0, {32, 0, 0, 0}, 0},
	/* IDM: the analog sequence, a swell and the gong; B Aeolian, 100 */
	{"Seq Tears", {GV_KIT, GV_SEQ, GV_SWELL, GV_GONG},
	 {{70, 50, 35, 50, 0, 0, 50, 50, 84}, {45, 45, 45, 50, 25, 40, 40, 40, 38},
	  {25, 35, 85, 50, 10, 65, 60, 30, 34}, {15, 40, 80, 50, 20, 70, 50, 30, 30}},
	 {80, 40, 55, 50, 11, 5, 25, 40}, {GR_SHIMMER, GS_OCTAVE, 3}, {3, 1, 1, 1}, 8, {4, 2, 2, 2}, 8, 0, {40, 0, 0, 0}, 0},
	/* ---- the second set: the kit as it now stands (the colour moving and tuned, the wide chorus,
	 * the fills), each with a groove and voices it hasn't met yet ---- */
	/* jazz: a ride swung in triplets under a piano and the glow, a walking bass; Bb Dorian, 70 */
	{"Velvet Brushes", {GV_KIT, GV_PIANO, GV_GLOW, GV_BASS},
	 {{50, 45, 45, 50, 0, 0, 50, 35, 100}, {40, 45, 50, 50, 20, 45, 40, 40, 57},
	  {25, 30, 85, 50, 10, 60, 60, 30, 43}, {45, 30, 60, 50, 0, 10, 50, 40, 77}},
	 {50, 35, 45, 50, 10, 1, 25, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {2, 1, 0, 1}, 8, {3, 2, 1, 2}, 8, 0, {36, 0, 0, 0}, 0},
	/* reggaeton's dembow: a kalimba, the supersaw low, a bass; E Aeolian, 95 */
	{"Dembow Glass", {GV_KIT, GV_KALIMBA, GV_SUPER, GV_BASS},
	 {{65, 50, 35, 50, 0, 0, 50, 40, 82}, {45, 50, 45, 50, 30, 40, 40, 40, 41},
	  {30, 30, 75, 25, 10, 45, 60, 30, 29}, {45, 30, 65, 50, 0, 10, 50, 40, 56}},
	 {75, 40, 45, 50, 4, 5, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 2}, {3, 1, 0, 0}, 8, {4, 2, 1, 1}, 8, 0, {28, 0, 0, 0}, 0},
	/* two-step at full tilt: a pad and the bells over a bass; C Dorian, 120 */
	{"Tide Steps", {GV_KIT, GV_PAD, GV_BELLS, GV_BASS},
	 {{65, 50, 35, 50, 0, 0, 50, 40, 88}, {35, 35, 75, 50, 10, 60, 50, 30, 35},
	  {35, 45, 55, 50, 30, 55, 40, 35, 40}, {45, 30, 65, 50, 0, 10, 50, 40, 60}},
	 {100, 40, 55, 50, 0, 1, 25, 40}, {GR_HALL, GS_OCTAVE, 3}, {3, 1, 1, 0}, 8, {4, 2, 2, 1}, 8, 0, {4, 0, 0, 0}, 0},
	/* downtempo: a flute and the harp over a drone; G Dorian, 82, a bloom */
	{"Paper Lanterns", {GV_KIT, GV_FLUTE, GV_HARP, GV_DRONE},
	 {{55, 45, 40, 50, 0, 0, 50, 35, 99}, {30, 45, 70, 50, 30, 55, 40, 35, 47},
	  {35, 50, 60, 50, 30, 55, 60, 40, 47}, {20, 25, 90, 25, 0, 40, 50, 20, 43}},
	 {62, 45, 60, 50, 7, 1, 25, 40}, {GR_BLOOM, GS_OCTAVE, 4}, {2, 1, 1, 0}, 12, {3, 2, 2, 1}, 12, 0, {16, 0, 0, 0}, 0},
	/* euclidean, slow: the gong, a swell and the shimmer voice; D Phrygian, 76 */
	{"Iron Choir", {GV_KIT, GV_GONG, GV_SWELL, GV_SHIMMER},
	 {{50, 40, 45, 50, 0, 0, 50, 45, 100}, {20, 40, 80, 50, 20, 65, 40, 30, 51},
	  {25, 35, 85, 50, 10, 65, 60, 30, 54}, {20, 45, 80, 75, 25, 70, 50, 30, 45}},
	 {56, 45, 65, 45, 2, 2, 25, 45}, {GR_SHIMMER, GS_FIFTH, 4}, {3, 1, 1, 1}, 12, {4, 2, 2, 2}, 12, 0, {0, 0, 0, 0}, 0},
	/* cumbia: marimba and the arp over a bass; F Mixolydian, 100 */
	{"Night Market", {GV_KIT, GV_MARIMBA, GV_ARP, GV_BASS},
	 {{60, 50, 40, 50, 0, 0, 50, 40, 87}, {45, 50, 45, 50, 25, 40, 40, 40, 41},
	  {40, 45, 50, 50, 20, 45, 60, 40, 33}, {45, 30, 60, 50, 0, 10, 50, 40, 60}},
	 {80, 40, 45, 50, 5, 4, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {32, 0, 0, 0}, 0},
	/* ---- audition: twelve more scales, each with a preset in its own world (pieces 106 to 117 carry
	 * XSCALE 1 to 12, in this order: gl_piece) ---- */
	/* harmonic minor: noir, a raised seventh's pull; downtempo, EP and pad; D, 82 */
	{"Noir Steps", {GV_KIT, GV_EP, GV_BASS, GV_PAD},
	 {{55, 45, 40, 50, 0, 0, 50, 40, 98}, {40, 45, 50, 50, 25, 45, 40, 40, 46},
	  {30, 35, 75, 50, 15, 55, 60, 35, 39}, {35, 30, 75, 50, 5, 30, 50, 35, 58}},
	 {62, 40, 50, 50, 2, 5, 25, 40}, {GR_CHAMBER, GS_OCTAVE, 3}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {16, 0, 0, 0}, 0},
	/* melodic minor: jazz's bittersweet minor; brushes swung, piano and glow; G, 70 */
	{"Bittersweet", {GV_KIT, GV_PIANO, GV_GLOW, GV_BASS},
	 {{55, 45, 40, 50, 0, 0, 50, 40, 100}, {40, 45, 50, 50, 25, 45, 40, 40, 62},
	  {30, 35, 75, 50, 15, 55, 60, 35, 52}, {35, 30, 75, 50, 5, 30, 50, 35, 77}},
	 {50, 40, 50, 50, 7, 5, 25, 40}, {GR_CHAMBER, GS_OCTAVE, 3}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {36, 0, 0, 0}, 0},
	/* Phrygian dominant: flamenco, the Levant, desert heat; dembow, harp and flute over a drone; E, 90 */
	{"Desert Glass", {GV_KIT, GV_HARP, GV_FLUTE, GV_DRONE},
	 {{55, 45, 40, 50, 0, 0, 50, 40, 84}, {40, 45, 50, 50, 25, 45, 40, 40, 40},
	  {30, 35, 75, 50, 15, 55, 60, 35, 34}, {35, 30, 75, 50, 5, 30, 50, 35, 50}},
	 {70, 40, 50, 50, 4, 5, 25, 40}, {GR_HALL, GS_FIFTH, 4}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {28, 0, 0, 0}, 0},
	/* double harmonic: Byzantine and Hindustani (Bhairav), ornate and grave; euclidean, gong, swell, shimmer; D, 74 */
	{"Byzantine", {GV_KIT, GV_GONG, GV_SWELL, GV_SHIMMER},
	 {{55, 45, 40, 50, 0, 0, 50, 40, 100}, {40, 45, 50, 50, 25, 45, 40, 40, 72},
	  {30, 35, 75, 50, 15, 55, 60, 35, 60}, {35, 30, 75, 50, 5, 30, 50, 35, 89}},
	 {54, 40, 50, 50, 2, 5, 25, 40}, {GR_SHIMMER, GS_FIFTH, 4}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {0, 0, 0, 0}, 0},
	/* Hungarian minor: gypsy, dark romance, two augmented seconds; jungle at half, harpsichord and pizzicato; A, 87 */
	{"Gypsy Clock", {GV_KIT, GV_HARPSI, GV_PIZZ, GV_BASS},
	 {{55, 45, 40, 50, 0, 0, 50, 40, 84}, {40, 45, 50, 50, 25, 45, 40, 40, 40},
	  {30, 35, 75, 50, 15, 55, 60, 35, 34}, {35, 30, 75, 50, 5, 30, 50, 35, 50}},
	 {67, 40, 50, 50, 9, 5, 25, 40}, {GR_CHAMBER, GS_OCTAVE, 2}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {12, 0, 0, 0}, 0},
	/* Lydian dominant: sci-fi wonder, fusion brightness (the raised fourth, the flat seventh); house, sequence and supersaw; C, 118 */
	{"Bright Engine", {GV_KIT, GV_SEQ, GV_SUPER, GV_BASS},
	 {{55, 45, 40, 50, 0, 0, 50, 40, 84}, {40, 45, 50, 50, 25, 45, 40, 40, 40},
	  {30, 35, 75, 50, 15, 55, 60, 35, 34}, {35, 30, 75, 50, 5, 30, 50, 35, 50}},
	 {98, 40, 50, 50, 0, 5, 25, 40}, {GR_HALL, GS_OCTAVE, 3}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {20, 0, 0, 0}, 0},
	/* Hirajoshi: Japanese koto tuning, still and melancholy; euclidean, kalimba and glow; A, 68 */
	{"Paper Garden", {GV_KIT, GV_KALIMBA, GV_GLOW, GV_DRONE},
	 {{55, 45, 40, 50, 0, 0, 50, 40, 100}, {40, 45, 50, 50, 25, 45, 40, 40, 55},
	  {30, 35, 75, 50, 15, 55, 60, 35, 47}, {35, 30, 75, 50, 5, 30, 50, 35, 68}},
	 {48, 40, 50, 50, 9, 5, 25, 40}, {GR_BLOOM, GS_OCTAVE, 4}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {0, 0, 0, 0}, 0},
	/* In-sen: shakuhachi and temple bells, sparse, dark; downtempo, gong and flute; E, 64 */
	{"Temple Rain", {GV_KIT, GV_GONG, GV_FLUTE, GV_DRONE},
	 {{55, 45, 40, 50, 0, 0, 50, 40, 99}, {40, 45, 50, 50, 25, 45, 40, 40, 47},
	  {30, 35, 75, 50, 15, 55, 60, 35, 40}, {35, 30, 75, 50, 5, 30, 50, 35, 59}},
	 {44, 40, 50, 50, 4, 5, 25, 40}, {GR_HALL, GS_FIFTH, 5}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {16, 0, 0, 0}, 0},
	/* whole tone: dreams, Debussy, no home note; euclidean, bells, pad, shimmer; C, 78 */
	{"Floating", {GV_KIT, GV_BELLS, GV_PAD, GV_SHIMMER},
	 {{55, 45, 40, 50, 0, 0, 50, 40, 100}, {40, 45, 50, 50, 25, 45, 40, 40, 71},
	  {30, 35, 75, 50, 15, 55, 60, 35, 60}, {35, 30, 75, 50, 5, 30, 50, 35, 89}},
	 {58, 40, 50, 50, 0, 5, 25, 40}, {GR_SHIMMER, GS_OCTAVE, 4}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {0, 0, 0, 0}, 0},
	/* blues (hexatonic, with the blue note): lofi, smoky; jazz swing, funk keys and EP; A, 75 */
	{"Smoke Blues", {GV_KIT, GV_FUNK, GV_EP, GV_BASS},
	 {{55, 45, 40, 50, 0, 0, 50, 40, 100}, {40, 45, 50, 50, 25, 45, 40, 40, 54},
	  {30, 35, 75, 50, 15, 55, 60, 35, 46}, {35, 30, 75, 50, 5, 30, 50, 35, 68}},
	 {55, 40, 50, 50, 9, 5, 25, 40}, {GR_CHAMBER, GS_OCTAVE, 2}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {36, 0, 0, 0}, 0},
	/* octatonic (half-whole): suspense, Messiaen, film tension; IDM, sequence and pizzicato; C#, 100 */
	{"Clockwork Dread", {GV_KIT, GV_SEQ, GV_PIZZ, GV_BASS},
	 {{55, 45, 40, 50, 0, 0, 50, 40, 89}, {40, 45, 50, 50, 25, 45, 40, 40, 42},
	  {30, 35, 75, 50, 15, 55, 60, 35, 36}, {35, 30, 75, 50, 5, 30, 50, 35, 53}},
	 {80, 40, 50, 50, 1, 5, 25, 40}, {GR_CHAMBER, GS_OCTAVE, 3}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {40, 0, 0, 0}, 0},
	/* pelog (selisir, approximated): Balinese gamelan, shimmering metal; euclidean, marimba, bells, gong; C, 84 */
	{"Gamelan Night", {GV_KIT, GV_MARIMBA, GV_BELLS, GV_GONG},
	 {{55, 45, 40, 50, 0, 0, 50, 40, 100}, {40, 45, 50, 50, 25, 45, 40, 40, 68},
	  {30, 35, 75, 50, 15, 55, 60, 35, 58}, {35, 30, 75, 50, 5, 30, 50, 35, 86}},
	 {64, 40, 50, 50, 0, 5, 25, 40}, {GR_HALL, GS_OCTAVE, 4}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {0, 0, 0, 0}, 0},
	/* ---- audition: the nine light voices (glag_new.h), fourteen pieces built on them (118 on) ---- */
	/* a choir and a music box over the organ's flute stop, the tape's grains drifting above; Lydian, 56 */
	{"Paper Cathedral", {GV_CHOIR, GV_MBOX, GV_ORGAN, GV_GRAINS},
	 {{55, 45, 70, 50, 30, 80, 35, 30, 72}, {35, 55, 55, 75, 55, 65, 65, 40, 60},
	  {60, 40, 60, 50, 20, 60, 50, 15, 55}, {55, 50, 55, 50, 0, 85, 50, 60, 65}},
	 {36, 50, 78, 50, 2, 3, 35, 55}, {GR_BLOOM, GS_OCTAVE, 3}, {1, 0, 0, 2}, 12, {2, 2, 1, 3}, 12, 0, {0, 0, 0, 0}, 0},
	/* a market at night: the Lite Kit's clave groove, log drums, a koto, a bass; Dorian, 96 */
	{"Lantern Market", {GV_LITEKIT, GV_PERC, GV_KOTO, GV_BASS},
	 {{65, 55, 40, 50, 15, 25, 50, 50, 78}, {45, 50, 50, 50, 30, 45, 35, 33, 64},
	  {40, 60, 55, 50, 40, 55, 65, 25, 62}, {45, 30, 60, 50, 0, 10, 50, 30, 64}},
	 {76, 40, 55, 50, 9, 1, 30, 45}, {GR_CHAMBER, GS_OCTAVE, 6}, {2, 1, 1, 0}, 8, {3, 2, 2, 1}, 8, 0, {0, 0, 0, 0}, 0},
	/* a chip arpeggio and a music box over four on the floor; Ionian, 112 */
	{"Chip Garden", {GV_CHIP, GV_LITEKIT, GV_BASS, GV_MBOX},
	 {{55, 50, 30, 50, 40, 35, 40, 85, 63}, {60, 55, 35, 50, 0, 15, 50, 0, 79},
	  {45, 35, 45, 50, 0, 10, 50, 25, 67}, {35, 60, 60, 75, 45, 50, 60, 40, 58}},
	 {92, 45, 50, 50, 2, 0, 30, 45}, {GR_CHAMBER, GS_OCTAVE, 5}, {1, 1, 0, 1}, 8, {3, 2, 1, 2}, 8, 0, {0, 0, 0, 0}, 0},
	/* a breath and a koto in a wind's shimmer, the organ low, grains of all three; Aeolian, 60 */
	{"Wind Harp", {GV_BREATH, GV_KOTO, GV_ORGAN, GV_GRAINS},
	 {{40, 45, 70, 50, 45, 70, 35, 55, 96}, {40, 55, 65, 50, 50, 65, 65, 20, 88},
	  {50, 30, 70, 25, 10, 55, 50, 10, 74}, {50, 50, 60, 50, 0, 85, 50, 70, 87}},
	 {40, 55, 75, 50, 4, 5, 35, 55}, {GR_SHIMMER, GS_OCTAVE, 2}, {1, 1, 0, 2}, 12, {2, 2, 1, 3}, 12, 0, {0, 0, 0, 0}, 0},
	/* glass struck and rung, a music box, a choir and a breath; pentatonic major, 64 */
	{"Glass Rain", {GV_PERC, GV_MBOX, GV_CHOIR, GV_BREATH},
	 {{40, 55, 70, 75, 45, 70, 40, 100, 77}, {35, 60, 65, 75, 40, 60, 60, 50, 68},
	  {50, 45, 70, 50, 20, 75, 50, 45, 86}, {30, 50, 70, 75, 40, 70, 55, 80, 74}},
	 {44, 50, 75, 50, 7, 6, 35, 55}, {GR_BLOOM, GS_OCTAVE, 3}, {2, 1, 1, 1}, 12, {3, 2, 2, 2}, 12, 0, {0, 0, 0, 0}, 0},
	/* dub: the Lite Kit in half time, a bass, the organ skanking, a woodblock; Aeolian, 72 */
	{"Dub Kitchen", {GV_LITEKIT, GV_BASS, GV_ORGAN, GV_PERC},
	 {{60, 45, 55, 50, 35, 30, 50, 100, 80}, {50, 30, 60, 50, 0, 10, 50, 30, 71},
	  {55, 45, 40, 50, 45, 40, 40, 40, 50}, {40, 60, 30, 50, 60, 35, 65, 0, 57}},
	 {52, 65, 55, 50, 9, 5, 30, 45}, {GR_CHAMBER, GS_OCTAVE, 0}, {1, 0, 1, 1}, 8, {3, 1, 2, 2}, 8, 0, {0, 0, 0, 0}, 0},
	/* a sitar's buzz over a drone, a breath, tabla; Phrygian, 70 */
	{"Sitar Dusk", {GV_KOTO, GV_BREATH, GV_DRONE, GV_PERC},
	 {{45, 55, 70, 50, 40, 55, 40, 90, 93}, {30, 45, 70, 75, 35, 65, 60, 40, 74},
	  {30, 25, 90, 25, 0, 50, 50, 30, 74}, {50, 50, 45, 50, 15, 30, 55, 67, 90}},
	 {50, 45, 65, 50, 4, 2, 30, 50}, {GR_CHAMBER, GS_OCTAVE, 3}, {2, 1, 0, 1}, 12, {3, 2, 1, 2}, 12, 0, {0, 0, 0, 0}, 0},
	/* a choir over the Lite Kit's minimal groove, a glow, a bass; Aeolian, 100 */
	{"Choir Engine", {GV_CHOIR, GV_LITEKIT, GV_GLOW, GV_BASS},
	 {{60, 50, 55, 50, 20, 65, 50, 70, 72}, {55, 55, 40, 50, 15, 25, 50, 75, 75},
	  {40, 50, 50, 75, 50, 55, 40, 40, 54}, {45, 30, 55, 50, 0, 10, 50, 30, 65}},
	 {80, 45, 60, 50, 2, 5, 35, 50}, {GR_CHAMBER, GS_OCTAVE, 7}, {1, 1, 1, 0}, 8, {3, 3, 2, 1}, 8, 0, {0, 0, 0, 0}, 0},
	/* grains of a piano and a pad, read back from the tape a bar later; Ionian, 54 */
	{"Tape Ghosts", {GV_GRAINS, GV_PIANO, GV_PAD, GV_GRAINS},
	 {{55, 50, 55, 50, 0, 80, 30, 55, 78}, {35, 40, 60, 50, 70, 55, 50, 30, 75},
	  {75, 35, 60, 50, 50, 70, 50, 20, 64}, {40, 50, 70, 75, 0, 85, 70, 90, 69}},
	 {34, 70, 75, 50, 0, 0, 35, 55}, {GR_BLOOM, GS_OCTAVE, 3}, {0, 1, 1, 2}, 12, {2, 2, 2, 3}, 12, 0, {0, 0, 0, 0}, 0},
	/* a toy factory: music box, a chip at a quarter width, a woodblock, the breaks; Lydian, 104 */
	{"Toy Factory", {GV_MBOX, GV_CHIP, GV_PERC, GV_LITEKIT},
	 {{50, 60, 50, 75, 40, 45, 35, 40, 77}, {45, 55, 30, 50, 35, 30, 65, 37, 71},
	  {40, 60, 30, 50, 30, 30, 50, 0, 74}, {55, 55, 35, 50, 0, 15, 50, 25, 95}},
	 {84, 45, 50, 50, 5, 3, 30, 50}, {GR_CHAMBER, GS_OCTAVE, 5}, {1, 1, 1, 1}, 8, {2, 2, 2, 3}, 8, 0, {0, 0, 0, 0}, 0},
	/* the organ's full stops, a choir, bells, a drone: a field at dusk; Mixolydian, 66 */
	{"Organ Fields", {GV_ORGAN, GV_CHOIR, GV_BELLS, GV_DRONE},
	 {{55, 50, 70, 50, 25, 70, 40, 90, 58}, {45, 45, 70, 50, 20, 75, 60, 20, 62},
	  {35, 50, 60, 50, 45, 60, 50, 25, 55}, {30, 25, 90, 25, 0, 50, 50, 30, 49}},
	 {46, 45, 72, 50, 7, 4, 35, 55}, {GR_BLOOM, GS_OCTAVE, 3}, {1, 1, 1, 0}, 12, {2, 2, 2, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* soft machines: the Lite Kit quietly on the floor, a chip, the organ, a koto; Dorian, 118 */
	{"Soft Machines", {GV_LITEKIT, GV_CHIP, GV_ORGAN, GV_KOTO},
	 {{40, 45, 35, 50, 10, 20, 50, 0, 79}, {45, 50, 30, 50, 40, 30, 40, 60, 59},
	  {50, 40, 50, 50, 25, 45, 50, 55, 54}, {35, 55, 50, 50, 45, 50, 60, 35, 67}},
	 {98, 40, 55, 50, 2, 1, 35, 50}, {GR_CHAMBER, GS_OCTAVE, 7}, {1, 1, 0, 1}, 8, {2, 3, 1, 2}, 8, 0, {0, 0, 0, 0}, 0},
	/* two breaths, low and high, a music box, the grains; pentatonic minor, 50 */
	{"Breath Study", {GV_BREATH, GV_BREATH, GV_MBOX, GV_GRAINS},
	 {{40, 40, 80, 25, 35, 70, 35, 20, 97}, {30, 55, 75, 75, 40, 75, 65, 80, 83},
	  {30, 60, 65, 75, 50, 60, 50, 40, 76}, {50, 45, 65, 50, 0, 85, 50, 65, 93}},
	 {30, 55, 78, 50, 9, 7, 35, 55}, {GR_SHIMMER, GS_FIFTH, 3}, {1, 2, 0, 2}, 12, {2, 3, 1, 3}, 12, 0, {0, 0, 0, 0}, 0},
	/* log drums and tabla over the Lite Kit's clave, a kalimba; Dorian, 92 */
	{"Log Drum Ritual", {GV_PERC, GV_PERC, GV_LITEKIT, GV_KALIMBA},
	 {{55, 45, 55, 25, 15, 40, 35, 33, 84}, {45, 55, 50, 50, 20, 35, 65, 67, 75},
	  {50, 50, 40, 50, 10, 20, 50, 50, 87}, {40, 55, 55, 50, 45, 55, 50, 40, 73}},
	 {72, 40, 55, 50, 2, 1, 30, 50}, {GR_CHAMBER, GS_OCTAVE, 6}, {1, 1, 1, 1}, 8, {2, 2, 3, 2}, 8, 0, {0, 0, 0, 0}, 0},
	/* ---- the late rooms (132 to 143), on AMB-1's ways: slow, sparse, loops of unequal lengths, a
	 * held layer, the root's bass, long rooms. Side A, rooms; side B, noir: after the ways of Bohren
	 * & der Club of Gore, Ascenseur pour l'echafaud and Badalamenti (their pace, weight, rooms and
	 * instruments; none of their tunes) ---- */
	/* as Departures: a quiet breathing pad, a low cello's phrase on its own loop, vibes on the bells' loops, AMB-1's bass; Aeolian, 48 */
	{"Bowed Departures", {GV_PAD, GV_CELLO, GV_VIBES, GV_BASS},
	 {{70, 25, 30, 50, 18, 70, 50, 20, 50}, {45, 40, 70, 50, 20, 60, 40, 30, 72},
	  {35, 30, 60, 50, 35, 70, 60, 0, 70}, {35, 30, 85, 50, 6, 28, 50, 25, 42}},
	 {28, 35, 78, 48, 9, 5, 35, 45}, {GR_HALL, GS_OCTAVE, 3}, {0, 1, 0, 0}, 16, {2, 2, 2, 0}, 16, 0, {0, 0, 0, 0}, 0},
	/* a choir breathing, a music box on unequal loops, the reverb's tail coming back as grains, the bass; Lydian, 44 */
	{"Choir Tape", {GV_CHOIR, GV_MBOX, GV_HAZE, GV_BASS},
	 {{45, 45, 75, 50, 15, 75, 50, 30, 72}, {30, 35, 60, 25, 40, 65, 60, 50, 70},
	  {45, 50, 80, 50, 0, 25, 45, 50, 80}, {35, 30, 85, 50, 6, 28, 50, 25, 40}},
	 {24, 40, 82, 47, 7, 3, 30, 45}, {GR_BLOOM, GS_OCTAVE, 4}, {1, 0, 1, 0}, 16, {2, 2, 3, 1}, 16, 0, {0, 0, 0, 0}, 0},
	/* vibes with a slow motor, a cello an octave down, the tail's grains over a drone; Dorian, 40 */
	{"Glass Hours", {GV_VIBES, GV_CELLO, GV_HAZE, GV_DRONE},
	 {{40, 35, 70, 50, 30, 70, 40, 35, 72}, {35, 35, 75, 25, 15, 60, 60, 25, 70},
	  {50, 50, 85, 50, 0, 25, 50, 60, 78}, {30, 30, 50, 50, 0, 60, 50, 0, 48}},
	 {20, 35, 80, 46, 2, 1, 25, 45}, {GR_HALL, GS_OCTAVE, 3}, {1, 0, 1, 1}, 16, {2, 1, 3, 2}, 16, 0, {0, 0, 0, 0}, 0},
	/* a pad, a breath's phrase looping, an upright on the root, the tail's grains; pentatonic minor, 46 */
	{"Low Tide", {GV_PAD, GV_BREATH, GV_UPRIGHT, GV_HAZE},
	 {{70, 30, 30, 50, 20, 70, 50, 20, 52}, {35, 35, 65, 50, 40, 65, 65, 35, 70},
	  {35, 35, 70, 50, 5, 25, 50, 20, 70}, {45, 50, 80, 50, 0, 30, 35, 50, 76}},
	 {26, 45, 80, 47, 4, 7, 30, 45}, {GR_BLOOM, GS_OCTAVE, 4}, {0, 1, 0, 1}, 14, {2, 2, 1, 2}, 14, 0, {0, 0, 0, 0}, 0},
	/* the organ's flute stop low, a music box, the echo's grains, the bass; Ionian, 50 */
	{"Paper Organ", {GV_ORGAN, GV_MBOX, GV_GRAINS, GV_BASS},
	 {{40, 35, 70, 25, 10, 60, 50, 15, 56}, {35, 35, 60, 50, 45, 65, 40, 50, 70},
	  {45, 50, 60, 50, 0, 60, 60, 45, 70}, {35, 30, 85, 50, 6, 28, 50, 25, 40}},
	 {30, 45, 75, 48, 0, 0, 30, 45}, {GR_HALL, GS_OCTAVE, 3}, {0, 1, 1, 0}, 16, {1, 2, 2, 1}, 16, 0, {0, 0, 0, 0}, 0},
	/* the chip, dark and round, vibes, a pad, the bass; Lydian, 52 */
	{"Snow Chip", {GV_CHIP, GV_VIBES, GV_PAD, GV_BASS},
	 {{35, 30, 45, 50, 45, 65, 40, 40, 68}, {35, 30, 65, 50, 30, 70, 60, 0, 68},
	  {70, 30, 30, 50, 20, 70, 50, 20, 50}, {35, 30, 85, 50, 6, 28, 50, 25, 40}},
	 {32, 45, 78, 47, 5, 3, 30, 45}, {GR_BLOOM, GS_OCTAVE, 4}, {1, 0, 0, 0}, 14, {2, 2, 2, 1}, 14, 0, {0, 0, 0, 0}, 0},
	/* side B, noir (138 on): each with its own progression (glag_new2.h, PIECE_PROG) and its
	 * melodic voices in phrases; after the ways of Bohren, Ascenseur, Badalamenti, Vangelis, Chet
	 * Baker and Bowie and Eno (their harmony's outlines, pace, rooms and instruments; none of their tunes) */
	/* after Bohren: a breathy tenor in phrases over minor chords turning over like pages (i, the minor bVI, iv, the minor v), a warm Rhodes, the double bass, brushes circling; A, 42 */
	{"Rain Window", {GV_SAX, GV_RHODES, GV_UPRIGHT, GV_BRUSH},
	 {{45, 30, 75, 50, 25, 51, 42, 65, 71}, {40, 30, 70, 50, 20, 51, 58, 35, 62},
	  {30, 30, 85, 50, 0, 21, 50, 10, 72}, {35, 25, 55, 50, 0, 30, 50, 15, 53}},
	 {22, 30, 72, 46, 9, 5, 20, 35}, {GR_HALL, GS_OCTAVE, 3}, {0, 0, 0, 0}, 16, {1, 1, 1, 1}, 16, 0, {0, 0, 0, 0}, 0},
	/* after Ascenseur pour l'echafaud: an open trumpet, dark, over D minor and C7 four bars each, the double bass, brushes and a ride, a Rhodes far back; D, 52 */
	{"Elevator, Paris", {GV_TRUMPET, GV_UPRIGHT, GV_BRUSH, GV_RHODES},
	 {{45, 30, 75, 50, 30, 51, 45, 25, 64}, {45, 30, 75, 50, 0, 21, 50, 40, 65},
	  {50, 30, 55, 50, 0, 30, 55, 55, 48}, {25, 25, 70, 50, 20, 51, 60, 20, 48}},
	 {32, 35, 68, 46, 2, 1, 20, 35}, {GR_HALL, GS_OCTAVE, 0}, {0, 0, 0, 0}, 16, {1, 1, 1, 1}, 16, 0, {0, 0, 0, 0}, 0},
	/* after Badalamenti: vibes in broken chords on a slow motor over Imaj7, vi9, IVmaj7 and a suspended V, a dark pad, the double bass, a Rhodes; F, 56 */
	{"Pine Lake", {GV_VIBES, GV_PAD, GV_UPRIGHT, GV_RHODES},
	 {{45, 30, 75, 50, 30, 50, 42, 60, 83}, {70, 20, 40, 50, 15, 54, 50, 30, 42},
	  {35, 30, 80, 50, 0, 18, 50, 15, 87}, {40, 30, 75, 50, 20, 47, 58, 30, 72}},
	 {36, 30, 62, 46, 5, 0, 20, 35}, {GR_BLOOM, GS_OCTAVE, 3}, {0, 0, 0, 0}, 18, {1, 1, 1, 1}, 18, 0, {0, 0, 0, 0}, 0},
	/* after Vangelis's Blade Runner: a brass swell for the CS-80, a tenor's phrases, a gliding bass, a Rhodes for the electric grand; IV and I, then the long turn home; D-flat, 58 */
	{"Neon Rain", {GV_SWELL, GV_SAX, GV_BASS, GV_RHODES},
	 {{45, 25, 70, 50, 15, 60, 50, 40, 35}, {45, 30, 75, 50, 30, 56, 42, 55, 63},
	  {35, 30, 85, 50, 6, 22, 50, 30, 31}, {35, 30, 70, 50, 25, 52, 60, 25, 50}},
	 {38, 30, 70, 46, 1, 0, 20, 35}, {GR_HALL, GS_OCTAVE, 3}, {0, 0, 0, 0}, 18, {1, 1, 1, 1}, 18, 0, {0, 0, 0, 0}, 0},
	/* after Chet Baker's ballads: an open trumpet, soft, behind the beat, a cello answering below, the double bass, brushes; a ballad's changes; E-flat, 54 */
	{"Last Ferry", {GV_TRUMPET, GV_CELLO, GV_UPRIGHT, GV_BRUSH},
	 {{45, 30, 75, 50, 25, 50, 45, 0, 68}, {30, 30, 80, 50, 15, 50, 60, 30, 55},
	  {40, 30, 75, 50, 0, 22, 50, 35, 69}, {40, 25, 55, 50, 0, 32, 52, 35, 50}},
	 {34, 25, 62, 47, 3, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {0, 0, 0, 0}, 16, {1, 1, 1, 1}, 16, 0, {0, 0, 0, 0}, 0},
	/* after Bowie and Eno's Subterraneans: a wordless choir, a pad, a tenor weaving in phrases, the bass; major and minor on the same ground; F-sharp, 48 */
	{"Under the Wall", {GV_CHOIR, GV_PAD, GV_SAX, GV_BASS},
	 {{45, 40, 75, 50, 15, 56, 45, 40, 46}, {70, 25, 40, 50, 20, 56, 55, 30, 37},
	  {40, 30, 75, 50, 35, 52, 40, 60, 58}, {35, 30, 85, 50, 6, 21, 50, 25, 30}},
	 {28, 35, 65, 45, 6, 0, 20, 35}, {GR_BLOOM, GS_OCTAVE, 4}, {0, 0, 0, 0}, 18, {1, 1, 1, 1}, 18, 0, {0, 0, 0, 0}, 0},
	/* after Bohren's doom and the noir line cliche: the double bass very slow, a low tenor, a Rhodes carrying the falling inner line, only the brushes' sweeps; E, 40 */
	{"Velvet Doom", {GV_UPRIGHT, GV_SAX, GV_RHODES, GV_BRUSH},
	 {{30, 25, 90, 50, 0, 26, 50, 10, 74}, {40, 25, 80, 25, 25, 55, 55, 60, 69},
	  {35, 25, 80, 50, 20, 55, 45, 30, 61}, {25, 20, 60, 50, 0, 34, 50, 0, 50}},
	 {20, 30, 72, 44, 4, 5, 15, 30}, {GR_HALL, GS_OCTAVE, 3}, {0, 0, 0, 0}, 20, {1, 1, 1, 1}, 20, 0, {0, 0, 0, 0}, 0},
	/* ---- space (145 to 154): struck voices (no drum kit) that keep playing, the echo's grains
	 * and the reverb's feeding on them, each with its tide: the dry levels pulled back and pushed
	 * forward, the sends, delay and reverb moving, the echo's time walking (glag_new2.h) ---- */
	/* struck glass and still vibes, the echo's grains and the reverb's, ping-pong; one long arc; Lydian, 72 */
	{"Glass Workshop", {GV_PERC, GV_VIBES, GV_GRAINS, GV_HAZE},
	 {{60, 40, 65, 50, 50, 55, 35, 100, 78}, {50, 30, 70, 50, 45, 60, 65, 0, 66},
	  {55, 50, 55, 50, 0, 45, 50, 55, 64}, {50, 50, 80, 50, 0, 30, 50, 55, 70}},
	 {52, 50, 70, 48, 2, 3, 30, 30}, {GR_CHAMBER, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 2, {0, 0, 0, 0}, 0},
	/* low log drums and a kalimba thrown into a dotted-eighth echo, both grain voices; two swells; Dorian, 84 */
	{"Log Drum Night", {GV_PERC, GV_KALIMBA, GV_GRAINS, GV_HAZE},
	 {{60, 35, 60, 25, 50, 50, 40, 33, 84}, {50, 35, 55, 50, 55, 55, 62, 40, 66},
	  {55, 50, 50, 50, 0, 40, 50, 60, 64}, {45, 50, 80, 50, 0, 30, 50, 50, 70}},
	 {64, 50, 72, 47, 7, 1, 30, 30}, {GR_BLOOM, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 2, {0, 0, 0, 0}, 0},
	/* noir: brushes circling, the double bass on D minor and C7, the tail's grains and the tape's; swells out of the tails; D, 60 */
	{"Brush and Haze", {GV_BRUSH, GV_UPRIGHT, GV_GRAINS, GV_HAZE},
	 {{35, 30, 55, 50, 45, 55, 50, 0, 72}, {50, 30, 75, 50, 30, 35, 50, 30, 84},
	  {45, 50, 55, 50, 0, 45, 50, 50, 62}, {50, 50, 85, 50, 0, 30, 50, 60, 72}},
	 {40, 45, 80, 46, 2, 1, 20, 30}, {GR_HALL, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* timpani on soft felt far off, a music box an octave down, the grains of both; a long storm and its ringing; Aeolian, 56 */
	{"Timpani Cathedral", {GV_TIMPANI, GV_MBOX, GV_GRAINS, GV_HAZE},
	 {{50, 35, 70, 50, 35, 60, 50, 10, 68}, {50, 35, 60, 25, 45, 65, 60, 50, 66},
	  {50, 50, 55, 50, 0, 45, 50, 55, 62}, {50, 50, 85, 50, 0, 30, 50, 60, 70}},
	 {36, 45, 82, 46, 0, 5, 25, 30}, {GR_HALL, GS_OCTAVE, 3}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* a koto and a kalimba into short ping-pong echoes, the grains of both; one arc; pentatonic minor, 92 */
	{"Koto Rain", {GV_KOTO, GV_KALIMBA, GV_GRAINS, GV_HAZE},
	 {{55, 40, 60, 50, 55, 55, 38, 20, 80}, {50, 40, 55, 50, 50, 55, 62, 40, 72},
	  {55, 50, 45, 50, 0, 40, 50, 60, 62}, {45, 50, 75, 50, 0, 30, 50, 50, 68}},
	 {72, 50, 70, 48, 4, 7, 30, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 2, {0, 0, 0, 0}, 0},
	/* low log drums, a warm Rhodes, the tape's grains and the tail's; two swells; Phrygian, 76 */
	{"Rhodes Smoke", {GV_PERC, GV_RHODES, GV_GRAINS, GV_HAZE},
	 {{55, 30, 60, 25, 45, 55, 40, 33, 80}, {45, 30, 70, 50, 40, 60, 60, 30, 68},
	  {50, 50, 55, 50, 0, 40, 50, 55, 62}, {45, 50, 80, 50, 0, 30, 50, 55, 70}},
	 {56, 45, 75, 47, 9, 2, 25, 30}, {GR_BLOOM, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* vibes on a slow motor and the double bass into a dotted-quarter ping-pong echo, grains of both; a long storm; Aeolian, 70 */
	{"Dub Bells", {GV_VIBES, GV_UPRIGHT, GV_GRAINS, GV_HAZE},
	 {{55, 30, 70, 50, 55, 50, 40, 40, 74}, {50, 30, 70, 50, 35, 30, 55, 30, 82},
	  {55, 50, 50, 50, 0, 40, 50, 55, 62}, {45, 50, 80, 50, 0, 30, 50, 55, 68}},
	 {50, 55, 72, 46, 9, 5, 25, 30}, {GR_CHAMBER, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 2, {0, 0, 0, 0}, 0},
	/* noir: brushes, vibes on a slow motor in broken chords over I, vi, IV, V, the grains of both; swells out of the tails; F, 58 */
	{"Vibes After Midnight", {GV_BRUSH, GV_VIBES, GV_GRAINS, GV_HAZE},
	 {{35, 30, 55, 50, 40, 50, 50, 0, 68}, {50, 30, 75, 50, 45, 65, 58, 60, 78},
	  {45, 50, 55, 50, 0, 45, 50, 50, 60}, {50, 50, 85, 50, 0, 30, 50, 60, 72}},
	 {38, 45, 80, 46, 5, 0, 20, 30}, {GR_BLOOM, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* a marimba and struck glass, ping-pong echoes, both grain voices; two swells; Lydian, 80 */
	{"Marimba Mist", {GV_MARIMBA, GV_PERC, GV_GRAINS, GV_HAZE},
	 {{55, 35, 55, 50, 50, 55, 40, 40, 72}, {50, 40, 60, 50, 50, 55, 62, 100, 70},
	  {55, 50, 50, 50, 0, 40, 50, 55, 62}, {45, 50, 80, 50, 0, 30, 50, 55, 68}},
	 {60, 50, 72, 47, 7, 3, 30, 30}, {GR_CHAMBER, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 2, {0, 0, 0, 0}, 0},
	/* noir: a music box an octave down, the double bass on the line cliche, the tape's grains and the tail's; one arc; E, 66 */
	{"Music Box Fog", {GV_MBOX, GV_UPRIGHT, GV_GRAINS, GV_HAZE},
	 {{55, 35, 60, 25, 45, 55, 45, 50, 72}, {45, 30, 75, 50, 25, 30, 55, 30, 84},
	  {50, 50, 55, 50, 0, 45, 50, 50, 62}, {50, 50, 85, 50, 0, 30, 50, 60, 72}},
	 {46, 45, 80, 46, 4, 5, 20, 30}, {GR_HALL, GS_OCTAVE, 3}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
#elif defined(GL_TEST_PIECES)
	/* the CPU test build: the four heaviest audition pieces, as 17 to 20 */
	R_SHIFTED_METAL, R_WAREHOUSE, R_STRING_DRUM_MASS, R_HARPSI_DRILL,
#endif
	/* ---- city pop (155 to 162): Japan's late-70s and 80s city pop, wistful and breezy: a live
	 * band's drums (the Kit's city pop boogie, or disco), a fingered bass writing its own line on
	 * every chord (the Funk at its warm end), a Rhodes or the DX7's electric piano comping the
	 * progression with its ninths and thirteenths, a pad, a sax, a Juno's arpeggio or a synth lead
	 * (no Strings: with the Kit past the budget, the preset rule would have swapped them out); each on one of the genre's progressions (glag_new2.h, 9 on), the loops taking its
	 * chords' notes; a short plate of a room (a 0.4 share of the usual decay) and a lighter echo
	 * (0.75); bright, never shrill ---- */
	/* a Friday walk at dusk: the royal road (IVmaj7, V7, iii7, vi7), the boogie, a fingered bass, a Rhodes, a pad; E, 112 */
	{"Shibuya, 5 PM", {GV_KIT, GV_FUNK, GV_RHODES, GV_PAD},
	 {{55, 45, 35, 50, 0, 8, 50, 20, 62}, {60, 40, 35, 50, 0, 8, 50, 25, 62},
	  {45, 40, 65, 50, 15, 40, 58, 35, 60}, {35, 35, 80, 50, 15, 50, 42, 40, 48}},
	 {92, 25, 42, 52, 4, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {44, 0, 0, 0}, 0},
	/* the Just the Two of Us progression (IVmaj7, III7, vi7, v7, I7), late on the expressway: the boogie, the bass, the DX7's piano, a sax; D-flat, 100 */
	{"Night Cruising", {GV_KIT, GV_FUNK, GV_EP, GV_SAX},
	 {{55, 45, 35, 50, 0, 8, 50, 20, 62}, {55, 40, 40, 50, 0, 8, 50, 20, 62},
	  {45, 50, 55, 55, 25, 45, 60, 45, 72}, {45, 35, 70, 50, 30, 45, 42, 40, 56}},
	 {80, 30, 45, 50, 1, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {44, 0, 0, 0}, 0},
	/* windows down on the coast road: Imaj7 with its sharp eleventh and a borrowed bVIImaj7, then IVmaj7 and a suspended V; disco drums, a slapped bass, a Juno's arpeggio, a pad; A, 116 */
	{"Coastline Drive", {GV_KIT, GV_FUNK, GV_SEQ, GV_PAD},
	 {{55, 45, 35, 50, 0, 8, 50, 20, 62}, {65, 45, 30, 50, 0, 8, 50, 45, 60},
	  {80, 40, 25, 75, 35, 30, 60, 10, 56}, {35, 35, 80, 50, 15, 50, 42, 40, 48}},
	 {96, 30, 40, 52, 9, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {48, 0, 0, 0}, 0},
	/* the last train home: a Dorian vamp (i m9, IV9), the boogie, the bass busier, a Rhodes, a soft synth lead; C-sharp Dorian, 108 */
	{"Midnight Platform", {GV_KIT, GV_FUNK, GV_RHODES, GV_GLOW},
	 {{55, 45, 35, 50, 0, 8, 50, 20, 62}, {70, 40, 35, 50, 0, 8, 50, 30, 60},
	  {50, 40, 60, 50, 15, 40, 58, 40, 58}, {60, 35, 60, 75, 35, 45, 40, 40, 100}},
	 {88, 30, 42, 50, 1, 1, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {44, 0, 0, 0}, 0},
	/* a summer ballad: Imaj7, iii7, IVmaj7 and then the minor iv (the wistful turn), iii7, VI7, ii9, V13; slow drums, a round bass, the DX7's piano, vibes; F, 80 */
	{"Summer Letter", {GV_KIT, GV_BASS, GV_EP, GV_VIBES},
	 {{45, 40, 40, 50, 0, 10, 50, 15, 62}, {40, 30, 80, 50, 0, 15, 50, 25, 60},
	  {40, 45, 65, 55, 25, 50, 60, 45, 72}, {45, 40, 70, 50, 25, 45, 42, 40, 76}},
	 {60, 30, 48, 48, 5, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {16, 0, 0, 0}, 0},
	/* poolside in the afternoon: the turnaround (Imaj9, VI7, ii9, V13), the boogie, the bass, a Rhodes, a soft open trumpet; B-flat, 104 */
	{"Pool Light", {GV_KIT, GV_FUNK, GV_RHODES, GV_TRUMPET},
	 {{55, 45, 35, 50, 0, 8, 50, 20, 62}, {60, 40, 35, 50, 0, 8, 50, 20, 68},
	  {45, 40, 65, 50, 15, 40, 58, 35, 58}, {45, 30, 70, 50, 30, 45, 45, 0, 62}},
	 {84, 30, 42, 50, 10, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {44, 0, 0, 0}, 0},
	/* Saturday in the city: the fall (IVmaj7, iii7, VI7, ii7, V7 suspended, Imaj7), disco drums, the bass, the DX7's piano, a brass swell; G, 120 */
	{"Tokyo Weekend", {GV_KIT, GV_FUNK, GV_EP, GV_SWELL},
	 {{55, 45, 35, 50, 0, 8, 50, 20, 62}, {65, 45, 30, 50, 0, 8, 50, 40, 60},
	  {60, 50, 35, 55, 25, 40, 60, 45, 72}, {40, 30, 70, 50, 15, 50, 55, 30, 46}},
	 {100, 30, 40, 52, 7, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {48, 0, 0, 0}, 0},
	/* the neon fading: the minor circle (iv m9, bVII13, bIIImaj7, bVImaj7, ii half-diminished, V7, i m9), the boogie, the bass, the DX7's piano, a pad; A minor, 96 */
	{"Last Train Glow", {GV_KIT, GV_FUNK, GV_EP, GV_PAD},
	 {{55, 45, 35, 50, 0, 8, 50, 20, 62}, {55, 40, 40, 50, 0, 8, 50, 20, 62},
	  {45, 50, 55, 55, 25, 45, 60, 45, 72}, {35, 35, 80, 50, 15, 50, 42, 40, 48}},
	 {76, 30, 45, 50, 9, 5, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {44, 0, 0, 0}, 0},
	/* ---- City Pop II (163 on): songs with a form (glag_new2.h): an intro, verses, pre-choruses,
	 * choruses, a bridge, a break, an outro, the last chord left ringing; the Kit, a bass playing
	 * lines of its own, a Rhodes, a lead singing with the noir side's inflection. The leads that the
	 * shaped envelopes take 4 dB under are written 4 dB up ---- */
	/* the guide's own blueprint for the verse, the Just the Two of Us family for the chorus, a tenor; A, 104 */
	{"Neon Postcard", {GV_KIT, GV_BASS, GV_RHODES, GV_SAX},
	 {{45, 40, 35, 50, 0, 8, 50, 15, 56}, {45, 30, 70, 50, 0, 10, 50, 25, 43}, {40, 40, 70, 50, 15, 45, 58, 35, 58}, {45, 30, 75, 50, 25, 50, 42, 55, 76}},
	 {84, 30, 50, 50, 9, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	/* travelling secondary dominants in the verse, the wistful IV-III7-vi in the chorus, a harmonica; F, 108 */
	{"Seaside Overpass", {GV_KIT, GV_BASS, GV_RHODES, GV_RIBBON},
	 {{45, 40, 35, 50, 0, 8, 50, 15, 56}, {45, 30, 70, 50, 0, 10, 50, 25, 43}, {40, 40, 70, 50, 15, 45, 58, 35, 58}, {45, 40, 60, 50, 35, 55, 45, 90, 75}},
	 {88, 30, 50, 50, 5, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	/* a ballad: I-vi-ii-V verses, the borrowed minor iv in the chorus, an open trumpet, a fretless; E-flat, 86 */
	{"Umbrella Season", {GV_KIT, GV_BASS, GV_RHODES, GV_TRUMPET},
	 {{40, 40, 40, 50, 0, 10, 50, 15, 56}, {40, 30, 75, 50, 0, 12, 50, 25, 43}, {40, 40, 75, 50, 15, 45, 58, 35, 60}, {45, 30, 75, 50, 30, 50, 45, 0, 78}},
	 {66, 30, 50, 48, 3, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {16, 0, 0, 0}, 0},
	/* the turnaround in the verse, the royal road in the chorus, vibes singing; D, 96 */
	{"Glass Elevator", {GV_KIT, GV_BASS, GV_RHODES, GV_VIBES},
	 {{45, 40, 35, 50, 0, 8, 50, 15, 56}, {45, 30, 70, 50, 0, 10, 50, 25, 43}, {40, 40, 70, 50, 15, 45, 58, 35, 58}, {45, 30, 75, 50, 30, 50, 42, 50, 80}},
	 {76, 30, 50, 48, 2, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	/* minor and synth-bright: i-iv-bVII-bIII, a ribbon lead; C minor, 116 */
	{"Midnight Arcade", {GV_KIT, GV_BASS, GV_RHODES, GV_RIBBON},
	 {{50, 45, 35, 50, 0, 8, 50, 15, 56}, {50, 35, 65, 50, 0, 10, 50, 25, 43}, {45, 50, 65, 50, 15, 45, 58, 45, 58}, {45, 55, 60, 50, 35, 50, 45, 20, 72}},
	 {96, 30, 50, 52, 0, 5, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	/* the walk down in the verse, the coast in the chorus, a cello, a fretless; G, 100 */
	{"Harbor at Seven", {GV_KIT, GV_BASS, GV_RHODES, GV_CELLO},
	 {{45, 40, 35, 50, 0, 8, 50, 15, 56}, {45, 30, 70, 50, 0, 10, 50, 25, 43}, {40, 40, 70, 50, 15, 45, 58, 35, 58}, {40, 30, 80, 50, 25, 50, 55, 30, 73}},
	 {80, 30, 50, 50, 7, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	/* disco: the Dorian vamp, a 2-5-3-6 chorus, octaves in the bass, a tenor; E Dorian, 120 */
	{"Mirrorball Weekend", {GV_KIT, GV_BASS, GV_RHODES, GV_SAX},
	 {{55, 45, 35, 50, 0, 8, 50, 15, 58}, {55, 35, 60, 50, 0, 8, 50, 25, 43}, {45, 45, 65, 50, 15, 45, 58, 35, 56}, {45, 35, 70, 50, 25, 45, 42, 60, 76}},
	 {100, 30, 50, 52, 4, 1, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {48, 0, 0, 0}, 0},
	/* a minor ballad to close: i-bVI-iv-V, a muted trumpet, a fretless; A minor, 84 */
	{"Afterglow, Last Stop", {GV_KIT, GV_BASS, GV_RHODES, GV_TRUMPET},
	 {{40, 40, 40, 50, 0, 10, 50, 15, 56}, {40, 30, 75, 50, 0, 12, 50, 25, 43}, {40, 40, 75, 50, 15, 45, 58, 35, 60}, {45, 30, 75, 50, 30, 55, 45, 70, 78}},
	 {64, 30, 50, 48, 9, 5, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {16, 0, 0, 0}, 0},
#ifdef GL_DEMO_PIECES
	/* ---- giallo (171 to 174): after the Italian thriller scores of the late 60s and the 70s (glag_gg.h):
	 * a wordless soprano, a lullaby turned, prog rock's ostinato and organ, chords sliding away
	 * underfoot, a lounge's minor bossa; long rooms ---- */
	/* a lullaby sung without words, a music box twinkling, a harpsichord's figures, the tape's whisper;
	 * the line cliche, bVI, an augmented V; the swoon now and then; A harmonic minor, 62 */
	{"Ninna Nanna", {GV_CHOIR, GV_MBOX, GV_HARPSI, GV_HAZE},
	 {{50, 40, 60, 50, 30, 70, 50, 25, 62}, {70, 40, 60, 50, 45, 65, 65, 30, 62},
	  {40, 35, 40, 50, 15, 50, 35, 30, 50}, {50, 50, 80, 50, 0, 30, 50, 55, 62}},
	 {42, 40, 80, 46, 9, 5, 20, 30}, {GR_HALL, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* prog-rock giallo: the drums, a sequencer's ostinato in broken thirds, a gothic organ's full stops,
	 * a music box's nenia keeping its hook; i, bVI, the Neapolitan, V7(b9); D harmonic minor, 104 */
	{"Profondo", {GV_KIT, GV_SEQ, GV_ORGAN, GV_MBOX},
	 {{55, 45, 40, 50, 0, 20, 50, 30, 58}, {85, 45, 35, 50, 20, 30, 50, 30, 50},
	  {60, 45, 50, 50, 10, 55, 50, 75, 38}, {50, 45, 55, 50, 40, 60, 60, 30, 88}},
	 {84, 30, 55, 48, 2, 5, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* vertigo: a heartbeat on soft timpani, a choir gliding down through the chords, a cello's sighs, the
	 * tape's grains; minor-major sevenths falling a semitone at a time; the swoon deep; E Hungarian minor, 54 */
	{"Vertigine", {GV_TIMPANI, GV_CHOIR, GV_CELLO, GV_GRAINS},
	 {{30, 35, 70, 50, 25, 55, 50, 10, 56}, {70, 35, 70, 50, 20, 70, 50, 20, 45},
	  {40, 30, 80, 50, 25, 55, 40, 30, 42}, {55, 50, 55, 50, 0, 45, 50, 55, 60}},
	 {34, 50, 85, 44, 4, 5, 30, 30}, {GR_BLOOM, GS_OCTAVE, 2}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* a lounge's minor bossa: brushes, the double bass, a Rhodes answering a soprano singing without words;
	 * home to the minor chord with its major seventh; C melodic minor, 88 */
	{"Bossa Macabra", {GV_BRUSH, GV_UPRIGHT, GV_RHODES, GV_CHOIR},
	 {{40, 25, 55, 50, 0, 32, 52, 35, 85}, {40, 30, 75, 50, 0, 22, 50, 35, 69},
	  {35, 40, 70, 50, 15, 45, 58, 35, 50}, {50, 45, 55, 50, 30, 55, 45, 35, 70}},
	 {68, 30, 62, 47, 0, 5, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 3}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* ---- the girl groups and the Wall of Sound (175 to 178): the early 60s; a lead sung (wordless here),
	 * pianos pounding, the drums and everything in an echo chamber, a key that climbs ---- */
	/* the Wall: three kicks and a snare on four (two and four in the chorus), a piano pounding eighths, bowed
	 * strings, the lead; I, vi, IV, V7; up a semitone every third round; E, 118 */
	{"Echo Chamber Heart", {GV_KIT, GV_PIANO, GV_STRINGS, GV_CHOIR},
	 {{60, 45, 50, 50, 10, 45, 50, 30, 45}, {70, 40, 30, 50, 5, 45, 45, 0, 32},
	  {55, 35, 70, 50, 10, 55, 55, 40, 38}, {50, 50, 50, 50, 25, 55, 50, 40, 68}},
	 {98, 35, 70, 52, 4, 0, 15, 30}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {60, 0, 0, 0}, 0},
	/* a 12/8 ballad: the drums in triplets, the piano's triplets, a choir's oohs behind, the lead; the major
	 * line rising (I, I+, I6, I7), IV, the minor iv; B-flat, 66 */
	{"Tomorrow Night", {GV_KIT, GV_PIANO, GV_CHOIR, GV_CHOIR},
	 {{40, 40, 45, 50, 0, 40, 50, 20, 50}, {60, 35, 35, 50, 5, 45, 40, 0, 36},
	  {60, 30, 70, 50, 15, 60, 60, 15, 42}, {50, 45, 55, 50, 25, 55, 45, 35, 68}},
	 {46, 30, 72, 48, 10, 0, 15, 30}, {GR_CHAMBER, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {56, 0, 0, 0}, 0},
	/* a teen melodrama in minor: timpani, the piano's triplets, the rain (the tape's tail), the lead; i, bVI,
	 * bVII, iv, V7; up a semitone every third round; G minor, 70 */
	{"Rain on the Boulevard", {GV_TIMPANI, GV_PIANO, GV_HAZE, GV_CHOIR},
	 {{40, 35, 70, 50, 20, 55, 50, 10, 52}, {60, 35, 40, 50, 10, 50, 45, 0, 34},
	  {50, 50, 85, 50, 0, 30, 50, 60, 62}, {50, 45, 55, 50, 30, 60, 50, 30, 76}},
	 {50, 40, 80, 46, 7, 5, 20, 30}, {GR_HALL, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* the Wall's beat a little slower, the bass, bells doubling the chords, a tenor's break; I, III7, vi, IV,
	 * iv, VI7, ii7, V7; up a semitone every third round; F, 100 */
	{"Chapel Bells", {GV_KIT, GV_BASS, GV_BELLS, GV_SAX},
	 {{55, 45, 45, 50, 10, 40, 50, 30, 50}, {35, 30, 80, 50, 0, 12, 50, 25, 40},
	  {45, 40, 60, 50, 35, 55, 60, 20, 50}, {45, 30, 75, 50, 25, 50, 42, 55, 58}},
	 {80, 35, 68, 50, 5, 0, 15, 30}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {60, 0, 0, 0}, 0},
	/* ---- the world (179 to 190, glag_wm.h): meters the sixteenth-note bar doesn't hold, Africa (179 to
	 * 184) and beyond (185 to 190); each a cycle of pulses in groups, patterns and players over it ---- */
	/* Afrobeat: the drums' open hats and ghosts, a shekere, the bass's ostinato, the guitar's scratch, a
	 * horn riffing; D Dorian, 108 */
	{"Lagos Ostinato", {GV_KIT, GV_FUNK, GV_GUITAR, GV_SAX},
	 {{70, 50, 40, 50, 0, 15, 50, 30, 60}, {80, 40, 50, 50, 0, 8, 50, 30, 50},
	  {75, 50, 30, 50, 10, 25, 35, 30, 100}, {60, 45, 60, 50, 25, 35, 62, 50, 60}},
	 {88, 30, 40, 50, 2, 1, 15, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Ethio-jazz in 12/8: the chik-chika shuffle, the bass in the tizita, vibes, a trumpet's head; F, 64 */
	{"Addis Chik-Chika", {GV_KIT, GV_FUNK, GV_VIBES, GV_TRUMPET},
	 {{55, 45, 45, 50, 0, 20, 50, 30, 55}, {75, 35, 60, 50, 0, 10, 50, 30, 50},
	  {65, 45, 60, 50, 20, 45, 38, 40, 64}, {60, 40, 70, 50, 25, 45, 62, 60, 46}},
	 {44, 35, 55, 48, 5, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* the mbira's two interlocking parts, the hosho, a voice; G Mixolydian, 100 */
	{"Mbira Cycle", {GV_KIT, GV_KALIMBA, GV_KALIMBA, GV_CHOIR},
	 {{50, 50, 40, 50, 0, 20, 50, 30, 71}, {90, 55, 55, 50, 10, 40, 38, 50, 65},
	  {90, 60, 55, 50, 10, 40, 62, 50, 71}, {55, 45, 60, 50, 20, 55, 50, 30, 50}},
	 {80, 30, 60, 50, 7, 4, 20, 30}, {GR_HALL, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* a Gnawa night: the qraqeb, claps, the guembri's riff, a voice calling, a big drum; speeding up;
	 * E minor pentatonic, 75 rising */
	{"Gnawa Lila", {GV_KIT, GV_UPRIGHT, GV_CHOIR, GV_PERC},
	 {{65, 55, 35, 50, 0, 20, 50, 30, 52}, {85, 40, 60, 50, 0, 15, 50, 40, 66},
	  {60, 40, 60, 50, 20, 50, 50, 20, 57}, {60, 40, 50, 50, 10, 30, 60, 37, 59}},
	 {55, 30, 50, 48, 4, 7, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* soukous' sebene: four on the floor, the lead guitar's arpeggios, a second guitar between; E, 118 */
	{"Sebene", {GV_KIT, GV_FUNK, GV_GUITAR, GV_KOTO},
	 {{70, 55, 40, 50, 0, 15, 50, 30, 58}, {80, 45, 50, 50, 0, 8, 50, 30, 50},
	  {80, 60, 35, 50, 15, 30, 38, 30, 88}, {70, 55, 50, 50, 15, 30, 64, 40, 63}},
	 {98, 30, 40, 50, 4, 0, 15, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* West Africa's 12/8: the standard bell, a rattle, the kora's ostinato, a balafon, a log drum; F
	 * Lydian, 82 */
	{"Bell & Kora", {GV_KIT, GV_HARP, GV_MARIMBA, GV_PERC},
	 {{60, 55, 40, 50, 0, 20, 50, 30, 52}, {90, 50, 60, 50, 10, 40, 40, 40, 56},
	  {65, 50, 50, 50, 15, 35, 62, 40, 58}, {60, 40, 50, 50, 10, 30, 50, 37, 62}},
	 {62, 30, 55, 50, 5, 3, 20, 30}, {GR_HALL, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* a brass band's 7/8: the tapan, the tuba, the sax's afterbeats, the trumpet's line; G harmonic
	 * minor, 75 */
	{"Lesnoto Brass", {GV_KIT, GV_BASS, GV_TRUMPET, GV_SAX},
	 {{60, 50, 40, 50, 0, 20, 50, 30, 55}, {70, 40, 60, 50, 0, 10, 50, 30, 32},
	  {65, 50, 65, 50, 20, 40, 42, 60, 49}, {70, 45, 40, 50, 10, 35, 62, 40, 57}},
	 {55, 30, 55, 48, 7, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 7}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Bulgaria's 11/8, fast: the drums, the bass, an organ's held chord, the reed's runs; D Ukrainian
	 * Dorian, 120 and a third more */
	{"Kopanitsa", {GV_KIT, GV_FUNK, GV_ORGAN, GV_SAX},
	 {{70, 55, 35, 50, 0, 15, 50, 30, 50}, {80, 45, 45, 50, 0, 8, 50, 30, 50},
	  {50, 45, 60, 50, 0, 30, 45, 40, 36}, {80, 50, 45, 50, 15, 30, 58, 45, 84}},
	 {100, 25, 40, 50, 2, 0, 15, 30}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Anatolian psych's 9/8: the darbuka on the kit, the bass's flat second, an organ, a guitar's line;
	 * E Hijaz, 80 */
	{"Karsilama Fuzz", {GV_KIT, GV_FUNK, GV_ORGAN, GV_GUITAR},
	 {{65, 50, 40, 50, 0, 20, 50, 30, 55}, {80, 40, 55, 50, 0, 10, 50, 30, 50},
	  {50, 55, 60, 50, 10, 40, 40, 80, 34}, {70, 65, 55, 50, 30, 40, 60, 40, 87}},
	 {60, 40, 55, 50, 4, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* a tala of ten: the tabla's theka, a tanpura's drone, a plucked line home to the first beat, a
	 * flute; C# Bhairav, 65 */
	{"Jhaptal", {GV_PERC, GV_DRONE, GV_KOTO, GV_FLUTE},
	 {{70, 45, 50, 50, 5, 25, 50, 62, 60}, {50, 40, 80, 50, 0, 40, 50, 40, 45},
	  {70, 55, 60, 50, 15, 40, 40, 50, 77}, {80, 40, 60, 50, 25, 50, 62, 30, 37}},
	 {45, 30, 60, 48, 1, 0, 20, 30}, {GR_HALL, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Bali: the gong's cycle, the kempli, the ceng-ceng, two metallophones interlocking, one tuned
	 * sharp; D pelog, 110 */
	{"Kotekan", {GV_KIT, GV_GONG, GV_VIBES, GV_VIBES},
	 {{60, 55, 35, 50, 0, 20, 50, 30, 50}, {50, 40, 80, 50, 0, 40, 50, 40, 32},
	  {90, 55, 40, 50, 5, 35, 35, 50, 55}, {90, 55, 40, 50, 5, 35, 65, 50, 55}},
	 {90, 25, 60, 50, 2, 0, 15, 30}, {GR_HALL, GS_OCTAVE, 7}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* chicha: the guiro, the timbal, congas, the bass's root and fifth, an electric piano's offbeats, a
	 * guitar into a long echo; A minor, 95 */
	{"Chicha Mirage", {GV_KIT, GV_FUNK, GV_EP, GV_GUITAR},
	 {{65, 55, 40, 50, 0, 20, 50, 30, 58}, {75, 40, 55, 50, 0, 10, 50, 30, 53},
	  {70, 45, 35, 50, 10, 30, 38, 40, 48}, {65, 65, 55, 50, 45, 45, 60, 40, 96}},
	 {75, 50, 55, 50, 9, 5, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* ---- the outer album (glag_xp.h): its own clocks; its devices on the Haze (the centre pan: its sides hard left and right) ---- */
	/* Shepard and Risset: the stair, the glissando, the tritone paradox, the accelerando; the piano's stair */
	{"Endless Stair", {GV_HAZE, GV_HAZE, GV_PIANO, GV_PIANO},
	 {{0, 50, 50, 50, 0, 35, 50, 50, 75}, {0, 50, 50, 50, 0, 35, 50, 50, 75},
	  {0, 55, 50, 50, 0, 30, 40, 0, 70}, {0, 55, 50, 50, 0, 30, 60, 0, 70}},
	 {50, 0, 55, 50, 0, 0, 0, 0}, {GR_HALL, GS_OCTAVE, 3}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Deutsch's illusions, binaural beats, streaming, the missing fundamental, continuity, Huggins pitch: dry */
	{"Two Ears", {GV_HAZE, GV_HAZE, GV_HAZE, GV_HAZE},
	 {{0, 50, 50, 50, 0, 0, 50, 50, 75}, {0, 50, 50, 50, 0, 0, 50, 50, 0},
	  {0, 50, 50, 50, 0, 0, 50, 50, 0}, {0, 50, 50, 50, 0, 0, 50, 50, 0}},
	 {50, 0, 0, 50, 0, 0, 0, 0}, {GR_CHAMBER, GS_OCTAVE, 3}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* two marimbas, one drifting a sixteenth ahead and locking there, twelve times round */
	{"Phase", {GV_MARIMBA, GV_MARIMBA, GV_HAZE, GV_HAZE},
	 {{0, 50, 45, 50, 0, 22, 22, 40, 72}, {0, 50, 45, 50, 0, 22, 78, 40, 72},
	  {0, 50, 50, 50, 0, 0, 50, 50, 0}, {0, 50, 50, 50, 0, 0, 50, 50, 0}},
	 {60, 0, 40, 50, 5, 1, 0, 0}, {GR_CHAMBER, GS_OCTAVE, 3}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* a sound mass: sixteen glissandi, pizzicato clouds, the timpani */
	{"Glissandi", {GV_HAZE, GV_PIZZ, GV_PIZZ, GV_TIMPANI},
	 {{0, 50, 50, 50, 0, 40, 50, 50, 72}, {0, 55, 40, 50, 0, 30, 30, 50, 70},
	  {0, 55, 40, 50, 0, 30, 72, 50, 70}, {0, 50, 60, 50, 0, 40, 50, 50, 75}},
	 {50, 0, 60, 50, 2, 1, 0, 0}, {GR_HALL, GS_OCTAVE, 3}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* musique concrete: objects onto the echo's tape; its loop, its reversal, its stop; grains of it */
	{"Closed Groove", {GV_KIT, GV_GONG, GV_PIANO, GV_GRAINS},
	 {{0, 55, 50, 50, 70, 25, 45, 50, 70}, {0, 50, 70, 50, 60, 35, 60, 50, 68},
	  {0, 50, 60, 50, 60, 25, 40, 0, 70}, {80, 50, 50, 50, 0, 30, 55, 60, 75}},
	 {60, 55, 40, 50, 0, 0, 0, 0}, {GR_CHAMBER, GS_OCTAVE, 4}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* a tape loop: played four times onto the echo, held, worn away pass by pass */
	{"Ferrite", {GV_CELLO, GV_TRUMPET, GV_HAZE, GV_HAZE},
	 {{0, 40, 80, 50, 100, 45, 40, 40, 66}, {0, 40, 70, 50, 100, 40, 60, 40, 58},
	  {0, 50, 50, 50, 0, 0, 50, 50, 0}, {0, 50, 50, 50, 0, 0, 50, 50, 0}},
	 {60, 50, 60, 45, 1, 0, 0, 0}, {GR_HALL, GS_OCTAVE, 3}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* harmonics of G1 in just intonation; then tempered copies, and a cello, beating against them */
	{"Just Drone", {GV_HAZE, GV_CELLO, GV_HAZE, GV_HAZE},
	 {{0, 50, 50, 50, 0, 45, 50, 50, 78}, {0, 45, 80, 50, 0, 40, 35, 40, 55},
	  {0, 50, 50, 50, 0, 0, 50, 50, 0}, {0, 50, 50, 50, 0, 0, 50, 50, 0}},
	 {40, 0, 55, 50, 7, 0, 0, 0}, {GR_BLOOM, GS_OCTAVE, 3}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* liquid drum and bass, 174: two-step, a sub, Rhodes ninths, a breathy pad */
	{"Liquid", {GV_KIT, GV_BASS, GV_RHODES, GV_BREATH},
	 {{0, 60, 45, 50, 0, 15, 50, 40, 66}, {0, 35, 85, 50, 0, 0, 50, 30, 72},
	  {0, 45, 60, 50, 15, 35, 40, 40, 58}, {0, 35, 80, 50, 10, 45, 60, 40, 50}},
	 {90, 25, 55, 50, 1, 1, 0, 0}, {GR_HALL, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* breakcore, 185: a break cut up and rolled, odd bars, a fuzz bass, strings and a horn */
	{"Break Mosaic", {GV_KIT, GV_BASS, GV_CELLO, GV_TRUMPET},
	 {{0, 60, 40, 50, 0, 15, 50, 50, 70}, {0, 40, 50, 50, 0, 0, 50, 40, 60},
	  {0, 40, 80, 50, 0, 45, 40, 40, 58}, {0, 40, 70, 50, 15, 45, 62, 40, 55}},
	 {90, 20, 50, 50, 2, 1, 0, 0}, {GR_HALL, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* free improvisation: four players listening, no key, no meter */
	{"No Memory", {GV_UPRIGHT, GV_PIANO, GV_SAX, GV_KIT},
	 {{0, 50, 60, 50, 0, 25, 35, 40, 72}, {0, 55, 60, 50, 0, 30, 60, 0, 66},
	  {0, 50, 60, 50, 10, 35, 70, 50, 58}, {0, 50, 50, 50, 0, 30, 45, 50, 62}},
	 {60, 15, 50, 50, 0, 0, 0, 0}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* powerviolence: four short songs, blasts and sludge, fuzz, a voice screaming, feedback between */
	{"Short Fuse", {GV_KIT, GV_GUITAR, GV_BASS, GV_HAZE},
	 {{0, 65, 40, 50, 0, 10, 50, 50, 74}, {0, 60, 60, 50, 0, 10, 35, 50, 62},
	  {0, 50, 50, 50, 0, 0, 60, 50, 62}, {0, 50, 50, 50, 15, 15, 50, 50, 55}},
	 {80, 20, 35, 50, 4, 1, 0, 0}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* power electronics: a sub throbbing, feedback, a voice shouted into a slapback, sheet metal */
	{"Pressure Room", {GV_HAZE, GV_HAZE, GV_HAZE, GV_KIT},
	 {{0, 50, 50, 50, 0, 20, 50, 50, 68}, {0, 50, 50, 50, 50, 30, 50, 50, 62},
	  {0, 50, 50, 50, 0, 30, 50, 50, 55}, {0, 50, 60, 50, 20, 45, 50, 50, 66}},
	 {50, 45, 50, 50, 1, 1, 0, 0}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, GL_FLAG_PINGPONG, {0, 0, 0, 0}, 0},
	/* harsh noise, cut up: textures switched without warning, scrap metal */
	{"Scrap", {GV_HAZE, GV_HAZE, GV_KIT, GV_HAZE},
	 {{0, 50, 50, 50, 0, 15, 50, 50, 62}, {0, 50, 50, 50, 0, 15, 50, 50, 62},
	  {0, 60, 50, 50, 0, 20, 50, 50, 66}, {0, 50, 50, 50, 0, 15, 50, 50, 60}},
	 {60, 0, 35, 50, 0, 0, 0, 0}, {GR_CHAMBER, GS_OCTAVE, 3}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* harsh noise wall: one static mass, never still, never changing */
	{"Wall", {GV_HAZE, GV_HAZE, GV_HAZE, GV_HAZE},
	 {{0, 50, 50, 50, 0, 10, 50, 50, 62}, {0, 50, 50, 50, 0, 10, 50, 50, 58},
	  {0, 50, 50, 50, 0, 0, 50, 50, 60}, {0, 50, 50, 50, 0, 0, 50, 50, 0}},
	 {50, 0, 25, 50, 0, 0, 0, 0}, {GR_CHAMBER, GS_OCTAVE, 3}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
#endif
};

#ifdef GL_DEMO_PIECES
/* city pop, version B (gl_citypop_style 1): slower, sparser, mellow and laid back; the Funk bass
 * on one only (the round bass, the upright or the pizzicato elsewhere); four after particular
 * songs' chord sheets (PG_TWOFIVE after Plastic Love, PG_TECHNO after YMO, PG_DIMBALLAD the
 * diminished ballad, PG_WALKDOWN a laid-back boogie). Each with its progression (CPB_PROG) */
static uint8_t cp_style;
void gl_citypop_style(int b) { cp_style = (uint8_t)(b < 0 ? 0 : b > 3 ? 3 : b); }   /* 0 A, 1 B, 2 C, 3 D */
static const uint8_t CPB_PROG[8] = {17, 10, 18, 20, 14, 19, 15, 16};
/* city pop's C take (gl_citypop_style 2): A's keys and progressions, soulful leads phrasing as the
 * noir side's do (the phrase engine, its manners 8 on: breaths, emphasis vibrato late on the long
 * tones, the Rhodes answering, the arc over the track), between A's and B's tempos; the Seq, the
 * brass swell and the DX7's piano gone for a sax, a trumpet, a harmonica (the Ribbon as a reed),
 * a cello, vibes; the Funk bass on one */
static const recipe CPC[8] = {
	/* the royal road, a tenor sax keeping its hook, a Rhodes answering; the boogie soft, the round bass; E, 96 */
	{"Shibuya, 5 PM", {GV_KIT, GV_BASS, GV_RHODES, GV_SAX},
	 {{40, 40, 35, 50, 0, 8, 50, 15, 56}, {35, 30, 80, 50, 0, 12, 50, 25, 50},
	  {35, 40, 70, 50, 15, 45, 58, 35, 60}, {45, 30, 75, 50, 25, 50, 42, 55, 60}},
	 {76, 30, 50, 50, 4, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {44, 0, 0, 0}, 0},
	/* the Just the Two of Us progression, a soft trumpet late at night, a Rhodes answering; downtempo drums, the upright; D-flat, 90 */
	{"Night Cruising", {GV_KIT, GV_UPRIGHT, GV_RHODES, GV_TRUMPET},
	 {{35, 40, 35, 50, 0, 10, 50, 15, 54}, {30, 30, 85, 50, 0, 18, 50, 10, 100},
	  {35, 40, 70, 50, 15, 45, 58, 35, 60}, {45, 30, 75, 50, 30, 50, 45, 20, 62}},
	 {70, 30, 50, 50, 1, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {16, 0, 0, 0}, 0},
	/* the coast, a harmonica singing over it, a Rhodes; the boogie soft, the round bass; A, 100 */
	{"Coastline Drive", {GV_KIT, GV_BASS, GV_RHODES, GV_RIBBON},
	 {{40, 40, 35, 50, 0, 8, 50, 15, 56}, {35, 30, 80, 50, 0, 12, 50, 25, 50},
	  {35, 40, 70, 50, 15, 45, 58, 35, 60}, {45, 40, 60, 50, 35, 55, 45, 90, 75}},
	 {80, 30, 50, 50, 9, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {44, 0, 0, 0}, 0},
	/* the Dorian vamp, a breathy tenor, a Rhodes answering, the one Funk bass played soft; C-sharp Dorian, 96 */
	{"Midnight Platform", {GV_KIT, GV_FUNK, GV_RHODES, GV_SAX},
	 {{40, 40, 35, 50, 0, 8, 50, 15, 56}, {35, 35, 40, 50, 0, 8, 50, 15, 60},
	  {35, 40, 70, 50, 15, 45, 58, 35, 60}, {45, 30, 75, 50, 25, 50, 42, 65, 60}},
	 {76, 30, 50, 50, 1, 1, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {44, 0, 0, 0}, 0},
	/* the ballad (its minor iv), vibes in phrases with their hook, a Rhodes in place of the DX7's piano, answering; slow drums, the round bass; F, 80 */
	{"Summer Letter", {GV_KIT, GV_BASS, GV_RHODES, GV_VIBES},
	 {{45, 40, 40, 50, 0, 10, 50, 15, 62}, {40, 30, 80, 50, 0, 15, 50, 25, 60},
	  {35, 40, 70, 50, 15, 45, 58, 35, 60}, {45, 30, 75, 50, 30, 50, 42, 50, 80}},
	 {60, 30, 50, 48, 5, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {16, 0, 0, 0}, 0},
	/* the turnaround, a soft open trumpet and a cello answering it below; downtempo drums, the upright; B-flat, 90 */
	{"Pool Light", {GV_KIT, GV_UPRIGHT, GV_TRUMPET, GV_CELLO},
	 {{35, 40, 35, 50, 0, 10, 50, 15, 54}, {30, 30, 85, 50, 0, 18, 50, 10, 100},
	  {45, 30, 75, 50, 30, 50, 45, 0, 62}, {30, 30, 80, 50, 15, 50, 60, 30, 56}},
	 {70, 30, 50, 50, 10, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {16, 0, 0, 0}, 0},
	/* the fall, a cello singing the lead, a Rhodes answering; the boogie soft, the round bass sliding
	 * between its roots (a fretless's glide, in place of the pizzicato); G, 100 */
	{"Tokyo Weekend", {GV_KIT, GV_BASS, GV_RHODES, GV_CELLO},
	 {{40, 40, 35, 50, 0, 8, 50, 15, 56}, {40, 30, 75, 50, 0, 12, 50, 45, 52},
	  {35, 40, 70, 50, 15, 45, 58, 35, 60}, {40, 30, 80, 50, 25, 50, 55, 30, 58}},
	 {80, 30, 50, 50, 7, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {44, 0, 0, 0}, 0},
	/* the minor circle, a harmonica in the rain, a Rhodes; downtempo drums, the round bass; A minor, 88 */
	{"Last Train Glow", {GV_KIT, GV_BASS, GV_RHODES, GV_RIBBON},
	 {{35, 40, 35, 50, 0, 10, 50, 15, 54}, {35, 30, 80, 50, 0, 12, 50, 25, 50},
	  {35, 40, 70, 50, 15, 45, 58, 35, 60}, {45, 40, 60, 50, 35, 55, 45, 90, 75}},
	 {68, 30, 50, 50, 9, 5, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {16, 0, 0, 0}, 0},
};
/* city pop's D take (gl_citypop_style 3): C's songs, keys, tempos and leads, played less on the
 * grid: the leads in sixteenths (dotted values, runs, turns, pickups, starts off the beat), each a
 * steady touch behind the beat and slurred; the chords pushed ahead of the bar now and then, the
 * bass and the Rhodes playing the push; the bass a fretless's lines (sliding, a vibrato on a held
 * note), the Rhodes comping off the beat; the Kit's D groove (ghosts, sixteenth hats with a lilt, the
 * backbeat laid back); in the middle of each track a bar or two of 7/8, 5/4 or 3/4 */
#define KD {40, 40, 35, 50, 0, 8, 50, 15, 56}       /* (the Kit, as C's: soft) */
#define BD {45, 30, 70, 50, 0, 10, 50, 25, 43}       /* (the fretless; 4 dB under C's round bass, as it plays more) */
#define RD {40, 40, 70, 50, 15, 45, 58, 35, 58}      /* (the Rhodes, comping) */
static const recipe CPD[8] = {
	{"Shibuya, 5 PM", {GV_KIT, GV_BASS, GV_RHODES, GV_SAX},
	 {KD, BD, RD, {45, 30, 75, 50, 25, 50, 42, 55, 60}},
	 {76, 30, 50, 50, 4, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Night Cruising", {GV_KIT, GV_BASS, GV_RHODES, GV_TRUMPET},
	 {KD, BD, RD, {45, 30, 75, 50, 30, 50, 45, 20, 62}},
	 {70, 30, 50, 50, 1, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Coastline Drive", {GV_KIT, GV_BASS, GV_RHODES, GV_RIBBON},
	 {KD, BD, RD, {45, 40, 60, 50, 35, 55, 45, 90, 75}},
	 {80, 30, 50, 50, 9, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Midnight Platform", {GV_KIT, GV_BASS, GV_RHODES, GV_SAX},
	 {KD, BD, RD, {45, 30, 75, 50, 25, 50, 42, 65, 60}},
	 {76, 30, 50, 50, 1, 1, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Summer Letter", {GV_KIT, GV_BASS, GV_RHODES, GV_VIBES},
	 {KD, BD, RD, {45, 30, 75, 50, 30, 50, 42, 50, 80}},
	 {60, 30, 50, 48, 5, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Pool Light", {GV_KIT, GV_BASS, GV_TRUMPET, GV_CELLO},
	 {KD, BD, {45, 30, 75, 50, 30, 50, 45, 0, 62}, {30, 30, 80, 50, 15, 50, 60, 30, 68}},
	 {70, 30, 50, 50, 10, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Tokyo Weekend", {GV_KIT, GV_BASS, GV_RHODES, GV_CELLO},
	 {KD, BD, RD, {40, 30, 80, 50, 25, 50, 55, 30, 58}},
	 {80, 30, 50, 50, 7, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Last Train Glow", {GV_KIT, GV_BASS, GV_RHODES, GV_RIBBON},
	 {KD, BD, RD, {45, 40, 60, 50, 35, 55, 45, 90, 75}},
	 {68, 30, 50, 50, 9, 5, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
};
#undef KD
#undef BD
#undef RD
/* City Pop II's B (gl_cp2_style 1): sit back. The same songs and chords, slower (8 to 10 bpm), the
 * voices varied: a clean electric guitar (broken chords, a muted chop, answers), a Prophet-style
 * polysynth (held chords, voice-led, a brassy swell into a chorus, a solo voice answering), the Rhodes
 * held far back or played muted, brushes and the upright on half of them; the noir side's space
 * between phrases and its conversation (the answer on the next beat, under the lead's last note);
 * verses in half time on the Kit, its adventure in a bridge and a break; the tempo giving a little into
 * the bridge's end and at the close */
#define BR2 {45, 30, 55, 50, 0, 25, 52, 45, 56}     /* (brushes) */
#define UP2 {30, 30, 85, 50, 0, 18, 50, 10, 100}    /* (the upright) */
#define GT2 {40, 45, 50, 50, 25, 35, 62, 40, 60}    /* (the guitar, right of centre) */
#define PR2 {40, 35, 60, 50, 15, 50, 40, 40, 52}    /* (the Prophet, left of centre) */
#define KB2 {40, 40, 35, 50, 0, 8, 50, 15, 56}      /* (the Kit, soft) */
#define BB2 {40, 30, 70, 50, 0, 10, 50, 25, 43}     /* (the round bass) */
static const recipe CP2B[8] = {
	{"Neon Postcard", {GV_KIT, GV_BASS, GV_GUITAR, GV_SAX},
	 {KB2, BB2, GT2, {45, 30, 75, 50, 25, 50, 42, 55, 76}},
	 {76, 30, 50, 50, 9, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Seaside Overpass", {GV_BRUSH, GV_UPRIGHT, GV_PROPHET, GV_RIBBON},
	 {BR2, UP2, PR2, {45, 40, 60, 50, 35, 55, 45, 90, 75}},
	 {78, 30, 50, 50, 5, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {0, 0, 0, 0}, 0},
	{"Umbrella Season", {GV_BRUSH, GV_BASS, GV_RHODES, GV_TRUMPET},
	 {BR2, {35, 30, 75, 50, 0, 12, 50, 25, 43}, {35, 35, 80, 50, 15, 45, 58, 35, 58}, {45, 30, 75, 50, 30, 50, 45, 0, 78}},
	 {58, 30, 52, 48, 3, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {0, 0, 0, 0}, 0},
	{"Glass Elevator", {GV_KIT, GV_UPRIGHT, GV_PROPHET, GV_VIBES},
	 {KB2, UP2, PR2, {45, 30, 75, 50, 30, 50, 42, 50, 80}},
	 {68, 30, 50, 48, 2, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Midnight Arcade", {GV_KIT, GV_UPRIGHT, GV_PROPHET, GV_RIBBON},
	 {{45, 45, 35, 50, 0, 8, 50, 15, 56}, UP2, {45, 50, 45, 50, 15, 45, 40, 50, 54}, {45, 55, 60, 50, 35, 50, 45, 20, 72}},
	 {84, 30, 50, 52, 0, 5, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Harbor at Seven", {GV_BRUSH, GV_BASS, GV_GUITAR, GV_CELLO},
	 {BR2, BB2, GT2, {40, 30, 80, 50, 25, 50, 55, 30, 73}},
	 {70, 30, 50, 50, 7, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {0, 0, 0, 0}, 0},
	{"Mirrorball Weekend", {GV_KIT, GV_BASS, GV_GUITAR, GV_SAX},
	 {{50, 45, 35, 50, 0, 8, 50, 15, 58}, {50, 35, 60, 50, 0, 8, 50, 25, 43}, {45, 50, 40, 50, 20, 30, 62, 45, 60}, {45, 35, 70, 50, 25, 45, 42, 60, 76}},
	 {92, 30, 50, 52, 4, 1, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {48, 0, 0, 0}, 0},
	{"Afterglow, Last Stop", {GV_BRUSH, GV_UPRIGHT, GV_RHODES, GV_TRUMPET},
	 {BR2, UP2, {40, 30, 40, 50, 20, 40, 58, 25, 62}, {45, 30, 75, 50, 30, 55, 45, 70, 78}},
	 {56, 30, 52, 48, 9, 5, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {0, 0, 0, 0}, 0},
};
/* City Pop II's C (gl_cp2_style 2): drifts and moments. Its recipes are the moments' lineup (the Kit,
 * the bass, the comping voice, the lead); the drifts swap in brushes and the Prophet (F2C_SW) */
#define RHM {40, 30, 45, 50, 20, 40, 58, 25, 62}    /* (the Rhodes, muted) */
static const recipe CP2C[8] = {
	{"Neon Postcard", {GV_KIT, GV_BASS, GV_GUITAR, GV_SAX},
	 {KB2, BB2, GT2, {45, 30, 75, 50, 30, 50, 42, 55, 76}},
	 {76, 30, 52, 50, 9, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Seaside Overpass", {GV_KIT, GV_UPRIGHT, GV_RHODES, GV_RIBBON},
	 {KB2, UP2, RHM, {45, 40, 60, 50, 40, 55, 45, 90, 75}},
	 {78, 30, 52, 50, 5, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Umbrella Season", {GV_KIT, GV_BASS, GV_RHODES, GV_TRUMPET},
	 {KB2, {35, 30, 75, 50, 0, 12, 50, 25, 43}, {35, 35, 80, 50, 15, 45, 58, 35, 58}, {45, 30, 75, 50, 35, 50, 45, 0, 78}},
	 {58, 30, 54, 48, 3, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {16, 0, 0, 0}, 0},
	{"Glass Elevator", {GV_KIT, GV_UPRIGHT, GV_GUITAR, GV_VIBES},
	 {KB2, UP2, GT2, {45, 30, 75, 50, 35, 50, 42, 50, 80}},
	 {68, 30, 52, 48, 2, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Midnight Arcade", {GV_KIT, GV_BASS, GV_RHODES, GV_RIBBON},
	 {{45, 45, 35, 50, 0, 8, 50, 15, 56}, BB2, RHM, {45, 55, 60, 50, 40, 50, 45, 20, 72}},
	 {84, 30, 52, 52, 0, 5, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Harbor at Seven", {GV_KIT, GV_BASS, GV_GUITAR, GV_CELLO},
	 {KB2, BB2, GT2, {40, 30, 80, 50, 30, 50, 55, 30, 73}},
	 {70, 30, 52, 50, 7, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {52, 0, 0, 0}, 0},
	{"Mirrorball Weekend", {GV_KIT, GV_BASS, GV_GUITAR, GV_SAX},
	 {{50, 45, 35, 50, 0, 8, 50, 15, 58}, {50, 35, 60, 50, 0, 8, 50, 25, 43}, {45, 50, 40, 50, 20, 30, 62, 45, 60}, {45, 35, 70, 50, 30, 45, 42, 60, 76}},
	 {92, 30, 52, 52, 4, 1, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {48, 0, 0, 0}, 0},
	{"Afterglow, Last Stop", {GV_KIT, GV_UPRIGHT, GV_RHODES, GV_TRUMPET},
	 {KB2, UP2, RHM, {45, 30, 75, 50, 35, 55, 45, 70, 78}},
	 {56, 30, 54, 48, 9, 5, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {16, 0, 0, 0}, 0},
};
#undef RHM
#undef BR2
#undef UP2
#undef GT2
#undef PR2
#undef KB2
#undef BB2
static const recipe CPB[8] = {
	/* after Plastic Love's moves (the 2-5-3-6, the IV7, a borrowed bVII): the boogie laid back, the round bass, a Rhodes, vibes; F, 92 */
	{"Shibuya, 5 PM", {GV_KIT, GV_BASS, GV_RHODES, GV_VIBES},
	 {{35, 40, 35, 50, 0, 8, 50, 15, 56}, {35, 30, 80, 50, 0, 12, 50, 25, 50},
	  {35, 40, 70, 50, 15, 45, 58, 35, 62}, {30, 40, 75, 50, 25, 50, 42, 40, 80}},
	 {72, 30, 45, 50, 5, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {44, 0, 0, 0}, 0},
	/* the Just the Two of Us progression, slower: soft downtempo drums, the upright, the DX7's piano, a sax with room around it; D-flat, 86 */
	{"Night Cruising", {GV_KIT, GV_UPRIGHT, GV_EP, GV_SAX},
	 {{35, 40, 35, 50, 0, 10, 50, 15, 54}, {30, 30, 85, 50, 0, 18, 50, 10, 100},
	  {35, 50, 60, 55, 25, 50, 60, 45, 66}, {30, 35, 75, 50, 30, 50, 42, 35, 56}},
	 {66, 30, 45, 50, 1, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {16, 0, 0, 0}, 0},
	/* after YMO: a rhythm box, a sub bass, the Seq's pentatonic arpeggio and a Glow over bVImaj13, bVII, i; E-flat minor pentatonic, 96 */
	{"Coastline Drive", {GV_PULSE, GV_BASS, GV_SEQ, GV_GLOW},
	 {{40, 40, 30, 50, 0, 8, 50, 70, 62}, {40, 30, 75, 50, 0, 12, 50, 20, 48},
	  {55, 35, 30, 75, 35, 35, 62, 10, 70}, {35, 35, 65, 75, 35, 50, 38, 40, 100}},
	 {76, 30, 42, 50, 3, 7, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {0, 0, 0, 0}, 0},
	/* a laid-back boogie walking down (IVmaj7, iii7, ii9, Imaj9), the one Funk bass, played soft, a Rhodes, a brass swell; C-sharp, 94 */
	{"Midnight Platform", {GV_KIT, GV_FUNK, GV_RHODES, GV_SWELL},
	 {{40, 40, 35, 50, 0, 8, 50, 15, 56}, {35, 35, 40, 50, 0, 8, 50, 15, 60},
	  {40, 40, 65, 50, 15, 45, 58, 35, 62}, {35, 30, 70, 50, 15, 50, 45, 30, 44}},
	 {74, 30, 45, 50, 1, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {44, 0, 0, 0}, 0},
	/* Summer Letter auditioned: the same ballad with brushes for the drums and the upright for the bass; F, 80 */
	{"Summer Letter", {GV_BRUSH, GV_UPRIGHT, GV_EP, GV_VIBES},
	 {{45, 25, 55, 50, 0, 30, 50, 15, 85}, {35, 30, 85, 50, 0, 18, 50, 10, 100},
	  {40, 45, 65, 55, 25, 50, 60, 45, 72}, {45, 40, 70, 50, 25, 45, 42, 40, 76}},
	 {60, 30, 48, 48, 5, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {0, 0, 0, 0}, 0},
	/* the diminished ballad (Imaj7, #i dim7, ii9, V13, iii7, biii dim7, ii9, V7sus): slow drums, the upright, a Rhodes, a soft trumpet; B-flat, 82 */
	{"Pool Light", {GV_KIT, GV_UPRIGHT, GV_RHODES, GV_TRUMPET},
	 {{30, 40, 40, 50, 0, 10, 50, 15, 52}, {30, 30, 85, 50, 0, 18, 50, 10, 100},
	  {35, 40, 70, 50, 15, 45, 58, 35, 62}, {30, 30, 75, 50, 30, 50, 45, 0, 60}},
	 {62, 30, 45, 50, 10, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {16, 0, 0, 0}, 0},
	/* the fall, unhurried: the boogie laid back, a pizzicato bass, the DX7's piano, a brass swell; G, 100 */
	{"Tokyo Weekend", {GV_KIT, GV_PIZZ, GV_EP, GV_SWELL},
	 {{40, 40, 35, 50, 0, 8, 50, 15, 56}, {40, 30, 55, 25, 0, 12, 50, 30, 85},
	  {40, 50, 55, 55, 25, 45, 60, 45, 68}, {35, 30, 70, 50, 15, 50, 55, 30, 44}},
	 {80, 30, 42, 50, 7, 0, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {44, 0, 0, 0}, 0},
	/* the minor circle slower: soft downtempo drums, the round bass, the DX7's piano, a pad; A minor, 84 */
	{"Last Train Glow", {GV_KIT, GV_BASS, GV_EP, GV_PAD},
	 {{35, 40, 35, 50, 0, 10, 50, 15, 54}, {35, 30, 80, 50, 0, 12, 50, 25, 50},
	  {35, 50, 60, 55, 25, 50, 60, 45, 80}, {30, 35, 80, 50, 15, 50, 42, 40, 46}},
	 {64, 30, 45, 50, 9, 5, 20, 35}, {GR_CHAMBER, GS_OCTAVE, 0}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 16, 0, {16, 0, 0, 0}, 0},
};
/* the world pieces as songs (World II, gl_world_style 1): the recipes, their sounds changed where
 * the first take's were too bright or too plain */
static const recipe WM2R[WM_N] = {
	/* Lagos as a song: the guitar darker and softer (its notes leaned on one in four) */
	{"Lagos Ostinato", {GV_KIT, GV_FUNK, GV_GUITAR, GV_SAX},
	 {{70, 50, 40, 50, 0, 15, 50, 30, 60}, {80, 40, 50, 50, 0, 8, 50, 30, 55},
	  {75, 24, 30, 50, 10, 25, 35, 30, 99}, {60, 45, 60, 50, 25, 35, 62, 50, 60}},
	 {88, 30, 40, 50, 2, 1, 15, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Addis as a song: the bass shuffling, the vibes and the trumpet trading */
	{"Addis Chik-Chika", {GV_KIT, GV_FUNK, GV_VIBES, GV_TRUMPET},
	 {{55, 45, 45, 50, 0, 20, 50, 30, 55}, {75, 35, 60, 50, 0, 10, 50, 30, 54},
	  {65, 45, 60, 50, 20, 45, 38, 40, 68}, {60, 40, 70, 50, 25, 45, 62, 60, 51}},
	 {44, 35, 55, 48, 5, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Mbira as a song: the kalimbas dark and shorter, the left thumb leaned on */
	{"Mbira Cycle", {GV_KIT, GV_KALIMBA, GV_KALIMBA, GV_CHOIR},
	 {{50, 50, 40, 50, 0, 20, 50, 30, 71}, {90, 16, 40, 50, 10, 40, 38, 25, 72},
	  {90, 18, 40, 50, 10, 40, 62, 25, 96}, {55, 45, 60, 50, 20, 55, 50, 30, 52}},
	 {80, 30, 60, 50, 7, 4, 20, 30}, {GR_HALL, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Gnawa as a song: the guembri on the Funk bass (its pulls and slaps), a sax for the voice */
	{"Gnawa Lila", {GV_KIT, GV_FUNK, GV_SAX, GV_PERC},
	 {{65, 55, 35, 50, 0, 20, 50, 30, 52}, {85, 40, 55, 50, 0, 12, 50, 40, 55},
	  {60, 35, 60, 50, 20, 45, 50, 40, 55}, {60, 40, 50, 50, 10, 30, 60, 37, 59}},
	 {55, 30, 50, 48, 4, 7, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Sebene as a song: a rumba first, then the sebene; both guitars darker and under the voice */
	{"Sebene", {GV_KIT, GV_FUNK, GV_GUITAR, GV_KOTO},
	 {{70, 55, 40, 50, 0, 15, 50, 30, 65}, {80, 45, 50, 50, 0, 8, 50, 30, 56},
	  {80, 30, 40, 50, 15, 30, 38, 30, 95}, {70, 22, 35, 50, 10, 25, 64, 30, 100}},
	 {98, 30, 40, 50, 4, 0, 15, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Bell & Kora as a song: the kora darker and lower in the mix, its thumb notes leaned on */
	{"Bell & Kora", {GV_KIT, GV_HARP, GV_MARIMBA, GV_PERC},
	 {{60, 55, 40, 50, 0, 20, 50, 30, 52}, {90, 30, 45, 50, 10, 40, 40, 40, 57},
	  {65, 50, 50, 50, 15, 35, 62, 40, 58}, {60, 40, 50, 50, 10, 30, 50, 37, 62}},
	 {62, 30, 55, 50, 5, 3, 20, 30}, {GR_HALL, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Lesnoto as a song: its sounds as they were */
	{"Lesnoto Brass", {GV_KIT, GV_BASS, GV_TRUMPET, GV_SAX},
	 {{60, 50, 40, 50, 0, 20, 50, 30, 55}, {70, 40, 60, 50, 0, 10, 50, 30, 32},
	  {65, 50, 65, 50, 20, 40, 42, 60, 49}, {70, 45, 40, 50, 10, 35, 62, 40, 57}},
	 {55, 30, 55, 48, 7, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 7}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Kopanitsa as a song: three drum patterns, the bass fewer and varied */
	{"Kopanitsa", {GV_KIT, GV_FUNK, GV_ORGAN, GV_SAX},
	 {{70, 55, 35, 50, 0, 15, 50, 30, 56}, {80, 45, 45, 50, 0, 8, 50, 30, 56},
	  {50, 45, 60, 50, 0, 30, 45, 40, 36}, {80, 50, 45, 50, 15, 30, 58, 45, 61}},
	 {100, 25, 40, 50, 2, 0, 15, 30}, {GR_CHAMBER, GS_OCTAVE, 5}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Karsilama as a song: a saz (the koto) for the organ, the guitar through its own fuzz */
	{"Karsilama Fuzz", {GV_KIT, GV_FUNK, GV_KOTO, GV_GUITAR},
	 {{65, 50, 40, 50, 0, 20, 50, 30, 55}, {80, 40, 55, 50, 0, 10, 50, 30, 50},
	  {70, 40, 55, 50, 10, 35, 40, 70, 86}, {70, 45, 55, 50, 30, 40, 60, 40, 70}},
	 {60, 40, 55, 50, 4, 0, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Jhaptal as a song: the santoor (the harp) for the koto, the sarangi (the cello) for the flute */
	{"Jhaptal", {GV_PERC, GV_DRONE, GV_HARP, GV_CELLO},
	 {{70, 45, 50, 50, 5, 25, 50, 62, 74}, {50, 40, 80, 50, 0, 40, 50, 40, 45},
	  {70, 40, 50, 50, 15, 40, 40, 40, 74}, {70, 35, 60, 50, 25, 50, 62, 40, 50}},
	 {45, 30, 60, 48, 1, 0, 20, 30}, {GR_HALL, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Kotekan as a song: the metallophones darker */
	{"Kotekan", {GV_KIT, GV_GONG, GV_VIBES, GV_VIBES},
	 {{60, 55, 35, 50, 0, 20, 50, 30, 54}, {50, 40, 80, 50, 0, 40, 50, 40, 34},
	  {90, 12, 40, 50, 5, 35, 35, 50, 60}, {90, 12, 40, 50, 5, 35, 65, 50, 62}},
	 {90, 25, 60, 50, 2, 0, 15, 30}, {GR_HALL, GS_OCTAVE, 7}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
	/* Chicha as a song: the piano's notes longer, for its held chords */
	{"Chicha Mirage", {GV_KIT, GV_FUNK, GV_EP, GV_GUITAR},
	 {{65, 55, 40, 50, 0, 20, 50, 30, 58}, {75, 40, 55, 50, 0, 10, 50, 30, 53},
	  {70, 45, 50, 50, 10, 30, 38, 40, 48}, {65, 65, 55, 50, 45, 45, 60, 40, 91}},
	 {75, 50, 55, 50, 9, 5, 20, 30}, {GR_CHAMBER, GS_OCTAVE, 6}, {0, 0, 0, 0}, 8, {1, 1, 1, 1}, 12, 0, {0, 0, 0, 0}, 0},
};
#else
void gl_citypop_style(int b) { (void)b; }
#endif
const char *gl_piece_name(int i) { return PIECES[(unsigned)i < GL_NPIECES ? i : 0].name; }

void gl_piece_macro(int i, uint8_t *steps, float *period_s)
{
	const recipe *r = &PIECES[(unsigned)i < GL_NPIECES ? i : 0];
	for (int c = 0; c < GL_NCH; c++)
		steps[c] = r->mac[c] > 4 ? 4 : r->mac[c];
	*period_s = r->mac_s ? (float)r->mac_s : 8.0f;
}

void gl_piece_scene(int i, uint8_t *steps, float *period_s)
{
	const recipe *r = &PIECES[(unsigned)i < GL_NPIECES ? i : 0];
	for (int c = 0; c < GL_NCH; c++)
		steps[c] = r->scene[c] > 4 ? 4 : r->scene[c];
	*period_s = r->scene_s ? (float)r->scene_s : 8.0f;
}

/* The presets' CPU rules (as each piece loads; the CPU test build's heavy pieces are let be):
 * a piece with a heavy voice (Strings, Kit, Super) is not on the Hall (the Chamber instead, about
 * 9 % of the device less); and a piece with a Kit keeps within the budget (gl_cost_est at 68
 * model points, about 88 % of the device): while it is past it, its heaviest companion gives
 * way to a light voice in the same role. A held voice's stand-in (Glow for a pad, swell, strings
 * or super; Tails for a drone) plays long and busy so it still holds the harmony */
#ifndef GL_KIT_RULE
#ifdef GL_TEST_PIECES
#define GL_KIT_RULE 0
#else
#define GL_KIT_RULE 1
#endif
#endif
static uint8_t kit_rule = GL_KIT_RULE;
void gl_kit_rule(int on) { kit_rule = (uint8_t)(on != 0); }
static int heavy_voice(int v) { return v == GV_STRINGS || v == GV_KIT || v == GV_SUPER; }
static int held_voice(int v) { return v == GV_PAD || v == GV_SWELL || v == GV_STRINGS || v == GV_SUPER || v == GV_DRONE; }
static void preset_rules(gl_patch *p)
{
	int kit = 0, heavy = 0;
	for (int c = 0; c < GL_NCH; c++) {
		kit |= p->voice[c] == GV_KIT;
		heavy |= heavy_voice(p->voice[c]);
	}
	if (heavy && p->space[GL_SP_REVERB] == GR_HALL)
		p->space[GL_SP_REVERB] = GR_CHAMBER;
	for (int n = 0; kit && n < 3 && gl_cost_est(p, 0, 0, 0) > 68.0f; n++) {
		/* the heaviest that is not a held voice first (bells, harp, arp, seq, harpsichord: their
		 * stand-ins are close); a held one (whose stand-in only thins it) when none is left */
		int c = -1;
		for (int pass = 0; pass < 2 && c < 0; pass++)
			for (int k = 0; k < GL_NCH; k++)
				if (p->voice[k] != GV_KIT && GL_VCOST[p->voice[k]] > 6 && held_voice(p->voice[k]) == pass &&
				    (c < 0 || GL_VCOST[p->voice[k]] > GL_VCOST[p->voice[c]]))
					c = k;
		if (c < 0)
			break;
		const int v = p->voice[c];
		const int held = held_voice(v);
		p->voice[c] = (uint8_t)(v == GV_BELLS ? GV_MARIMBA : v == GV_HARP ? GV_KALIMBA :
		                        v == GV_ARP || v == GV_SEQ || v == GV_HARPSI ? GV_PIZZ :
		                        v == GV_DRONE ? GV_TAILS : GV_GLOW);
		if (held) {
			p->ch[c][CP_ACTIVITY] = clampf(p->ch[c][CP_ACTIVITY], 0.6f, 1.0f);
			p->ch[c][CP_LENGTH] = clampf(p->ch[c][CP_LENGTH], 0.85f, 1.0f);
		}
		/* and its level toward what it stands in for (a held voice's Glow is 6-12 dB under it,
		 * the Marimba 0-4 under the Bells): +5 and +1.6 dB, at most the fader's top */
		const float up = held ? 1.8f : v == GV_BELLS ? 1.2f : 1.0f;
		p->ch[c][CP_LEVEL] = clampf(p->ch[c][CP_LEVEL] * up, 0.0f, 1.0f);
	}
}
#ifdef GL_DEMO_PIECES
/* (the composer's page: a progression or a scale put on any piece, from the next gl_piece or chord;
 * and the harmony as it stands, for the notes it plays into a piece) */
void gl_prog_force(int n) { prog_force = (uint8_t)((unsigned)n <= 78u ? n : 0); }
void gl_scale_force(int n) { scale_force = (int8_t)(n >= 0 && n <= GL_NXSCALES ? n : -1); mode_cur = -1; }
int gl_harm_info(int k)
{
	switch (k) {
	case 0: return root_pc;
	case 1: return scale_mask;
	case 2: return chord_mask;
	case 3: return mel_mask ? mel_mask : scale_mask;
	case 4: return prog_x ? (int)(prog_i % prog_len()) : -1;
	default: return 0;
	}
}
#endif
void gl_piece(int i, gl_patch *out)
{
	const recipe *r = &PIECES[(unsigned)i < GL_NPIECES ? i : 0];
#ifdef GL_DEMO_PIECES
	if (cp2_b && (unsigned)(i - 163) < 8u)
		r = cp2_c ? &CP2C[i - 163] : &CP2B[i - 163];   /* (City Pop II, its B or C) */
	if (cp_style && (unsigned)(i - 155) < 8u)
		r = cp_style == 3 ? &CPD[i - 155] : cp_style == 2 ? &CPC[i - 155] : &CPB[i - 155];   /* (city pop, version B, C or D) */
	if (wm_v2 && (unsigned)(i - 179) < (unsigned)WM_N)
		r = &WM2R[i - 179];                   /* (the world pieces as songs, World II) */
#endif
#ifdef GL_DEMO_PIECES
	/* (audition: the twelve scale pieces carry their scale, 106 on) */
	scale_x = (unsigned)(i - 106) < GL_NXSCALES ? (uint8_t)(i - 105) : 0;
	/* (and the noir side its progressions, 138 on) */
	prog_x = (unsigned)(i - 138) < 7u ? PIECE_PROG[i - 138] : 0;
	ph_piece = (unsigned)(i - 138) < 7u ? (uint8_t)(i - 137) : 0;
	/* (city pop, 155 on: its progression; a short plate of a room and a lighter echo) */
	if ((unsigned)(i - 155) < 8u) {
		prog_x = cp_style == 1 ? CPB_PROG[i - 155] : (uint8_t)(9 + (i - 155));
		if (cp_style >= 2)
			ph_piece = (uint8_t)(8 + (i - 155));   /* (C, D: the phrase engine's manner, lead and responder) */
	}
	ph_d = cp_style == 3 && (unsigned)(i - 155) < 8u;   /* (D: its phrasing, its clock) */
	/* (City Pop II, 163 on: D's phrasing and clock, its song form, the manners 16 on) */
	cp2_on = (unsigned)(i - 163) < 8u;
	if (cp2_on) {
		cp2_pc = (uint8_t)(i - 163);
		prog_x = F2_SONGS[cp2_pc].p[0];      /* (the intro's progression) */
		cp2_fretless = F2_SONGS[cp2_pc].fl & 1u;
		cp2_disco = (F2_SONGS[cp2_pc].fl >> 1) & 1u;
		cp2_epm = (uint8_t)(cp2_c ? (cp2_pc == 1 || cp2_pc == 4 || cp2_pc == 7) : cp2_b && cp2_pc == 7);   /* (B's last song, C's three: the e-piano muted) */
		if (cp2_b)
			cp2_fretless = (uint8_t)(cp2_pc == 2 || cp2_pc == 5);
		ph_d = 1;
		ph_piece = (uint8_t)((cp2_b ? 24 : 16) + (i - 163));
		f2_reset();
	} else
		for (int c = 0; c < GL_NCH; c++) {
			cp2_g[c] = cp2_gt[c] = 1.0f;
			cp2_mute[c] = 0;
			cp2_thr[c] = 0.0f;
		}
	if (!cp2_on) {
		cp2_tk = cp2_tkt = 1.0f;
		cp2_adv = cp2_epm = 0;
		cp2_wet = cp2_wett = 0.0f;
	}
	/* (C: the master compressor on, a glue under the dynamics; off again for anything else C set it for) */
	if (cp2_on && cp2_c) {
		comp_amt = 0.45f;
		cp2_comp = 1;
	} else if (cp2_comp) {
		comp_amt = 0.0f;
		cp2_comp = 0;
	}
	room_x = (unsigned)(i - 138) < 7u ? room_noir : (unsigned)(i - 163) < 8u && cp2_c ? 0.7f : (unsigned)(i - 155) < 16u ? 0.4f : 1.0f;   /* (City Pop II's C: a longer room to drift into) */
	echo_x = (unsigned)(i - 138) < 7u ? echo_noir : (unsigned)(i - 155) < 16u ? 0.75f : 1.0f;
	esh_pc = (unsigned)(i - 132) < 13u || cp2_on;
	/* (the space pieces, 145 on: a progression, perhaps, and their tide) */
	tide_x = 0;
	if ((unsigned)(i - 145) < 10u) {
		prog_x = PIECE_SPACE[i - 145][0];
		tide_x = PIECE_SPACE[i - 145][1];
	}
	/* (the giallo and girl-group pieces, 171 on: a progression, a manner, their devices, a room and
	 * an echo of their own, a scale) */
	gg_x = gg_f = 0;
	gg_key = 0;
	gg_rounds = gg_chorus = 0;
	if ((unsigned)(i - 171) < 8u) {
		const gg_def *d = &GG[i - 171];
		gg_x = (uint8_t)(i - 170);
		gg_f = d->f;
		prog_x = d->prog;
		ph_piece = (uint8_t)(32 + (i - 171));
		room_x = d->room;
		echo_x = d->echo;
		scale_x = d->scale;
		esh_pc = 0;
		gg_fresh();
	}
	/* (the world pieces, 179 on: their meter, a progression, a scale, a room and an echo) */
	wm_x = 0;
	wm_sf = 0;
	for (int c = 0; c < GL_NCH; c++) {
		wm_fz[c] = 0.0f;
		wm_tone[c] = 1.0f;
	}
	if ((unsigned)(i - 179) < (unsigned)WM_N) {
		const wm_def *d = wm_v2 ? &WM2[i - 179] : &WM[i - 179];
		wm_sf = wm_v2;                        /* (World II: the piece's songs) */
		wm_d = d;
		wm_x = (uint8_t)(i - 178);
		prog_x = d->prog;
		ph_piece = 0;
		ph_d = 0;
		room_x = d->room;
		echo_x = d->echo;
		scale_x = d->scale;
		esh_pc = 0;
		if (wm_sf)
			for (int c = 0; c < GL_NCH; c++)
				if (r->voice[c] == GV_GUITAR && d->fz > 0.0f)
					wm_fz[c] = d->fz;         /* (a guitar's own fuzz) */
		wm_setup();
	} else {
		wm_bar = 16;
		for (int c = 0; c < GL_NCH; c++)
			wm_det[c] = 0.0f;
	}
	/* (the outer album, 191 on: each piece's clock and devices; left, its effects put back) */
	if ((unsigned)(i - 191) < (unsigned)XP_N) {
		tide_x = scale_x = prog_x = ph_piece = ph_d = esh_pc = 0;
		xp_x = (uint8_t)(i - 190);
		xp_setup();
	} else if (xp_x) {
		xp_x = 0;
		xp_leave();
	}
	if (prog_force && !xp_x)
		prog_x = prog_force;                  /* (the composer's progression, on whatever piece) */
#else
	gg_x = gg_f = 0;
	wm_x = 0;
	tide_x = 0;
	scale_x = 0;
	prog_x = 0;
#endif
	for (int c = 0; c < GL_NCH; c++) {
		out->voice[c] = r->voice[c];
		for (int p = 0; p < GL_NCP; p++)
			out->ch[c][p] = (float)r->ch[c][p] * 0.01f;
	}
	for (int p = 0; p < GL_NGP; p++)
		out->g[p] = (float)r->g[p] * 0.01f;
	for (int k = 0; k < 3; k++)
		out->space[k] = r->space[k];
	out->space[3] = r->flags;
	out->space[GL_SP_KIT] = r->ktune;
	for (int c = 0; c < GL_NCH; c++)
		out->chx[c] = r->chx[c];
#ifdef GL_FORCE_REVERB                  /* for measuring each reverb's cost */
	out->space[GL_SP_REVERB] = GL_FORCE_REVERB;
#endif
	out->g[GP_ROOT] = (float)r->g[GP_ROOT] / 11.0f;
	out->g[GP_MODE] = (float)r->g[GP_MODE] / (float)(GL_NMODES - 1);
	if (kit_rule && !gg_x && !wm_x && !xp_x)   /* (the giallo, girl-group, world and outer auditions are let be, as the CPU test's) */
		preset_rules(out);
}

/* main thread: its own generator, so it never races the render's */
static uint32_t rr;
static float rrnd(void)
{
	rr ^= rr << 13;
	rr ^= rr >> 17;
	rr ^= rr << 5;
	return (float)(rr >> 8) * (1.0f / 16777216.0f);
}
static int rrndi(int n) { return (int)(rrnd() * (float)n) % n; }

void gl_randomize(gl_patch *p, uint32_t seed)
{
	rr = seed ? seed : 0x1234567u;
	for (int c = 0; c < GL_NCH; c++) {
		p->ch[c][CP_ACTIVITY] = 0.15f + 0.65f * rrnd();
		p->ch[c][CP_TONE] = 0.1f + 0.7f * rrnd();
		p->ch[c][CP_LENGTH] = 0.15f + 0.8f * rrnd();
		p->ch[c][CP_REGISTER] = (float)(1 + rrndi(3)) * 0.25f;   /* -1..+1 octave */
		p->ch[c][CP_ECHO] = 0.7f * rrnd();
		p->ch[c][CP_VERB] = 0.3f + 0.6f * rrnd();
		p->ch[c][CP_PAN] = 0.2f + 0.6f * rrnd();
		p->ch[c][CP_CHAR] = rrnd();
		p->ch[c][CP_LEVEL] = 0.4f + 0.4f * rrnd();
	}
	p->g[GP_TEMPO] = 0.19f + 0.54f * rrnd();                 /* 39..93 BPM */
	p->g[GP_DELAY] = 0.2f + 0.5f * rrnd();
	p->g[GP_REVERB] = 0.4f + 0.5f * rrnd();
	p->g[GP_FILTER] = 0.5f;                               /* never randomized into silence */
	p->g[GP_ROOT] = (float)rrndi(12) / 11.0f;
	p->g[GP_MODE] = (float)rrndi(GL_NMODES) / (float)(GL_NMODES - 1);
	p->g[GP_DRIFT] = 0.1f + 0.6f * rrnd();
	p->g[GP_MOTION] = 0.2f + 0.6f * rrnd();
	}

#ifdef GL_HOST_TUNE
#include "../../quadrants/tune_glag2.h"
#endif

/* v19: harbor 0001, Lesnoto Brass: the Glag engine (glag/, MIT, from the Lesnoto Brass remake
 * kit) playing World Rhythms' preset 7, seed 4258188276, exactly as the kit's render.js plays it
 * (the same start calls, volume 0.8, the page's level 0.944 faded in over 0.05 s), but looping:
 * when the 128th cycle has passed, the play starts again from its first step with the echo and
 * the reverb left ringing (gl_fresh_keep), so the seam is on a downbeat and nothing stops.
 *
 * The time rocker (asked): divided, the tempo slows by its factor (75 BPM at x1; the Tempo
 * control down to its 20 BPM, the clock past it); multiplied, from x1.41, the play murks, more at
 * every step to x8: more echo and reverb, a low-pass closing and wandering, distortion (dirty
 * tails, then overdrive, then fuzz, XOR crush in bursts at the top), the echo thrown and held,
 * the tape head repeating, and beat repeats of the last fraction of a pulse. */
#include <string.h>
#include "ll_glag.h"
#include "../glag/glag_engine.h"

#define LG_RING 32768u                       /* the beat repeat's memory, 0.68 s (a power of 2) */

static gl_patch base, now;
static int16_t pcm[2 * 48];
static float fq[2 * 48];
static int fq_n, fq_i;
static double gain, gain_t;                  /* 10^((-24 - -23.5) / 20), in double as render.js */
static float t_aim = 1.0f, t_cur = 1.0f, trim = 1.0f;
static int cheb_ok = 1;             /* the Chebyshev on the tails only on the way up from x1 */
static float k_wild, lfo;
static uint32_t rng = 0x9e3779b9u, blocks, rounds, posted_at;
static int last_cyc, last_pul, pulse_len = 9750, since_pulse;
static int looping, playing = 1;
static int hold_left, head_left, xor_left;   /* pulses left of an echo throw, a head repeat, crush */
static int dist_now = -1;                    /* the distortion: type * 64 + amount * 4 + where */
static float ring[2][LG_RING];
static uint32_t rw;
static int st_left, st_len, st_pos, st_from;  /* a beat repeat: samples left, its slice, where */

static float rnd(void)
{
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return (float)(rng >> 8) * (1.0f / 16777216.0f);
}
/* log2 without libm: the octaves counted, then a cubic on [1, 2) (error under 0.01) */
static float lg2(float x)
{
	float o = 0.0f;
	while (x >= 2.0f) {
		x *= 0.5f;
		o += 1.0f;
	}
	while (x < 1.0f) {
		x *= 2.0f;
		o -= 1.0f;
	}
	const float u = x - 1.0f;
	return o + u * (1.4426950f - u * (0.7213475f - u * 0.2787f));
}
static float sqrtf_(float x)
{
	float y = x > 1.0f ? x : 1.0f;
	for (int i = 0; i < 8; i++)
		y = 0.5f * (y + x / y);
	return x > 0.0f ? y : 0.0f;
}
/* decibels to a gain, for -30..0 dB: 2^(dB / 6.0206) by octaves and a cubic */
static float p2db(float db)
{
	float e = db * (1.0f / 6.0206f), g = 1.0f;
	while (e < 0.0f) {
		e += 1.0f;
		g *= 0.5f;
	}
	return g * (1.0f + e * (0.6931472f + e * (0.2402265f + e * 0.0666f)));
}
static float clamp01(float x) { return x < 0.0f ? 0.0f : x > 1.0f ? 1.0f : x; }

static void macros(void)
{
	uint8_t st[4];
	float per;
	gl_piece_macro(LG_PIECE, st, &per);
	for (int c = 0; c < GL_NCH; c++)
		gl_macro(c, (float)st[c] / 4.0f, per);
}

void lg_start(void)
{
	/* render.js: lab_init(1); lab_phrase_style(2); lab_key_hold(1); lab_piece(185, seed);
	 * lab_keep(0); lab_song(0); lab_volume(0.8) */
	gl_init(1);
	gl_phrase_style(2);
	gl_world(GW_KEY_HOLD, 1.0f);
	gl_piece(LG_PIECE, &base);
	now = base;
	gl_post_patch(&now);
	gl_fresh(LG_SEED);
	macros();
	gl_play(1);
	playing = 1;
	gl_midi_keep(0);
	gl_world(GW_SONG, 0.0f);
	gl_ext_tk = 1.0f;
	gl_dist(0, 0, 0);
	dist_now = 0;
	cheb_ok = 1;
	fq_n = fq_i = 0;
	gain = 0.0;
	gain_t = 0.94406087628592338;
	t_cur = t_aim;
	k_wild = lfo = 0.0f;
	blocks = rounds = posted_at = 0;
	last_cyc = 0;
	last_pul = -1;
	since_pulse = 0;
	hold_left = head_left = xor_left = 0;
	st_left = 0;
	looping = 0;
	rw = 0;
	memset(ring, 0, sizeof ring);
}

void lg_play(int on)
{
	if ((on != 0) != playing) {
		playing = on != 0;
		gl_play(playing);
	}
}

void lg_time(float t) { t_aim = t < 0.1f ? 0.1f : t > 8.0f ? 8.0f : t; }

float lg_info(int k)
{
	switch (k) {
	case 0: return (float)gl_wm_info(2);
	case 1: return (float)gl_wm_info(0);
	case 2: return (float)rounds;
	default: return gl_tempo_bpm(now.g[GP_TEMPO]) * gl_ext_tk;
	}
}

/* each millisecond: the rocker glided (in octaves, about a second a step), the patch it asks for */
static void steer(void)
{
	const float d = t_aim / t_cur;
	if (d > 1.0005f || d < 0.9995f)
		t_cur *= d > 1.0f ? (d > 1.0035f ? 1.0035f : d) : (d < 0.9965f ? 0.9965f : d);
	else
		t_cur = t_aim;
	/* how wild: 0 below x1.41, 1/6 there, 1 at x8 (log2 t / 3) */
	k_wild = t_cur < 1.38f ? 0.0f : clamp01(lg2(t_cur) * (1.0f / 3.0f));
	/* the distortion and the echo's build-up add up to 8 dB by x8: taken back, k^1.5 */
	trim = p2db(-7.5f * k_wild * sqrtf_(k_wild));
	lfo += 0.00006f;                         /* (the low-pass's wander, 17 s round) */
	lfo -= lfo >= 1.0f ? 1.0f : 0.0f;
	gl_patch p = base;
	if (t_cur < 0.999f) {
		const float bpm = gl_tempo_bpm(base.g[GP_TEMPO]) * t_cur;
		p.g[GP_TEMPO] = clamp01((bpm - 20.0f) * 0.01f);
		gl_ext_tk = bpm / gl_tempo_bpm(p.g[GP_TEMPO]);
	} else
		gl_ext_tk = 1.0f;
	const float k = k_wild;
	if (k > 0.0f) {
		const float w = lfo < 0.5f ? 4.0f * lfo * (1.0f - lfo) * 2.0f - 1.0f : 1.0f - 8.0f * (lfo - 0.5f) * (1.0f - lfo);
		p.g[GP_DELAY] = clamp01(base.g[GP_DELAY] + (0.85f - base.g[GP_DELAY]) * k);
		p.g[GP_REVERB] = clamp01(base.g[GP_REVERB] + (0.9f - base.g[GP_REVERB]) * k);
		p.g[GP_FILTER] = clamp01(0.45f - 0.33f * k + 0.07f * k * w);   /* (under 0.47 the low-pass) */
	}
	/* posted when it changed, at most every 10 ms (the Tempo control: any change) */
	if (memcmp(&p, &now, sizeof p) != 0 && (blocks - posted_at >= 10u || p.g[GP_TEMPO] != now.g[GP_TEMPO])) {
		now = p;
		gl_post_patch(&now);
		posted_at = blocks;
	}
	int type = 0, amt = 0, post = 0;
	cheb_ok = k <= 0.0f ? 1 : k >= 0.34f ? 0 : cheb_ok;
	if (k > 0.0f) {
		amt = 1 + (int)(k * 3.99f);
		if (xor_left > 0) {
			type = GD_XOR;                   /* a cycle crushed, everything */
			amt = 3;
			post = 1;
		} else if (k < 0.34f && cheb_ok) {
			type = GD_CHEBYSHEV;             /* the tails dirty, the instruments clean */
			post = 2;
		} else if (k < 0.34f) {
			type = GD_OVERDRIVE;             /* (coming down from wild: the Chebyshev on a full
			                                    reverb bursts to -7.6 dBFS, so the instruments instead) */
			amt = 1;
		} else
			type = k < 0.67f ? GD_OVERDRIVE : GD_FUZZ;   /* on the instruments, into the echo */
	}
	const int dist = type * 64 + amt * 4 + post;
	if (dist != dist_now) {
		dist_now = dist;
		gl_dist(type, amt, post);
	}
}

/* at each new pulse of the 7/8 (3+2+2): the throws, the head, the crush, the beat repeats */
static void on_pulse(int cyc_new)
{
	const float k = k_wild;
	if (hold_left > 0 && --hold_left == 0)
		gl_perform(GF_HOLD_ECHO, 0.0f);
	if (head_left > 0 && --head_left == 0)
		gl_perform(GF_HEAD, 0.0f);
	if (xor_left > 0)
		xor_left--;
	if (k <= 0.0f) {
		if (hold_left)
			gl_perform(GF_HOLD_ECHO, 0.0f);
		if (head_left)
			gl_perform(GF_HEAD, 0.0f);
		hold_left = head_left = xor_left = 0;
		return;
	}
	if (cyc_new) {
		if (!hold_left && k > 0.2f && rnd() < 0.1f + 0.35f * k) {   /* an echo thrown and held */
			gl_perform(GF_HOLD_ECHO, 1.0f);
			hold_left = rnd() < 0.5f ? 3 : 7;
		}
		if (!head_left && k > 0.55f && rnd() < 0.3f * k) {          /* the tape head repeating */
			gl_perform(GF_HEAD, 1.0f);
			head_left = 2 + (int)(rnd() * 5.0f);
		}
		if (!xor_left && k > 0.9f && rnd() < 0.25f)
			xor_left = 7;                                             /* a cycle crushed */
	}
	/* a beat repeat: the last half, quarter or eighth of a pulse, two to six times */
	if (!st_left && k > 0.35f && rnd() < 0.05f * (k - 0.35f) / 0.65f + 0.01f * k) {
		static const int DIV[3] = {2, 4, 8};
		int L = pulse_len / DIV[(int)(rnd() * 2.999f)];
		if (L < 480)
			L = 480;
		if (L > (int)LG_RING / 2)
			L = (int)LG_RING / 2;
		int reps = 2 + (int)(rnd() * 4.999f);
		if (L * reps > 24000)
			reps = 24000 / L > 1 ? 24000 / L : 2;
		st_len = L;
		st_pos = 0;
		st_left = L * reps;
		st_from = (int)((rw - (uint32_t)L) & (LG_RING - 1u));
	}
}

static void block(void)
{
	steer();
	gl_render(pcm, 48, 0.8f);
	blocks++;
	const int cyc = gl_wm_info(2), pul = gl_wm_info(0);
	if (cyc < LG_CYCLES)
		looping = 0;
	else if (!looping) {                     /* round again, the tails ringing on */
		looping = 1;                         /* (taken at the next render: once) */
		gl_fresh_keep(LG_SEED);
		macros();
		gl_play(playing);
		rounds++;
	}
	since_pulse += 48;
	if (pul != last_pul) {
		if (last_pul >= 0 && since_pulse > 960 && since_pulse < 200000)
			pulse_len = since_pulse;
		since_pulse = 0;
		on_pulse(cyc != last_cyc);
		last_pul = pul;
		last_cyc = cyc;
	}
	for (int i = 0; i < 96; i++)
		fq[i] = (float)pcm[i] * (1.0f / 32768.0f);
	fq_n = 48;
	fq_i = 0;
}

void lg_render(float *l, float *r, int n)
{
	const double gs = 0.94406087628592338 / (0.05 * 48000.0);
	for (int i = 0; i < n; i++) {
		if (fq_i >= fq_n)
			block();
		float a = fq[2 * fq_i], b = fq[2 * fq_i + 1];
		fq_i++;
		if (gain != gain_t)
			gain = gain < gain_t ? (gain + gs < gain_t ? gain + gs : gain_t) : gain_t;
		a = (float)((double)a * gain);       /* (as render.js: in double, then to float) */
		b = (float)((double)b * gain);
		if (k_wild > 0.0f) {                 /* (the murk's level held: -7.5 dB at x8) */
			a *= trim;
			b *= trim;
		}
		ring[0][rw & (LG_RING - 1u)] = a;
		ring[1][rw & (LG_RING - 1u)] = b;
		rw++;
		if (st_left > 0) {
			/* the slice, 2 ms fades at its ends, into and out of the live play */
			const int j = (st_from + st_pos) & (int)(LG_RING - 1u);
			const int e = st_pos < st_len - st_pos ? st_pos : st_len - st_pos;
			const float f = e < 96 ? (float)e / 96.0f : 1.0f;
			const float fo = st_left < 96 ? (float)st_left / 96.0f : 1.0f;
			const float x = f * fo;
			a = a * (1.0f - fo) + ring[0][j] * x;
			b = b * (1.0f - fo) + ring[1][j] * x;
			if (++st_pos >= st_len)
				st_pos = 0;
			st_left--;
		}
		l[i] = a;
		r[i] = b;
	}
}

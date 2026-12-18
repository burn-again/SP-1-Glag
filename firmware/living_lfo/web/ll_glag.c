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
 * the tape head repeating, and beat repeats of the last fraction of a pulse.
 *
 * v20: no distortion below x2.83 (the Chebyshev on the tails crackled like vinyl), no head
 * repeats or XOR crush, and the beat repeats moved to the start of the chain: they take the dry
 * instruments and the echo and reverb sends inside the engine (gl_ext_pre, 24 kHz), before the
 * distortion, the filter and the effects, with 2 ms crossfades at every splice. */
#include <string.h>
#include "ll_glag.h"
#include "../glag/glag_engine.h"

#ifdef LL_LEAN
#define LG_RING 2048u                        /* (lean: 85 ms, 16 KB; a slice is an eighth of a pulse at most, so only pulses past 0.65 s are clamped) */
#else
#define LG_RING 4096u                        /* the stutter's memory, 0.17 s at 24 kHz (a power of 2) */
#endif
#define LG_XF 48                             /* its crossfades, 2 ms at 24 kHz */

static gl_patch base, now;
static int16_t pcm[2 * 48];
static float fq[2 * 48];
static int fq_n, fq_i;
static float gain, gain_t;                   /* 10^((-24 - -23.5) / 20) (v22: in float; render.js used double, 7 times the cost here) */
static float t_aim = 1.0f, t_cur = 1.0f, trim = 1.0f;
static float k_wild, lfo;
static uint32_t rng = 0x9e3779b9u, blocks, rounds, posted_at;
static int last_cyc, last_pul, pulse_len = 9750, since_pulse;
static int looping, playing = 1;
static int hold_left, head_left, xor_left;   /* pulses left of an echo throw, a head repeat, crush */
static int dist_now = -1;
/* the lean build (LL_LEAN): every harbor plays through Glag's space. wgt is harbor 0001's weight:
 * its instruments' level, and how much of its patch, wildness and stutter hold; away from it the
 * harbor's own echo and reverb amounts, tempo and echo length (lg_space) */
static float wgt = 1.0f, sp_d = 0.3f, sp_r = 0.5f, sp_bpm = 75.0f;
static int sp_echo = -1;
/* v22, the device's shape: away from 0001 the harbor's notes are played by Glag's own voices,
 * its four channels under MIDI with the harbor's patch (lg_away_patch); 0001's piece rests */
static int away_on, midi_mode;
static gl_patch away;
void lg_away_patch(const void *hp)
{
	away_on = hp != 0;
	if (hp)
		away = *(const gl_patch *)hp;
}
int lg_midi_mode(void) { return midi_mode; }
void lg_midi(int ch, int note, int vel) { gl_midi_note(ch, note, vel); }
void (*lg_feed)(float *hl, float *hr, float *e, float *v, int n) = 0;
void lg_weight(float w)
{
	wgt = w < 0.0f ? 0.0f : w > 1.0f ? 1.0f : w;
	/* (v22: with Glag's voices away, 0001's own fade out to halfway, then the harbor's at full) */
	gl_inst_fade(!away_on ? wgt : wgt >= 0.5f ? 2.0f * (wgt - 0.5f) : 1.0f);
}
void lg_space(float d, float r, float bpm, int echo) { sp_d = d; sp_r = r; sp_bpm = bpm; sp_echo = echo; }                    /* the distortion: type * 64 + amount * 4 + where */
static int16_t ring[4][LG_RING];             /* dry left, dry right, echo send, reverb send */
static float ring_g = 4096.0f;               /* (int16 at 1/8 full scale: headroom for the sum) */
static uint32_t rw;
static int st_left, st_len, st_pos, st_from, st_in;   /* a stutter: samples left, its slice, where, its way in */

static void pre(float *hl, float *hr, float *e, float *v, int n);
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
	gl_ext_pre = pre;
#ifdef LL_DEVICE
	gl_cpu_opts(1, 4);                       /* (device: the room at 24 kHz, the control every 4th block) */
#endif
	dist_now = 0;
	fq_n = fq_i = 0;
	gain = 0.0f;
	gain_t = 0.94406087f;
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
	st_left = st_in = 0;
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
	k_wild *= wgt;                           /* (lean: the wildness is 0001's alone) */
	trim = p2db(-7.5f * k_wild * sqrtf_(k_wild));
	gl_patch p = base;
	if (wgt < 0.999f) {                      /* (lean: the harbor's own space, blended) */
		p.g[GP_DELAY] = base.g[GP_DELAY] * wgt + sp_d * (1.0f - wgt);
		p.g[GP_REVERB] = base.g[GP_REVERB] * wgt + sp_r * (1.0f - wgt);
		if (wgt < 0.5f) {
			p.g[GP_TEMPO] = clamp01((sp_bpm - 20.0f) * 0.01f);
			if (sp_echo >= 0)
				p.space[GL_SP_ECHO] = (uint8_t)sp_echo;
		}
	}
	{
		const int mm = away_on && wgt < 0.5f;
		if (mm) {                            /* (the harbor's voices and channels; the space as above) */
			memcpy(p.voice, away.voice, sizeof p.voice);
			memcpy(p.ch, away.ch, sizeof p.ch);
			memcpy(p.chx, away.chx, sizeof p.chx);
		}
#ifdef LL_DEVICE
		p.space[GL_SP_REVERB] = GR_CHAMBER;  /* (device: the cheaper room; no reverse swells) */
		p.space[GL_SP_FLAGS] &= (uint8_t)~GL_FLAG_REVERSE;
#endif
		if (mm != midi_mode) {
			midi_mode = mm;
			gl_midi_keep(mm ? 0xF : 0);
		}
	}
	if (t_cur < 0.999f && wgt >= 0.5f) {
		const float bpm = gl_tempo_bpm(base.g[GP_TEMPO]) * t_cur;
		p.g[GP_TEMPO] = clamp01((bpm - 20.0f) * 0.01f);
		gl_ext_tk = bpm / gl_tempo_bpm(p.g[GP_TEMPO]);
	} else
		gl_ext_tk = 1.0f;
	const float k = k_wild;
	if (k > 0.0f) {
		const float w = lfo < 0.5f ? 4.0f * lfo * (1.0f - lfo) * 2.0f - 1.0f : 1.0f - 8.0f * (lfo - 0.5f) * (1.0f - lfo);
		p.g[GP_DELAY] = clamp01(p.g[GP_DELAY] + (0.85f - p.g[GP_DELAY]) * k);
		p.g[GP_REVERB] = clamp01(p.g[GP_REVERB] + (0.9f - p.g[GP_REVERB]) * k);
		p.g[GP_FILTER] = clamp01(0.45f - 0.33f * k + 0.07f * k * w);   /* (under 0.47 the low-pass) */
	}
	/* posted when it changed, at most every 10 ms (the Tempo control: any change) */
	if (memcmp(&p, &now, sizeof p) != 0 && (blocks - posted_at >= 10u || p.g[GP_TEMPO] != now.g[GP_TEMPO])) {
		now = p;
		gl_post_patch(&now);
		posted_at = blocks;
	}
	int type = 0, amt = 0, post = 0;
	if (k > 0.0f) {
		amt = 1 + (int)(k * 3.99f);
		if (k < 0.34f)
			amt = 0;                         /* (v20: x1.41 and x2 clean; the Chebyshev crackled) */
		else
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
	}
	/* a stutter: the last quarter or eighth of a pulse (a sixteenth of the pulse at the top), two
	 * to six times, taken before the effects (24 kHz) */
	if (!st_left && k > 0.35f && rnd() < 0.05f * (k - 0.35f) / 0.65f + 0.01f * k) {
		static const int DIV[3] = {4, 8, 16};
		int L = pulse_len / 2 / DIV[(int)(rnd() * (k > 0.8f ? 2.999f : 1.999f))];
		if (L < 4 * LG_XF)
			L = 4 * LG_XF;
		if (L > (int)LG_RING - 2 * LG_XF)
			L = (int)LG_RING - 2 * LG_XF;
		int reps = 2 + (int)(rnd() * 4.999f);
		if (L * reps > 12000)
			reps = 12000 / L > 1 ? 12000 / L : 2;
		st_len = L;
		st_pos = 0;
		st_in = 0;
		st_left = L * reps;
		st_from = (int)((rw - (uint32_t)L) & (LG_RING - 1u));
	}
}

static int16_t to16(float x)
{
	x *= ring_g;
	return (int16_t)(x > 32767.0f ? 32767.0f : x < -32767.0f ? -32767.0f : x);
}
/* the stutter, inside the engine before the distortion and the effects: the dry pair and the two
 * sends kept 0.17 s; while it plays, the slice loops, each turn crossfaded into the next over its
 * last 2 ms, the way in and out crossfaded with the live play over 2 ms. Nothing is written while
 * it plays (the slice stays whole). */
static void pre(float *hl, float *hr, float *e, float *v, int n)
{
	float *x[4] = {hl, hr, e, v};
	const float ig = 1.0f / ring_g;
	if (lg_feed)                             /* (lean: the other harbors in, before the stutter) */
		lg_feed(hl, hr, e, v, n);
	if (midi_mode && st_left <= 0)           /* (v22: away from 0001 no stutter: the ring not kept) */
		return;
	for (int i = 0; i < n; i++) {
		if (st_left <= 0) {
			const uint32_t w = rw & (LG_RING - 1u);
			for (int c = 0; c < 4; c++)
				ring[c][w] = to16(x[c][i]);
			rw++;
			continue;
		}
		const int L = st_len, p = st_pos;
		const int j = (st_from + p) & (int)(LG_RING - 1u);
		float g1 = 1.0f, g2 = 0.0f;
		int j2 = j;
		if (p >= L - LG_XF) {                /* the turn's end into the slice's start */
			g2 = (float)(p - (L - LG_XF)) * (1.0f / LG_XF);
			g1 = 1.0f - g2;
			j2 = (st_from + p - (L - LG_XF)) & (int)(LG_RING - 1u);
		}
		const float fi = st_in < LG_XF ? (float)st_in * (1.0f / LG_XF) : 1.0f;
		const float fo = st_left < LG_XF ? (float)st_left * (1.0f / LG_XF) : 1.0f;
		const float m = fi * fo;
		for (int c = 0; c < 4; c++) {
			const float s = ((float)ring[c][j] * g1 + (float)ring[c][j2] * g2) * ig;
			x[c][i] = x[c][i] * (1.0f - m) + s * m;
		}
		st_in++;
		st_pos = p + 1 >= L ? LG_XF : p + 1;
		if (--st_left == 0)
			rw = 0;                          /* (the memory starts afresh) */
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
	const float gs = 0.94406087f / (0.05f * 48000.0f);
	for (int i = 0; i < n; i++) {
		if (fq_i >= fq_n)
			block();
		float a = fq[2 * fq_i], b = fq[2 * fq_i + 1];
		fq_i++;
		if (gain != gain_t)
			gain = gain < gain_t ? (gain + gs < gain_t ? gain + gs : gain_t) : gain_t;
		a *= gain;
		b *= gain;
		if (k_wild > 0.0f) {                 /* (the murk's level held: -7.5 dB at x8) */
			a *= trim;
			b *= trim;
		}
		l[i] = a;
		r[i] = b;
	}
}

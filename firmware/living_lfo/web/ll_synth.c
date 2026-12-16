/* SPDX-License-Identifier: MIT
 * Living LFO: the browser page's sound (see ll_synth.h). 48 kHz, stereo, float, no libm.
 *
 *   drone      F1 Body: three chord tones of detuned saws (1-7 each, by "detune") and a sub
 *              sine, through a low/band/high-pass morph; chopped by CHOP events
 *   arp        F2 Notes: four voices (bass, pluck, bell, high bell), two-operator FM plus a
 *              little saw, each through its own morph filter that opens with the note
 *   brightness F3: the morph (low-pass, band-pass, high-pass) and the cutoff with it
 *   space      F4: wind (band-passed noise), crackle, and an eight-line feedback delay reverb
 *
 * Everything follows the engine's live parameters after each tick, smoothed every 1 ms.
 */
#include "ll_synth.h"

#define SUB 48              /* control sub-block: 1 ms */
#define NSLOT 16            /* arp notes and crackles sounding at once */
#define PADT 3              /* drone chord tones */
#define PADV 7              /* detuned saws per tone */

static inline float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float absf(float x) { return x < 0.0f ? -x : x; }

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

static float mtof(float n) { return 440.0f * p2((n - 69.0f) * (1.0f / 12.0f)); }

static uint32_t rng = 0x1234567u;
static inline float noise(void)
{
	rng ^= rng << 13;
	rng ^= rng >> 17;
	rng ^= rng << 5;
	return (float)(int32_t)rng * (1.0f / 2147483648.0f);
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

/* ---- the state-variable filter (topology-preserving): low, band and high-pass at once ---- */
typedef struct { float a1, a2, a3, k; } svf_c;
typedef struct { float ic1, ic2; } svf_s;

static void svf_set(svf_c *c, float fc, float k)
{
	fc = clampf(fc, 20.0f, 16000.0f);
	const float t = fc * (0.5f / (float)LS_SR);          /* pi fc / fs, in turns */
	const float g = ll_sin_turns(t) / ll_sin_turns(0.25f - t);
	c->k = k;
	c->a1 = 1.0f / (1.0f + g * (g + k));
	c->a2 = g * c->a1;
	c->a3 = g * c->a2;
}

/* one sample; returns the morph of the three (band-pass normalised to unity at its peak) */
static inline float svf_run(svf_s *s, const svf_c *c, float x, float glp, float gbp, float ghp)
{
	const float v3 = x - s->ic2;
	const float v1 = c->a1 * s->ic1 + c->a2 * v3;
	const float v2 = s->ic2 + c->a2 * s->ic1 + c->a3 * v3;
	s->ic1 = 2.0f * v1 - s->ic1;
	s->ic2 = 2.0f * v2 - s->ic2;
	return glp * v2 + gbp * c->k * v1 + ghp * (x - c->k * v1 - v2);
}

/* ---- notes and crackles ---- */
typedef struct {
	int on, crackle, voice;
	float ph, pm, inc, ratio, idx_t, sawm, bright;
	float env, att, dec;
	int attn;
	float amp, gl, gr;
	svf_c fc;
	svf_s fs;
	float hz;                    /* crackle: the high-pass's last input */
	float f0;                    /* the note's frequency, Hz: its filter follows it */
	uint32_t age;
} slot;

/* per voice: modulator ratio, FM index, saw amount, cutoff multiplier, pan (-1..1) */
static const float V_RATIO[LL_NV] = {1.0f, 2.0f, 3.0f, 3.5f};
static const float V_INDEX[LL_NV] = {0.8f, 1.2f, 1.6f, 2.2f};
static const float V_SAW[LL_NV] = {0.20f, 0.35f, 0.22f, 0.10f};
static const float V_BRIGHT[LL_NV] = {0.8f, 1.0f, 1.2f, 1.4f};
static const float V_PAN[LL_NV] = {0.0f, -0.45f, 0.45f, 0.15f};

static slot sl[NSLOT];
static uint32_t age;

/* ---- live parameters, smoothed ---- */
static float tgt[LL_NP], cur[LL_NP];
static float play_t, play_s;
static float vol_t = 0.7f, vol_s = 0.7f;
static int subpos;

/* drone */
static float pad_ft[PADT], pad_f[PADT], sub_ft, sub_f;
static float pad_ph[PADT][PADV], sub_ph;
static float pad_inc[PADT][PADV], pad_wl[PADT][PADV], pad_wr[PADT][PADV], sub_inc;
static svf_c pad_c;
static svf_s pad_sl, pad_sr;
static int chop_n;
static float gate;
static const float PAD_TONE[PADT] = {1.0f, 0.7f, 0.45f};
static const int PAD_DEG[PADT] = {-7, -3, 2};          /* root, fifth, third (chord degrees) */
/* detuned saws, centre out: cents and pan */
static const float PAD_CENTS[PADV] = {0.0f, -9.0f, 9.0f, -17.0f, 17.0f, -26.0f, 26.0f};
static const float PAD_PAN[PADV] = {0.0f, -0.5f, 0.5f, 0.8f, -0.8f, -0.3f, 0.3f};

/* wind */
static svf_c wind_c;
static svf_s wind_sl, wind_sr;

/* shared filter state: the morph's three gains (high-pass with a little make-up, since it
 * takes the fundamental away), and the cutoff: absolute for the wind, and for the drone and
 * the notes a multiple of their own pitch, from 0.7x (dark) through 2.5x to 4x (thin) */
static float fc_base, key_track = 1.0f, g_lp, g_bp, g_hp;

/* ---- the reverb: four allpass diffusers into an eight-line feedback delay network ---- */
#define AP_N 4
static const int AP_LEN[AP_N] = {155, 117, 413, 302};
static float ap_buf[155 + 117 + 413 + 302];
static int ap_pos[AP_N];
static const int FDN_LEN[8] = {2203, 2459, 2687, 2953, 3191, 3449, 3709, 3967};
static float fdn_buf[2203 + 2459 + 2687 + 2953 + 3191 + 3449 + 3709 + 3967];
static int fdn_pos[8];
static float fdn_lp[8], fdn_g[8], fdn_damp;
static float wet_g, dry_g;

/* output */
static float dcx[2], dcy[2], level;

static void pan_gains(float pan, float *l, float *r)
{
	const float a = (clampf(pan, -1.0f, 1.0f) + 1.0f) * 0.125f;   /* 0..1/4 turn */
	*l = ll_sin_turns(a + 0.25f);
	*r = ll_sin_turns(a);
}

void ls_init(uint32_t seed)
{
	uint8_t *z;
#define ZERO(x) do { z = (uint8_t *)&(x); for (unsigned i_ = 0; i_ < sizeof(x); i_++) z[i_] = 0; } while (0)
	ZERO(sl);
	ZERO(pad_ph);
	ZERO(ap_buf);
	ZERO(fdn_buf);
	ZERO(ap_pos);
	ZERO(fdn_pos);
	ZERO(fdn_lp);
	ZERO(pad_sl);
	ZERO(pad_sr);
	ZERO(wind_sl);
	ZERO(wind_sr);
	ZERO(dcx);
	ZERO(dcy);
#undef ZERO
	rng = seed ? seed : 0x1234567u;
	for (int t = 0; t < PADT; t++)
		for (int j = 0; j < PADV; j++)
			pad_ph[t][j] = (noise() + 1.0f) * 0.5f;
	for (int k = 0; k < LL_NP; k++)
		tgt[k] = cur[k] = 0.0f;
	tgt[LP_DETUNE] = cur[LP_DETUNE] = 1.0f;
	tgt[LP_DECAY] = cur[LP_DECAY] = 1.0f;
	for (int t = 0; t < PADT; t++)
		pad_f[t] = pad_ft[t] = 0.0f;
	sub_f = sub_ft = 0.0f;
	play_t = play_s = 0.0f;
	chop_n = 0;
	gate = 1.0f;
	subpos = 0;
	age = 0;
	level = 0.0f;
}

void ls_volume(float v) { vol_t = clampf(v, 0.0f, 1.0f); }
float ls_level(void) { return level; }

void ls_control(const ll_engine *e)
{
	const ll_out *o = &e->out;
	for (int k = 0; k < LL_NP; k++)
		tgt[k] = o->p[k];
	play_t = o->playing ? 1.0f : 0.0f;
	for (int t = 0; t < PADT; t++) {
		pad_ft[t] = mtof((float)ll_midi(e, o->chord + PAD_DEG[t]));
		if (pad_f[t] == 0.0f)
			pad_f[t] = pad_ft[t];
	}
	sub_ft = mtof((float)ll_midi(e, o->chord - 14));
	if (sub_f == 0.0f)
		sub_f = sub_ft;
}

void ls_event(const ll_event *ev)
{
	if (ev->type == LL_EV_CHOP) {
		chop_n = (int)(ev->length * (float)LS_SR);
		return;
	}
	if (ev->type != LL_EV_NOTE && ev->type != LL_EV_CRACKLE)
		return;
	const int n = (ev->type == LL_EV_NOTE && ev->note2 >= 0) ? 2 : 1;
	for (int d = 0; d < n; d++) {
		/* a free slot, else the quietest */
		int best = 0;
		float bq = 1e9f;
		for (int i = 0; i < NSLOT; i++) {
			/* (one just started, still in its attack, is never taken) */
			const float q = !sl[i].on ? -1.0f : sl[i].attn > 0 ? 1e6f : sl[i].env * sl[i].amp;
			if (q < bq) {
				bq = q;
				best = i;
			}
		}
		slot *s = &sl[best];
		const int v = ev->voice & 3;
		s->on = 1;
		s->age = age++;
		s->voice = v;
		s->fs.ic1 = s->fs.ic2 = 0.0f;
		s->hz = 0.0f;
		s->env = 0.0f;
		/* the decay: "length" is when it has fallen to about -17 dB */
		const float tau = clampf(0.5f * ev->length, 0.006f, 12.0f);
		s->dec = 1.0f - 1.0f / (tau * (float)LS_SR);
		if (ev->type == LL_EV_CRACKLE) {
			s->crackle = 1;
			s->attn = 0;
			s->env = 1.0f;
			s->amp = 0.2f * ev->vel;
			pan_gains(noise(), &s->gl, &s->gr);
			continue;
		}
		s->crackle = 0;
		const float f = mtof((float)(d ? ev->note2 : ev->note));
		s->f0 = f;
		s->inc = f * (1.0f / (float)LS_SR);
		s->ph = 0.0f;
		s->pm = 0.0f;
		s->ratio = V_RATIO[v];
		s->idx_t = V_INDEX[v] * (1.0f / 6.2831853f);
		s->sawm = V_SAW[v];
		s->bright = V_BRIGHT[v];
		s->attn = 96 + (v == 0 ? 96 : 0);                /* 2 ms (the bass 4 ms) */
		s->att = 1.0f / (float)s->attn;
		const float vel = ev->vel * ev->vel;
		s->amp = 0.7f * vel * (d ? 0.65f : 1.0f) * (ev->flags & LL_EVF_UNISON ? 0.45f : 1.0f);
		pan_gains(V_PAN[v] + (d ? -0.2f * V_PAN[v] : 0.0f), &s->gl, &s->gr);
		svf_set(&s->fc, f * key_track * s->bright, 1.0f);
	}
}

/* once a millisecond: smoothing, coefficients, glides */
static void control(void)
{
	for (int k = 0; k < LL_NP; k++)
		cur[k] += (tgt[k] - cur[k]) * 0.08f;
	play_s += (play_t - play_s) * 0.004f;               /* about 0.25 s fade on PLAY */
	vol_s += (vol_t - vol_s) * 0.05f;

	const float morph = clampf(cur[LP_MORPH], 0.0f, 1.0f);
	const float res = clampf(cur[LP_RES], 0.0f, 1.0f);
	fc_base = 150.0f * p2(5.0f * morph);                /* 150 Hz dark .. 4.8 kHz thin */
	ll_morph_gains(morph, &g_lp, &g_bp, &g_hp);
	g_hp *= 1.8f;
	key_track = p2(-0.5f + 2.5f * morph);

	/* drone: tones glide to the chord; the detune sets how many saws sound, smoothly */
	for (int t = 0; t < PADT; t++)
		pad_f[t] += (pad_ft[t] - pad_f[t]) * 0.005f;
	sub_f += (sub_ft - sub_f) * 0.005f;
	const float det = clampf(cur[LP_DETUNE], 1.0f, 7.0f);
	float wsum = 0.0f, wv[PADV];
	for (int j = 0; j < PADV; j++) {
		wv[j] = clampf(det - (float)j, 0.0f, 1.0f);
		wsum += wv[j];
	}
	const float norm = 1.0f / (1.0f + 0.5f * (wsum - 1.0f));   /* more saws, a little louder */
	for (int t = 0; t < PADT; t++)
		for (int j = 0; j < PADV; j++) {
			float l, r;
			pan_gains(PAD_PAN[j], &l, &r);
			const float w = wv[j] * PAD_TONE[t] * norm;
			pad_wl[t][j] = w * l;
			pad_wr[t][j] = w * r;
			pad_inc[t][j] = pad_f[t] * p2(PAD_CENTS[j] * (1.0f / 1200.0f)) * (1.0f / (float)LS_SR);
		}
	sub_inc = sub_f * (1.0f / (float)LS_SR);
	svf_set(&pad_c, pad_f[0] * p2(1.0f + 5.0f * morph), 2.0f - 1.3f * res);

	/* wind: band-passed noise, its centre on the morph (the sweep moves it) */
	svf_set(&wind_c, fc_base * 1.6f, 1.3f - 0.9f * res);

	/* notes: each filter opens with its note */
	const float k = 2.0f - 1.85f * res;
	for (int i = 0; i < NSLOT; i++) {
		slot *s = &sl[i];
		if (!s->on || s->crackle)
			continue;
		const float open = s->voice == 0 ? 0.8f + 1.2f * s->env : 0.6f + 2.4f * s->env;
		svf_set(&s->fc, s->f0 * key_track * s->bright * open, k);
	}

	/* reverb: the decay time and wet level from Space's reverb mix */
	const float verb = clampf(cur[LP_REVERB], 0.0f, 1.0f);
	const float rt = 1.2f + 9.0f * verb;                /* RT60, seconds */
	for (int i = 0; i < 8; i++)
		fdn_g[i] = p2(-9.9657843f * (float)FDN_LEN[i] / (rt * (float)LS_SR));
	fdn_damp = 0.15f + 0.6f * morph;                    /* a dark space for dark harbors */
	wet_g = 0.9f * verb;
	dry_g = 1.0f - 0.45f * verb;
}

void ls_render(float *L, float *R, int n)
{
	for (int i = 0; i < n; i++) {
		if (subpos == 0)
			control();
		subpos = subpos + 1 == SUB ? 0 : subpos + 1;

		float l = 0.0f, r = 0.0f, send = 0.0f;

		/* drone */
		const float body = clampf(cur[LP_BODY], 0.0f, 1.0f) * play_s;
		gate += ((chop_n > 0 ? 0.0f : 1.0f) - gate) * 0.01f;
		if (chop_n > 0)
			chop_n--;
		if (body > 0.0005f) {
			float pl = 0.0f, pr = 0.0f;
			for (int t = 0; t < PADT; t++)
				for (int j = 0; j < PADV; j++) {
					if (pad_wl[t][j] == 0.0f && pad_wr[t][j] == 0.0f)
						continue;
					float ph = pad_ph[t][j] + pad_inc[t][j];
					if (ph >= 1.0f)
						ph -= 1.0f;
					pad_ph[t][j] = ph;
					const float v = saw(ph, pad_inc[t][j]);
					pl += v * pad_wl[t][j];
					pr += v * pad_wr[t][j];
				}
			sub_ph += sub_inc;
			if (sub_ph >= 1.0f)
				sub_ph -= 1.0f;
			const float sb = 0.6f * ll_sin_turns(sub_ph);
			const float a = body * gate * 0.12f;
			const float dl = (svf_run(&pad_sl, &pad_c, pl, g_lp, g_bp, g_hp) + sb) * a;
			const float dr = (svf_run(&pad_sr, &pad_c, pr, g_lp, g_bp, g_hp) + sb) * a;
			l += dl;
			r += dr;
			send += 0.5f * (dl + dr);
		}

		/* wind */
		const float wind = clampf(cur[LP_NOISE], 0.0f, 1.0f) * play_s;
		if (wind > 0.0005f) {
			const float a = wind * 0.3f;
			const float wl = svf_run(&wind_sl, &wind_c, noise(), 0.0f, 1.0f, 0.0f) * a;
			const float wr = svf_run(&wind_sr, &wind_c, noise(), 0.0f, 1.0f, 0.0f) * a;
			l += wl;
			r += wr;
			send += 0.3f * (wl + wr);
		}

		/* notes and crackles */
		for (int k = 0; k < NSLOT; k++) {
			slot *s = &sl[k];
			if (!s->on)
				continue;
			if (s->attn > 0) {
				s->env += s->att;
				s->attn--;
			} else {
				s->env *= s->dec;
				if (s->env < 0.0001f) {
					s->on = 0;
					continue;
				}
			}
			float y;
			if (s->crackle) {
				const float x = noise();
				y = (x - s->hz) * s->env * s->amp;
				s->hz = x;
				send += 1.5f * y;
			} else {
				float ph = s->ph + s->inc, pm = s->pm + s->inc * s->ratio;
				if (ph >= 1.0f)
					ph -= 1.0f;
				pm -= (float)(int)pm;
				s->ph = ph;
				s->pm = pm;
				const float fm = ll_sin_turns(ph + s->idx_t * s->env * ll_sin_turns(pm));
				const float x = fm + s->sawm * (saw(ph, s->inc) - fm);
				y = svf_run(&s->fs, &s->fc, x, g_lp, g_bp, g_hp) * s->env * s->amp;
				send += y;
			}
			l += y * s->gl;
			r += y * s->gr;
		}

		/* reverb */
		float x = send * 0.35f;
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
		for (int h = 1; h < 8; h <<= 1)                 /* Hadamard: every line feeds all */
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

		/* out: DC blocked, the volume, a soft limit */
		const float in2[2] = {l, r};
		float o2[2];
		for (int c = 0; c < 2; c++) {
			dcy[c] = in2[c] - dcx[c] + 0.9987f * dcy[c];
			dcx[c] = in2[c];
			float v = dcy[c] * vol_s * 1.4f;
			if (v > 1.0f)
				v = 1.0f;
			else if (v < -1.0f)
				v = -1.0f;
			o2[c] = v * (1.5f - 0.5f * v * v);
			const float av = absf(o2[c]);
			level = av > level ? av : level * 0.99995f;
		}
		L[i] = o2[0];
		R[i] = o2[1];
	}
}

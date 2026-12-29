/* SPDX-License-Identifier: MIT
 * ls24.h: slim copies of v23's effects and of its notes: 24 samples at 24 kHz a call, written for the SP-1's Cortex-M4F. Weighed by cpu/, heard through
 * lt_slim.h on the tuner's page.
 *
 * lat: samples by which the caller hands the block on late (the page does, by one block); taken off the delays, so that nothing moves. */
#ifndef LS24_H
#define LS24_H
#include <stdint.h>
#define B24 24
#ifndef S24_RET_E                       /* (the page: what still rings follows the dials) */
#define S24_RET_E(c, x) (x)
#define S24_RET_V(c, x) (x)
#endif
static inline float s24_abs(float x) { return x < 0.0f ? -x : x; }
static inline float s24_a2(float a) { return 1.0f - (1.0f - a) * (1.0f - a); }  /* a one-pole's step at 48 kHz, at 24 */

/* ---- a note: two single cycles of 256 (and the first again), one turning into the next; q its phase ---- */
static void s24_note(float *restrict o, uint32_t *q, uint32_t inc, const int16_t *restrict a, const int16_t *restrict b, float ga, float gb, float da, float db)
{
	uint32_t p = *q;
	for (int i = 0; i < B24; i++) {
		const uint32_t k = p >> 24;
		const float f = (float)(p >> 8 & 0xFFFFu) * (1.0f / 65536.0f), x = (float)a[k], y = (float)b[k];
		o[i] = ga * (x + f * ((float)a[k + 1] - x)) + gb * (y + f * ((float)b[k + 1] - y));
		ga += da;
		gb += db;
		p += inc;
	}
	*q = p;
}
/* the pad's: a tone's two, a little apart in pitch, each into its own sum (w: how loud, 2^28 is 1; the sums are 16 times the cycle's) */
static void s24_pair(int32_t *restrict A, int32_t *restrict B, uint32_t *q, uint32_t d0, uint32_t d1, const int16_t *restrict a, int32_t w)
{
	uint32_t p = q[0], r = q[1];
	for (int i = 0; i < B24; i++) {
		const int16_t *u = a + (p >> 24), *v = a + (r >> 24);
		const int32_t x = u[0], y = v[0], e = x * 256 + (u[1] - x) * (int32_t)(p >> 16 & 255u), f = y * 256 + (v[1] - y) * (int32_t)(r >> 16 & 255u);
		A[i] += (int32_t)((int64_t)e * w >> 32);
		B[i] += (int32_t)((int64_t)f * w >> 32);
		p += d0;
		r += d1;
	}
	q[0] = p;
	q[1] = r;
}

/* ---- chorus: two taps swaying 4..12 ms, a quarter cycle apart ---- */
#define S24_CHO 512
typedef struct { float b[2][S24_CHO], ph; int w; } s24_cho;
static void s24_chorus(s24_cho *s, const float *S, const float *il, const float *ir, float *ol, float *or_, int lat)
{
	const float *in[2] = {il, ir};
	float *out[2] = {ol, or_};
	const float p1 = s->ph + 0.45f * (float)B24 * (1.0f / 24000.0f);
	const int w = s->w;
	for (int c = 0; c < 2; c++) {
		const float a = s->ph + 0.25f * (float)c, b = p1 + 0.25f * (float)c;
		const float d0 = (0.008f + 0.004f * S[(int)(a * 4096.0f) & 4095]) * 24000.0f - (float)lat, d1 = (0.008f + 0.004f * S[(int)(b * 4096.0f) & 4095]) * 24000.0f - (float)lat;
		float *b_ = s->b[c];
		for (int i = 0; i < B24; i++)
			b_[(w + i) & (S24_CHO - 1)] = in[c][i];
		float p = (float)(w + S24_CHO) - d0;
		const float dp = 1.0f - (d1 - d0) * (1.0f / (float)B24);
		for (int i = 0; i < B24; i++) {
			const int k = (int)p;
			const float f = p - (float)k, x = b_[k & (S24_CHO - 1)];
			out[c][i] = x + f * (b_[(k + 1) & (S24_CHO - 1)] - x);
			p += dp;
		}
	}
	s->ph = p1 >= 1.0f ? p1 - 1.0f : p1;
	s->w = (w + B24) & (S24_CHO - 1);
}
/* Glag's shared chorus, the Juno's (glag_engine.c, shared_chorus: a triangle sweeping two taps opposite ways, one signal in), as it is there */
typedef struct { float b[512], hp, ph; uint32_t w; } s24_juno;
static void s24_juno_run(s24_juno *s, const float *il, const float *ir, float *ol, float *or_)
{
	const float lo = 40.0f, span = 110.0f;
	const float t0 = s->ph < 0.5f ? 4.0f * s->ph - 1.0f : 3.0f - 4.0f * s->ph;
	s->ph += 0.6f * (float)B24 / 24000.0f;
	s->ph -= s->ph >= 1.0f ? 1.0f : 0.0f;
	const float t1 = s->ph < 0.5f ? 4.0f * s->ph - 1.0f : 3.0f - 4.0f * s->ph, dd = span * 0.5f * (t1 - t0) * (1.0f / (float)B24);
	float dl = lo + span * (0.5f + 0.5f * t0), dr = lo + span * (0.5f - 0.5f * t0);
	for (int i = 0; i < B24; i++) {
		const float x = 0.7f * (il[i] + ir[i]);
		s->hp += 0.039f * (x - s->hp);
		s->b[s->w] = x - s->hp;
		const float pl = (float)(s->w + 512u) - dl, pr = (float)(s->w + 512u) - dr;
		const int a = (int)pl, b = (int)pr;
		const float fl = pl - (float)a, fr = pr - (float)b, a0 = s->b[a & 511], a1 = s->b[(a + 1) & 511], b0 = s->b[b & 511], b1 = s->b[(b + 1) & 511];
		ol[i] = a0 + fl * (a1 - a0);
		or_[i] = b0 + fr * (b1 - b0);
		dl += dd;
		dr -= dd;
		s->w = (s->w + 1u) & 511u;
	}
}

/* ---- to 12 kHz and back, for the echo and the room: both are dark ---- */
#define B12 12
static void s24_down(float *restrict h, const float *restrict in, float *restrict o)
{
	float w[6 + B24];
	for (int i = 0; i < 6; i++)
		w[i] = h[i];
	for (int i = 0; i < B24; i++)
		w[6 + i] = in[i];
	for (int i = 0; i < B12; i++) {
		const float *a = w + 2 * i;
		o[i] = 0.5f * a[3] + 0.28125f * (a[2] + a[4]) - 0.03125f * (a[0] + a[6]);
	}
	for (int i = 0; i < 6; i++)
		h[i] = w[B24 + i];
}
static void s24_up(float *restrict h, const float *restrict in, float *restrict o)
{
	float a = h[0], b = h[1], c = h[2];
	for (int i = 0; i < B12; i++) {
		const float d = in[i];
		o[2 * i] = b;
		o[2 * i + 1] = 0.5625f * (b + c) - 0.0625f * (a + d);
		a = b;
		b = c;
		c = d;
	}
	h[0] = a;
	h[1] = b;
	h[2] = c;
}

/* ---- echo: ping-pong, darkened and saturated in the loop; its tape 1.36 s at 12 kHz, 16 bits a sample: the 64 KB of Glag's ---- */
#define S24_DLY 16384
typedef struct { int16_t b[2][S24_DLY]; float lp[2], hp[2], len, hd[6], hu[2][3]; int w; } s24_dly;
static inline float s24_sat(float x)
{
	x = x < -3.0f ? -3.0f : x > 3.0f ? 3.0f : x;
	return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
/* len where its time is going, in samples at 12 kHz; a, h the low-pass's and the high-pass's step at 12 kHz */
static void s24_echo(s24_dly *s, const float *in, float *ol, float *or_, float len, float fb, float pp, float a, float h, int lat)
{
	float n_[B12], o0[B12], o1[B12];
	s24_down(s->hd, in, n_);
	const float d0 = s->len;
	float d1 = d0 + (len - d0) * 0.00288f;
	d1 = d1 < 40.0f ? 40.0f : d1 > (float)(S24_DLY - 64) ? (float)(S24_DLY - 64) : d1;
	const int w = s->w;
	float p = (float)(w + S24_DLY) - d0 + 0.5f * (float)lat + 3.5f;
	const float dp = 1.0f - (d1 - d0) * (1.0f / (float)B12), q = 1.0f - pp;
	float l0 = s->lp[0], l1 = s->lp[1], h0 = s->hp[0], h1 = s->hp[1];
	for (int i = 0; i < B12; i++) {
		const int k = (int)p, k0 = k & (S24_DLY - 1), k1 = (k + 1) & (S24_DLY - 1);
		const float f = p - (float)k, x0 = (float)s->b[0][k0], x1 = (float)s->b[1][k0];
		const float x = S24_RET_E(0, (x0 + f * ((float)s->b[0][k1] - x0)) * (1.0f / 24000.0f)), y = S24_RET_E(1, (x1 + f * ((float)s->b[1][k1] - x1)) * (1.0f / 24000.0f));
		const float fl = fb * (pp * y + q * x) + n_[i], fr = fb * (pp * x + q * y) + q * n_[i];
		l0 += a * (fl - l0);
		l1 += a * (fr - l1);
		h0 += h * (l0 - h0);
		h1 += h * (l1 - h1);
		const int j = (w + i) & (S24_DLY - 1);
		s->b[0][j] = (int16_t)(int)(s24_sat(l0 - h0) * 24000.0f);
		s->b[1][j] = (int16_t)(int)(s24_sat(l1 - h1) * 24000.0f);
		o0[i] = x;
		o1[i] = y;
		p += dp;
	}
	s24_up(s->hu[0], o0, ol);
	s24_up(s->hu[1], o1, or_);
	s->lp[0] = l0; s->lp[1] = l1; s->hp[0] = h0; s->hp[1] = h1;
	s->len = d1;
	s->w = (w + B12) & (S24_DLY - 1);
}

/* ---- room: a pre-delay, four allpass diffusers, an eight-line feedback delay network, as v23's, at 12 kHz: the 33 KB of Glag's ---- */
#define S24_PRE 2048
#define S24_AP (39 + 29 + 103 + 75)
static const uint16_t S24_LEN[8] = {551, 613, 673, 739, 797, 863, 929, 991}, S24_APL[4] = {39, 29, 103, 75};
#define S24_FDN (551 + 613 + 673 + 739 + 797 + 863 + 929 + 991)
typedef struct { float pre[S24_PRE], ap[S24_AP], b[S24_FDN], lp[8], hd[6], hu[2][3]; int w, apw[4], at[8]; } s24_fdn;
/* pre in samples, damp a step, g a line's own gain: all at 12 kHz */
static void s24_room(s24_fdn *s, const float *in, float *ol, float *or_, float pre, const float *g, float damp, int lat)
{
	float x[B12], y[8][B12], o0[B12], o1[B12];
	const int w = s->w;
	s24_down(s->hd, in, x);
	for (int i = 0; i < B12; i++)
		s->pre[(w + i) & (S24_PRE - 1)] = 0.35f * x[i];
	{
		int d = (int)pre - lat / 2 - 3;
		d = d < 0 ? 0 : d;
		for (int i = 0; i < B12; i++)
			x[i] = s->pre[(w + i - d) & (S24_PRE - 1)];
	}
	s->w = (w + B12) & (S24_PRE - 1);
	float *b = s->ap;
	for (int a = 0; a < 4; a++) {
		int p = s->apw[a];
		const int n = S24_APL[a];
		if (p + B12 < n) {                       /* (no wrap in this block: nearly always) */
			float *q = b + p;
			for (int i = 0; i < B12; i++) {
				const float d = q[i], v = x[i] + 0.65f * d;
				q[i] = v;
				x[i] = d - 0.65f * v;
			}
			p += B12;
		} else
		for (int i = 0; i < B12; i++) {
			const float d = b[p], v = x[i] + 0.65f * d;
			b[p] = v;
			x[i] = d - 0.65f * v;
			if (++p == n)
				p = 0;
		}
		s->apw[a] = p;
		b += n;
	}
	/* (a line's block out, darkened: y; straight, into the sides) */
	b = s->b;
	for (int i = 0; i < B12; i++)
		o0[i] = o1[i] = 0.0f;
	for (int j = 0; j < 8; j++) {
		const int n = S24_LEN[j];
		int p = s->at[j];
		float z = s->lp[j], *o = j & 1 ? o1 : o0, *yj = y[j];
		const float k = 0.35355339f * g[j], e = j & 2 ? -0.5f : 0.5f;
		if (p + B12 < n) {
			const float *q = b + p;
			for (int i = 0; i < B12; i++) {
				const float v = q[i];
				o[i] += e * v;
				z += damp * (v - z);
				yj[i] = z * k;
			}
		} else
		for (int i = 0; i < B12; i++) {
			const float v = b[p];
			o[i] += e * v;
			z += damp * (v - z);
			yj[i] = z * k;
			if (++p == n)
				p = 0;
		}
		s->lp[j] = z;
		b += n;
	}
	/* Hadamard, four lines at a time: every line feeds all */
	for (int h = 0; h < 8; h += 4)
		for (int i = 0; i < B12; i++) {
			const float a0 = y[h][i] + y[h + 1][i], a1 = y[h][i] - y[h + 1][i], a2 = y[h + 2][i] + y[h + 3][i], a3 = y[h + 2][i] - y[h + 3][i];
			y[h][i] = a0 + a2;
			y[h + 1][i] = a1 + a3;
			y[h + 2][i] = a0 - a2;
			y[h + 3][i] = a1 - a3;
		}
	b = s->b;
	for (int j = 0; j < 8; j++) {
		const int n = S24_LEN[j], k = j & 3;
		int p = s->at[j];
		const float *u = y[k], *v = y[k + 4], e = j & 1 ? -1.0f : 1.0f;
		if (p + B12 < n) {
			float *q = b + p;
			if (j < 4)
				for (int i = 0; i < B12; i++)
					q[i] = u[i] + v[i] + e * x[i];
			else
				for (int i = 0; i < B12; i++)
					q[i] = u[i] - v[i] + e * x[i];
			p += B12;
		} else if (j < 4)
			for (int i = 0; i < B12; i++) {
				b[p] = u[i] + v[i] + e * x[i];
				if (++p == n)
					p = 0;
			}
		else
			for (int i = 0; i < B12; i++) {
				b[p] = u[i] - v[i] + e * x[i];
				if (++p == n)
					p = 0;
			}
		s->at[j] = p;
		b += n;
	}
	for (int i = 0; i < B12; i++) {
		o0[i] = S24_RET_V(0, o0[i]);
		o1[i] = S24_RET_V(1, o1[i]);
	}
	s24_up(s->hu[0], o0, ol);
	s24_up(s->hu[1], o1, or_);
}

/* ---- drive and lo-fi: soft saturation; fewer samples, fewer bits, darker ---- */
typedef struct { float ph, hold[2], lp[2]; } s24_grit;
static void s24_grit_run(s24_grit *s, float *l, float *r, float dv, float lf, float bits)
{
	if (dv > 0.005f) {
		const float g = 1.0f + 10.0f * dv, mx = 3.0f * dv > 1.0f ? 1.0f : 3.0f * dv, k = mx * g / (0.75f + 0.3f * g), d = 1.0f - mx;
		for (int i = 0; i < B24; i++) {
			const float a = l[i], b = r[i];
			l[i] = a * (d + k / (1.0f + g * s24_abs(a)));
			r[i] = b * (d + k / (1.0f + g * s24_abs(b)));
		}
	}
	if (lf > 0.005f) {
		const float a = s24_a2(1.0f - 0.85f * lf), iq = 1.0f / bits;
		float st = 2.0f / (1.0f + 5.0f * lf), p = s->ph, h0 = s->hold[0], h1 = s->hold[1], z0 = s->lp[0], z1 = s->lp[1];
		st = st > 1.0f ? 1.0f : st;
		for (int i = 0; i < B24; i++) {
			p += st;
			if (p >= 1.0f) {
				p -= 1.0f;
				h0 = (float)((int)(l[i] * bits + 4096.5f) - 4096) * iq;
				h1 = (float)((int)(r[i] * bits + 4096.5f) - 4096) * iq;
			}
			z0 += a * (h0 - z0);
			z1 += a * (h1 - z1);
			l[i] += lf * (z0 - l[i]);
			r[i] += lf * (z1 - r[i]);
		}
		s->ph = p; s->hold[0] = h0; s->hold[1] = h1; s->lp[0] = z0; s->lp[1] = z1;
	}
}
/* Glag's four distortions (glag_engine.c, dist_setup() and dist_block()), amount 1 to 4 */
typedef struct { float env[2]; int32_t prev[2]; } s24_dist;
static void s24_dist_run(s24_dist *s, float *x, int path, int type, int amt)
{
	static const float DRIVE[4][4] = {{1.2f, 1.6f, 2.2f, 3.0f}, {2.0f, 3.5f, 6.0f, 11.0f}, {3.0f, 6.0f, 12.0f, 25.0f}, {1.0f, 1.0f, 1.0f, 1.0f}};
	static const float MAKEUP[4][4] = {{1.209f, 1.524f, 1.677f, 1.446f}, {0.42f, 0.307f, 0.238f, 0.188f}, {0.162f, 0.111f, 0.093f, 0.087f}, {1.333f, 1.952f, 2.26f, 1.839f}};
	static const float C2[4] = {0.12f, 0.22f, 0.35f, 0.5f}, C3[4] = {0.15f, 0.3f, 0.5f, 0.75f}, XMIX[4] = {0.2f, 0.4f, 0.65f, 0.9f};
	static const uint8_t BITS[4] = {11, 9, 7, 5};
	const float mk = MAKEUP[type][amt - 1], g = DRIVE[type][amt - 1];
	if (type == 0) {
		float pk = 0.0f;
		for (int i = 0; i < B24; i++)
			pk = s24_abs(x[i]) > pk ? s24_abs(x[i]) : pk;
		const float d = s->env[path] * 0.98f, e = pk > d ? pk : d;
		s->env[path] = e;
		if (e < 0.0005f)
			return;
		const float inv = 1.0f / e, c2 = C2[amt - 1], c3 = C3[amt - 1], pa = 4.0f * c3 * mk, pb = 2.0f * c2 * mk, pc = -3.0f * c3 * mk, pd = -c2 * mk;
		for (int i = 0; i < B24; i++) {
			const float v = x[i], u = v * inv;
			x[i] = v * mk + e * (((pa * u + pb) * u + pc) * u + pd);
		}
	} else if (type == 1) {
		const float k = mk * 1.6f;
		for (int i = 0; i < B24; i++) {
			const float v = x[i] * g;
			x[i] = v / (1.0f + s24_abs(v)) * k;
		}
	} else if (type == 2) {
		const float k = mk * 2.2f;
		for (int i = 0; i < B24; i++) {
			float v = x[i] * g + 0.15f;
			v = v < -0.55f ? -0.55f : v > 0.85f ? 0.85f : v;
			x[i] = (v - 0.15f) * k;
		}
	} else {
		const int sh = 16 - BITS[amt - 1];
		const float xm = XMIX[amt - 1], wet = xm * mk * (1.0f / 32768.0f) * (float)(1 << sh), dk = (1.0f - xm) * mk;
		int32_t prev = s->prev[path];
		for (int i = 0; i < B24; i++) {
			const float v = x[i] < -1.0f ? -1.0f : x[i] > 1.0f ? 1.0f : x[i];
			const int32_t q = (int32_t)(v * 32767.0f) >> sh, y = q ^ (prev >> 1);
			prev = q;
			x[i] = x[i] * dk + (float)y * wet;
		}
		s->prev[path] = prev;
	}
}

/* ---- glue: both sides' peak, caught in 10 ms and let go over 250; the gain once a millisecond (v23's control()), from g0 to g1 ---- */
static void s24_glue(float *env, float *l, float *r, float g0, float g1)
{
	float e = *env, g = g0;
	const float dg = (g1 - g0) * (1.0f / (float)B24);
	for (int i = 0; i < B24; i++) {
		const float a = s24_abs(l[i]), b = s24_abs(r[i]), m = a > b ? a : b;
		e = m > e ? e + 0.00416f * (m - e) : e * 0.999834f;
		g += dg;
		l[i] *= g;
		r[i] *= g;
	}
	*env = e;
}
/* ---- the entrance leveler (umbrella and monolith) ---- */
typedef struct { float lp[2]; } s24_lev;
static void s24_level(s24_lev *s, float *sq, float *l, float *r, float a, float g0, float g1)
{
	float e = *sq, g = g0, z0 = s->lp[0], z1 = s->lp[1];
	const float dg = (g1 - g0) * (1.0f / (float)B24);
	for (int i = 0; i < B24; i++) {
		e += (l[i] * l[i] + r[i] * r[i] - e) * (1.0f / 2400.0f);
		z0 += a * (l[i] - z0);
		z1 += a * (r[i] - z1);
		g += dg;
		l[i] = z0 * g;
		r[i] = z1 * g;
	}
	*sq = e; s->lp[0] = z0; s->lp[1] = z1;
}
/* ---- tape: wow (0.55 Hz) and flutter (6 Hz) on a 5 ms delay ---- */
#define S24_WOW 256
typedef struct { float b[2][S24_WOW], d, wp, fp; int w; } s24_tape;
static void s24_wow(s24_tape *s, const float *S, float *l, float *r, float wo, int lat)
{
	s->wp += 0.55f * 0.001f;
	s->wp -= s->wp >= 1.0f ? 1.0f : 0.0f;
	s->fp += 6.1f * 0.001f;
	s->fp -= s->fp >= 1.0f ? 1.0f : 0.0f;
	const float d0 = s->d > 0.0f ? s->d : 120.0f, d1 = 120.0f + wo * (55.0f * S[(int)(s->wp * 4096.0f)] + 7.0f * S[(int)(s->fp * 4096.0f)]);
	s->d = d1;
	const int w = s->w;
	float p = (float)(w + S24_WOW) - d0 + (float)lat;
	const float dp = 1.0f - (d1 - d0) * (1.0f / (float)B24);
	for (int i = 0; i < B24; i++) {
		s->b[0][(w + i) & (S24_WOW - 1)] = l[i];
		s->b[1][(w + i) & (S24_WOW - 1)] = r[i];
	}
	for (int i = 0; i < B24; i++) {
		const int k = (int)p, k0 = k & (S24_WOW - 1), k1 = (k + 1) & (S24_WOW - 1);
		const float f = p - (float)k, a = s->b[0][k0], b = s->b[1][k0];
		l[i] = a + f * (s->b[0][k1] - a);
		r[i] = b + f * (s->b[1][k1] - b);
		p += dp;
	}
	s->w = (w + B24) & (S24_WOW - 1);
}

/* ---- the last stage: DC out, the volume, the limiter, the soft clip, and up to 48 kHz as 16 bits (for the weighing: the page keeps v23's) ---- */
typedef struct { float x[2], y[2], lim, h[2][11]; } s24_out;
static void s24_last(s24_out *s, const float *l, const float *r, float vol, int16_t *o)
{
	static const float HB[6] = {0.619623f, -0.166023f, 0.062933f, -0.021032f, 0.004843f, -0.000343f};
	const float *in[2] = {l, r};
	float t[2][11 + B24], lim = s->lim;
	for (int c = 0; c < 2; c++) {
		float x = s->x[c], y = s->y[c], *w = t[c];
		for (int i = 0; i < 11; i++)
			w[i] = s->h[c][i];
		for (int i = 0; i < B24; i++) {
			y = in[c][i] - x + 0.9974f * y;
			x = in[c][i];
			w[11 + i] = y * vol;
		}
		s->x[c] = x;
		s->y[c] = y;
	}
	for (int i = 11; i < 11 + B24; i++) {
		const float a = s24_abs(t[0][i]), b = s24_abs(t[1][i]), m = a > b ? a : b;
		lim = m > lim ? m : lim + (m - lim) * 0.0003f;
		if (lim > 0.8f) {
			const float g = 0.8f / lim;
			t[0][i] *= g;
			t[1][i] *= g;
		}
	}
	s->lim = lim;
	for (int c = 0; c < 2; c++) {
		const float *w = t[c];
		for (int i = 0; i < B24; i++) {
			const float *a = w + i;
			const float v[2] = {HB[0] * (a[5] + a[6]) + HB[1] * (a[4] + a[7]) + HB[2] * (a[3] + a[8]) + HB[3] * (a[2] + a[9]) + HB[4] * (a[1] + a[10]) + HB[5] * (a[0] + a[11]), a[6]};
			for (int k = 0; k < 2; k++) {
				float u = 1.5f * v[k];
				const float m = s24_abs(u);
				if (m > 0.75f) {
					const float d = (m - 0.75f) * 4.0f;
					u = (0.75f + 0.25f * d / (1.0f + d)) * (u < 0.0f ? -1.0f : 1.0f);
				}
				o[2 * (2 * i + k) + c] = (int16_t)(int)(u * 32767.0f);
			}
		}
		for (int i = 0; i < 11; i++)
			s->h[c][i] = w[B24 + i];
	}
}
#endif

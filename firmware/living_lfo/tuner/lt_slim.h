/* SPDX-License-Identifier: MIT
 * lt_slim.h: inside ll_synth.c, before ls_render(): slim copies of v23's own parts and effects, made at 24 kHz as the SP-1 would (slim/ls24.h), heard through
 * v23's own notes, swells, sides and sends. A part or an effect nobody has touched is v23's, to the sample.
 *
 * Notes: v23's note in everything but its sound: its place in time, envelope, vibrato, ornaments, level. The sound is six single cycles, one turning into the
 *   next as the note goes on (slim/make.py, lt_tab.h), for up to three ranges of notes. Glag's voices among v23's are cheap already: they stay as they are.
 * Pad: v23's, two oscillators for each tone of the chord in place of five, one on each side, its waves in one table; the same filter.
 * Drums, ticks: v23's, at half the rate.
 * Effects: the same at 24 kHz, the echo and the room at 12. */
#define S24_RET_E(c, x) lt_ret(2, c, x)
#define S24_RET_V(c, x) lt_ret(3, c, x)
#ifdef LT_WEIGH
#undef S24_RET_E
#undef S24_RET_V
#define S24_RET_E(c, x) (x)             /* (the page's, not the SP-1's) */
#define S24_RET_V(c, x) (x)
#endif
static float lt_ret(int w, int c, float x);
#include "slim/ls24.h"
#include "slim/lt_tab.h"
#ifndef LT_MK
#define LT_MK(x) ((void)0)
#endif

/* ---- what still rings follows the dials, by band ---- */
static const float LT_K48[LT_B - 1] = {0.0258f, 0.0755f, 0.1995f, 0.4452f}, LT_K12[LT_B - 1] = {0.0994f, 0.2696f, 0.5894f, 0.9053f};
/* what comes back from an echo or a room (w: v23's echo, its room, the slim echo, the slim room, Glag's echo, Glag's room), brought to the dials as they are now */
static float lt_ret(int w, int c, float x)
{
	const float *to = lt_t.gt[w & 1], k = w < 2 ? 0.003f : w < 4 ? 0.012f : 0.006f, *K = w < 2 ? LT_K48 : w < 4 ? LT_K12 : LT_K24;
	float *g = lt_rg[w], *s = lt_rs[w][c], was = 0.0f, y = 0.0f;
	if (!lt_t.on && !lt_still[w])
		return x * lt_fx;
	if (!c) {
		int still = 1;
		for (int b = 0; b < LT_B; b++) {
			const float d = to[b] - g[b];
			g[b] = d < 1e-3f && d > -1e-3f ? to[b] : g[b] + k * d;
			still &= g[b] == 1.0f && to[b] == 1.0f;
		}
		lt_still[w] = !still;
	}
	int flat = 1;
	for (int b = 0; b < LT_B - 1; b++) {
		s[b] += K[b] * (x - s[b]);
		y += g[b] * (s[b] - was);
		was = s[b];
		flat &= g[b] == g[b + 1];
	}
	return (flat ? g[0] * x : y + g[LT_B - 1] * (x - was)) * lt_fx;
}

/* ---- up to 48 kHz, and down (Glag's half-band): the page's, not the SP-1's ---- */
typedef struct { float h[11]; } lt_hb;
static void lt_up(lt_hb *s, const float *x, float *o)
{
	float w[11 + B24];
	for (int i = 0; i < 11; i++)
		w[i] = s->h[i];
	for (int i = 0; i < B24; i++)
		w[11 + i] = x[i];
	for (int i = 0; i < B24; i++) {
		const float *a = w + i;
		o[2 * i] = GV_HB[0] * (a[5] + a[6]) + GV_HB[1] * (a[4] + a[7]) + GV_HB[2] * (a[3] + a[8]) + GV_HB[3] * (a[2] + a[9]) + GV_HB[4] * (a[1] + a[10]) + GV_HB[5] * (a[0] + a[11]);
		o[2 * i + 1] = a[6];
	}
	for (int i = 0; i < 11; i++)
		s->h[i] = w[B24 + i];
}
typedef struct { float h[22]; } lt_hd;
static void lt_down(lt_hd *s, const float *x, float *o)
{
	float w[22 + 48];
	for (int i = 0; i < 22; i++)
		w[i] = s->h[i];
	for (int i = 0; i < 48; i++)
		w[22 + i] = x[i];
	for (int i = 0; i < B24; i++) {
		const float *a = w + 2 * i + 1;
		float y = a[11];
		for (int k = 0; k < 6; k++)
			y += GV_HB[k] * (a[10 - 2 * k] + a[12 + 2 * k]);
		o[i] = 0.5f * y;
	}
	for (int i = 0; i < 22; i++)
		s->h[i] = w[48 + i];
}

/* ---- the single cycles ---- */
#define LT_ZN 48
static int16_t lt_cyc[LT_ZN][LT_FR][257];
static float lt_cg[LT_ZN][LT_FR];
static int lt_zt[LT_ZN], lt_zn, lt_zh = -1;   /* whose: zones made so far, the harbor's */
static void lt_cycle(const uint8_t *amp, const uint8_t *ang, int n, int16_t *o, float *g)
{
	float y[256], pk = 1e-9f;
	for (int i = 0; i < 256; i++)
		y[i] = 0.0f;
	for (int k = 0; k < n; k++) {
		if (amp[k] == 255)
			continue;
		const float a = p2((12.0f - 0.5f * (float)amp[k]) * 0.16609640f);
		const int p = (int)ang[k] * 16 + 1024;               /* (a cosine) */
		for (int i = 0; i < 256; i++)
			y[i] += a * GV_SIN[((k + 1) * i * 16 + p) & 4095];
	}
	for (int i = 0; i < 256; i++)
		pk = absf(y[i]) > pk ? absf(y[i]) : pk;
	const float m = 32000.0f / pk;
	for (int i = 0; i < 256; i++)
		o[i] = (int16_t)(int)(y[i] * m);
	o[256] = o[0];
	*g = pk * (1.0f / 32000.0f);
}
static int most_w(const float *w) { int k = 0; for (int i = 1; i < NT; i++) k = w[i] > w[k] ? i : k; return k; }
/* the cycles for this note of this part: a number from 1, or 0: there are none */
static int lt_zone(int h, int g, int who, float midi, int *row)
{
	int in = -1;
	for (int i = 0; i < LT_INN; i++)
		if (LT_IN[i].h == h && LT_IN[i].g == g && (!LT_IN[i].hp || LT_IN[i].hp == 1 + (g_hp > 0.5f)) && (in < 0 || (LT_IN[i].who == who && LT_IN[in].who != who)))
			in = i;
	if (in < 0)
		return 0;
	*row = in;
	int z = LT_IN[in].z;
	for (int k = 0; k < LT_IN[in].nz - 1; k++)
		z += midi > LT_IN[in].e[k];
	if (lt_zh != h) {
		lt_zh = h;
		lt_zn = 0;
	}
	for (int k = 0; k < lt_zn; k++)
		if (lt_zt[k] == z)
			return k + 1;
	if (lt_zn >= LT_ZN)
		return 0;
	const uint8_t *b = LT_TB + LT_ZAT[z];
	const int n = LT_ZK[z];
	for (int f = 0; f < LT_FR; f++)
		lt_cycle(b + 2 * f * n, b + (2 * f + 1) * n, n, lt_cyc[lt_zn][f], &lt_cg[lt_zn][f]);
	lt_zt[lt_zn] = z;
	return ++lt_zn;
}

/* ---- notes ---- */
static tune_eq lt_nq[NSLOT + 1];
static uint8_t lt_row[NSLOT + 1];
static void lt_dress(int i)
{
	slot *s = &sl[i];
	const int g = LT_OF[s->part];
	s->sli = 0;
	s->slw = s->sld = 0.0f;
	if (s->gv >= 0)                                    /* (one of Glag's: lt_gcut()) */
		return;
	te_set(&lt_nq[i], 1.0f, lt_cl[g], lt_ch[g]);
	te_there(&lt_nq[i]);
	lt_nq[i].g = 1.0f;
	for (int k = 0; k < 2; k++)
		lt_nq[i].s1[k] = lt_nq[i].s2[k] = lt_nq[i].l[k] = 0.0f;
	if (!lt_slim[g] || !eng)
		return;
	int row = 0;
	s->sli = lt_zone(eng->out.harbor & 15, g, most_w(s->w), s->note, &row);
	lt_row[i] = (uint8_t)row;
	s->slp = -1.0f;
	if (s->sli)
		s->slw = 1.0f;
	s->slq = 0;
	for (int k = 0; k < 11; k++)
		s->ghb[k] = 0.0f;
}
/* one of Glag's voices inside v23, its millisecond at 24 kHz: its part's cuts, while that is slim */
static void lt_gcut(slot *s, float *x)
{
	static uint32_t age[NSLOT + 1];
	const int i = (int)(s - sl), g = LT_OF[s->part];
	tune_eq *q = &lt_nq[i];
	if (age[i] != s->age) {
		age[i] = s->age;
		q->on = 0;
		te_set(q, 1.0f, lt_cl[g], lt_ch[g]);
		te_there(q);
		te_tick(q);
	}
	if (!(lt_cl[g] > 0.0f || lt_ch[g] > 0.0f || q->lp_on || q->hp_on))
		return;
	te_set(q, 1.0f, lt_cl[g], lt_ch[g]);
	if (te_tick(q)) {
		te_run(q, 0, x, B24);
		te_done(q);
	}
}
/* a part is given to its slim copy, or taken back: the notes that sound go over in 10 ms */
static void lt_turn(int g)
{
	for (int i = 0; i < NSLOT; i++) {
		slot *s = &sl[i];
		if (!s->on || LT_OF[s->part] != g || s->gv >= 0)
			continue;
		if (lt_slim[g] && !s->sli) {
			const float n = s->ph;
			lt_dress(i);
			s->slw = 0.0f;
			s->slq = (uint32_t)(n * 4294967040.0f);
		}
		if (s->sli)
			s->sld = lt_slim[g] ? 1.0f / 480.0f : -1.0f / 480.0f;
	}
}
/* the pitch of this millisecond: as ls_render() has it sample by sample */
static float lt_inc(slot *s)
{
	const float *w = s->w;
	float inc = s->inc * s->orr;
	if (s->horn && (float)s->n > s->vstart) {
		const float g = clampf(((float)s->n - s->vstart) / s->vgrow, 0.0f, 1.0f);
		s->vph += (4.2f + 1.1f * g) * 0.001f;
		if (s->vph >= 1.0f)
			s->vph -= 1.0f;
		inc *= 1.0f + s->hw * s->vdep * g * sinv(s->vph);
	}
	if (s->vibd != 0.0f)
		inc *= 1.0f + s->vibd * sinv(vib_ph) * (s->wait_vib < 0.0f ? 1.0f : clampf(((float)s->n - s->wait_vib) * (1.0f / (1.5f * SR)), 0.0f, 1.0f));
	if (w[T_UPR] > 0.0f || s->scoop != 0.0f) {
		inc *= 1.0f + (0.0069f * s->tone * w[T_UPR] + 0.0578f * s->scoop * s->hw) * s->penv;
		s->penv *= s->scoop != 0.0f ? 0.99378f : 0.98760f;
	}
	return inc;
}
/* where among its cycles: by how long it has sounded, how far its filter is open, or what is left of its strike */
static float lt_pos(const slot *s, int row)
{
	const float x = LT_IN[row].ax == 1 ? lg2((s->lfc > 1.0f ? s->lfc : 1.0f) / (s->f0 > 1.0f ? s->f0 : 1.0f)) : LT_IN[row].ax == 2 ? s->menv : lg2(((float)s->n + 24.0f) * (1.0f / SR));
	return clampf((x - LT_IN[row].b0) * LT_IN[row].b1, 0.0f, (float)(LT_FR - 1));
}
static void lt_notes(void)
{
#ifdef LT_WEIGH
	static float wb[8][B24];
	int any[LG_N] = {0};
#endif
	for (int i = 0; i < NSLOT; i++) {
		slot *s = &sl[i];
		if (!s->on || s->wait >= SUB)
			continue;
		const int g = LT_OF[s->part];
		const int cut = lt_cl[g] > 0.0f || lt_ch[g] > 0.0f || lt_nq[i].lp_on || lt_nq[i].hp_on;
#ifdef LT_WEIGH
		if (!lt_slim[g])
#else
		if (!s->sli)
#endif
			continue;
		LT_MK(g);
		float x[B24];
		if (s->sli) {
			const int z = s->sli - 1;
			const float p1 = lt_pos(s, lt_row[i]), p0 = s->slp < 0.0f ? p1 : s->slp;
			int f = (int)p0;
			f = f > LT_FR - 2 || (f > 0 && p1 < p0 && p0 == (float)f) ? f - 1 : f;
			const float u = p0 - (float)f, u1 = clampf(p1 - (float)f, 0.0f, 1.0f);
			s->slp = (float)f + u1;
			float tr = 1.0f;
			if (s->w[T_VIBE] > 0.0f && s->chr > 0.2f) {        /* (the vibes' motor) */
				const float v = (s->chr - 0.2f) * 1.25f;
				s->trem += (3.0f + 4.0f * v) * 0.001f;
				if (s->trem >= 1.0f)
					s->trem -= 1.0f;
				tr = 1.0f - (0.15f + 0.4f * v) * 0.5f * (1.0f + sinv(s->trem));
			}
			const float inc = lt_inc(s) * lt_oct[g], ga = (1.0f - u) * lt_cg[z][f] * tr, gb = u * lt_cg[z][f + 1] * tr, gc = (1.0f - u1) * lt_cg[z][f] * tr, gd = u1 * lt_cg[z][f + 1] * tr;
			s24_note(x, &s->slq, (uint32_t)(clampf(inc, 0.0f, 0.24f) * 2.0f * 4294967296.0f), lt_cyc[z][f], lt_cyc[z][f + 1], ga, gb, (gc - ga) * (1.0f / B24), (gd - gb) * (1.0f / B24));
		} else {                                           /* (one of Glag's: its cuts are done, lt_gcut()) */
			for (int k = 0; k < B24; k++)
				x[k] = s->gbuf[2 * k + 1];
		}
#ifdef LT_WEIGH
		/* what the SP-1 would do with it: into its part's two sides */
		any[g] = 1;
		for (int k = 0; k < B24; k++) {
			wb[0][k] += x[k] * s->gl;
			wb[1][k] += x[k] * s->gr;
		}
#endif
		if (cut && s->sli) {
			te_set(&lt_nq[i], 1.0f, lt_cl[g], lt_ch[g]);
			if (te_tick(&lt_nq[i])) {
				te_run(&lt_nq[i], 0, x, B24);
				te_done(&lt_nq[i]);
			}
		}
		LT_MK(60);
		if (s->sli)
			gv_up(s, x);
	}
#ifdef LT_WEIGH
	for (int g = 0; g < LG_N; g++)
		if (any[g]) {
			LT_MK(g);
			for (int k = 0; k < B24; k++) {
				const float l = wb[0][k], r = wb[1][k], y = l + r;
				wb[2][k] += 0.7f * l; wb[3][k] += 0.7f * r;
				wb[4][k] += 0.4f * l; wb[5][k] += 0.4f * r;
				wb[6][k] += 0.5f * y; wb[7][k] += 0.3f * y;
				wb[0][k] = wb[1][k] = 0.0f;
			}
		}
	for (int k = 2; k < 8; k++)
		for (int i = 0; i < B24; i++)
			wb[k][i] *= 0.5f;
#endif
	LT_MK(22);
}

/* ---- the pad ---- */
static int16_t lt_pc[4][257];           /* its waves in one cycle, for notes up to 160 Hz, 320, 640 and above */
static float lt_pcg[4], lt_pcw[4] = {-1.0f, -1.0f, -1.0f, -1.0f}, lt_p48[3][48], lt_tsl[2];
static uint32_t lt_tq[3];
static tune_eq lt_tsq;
static uint32_t lt_pq[PADT][2], lt_pqs;
static svf_s lt_psl, lt_psr;
static float lt_pthk[2];
static lt_hb lt_ph[3];
static tune_eq lt_padq;
static void lt_pad_wave(void)
{
	for (int j = 0; j < 4; j++)
		if (absf(pad_w[j] - lt_pcw[j]) > 1e-3f)
			goto make;
	return;
make:;
	LT_MK(60);
	for (int j = 0; j < 4; j++)
		lt_pcw[j] = pad_w[j];
	static const int KN[4] = {64, 34, 17, 8};
	static float y[256];
	for (int v = 0; v < 4; v++) {
		float pk = 1e-9f;
		for (int i = 0; i < 256; i++)
			y[i] = 0.0f;
		for (int k = 1; k <= KN[v]; k++) {
			/* sine, triangle and square in phase with the sine; the saw 2 ph - 1 falls through it */
			const float od = k & 1 ? 1.0f : 0.0f, tr_ = od * (k >> 1 & 1 ? -1.0f : 1.0f) * 0.81057f / (float)(k * k);
			const float a = pad_w[0] * (k == 1) + pad_w[1] * tr_ - pad_w[2] * 0.63662f / (float)k + pad_w[3] * od * 1.27324f / (float)k;
			if (a != 0.0f)
				for (int i = 0; i < 256; i++)
					y[i] += a * GV_SIN[(k * i * 16) & 4095];
		}
		for (int i = 0; i < 256; i++)
			pk = absf(y[i]) > pk ? absf(y[i]) : pk;
		for (int i = 0; i < 256; i++)
			lt_pc[v][i] = (int16_t)(int)(y[i] * 32000.0f / pk);
		lt_pc[v][256] = lt_pc[v][0];
		lt_pcg[v] = pk * (1.0f / 32000.0f);
	}
	LT_MK(LG_PAD);
}
static float lt_sq(float x) { return x > 1e-12f ? p2(0.5f * lg2(x)) : 0.0f; }
static void lt_pad24(void)
{
	LT_MK(LG_PAD);
	lt_pad_wave();
	/* two for each tone, mirrored: as loud, as wide and as far apart as v23's five (every tone's five are spread alike) */
	static float cw = -1.0f, p, q, up = 1.0f, dn = 1.0f;
	static int one;
	float el = 0.0f, l[B24], r[B24];
	{
		float lr = 0.0f, c2 = 0.0f, key = 0.0f;
		for (int j = 0; j < PADV; j++) {
			const float a = pad_wl[0][j], b = pad_wr[0][j], e = a * a + b * b;
			el += e;
			lr += 2.0f * a * b;
			c2 += e * PAD_CENTS[j] * PAD_CENTS[j];
			key += a * (float)(j + 1);
		}
		if (key != cw && el > 1e-9f) {
			cw = key;
			const float c = lt_sq(c2 / el), S_ = lt_sq(0.5f * el + 0.5f * lr), D_ = lt_sq(0.5f * el - 0.5f * lr);
			one = c < 1.0f;
			p = one ? pad_wl[0][0] : 0.5f * (S_ + D_);
			q = one ? pad_wr[0][0] : 0.5f * (S_ - D_);
			up = p2(c * (1.0f / 1200.0f));
			dn = one ? 1.0f : 2.0f - up;
		}
	}
	{
		int32_t A[B24], B[B24];
		for (int i = 0; i < B24; i++)
			A[i] = B[i] = 0;
		const float w0 = el > 1e-9f ? pad_wl[0][0] + pad_wr[0][0] : 0.0f, wr = w0 > 1e-6f ? 268435456.0f * 32000.0f / w0 : 0.0f, ki = lt_oct[LG_PAD] * (4294967296.0f / 24000.0f);
		for (int t = 0; t < PADT; t++) {
			const float f = pad_f[t], g = (pad_wl[t][0] + pad_wr[t][0]) * wr;
			const int v = f * lt_oct[LG_PAD] < 160.0f ? 0 : f * lt_oct[LG_PAD] < 320.0f ? 1 : f * lt_oct[LG_PAD] < 640.0f ? 2 : 3;
			if (g > 1000.0f)
				s24_pair(A, B, lt_pq[t], (uint32_t)(f * ki * dn), (uint32_t)(f * ki * up), lt_pc[v], (int32_t)(g * lt_pcg[v] < 2.1e9f ? g * lt_pcg[v] : 2.1e9f));
		}
		const float a = p * (1.0f / (16.0f * 32000.0f)), b = q * (1.0f / (16.0f * 32000.0f));
		if (one)
			for (int i = 0; i < B24; i++) {
				l[i] = a * (float)A[i];
				r[i] = b * (float)A[i];
			}
		else
			for (int i = 0; i < B24; i++) {
				const float x = (float)A[i], y = (float)B[i];
				l[i] = a * x + b * y;
				r[i] = b * x + a * y;
			}
	}
	svf_c c;                                             /* (the pad's filter, at half the rate) */
	{
		const float fc = clampf(lt_pfc, 20.0f, 9000.0f) * (1.0f / SR), g = sinv(fc) / sinv(0.25f - fc);
		c.k = pad_c.k;
		c.a1 = 1.0f / (1.0f + g * (g + c.k));
		c.a2 = g * c.a1;
		c.a3 = g * c.a2;
	}
	const float td = snd[S_THICK] * env_slow, m = 1.0f - 0.3f * td, tk = 0.45f * td;
	float *x[2] = {l, r};
	svf_s *sv[2] = {&lt_psl, &lt_psr};
	const float glp = g_lp * m, gbp = g_bp * m * c.k, ghp = g_hp * m;
	for (int k = 0; k < 2; k++) {
		float a = sv[k]->ic1, b = sv[k]->ic2, z = lt_pthk[k], *o = x[k];
		if (gbp == 0.0f && ghp == 0.0f && tk == 0.0f)
			for (int i = 0; i < B24; i++) {
				const float v3 = o[i] - b, v1 = c.a1 * a + c.a2 * v3, v2 = b + c.a2 * a + c.a3 * v3;
				a = 2.0f * v1 - a;
				b = 2.0f * v2 - b;
				o[i] = glp * v2;
			}
		else
			for (int i = 0; i < B24; i++) {
				const float in = o[i], v3 = in - b, v1 = c.a1 * a + c.a2 * v3, v2 = b + c.a2 * a + c.a3 * v3;
				a = 2.0f * v1 - a;
				b = 2.0f * v2 - b;
				z += (in - z) * 0.36f;
				o[i] = glp * v2 + gbp * v1 + ghp * (in - c.k * v1 - v2) + tk * z;
			}
		sv[k]->ic1 = a;
		sv[k]->ic2 = b;
		lt_pthk[k] = z;
	}
	if (sub_g > 0.0f) {
		const uint32_t d = (uint32_t)(sub_inc * lt_oct[LG_PAD] * 2.0f * 4294967296.0f);
		for (int i = 0; i < B24; i++) {
			const float y = sub_g * gv_sq(lt_pqs);
			l[i] += y;
			r[i] += y;
			lt_pqs += d;
		}
	}
	te_set(&lt_padq, 1.0f, lt_cl[LG_PAD], lt_ch[LG_PAD]);
	if (te_tick(&lt_padq)) {
		te_run(&lt_padq, 0, l, B24);
		te_run(&lt_padq, 1, r, B24);
		te_done(&lt_padq);
	}
	float ts[B24];
	if (tsub_w > 0.01f) {
		const float k_ = 0.5f * lt_oct[LG_PAD] * (4294967296.0f / 24000.0f);
		const uint32_t d0 = (uint32_t)(k_ * pad_f[0]), d1 = (uint32_t)(k_ * 1.0007f * pad_f[1]), d2 = (uint32_t)(k_ * 0.9994f * pad_f[2]);
		float a = lt_tsl[0], b = lt_tsl[1];
		for (int i = 0; i < B24; i++) {
			lt_tq[0] += d0;
			lt_tq[1] += d1;
			lt_tq[2] += d2;
			const float y = ((float)(lt_tq[0] >> 1) + (float)(lt_tq[1] >> 1) + (float)(lt_tq[2] >> 1)) * (1.0f / 1073741824.0f) - 3.0f;
			a += (y - a) * 0.1258f;
			b += (a - b) * 0.1258f;
			ts[i] = b;
		}
		lt_tsl[0] = a;
		lt_tsl[1] = b;
		te_set(&lt_tsq, 1.0f, lt_cl[LG_PAD], lt_ch[LG_PAD]);
		if (te_tick(&lt_tsq)) {
			te_run(&lt_tsq, 0, ts, B24);
			te_done(&lt_tsq);
		}
	} else
		for (int i = 0; i < B24; i++)
			ts[i] = 0.0f;
#ifdef LT_WEIGH
	{	/* (its level, its tremolo, and into the mix, the chorus, the echo and the room) */
		static float wb[6][B24], a0;
		const float a1 = pad_as;
		float a = a0;
		for (int i = 0; i < B24; i++) {
			a += (a1 - a0) * (1.0f / B24);
			const float u = l[i] * a, w = r[i] * a, y = u + w;
			wb[0][i] = 0.6f * wb[0][i] + u; wb[1][i] = 0.6f * wb[1][i] + w;
			wb[2][i] += 0.3f * u; wb[3][i] += 0.3f * w;
			wb[4][i] = 0.5f * wb[4][i] + 0.5f * y; wb[5][i] = 0.5f * wb[5][i] + 0.1f * y;
		}
		a0 = a1;
	}
#endif
	LT_MK(60);
	lt_up(&lt_ph[0], l, lt_p48[0]);
	lt_up(&lt_ph[1], r, lt_p48[1]);
	lt_up(&lt_ph[2], ts, lt_p48[2]);
	LT_MK(22);
}

/* ---- the drums: drums() of ll_synth.c, at half the rate, from the same hits ---- */
static float lt_d48[4][48], lt_dn;
static lt_hb lt_dh[4];
static tune_eq lt_dq, lt_hq;
static uint32_t lt_rn = 0x2545F491u;
static inline float lt_nz(void)
{
	lt_rn ^= lt_rn << 13;
	lt_rn ^= lt_rn >> 17;
	lt_rn ^= lt_rn << 5;
	return (float)(int32_t)lt_rn * (1.0f / 2147483648.0f);
}
/* a filter's coefficients for 48 kHz, for 24: the same place and width */
static svf_c lt_c24(const svf_c *c)
{
	svf_c o;
	const float g = c->a1 > 0.0f ? c->a2 / c->a1 : 0.0f, h = 2.0f * g / (1.0f - (g < 0.9f ? g * g : 0.81f));      /* tan 2x */
	const float w = h > 6.0f ? 6.0f : h;
	o.k = c->k;
	o.a1 = 1.0f / (1.0f + w * (w + o.k));
	o.a2 = w * o.a1;
	o.a3 = w * o.a2;
	return o;
}
/* noise through a band, at a level that falls (and a second, slower one beside it) */
static inline float lt_bp(svf_s *s, const svf_c *c, float x)
{
	const float v3 = x - s->ic2, v1 = c->a1 * s->ic1 + c->a2 * v3, v2 = s->ic2 + c->a2 * s->ic1 + c->a3 * v3;
	s->ic1 = 2.0f * v1 - s->ic1;
	s->ic2 = 2.0f * v2 - s->ic2;
	return c->k * v1;
}
#define LT_OUT(x, gl, gr, v, d) (L[i] += (x) * (gl), R[i] += (x) * (gr), V[i] += (v) * (x), D[i] += (d) * (x))
static void lt_drums24(float *L, float *R, float *V, float *D)
{
	const float brush = clampf(snd[S_BRUSH], 0.0f, 1.0f);
	drum *k = &dr[L_KICK];
	if (k->on) {
		const float kb0 = env_slow > brush ? env_slow : brush, kbr = k->soft && kb0 < 0.85f ? 0.85f : kb0;
		const float sw = 2.478f - 1.958f * kbr, dc = k->dec * k->dec, vl = 1.3f * k->vel, nl = 0.099f * (1.0f - 0.7f * kbr) * (kbr > brush ? 1.0f - kbr : 1.0f);
		float e = k->env, pe = k->pe;
		uint32_t q = (uint32_t)(k->ph * 4294967040.0f);
		const float f0 = k->f0 * (4294967296.0f / 24000.0f);
		const float pe1 = pe * 0.9623f, dp = (pe1 - pe) * (1.0f / B24);
		const int soft = kbr > brush && k->n < 240, click = k->n < 96;
		for (int i = 0; i < B24; i++) {
			pe += dp;
			q += (uint32_t)(f0 * (1.0f + sw * pe));
			float y = gv_sq(q) * e;
			if (click && k->n + 2 * i < 96) {
				const int n = k->n + 2 * i;
				y += nl * lt_nz() * (float)(n < 8 ? n : 8) * 0.125f * (1.0f - (float)n * (1.0f / 96.0f));
			}
			if (soft && k->n + 2 * i < 240)
				y *= (float)(k->n + 2 * i) * (1.0f / 240.0f);
			y *= vl;
			e *= dc;
			L[i] += y;
			R[i] += y;
			k->lastl = k->lastr = y * drum_out_g;
		}
		k->pe = pe1;
		k->env = e;
		k->ph = (float)(q >> 8) * (1.0f / 16777216.0f);
		k->n += SUB;
		k->on = e >= 1e-4f;
	}
	k = &dr[L_SNARE];
	if (k->on) {
		const float kb = s24_a2((0.15f + 0.75f * snd[S_SNR_TONE]) * (1.0f - 0.7f * snd[S_SNR_MUTE])), gl = dr_gl[L_SNARE], gr = dr_gr[L_SNARE], dd = 0.25f * (1.0f + dub_ks), dc = k->dec * k->dec, d2 = k->dec2 * k->dec2, v = k->vel;
		float e = k->env;
		if (brush < 0.99f) {
			const float s = (1.0f - brush) * v;
			float a = k->a, b = k->b, e2 = k->env2;
			uint32_t q = (uint32_t)(k->ph * 4294967040.0f);
			for (int i = 0; i < B24; i++) {
				const float n0 = 0.78f * lt_nz();             /* (as much noise below 12 kHz, and a little for what was above) */
				a += 0.2944f * (n0 - a);
				b += kb * (n0 - a - b);
				q += (uint32_t)(185.0f * (4294967296.0f / 24000.0f));
				const float y = s * (0.8f * b * e + 0.6f * gv_sq(q) * e2);
				e *= dc;
				e2 *= d2;
				LT_OUT(y, gl, gr, 0.3f, dd);
			}
			k->a = a;
			k->b = b;
			k->env2 = e2;
			k->ph = (float)(q >> 8) * (1.0f / 16777216.0f);
		}
		if (brush > 0.01f) {
			const svf_c c = lt_c24(&k->fc);
			const float s = 1.1f * 0.74f * brush * v, dg = k->ddec * k->ddec;
			float en = k->env, g = k->drag;
			for (int i = 0; i < B24; i++) {
				const int n = k->n + 2 * i;
				const float y = s * lt_bp(&k->fs, &c, lt_nz()) * (n < 120 ? (float)n * (1.0f / 120.0f) : 1.0f) * (en * en + g);
				en *= dc;
				g *= dg;
				LT_OUT(y, gl, gr, 0.3f, dd);
			}
			k->drag = g;
			e = en;
		}
		k->env = e;
		k->n += SUB;
		k->on = !(e < 1e-4f && k->drag < 1e-4f);
	}
	k = &dr[L_CLAP];
	if (k->on) {
		const svf_c c = lt_c24(&k->fc);
		const float d2 = k->dec2 * k->dec2, s = 1.3f * 0.74f * k->vel;
		if (k->n < 1296 && k->n % 432 == 0)
			k->env2 = 1.0f;
		else if (k->n >= 1296 && k->n < 1296 + SUB)
			k->env2 = 0.8f;
		float e = k->env2;
		const float de = k->n < 1296 ? 0.97937f : d2;
		for (int i = 0; i < B24; i++) {
			const float y = s * lt_bp(&k->fs, &c, lt_nz()) * e;
			e *= de;
			LT_OUT(y, dr_gl[L_CLAP], dr_gr[L_CLAP], 0.35f, 0.4f);
		}
		k->env2 = e;
		k->n += SUB;
		k->on = !(k->n > 1296 && e < 1e-4f);
	}
	drum *h = &dr[L_HAT], *o = &dr[L_OHAT], *rd = &dr[L_RIDE];
	if (h->on || o->on || rd->on) {
		float met[B24];
		const float rn = clampf(snd[S_RIDE_NOISE], 0.0f, 1.0f), mg = (1.0f / 6.0f) * (1.0f - rn);
		if (mg > 0.001f) {
			int n[B24] = {0};
			for (int j = 0; j < 6; j++) {
				uint32_t q = (uint32_t)(met_ph[j] * 4294967040.0f);
				const uint32_t d = (uint32_t)(MET_HZ[j] * 1.7f * (4294967296.0f / 24000.0f));
				for (int i = 0; i < B24; i++) {
					q += d;
					n[i] += (int)(q >> 31);
				}
				met_ph[j] = (float)(q >> 8) * (1.0f / 16777216.0f);
			}
			for (int i = 0; i < B24; i++)
				met[i] = mg * (6.0f - 2.0f * (float)n[i]);
		} else
			for (int i = 0; i < B24; i++)
				met[i] = 0.0f;
		if (h->on || o->on) {
			const svf_c c = lt_c24(&hat_c);
			const float dh = h->dec * h->dec, dq = o->dec * o->dec, gl = dr_gl[L_HAT], gr = dr_gr[L_HAT];
			float a = h->on ? h->env * h->vel : 0.0f, b = o->on ? 0.9f * o->env * o->vel : 0.0f, s1 = hat_s.ic1, s2 = hat_s.ic2;
			for (int i = 0; i < B24; i++) {
				const float x = (0.6f * met[i] + 0.42f * lt_nz()) * (a + b), v3 = x - s2, v1 = c.a1 * s1 + c.a2 * v3, v2 = s2 + c.a2 * s1 + c.a3 * v3, y = 1.03f * (x - c.k * v1 - v2);
				s1 = 2.0f * v1 - s1;
				s2 = 2.0f * v2 - s2;
				a *= dh;
				b *= dq;
				L[i] += y * gl;
				R[i] += y * gr;
				V[i] += 0.1f * y;
			}
			hat_s.ic1 = s1;
			hat_s.ic2 = s2;
			const float h3 = dh * dh * dh, h6 = h3 * h3, h12 = h6 * h6, o3 = dq * dq * dq, o6 = o3 * o3, o12 = o6 * o6;
			h->env *= h12 * h12;
			o->env *= o12 * o12;
			h->on = h->on && h->env >= 1e-4f;
			o->on = o->on && o->env >= 1e-4f;
		}
		if (rd->on) {
			const int fog = eng && eng->out.harmony == 9;
			const svf_c c = lt_c24(&ride_c);
			const float dn = rd->dec * rd->dec, d2 = rd->dec2 * rd->dec2, nn = (0.3f + 0.5f * rn) * 0.74f, gl = dr_gl[L_RIDE], gr = dr_gr[L_RIDE], bell = 0.12f * (1.0f - rn);
			float e = rd->env, e2 = rd->env2, vl = rd->vel;
			uint32_t q = (uint32_t)(rd->ph * 4294967040.0f);
			const uint32_t d = (uint32_t)(2650.0f * p2(snd[S_RIDE_OCT]) * (4294967296.0f / 24000.0f));
			if (fog) {
				ride_trem += 5.3f * 0.001f;
				if (ride_trem >= 1.0f)
					ride_trem -= 1.0f;
				vl *= 1.0f - 0.2f * (0.5f + 0.5f * sinv(ride_trem));
			}
			for (int i = 0; i < B24; i++) {
				float nz = lt_nz();
				if (fog) {
					ride_nlp += (nz - ride_nlp) * 0.51f;
					nz = 0.5f * nz + 0.5f * ride_nlp;
				}
				const float wash = lt_bp(&ride_s, &c, met[i] + nn * nz);
				float y = 0.3f * wash * e;
				q += d;
				if (bell > 0.001f)
					y += bell * gv_sq(q) * e2;
				y *= vl;
				e *= dn;
				e2 *= d2;
				L[i] += y * gl;
				R[i] += y * gr;
				V[i] += 0.3f * y;
			}
			rd->env = e;
			rd->env2 = e2;
			rd->ph = (float)(q >> 8) * (1.0f / 16777216.0f);
			rd->on = e >= 1e-4f;
		}
	}
	k = &dr[L_RIM];
	if (k->on && k->gk) {
		const float dc = k->dec * k->dec;
		for (int i = 0; i < B24 && k->on; i++) {
			if (k->n > 0 && k->n % k->iv < 2) {
				if (--k->left <= 0)
					k->on = 0;
				k->env = 1.0f;
				k->b += 0.25f;
			}
			const float n0 = 0.78f * lt_nz();
			k->a += 0.5775f * (n0 - k->a);
			const int ph = k->n % k->iv;
			const float y = 0.5f * (n0 - k->a) * k->env * k->b * k->vel * (ph < 24 ? (float)ph * (1.0f / 24.0f) : 1.0f);
			k->env *= dc;
			k->n += 2;
			LT_OUT(y, dr_gl[L_RIM], dr_gr[L_RIM], 0.15f, 0.35f);
		}
	} else if (k->on) {
		/* (its resonator at half the rate: two of its steps in one) */
		const float r2 = -k->c2, c1 = k->c1 * k->c1 - 2.0f * r2, c2 = -r2 * r2, dc = k->dec * k->dec, dd = 0.7f * (1.0f + dub_ks), s = 0.55f * k->vel;
		float y1 = k->y1, y2 = k->y2, e = k->env;
		if (k->n == 0) {
			/* (struck: where the full rate has it after one step and after three) */
			y2 = 0.0f;
			y1 = 0.0f;
		}
		for (int i = 0; i < B24; i++) {
			const float x = (k->n == 0 && i == 0 ? k->a * k->c1 : 0.0f) + 0.3f * lt_nz() * e, y = c1 * y1 + c2 * y2 + x;
			y2 = y1;
			y1 = y;
			e *= dc;
			LT_OUT(s * y, dr_gl[L_RIM], dr_gr[L_RIM], 0.4f, dd);
		}
		k->y1 = y1;
		k->y2 = y2;
		k->env = e;
		k->n += SUB;
		k->on = k->n <= (int)(0.15f * SR);
	}
	k = &dr[L_TOM];
	if (k->on && k->gk) {
		k->f0 = 180.0f + (k->f0 - 180.0f) * p2(48.0f * lg2(k->pe));
		svf_set(&k->fc, k->f0, 0.45f);
		const svf_c c = lt_c24(&k->fc);
		const float dc = k->dec * k->dec, s = 0.8f * 0.74f * k->vel;
		float e = k->env;
		for (int i = 0; i < B24; i++) {
			const int n = k->n + 2 * i;
			const float y = s * lt_bp(&k->fs, &c, lt_nz()) * e * (n < 96 ? (float)n * (1.0f / 96.0f) : 1.0f);
			e *= dc;
			LT_OUT(y, dr_gl[L_TOM], dr_gr[L_TOM], 0.2f, 0.3f);
			k->lastl = y * dr_gl[L_TOM] * drum_out_g;
			k->lastr = y * dr_gr[L_TOM] * drum_out_g;
		}
		k->env = e;
		k->n += SUB;
		k->on = e >= 1e-4f;
	} else if (k->on) {
		const float dc = k->dec * k->dec, s = 0.9f * k->vel, pe1 = k->pe * 0.97628f, dp = (pe1 - k->pe) * (1.0f / B24);
		float e = k->env, pe = k->pe;
		uint32_t q = (uint32_t)(k->ph * 4294967040.0f);
		for (int i = 0; i < B24; i++) {
			pe += dp;
			q += (uint32_t)(k->f0 * (1.0f + 0.5f * pe) * (4294967296.0f / 24000.0f));
			const float y = s * gv_sq(q) * e;
			e *= dc;
			LT_OUT(y, dr_gl[L_TOM], dr_gr[L_TOM], 0.2f, 0.0f);
			k->lastl = y * dr_gl[L_TOM] * drum_out_g;
			k->lastr = y * dr_gr[L_TOM] * drum_out_g;
		}
		k->pe = pe1;
		k->env = e;
		k->ph = (float)(q >> 8) * (1.0f / 16777216.0f);
		k->on = e >= 1e-4f;
	}
	k = &dr[L_BRUSH];
	if (k->on && brush > 0.01f) {
		const float pos = (float)k->n / k->len;
		if (pos >= 1.0f)
			k->on = 0;
		else {
			svf_set(&k->fc, k->f0 * (1.0f + 0.3f * sinv(pos + k->c1 + 0.25f)), 0.9f);
			const svf_c c = lt_c24(&k->fc);
			pan_gains(k->dir * 0.52f * sinv(pos + k->c1), &dr_gl[L_BRUSH], &dr_gr[L_BRUSH]);
			const float half = sinv(0.5f * pos), a1 = half * half * (0.72f + 0.28f * sinv(2.0f * pos + 0.25f)), s = 0.42f * 0.74f * brush * k->vel, da = (a1 - k->a) * s * (1.0f / B24);
			float a = k->a * s;
			for (int i = 0; i < B24; i++) {
				a += da;
				const float y = lt_bp(&k->fs, &c, lt_nz()) * a;
				LT_OUT(y, dr_gl[L_BRUSH], dr_gr[L_BRUSH], 0.4f, 0.0f);
			}
			k->a = a1;
			k->n += SUB;
		}
	} else
		k->on = 0;
	const float c = snd[S_CRUNCH];
	if (c > 0.01f) {
		const float g = 1.0f + 6.0f * c, q = p2(13.0f - 9.0f * c), rq = 1.0f / q, iq = c * 1.6f / (1.0f + 2.0f * c), st = 2.0f / (1.0f + 3.0f * c);
		for (int i = 0; i < B24; i++) {
			crunch_ph += st;
			if (crunch_ph >= 1.0f) {
				crunch_ph -= 1.0f;
				crunch_ph = crunch_ph > 1.0f ? 0.0f : crunch_ph;
				crunch_hold[0] = (float)roundi(s24_sat(L[i] * g) * q) * rq;
				crunch_hold[1] = (float)roundi(s24_sat(R[i] * g) * q) * rq;
			}
			L[i] += crunch_hold[0] * iq - c * L[i];
			R[i] += crunch_hold[1] * iq - c * R[i];
		}
	}
	stir_a += (stir_want - stir_a) * 0.0096f;
	if (stir_a > 1e-5f)
		for (int i = 0; i < B24; i++) {
			stir_y += 0.36f * (0.70f * lt_nz() - stir_y);
			L[i] += stir_y * stir_a;
			R[i] += stir_y * stir_a;
		}
	const float xa = snd[S_XOR];
	if (xa > 0.01f) {
		const int sh = 16 - (11 - (int)(6.0f * clampf(xa, 0.0f, 1.0f)));
		const float xm = 0.2f + 0.7f * clampf(xa, 0.0f, 1.0f), mk = 1.3f, wet = xm * mk * (1.0f / 32768.0f) * (float)(1 << sh), dk = (1.0f - xm) * mk;
		float *x[2] = {L, R};
		for (int j = 0; j < 2; j++) {
			int32_t was = xor_prev[j];
			for (int i = 0; i < B24; i++) {
				const int32_t q = (int32_t)(clampf(x[j][i], -1.0f, 1.0f) * 32767.0f) >> sh;
				x[j][i] = x[j][i] * dk + (float)(q ^ (was >> 1)) * wet;
				was = q;
			}
			xor_prev[j] = was;
		}
	}
	const float lv = snd[S_DR_LVL] * 0.6f * mg4[3] * arr_g[3], dt = arr_glue == LL_GLUE_DUB ? 3.0f : 1.0f, d = (lv - lt_dn) * (1.0f / B24);
	float g = lt_dn;
	for (int i = 0; i < B24; i++) {
		g += d;
		L[i] *= g;
		R[i] *= g;
		V[i] *= g;
		D[i] *= g * dt;
	}
	drum_out_g = lt_dn = lv;
}
/* the cuts, on what goes to the sides and to the echo and the room */
static tune_eq lt_dqs, lt_hqs;
static void lt_cuts(tune_eq *q, tune_eq *qs, int g, float *l, float *r, float *v, float *d)
{
	te_set(q, 1.0f, lt_cl[g], lt_ch[g]);
	te_set(qs, 1.0f, lt_cl[g], lt_ch[g]);
	if (te_tick(q)) {
		te_run(q, 0, l, B24);
		te_run(q, 1, r, B24);
		te_done(q);
	}
	LT_MK(60);
	if (te_tick(qs)) {
		te_run(qs, 0, v, B24);
		te_run(qs, 1, d, B24);
		te_done(qs);
	}
}
static void lt_kit24(void)
{
	LT_MK(LG_DRUMS);
	float b[4][B24];
	for (int c = 0; c < 4; c++)
		for (int i = 0; i < B24; i++)
			b[c][i] = 0.0f;
	lt_drums24(b[0], b[1], b[2], b[3]);
	lt_cuts(&lt_dq, &lt_dqs, LG_DRUMS, b[0], b[1], b[2], b[3]);
#ifdef LT_WEIGH
	LT_MK(LG_DRUMS);
	{	/* (into the mix, the room and the echo) */
		static float wb[4][B24];
		for (int c = 0; c < 4; c++)
			for (int i = 0; i < B24; i++)
				wb[c][i] = 0.5f * wb[c][i] + b[c][i];
	}
	LT_MK(60);
#endif
	for (int c = 0; c < 4; c++)
		lt_up(&lt_dh[c], b[c], lt_d48[c]);
	LT_MK(22);
}

/* ---- the ticks and hats: at half the rate, from the same ones ---- */
static float lt_h48[4][48];
static lt_hb lt_hh[4];
static void lt_ticks24(void)
{
	LT_MK(LG_HATS);
	float b[4][B24], *L = b[0], *R = b[1], *V = b[2], *D = b[3];
	for (int c = 0; c < 4; c++)
		for (int i = 0; i < B24; i++)
			b[c][i] = 0.0f;
	float met[B24];
	int hats = 0;
	for (int k = 0; k < NCRK; k++)
		hats |= ck[k].on && ck[k].hat && ck[k].wait < SUB;
	if (hats) {
		int n[B24] = {0};
		for (int j = 0; j < 6; j++) {
			uint32_t q = (uint32_t)(ck_met[j] * 4294967040.0f);
			const uint32_t d = (uint32_t)(MET_HZ[j] * 2.3f * (4294967296.0f / 24000.0f));
			for (int i = 0; i < B24; i++) {
				q += d;
				n[i] += (int)(q >> 31);
			}
			ck_met[j] = (float)(q >> 8) * (1.0f / 16777216.0f);
		}
		for (int i = 0; i < B24; i++)
			met[i] = 0.55f * (1.0f / 6.0f) * (6.0f - 2.0f * (float)n[i]);
	}
	for (int k = 0; k < NCRK; k++) {
		crackle *c = &ck[k];
		if (!c->on)
			continue;
		if (c->wait >= SUB) {
			c->wait -= SUB;
			continue;
		}
		const int at = c->wait > 0 ? c->wait / 2 : 0;
		c->wait = 0;
		const float dc = c->dec * c->dec, mg = c->hat ? mg4[3] * arr_g[3] : mg4[3], gl = c->gl * mg, gr = c->gr * mg, sv = c->send, sd = 0.6f * c->send;
		float e = c->env * c->amp, h1 = c->h1, h2 = c->h2, lp = c->lp;
		const float lk = s24_a2(c->lk), hs = env_slow * 1.2f;
		for (int i = at; i < B24; i++) {
			float g = e, y;
			if (c->ramp > 0) {
				g *= 1.0f - (float)c->ramp * (1.0f / 17.0f);
				c->ramp -= 2;
			}
			if (c->hat) {                                /* (above some 7 kHz: at half the rate the noise a little louder for what is lost over 12) */
				const float m = met[i] + 0.8f * lt_nz();
				h1 += 0.80f * (m - h1);
				const float a = m - h1;
				h2 += 0.80f * (a - h2);
				y = (a - h2) * g * 5.2f;
			} else if (c->ghost) {
				const float x = 1.15f * lt_nz();
				lp += lk * (x - lp);
				y = (lp + hs * (x - lp)) * g;
			} else {
				const float x = lt_nz();
				lp += lk * ((x - c->hz) - lp);
				c->hz = x;
				y = lp * g;
			}
			e *= dc;
			L[i] += y * gl;
			R[i] += y * gr;
			V[i] += y * sv;
			D[i] += y * sd;
		}
		c->h1 = h1;
		c->h2 = h2;
		c->lp = lp;
		c->env = c->amp > 1e-9f ? e / c->amp : 0.0f;
		c->on = c->env >= 1e-4f;
	}
	lt_cuts(&lt_hq, &lt_hqs, LG_HATS, b[0], b[1], b[2], b[3]);
#ifdef LT_WEIGH
	LT_MK(LG_HATS);
	{
		static float wb[4][B24];
		for (int c = 0; c < 4; c++)
			for (int i = 0; i < B24; i++)
				wb[c][i] = 0.5f * wb[c][i] + b[c][i];
	}
#endif
	LT_MK(60);
	for (int c = 0; c < 4; c++)
		lt_up(&lt_hh[c], b[c], lt_h48[c]);
	LT_MK(22);
}

/* ---- the wind, the siren and the hammer: v23's, at half the rate ---- */
static float lt_w48[2][48], lt_y48[2][48];
static lt_hb lt_wh[4];
static struct { svf_s st[2]; float pk[2][3], a, lo, bp, sg, hl, hg; tune_eq q; int si, hm; } lt_ar;
static void lt_wind24(void)
{
	LT_MK(LG_WIND);
	const float wlp = clampf(snd[S_WIND_LP], 0.0f, 1.0f), m = wind_m;
	const float to = clampf(cur[LP_NOISE], 0.0f, 1.0f) * play_s * 0.3f * gust_g * mg4[0] * (1.0f - 0.25f * m) * (1.0f - 0.55f * snd[S_THICK] * m) * (1.0f - 0.6f * wlp);
	const float lo = 0.4f + 0.45f * m + 0.4f * wlp, bp = (0.75f - 0.35f * m) * (1.0f - 0.7f * wlp);
	float b[2][B24];
	if (to < 1.5e-4f && lt_ar.a < 1.5e-4f) {
		for (int c = 0; c < 2; c++)
			for (int i = 0; i < 48; i++)
				lt_w48[c][i] = 0.0f;
		lt_ar.a = to;
		LT_MK(22);
		return;
	}
	svf_c k;
	svf_set(&k, lt_oct[LG_WIND] * fc_base * 1.6f * p2(-2.5f * m - 1.5f * snd[S_THICK] * m - 2.0f * wlp) * 2.0f, wind_c.k);
	const float bk = bp * k.k;
	const float d = (to - lt_ar.a) * (1.0f / B24);
	for (int c = 0; c < 2; c++) {
		svf_s *f = &lt_ar.st[c];
		float *p = lt_ar.pk[c], a = lt_ar.a, z1 = f->ic1, z2 = f->ic2;
		for (int i = 0; i < B24; i++) {              /* (half the samples: twice the noise in each Hz, so 0.707 of it) */
			float x = 0.7071f * lt_nz();
			if (m > 0.001f) {
				p[0] = 0.995306f * p[0] + x * 0.197859f;
				p[1] = 0.927369f * p[1] + x * 0.582062f;
				p[2] = 0.3249f * p[2] + x * 1.652834f;
				x += m * (0.22f * (p[0] + p[1] + p[2] + x * 0.1848f) - x);
			}
			const float v3 = x - z2, v1 = k.a1 * z1 + k.a2 * v3, v2 = z2 + k.a2 * z1 + k.a3 * v3;
			z1 = 2.0f * v1 - z1;
			z2 = 2.0f * v2 - z2;
			a += d;
			b[c][i] = (lo * v2 + bk * v1) * a;
		}
		f->ic1 = z1;
		f->ic2 = z2;
	}
	lt_ar.a = to;
	te_set(&lt_ar.q, 1.0f, lt_cl[LG_WIND], lt_ch[LG_WIND]);
	if (te_tick(&lt_ar.q)) {
		te_run(&lt_ar.q, 0, b[0], B24);
		te_run(&lt_ar.q, 1, b[1], B24);
		te_done(&lt_ar.q);
	}
	LT_MK(60);
	lt_up(&lt_wh[0], b[0], lt_w48[0]);
	lt_up(&lt_wh[1], b[1], lt_w48[1]);
	LT_MK(22);
}
/* a siren or a knock is a slim one's from its beginning to its end */
static void lt_far24(void)
{
	float b[2][B24] = {{0}};
	if (sn_t <= 0.0015f)
		lt_ar.si = lt_slim[LG_SIREN];
	if (hm_env <= 1e-4f || hm_n == 0.0f)
		lt_ar.hm = lt_slim[LG_HAMMER];
	const int s = lt_ar.si && sn_t > 0.0f, h = lt_ar.hm && hm_env > 1e-4f;
	static int was;
	if (s) {
		LT_MK(LG_SIREN);
		sn_t += (float)SUB / SR;
		const float tgt = sn_t < sn_len ? 1.0f : 0.0f, k = tgt > sn_env ? 0.0008f : 0.0003f, g = 0.007f * mg4[0] * play_s, dg = (g - lt_ar.sg) * (1.0f / B24);
		float u = sn_t * sn_rate;
		u -= (float)(int)u;
		const uint32_t d = (uint32_t)(sn_f * p2(0.7f * u * u) * lt_oct[LG_SIREN] * (4294967296.0f / 24000.0f));
		uint32_t q = (uint32_t)(sn_ph * 4294967040.0f);
		for (int i = 0; i < B24; i++) {
			sn_env += (tgt - sn_env) * k;
			q += d;
			lt_ar.sg += dg;
			b[0][i] = (sinv((float)(q >> 8) * (1.0f / 16777216.0f)) + 0.2f * sinv((float)((q << 1) >> 8) * (1.0f / 16777216.0f))) * sn_env * lt_ar.sg;
		}
		sn_ph = (float)(q >> 8) * (1.0f / 16777216.0f);
		if (sn_t > sn_len + 1.5f)
			sn_t = sn_env = 0.0f;
	} else
		lt_ar.sg = 0.007f * mg4[0] * play_s;
	if (h) {
		LT_MK(LG_HAMMER);
		const float g = hm_vel * snd[S_HAMMER] * play_s, dg = (g - lt_ar.hg) * (1.0f / B24);
		if (hm_n == 0.0f)
			lt_ar.hg = g;
		const uint32_t d = (uint32_t)(hm_f * (1.0f + 0.8f * hm_env * hm_env) * lt_oct[LG_HAMMER] * (4294967296.0f / 24000.0f));
		uint32_t q = (uint32_t)(hm_ph * 4294967040.0f);
		const float n = hm_n < 400.0f ? 0.6f : 0.0f;
		for (int i = 0; i < B24; i++) {
			q += d;
			hm_lp += (0.7071f * lt_nz() - hm_lp) * 0.1536f;
			lt_ar.hg += dg;
			b[1][i] = (sinv((float)(q >> 8) * (1.0f / 16777216.0f)) * hm_env + n * hm_lp) * lt_ar.hg;
			hm_env *= 0.9993001f;
		}
		hm_ph = (float)(q >> 8) * (1.0f / 16777216.0f);
		hm_n += (float)SUB;
	}
	LT_MK(60);
	was = s || h ? 3 : was > 0 ? was - 1 : 0;
	if (was)
		for (int c = 0; c < 2; c++)
			lt_up(&lt_wh[2 + c], b[c], lt_y48[c]);
	LT_MK(22);
}

/* ---- the effects ---- */
#include "slim/lt_cal.h"
#define LT_LAT 34                       /* the page hands a block on this many samples (24 kHz) late: its 48 kHz ones collected, brought down and up again */
static struct { float in[2][48], out[2][48], w[FX_K]; lt_hd d[2]; lt_hb u[2]; int on; } lt_p_[FX_N];
static struct { float out[2][48]; lt_hb u[2]; } lt_late[2];         /* Glag's echo and room: into the last stage, past v23's tape, drive and glue */
static s24_cho lt_cho;
static s24_juno lt_juno;
static s24_dly lt_dly;
static s24_fdn lt_fdn;
static s24_grit lt_grit;
static s24_dist lt_dist;
static s24_tape lt_tape;
static s24_lev lt_lev;
static float lt_genv, lt_gg = 1.0f, lt_gl[2][B24], lt_us[2], lt_rsz[2] = {1.0f, 1.0f};
static int lt_gsin, lt_gsfirst, lt_damt = 2, lt_div = -1;
static int lt_isg(int e) { return lt_fk[e] >= 2 && lt_fk[e] < 9; }
static void lt_fxzero(int e, int k)
{
	const int g = k >= 2 && k < 9;
#define Z_(x) do { unsigned char *p_ = (unsigned char *)&(x); for (unsigned i_ = 0; i_ < sizeof(x); i_++) p_[i_] = 0; } while (0)
	if (e == FX_CHO && k == 1)
		Z_(lt_cho);
	else if (e == FX_CHO && k == 2)
		Z_(lt_juno);
	else if (e == FX_DLY && k == 1) {
		Z_(lt_dly);
		lt_dly.len = dly_t * 0.25f;
	} else if (e == FX_DLY && k == 2)
		gs_empty(1, 0);
	else if (e == FX_ROOM && k == 1)
		Z_(lt_fdn);
	else if (e == FX_ROOM && g)
		gs_empty(0, 1);
	else if (e == FX_TAPE && k == 1) {
		Z_(lt_tape);
		lt_fill |= 2;                                      /* (a tape begins as if what sounds had sounded all along: no step when its 5 ms are over) */
	} else if (e == FX_GRIT && k == 1)
		Z_(lt_grit);
	else if (e == FX_GRIT && g)
		Z_(lt_dist);
	else if (e == FX_GLUE && k == 0) {
		glue_env = lt_genv;
		glue_g = lt_gg;
	} else if (e == FX_GLUE) {
		if (lt_fw[e][k == 1 ? 9 : 1] <= 0.0f) {            /* (from none to slim and back the leveler goes on) */
			Z_(lt_lev);
			lt_genv = glue_env;
			lt_gg = glue_g;
		}
	} else if (k == 0 && e == FX_CHO)
		Z_(cho_buf);
	else if (k == 0 && e == FX_DLY) {
		Z_(dly_buf);
		Z_(dly_lp);
		Z_(dly_hp);
		dly_s = dly_t;
	} else if (k == 0 && e == FX_ROOM) {
		Z_(pre_buf);
		Z_(ap_buf);
		Z_(fdn_buf);
		Z_(fdn_lp);
	} else if (k == 0 && e == FX_TAPE) {
		Z_(wow_buf);
		lt_fill |= 1;
	}
}
/* with ls_init(): from nothing */
static void lt_begin(void)
{
	Z_(lt_p_);
	Z_(lt_late);
	Z_(lt_rs);
	Z_(lt_cho);
	Z_(lt_juno);
	Z_(lt_dly);
	lt_dly.len = 7200.0f;
	Z_(lt_fdn);
	Z_(lt_grit);
	Z_(lt_dist);
	Z_(lt_tape);
	Z_(lt_lev);
	Z_(lt_ph);
	Z_(lt_dh);
	Z_(lt_hh);
	Z_(lt_p48);
	Z_(lt_d48);
	Z_(lt_h48);
	Z_(lt_w48);
	Z_(lt_y48);
	Z_(lt_wh);
	Z_(lt_ar);
	Z_(lt_psl);
	Z_(lt_psr);
	Z_(lt_t.s);
	lt_genv = 0.0f;
	lt_gg = 1.0f;
	lt_dn = 0.0f;
	lt_rn = 0x2545F491u ^ rng;
	for (int w = 0; w < 6; w++)
		for (int b = 0; b < LT_B; b++)
			lt_rg[w][b] = 1.0f;
	for (int w = 0; w < 6; w++)
		lt_still[w] = 0;
	for (int e = 0; e < FX_N; e++)
		for (int k = 0; k < FX_K; k++)
			lt_fw[e][k] = lt_p_[e].w[k] = k == lt_fk[e] ? 1.0f : 0.0f;
	lt_fmv = 0;
	lt_plain = 1;
	for (int e = 0; e < FX_N; e++)
		lt_plain &= lt_fk[e] == 0;
	for (int g = 0; g < LG_N; g++) {
		lt_se[g] = lt_seT[g];
		lt_sv[g] = lt_svT[g];
		lt_sw[g] = lt_slim[g] ? 1.0f : 0.0f;
	}
	lt_whose();
	lt_am[0] = lt_amT[0];
	lt_am[1] = lt_amT[1];
	if (!lt_gsin || lt_isg(FX_DLY) || lt_isg(FX_ROOM)) {
		lt_gsin = 1;
		gs_init(GV_SIN);
		lt_gsfirst = 1;
	}
}
static void lt_effect(int e, int k)
{
	lt_first();
	if (e < 0 || e >= FX_N || k < 0 || k >= FX_K || lt_fk[e] == k)
		return;
	const int was = lt_fk[e];
	lt_fk[e] = (uint8_t)k;
	/* (from one of Glag's rooms to another: its own way, the old one out over 80 ms, the new one in; a distortion's kind too is the same player's) */
	if ((e == FX_ROOM || e == FX_GRIT) && was >= 2 && was < 9 && k >= 2 && k < 9) {
		lt_fw[e][k] = lt_fw[e][was];
		lt_p_[e].w[k] = lt_p_[e].w[was];
		lt_fw[e][was] = lt_p_[e].w[was] = 0.0f;
	} else if (lt_fw[e][k] <= 0.0f)
		lt_fxzero(e, k);
	lt_plain = 0;
	lt_fmv = 1;
	lt_whose();
}
/* a sample of the way from one kind to another, 20 ms */
static void lt_fade(void)
{
	int more = 0, own = 1;
	for (int e = 0; e < FX_N; e++)
		for (int k = 0; k < FX_K; k++) {
			const float to = lt_fk[e] == k ? 1.0f : 0.0f, d = to - lt_fw[e][k];
			if (d != 0.0f) {
				const float s = 1.0f / 960.0f;
				lt_fw[e][k] = d < s && d > -s ? to : lt_fw[e][k] + (d > 0.0f ? s : -s);
				more = 1;
			}
			own &= k == 0 || lt_fw[e][k] == 0.0f;
		}
	for (int g = LG_PAD; g <= LG_WIND; g += LG_WIND - LG_PAD) {
		const float to = lt_slim[g] ? 1.0f : 0.0f, d = to - lt_sw[g], s = 1.0f / 960.0f;
		if (d != 0.0f) {
			lt_sw[g] = d < s && d > -s ? to : lt_sw[g] + (d > 0.0f ? s : -s);
			more = 1;
		}
	}
	lt_fmv = more;
	if (!more) {
		lt_plain = own;
		lt_whose();
	}
}
/* one block of effect e, of each kind of it that is heard: in -> out, 24 kHz */
static void lt_kinds(int e, float (*in)[B24], float (*out)[B24], float (*late)[B24])
{
	const int h = eng ? eng->out.harbor & 15 : 0;
	const s24_lev lev = lt_lev;                            /* (the leveler is both kinds' of glue: while one goes over into the other, each from the same place) */
	const float lvs = lv_s, lvg = lv_g;
	for (int k = 1; k < FX_K; k++) {
		const float w0 = lt_p_[e].w[k], w1 = lt_fw[e][k];
		lt_p_[e].w[k] = w1;
		if ((w0 == 0.0f && w1 == 0.0f) || (k == 9 && e != FX_GLUE))   /* (none: what goes past it is lt_dry()'s, lt_chorus()'s) */
			continue;
		float y[2][B24];
		int to_late = 0;
		for (int c = 0; c < 2; c++)
			for (int i = 0; i < B24; i++)
				y[c][i] = in[c][i];
		LT_MK(40 + e);
		if (e == FX_CHO) {
			if (k == 1)
				s24_chorus(&lt_cho, GV_SIN, in[0], in[1], y[0], y[1], LT_LAT);
			else if (k == 2) {
				s24_juno_run(&lt_juno, in[0], in[1], y[0], y[1]);
				for (int i = 0; i < B24; i++) {
					y[0][i] *= LT_KC[h];
					y[1][i] *= LT_KC[h];
				}
			} else
				Z_(y);                               /* (8, for slim/cal.py: none at all) */
		} else if (e == FX_DLY) {
			if (k == 1) {
				const float fb = clampf(snd[S_DLY_FB] + 0.15f * env_slow + arr_fb + dub_fb, 0.0f, 0.85f);
				const float a2 = s24_a2(s24_a2(dly_a < 0.999f ? dly_a : 0.999f)), h2 = dly_hpk * 4.0f;
				s24_echo(&lt_dly, in[0], y[0], y[1], dly_t * 0.25f, fb, clampf(snd[S_DLY_PP], 0.0f, 1.0f), a2, h2 < 0.9f ? h2 : 0.9f, LT_LAT);
			} else if (k == 2) {
				const float g = LT_KE[h] * (0.6f + 0.4f * clampf(snd[S_DLY_FB], 0.0f, 1.0f));
				for (int i = 0; i < B24; i++)
					y[0][i] = in[0][i] * g;
				float el[B24], er[B24];
				gs_echo(y[0], el, er);
				const float m = gs_emix();
				LT_MK(60);
				for (int i = 0; i < B24; i++) {
					el[i] = lt_ret(4, 0, el[i]);
					er[i] = lt_ret(4, 1, er[i]);
					lt_gl[0][i] = el[i];
					lt_gl[1][i] = er[i];
					y[0][i] = m * el[i];
					y[1][i] = m * er[i];
				}
				to_late = 1;
			}
		} else if (e == FX_ROOM) {
			if (k == 1) {
				static float g[8], was = -1.0f;
				static int at;
				const float size = clampf(snd[S_VERB_SIZE] + 0.35f * env_slow, 0.0f, 1.0f), rt = 0.6f + 9.4f * size * size;
				for (int j = was < 0.0f ? 0 : at; j < (was < 0.0f ? 8 : at + 1); j++)       /* (one line's a millisecond) */
					g[j] = p2(-9.9657843f * (float)S24_LEN[j] / (rt * 12000.0f));
				at = (at + 1) & 7;
				was = rt;
				s24_room(&lt_fdn, in[0], y[0], y[1], pre_d * 0.25f, g, s24_a2(s24_a2(fdn_damp)), LT_LAT);
			} else if (k < 9) {
				LT_MK(60);
				const float g = 0.5f * LT_KV[k == 6 ? 1 : (k - 2) & 3][h] * (0.2f + 0.5f * clampf(snd[S_VERB_SIZE], 0.0f, 1.0f));
				const int both = lt_fw[FX_DLY][2] > 0.0f;
				float v[B24];
				for (int i = 0; i < B24; i++)
					v[i] = g * in[0][i] + (both ? 0.25f * (lt_gl[0][i] + lt_gl[1][i]) : 0.0f);
				LT_MK(42);
				gs_room(v, y[0], y[1]);
				LT_MK(60);
				for (int i = 0; i < B24; i++) {
					y[0][i] = lt_ret(5, 0, y[0][i]);
					y[1][i] = lt_ret(5, 1, y[1][i]);
				}
				to_late = 1;
			}
		} else if (e == FX_TAPE) {
			if (lt_fill & 2) {
				lt_fill &= ~2;
				for (int c = 0; c < 2; c++)
					for (int i = 0; i < S24_WOW; i++)
						lt_tape.b[c][i] = in[c][0];
			}
			if (k == 1)
				s24_wow(&lt_tape, GV_SIN, y[0], y[1], clampf(snd[S_WOW], 0.0f, 1.0f), LT_LAT);
		} else if (e == FX_GRIT) {
			if (k == 1) {
				const float lf = clampf(snd[S_LOFI], 0.0f, 1.0f);
				s24_grit_run(&lt_grit, y[0], y[1], clampf(snd[S_DRIVE], 0.0f, 1.0f), lf, lf > 0.005f ? p2(14.0f - 9.0f * lf) : 1.0f);
			} else if (k < 6) {
				s24_dist_run(&lt_dist, y[0], 0, (k - 2) & 3, lt_damt);
				s24_dist_run(&lt_dist, y[1], 1, (k - 2) & 3, lt_damt);
				for (int i = 0; i < B24; i++) {
					y[0][i] *= LT_KG[k - 1][h];
					y[1][i] *= LT_KG[k - 1][h];
				}
			}
		} else {                                             /* (the leveler of the two entrances stays, glue or not) */
			lt_lev = lev;
			lv_s = lvs;
			lv_g = lvg;
			const float g0 = lv_g;
			lv_g += (lv_gt - lv_g) * (lv_gt < lv_g ? 1.0f / 10.0f : 1.0f / 1500.0f);
			if (eng && (eng->out.harmony == 4 || eng->out.harmony == 8 || lv_g < 0.9999f))
				s24_level(&lt_lev, &lv_s, y[0], y[1], s24_a2(lv_a < 0.999f ? lv_a : 0.999f), g0 * lv_mk, lv_g * lv_mk);
			if (k != 9) {
				const float amt = clampf(0.1f + snd[S_GLUE], 0.0f, 1.0f), thr = -10.0f - 12.0f * amt, ratio = 1.5f + 4.5f * amt, knee = 6.0f, over = 6.0206f * lg2(lt_genv + 1e-6f) - thr;
				const float gr = (over <= -knee ? 0.0f : over >= knee ? over : (over + knee) * (over + knee) / (4.0f * knee)) * (1.0f - 1.0f / ratio);
				const float to = p2((-thr * (1.0f - 1.0f / ratio) * 0.25f - gr) * 0.16610f), was = lt_gg;
				lt_gg += (to - lt_gg) * 0.62f;
				s24_glue(&lt_genv, y[0], y[1], was, lt_gg);
			} else
				for (int i = 0; i < B24; i++) {
					y[0][i] *= LT_KL[h];
					y[1][i] *= LT_KL[h];
				}
		}
		LT_MK(60);
		float (*o)[B24] = to_late ? late : out;
		const float d = (w1 - w0) * (1.0f / B24);
		for (int c = 0; c < 2; c++) {
			float w = w0;
			for (int i = 0; i < B24; i++) {
				w += d;
				o[c][i] += w * y[c][i];
			}
		}
	}
}
/* effect e's other kinds, a sample at 48 kHz: in, and what came of the block before */
static int lt_port(int e, int sp, float a, float b, float *x, float *y)
{
	float any = 0.0f;
	for (int k = 1; k < (e == FX_GLUE ? FX_K : FX_K - 1); k++)
		any += lt_fw[e][k] + lt_p_[e].w[k];
	*x = *y = 0.0f;
	if (any <= 0.0f && !lt_p_[e].on)
		return 0;
	if (!lt_p_[e].on) {
		Z_(lt_p_[e].in);
		Z_(lt_p_[e].out);
		Z_(lt_p_[e].d);
		Z_(lt_p_[e].u);
		for (unsigned i = 0; i < sizeof(lt_p_[e].d[0]) / sizeof(float); i++) {     /* (as if it had been there all along: no step) */
			((float *)&lt_p_[e].d[0])[i] = a;
			((float *)&lt_p_[e].d[1])[i] = b;
		}
		lt_p_[e].on = 1;
	}
	lt_p_[e].in[0][sp] = a;
	lt_p_[e].in[1][sp] = b;
	*x = lt_p_[e].out[0][sp];
	*y = lt_p_[e].out[1][sp];
	if (sp == SUB - 1) {
		const int one = e == FX_DLY || e == FX_ROOM;
		float in[2][B24], out[2][B24] = {{0}}, late[2][B24] = {{0}};
		LT_MK(60);
		lt_down(&lt_p_[e].d[0], lt_p_[e].in[0], in[0]);
		if (one)
			for (int i = 0; i < B24; i++)
				in[1][i] = 0.0f;
		else
			lt_down(&lt_p_[e].d[1], lt_p_[e].in[1], in[1]);
		if (e == FX_DLY && lt_fw[FX_DLY][2] <= 0.0f)
			Z_(lt_gl);
		lt_kinds(e, in, out, late);
		LT_MK(60);
		for (int c = 0; c < 2; c++)
			lt_up(&lt_p_[e].u[c], out[c], lt_p_[e].out[c]);
		if (one)
			for (int c = 0; c < 2; c++)
				lt_up(&lt_late[e - FX_DLY].u[c], late[c], lt_late[e - FX_DLY].out[c]);
		if (any <= 0.0f)
			lt_p_[e].on = 0;
		LT_MK(22);
	}
	return 1;
}
#define LT_FW(e, k) lt_fw[e][k]
static inline void lt_chorus(int sp, float cl, float cr, float *l, float *r, float *send)
{
	float a, b;
	lt_port(FX_CHO, sp, cl, cr, &a, &b);
	const float n = LT_FW(FX_CHO, 9);
	a = a * lt_fx + n * cl;
	b = b * lt_fx + n * cr;
	*l += a;
	*r += b;
	*send += 0.3f * (a + b);
}
static inline void lt_echo(int sp, float dsend, float *l, float *r, float *send)
{
	float a, b;
	if (!lt_port(FX_DLY, sp, dsend, 0.0f, &a, &b))
		return;
	const float m = clampf(snd[S_DLY_MIX] + arr_dly, 0.0f, 1.0f) * lt_am[0];
	*l += m * a;
	*r += m * b;
	/* (Glag's goes into its own room by itself, into v23's here) */
	const float w = LT_FW(FX_ROOM, 0) + LT_FW(FX_ROOM, 1);
	*send += 0.5f * (m * (a + b) + w * (lt_late[0].out[0][sp] + lt_late[0].out[1][sp]));
}
static inline void lt_rooms(int sp, float send, float *wl, float *wr)
{
	float a, b;
	lt_port(FX_ROOM, sp, send, 0.0f, &a, &b);
	*wl = *wl * LT_FW(FX_ROOM, 0) + a;
	*wr = *wr * LT_FW(FX_ROOM, 0) + b;
}
/* own: what came of v23's own way with l and r */
static inline void lt_dry(int e, int sp, float l, float r, float off, float *ol, float *or_)
{
	float a, b;
	lt_port(e, sp, l, r, &a, &b);
	*ol = LT_FW(e, 0) * *ol + off * l + a;
	*or_ = LT_FW(e, 0) * *or_ + off * r + b;
}
static void post_dry(float *pl, float *pr);
static void lt_post(int sp, float *l, float *r)
{
	const int h = eng ? eng->out.harbor & 15 : 0;
	float a = *l, b = *r;
	if (LT_FW(FX_GRIT, 0) > 0.0f) {
		lt_split = 1;
		post_dry(&a, &b);
	}
	lt_dry(FX_GRIT, sp, *l, *r, LT_FW(FX_GRIT, 9) * LT_KG[0][h], &a, &b);
	float c = a, d = b;
	if (LT_FW(FX_GLUE, 0) > 0.0f) {
		lt_split = 2;
		post_dry(&c, &d);
	}
	lt_split = 0;
	lt_dry(FX_GLUE, sp, a, b, 0.0f, &c, &d);
	*l = c + lt_late[0].out[0][sp] + lt_late[1].out[0][sp];
	*r = d + lt_late[0].out[1][sp] + lt_late[1].out[1][sp];
}
/* each ms: Glag's echo and room set as Quadrants' Glag is for this harbor (lq.c, patch()) */
static void lt_space_ms(void)
{
	if (lt_smv > 0) {
	lt_smv--;
	for (int g = 0; g < LG_N; g++) {
		lt_se[g] += (lt_seT[g] - lt_se[g]) * 0.1f;
		lt_sv[g] += (lt_svT[g] - lt_sv[g]) * 0.1f;
		if (absf(lt_seT[g] - lt_se[g]) < 1e-3f)
			lt_se[g] = lt_seT[g];
		if (absf(lt_svT[g] - lt_sv[g]) < 1e-3f)
			lt_sv[g] = lt_svT[g];
	}
	for (int k = 0; k < 2; k++) {
		lt_am[k] += (lt_amT[k] - lt_am[k]) * 0.1f;
		if (absf(lt_amT[k] - lt_am[k]) < 1e-3f)
			lt_am[k] = lt_amT[k];
	}
	}
	if (lt_fw[FX_DLY][2] <= 0.0f && !lt_isg(FX_ROOM))
		return;
	float bpm = 15.0f / (grid > 0.01f ? grid : 0.25f);
	const float st = dly_t / (SR * (grid > 0.01f ? grid : 0.25f));
	while (bpm > 120.0f)
		bpm *= 0.5f;
	while (bpm < 20.0f)
		bpm *= 2.0f;
	const float m = clampf(snd[S_DLY_MIX] + arr_dly, 0.0f, 1.0f), fb = clampf(snd[S_DLY_FB] + 0.15f * env_slow + arr_fb + dub_fb, 0.0f, 0.85f);
	LT_MK(47);
	gs_rooms(lt_rsz[0], lt_rsz[1], lt_fk[FX_ROOM] == 6 ? 1.0f + lt_us[1] * (1.0f / 0.6f) : 1.0f);      /* (the small one's dial is its level: how long it rings has its own) */
	gs_set(clampf(clampf(0.15f + 0.9f * m + 0.4f * (fb - 0.5f), 0.0f, 1.0f) + lt_us[0], 0.0f, 1.0f), clampf(clampf(0.15f + 0.8f * wet_g, 0.0f, 1.0f) + (lt_fk[FX_ROOM] == 6 ? 0.0f : lt_us[1]), 0.0f, 1.0f), bpm,
		lt_div >= 0 ? lt_div : st < 2.5f ? 5 : st < 3.5f ? 6 : st < 5.0f ? 7 : st < 7.0f ? 0 : 1, lt_isg(FX_ROOM) ? lt_fk[FX_ROOM] - 2 : 1);
	gs_ms(bpm);
	if (lt_gsfirst) {
		lt_gsfirst = 0;
		gs_settle();
	}
	LT_MK(22);
}

/* ---- each ms, after control(): what the slim ones sound this ms ---- */
static float lt_jo[2][4], lt_jl[2][4];          /* the kit's and the ticks' last, and a step's rest where one takes over from the other */
static int lt_jn[2];
static void lt_slim_ms(void)
{
	static uint32_t age[NSLOT];
	int notes = 0;
	lt_space_ms();
	for (int i = 0; i < NSLOT; i++) {
		if (!sl[i].on)
			continue;
		if (sl[i].age != age[i]) {
			age[i] = sl[i].age;
			lt_dress(i);
		}
		notes |= sl[i].sli || lt_slim[LT_OF[sl[i].part]];
	}
	LT_MK(22);
	if (notes)
		lt_notes();
	if (lt_slim[LG_PAD] || lt_sw[LG_PAD] > 0.0f) {
		if (cur[LP_BODY] * play_s > 0.0005f && !lt_silent(LG_PAD))
			lt_pad24();
	}
	for (int j = 0; j < 2; j++) {
		const int g = j ? LG_HATS : LG_DRUMS;
		if (lt_slim[g] != (lt_sw[g] > 0.0f)) {
			lt_sw[g] = lt_slim[g] ? 1.0f : 0.0f;
			lt_jn[j] = 1;
		}
	}
	if (lt_slim[LG_DRUMS])
		lt_kit24();
	if (lt_slim[LG_HATS])
		lt_ticks24();
	if (lt_slim[LG_WIND] || lt_sw[LG_WIND] > 0.0f)
		lt_wind24();
	if (lt_slim[LG_SIREN] || lt_slim[LG_HAMMER] || lt_ar.si || lt_ar.hm)
		lt_far24();
}
/* the kit (j 0) or the ticks (1): what it gives the sides, the room and the echo */
static inline void lt_four(int j, int sp, float (*x)[48], float lev, float sv, float se, float *l, float *r, float *v, float *d)
{
	float y[4] = {lev * x[0][sp], lev * x[1][sp], lev * sv * x[2][sp], lev * se * x[3][sp]};
	lt_see(j ? LG_HATS : LG_DRUMS, y[0]);
	*l += y[0];
	*r += y[1];
	*v += y[2];
	*d += y[3];
}
/* (no step where the one takes over from the other: a: before, b: after) */
static inline void lt_join(int j, const float *a, float *l, float *r, float *v, float *d)
{
	float *x[4] = {l, r, v, d};
	for (int c = 0; c < 4; c++) {
		const float y = *x[c] - a[c];
		if (lt_jn[j])
			lt_jo[j][c] = lt_jl[j][c] - y;
		lt_jl[j][c] = y;
		if (lt_jo[j][c] != 0.0f) {
			*x[c] += lt_jo[j][c];
			lt_jo[j][c] *= 0.985f;
			lt_jo[j][c] = absf(lt_jo[j][c]) < 1e-7f ? 0.0f : lt_jo[j][c];
		}
	}
	lt_jn[j] = 0;
}
static void lt_fxempty(void)
{
	Z_(lt_p_);
	Z_(lt_late);
	Z_(lt_rs);
	Z_(lt_cho);
	Z_(lt_juno);
	const float len = lt_dly.len;
	Z_(lt_dly);
	lt_dly.len = len;
	Z_(lt_fdn);
	Z_(lt_tape);
	for (int e = 0; e < FX_N; e++)
		for (int k = 0; k < FX_K; k++)
			lt_p_[e].w[k] = lt_fw[e][k];
	if (lt_gsin && (lt_isg(FX_DLY) || lt_isg(FX_ROOM)))
		gs_empty(1, 1);
}
/* ---- the page's side ---- */
void lt_slims(int g, int on, float lp, float hp, float oct, float se, float sv)
{
	lt_first();
	if (g < 0 || g >= LG_CH0)
		return;
	lt_cl[g] = on ? lp : 0.0f;
	lt_ch[g] = on ? hp : 0.0f;
	lt_oct[g] = on ? oct : 1.0f;
	lt_seT[g] = on ? se : 1.0f;
	lt_svT[g] = on ? sv : 1.0f;
	lt_smv = 120;
	if (lt_slim[g] != on) {
		lt_slim[g] = (uint8_t)on;
		lt_turn(g);
		if (g == LG_PAD || g == LG_WIND)
			lt_fmv = 1;
		lt_whose();
	}
}
void lt_effects(int e, int k) { lt_effect(e, k); }
/* Glag's rooms: their size, 1 as made, and how long they ring, times what they would */
void lt_rooms_(float size, float tail)
{
	lt_rsz[0] = size;
	lt_rsz[1] = tail;
}
void lt_amounts(float echo, float room, int div, int amt)
{
	lt_us[0] = echo;
	lt_us[1] = room;
	lt_amT[0] = 1.0f + echo * (1.0f / 0.6f);
	lt_amT[1] = 1.0f + room * (1.0f / 0.6f);
	lt_smv = 120;
	lt_div = div;
	lt_damt = amt < 1 ? 1 : amt > 4 ? 4 : amt;
}

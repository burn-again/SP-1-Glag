/* SPDX-License-Identifier: MIT
 * Filters and distortions that listen. Four slow oscillators that can pull each other into step; for each of the four sounds and
 * for the whole mix one filter, one distortion and four cords. A cord takes an oscillator, a loudness, a velocity, a pitch or a
 * silence to a filter, a distortion or a level. Levels are taken after the filter, so a cord from a sound to itself is a loop.
 * B: 0 the voice, 1 its answer, 2 the drums, 3 the air (one channel each, put back where they stood), 4 everything (two). */
#ifndef LAB_MONO                                                /* (a firmware's: true while one small speaker plays, and the sum's filter need not be worked out twice) */
#define LAB_MONO 0
#define LAB_PLAIN 0                                             /* (and this: true when the chip can't keep up, and the sum's filter is left out) */
#endif
enum { LB = 5, L_FT = 0, L_CUT, L_RES, L_COL, L_DT, L_AMT, L_DCOL, L_ORD, L_CORD, NL = 20 };
enum { D_CUT, D_RES, D_COL, D_AMT, D_DCOL, D_LEV, ND };
enum { NFT = 10, NDT = 8, NLF = 12, NSRC = 13 };
static struct { float g[3], m[4][5], b[LB][NL]; } Y;            /* everything one can set: life, speed, pull; oscillators; sounds */
static float LIFEX = 1, LVL[4], LTOP[4], LPK[4], QUIET, VEL_[LB], PIT[LB] = {57, 45, 45, 57, 45}, CHN[LB], HUD[73];
static int TRG[LB]; static const float *drv_;                      /* drv_: what the drums add, see drive.h */
/* its own dice, so that a filter never changes the tune */
static u32 lsd = 0x2545F491u; static u32 lrnd(void) { lsd ^= lsd << 13; lsd ^= lsd >> 17; lsd ^= lsd << 5; return lsd; }
static float lrf(void) { return (lrnd() >> 8) * (1.0f / 16777216); } static float lrb(void) { return 2 * lrf() - 1; }
static const float LD_[NLF][2] = {{0.40f, 0.5f}, {0.36f, 0.5f}, {0.42f, 0.15f}, {0.78f, 0.30f}, {0.72f, 0.35f}, {0.46f, 0.3f}, {0.66f, 0.45f}, {0.50f, 0.4f}, {0.50f, 0.6f}, {0.62f, 0.3f}, {0.40f, 0.70f}, {0.75f, 0.4f}};
static const float FD_[NFT][3] = {{0.6f, 0.3f, 0}, {0.52f, 0.45f, 0.5f}, {0.52f, 0.60f, 0.0f}, {0.48f, 0.62f, 0.0f}, {0.46f, 0.88f, 1.0f}, {0.52f, 0.60f, 0.35f}, {0.46f, 0.86f, 0.95f}, {0.22f, 0.50f, 0.60f}, {0.50f, 0.65f, 0.40f}, {0.50f, 0.60f, 0.60f}};
static const float DD_[NDT][2] = {{0.4f, 0.4f}, {0.50f, 0.25f}, {0.45f, 0.40f}, {0.50f, 0.55f}, {0.45f, 0.17f}, {0.45f, 0.50f}, {0.50f, 0.20f}, {0.55f, 0.30f}};
static void life_off(void)
{
	memset(&Y, 0, sizeof Y); Y.g[0] = Y.g[1] = 0.5f; Y.g[2] = 0.3f; LIFEX = 1;
	for (int k = 0; k < 4; k++) { Y.m[k][1] = LD_[0][0]; Y.m[k][2] = 0.5f; Y.m[k][4] = 0.5f; }
	static const signed char D0[4] = {D_CUT, D_RES, D_AMT, D_LEV}; for (int b = 0; b < LB; b++) { float *y = Y.b[b]; for (int k = 0; k < 3; k++) y[L_CUT + k] = FD_[0][k]; y[L_AMT] = DD_[0][0]; y[L_DCOL] = DD_[0][1]; for (int c = 0; c < 4; c++) { y[L_CORD + 3 * c + 1] = D0[c]; y[L_CORD + 3 * c + 2] = 0.5f; } }
}
static const signed char PART_[4] = {VOX, ANS, HIT, AIR};
static int lives(int b) { const float *y = Y.b[b]; if (y[L_FT] > 0 || y[L_DT] > 0) return 1; for (int c = 0; c < 4; c++) if (y[L_CORD + 3 * c] > 0 && (int)y[L_CORD + 3 * c + 1] == D_LEV) return 1; return 0; }
static int life_on(void) { for (int b = 0; b < LB; b++) if (lives(b)) return 1; return 0; }

/* ---------------------------------------------------------------- the slow oscillators */
static struct lfo { float ph, y, a, b, c, hz; int n; u32 reg; float q[16]; short num, den; } LF[4];
static void lfo_on(int k) { ZERO(LF[k]); struct lfo *o = &LF[k]; o->ph = 0.23f * k; o->reg = 0x5A + 91 * k + 13 * (var[RHY] + 1); o->num = o->den = 1; for (int i = 0; i < 16; i++) o->q[i] = 2 * hf(i, k, 31 + var[RHY]) - 1; const int t = (int)Y.m[k][0]; if (t == 7) { o->a = 3 + k; o->b = 4; o->c = 22; } if (t == 10) for (int i = 0; i < 16; i++) o->q[i] = 0.5f + 0.05f * i; if (t == 9) o->a = -1.2f, o->b = -0.6f; if (t == 8) o->a = 1; }
/* what a cord can carry */
static float src_(int s, int b)
{
	if (s < 1) return 0; if (s < 5) { if (rock > 0 && MIXED) s = 1 + ((s - 1 + rock) & 3); return LF[s - 1].y; }         /* (the rocker up: each cord to the next oscillator) */
	switch (s) { case 5: case 6: case 7: case 8: return LVL[s - 5]; case 9: return VEL_[b]; case 10: return cl((PIT[b] - 57) * (1.0f / 24), -1, 1); case 11: return QUIET; default: return CHN[b]; }
}
static int two_sided(int s) { if (s > 0 && s < 5) { const int t = (int)Y.m[s - 1][0]; return !(t == 3 || t == 8 || t == 9); } return s == 10 || s == 12; }
static const unsigned char RN_[18] = {1, 1, 1, 1, 1, 2, 1, 4, 3, 2, 3, 4, 6, 8, 12, 16, 24, 32}, RD_[18] = {8, 6, 4, 3, 2, 3, 1, 3, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1};
static int gcd_(int a, int b) { while (b) { const int t = a % b; a = b; b = t; } return a; }
static void lfos(float sps)
{
	static unsigned turn; const float DT2 = 2 * DT; turn++;      /* two of the four each time round, so each moves 250 times a second */
	const float bar = sps * (1.0f / 16), T = ((stepn & 15) + stepf) * (1.0f / 16), sp = ex2((Y.g[1] - 0.5f) * 6) * (rock < 0 && MIXED ? (rock == -1 ? 0.7f : 0.45f) : 1), K = Y.g[2];
	for (int k = turn & 1; k < 4; k += 2) {
		struct lfo *o = &LF[k]; const int t = (int)Y.m[k][0]; if (!t) { o->y = 0; continue; }
		const float sh = Y.m[k][2], pu = (Y.m[k][4] - 0.5f) * 2, ps = src_((int)Y.m[k][3], 0); const int beat = t == 3 || t == 4 || t == 11;
		float hz = 0.03f * ex2(Y.m[k][1] * 8.7f + (t == 9 ? 0 : pu * ps * 3)) * sp; hz = cl(hz, 0.004f, 24);
		/* the simplest fraction of a bar near by: there it is pulled to. The steps are always on one */
		if (((turn >> 1) & 7) == (unsigned)k * 2 || !o->den) { float best = 99; for (int i = 0; i < 18; i++) { const float f = bar * RN_[i] / RD_[i], d = f > hz ? f / hz : hz / f; if (d < best - 0.0001f) { best = d; o->num = RN_[i]; o->den = RD_[i]; } } }
		if (beat) hz = bar * o->num / o->den;
		float d = hz * DT2; { float e = o->den * o->ph - o->num * T; e -= (int)e; if (e < 0) e += 1; d -= (beat ? 0.6f : K * 0.35f) * hz * DT2 * sin_u(tu(e)); }
		if (!beat && K > 0.01f) { const int j = (k + 1 + (turn >> 1) % 3) & 3; const struct lfo *w = &LF[j]; if (Y.m[j][0] > 0 && w->den) { int p = w->num * o->den, q = o->num * w->den; const int g = gcd_(p, q); p /= g; q /= g; if (p <= 6 && q <= 6) { float e = p * o->ph - q * w->ph; e -= (int)e; if (e < 0) e += 1; d -= K * 0.48f * hz * DT2 * sin_u(tu(e)); } } }
		o->hz = hz; o->ph += cl(d, 0, 0.5f); int tick = 0; if (o->ph >= 1) { o->ph -= 1; tick = 1; o->n++; } const float u = o->ph;
		switch (t) {
		case 1: { const float s = 0.08f + 0.84f * sh, w = u < s ? 0.5f * u / s : 0.5f + 0.5f * (u - s) / (1 - s); o->y = -sin_u(tu(w) + 0x40000000u); break; }                         /* tide: a sine, leaning */
		case 2: { const float s = 0.015f + 0.97f * sh; float w = u < s ? u / s : 1 - (u - s) / (1 - s); w = u < s ? 1 - (1 - w) * (1 - w) : w * w; o->y += (2 * w - 1 - o->y) * 0.5f; break; }      /* slope: rises and falls at its own rates */
		case 3: { if (tick) { const int c = 1 + (int)(sh * 13.9f), i = (o->n + (o->n >> 6) * 3 + k * 5) & 15; if ((i * c) % 16 < c) o->a = (i & 3) ? 0.75f : 1; } o->a *= ex2(-DT2 * hz * 5); o->y += (o->a - o->y) * 0.6f; break; }       /* euclid: so many of sixteen, as even as can be */
		case 4: { if (tick) { const int i = o->n & 7; if (hf(lrnd(), 1, 2) < sh * sh) o->q[i] = lrb(); if ((o->n & 63) == 63) o->q[(lrnd() >> 7) & 7] = lrb(); o->a = o->q[i]; } o->y += (o->a - o->y) * 0.3f; break; }      /* looping steps, rewritten now and then */
		case 5: { if (tick) { o->a = o->b; o->b = lrb(); } const float w = u * u * (3 - 2 * u); o->c += (lrb() - o->c) * cl(hz * DT2 * 14, 0, 1); o->y += ((mix(o->a, o->b, w) + o->c * sh * 1.6f) - o->y) * 0.4f; break; }      /* wander */
		case 6: { if (tick) { const float nb = Y.m[(k + 1) & 3][0] ? LF[(k + 1) & 3].y : LVL[0] * 2 - 1; const u32 old = o->reg >> 7 & 1, nw = nb > o->y * 0.5f; o->reg = (o->reg << 1 | (lrf() < sh ? old : old ^ nw)) & 255; if (!o->reg || o->reg == 255) o->reg = 0x35; o->a = ((o->reg & 1) * 4 + (o->reg >> 3 & 1) * 2 + (o->reg >> 5 & 1)) * (2 / 7.0f) - 1; } o->y += (o->a - o->y) * 0.35f; break; }      /* rungler: a register fed by its neighbour */
		case 7: { const float h = cl(hz * 0.75f * DT2, 0, 0.014f), R = 25 + 22 * sh, a = o->a, b = o->b, c = o->c; o->a += h * 10 * (b - a); o->b += h * (a * (R - c) - b); o->c += h * (a * b - 2.667f * c); o->a = cl(o->a, -40, 40); o->b = cl(o->b, -50, 50); o->c = cl(o->c, 0, 80); o->y = cl(o->a * 0.055f, -1.2f, 1.2f); break; }      /* storm: Lorenz */
		case 8: { /* a ball: every bounce sooner and softer, then dropped again. a height, b speed, c the last flash */
			const float gg = 8 * hz * hz, r = 0.62f + 0.32f * sh; o->b -= gg * DT2; o->a += o->b * DT2; if (o->a <= 0) { o->a = 0; const float v = -o->b; if (v > 0.12f * hz) { o->b = v * r; o->c = cl(v / (4 * hz), 0.12f, 1); } else { o->b = 0; if (++o->n > (int)(0.35f / (hz * DT2)) || TRG[2]) { o->n = 0; o->a = 1; } } } o->c *= ex2(-DT2 * hz * 9); o->y += (o->c - o->y) * 0.6f; break; }
		case 9: { /* a nerve (FitzHugh and Nagumo): quiet until it is poked, or firing by itself */
			const float I = 0.10f + 0.45f * sh + (0.55f + 0.45f * pu) * 1.5f * ((int)Y.m[k][3] ? ps : LVL[G.mod[HIT] ? 2 : 0]); float h = hz * 30 * DT; int m = 1 + (int)(h * 5); if (m > 6) m = 6; h = cl(h / m, 0, 0.3f); while (m--) { const float v = o->a; o->a += h * (v - v * v * v * 0.3333f - o->b + cl(I, 0, 1.25f)); o->b += h * 0.08f * (v + 0.7f - 0.8f * o->b); } o->a = cl(o->a, -3, 3); o->y = cl((o->a + 1.0f) * 0.36f, 0, 1); break; }
		case 10: { /* breath (Mackey and Glass): it answers the level it had a while ago */
			const float tau = 7 + 24 * sh * sh, h = tau * (1.0f / 16); o->c += hz * 48 * DT2 * (0.7f + 0.3f * 16 / tau); int m = 0; while (o->c >= 1 && m++ < 12) { o->c -= 1; const int i = o->reg++ & 15; const float x = o->q[i], z = o->q[(i + 15) & 15]; float p; { float x2 = x * x, x4 = x2 * x2; p = x4 * x4 * x2; } o->b = z; o->a = o->q[i] = cl(z + h * (0.2f * x / (1 + p) - 0.1f * z), 0, 2); } if (o->c > 1) o->c = 1; o->y = cl((mix(o->b, o->a, o->c) - 0.92f) * 2.1f, -1.2f, 1.2f); break; }
		case 11: { static const unsigned char L3[5][3] = {{2, 3, 4}, {3, 4, 5}, {3, 5, 7}, {4, 6, 7}, {5, 7, 9}}; if (tick) { const unsigned char *q = L3[(int)(sh * 4.99f)]; const int i = o->n; o->a = ((i % q[0]) / (float)(q[0] - 1) + (i % q[1]) / (float)(q[1] - 1) + (i % q[2]) / (float)(q[2] - 1)) * (2 / 3.0f) - 1; } o->y += (o->a - o->y) * 0.3f; break; }      /* three staircases of different lengths, added */
		}
	}
	for (int b = 0; b < LB; b++) if (TRG[b]) TRG[b]--;
}
/* a note or a hit: how hard, how high, and a number out of the hat */
static void struck_(int b, float vel, float midi) { VEL_[b] = VEL_[4] = cl(vel * 1.1f, 0, 1); if (midi > 0) PIT[b] = midi; if (midi > 0 && b == 0) PIT[4] = midi; CHN[b] = lrb(); CHN[4] = CHN[b]; TRG[b] = TRG[4] = 5; if (b == 2) { TRG[3] = 5; VEL_[3] = VEL_[2]; CHN[3] = lrb(); } }
/* how loud each sound is, next to the loudest it has been lately: an ear that gets used to things */
static void ears(void)
{
	float all = 0; for (int b = 0; b < 4; b++) { const float p = LPK[b]; LTOP[b] = p > LTOP[b] ? p : LTOP[b] * 0.9998f; if (LTOP[b] < 0.02f) LTOP[b] = 0.02f; const float v = cl(p / LTOP[b], 0, 1); LVL[b] += (v - LVL[b]) * (v > LVL[b] ? 0.45f : 0.016f); if (LVL[b] * (LTOP[b] > 0.03f) > all && b < 3) all = LVL[b]; }
	QUIET += ((all < 0.16f ? 1 : 0) - QUIET) * (all < 0.16f ? 0.004f : 0.04f);
}

/* ---------------------------------------------------------------- filters and distortions */
typedef struct { float s[8], dc, dl, lw, pre, post, cap, hold, w[16], ps; svs v[3]; u32 ph; int cnt, up, j; float t, next; } chan;
static float raw_[N], RTOP[3];                                       /* the sound the XOR reads, before anything */
static int xors(void) { for (int b = 0; b < LB; b++) if ((int)Y.b[b][L_DT] == 3) return 1; return 0; }
static void tops(void) { for (int i = 0; i < N; i++) raw_[i] = (BU[0][0][i] + BU[0][1][i]) * 0.5f; for (int b = 0; b < 3; b++) { float p = 0; for (int i = 0; i < N; i += 4) { const float a = ab(BU[b][0][i] + BU[b][1][i]) * 0.5f; if (a > p) p = a; } RTOP[b] = p > RTOP[b] ? p : RTOP[b] * 0.9995f; if (RTOP[b] < 0.02f) RTOP[b] = 0.02f; } }
static struct { float lc, res, col, amt, dc, lev, top, env, envo, mk, ein, eout, dg, bal, vac, note, sp[3], sf[3], sm[3]; int quiet; chan c[2]; } LV_[LB];
static int16_t LDL[LB][1024]; static int ldw;
static inline float tn_(float f) { const float x = 3.14159265f * cl(f, 15, 9500) / SR, x2 = x * x; return x * (1 + x2 * (0.3333f + x2 * 0.1333f)); }
static float sqr_(float x) { if (x < 1e-12f) return 1e-6f; union { float f; u32 u; } v = {x}; v.u = 0x1fbd1df5u + (v.u >> 1); return 0.5f * (v.f + x / v.f); }
static float in_scale(float m) { const signed char *s = SC[cs_]; float best = 99, r = m; const int o = (int)((m - G.root) * (1.0f / 12) + 20) - 20; for (int a = -1; a < 2; a++) for (int i = 0; i < s[0]; i++) { const float n = G.root + 12 * (o + a) + s[1 + i], d = ab(n - m); if (d < best) { best = d; r = n; } } return r; }
#define HZ_(oc) (60 * ex2(oc))
static void filter_(int b, int ch, int t, float *x, float o0, float o1)
{
	chan *c = &LV_[b].c[ch]; float *s = c->s; const float rs_ = LV_[b].res, col = LV_[b].col;
	switch (t) {
	case 1: case 2: for (int h = 0; h < 3; h++) {      /* low pass, 12 to 24 dB; and the state variable one, from low pass over notch to high pass */
		const float g = tn_(HZ_(mix(o0, o1, (h + 1) * 0.3333f))), k = t == 1 ? 1.5f - 1.15f * rs_ : 1.9f - 1.72f * rs_, a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2; float a = c->v[0].a, d = c->v[0].b; const float wl = col < 0.5f ? 1 : 2 - 2 * col, wh = col < 0.5f ? 2 * col : 1;
		if (t == 1) { const float b1 = 1 / (1 + g * (g + 1.5f)), b2 = g * b1, b3 = g * b2; float e = c->v[1].a, f = c->v[1].b; for (int i = 16 * h; i < 16 * h + 16; i++) { const float v3 = x[i] - d, v1 = a1 * a + a2 * v3, v2 = d + a2 * a + a3 * v3, w3 = v2 - f, w1 = b1 * e + b2 * w3, w2 = f + b2 * e + b3 * w3; a = 2 * v1 - a; d = 2 * v2 - d; e = 2 * w1 - e; f = 2 * w2 - f; x[i] = v2 + (w2 - v2) * col; } c->v[1].a = e; c->v[1].b = f; }
		else for (int i = 16 * h; i < 16 * h + 16; i++) { const float in = x[i], v3 = in - d, v1 = a1 * a + a2 * v3, v2 = d + a2 * a + a3 * v3; a = 2 * v1 - a; a = a > 2.5f ? 2.5f : a < -2.5f ? -2.5f : a; d = 2 * v2 - d; x[i] = v2 * wl + (in - k * v1 - v2) * wh; }
		c->v[0].a = a; c->v[0].b = d; } break;
	case 3: for (int h = 0; h < 3; h++) {      /* Polivoks: no capacitors, only op-amps too slow to keep up */
		const float hz = cl(HZ_(mix(o0, o1, (h + 1) * 0.3333f)), 30, 4200), f = 2 * sin_u(tu(hz * (0.5f / SR))), q = 1.25f * (1 - rs_) * (1 - rs_) + 0.02f, dr = 1.1f + 1.4f * rs_, sl = 0.75f; float l = s[0], p = s[1]; const float wp = col;
		for (int i = 16 * h; i < 16 * h + 16; i++) { float u = x[i] * dr - l - q * p; u = u > sl ? sl + (u - sl) * 0.06f : u < -sl ? -sl + (u + sl) * 0.06f : u; p += f * u; const float w = p > sl ? sl + (p - sl) * 0.25f : p < -sl ? -sl + (p + sl) * 0.25f : p; p += (w - p) * 0.3f; l += f * w; x[i] = (l + (p - l) * wp) * 0.85f; }
		s[0] = cl(l, -3, 3); s[1] = cl(p, -3, 3); } break;
	case 4: {      /* the resonant one: four poles in a loop, and the note it whistles kept in the scale */
		float m = 12 * o1 + 34.506f; if (ch == 0) { float n = LV_[b].note; if (ab(m - n) > 1.3f) n = in_scale(m); LV_[b].note = n; } const float mt = mix(m, LV_[b].note, col); c->ps += (mt - c->ps) * (c->ps < 1 ? 1 : 0.25f);
		const float w = 6.2832f * cl(mtof(c->ps), 30, 4400) / SR, g = w * (0.9892f + w * (-0.4342f + w * (0.1381f - 0.0202f * w))), k = 4 * 1.03f * rs_ * (1.0029f + w * (0.0526f + w * (-0.0926f + 0.0218f * w))), gx = g / 1.3f, gy = gx * 0.3f, cm = 0.5f * k;
		float a = s[0], d = s[1], e = s[2], f = s[3], pi_ = s[4], pa = s[5], pd = s[6], pe = s[7];
		for (int i = 0; i < N; i++) { const float in = soft((x[i] * (1 + cm) - k * f) * 0.8f); a += gx * in + gy * pi_ - g * a; pi_ = in; d += gx * a + gy * pa - g * d; pa = a; e += gx * d + gy * pd - g * e; pd = d; f += gx * e + gy * pe - g * f; pe = e; x[i] = f * 1.15f; }
		s[0] = a; s[1] = d; s[2] = e; s[3] = f; s[4] = pi_; s[5] = pa; s[6] = pd; s[7] = pe; break; }
	case 5: for (int h = 0; h < 3; h++) {      /* two notches: four all-passes and what they let through */
		const float o = mix(o0, o1, (h + 1) * 0.3333f), w = 0.25f + 1.6f * col, t0 = tn_(HZ_(o - w)), t1 = tn_(HZ_(o + w)), a = (t0 - 1) / (t0 + 1), d = (t1 - 1) / (t1 + 1), fb = 0.82f * rs_; float z0 = s[0], z1 = s[1], z2 = s[2], z3 = s[3], y = s[4];
		for (int i = 16 * h; i < 16 * h + 16; i++) { const float in = x[i] + fb * y; float u = a * in + z0; z0 = in - a * u; float v = a * u + z1; z1 = u - a * v; u = d * v + z2; z2 = v - d * u; v = d * u + z3; z3 = u - d * v; y = v; x[i] = (in + v) * 0.5f; } s[0] = z0; s[1] = z1; s[2] = z2; s[3] = z3; s[4] = y; } break;
	case 6: {      /* a comb: one tuned string, in the scale, pulled sharp when it is hit hard */
		if (ch == 0) { const float m = cl(12 * (o1 - 1.6f) + 34.506f, 24, 84); float n = LV_[b].note; if (ab(m - n) > 1.3f) n = in_scale(m); LV_[b].note = n; } const float hz = mtof(LV_[b].note) * (1 + 0.012f * LV_[b].env * LV_[b].env), want = cl(SR / hz * (col < 0.5f ? 0.5f : 1), 4, 1000); if (c->ps < 1) c->ps = want; const float d0 = c->ps, dd = (want - d0) * 0.12f / N; c->ps = d0 + dd * N;
		const float fb = (col - 0.5f) * 2 * (0.35f + 0.63f * rs_), dk = 0.62f - 0.22f * rs_, dry = 1 - 0.7f * rs_, wt = 0.9f; int16_t *D = LDL[b]; float z = s[0], dl = d0;
		if (b == 4 && ch == 1) { for (int i = 0; i < N; i++) { x[i] = x[i] * dry + LV_[4].c[0].w[0] * 0; dl += dd; const int k = (int)dl; const float f = dl - k, y = (D[(ldw + i - k) & 1023] * (1 - f) + D[(ldw + i - k - 1) & 1023] * f) * (1 / 12000.0f); z += (y - z) * dk; x[i] += z * wt; } }
		else for (int i = 0; i < N; i++) { dl += dd; const int k = (int)dl; const float f = dl - k, y = (D[(ldw + i - k) & 1023] * (1 - f) + D[(ldw + i - k - 1) & 1023] * f) * (1 / 12000.0f); z += (y - z) * dk; D[(ldw + i) & 1023] = (int16_t)(cl(soft((x[i] + fb * z) * 0.6f) * 1.6667f, -2.7f, 2.7f) * 12000); x[i] = x[i] * dry + z * wt; }
		s[0] = z; break; }
	case 7: {      /* a low pass gate: a lamp and a slow light cell. Each note lights it, and loud and bright go down together */
		if (ch == 0) { float v = LV_[b].vac; if (TRG[b]) v += (VEL_[b] - v) * 0.35f; const float T = 0.05f * ex2(6 * rs_); v -= v * DT / T * (0.6f + 3.2f * v); LV_[b].vac = v < 0 ? 0 : v; }
		const float v0 = s[2], v1 = cl((o1 - 1) * (1 / 6.2f) + LV_[b].vac * 0.95f, 0, 1), g0 = mix(1, v0 * (2 - v0), col), g1 = mix(1, v1 * (2 - v1), col), k = 1 - ex2(-HZ_(0.2f + 6.9f * v1) * (9.0647f / SR)); s[2] = v1; float a = s[0], d = s[1], g = g0; const float dg = (g1 - g0) / N; for (int i = 0; i < N; i++) { a += (x[i] - a) * k; d += (a - d) * k; g += dg; x[i] = (d + (a - d) * 0.35f) * g; } s[0] = a; s[1] = d; break; }
	case 8: {      /* a mouth: three bands that move between vowels */
		static const float V_[5][3] = {{310, 860, 2250}, {480, 830, 2400}, {740, 1150, 2500}, {500, 1800, 2500}, {280, 2250, 2950}}; const float q = cl(col, 0, 1) * 3.999f; const int i0 = (int)q; const float f = q - i0, sz = ex2((o1 - 3.6f) * 0.38f), bw = 0.42f - 0.33f * rs_; static const float A_[3] = {1.0f, 0.75f, 0.42f}; float y[N] = {0};
		for (int j = 0; j < 3; j++) { const float g = tn_(mix(V_[i0][j], V_[i0 + 1][j], f) * sz), k = bw * (j ? 0.75f : 1), a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2, w = A_[j] * (0.25f + 0.9f * k); float a = c->v[j].a, d = c->v[j].b; for (int i = 0; i < N; i++) { const float v3 = x[i] - d, v1 = a1 * a + a2 * v3, v2 = d + a2 * a + a3 * v3; a = 2 * v1 - a; d = 2 * v2 - d; y[i] += v1 * w; } c->v[j].a = a; c->v[j].b = d; }
		for (int i = 0; i < N; i++) x[i] = y[i] * 1.7f + x[i] * 0.05f; break; }
	case 9: {      /* the chord: three resonators on its notes, each strong against one neighbour and weak against the other (May and Leonard), so they take turns */
		float *p = LV_[b].sp; const float m = 12 * o1 + 34.506f, Tr = 0.04f * ex2(5.6f * rs_), r = ex2(-9.966f / (Tr * SR)), r2 = r * r, q4 = sqr_(1 - r2), g = 0.5f * q4 * sqr_(q4);      /* (between even for a held note and even for a hit) */
		if (ch == 0) { const float dt = DT * (0.8f + 9 * LV_[b].env); if (p[0] + p[1] + p[2] < 0.05f) { p[0] = 0.8f; p[1] = 0.2f; p[2] = 0.05f; } for (int i = 0; i < 3; i++) { const float u = p[i], n1 = p[(i + 1) % 3], n2 = p[(i + 2) % 3]; p[i] = cl(u + dt * (u * (1 - u - 0.6f * n1 - 1.9f * n2) + 0.012f), 0, 1.2f); }
			static const signed char IX[3] = {0, 2, 1}; for (int i = 0; i < 3; i++) { float t2 = chord(IX[i]); const float w = m + (i - 1) * 7; while (t2 < w - 6) t2 += 12; while (t2 >= w + 6) t2 -= 12; LV_[b].sm[i] = t2; LV_[b].sf[i] = 2 * r * sin_u(tu(cl(mtof(t2), 30, 5000) / SR) + 0x40000000u); } }
		float x1 = c->w[0], x2 = c->w[1], y[N] = {0}, a = 0; for (int j = 0; j < 3; j++) { const float c1 = LV_[b].sf[j], g0 = s[6 + (j > 1 ? 1 : j)] , gg = mix(0.7f, p[j] * 1.25f, col); (void)g0; float y1 = s[2 * j], y2 = s[2 * j + 1]; a = x1; float d = x2; const float ga = c->w[4 + j], dg = (gg - ga) / N; float gn = ga; c->w[4 + j] = gg; for (int i = 0; i < N; i++) { const float z = g * (x[i] - d) + c1 * y1 - r2 * y2; d = a; a = x[i]; y2 = y1; y1 = z; gn += dg; y[i] += z * gn; } s[2 * j] = cl(y1, -8, 8); s[2 * j + 1] = cl(y2, -8, 8); if (j == 2) { c->w[0] = a; c->w[1] = d; } }
		for (int i = 0; i < N; i++) x[i] = y[i] * 1.4f; break; }
	}
}
/* the bass stays as it is: everything under about 130 Hz goes round the distortion */
HOT static void dirt_(int b, int ch, int t, float *x, const float *other)
{
	chan *c = &LV_[b].c[ch]; const float am = LV_[b].amt, col = LV_[b].dc, e1 = LV_[b].env < 0.02f ? 0.02f : LV_[b].env, ie = 1 / e1; float lw = c->lw, h[N], *y = h; for (int i = 0; i < N; i++) { lw += (x[i] - lw) * 0.034f; h[i] = x[i] - lw; x[i] = lw; } c->lw = lw;
	switch (t) {
	case 1: {      /* Chebyshev: T2 to T6, each one harmonic; the color walks up them */
		float w[7] = {0}, sm = 1e-6f; const float ce = 2 + 4 * col; for (int n = 2; n < 7; n++) { const float d = 1 - ab(n - ce) * 0.62f; w[n] = d > 0 ? d * d : 0; sm += w[n]; } for (int n = 2; n < 7; n++) w[n] *= am * 1.1f / sm; const float dry = 1 - 0.45f * am; float p = c->pre;
		for (int i = 0; i < N; i++) { p += (h[i] - p) * 0.42f; const float u = cl(p * ie, -1, 1), u2 = 2 * u, t2 = u2 * u - 1, t3 = u2 * t2 - u, t4 = u2 * t3 - t2, t5 = u2 * t4 - t3, t6 = u2 * t5 - t4; y[i] = h[i] * dry + e1 * (w[2] * t2 + w[3] * t3 + w[4] * t4 + w[5] * t5 + w[6] * t6); } c->pre = p; break; }
	case 2: {      /* fuzz: one half gives in before the other, and a loud moment leaves it starved: what comes after sputters */
		const float g = 2 + 26 * am * am, st = col * 2.4f, kc = 0.004f, kd = 0.00016f; float q = c->cap, p = c->pre; for (int i = 0; i < N; i++) { const float v = g * h[i] - st * q; const float z = v > 0 ? v / (1 + v) : v / (1 - 2.4f * v), a = ab(z); q += (a - q) * (a > q ? kc : kd); p += (z - p) * 0.55f; y[i] = p * 0.7f; } c->cap = q; c->pre = p; break; }
	case 3: {      /* XOR with another of the sounds, bit by bit. While that one is silent nothing happens */
		const int bits = 1 + (int)(col * 7.99f), M = bits > 7 ? -1 : (1 << bits) - 1; const float q = 127 * ie, w = cl(am * 1.7f, 0, 1), o = (0.35f + 0.65f * am) * 127, r = e1 * (1 / 127.0f); for (int i = 0; i < N; i++) { const int a = (int)cl(h[i] * q, -127, 127), p = (int)(cl(other[i], -1, 1) * o); y[i] = mix(h[i], (a ^ (p & M)) * r, w); } break; }
	case 4: {      /* through-zero FM: a sine on the note, its speed pushed by the sound until it runs backwards */
		static const float R_[7] = {0.5f, 1, 1.5f, 2, 3, 4, 5}; const float f0 = mtof(PIT[b]) * R_[(int)(col * 6.99f)], in = f0 * 178956.97f, I = 7 * am * am, w = cl(am * 2.6f, 0, 1), iv = I * ie; u32 ph = c->ph; float p = c->pre, ee = c->cap; const float de = (e1 - ee) / N; for (int i = 0; i < N; i++) { p += (h[i] - p) * 0.24f; ph += (u32)(int32_t)(in * cl(1 + iv * p, -11, 11)); ee += de; y[i] = h[i] + (sin_u(ph) * ee * 0.8f - h[i]) * w; } c->ph = ph; c->pre = p; c->cap = e1; break; }
	case 5: {      /* random aliasing, in key: the sampler's steps are of random lengths, but every round of them lasts one wave of the root */
		float rt = mtof(G.root); while (rt > 115) rt *= 0.5f; while (rt < 57) rt *= 2; const float P = SR / rt, n = 7 + 80 * (1 - am) * (1 - am), len = P / n, st = ex2(8.5f - 6.0f * am), is = 1 / st; float t0 = c->t, nx = c->next, hd = c->hold; int j = c->j;
		for (int i = 0; i < N; i++) { t0 += 1; if (t0 >= P) { t0 -= P; nx = 0; j = 0; if (lrf() < 0.02f + 0.3f * col * col) c->w[(lrnd() >> 9) & 15] = lrb(); } if (t0 >= nx) { nx += len * (1 + 0.9f * col * c->w[j & 15]); j++; hd = (float)(int)(h[i] * st + (h[i] > 0 ? 0.5f : -0.5f)) * is; } y[i] = hd; } c->t = t0; c->next = nx; c->hold = hd; c->j = j; break; }
	case 6: {      /* a wave counter: every so many waves one is turned over, evenly spread, so lower notes appear under the note */
		const int n = 2 + (int)(col * 6.99f), k = (int)(am * n * 0.5f + 0.999f); float p = c->pre, g = c->hold; int up = c->up, ct = c->cnt; for (int i = 0; i < N; i++) { p += (h[i] - p) * 0.10f; if (up ? p < -0.004f : p > 0.004f) { up = !up; if (up) ct++; } const float to = (ct % n) * k % n < k ? 1 - 2 * cl(am * 2, 0, 1) : 1; g += (to - g) * 0.22f; y[i] = h[i] * g; } c->pre = p; c->hold = g; c->up = up; c->cnt = ct & 0xfffff; break; }
	case 7: {      /* a tired op-amp: it can only move so fast. Quiet things pass, loud ones turn to ramps */
		const float s = 0.7f * ex2(-7.2f * am), su = s, sd = s * ex2(-3.2f * col); float z = c->hold; for (int i = 0; i < N; i++) { const float d = h[i] - z; z += d > su ? su : d < -sd ? -sd : d; y[i] = z; } c->hold = z; break; }
	}
	const float g1 = cl(sqr_(LV_[b].ein / (LV_[b].eout + 1e-9f)), 0.12f, 3), g0 = LV_[b].dg, dg = (LV_[b].ein > 1e-5f ? (g1 - g0) * 0.05f : 0) * (4.0f / N); float g = g0, dc = c->dc, po = c->post, eo = 0;
	for (int i = 0; i < N; i += 4) { g += dg; float v; for (int k = i; k < i + 4; k++) { v = y[k] - dc; dc += v * 0.006f; po += (v - po) * 0.80f; x[k] += po * g; } eo += po * po; }
	c->dc = dc; c->post = po; if (ch == 0) { LV_[b].dg = g; LV_[b].eout += (eo - LV_[b].eout) * 0.03f; }
}
static void live(int b, float *l, float *r)
{
	const float *y = Y.b[b]; const int ft = (int)y[L_FT], dt = (int)y[L_DT]; float off[ND] = {0}, lev_ = 1; const float life = Y.g[0] * 2 * LIFEX;
	float pk = 0, el = 0, er = 0, ei = 0; for (int i = 0; i < N; i += 4) { const float a = ab(l[i]), d = ab(r[i]); el += a; er += d; if (a + d > pk) pk = a + d; } pk *= 0.5f;
	if (pk < 1e-5f) { if (++LV_[b].quiet > 1200) return; } else LV_[b].quiet = 0;
	for (int c = 0; c < 4; c++) { const float *q = y + L_CORD + 3 * c; const int s = (int)q[0], to = (int)q[1]; if (!s) continue; const float d = cl((q[2] - 0.5f) * 2 * life, -1.6f, 1.6f), v = src_(s, b); if (to == D_LEV) { const float u = cl(two_sided(s) ? 0.5f + 0.5f * v : v, 0, 1), m = cl(d, -1, 1); lev_ *= m > 0 ? 1 - m * (1 - u) : 1 + m * u; } else if (to >= 0 && to < ND) off[to] += d * v; }
	if (drv_) for (int k = 0; k < D_LEV; k++) off[k] += drv_[5 * b + k];
#define GO(f, x, k) LV_[b].f += ((x) - LV_[b].f) * (k)
	const float o0 = LV_[b].lc, o1 = o0 + (cl(7.2f * y[L_CUT] + 4 * off[D_CUT], -0.6f, 7.25f) - o0) * 0.45f; LV_[b].lc = o1; GO(res, cl(y[L_RES] + off[D_RES], 0, 1), 0.3f); GO(col, cl(y[L_COL] + off[D_COL], 0, 1), 0.3f); GO(amt, cl(y[L_AMT] + off[D_AMT], 0, 1), 0.3f); GO(dc, cl(y[L_DCOL] + off[D_DCOL], 0, 1), 0.3f);
	if (el + er > 1e-4f) GO(bal, er / (el + er), 0.12f);
	/* in here everything is as loud as the loudest it has been, so loud and soft mean the same for every sound */
	const float t0 = LV_[b].top, t1 = pk > t0 ? t0 + (pk - t0) * 0.6f : (t0 * 0.9996f > 0.02f ? t0 * 0.9996f : 0.02f), i0 = 1 / t0, i1 = 1 / t1; LV_[b].top = t1; const float pn = cl(pk * i1, 0, 1.5f); GO(env, pn, pn > LV_[b].env ? 0.7f : 0.03f);
	float A[2][N]; const int chn_ = b == 4 && !LAB_MONO ? 2 : 1; float in = i0; const float di = (i1 - i0) * (4.0f / N);
	if (chn_ == 2) for (int i = 0; i < N; i += 4) { in += di; for (int j = i; j < i + 4; j++) { A[0][j] = l[j] * in; A[1][j] = r[j] * in; } }
	else for (int i = 0; i < N; i += 4) { in += di; const float h = in * 0.5f; A[0][i] = (l[i] + r[i]) * h; A[0][i + 1] = (l[i + 1] + r[i + 1]) * h; A[0][i + 2] = (l[i + 2] + r[i + 2]) * h; A[0][i + 3] = (l[i + 3] + r[i + 3]) * h; }
	float oth[N]; if (dt == 3) { if (b == 4) memcpy(oth, chn_ == 2 ? A[1] : r, sizeof oth); else { const int w = b == 0 ? (G.mod[ANS] ? 1 : 2) : 0; const float g = 1 / RTOP[w]; if (RTOP[w] > 0.021f) for (int i = 0; i < N; i++) oth[i] = (w == 0 && b ? raw_[i] : (BU[w][0][i] + BU[w][1][i]) * 0.5f) * g; else { static u32 op; const u32 ic = inc_hz(mtof(G.root)); for (int i = 0; i < N; i++) { op += ic; oth[i] = sin_u(op) * LV_[b].env; } } } }
	const float px = pn;
	for (int ch = 0; ch < chn_; ch++) {
		float *x = A[ch];
		if (dt) { const float k = LV_[b].c[ch].lw; if (ch == 0) { for (int i = 1; i < N; i += 4) { const float a = x[i] - k; ei += a * a; } GO(ein, ei, 0.03f); } }
		if (dt && !(int)y[L_ORD]) dirt_(b, ch, dt, x, oth);
		if (ft) filter_(b, ch, ft, x, o0, o1);
		if (dt && (int)y[L_ORD]) dirt_(b, ch, dt, x, oth);
	}
	/* a filter may whistle, but never louder than what went in; the narrow ones are helped up */
	static const float UP[NFT] = {1, 1.1f, 1.1f, 1.2f, 1.3f, 1.7f, 1.2f, 1.5f, 3, 9}; float py = 0; for (int i = 1; i < N; i += 4) { const float a = ab(A[0][i]); if (a > py) py = a; } if (px > 0.12f) { GO(envo, py / px, 0.02f); } float gt = cl(0.95f / (LV_[b].envo + 0.02f), 0.15f, UP[ft]);
	const float g0 = LV_[b].mk; float g1 = g0 + (gt - g0) * 0.04f; if (py * g1 > 1.15f) g1 = 1.15f / py; const float l0 = LV_[b].lev, l1 = l0 + (lev_ - l0) * 0.35f; LV_[b].mk = g1; LV_[b].lev = l1; float g = g0 * l0 * t0; const float dg = (g1 * l1 * t1 - g) * (4.0f / N), gl = 2 * (1 - LV_[b].bal), gr = 2 * LV_[b].bal;
	if (chn_ == 2) for (int i = 0; i < N; i += 4) { g += dg; for (int j = i; j < i + 4; j++) { l[j] = A[0][j] * g; r[j] = A[1][j] * g; } }
	else for (int i = 0; i < N; i += 4) { g += dg; const float u = g * gl, v = g * gr, *x = A[0] + i; const float a = x[0], d = x[1], e = x[2], f = x[3]; l[i] = a * u; l[i + 1] = d * u; l[i + 2] = e * u; l[i + 3] = f * u; r[i] = a * v; r[i + 1] = d * v; r[i + 2] = e * v; r[i + 3] = f * v; }
	float *q = HUD + 9 + 6 * b; q[0] = HZ_(o1); if (ft == 4) q[0] = mtof(LV_[b].c[0].ps); if (ft == 6) q[0] = mtof(LV_[b].note); if (ft == 7) q[0] = HZ_(0.2f + 6.9f * LV_[b].c[0].s[2]); q[1] = LV_[b].res; q[2] = LV_[b].col; q[3] = LV_[b].amt; q[4] = LV_[b].dc; q[5] = l1;
}
static void life_clear(void) { ZERO(RTOP); ZERO(LV_); ZERO(LDL); ZERO(LVL); ZERO(LPK); ZERO(HUD); ZERO(TRG); ZERO(VEL_); ZERO(CHN); QUIET = 0; for (int b = 0; b < LB; b++) { LV_[b].top = 0.12f; LV_[b].mk = LV_[b].dg = LV_[b].lev = 1; LV_[b].bal = 0.5f; LV_[b].lc = 7.2f * Y.b[b][L_CUT]; for (int c = 0; c < 2; c++) { for (int j = 0; j < 16; j++) LV_[b].c[c].w[j] = 0; LV_[b].c[c].hold = Y.b[b][L_DT] == 6; } } for (int b = 0; b < 4; b++) LTOP[b] = 0.05f; for (int k = 0; k < 4; k++) lfo_on(k); }
/* a new filter or distortion in a sound: from rest, with settings that suit it, and if nothing moves it yet, something that does */
static void life_new(int b, int k)
{
	float *y = Y.b[b]; for (int c = 0; c < 2; c++) { chan *q = &LV_[b].c[c]; if (k == L_FT) { for (int i = 0; i < 8; i++) q->s[i] = 0; ZERO(q->v); q->ps = 0; } else { q->lw = q->pre = q->post = q->cap = q->dc = 0; q->hold = (int)y[L_DT] == 6; q->ph = 0; q->t = q->next = 0; q->cnt = q->up = q->j = 0; } for (int i = 0; i < 16; i++) q->w[i] = (int)y[L_FT] == 9 ? 0 : 2 * hf(i, b, 77) - 1; }
	const int t = (int)y[k], want = k == L_FT ? D_CUT : D_AMT; if (k == L_FT) { for (int i = 0; i < 1024; i++) LDL[b][i] = 0; LV_[b].note = 0; LV_[b].envo = 1; for (int i = 0; i < 3; i++) y[L_CUT + i] = FD_[t][i], LV_[b].sp[i] = 0; LV_[b].mk = t == 9 ? 3 : t == 8 ? 1.7f : 1; } else { y[L_AMT] = DD_[t][0]; y[L_DCOL] = DD_[t][1]; LV_[b].dg = 1; LV_[b].eout = LV_[b].ein; } if (!t) return;
	int free_ = -1; for (int c = 3; c >= 0; c--) { const float *q = y + L_CORD + 3 * c; if (q[0] > 0 && ((int)q[1] <= D_COL) == (want <= D_COL) && (int)q[1] != D_LEV) return; if (!(q[0] > 0)) free_ = c; } if (free_ < 0) return;
	float *q = y + L_CORD + 3 * free_; q[0] = k == L_FT ? 1 : b == 3 ? 7 : 9; q[1] = want; q[2] = k == L_FT ? 0.68f : 0.66f; if (k == L_FT && !(Y.m[0][0] > 0)) { Y.m[0][0] = 1; Y.m[0][1] = LD_[1][0]; Y.m[0][2] = LD_[1][1]; lfo_on(0); }
}
static int lset(int i, float v)      /* i from I_LIFE; 1 if it was one of these */
{
	const float n = (float)(int)(v + 0.5f); if (i < 3) { Y.g[i] = cl(v, 0, 1); return 1; } i -= 3;
	if (i < 20) { float *m = Y.m[i / 5]; const int k = i % 5; if (k == 0) { m[0] = cl(n, 0, NLF - 1); m[1] = LD_[(int)m[0]][0]; m[2] = LD_[(int)m[0]][1]; lfo_on(i / 5); } else m[k] = k == 3 ? cl(n, 0, NSRC - 1) : cl(v, 0, 1); return 1; } i -= 20;
	const int b = i / NL, k = i % NL; float *y = Y.b[b]; if (k == L_FT || k == L_DT) { y[k] = cl(n, 0, k == L_FT ? NFT - 1 : NDT - 1); life_new(b, k); } else if (k == L_ORD) y[k] = n > 0; else if (k >= L_CORD) { const int c = (k - L_CORD) % 3; y[k] = c == 0 ? cl(n, 0, NSRC - 1) : c == 1 ? cl(n, 0, ND - 1) : cl(v, 0, 1); } else y[k] = cl(v, 0, 1); return 1;
}
static float lget(int i) { return i < 3 ? Y.g[i] : i < 23 ? Y.m[(i - 3) / 5][(i - 3) % 5] : Y.b[(i - 23) / NL][(i - 23) % NL]; }

/* ---------------------------------------------------------------- thirteen settings of all this, each with one idea */
static void mv_(int k, int t, float sp, float sh, int by, float push) { float *m = Y.m[k]; m[0] = t; m[1] = sp; m[2] = sh; m[3] = by; m[4] = push; }
static float *ft_(int b, int t, float cut, float res, float col) { float *y = Y.b[b]; y[L_FT] = t; y[L_CUT] = cut; y[L_RES] = res; y[L_COL] = col; return y; }
static void dt_(int b, int t, float am, float col, int after) { float *y = Y.b[b]; y[L_DT] = t; y[L_AMT] = am; y[L_DCOL] = col; y[L_ORD] = after; }
static void cd_(int b, int c, int s, int to, float d) { float *q = Y.b[b] + L_CORD + 3 * c; q[0] = s; q[1] = to; q[2] = 0.5f + 0.5f * d; }
enum { S_L1 = 1, S_L2, S_L3, S_L4, S_VOX, S_ANS, S_HIT, S_AIR, S_VEL, S_PIT, S_QUIET, S_CHN };
enum { TIDE_ = 1, SLOPE_, EUCL_, STEP_, WAND_, RUNG_, STRM_, BNCE_, NERV_, BRTH_, STRS_ };
enum { F_LOW = 1, F_SEM, F_POLI, F_RESO, F_NOTCH, F_COMB, F_GATE, F_MOUTH, F_CHORD };
enum { X_CHEB = 1, X_FUZZ, X_XOR, X_TZFM, X_ALIAS, X_DIV, X_SLEW };
static void creature(int n)
{
	life_off(); float *g = Y.g;
	switch (n) {
	case 0: /* two lungs: one breath, in for the voice, out for the air; a phrase makes it breathe quicker */
		mv_(0, BRTH_, 0.36f, 0.62f, S_VOX, 0.72f); mv_(1, WAND_, 0.40f, 0.3f, 0, 0.5f); ft_(0, F_SEM, 0.40f, 0.62f, 0.05f); cd_(0, 0, S_L1, D_CUT, 0.62f); cd_(0, 1, S_VEL, D_CUT, 0.22f); cd_(0, 2, S_L2, D_RES, 0.25f);
		ft_(3, F_SEM, 0.44f, 0.55f, 0.15f); cd_(3, 0, S_L1, D_CUT, -0.55f); cd_(3, 1, S_L1, D_LEV, -0.80f); break;
	case 1: /* the swing door: the kick shuts it, and it swings open again */
		mv_(0, SLOPE_, 0.62f, 0.12f, 0, 0.5f); mv_(1, TIDE_, 0.20f, 0.5f, 0, 0.5f); g[2] = 0.8f; ft_(0, F_RESO, 0.56f, 0.66f, 0.5f); cd_(0, 0, S_HIT, D_CUT, -0.85f); cd_(0, 1, S_L2, D_CUT, 0.25f); cd_(0, 2, S_VEL, D_RES, 0.20f); cd_(0, 3, S_HIT, D_LEV, -0.55f);
		ft_(1, F_LOW, 0.50f, 0.5f, 0.6f); cd_(1, 0, S_VOX, D_CUT, -0.55f); cd_(1, 1, S_L1, D_LEV, -0.45f); break;
	case 2: /* the drum organ: every hit rings the chord, and its three notes take turns */
		mv_(0, STRM_, 0.30f, 0.45f, S_HIT, 0.7f); mv_(1, STRS_, 0.60f, 0.3f, 0, 0.5f); ft_(2, F_CHORD, 0.34f, 0.62f, 0.85f); cd_(2, 0, S_L1, D_CUT, 0.28f); cd_(2, 1, S_VEL, D_RES, 0.35f); cd_(2, 2, S_QUIET, D_RES, 0.25f);
		ft_(0, F_LOW, 0.36f, 0.45f, 0.3f); cd_(0, 0, S_HIT, D_CUT, 0.55f); cd_(0, 1, S_L2, D_RES, 0.4f); break;
	case 3: /* wet paper: the quieter it gets the more it crumbles, until a new note is whole again */
		mv_(0, WAND_, 0.42f, 0.5f, S_QUIET, 0.7f); mv_(1, STEP_, 0.62f, 0.3f, 0, 0.5f); dt_(0, X_ALIAS, 0.95f, 0.40f, 0); cd_(0, 0, S_VOX, D_AMT, -0.60f); cd_(0, 1, S_L1, D_DCOL, 0.6f); ft_(0, F_LOW, 0.56f, 0.35f, 0.4f); cd_(0, 2, S_VOX, D_CUT, 0.35f);
		dt_(1, X_ALIAS, 0.90f, 0.6f, 0); cd_(1, 0, S_ANS, D_AMT, -0.45f); cd_(1, 1, S_L2, D_AMT, 0.2f); break;
	case 4: /* the night valve: each note lights a lamp; loud and bright go down with it */
		mv_(0, EUCL_, 0.70f, 0.32f, 0, 0.5f); mv_(1, WAND_, 0.35f, 0.4f, 0, 0.5f); ft_(0, F_GATE, 0.12f, 0.52f, 0.7f); cd_(0, 0, S_L1, D_CUT, 0.40f); cd_(0, 1, S_VEL, D_RES, 0.45f); cd_(0, 2, S_L2, D_RES, 0.2f);
		ft_(2, F_GATE, 0.20f, 0.30f, 0.5f); cd_(2, 0, S_L1, D_CUT, 0.5f); cd_(2, 1, S_CHN, D_RES, 0.4f); break;
	case 5: /* the bell ladder: a plain sine, and Chebyshev's polynomials hung on it one at a time */
		mv_(0, STRS_, 0.66f, 0.45f, 0, 0.5f); mv_(1, TIDE_, 0.28f, 0.4f, S_VOX, 0.65f); dt_(0, X_CHEB, 0.30f, 0.25f, 0); cd_(0, 0, S_VEL, D_AMT, 0.65f); cd_(0, 1, S_L1, D_DCOL, 0.75f); ft_(0, F_LOW, 0.62f, 0.3f, 0.5f); cd_(0, 2, S_VOX, D_CUT, 0.3f); cd_(0, 3, S_L2, D_CUT, 0.25f);
		dt_(1, X_CHEB, 0.25f, 0.0f, 0); cd_(1, 0, S_L2, D_AMT, 0.5f); break;
	case 6: /* in the gaps: something growls only while the others are quiet */
		mv_(0, RUNG_, 0.66f, 0.55f, 0, 0.5f); mv_(1, NERV_, 0.60f, 0.35f, S_HIT, 0.8f); ft_(1, F_POLI, 0.26f, 0.60f, 0.2f); cd_(1, 0, S_VOX, D_CUT, -0.6f); cd_(1, 1, S_QUIET, D_CUT, 0.45f); cd_(1, 2, S_L1, D_CUT, 0.28f); cd_(1, 3, S_L2, D_RES, 0.4f); dt_(1, X_FUZZ, 0.35f, 0.5f, 0);
		ft_(0, F_LOW, 0.42f, 0.4f, 0.4f); cd_(0, 0, S_ANS, D_CUT, -0.45f); cd_(0, 1, S_VEL, D_CUT, 0.35f); break;
	case 7: /* falling in step: four tides that find each other, until a hit startles them */
		g[2] = 0.75f; mv_(0, TIDE_, 0.46f, 0.35f, S_HIT, 0.75f); mv_(1, TIDE_, 0.50f, 0.35f, S_VOX, 0.70f); mv_(2, TIDE_, 0.42f, 0.35f, S_HIT, 0.30f); mv_(3, SLOPE_, 0.54f, 0.2f, 0, 0.5f);
		ft_(0, F_SEM, 0.50f, 0.55f, 0.2f); cd_(0, 0, S_L1, D_CUT, 0.40f); cd_(0, 1, S_L2, D_COL, 0.7f); ft_(3, F_COMB, 0.42f, 0.86f, 0.95f); cd_(3, 0, S_L2, D_CUT, 0.4f); cd_(3, 1, S_L3, D_LEV, 0.8f); cd_(1, 0, S_L3, D_LEV, -0.75f); cd_(2, 0, S_L4, D_LEV, -0.45f); break;
	case 8: /* the wrong way sea: a sine on every note whose time runs backwards when the drums push it */
		mv_(0, WAND_, 0.34f, 0.3f, 0, 0.5f); mv_(1, STEP_, 0.52f, 0.25f, 0, 0.5f); dt_(0, X_TZFM, 0.30f, 0.17f, 0); cd_(0, 0, S_HIT, D_AMT, 0.50f); cd_(0, 1, S_L2, D_DCOL, 0.22f); ft_(0, F_LOW, 0.52f, 0.35f, 0.5f); cd_(0, 2, S_VOX, D_CUT, 0.4f); cd_(0, 3, S_L1, D_CUT, 0.3f); break;
	case 9: /* crossed lines: the answer's bits turn the voice's over, on a pattern; low notes appear by counting waves */
		mv_(0, EUCL_, 0.78f, 0.45f, 0, 0.5f); mv_(1, STEP_, 0.66f, 0.2f, 0, 0.5f); dt_(0, X_XOR, 0.22f, 0.80f, 0); cd_(0, 0, S_L1, D_AMT, 0.95f); cd_(0, 1, S_L2, D_DCOL, 0.3f); ft_(0, F_LOW, 0.58f, 0.45f, 0.5f); cd_(0, 2, S_VEL, D_CUT, 0.3f);
		dt_(1, X_DIV, 0.55f, 0.25f, 0); cd_(1, 0, S_L2, D_DCOL, 0.4f); ft_(1, F_LOW, 0.5f, 0.3f, 0.4f); cd_(1, 1, S_HIT, D_CUT, 0.35f); break;
	case 10: /* the sunken radio: two holes swim through the whole mix, and loud things turn to mud */
		mv_(0, STRM_, 0.34f, 0.5f, S_HIT, 0.62f); mv_(1, WAND_, 0.38f, 0.4f, 0, 0.5f); ft_(4, F_NOTCH, 0.52f, 0.62f, 0.45f); cd_(4, 0, S_L1, D_CUT, 0.40f); cd_(4, 1, S_L2, D_COL, 0.5f); cd_(4, 2, S_HIT, D_RES, 0.3f); break;
	case 11: /* a ball in the stairwell: every bounce is a note of the scale, sooner and softer, then nothing */
		mv_(0, BNCE_, 0.42f, 0.72f, 0, 0.5f); mv_(1, STRS_, 0.50f, 0.55f, 0, 0.5f); ft_(3, F_RESO, 0.40f, 0.93f, 1.0f); cd_(3, 0, S_L1, D_LEV, 1.0f); cd_(3, 1, S_L2, D_CUT, 0.35f); cd_(3, 2, S_L1, D_RES, 0.1f);
		ft_(0, F_GATE, 0.20f, 0.6f, 0.6f); cd_(0, 0, S_L1, D_CUT, 0.45f); break;
	case 12: /* the harbor master mumbles: the note picks the vowel, how hard it is played picks how wide the mouth opens */
		mv_(0, WAND_, 0.52f, 0.5f, S_VOX, 0.65f); mv_(1, RUNG_, 0.64f, 0.6f, 0, 0.5f); ft_(0, F_MOUTH, 0.48f, 0.62f, 0.38f); cd_(0, 0, S_PIT, D_COL, 0.55f); cd_(0, 1, S_VEL, D_CUT, 0.22f); cd_(0, 2, S_L1, D_COL, 0.35f); cd_(0, 3, S_VOX, D_RES, -0.3f);
		ft_(2, F_MOUTH, 0.42f, 0.5f, 0.3f); cd_(2, 0, S_L2, D_COL, 0.7f); cd_(2, 1, S_VEL, D_CUT, 0.3f); break;
	/* eight that stay in key: no peaks that sweep, no vowels; what moves is loudness, plain brightness and whole overtones */
	case 13: /* quiet upstairs: the brushes speak up only while the piano is quiet */
		mv_(0, BRTH_, 0.34f, 0.5f, 0, 0.5f); mv_(1, TIDE_, 0.22f, 0.5f, 0, 0.5f); ft_(0, F_LOW, 0.50f, 0, 0.2f); cd_(0, 0, S_VEL, D_CUT, 0.45f); cd_(0, 1, S_L1, D_CUT, 0.12f); cd_(2, 0, S_VOX, D_LEV, -0.75f); cd_(2, 1, S_L2, D_LEV, 0.4f); break;
	case 14: /* loom: three patterns open and shut the three parts */
		mv_(0, EUCL_, 0.74f, 0.62f, 0, 0.5f); mv_(1, EUCL_, 0.66f, 0.30f, 0, 0.5f); mv_(2, EUCL_, 0.58f, 0.45f, 0, 0.5f); mv_(3, TIDE_, 0.18f, 0.5f, 0, 0.5f); cd_(0, 0, S_L1, D_LEV, 0.55f); ft_(1, F_LOW, 0.40f, 0, 0.3f); cd_(1, 0, S_L2, D_LEV, 0.85f); cd_(1, 1, S_L4, D_CUT, 0.25f); cd_(2, 0, S_L3, D_LEV, 0.6f); break;
	case 15: /* basement organ: the bass and the kick push the organ down, and it swells back */
		mv_(0, SLOPE_, 0.52f, 0.80f, 0, 0.5f); mv_(1, WAND_, 0.30f, 0.3f, 0, 0.5f); ft_(0, F_LOW, 0.42f, 0, 0.5f); cd_(0, 0, S_L1, D_CUT, 0.30f); cd_(0, 1, S_ANS, D_LEV, -0.45f); cd_(0, 2, S_HIT, D_LEV, -0.45f); cd_(2, 0, S_L2, D_LEV, 0.45f); break;
	case 16: /* paper lanterns: one breath passes the light from one voice to the other */
		mv_(0, BRTH_, 0.38f, 0.45f, S_VOX, 0.65f); mv_(1, TIDE_, 0.26f, 0.5f, 0, 0.5f); cd_(0, 0, S_L1, D_LEV, 0.85f); cd_(1, 0, S_L1, D_LEV, -0.85f); cd_(2, 0, S_L2, D_LEV, 0.7f); break;
	case 17: /* late ferry: the kick ducks the pulse, and a harder touch adds the piano's second overtone */
		mv_(0, TIDE_, 0.24f, 0.5f, 0, 0.5f); mv_(1, STRS_, 0.58f, 0.4f, 0, 0.5f); ft_(0, F_LOW, 0.50f, 0, 0.4f); cd_(0, 0, S_HIT, D_LEV, -0.65f); cd_(0, 1, S_L1, D_CUT, 0.25f); dt_(1, X_CHEB, 0.15f, 0.0f, 0); cd_(1, 0, S_VEL, D_AMT, 0.35f); break;
	case 18: /* snow on the wire: every hit rings the chord, and the confetti thickens into the silence */
		mv_(0, STRS_, 0.46f, 0.4f, 0, 0.5f); mv_(1, TIDE_, 0.20f, 0.5f, 0, 0.5f); ft_(2, F_CHORD, 0.40f, 0.60f, 0.9f); cd_(2, 0, S_VEL, D_RES, 0.30f); cd_(0, 0, S_ANS, D_LEV, -0.6f); cd_(0, 1, S_L2, D_LEV, 0.35f); break;
	case 19: /* the long pew: whole overtones climb a staircase over the low notes */
		mv_(0, STRS_, 0.56f, 0.5f, 0, 0.5f); mv_(1, TIDE_, 0.22f, 0.5f, 0, 0.5f); dt_(0, X_CHEB, 0.22f, 0.20f, 0); cd_(0, 0, S_L1, D_DCOL, 0.45f); cd_(0, 1, S_VOX, D_AMT, 0.25f); cd_(3, 0, S_L2, D_LEV, 1.0f); cd_(3, 1, S_VOX, D_LEV, -0.9f); break;
	case 20: /* cut paper: the answer comes through the holes the piano leaves */
		mv_(0, STEP_, 0.72f, 0.2f, 0, 0.5f); mv_(1, EUCL_, 0.72f, 0.5f, 0, 0.5f); ft_(0, F_GATE, 0.30f, 0.45f, 0.4f); cd_(0, 0, S_VEL, D_CUT, 0.3f); cd_(0, 1, S_L1, D_RES, 0.35f); cd_(1, 0, S_VOX, D_LEV, -0.5f); cd_(1, 1, S_L2, D_LEV, 0.4f); break;
	}
}

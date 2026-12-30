/* SPDX-License-Identifier: MIT
 * Seven voices that hold their pitch: no slides, no vibrato, no detuning and no vowels. What moves in them is loudness, overtones
 * and time. Every overtone is a whole multiple of the note, or a note of the scale. */
static float inkey(float m) { const signed char *s = SC[cs_]; float best = 99, o = m; for (int i = 0; i < s[0]; i++) { float n = G.root + s[1 + i]; const float d = (m - n) * (1.0f / 12) + 20.5f; n += 12 * ((int)d - 20); const float x = ab(n - m); if (x < best) { best = x; o = n; } } return o; }

/* a sine that turns instead of being looked up: six operations a sample, straightened once a block */
typedef struct { float s, c, sr, cr; } spin;
static void spin_(spin *q, float hz) { const float w = 6.2831853f * hz / SR, z = w * w; q->sr = w * (1 - z * (1.0f / 6) * (1 - z * 0.05f * (1 - z * (1.0f / 42)))); q->cr = 1 - z * 0.5f * (1 - z * (1.0f / 12) * (1 - z * (1.0f / 30))); }
static float spun(const spin *q) { return 1.5f - 0.5f * (q->s * q->s + q->c * q->c); }

/* felt piano: four overtones out of one turning sine, each dying sooner than the one below; two strings that beat in loudness only */
static struct { env en; spin o; float m, t, th, y; } fp_[4];
static void fp_on(float m, float v) { const int j = vn++ & 3; if (RESTS(fp_[j])) { fp_[j].o.s = 0; fp_[j].o.c = 1; } spin_(&fp_[j].o, mtof(m) * 0.5f); fp_[j].m = m; fp_[j].t = 0; fp_[j].th = VP[1] * (0.25f + 0.9f * v); en_on(&fp_[j].en, v * 0.62f); }
static void fp_run(const float *p)
{
	const float k0 = 1 - ex2(-9.0647f * 420 / SR);
	for (int j = 0; j < 4; j++) {
		if (RESTS(fp_[j])) continue; const float m = fp_[j].m; RAMP(fp_[j], ex2((60 - m) * 0.022f))
		fp_[j].t += DT; const float t = fp_[j].t, hz = mtof(m), v = 0.35f + fp_[j].en.g, b = (0.15f + 1.1f * p[0] * p[0]) * v, w = p[2] * 0.85f; float a[5];
		for (int k = 1; k < 5; k++) { const float u = t * (0.45f + 0.35f * k) + 0.25f, beat = 1 - w * (0.5f - 0.5f * sin_u(tu(u - (int)u))); a[k] = beat * ex2(-t * (k - 1) * (2.6f - 1.6f * p[0]) * ex2((m - 60) * 0.03f)) * cl((5200 - k * hz) * 0.0006f, 0, 1); }
		a[2] *= 0.75f * b + 0.10f; a[3] *= 0.55f * b; a[4] *= 0.42f * b * b + 0.03f * b; const float un = p[3] * 0.55f, gl = 0.86f - 0.0045f * (m - 40), gr = 0.50f + 0.0045f * (m - 40), g = spun(&fp_[j].o), sr = fp_[j].o.sr, cr = fp_[j].o.cr;
		float s = fp_[j].o.s * g, c = fp_[j].o.c * g; const float A = a[1] + 3 * a[3], B = 4 * a[3], C = 2 * a[2] + 4 * a[4], D = 8 * a[4];
#define FP_ const float s1 = 2 * s * c, z = s * s, c1 = 1 - 2 * z, q = s1 * s1, n = c * cr - s * sr; float x = s1 * (A - B * q + c1 * (C - D * q)) + un * s; s = s * cr + c * sr; c = n; e += de;
		if (fp_[j].th > 0.0008f) { float th = fp_[j].th, y = fp_[j].y; for (int i = 0; i < N; i++) { FP_ y += k0 * (rb() * th - y); th *= 0.9962f; x = (x + 2.2f * y) * e; VL[i] += x * gl; VR[i] += x * gr; } fp_[j].th = th; fp_[j].y = y; }
		else for (int i = 0; i < N; i++) { FP_ x *= e; VL[i] += x * gl; VR[i] += x * gr; }
#undef FP_
		fp_[j].o.s = s; fp_[j].o.c = c;
	}
}
/* drawbars: nine overtones in one shared wave, redrawn a little at a time while a hand pulls the stops. The cabinet turns, but it
 * only gets louder and softer on each side */
static struct { env en; u32 ph; float hz, t; } db_[4]; static struct { float w[257], c[9], at; int i, n; } dbw;
static void db_on(float m, float v) { const int j = vn++ & 3; float hz = mtof(m); while (hz > 1100) hz *= 0.5f; if (RESTS(db_[j])) db_[j].ph = 0; db_[j].hz = hz; db_[j].t = 0; en_on(&db_[j].en, (0.55f + 0.45f * v) * 0.5f); }
static void db_run(const float *p)
{
	static const unsigned char HR[9] = {1, 3, 2, 4, 6, 8, 10, 12, 16}, RG[7][9] = {{6, 1, 8, 2, 0, 0, 0, 0, 0}, {8, 4, 8, 0, 0, 0, 0, 0, 1}, {4, 0, 8, 6, 3, 2, 0, 0, 0}, {7, 3, 8, 4, 2, 0, 0, 0, 0}, {0, 0, 8, 0, 6, 0, 0, 3, 0}, {8, 8, 6, 0, 0, 0, 0, 0, 2}, {5, 0, 7, 7, 0, 5, 0, 0, 3}};
	if (newstep && (stepn & 3) == 0) dbw.n++;
	for (int k = 0; k < 9; k++) { float x = RG[VV][k] * 0.125f; const float h = hf(dbw.n / (k + 2), k, 77 + VV); x = mix(x, h * h, p[1] * 0.85f); if (k > 2) x *= 0.15f + 1.3f * p[0]; if (k == 6) x *= 0.4f; dbw.c[k] += (x * (k > 5 ? 0.35f : 0.5f) - dbw.c[k]) * 0.02f; }
	for (int q = 0; q < 8; q++) { const int i = dbw.i++ & 255; float s = 0; for (int k = 0; k < 9; k++) if (dbw.c[k] > 0.004f) s += dbw.c[k] * sin_u((u32)(i * HR[k]) << 24); dbw.w[i] = s; if (!i) dbw.w[256] = s; }
	dbw.at += DT * (0.5f + 4.6f * p[3] * p[3]); if (dbw.at > 1) dbw.at -= 1; const float tn = p[3] * sin_u(tu(dbw.at)), am = 0.72f - 0.16f * p[3] + 0.20f * p[3] * sin_u(tu(dbw.at) + 0x50000000u), gl = am + 0.26f * tn, gr = am - 0.26f * tn;
	for (int j = 0; j < 4; j++) {
		if (RESTS(db_[j])) continue; RAMP(db_[j], 1)
		db_[j].t += DT; const float pg = p[2] * 0.7f * ex2(-db_[j].t * 14); const u32 ic = inc_hz(db_[j].hz * 0.5f); u32 pc = db_[j].ph;
		if (pg > 0.004f) for (int i = 0; i < N; i++) { const int n = pc >> 24; const float f = (pc & 0xffffffu) * (1.0f / 16777216), x = (dbw.w[n] + (dbw.w[n + 1] - dbw.w[n]) * f + pg * sin_u(pc * 6u)) * e; e += de; pc += ic; VL[i] += x * gl; VR[i] += x * gr; }
		else for (int i = 0; i < N; i++) { const int n = pc >> 24; const float f = (pc & 0xffffffu) * (1.0f / 16777216), x = (dbw.w[n] + (dbw.w[n + 1] - dbw.w[n]) * f) * e; e += de; pc += ic; VL[i] += x * gl; VR[i] += x * gr; }
		db_[j].ph = pc;
	}
}
/* stained glass: the overtones aren't the sine's own but the nearest notes of the scale, and they can come in one at a time, in step */
static struct { env en; spin o[4]; float a[4], t, h; } gs_[3];
static void gs_on(float m, float v)
{
	const int j = vn++ % 3; static const signed char U[3] = {12, 19, 28}; const int rest = RESTS(gs_[j]); float last = m;
	for (int k = 0; k < 4; k++) { float q = m; if (k) { q = inkey(m + U[k - 1]); if (q <= last) q = last + 12; while (q > 100) q -= 12; } last = q; spin *o = &gs_[j].o[k]; spin_(o, mtof(q)); if (rest) { o->s = 0; o->c = 1; gs_[j].a[k] = 0; } }
	gs_[j].t = 0; gs_[j].h = cl(1.25f - (m - 48) * 0.012f, 0.4f, 1.2f); en_on(&gs_[j].en, v * 0.55f);
}
/* two sines at once, each with its own ramp and place */
static void duet(spin *a, spin *b, float x, float dx, float y, float dy, float xl, float xr, float yl, float yr)
{
	const float g = spun(a), h = spun(b), as = a->sr, ac = a->cr, bs = b->sr, bc = b->cr; float s = a->s * g, c = a->c * g, u = b->s * h, w = b->c * h;
	for (int i = 0; i < N; i++) { const float p = s * x, q = u * y, n = c * ac - s * as, m = w * bc - u * bs; s = s * ac + c * as; c = n; u = u * bc + w * bs; w = m; x += dx; y += dy; VL[i] += p * xl + q * yl; VR[i] += p * xr + q * yr; }
	a->s = s; a->c = c; b->s = u; b->c = w;
}
static void gs_run(const float *p)
{
	const float gap = (int)(p[1] * 4.99f) * stepms * 0.0005f, fall = 6 - 5.6f * p[2];
	for (int j = 0; j < 3; j++) {
		if (RESTS(gs_[j])) continue; const float e = en_go(&gs_[j].en, 1); gs_[j].en.o = e;
		gs_[j].t += DT; float a[4], d[4]; for (int k = 0; k < 4; k++) { const float u = gs_[j].t - k * gap; float w = k ? (0.16f + 0.75f * p[0]) * (1 - 0.17f * k) * gs_[j].h * ex2(-(u > 0 ? u : 0) * fall * 0.35f * k) : 1; if (k) w *= 1 - 0.8f * p[3] * (0.5f + 0.5f * sin_u(tu(hf(k, j, 3)) + (u32)(int32_t)(gs_[j].t * (0.9f + 0.7f * k + 0.3f * j) * 65536.0f) * 65536u)); if (u < 0) w = 0; a[k] = gs_[j].a[k]; const float z = a[k] + (w * e - a[k]) * 0.3f; d[k] = (z - a[k]) * (1.0f / N); gs_[j].a[k] = z; }
		spin *o = gs_[j].o; duet(o, o + 1, a[0], d[0], a[1], d[1], 0.7f, 0.7f, 0.8f, 0.35f); if (a[2] + a[3] + ab(d[2]) + ab(d[3]) > 4e-4f) duet(o + 2, o + 3, a[2], d[2], a[3], d[3], 0.35f, 0.8f, 0.55f, 0.55f);
	}
}
/* slow pulse: a pulse whose width breathes, through a plain low-pass with no peak that can close as the note goes on */
static struct { env en; u32 ph; float hz, t, l1, l2; } pw_[3]; static float pwt;
static void pw_on(float m, float v) { const int j = vn++ % 3; pw_[j].hz = mtof(m); pw_[j].t = 0; en_on(&pw_[j].en, v * 0.6f); }
static void pw_run(const float *p)
{
	pwt += DT * 0.19f; if (pwt > 1) pwt -= 1;
	for (int j = 0; j < 3; j++) {
		if (RESTS(pw_[j])) continue; RAMP(pw_[j], 1)
		pw_[j].t += DT; float q = pwt * (1 + j) + 0.31f * j; q -= (int)q; const float hz = pw_[j].hz, wd = 0.5f - 0.40f * p[1] * (0.5f + 0.5f * sin_u(tu(q))), cut = cl(260 * ex2(3.6f * p[0]) * ex2(-p[3] * pw_[j].t * 1.6f) + hz * 0.8f, 120, 4200), g = 1 - ex2(-9.0647f * cut / SR), un = p[2] * 0.55f, gl = 0.85f - 0.25f * j, gr = 0.35f + 0.25f * j; const u32 ic = inc_hz(hz), off = tu(wd); u32 pc = pw_[j].ph; float l1 = pw_[j].l1, l2 = pw_[j].l2;
		for (int i = 0; i < N; i++) { const u32 a = pc << 1; l1 += g * (0.5f * (saw_(a, ic) - saw_(a + off, ic)) - l1); l2 += g * (l1 - l2); e += de; const float y = (l2 + un * sin_u(pc)) * e; pc += ic >> 1; VL[i] += y * gl; VR[i] += y * gr; }
		pw_[j].ph = pc; pw_[j].l1 = l1; pw_[j].l2 = l2;
	}
}
/* nylon: a string is pulled aside at one place and let go; the shape runs round a loop whose length is the note to a hundredth of a
 * sample. Brushed, the hand stays on it a while */
#define NYL_ 660
static struct { env en; float L, lp, ax, ay, c, g, s, D, be, br, ex, bl; int n, w, i; } ny_[3]; static int16_t nyb[3][NYL_];
static void ny_on(float m, float v)
{
	while (m < 26.5f) m += 12; int j = -1; for (int k = 0; k < 3; k++) if (RESTS(ny_[k])) j = k; if (j < 0) j = vn % 3; vn++; const float hz = mtof(m), t60 = (0.25f + 7 * VP[1] * VP[1]) * ex2((52 - m) * 0.03f);
	ny_[j].s = 0.46f - 0.38f * VP[0]; ny_[j].D = SR / hz; const float d = ny_[j].D - ny_[j].s - 0.2f; ny_[j].n = (int)d; const float fr = d - ny_[j].n + 0.2f; ny_[j].c = (1 - fr) / (1 + fr); ny_[j].g = ex2(-9.966f / (t60 * hz)); if (ny_[j].i >= ny_[j].n) ny_[j].i = 0;
	ny_[j].be = 0.5f - 0.42f * VP[2]; ny_[j].br = 0.12f + 0.8f * VP[0] * (0.4f + 0.7f * v); ny_[j].w = 0; ny_[j].ex = VP[3]; en_on(&ny_[j].en, v * 0.8f);
}
static void ny_run(const float *p)
{
	const float bk = p[3] > 0.02f ? ex2(-1 / (0.02f + 0.30f * p[3] * p[3]) * (1.0f / SR) * 3) : 0;
	for (int j = 0; j < 3; j++) {
		if (RESTS(ny_[j])) continue; RAMP(ny_[j], 1)
		int16_t *b = nyb[j]; int k = ny_[j].i, w = ny_[j].w; const int n = ny_[j].n, W = (int)ny_[j].D; float lp = ny_[j].lp, ax = ny_[j].ax, ay = ny_[j].ay, ex = ny_[j].ex, bl = ny_[j].bl; const float s = ny_[j].s, c = ny_[j].c, g = ny_[j].g, be = ny_[j].be, br = ny_[j].br, id = 1 / ny_[j].D, up = 1 / be, dn = 1 / (1 - be), gl = 0.8f - 0.2f * j, gr = 0.4f + 0.2f * j;
		for (int i = 0; i < N; i++) {
			const float x = b[k] * (1.0f / 20000), f = x + s * (lp - x); lp = x; float o = c * (f - ay) + ax; ax = f; ay = o;                       /* damp, then the last part of a sample */
			float q = o * g;
			if (w < W) { const float u = w * id, tri = u < be ? u * up : (1 - u) * dn; q = q * 0.2f + 0.75f * ((1 - br) * (2 * tri - 1) + br * (u < be ? 1 - be : -be)); w++; }
			else if (ex > 0.01f) { bl += 0.22f * (rb() * ex - bl); q += 0.16f * bl; ex *= bk; }
			q = q > 1.6f ? 1.6f : q < -1.6f ? -1.6f : q; b[k] = (int16_t)(int)(q * 20000); if (++k >= n) k = 0; e += de; const float y = o * e; VL[i] += y * gl; VR[i] += y * gr;
		}
		ny_[j].i = k; ny_[j].w = w; ny_[j].lp = lp; ny_[j].ax = ax; ny_[j].ay = ay; ny_[j].ex = ex; ny_[j].bl = bl;
	}
}
/* undertones: the overtone row upside down, an octave, a twelfth, two octaves below, moved to the nearest notes of the scale. Each one
 * counts its own number of steps and swells when it gets there */
static struct { env en; u32 ph[4], in[4]; float z[4], a[4]; } un_[2];
static void un_on(float m, float v)
{
	static const signed char D[7][3] = {{12, 19, 24}, {12, 24, 31}, {7, 12, 19}, {12, 16, 24}, {19, 24, 28}, {5, 12, 24}, {12, 19, 28}}; const int j = vn++ & 1, rest = RESTS(un_[j]);
	for (int k = 0; k < 4; k++) { float q = k ? inkey(m - D[VV][k - 1]) : m; while (q < 28) q += 12; un_[j].in[k] = inc_hz(mtof(q)); if (rest) { un_[j].ph[k] = 0x40000000u; un_[j].a[k] = 0; } un_[j].z[k] = k ? 0.6f : 1; }
	en_on(&un_[j].en, v * 0.6f);
}
static void un_run(const float *p)
{
	static const unsigned char C[7][4] = {{8, 3, 5, 7}, {8, 4, 6, 9}, {16, 3, 4, 5}, {8, 5, 7, 9}, {12, 3, 8, 10}, {16, 6, 7, 11}, {8, 2, 3, 5}}; const float dc = ex2(-DT / (0.05f + 0.9f * p[3] * p[3])), s1 = p[0] < 0.4f ? 1.5f - 1.25f * p[0] : 1 + 2 * (p[0] - 0.4f), s3 = p[0] < 0.4f ? 1.25f * p[0] - 0.5f : -2.4f * (p[0] - 0.4f);
	for (int j = 0; j < 2; j++) {
		if (RESTS(un_[j])) continue; RAMP(un_[j], 1)
		float a[4], d[4]; for (int k = 0; k < 4; k++) { if (newstep && (stepn + j * 2) % C[VV][k] == 0) un_[j].z[k] = 1; un_[j].z[k] *= dc; const float w = mix(1, un_[j].z[k] * 1.25f, p[1]) * (k ? cl(0.35f + 1.1f * p[2] - 0.22f * k, 0, 1) : 1 - 0.55f * p[2]) * 0.42f; a[k] = un_[j].a[k]; const float z = a[k] + (w - a[k]) * 0.12f; d[k] = (z - a[k]) * (1.0f / N); un_[j].a[k] = z; }
		const float gl = j ? 0.62f : 0.78f, gr = j ? 0.78f : 0.62f; float x[N]; for (int i = 0; i < N; i++) x[i] = 0;
		for (int k = 0; k < 4; k++) {                               /* triangles, from nearly a sine to hollow */
			if (a[k] < 1e-3f && ab(d[k]) < 1e-5f) { un_[j].ph[k] += un_[j].in[k] * N; continue; } int32_t q = (int32_t)un_[j].ph[k]; const u32 ic = un_[j].in[k]; float g = a[k]; const float dg = d[k], z = 1.0f / 1073741824.0f;
			for (int i = 0; i < N; i++) { const float t = __builtin_fabsf((float)q * z) - 1; q = (int32_t)((u32)q + ic); x[i] += t * (s1 + s3 * t * t) * g; g += dg; }
			un_[j].ph[k] = (u32)q;
		}
		for (int i = 0; i < N; i++) { e += de; const float y = x[i] * e; VL[i] += y * gl; VR[i] += y * gr; }
	}
}
/* confetti: each note throws a handful of tiny sines, all of them notes of the chord. They're cut from sines that never stop, so two
 * pieces of the same note always agree */
static struct { env en; float m, nx; int n; } cf_[3]; static struct { u32 ph, in; float u, du, l, r; } cfg[8]; static int cfi; static u32 cft;
static void cf_on(float m, float v) { const int j = vn++ % 3; cf_[j].m = m; cf_[j].nx = 0; cf_[j].n = 0; en_on(&cf_[j].en, v * 0.7f); }
static void cf_run(const float *p)
{
	cft += N; const float len = 0.035f * ex2(4.2f * p[1]), gap = (0.34f * ex2(-3.6f * p[0]));
	for (int j = 0; j < 3; j++) {
		if (RESTS(cf_[j])) continue; const float g = en_go(&cf_[j].en, 1); cf_[j].en.o = g;
		if ((cf_[j].nx -= DT) > 0 || g < 0.004f) continue; int s = -1; for (int k = 0; k < 8; k++) if (cfg[(cfi + k) & 7].du == 0) { s = (cfi + k) & 7; break; } if (s < 0) { cf_[j].nx = 0.004f; continue; }
		const int first = cf_[j].n++ == 0, st = p[2] < 0.04f ? 0 : (int)(p[2] * 6.99f) + 1; int c = rf() < p[3] ? (cf_[j].n - 1) % (st + 1) : (int)(rf() * (st + 0.999f)); if (first) c = 0;
		static const signed char OF[8] = {0, 12, 7, -12, 16, 19, 24, 3}; float m = c ? inkey(cf_[j].m + OF[c]) : cf_[j].m; while (m > 98) m -= 12; const float sz = len * (0.7f + 0.6f * rf()), a = g * (first ? 1 : 0.35f + 0.65f * rf()) * ex2((60 - m) * 0.02f) * 0.8f, pn = 0.5f + (rf() - 0.5f) * (c ? 0.9f : 0.2f);
		cfg[s].in = inc_hz(mtof(m)); cfg[s].ph = cfg[s].in * cft; cfg[s].u = 0; cfg[s].du = 1 / (sz * SR); cfg[s].l = a * (1 - pn) * 1.4f; cfg[s].r = a * pn * 1.4f; cfi = s + 1; cf_[j].nx = gap * (0.6f + 0.8f * rf());
	}
	for (int k = 0; k < 8; k++) { if (cfg[k].du == 0) continue; u32 pc = cfg[k].ph; const u32 ic = cfg[k].in; float u = cfg[k].u; const float du = cfg[k].du, l_ = cfg[k].l, r_ = cfg[k].r; for (int i = 0; i < N; i++) { const float w = 4 * u * (1 - u), y = sin_u(pc) * w * w; pc += ic; u += du; if (u >= 1) { cfg[k].du = 0; break; } VL[i] += y * l_; VR[i] += y * r_; } cfg[k].ph = pc; cfg[k].u = u; }
}

/* SPDX-License-Identifier: MIT
 * Three more effects on everything. */
/* bit flips: one bit of every sample turned over. What it does follows the loudness, so silence stays silent */
static struct { float env, g, hc, h[2], z[2]; int m; } bf;
static void bf_run(float *l, float *r, const float *p)
{
	static const unsigned char SECOND[7] = {0, 1, 2, 0, 3, 5, 7};
	if (newstep) { const u32 h = hs(stepn & 63, var[FX], 61); const int on = (h >> 8 & 255) < p[1] * 262, b = (int)(p[0] * 5.4f); bf.m = on ? 1 << (1 + b) | (b ? (SECOND[var[FX]] & ((1 << b) - 1)) : 0) : 0; }
	const float hold = 1 + p[2] * p[2] * 22; for (int i = 0; i < N; i++) {
		const float a = ab(l[i]) + ab(r[i]); bf.env += (a - bf.env) * (a > bf.env ? 0.03f : 0.0006f); const float e = bf.env * 0.75f + 0.003f; if ((bf.hc += 1) >= hold) { bf.hc -= hold; bf.h[0] = l[i]; bf.h[1] = r[i]; }
		bf.g += ((bf.m ? p[3] : 0) - bf.g) * 0.012f; float *c[2] = {l, r}; const float ie = 127 / e, oe = e / 127; for (int j = 0; j < 2; j++) { const int v = (int)cl(bf.h[j] * ie, -127, 127) + 128; bf.z[j] += (((v ^ bf.m) - 128) * oe - bf.z[j]) * 0.45f; c[j][i] += (bf.z[j] - c[j][i]) * bf.g; }
	}
}
/* the rungler on the filter: a shift register picks where it opens, on the beat, and remembers */
static struct { u32 r; float c, t, b; svs s[2]; } rf_;
static void rf_on(void) { rf_.r = hs(var[FX], 4, 4) | 1; }
static void rf_run(float *l, float *r, const float *p)
{
	static const unsigned char EV_[5] = {8, 4, 2, 1, 1}; const int ev = EV_[(int)(p[0] * 4.99f)];
	if ((newstep && stepn % ev == 0)) { rf_.b += 0.37f + 0.05f * var[FX]; if (rf_.b >= 1) rf_.b -= 1; const int o = rf_.r >> 7 & 1; rf_.r = (rf_.r << 1 | (rf() < p[3] ? (rf_.b > 0.5f) ^ o : o)) & 255; rf_.t = (rf_.r & 7) / 7.0f; }
	rf_.c += (rf_.t - rf_.c) * (p[0] > 0.8f ? 0.5f : 0.14f); svc k; sv_set(&k, 6500 * ex2(-p[1] * 5.6f * (1 - rf_.c)), 1.3f - 1.12f * p[2]); float *c[2] = {l, r}; const float w = cl(p[1] * 4, 0, 1), g = 0.5f + 0.4f * p[2];
	for (int j = 0; j < 2; j++) for (int i = 0; i < N; i++) { float b; const float y = sv_lp(&rf_.s[j], &k, c[j][i], &b); c[j][i] += (y + b * g - c[j][i]) * w; }
}
/* soggy comb: a loose string in the key that everything makes ring, with a Chebyshev grit on what is under 250 Hz and nothing else */
static struct { int16_t d[2][2048]; float z[2], lo[2], dl; int w; } sg;
static void sg_run(float *l, float *r, const float *p)
{
	static const signed char IV[7] = {-12, -5, 7, 0, 12, 3, 5}; float hz = mtof(G.root - 12 + IV[var[FX]] + 24 * p[1]); while (hz < 14) hz *= 2; sg.dl += (SR / hz - sg.dl) * 0.03f; if (sg.dl > 2000) sg.dl = 2000; if (sg.dl < 8) sg.dl = 8;
	const float fb = 0.60f + 0.385f * p[2], gr_ = p[3], wet = p[0], dk = 0.34f; float *c[2] = {l, r};
	for (int j = 0; j < 2; j++) { const float dl = sg.dl * (j ? 1.004f : 1); const int k = (int)dl; const float f = dl - k; float z = sg.z[j], lo = sg.lo[j]; int w = sg.w; for (int i = 0; i < N; i++) { const float x = (sg.d[j][(w - k) & 2047] * (1 - f) + sg.d[j][(w - k - 1) & 2047] * f) * (1 / 16000.0f); z += (x - z) * dk; const float in = c[j][i]; lo += ((in + z * 0.5f) - lo) * 0.0633f; const float u = cl(lo * 1.6f, -1, 1), g = (4 * u * u * u - 3 * u) * 0.35f + (2 * u * u - 1 + 1) * 0.12f; sg.d[j][w & 2047] = (int16_t)(soft(in * 0.5f + z * fb) * 16000); w++; c[j][i] = in * (1 - 0.45f * wet) + z * wet * 1.5f + g * gr_ * (0.3f + 0.7f * wet) * 1.4f; } sg.z[j] = z; sg.lo[j] = lo; } sg.w += N;
}

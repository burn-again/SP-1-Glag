/* SPDX-License-Identifier: MIT
 * Seven echoes on one tape and seven rooms in one patch of memory. The first of each is what the bench had. The rest run at 12 kHz.
 * Hall, Chamber, Shimmer and Bloom follow Glag's four (glag_space.h): forty ms late and brightest, close, climbing, swelling in. */
#define EB 32768
#define NH (N / 2)
static int16_t eb[EB]; static u32 ew;
static const unsigned char ESTEP[8] = {1, 2, 3, 4, 6, 8, 12, 16};
static struct { float dl, lp, hp, lp2, hpz, env, ph, pu, thr, g, gt, sh, shc, px, pl, pr, ol, or_, tap[5], tg[5], tt[5], tp[5], cat; int cap, cn, cd; u32 cs; float wob; } ec;
static inline float et(float back) { const int k = (int)back; const float f = back - k; const u32 a = ew - 1 - k; return (eb[a & (EB - 1)] * (1 - f) + eb[(a - 1) & (EB - 1)] * f) * (1 / 26000.0f); }
static float throw_;
static void echo12(const float *in, float *el, float *er, const float *p, float dry)
{
	const int k = G.mod[ECHO]; float want = stepms * ESTEP[(int)(p[0] * 7.99f)] * 12.0f; while (want > EB - 1600) want *= 0.5f; if (ec.dl < 10) ec.dl = want; ec.dl += (want - ec.dl) * (k == 2 || k == 3 ? 0.02f : 0.2f); ec.dl = ab(want - ec.dl) < 0.6f ? want : ec.dl;
	const float fb = p[1], dk = 0.92f - 0.80f * p[2], mo = p[3]; float lp = ec.lp, hp = ec.hp, lp2 = ec.lp2;
	ec.ph += DT * 0.31f; if (ec.ph > 1) ec.ph -= 1; ec.wob += (rb() - ec.wob) * 0.004f; ec.env += (dry - ec.env) * (dry > ec.env ? 0.3f : 0.012f);
	switch (k) {
	case 2: {                                     /* tape: two heads, and each time round darker and thinner */
		const float dl = ec.dl, w = mo * mo * 34, d0 = dl + w * (sin_u(tu(ec.ph)) + 6 * ec.wob) + w * 1.1f + 1, s = (d0 - (ec.px ? ec.px : d0)) / NH; float d = ec.px ? ec.px : d0; const float g = fb * 1.02f;
		for (int i = 0; i < NH; i++) { d += s; const float a = et(d), b = et(d * 0.625f); lp += (a - lp) * dk; hp += (lp - hp) * 0.075f; const float y = lp - hp; eb[ew++ & (EB - 1)] = (int16_t)(soft(in[i] + y * g) * 26000); el[i] = a * 0.85f + b * 0.32f; er[i] = a * 0.55f + b * 0.62f; } ec.px = d; break; }
	case 3: {                                     /* dub: driven, narrow, ducking, and thrown now and then */
		const float du = 1 / (1 + 7 * ec.env), g = fb * 1.13f; ec.g += (du - ec.g) * 0.12f; const float th = mix(1, 0.22f + 2.0f * throw_, mo);
		for (int i = 0; i < NH; i++) { const float a = et(ec.dl); lp += (a - lp) * (dk * 0.62f); lp2 += (lp - lp2) * 0.75f; hp += (lp2 - hp) * 0.11f; const float y = lp2 - hp; eb[ew++ & (EB - 1)] = (int16_t)(soft((in[i] * th + y * g) * 1.25f) * 26000 * 0.85f); el[i] = y * 1.35f * ec.g; er[i] = y * 1.15f * ec.g; } throw_ *= 0.988f; break; }
	case 4: {                                     /* backwards */
		const int L = (int)want < 600 ? 600 : (int)want > 15000 ? 15000 : (int)want; 
		for (int i = 0; i < NH; i++) { ec.cn++; float o[2]; for (int h = 0; h < 2; h++) { const int q = (ec.cn + h * L / 2) % L; const float u = (float)q / L, w = 4 * u * (1 - u); o[h] = et(2.0f * q + 2) * w; if (h && mo > 0.02f) o[h] += (et(1.0f * q + L * 0.5f + 2) * w - o[h]) * mo * 0.5f; } const float y = o[0] + o[1] * (0.35f + 0.65f * mo); lp += (y - lp) * dk; hp += (lp - hp) * 0.03f; eb[ew++ & (EB - 1)] = (int16_t)(soft(in[i] + (lp - hp) * fb * 0.75f) * 26000); ec.ol += (o[0] + o[1] * 0.5f - ec.ol) * dk; ec.or_ += (o[0] * 0.6f + o[1] * 0.95f - ec.or_) * dk; el[i] = ec.ol; er[i] = ec.or_; } break; }
	case 5: {                                     /* crumbling: every time round it has lost a little more */
		const float hold = 1 + mo * 5.5f; for (int i = 0; i < NH; i++) { float a = et(ec.dl); if (--ec.cn <= 0) { ec.cn = 240 + (int)(2600 * rf()); ec.gt = rf() < mo * 0.55f ? 0.06f : 1; } ec.g += (ec.gt - ec.g) * 0.035f; if ((ec.shc += 1) >= hold) { ec.shc -= hold; ec.sh = a; } lp += (ec.sh - lp) * dk; hp += (lp - hp) * 0.05f; const float y = (lp - hp) * ec.g; eb[ew++ & (EB - 1)] = (int16_t)(soft(in[i] + y * fb * 1.04f) * 26000); el[i] = y * 1.05f; er[i] = (i & 1 ? y : a * ec.g) * 0.85f; } break; }
	case 6: {                                     /* climbing: up (or down) an interval every time round */
		static const float RT3[5] = {0.5f, 0.6674f, 1.3348f, 1.4983f, 2.0f}; const float rt = RT3[(int)(mo * 4.99f)], W = 1100, st = (1 - rt) / W;
		for (int i = 0; i < NH; i++) { ec.pu += st; if (ec.pu >= 1) ec.pu -= 1; if (ec.pu < 0) ec.pu += 1; const float u = ec.pu, v = u < 0.5f ? u + 0.5f : u - 0.5f, wu = 1 - ab(2 * u - 1), a = et(ec.dl + u * W + 2) * wu + et(ec.dl + v * W + 2) * (1 - wu); lp += (a - lp) * dk; hp += (lp - hp) * 0.03f; const float y = lp - hp; eb[ew++ & (EB - 1)] = (int16_t)(soft(in[i] + y * fb * 1.0f) * 26000); el[i] = y * (0.9f - 0.3f * u); er[i] = y * (0.6f + 0.3f * u); } break; }
	case 7: {                                     /* scatter: five heads that are dealt again as it goes */
		for (int q = 0; q < 5; q++) { if (ec.tt[q] < 20 || (newstep && ((stepn + q * 5) & 15) == 0 && rf() < 0.15f + mo * 0.85f)) { ec.tt[q] = -1; } if (ec.tt[q] < 0) { ec.tg[q] -= 0.12f; if (ec.tg[q] <= 0) { ec.tg[q] = 0; float t = stepms * 12 * (1 + (rnd() >> 8) % (3 + ESTEP[(int)(p[0] * 7.99f)])); while (t > EB - 800) t *= 0.5f; ec.tap[q] = ec.tt[q] = t; ec.tp[q] = rf(); } } else if (ec.tg[q] < 1) ec.tg[q] += 0.06f; }
		for (int i = 0; i < NH; i++) { float a = 0, b = 0, s = 0; for (int q = 0; q < 5; q++) { const float x = eb[(ew - (u32)ec.tap[q]) & (EB - 1)] * (1 / 26000.0f) * ec.tg[q] * (0.75f - 0.09f * q); a += x * (1 - ec.tp[q]); b += x * ec.tp[q]; s += x; } ec.ol += (a - ec.ol) * dk; ec.or_ += (b - ec.or_) * dk; a = ec.ol; b = ec.or_; lp += (s - lp) * dk; hp += (lp - hp) * 0.05f; eb[ew++ & (EB - 1)] = (int16_t)(soft(in[i] + (lp - hp) * fb * 0.30f) * 26000); el[i] = a * 1.1f; er[i] = b * 1.1f; } break; }
	default: {                                    /* catch: it holds on to the last thing it heard for a while */
		const int L = (int)want; if (newstep && (stepn & 15) == 0) { if (ec.cap > 0) ec.cap--; else if (rf() < 0.40f + 0.5f * fb) { ec.cap = 1 + (int)(fb * 3.9f * rf()); ec.gt = 1; } if (!ec.cap) ec.gt = 0; }
		for (int i = 0; i < NH; i++) { ec.g += (ec.gt - ec.g) * 0.01f; const float a = et((float)L); lp += (a - lp) * (1 - 0.6f * mo * p[2]); const float y = mix(a, lp * (1 - 0.10f * mo), mo); eb[ew++ & (EB - 1)] = (int16_t)(cl(in[i] * (1 - ec.g) + y * mix(0.25f, 0.995f, ec.g), -1.2f, 1.2f) * 26000); lp2 += (a - lp2) * dk; const float o = lp2 * (0.45f + 0.55f * ec.g); el[i] = o; er[i] = o * 0.92f; } break; }
	}
	ec.lp = lp; ec.hp = hp; ec.lp2 = lp2;
}

/* ---------------------------------------------------------------- rooms */
#ifdef CX_DEVICE                         /* (in Glag's: only one room plays) */
typedef union { float f[4][1900]; int16_t i[15200]; } rm_u; extern int16_t rring[];
#define rm (*(rm_u *)(void *)rring)
#else
static union { float f[4][1900]; int16_t i[15200]; } rm;
#endif
#define rv rm.f
typedef struct { unsigned short at, len, n; } dline_;
static struct { dline_ d[12]; float z[4], hz[4], px[2], g, pu, sp, wb; float ap[14][2]; int kind, w, gr_[3], gp[3], gl[3]; float gg[3]; } ro;
static inline int16_t q16(float x) { int v = (int)(x * 20000); return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
static inline float al_(dline_ *d, float x, float g) { int16_t *b = rm.i + d->at; const float y = b[d->n] * (1 / 20000.0f), v = x + y * g; b[d->n] = (int16_t)(cl(v, -1.6f, 1.6f) * 20000); if (++d->n >= d->len) d->n = 0; return y - v * g; }
static const struct { short pre, a[6], l[4]; float gain; } RM[8] = {{0}, {0}, {2000, {142, 379, 107, 277, 0, 0}, {1777, 2137, 2557, 2999}, 1.15f}, {1400, {113, 251, 89, 199, 0, 0}, {761, 941, 1103, 1327}, 0.95f}, {1200, {142, 379, 107, 277, 0, 0}, {1693, 2053, 2381, 2749}, 0.85f}, {400, {613, 797, 1021, 1291, 1559, 1823}, {1423, 1601, 1867, 2131}, 1.2f}, {60, {0}, {1187, 1427, 0, 0}, 0.8f}, {13000, {97, 211, 0, 0, 0, 0}, {0}, 1.0f}};
static void room_on(int k) { ZERO(rm); ZERO(ro); ro.kind = k; if (k < 2 || k > 7) return; int at = 0, q = 0; const int len[11] = {RM[k].pre, RM[k].a[0], RM[k].a[1], RM[k].a[2], RM[k].a[3], RM[k].a[4], RM[k].a[5], RM[k].l[0], RM[k].l[1], RM[k].l[2], RM[k].l[3]}; for (q = 0; q < 11; q++) { ro.d[q].at = at; ro.d[q].len = len[q]; at += len[q]; } }
static void room12(const float *in, float *l, float *r, const float *p, float dry)
{
	const int k = ro.kind; const float size = 0.35f + 0.65f * p[0], T = 0.25f * ex2(p[1] * 5.3f), dk = 0.95f - 0.80f * p[2], la = p[3];
	ro.wb += DT * 0.6f; if (ro.wb > 1) ro.wb -= 1; int len[4]; float g[4]; for (int j = 0; j < 4; j++) { len[j] = (int)(RM[k].l[j] * size); g[j] = ex2(-9.966f * len[j] / (12000 * T)); }
	const float gain = RM[k].gain;
	if (k <= 5) {      /* line by line, a block at a time: every line is longer than a block */
		int pre = k == 2 ? 120 + (int)(la * 1870) : k == 3 ? 40 + (int)(la * 1350) : k == 4 ? 240 : 60; float du = 1; if (k == 2) { const float t = 1 / (1 + 3.2f * dry); ro.g += (t - ro.g) * 0.05f; du = ro.g; }
		const float sh = k == 4 ? la * la * 0.55f + la * 0.10f : 0, am = k == 5 ? 0.45f + 0.28f * la : 0.6f; const int na = k == 5 ? 6 : 4; float x[NH], y[4][NH], f[4][NH];
		{ dline_ *d = &ro.d[0]; int16_t *m = rm.i + d->at; int n = d->n >= pre ? 0 : d->n; for (int i = 0; i < NH; i++) { x[i] = m[n] * (1 / 20000.0f); m[n] = q16(in[i]); if (++n >= pre) n = 0; } d->n = n; }
		for (int j = 1; j <= na; j++) { dline_ *d = &ro.d[j]; int16_t *m = rm.i + d->at; int n = d->n; const int L = d->len; for (int i = 0; i < NH; i++) { const float o = m[n] * (1 / 20000.0f), v = x[i] + o * am; m[n] = q16(v); if (++n >= L) n = 0; x[i] = o - v * am; } d->n = n; }
		for (int j = 0; j < 4; j++) { dline_ *d = &ro.d[7 + j]; const int16_t *m = rm.i + d->at; int n = d->n >= len[j] ? 0 : d->n; float z = ro.z[j], hz = ro.hz[j]; const float gj = g[j]; const int L = len[j]; for (int i = 0; i < NH; i++) { const float o = m[n] * (1 / 20000.0f); if (++n >= L) n = 0; y[j][i] = o; z += (o - z) * dk; hz += (z - hz) * 0.012f; f[j][i] = (z - hz * 0.5f) * gj; } ro.z[j] = z; ro.hz[j] = hz; }
		if (sh > 0.005f) { float pu = ro.pu; int16_t *h = rm.i + 14000; for (int i = 0; i < NH; i++) { const float s = f[0][i] + f[1][i] + f[2][i] + f[3][i]; pu += 1 / 900.0f; if (pu >= 1) pu -= 1; const float u = 1 - pu, v = u < 0.5f ? u + 0.5f : u - 0.5f, w = 1 - ab(2 * u - 1), up = (h[(ro.w - (int)(u * 900)) & 1023] * w + h[(ro.w - (int)(v * 900)) & 1023] * (1 - w)) * (1 / 20000.0f) * sh; h[ro.w & 1023] = q16(s); ro.w++; const float q = s * 0.5f; f[0][i] += up - q; f[1][i] += up * 0.85f - q; f[2][i] += up - q; f[3][i] += up * 0.85f - q; } ro.pu = pu; }
		else for (int i = 0; i < NH; i++) { const float q = (f[0][i] + f[1][i] + f[2][i] + f[3][i]) * 0.5f; f[0][i] -= q; f[1][i] -= q; f[2][i] -= q; f[3][i] -= q; }
		for (int j = 0; j < 4; j++) { dline_ *d = &ro.d[7 + j]; int16_t *m = rm.i + d->at; int n = d->n >= len[j] ? 0 : d->n; const int L = len[j]; const float gi = j == 1 || j == 2 ? 0.42f : 0.5f; for (int i = 0; i < NH; i++) { m[n] = q16(x[i] * gi + f[j][i]); if (++n >= L) n = 0; } d->n = n; }
		const float o = gain * du; for (int i = 0; i < NH; i++) { l[i] = (y[0][i] + 0.45f * y[2][i] - 0.5f * y[3][i]) * o; r[i] = (y[1][i] + 0.45f * y[3][i] - 0.5f * y[2][i]) * o; }
	} else if (k == 6) {                          /* spring: every bounce comes back as a chirp */
		const float a = -(0.42f + 0.42f * la); for (int i = 0; i < NH; i++) { float o[2]; for (int j = 0; j < 2; j++) { dline_ *d = &ro.d[7 + j]; const int L = len[j] < 200 ? 200 : len[j]; if (d->n >= L) d->n = 0; float y = rm.i[d->at + d->n] * (1 / 20000.0f); ro.z[j] += (y - ro.z[j]) * dk; ro.hz[j] += (ro.z[j] - ro.hz[j]) * 0.05f; float x = in[i] * 0.55f + (ro.z[j] - ro.hz[j]) * -cl(g[j] * 1.0f, 0, 0.93f); for (int q = 0; q < 7; q++) { float *s = ro.ap[j * 7 + q]; const float v = x - a * s[0], w = a * v + s[0]; s[0] = s[1]; s[1] = v; x = w; } rm.i[d->at + d->n] = (int16_t)(cl(x, -1.6f, 1.6f) * 20000); d->n++; o[j] = y; } l[i] = o[0] * gain + o[1] * 0.3f; r[i] = o[1] * gain + o[0] * 0.3f; }
	} else {                                      /* sand: the last second, in grains */
		const int M = 13000; dline_ *d = &ro.d[0]; const float fb = cl(0.15f + 0.72f * p[1], 0, 0.86f); for (int i = 0; i < NH; i++) { float o[3], s = 0; for (int q = 0; q < 3; q++) { if (ro.gl[q] == 0 || ro.gp[q] >= ro.gl[q]) { ro.gl[q] = (int)(180 + 2600 * la * la + 500 * rf()); ro.gp[q] = ro.gp[q] == 0 && q ? ro.gl[q] * q / 3 : 0; ro.gr_[q] = 60 + (int)(rf() * rf() * (M - 200) * p[0]); ro.gg[q] = rf(); } const float u = (float)ro.gp[q] / ro.gl[q]; int at = d->n - ro.gr_[q]; if (at < 0) at += M; o[q] = rm.i[at] * (1 / 20000.0f) * 4 * u * (1 - u); ro.gp[q]++; s += o[q]; } ro.z[0] += (s - ro.z[0]) * dk; ro.hz[0] += (ro.z[0] - ro.hz[0]) * 0.03f; float x = al_(&ro.d[1], in[i] * 0.8f + (ro.z[0] - ro.hz[0]) * fb * 0.62f, 0.5f); x = al_(&ro.d[2], x, 0.5f); rm.i[d->n] = (int16_t)(cl(x, -1.6f, 1.6f) * 20000); if (++d->n >= M) d->n = 0; l[i] = (o[0] * ro.gg[0] + o[1] * ro.gg[1] + o[2] * ro.gg[2]) * gain * 1.2f; r[i] = (o[0] * (1 - ro.gg[0]) + o[1] * (1 - ro.gg[1]) + o[2] * (1 - ro.gg[2])) * gain * 1.2f; }
	}
}

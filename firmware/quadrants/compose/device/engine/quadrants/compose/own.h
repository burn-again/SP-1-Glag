/* SPDX-License-Identifier: MIT
 * The composer's own few players, for what Glag, Quadrants and the bench don't have: six small acid basses, three kits of thumps and
 * puffs, and four noises that something moves. 2 ms at a time, all of it dark enough for 12 kHz but the kits' noise; no tables but the
 * bench's sine. About 1 KB of RAM in all. */
#define NAC 6
#define SH (SR / 2)
static float nz_[N + 16]; static int nzok;                      /* one block of white noise, which everything here shares */
static const float *noise_(void) { if (!nzok) { nzok = 1; for (int i = 0; i < N + 16; i += 2) { const u32 x = rnd(); nz_[i] = (float)(int16_t)x * (1.0f / 32768); nz_[i + 1] = (float)((int)x >> 16) * (1.0f / 32768); } } return nz_; }
static float pole_(float hz) { const float w = 6.2832f / SR * hz; return w / (1 + w); }
static float poleh_(float hz) { const float w = 6.2832f / SH * hz; return w / (1 + w); }

/* ---------------------------------------------------------------- acid
 * One saw or square, four low-passes in a row with the last one fed back, an envelope on their edge, and a slide when a note begins before
 * the last has ended: a TB-303's plan, kept dark, and nothing in it distorts on purpose */
static struct { float m, to, x[2], y[4], env, amp, was, dec, acc, g, vel; u32 ph; int left, rest; signed char hollow; } ac[NAC];
static struct { float cut, res, dep, dec, acc; } acp[NAC]; static float acf[NAC];       /* how it is set, 0 to 1 each; and how far away */
static void ac_on(int v, float m, float vel, float dur)
{
	const int tied = ac[v].left > 0; ac[v].to = m; ac[v].left = (int)(dur * (1 / DT)); if (ac[v].left < 2) ac[v].left = 2;
	if (!tied) { ac[v].m = m; ac[v].env = 1; ac[v].acc = vel > 0.7f ? 1 : 0; ac[v].amp = 1; ac[v].vel = 0.45f + 0.55f * vel; } ac[v].rest = 0;
}
static int ac_run(int v, float *o)      /* 1 if it sounded */
{
	if (ac[v].rest > 60) return 0;
	const float ds = 0.10f + 1.5f * acp[v].dec * acp[v].dec, acc = ac[v].acc * acp[v].acc; ac[v].m += (ac[v].to - ac[v].m) * 0.045f; ac[v].env *= ex2(-DT / (ds * (acc > 0.3f ? 0.45f : 1) * 0.5f)); ac[v].amp *= ex2(-DT / (0.9f + ds));
	const int on = ac[v].left > 0; ac[v].left -= on; const float to = on ? ac[v].amp * ac[v].vel * (1 + 0.45f * acc * ac[v].env) : 0, a0 = ac[v].was; float a1 = a0 + (to - a0) * (to > a0 ? 0.5f : 0.3f); if (!on && a1 < 2e-4f) { a1 = 0; ac[v].rest++; } ac[v].was = a1;
	const float hz = mtof(ac[v].m), oct = 4.1f * acp[v].cut - 1.5f * acf[v] + acp[v].dep * (2.6f + 1.2f * acc) * ac[v].env; float fc = 105 * ex2(oct); if (fc > 2300) fc = 2300; if (fc < hz * 0.9f) fc = hz * 0.9f;
	const float g1 = poleh_(fc), g0 = ac[v].g > 0 ? ac[v].g : g1, k = (0.3f + 3.3f * acp[v].res) * (1 - 0.35f * g1); ac[v].g = g1;
	const u32 inc = (u32)(hz * (4294967296.0f / SH)); const float c = SH / (4 * hz) * (0.52f + 0.16f * k), da = (a1 - a0) * (1.0f / NH), dg = (g1 - g0) * (1.0f / NH); const int sq = ac[v].hollow;
	float x0 = ac[v].x[0], x1 = ac[v].x[1], p = ac[v].y[0], q = ac[v].y[1], r = ac[v].y[2], s = ac[v].y[3], a = a0, g = g0; u32 ph = ac[v].ph;
	for (int i = 0; i < NH; i++) {
		ph += inc; const float t = (float)(int)ph * (1.0f / 2147483648.0f), tt = t * t; float u = (tt - x0) * c; x0 = tt;
		if (sq) { const float w = (float)(int)(ph + 0x80000000u) * (1.0f / 2147483648.0f), ww = w * w; u -= (ww - x1) * c; x1 = ww; u *= 0.62f; }
		g += dg; a += da; const float b = s > 1.2f ? 1.2f : s < -1.2f ? -1.2f : s; u -= k * b * (1 - 0.15f * b * b); p += (u - p) * g; q += (p - q) * g; r += (q - r) * g; s += (r - s) * g; o[i] = s * a;
	}
	ac[v].x[0] = x0; ac[v].x[1] = x1; ac[v].y[0] = p; ac[v].y[1] = q; ac[v].y[2] = r; ac[v].y[3] = s; ac[v].ph = ph; return 1;
}

/* ---------------------------------------------------------------- three kits
 * A hit is at most two thumps, which are two numbers going round, and a puff, which is the noise between two edges. None of them rings */
/* (a kit is one sound in the middle; where it stands is its line's) */
typedef struct { float f1, dr, ms1, g1, f2, ms2, g2, hi, lo, msn, gn, in; signed char hold; } okd;      /* (dr: how far above it starts; in: how slowly the puff comes) */
static const okd OK_[3][6] = {
	{{74, 1.5f, 62, 0.95f, 121, 38, 0.42f, 620, 90, 55, 0.80f, 0.35f, 0},                      /* the attic: a full box comes down */
	 {128, 1.35f, 36, 0.62f, 203, 24, 0.30f, 1500, 210, 42, 0.62f, 0.5f, 0},                    /* a light one on top of another */
	 {58, 1.4f, 46, 0.60f, 0, 0, 0, 900, 160, 26, 0.26f, 0.5f, 0},                              /* a foot on the boards */
	 {0, 0, 0, 0, 0, 0, 0, 3400, 900, 11, 0.52f, 1, 1},                                         /* something small */
	 {0, 0, 0, 0, 0, 0, 0, 980, 170, 260, 0.36f, 0.02f, 0},                                     /* a scrape, if no noise line shoves */
	 {47, 1.2f, 95, 0.55f, 0, 0, 0, 340, 60, 120, 0.42f, 0.12f, 0}},                            /* the floor gives */
	{{52, 1.9f, 92, 1.0f, 93, 58, 0.50f, 760, 110, 34, 0.55f, 0.6f, 0},                         /* the machine: the block lands */
	 {71, 1.5f, 60, 0.70f, 117, 36, 0.30f, 900, 150, 24, 0.36f, 0.6f, 0},                       /* it bounces */
	 {88, 1.3f, 32, 0.44f, 0, 0, 0, 1200, 220, 16, 0.24f, 0.7f, 0},                             /* and again */
	 {0, 0, 0, 0, 0, 0, 0, 1700, 420, 70, 0.30f, 0.08f, 0},                                     /* cloth */
	 {0, 0, 0, 0, 0, 0, 0, 720, 120, 190, 0.50f, 0.05f, 0},                                     /* water slaps the glass */
	 {214, 1.2f, 9, 0.35f, 0, 0, 0, 4200, 1300, 6, 0.55f, 1, 0}},                               /* the dial clicks */
	{{49, 2.6f, 120, 1.0f, 0, 0, 0, 1900, 400, 7, 0.22f, 1, 0},                                 /* for the echo: a round kick */
	 {176, 1.25f, 30, 0.34f, 0, 0, 0, 3000, 620, 88, 0.72f, 0.8f, 1},                           /* a dusty snare */
	 {0, 0, 0, 0, 0, 0, 0, 2300, 520, 30, 0.50f, 0.5f, 2},                                      /* a brush of it */
	 {0, 0, 0, 0, 0, 0, 0, 9000, 3300, 20, 0.80f, 1, 0},                                        /* a tick */
	 {0, 0, 0, 0, 0, 0, 0, 8000, 2600, 150, 0.50f, 0.3f, 0},                                    /* a long one */
	 {0, 0, 0, 0, 0, 0, 0, 1500, 240, 70, 0.80f, 0.6f, 3}}};                                    /* coarse grains */
#define NTH 7
#define NPF 5
static struct { float x, y, e, k, c, cb; signed char at; } th_[NTH]; static struct { float a, b, e, k, w, kw, hi, lo; signed char at, hold; } pf_[NPF];
static struct { float size, dust, len, tone; } okp[2] = {{0.5f, 0.5f, 0, 0}, {0.5f, 0.5f, 0, 0}};
static float okb[2][N], okl[2]; static unsigned char okused[2];      /* (each kit line's sound) */
static float dec_(float ms) { return ex2(-6.64f * DT * 1000 / ms * 0.5f); }     /* 20 dB down after that long */
static void ok_hit(int at, int kit, int role, float vel, float dice_)
{
	const okd *d = &OK_[kit][role]; const float sz = ex2(0.5f * (dice_ - 0.5f) * (kit == 0 ? 0.55f : kit == 1 ? 0.24f : 0.05f) * 2 - (okp[at].size - 0.5f) * 1.5f), len = ex2(1.5f * okp[at].len), br = ex2(3 * okp[at].tone) * (0.72f + 0.4f * vel), thud = okp[at].dust < 0.5f ? 1 : 2 - 2 * okp[at].dust, dust = okp[at].dust > 0.5f ? 1 : 2 * okp[at].dust;
	for (int q = 0; q < 2; q++) { const float f = q ? d->f2 : d->f1, ms = q ? d->ms2 : d->ms1, g = (q ? d->g2 : d->g1) * thud; if (f <= 0 || g < 0.02f) continue; int b = 0; for (int i = 0; i < NTH; i++) if (th_[i].e < th_[b].e) b = i; if (th_[b].e < 0.01f) { th_[b].x = 0; th_[b].y = 1; } th_[b].e = vel * g; th_[b].k = dec_(ms * len * (0.8f + 0.3f * vel)); th_[b].cb = 6.2832f / SH * f * sz; th_[b].c = th_[b].cb * d->dr; th_[b].at = (signed char)at; }
	if (d->gn * dust > 0.02f) { int b = 0; for (int i = 0; i < NPF; i++) if (pf_[i].e < pf_[b].e) b = i; if (pf_[b].e < 0.01f) pf_[b].a = pf_[b].b = 0; pf_[b].e = vel * d->gn * dust * 1.6f; pf_[b].k = dec_(d->msn * len); pf_[b].w = 1; pf_[b].kw = 1 - d->in; pf_[b].hi = pole_(cl(d->hi * sz * br, 60, 9000)); pf_[b].lo = pole_(cl(d->lo * sz * br, 30, 5000)); pf_[b].at = (signed char)at; pf_[b].hold = d->hold; }
}
static void ok_run(void)                /* both kit lines, into okb */
{
	int th[2] = {0, 0}; okused[0] = okused[1] = 0; for (int i = 0; i < NTH; i++) if (th_[i].e > 3e-4f) th[(int)th_[i].at] = okused[(int)th_[i].at] = 1; for (int i = 0; i < NPF; i++) if (pf_[i].e > 3e-4f) okused[(int)pf_[i].at] = 1;
	float t[2][NH]; for (int a = 0; a < 2; a++) if (th[a]) for (int i = 0; i < NH; i++) t[a][i] = 0;
	for (int j = 0; j < NTH; j++) { const float e0 = th_[j].e; if (e0 <= 3e-4f) { th_[j].e = 0; continue; } const float e1 = e0 * th_[j].k, c = th_[j].c, de = (e1 - e0) / NH; th_[j].c += (th_[j].cb - c) * 0.16f; float x = th_[j].x, y = th_[j].y, e = e0, *o = t[(int)th_[j].at]; for (int i = 0; i < NH; i++) { x += c * y; y -= c * x; e += de; o[i] += x * e; } th_[j].x = x; th_[j].y = y; th_[j].e = e1; }
	for (int a = 0; a < 2; a++) { if (!okused[a]) { okl[a] = 0; continue; } float *o = okb[a]; if (th[a]) { float p = okl[a]; for (int i = 0; i < NH; i++) { const float q = t[a][i]; o[2 * i] = (p + q) * 0.5f; o[2 * i + 1] = p = q; } okl[a] = p; } else { okl[a] = 0; for (int i = 0; i < N; i++) o[i] = 0; } }
	const float *z = 0; for (int j = 0; j < NPF; j++) { const float w0 = pf_[j].e; if (w0 <= 3e-4f) { pf_[j].e = 0; continue; } if (!z) z = noise_(); const float e0 = w0 * (1 - pf_[j].w); pf_[j].w *= pf_[j].kw; const float w1 = pf_[j].w > 0.5f ? w0 : w0 * pf_[j].k, e1 = w1 * (1 - pf_[j].w), hi = pf_[j].hi, lo = pf_[j].lo, de = (e1 - e0) / N; const int sh = pf_[j].hold; const float *q = z + j * 3; float a = pf_[j].a, b = pf_[j].b, e = e0, *o = okb[(int)pf_[j].at];
		if (sh) for (int i = 0; i < N; i++) { a += (q[(i >> sh) << sh] - a) * hi; b += (a - b) * lo; e += de; o[i] += (a - b) * e; } else for (int i = 0; i < N; i++) { a += (q[i] - a) * hi; b += (a - b) * lo; e += de; o[i] += (a - b) * e; } pf_[j].a = a; pf_[j].b = b; pf_[j].e = w1; }
}

/* ---------------------------------------------------------------- four noises, one at a time */
static struct { float a[8], b[4], g[4], w[4], t, x, v; int n, wait; } oa;
static float oap[4] = {0.5f, 0.5f, 0.5f, 0.5f}, oa_dark; static float OL[NH], OR[NH];
/* a shove: something heavy slides over boards. It grips and gives, and stops when somebody says so (or by itself, if no drums do) */
static struct { float t, len, w, pan; int own; } shv;
static void shove_(float sec, float w, float pan) { shv.t = 0; shv.len = sec; shv.w = w; shv.pan = pan; }
static void oa_shove(void)
{
	if (shv.len <= 0) { if (shv.own && --oa.wait <= 0) { oa.wait = (int)((2.5f + 6 * rf()) * 500); shove_(0.5f + rf(), 0.4f + 0.6f * rf(), rb() * 0.6f); } if (oa.g[0] < 1e-3f) return; }
	float s = 0; if (shv.len > 0) { const float x = (shv.t += DT) / shv.len; if (x >= 1) shv.len = 0; else { s = x < 0.7f ? x / 0.7f : (1 - x) / 0.3f; s = s * (2 - s); } }
	/* how it grips: it hangs, and lets go */
	oa.x += (0.02f + 0.10f * s) * (0.4f + 1.2f * rf()); if (oa.x > 1) { oa.x = 0; oa.v = 0.35f + 0.65f * rf(); } const float grip = 1 - oap[1] * 0.75f * (1 - oa.x) * oa.v, to = s * grip * (0.55f + 0.45f * shv.w), g0 = oa.g[0], g1 = oa.g[0] += (to - g0) * 0.22f;
	const float f = (170 + 420 * s * grip) * ex2(1.2f * (0.5f - oap[0]) + 2 * oa_dark), hi = poleh_(cl(f * 2.1f, 80, 5000)), lo = poleh_(cl(f * 0.45f, 40, 2000)), lw = poleh_(110), dg = (g1 - g0) / NH, l = 1 - 0.6f * cl(shv.pan, 0, 1), r = 1 + 0.6f * cl(shv.pan, -1, 0); const float *z = noise_(); float a = oa.a[0], b = oa.a[1], c = oa.a[2], d = oa.a[3], g = g0; const float sub = 2.4f * oap[0];
	for (int i = 0; i < NH; i++) { a += (z[i] - a) * hi; d += (a - d) * hi; b += (d - b) * lo; c += (a - c) * lw; g += dg; const float o = ((d - b) * 1.7f + c * sub) * g; OL[i] = o * l; OR[i] = o * r; }
	oa.a[0] = a; oa.a[1] = b; oa.a[2] = c; oa.a[3] = d;
}
/* the drum of the machine: how fast it turns, where it is (0 to 1), which way, and how full of water */
static struct { float sp, at, root; signed char dir, driven; } wsh = {1, 0, 45, 1, 0};
static void oa_water(void)
{
	if (!wsh.driven) { wsh.sp = 0.8f; wsh.at += DT * wsh.sp; if (wsh.at >= 1) wsh.at -= 1; }
	const float *z = noise_(); const float fast = cl((wsh.sp - 1.6f) * 0.35f, 0, 1), s0 = sin_u(tu(wsh.at)), s = s0 > 0 ? s0 : 0, sl = s * s * (1 - fast) * cl(wsh.sp * 1.6f, 0, 1), hiss = 0.10f * fast;
	const float to = (sl + hiss) * (0.25f + 1.5f * oap[0]), g0 = oa.g[0], g1 = oa.g[0] += (to - g0) * 0.06f, hi = poleh_((260 + 900 * oa.g[1]) * ex2(1.4f * (0.5f - oap[2]) + 2 * oa_dark)), lo = poleh_(140); oa.g[1] += (sl - oa.g[1]) * 0.03f;
	/* its motor: the key's low note and two above it, held in place. How fast it runs is only how loud it is */
	const float hum = cl(wsh.sp * 0.7f, 0, 1) * oap[1] * 0.5f, h0 = oa.g[2], h1 = oa.g[2] += (hum - h0) * 0.012f, c1 = 6.2832f / SH * mtof(wsh.root), c2 = c1 * 2, c3 = c1 * 3; oa.t += DT * (3 + 5 * wsh.sp); if (oa.t >= 1) oa.t -= (int)oa.t; const float throb = 1 + 0.22f * sin_u(tu(oa.t));
	float a = oa.a[0], b = oa.a[1], d = oa.a[2], x = oa.b[0], y = oa.b[1], x2 = oa.b[2], y2 = oa.b[3], x3 = oa.a[3], y3 = oa.a[4], g = g0, hh = h0; if (ab(x) + ab(y) < 0.5f) { y = 1; x = 0; y2 = 1; x2 = 0; y3 = 1; x3 = 0; } const float dg = (g1 - g0) / NH, dh = (h1 - h0) / NH, side = 0.5f * s0 * (float)wsh.dir, l = 1 - cl(side, 0, 1) * 0.7f, r = 1 + cl(side, -1, 0) * 0.7f;
	for (int i = 0; i < NH; i++) { a += (z[i] - a) * hi; d += (a - d) * hi; b += (d - b) * lo; g += dg; hh += dh; x += c1 * y; y -= c1 * x; x2 += c2 * y2; y2 -= c2 * x2; x3 += c3 * y3; y3 -= c3 * x3; const float o = (d - b) * 2.4f * g, m = (x * 0.55f + x2 * 0.40f + x3 * 0.16f) * hh * throb; OL[i] = o * l + m; OR[i] = o * r + m; }
	const float n1 = 1.5f - 0.5f * (x * x + y * y), n2 = 1.5f - 0.5f * (x2 * x2 + y2 * y2), n3 = 1.5f - 0.5f * (x3 * x3 + y3 * y3); oa.a[0] = a; oa.a[1] = b; oa.a[2] = d; oa.b[0] = x * n1; oa.b[1] = y * n1; oa.b[2] = x2 * n2; oa.b[3] = y2 * n2; oa.a[3] = x3 * n3; oa.a[4] = y3 * n3;
}
/* a murmur: low bubbles that come in syllables, on notes of the chord, a few to a sentence, and then a breath */
#define NMU 6
static struct { float x, y, e, k, c, rise, w, l, r; } mu[NMU]; static int mu_pc[6] = {45, 48, 52, 57, 60, 64}, mu_n = 4;
static void oa_murmur(void)
{
	if (--oa.wait <= 0) {
		if (oa.n <= 0) { oa.n = 5 + (int)(rf() * (4 + 12 * oap[0])); oa.wait = (int)((0.35f + (2.6f - 2.2f * oap[0]) * rf()) * 500); oa.x = 0.2f + 0.6f * rf(); }
		else { oa.n--; oa.wait = (int)((0.075f + 0.13f * rf() * rf() + (1 - oap[0]) * 0.05f) * 500); oa.x += rb() * 0.22f - (oa.n < 3 ? 0.10f : 0); oa.x = cl(oa.x, 0, 1);
			const int k = 1 + (int)(rf() * (1.2f + 1.6f * oap[2])); for (int q = 0; q < k; q++) { int b = 0; for (int j = 0; j < NMU; j++) if (mu[j].e < mu[b].e) b = j; const int i = (int)(cl(oa.x + 0.25f * (rf() - 0.5f), 0, 0.999f) * mu_n); const float m = (float)mu_pc[i] + 12 * (oap[1] < 0.34f) - 12 * (oap[1] > 0.8f), p = rb() * 0.5f; if (mu[b].e < 0.004f) { mu[b].x = 0; mu[b].y = 1; } mu[b].c = 6.2832f / SH * mtof(m); mu[b].rise = 1 + (0.0010f + 0.0030f * rf()) * (0.4f + 1.6f * oap[2]); mu[b].e = (0.35f + 0.65f * rf()) * (q ? 0.55f : 1); mu[b].w = 1; mu[b].k = dec_(70 + 150 * rf()); mu[b].l = 1 - (p > 0 ? p : 0); mu[b].r = 1 + (p < 0 ? p : 0); } oa.g[1] = 0.6f; }
	}
	for (int i = 0; i < NH; i++) OL[i] = OR[i] = 0;
	for (int j = 0; j < NMU; j++) { if (mu[j].e < 5e-4f) { mu[j].e = 0; continue; } const float e0 = mu[j].e * (1 - mu[j].w); mu[j].w *= 0.62f; mu[j].e *= mu[j].k; const float e1 = mu[j].e * (1 - mu[j].w), c = mu[j].c, de = (e1 - e0) / NH, l = mu[j].l, r = mu[j].r; mu[j].c *= mu[j].rise; float x = mu[j].x, y = mu[j].y, e = e0; for (int i = 0; i < NH; i++) { x += c * y; y -= c * x; e += de; const float o = x * e; OL[i] += o * l; OR[i] += o * r; } mu[j].x = x; mu[j].y = y; }
	/* and a little wet air around it */
	const float wet = oap[3] * 0.5f; if (wet > 0.01f) { const float *z = noise_(), g0 = oa.g[0], g1 = oa.g[0] += (oa.g[1] - g0) * 0.08f, hi = poleh_(420 * ex2(2 * oa_dark)), lo = poleh_(150), dg = (g1 - g0) / NH; oa.g[1] *= 0.965f; float a = oa.a[0], b = oa.a[1], d = oa.a[2], g = g0; for (int i = 0; i < NH; i++) { a += (z[i] - a) * hi; d += (a - d) * hi; b += (d - b) * lo; g += dg; const float o = (d - b) * g * wet * 3; OL[i] += o; OR[i] += o; } oa.a[0] = a; oa.a[1] = b; oa.a[2] = d; }
}
/* wheels on a wooden floor: up to three skaters, each a rumble with a place around the head, and the seams they roll over */
static struct { float at[3], sp[3], seam[3], a[3], g[3], ck, ckp; int two; } wl = {{0, 0.37f, 0.71f}, {1, 1.31f, 0.77f}, {0}, {0}, {0}, 0, 0, 0}; static float wl_turn = 0.25f;      /* (turns a second) */
static void oa_wheels(void)
{
	const float *z = noise_(); const int n = 1 + (int)(oap[0] * 2.99f); for (int i = 0; i < NH; i++) OL[i] = OR[i] = 0;
	for (int j = 0; j < n; j++) {
		wl.at[j] += DT * wl_turn * wl.sp[j]; if (wl.at[j] >= 1) wl.at[j] -= 1; const float s = sin_u(tu(wl.at[j])), c = sin_u(tu(wl.at[j]) + 0x40000000u), near_ = 0.5f + 0.5f * c, g1 = (0.22f + 0.78f * near_ * near_) * 0.62f * (0.35f + 1.3f * oap[2]), g0 = wl.g[j]; wl.g[j] = g1;
		const float k = poleh_((130 + 330 * near_) * ex2(2 * oa_dark)), l = (1 - 0.72f * cl(s, 0, 1)), r = (1 + 0.72f * cl(s, -1, 0)), dg = (g1 - g0) / NH; float a = wl.a[j], g = g0; const float *q = z + j * 5; for (int i = 0; i < NH; i++) { a += (q[i] - a) * k; g += dg; const float o = a * g; OL[i] += o * l; OR[i] += o * r; } wl.a[j] = a;
		/* a seam every so often: two axles, two soft knocks */
		wl.seam[j] -= DT * (1.9f + 1.2f * wl.sp[j]) * (0.6f + 1.2f * oap[1]); if (wl.seam[j] <= 0) { if (wl.two >> j & 1) { wl.two &= ~(1 << j); wl.seam[j] = 0.9f + 0.25f * rf(); } else { wl.two |= 1 << j; wl.seam[j] = 0.20f; } if (oap[3] > 0.02f) { wl.ck = (0.30f + 0.70f * near_) * oap[3]; wl.ckp = s; } }
	}
	if (wl.ck > 1e-3f) { const float hi = poleh_(1100 * ex2(2 * oa_dark)), lo = poleh_(260), e0 = wl.ck, e1 = wl.ck *= 0.72f, de = (e1 - e0) / NH, l = 1 - 0.72f * cl(wl.ckp, 0, 1), r = 1 + 0.72f * cl(wl.ckp, -1, 0); float a = oa.a[0], b = oa.a[1], e = e0; for (int i = 0; i < NH; i++) { a += (z[i + 11] - a) * hi; b += (a - b) * lo; e += de; const float o = (a - b) * e * 1.1f; OL[i] += o * l; OR[i] += o * r; } oa.a[0] = a; oa.a[1] = b; }
}
static void (*const OA_[4])(void) = {oa_shove, oa_water, oa_murmur, oa_wheels};
static void own_clear(void) { ZERO(ac); for (int v = 0; v < NAC; v++) ac[v].rest = 99; ZERO(th_); ZERO(pf_); ZERO(oa); ZERO(mu); shv.len = 0; wsh.at = 0; wsh.sp = 1; wsh.dir = 1; wl.ck = 0; wl.two = 0; for (int j = 0; j < 3; j++) wl.at[j] = 0.37f * j, wl.seam[j] = 0.3f * j, wl.g[j] = wl.a[j] = 0; }

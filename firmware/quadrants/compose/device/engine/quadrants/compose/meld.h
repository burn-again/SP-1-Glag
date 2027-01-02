/* SPDX-License-Identifier: MIT
 * Two methods in one note: each of these begins as one kind of synthesis and ends as another, or is both. And two noises that say
 * nothing by themselves: they hear the drums, and answer in the chord. All of it at 12 kHz, 2 ms at a time. */
#define NME 10
static struct { signed char l, k; float m, hz, vel, t, left, amp, was, z, z2, hp, a[6], b[6], w, ws; u32 p, q; int st; } me_[NME];
static float mep[NL][4], melen[NL], metone[NL], mefar[NL], me_beat = 0.5f;        /* how each line has it; a beat, seconds */
static float meb[NL][NH]; static unsigned char meused[NL], men[NL][6];
#define ME_RAD 1.7089e8f                /* a radian, in quarters of sin_u's turn */
static void me_on(int l, int k, float m, float vel, float dur)
{
	if (k == 3) while (m > 83) m -= 12;        /* (the swarm's oscillators run away above 1 kHz or so) */
	static const float LV_[6] = {1, 1.7f, 1.35f, 0.6f, 1, 0.5f}; const int most = l == 2 ? 1 : l == 8 ? 4 : 3; int b = -1, n = 0, mine = -1;
	for (int i = 0; i < NME; i++) if (me_[i].l == l && me_[i].amp > 0) { n++; if (me_[i].m == m && me_[i].k == k) b = i; if (mine < 0 || me_[i].was < me_[mine].was) mine = i; }
	if (b < 0 && n >= most) b = mine; if (b < 0) for (int i = 0; i < NME; i++) if (me_[i].amp <= 0) { b = i; break; } if (b < 0) { b = 0; for (int i = 1; i < NME; i++) if (me_[i].was < me_[b].was) b = i; }
	if (me_[b].amp <= 0 || me_[b].k != k || me_[b].was < 1e-3f) { ZERO(me_[b]); for (int i = 0; i < 6; i++) { const float u = rf(); me_[b].a[i] = k == 3 ? sin_u(tu(u)) : 0; me_[b].b[i] = k == 3 ? sin_u(tu(u) + 0x40000000u) : 0; } }
	me_[b].l = (signed char)l; me_[b].k = (signed char)k; me_[b].m = m; me_[b].hz = mtof(m); me_[b].vel = (0.35f + 0.65f * vel) * LV_[k]; me_[b].t = 0; me_[b].left = dur; me_[b].amp = 1; me_[b].st = -1;
	if (k == 3 || k == 5) me_[b].w = 0;
}
static void me_off(int l) { for (int i = 0; i < NME; i++) if (me_[i].l == l) me_[i].amp = 0; }
static float me_glide(float a, float b, float t, float tau) { return b + (a - b) * ex2(-1.4427f * t / tau); }      /* from a to b */
static void me_run(int v)
{
	const int l = me_[v].l, k = me_[v].k; const float *p = mep[l], slow = l == 8 ? 4 : 1, f = me_[v].hz, far = mefar[l], len = ex2(1.6f * melen[l]); const float t = me_[v].t += DT; const int on = me_[v].left > 0; me_[v].left -= DT;
	/* how loud: it opens, sinks to where it is held, and lets go */
	static const float AT_[6] = {0.006f, 0.003f, 0.004f, 0.09f, 0.008f, 0.05f}, DE_[6] = {0.9f, 2.5f, 0.55f, 4, 0.7f, 2.2f}, SU_[6] = {0.34f, 0.7f, 0.22f, 0.8f, 0.16f, 0.6f}, RE_[6] = {0.16f, 0.12f, 0.12f, 0.45f, 0.20f, 0.40f};
	const float at = l == 8 ? (k == 3 || k == 5 ? 0.35f : 0.22f) : AT_[k], su = l == 8 ? 0.85f : SU_[k], up = t < at ? t / at : 1, to = on ? up * (su + (1 - su) * ex2(-1.4427f * t / (DE_[k] * len))) * me_[v].vel : 0, a0 = me_[v].was; float a1 = a0 + (to - a0) * (to > a0 ? (at < 0.01f ? 0.55f : 0.25f) : on ? 0.3f : DT / (RE_[k] * len) * 1.6f);
	if (!on && a1 < 3e-4f) { a1 = 0; me_[v].amp = 0; } me_[v].was = a1; const float da = (a1 - a0) / NH, dark = ex2(1.8f * metone[l] - 1.3f * far); float *o = meb[l], a = a0; if (!meused[l]) { meused[l] = 1; for (int i = 0; i < NH; i++) o[i] = 0; for (int i = 0; i < 6; i++) men[l][i] = 0; } men[l][k]++;
	const u32 in = (u32)(f * (4294967296.0f / SH)); u32 ph = me_[v].p, q = me_[v].q; float z = me_[v].z, y2 = me_[v].z2, hp = me_[v].hp;
	switch (k) {
	case 0: {                       /* a sine that feeds itself: a little of its own end bends its phase, and it is a saw. Much more and it would whistle at a third of the sample rate, so from there on noise bends it as well. It clears up as it rings */
		const float gt = me_glide(0.4f + 3.0f * p[0], 0.1f + 1.3f * p[2], t, 0.04f * ex2(5.5f * p[1]) * slow) * (1 - 0.35f * far), fb = gt < 1.1f ? gt : 1.1f, d = fb * 0.5f * ME_RAD * 4, dn = cl(0.07f * gt * gt * gt * gt * ME_RAD * 4, 0, 1.3e9f), *nz = noise_() + v, lo = poleh_(cl((800 + 5 * f) * (0.6f + 0.55f * gt) * dark, 120, 4600)), sub = 0.75f * p[3]; float y = me_[v].w, y1 = me_[v].ws;
		for (int i = 0; i < NH; i++) { ph += in; q += in >> 1; const float u = sin_u(ph + (u32)(int)((y + y1) * d + nz[i] * dn)); y1 = y; y = u; z += (u + sub * sin_u(q) - z) * lo; a += da; o[i] += z * a; } me_[v].w = y; me_[v].ws = y1; break; }
	case 1: {                       /* pulses that become a note: each is a few waves of the note, so when they come often enough, they are it. They double on the beat, and every doubling is an octave. Or the other way: a note that falls apart */
		int k0 = (int)(1.5f + 5.49f * (1 - p[0])); while (k0 > 1 && f / (1 << k0) < 2.6f) k0--; static const float EV_[4] = {0.25f, 0.5f, 1, 2}; const float each = EV_[(int)cl(p[1] * 3.99f, 0, 3)] * me_beat; int s = (int)(t / each), oct = p[3] < 0.5f ? (s >= k0 ? 0 : k0 - s) : s < k0 ? s : k0;
		const u32 it = in >> oct; const float ms = 5 + 26 * p[2], kw = ex2(-6.64f / (ms * 0.001f * SH * (oct ? 1 : 1.8f))), lo = poleh_(cl((650 + 5 * f) * dark, 110, 4200)), g = oct > 2 ? 1.2f : oct == 2 ? 0.75f : oct == 1 ? 0.5f : 0.36f, dust = oct ? 0.16f : 0.03f; const float *nz = noise_() + v; float w = me_[v].w, ws = me_[v].ws;
		if (me_[v].st < 0) { me_[v].st = 0; q = 0; ph = 0; w = 1; }
		for (int i = 0; i < NH; i++) { ph += in; const u32 q0 = q; q += it; if (q < q0) { w = 1; q = ph >> oct; } w *= kw; ws += (w - ws) * 0.28f; const float s = sin_u(ph), ss = s * s; z += ((s + ws * (1.24f * (ss - 0.5f) + 1.4f * s * (ss - 0.75f) * ws) + nz[i] * dust) * ws * g - z) * lo; a += da; o[i] += z * a; } me_[v].w = w; me_[v].ws = ws; break; }
	case 2: {                       /* a bent cosine: a wave that hurries in every turn and waits for the next one. It sounds like a filter closing, and there is none */
		float most = 3000 * dark / f; if (most > 18) most = 18; if (most < 1) most = 1; const float r1 = 1 + (most - 1) * (0.15f + 0.85f * p[0]), r0 = 1 + (r1 - 1) * 0.9f * p[2], r = me_glide(r1, r0, t, 0.04f * ex2(5.5f * p[1]) * slow), rw = me_[v].w > 0 ? me_[v].w : r, lo = poleh_(cl(3300 * dark, 200, 4600)), body = 0.25f + 0.7f * p[3]; me_[v].w = r; u32 rq = (u32)(rw * 65536); const u32 dq = (u32)(int)((r - rw) * 65536 / NH); const float k_ = poleh_(25);
		for (int i = 0; i < NH; i++) { ph += in; rq += dq; const float w = 1 - (float)(ph >> 8) * (1.0f / 16777216.0f), u = w * sin_u((u32)((unsigned long long)ph * rq >> 16)) + body * sin_u(ph); z += (u - z) * lo; hp += (z - hp) * k_; a += da; o[i] += (z - hp) * a; } break; }
	case 3: {                       /* a swarm: six sines near the note. Each listens for where the rest are and leans that way (Kuramoto's sum), so they agree, and when they let go they scatter */
		static const float AT[6] = {-1, 0.62f, -0.35f, 1, -0.8f, 0.9f}; const float late = 0.1f * ex2(5.6f * p[2]), x = on ? cl(t / late, 0, 1) : 0, pull = 0.03f * p[1] * x * x * x * x, cents = (3 + 150 * p[0] * p[0]) * (on ? 1 : 1.5f); const int hi = p[3] > 0.02f; const float hiw = hi ? 0.25f + 0.75f * p[3] : 1;
		float sx[2] = {0, 0}, sy[2] = {0, 0}; for (int i = 0; i < 6; i++) { const int g = hi && i > 2; sx[g] += me_[v].a[i]; sy[g] += me_[v].b[i]; } const int n1 = hi ? 3 : 0, n0 = 6 - n1; float coh = __builtin_sqrtf(sx[0] * sx[0] + sy[0] * sy[0]) / n0; me_[v].w += (coh - me_[v].w) * 0.05f; const float gn = 1 / ((hi ? 3 + 1.2f * hiw : 5) * (0.55f + 0.45f * me_[v].w)), lo = poleh_(cl((900 + 6 * f) * dark, 150, 4800));
		float c[6]; for (int i = 0; i < 6; i++) { const int g = n1 && i >= n0, m_ = g ? n1 : n0; const float lean = (sx[g] * me_[v].b[i] - sy[g] * me_[v].a[i]) / m_, hz = f * (g ? 2 : 1) * (1 + cents * AT[i] * 0.000578f * (g ? 0.6f : 1)); c[i] = 2 * sin_u((u32)((hz * 0.5f / SH + pull * lean / NH * 1.0f) * 4294967296.0f)); }
		float s[NH]; for (int j = 0; j < 6; j += 3) { float x0 = me_[v].a[j], u0 = me_[v].b[j], x1 = me_[v].a[j + 1], u1 = me_[v].b[j + 1], x2 = me_[v].a[j + 2], u2 = me_[v].b[j + 2]; const float c0 = c[j], c1 = c[j + 1], c2 = c[j + 2];
			if (!j) for (int i = 0; i < NH; i++) { x0 += c0 * u0; u0 -= c0 * x0; x1 += c1 * u1; u1 -= c1 * x1; x2 += c2 * u2; u2 -= c2 * x2; s[i] = x0 + x1 + x2; } else for (int i = 0; i < NH; i++) { x0 += c0 * u0; u0 -= c0 * x0; x1 += c1 * u1; u1 -= c1 * x1; x2 += c2 * u2; u2 -= c2 * x2; s[i] += (x0 + x1 + x2) * hiw; }
			const float n_0 = 1.5f - 0.5f * (x0 * x0 + u0 * u0), n_1 = 1.5f - 0.5f * (x1 * x1 + u1 * u1), n_2 = 1.5f - 0.5f * (x2 * x2 + u2 * u2); me_[v].a[j] = x0 * n_0; me_[v].b[j] = u0 * n_0; me_[v].a[j + 1] = x1 * n_1; me_[v].b[j + 1] = u1 * n_1; me_[v].a[j + 2] = x2 * n_2; me_[v].b[j + 2] = u2 * n_2; }
		for (int i = 0; i < NH; i++) { z += (sin_u((u32)(int)(s[i] * gn * 1.9f * ME_RAD) * 4u) - z) * lo; a += da; o[i] += z * a; } break; }
	case 4: {                       /* a folded sine: turned up past the edge, it folds back, and back again. What lets it through closes as it fades, treble first */
		const float rise = 0.004f * ex2(7.2f * p[1]) * slow, A = (0.5f + 4.6f * p[0] * (1 - 0.5f * far)) * (t < rise ? t / rise : 0.22f + 0.78f * ex2(-1.6f * (t - rise) / (0.5f * len * slow * ex2(4 * p[3] - 1.9f)))) + 0.35f, Aw = me_[v].w > 0 ? me_[v].w : A, lean = p[2] * 1.3f * ME_RAD, lo = poleh_(cl((350 + 4200 * a1 + 3 * f) * dark, 120, 4800)), k_ = poleh_(25), dA = (A - Aw) / NH; me_[v].w = A; float B = Aw;
		for (int i = 0; i < NH; i++) { ph += in; B += dA; const float u = sin_u((u32)(int)(B * ME_RAD * sin_u(ph) + lean) * 4u); z += (u - z) * lo; y2 += (z - y2) * lo; hp += (y2 - hp) * k_; a += da; o[i] += (y2 - hp) * a * 1.15f; } break; }
	default: {                      /* noise that becomes a note: three bands on it and its octaves that close until only the note is left */
		const float b0 = (0.15f + 2.4f * p[0]) * f + 60, b1 = 2 + 60 * p[3] * p[3], bw = me_glide(b0, b1, t, 0.05f * ex2(5.6f * p[1])), sure = 0.62f * (1 - cl(bw / b0 * 2.2f, 0, 1)); const int nb = 1 + (int)(p[2] * 2.99f); static const float R_[3] = {1, 2, 3}, G_[3] = {1, 0.7f, 0.5f}; const float *nz = noise_() + v; float s[NH]; for (int i = 0; i < NH; i++) s[i] = 0;
		for (int j = 0; j < nb; j++) { const float hz = f * R_[j]; if (hz > 4200) break; const float r = 1 - cl(3.1416f * bw * (1 + 0.5f * j) / SH, 0.0003f, 0.45f), rr = r * r, cw = sin_u(tu(hz / SH) + 0x40000000u), a1_ = 2 * r * cw, g = 2.2f * G_[j] * __builtin_sqrtf((1 - rr) * (1 - 2 * rr * (2 * cw * cw - 1) + rr * rr) / (1 + rr)); float u1 = me_[v].a[j], u2 = me_[v].b[j]; for (int i = 0; i < NH; i++) { const float u = nz[i] * g + a1_ * u1 - rr * u2; u2 = u1; u1 = u; s[i] += u; } me_[v].a[j] = u1; me_[v].b[j] = u2; }
		const float lo = poleh_(cl((1100 + 6 * f) * dark, 200, 5200)), s0 = me_[v].w, ds = (sure - s0) / NH; me_[v].w = sure; float e = s0; for (int i = 0; i < NH; i++) { ph += in; e += ds; const float s1 = sin_u(ph); z += (s[i] * (1 - 0.5f * e) + e * (s1 + 0.68f * (s1 * s1 - 0.5f)) - z) * lo; a += da; o[i] += z * a; } break; }
	}
	me_[v].p = ph; me_[v].q = q; me_[v].z = z; me_[v].z2 = y2; me_[v].hp = hp;
}

/* ---------------------------------------------------------------- what listens
 * hear: what the drums just played (or everything), 2 ms of it, as loud as they would be with their fader in the middle */
static float hear[NH]; static int hearing;
/* five strings tuned to the chord, and nobody plays them: the drums shake them */
#define NST 5
#define STL 240                         /* (a whole number of blocks, so that one never wraps) */
static float std_[NST][STL]; static struct { float L, lp, g, to, hold; signed char m, want; } sts[NST]; static int stw, ls_pc[NST] = {33, 45, 52, 57, 60}; static float sthp, stlp, stla, stlb;
static void oa_strings(void)
{
	const float ring = 0.5f * ex2(3.6f * oap[0]), damp = poleh_(cl(900 * ex2(2.6f * (oap[1] - 0.5f) + 2 * oa_dark), 150, 5200)), lag = (1 - damp) / damp; const int up_ = oap[2] >= 0.5f ? 12 : 0; float in[NH]; float hp = sthp, lp = stlp; const float kh = poleh_(70), kl = poleh_(1500);
	for (int i = 0; i < NH; i++) { hp += (hear[i] - hp) * kh; lp += (hear[i] - hp - lp) * kl; in[i] = lp * 0.55f; OL[i] = OR[i] = 0; } sthp = hp; stlp = lp;
	for (int j = 0; j < NST; j++) {
		const int m = ls_pc[j] + up_; if (sts[j].m != m) { if (sts[j].want != m) { sts[j].want = (signed char)m; sts[j].hold = 0.02f + 0.16f * rf(); } sts[j].hold -= DT; if (sts[j].hold <= 0) { sts[j].to = 0; if (sts[j].g < 0.004f) { sts[j].m = (signed char)m; sts[j].L = SH / mtof((float)m); sts[j].lp = 0; sts[j].to = 1; for (int i = 0; i < STL; i++) std_[j][i] = 0; } } } else sts[j].to = 1;
		const float L_ = cl(sts[j].L - lag, NH + 2, STL - 3), fb = ex2(-9.966f * L_ / (SH * ring)) , g0 = sts[j].g, g1 = sts[j].g += (sts[j].to - g0) * 0.09f, dg = (g1 - g0) / NH; const int n = (int)L_; const float fr = L_ - n, gl = 0.85f - 0.16f * j, gr_ = 0.2f + 0.16f * j; float y = sts[j].lp, g = g0, *d = std_[j], *o = &d[stw], b[NH + 1]; for (int i = 0; i <= NH; i++) { int q = stw - n - 1 + i; if (q < 0) q += STL; b[i] = d[q]; } float u0 = b[0];
		for (int i = 0; i < NH; i++) { const float u1 = b[i + 1]; y += (u1 + (u0 - u1) * fr - y) * damp; u0 = u1; g += dg; o[i] = in[i] + y * fb; const float out = y * g; OL[i] += out * gl; OR[i] += out * gr_; } sts[j].lp = y;
	}
	stw = (stw + NH) % STL;
}
/* the drums speak the chord: how loud they are in five bands, and the chord let through five of the same */
#define NVB 5
static struct { float g, c1, c2, y, z, u, v, e; } vb_[NVB]; static u32 vcp[4]; static float vcx[4], vch[4]; static int vbok, vc_pc[4] = {45, 52, 57, 60}, vc_n = 4;
static void oa_vocoder(void)
{
	static const float HZ[NVB] = {140, 330, 720, 1500, 3000}, TI[NVB] = {1.0f, 1.1f, 1.25f, 1.5f, 1.7f}; if (!vbok) { vbok = 1; for (int j = 0; j < NVB; j++) { const float w = HZ[j] / SH, al = sin_u(tu(w)) * 0.28f, n = 1 / (1 + al); vb_[j].g = al * n; vb_[j].c1 = 2 * sin_u(tu(w) + 0x40000000u) * n; vb_[j].c2 = (1 - al) * n; } }
	/* (both are two samples' difference first, and then five resonators) */
	float c[NH], dh[NH], dc[NH]; for (int i = 0; i < NH; i++) c[i] = OL[i] = OR[i] = 0; const float h_ = 1 - 0.85f * oap[1];
	for (int j = 0; j < vc_n; j++) { const float hz = mtof((float)vc_pc[j]), k = SH / (4 * hz) * 0.5f, a = (1 - h_) * k, b = 2 * h_ * k; const u32 in = (u32)(hz * (4294967296.0f / SH)); u32 ph = vcp[j]; float x0 = vcx[j] * k; for (int i = 0; i < NH; i++) { ph += in; const float t = (float)(int)ph * (1.0f / 2147483648.0f), q = a * t * t + b * ab(t); c[i] += q - x0; x0 = q; } vcp[j] = ph; vcx[j] = x0 / k; }
	float h1 = vch[0], h2 = vch[1], k1 = vch[2], k2 = vch[3]; for (int i = 0; i < NH; i++) { const float x = hear[i], y = c[i]; dh[i] = x - h2; h2 = h1; h1 = x; dc[i] = y - k2; k2 = k1; k1 = y; } vch[0] = h1; vch[1] = h2; vch[2] = k1; vch[3] = k2;
	const float rel = DT / (0.015f * ex2(4.6f * oap[0])), up_ = oap[2] - 0.5f;
	for (int j = 0; j < NVB; j++) {
		const float g = vb_[j].g, c1 = vb_[j].c1, c2 = vb_[j].c2; float y = vb_[j].y, z = vb_[j].z, sum = 0; for (int i = 0; i < NH; i++) { const float b = g * dh[i] + c1 * y - c2 * z; z = y; y = b; sum += b * b; } vb_[j].y = y; vb_[j].z = z;
		const float lv = __builtin_sqrtf(sum * (1.0f / NH)), e0 = vb_[j].e, e1 = vb_[j].e += (lv - e0) * (lv > e0 ? 0.55f : rel > 1 ? 1 : rel), t_ = TI[j] * 2.3f * g * ex2(1.1f * up_ * (j - 2) + (j > 2 ? 2 * oa_dark : 0)), dg = (e1 - e0) * t_ / NH, pl = j & 1 ? 1.1f : 0.8f, pr = j & 1 ? 0.8f : 1.1f; float u = vb_[j].u, v = vb_[j].v, a = e0 * t_;
		for (int i = 0; i < NH; i++) { const float b = dc[i] + c1 * u - c2 * v; v = u; u = b; a += dg; const float o = b * a; OL[i] += o * pl; OR[i] += o * pr; } vb_[j].u = u; vb_[j].v = v;
	}
}
static void meld_clear(void) { ZERO(me_); ZERO(sts); for (int j = 0; j < NST; j++) { sts[j].m = sts[j].want = 0; for (int i = 0; i < STL; i++) std_[j][i] = 0; } sthp = stlp = 0; ZERO(vb_); vbok = 0; ZERO(vcp); ZERO(vcx); ZERO(vch); stw = 0; for (int i = 0; i < NH; i++) hear[i] = 0; }

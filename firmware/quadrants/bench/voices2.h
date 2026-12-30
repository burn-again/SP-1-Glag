/* SPDX-License-Identifier: MIT
 * More voices. Ribbon, Glow, Upright and Flute are Glag's own (glag_engine.c, glag_new2.h), note for note its sums;
 * the gendy and the rungler follow Quadrants' tiny ones (drums.c, tune_hits.h), held for as long as the envelope says. */
static inline float saw_(u32 ph, u32 inc) { const float t = (float)ph * (1.0f / 4294967296.0f), dt = (float)inc * (1.0f / 4294967296.0f); float s = 2 * t - 1; if (t < dt) { const float x = t / dt; s -= x + x - x * x - 1; } else if (t > 1 - dt) { const float x = (t - 1) / dt; s -= x * x + x + x + 1; } return s; }
static float vib_, late_;                                       /* one slow hand for every vibrato */
static u32 vibp;
/* ribbon: a muted brass, two saws through a 24 dB low-pass that opens with the loudness */
static struct { env en; u32 a, b; float at, to, sl, t, l1, l2, l3, l4; } rb_[2];
static void rb_on(float m, float v) { const int c = ctx; const float sw = VP[2]; if (RESTS(rb_[c])) rb_[c].at = m + 0.18f - 2.4f * sw * sw; else if (sw < 0.05f) rb_[c].at = m + 0.18f; rb_[c].to = m; rb_[c].t = 0; en_on(&rb_[c].en, v * 0.8f); }
static void rb_run(const float *p)
{
	const int c = ctx; if (RESTS(rb_[c])) return; RAMP(rb_[c], 1)
	const float chr = p[0], ev = rb_[c].en.g > 0 ? e1_ / rb_[c].en.g : 0;
	rb_[c].at += (rb_[c].to - rb_[c].at) * (0.033f / (1 + 4 * p[2])); rb_[c].t += DT;
	const float late = p[3] * cl((rb_[c].t - 1.1f + 0.9f * p[3]) * 0.83f, 0, 1), vb = 1 + 0.0075f * late * vib_, hz = mtof(rb_[c].at) * vb, harm = 1.15f + (1.63f + 1.6f * chr) * ev;
	const float fc = cl(hz * harm * ex2(-(rb_[c].at - 60) * (1.0f / 60)), 1.1f * hz, 3000), g = cl(1 - ex2(-fc * (9.0647f / SR)), 0.005f, 0.8f), q = 0.3f + 2.3f * p[1] * p[1], mk = 1 + 0.6f * q; const u32 ia = inc_hz(hz * 1.0012f), ib = inc_hz(hz * 0.9988f);
	u32 a = rb_[c].a, b = rb_[c].b; float l1 = rb_[c].l1, l2 = rb_[c].l2, l3 = rb_[c].l3, l4 = rb_[c].l4;
	for (int i = 0; i < N; i++) { const float x = 0.5f * (saw_(a, ia) + saw_(b, ib)); a += ia; b += ib; const float u = x - q * l4; l1 += g * (u - l1); l2 += g * (l1 - l2); l3 += g * (l2 - l3); l4 += g * (l3 - l4); const float y = l4 * mk * e; e += de; VL[i] += y * 0.80f; VR[i] += y * 0.62f; }
	rb_[c].a = a; rb_[c].b = b; rb_[c].l1 = l1; rb_[c].l2 = l2; rb_[c].l3 = l3; rb_[c].l4 = l4;
}
/* gendy (Xenakis): a wave drawn between points that take a small step of their own each time round. The round stays as long as the note's */
#define GP_ 12
static struct { env en; float y[GP_], d[GP_], ph, sum, inv, f, lo, ba, pl, pr; int i, n; } gd[3];
static void gd_seed(void) { for (int j = 0; j < 3; j++) { gd[j].n = 6; for (int i = 0; i < GP_; i++) { gd[j].y[i] = 0.8f * rb(); gd[j].d[i] = 1; } gd[j].sum = 6; gd[j].inv = 1; } }
static void gd_on(float m, float v) { const int j = vn++ % 3; static const signed char W[7] = {3, 4, 5, 6, 8, 10, 12}; const int n = W[VV]; if (gd[j].n != n) { gd[j].n = n; gd[j].i = 0; gd[j].sum = 0; for (int i = 0; i < n; i++) gd[j].sum += gd[j].d[i]; } gd[j].f = mtof(m) * (1.0f / SR); gd[j].pl = 0.85f - 0.25f * j; gd[j].pr = 0.35f + 0.25f * j; en_on(&gd[j].en, v * 0.9f); }
static void gd_run(const float *p)
{
	const float w = 0.015f + 0.50f * p[0] * p[0], wd = 0.02f + 0.55f * p[1] * p[1], k0 = 0.05f + 0.80f * p[2] * p[2], st = p[3];
	for (int j = 0; j < 3; j++) {
		if (RESTS(gd[j])) continue; RAMP(gd[j], 1)
		const float turn = gd[j].f, gl = gd[j].pl, gr = gd[j].pr, k = k0; const int n = gd[j].n; float ph = gd[j].ph, lo = gd[j].lo, ba = gd[j].ba; int i0 = gd[j].i;
		for (int i = 0; i < N; i++) {
			ph += turn * gd[j].sum * gd[j].inv;
			if (ph >= 1) { ph -= 1; if (ph > 1) ph = 0; float y = 0.985f * gd[j].y[i0] + w * rb(); gd[j].y[i0] = y > 1 ? 2 - y : y < -1 ? -2 - y : y; y = gd[j].d[i0] + 0.4f * wd * rb(); y = y < 0.35f ? 0.35f : y > 2 ? 2 : y; gd[j].sum += y - gd[j].d[i0]; gd[j].d[i0] = y; i0 = i0 + 1 >= n ? 0 : i0 + 1; gd[j].inv = 1 / gd[j].d[i0]; }
			const float y0 = gd[j].y[i0], y1 = gd[j].y[i0 + 1 >= n ? 0 : i0 + 1], u = ph < st ? 0 : (ph - st) / (1.0001f - st); e += de; lo += k * (e * (y0 + (y1 - y0) * u) - lo); ba += k * (lo - ba); VL[i] += ba * gl; VR[i] += ba * gr;
		}
		gd[j].ph = ph; gd[j].lo = lo; gd[j].ba = ba; gd[j].i = i0;
	}
}
/* rungler (Hordijk): two triangles and a shift register, each deciding for the next, through a filter the register moves */
static struct { env en; float pa, pb, f, dac, dc2, lo, ba, c; u32 reg; float pl, pr; } rg[2];
static void rg_on(float m, float v) { const int j = vn++ & 1; rg[j].f = mtof(m) * (1.0f / SR); if (!rg[j].reg) rg[j].reg = 0x5Au + 77u * j; rg[j].pl = j ? 0.5f : 0.8f; rg[j].pr = j ? 0.8f : 0.5f; en_on(&rg[j].en, v * 0.7f); }
static void rg_run(const float *p)
{
	static const float RT_[7] = {0.25f, 0.5f, 0.71f, 1.37f, 2.61f, 3.5f, 0.0625f}; const float ch = p[0] * p[0] * 1.5f, ratio = RT_[VV] * ex2(2.4f * p[1] - 1.2f), q = 1.15f - 0.95f * p[3], cut = ex2(1 + 4.2f * p[2]);
	for (int j = 0; j < 2; j++) {
		if (RESTS(rg[j])) continue; RAMP(rg[j], 1)
		float pa = rg[j].pa, pb = rg[j].pb, lo = rg[j].lo, ba = rg[j].ba, c = rg[j].c; const float f = rg[j].f, gl = rg[j].pl, gr = rg[j].pr;
		float ia = f * ex2(ch * (rg[j].dac - 0.5f)), ib = f * ratio * ex2(-ch * 1.4f * (rg[j].dac - 0.5f));
		for (int i = 0; i < N; i++) {
			pa += ia; pb += ib; if (pb >= 1) pb -= 1;
			if (pa >= 1) { pa -= 1; rg[j].reg = (rg[j].reg << 1 | (((pb > 0.5f) ^ (rg[j].reg >> 7)) & 1)) & 0xFFu; rg[j].dac = (rg[j].reg & 7u) * (1.0f / 7); const float x = cl(f * SR * cut * ex2(1.8f * rg[j].dac - 0.9f), 60, 3700); rg[j].dc2 = 6.2832f * x / SR; ia = f * ex2(ch * (rg[j].dac - 0.5f)); ib = f * ratio * ex2(-ch * 1.4f * (rg[j].dac - 0.5f)); }
			c += (rg[j].dc2 - c) * 0.03f; const float ta = 1 - 4 * ab(pa - 0.5f), tb = 1 - 4 * ab(pb - 0.5f); e += de; lo += c * ba; ba += c * ((ta * 0.55f + ta * tb) * e - lo - q * ba); const float y = 0.8f * lo + 0.35f * ba; VL[i] += y * gl; VR[i] += y * gr;
		}
		rg[j].pa = pa; rg[j].pb = pb; rg[j].lo = lo; rg[j].ba = ba; rg[j].c = c;
	}
}
/* glow: a sine with a little of the octave and the twelfth, darker as it climbs, and breath if asked */
static struct { env en; u32 ph; float m, s1, s2, pl, pr; } gw[4];
static void gw_on(float m, float v) { const int j = vn++ & 3; gw[j].m = m; gw[j].pl = 0.45f + 0.15f * j; gw[j].pr = 0.9f - 0.15f * j; en_on(&gw[j].en, v * 0.62f); }
static void gw_run(const float *p)
{
	for (int j = 0; j < 4; j++) {
		if (RESTS(gw[j])) continue; const float m = gw[j].m, own = ex2((60 - m) * 0.02f); RAMP(gw[j], own)
		const float f0 = mtof(m) * (1 + 0.0025f * vib_ * (1 + 2 * p[3])), mm = (0.5f + p[0]) * 0.9f, b = p[2] * 0.6f, cut = 800 * ex2(1.8f * p[0]);
		const float k2 = m >= 48 ? cl((cut - 2 * f0) * 0.005f, 0, 1) : 1, k3 = m >= 48 ? cl((cut - 3 * f0) * 0.005f, 0, 1) : 1, w2 = k2 * (1 - b) * mm * 0.3f, w3 = k3 * mm * 0.06f, up = p[1] * p[1] * 0.5f, g = ex2(-cl(m - 52, 0, 36) * 0.083f), bg = b * 0.55f, nf = cl(6.2832f * f0 / SR, 0.01f, 1.2f), gl = gw[j].pl, gr = gw[j].pr; const u32 ic = inc_hz(f0);
		u32 pc = gw[j].ph; float s1 = gw[j].s1, s2 = gw[j].s2;
		for (int i = 0; i < N; i++) { float x = sin_u(pc) + w2 * sin_u(2u * pc) - w3 * sin_u(3u * pc) + up * sin_u(4u * pc); if (bg > 0.005f) { s1 += nf * s2; s2 += nf * (rb() - s1 - 0.09f * s2); x += s2 * bg; } pc += ic; e += de; const float y = x * e * g; VL[i] += y * gl; VR[i] += y * gr; }
		gw[j].ph = pc; gw[j].s1 = s1; gw[j].s2 = s2;
	}
}
/* upright: a plucked bass, its octave always there, the twelfth mostly the pluck, a thump of the finger; and if asked the same note
 * an octave up at the front of it */
static struct { env en; u32 ph; float m, at, t, men, th, y; } ub[3];
static void ub_on(float m, float v) { const int j = vn++ % 3; ub[j].m = m; ub[j].at = m - 2 * VP[2] * VP[2]; ub[j].t = 0; ub[j].men = 1; ub[j].th = 0.10f + 0.5f * VP[1]; en_on(&ub[j].en, v * 0.85f); for (int i = 0; i < 3; i++) if (i != j && ub[i].en.st && ub[i].en.st < 3) { ub[i].en.st = 3; } }
static void ub_run(const float *p)
{
	const float k = 1 - ex2(-1.4427f * 6.2832f * 500 / SR), tone = p[0];
	for (int j = 0; j < 3; j++) {
		if (RESTS(ub[j])) continue; RAMP(ub[j], 1)
		ub[j].t += DT; ub[j].at += (ub[j].m - ub[j].at) * 0.045f; ub[j].men *= 1 - DT / (0.036f + 0.043f * tone); const float up = p[3] * ub[j].men * 0.9f; const u32 ic = inc_hz(mtof(ub[j].at + 0.12f * ex2(-ub[j].t * 18))); const float h2 = 0.42f + 0.25f * tone + up, h3 = (0.08f + 0.35f * tone) * (0.3f + 0.7f * ub[j].men), h4 = up * 0.45f; u32 pc = ub[j].ph; float th = ub[j].th, y = ub[j].y;
		for (int i = 0; i < N; i++) { y += k * (rb() * th - y); th *= 0.996f; e += de; const float x = (sin_u(pc) + h2 * sin_u(2u * pc) + h3 * sin_u(3u * pc) + h4 * sin_u(4u * pc) + 1.5f * y) * e * 0.62f; pc += ic; VL[i] += x * 0.72f; VR[i] += x * 0.68f; }
		ub[j].ph = pc; ub[j].th = th; ub[j].y = y;
	}
}
/* flute: a sine that feeds a little of itself back, with breath; it wanders nearer and further from the microphone */
static struct { env en; u32 ph; float m, fb, t, s1, s2, pan; } fl_[2]; static float flw, flp[2];
static void fl_on(float m, float v) { const int j = vn++ & 1; fl_[j].m = m; fl_[j].t = 0; en_on(&fl_[j].en, v * 0.62f); if (fl_[j ^ 1].en.st && fl_[j ^ 1].en.st < 3) fl_[j ^ 1].en.st = 3; }
static void fl_run(const float *p)
{
	flw += DT * 0.045f; if (flw > 1) flw -= 1; const float far = p[3] * (0.5f + 0.5f * sin_u(tu(flw))) , near = 1 - 0.75f * far, lk = 1 - 0.9f * far, pan = 0.25f * sin_u(tu(flw * 0.5f)); float bl[N] = {0};
	for (int j = 0; j < 2; j++) {
		if (RESTS(fl_[j])) continue; RAMP(fl_[j], 1)
		fl_[j].t += DT; const float hz = mtof(fl_[j].m) * (1 + 0.009f * p[2] * vib_ * cl((fl_[j].t - 0.35f) * 1.8f, 0, 1)), fbk = (0.1f + 1.1f * p[1]) * 0.16f * cl((9000 / hz - 1) * 0.25f, 0, 1), nf = cl(6.2832f * hz / SR, 0.01f, 1.2f), br = p[0] * 0.5f * (0.35f + ex2(-fl_[j].t * 22)); const u32 ic = inc_hz(hz); u32 pc = fl_[j].ph; float fb = fl_[j].fb, s1 = fl_[j].s1, s2 = fl_[j].s2;
		for (int i = 0; i < N; i++) { const float o = sin_u(pc + (u32)(int32_t)(fb * fbk * 4294967296.0f * 0.5f)); fb = 0.5f * (fb + o); s1 += nf * s2; s2 += nf * (rb() - s1 - 0.16f * s2); pc += ic; e += de; bl[i] += (o + s2 * br) * e; }
		fl_[j].ph = pc; fl_[j].fb = fb; fl_[j].s1 = s1; fl_[j].s2 = s2;
	}
	for (int i = 0; i < N; i++) { flp[0] += (bl[i] - flp[0]) * lk; VL[i] += flp[0] * near * (0.7f - pan); VR[i] += flp[0] * near * (0.7f + pan); }
}
/* electric piano: a tine and a bar, one sine bending another; the tremolo goes from side to side */
static struct { env en; u32 a, b; float m, t; } ep[4]; static float ept;
static void ep_on(float m, float v) { const int j = vn++ & 3; ep[j].m = m; ep[j].t = 0; if (RESTS(ep[j])) ep[j].a = ep[j].b = 0; en_on(&ep[j].en, v * 0.55f); }
static void ep_run(const float *p)
{
	ept += DT * (1.2f + 5 * p[3]); if (ept > 1) ept -= 1; const float tr_ = p[3] * 0.45f * sin_u(tu(ept)); const float am_ = 1 - p[3] * 0.18f * (1 + sin_u(tu(ept) + 0x40000000u)), gl = (0.7f - tr_) * am_, gr = (0.7f + tr_) * am_;
	for (int j = 0; j < 4; j++) {
		if (RESTS(ep[j])) continue; const float m = ep[j].m; RAMP(ep[j], ex2((60 - m) * 0.025f))
		ep[j].t += DT; const float hz = mtof(m), vel = ep[j].en.g * 1.8f, bk = (0.12f + 1.5f * p[1] * vel) * ex2(-ep[j].t * 2.2f) * cl(2 - hz * 0.0015f, 0.2f, 1) * 6.8e8f, bell = p[0] * 0.22f * vel * ex2(-ep[j].t * 9) * cl((3800 - 7 * hz) * 0.001f, 0, 1), wm = p[2] * 0.35f; const u32 ic = inc_hz(hz), ib = inc_hz(hz * 7); u32 a = ep[j].a, b = ep[j].b;
		float *const vl = VL, *const vr = VR;
		if (bell > 3e-5f) for (int i = 0; i < N; i++) { e += de; const float s = sin_u(a), y = (sin_u(a + (u32)(int32_t)(s * bk)) + bell * sin_u(b) + wm * sin_u(2u * a)) * e; a += ic; b += ib; vl[i] += y * gl; vr[i] += y * gr; }
		else { for (int i = 0; i < N; i++) { e += de; const float s = sin_u(a), y = (sin_u(a + (u32)(int32_t)(s * bk)) + wm * sin_u(2u * a)) * e; a += ic; vl[i] += y * gl; vr[i] += y * gr; } b += ib * N; }
		ep[j].a = a; ep[j].b = b;
	}
}

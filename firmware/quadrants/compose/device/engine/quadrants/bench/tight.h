/* SPDX-License-Identifier: MIT
 * Tight ones: fifteen parts that live in a few words of memory. Nearly all of them are one trick with shifts, XOR and AND, or a
 * random walk between two walls. (LAB_TIGHT; nothing changes without it.) */
#if defined(__ARM_ARCH_7EM__)
#define __SSAT_(v) ({ int r_; __asm__("ssat %0, #16, %1" : "=r"(r_) : "r"(v)); r_; })
#else
static inline int __SSAT_(int v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }
#endif
static inline u32 rotl_(u32 x, int k) { return x << (k & 31) | x >> (-k & 31); }
static inline int ctz_(u32 x) { return x ? __builtin_ctz(x) : 32; }
static inline float mirror_(float x, float lim) { if (x > lim) x = 2 * lim - x; else if (x < -lim) x = -2 * lim - x; return cl(x, -lim, lim); }
#ifdef LAB_NOTAP
#define TELL(k, w)
#else
/* for the page's picture: rows of 32 bits, as the parts make them, and one bent line */
static u32 told_[64]; static unsigned char tolds_[64]; static int toldn_; static float line_[40]; static int linen_;
const unsigned char *lab_tolds(void) { return tolds_; } const u32 *lab_told(void) { return told_; } int lab_toldn(void) { return toldn_; } const float *lab_line(void) { return line_; } int lab_linen(void) { return linen_; }
static void tell_(int k, u32 w) { tolds_[toldn_ & 63] = k; told_[toldn_++ & 63] = w; }
#define TELL(k, w) tell_(k, w)
static u32 wide_(u32 x, int n) { u32 o = 0; for (int i = 0; i < n; i++) if (x >> i & 1) o |= ((1u << (32 / n)) - 1 - (n < 32)) << (i * 32 / n); return o; }
static unsigned char tick_[15];
#endif
#include "arp.h"

/* ---------------------------------------------------------------- weather */
/* drops on the chord: 32 chances in one random word, and every AND with another word leaves half as many. What is left falls on four
 * strings of the chord, each of them two numbers going round in a circle (HAKMEM 149) */
static struct { float x[5], y[5], c[5], g[5], z, o[2], m; signed char j; } wr;
static void wr_run(const float *p)
{
	const int deep = 11 - (int)(p[0] * 5.99f); u32 w = rnd(); w ^= w << 13; for (int k = 0; k < deep - 1; k++) { const u32 q = rnd(); w &= q ^ rotl_(q, 7); } w &= 0xffffff;
	const int arp = AR_AIR, own = qq[Q_RATE] == 0, now = arp && !own && ar_tick(); if (now) w |= 1u << 23;
	if (w) TELL(0, w | w << 24);
	static const signed char WH[7][5] = {{0, 1, 2, 3, 4}, {0, 0, 1, 2, 2}, {1, 2, 3, 4, 5}, {0, 2, 1, 3, 2}, {0, 1, 1, 4, 5}, {2, 1, 0, 1, 2}, {0, 3, 1, 4, 5}};
	const float r = ex2(-9.966f / (12000 * 0.10f * ex2(p[1] * 5.2f))), spl = p[3]; float tick[NH]; for (int i = 0; i < NH; i++) tick[i] = 0;
	while (w) { const int i = ctz_(w); w &= w - 1; const u32 q = rnd(); int j = (q >> 9) % 5; float v = 0.25f + 0.75f * (float)(q >> 24) * (1 / 255.0f), m = chord(WH[var[AIR]][j]) + 12 * (int)(p[2] * 1.99f);
		if (arp) { int fst = 0; if (own || (now && i == 23)) { m = ar_air(&fst); if (m < 0) continue; wr.m = m; wr.j = wr.j > 3 ? 0 : wr.j + 1; v = fst ? 1.6f : 1.2f; } else { m = wr.m + ((q >> 13 & 3) == 0) * 12; v *= 0.35f; } j = wr.j; m += 12 * (int)(p[2] * 1.99f) - 12; } m += 12 + OCT_; if (WIDE_) v *= tilt_(m) * tilt_(m); const float f = mtof(m); wr.c[j] = 2 * sin_u((u32)(f * (4294967296.0f / 24000))); wr.g[j] = r; wr.y[j] += v * (1 - 0.7f * spl); tick[i] += v; }
	float bl[NH], br[NH]; float z = wr.z; for (int i = 0; i < NH; i++) { z += (tick[i] * spl * 3 - z) * 0.32f; bl[i] = br[i] = z; } wr.z = z;
	for (int j = 0; j < 5; j++) { float x = wr.x[j], y = wr.y[j]; if (ab(x) + ab(y) < 1e-4f) { wr.x[j] = wr.y[j] = 0; continue; } const float c = wr.c[j], g = wr.g[j], l = 0.25f + 0.15f * j, q = 1 - l; for (int i = 0; i < NH; i++) { x += c * y; y = (y - c * x) * g; x *= g; bl[i] += x * l; br[i] += x * q; } wr.x[j] = x; wr.y[j] = y; }
	for (int i = 0; i < NH; i++) { AL[2 * i] += (wr.o[0] + bl[i]) * 0.5f; AL[2 * i + 1] += wr.o[0] = bl[i]; AR[2 * i] += (wr.o[1] + br[i]) * 0.5f; AR[2 * i + 1] += wr.o[1] = br[i]; }
}
/* a surf that finds the note: Xenakis' walk (GENDYN), one bend after another, but the time between two bends is a twelfth of a note
 * of the chord. While every bend is new it is dark noise. When it starts to remember the last round, it is that note */
#define GTN 12
static struct { signed char a[3][GTN]; float y[3], inc[3], left[3], T[3], th[3], g[3], m[3], e[3]; signed char k[3], n, up[3]; } gt;
static void gt_run(const float *p)
{
	static const signed char WHO[7][3] = {{0, 2, 1}, {0, 1, 4}, {0, 1, 2}, {0, 2, 4}, {0, 0, 2}, {1, 2, 4}, {0, 4, 5}};
	const float wt = 0.02f + 0.98f * p[1]; const int arp = AR_AIR, own = qq[Q_RATE] == 0; if (arp && !own && ar_tick()) { int fst; const float m = ar_air(&fst); if (m >= 0) { gt.n = gt.n > 1 ? 0 : gt.n + 1; gt.m[gt.n] = m; gt.e[gt.n] = 1; } }
	for (int j = 0; j < 3; j++) {
		gt.th[j] += DT * (0.05f + 0.013f * j); if (gt.th[j] >= 1) gt.th[j] -= 1; const float s = 0.5f + 0.5f * sin_u(tu(gt.th[j]) + 0x55555555u * j), loose = cl(1.65f - 1.1f * p[0] - s * s * (0.2f + 1.7f * p[0]), 0, 1), walk = (0.10f + 1.3f * loose) * wt * (arp ? 0.6f : 1);
		if (arp && own) { const int up = s < 0.25f; if ((up && !gt.up[j]) || gt.m[j] == 0) { int fst; const float q = ar_air(&fst); if (q >= 0) gt.m[j] = q; } gt.up[j] = up; } gt.e[j] *= 0.9985f - 0.004f * (stepms < 200);
		const float m = (arp && gt.m[j] > 0 ? gt.m[j] - 12 : chord(WHO[var[AIR]][j]) - 12 + 12 * (j > 0)) + 12 * (int)(p[2] * 2.49f) + OCT_; const float T = SR / (GTN * mtof(m)), gg = (1 - p[3] * (1 - (0.5f + 0.5f * sin_u(tu(gt.th[j]) + 0x40000000u + 0x55555555u * j)))) * (0.42f + 0.25f * loose) * (arp && !own ? 0.35f + 1.2f * gt.e[j] : 1), dg = (gg - gt.g[j]) / N, l = j == 1 ? 0.25f : j ? 0.85f : 0.6f, r = j == 1 ? 0.85f : j ? 0.25f : 0.6f;
		int i = 0; float y = gt.y[j], g = gt.g[j]; gt.g[j] = gg;
		while (i < N) {
			if (gt.left[j] < 1) { int k = gt.k[j]; y = gt.a[j][k] * (1 / 127.0f); if (++k >= GTN) k = 0; gt.k[j] = k; if (rf() < loose * loose + 0.004f * wt) gt.a[j][k] = (signed char)(mirror_(gt.a[j][k] * (1 / 127.0f) + rb() * walk, 1) * 127); gt.left[j] += T; gt.inc[j] = (gt.a[j][k] * (1 / 127.0f) - y) / gt.left[j]; }
			int n = (int)gt.left[j]; if (n > N - i) n = N - i; gt.left[j] -= n; const float inc = gt.inc[j]; for (const int e = i + n; i < e; i++) { y += inc; g += dg; const float o = y * g; AL[i] += o * l; AR[i] += o * r; }
		}
		gt.y[j] = y;
	}
#ifndef LAB_NOTAP
	linen_ = 36; for (int j = 0; j < 3; j++) for (int k = 0; k < 12; k++) line_[j * 12 + k] = gt.a[j][k] * (1 / 127.0f);
#endif
}
/* eight bits, eight strings: a shift register, and each of its bits is a note of the chord. Where a one arrives, that note is touched */
static struct { float x[8], y[8], c[8], a[8], t[8], o[2]; unsigned char r, j; } rh;
static void rh_touch(int i, float m, float v) { m += OCT_; if (WIDE_) v *= tilt_(m); if (rh.a[i] < 0.02f || AR_AIR) { rh.c[i] = 2 * sin_u((u32)(mtof(m) * (4294967296.0f / 24000))); if (rh.a[i] < 0.02f) { rh.x[i] = 0; rh.y[i] = 1; } } rh.t[i] = v; }
static void rh_run(const float *p)
{
	static const unsigned char EV_[6] = {16, 8, 4, 3, 2, 1}, SEED[7] = {0x05, 0x11, 0x29, 0x01, 0x47, 0x93, 0x21}; const int ev = EV_[(int)(p[0] * 5.99f)];
	if (newstep && hush <= 0 && stepn % ev == 0) {
		if (!rh.r) rh.r = SEED[var[AIR]]; const int out = rh.r >> 7 & 1, tap = rh.r >> 4 & 1, was = rh.r; rh.r = (unsigned char)(rh.r << 1 | (rf() < p[3] ? out ^ tap ^ (rnd() >> 12 & 1) : out)); const u32 come = rh.r & ~was; TELL(2, wide_(rh.r, 8)); int n = 0;
		if (!AR_AIR || qq[Q_RATE] == 0) for (int i = 0; i < 8; i++) if (come >> i & 1) { if (n++ > 2) break; float m = chord(i & 3) + 12 * (i >> 2); int fst, k = i; if (AR_AIR) { m = ar_air(&fst); if (m < 0) continue; k = rh.j = (rh.j + 1) & 7; } rh_touch(k, m + 12 * (int)(p[2] * 1.99f), (0.75f - 0.06f * k) * (0.6f + 0.4f * rf())); }
	}
	if (AR_AIR && qq[Q_RATE] != 0 && ar_tick()) { int fst; const int was = ar.i; const float m = ar_air(&fst); if (m >= 0 && (fst || (rh.r >> (was & 7) & 1))) rh_touch(rh.j = (rh.j + 1) & 7, m + 12 * (int)(p[2] * 1.99f), fst ? 0.9f : 0.7f); }
	const float dn = ex2(-9.966f * DT / (0.35f * ex2(p[1] * 4.6f))); float bl[NH] = {0}, br[NH] = {0};
	for (int i = 0; i < 8; i++) {
		const float a0 = rh.a[i]; float a1; if (rh.t[i] > 0) { a1 = a0 + (rh.t[i] - a0) * 0.22f; if (a1 > rh.t[i] * 0.93f) rh.t[i] = 0; } else a1 = a0 * dn; if (a1 < 5e-4f) { rh.a[i] = 0; continue; } rh.a[i] = a1;
		float x = rh.x[i], y = rh.y[i], a = a0; const float c = rh.c[i], da = (a1 - a0) / NH, l = i & 1 ? 0.75f : 0.35f, r = 1.1f - l; for (int k = 0; k < NH; k++) { x += c * y; y -= c * x; a += da; const float o = x * a; bl[k] += o * l; br[k] += o * r; } rh.x[i] = x; rh.y[i] = y;
	}
	for (int i = 0; i < NH; i++) { AL[2 * i] += (rh.o[0] + bl[i]) * 0.5f; AL[2 * i + 1] += rh.o[0] = bl[i]; AR[2 * i] += (rh.o[1] + br[i]) * 0.5f; AR[2 * i + 1] += rh.o[1] = br[i]; }
}

/* ---------------------------------------------------------------- voices */
/* Left and right are added up in one 32-bit word, left above and right below, so one addition does both. Taking the lower half off
 * first gives the upper half back exactly */
#define TWO(l, r) ((l) * 65536 + (r))
static void two_out(const int *x, float *z, float k)       /* (dark enough for half the rate; the halves in between are drawn straight) */
{
	k = k * (2 - k); float a = z[0], b = z[1], c = z[2], d = z[3]; for (int i = 0; i < N; i += 2) { const int s = x[i] + x[i + 1], r = (int16_t)s, l = (s - r) >> 16; const float b0 = b, d0 = d; a += ((float)l * (0.5f / 7000) - a) * k; b += (a - b) * k; c += ((float)r * (0.5f / 7000) - c) * k; d += (c - d) * k; VL[i] += (b0 + b) * 0.5f; VL[i + 1] += b; VR[i] += (d0 + d) * 0.5f; VR[i + 1] += d; } z[0] = a; z[1] = b; z[2] = c; z[3] = d;
}
static inline void two_set(int *t, float e) { int v = (int)(e * 7000); if (v > 4000) v = 4000; t[0] = TWO(-v, -v); t[1] = TWO(v, -v); t[2] = TWO(-v, v); t[3] = TWO(v, v); }
/* one-bit strings: Karplus and Strong's string with one bit a sample. Their average of two neighbours becomes a coin: this one or the
 * one beside it. So 16 samples of string are two reads, an AND, an AND and an OR */
#define OBW 16
static struct { env en; u32 w[OBW]; float T; float m; int pos; } ob[4]; static float obz[4];
static inline u32 ob16(const u32 *w, int at) { const int i = at >> 5 & (OBW - 1), s = at & 31; u32 v = w[i] >> s; if (s > 16) v |= w[(i + 1) & (OBW - 1)] << (32 - s); return v & 0xffff; }
static void ob_on(float m, float v)
{
	int j = vn++ & 3; float hz = mtof(m); int rep = 0; while (hz > 1050) { hz *= 0.5f; rep++; } while (hz < 50) hz *= 2; ob[j].T = SR / hz; ob[j].m = m;
	const int soft_ = (int)(VP[0] * 3.99f); for (int i = 0; i < OBW; i++) { u32 q = rnd(); q ^= q >> 11; switch (soft_) { case 0: break; case 1: q = (q & 0x11111111u) * 15; break; case 2: q = (q & 0x01010101u) * 255; break; default: q = (q & 0x00010001u) * 0xffff; } ob[j].w[i] = q; }
	if (rep && WIDE_) { if (rep > 2) rep = 2; const float per = ob[j].T / (1 << rep); u32 q = rnd() >> 7; const int half = (int)(per * 0.5f); if (soft_ > 1 || !(q & ((1u << half) - 1))) q = (1u << half) - 1; q &= (1u << (int)per) - 1; for (int k = 1; k < 52; k++) { const float x = k / per; const int b = (int)((x - (int)x) * per), i = (32 * OBW - k) >> 5, s = (32 * OBW - k) & 31; ob[j].w[i] = (ob[j].w[i] & ~(1u << s)) | (q >> b & 1) << s; } }      /* above that, the same loop holds its wave two or four times */
	ob[j].pos = 0; en_on(&ob[j].en, v * 0.5f);
}
static void ob_run(const float *p)
{
	static const unsigned char TAP[7] = {128, 85, 64, 110, 51, 100, 75}; int mx[N] = {0}, any = 0; const int bow = p[2] < 0.03f ? 0 : 13 - (int)(p[2] * 7.99f);
	for (int j = 0; j < 4; j++) {
		if (RESTS(ob[j])) continue; any = 1; RAMP(ob[j], 1) const float T = ob[j].T; const int tap = (int)(T * TAP[VV] * p[3] * (1 / 256.0f)); u32 *w = ob[j].w; int pos = ob[j].pos;
		for (int q = 0; q < 3; q++) {
			const u32 c = rnd(); const int avg = (float)(c >> 24) < p[1] * 262; float at = avg ? T - 0.5f : T; int P_ = (int)at; if (at - P_ > (float)(c & 255) * (1 / 256.0f)) P_++;
			const u32 a = ob16(w, pos - P_); u32 y = a; if (avg) { const u32 b = ob16(w, pos - P_ - 1), r = rnd(); y = (a & r) | (b & ~r); }
			if (bow) { u32 f = rnd(); f ^= f << 9; for (int k = 0; k < bow; k++) { const u32 z = rnd(); f &= z ^ rotl_(z, 5); if (!f) break; } y ^= f & 0xffff; } y &= 0xffff;
			const int i = pos >> 5 & (OBW - 1), s = pos & 31; w[i] = s ? (w[i] & 0xffff) | y << 16 : (w[i] & 0xffff0000u) | y;
			const u32 z = tap ? ob16(w, pos - tap) : y; int *m = mx + q * 16, t[4]; e += 16 * de; two_set(t, e);
			for (int k = 0; k < 16; k++) m[k] += t[(y >> k & 1) | (z >> k & 1) << 1]; pos += 16;
		}
		ob[j].pos = pos & (32 * OBW - 1);
#ifndef LAB_NOTAP
		if (j == ((vn - 1) & 3) && ++tick_[3] >= 5) { tick_[3] = 0; u32 o = 0; for (int i = 0; i < 32; i++) o |= (ob16(w, pos - (int)T + (int)(i * T / 32)) & 1) << i; TELL(3, o); }
#endif
	}
	if (!any && ab(obz[0]) + ab(obz[1]) + ab(obz[2]) + ab(obz[3]) < 1e-5f) return;
	two_out(mx, obz, 0.06f + 0.24f * (1 - p[1]));
}
/* the register is the wave: 32 bits, read round and round at the pitch of the note. On the beat they move up by one, and the bit that
 * falls out comes back in, or its opposite */
static struct { env en; u32 ph, w; float hz; signed char rep; } rw[4];
static u32 rw_word(u32 w, int rep) { if (!rep) return w; w = rep == 1 ? (w & 0xffff) * 0x10001u : (w & 255) * 0x01010101u; return w && ~w ? w : rep == 1 ? 0x00ff00ffu : 0x0f0f0f0fu; }      /* an octave up is the same word with half of it written twice */ static float rwz[4]; static float rwt;
static void rw_on(float m, float v)
{
	static const u32 SEED[7] = {0x0000ffffu, 0x00ff0fffu, 0x003fffc0u, 0x0f0fffffu, 0x000fff3fu, 0x01ff01ffu, 0x0007ffe7u}; const int j = vn++ & 3; float hz = mtof(m); int rep = 0; while (hz > 700) { hz *= 0.5f; rep++; } rw[j].rep = WIDE_ ? rep > 2 ? 2 : rep : 0; if (RESTS(rw[j])) rw[j].ph = 0; rw[j].hz = hz; rw[j].w = SEED[VV]; en_on(&rw[j].en, v * 0.5f);
}
static void rw_run(const float *p)
{
	static const unsigned char EV_[5] = {8, 4, 2, 1, 1}; const int ev = EV_[(int)(p[1] * 4.99f)], more = p[1] > 0.8f ? 3 : 1; int mx[N] = {0}, any = 0; rwt += DT * 0.07f; if (rwt >= 1) rwt -= 1;
	const u32 off = (u32)(p[3] * (1.0f + 0.5f * sin_u(tu(rwt))) * 0.33f * 4294967296.0f);
	for (int j = 0; j < 4; j++) {
		if (RESTS(rw[j])) continue; any = 1; if (newstep && stepn % ev == 0) { for (int q = 0; q < more; q++) { const u32 o = rw[j].w >> 31; rw[j].w = rw[j].w << 1 | (rf() < p[0] ? o ^ 1 : o); } if (rw[j].w == 0 || rw[j].w == ~0u) rw[j].w = 0xffff; if (j == ((vn - 1) & 3)) TELL(4, rw[j].w); }
		RAMP(rw[j], 1) u32 a = rw[j].ph; const u32 w = rw_word(rw[j].w, rw[j].rep), inc = inc_hz(rw[j].hz); int t[4];
		for (int q = 0; q < 3; q++) { int *m = mx + q * 16; e += 16 * de; two_set(t, e); for (int i = 0; i < 16; i++) { a += inc; __asm__("" : "+r"(a)); m[i] += t[(w >> (a >> 27) & 1) | (w >> ((a + off) >> 27) & 1) << 1]; } } rw[j].ph = a;
	}
	if (!any && ab(rwz[0]) + ab(rwz[1]) + ab(rwz[2]) + ab(rwz[3]) < 1e-5f) return;
	two_out(mx, rwz, 0.045f * ex2(p[2] * 3.2f));
}

/* ---------------------------------------------------------------- notes */
/* the walk as a tune: eight notes that add up to two bars. Each time round, a note may take one step in the scale, and may give a
 * sixteenth to its neighbour. Both walk between two walls, so it wanders and never gets away */
static struct { signed char d[8], g[8], k, left, lap; } gn;
static void gn_on(void) { static const signed char D[7][8] = {{4, 2, 0, 2, 4, 6, 4, 1}, {0, 4, 7, 6, 4, 2, 4, 2}, {7, 6, 4, 4, 2, 0, 2, 4}, {2, 4, 6, 8, 6, 4, 2, 0}, {0, 0, 4, 4, 2, 6, 4, 2}, {6, 4, 2, 6, 4, 2, 4, 0}, {4, 7, 4, 2, 4, 6, 2, 0}}; static const signed char G_[7][8] = {{4, 4, 6, 2, 4, 4, 2, 6}, {6, 2, 4, 4, 6, 2, 2, 6}, {2, 2, 4, 8, 2, 2, 4, 8}, {3, 3, 2, 8, 3, 3, 2, 8}, {4, 2, 2, 8, 4, 2, 2, 8}, {6, 6, 4, 2, 6, 2, 2, 4}, {2, 6, 2, 6, 4, 4, 2, 6}}; for (int i = 0; i < 8; i++) { gn.d[i] = D[var[NOTE]][i]; gn.g[i] = G_[var[NOTE]][i]; } gn.k = 7; gn.left = 0; gn.lap = -1; }
static void gn_run(const float *p)
{
	if (!newstep || hush > 0) return; TELL(8, gn.left > 0 ? 7u << (2 + 2 * gn.d[(int)gn.k]) : 0); if (gn.left-- > 0) return; const int k = gn.k = (gn.k + 1) & 7, top = 4 + (int)(p[2] * 7.9f); if (!k) gn.lap++;
	if (gn.lap > 0) {
		if (rf() < p[0]) { int d = gn.d[k] + (rnd() & 1024 ? 1 : -1); if (d < 0) d = 1; if (d > top) d = top - 1; gn.d[k] = d; }
		if (rf() < p[1]) { const int o = (k + 1) & 7, up = rnd() >> 11 & 1, a = up ? k : o, b = up ? o : k; if (o && gn.g[a] < 9 && gn.g[b] > 1) { gn.g[a]++; gn.g[b]--; } }
	}
	gn.left = gn.g[k] - 1; if (k && hf(k, gn.lap >> 1, var[NOTE] + 7) < p[3] * 0.8f) return; const int longish = gn.g[k] >= 6; const float m = deg2m(gn.d[k] + cdeg) + 12; sing(0, k == 0 ? 0.72f : longish ? 0.62f : 0.46f, longish ? near_(m) : m, gn.g[k] * 0.92f); if (k == 0 && (gn.lap & 1) == 0) sing(1, 0.6f, bass_(chord(0)), 14);
}
/* one at a time: Gray's code. From one number to the next a single bit turns over, so of five voices exactly one moves, and the lower
 * ones move half as often as the one above. Nothing is kept: it is all in the number of the step */
static void gc_run(const float *p)
{
	static const unsigned char EV_[6] = {8, 6, 4, 3, 2, 1}; if (!newstep || hush > 0) return; const int ev = EV_[(int)(p[0] * 5.99f)]; if (stepn % ev) return; const u32 n = (u32)(stepn / ev) + 1 + 32 * var[NOTE] + (var[NOTE] & 3) * 4, g = n ^ n >> 1; const int b = ctz_(n) > 4 ? 4 : ctz_(n), up = g >> b & 1; TELL(9, wide_(g & 255, 8));
	if (b < 2 && hf(n, 5, 1) < p[1] * (b ? 0.75f : 1.0f)) return; const int o = 4 - b, r = (int)(p[3] * 2.99f); const float m = chord(o == 4 ? 4 : o) + (up ? 0 : 0), v = 0.40f + 0.09f * b; float q = up ? chord((o + 1) % 5) + (o == 4 ? 12 : 0) : m; q += b < 2 ? 12 : b < 4 ? 0 : -12; q += 12 * (r - 1) * (b < 4);
	sing(b >= 3 && p[2] > 0.5f, v, q, ev * (float)(1 << b) * (0.6f + 1.2f * p[2]));
}
/* two registers that run each other, as in Rob Hordijk's Benjolin: the first one's new bit is what moves the second, and the second says
 * how long the first one waits. The tones are the bits of the first, but taken from the chord */
static struct { unsigned char a, b; signed char wait; } bj;
static void bj_on(void) { static const unsigned char A[7] = {0x2d, 0x47, 0x91, 0x35, 0x6b, 0x13, 0xb5}, B[7] = {0x13, 0x65, 0x2c, 0x59, 0x8d, 0x31, 0x47}; bj.a = A[var[NOTE]]; bj.b = B[var[NOTE]]; bj.wait = 0; }
static void bj_run(const float *p)
{
	static const unsigned char W[8] = {2, 1, 3, 2, 4, 1, 6, 8}; if (!newstep) return; if (bj.wait > 0) { bj.wait--; return; } if (hush > 0) return;
	const int o = bj.a >> 7, x = o ^ (bj.b >> 2 & 1), in = rf() < p[0] ? x : o; bj.a = (unsigned char)(bj.a << 1 | in); if (!bj.a) bj.a = 0x2d; if (in) bj.b = (unsigned char)(bj.b << 1 | (bj.b >> 7 ^ (bj.a >> 5 & 1))); TELL(10, wide_(bj.a, 16) << 16 | wide_(bj.b, 16));
	int w = W[bj.b & 7]; w = 1 + (int)((w * 2 - 1) * (1.35f - p[1]) + 0.35f); if (w > 16) w = 16; bj.wait = w - 1; const int i = (bj.a & 7) * (int)(p[2] * 3.99f + 1) >> 2; const float m = chord(i) + (w > 5 ? 0 : 12); sing(0, 0.40f + 0.32f * (bj.a >> 3 & 1) , m, w * 0.95f); if (in && w > 3 && hf(bj.b, 3, 3) < p[3]) sing(1, 0.6f, bass_(chord(0)), w * 1.5f);
}
/* ---------------------------------------------------------------- beats */
/* a row of sixteen cells, one a sixteenth: each bar, a cell is on if just one of its neighbours was. On sixteen cells that always
 * burns out within eight bars (Wolfram's rule 90 on a ring of 2^n), so it brings its own form: it opens, folds up, and stops */
static struct { unsigned short r; signed char rest, n; } ca;
static void ca_run(const float *p)
{
	static const unsigned short SEED[7] = {0x0013, 0x0109, 0x0043, 0x0025, 0x0091, 0x0015, 0x0449}; if (!newstep) return; const int q = stepn & 15;
	if (!q) { if (ca.r) { const unsigned l = (unsigned short)(ca.r << 1 | ca.r >> 15), r = (unsigned short)(ca.r >> 1 | ca.r << 15); ca.r = l ^ r; if (!ca.r) ca.rest = (int)(p[2] * 2.99f); } else if (ca.rest > 0) ca.rest--; if (!ca.r && ca.rest <= 0) { const int t = (ca.n * 5) & 15; ca.r = (unsigned short)(SEED[var[RHY]] << t | SEED[var[RHY]] >> (16 - t)); if (ca.n++) hit(3, 0.7f, 0); } { u32 w = 0; for (int i = 0; i < 16; i++) if (ca.r >> i & 1) w |= 1u << 2 * i; TELL(6, w); } }
	if (!ca.r) return; if (!(ca.r >> q & 1)) { if (!q && (ca.r & 0x1111)) hit(0, 0.85f, 0); else if (q == 12 && hf(ca.r, 2, 5) < p[1] * 1.4f) hit(1, 0.55f, 5); return; } const int l = ca.r >> ((q + 2) & 15) & 1, late = q & 1; const float ms = late ? p[3] * 0.4f * stepms : 0;
	if (q == 0 || q == 10 || (q == 8 && l) || (q == 3 && p[1] > 0.6f)) later(ms, 0, q ? 0.72f : 0.95f, 0, -1); else if (q == 4 || q == 12 || (q == 7 && p[1] > 0.35f)) later(ms, 1, q == 7 ? 0.35f : 0.8f, 4, -1); else if (hf(q, ca.r, 3) < p[0]) later(ms, 2, (q & 3) == 2 ? 0.5f : 0.26f, 8 + (q & 3), -1);
}
/* the walk as a clock: a bar cut into three to eight pieces. The cuts walk, a piece takes from its neighbour, and the bar stays a bar */
static struct { unsigned char g[8]; signed char k, n; float left; } gk;
static void gk_on(void) { gk.k = -1; gk.n = 0; gk.left = 0; }
static void gk_run(const float *p)
{
	const int n = 3 + (int)(p[1] * 5.99f); if (gk.n != n) { gk.n = n; int a = 96; for (int i = 0; i < n; i++) { const int g = a / (n - i); const int h = i == n - 1 ? a : (g / 6) * 6 + (hf(i, var[RHY], 9) < 0.4f ? 6 : 0); gk.g[i] = h; a -= h; } gk.k = -1; gk.left = (16 - (stepn & 15) - stepf) * 6 * (stepn >= 0) - 0.0f; if (stepn <= 0) gk.left = 0; }
	const float per = DT / (stepms * 0.001f) * 6; if ((gk.left -= per) > 0) return;
	const int k = gk.k = gk.k + 1 >= n ? 0 : gk.k + 1; const int floor_ = 3 + (int)((1 - p[2]) * 6), o = (k + 1) % n;
	if (rf() < p[0] && o) { const int s = 1 + (int)(rnd() >> 10 & 3), up = rnd() >> 13 & 1, a = up ? k : o, b = up ? o : k; if (gk.g[b] - s >= floor_) { gk.g[a] += s; gk.g[b] -= s; } }
#ifndef LAB_NOTAP
	if (!k) { u32 w = 0; int a = 0; for (int i = 0; i < n; i++) { w |= 1u << (a / 3); a += gk.g[i]; } TELL(7, w); }
#endif
	gk.left += gk.g[k]; float ms = 0; if (p[3] > 0.02f) { int a = 0; for (int i = 0; i < k; i++) a += gk.g[i]; const int near = ((a + 3) / 6) * 6; ms = (near - a) * p[3] * stepms / 6; if (ms < 0) ms = 0; }
	const int lane = k == 0 ? 0 : k == (n + 1) / 2 ? 1 : (k * 5 + var[RHY]) % 7 == 0 ? 0 : 2; later(ms, lane, lane == 0 ? (k ? 0.7f : 0.95f) : lane == 1 ? 0.78f : 0.25f + 0.3f * hf(k, var[RHY], 2), lane * 4 + k % 4, -1);
}

/* ---------------------------------------------------------------- drums */
/* a kit in 40 bytes: the kick is two numbers going round, the rest is one random word a block, a bit a sample. A word XOR itself, moved
 * by one, is that noise with its lows gone: the hat */
static struct { float x, y, e[4], f, z[2], zh; u32 last; } tk;
static void tk_hit(int lane, float vel, int who) { lane &= 3; if (lane == 0 || lane == 3) { if (tk.e[0] < 0.02f) { tk.x = 0; tk.y = 1; } tk.e[0] = vel; tk.f = 1; if (lane == 3) tk.e[1] = vel * 0.6f; } else tk.e[lane] = vel * (lane == 2 && who % 4 == 3 ? 1.25f : 1); }
static void tk_run(const float *p)
{
	static const unsigned char KHZ[7] = {46, 52, 41, 49, 55, 44, 58}; if (tk.e[0] + tk.e[1] + tk.e[2] < 3e-4f) { tk.e[0] = tk.e[1] = tk.e[2] = 0; return; } const float len = ex2(p[1] * 3 - 1.5f);
	const float a0 = tk.e[0], a1 = a0 * ex2(-9.966f * DT / (0.34f * len)), b0 = tk.e[1], b1 = b0 * ex2(-9.966f * DT / (0.17f * len)), h0 = tk.e[2], h1 = h0 * ex2(-9.966f * DT / (0.055f * len)); tk.e[0] = a1; tk.e[1] = b1; tk.e[2] = h1;
	tk.f *= 0.86f; const float c = 6.2832f / SR * (KHZ[var[HIT]] + 150 * p[2] * tk.f); float x = tk.x, y = tk.y;
	if (a0 > 5e-4f) { float a = a0 * 1.3f; const float da = (a1 - a0) * 1.3f / N; for (int i = 0; i < N; i++) { x += c * y; y -= c * x; a += da; const float o = x * a; HL[i] += o; HR[i] += o; } }
	tk.x = x; tk.y = y; 
#ifndef LAB_NOTAP
	if (++tick_[5] > 3) { tick_[5] = 0; TELL(5, b0 + h0 > 0.02f ? tk.last & (0xffffffffu >> (31 - (int)(31 * cl(b0 + h0, 0, 1)))) : (u32)((1u << (int)(24 * cl(a0, 0, 1))) - 1)); }
#endif

	if (b0 + h0 < 1e-3f) return; const float k = 0.62f - 0.5f * p[0]; float z = tk.z[0], v = tk.z[1], q = tk.zh, b = b0 * 0.62f, h = h0 * 0.42f; const float db = (b1 - b0) * 0.62f / N, dh = (h1 - h0) * 0.42f / N; const int hold = (int)(p[3] * 3.99f);
	u32 w = 0, d = 0; for (int i = 0; i < N; i++) { if (!(i & 15)) { w = rnd(); w ^= w >> 7; if (hold == 1) w = (w & 0x5555) * 3; else if (hold == 2) w = (w & 0x1111) * 15; else if (hold == 3) w = (w & 0x0101) * 255; w &= 0xffff; const u32 r2 = rnd() >> 8 & 0xffff; d = r2 ^ (r2 << 1 | (tk.last & 1)); tk.last = w << 16 | r2 >> 15; } b += db; h += dh; z += ((w & 1 ? b : -b) - z) * k; v += (z - v) * 0.05f; q += ((d & 1 ? h : -h) - q) * (k + 0.2f); w >>= 1; d >>= 1; const float s = z - v, t = q * 0.8f; HL[i] += s + t * 0.7f; HR[i] += s * 0.92f + t; } tk.z[0] = z; tk.z[1] = v; tk.zh = q;
}

/* ---------------------------------------------------------------- effects */
/* an octave down with a flip-flop, as the old pedals did: every second time round, what is low is turned over */
static struct { float a, b, h, s, t, env, z; signed char f, q, up; } oc_;
static void oc_run(float *l, float *r, const float *p)
{
	const float k = 0.018f + 0.05f * p[1], wet = p[0] * 1.5f, two = p[2], dry = 1 - 0.75f * p[3]; float a = oc_.a, b = oc_.b, h = oc_.h, s = oc_.s, t = oc_.t, env = oc_.env, z = oc_.z; int up = oc_.up, f = oc_.f, q = oc_.q;
	for (int i = 0; i < N; i++) { const float x = (l[i] + r[i]) * 0.5f; a += (x - a) * k; b += (a - b) * k; h += (b - h) * 0.004f; const float y = b - h, m = ab(y); env += (m - env) * (m > env ? 0.05f : 0.0008f); const float th = env * 0.25f; if (up) { if (y < -th) up = 0; } else if (y > th + 1e-4f) { up = 1; f = !f; if (f) q = !q; } s += ((f ? 1.0f : -1.0f) - s) * 0.06f; t += ((q ? 1.0f : -1.0f) - t) * 0.04f; const float o = y * (s * (1 - 0.6f * two) + two * t); z += (o - z) * 0.10f; l[i] = l[i] * dry + z * wet; r[i] = r[i] * dry + z * wet; }
#ifndef LAB_NOTAP
	if (++tick_[11] > 7) { tick_[11] = 0; TELL(11, (f ? 0xffff0000u : 0xffffu) & (env > 0.004f ? ~0u : 0) & (q ? 0x00ffff00u | 0xf000000fu : ~0u)); }
#endif
	oc_.a = a; oc_.b = b; oc_.h = h; oc_.s = s; oc_.t = t; oc_.env = env; oc_.z = z; oc_.up = up; oc_.f = f; oc_.q = q;
}
/* shifted: every sample moved up by one, two or three bits. What runs over the top is folded back. A shift register says how far, on
 * the beat. The clock can be halved too, by the same trick on the other axis */
static struct { float env, h[2], z[2], g; unsigned char r, n; int k; } sf;
static void sf_run(float *l, float *r, const float *p)
{
	if (newstep) { if (!sf.r) sf.r = (unsigned char)(0x2d + 38 * var[FX]); const int o = sf.r >> 7; sf.r = (unsigned char)(sf.r << 1 | (rf() < 0.3f ? o ^ (sf.r >> 3 & 1) : o)); const int on = (sf.r & 7) < p[1] * 8.2f; sf.k = on ? 1 + (int)(p[0] * 2.99f) - ((sf.r & 8) && p[0] > 0.34f) : 0; TELL(12, wide_(sf.r, 8) & (on ? ~0u : 0x11111111u)); }
	const int hold = (1 << (int)(p[2] * 3.99f)) - 1, k = sf.k; const float tg = k || hold ? p[3] : 0; float g = sf.g, env = sf.env; unsigned n = sf.n; float *c[2] = {l, r};
	float pk = 0; for (int i = 0; i < N; i += 2) { const float a = ab(l[i]) + ab(r[i]); if (a > pk) pk = a; } env += (pk - env) * (pk > env ? 0.5f : 0.02f); const float e = env * 0.6f + 0.002f, up = 16000 / e, dn = e / 16000 * (k > 1 ? 0.62f : k ? 0.75f : 1);
	for (int j = 0; j < 2; j++) { float h = sf.h[j], z = sf.z[j]; g = sf.g; for (int i = 0; i < N; i++) { if (!((n + i) & hold)) { const int v = (int)((u32)(int)(c[j][i] * up) << k) + 0x4000, m = (int)((u32)v << 16) >> 31; h = (float)(((v ^ m) & 0x7fff) - 0x4000) * dn; } z += (h - z) * 0.30f; g += (tg - g) * 0.02f; c[j][i] += (z - c[j][i]) * g; } sf.h[j] = h; sf.z[j] = z; } sf.g = g; sf.env = env; sf.n = (unsigned char)(n + N);
}
/* an echo of single bits: each is only whether the sound went up or down, and three alike in a row mean take larger steps (delta
 * modulation, the way the cheap echo chips keep sound). A second and a third is 4 KB. The bench's tape is 64 */
#define OBE 1024
static u32 oe[OBE]; static struct { int w, ep, es, dp, ds, l1, l2, h, r; u32 eh, dh; } oq;
static void oe_on(void) { ZERO(oq); oq.es = oq.ds = 700; for (int i = 0; i < OBE; i++) oe[i] = 0xaaaaaaaau; }      /* (silence is up, down, up, down) */
#define STEP_(h, s) { const int g_ = (h) == 0 || (h) == 7 ? s >> up : -(s >> dn); s += g_; if (s > 262144) s = 262144; if (s < lo) s = lo; }
HOT static void oe_run(const float *in, float *ol, float *or_, const float *p, float send)
{
	float want = stepms * ESTEP[(int)(p[0] * 7.99f)] * 24.0f; while (want > 32 * OBE - 96) want *= 0.5f; const int d = (int)want, fb = (int)(p[1] * 270), k = (int)(cl(0.42f - 0.34f * p[2], 0.05f, 1) * 256), up = p[3] > 0.6f ? 1 : 2, dn = p[3] > 0.8f ? 4 : p[3] > 0.45f ? 5 : 6, lo = 500 + (int)(4200 * p[3] * p[3]); send *= 1048576.0f;
	int w = oq.w, ep = oq.ep, es = oq.es, dp = oq.dp, ds_ = oq.ds, l1 = oq.l1, l2 = oq.l2, h = oq.h, rr = oq.r; u32 eh = oq.eh, dh = oq.dh;
	int y[N];      /* the past, sixteen bits at a time; then two filters; then what comes in, made into bits */
	for (int q = 0; q < N; q += 16) { const int at = w + q - d, a = at >> 5 & (OBE - 1), sh = at & 31; u32 b = oe[a] >> sh; if (sh > 16) b |= oe[(a + 1) & (OBE - 1)] << (32 - sh); for (int i = 0; i < 16; i++) { const int c = b & 1; b >>= 1; dh = (dh << 1 | c) & 7; STEP_(dh, ds_) dp += ((ds_ ^ (c - 1)) - (c - 1)) - (dp >> 8); y[q + i] = dp; } }
	for (int i = 0; i < N; i++) { l1 += ((y[i] - l1) >> 8) * k; l2 += ((l1 - l2) >> 8) * k; h += (l2 - h) >> 6; const int v = l2 - h; rr += (v - rr) >> 2; ol[i] = (float)v * (0.95f / 1048576); or_[i] = (float)rr * (0.95f / 1048576); y[i] = (int)(in[i] * send) + (v >> 8) * fb; }
	for (int q = 0; q < N; q += 16) { u32 o = 0; for (int i = 0; i < 16; i++) { int x = y[q + i]; if (x > 1000000) x = 1000000; else if (x < -1000000) x = -1000000; const int c = x > ep; o |= (u32)c << i; eh = (eh << 1 | c) & 7; STEP_(eh, es) ep += ((es ^ (c - 1)) - (c - 1)) - (ep >> 8); }
		u32 *t = &oe[w >> 5 & (OBE - 1)]; *t = w & 16 ? (*t & 0xffff) | o << 16 : (*t & 0xffff0000u) | o; w += 16; }
#ifndef LAB_NOTAP
	if (++tick_[13] > 4) { tick_[13] = 0; TELL(13, oe[((w >> 5) - 1) & (OBE - 1)]); }
#endif
	oq.w = w & (32 * OBE - 1); oq.ep = ep; oq.es = es; oq.dp = dp; oq.ds = ds_; oq.l1 = l1; oq.l2 = l2; oq.h = h; oq.r = rr; oq.eh = eh; oq.dh = dh;
}
/* a room without one multiplication in it: whole numbers, and every gain is a shift. Two sides that feed each other */
static struct { unsigned short n[6]; int z[2]; } xr;
HOT static void xr_run(const float *in, float *l, float *r, const float *p)
{
	static const unsigned short L[6] = {113, 211, 1103, 331, 1427, 463}, A[6] = {0, 113, 324, 1427, 1758, 3185}; int16_t *m = rm.i; int len[6]; const float sz = 0.3f + 0.7f * p[0]; for (int j = 0; j < 6; j++) { len[j] = (int)(L[j] * sz); if (xr.n[j] >= len[j]) xr.n[j] = 0; }
	const int kt = 1 + (int)(p[1] * 4.99f), kd = (int)(p[2] * 3.49f); int za = xr.z[0], zb = xr.z[1];
	int x[NH], b[NH]; for (int i = 0; i < NH; i++) x[i] = (int)(in[i] * 9000);
#define LINE_(j, body) { int16_t *q = m + A[j]; int n = xr.n[j]; const int L_ = len[j]; for (int i = 0; i < NH; i++) { const int o = q[n]; body; if (++n >= L_) n = 0; } xr.n[j] = n; }
#define ALL_(j, x) LINE_(j, const int v = (x) - (o >> 1); q[n] = (int16_t)__SSAT_(v); (x) = o + (v >> 1))
	ALL_(0, x[i]) ALL_(1, x[i])      /* every line is longer than a block, so what comes back is already there: first read, then feed */
	{ const int16_t *q = m + A[4]; int n = xr.n[4]; for (int i = 0; i < NH; i++) { const int o = q[n]; if (++n >= len[4]) n = 0; zb += (o - zb) >> kd; const int f = -(zb - (zb >> kt)); r[i] = o * (1 / 9000.0f); b[i] = x[i]; x[i] += f; } }
	{ const int16_t *q = m + A[2]; int n = xr.n[2]; for (int i = 0; i < NH; i++) { const int o = q[n]; if (++n >= len[2]) n = 0; za += (o - za) >> kd; const int f = za - (za >> kt); l[i] = o * (1 / 9000.0f); b[i] += f; } }
	ALL_(3, x[i]) ALL_(5, b[i])
	LINE_(2, (void)o; q[n] = (int16_t)__SSAT_(x[i])) LINE_(4, (void)o; q[n] = (int16_t)__SSAT_(b[i]))
	xr.z[0] = za; xr.z[1] = zb; const float w = 0.5f * (1 - p[3]); for (int i = 0; i < NH; i++) { const float s = (l[i] + r[i]) * w; l[i] = l[i] * (1 - w) + s * 0.5f; r[i] = r[i] * (1 - w) + s * 0.5f; }
#ifndef LAB_NOTAP
	if (++tick_[14] > 5) { tick_[14] = 0; u32 o = 0; for (int i = 0; i < 32; i++) { const int v = m[A[2] + i * (len[2] - 1) / 31]; if (v > 60 || v < -60) o |= (u32)(v > 0) << i; } TELL(14, o); }
#endif
}
static void tight_clear(void) { ZERO(wr); ZERO(gt); ZERO(rh); ZERO(ob); ZERO(obz); ZERO(rw); ZERO(rwz); ZERO(gn); ZERO(bj); bj.a = 0x2d; bj.b = 0x13; ZERO(ca); ZERO(gk); gk_on(); ZERO(tk); tk.y = 1; ZERO(oc_); ZERO(sf); oe_on(); ZERO(xr); for (int j = 0; j < 3; j++) { gt.th[j] = 0.13f * j; for (int k = 0; k < GTN; k++) gt.a[j][k] = (signed char)(rb() * 90); } }

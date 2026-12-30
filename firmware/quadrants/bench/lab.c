/* SPDX-License-Identifier: MIT */
#include "lab.h"
#ifndef MARK
#define MARK(slot, on)
#endif
/* ---------------------------------------------------------------- maths */
static float sn[1026];
static u32 rs = 22222;
static inline u32 rnd(void) { rs = rs * 1664525u + 1013904223u; return rs ^ (rs >> 15); }
static inline float rf(void) { return (rnd() >> 8) * (1.0f / 16777216.0f); }
static inline float rb(void) { return (float)(int32_t)rnd() * (1.0f / 2147483648.0f); }
static u32 hs(u32 a, u32 b, u32 c) { u32 h = a * 374761393u + b * 668265263u + c * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
static inline float hf(u32 a, u32 b, u32 c) { return (hs(a, b, c) >> 8) * (1.0f / 16777216.0f); }
static inline float sin_u(u32 p) { const u32 i = p >> 22; const float f = (float)(p & 0x3fffffu) * (1.0f / 4194304.0f); return sn[i] + (sn[i + 1] - sn[i]) * f; }
static inline u32 tu(float x) { return (u32)(int32_t)(x * 1073741824.0f) * 4u; }          /* turns, 0 to under 2 */
static inline float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float ab(float x) { return x < 0 ? -x : x; }
static inline float mix(float a, float b, float t) { return a + (b - a) * t; }
static float ex2(float x) { x = cl(x, -30, 30); int i = (int)x; if (x < i) i--; const float f = x - i; union { u32 u; float f; } v; v.u = (u32)(i + 127) << 23; return v.f * (1 + f * (0.695976f + f * (0.224941f + f * 0.079083f))); }
static float mtof(float m) { return 440.0f * ex2((m - 69) * (1.0f / 12)); }
static inline u32 inc_hz(float f) { return (u32)(int32_t)(f * 178956.97f); }
static float decay_k(float sec) { return ex2(-9.966f / (sec * SR)); }        /* to -60 dB */
static inline float soft(float x) { x = cl(x, -1.5f, 1.5f); return x * (1 - x * x * 0.148148f); }
typedef struct { float a, b; } svs;
typedef struct { float a1, a2, a3, k; } svc;
static void sv_set(svc *c, float f, float q) { const float x = 3.14159265f * cl(f, 15, 9000) / SR, x2 = x * x, g = x * (1 + x2 * (0.3333f + x2 * 0.1333f)); c->k = q; c->a1 = 1 / (1 + g * (g + q)); c->a2 = g * c->a1; c->a3 = g * c->a2; }
static inline float sv_lp(svs *s, const svc *c, float x, float *bp) { const float v3 = x - s->b, v1 = c->a1 * s->a + c->a2 * v3, v2 = s->b + c->a2 * s->a + c->a3 * v3; s->a = 2 * v1 - s->a; s->b = 2 * v2 - s->b; if (bp) *bp = v1; return v2; }
void *memset(void *d, int c, __SIZE_TYPE__ n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#define ZERO(x) memset(&(x), 0, sizeof(x))

/* ---------------------------------------------------------------- the bench */
typedef struct { signed char mod[SLOTS]; signed char star; float bpm; signed char root, scale, prog; unsigned char hmask, nmask; float lv, lh, la, echo, room; float p[SLOTS][4]; float f[4], gain; } rig;
static rig G;
static float P[SLOTS][4], T_[SLOTS][4], fad[4], lev[3], levT[3];
static int var[SLOTS], rock, seen, bypass;
static float VL[N], VR[N], HL[N], HR[N], AL[N], AR[N];
static const signed char SC[7][8] = {{7, 0, 2, 3, 5, 7, 9, 10}, {7, 0, 2, 3, 5, 7, 8, 10}, {7, 0, 1, 3, 5, 7, 8, 10}, {7, 0, 2, 4, 6, 7, 9, 11}, {5, 0, 3, 5, 7, 10, 0, 0}, {5, 0, 1, 5, 7, 10, 0, 0}, {5, 0, 2, 3, 7, 8, 0, 0}};
static const signed char PROG[5][4] = {{0, 0, 0, 0}, {0, 0, -2, -2}, {0, 3, -2, 0}, {0, -2, 2, -1}, {0, 0, 5, 3}};
static int cdeg;
static float deg2m(int d) { const signed char *s = SC[(int)G.scale]; const int n = s[0]; int o = d / n, r = d % n; if (r < 0) { r += n; o--; } return G.root + 12 * o + s[1 + r]; }
static float chord(int i) { static const signed char C[8] = {0, 4, 2, 6, 8, 4, 9, 11}; const int seven = SC[(int)G.scale][0] == 7; return deg2m(cdeg + (seven ? C[i & 7] : i)); }

/* events that come later (the echo of a note, a late step) */
static struct { short t, midi; signed char lane, who; float vel; } EV[24];
static void hit(int lane, float vel, int who);
static void note(int who, float vel, float midi);
static void later(float ms, int lane, float vel, int who, int midi) { for (int i = 0; i < 24; i++) if (!EV[i].t) { EV[i].t = (short)(ms * 0.5f) + 1; EV[i].lane = lane; EV[i].vel = vel; EV[i].who = who; EV[i].midi = midi; return; } }

static float stepf; static int stepn, newstep; static float stepms;

/* ================================================================ WHEN */
/* fireflies: clocks that push each other forward when they fire (Mirollo and Strogatz) */
static struct { float ph[12], d[12]; int n, sync; } ff;
static void ff_on(void) { static const signed char C[7] = {3, 4, 5, 7, 8, 10, 12}; ff.n = C[var[RHY]]; ff.sync = 0; for (int i = 0; i < 12; i++) { ff.ph[i] = -rf() * 0.8f + 0.6f; ff.d[i] = hf(i, var[RHY], 5) * 2 - 1; } }
static void ff_run(const float *p)
{
	const float w = DT / (2.4f * ex2(-3.0f * p[1])), sp = p[2] * 0.30f, pull = p[0] * p[0] * 0.24f;
	int fired = 0, c = 0, again = 1;
	for (int i = 0; i < ff.n; i++) ff.ph[i] += w * (1 + sp * ff.d[i]);
	while (again) { again = 0; for (int i = 0; i < ff.n; i++) if (!(fired >> i & 1) && ff.ph[i] >= 1) { fired |= 1 << i; c++; again = 1; for (int j = 0; j < ff.n; j++) if (!(fired >> j & 1) && ff.ph[j] > 0.08f) ff.ph[j] += pull * ff.ph[j]; } }
	if (!c) return;
	const float v = c == 1 ? 0.62f : c < 4 ? 0.52f : 0.42f;
	int k = 0;
	for (int i = 0; i < ff.n; i++) if (fired >> i & 1) { ff.ph[i] = 0; if (k++ < 4) hit(1 + (i & 1), v, i); }
	if (c * 3 >= ff.n * 2 && ff.n > 2) hit(0, 0.9f, 0);
	if (c >= ff.n - 1) { if (++ff.sync > 1 + (int)((1 - p[3]) * 9)) { ff.sync = 0; hit(3, 0.8f, 0); for (int i = 0; i < ff.n; i++) { ff.ph[i] = -0.4f - rf() * (1.2f + 1.6f * p[3]); ff.d[i] = rb(); } } } 
}
/* a sandpile: grains fall, a cell with four topples onto its neighbours */
static struct { unsigned char h[64]; float feed, wave, hush; int g, total; } sp;
static void sp_on(void) { for (int i = 0; i < 64; i++) sp.h[i] = 1 + hs(i, var[RHY], 3) % 3; sp.feed = sp.wave = sp.hush = 0; sp.g = sp.total = 0; }
static void sp_run(const float *p)
{
	if (sp.hush > 0) { sp.hush -= DT; return; }
	if (sp.g) {
		if ((sp.wave -= DT) > 0) return;
		sp.wave = mix(0.125f, 0.024f, p[1]);
		unsigned char top[64]; int c = 0, row[3] = {0, 0, 0}, col = 0;
		for (int i = 0; i < 64; i++) if ((top[i] = sp.h[i] >= 4)) { c++; row[(i >> 3) * 3 >> 3]++; col += i & 7; }
		if (!c) { if (sp.total > 40) { hit(3, 0.95f, 0); sp.hush = 0.5f + 0.02f * sp.total * (1 - p[0] * 0.8f); if (sp.hush > 3.2f) sp.hush = 3.2f; } sp.g = sp.total = 0; return; }
		const float keep = 0.62f + 0.36f * p[2];
		for (int i = 0; i < 64; i++) if (top[i]) {
			sp.h[i] -= 4;
			for (int k = 0; k < 4; k++) { int d = k; if (k == 0 && rf() < p[3]) d = 1; const int x = (i & 7) + (d == 2) - (d == 3), y = (i >> 3) + (d == 1) - (d == 0); if (x >= 0 && x < 8 && y >= 0 && y < 8 && rf() < keep) sp.h[y * 8 + x]++; }
		}
		sp.total += c; sp.g++;
		const float v = cl(0.20f + 0.10f * c, 0.25f, 0.95f);
		if (row[0]) hit(2, v * 0.8f, 8 + col % 5);
		if (row[1]) hit(1, v, 4 + (col + sp.g) % 5);
		if (row[2]) hit(0, v, sp.g % 4);
		return;
	}
	sp.feed -= DT;
	if (sp.feed <= 0) {
		sp.feed = (0.5f + rf()) * 0.42f * ex2(-3.6f * p[0]);
		int x = 2 + (rnd() >> 8) % 4, y = 2 + (rnd() >> 9) % 4;             /* where the grains fall is the ground */
		switch (var[RHY]) { case 0: x = 7; y = 7; break; case 1: y = 1; x = (rnd() >> 8) & 7; break; case 2: x = y; break; case 4: x = rf() < 0.5f ? 1 : 6; y = 3; break; case 5: y = 7; break; case 6: x = 3; y = 3; break; default: break; }
		const int i = y * 8 + x;
		if (++sp.h[i] >= 4) { sp.g = 1; sp.wave = 0; sp.total = 0; } else if (rf() < 0.6f) hit(2, 0.16f + 0.05f * sp.h[i], i % 11);
	}
}
/* the devil's staircase: a phase that turns by so much a step and is pulled back toward where it was */
static struct { float a, b, c; int bar; } st;
static void st_on(void) { st.a = 0; st.b = 0.5f; st.c = 0; st.bar = 0; }
static int st_turn(float *x, float om, float k) { const float o = *x, y = o + om - k * 0.15915f * sin_u((u32)(int32_t)((o - (int)o) * 1048576.0f) << 12); const int w = (int)y != (int)o || y < 0; *x = y - (int)y; if (*x < 0) *x += 1; return w; }
static void st_run(const float *p)
{
	static const signed char BAR[7] = {7, 10, 12, 16, 20, 28, 0};
	if (!newstep) return;
	const int L = BAR[var[RHY]];
	if (L && ++st.bar >= L) { st.bar = 0; st.a = 0.999f; st.b = 0.5f; }
	const float om = 0.10f + 0.42f * p[0], k = p[1] * p[1] * 2.6f, late = (stepn & 1) ? p[3] * 0.38f * stepms : 0;
	const int lo = st_turn(&st.a, om, k), mi = st_turn(&st.b, om * 0.5f, k), hi = st_turn(&st.c, 0.22f + 0.7f * p[2], k * 0.6f);
	if (lo) later(late, 0, 0.92f, 0, -1);
	if (mi && !lo) later(late, 1, 0.8f, 5, -1);
	if (hi && !lo && p[2] > 0.03f) later(late, 2, (stepn & 3) == 2 ? 0.55f : 0.30f, 8 + (stepn & 3), -1);
	if (st.bar == 0 && L && (stepn / L) % 4 == 3) hit(3, 0.7f, 0);
}
/* neurons (Izhikevich 2003): two numbers that charge up, fire and tire */
typedef struct { float v, u, g; } neuron;
static void nu_kind(float t, float *a, float *b, float *c, float *d) { static const float K[4][4] = {{0.02f, 0.2f, -65, 8}, {0.02f, 0.2f, -56, 4.5f}, {0.02f, 0.2f, -50, 2}, {0.1f, 0.2f, -58, 1.2f}}; const float x = cl(t, 0, 0.999f) * 3; const int i = (int)x; const float f = x - i; *a = mix(K[i][0], K[i + 1][0], f); *b = mix(K[i][1], K[i + 1][1], f); *c = mix(K[i][2], K[i + 1][2], f); *d = mix(K[i][3], K[i + 1][3], f); }
static inline int nu_go(neuron *n, float I, float dt, float a, float b, float c, float d) { n->v += dt * (0.04f * n->v * n->v + 5 * n->v + 140 - n->u + I); n->u += dt * a * (b * n->v - n->u); if (n->v >= 30) { n->v = c; n->u += d; return 1; } if (n->v < -95) n->v = -95; return 0; }
static struct { neuron n[3]; float since[3]; } nr;
static void nr_on(void) { ZERO(nr); for (int i = 0; i < 3; i++) nr.n[i].v = -65 + 6 * i, nr.n[i].u = -13; }
static void nr_run(const float *p)
{
	float a, b, c, d; nu_kind(p[1], &a, &b, &c, &d);
	const float dt = 0.07f * ex2(p[3] * 2.4f);
	for (int i = 0; i < 3; i++) {
		neuron *n = &nr.n[i];
		const float I = 3.6f + 9 * p[0] * (1 + 0.5f * (hf(i, var[RHY], 9) - 0.5f)) + 3.2f * rb() - 26 * p[2] * (nr.n[(i + 1) % 3].g + 0.7f * nr.n[(i + 2) % 3].g);
		n->g -= n->g * dt * 0.022f; nr.since[i] += dt;
		if (nu_go(n, I, dt, a, b, c, d)) { n->g += 0.30f; hit(i, nr.since[i] > 60 ? 0.95f : 0.5f, i * 4 + (int)(nr.since[i] < 60)); if (i == 0 && nr.since[0] > 140) hit(3, 0.5f, 0); nr.since[i] = 0; }
	}
}
/* the endless rush (Risset): four copies an octave of tempo apart, fading in slow and out fast */
static struct { float x, ph, was[4]; } er;
static void er_on(void) { ZERO(er); er.x = 0.3f; }
static void er_run(const float *p)
{
	const float s = (p[0] - 0.5f) * 2, rate = s * ab(s) * 0.22f;
	er.x += rate * DT;
	if (er.x >= 1) { er.x -= 1; er.ph *= 2; for (int k = 0; k < 3; k++) er.was[k] = er.was[k + 1]; }
	if (er.x < 0) { er.x += 1; er.ph *= 0.5f; for (int k = 3; k > 0; k--) er.was[k] = er.was[k - 1]; }
	er.ph += DT * 0.42f * ex2(er.x); if (er.ph >= 64) er.ph -= 64;
	for (int k = 0; k < 4; k++) {
		const float pos = er.ph * (1 << k) * 2; const int i = (int)pos;
		if (i == (int)er.was[k]) continue;
		er.was[k] = pos;
		const float o = (k + er.x) * 0.25f, g = sin_u((u32)(o * 2147483648.0f)), w = g * g;
		const int st8 = i & 7; const float u = hf(st8, var[RHY], 14);
		if (w < 0.06f + (1 - p[2]) * 0.55f || (st8 && u > 0.10f + 0.85f * p[1])) continue;
		const float vel = w * (st8 == 0 ? 1 : mix(0.8f, 0.10f + 0.75f * hf(st8, var[RHY], 15), p[3]));
		hit(k + er.x < 1.7f ? 0 : k + er.x < 2.7f ? 1 : 2, vel, k * 3 + st8 % 3);
		if (st8 == 0 && k == 1) hit(3, 0.6f * w, 0);
	}
}
/* the plain clock: what the others are heard against */
static void pl_run(const float *p)
{
	static const signed char K[32] = {9, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3}, S_[32] = {0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 2, 0, 0}, H[32] = {0, 0, 0, 0, 5, 0, 2, 0, 0, 0, 0, 0, 6, 0, 3, 0, 0, 0, 0, 0, 6, 0, 3, 0, 0, 0, 2, 0, 5, 0, 0, 0};
	if (!newstep) return; const int s = stepn & 31, hole = (stepn & 63) > 57;
	if (!(stepn & 1) && !hole) hit(4, (s & 7) == 0 ? 0.85f : 0.6f, stepn >> 1);
	if (p[0] > 0.5f && !hole) { if (K[s]) hit(0, K[s] * 0.1f, 0); if (S_[s]) hit(1, S_[s] * 0.1f, 5); if (H[s]) hit(2, H[s] * 0.1f, s & 7); }
	if ((stepn & 127) == 0 || (p[0] > 0.5f && (stepn & 63) == 58)) hit(3, 0.75f, 0);
}
/* a slow, sparse clock with rests, for held things */
static void sl_run(const float *p) { (void)p; if (!newstep) return; const int s = stepn & 31; if (s == 0 || s == 6 || s == 12 || s == 20) hit(1, s ? 0.6f : 0.85f, stepn / 6); if (s == 0) hit(0, 0.8f, 0); if (s == 0 && (stepn & 32)) hit(3, 0.8f, 0); }

/* ================================================================ WHAT */
static int nidx;
static float plain_next(int who) { static const signed char F[4][8] = {{0, 4, 2, 7, 99, 4, 9, 99}, {7, 99, 4, 2, 99, 6, 4, 99}, {0, 4, 8, 4, 99, 2, 6, 99}, {9, 7, 99, 4, 2, 99, 0, 99}}; (void)who; const int d = F[(nidx >> 3) & 3][nidx & 7]; nidx++; return d == 99 ? -1 : deg2m(d + cdeg); }
static float fly_next(int who) { return chord(who); }                          /* every caller keeps its own note */
/* change ringing: the bells swap neighbours, row after row */
static struct { signed char b[8], n, pos, gap; int row; } cr;
static void cr_on(void) { cr.n = 0; }
static float cr_next(int who)
{
	const float *p = P[NOTE]; (void)who;
	const int n = 3 + (int)(p[0] * 5.99f);
	if (cr.n != n) { cr.n = n; for (int i = 0; i < 8; i++) cr.b[i] = i; if (var[NOTE] != 3) for (int i = n - 1; i > 0; i--) { const int j = hs(i, var[NOTE], 11) % (i + 1); const signed char t = cr.b[i]; cr.b[i] = cr.b[j]; cr.b[j] = t; } cr.pos = cr.gap = 0; cr.row = 0; }
	if (cr.gap) { cr.gap--; return -1; }
	const int b = cr.b[cr.pos], w = 1 + (int)(p[3] * 2.49f);
	if (++cr.pos >= n) {
		cr.pos = 0; const int call = rf() < p[1] * 0.8f;
		for (int i = (cr.row & 1) + (call ? 2 - (var[NOTE] & 1) : 0); i + 1 < n; i += 2) { const signed char t = cr.b[i]; cr.b[i] = cr.b[i + 1]; cr.b[i + 1] = t; }
		cr.row++; cr.gap = (int)(p[2] * 5.99f) + ((cr.row & 1) ? 0 : 1);
	}
	return deg2m((n - 1 - b) * w - (w > 1 ? 2 : 0) + cdeg);
}
/* the infinity series (Norgard), and the nearest note of the chord answering under it */
static int inf_s(u32 n) { int s = 0; for (int i = 31; i >= 0; i--) if (n >> i & 1) s = s + 1; else s = -s; return s; }
static int in_fold(int d, int r) { d %= 4 * r; if (d < 0) d += 4 * r; d = d < 2 * r ? d - r : 3 * r - d; return d < -r ? -r : d; }
static float in_next(int who)
{
	static const signed char S[7] = {1, 3, 5, 7, 9, 17, 33};
	const float *p = P[NOTE]; (void)who; const u32 i = nidx++;
	int pc = 0; for (u32 x = i >> 1; x; x >>= 1) pc += x & 1;
	if (p[3] > 0.02f && (pc & 1) && ((i & 1) || p[3] > 0.55f)) return -1;
	const int r = 2 + (int)(p[1] * 9), k = S[var[NOTE]]; const int d = in_fold(inf_s(i * k), r);
	if ((i & 3) == 0 && rf() < p[0]) later(20, 4, 0.75f, 0, (int)deg2m(in_fold(inf_s((i >> 2) * k), r) - SC[(int)G.scale][0] + cdeg));
	const float m = deg2m(d + cdeg);
	if (rf() < p[2]) { float t = 0; for (int o = 3; o > -4; o--) for (int k = 4; k >= 0; k -= 2) { t = deg2m(o * SC[(int)G.scale][0] + k + cdeg); if (t < m - 1) { later(stepms * (1.5f + (i % 3) * 0.5f), 1, 0.42f, 0, (int)t); return m; } } }
	return m;
}
/* the number is the tune: a hash of (phrase, step, seed), so a harbor's number is its melody */
static float nm_next(int who)
{
	const float *p = P[NOTE]; (void)who; const int i = nidx++, bar = i >> 3, s = i & 7, seed = 41 + var[NOTE] * 131;
	const int tread = 1 + (int)(p[0] * 3.49f), ph = (bar & 3) == 0 || hf(bar, 7, seed) < p[3] ? 0 : (bar & 3) == 2 ? 1 + (bar >> 2 & 3) : 1;
	const int pl = s / tread;
	if (hf(ph * 16 + s, 2, seed) < p[2] * 0.85f) return -1;
	return deg2m((int)(hf(ph * 16 + pl, 1, seed) * (2 + p[1] * 9)) - 1 + cdeg);
}
/* habit: every note leaves a trace, and the next one is drawn to the traces or away from them */
static struct { float w[11]; int last; } hb;
static void hb_on(void) { ZERO(hb); hb.last = hs(var[NOTE], 3, 3) % 8; }
static float hb_next(int who)
{
	const float *p = P[NOTE], h = (0.5f - p[0]) * 12, dec = 0.30f + 0.68f * p[1]; (void)who;
	if (rf() < p[3] * 0.75f) return -1;
	int best = 0; float bs = -1e9f;
	for (int d = 0; d < 11; d++) { const int j = d - hb.last; const float s = h * hb.w[d] - ab(ab((float)j) - (1 + 5 * p[2])) * 0.55f + 1.7f * rf() + 2.4f * hf(d, var[NOTE], 8) - (j == 0 ? 1.6f : 0); if (s > bs) { bs = s; best = d; } hb.w[d] *= dec; }
	hb.w[best] += 1; hb.last = best;
	return deg2m(best - 2 + cdeg);
}

/* ================================================================ VOICES */
static int vn;
/* plain: a soft two-sine pluck, standing in for what the SP-1 has already */
static struct { u32 ph, inc; float e, k, i; float pl, pr; } pk[6];
static void pk_on(float m, float v) { const int i = vn++ % 6; pk[i].inc = inc_hz(mtof(m)); pk[i].e = v * 0.5f; pk[i].k = decay_k(0.9f + (72 - m) * 0.03f); pk[i].i = 0; pk[i].pl = i & 1 ? 0.8f : 0.6f; pk[i].pr = i & 1 ? 0.6f : 0.8f; }
static void pk_run(const float *p) { (void)p; for (int j = 0; j < 6; j++) { if (pk[j].e < 1e-4f) continue; u32 ph = pk[j].ph; float e = pk[j].e, a = pk[j].i; for (int i = 0; i < N; i++) { a += (1 - a) * 0.02f; const float y = sin_u(ph + (u32)(int32_t)(sin_u(ph) * e * 6.0e8f)) * e * a; VL[i] += y * pk[j].pl; VR[i] += y * pk[j].pr; ph += pk[j].inc; e *= pk[j].k; } pk[j].ph = ph; pk[j].e = e; pk[j].i = a; } }
/* scanned string (Verplank, Mathews, Shaw): a loop of 32 weights on springs swings slowly; its shape is the wave */
#define SM 32
static struct { float x[SM + 1], o[SM + 1], v[SM]; u32 ph, inc; float amp, pl, pr; } sc[3]; static float skk[SM];
static void sc_on(float m, float v)
{
	const int j = vn++ % 3; const float w = mix(9, 1.6f, P[VOX][2]); const float at = hf(vn, var[VOX], 2) * SM;
	sc[j].inc = inc_hz(mtof(m)); sc[j].pl = 0.85f - 0.25f * j; sc[j].pr = 0.35f + 0.25f * j; sc[j].amp = 1;
	float mean = 0, b[SM];
	for (int i = 0; i < SM; i++) { float d = ab(i - at); if (d > SM / 2) d = SM - d; b[i] = d < w ? (1 - d / w) * (1 - d / w) : 0; mean += b[i]; }
	mean *= 1.0f / SM; for (int i = 0; i < SM; i++) { sc[j].v[i] *= 0.3f; sc[j].v[i] += (b[i] - mean) * v * 0.075f * (1 + 2.2f * P[VOX][0]) * (0.6f + 0.5f * P[VOX][2]); }
}
static void sc_run(const float *p)
{
	const float k = 0.004f * ex2(p[0] * 6.0f), c = 0.0006f + 0.004f * p[0], d = 0.0016f * ex2((p[1]) * 4.5f), dd = 0.006f + 0.05f * p[1], tw = p[3] * p[3] * 5.0e8f;
	{ const int i = nidx & 31; (void)i; static int skw; for (int q = 0; q < 4; q++) { skw = (skw + 1) & 31; skk[skw] = var[VOX] == 3 ? 1 : 1.5f * hf(skw >> (var[VOX] & 1), var[VOX], 21) * hf(skw, var[VOX], 22) * 2 + 0.08f; } }
	for (int j = 0; j < 3; j++) {
		if (sc[j].amp < 1e-4f) continue;
		float *x = sc[j].x, *v = sc[j].v, *o = sc[j].o, pk_ = 0;
		for (int i = 0; i <= SM; i++) o[i] = x[i];
		float a0 = x[SM - 1], v0 = v[SM - 1];
		for (int i = 0; i < SM; i++) { const float xi = x[i], xn = i == SM - 1 ? o[0] : x[i + 1], vi = v[i], vn_ = i == SM - 1 ? v0 : v[i + 1]; v[i] = vi + k * skk[i] * (a0 + xn - 2 * xi) - c * xi - d * vi + dd * (v0 + vn_ - 2 * vi); a0 = xi; v0 = vi; }
		for (int i = 0; i < SM; i++) { x[i] = o[i] + v[i]; const float q = ab(x[i]) + ab(v[i]) * 4; if (q > pk_) pk_ = q; }
		x[SM] = x[0]; sc[j].amp = pk_;
		u32 ph = sc[j].ph; const u32 inc = sc[j].inc; float t = 0; const float gl = sc[j].pl * 0.75f, gr = sc[j].pr * 0.75f;
		for (int i = 0; i < N; i++, t += 1.0f / N) {
			const u32 q = tw > 1 ? ph + (u32)(int32_t)(sin_u(ph) * tw) : ph; const u32 n = q >> 27; const float f = (q & 0x7ffffffu) * (1.0f / 134217728.0f);
			const float a = o[n] + (o[n + 1] - o[n]) * f, b = x[n] + (x[n + 1] - x[n]) * f, y = a + (b - a) * t;
			VL[i] += y * gl; VR[i] += y * gr; ph += inc;
		}
		sc[j].ph = ph;
	}
}
/* zaps: one sine whose phase is a parabola: all harmonics equally loud, never a peak (Schroeder) */
static struct { u32 ph, inc; float M, tw, e, k, a, pl, pr; } za[4]; static svs zf[2];
static void za_on(float m, float v) { const int j = vn++ % 4; za[j].inc = inc_hz(mtof(m)); za[j].e = v * 0.42f; za[j].a = za[j].e > 0.01f ? za[j].a : 0; za[j].k = decay_k(0.35f + 5.5f * P[VOX][3] * P[VOX][3]); za[j].pl = 0.4f + 0.15f * j; za[j].pr = 0.85f - 0.15f * j; }
static void za_run(const float *p)
{
	const float bw = 260 * ex2(p[0] * 4.1f), slow = ex2(-6.5f * p[1]), sw = cl(p[1] * 3 - 0.9f, 0, 1); static const float TW[7] = {0, 0.15f, 0.5f, 0.3f, 0.7f, 0.85f, 1}; const float tw = cl(TW[var[VOX]] + p[2], 0, 1); svc c; sv_set(&c, 700 + bw * 0.9f, 1.2f);
	float bl[N] = {0}, br[N] = {0};
	for (int j = 0; j < 4; j++) {
		if (za[j].e < 1e-4f) continue;
		u32 ph = za[j].ph; const u32 inc = (u32)(za[j].inc * slow); const float f = inc * (1.0f / 178956.97f); float M = za[j].M, t = za[j].tw, e = za[j].e, a = za[j].a;
		for (int i = 0; i < N; i++) {
			const u32 o = ph; ph += inc; if (ph < o || M == 0) { M = 2 * (int)(bw / f * 0.5f + 1); if (M > 6000) M = 6000; t = tw; }
			const float x = ph * (1.0f / 4294967296.0f), q = M * x * (1 - t + (2 * t - 1) * x * 0.5f); a += (1 - a) * 0.006f;
			const float w = sw > 0 ? mix(1, x < 0.02f ? x * 50 : (1.0204f * (1 - x)) * (1 - x) * 1.4f, sw) : 1;
			const float y = sin_u((u32)(int32_t)((q - (int)q) * 16777216.0f) * 256u + 0x40000000u) * e * a * w; e *= za[j].k; bl[i] += y * za[j].pl; br[i] += y * za[j].pr;
		}
		za[j].ph = ph; za[j].M = M; za[j].tw = t; za[j].e = e; za[j].a = a;
	}
	for (int i = 0; i < N; i++) { VL[i] += sv_lp(&zf[0], &c, bl[i], 0); VR[i] += sv_lp(&zf[1], &c, br[i], 0); }
}
/* coherence, light: six oscillators fall apart on every note, and haul each other back into step (Kuramoto) */
static struct { u32 ph[6]; float f[2], coh, tau, e, ek, hold, held[2], hc, a; float det[6]; svs f_[2]; int t; } co;
static void co_on(float m, float v) { const int g = vn++ & 1; if (vn < 3) co.f[0] = co.f[1] = mtof(m); co.f[g] = mtof(m); { static const float V[7] = {0.5f, 0.75f, 1.5f, 0, 1.3333f, 2, 1.0082f}; if (var[VOX] != 3) { co.f[0] = mtof(m); co.f[1] = co.f[0] * V[var[VOX]]; } } co.coh = 0; co.e = v * 0.8f; if (co.det[0] == 0) for (int i = 0; i < 6; i++) { co.det[i] = (i % 3 - 1) * 0.9f + rb() * 0.3f; co.ph[i] = rnd(); } }
static void co_run(const float *p)
{
	const float heal = 0.10f * ex2(p[0] * 5.2f); co.coh += (1 - co.coh) * (DT / heal); co.e *= 1 - DT / (0.7f + heal * 0.9f);
	if (co.e < 2e-4f) return;
	const float c = co.coh, iv = 1 - c, wild = (6 + 170 * p[1] * p[1] + 60 * p[1]) * iv * iv + 5, pull = 0.55f * c * c * iv * 6; u32 inc[6];
	for (int g = 0; g < 2; g++) { float sx = 0, sy = 0, s[3], k[3]; for (int i = 0; i < 3; i++) { const u32 h = co.ph[g * 3 + i]; s[i] = sin_u(h); k[i] = sin_u(h + 0x40000000u); sx += k[i]; sy += s[i]; } for (int i = 0; i < 3; i++) inc[g * 3 + i] = inc_hz(co.f[g] * (1 + co.det[g * 3 + i] * wild * 0.00057779f)) + (u32)(int32_t)(pull * (sy * k[i] - sx * s[i]) * 4.7e6f); }
	svc lp; sv_set(&lp, 420 + 2600 * p[3] + 900 * iv, 1.1f); const float ed = 0.15f + 0.85f * p[3], hold = 1 + iv * iv * p[2] * 34, qz = p[2] > 0.02f ? ex2(9 - 6.4f * p[2] * iv) : 0, qi = qz > 0 ? 1 / qz : 0;
	for (int i = 0; i < N; i++) {
		float y[2]; for (int g = 0; g < 2; g++) { float s = 0; for (int k = g * 3; k < g * 3 + 3; k++) { co.ph[k] += inc[k]; const float x = (float)(int32_t)co.ph[k] * (1.0f / 2147483648.0f), q = 4 * x * (1 - ab(x)); s += q + ed * (x - q); } y[g] = s * 0.28f; }
		if ((co.hc += 1) >= hold) { co.hc -= hold; co.held[0] = y[0]; co.held[1] = y[1]; if (qz > 0) for (int g = 0; g < 2; g++) co.held[g] = (int)(co.held[g] * qz + (co.held[g] > 0 ? 0.5f : -0.5f)) * qi; }
		co.a += (co.e - co.a) * 0.006f; const float a = sv_lp(&co.f_[0], &lp, co.held[0], 0) * co.a, b = sv_lp(&co.f_[1], &lp, co.held[1], 0) * co.a; VL[i] += a * 0.9f + b * 0.45f; VR[i] += a * 0.45f + b * 0.9f;
	}
}
/* the throat: grains at two vowel pitches, one pair a turn. Slow it is a drip, fast it is a voice (Roads, Kaegi) */
static struct { u32 ph, inc; float t, dur, e, k, vib, a, pl, pr; u32 g1, g2, i1, i2; int on; } th[3];
static void th_on(float m, float v) { const int j = vn++ % 3; th[j].inc = inc_hz(mtof(m)); th[j].e = v * 0.8f; th[j].a = 0; th[j].k = 1 - DT / (0.5f + 1.5f * (1 - P[VOX][0]) + 0.6f); th[j].pl = 0.85f - 0.3f * j; th[j].pr = 0.3f + 0.3f * j; }
static void th_run(const float *p)
{
	static const float F1[6] = {310, 430, 690, 520, 330, 330}, F2[6] = {640, 800, 1080, 1650, 2050, 2050}; const float x = cl(p[1], 0, 0.999f) * 4; const int k = (int)x; const float f1 = mix(F1[k], F1[k + 1], x - k), f2 = mix(F2[k], F2[k + 1], x - k), m1 = var[VOX] == 3 ? 1 : ex2(1.5f * hf(var[VOX], 1, 41) - 0.8f), m2 = var[VOX] == 3 ? 1 : ex2(1.6f * hf(var[VOX], 2, 41) - 0.8f), sl = ex2(-6.2f * (1 - p[0]));
	for (int j = 0; j < 3; j++) {
		if (th[j].e < 1e-3f) continue;
		th[j].vib += DT * (4.4f + j * 0.7f); if (th[j].vib > 1) th[j].vib -= 1; th[j].e *= th[j].k; th[j].a += (1 - th[j].a) * 0.06f;
		const float wob = 1 + p[3] * (0.022f * sin_u(tu(th[j].vib)) + 0.05f * rb() * p[3]); const u32 inc = (u32)(th[j].inc * sl * wob); const float per = 4294967296.0f / inc; u32 ph = th[j].ph; float t = th[j].t, d = th[j].dur; const float e = th[j].e * th[j].a, gl = th[j].pl * e, gr = th[j].pr * e;
		for (int i = 0; i < N; i++) {
			const u32 o = ph; ph += inc;
			if (ph < o) { const int go = rf() > p[2] * 0.8f; th[j].on = go; if (go) { d = per * 0.97f; const float mx = 0.020f * SR + 700 * (1 - p[0]); if (d > mx) d = mx; d = 1 / d; t = 0; th[j].g1 = th[j].g2 = 0; const float jt = 1 + 0.10f * p[3] * rb(); th[j].i1 = inc_hz(f1 * jt * m1); th[j].i2 = inc_hz(f2 * jt * m2); } }
			if (th[j].on) { t += d; if (t >= 1) { th[j].on = 0; continue; } const float u = 1 - t, w = u * u * (t < 0.1f ? t * 10 : 1); const float y = (sin_u(th[j].g1) + 0.45f * sin_u(th[j].g2)) * w; th[j].g1 += th[j].i1; th[j].g2 += th[j].i2; VL[i] += y * gl; VR[i] += y * gr; }
		}
		th[j].ph = ph; th[j].t = t; th[j].dur = d;
	}
}
/* two sines and one law: which of them gets through is decided sample by sample */
static struct { u32 a, b, ia, ib; float e, k, at, pl, pr; int law; } lw[3]; static svs lf[2]; static float ldc[2], ldo[2];
static void lw_on(float m, float v) { static const float I[7] = {0.5f, 0.75f, 1.0062f, 1.25f, 1.5f, 1.618f, 2.01f}; const int j = vn++ % 3; const float f = mtof(m), x = cl(P[VOX][1], 0, 0.999f) * 7; lw[j].ia = inc_hz(f); lw[j].ib = inc_hz(f * I[((int)x + var[VOX]) % 7]); lw[j].e = v * 0.75f; lw[j].at = 0; lw[j].k = decay_k(1.9f); lw[j].law = (int)(P[VOX][0] * 5.99f); lw[j].pl = 0.85f - 0.25f * j; lw[j].pr = 0.35f + 0.25f * j; }
static void lw_run(const float *p)
{
	svc c; sv_set(&c, 300 * ex2(p[3] * 4.2f), 1.0f); const float lean = 0.15f + 1.1f * p[2]; float bl[N] = {0}, br[N] = {0};
	for (int j = 0; j < 3; j++) {
		if (lw[j].e < 1e-4f) continue;
		float e = lw[j].e, at = lw[j].at; const int law = lw[j].law;
		for (int i = 0; i < N; i++) {
			at += (1 - at) * 0.01f; const float g = e * at, a = sin_u(lw[j].a) * g, b = sin_u(lw[j].b) * g * lean; float y; lw[j].a += lw[j].ia; lw[j].b += lw[j].ib; e *= lw[j].k;
			switch (law) {
			case 0: y = a < b ? a : b; break;
			case 1: y = ab(a - b); break;
			case 2: y = a * b * 3 + a * 0.2f; break;
			case 3: { const float d = ab(b) + 0.02f; const float q = a / d; int n = (int)q; if (q < n) n--; y = (a - n * d) * 2 - d; break; }
			case 4: y = (float)((int32_t)(a * 32767) & (int32_t)(b * 32767)) * (1.0f / 32767); break;
			default: y = (float)((int32_t)(a * 32767) ^ (int32_t)(b * 32767)) * (0.8f / 32767); break;
			}
			bl[i] += y * lw[j].pl; br[i] += y * lw[j].pr;
		}
		lw[j].e = e; lw[j].at = at;
	}
	for (int i = 0; i < N; i++) { const float a = sv_lp(&lf[0], &c, bl[i], 0), b = sv_lp(&lf[1], &c, br[i], 0); ldo[0] = a - ldc[0] + 0.988f * ldo[0]; ldc[0] = a; ldo[1] = b - ldc[1] + 0.988f * ldo[1]; ldc[1] = b; VL[i] += ldo[0]; VR[i] += ldo[1]; }
}

/* ================================================================ HITS */
/* plain: a dark thump, a soft snare, a small hat */
static struct { float e[4], k; u32 ph; float f; svs s, h; } dr;
static void dr_hit(int l, float v, int who) { (void)who; dr.e[l] = v; if (l == 0) { dr.f = 1; } }
static void dr_run(const float *p)
{
	(void)p; svc cs, ch; sv_set(&cs, 950, 0.7f); sv_set(&ch, 4300, 0.6f);
	if (dr.e[0] + dr.e[1] + dr.e[2] + dr.e[3] < 1e-4f) return;
	for (int i = 0; i < N; i++) { dr.f *= 0.9985f; dr.ph += inc_hz(47 + 95 * dr.f * dr.f); dr.e[0] *= 0.99962f; dr.e[1] *= 0.99925f; dr.e[2] *= 0.9975f; dr.e[3] *= 0.9998f; dr.k += (dr.e[0] - dr.k) * 0.02f; float b, h; const float n = rb(); sv_lp(&dr.s, &cs, n * (dr.e[1] * dr.e[1] + dr.e[3] * 0.08f), &b); sv_lp(&dr.h, &ch, n * dr.e[2] * dr.e[2], &h); const float y = sin_u(dr.ph) * dr.k * 0.9f; HL[i] += y + b * 0.9f + h * 0.35f; HR[i] += y + b * 0.8f + h * 0.55f; }
}
/* shrapnel: a drum is a handful of tiny sines thrown at once */
#define GN 18
static struct { u32 ph, inc; int32_t di; float a, da, g, pl, pr; } gr[GN]; static int grn;
static struct { short left; float t, gap, mul, f, fm, g, gm, len; } sw[4];
static void grain(float f, float ms, float g, float slide, float pan) { int j = -1; for (int i = 0; i < GN; i++) if (gr[(grn + i) % GN].a >= 1 || gr[(grn + i) % GN].da == 0) { j = (grn + i) % GN; break; } if (j < 0) return; grn = j + 1; const float n = ms * 0.001f * SR; gr[j].ph = 0; gr[j].inc = inc_hz(f); gr[j].di = (int32_t)(f * 178956.97f * (ex2(slide) - 1) / n); gr[j].a = 0; gr[j].da = 1 / n; gr[j].g = g; gr[j].pl = 0.7f - 0.5f * pan; gr[j].pr = 0.7f + 0.5f * pan; }
static void sh_hit(int l, float v, int who)
{
	const float *p = P[HIT], cr_ = p[0], w = ex2(0.7f - 1.7f * p[1]); (void)who; const float s = hf(l, var[HIT], 1), s2 = hf(l, var[HIT], 2);
	static const float F0[4] = {92, 330, 2300, 210}, G0[4] = {0.95f, 0.42f, 0.16f, 0.5f}, L0[4] = {5.0f, 1.6f, 0.55f, 3.0f};
	sw[l].left = 1 + (int)(cr_ * (l == 0 ? 7 : l == 1 ? 13 : l == 2 ? 6 : 17)); sw[l].t = 0; sw[l].gap = (l == 3 ? 60 : 3 + 9 * cr_ * (0.5f + s)); sw[l].mul = l == 3 ? 0.86f : 1.10f + 0.16f * s2; sw[l].f = F0[l] * w * (0.75f + 0.6f * s); sw[l].fm = l == 0 ? 0.90f : l == 3 ? 0.95f : 1; sw[l].g = v * G0[l] * (1 - 0.35f * cr_); sw[l].gm = l == 3 ? 1.03f : 0.86f + 0.08f * s; sw[l].len = L0[l] * (3.5f + 30 * p[3] * p[3] + 8 * p[3]);
}
static void sh_run(const float *p)
{
	const float sl = (p[2] - 0.5f) * 5;
	for (int l = 0; l < 4; l++) if (sw[l].left) { sw[l].t -= 2; for (int q = 0; q < 2 && sw[l].left && sw[l].t <= 0; q++) { const float sprd = l == 0 ? 0.12f : l == 2 ? 0.9f : 1.3f; grain(sw[l].f * ex2(rb() * sprd * (0.25f + p[0])), sw[l].len * (0.7f + 0.6f * rf()), sw[l].g * (0.7f + 0.3f * rf()), l == 0 && sl > -1 ? sl * 0.3f - 0.8f : sl, l == 0 ? 0 : rb()); sw[l].t += sw[l].gap; sw[l].gap *= sw[l].mul; sw[l].f *= sw[l].fm; sw[l].g *= sw[l].gm; sw[l].left--; } }
	for (int j = 0; j < GN; j++) { if (gr[j].da == 0 || gr[j].a >= 1) continue; u32 ph = gr[j].ph, inc = gr[j].inc; float a = gr[j].a; const float da = gr[j].da, l = gr[j].g * gr[j].pl * 4, r = gr[j].g * gr[j].pr * 4; for (int i = 0; i < N && a < 1; i++) { const float w = a * (1 - a), y = sin_u(ph) * w * (1.35f - a * 0.7f); HL[i] += y * l; HR[i] += y * r; ph += inc; inc += gr[j].di; a += da; } gr[j].ph = ph; gr[j].inc = inc; gr[j].a = a; }
}
/* crumbs: the kit is cut out of what the harbor has just played */
#define CB 16384
static int16_t cap[CB]; static u32 cw; static u32 ons[4]; static int onn;
static struct { u32 pos; int32_t st; float a, da, g, lp, lk; int on; } cm[4]; static float cth, ctf; static u32 ctp;
static void cm_hit(int l, float v, int who)
{
	const float *p = P[HIT]; (void)who; static const float S[4] = {0.24f, 0.62f, 2.6f, 1.0f}, LN[4] = {150, 95, 34, 420}, K[4] = {0.10f, 0.35f, 0.8f, 0.3f};
	const float sp_ = S[l] * ex2((p[1] - 0.5f) * 2.4f + (var[HIT] == 3 ? 0 : (hf(l, var[HIT], 5) - 0.5f) * 1.8f)), ms = LN[l] * ex2((p[2] - 0.4f) * 2.6f); const int back = l == 3 || rf() < p[3]; const float n = ms * 0.001f * SR;
	u32 at = ons[(onn - 1 - (int)(p[0] * 3.99f)) & 3] + 60 + (u32)(hf(l, var[HIT], 4) * 900); u32 age = cw - at; const float need = n * (back ? 0.1f : sp_ > 1 ? sp_ : 0) + 100; if (age < need || age > CB - n - 400) age = (u32)cl(need + 1200 * p[0], 200, 15000);
	if (back) { at = cw - age + (u32)(n * sp_ * 0.5f); if (cw - at > CB) at = cw - 200; } else at = cw - age;
	cm[l].pos = (at & (CB - 1)) << 18; cm[l].st = (int32_t)(sp_ * 262144.0f) * (back ? -1 : 1); cm[l].a = 0; cm[l].da = 1 / n; cm[l].g = v * (l == 2 ? 2.0f : l == 3 ? 2.0f : l == 0 ? 3.2f : 2.6f); cm[l].lk = K[l]; cm[l].on = 1;
	if (l == 0) { cth = v * 0.55f; ctf = 1; }
}
static void cm_cap(void) { for (int i = 0; i < N; i++) cap[(cw + i) & (CB - 1)] = (int16_t)(cl((VL[i] + VR[i]) * 0.6f, -1, 1) * 32000); cw += N; }
static void cm_run(const float *p)
{
	(void)p;
	for (int l = 0; l < 4; l++) { if (!cm[l].on) continue; float a = cm[l].a, lp = cm[l].lp; u32 pos = cm[l].pos; const float da = cm[l].da, g = cm[l].g * (1.0f / 32000), pr = l == 1 ? 0.6f : l == 2 ? 1.1f : 0.85f, pl = 1.7f - pr; for (int i = 0; i < N; i++) { const u32 k = pos >> 18; const float f = (pos & 0x3ffff) * (1.0f / 262144), x = cap[k] + (cap[(k + 1) & (CB - 1)] - cap[k]) * f; const float w = l == 3 ? a * a * (a > 0.96f ? (1 - a) * 25 : 1) : (a < 0.04f ? a * 25 : 1) * (1 - a) * (1 - a); lp += (x * w - lp) * cm[l].lk; HL[i] += lp * g * pl; HR[i] += lp * g * pr; pos += (u32)cm[l].st; a += da; if (a >= 1) { cm[l].on = 0; break; } } cm[l].a = a; cm[l].lp = lp; cm[l].pos = pos; }
	if (cth > 1e-4f) for (int i = 0; i < N; i++) { ctf *= 0.998f; ctp += inc_hz(45 + 60 * ctf); cth *= 0.9995f; const float y = sin_u(ctp) * cth * (1 - ctf * ctf * ctf); HL[i] += y; HR[i] += y; }
}
/* one falling line, f = f0 / (1 + t/T)^2, is a crack in lake ice and a whistler from lightning */
typedef struct { u32 ph, inc; float t, T, hi, lo, e, k, at, pl, pr, nz; int32_t di; short wait; } fall;
static void fall_run(fall *f, float *l, float *r)
{
	if (f->wait > 0) { f->wait--; return; } if (f->e < 2e-4f) return;
	u32 ph = f->ph; float e = f->e, at = f->at;
	for (int b = 0; b < 3; b++) { f->t += 16 / SR; const float q = 1 + f->t / f->T; const float hz = f->lo + f->hi / (q * q); const u32 to = inc_hz(hz > 9000 ? 9000 : hz); f->di = ((int32_t)to - (int32_t)f->inc) / 16; const int32_t nz = (int32_t)(rb() * f->nz); for (int i = b * 16; i < b * 16 + 16; i++) { at += (1 - at) * 0.03f; const float y = sin_u(ph) * e * at; l[i] += y * f->pl; r[i] += y * f->pr; f->inc += (u32)f->di; ph += f->inc + (u32)nz; e *= f->k; } }
	f->ph = ph; f->e = e; f->at = at;
}
static void fall_set(fall *f, float T, float hi, float lo, float g, float sec, float pan, int wait) { f->ph = 0; f->t = 0; f->T = T; f->hi = hi; f->lo = lo; f->inc = inc_hz(hi + lo > 9000 ? 9000 : hi + lo); f->e = g; f->at = 0; f->k = decay_k(sec); f->pl = 0.7f - 0.5f * pan; f->pr = 0.7f + 0.5f * pan; f->wait = (short)wait; f->nz = 0; }
static fall ic[7]; static int icn; static float ibe; static u32 ibp;
static void ic_hit(int l, float v, int who)
{
	const float *p = P[HIT]; (void)who; const float T = (l == 2 ? 0.006f : l == 1 ? 0.012f : 0.022f) * ex2(p[0] * 3.4f), th_ = ex2(-1.6f * p[1]) * (0.8f + 0.5f * hf(l, var[HIT], 3)), hi = (l == 2 ? 6200 : l == 1 ? 4200 : 2600) * th_, lo = (l == 0 ? 52 : l == 1 ? 120 : 260) * (0.5f + 0.5f * th_); const int n = 1 + (int)(p[2] * 3.4f);
	for (int i = 0; i < n; i++) { const float g = v * 0.42f * ex2(-1.1f * i) * (l == 2 ? 0.5f : 1); fall_set(&ic[icn++ % 7], T * (1 + 1.3f * i), hi * ex2(-0.5f * i), lo, g, 0.10f + T * 9 * (1 + i), rb() * 0.9f, i ? (int)(i * (95 + 90 * hf(l, var[HIT], 6)) + rf() * 20) : 0); }
	if (l == 0 || l == 3) ibe = v * p[3] * 0.8f;
}
static void ic_run(const float *p) { (void)p; for (int i = 0; i < 7; i++) fall_run(&ic[i], HL, HR); if (ibe > 2e-4f) { static float sm; for (int i = 0; i < N; i++) { ibp += inc_hz(43); ibe *= 0.99985f; sm += (ibe - sm) * 0.004f; const float y = sin_u(ibp) * sm; HL[i] += y; HR[i] += y; } } }

/* ================================================================ AIR */
/* bubbles: rain and brooks are drops of air ringing under water, each a sine that rises (van den Doel) */
static struct { u32 ph, inc; int32_t di; float e, k, pl, pr; } bu[14]; static int bun; static float bug, but, buq; static int bur; static float buf_;
static void bub(float f, float g, const float *p) { const int j = bun++ % 14; const float r = 3 / f, d = 0.13f / r + 0.0072f / (r * ex2(0.5f * (r < 1e-3f ? -9.97f : r < 2e-3f ? -9 : r < 4e-3f ? -8 : r < 8e-3f ? -7 : r < 1.6e-2f ? -6 : -5))); if (p[3] > 0.01f) { float best = f, bd = 99; for (int i = 0; i < 5; i++) for (int o = 0; o < 4; o++) { const float c = mtof(chord(i) + 12 * o), dd = ab(c / f - 1); if (dd < bd) { bd = dd; best = c; } } f = mix(f, best, cl(p[3] * 1.4f, 0, 1)); } const float dm = mix(d, d * 0.3f, p[3]); bu[j].ph = 0; bu[j].inc = inc_hz(f); bu[j].di = (int32_t)(f * 178956.97f * d * 0.42f * p[2] * p[2] / SR); bu[j].e = g; bu[j].k = 1 - dm / SR; const float pan = rb() * 0.45f; bu[j].pl = 0.6f - pan; bu[j].pr = 0.6f + pan; }
static void bu_run(const float *p)
{
	but += DT; const float tide = 0.5f + 0.5f * sin_u(tu(but * 0.071f)) ; if (but > 1000) but = 0;
	static const float W[7][4] = {{0.45f, 0.25f, 0.02f, 0.5f}, {0.7f, 0.5f, 0.6f, 0.85f}, {1.3f, 1.6f, 0.0f, 1}, {1, 1, 0.08f, 1.14f}, {1.5f, 0.6f, 0.35f, 1.3f}, {0.6f, 1.8f, 0.15f, 1.05f}, {2.0f, 0.8f, 0.3f, 0.75f}}; const float *w = W[var[AIR]];      /* cave, gutter, rain on a pond, brook, bottle, tank, glass */
	const float rate = 0.7f * w[1] * ex2(p[0] * 6.6f) * (0.25f + 1.1f * tide * tide), top = 3400 * w[0] * ex2(-3.1f * p[1]);
	bug += rate * DT; while (bug > 0) { bug -= -0.69f * 1.44f * (ex2(-rf() * 0.0f) * 0 - 1) * (0.05f + 1.9f * rf()); const float u = rf(), f = top * (0.22f + 0.78f * u * u), g = 0.30f * (0.35f + 0.65f * rf()) * (1.35f - 0.7f * u) * ex2(-2.7f * p[0]); bub(f, g, p); if (rf() < w[2] * (0.6f + p[1])) { bur = 3 + (rnd() >> 8) % 6; buf_ = f * (w[3] > 1 ? 0.6f : 1.5f); buq = 0; } }
	if (bur) { buq -= DT; if (buq <= 0) { bub(buf_, 0.30f * ex2(-1.8f * p[0]), p); buf_ *= w[3] * (0.95f + 0.10f * rf()); buq = 0.05f + 0.06f * rf(); bur--; } }
	for (int j = 0; j < 14; j++) { if (bu[j].e < 2e-4f) continue; u32 ph = bu[j].ph, inc = bu[j].inc; float e = bu[j].e; for (int i = 0; i < N; i++) { const float y = sin_u(ph) * e; AL[i] += y * bu[j].pl; AR[i] += y * bu[j].pr; ph += inc; inc += (u32)bu[j].di; e *= bu[j].k; } bu[j].ph = ph; bu[j].inc = inc; bu[j].e = e; }
}
/* creak: a rope pulled over wood sticks, gives, and sticks again */
static struct { float roll, x, th, amp, hand; svs s[3]; svc c[3]; int left; } ck;
static void ck_run(const float *p)
{
	ck.roll += DT * (0.045f + 0.35f * p[1] * p[1]); if (ck.roll > 1) ck.roll -= 1; ck.hand += (rb() - ck.hand) * 0.012f;
	const float sw_ = sin_u(tu(ck.roll)) + ck.hand * (0.8f + 1.6f * p[3]), v = cl(sw_ > 0.2f ? (sw_ - 0.2f) * 1.1f : sw_ < -0.5f ? (-sw_ - 0.5f) * 1.3f : 0, 0, 1), base = 150 * ex2(1.7f * (1 - p[2]) + (var[AIR] == 3 ? 0 : hf(var[AIR], 2, 2) * 1.8f - 0.9f)) * (sw_ > 0 ? 1 : 1.31f);
	sv_set(&ck.c[0], base * (1 + 0.45f * v), 0.050f); sv_set(&ck.c[1], base * 2.32f * (1 + 0.6f * v), 0.045f); sv_set(&ck.c[2], base * 4.9f, 0.10f);
	const float spd = v * v * mix(150, 9, p[0]) / SR;
	for (int i = 0; i < N; i++) {
		ck.x += spd; if (ck.x > ck.th) { ck.amp = 0.028f + 0.055f * ck.th * (0.4f + 0.6f * p[0]); ck.x = 0; ck.th = 1 + (0.25f + p[3] * 1.4f) * rb() * rf(); if (ck.th < 0.12f) ck.th = 0.12f; ck.left = 22; }
		float ex = 0; if (ck.left) { ck.left--; ex = ck.amp * sin_u((u32)(ck.left * 97612893u)); }
		float a, b, c; sv_lp(&ck.s[0], &ck.c[0], ex, &a); sv_lp(&ck.s[1], &ck.c[1], ex, &b); sv_lp(&ck.s[2], &ck.c[2], ex, &c); AL[i] += a * 1.5f + b * 0.9f + c * 0.25f; AR[i] += a * 1.3f + b * 0.5f + c * 0.45f;
	}
}
/* the sky: lightning heard from space. Long falls, and at dawn short rises */
static fall sk[5]; static struct { u32 ph; float t, len, f0, f1, g, pl, pr; } dw[4]; static int skn, dwn; static float skt, dwt;
static void sk_run(const float *p)
{
	const float T = 0.16f * ex2(3.6f * p[0]) * (var[AIR] == 3 ? 1 : 0.5f + 1.1f * hf(var[AIR], 1, 31)), up = ex2(1.4f * p[3] - 0.7f) * (var[AIR] == 3 ? 1 : 0.6f + 0.9f * hf(var[AIR], 2, 31)), hook = var[AIR] == 3 ? 1 : hf(var[AIR], 3, 31) * 2.6f - 1.3f;
	if ((skt -= DT) <= 0) { skt = (0.35f + 1.3f * rf()) * 4.6f * ex2(-2.9f * p[1]) * (0.5f + T); fall *f = &sk[skn++ % 5]; fall_set(f, T * (0.7f + 0.6f * rf()), 5200 * up * (0.55f + 0.45f * rf()), 170 * up, 0.09f + 0.10f * rf(), T * 9 + 0.4f, rb(), 0); f->nz = 5.0e7f; if (rf() < 0.35f) { fall *g = &sk[skn++ % 5]; *g = *f; g->T *= 1.9f; g->k = decay_k(T * 15); g->e *= 0.6f; g->wait = (short)(T * 260); } }
	if (p[2] > 0.02f && (dwt -= DT) <= 0) { dwt = (0.06f + 0.6f * rf() * rf()) * ex2(1.8f - 2.6f * p[2]); if (rf() < 0.12f) dwt += 1.6f; const int j = dwn++ & 3; dw[j].t = 0; dw[j].len = 0.10f + 0.22f * rf(); dw[j].f0 = up * (380 + 420 * rf()); dw[j].f1 = dw[j].f0 * (1 + hook * (0.5f + 0.9f * rf()) * (hook < 0 ? 0.55f : 1)); dw[j].g = 0.05f + 0.07f * rf(); const float pn = rb() * 0.6f; dw[j].pl = 0.6f - pn; dw[j].pr = 0.6f + pn; }
	for (int i = 0; i < 5; i++) fall_run(&sk[i], AL, AR);
	for (int j = 0; j < 4; j++) if (dw[j].t < dw[j].len) { const float u = dw[j].t / dw[j].len, hz = dw[j].f0 + (dw[j].f1 - dw[j].f0) * u * u; const u32 inc = inc_hz(hz); u32 ph = dw[j].ph; const float g0 = 4 * u * (1 - u) * dw[j].g, u1 = cl(u + DT / dw[j].len, 0, 1), dg = (4 * u1 * (1 - u1) * dw[j].g - g0) / N; float g = g0; for (int i = 0; i < N; i++) { const float y = sin_u(ph) * g; AL[i] += y * dw[j].pl; AR[i] += y * dw[j].pr; ph += inc; g += dg; } dw[j].ph = ph; dw[j].t += DT; }
}
/* dissolve: the chord's own notes, each shaken until it is wind, and back */
static struct { u32 ph[5]; float tide[5], b[5], f[5]; svs s[2]; } ds;
static void ds_run(const float *p)
{
	svc c; sv_set(&c, 480 + 2400 * p[2], 1.2f); float bl[N] = {0}, br[N] = {0};
	for (int j = 0; j < 5; j++) {
		ds.tide[j] += DT * (0.018f + 0.30f * p[1] * p[1]) * (1 + 0.31f * j); if (ds.tide[j] > 1) ds.tide[j] -= 1; ds.b[j] += DT * (0.4f + 9 * p[3]) * (1 + 0.23f * j); if (ds.b[j] > 1) ds.b[j] -= 1;
		static const signed char VO[7][5] = {{0, 1, 5, 6, 8}, {0, 1, 3, 13, 15}, {8, 9, 10, 12, 14}, {0, 1, 2, 11, 12}, {0, 9, 11, 13, 14}, {0, 1, 8, 9, 17}, {0, 2, 11, 14, 16}}; const int vo = VO[var[AIR]][j];
		const float hz = mtof(chord(vo & 7) + 12 * (vo >> 3) + 12 * (int)(p[2] * 1.99f)); if (ds.f[j] == 0) ds.f[j] = hz; ds.f[j] += (hz - ds.f[j]) * 0.004f;
		const float tk = sin_u(tu(ds.tide[j])), am = cl(p[0] * 1.35f - 0.30f + (0.30f + 0.4f * p[1]) * tk, 0, 1), sh = am * am * am * 0.42f, rip = 1 - p[3] * (0.5f + 0.5f * sin_u(tu(ds.b[j]))), g = 0.115f * (j == 0 ? 1.3f : 1 - 0.1f * j) * rip * cl(0.62f - 0.6f * tk, 0.03f, 1.1f) * (1 + am * 0.8f), pan = (j & 1 ? 0.3f : -0.3f) * (j > 0), l = g * (1 - pan), r = g * (1 + pan);
		u32 ph = ds.ph[j]; const u32 inc = inc_hz(ds.f[j]); const float q = sh * 0.5f; for (int i = 0; i < N; i++) { ph += inc + (u32)(int32_t)((float)(int32_t)rnd() * q); const float y = sin_u(ph); bl[i] += y * l; br[i] += y * r; } ds.ph[j] = ph;
	}
	for (int i = 0; i < N; i++) { AL[i] += sv_lp(&ds.s[0], &c, bl[i], 0); AR[i] += sv_lp(&ds.s[1], &c, br[i], 0); }
}
/* the pond: the same neurons as the rhythm's, run at the speed of sound */
static struct { neuron n[3]; float g[3], gt[3], left[3], on; int k[3], who; float wait; svs s[2]; float y[3]; } po;
static void po_on(void) { ZERO(po); for (int i = 0; i < 3; i++) po.n[i].v = -60, po.n[i].u = -13; po.wait = 0.15f; }
static void po_call(int j) { po.k[j] = 1 + (int)(rf() * rf() * 6); po.left[j] = 0.06f + 0.34f * rf() * rf(); po.gt[j] = 0.6f + 0.4f * rf(); }
static void po_run(const float *p)
{
	float a, b, c, d; nu_kind(p[1], &a, &b, &c, &d); if (d < 1.5f) d = 1.5f;
	if ((po.wait -= DT) <= 0) { po.who = (po.who + 1 + (rnd() >> 9) % 2) % 3; po_call(po.who); po.wait = (rf() < 0.72f ? 0.5f + 1.3f * rf() : 2.2f + 3.2f * rf()) * ex2(1.4f - 3.6f * p[3]); }
	const float dt = 0.36f * ex2(-2.0f * p[2]); svc lp; sv_set(&lp, 380 + 1500 * (1 - p[2]), 0.45f);
	float bl[N] = {0}, br[N] = {0};
	for (int j = 0; j < 3; j++) {
		if (po.k[j]) { if ((po.left[j] -= DT) <= 0) { if (po.gt[j] > 0) { po.gt[j] = 0; po.left[j] = 0.07f + 0.16f * rf(); po.k[j]--; } else { po.gt[j] = 0.6f + 0.4f * rf(); po.left[j] = 0.06f + 0.30f * rf() * rf(); } } }
		po.g[j] += (po.gt[j] - po.g[j]) * (po.gt[j] > 0 ? 0.05f : 0.035f); if (po.g[j] < 0.002f) { po.n[j].g = 0; continue; }
		const float mul = var[AIR] == 3 ? 1 + 0.27f * (j - 1) : ex2(2.4f * hf(j, var[AIR], 1) - 1.4f), h = dt * mul * (0.62f + 0.55f * po.g[j]), I = 4 + 14 * p[0] * po.g[j] * po.g[j] - 9 * (po.n[(j + 1) % 3].g + po.n[(j + 2) % 3].g), g = po.g[j] * po.g[j] * 0.016f, l = g * (1.2f - 0.4f * j), r = g * (0.4f + 0.4f * j); neuron n = po.n[j]; float y = po.y[j];
		n.g *= 1 - 0.0035f * h * N; for (int i = 0; i < N; i++) { if (nu_go(&n, I, h, a, b, c, d)) n.g += 0.10f; y += (n.v + 62 - y) * 0.35f; bl[i] += y * l; br[i] += y * r; } if (n.g > 1.5f) n.g = 1.5f; po.n[j] = n; po.y[j] = y;
	}
	for (int i = 0; i < N; i++) { float x, y; sv_lp(&po.s[0], &lp, bl[i], &x); sv_lp(&po.s[1], &lp, br[i], &y); AL[i] += x; AR[i] += y; }
}

/* ================================================================ FX */
#define TB 16384
static int16_t tape[TB]; static u32 tw_; static float xs[8];
static inline float tr(u32 i) { return tape[i & (TB - 1)] * (1.0f / 26000); }
static inline void tput(u32 i, float x) { tape[i & (TB - 1)] = (int16_t)(soft(x) * 26000); }
/* one bit of the tape's address turned over: pieces of time change places, or run backwards, or repeat */

static void xo_run(float *l, float *r, const float *p)
{
	const int b = 12 - (int)(p[1] * 7.99f), kind = (int)(p[0] * 4.99f); u32 M, D; int e;
	switch (kind) { case 0: M = 1u << b; D = 2u << b; e = b; break; case 1: M = (1u << b) - 1; D = 1u << b; e = b; break; case 2: M = 3u << (b - 1); D = 2u << b; e = b - 1; break; case 3: M = (2u << b) - 1; M ^= 1u << (b - 1); D = 2u << b; e = b - 1; break; default: M = 3u << (b - 1); D = 0; e = b + 1; break; }
	if (kind != 4 && var[FX]) M ^= (u32)(var[FX] & 3) << (b - (kind == 1 ? 2 : 1)), e = b - 2 > 3 ? b - 2 : 3; const u32 bl = 1u << e, W = bl > 256 ? 64 : bl >> 2; const float iw = 1.0f / W, wet = p[2], fb = p[3] * 0.85f;
	for (int i = 0; i < N; i++) { const u32 n = tw_++; const u32 at = kind == 4 ? n & ~M : (n ^ M) - D; const u32 q = kind == 4 ? n & ((1u << (b - 1)) - 1) : n & (bl - 1), lim = kind == 4 ? 1u << (b - 1) : bl; const u32 dd = q < lim - q ? q : lim - q; const float in = (l[i] + r[i]) * 0.5f, x = tr(at) * (dd < W ? dd * iw : 1); xs[0] += (x - xs[0]) * 0.55f; tput(n, in + xs[0] * fb); l[i] += (xs[0] * 1.25f - l[i]) * wet; r[i] += (xs[0] * 1.25f - r[i]) * wet; }
}
/* wavesets (Wishart): cut where the wave crosses zero; say each piece again, leave some out, or put a sine in its place */
#define WS 1500
static struct { int16_t b[3][WS]; int rec, ply, rdy, n, len[3], rep, reps, omit; float pk[3], last, pkp, s, pos; } ws;
static void ws_on(void) { ZERO(ws); ws.ply = 1; ws.rdy = -1; ws.rec = 0; ws.len[1] = 100; }
static void ws_run(float *l, float *r, const float *p)
{
	const int mn = (int)(30 * ex2(p[3] * 5.3f)), reps = 1 + (int)(p[0] * p[0] * 11.99f); const float sn_ = p[1], isn = 1 - sn_;
	for (int i = 0; i < N; i++) {
		const float in = cl((l[i] + r[i]) * 0.5f, -1, 1); if (ws.n < WS) ws.b[ws.rec][ws.n++] = (int16_t)(in * 32000); if (ab(in) > ws.pkp) ws.pkp = ab(in);
		if ((ws.last < 0 && in >= 0 && ws.n >= mn) || ws.n >= WS) { ws.len[ws.rec] = ws.n; ws.pk[ws.rec] = ws.pkp; const int was = ws.rdy; ws.rdy = ws.rec; ws.rec = was >= 0 ? was : 3 - ws.ply - ws.rdy; ws.n = 0; ws.pkp = 0; }
		ws.last = in;
		if (ws.pos >= ws.len[ws.ply]) { ws.pos = 0; if (++ws.rep >= ws.reps && ws.rdy >= 0) { const int o = ws.ply; ws.ply = ws.rdy; ws.rdy = -1; if (ws.rec == ws.ply) ws.rec = o; ws.rep = 0; ws.reps = reps; ws.omit = rf() < p[2] * 0.8f; } }
		float y = 0; const int vr = var[FX], odd = ws.rep & 1;
		if (!ws.omit) { const int at = (int)ws.pos, bk = vr == 0 || (vr == 4 && odd) ? ws.len[ws.ply] - 1 - at : at; const float u = ws.b[ws.ply][bk] * (1.0f / 32000); y = u * isn; if (sn_ > 0.01f) y += sin_u(tu(ws.pos / ws.len[ws.ply])) * ws.pk[ws.ply] * sn_ * 0.8f; if (vr == 2) y *= 1.0f / (1 + ws.rep); }
		ws.pos += vr == 1 ? 0.5f : vr == 5 && odd ? 2 : vr == 6 ? 1.5f : 1;
		ws.s += (y - ws.s) * 0.6f; l[i] = ws.s; r[i] = ws.s;
	}
}
/* the echo that walks away: every repeat moves by so many hertz, so it leaves the harmonic series */
static struct { float x[8][2], y[8][2], d; u32 ph; float lp, dl; } wk;
static inline float ap(int k, float a, float x) { const float y = a * (x + wk.y[k][1]) - wk.x[k][1]; wk.x[k][1] = wk.x[k][0]; wk.x[k][0] = x; wk.y[k][1] = wk.y[k][0]; wk.y[k][0] = y; return y; }
static void wk_run(float *l, float *r, const float *p)
{
	static const float DV[5] = {1, 2, 3, 4, 6}; static const float MI[7] = {1, 1, 0, 0.35f, 0, 1, 0.5f}, SL[7] = {0.3f, 1, 0.3f, 1, 3, 3, 6}; const float mi = MI[var[FX]], s = (p[0] - 0.5f) * 2, hz = (s * s * s * 150 + s * 6) * SL[var[FX]], fb = p[1] * 0.97f; float dl = stepms * 0.001f * SR * DV[(int)(p[2] * 4.99f)]; while (dl > TB - 200) dl *= 0.5f; wk.dl += (dl - wk.dl) * 0.02f; const u32 inc = inc_hz(hz); const float lk = 0.75f - 0.62f * p[3];
	for (int i = 0; i < N; i++) {
		const u32 D = (u32)wk.dl; const float f = wk.dl - D, x = tr(tw_ - D) * (1 - f) + tr(tw_ - D - 1) * f; wk.lp += (x - wk.lp) * lk; float a = wk.lp, b = wk.d; wk.d = wk.lp;
		a = ap(3, 0.99749940f, ap(2, 0.97659788f, ap(1, 0.87621849f, ap(0, 0.47940086f, a)))); b = ap(7, 0.99059917f, ap(6, 0.94534970f, ap(5, 0.73302893f, ap(4, 0.16175850f, b))));
		wk.ph += inc; const float si = sin_u(wk.ph), co_ = sin_u(wk.ph + 0x40000000u), up = b * co_ - a * si, dn = b * co_ + a * si; tput(tw_++, (l[i] + r[i]) * 0.5f + up * fb); l[i] = l[i] * 0.8f + up * 0.85f; r[i] = r[i] * 0.8f + mix(up, dn, mi) * 0.85f;
	}
}
/* collapse and heal, put on everything: an accent breaks the sound, and it mends */
static struct { float c, hc, h[2], g, gt, gc, w; int n; svs s[2]; } cx;
static void cx_poke(float v) { const int ev = 1 + (int)((1 - P[FX][3]) * 7.99f); if (cx.n++ % ev == 0) cx.c = cl(1 - P[FX][0] * (0.6f + 0.5f * v) * 1.15f, 0, 1); }
static void cx_run(float *l, float *r, const float *p)
{
	cx.c += (1 - cx.c) * (DT / (0.07f * ex2(5 * p[1]))); static const float BO[7] = {-1, 0.5f, 1, 0, 2, 3, 5}; const float bo = BO[var[FX]], iv = (1 - cx.c) * (bo == 0 ? 1 : bo < 0 ? ((int)((1 - cx.c) * 4) & 1 ? 1 : 0.15f) : 0.5f + 0.5f * sin_u(tu(0.25f + cx.c * bo - (int)(cx.c * bo)))), kd = p[2], hold = 1 + iv * iv * 52 * cl(1.5f - kd * 1.6f, 0, 1), q = ex2(11 - 9.2f * iv * cl(1.4f - ab(kd - 0.5f) * 2.6f, 0, 1)), qi = 1 / q, drop = iv * cl(kd * 1.7f - 0.5f, 0, 1); svc lp; sv_set(&lp, 7500 - 5600 * iv, 0.9f);
	for (int i = 0; i < N; i++) { if ((cx.hc += 1) >= hold) { cx.hc -= hold; cx.h[0] = (int)(l[i] * q + (l[i] > 0 ? 0.5f : -0.5f)) * qi; cx.h[1] = (int)(r[i] * q + (r[i] > 0 ? 0.5f : -0.5f)) * qi; } if ((cx.gc -= 1) <= 0) { cx.gc = 90 + 900 * rf(); cx.gt = rf() < drop ? 0 : 1; } cx.g += (cx.gt - cx.g) * 0.03f; cx.w += ((iv > 0.02f ? 1 : 0) - cx.w) * 0.015f; l[i] += (sv_lp(&cx.s[0], &lp, cx.h[0], 0) * cx.g - l[i]) * cx.w; r[i] += (sv_lp(&cx.s[1], &lp, cx.h[1], 0) * cx.g - r[i]) * cx.w; }
}
/* undertow: what is loud goes under, what is quiet comes up; and a line that cannot move faster than so much */
static struct { float e, y[2], sq, sb, sb2; int n; } ud;
static void ud_run(float *l, float *r, const float *p)
{
	static const float TH[7] = {0.06f, 0.10f, 0.22f, 0.16f, 0.16f, 0.10f, 0.30f}; static const signed char DVV[7] = {1, 2, 1, 1, 2, 3, 4};
	const float rel = 0.0002f * ex2(5 * p[2]), s = p[1] < 0.02f ? 4 : 0.35f * ex2(-7.0f * p[1]), T = TH[var[FX]], sub = p[3] * 1.1f; const int dv = DVV[var[FX]];
	for (int i = 0; i < N; i++) {
		const float m = (l[i] + r[i]) * 0.5f, a = ab(m); ud.e += (a - ud.e) * (a > ud.e ? 0.05f : rel); const float x = ud.e + 0.015f; float g = 1; if (p[0] > 0.01f) { g = T / x; if (g > 5) g = 5; g = 1 + (g * (g < 1 ? g : 1) - 1) * p[0]; }
		float o = 0; if (sub > 0.02f) { const int sg = ud.sb2 >= 0; ud.sb2 += (m - ud.sb2) * 0.09f; if (sg == 0 && ud.sb2 >= 0 && ++ud.n >= dv) { ud.n = 0; ud.sq = -ud.sq; } if (ud.sq == 0) ud.sq = 1; ud.sb += (ud.sq * ud.e - ud.sb) * 0.05f; o = ud.sb * sub; }
		float *c[2] = {l, r}; for (int k = 0; k < 2; k++) { float d = c[k][i] * g + o - ud.y[k]; ud.y[k] += d > s ? s : d < -s ? -s : d; c[k][i] = ud.y[k]; }
	}
}

/* ================================================================ the tables */
typedef struct { void (*on)(void); void (*run)(const float *); } mrun;
typedef struct { void (*on)(void); float (*next)(int); } mnote;
typedef struct { void (*play)(float, float); void (*run)(const float *); } mvox;
typedef struct { void (*play)(int, float, int); void (*run)(const float *); } mhit;
typedef struct { void (*on)(void); void (*run)(float *, float *, const float *); void (*poke)(float); } mfx;
static const mrun RT[] = {{0, 0}, {0, pl_run}, {0, sl_run}, {ff_on, ff_run}, {sp_on, sp_run}, {st_on, st_run}, {nr_on, nr_run}, {er_on, er_run}};
static const mnote NT[] = {{0, 0}, {0, plain_next}, {0, fly_next}, {cr_on, cr_next}, {0, in_next}, {0, nm_next}, {hb_on, hb_next}};
static const mvox VT[] = {{0, 0}, {pk_on, pk_run}, {sc_on, sc_run}, {za_on, za_run}, {co_on, co_run}, {th_on, th_run}, {lw_on, lw_run}};
static const mhit HT[] = {{0, 0}, {dr_hit, dr_run}, {sh_hit, sh_run}, {cm_hit, cm_run}, {ic_hit, ic_run}};
static const mrun AT[] = {{0, 0}, {0, bu_run}, {0, ck_run}, {0, sk_run}, {0, ds_run}, {po_on, po_run}};
static const mfx XT[] = {{0, 0, 0}, {0, xo_run, 0}, {ws_on, ws_run, 0}, {0, wk_run, 0}, {0, cx_run, cx_poke}, {0, ud_run, 0}};
int lab_ram(int s, int m)
{
	static const int RB[SLOTS][8] = {{0, 0, 0, sizeof ff, sizeof sp, sizeof st, sizeof nr, sizeof er}, {0, 0, 0, sizeof cr, 4, 4, sizeof hb}, {0, sizeof pk, sizeof sc, sizeof za + sizeof zf, sizeof co, sizeof th, sizeof lw + 32}, {0, sizeof dr, sizeof gr + sizeof sw, sizeof cap + sizeof cm + 32, sizeof ic}, {0, sizeof bu, sizeof ck, sizeof sk + sizeof dw, sizeof ds, sizeof po}, {0, sizeof tape + 32, sizeof ws, sizeof tape + sizeof wk, sizeof cx, sizeof ud}};
	return RB[s][m];
}
#include "rigs.h"

/* ================================================================ running */
static void note(int who, float vel, float midi) { const int v = G.mod[VOX]; if (!v || !G.mod[NOTE]) return; if (midi < 0) midi = NT[(int)G.mod[NOTE]].next(who); if (midi < 0) return; VT[v].play(midi, vel); ons[onn++ & 3] = cw; seen |= 16; }
static void hit(int lane, float vel, int who)
{
	if (rock < 0 && G.star > FX && lane < 3) { if (rock == -1 && (rnd() & 256)) vel *= 0.35f; if (rock <= -2 && lane != 1) return; if (rock == -3 && (rnd() & 0x300)) return; }
	if (G.nmask >> lane & 1) note(who, vel, -1);
	if ((G.hmask >> lane & 1) && G.mod[HIT] && !(rock <= -2 && G.star > FX)) { HT[(int)G.mod[HIT]].play(lane, vel, who); seen |= 1 << lane; }
	if (lane == 4) return;
	if (lane == 3) seen |= 8;
	if ((lane == 3 || lane == 0) && G.mod[FX] && XT[(int)G.mod[FX]].poke) XT[(int)G.mod[FX]].poke(vel);
}
void lab_hit(void) { hit(3, 1, 0); hit(1, 0.9f, 2); hit(0, 0.95f, 0); }
/* the space the SP-1 has already: an echo and a small room */
static int16_t eb[24576]; static u32 ew; static float elp, ehp; static float rv[4][1900]; static int rp[4]; static float rl[4]; static float dcx[2], dcy[2], lim_e, lim_g = 1;
static void clear(void)
{
	lim_e = 0; lim_g = 1;
	ZERO(EV); ZERO(pk); ZERO(sc); ZERO(za); ZERO(zf); ZERO(co); ZERO(th); ZERO(lw); ZERO(lf); ZERO(ldc); ZERO(ldo); ZERO(dr); ZERO(gr); ZERO(sw); ZERO(cap); ZERO(cm); ZERO(ic); ZERO(bu); ZERO(ck); ZERO(sk); ZERO(dw); ZERO(ds); ZERO(po); ZERO(tape); ZERO(xs); ZERO(wk); ZERO(cx); ZERO(ud); ZERO(eb); ZERO(rv); ZERO(rl); cx.c = 1; cx.g = cx.gt = 1; cth = ibe = 0; skt = dwt = 0.3f; bug = 0; bur = 0; but = 2; stepf = 0; stepn = -1; nidx = vn = 0; cdeg = 0; ck.th = 1; ck.roll = 0.02f; wk.dl = 4000; elp = ehp = 0; ds.tide[1] = 0.3f; ds.tide[2] = 0.6f; ds.tide[3] = 0.8f; ds.tide[4] = 0.45f; ws_on();
}
void lab_seed(u32 s) { rs = s | 1; }
void lab_init(void) { for (int i = 0; i < 1026; i++) { double x = (double)(i & 1023) / 1024.0 * 6.283185307179586; if (x > 3.141592653589793) x -= 6.283185307179586; double t = x, s = x; for (int k = 1; k < 12; k++) { t *= -x * x / ((2 * k) * (2 * k + 1)); s += t; } sn[i] = (float)s; } lab_load(0); }
static void starts(int s) { if (s == RHY && RT[(int)G.mod[RHY]].on) RT[(int)G.mod[RHY]].on(); if (s == NOTE && NT[(int)G.mod[NOTE]].on) NT[(int)G.mod[NOTE]].on(); if (s == AIR && AT[(int)G.mod[AIR]].on) AT[(int)G.mod[AIR]].on(); if (s == FX && XT[(int)G.mod[FX]].on) XT[(int)G.mod[FX]].on(); }
/* where the four faders go */
static void aim(void)
{
	for (int s = 0; s < SLOTS; s++) for (int k = 0; k < 4; k++) T_[s][k] = G.p[s][k];
	levT[0] = G.lv; levT[1] = G.lh; levT[2] = G.la;
	if (G.star <= FX) { for (int k = 0; k < 4; k++) T_[(int)G.star][k] = fad[k]; return; }
	/* a mix: down is out, then each fader goes further into its own part, and leans on a neighbour */
	float in[4]; for (int k = 0; k < 4; k++) in[k] = cl(fad[k] * 7, 0, 1);
	levT[0] = G.lv * in[0] * (0.75f + 0.35f * fad[0]); levT[1] = G.lh * in[1] * (0.7f + 0.4f * fad[1]); levT[2] = G.la * in[2] * (0.55f + 0.75f * fad[2]) * (rock < 0 ? 1.25f : 1);
	T_[VOX][0] = fad[0]; T_[NOTE][0] = cl(G.p[NOTE][0] + 0.5f * (fad[0] - 0.5f), 0, 1); T_[NOTE][1] = cl(G.p[NOTE][1] + 0.4f * (fad[0] - 0.5f), 0, 1);
	T_[RHY][0] = fad[1]; T_[HIT][0] = cl(G.p[HIT][0] + 0.7f * (fad[1] - 0.5f), 0, 1); T_[HIT][3] = cl(G.p[HIT][3] + 0.5f * (fad[3] - 0.5f), 0, 1);
	T_[AIR][0] = fad[2]; T_[AIR][1] = cl(G.p[AIR][1] + 0.5f * (fad[2] - 0.5f), 0, 1); T_[NOTE][2] = cl(G.p[NOTE][2] + 0.35f * (fad[2] - 0.5f), 0, 1);
	T_[FX][0] = G.mod[FX] == 3 ? 0.5f + 0.5f * fad[3] : fad[3]; if (G.mod[FX] == 1) { T_[FX][2] = in[3] * 0.85f; T_[FX][0] = G.p[FX][0]; T_[FX][1] = fad[3] * 0.75f; } if (G.mod[FX] == 2) T_[FX][1] = fad[3]; if (G.mod[FX] == 3) T_[FX][1] = fad[3] * 0.95f; if (G.mod[FX] == 5) T_[FX][1] = fad[3] * 0.8f;
	T_[VOX][1] = cl(G.p[VOX][1] + 0.4f * (fad[3] - 0.5f), 0, 1);
}
void lab_load(int id)
{
	if (id < 0 || id >= NRIG) id = 0; G = rig_of(id); rock = 0; bypass = 0; for (int i = 0; i < SLOTS; i++) var[i] = 3; if (G.star <= FX) for (int k = 0; k < 4; k++) fad[k] = G.p[(int)G.star][k]; else for (int k = 0; k < 4; k++) fad[k] = G.f[k];
	clear(); aim(); for (int s = 0; s < SLOTS; s++) for (int k = 0; k < 4; k++) P[s][k] = T_[s][k]; for (int k = 0; k < 3; k++) lev[k] = levT[k]; for (int s = 0; s < SLOTS; s++) starts(s);
}
void lab_fader(int i, float v) { fad[i] = cl(v, 0, 1); aim(); }
void lab_rock(int n)
{
	rock = n;
	if (G.star <= FX) { var[(int)G.star] = n + 3; starts(G.star); aim(); return; }
	const int u = n > 0 ? n + 3 : 3, was = var[RHY]; var[RHY] = var[HIT] = var[VOX] = var[NOTE] = u; var[AIR] = n < 0 ? n + 3 : 3;
	if (u != was) { starts(RHY); starts(NOTE); } aim();
}
/* each part's own level, so that any can stand in for another */
static const float LVV[7] = {0, 0.95f, 1.6f, 2.0f, 0.55f, 1.35f, 1.6f}, LVH[5] = {0, 0.75f, 1.15f, 1.6f, 1.0f}, LVA[6] = {0, 0.9f, 0.55f, 0.48f, 0.26f, 0.85f};
void lab_key(float bpm, int root, int scale, int prog) { G.bpm = bpm; G.root = root; G.scale = scale; G.prog = prog; }
void lab_pick(int s, int m) { static const unsigned char HM[8] = {0, 7, 15, 9, 15, 13, 13, 7}, NM[8] = {0, 16, 2, 2, 3, 2, 3, 8}; G.mod[s] = m; if (s == RHY) { G.hmask = HM[m]; G.nmask = NM[m]; } if (s == VOX) G.lv = LVV[m]; if (s == HIT) G.lh = LVH[m]; if (s == AIR) G.la = LVA[m]; if (s == FX) G.gain = G.gain > 1.3f ? 1.3f : G.gain; for (int k = 0; k < 4; k++) G.p[s][k] = DEF[s][m][k]; if (s == NOTE) nidx = 0; aim(); starts(s); }
int lab_get(int s) { return G.mod[s]; }
void lab_bypass(int on) { bypass = on; }
int lab_seen(void) { const int s = seen; seen = 0; return s; }
void lab_block(float *l, float *r)
{
	MARK(99, 1);
	for (int s = 0; s < SLOTS; s++) for (int k = 0; k < 4; k++) P[s][k] += (T_[s][k] - P[s][k]) * 0.05f;
	for (int i = 0; i < N; i++) VL[i] = VR[i] = HL[i] = HR[i] = AL[i] = AR[i] = 0;
	const float sps = G.bpm * (4.0f / 60) * (rock < 0 && G.star > FX ? (rock == -1 ? 0.75f : 0.5f) : 1); stepms = 1000 / sps; stepf += sps * DT; newstep = 0; if (stepf >= 1 || stepn < 0) { if (stepn >= 0) stepf -= 1; stepn++; newstep = 1; if (stepn % 64 == 0) cdeg = PROG[(int)G.prog][(stepn >> 6) & 3]; }
	for (int i = 0; i < 24; i++) if (EV[i].t && --EV[i].t == 0) { if (EV[i].midi >= 0) note(0, EV[i].vel, EV[i].midi); else hit(EV[i].lane, EV[i].vel, EV[i].who); }
	MARK(RHY, 1); if (G.mod[RHY]) RT[(int)G.mod[RHY]].run(P[RHY]); MARK(RHY, 0);
	MARK(VOX, 1); if (G.mod[VOX]) VT[(int)G.mod[VOX]].run(P[VOX]); MARK(VOX, 0);
	MARK(AIR, 1); if (G.mod[AIR]) AT[(int)G.mod[AIR]].run(P[AIR]); MARK(AIR, 0);
	MARK(HIT, 1); if (G.mod[HIT] == 3) cm_cap(); if (G.mod[HIT]) HT[(int)G.mod[HIT]].run(P[HIT]); MARK(HIT, 0);
	for (int k = 0; k < 3; k++) lev[k] += (levT[k] - lev[k]) * 0.05f;
	for (int i = 0; i < N; i++) { l[i] = VL[i] * lev[0] + HL[i] * lev[1] + AL[i] * lev[2]; r[i] = VR[i] * lev[0] + HR[i] * lev[1] + AR[i] * lev[2]; }
	MARK(FX, 1); if (G.mod[FX] && !bypass) XT[(int)G.mod[FX]].run(l, r, P[FX]); MARK(FX, 0);
	float pk2 = 0; const u32 ed = (u32)cl(stepms * 3 * 0.001f * SR, 2000, 24000); static const short RD[4] = {1103, 1327, 1559, 1801};
	for (int i = 0; i < N; i++) {
		const float in = (l[i] + r[i]) * 0.5f; const float e = eb[(ew + 24576 - ed) % 24576] * (1.0f / 26000); elp += (e - elp) * 0.28f; eb[ew] = (int16_t)(soft(in * G.echo + elp * 0.48f) * 26000); if (++ew >= 24576) ew = 0;
		float x[4], s = 0; for (int k = 0; k < 4; k++) { x[k] = rv[k][rp[k]]; rl[k] += (x[k] - rl[k]) * 0.42f; s += rl[k]; } s *= 0.5f; const float ri = (in + elp * 0.5f) * G.room * 0.5f; for (int k = 0; k < 4; k++) { rv[k][rp[k]] = ri + (rl[k] - s) * 0.86f; if (++rp[k] >= RD[k]) rp[k] = 0; }
		const float a = l[i] + elp * 0.75f + (rl[0] - rl[2]) * 0.8f, b = r[i] + elp * 0.6f + (rl[1] - rl[3]) * 0.8f; dcy[0] = a - dcx[0] + 0.996f * dcy[0]; dcx[0] = a; dcy[1] = b - dcx[1] + 0.996f * dcy[1]; dcx[1] = b; l[i] = dcy[0] * G.gain; r[i] = dcy[1] * G.gain; const float q = ab(l[i]) + ab(r[i]); if (q > pk2) pk2 = q;
	}
	lim_e = pk2 > lim_e ? pk2 : lim_e * 0.996f; const float t = lim_e > 1.0f ? 1.0f / lim_e : 1; for (int i = 0; i < N; i++) { lim_g += (t - lim_g) * 0.02f; l[i] = soft(l[i] * lim_g); r[i] = soft(r[i] * lim_g); }
	MARK(99, 0);
}

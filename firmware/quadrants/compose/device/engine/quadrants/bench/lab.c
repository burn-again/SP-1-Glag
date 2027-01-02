/* SPDX-License-Identifier: MIT */
#include "lab.h"
#ifndef NOTED
#define NOTED(c, m, v, s)
#endif
#ifndef MARK
#define MARK(slot, on)
#endif
/* ---------------------------------------------------------------- maths */
#ifdef CX_DEVICE
#include "../compose/cx_sin.h"
#else
static float sn[1026];
#endif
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
HOT static float ex2(float x) { x = cl(x, -30, 30); int i = (int)x; if (x < i) i--; const float f = x - i; union { u32 u; float f; } v; v.u = (u32)(i + 127) << 23; return v.f * (1 + f * (0.695976f + f * (0.224941f + f * 0.079083f))); }
#ifdef LAB_TIGHT
static float tune_(float m);
#else
#define tune_(m) (m)
#endif
static float mtof(float m) { m = tune_(m); return 440.0f * ex2((m - 69) * (1.0f / 12)); }
static inline u32 inc_hz(float f) { return (u32)(int32_t)(f * 178956.97f); }
static float decay_k(float sec) { return ex2(-9.966f / (sec * SR)); }        /* to -60 dB */
static inline float soft(float x) { x = cl(x, -1.5f, 1.5f); return x * (1 - x * x * 0.148148f); }
typedef struct { float a, b; } svs;
typedef struct { float a1, a2, a3, k; } svc;
static void sv_set(svc *c, float f, float q) { const float x = 3.14159265f * cl(f, 15, 9000) / SR, x2 = x * x, g = x * (1 + x2 * (0.3333f + x2 * 0.1333f)); c->k = q; c->a1 = 1 / (1 + g * (g + q)); c->a2 = g * c->a1; c->a3 = g * c->a2; }
static inline float sv_lp(svs *s, const svc *c, float x, float *bp) { const float v3 = x - s->b, v1 = c->a1 * s->a + c->a2 * v3, v2 = s->b + c->a2 * s->a + c->a3 * v3; s->a = 2 * v1 - s->a; s->b = 2 * v2 - s->b; if (bp) *bp = v1; return v2; }
#ifndef LAB_LIBC                                                /* (LAB_LIBC: someone else brings these) */
void *memset(void *d, int c, __SIZE_TYPE__ n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, __SIZE_TYPE__ n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#else
#include <string.h>
#endif
#define ZERO(x) memset(&(x), 0, sizeof(x))

/* ---------------------------------------------------------------- the bench */
typedef struct { signed char mod[SLOTS]; signed char star; float bpm; signed char root, scale, prog; unsigned char hmask, nmask; float lv, lh, la, echo, room; float p[SLOTS][4]; float f[4], gain;
	float st[4][9], ev[2][5], tm[4], l2; signed char ck[4], dl[4], dv[SLOTS], ak, oc[2], mute; } rig;
static rig G;
static float P[SLOTS][4], T_[SLOTS][4], fad[4], lev[4], levT[4];
static int var[SLOTS], rock, seen, bypass;
static float BU[4][2][N];                                       /* the voice, its answer, the hits, the air */
static float *VL = BU[0][0], *VR = BU[0][1], *const HL = BU[2][0], *const HR = BU[2][1], *const AL = BU[3][0], *const AR = BU[3][1];
static const float *VP = P[VOX]; static int VV = 3;             /* the faders and the deal of the voice that is at work */
#define MIXED (G.star == SLOTS)
#include "chords.h"

/* events that come later (the echo of a note, a late step) */
static struct { short t; signed char lane, who; float vel, midi, len; } EV[40];
static void hit(int lane, float vel, int who);
static void note(int who, float vel, float midi);
static void sing(int w, float vel, float midi, float steps);
static void later(float ms, int lane, float vel, int who, int midi) { for (int i = 0; i < 40; i++) if (!EV[i].t) { EV[i].t = (short)(ms * 0.5f) + 1; EV[i].lane = lane; EV[i].vel = vel; EV[i].who = who; EV[i].midi = midi; EV[i].len = 0; return; } }
static void later_n(float ms, int w, float vel, float midi, float steps) { for (int i = 0; i < 40; i++) if (!EV[i].t) { EV[i].t = (short)(ms * 0.5f) + 1; EV[i].lane = 9; EV[i].vel = vel; EV[i].who = w; EV[i].midi = midi; EV[i].len = steps; return; } }

static float stepf; static int stepn, newstep; static float stepms;

static float P_T[4];                                           /* pauses, ghosts, late, kit turns */
static struct { short i; float v; } pend[160]; static int npend;
#include "env.h"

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
	/* startled after so many rounds, sooner if they were all together */
	if (fired & 1) ff.sync++; if (c >= ff.n - 1) ff.sync += 2; if (p[3] > 0.02f && c >= (ff.n + 1) / 2 - 1) { if (ff.sync > 3 + (int)((1 - p[3]) * 17)) { ff.sync = 0; hit(3, 0.8f, 0); for (int i = 0; i < ff.n; i++) { ff.ph[i] = -0.4f - rf() * (1.2f + 1.6f * p[3]); ff.d[i] = rb(); } } } 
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
	if (!newstep) return; const int s = (stepn + (var[RHY] - 3) * 4) & 31, hole = (stepn & 63) > 57 - (int)(p[2] * 24); const float late = (stepn & 1) ? p[3] * 0.42f * stepms : (stepn & 3) == 2 ? p[3] * 0.30f * stepms : 0; const int thin = p[1] > 0.02f && (s & 15) && hf(stepn & 31, 9, var[RHY]) < p[1] * 0.75f;
	if (!(stepn & 1) && !hole && hf(stepn & 31, 4, var[RHY]) >= p[1] * 0.8f) hit(4, (s & 7) == 0 ? 0.85f : 0.6f, stepn >> 1);
	if (p[0] > 0.02f && !hole && !thin) { if (K[s] && p[0] > 0.10f) later(late, 0, K[s] * 0.1f, 0, -1); if (S_[s] && p[0] > 0.35f) later(late, 1, S_[s] * 0.1f, 5, -1); if (H[s] && (p[0] > 0.6f || H[s] > 4)) later(late, 2, H[s] * 0.1f, s & 7, -1); }
	if ((stepn & 127) == 0 || (p[0] > 0.5f && (stepn & 63) == 58)) hit(3, 0.75f, 0);
}
/* a slow, sparse clock with rests, for held things */
static void sl_run(const float *p) { static const signed char AT4[7][4] = {{0, 16, 99, 99}, {0, 10, 20, 99}, {0, 3, 16, 22}, {0, 6, 12, 20}, {0, 5, 10, 24}, {0, 8, 14, 26}, {0, 3, 6, 18}}; if (!newstep) return; const int s = stepn & 31; for (int i = 0; i < 4; i++) if (s == AT4[var[RHY]][i] && hf(stepn >> 5, i, 17) >= p[0] * (i ? 0.95f : 0.5f)) later(p[1] * 1.5f * stepms * rf(), 1, i ? 0.6f : 0.85f, i, -1); if (s == 0) hit(0, 0.8f, 0); if (s == 0 && (stepn & 32)) hit(3, 0.8f, 0); if (p[2] > 0.05f && (s == 18 || s == 27) && rf() < p[2]) hit(0, 0.45f + 0.3f * p[2], 0); if (p[3] > 0.05f && (s & 3) == 2 && rf() < p[3]) hit(2, 0.25f + 0.25f * rf(), s & 7); }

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
	if ((i & 3) == 0 && rf() < p[0]) later_n(20, 1, 0.75f, (deg2m(in_fold(inf_s((i >> 2) * k), r) - SC[cs_][0] + cdeg)), 0);
	const float m = deg2m(d + cdeg);
	if (rf() < p[2]) { float t = 0; for (int o = 3; o > -4; o--) for (int k = 4; k >= 0; k -= 2) { t = deg2m(o * SC[cs_][0] + k + cdeg); if (t < m - 1) { later_n(stepms * (1.5f + (i % 3) * 0.5f), 1, 0.42f, t, 0); return m; } } }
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

#include "tunes.h"
#include "beats.h"

/* ================================================================ VOICES */
static int vn;
/* plain: a soft two-sine pluck, standing in for what the SP-1 has already */
static struct { env en; u32 ph, inc; float m, i; float pl, pr; } pk[6];
static void pk_on(float m, float v) { const int i = vn++ % 6; pk[i].inc = inc_hz(mtof(m)); en_on(&pk[i].en, v * 0.5f); pk[i].m = m; pk[i].pl = i & 1 ? 0.8f : 0.6f; pk[i].pr = i & 1 ? 0.6f : 0.8f; }
static void pk_run(const float *p) { const float bi = (0.2f + 2.0f * p[0]) * 6.0e8f, sb = p[1] * 0.7f, wd = 0.8f * p[2], hd = p[3] * 0.5f; for (int j = 0; j < 6; j++) { if (RESTS(pk[j])) continue; RAMP(pk[j], cl(0.67f + (72 - pk[j].m) * 0.022f, 0.3f, 3)) u32 ph = pk[j].ph; const float s = j & 1 ? wd : -wd, gl = 0.7f - 0.6f * s, gr = 0.7f + 0.6f * s, bn = bi; for (int i = 0; i < N; i++) { e += de; const float q = sin_u(ph), y = (sin_u(ph + (u32)(int32_t)(q * e * bn)) + sb * sin_u(ph >> 1) + hd * e * sin_u(3u * ph)) * e; VL[i] += y * gl; VR[i] += y * gr; ph += pk[j].inc; } pk[j].ph = ph; } }
/* scanned string (Verplank, Mathews, Shaw): a loop of 32 weights on springs swings slowly; its shape is the wave */
#define SM 32
static struct { env en; float x[SM + 1], o[SM + 1], v[SM]; u32 ph, inc; float amp, ag, pl, pr; } sc[3]; static float skk[SM];
static void sc_on(float m, float v)
{
	const int j = vn++ % 3; const float w = mix(9, 1.6f, VP[2]); const float at = hf(vn, VV, 2) * SM;
	sc[j].inc = inc_hz(mtof(m)); sc[j].pl = 0.85f - 0.25f * j; sc[j].pr = 0.35f + 0.25f * j; sc[j].amp = 1; en_on(&sc[j].en, 1);
	float mean = 0, b[SM];
	for (int i = 0; i < SM; i++) { float d = ab(i - at); if (d > SM / 2) d = SM - d; b[i] = d < w ? (1 - d / w) * (1 - d / w) : 0; mean += b[i]; }
	mean *= 1.0f / SM; for (int i = 0; i < SM; i++) { sc[j].v[i] *= 0.3f; sc[j].v[i] += (b[i] - mean) * v * 0.075f * (1 + 2.2f * VP[0]) * (0.6f + 0.5f * VP[2]); }
}
static void sc_run(const float *p)
{
	const float k = 0.004f * ex2(p[0] * 6.0f), c = 0.0006f + 0.004f * p[0], d = 0.0016f * ex2((p[1]) * 4.5f), dd = 0.006f + 0.05f * p[1], tw = p[3] * p[3] * 5.0e8f;
	{ static int skw; for (int q = 0; q < 4; q++) { skw = (skw + 1) & 31; skk[skw] = VV == 3 ? 1 : 1.5f * hf(skw >> (VV & 1), VV, 21) * hf(skw, VV, 22) * 2 + 0.08f; } }
	for (int j = 0; j < 3; j++) {
		if (RESTS(sc[j]) || (sc[j].amp < 1e-4f && EC[ctx].s < 0.01f)) { sc[j].en.st = 0; sc[j].en.o = sc[j].en.v = 0; continue; } RAMP(sc[j], 1) sc[j].ag += (mix(1, cl(0.22f / (sc[j].amp + 0.004f), 1, 14), EC[ctx].s) - sc[j].ag) * 0.02f;
		float *x = sc[j].x, *v = sc[j].v, *o = sc[j].o, pk_ = 0;
		for (int i = 0; i <= SM; i++) o[i] = x[i];
		float a0 = x[SM - 1], v0 = v[SM - 1];
		for (int i = 0; i < SM; i++) { const float xi = x[i], xn = i == SM - 1 ? o[0] : x[i + 1], vi = v[i], vn_ = i == SM - 1 ? v0 : v[i + 1]; v[i] = vi + k * skk[i] * (a0 + xn - 2 * xi) - c * xi - d * vi + dd * (v0 + vn_ - 2 * vi); a0 = xi; v0 = vi; }
		for (int i = 0; i < SM; i++) { x[i] = o[i] + v[i]; const float q = ab(x[i]) + ab(v[i]) * 4; if (q > pk_) pk_ = q; }
		x[SM] = x[0]; sc[j].amp = pk_;
		u32 ph = sc[j].ph; const u32 inc = sc[j].inc; float t = 0; const float gl = sc[j].pl * 0.75f * sc[j].ag, gr = sc[j].pr * 0.75f * sc[j].ag;
		for (int i = 0; i < N; i++, t += 1.0f / N) {
			const u32 q = tw > 1 ? ph + (u32)(int32_t)(sin_u(ph) * tw) : ph; const u32 n = q >> 27; const float f = (q & 0x7ffffffu) * (1.0f / 134217728.0f);
			const float a = o[n] + (o[n + 1] - o[n]) * f, b = x[n] + (x[n + 1] - x[n]) * f, y = (a + (b - a) * t) * e; e += de;
			VL[i] += y * gl; VR[i] += y * gr; ph += inc;
		}
		sc[j].ph = ph;
	}
}
/* zaps: one sine whose phase is a parabola: all harmonics equally loud, never a peak (Schroeder) */
static struct { env en; u32 ph, inc; float M, tw, a, pl, pr; } za[4]; static svs zf[2];
static void za_on(float m, float v) { const int j = vn++ % 4; za[j].inc = inc_hz(mtof(m)); en_on(&za[j].en, v * 0.42f); za[j].pl = 0.4f + 0.15f * j; za[j].pr = 0.85f - 0.15f * j; }
static void za_run(const float *p)
{
	const float bw = 260 * ex2(p[0] * 4.1f), slow = ex2(-6.5f * p[1]), sw = cl(p[1] * 3 - 0.9f, 0, 1); static const float TW[7] = {0, 0.15f, 0.5f, 0.3f, 0.7f, 0.85f, 1}; const float tw = cl(TW[VV] + p[2], 0, 1); svc c; sv_set(&c, 700 + bw * 0.9f, 1.2f);
	float bl[N] = {0}, br[N] = {0};
	for (int j = 0; j < 4; j++) {
		if (RESTS(za[j])) continue; RAMP(za[j], (0.35f + 5.5f * p[3] * p[3]) * 0.98f)
		u32 ph = za[j].ph; const u32 inc = (u32)(za[j].inc * slow); const float f = inc * (1.0f / 178956.97f); float M = za[j].M, t = za[j].tw, a = za[j].a;
		for (int i = 0; i < N; i++) {
			const u32 o = ph; ph += inc; if (ph < o || M == 0) { M = 2 * (int)(bw / f * 0.5f + 1); if (M > 6000) M = 6000; t = tw; }
			const float x = ph * (1.0f / 4294967296.0f), q = M * x * (1 - t + (2 * t - 1) * x * 0.5f); a += (1 - a) * 0.006f;
			const float w = sw > 0 ? mix(1, x < 0.02f ? x * 50 : (1.0204f * (1 - x)) * (1 - x) * 1.4f, sw) : 1;
			const float y = sin_u((u32)(int32_t)((q - (int)q) * 16777216.0f) * 256u + 0x40000000u) * e * a * w; e += de; bl[i] += y * za[j].pl; br[i] += y * za[j].pr;
		}
		za[j].ph = ph; za[j].M = M; za[j].tw = t; za[j].a = a;
	}
	for (int i = 0; i < N; i++) { VL[i] += sv_lp(&zf[0], &c, bl[i], 0); VR[i] += sv_lp(&zf[1], &c, br[i], 0); }
}
/* coherence, light: six oscillators fall apart on every note, and haul each other back into step (Kuramoto) */
static struct { env en; u32 ph[6]; float f[2], coh, hold, held[2], hc, a; float det[6]; svs f_[2]; int t; } co;
static void co_on(float m, float v) { const int g = vn++ & 1; if (vn < 3) co.f[0] = co.f[1] = mtof(m); co.f[g] = mtof(m); { static const float V[7] = {0.5f, 0.75f, 1.5f, 0, 1.3333f, 2, 1.0082f}; if (VV != 3) { co.f[0] = mtof(m); co.f[1] = co.f[0] * V[VV]; } } co.coh = 0; en_on(&co.en, v * 0.8f); if (co.det[0] == 0) for (int i = 0; i < 6; i++) { co.det[i] = (i % 3 - 1) * 0.9f + rb() * 0.3f; co.ph[i] = rnd(); } }
static void co_run(const float *p)
{
	const float heal = 0.10f * ex2(p[0] * 5.2f); co.coh += (1 - co.coh) * (DT / heal); if (RESTS(co)) return; RAMP(co, (0.7f + heal * 0.9f) * 0.434f)
	const float c = co.coh, iv = 1 - c, wild = (6 + 170 * p[1] * p[1] + 60 * p[1]) * iv * iv + 5, pull = 0.55f * c * c * iv * 6; u32 inc[6];
	for (int g = 0; g < 2; g++) { float sx = 0, sy = 0, s[3], k[3]; for (int i = 0; i < 3; i++) { const u32 h = co.ph[g * 3 + i]; s[i] = sin_u(h); k[i] = sin_u(h + 0x40000000u); sx += k[i]; sy += s[i]; } for (int i = 0; i < 3; i++) inc[g * 3 + i] = inc_hz(co.f[g] * (1 + co.det[g * 3 + i] * wild * 0.00057779f)) + (u32)(int32_t)(pull * (sy * k[i] - sx * s[i]) * 4.7e6f); }
	svc lp; sv_set(&lp, 420 + 2600 * p[3] + 900 * iv, 1.1f); const float ed = 0.15f + 0.85f * p[3], hold = 1 + iv * iv * p[2] * 34, qz = p[2] > 0.02f ? ex2(9 - 6.4f * p[2] * iv) : 0, qi = qz > 0 ? 1 / qz : 0;
	for (int i = 0; i < N; i++) {
		float y[2]; for (int g = 0; g < 2; g++) { float s = 0; for (int k = g * 3; k < g * 3 + 3; k++) { co.ph[k] += inc[k]; const float x = (float)(int32_t)co.ph[k] * (1.0f / 2147483648.0f), q = 4 * x * (1 - ab(x)); s += q + ed * (x - q); } y[g] = s * 0.28f; }
		if ((co.hc += 1) >= hold) { co.hc -= hold; co.held[0] = y[0]; co.held[1] = y[1]; if (qz > 0) for (int g = 0; g < 2; g++) co.held[g] = (int)(co.held[g] * qz + (co.held[g] > 0 ? 0.5f : -0.5f)) * qi; }
		e += de; co.a += (e - co.a) * 0.006f; const float a = sv_lp(&co.f_[0], &lp, co.held[0], 0) * co.a, b = sv_lp(&co.f_[1], &lp, co.held[1], 0) * co.a; VL[i] += a * 0.9f + b * 0.45f; VR[i] += a * 0.45f + b * 0.9f;
	}
}
/* the throat: grains at two vowel pitches, one pair a turn. Slow it is a drip, fast it is a voice (Roads, Kaegi) */
static struct { env en; u32 ph, inc; float t, dur, vib, a, pl, pr; u32 g1, g2, i1, i2; int on; } th[3];
static void th_on(float m, float v) { const int j = vn++ % 3; th[j].inc = inc_hz(mtof(m)); en_on(&th[j].en, v * 0.8f); th[j].pl = 0.85f - 0.3f * j; th[j].pr = 0.3f + 0.3f * j; }
static void th_run(const float *p)
{
	static const float F1[6] = {310, 430, 690, 520, 330, 330}, F2[6] = {640, 800, 1080, 1650, 2050, 2050}; const float x = cl(p[1], 0, 0.999f) * 4; const int k = (int)x; const float f1 = mix(F1[k], F1[k + 1], x - k), f2 = mix(F2[k], F2[k + 1], x - k), m1 = VV == 3 ? 1 : ex2(1.5f * hf(VV, 1, 41) - 0.8f), m2 = VV == 3 ? 1 : ex2(1.6f * hf(VV, 2, 41) - 0.8f), sl = ex2(-6.2f * (1 - p[0]));
	for (int j = 0; j < 3; j++) {
		if (RESTS(th[j])) continue; RAMP(th[j], (1.1f + 1.5f * (1 - p[0])) * 0.714f)
		th[j].vib += DT * (4.4f + j * 0.7f); if (th[j].vib > 1) th[j].vib -= 1; 
		const float wob = 1 + p[3] * (0.022f * sin_u(tu(th[j].vib)) + 0.05f * rb() * p[3]); const u32 inc = (u32)(th[j].inc * sl * wob); const float per = 4294967296.0f / inc; u32 ph = th[j].ph; float t = th[j].t, d = th[j].dur; const float gl = th[j].pl, gr = th[j].pr;
		for (int i = 0; i < N; i++) {
			e += de; const u32 o = ph; ph += inc;
			if (ph < o) { const int go = rf() > p[2] * 0.8f; th[j].on = go; if (go) { d = per * 0.97f; const float mx = 0.020f * SR + 700 * (1 - p[0]); if (d > mx) d = mx; d = 1 / d; t = 0; th[j].g1 = th[j].g2 = 0; const float jt = 1 + 0.10f * p[3] * rb(); th[j].i1 = inc_hz(f1 * jt * m1); th[j].i2 = inc_hz(f2 * jt * m2); } }
			if (th[j].on) { t += d; if (t >= 1) { th[j].on = 0; continue; } const float u = 1 - t, w = u * u * (t < 0.1f ? t * 10 : 1); const float y = (sin_u(th[j].g1) + 0.45f * sin_u(th[j].g2)) * w * e; th[j].g1 += th[j].i1; th[j].g2 += th[j].i2; VL[i] += y * gl; VR[i] += y * gr; }
		}
		th[j].ph = ph; th[j].t = t; th[j].dur = d;
	}
}
/* two sines and one law: which of them gets through is decided sample by sample (the combiners of KISE) */
static struct { env en; u32 a, b, ia, ib; float at, pl, pr; int law; } lw[3]; static svs lf[2]; static float ldc[2], ldo[2];
static void lw_on(float m, float v) { static const float I[7] = {0.5f, 0.75f, 1.0062f, 1.25f, 1.5f, 1.618f, 2.01f}; const int j = vn++ % 3; const float f = mtof(m), x = cl(VP[1], 0, 0.999f) * 7; lw[j].ia = inc_hz(f); lw[j].ib = inc_hz(f * I[((int)x + VV) % 7]); en_on(&lw[j].en, v * 0.75f); lw[j].law = (int)(VP[0] * 5.99f); lw[j].pl = 0.85f - 0.25f * j; lw[j].pr = 0.35f + 0.25f * j; }
static void lw_run(const float *p)
{
	svc c; sv_set(&c, 300 * ex2(p[3] * 4.2f), 1.0f); const float lean = 0.15f + 1.1f * p[2]; float bl[N] = {0}, br[N] = {0};
	for (int j = 0; j < 3; j++) {
		if (RESTS(lw[j])) continue; RAMP(lw[j], 1)
		float at = lw[j].at; const int law = lw[j].law;
		for (int i = 0; i < N; i++) {
			at += (1 - at) * 0.01f; const float g = e * at, a = sin_u(lw[j].a) * g, b = sin_u(lw[j].b) * g * lean; float y; lw[j].a += lw[j].ia; lw[j].b += lw[j].ib; e += de;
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
		lw[j].at = at;
	}
	for (int i = 0; i < N; i++) { const float a = sv_lp(&lf[0], &c, bl[i], 0), b = sv_lp(&lf[1], &c, br[i], 0); ldo[0] = a - ldc[0] + 0.988f * ldo[0]; ldc[0] = a; ldo[1] = b - ldc[1] + 0.988f * ldo[1]; ldc[1] = b; VL[i] += ldo[0]; VR[i] += ldo[1]; }
}

#include "voices2.h"
#include "voices3.h"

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

#ifdef CX_DEVICE                         /* (shared with the grains, ../texs.c: ../compose/compose.c deals it out) */
static int16_t cap[CB] __attribute__((aligned(4)));
#else
static int16_t cap[CB];
#endif
 static u32 cw; static u32 ons[4]; static int onn;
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
static void cm_cap(void) { for (int i = 0; i < N; i++) cap[(cw + i) & (CB - 1)] = (int16_t)(cl((BU[0][0][i] + BU[0][1][i] + BU[1][0][i] + BU[1][1][i]) * 0.6f, -1, 1) * 32000); cw += N; }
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

#include "drums.h"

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
	for (int j = 0; j < 14; j++) { if (bu[j].e < 2e-4f) continue; TL(2); u32 ph = bu[j].ph, inc = bu[j].inc; float e = bu[j].e; for (int i = 0; i < N; i++) { const float y = sin_u(ph) * e; AL[i] += y * bu[j].pl; AR[i] += y * bu[j].pr; ph += inc; inc += (u32)bu[j].di; e *= bu[j].k; } bu[j].ph = ph; bu[j].inc = inc; bu[j].e = e; }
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

#ifdef LAB_RAIN                                                 /* (a proposal, as air part 6: off until it is asked for) */
/* rain: pink noise, a different one on each side, darker the further off, in waves; and pats, the brighter part of it let out in short bursts.
 * There is no note in it. At 12 kHz, as the rooms are */
static struct { float a[2][3], y[2], z[2], e[2], o[2], t, g, w; } ra;
static void ra_run(const float *p)
{
	ra.t += DT * (0.023f + 0.03f * hf(var[AIR], 1, 41)); if (ra.t >= 60) ra.t -= 60; const float t2 = ra.t * 1.6f, wv = 0.5f + 0.27f * sin_u(tu(ra.t - (int)ra.t)) + 0.23f * sin_u(tu(t2 - (int)t2) + 0x50000000u); ra.w += (wv - ra.w) * 0.02f;
	const float w = 1 - p[3] * (1 - ra.w), g1 = 9.2e-6f * (0.15f + 0.85f * p[0]) * w, k = 1 - ex2(-9.0647f * 4200 * ex2(-3.6f * p[1]) * (0.7f + 0.5f * w) / 12000), kd = 0.835f - 0.08f * hf(var[AIR], 2, 41), g0 = ra.g, dg = (g1 - g0) * (2.0f / N);      /* (kd: 24 steps of it) */
	const float rate = (2 + 46 * p[2] * p[2]) * (0.4f + 0.9f * p[0]) * w * DT; u32 s = rnd(); static u32 q[N / 2]; for (int i = 0; i < N / 2; i++) { s = s * 1664525u + 1013904223u; q[i] = s ^ (s >> 15); }
	for (int c = 0; c < 2; c++) {
		if (p[2] > 0.01f && rf() < rate) { const float v = rf(); ra.e[c] += p[2] * (0.4f + v * v * 2.1f); }
		float a = ra.a[c][0], b = ra.a[c][1], y = ra.y[c], z = ra.z[c], o = ra.o[c], g = g0, *d = c ? AR : AL; const float e = ra.e[c], u = 1 + 0.25f * e, v = 0.35f * e; ra.e[c] = e * kd;
		for (int i = 0; i < N / 2; i++) { const float in = (float)(short)(c ? q[i] : q[i] >> 16); g += dg; a = 0.9965f * a + in * 0.13f; b = 0.93f * b + in * 0.42f; const float x = a + b + in * 0.5f; y += (x - y) * k; z += (y - z) * 0.045f; const float n = (u * y - z + v * (x - y)) * g; *d++ += (o + n) * 0.5f; *d++ += n; o = n; }
		ra.a[c][0] = a; ra.a[c][1] = b; ra.y[c] = y; ra.z[c] = z; ra.o[c] = o;
	}
	ra.g = g1;
}
#endif

/* ================================================================ FX */
#ifndef TB                                                       /* (a firmware that never plays the parts that use it makes it 16) */
#define TB 16384
#endif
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
#ifndef WS                                                       /* (a firmware that never plays the parts that use it makes it 16) */
#define WS 1500
#endif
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
/* the echo that walks away (the shifter of KISE): every repeat moves by so many hertz, so it leaves the harmonic series */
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
/* collapse and heal (KOGERENT), put on everything: an accent breaks the sound, and it mends */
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

#include "fx2.h"
#include "strip.h"
#include "space.h"

#ifdef LAB_TIGHT
#include "tight.h"
#define TIGHT(...) __VA_ARGS__
#else
#define TIGHT(...)
#endif
/* ================================================================ the tables */
typedef struct { void (*on)(void); void (*run)(const float *); } mrun;
typedef struct { void (*on)(void); float (*next)(int); void (*run)(const float *); } mnote;
typedef struct { void (*play)(float, float); void (*run)(const float *); } mvox;
typedef struct { void (*play)(int, float, int); void (*run)(const float *); } mhit;
typedef struct { void (*on)(void); void (*run)(float *, float *, const float *); void (*poke)(float); } mfx;
static const mrun RT[] = {{0, 0}, {0, pl_run}, {0, sl_run}, {ff_on, ff_run}, {sp_on, sp_run}, {st_on, st_run}, {nr_on, nr_run}, {er_on, er_run}, {rr_on, rr_run}, {0, od_run} TIGHT(, {0, ca_run}, {gk_on, gk_run})};
static const mnote NT[] = {{0}, {0, plain_next}, {0, fly_next}, {cr_on, cr_next}, {0, in_next}, {0, nm_next}, {hb_on, hb_next}, {cq_on, 0, cq_run}, {rp_on, 0, rp_run}, {dn_on, 0, dn_run}, {hk_on, 0, hk_run}, {ld_on, 0, ld_run}, {t3_on, 0, t3_run}, {ow_on, 0, ow_run}, {sr_on, sr_next} TIGHT(, {gn_on, 0, gn_run}, {0, 0, gc_run}, {bj_on, 0, bj_run})};
#ifdef CX_DEVICE                         /* (only who plays in one of the pieces: the others, and their memory, are left out by the linker) */
static const mvox VT[23] = {[1] = {pk_on, pk_run}, [6] = {lw_on, lw_run}, [9] = {rg_on, rg_run}, [10] = {gw_on, gw_run}, [15] = {db_on, db_run}, [16] = {gs_on, gs_run}, [21] = {ob_on, ob_run}, [22] = {rw_on, rw_run}};
static const mhit HT[7] = {[1] = {dr_hit, dr_run}, [2] = {sh_hit, sh_run}, [3] = {cm_hit, cm_run}, [5] = {kt_hit, kt_run}, [6] = {tk_hit, tk_run}};
static const mrun AT[10] = {[7] = {0, wr_run}, [8] = {0, gt_run}, [9] = {0, rh_run}};
static const mfx XT[11] = {[9] = {0, oc_run, 0}, [10] = {0, sf_run, 0}};
#else
static const mvox VT[] = {{0, 0}, {pk_on, pk_run}, {sc_on, sc_run}, {za_on, za_run}, {co_on, co_run}, {th_on, th_run}, {lw_on, lw_run}, {rb_on, rb_run}, {gd_on, gd_run}, {rg_on, rg_run}, {gw_on, gw_run}, {ub_on, ub_run}, {fl_on, fl_run}, {ep_on, ep_run}, {fp_on, fp_run}, {db_on, db_run}, {gs_on, gs_run}, {pw_on, pw_run}, {ny_on, ny_run}, {un_on, un_run}, {cf_on, cf_run} TIGHT(, {ob_on, ob_run}, {rw_on, rw_run})};
static const mhit HT[] = {{0, 0}, {dr_hit, dr_run}, {sh_hit, sh_run}, {cm_hit, cm_run}, {ic_hit, ic_run}, {kt_hit, kt_run} TIGHT(, {tk_hit, tk_run})};
static const mrun AT[] = {{0, 0}, {0, bu_run}, {0, ck_run}, {0, sk_run}, {0, ds_run}, {po_on, po_run},
#ifdef LAB_RAIN
	{0, ra_run},
#endif
	TIGHT({0, wr_run}, {0, gt_run}, {0, rh_run})
};
static const mfx XT[] = {{0, 0, 0}, {0, xo_run, 0}, {ws_on, ws_run, 0}, {0, wk_run, 0}, {0, cx_run, cx_poke}, {0, ud_run, 0}, {0, bf_run, 0}, {rf_on, rf_run, 0}, {0, sg_run, 0} TIGHT(, {0, oc_run, 0}, {0, sf_run, 0})};
#endif
#define CNT(a) ((int)(sizeof a / sizeof a[0]))
static const int COUNT[SLOTS] = {CNT(RT), CNT(NT), CNT(VT), CNT(HT), CNT(AT), CNT(XT), CNT(VT), 9 TIGHT(+ 1), 8 TIGHT(+ 1)};
#ifndef CX_DEVICE
int lab_ram(int s, int m)
{
	static const int RB[SLOTS][24] = {{0, 4, 4, sizeof ff, sizeof sp, sizeof st, sizeof nr, sizeof er, sizeof rr, 4 TIGHT(, sizeof ca, sizeof gk)}, {0, 4, 4, sizeof cr, 4, 4, sizeof hb, sizeof cq + sizeof ln, sizeof rp_, sizeof dn_, sizeof hk + sizeof ln, sizeof ld + sizeof ln, sizeof tr3, sizeof ow, sizeof sr TIGHT(, sizeof gn, 0, sizeof bj)}, {0, sizeof pk, sizeof sc, sizeof za + sizeof zf, sizeof co, sizeof th, sizeof lw + 32, sizeof rb_, sizeof gd, sizeof rg, sizeof gw, sizeof ub, sizeof fl_, sizeof ep, sizeof fp_, sizeof db_ + sizeof dbw, sizeof gs_, sizeof pw_, sizeof ny_ + sizeof nyb, sizeof un_, sizeof cf_ + sizeof cfg TIGHT(, sizeof ob + sizeof obz, sizeof rw + sizeof rwz + 4)}, {0, sizeof dr, sizeof gr + sizeof sw, sizeof cap + sizeof cm + 32, sizeof ic, sizeof DV + sizeof string_ + sizeof dline TIGHT(, sizeof tk)}, {0, sizeof bu, sizeof ck, sizeof sk + sizeof dw, sizeof ds, sizeof po TIGHT(, 32, sizeof wr, sizeof gt, sizeof rh)}, {0, sizeof tape + 32, sizeof ws, sizeof tape + sizeof wk, sizeof cx, sizeof ud, sizeof bf, sizeof rf_, sizeof sg TIGHT(, sizeof oc_, sizeof sf)}, {0}, {0, sizeof eb, sizeof eb, sizeof eb, sizeof eb, sizeof eb, sizeof eb, sizeof eb, sizeof eb TIGHT(, sizeof oe + sizeof oq)}, {0, sizeof rm, sizeof rm, sizeof rm, sizeof rm, sizeof rm, sizeof rm, sizeof rm TIGHT(, 2 * 3648 + sizeof xr)}};
	return s == ANS ? RB[VOX][m] : RB[s][m];
}
#endif
#include "rigs.h"
#include "living.h"
#include "drive.h"
/* what: 0 to 8, how many parts of that kind; 9 rigs; 10 drum sounds; 11 chords; 12 scales one can pick */
int lab_n(int what) { return what < SLOTS ? COUNT[what] : what == 9 ? NRIG : what == 10 ? 39 : what == 11 ? NHARM : 10; }

/* ================================================================ running */
static int rot; static float latems; static int crumbs(void) { return G.mod[HIT] == 3; }
static void use(int c) { ctx = c; VP = P[c ? ANS : VOX]; VV = var[c ? ANS : VOX]; VL = BU[c][0]; VR = BU[c][1]; }
static void sing_now(int w, float vel, float midi, float steps)
{
	const int c = w && G.mod[ANS], v = G.mod[c ? ANS : VOX]; if (!v || (G.mute >> c & 1)) return;
	use(c); dur_ = steps > 0 ? steps * stepms * 0.001f : 99; midi += 12 * G.oc[c]; TIGHT(midi = snap_(midi) + OCT_; if (c && midi < 28 && OCT_ < 0) midi += 12;) while (midi < 21) midi += 12; while (midi > 103) midi -= 12;
	NOTED(c, midi, vel, steps); struck_(c, vel, midi); if (!w && !(own_ & 4)) { sung_ = 1; sungv = vel; }
	VT[v].play(midi, vel); use(0); ons[onn++ & 3] = cw; seen |= c ? 32 : 16;
}
#ifdef LAB_SING_TO                                               /* (the composer: another player has the tune, or the beat) */
#define TO_SING(...) if (LAB_SING_TO(__VA_ARGS__)) return;
#define TO_HIT(...) if (LAB_HIT_TO(__VA_ARGS__)) return;
#else
#define TO_SING(...)
#define TO_HIT(...)
#endif
static void sing(int w, float vel, float midi, float steps) { if (hush > 0) return; TO_SING(w, vel, midi, steps) TIGHT(if (!w && AR_VOICE) { ar_take(vel, midi, steps); return; }) if (!w) heard_(midi); if (!w && G.ak) { an_hear(midi); if (G.ak == 4) later_n(stepms * 2, 1, vel * 0.62f, midi - 12, steps * 1.2f); } if (latems > 2 && !w) later_n(latems, w, vel, midi, steps); else sing_now(w, vel, midi, steps); }
static void note(int who, float vel, float midi) { if (!G.mod[NOTE] || (!G.mod[VOX] && midi < 0)) return; if (midi < 0) { if (!NT[(int)G.mod[NOTE]].next) return; midi = NT[(int)G.mod[NOTE]].next(who); if (midi < 0) return; } sing(0, vel, midi, 0); }
static void hit(int lane, float vel, int who)
{
	if (hush > 0) return;
	TO_HIT(lane, vel, who)
	if (rock < 0 && MIXED && lane < 3) { if (rock == -1 && (rnd() & 256)) vel *= 0.35f; if (rock <= -2 && lane != 1) return; if (rock == -3 && (rnd() & 0x300)) return; }
	if ((G.nmask >> lane & 1) && own_ != 1) note(who, vel, -1);
	TIGHT(ar_struck(lane, vel);)
	const int go = zon && lane < 4 && !(bypass & 4) ? lane_hit(lane, vel, who) : 1; if (go < 0) return;
	if (go && ((G.hmask >> lane & 1) || own_) && G.mod[HIT] && !(rock <= -2 && MIXED) && !(G.mute & 4)) {
		const int to = lane && lane < 4 ? 1 + (lane - 1 + rot) % 3 : lane; if (go == 6) kt_tuned(lane, vel, tuned_); else if (go == 7) { const signed char s = G.dl[lane]; G.dl[lane] = kin_; HT[5].play(lane, vel * kinv_, who); G.dl[lane] = s; } else HT[(int)G.mod[HIT]].play(go > 1 ? go - 2 : to, vel, who); strip_strike(); struck_(2, vel, 0); if (lane == 1) throw_ = 1; seen |= 1 << lane;
		const float gh = P_T[1]; if (gh > 0.01f && who < 30 && rf() < gh * 0.55f) { const int gl = rf() < 0.6f ? 2 : 1; later(rf() < 0.5f ? stepms * (1 + (rnd() >> 9) % 3) : 45 + 70 * rf(), gl, vel * (0.14f + 0.24f * rf()), 30, -1); }
	}
	if (lane == 4) return;
	if (lane == 3) seen |= 8;
	if ((lane == 3 || lane == 0) && G.mod[FX] && XT[(int)G.mod[FX]].poke) XT[(int)G.mod[FX]].poke(vel);
}
void lab_hit(void) { const int h = hush; hush = 0; own_ = 2; hit(3, 1, 0); hit(1, 0.9f, 2); hit(0, 0.95f, 0); own_ = 0; hush = h; }
void lab_strike(int lane) { const int h = hush, t = rot; hush = rot = 0; if (lane > 3) { own_ = 2; hit(lane & 3, 0.85f, 9); own_ = 0; hush = h; rot = t; return; } if (G.mod[HIT]) { HT[(int)G.mod[HIT]].play(lane & 3, 0.8f, 9); strip_strike(); struck_(2, 0.8f, 0); } hush = h; rot = t; }      /* one lane, to hear it */
static u32 pew; static float elp, epl, epr, rpl, rpr; static int rp[4]; static float rl[4]; static float dcx[2], dcy[2], lim_e, lim_g = 1, dryenv, sendE, sendR, dip = 1;
static void clear(void)
{
	TIGHT({ const u32 r0 = rs; tight_clear(); rs = r0; })      /* (its dice are its own: what plays without these parts comes out the same) */
	lim_e = 0; lim_g = 1; ZERO(BU);
#ifdef LAB_RAIN
	ZERO(ra); ra.w = 0.5f;
#endif
#ifdef CX_DEVICE
	ZERO(EV); ZERO(pk); ZERO(lw); ZERO(lf); ZERO(ldc); ZERO(ldo); ZERO(dr); ZERO(gr); ZERO(cap); ZERO(cm); ZERO(gd); ZERO(rg); ZERO(gw); ZERO(db_); ZERO(dbw); ZERO(gs_); ZERO(str_); ZERO(sdl); cth = 0; stepf = 0; stepn = -1; nidx = vn = 0; cdeg = 0; gd_seed(); drums_seed(); hush = rot = 0; chi = 0; chn = 0; str_[2].vca = str_[3].vca = 1;
#else
	ZERO(EV); ZERO(pk); ZERO(sc); ZERO(za); ZERO(zf); ZERO(co); ZERO(th); ZERO(lw); ZERO(lf); ZERO(ldc); ZERO(ldo); ZERO(dr); ZERO(gr); ZERO(sw); ZERO(cap); ZERO(cm); ZERO(ic); ZERO(bu); ZERO(ck); ZERO(sk); ZERO(dw); ZERO(ds); ZERO(po); ZERO(tape); ZERO(xs); ZERO(wk); ZERO(cx); ZERO(ud); ZERO(eb); ZERO(rl); cx.c = 1; cx.g = cx.gt = 1; cth = ibe = 0; skt = dwt = 0.3f; bug = 0; bur = 0; but = 2; stepf = 0; stepn = -1; nidx = vn = 0; cdeg = 0; ck.th = 1; ck.roll = 0.02f; wk.dl = 4000; elp = 0; ds.tide[1] = 0.3f; ds.tide[2] = 0.6f; ds.tide[3] = 0.8f; ds.tide[4] = 0.45f; ws_on();
	ZERO(rb_); ZERO(gd); ZERO(rg); ZERO(gw); ZERO(ub); ZERO(fl_); ZERO(ep); ZERO(fp_); ZERO(db_); ZERO(dbw); ZERO(gs_); ZERO(pw_); ZERO(ny_); ZERO(nyb); ZERO(un_); ZERO(cf_); ZERO(cfg); gd_seed(); drums_seed(); ZERO(bf); ZERO(rf_); ZERO(sg); ZERO(str_); ZERO(sdl); ZERO(ec); ec.g = ec.gt = 1; ZERO(tl); ZERO(ln); ew = pew = 0; hush = rot = 0; chi = 0; chn = 0; throw_ = 0; epl = epr = rpl = rpr = 0; dryenv = 0; dip = 1; ZERO(rp); str_[2].vca = str_[3].vca = 1;
#endif
}
void lab_seed(u32 s) { rs = s | 1; lsd = (s * 2654435761u) | 1; }
void lab_init(void) {
#ifndef CX_DEVICE
 for (int i = 0; i < 1026; i++) { double x = (double)(i & 1023) / 1024.0 * 6.283185307179586; if (x > 3.141592653589793) x -= 6.283185307179586; double t = x, s = x; for (int k = 1; k < 12; k++) { t *= -x * x / ((2 * k) * (2 * k + 1)); s += t; } sn[i] = (float)s; } 
#endif
	lab_load(0); }
static void starts(int s) { const int m = G.mod[s]; if (s == RHY && RT[m].on) RT[m].on(); if (s == NOTE) { ln.n = ln.i = 0; if (NT[m].on) NT[m].on(); } if (s == AIR && AT[m].on) AT[m].on(); if (s == FX && XT[m].on) XT[m].on(); }
/* where the four faders go */
static float SPACE = 1, gsm;
static void aim(void)
{
	SPACE = LIFEX = 1;
	for (int s = 0; s < SLOTS; s++) for (int k = 0; k < 4; k++) T_[s][k] = G.p[s][k];
	for (int b = 0; b < 4; b++) for (int k = 0; k < NK; k++) ST_[b][k] = G.st[b][k];
	const float base[4] = {G.lv, G.l2, G.lh, G.la}; for (int b = 0; b < 4; b++) levT[b] = G.mute >> b & 1 ? 0 : base[b] * 4 * G.st[b][K_LEV] * G.st[b][K_LEV];
	for (int c = 0; c < 2; c++) { const float *e = G.ev[c]; EC[c].a = DT / (e[0] < DT ? DT : e[0]); EC[c].d = -9.966f * DT / e[1]; EC[c].s = e[2]; EC[c].r = -9.966f * DT / e[3]; EC[c].gate = e[4]; }
	latems = G.tm[2] * G.tm[2] * 90;
	if (!MIXED) { for (int k = 0; k < 4; k++) T_[(int)G.star][k] = fad[k]; return; }
	/* a mix: down is out, then each fader goes further into its own part, and leans on a neighbour. Where it stands when the mix
	 * is loaded, every part is as its own faders say */
	float in[4], by[4]; const rig *g0 = &G; for (int k = 0; k < 4; k++) { in[k] = cl(fad[k] * 7, 0, 1); by[k] = fad[k] - g0->f[k]; }
	const float m0 = in[0] * (0.75f + 0.35f * fad[0]); levT[0] *= m0; levT[1] *= G.mod[AIR] || !G.mod[ANS] ? m0 : in[2] * (0.6f + 0.9f * fad[2]); levT[2] *= in[1] * (0.7f + 0.4f * fad[1]); levT[3] *= in[2] * (0.55f + 0.75f * fad[2]) * (rock < 0 ? 1.25f : 1);
#define LEAN(s, k, x) T_[s][k] = cl(T_[s][k] + (x), 0, 1)
	LEAN(VOX, 0, by[0]); LEAN(NOTE, 0, 0.5f * by[0]); LEAN(NOTE, 1, 0.4f * by[0]); LEAN(RHY, 0, by[1]); LEAN(HIT, 0, G.mod[HIT] == 5 ? 0 : 0.7f * by[1]); LEAN(HIT, 3, 0.5f * by[3]); LEAN(AIR, 0, by[2]); LEAN(AIR, 1, 0.5f * by[2]); LEAN(NOTE, 2, 0.35f * by[2]); LEAN(VOX, 1, 0.4f * by[3]); LEAN(ECHO, 1, 0.35f * by[3]); LEAN(ROOM, 1, 0.3f * by[3]);
	switch (G.mod[FX]) { case 1: LEAN(FX, 1, 0.75f * by[3]); T_[FX][2] *= in[3]; break; case 3: LEAN(FX, 0, 0.5f * by[3]); LEAN(FX, 1, 0.95f * by[3]); break; case 5: LEAN(FX, 0, by[3]); LEAN(FX, 1, 0.8f * by[3]); break; case 2: LEAN(FX, 0, by[3]); LEAN(FX, 1, by[3]); break; case 0: { const float x = 1 + 1.9f * by[3]; if (life_on()) LIFEX = cl(x < 1 ? (x - 0.24f) * 1.316f : x, 0, 2); else SPACE = cl(x, 0.05f, 2.2f); break; } case 8: LEAN(FX, 0, by[3]); LEAN(FX, 2, 0.6f * by[3]); break; default: LEAN(FX, 0, by[3]); LEAN(FX, 1, 0.6f * by[3]); }
}
static void deals(void) { for (int s = 0; s < SLOTS; s++) var[s] = G.dv[s] + 3; if (MIXED) { if (rock > 0) var[RHY] = var[HIT] = var[VOX] = var[NOTE] = rock + 3; if (rock < 0) var[AIR] = rock + 3; } else { var[(int)G.star] = rock + 3; if (G.star >= ECHO || (G.star == VOX && !((1 << G.mod[VOX]) & (0x8837C TIGHT(| 0x600000))))) var[NOTE] = var[RHY] = rock + 3; } }      /* (a voice with no versions of its own gets another tune to play; so do the echoes and rooms) */
static void levels(int s) { const int m = G.mod[s]; if (s == VOX) G.lv = LVV[m]; if (s == ANS) G.l2 = LVV[m] * 0.8f; if (s == HIT) G.lh = LVH[m]; if (s == AIR) G.la = LVA[m]; }
static void pick(int s, int m)
{
	static const unsigned char HM[12] = {0, 7, 15, 9, 15, 13, 13, 7, 15, 15, 15, 7}, NM[12] = {0, 16, 2, 2, 3, 2, 3, 8, 3, 2, 2, 2};
	if (m < 0 || m >= COUNT[s]) m = 0; if (s == VOX && m == G.mod[ANS]) G.mod[ANS] = 0; if (s == ANS && m == G.mod[VOX]) m = 0;
	G.mod[s] = m; G.dv[s] = (signed char)(!MIXED && s == G.star ? rock : 0); if (s == RHY) { G.hmask = HM[m]; G.nmask = NM[m]; if (!G.mod[HIT]) G.hmask = 0; } if (s == HIT && !G.hmask) G.hmask = HM[(int)G.mod[RHY]]; if (s == FX) G.gain = G.gain > 1.3f ? 1.3f : G.gain;
	levels(s); for (int k = 0; k < 4; k++) G.p[s][k] = DEF[s == ANS ? VOX : s][m][k]; if (!MIXED && s == G.star) for (int k = 0; k < 4; k++) fad[k] = G.p[s][k];
	if (s == VOX || s == ANS) { renew = 1; for (int k = 0; k < 5; k++) G.ev[s == ANS][k] = ED[m][k]; } if (s == NOTE) nidx = 0; if (NT[(int)G.mod[NOTE]].next && !G.nmask) G.nmask = NM[(int)G.mod[RHY]]; if (s == ROOM) room_on(m); if (s == ECHO) { ZERO(ec); ec.g = ec.gt = 1; TIGHT(oe_on();) }
	deals(); aim(); for (int k = 0; k < 4; k++) P[s][k] = T_[s][k]; starts(s);
}
#ifdef CX_DEVICE                         /* (the composer puts every part on by itself) */
void lab_load(int id)
{
	(void)id; G = rig_of(0); drive_off(); life_off(); rock = 0; bypass = 0; for (int k = 0; k < 4; k++) fad[k] = G.p[(int)G.star][k]; q_clear(); clear(); deals(); aim(); for (int s = 0; s < SLOTS; s++) for (int k = 0; k < 4; k++) P[s][k] = T_[s][k];
	for (int k = 0; k < 4; k++) lev[k] = levT[k]; memcpy(SS, ST_, sizeof SS); for (int k = 0; k < 4; k++) P_T[k] = G.tm[k]; gsm = 0; chord_at(0); chn = 0;
}
#else
void lab_load(int id)
{
	if (id < 0 || id >= NRIG) id = 0; G = rig_of(id); drive_off(); if (id >= 76 && id < 89) creature(id - 76); else if (id >= 96) creature(id - 83); else life_off(); rock = 0; bypass = 0; if (!MIXED) for (int k = 0; k < 4; k++) fad[k] = G.p[(int)G.star][k]; else for (int k = 0; k < 4; k++) fad[k] = G.f[k];
	TIGHT(q_clear();) clear(); deals(); life_clear(); drive_clear(); aim(); for (int s = 0; s < SLOTS; s++) for (int k = 0; k < 4; k++) P[s][k] = T_[s][k]; for (int k = 0; k < 4; k++) lev[k] = levT[k]; memcpy(SS, ST_, sizeof SS); for (int k = 0; k < 4; k++) P_T[k] = G.tm[k]; gsm = 0; chord_at(0); chn = 0; room_on(G.mod[ROOM]); for (int s = 0; s < SLOTS; s++) starts(s); npend = 0;
}
#endif
static void set_now(int i, float v)
{
	const int n = (int)(v + (v < 0 ? -0.5f : 0.5f)); TIGHT(if (i >= I_TIGHT) { qset(i - I_TIGHT, v); return; }) if (i >= I_DRIVE) { dset(i - I_DRIVE, v); return; } if (i >= I_LIFE) { lset(i - I_LIFE, v); aim(); return; }
	if (i < I_DEAL) { pick(i, n); return; }
	if (i < I_PAR) { const int s = i - I_DEAL; G.dv[s] = (signed char)cl(v, -3, 3); if (!MIXED && s == G.star) rock = G.dv[s]; deals(); starts(s); if (!MIXED && s == G.star && s != NOTE) starts(NOTE); }
	else if (i < I_STR) { const int s = (i - I_PAR) >> 2, k = (i - I_PAR) & 3; G.p[s][k] = cl(v, 0, 1); if (!MIXED && s == G.star) fad[k] = G.p[s][k]; if (s == NOTE) renew = 1; }
	else if (i < I_CHR) G.st[(i - I_STR) / NK][(i - I_STR) % NK] = cl(v, 0, 1);
	else if (i < I_ENV) { const int b = i - I_CHR; G.ck[b] = (signed char)n; for (int j = 0; j < 1024; j++) sdl[b][j] = 0; str_[b].pa = str_[b].pb = 0; str_[b].l1[0] = str_[b].l1[1] = 0; if (n == 6) str_[b].pa = str_[b].pb = 40; }
	else if (i < I_DRUM) { const int c = (i - I_ENV) / 5, k = (i - I_ENV) % 5; G.ev[c][k] = k == 2 ? cl(v, 0, 1) : cl(v, 0.002f, 20); }
	else if (i < I_TIME) G.dl[i - I_DRUM] = (signed char)n;
	else if (i < I_BPM) G.tm[i - I_TIME] = cl(v, 0, 1);
	else switch (i) {
	case I_BPM: G.bpm = cl(v, 30, 200); break; case I_ROOT: G.root = (signed char)n; break; case I_SCALE: G.scale = (signed char)cl(n, 0, 9); if (chs->sc < 0 && !FORCED) cs_ = G.scale; break;
	case I_CHORDS: G.prog = (signed char)cl(n, 0, NHARM - 1); chord_at(0); break; case I_ANSK: G.ak = (signed char)n; tl.n = 0; break; case I_OCT: G.oc[0] = (signed char)n; break; case I_OCT2: G.oc[1] = (signed char)n; break;
	case I_ELEV: G.echo = cl(v, 0, 1.2f); break; case I_RLEV: G.room = cl(v, 0, 1.2f); break; case I_GAIN: G.gain = cl(v, 0.1f, 4); break; case I_ROCK: rock = (int)cl(n, -3, 3); if (!MIXED) G.dv[(int)G.star] = rock; { const int a = var[RHY], b = var[NOTE]; deals(); if (!MIXED) { starts(G.star); if (G.star != NOTE) starts(NOTE); } else { if (a != var[RHY]) starts(RHY); if (b != var[NOTE]) starts(NOTE); } } break;
	default: if (i >= I_FAD && i < I_ROCK) { fad[i - I_FAD] = cl(v, 0, 1); if (!MIXED) { G.p[(int)G.star][i - I_FAD] = fad[i - I_FAD]; if (G.star == NOTE) renew = 1; } } else if (i >= I_MUTE && i < I_GAIN) G.mute = (signed char)(n ? G.mute | 1 << (i - I_MUTE) : G.mute & ~(1 << (i - I_MUTE)));
	}
	aim();
}
/* a new part, or a new character, comes in while the sound is down for a moment, so that nothing clicks */
static int dips(int i) { if (i < I_DEAL || (i >= I_CHR && i < I_ENV)) return 1; i -= I_LIV; return i >= 0 && i < NL * LB && (i % NL == L_FT || i % NL == L_DT || i % NL == L_ORD); }
void lab_set(int i, float v) { if (i < 0 || i >= I_ALL TIGHT(+ 15)) return; if (dips(i) || npend) { if (npend == 160) lab_apply(); pend[npend].i = i; pend[npend++].v = v; } else set_now(i, v); }
void lab_apply(void) { for (int k = 0; k < npend; k++) { if (pend[k].i < 0) bypass = (int)pend[k].v; else set_now(pend[k].i, pend[k].v); } npend = 0; }
float lab_get(int i)
{
	TIGHT(if (i >= I_TIGHT) return i < I_TIGHT + NQ ? qq[i - I_TIGHT] : 0;) if (i >= I_DRIVE) return i < I_ALL ? dget(i - I_DRIVE) : 0; if (i >= I_LIFE) return lget(i - I_LIFE);
	if (i < I_DEAL) return G.mod[i]; if (i < I_PAR) return G.dv[i - I_DEAL]; if (i < I_STR) return G.p[(i - I_PAR) >> 2][(i - I_PAR) & 3]; if (i < I_CHR) return G.st[(i - I_STR) / NK][(i - I_STR) % NK]; if (i < I_ENV) return G.ck[i - I_CHR]; if (i < I_DRUM) return G.ev[(i - I_ENV) / 5][(i - I_ENV) % 5]; if (i < I_TIME) return G.dl[i - I_DRUM]; if (i < I_BPM) return G.tm[i - I_TIME];
	switch (i) { case I_BPM: return G.bpm; case I_ROOT: return G.root; case I_SCALE: return G.scale; case I_CHORDS: return G.prog; case I_ANSK: return G.ak; case I_OCT: return G.oc[0]; case I_OCT2: return G.oc[1]; case I_ELEV: return G.echo; case I_RLEV: return G.room; case I_GAIN: return G.gain; case I_ROCK: return rock; }
	return i >= I_FAD && i < I_ROCK ? fad[i - I_FAD] : i >= I_MUTE && i < I_GAIN ? G.mute >> (i - I_MUTE) & 1 : 0;
}
void lab_bypass(int on) { if (((on ^ bypass) & 4) && !(on & 4)) drive_mark(); if (((on ^ bypass) & 2) && npend < 160) { pend[npend].i = -1; pend[npend++].v = on; } else bypass = on; }
int lab_seen(void) { const int s = seen; seen = 0; return s; }
/* for the picture: four oscillators, four loudnesses and the silence, then for each sound where its filter and distortion are now */
const float *lab_live(void) { for (int k = 0; k < 4; k++) { HUD[k] = LF[k].y; HUD[4 + k] = LVL[k]; } HUD[8] = QUIET; for (int l = 0; l < 4; l++) { float y = Z.w[l][W_T1] + Z.w[l][W_T2] > 0 ? RG[l][0].y > RG[l][1].y ? RG[l][0].y : RG[l][1].y : LN_[l].fl; HUD[69 + l] = y; } for (int b = 0; b < LB; b++) for (int k = 0; k < 3; k++) { HUD[39 + 6 * b + k] = LV_[b].sm[k]; HUD[42 + 6 * b + k] = LV_[b].sp[k]; } return HUD; }
#ifdef LAB_NOTAP                                                 /* (a firmware has no picture of the four sounds to draw) */
#define TAPS(x)
#else
#define TAPS(x) x
static float tap_[4][N]; const float *lab_bus(int b) { return tap_[b & 3]; }
#endif
/* pauses: now and then everything stops for a bar, and what is left is the echo */
static void pauses(void) { if (hush > 0) { hush--; return; } const float a = P_T[0]; if (a < 0.01f || (stepn & 15) || stepn < 32 || ln.i < ln.n) return;      /* (never in the middle of a phrase) */
	 const int b = stepn >> 4; if (rf() < a * ((b & 3) == 3 ? 0.80f : (b & 1) ? 0.22f : 0.04f)) hush = rf() < 0.35f + 0.3f * a ? 32 : 16; }
void lab_block(float *l, float *r)
{
	MARK(99, 1);
	const float dip1 = npend ? 0 : 1;
	for (int s = 0; s < SLOTS; s++) for (int k = 0; k < 4; k++) P[s][k] += (T_[s][k] - P[s][k]) * 0.05f; for (int k = 0; k < 4; k++) P_T[k] = G.tm[k];
	for (int b = 0; b < 4; b++) for (int k = 0; k < NK; k++) SS[b][k] += (ST_[b][k] - SS[b][k]) * 0.05f;
	const int dz = zon && !(bypass & 4); drv_ = dz && mlife ? MO + M_LIFE : 0; if (dz && mfn) { MARK(24, 1); moves(0); MARK(24, 0); }
	ZERO(BU); vibp += inc_hz(5.2f) * N; vib_ = sin_u(vibp);
	const float sps = G.bpm * (4.0f / 60) * (rock < 0 && MIXED ? (rock == -1 ? 0.75f : 0.5f) : 1); stepms = 1000 / sps; stepf += sps * DT; newstep = 0;
	if (stepf >= 1 || stepn < 0) { if (stepn >= 0) stepf -= 1; stepn++; newstep = 1; if (stepn && --chl <= 0) chord_at(chi + 1); pauses(); if (P_T[3] > 0.02f && (stepn & 15) == 0) { static const unsigned char EVY[5] = {8, 4, 2, 1, 1}; if ((stepn >> 4) % EVY[(int)(P_T[3] * 4.4f)] == 0) rot = (rot + 1) % 3; } else if (P_T[3] <= 0.02f) rot = 0; }
	for (int i = 0; i < 40; i++) if (EV[i].t && --EV[i].t == 0) { if (EV[i].lane == 9) { if (hush <= 0) TIGHT(if (EV[i].who == 8) sing_now(0, EV[i].vel, EV[i].midi, EV[i].len); else if (!EV[i].who && AR_VOICE) ar_take(EV[i].vel, EV[i].midi, EV[i].len); else) sing_now(EV[i].who, EV[i].vel, EV[i].midi, EV[i].len); } else hit(EV[i].lane, EV[i].vel, EV[i].who); }
	MARK(RHY, 1); if (G.mod[RHY]) RT[(int)G.mod[RHY]].run(P[RHY]); MARK(RHY, 0);
	MARK(NOTE, 1); if (NT[(int)G.mod[NOTE]].run) NT[(int)G.mod[NOTE]].run(P[NOTE]); an_run(); TIGHT(ar_run();) MARK(NOTE, 0); MARK(25, 1); lanes(); MARK(25, 0); for (int l = 0; l < 4; l++) LN_[l].fl *= 0.96f;
	MARK(VOX, 1); use(0); if (G.mod[VOX]) VT[(int)G.mod[VOX]].run(P[VOX]); MARK(VOX, 0);
	MARK(ANS, 1); if (G.mod[ANS]) { use(1); VT[(int)G.mod[ANS]].run(P[ANS]); use(0); } MARK(ANS, 0);
	MARK(AIR, 1); if (G.mod[AIR]) AT[(int)G.mod[AIR]].run(P[AIR]); MARK(AIR, 0);
	MARK(HIT, 1); if (crumbs()) cm_cap(); if (G.mod[HIT]) HT[(int)G.mod[HIT]].run(P[HIT]); MARK(HIT, 0);
	const int alive = life_on() && !(bypass & 2); if (alive) { MARK(22, 1); ears(); if (xors()) tops(); lfos(sps); MARK(22, 0); MARK(21, 1); for (int b = 0; b < 4; b++) if (G.mod[(int)PART_[b]] && lives(b)) live(b, BU[b][0], BU[b][1]); ldw += N; MARK(21, 0); }
	MARK(20, 1); for (int b = 0; b < 4; b++) if (G.mod[b == 0 ? VOX : b == 1 ? ANS : b == 2 ? HIT : AIR]) strip(b, BU[b][0], BU[b][1]); sdw += N; MARK(20, 0);
	float sum = 1e-6f, se = 0, sr_ = 0, se1[N], sr1[N]; const int fx = G.mod[FX] && !(bypass & 1); for (int i = 0; i < N; i++) { l[i] = r[i] = 0; se1[i] = sr1[i] = 0; }
	for (int b = 0; b < 4; b++) { lev[b] += (levT[b] - lev[b]) * 0.05f; const float g = lev[b], e = SS[b][K_ECHO] * 2, o = SS[b][K_ROOM] * 2, a0 = DLV[b], a1 = DLV[b] = dz && mlev ? duck_(b) : 1, gd2 = (dip1 * a1 - dip * a0) / N; float dp = dip * a0, pk = 0; const float *x = BU[b][0], *y = BU[b][1]; if (!G.mod[(int)PART_[b]] || str_[b].quiet > 700) { TAPS(for (int i = 0; i < N; i++) tap_[b][i] = 0;) LPK[b] = 0; continue; } for (int i = 0; i < N; i++) { dp += gd2; const float u = x[i] * g * dp, v = y[i] * g * dp, m = (u + v) * 0.5f; l[i] += u; r[i] += v; se1[i] += m * e; sr1[i] += m * o; TAPS(tap_[b][i] = m;) if (ab(m) > pk) pk = ab(m); } LPK[b] = pk; sum += pk; se += pk * e; sr_ += pk * o; }
	dip = dip1; sendE += (se / sum - sendE) * 0.2f; sendR += (sr_ / sum - sendR) * 0.2f; dryenv += (sum - dryenv) * (sum > dryenv ? 0.4f : 0.02f);
	MARK(FX, 1); if (fx) XT[(int)G.mod[FX]].run(l, r, P[FX]); MARK(FX, 0);
	if (fx) for (int i = 0; i < N; i++) { const float in = (l[i] + r[i]) * 0.5f; se1[i] = in * sendE; sr1[i] = in * sendR; }
	/* a throw: for a moment everything that sounds goes to the echo, or to the room */
	if (dz) for (int k = 0; k < 2; k++) { const float a0 = TP[k], a1 = TP[k] = dz && MO[M_ECHO + k] > 0 ? MO[M_ECHO + k] * 1.8f : 0; if (a0 == 0 && a1 == 0) continue; float a = a0, *q = k ? sr1 : se1; const float da = (a1 - a0) / N; for (int i = 0; i < N; i++) { a += da; q[i] += (l[i] + r[i]) * 0.5f * a; } }
	/* the echo, then the room it is in */
	const float *pe = P[ECHO], *pr_ = P[ROOM]; float ol[N], or_[N];
	MARK(ECHO, 1);
	if (G.mod[ECHO] == 1) { float want = stepms * ESTEP[(int)(pe[0] * 7.99f)] * 0.001f * SR; while (want > EB - 100) want *= 0.5f; if (want < 2000) want = 2000; const u32 ed = (u32)want; const float fb = pe[1] * 0.98f, dk = cl(0.91f - 0.9f * pe[2], 0.09f, 1), wd = pe[3]; for (int i = 0; i < N; i++) { const float e = eb[(ew - ed) & (EB - 1)] * (1 / 26000.0f); elp += (e - elp) * dk; eb[ew++ & (EB - 1)] = (int16_t)(soft(se1[i] * G.echo * SPACE + elp * fb) * 26000); ol[i] = elp * 0.75f; or_[i] = elp * mix(0.75f, 0.45f, wd); } }
#ifdef LAB_TIGHT
	else if (G.mod[ECHO] == 9) oe_run(se1, ol, or_, pe, G.echo * SPACE);
#endif
	else if (G.mod[ECHO]) { float in[NH], a[NH], b[NH]; for (int i = 0; i < NH; i++) in[i] = (se1[2 * i] + se1[2 * i + 1]) * 0.5f * G.echo * SPACE; echo12(in, a, b, pe, dryenv); for (int i = 0; i < NH; i++) { ol[2 * i] = (epl + a[i]) * 0.5f; ol[2 * i + 1] = epl = a[i]; or_[2 * i] = (epr + b[i]) * 0.5f; or_[2 * i + 1] = epr = b[i]; } }
	else for (int i = 0; i < N; i++) ol[i] = or_[i] = 0;
	MARK(ECHO, 0); MARK(ROOM, 1);
	if (G.mod[ROOM] == 1) { static const short RD[4] = {1103, 1327, 1559, 1801}; int len[4]; for (int k = 0; k < 4; k++) len[k] = (int)(RD[k] * (0.28f + 0.72f * cl(pr_[0] * 1.0f, 0, 1))); const float fb = 0.60f + 0.37f * pr_[1], dk = 0.90f - 0.8f * pr_[2], wd = pr_[3] * 1.6f;
		for (int i = 0; i < N; i++) { float x[4], s = 0; for (int k = 0; k < 4; k++) { if (rp[k] >= len[k]) rp[k] = 0; x[k] = rv[k][rp[k]]; rl[k] += (x[k] - rl[k]) * dk; s += rl[k]; } s *= 0.5f; const float ri = (sr1[i] + (ol[i] + or_[i]) * 0.37f) * G.room * SPACE * 0.5f; for (int k = 0; k < 4; k++) { rv[k][rp[k]] = ri + (rl[k] - s) * fb; rp[k]++; } const float a = rl[0] - rl[2], b = rl[1] - rl[3], m = (a + b) * 0.5f; ol[i] += mix(m, a, wd) * 0.8f; or_[i] += mix(m, b, wd) * 0.8f; } }
	else if (G.mod[ROOM]) { float in[NH], a[NH], b[NH]; for (int i = 0; i < NH; i++) in[i] = (sr1[2 * i] + sr1[2 * i + 1] + (ol[2 * i] + or_[2 * i + 1]) * 0.7f) * 0.25f * G.room * SPACE; if (G.mod[ROOM] == 8) { TIGHT(xr_run(in, a, b, pr_);) } else room12(in, a, b, pr_, dryenv); for (int i = 0; i < NH; i++) { ol[2 * i] += (rpl + a[i]) * 0.5f; ol[2 * i + 1] += rpl = a[i]; or_[2 * i] += (rpr + b[i]) * 0.5f; or_[2 * i + 1] += rpr = b[i]; } }
	MARK(ROOM, 0);
	if (alive && !LAB_PLAIN && lives(4)) { for (int i = 0; i < N; i++) { l[i] += ol[i]; r[i] += or_[i]; ol[i] = or_[i] = 0; } MARK(23, 1); live(4, l, r); MARK(23, 0); }
	float pk2 = 0; if (gsm < 0.01f) gsm = G.gain; const float gdl = (G.gain - gsm) * 0.05f / N; for (int i = 0; i < N; i++) { gsm += gdl; const float a = l[i] + ol[i], b = r[i] + or_[i]; dcy[0] = a - dcx[0] + 0.996f * dcy[0]; dcx[0] = a; dcy[1] = b - dcx[1] + 0.996f * dcy[1]; dcx[1] = b; l[i] = dcy[0] * gsm; r[i] = dcy[1] * gsm; const float q = ab(l[i]) + ab(r[i]); if (q > pk2) pk2 = q; }
	lim_e = pk2 > lim_e ? pk2 : lim_e * 0.996f; const float t = lim_e > 1.0f ? 1.0f / lim_e : 1; for (int i = 0; i < N; i++) { lim_g += (t - lim_g) * 0.02f; l[i] = soft(l[i] * lim_g); r[i] = soft(r[i] * lim_g); }
	if (mfn) moved(); if (npend) lab_apply();
	MARK(99, 0);
}
#ifdef TALLY
/* 0 the voice, 1 its answer, 2 bubbles, 3 to 9 drums by how they are made; -1 starts over */
int lab_tally(int i) { if (i < 0) { for (int k = 0; k < 10; k++) tl_[k] = 0; return 0; } return tl_[i]; }
#endif

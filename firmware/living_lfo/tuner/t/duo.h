/* the two engines in one program: v23 linked in, the replacement engine as a library; and how loud something is */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <dlfcn.h>
#include "../lt.h"
float *lc_tick(void); void lc_init(uint32_t); void lw_faders(float, float, float, float); void lw_time_set(float); float *lc_seen(void); float *lc_les(void); void lc_part(int, int, float); void lc_quiet(int); void lc_wipe(void); void lw_play(int); void lc_look(int);
static float *(*q_ev)(void), *(*q_ctl)(void), *(*q_space)(void), *(*q_les)(void), *(*q_tick)(int), *(*q_seen)(void), *(*q_heard)(void), (*q_cost)(int);
static void (*q_init)(uint32_t), (*q_world)(int, float), (*q_wipe)(void), (*q_cost0)(void);
static int (*q_set)(int, int, float), (*q_busy)(void), (*q_ch)(int);
#define G(p, n) (*(void **)&p = dlsym(so, n))
static void duo(void)
{
	void *so = dlopen("./build/lq.so", RTLD_NOW | RTLD_LOCAL);
	if (!so) { puts(dlerror()); exit(1); }
	G(q_ev, "lq_ev"); G(q_ctl, "lq_ctl"); G(q_space, "lq_space"); G(q_les, "lq_les"); G(q_tick, "lq_tick"); G(q_seen, "lq_seen"); G(q_heard, "lq_heard"); G(q_cost, "lq_cost"); G(q_init, "lq_init"); G(q_world, "lq_world"); G(q_wipe, "lq_wipe"); G(q_cost0, "lq_cost_begin"); G(q_set, "lq_set"); G(q_busy, "lq_busy"); G(q_ch, "lq_channel");
}
static void at(int h) { lw_faders((float)(h >> 3 & 1), (float)(h >> 2 & 1), (float)(h >> 1 & 1), (float)(h & 1)); }
/* a tick of v23's, kept */
typedef struct { int n; float ev[96 * LT_EVW], ctl[10 * LC_N], space[6], out[960]; } tick_t;   /* (out: v23's sound, for the players that catch what they hear) */
static void keep(tick_t *t)
{
	t->n = lt_evn > 96 ? 96 : lt_evn;
	memcpy(t->ev, lt_ev, sizeof(float) * (size_t)(t->n * LT_EVW));
	memcpy(t->ctl, lt_ctl, sizeof t->ctl);
	memcpy(t->space, lt_space, sizeof t->space);
}
static float *give(const tick_t *t)
{
	memcpy(q_ev(), t->ev, sizeof(float) * (size_t)(t->n * LT_EVW));
	memcpy(q_ctl(), t->ctl, sizeof t->ctl);
	memcpy(q_space(), t->space, sizeof t->space);
	memcpy(q_heard(), t->out, sizeof t->out);
	return q_tick(t->n);
}
/* BS.1770's weighting, blocks of 0.4 s every 0.1, gated at -70 and 20 under */
typedef struct { double z[2][4], b[4096]; int n, i; double acc, h[4]; float pk; } loud;
static void loud0(loud *l) { memset(l, 0, sizeof *l); }
static void loud1(loud *l, const float *x, int n)
{
	for (int i = 0; i < n; i++) {
		for (int c = 0; c < 2; c++) {
			double *z = l->z[c], v = x[2 * i + c];
			l->pk = fabsf(x[2 * i + c]) > l->pk ? fabsf(x[2 * i + c]) : l->pk;
			double w = v + 1.69065929318241 * z[0] - 0.73248077421585 * z[1];
			double y = 1.53512485958697 * w - 2.69169618940638 * z[0] + 1.19839281085285 * z[1];
			z[1] = z[0]; z[0] = w;
			w = y + 1.99004745483398 * z[2] - 0.99007225036621 * z[3];
			y = w - 2.0 * z[2] + z[3];
			z[3] = z[2]; z[2] = w;
			l->acc += y * y;
		}
		if (++l->i == 4800) {
			l->h[0] = l->h[1]; l->h[1] = l->h[2]; l->h[2] = l->h[3]; l->h[3] = l->acc / 4800.0;
			l->acc = 0; l->i = 0;
			if (l->n < 4096) l->b[l->n++] = (l->h[0] + l->h[1] + l->h[2] + l->h[3]) * 0.25;
		}
	}
}
static double lufs(const loud *l)
{
	double s = 0; int n = 0;
	for (int i = 3; i < l->n; i++) if (l->b[i] > 1.17e-7) { s += l->b[i]; n++; }
	if (!n) return -99;
	const double t = s / n * 0.01; s = 0; n = 0;
	for (int i = 3; i < l->n; i++) if (l->b[i] > 1.17e-7 && l->b[i] > t) { s += l->b[i]; n++; }
	return n ? -0.691 + 10 * log10(s / n) : -99;
}

/* its colour: 20 bands from 60 Hz to 12 kHz, the average power of each; and its shape: how its level spreads about its mean, and how fast it falls */
typedef struct { double b[20], e; float buf[1024]; int n, hop; float lv[8000]; int nl; double a; int an; } tint;
static void tint0(tint *t) { memset(t, 0, sizeof *t); }
static void fft(float *re, float *im)
{
	const int n = 1024;
	for (int i = 1, j = 0; i < n; i++) { int b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { float x = re[i]; re[i] = re[j]; re[j] = x; x = im[i]; im[i] = im[j]; im[j] = x; } }
	for (int l = 2; l <= n; l <<= 1) {
		const float a = -6.2831853f / (float)l, wr = cosf(a), wi = sinf(a);
		for (int i = 0; i < n; i += l) { float c = 1, d = 0; for (int k = 0; k < l / 2; k++) { const int p = i + k, q = p + l / 2; const float x = re[q] * c - im[q] * d, y = re[q] * d + im[q] * c; re[q] = re[p] - x; im[q] = im[p] - y; re[p] += x; im[p] += y; const float e = c * wr - d * wi; d = c * wi + d * wr; c = e; } }
	}
}
static void tint1(tint *t, const float *x, int n)
{
	for (int i = 0; i < n; i++) {
		const float m = 0.5f * (x[2 * i] + x[2 * i + 1]);
		t->a += (double)m * m;
		if (++t->an == 960) { if (t->nl < 8000) t->lv[t->nl++] = 10.0f * log10f((float)(t->a / 960.0) + 1e-9f); t->a = 0; t->an = 0; }
		if (t->hop > 0) { t->hop--; continue; }
		/* (every second sample: up to 12 kHz) */
		if (i & 1) continue;
		t->buf[t->n++] = m;
		if (t->n < 1024) continue;
		static float re[1024], im[1024];
		for (int k = 0; k < 1024; k++) { re[k] = t->buf[k] * (0.5f - 0.5f * cosf(6.2831853f * (float)k / 1024.0f)); im[k] = 0; }
		fft(re, im);
		for (int k = 2; k < 512; k++) { const double hz = k * 24000.0 / 1024.0; int b = (int)(20.0 * log(hz / 60.0) / log(12000.0 / 60.0)); if (hz < 60.0) b = 0; if (b > 19) b = 19; t->b[b] += re[k] * re[k] + im[k] * im[k]; }
		t->n = 0; t->hop = 1500;
	}
}
static int fcmp(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
static double apart(tint *a, tint *b)
{
	double ea = 1e-20, eb = 1e-20, d = 0, w = 0;
	for (int k = 0; k < 20; k++) { ea += a->b[k]; eb += b->b[k]; }
	for (int k = 0; k < 20; k++) {
		double x = 10 * log10(a->b[k] / ea + 1e-9), y = 10 * log10(b->b[k] / eb + 1e-9);
		x = x < -45 ? -45 : x; y = y < -45 ? -45 : y;
		const double ww = (x > y ? x : y) + 47;         /* (what is loud in either counts the most) */
		d += ww * (x - y) * (x - y); w += ww;
	}
	d = sqrt(d / w);
	/* the levels, by rank: how much of the time it is how far under its loudest */
	static float la[8000], lb[8000];
	const int n = a->nl < b->nl ? a->nl : b->nl;
	if (n < 50) return 99;
	memcpy(la, a->lv, sizeof(float) * (size_t)n); memcpy(lb, b->lv, sizeof(float) * (size_t)n);
	qsort(la, (size_t)n, sizeof(float), fcmp); qsort(lb, (size_t)n, sizeof(float), fcmp);
	double s = 0;
	for (int q = 1; q < 10; q++) { double x = la[n * q / 10] - la[n * 98 / 100], y = lb[n * q / 10] - lb[n * 98 / 100]; x = x < -40 ? -40 : x; y = y < -40 ? -40 : y; s += (x - y) * (x - y); }
	return d + 0.35 * sqrt(s / 9);
}

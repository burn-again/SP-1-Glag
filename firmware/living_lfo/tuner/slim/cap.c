/* SPDX-License-Identifier: MIT
 * v23's own notes, each by itself, before its level: cap H SECONDS SEED OUT [TS]. For make.py. A record: 8 floats (its number, part + 32 timbre, note, how loud, seconds
 * it was asked for, samples kept n, its first pitch in Hz, how much of its filter was the high-pass), then at 24 kHz n times its sound, n times its phase (turns), and each ms its filter (octaves over the
 * note), what is left of its strike, its level's envelope. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
double sin(double), cos(double);
#define M_PI 3.14159265358979
#define LT_SHAPE(k, s, y) cap_(k, s, y)
#define LT_TR(x) (1.0f)
#define cap_(k, s, y) capture(k, s->gv, s->age, s->part, s->note, s->amp, s->f0, s->lfc, s->menv, s->sq ? s->env * s->env : s->env, y, s->ph, s->w)
static void capture(int k, int gv, unsigned age, int part, float note, float amp, float f0, float fc, float menv, float env, float y, float ph, const float *w);
#include "../ll_synth_c.c"
#define MOST (24000 * 6)
#define EACH 14                         /* of a part's notes of one pitch */
static struct { unsigned age; int on, n, part, who; float note, amp, f0, hp_; float h[31], p[31]; int hp, odd, m; float *y, *q, *c; } N[NSLOT];
static FILE *out;
static float HB[31];
static struct { unsigned id; float len; } L_[65536];
static int nl, seen_[LG_N][32][160];
static float lg_(float x) { return lg2(x > 1e-6f ? x : 1e-6f); }
static void done(int k)
{
	if (!N[k].on || N[k].n < 240) { N[k].on = 0; return; }
	float len = -1.0f;
	for (int i = nl - 1; i >= 0 && i > nl - 3000; i--)
		if (L_[i & 65535].id == (N[k].age & 0xFFFFFFu)) { len = L_[i & 65535].len; break; }
	const float r[8] = {(float)(N[k].age & 0xFFFFFFu), (float)(LT_OF[N[k].part] + 32 * N[k].who), N[k].note, N[k].amp, len, (float)N[k].n, N[k].f0, N[k].hp_};
	fwrite(r, 4, 8, out);
	fwrite(N[k].y, 4, (size_t)N[k].n, out);
	fwrite(N[k].q, 4, (size_t)N[k].n, out);
	fwrite(N[k].c, 12, (size_t)(N[k].n / 24 + 1), out);
	N[k].on = 0;
}
static void capture(int k, int gv, unsigned age, int part, float note, float amp, float f0, float fc, float menv, float env, float y, float ph, const float *w)
{
	if (gv >= 0) return;
	if (N[k].age != age) {
		done(k);
		const int who = most_w(w), g = LT_OF[part], m = (int)(note + 0.5f) & 127;
		N[k].age = age; N[k].n = 0; N[k].part = part; N[k].who = who; N[k].note = note; N[k].amp = amp; N[k].f0 = f0; N[k].hp_ = g_hp; N[k].hp = 0; N[k].odd = 0; N[k].m = 0;
		N[k].on = seen_[g][who][m]++ < EACH;
		memset(N[k].h, 0, sizeof N[k].h);
		if (!N[k].y) { N[k].y = malloc(sizeof(float) * MOST); N[k].q = malloc(sizeof(float) * MOST); N[k].c = malloc(sizeof(float) * 3 * (MOST / 24 + 2)); }
	}
	if (!N[k].on) return;
	N[k].h[N[k].hp] = y;
	N[k].p[N[k].hp] = ph;
	N[k].hp = (N[k].hp + 1) % 31;
	if ((N[k].odd ^= 1) && N[k].n < MOST) {
		float a = 0;
		for (int i = 0; i < 31; i++) a += HB[i] * N[k].h[(N[k].hp + i) % 31];
		if (N[k].n % 24 == 0) {
			float *c = N[k].c + 3 * (N[k].n / 24);
			c[0] = lg_(fc / (f0 > 1.0f ? f0 : 1.0f)); c[1] = menv; c[2] = env;
		}
		N[k].q[N[k].n] = N[k].p[(N[k].hp + 15) % 31];
		N[k].y[N[k].n++] = a;
	}
}
float *lc_tick(void); void lc_init(uint32_t); void lw_faders(float, float, float, float); void lw_time_set(float); void lc_look(int);
int main(int c, char **v)
{
	const int h = atoi(v[1]), s = atoi(v[2]), seed = atoi(v[3]);
	out = fopen(v[4], "wb");
	double z = 0;
	for (int i = 0; i < 31; i++) { const double x = (i - 15) * 0.46; HB[i] = (float)((x == 0 ? 1 : sin(M_PI * x) / (M_PI * x)) * (0.54 + 0.46 * cos(M_PI * (i - 15) / 15.5))); z += HB[i]; }
	for (int i = 0; i < 31; i++) HB[i] /= (float)z;
	lw_time_set(c > 5 ? (float)atof(v[5]) : 1.0f);
	lc_init((unsigned)seed);
	for (int t = 0; t < 100 * s; t++) {
		lw_faders((float)(h >> 3 & 1), (float)(h >> 2 & 1), (float)(h >> 1 & 1), (float)(h & 1));
		lc_tick();
		for (int i = 0; i < lt_evn; i++) if (lt_ev[LT_EVW * i + 1] == LE_ON) { L_[nl & 65535].id = (unsigned)lt_ev[LT_EVW * i + 6]; L_[nl++ & 65535].len = lt_ev[LT_EVW * i + 5]; }
	}
	for (int k = 0; k < NSLOT; k++) done(k);
	fclose(out);
	return 0;
}

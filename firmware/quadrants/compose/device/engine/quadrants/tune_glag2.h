/* (at the end of glag_engine.c) the notes that ring on a channel, a string counted as one */
#ifdef CX_DEVICE                         /* (the tail that follows the dials is the page's) */
#define gl_tail_in(...) ((void)0)
#define gl_tail_dial(...) ((void)0)
#endif
#ifdef TN_HITS
#include "tune_hits.h"
#endif
int gl_tune_units(int ch);
int gl_tune_units(int ch)
{
	const chan *c = &CH[ch & 3];
	int n = 0;
#ifdef TN_HITS
	if (c->voice >= GV_TINY)
		return hits_units(ch & 3);
#endif
	if (c->voice == GV_GRAINS) {
		for (int i = 0; i < 4; i++)
			n += c->v[i].stage != ST_IDLE;
		return n;
	}
	for (int i = 0; i < nslots(c->voice) && i < NV; i++)
		n += sounding(&c->v[i]);
	if (c->voice == GV_KALIMBA || c->voice == GV_HARP || c->voice == GV_HARPSI || c->voice == GV_KOTO) {
		n = 0;
		for (int k = 0; k < KS_N; k++)
			n += c->ks_len[k] != 0;
	}
	if (c->voice == GV_GUITAR || c->voice == GV_PROPHET)     /* (by the keys that are down) */
		n = midi_n[ch & 3] > 4 ? 4 : midi_n[ch & 3];
	return n;
}
int gl_tune_voice(int ch);
int gl_tune_voice(int ch) { return CH[ch & 3].voice; }
#ifdef CX_DEVICE
static void te_wiped(const float *dl, const float *dr, float *l, float *r) { (void)dl; (void)dr; (void)l; (void)r; }
#else
/* ---- the tail follows the dials ---- */
#define TT_MS 4                         /* a step */
#define TT_N 1024                       /* steps of the echo's tape: 4 s */
static struct {
	float lp[TT_SRC][2][TT_B - 1];
	float in[TT_SRC][2][TT_B], a[2][TT_B];                          /* this step's, into the echo and the reverb: as if every dial were at 1, and as it went in */
	float dial[TT_SRC][2][TT_B];                                    /* the dials now */
	float y[TT_SRC][TT_B][TT_N], ya[TT_B][TT_N];                    /* on the tape */
	float re[TT_SRC][TT_B], rv[TT_SRC][TT_B], ra[TT_B];             /* in the reverb, by the echo and straight */
	float g[TT_B], gt[TT_B], s[2][TT_B - 1];
	struct { int n, who[TT_SRC]; float share[TT_SRC], dial[TT_SRC]; } split[TT_SRC];
	int at, ms, begun;
	uint8_t on[TT_SRC];
} tt;
static const float TT_K[TT_B - 1] = {0.0510f, 0.1453f, 0.3593f, 0.6921f};      /* one pole at 200, 600, 1700, 4500 Hz, of 24000 */
static const float TT_HZ[TT_B] = {90.0f, 350.0f, 1000.0f, 2800.0f, 6500.0f};
/* by band: what a ms of the reverb gives back of what it holds, and how much shorter than it says it rings, as it is and by the second (t/tailcal.c) */
static const float TT_RV[TT_B][3] = {{0.0015f, 1.1f, 0.0f}, {0.0011f, 1.17f, 0.013f}, {0.00055f, 1.2f, 0.034f}, {0.00016f, 1.15f, 0.062f}, {0.00003f, 1.05f, 0.083f}};
static float tt_cut(int b, float lp, float hp)          /* 0: no such cut */
{
	float h = 1.0f;
	if (lp > 0.0f) {
		const float r = TT_HZ[b] / lp;
		h /= 1.0f + r * r * r * r;
	}
	return hp > 0.0f ? h * TT_HZ[b] * TT_HZ[b] / (TT_HZ[b] * TT_HZ[b] + hp * hp) : h;
}
void gl_tail_in(int s, int side, const float *x, int n, float ke, float kv, float gain, float se, float sv, const tune_eq *q)
{
	float e[TT_B] = {0}, *lp = tt.lp[s][side];
	for (int i = 0; i < n; i++) {
		float was = 0.0f;
		for (int b = 0; b < TT_B - 1; b++) {
			lp[b] += TT_K[b] * (x[i] - lp[b]);
			const float y = lp[b] - was;
			e[b] += y * y;
			was = lp[b];
		}
		e[TT_B - 1] += (x[i] - was) * (x[i] - was);
	}
	const float cl = q && q->on && q->lp_on ? q->lp : 0.0f, ch = q && q->on && q->hp_on ? q->hp : 0.0f, k[2] = {ke * ke, kv * kv}, d[2] = {gain * gain * se * se, gain * gain * sv * sv};
	const int m = tt.split[s].n;
	for (int b = 0; b < TT_B; b++) {
		const float h = tt_cut(b, cl, ch);
		for (int j = 0; j < 2; j++) {
			const float in = e[b] * k[j], at = d[j] * h;
			if (at < 1e-7f)
				continue;
			tt.a[j][b] += in;
			if (!m)
				tt.in[s][j][b] += in / at;
			for (int i = 0; i < m; i++) {
				const float w = tt.split[s].dial[i];
				if (w > 1e-4f)
					tt.in[tt.split[s].who[i]][j][b] += in * tt.split[s].share[i] / (at * w * w);
			}
		}
	}
	tt.on[s] = 1;
	for (int i = 0; i < m; i++)
		tt.on[tt.split[s].who[i]] = 1;
}
void gl_tail_dial(int s, float gain, float se, float sv, float lp, float hp)
{
	const float a = gain * gain * se * se, v = gain * gain * sv * sv;
	const int m = tt.split[s].n;
	for (int b = 0; b < TT_B; b++) {
		const float h = tt_cut(b, lp, hp);
		if (!m) {
			tt.dial[s][0][b] = a * h;
			tt.dial[s][1][b] = v * h;
		}
		for (int i = 0; i < m; i++) {
			const float w = tt.split[s].dial[i] * tt.split[s].dial[i];
			tt.dial[tt.split[s].who[i]][0][b] = a * h * w;
			tt.dial[tt.split[s].who[i]][1][b] = v * h * w;
		}
	}
}
void gl_tail_who(int c, int s) { tt_who[c & 3] = s; }
void gl_tail_split(int s, int n, const int *who, const float *share, const float *dial)
{
	tt.split[s].n = n;
	for (int i = 0; i < n; i++) {
		tt.split[s].who[i] = who[i];
		tt.split[s].share[i] = share[i];
		tt.split[s].dial[i] = dial[i];
	}
}
static void tt_step(void)
{
	const int long_ = (int)(tp.len * (1.0f / (8.0f * TT_MS)) + 0.5f), one = w_pingpong || tp.string;
	const int l = long_ < 1 ? 1 : long_ > TT_N - 1 ? TT_N - 1 : long_, h_ = (int)((w_pingpong ? 0.5f : 0.75f) * (float)l), h = h_ < 1 ? 1 : h_;
	const float f1 = one ? tp.fb * tp.fb : 0.36f * tp.fb * tp.fb, f2 = one ? 0.0f : 0.16f * tp.fb * tp.fb;
#ifdef GL_ROOMS
	const float rt = rv.rt;
#else
	const float dec = clampf(0.75f + 0.22f * rv.last_rv, 0.0f, 0.975f), rt = 3.0f * 0.725f / (-4.0f * flog2(dec) * 0.30103f) * (rv.d ? rv.d->rt_k : 1.0f);
#endif
	const float em = tp.mix * tp.mix;
	float keep[TT_B], back[TT_B];
	for (int b = 0; b < TT_B; b++) {
		keep[b] = fexp2(-19.93f * 0.001f * (float)TT_MS * (TT_RV[b][1] + TT_RV[b][2] * rt) / (rt > 0.1f ? rt : 0.1f));
		back[b] = TT_RV[b][0] * (float)TT_MS;
	}
	const int at = tt.at = (tt.at + 1) % TT_N, il = (at + TT_N - l) % TT_N, ih = (at + TT_N - h) % TT_N;
	for (int c = 0; c < GL_NCH; c++) {
		const tune_eq *q = &te_ch[c];
		gl_tail_dial(tt_who[c], q->on ? q->gt : 1.0f, te_send(P.ch[c][CP_ECHO], te_echo[c]), te_send(P.ch[c][CP_VERB], te_verb[c]),
			q->on && q->lpt < 8800.0f ? q->lpt : 0.0f, q->on && q->hpt >= 10.0f ? q->hpt : 0.0f);
	}
	float num[TT_B] = {0};
	for (int s = 0; s < TT_SRC; s++) {
		if (!tt.on[s])
			continue;
		for (int b = 0; b < TT_B; b++) {
			float *y = tt.y[s][b];
			const float o = y[il] + y[ih];
			y[at] = tt.in[s][0][b] + f1 * y[il] + f2 * y[ih];
			tt.re[s][b] = tt.re[s][b] * keep[b] + 0.0625f * o;
			tt.rv[s][b] = tt.rv[s][b] * keep[b] + 0.25f * tt.in[s][1][b];
			num[b] += tt.dial[s][0][b] * (em * o + back[b] * tt.re[s][b]) + tt.dial[s][1][b] * back[b] * tt.rv[s][b];
			tt.in[s][0][b] = tt.in[s][1][b] = 0.0f;
		}
	}
	for (int b = 0; b < TT_B; b++) {
		float *y = tt.ya[b];
		const float o = y[il] + y[ih];
		y[at] = tt.a[0][b] + f1 * y[il] + f2 * y[ih];
		tt.ra[b] = tt.ra[b] * keep[b] + 0.0625f * o + 0.25f * tt.a[1][b];
		tt.a[0][b] = tt.a[1][b] = 0.0f;
		const float den = em * o + back[b] * tt.ra[b], r = den > 1e-12f ? num[b] / den : 1.0f;
		tt.gt[b] = r > 0.985f && r < 1.015f ? 1.0f : __builtin_sqrtf(r > 9.0f ? 9.0f : r < 0.0f ? 0.0f : r);
	}
}
static void te_wiped(const float *dl, const float *dr, float *l, float *r)
{
	if (!tt.begun) {
		tt.begun = 1;
		for (int b = 0; b < TT_B; b++)
			tt.g[b] = tt.gt[b] = 1.0f;
	}
	if (++tt.ms >= TT_MS) {
		tt.ms = 0;
		tt_step();
	}
	int still = 1;
	float dg[TT_B], g[TT_B];
	for (int b = 0; b < TT_B; b++) {
		const float d = tt.gt[b] - (g[b] = tt.g[b]);
		tt.g[b] = d < 0.002f && d > -0.002f ? tt.gt[b] : g[b] + 0.12f * d;
		dg[b] = (tt.g[b] - g[b]) * (1.0f / (float)VSUB);
		still &= g[b] == 1.0f && tt.g[b] == 1.0f;
	}
	for (int j = 0; j < 2; j++) {
		const float *d = j ? dr : dl;
		float *x = j ? r : l, *s = tt.s[j], k[TT_B];
		for (int b = 0; b < TT_B; b++)
			k[b] = g[b];
		for (int i = 0; i < (int)VSUB; i++) {
			const float w = x[i] - d[i];
			float was = 0.0f, y = 0.0f;
			for (int b = 0; b < TT_B - 1; b++) {
				s[b] += TT_K[b] * (w - s[b]);
				k[b] += dg[b];
				y += k[b] * (s[b] - was);
				was = s[b];
			}
			k[TT_B - 1] += dg[TT_B - 1];
			y += k[TT_B - 1] * (w - was);
			if (!still)
				x[i] = d[i] + y;
		}
	}
	if (!te_wc)
		return;
	const int t = te_wc--;
	const float a = t > 10 ? (float)(t - 10) * (1.0f / 40.0f) : (float)(10 - t) * 0.1f, b = t > 10 ? (float)(t - 11) * (1.0f / 40.0f) : (float)(11 - t) * 0.1f;
	for (int i = 0; i < (int)VSUB; i++) {
		const float w = a + (b - a) * (float)i * (1.0f / (float)VSUB);
		l[i] = dl[i] + (l[i] - dl[i]) * w;
		r[i] = dr[i] + (r[i] - dr[i]) * w;
	}
	if (t == 11) {
		memset(tape, 0, sizeof tape);
		memset(rring, 0, sizeof rring);
		memset(sp_up, 0, sizeof sp_up);
		memset(sp_lp, 0, sizeof sp_lp);
		memset(rv.ul, 0, sizeof rv.ul);
		memset(rv.ur, 0, sizeof rv.ur);
		tp.acc = tp.lp = tp.hp = tp.l0 = tp.r0 = tp.l1 = tp.r1 = 0.0f;
		memset(tt.y, 0, sizeof tt.y);
		memset(tt.ya, 0, sizeof tt.ya);
		memset(tt.re, 0, sizeof tt.re);
		memset(tt.rv, 0, sizeof tt.rv);
		memset(tt.ra, 0, sizeof tt.ra);
	}
}
#endif

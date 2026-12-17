/* SPDX-License-Identifier: MIT
 * Living LFO, Phase 0: the brief's test checklist, on a computer.
 *
 *   1  F2 held at several positions: a fixed note, then 2-, 4-, 8-step patterns, then chaos;
 *      a clean 3-step window near lambda = 3.83
 *   2  no immediate repeat in open water; repeats allowed at the rails
 *   3  all 16 corners give the same blended parameters every time; the middle never repeats
 *   4  spread: one fader up = a single voice; four up = unison
 *   5  zeta: dips in |zeta| thin the arp out to nothing, then it comes back
 *   6  cost per control tick and event timing, at one voice and at unison
 *   7  v5's melody writer: phrases with breaths, answers below, one note at a time, none
 *      where a harbor has no melody or the setting is off; the same seed writes the same line
 *
 * Prints a report; exits 1 if any check fails. Deterministic: fixed seeds throughout.
 */
#define _POSIX_C_SOURCE 199309L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "living_lfo.h"

static int failures;
#define CHECK(cond, ...)                                                   \
	do {                                                                   \
		int ok_ = (cond);                                                  \
		printf("  [%s] ", ok_ ? "pass" : "FAIL");                          \
		printf(__VA_ARGS__);                                               \
		printf("\n");                                                      \
		if (!ok_)                                                          \
			failures++;                                                    \
	} while (0)

static ll_engine A, B;
static ll_event ev[LL_MAX_EVENTS];

static int step(ll_engine *e, const float f[LL_NV])
{
	ll_faders(e, f);
	return ll_tick(e, ev, LL_MAX_EVENTS);
}

static void hold(ll_engine *e, const float f[LL_NV], float secs)
{
	const int n = (int)(secs * e->cfg.tick_hz);
	for (int t = 0; t < n; t++)
		step(e, f);
}

static float hz(void) { return A.cfg.tick_hz; }

/* a "real" note: not a ratchet repeat */
static int is_note(const ll_event *x) { return x->type == LL_EV_NOTE && !(x->flags & LL_EVF_RATCHET); }

/* ----------------------------------------------------------------------------------------- */
/* 1. the logistic map's road to chaos, heard on one voice */

/* Smallest p (1..16) with |s[n] - s[n+p]| < tol over the tail; 0 if none (chaos). */
static int period_f(const float *s, int n, float tol)
{
	for (int p = 1; p <= 16; p++) {
		int ok = 1;
		for (int i = n - 48; i + p < n && ok; i++)
			ok = fabsf(s[i] - s[i + p]) < tol;
		if (ok)
			return p;
	}
	return 0;
}
/* The degree pattern: the p (1..16) with the fewest mismatches over the tail. Notes moved by
 * the no-repeat rule (wild[]) match anything: the rule acts on top of the pattern. */
static int period_i(const int *s, const int *wild, int n, int *miss)
{
	int best = 0, bm = 1 << 30;
	for (int p = 1; p <= 16; p++) {
		int m = 0;
		for (int i = n - 48; i + p < n; i++)
			m += s[i] != s[i + p] && !wild[i] && !wild[i + p];
		if (m < bm) {
			bm = m;
			best = p;
		}
	}
	*miss = bm;
	return best;
}

/* Raw F2 for a lambda, on the upper side of the fader (more arp there). */
static float raw_for_lambda(float lam)
{
	const float w2 = (lam - 2.9f) / 1.09f;
	const float x = 0.5f + 0.5f * sqrtf(1.0f - w2);
	ll_config c;
	ll_config_default(&c);
	return c.snap + (1.0f - 2.0f * c.snap) * x;   /* undo the snap's stretch */
}

static int bif_run(float lam, float jitter, int *deg_period, int *deg_miss, float *lam_seen, int *nnotes)
{
	ll_config c;
	ll_config_default(&c);
	c.jitter = jitter;
	ll_init(&A, &c, 7);
	const float f[LL_NV] = {0.0f, raw_for_lambda(lam), 0.0f, 0.0f};
	static float val[LL_NV][4096];
	static int deg[LL_NV][4096], nud[LL_NV][4096];
	int n[LL_NV] = {0};
	const int ticks = (int)(1500.0f * hz());
	for (int t = 0; t < ticks; t++) {
		const int k = step(&A, f);
		if (t < (int)(60.0f * hz()))           /* let the map and the fader settle */
			continue;
		for (int j = 0; j < k; j++)
			if (is_note(&ev[j]) && n[ev[j].voice] < 4096) {
				val[ev[j].voice][n[ev[j].voice]] = ev[j].value;
				nud[ev[j].voice][n[ev[j].voice]] = !!(ev[j].flags & LL_EVF_NUDGED);
				/* relative to the chord: the chord drifts underneath the pattern */
				deg[ev[j].voice][n[ev[j].voice]++] = ev[j].degree - A.out.chord;
			}
	}
	int v = 0;                                  /* the busiest voice */
	for (int i = 1; i < LL_NV; i++)
		if (n[i] > n[v])
			v = i;
	*lam_seen = A.out.lambda;
	*nnotes = n[v];
	if (n[v] < 64) {
		*deg_period = -1;
		return -1;
	}
	*deg_period = period_i(deg[v], nud[v], n[v], deg_miss);
	return period_f(val[v], n[v], 0.01f);
}

static void test1(void)
{
	printf("\n1. F2 held: fixed note, 2-, 4-, 8-step patterns, chaos, a 3-step window\n");
	static const float LAM[] = {2.95f, 3.20f, 3.50f, 3.555f, 3.70f, 3.835f, 3.99f};
	static const int WANT[] = {1, 2, 4, 8, 0, 3, 0};
	for (int k = 0; k < 7; k++) {
		for (int pass = 0; pass < 2; pass++) {
			const float jit = pass ? 0.0f : 0.001f;
			int dp = 0, dm = 0, nn = 0;
			float ls;
			const int p = bif_run(LAM[k], jit, &dp, &dm, &ls, &nn);
			char what[32], dw[32];
			if (p == 0)
				sprintf(what, "chaos");
			else
				sprintf(what, "period %d", p);
			if (p == 0)
				sprintf(dw, "no pattern");
			else if (dm == 0)
				sprintf(dw, "period %d", dp);
			else
				sprintf(dw, "period %d, %d of 48 off", dp, dm);
			CHECK(p == WANT[k], "lambda %.3f (F2 raw %.4f, jitter %s): values %s, degrees %s (%d notes)",
				(double)LAM[k], (double)raw_for_lambda(LAM[k]), jit > 0.0f ? "on " : "off", what, dw, nn);
		}
	}
	/* how narrow the 3-window is on the fader */
	const float lo = raw_for_lambda(3.8415f), hi = raw_for_lambda(3.8284f);
	printf("  note: the period-3 window (lambda 3.8284..3.8415) is F2 raw %.4f..%.4f: %.2f %% of travel\n",
		(double)lo, (double)hi, (double)(100.0f * (hi - lo)));
}

/* ----------------------------------------------------------------------------------------- */
/* 2. no immediate repeat in open water; repeats at the rails */

static void repeats(const float f[LL_NV], int src, float secs, int *notes, int *rep, int *nudged,
	int *irep, int *dyads)
{
	ll_init(&A, NULL, 11);
	ll_source_set(&A, src);
	hold(&A, f, 5.0f);
	*notes = *rep = *nudged = *irep = *dyads = 0;
	int last = -1000, lasti = 0;
	const int ticks = (int)(secs * hz());
	for (int t = 0; t < ticks; t++) {
		const int k = step(&A, f);
		for (int j = 0; j < k; j++) {
			const ll_event *x = &ev[j];
			if (!is_note(x) || (x->flags & LL_EVF_UNISON))
				continue;
			(*notes)++;
			*rep += x->note == last;
			*nudged += !!(x->flags & LL_EVF_NUDGED);
			if (x->interval) {
				(*dyads)++;
				*irep += x->interval == lasti;
				lasti = x->interval;
			}
			last = x->note;
		}
	}
}

static void test2(void)
{
	printf("\n2. no immediate repeat in open water; repeats allowed at the rails\n");
	const float mid[LL_NV] = {0.5f, 0.5f, 0.5f, 0.5f};
	for (int s = 0; s < LL_NSRC; s++) {
		int n, r, nu, ir, dy;
		repeats(mid, s, 900.0f, &n, &r, &nu, &ir, &dy);
		CHECK(n > 100 && r == 0, "open water, %-8s: %d notes, %d immediate repeats (%d nudged by the rule)",
			LL_SOURCE_NAME[s], n, r, nu);
		if (dy)
			CHECK(ir == 0, "open water, %-8s: %d dyads, %d repeated intervals", LL_SOURCE_NAME[s], dy, ir);
	}
	const float rail[LL_NV] = {0.0f, 1.0f, 0.0f, 0.0f};   /* raindrops: F2 up, the rest down */
	int n, r, nu, ir, dy;
	repeats(rail, LL_SRC_LOGISTIC, 300.0f, &n, &r, &nu, &ir, &dy);
	CHECK(n > 20 && r > 0 && nu == 0, "at the rails (0100 umbrella): %d notes, %d repeats, %d nudged",
		n, r, nu);
}

/* ----------------------------------------------------------------------------------------- */
/* 3. harbors reproduce exactly; the middle never repeats */

static uint32_t wander_rng = 12345;
static float wr(void)
{
	wander_rng ^= wander_rng << 13;
	wander_rng ^= wander_rng >> 17;
	wander_rng ^= wander_rng << 5;
	return (float)(wander_rng >> 8) / 16777216.0f;
}

/* Wander for secs (new targets every 3 s, glided), then glide to f and hold 20 s. */
static void journey(ll_engine *e, float secs, const float f[LL_NV])
{
	float cur[LL_NV] = {0.5f, 0.5f, 0.5f, 0.5f}, tg[LL_NV] = {0};
	const int n = (int)(secs * hz());
	for (int t = 0; t < n; t++) {
		if (t % (int)(3.0f * hz()) == 0)
			for (int i = 0; i < LL_NV; i++)
				tg[i] = wr();
		if (t % 700 == 0)
			ll_kick(e, t / 700 % LL_NV);           /* a few kicks on the way */
		for (int i = 0; i < LL_NV; i++)
			cur[i] += 0.01f * (tg[i] - cur[i]);
		step(e, cur);
	}
	for (int t = 0; t < (int)(5.0f * hz()); t++) {
		for (int i = 0; i < LL_NV; i++)
			cur[i] += 0.02f * (f[i] - cur[i]);
		step(e, cur);
	}
	hold(e, f, 20.0f);
}

static int cmp_vec(const void *a, const void *b) { return memcmp(a, b, LL_NP * sizeof(float)); }

/* each parameter's range, to compare them */
static float prange(int k)
{
	return k == LP_DETUNE ? 6.0f : k == LP_ARP_RATE ? 11.75f : k == LP_DECAY ? 7.95f :
		k == LP_SWING ? 0.45f : k == LP_CHORD ? 89.0f : 1.0f;
}

static float maxdiff(const ll_engine *a, const ll_engine *b)
{
	float m = 0.0f;
	for (int k = 0; k < LL_NP; k++) {
		const float d = fabsf(a->out.p[k] - b->out.p[k]) / prange(k);   /* each over its range */
		m = d > m ? d : m;
	}
	return m;
}

static void test3(void)
{
	printf("\n3. the 16 corners give the same blend every time; the middle never repeats\n");
	int exact = 0, zero_chaos = 0, calm = 0;
	for (int c = 0; c < 16; c++) {
		/* the rails at slightly different raw positions, both inside the snap */
		float fa[LL_NV], fb[LL_NV];
		for (int i = 0; i < LL_NV; i++) {
			const int up = (c >> (3 - i)) & 1;
			fa[i] = up ? 0.995f : 0.004f;       /* (the snap is the last 3 %) */
			fb[i] = up ? 0.975f : 0.024f;
		}
		ll_init(&A, NULL, 100u + (uint32_t)c);
		ll_init(&B, NULL, 900u + (uint32_t)c);
		journey(&A, 40.0f, fa);
		journey(&B, 75.0f, fb);
		int same = !memcmp(A.out.base, LL_HARBOR[c], sizeof A.out.base) &&
			!memcmp(B.out.base, LL_HARBOR[c], sizeof B.out.base);
		int zc = 1, uc = A.out.coupling == 0.0f && B.out.coupling == 0.0f;
		for (int k = 0; k < LL_NP; k++)
			zc &= A.out.chaos[k] == 0.0f && B.out.chaos[k] == 0.0f;
		for (int i = 0; i < LL_NV; i++)
			uc &= A.out.rate[i] == B.out.rate[i];
		exact += same;
		zero_chaos += zc;
		calm += uc;
		if (!same || !zc || !uc)
			printf("  corner %d%d%d%d %s: blend %s, chaos %s, rates %s\n", c >> 3 & 1, c >> 2 & 1, c >> 1 & 1,
				c & 1, LL_HARBOR_NAME[c], same ? "exact" : "DIFFERS", zc ? "0" : "NOT 0",
				uc ? "uncoupled" : "COUPLED");
	}
	CHECK(exact == 16, "%d of 16 corners: the blend equals the harbor row bit for bit, by two different journeys",
		exact);
	CHECK(zero_chaos == 16, "%d of 16 corners: every chaos term exactly 0", zero_chaos);
	CHECK(calm == 16, "%d of 16 corners: modulators uncoupled (identical rates after different journeys)", calm);

	/* the middle: 15 minutes held, never the same parameter vector twice */
	const float mid[LL_NV] = {0.5f, 0.5f, 0.5f, 0.5f};
	const int n = (int)(900.0f * hz());
	float *vec = malloc((size_t)n * LL_NP * sizeof(float));
	ll_init(&A, NULL, 3);
	hold(&A, mid, 10.0f);
	for (int t = 0; t < n; t++) {
		step(&A, mid);
		memcpy(vec + (size_t)t * LL_NP, A.out.p, LL_NP * sizeof(float));
	}
	qsort(vec, (size_t)n, LL_NP * sizeof(float), cmp_vec);
	int dup = 0;
	for (int t = 1; t < n; t++)
		dup += !memcmp(vec + (size_t)(t - 1) * LL_NP, vec + (size_t)t * LL_NP, LL_NP * sizeof(float));
	free(vec);
	CHECK(dup == 0, "middle held 15 min (%d ticks): %d repeated parameter vectors", n, dup);

	/* open water vs a harbor: nudge one modulator's phase by 1e-4 (jitter off, same seeds) and
	 * see whether the difference grows */
	static const float SPOT[2][LL_NV] = {{0.5f, 0.5f, 0.5f, 0.5f}, {1.0f, 0.0f, 1.0f, 0.0f}};
	static const char *const SPOTN[2] = {"open water (all 0.5)", "harbor 1010 tide"};
	float grow[2];
	for (int s = 0; s < 2; s++) {
		ll_config c;
		ll_config_default(&c);
		c.jitter = 0.0f;
		ll_init(&A, &c, 5);
		ll_init(&B, &c, 5);
		hold(&A, SPOT[s], 30.0f);
		hold(&B, SPOT[s], 30.0f);
		B.ph[0] += 1e-4f;
		float m = 0.0f;
		for (int t = 0; t < (int)(600.0f * hz()); t++) {
			step(&A, SPOT[s]);
			step(&B, SPOT[s]);
			if (t > (int)(300.0f * hz())) {
				const float d = maxdiff(&A, &B);
				m = d > m ? d : m;
			}
		}
		grow[s] = m;
	}
	CHECK(grow[0] > 0.05f, "%s: a 1e-4 nudge to one modulator grows to %.3f of a parameter's range",
		SPOTN[0], (double)grow[0]);
	CHECK(grow[1] < 1e-3f, "%s: the same nudge stays at %.2g (calm: it does not grow)", SPOTN[1],
		(double)grow[1]);

	/* history: the same middle position, reached from the bottom or the top */
	ll_config c;
	ll_config_default(&c);
	c.jitter = 0.0f;
	ll_init(&A, &c, 9);
	ll_init(&B, &c, 9);
	const float bot[LL_NV] = {0, 0, 0, 0}, top[LL_NV] = {1, 1, 1, 1}, at[LL_NV] = {0.4f, 0.55f, 0.45f, 0.6f};
	hold(&A, bot, 60.0f);
	hold(&B, top, 60.0f);
	hold(&A, at, 5.0f);
	hold(&B, at, 5.0f);
	float d0 = 0.0f;
	for (int k = 0; k < LL_NP; k++)
		d0 = fmaxf(d0, fabsf(A.out.base[k] - B.out.base[k]) / prange(k));
	hold(&A, at, 400.0f);
	hold(&B, at, 400.0f);
	float d1 = 0.0f;
	for (int k = 0; k < LL_NP; k++)
		d1 = fmaxf(d1, fabsf(A.out.base[k] - B.out.base[k]) / prange(k));
	CHECK(d0 > 0.05f && d1 < 1e-3f,
		"memory: one position from below vs above: blend differs by %.3f after 5 s, %.1g after 400 s",
		(double)d0, (double)d1);
}

/* ----------------------------------------------------------------------------------------- */
/* 4. spread */

static void spread_run(const float f[LL_NV], float thr, float secs, int vcount[LL_NV], int *notes,
	int *uni, int *same_twice, int *groups4, float *stagger_ms, int *reversals, int ncand)
{
	ll_config c;
	ll_config_default(&c);
	c.spread_threshold = thr;
	ll_init(&A, &c, 21);
	hold(&A, f, 5.0f);
	memset(vcount, 0, LL_NV * sizeof(int));
	*notes = *uni = *same_twice = *groups4 = *reversals = 0;
	*stagger_ms = 0.0f;
	int lastv = -1, lastdir = 0;
	const int ticks = (int)(secs * hz());
	ll_event grp[8];
	int ng = 0;
	for (int t = 0; t < ticks; t++) {
		const int k = step(&A, f);
		for (int j = 0; j < k; j++) {
			const ll_event *x = &ev[j];
			if (!is_note(x))
				continue;
			(*notes)++;
			vcount[x->voice]++;
			if (x->flags & LL_EVF_UNISON) {
				(*uni)++;
				grp[ng++ & 7] = *x;
				if (x->voice == 3 && ng >= 4) {      /* the last of a unison: look at all four */
					const ll_event *g = &grp[(ng - 4) & 7];
					int ok = 1;
					for (int q = 0; q < 4; q++)
						ok &= g[q].voice == q;
					if (ok) {
						(*groups4)++;
						const float st = ((float)(grp[(ng - 1) & 7].tick - g[0].tick) +
							grp[(ng - 1) & 7].frac - g[0].frac) / hz() * 1000.0f / 3.0f;
						*stagger_ms = fmaxf(*stagger_ms, st);
					}
				}
				continue;
			}
			*same_twice += x->voice == lastv;
			if (lastv >= 0) {
				const int dir = ((x->voice - lastv) % ncand + ncand) % ncand == 1 ? 1 : -1;
				*reversals += lastdir && dir != lastdir;
				lastdir = dir;
			}
			lastv = x->voice;
		}
	}
}

static void test4(void)
{
	printf("\n4. spread: one fader up = one voice; four up = unison\n");
	int vc[LL_NV], n, u, st, g4, rv;
	float sm;
	const float one[LL_NV] = {0.3f, 1.0f, 0.3f, 0.3f};
	spread_run(one, 0.85f, 300.0f, vc, &n, &u, &st, &g4, &sm, &rv, 4);
	CHECK(n > 50 && vc[0] == n && u == 0, "1 up (F2): %d notes, all on voice 1 (the bass): %d/%d/%d/%d",
		n, vc[0], vc[1], vc[2], vc[3]);
	const float four[LL_NV] = {1.0f, 1.0f, 1.0f, 1.0f};
	spread_run(four, 0.85f, 120.0f, vc, &n, &u, &st, &g4, &sm, &rv, 4);
	CHECK(n > 50 && u == n && g4 * 4 == n && sm < 0.01f,
		"4 up (1111): %d notes, all in unison groups of four (%d groups), stagger %.2f ms at the top",
		n, g4, (double)sm);
	const float near4[LL_NV] = {0.88f, 0.88f, 0.88f, 0.88f};
	spread_run(near4, 0.85f, 120.0f, vc, &n, &u, &st, &g4, &sm, &rv, 4);
	CHECK(g4 > 10 && sm > 0.5f && sm < 8.0f, "4 just past the threshold (raw 0.88): stagger %.2f ms between voices",
		(double)sm);
	const float two[LL_NV] = {1.0f, 1.0f, 0.3f, 0.3f};
	spread_run(two, 0.85f, 300.0f, vc, &n, &u, &st, &g4, &sm, &rv, 2);
	CHECK(n > 50 && vc[2] == 0 && vc[3] == 0 && st == 0,
		"2 up (F1, F2): round-robin over voices 1-2 (%d/%d), %d same-voice repeats", vc[0], vc[1], st);
	const float three[LL_NV] = {1.0f, 1.0f, 1.0f, 0.3f};
	spread_run(three, 0.85f, 300.0f, vc, &n, &u, &st, &g4, &sm, &rv, 3);
	CHECK(n > 50 && vc[3] == 0 && st == 0,
		"3 up (F1-F3): round-robin over voices 1-3 (%d/%d/%d), %d same-voice repeats, %d turns back (a reverse or a skip)",
		vc[0], vc[1], vc[2], st, rv);
	const float mid[LL_NV] = {0.6f, 0.6f, 0.6f, 0.6f};
	spread_run(mid, 0.5f, 120.0f, vc, &n, &u, &st, &g4, &sm, &rv, 4);
	CHECK(n > 0 && u == n, "threshold set to 0.5: all four at 0.6 count as up, %d of %d notes in unison", u, n);
}

/* ----------------------------------------------------------------------------------------- */
/* 5. zeta */

static void test5(void)
{
	printf("\n5. zeta: dips in |zeta| thin the arp out to nothing, then it returns\n");
	ll_init(&A, NULL, 31);
	ll_source_set(&A, LL_SRC_ZETA);
	const float f[LL_NV] = {1.0f, 0.5f, 1.0f, 0.0f};
	hold(&A, f, 5.0f);
	const int ticks = (int)(1200.0f * hz());
	float *mag = malloc((size_t)ticks * sizeof(float));
	int *cnt = calloc((size_t)ticks, sizeof(int));
	const uint32_t t0 = A.tick;
	for (int t = 0; t < ticks; t++) {
		const int k = step(&A, f);
		mag[t] = A.out.zeta_mag;
		for (int j = 0; j < k; j++)
			if (is_note(&ev[j]) && ev[j].tick >= t0 && ev[j].tick - t0 < (uint32_t)ticks)
				cnt[ev[j].tick - t0]++;
	}
	/* notes per second by |zeta| */
	static const float EDGE[5] = {0.0f, 0.1f, 0.35f, 1.0f, 1e9f};
	double nb[4] = {0}, tb[4] = {0};
	for (int t = 0; t < ticks; t++)
		for (int b = 0; b < 4; b++)
			if (mag[t] >= EDGE[b] && mag[t] < EDGE[b + 1]) {
				nb[b] += cnt[t];
				tb[b] += 1.0 / hz();
			}
	printf("  notes per second by |zeta|:  <0.1: %.2f   0.1-0.35: %.2f   0.35-1: %.2f   >1: %.2f\n",
		nb[0] / (tb[0] + 1e-9), nb[1] / (tb[1] + 1e-9), nb[2] / (tb[2] + 1e-9), nb[3] / (tb[3] + 1e-9));
	/* each passage near a zero: silent around the minimum, notes again within 10 s after */
	int zeros = 0, silent = 0, back = 0;
	const int W = (int)(0.25f * hz()), R = (int)(10.0f * hz());
	for (int t = W; t < ticks - R; t++) {
		if (!(mag[t] < 0.05f && mag[t] <= mag[t - 1] && mag[t] < mag[t + 1]))
			continue;
		zeros++;
		int around = 0, after = 0;
		for (int q = t - W; q <= t + W; q++)
			around += cnt[q];
		for (int q = t + W; q < t + R; q++)
			after += cnt[q];
		silent += around == 0;
		back += after > 0;
		t += W;
	}
	CHECK(nb[0] == 0.0 && nb[3] / tb[3] > 0.5, "no notes while |zeta| < 0.1 (silent under %.2f); %.2f a second "
		"while |zeta| > 1", (double)A.cfg.zeta_floor, nb[3] / tb[3]);
	CHECK(zeros > 20 && silent == zeros && back >= zeros - 1,
		"%d zeros passed: %d silent for 0.5 s around the zero, %d with notes again within 10 s", zeros, silent,
		back);
	free(mag);
	free(cnt);
}

/* ----------------------------------------------------------------------------------------- */
/* 6. cost and timing */

static double now_s(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + 1e-9 * (double)ts.tv_nsec;
}

static void cost(const char *what, const float f[LL_NV])
{
	ll_init(&A, NULL, 41);
	hold(&A, f, 5.0f);
	const int n = (int)(3600.0f * hz());
	int notes = 0, maxev = 0;
	double qerr_sum = 0, qerr_max = 0, serr_max = 0;
	const double t0 = now_s();
	for (int t = 0; t < n; t++) {
		const int k = step(&A, f);
		maxev = k > maxev ? k : maxev;
		for (int j = 0; j < k; j++) {
			if (ev[j].type != LL_EV_NOTE)
				continue;
			notes++;
			/* fired as soon as its control tick runs: early by frac of a tick */
			const double q = (double)ev[j].frac / (double)hz() * 1000.0;
			qerr_sum += q;
			qerr_max = q > qerr_max ? q : qerr_max;
			/* placed in the 1 ms sub-block it falls in, as Glag's engine runs */
			const double s = fmod(q, 1.0);
			serr_max = s > serr_max ? s : serr_max;
		}
	}
	const double el = now_s() - t0;
	printf("  %-22s %8.0f ns a tick on this computer (%.4f %% of real time); %d notes/hour, at most %d events in a tick\n",
		what, el / n * 1e9, 100.0 * el / (n / (double)hz()), notes, maxev);
	printf("  %-22s fired when its 100 Hz tick runs: off by %.2f ms on average, %.2f ms at most; "
		"placed in Glag's 1 ms sub-blocks: at most %.2f ms\n", "", qerr_sum / (notes + 1e-9), qerr_max, serr_max);
	CHECK(A.dropped == 0, "%s: no event dropped from the queue", what);
}

static void test6(void)
{
	printf("\n6. cost per control tick and event timing (the engine only; the sound is the device's)\n");
	const float one[LL_NV] = {0.3f, 1.0f, 0.3f, 0.3f};
	const float four[LL_NV] = {1.0f, 1.0f, 1.0f, 1.0f};
	const float mid[LL_NV] = {0.5f, 0.5f, 0.5f, 0.5f};
	cost("1 voice (F2 up)", one);
	cost("unison (1111)", four);
	cost("open water (all 0.5)", mid);
	printf("  (the Cortex-M4F cycle count is host/ll_cpu.py's: run_tests.sh runs it when the ARM\n"
		"   compiler and the Python unicorn module are there)\n");
}

/* ----------------------------------------------------------------------------------------- */
/* 7. v5: the melody writer (after Glag's noir and city pop phrase writers) */

typedef struct { int n, ans, same, lo, hi, ans_lo; double sum, ans_sum, gap_max; uint32_t hash; } mel_run;

static void melody_run(const float f[LL_NV], int on, unsigned seed, float secs, mel_run *m)
{
	ll_config c;
	ll_config_default(&c);
	c.harbor_modes = 2;          /* the page's settings */
	c.latch_s = 16.0f;
	c.roll = 1;
	c.time_shapes = 1;
	c.grid_lock = 1;
	c.phrasing = 1;
	c.gchords = 1;
	c.melody = on;
	ll_init(&A, &c, seed);
	memset(m, 0, sizeof *m);
	m->lo = 999;
	m->ans_lo = 999;
	m->hash = 2166136261u;
	double last = -1.0, prev_t = -1.0;
	const int n = (int)(secs * hz());
	for (int t = 0; t < n; t++) {
		const int k = step(&A, f);
		for (int j = 0; j < k; j++) {
			const ll_event *x = &ev[j];
			if (x->type != LL_EV_NOTE || !(x->flags & (LL_EVF_MELODY | LL_EVF_ANSWER)))
				continue;
			const double at = ((double)x->tick + x->frac) / hz();
			if (x->flags & LL_EVF_ANSWER) {
				m->ans++;
				m->ans_sum += x->note;
				m->ans_lo = x->note < m->ans_lo ? x->note : m->ans_lo;
				continue;
			}
			m->n++;
			m->sum += x->note;
			m->lo = x->note < m->lo ? x->note : m->lo;
			m->hi = x->note > m->hi ? x->note : m->hi;
			m->same += at == prev_t;
			if (last >= 30.0 && at - last > m->gap_max)   /* (after the first half-minute) */
				m->gap_max = at - last;
			last = prev_t = at;
			m->hash = (m->hash ^ (uint32_t)x->note ^ (x->tick << 8)) * 16777619u;
		}
	}
}

static void test7(void)
{
	printf("\n7. v5: the melody writer\n");
	static const float embers[LL_NV] = {0, 0, 0, 1}, bloom[LL_NV] = {1, 1, 1, 1},
		lamp[LL_NV] = {1, 1, 0, 0}, room[LL_NV] = {0, 0, 0, 0};
	mel_run m, b, l, r, off, again;
	melody_run(embers, 1, 7, 300.0f, &m);
	const float rate = (float)m.n / 300.0f;
	CHECK(m.n > 0 && rate < 2.0f, "embers, 5 min: %d melody notes (%.2f a second: slow, the sax's)", m.n, rate);
	CHECK(m.gap_max >= 2.0, "embers: it breathes (the longest rest %.1f s)", m.gap_max);
	CHECK(m.lo >= 40 && m.hi <= 80, "embers: the line stays in the horn's range (MIDI %d..%d)", m.lo, m.hi);
	CHECK(m.ans > 0 && m.ans_sum / m.ans < m.sum / m.n && m.ans_lo >= 43,
		"embers: %d answers, below the call (mean %.1f under %.1f), none under MIDI 43", m.ans,
		m.ans ? m.ans_sum / m.ans : 0.0, m.n ? m.sum / m.n : 0.0);
	CHECK(m.same == 0, "embers: one melody note at a time (%d at once)", m.same);
	melody_run(embers, 1, 7, 300.0f, &again);
	CHECK(again.hash == m.hash && again.n == m.n, "the same seed writes the same line (%08x)", (unsigned)m.hash);
	melody_run(bloom, 1, 7, 300.0f, &b);
	CHECK(b.n > m.n, "full bloom's city pop hook is busier than embers' noir (%d against %d notes)", b.n, m.n);
	melody_run(lamp, 1, 7, 300.0f, &l);
	CHECK(l.n > 0 && l.same == 0, "lamplight: %d melody notes, one at a time", l.n);
	melody_run(room, 1, 7, 120.0f, &r);
	CHECK(r.n == 0 && r.ans == 0, "room tone has no melody (%d notes)", r.n);
	melody_run(embers, 0, 7, 120.0f, &off);
	CHECK(off.n == 0 && off.ans == 0, "melody off: no melody notes (%d)", off.n);
}

/* ----------------------------------------------------------------------------------------- */
/* 8. v14: the visit: a deal on arrival, the arc again, bolder rounds, home, a new home */
static void page_cfg(ll_engine *e, unsigned seed)
{
	ll_config c;
	ll_config_default(&c);
	c.harbor_modes = 2;
	c.latch_s = 16.0f;
	c.roll = 1;
	c.time_shapes = 1;
	c.grid_lock = 1;
	c.phrasing = 1;
	c.gchords = 1;
	c.melody = 1;
	ll_init(e, &c, seed);
}
static void test8(void)
{
	printf("\n8. v14: visits and deals\n");
	static const float embers[LL_NV] = {0, 0, 0, 1}, umb[LL_NV] = {0, 1, 0, 0},
		mid[LL_NV] = {0.5f, 0.5f, 0.5f, 0.5f}, geiger[LL_NV] = {0, 0, 1, 1};
	page_cfg(&A, 7);
	hold(&A, embers, 100.0f);
	CHECK(A.out.latched == 1 && A.out.arc_pos > 0.35f, "embers after 100 s: latched, %.0f%% through the arc",
		(double)(100.0f * A.out.arc_pos));
	hold(&A, umb, 20.0f);
	CHECK(A.out.latched == 4 && A.out.arc_pos < 25.0f / 240.0f && A.out.arc_loop == 0,
		"arriving at umbrella starts the arc again (%.1f s in, round %d)", (double)(240.0f * A.out.arc_pos),
		A.out.arc_loop);
	const int key0 = A.out.key, ga0 = A.gprog_a, src0 = A.src_type;
	const uint32_t rolls0 = A.out.rolls;
	float adv[9];
	int keys[9], ok_rounds = 1;
	for (int r = 0; r < 9; r++) {
		while (A.out.arc_loop == r % 8 && !(r == 8 && A.out.arc_loop == 0 && A.out.rolls != rolls0))
			step(&A, umb);
		hold(&A, umb, 1.0f);
		adv[r] = A.out.adventure;
		keys[r] = A.out.key;
		if (r < 7 && A.out.arc_loop != r + 1)
			ok_rounds = 0;
	}
	CHECK(ok_rounds && adv[0] > 0.3f && adv[0] < 0.4f && adv[1] > 0.6f && adv[2] > 0.99f && adv[3] == 0.0f,
		"rounds 2-5 (four minutes each): bolder %.2f, %.2f, %.2f, then home %.2f", (double)adv[0],
		(double)adv[1], (double)adv[2], (double)adv[3]);
	CHECK(keys[3] == key0 && keys[7] != -1, "home again: the key back where it was (%d; boldest %d)", keys[3], keys[2]);
	CHECK(A.out.rolls == rolls0 + 1 && A.out.arc_loop == 0,
		"after two rounds home (eight arcs) a new home is dealt: rolls %u -> %u", (unsigned)rolls0,
		(unsigned)A.out.rolls);
	(void)ga0;
	(void)src0;
	/* a short leave carries on; a long one deals again */
	page_cfg(&A, 9);
	hold(&A, embers, 60.0f);
	const float p0 = A.out.arc_pos;
	hold(&A, mid, 10.0f);
	hold(&A, embers, 20.0f);
	CHECK(A.out.arc_pos > p0 && A.out.rolls == 1, "away 10 s and back: the arc carries on (%.0f%% -> %.0f%%), no roll",
		(double)(100.0f * p0), (double)(100.0f * A.out.arc_pos));
	hold(&A, mid, 60.0f);
	hold(&A, embers, 20.0f);
	CHECK(A.out.arc_pos < 25.0f / 240.0f && A.out.rolls == 2, "away a minute and back: a new visit (%.1f s in, rolls %u)",
		(double)(240.0f * A.out.arc_pos), (unsigned)A.out.rolls);
	/* the arc by the time */
	ll_time_set(&A, 8.0f);
	hold(&A, embers, 1.0f);
	const float s8 = A.out.arc_s;
	ll_time_set(&A, 0.125f);
	hold(&A, embers, 1.0f);
	CHECK(s8 > 84.0f && s8 < 86.0f && A.out.arc_s > 670.0f && A.out.arc_s < 690.0f,
		"the arc at x8 %.0f s, at /8 %.0f s (the square root of the time)", (double)s8, (double)A.out.arc_s);
	/* the harbors kept as they were: a plain home */
	page_cfg(&A, 7);
	hold(&A, geiger, 30.0f);
	CHECK(A.d.mret == 0.0f && A.d.reg == 0 && A.d.arc == 0 && A.d.arp_arc == 0.0f,
		"Geiger (kept as it was): its home deal changes nothing of its own");
	page_cfg(&A, 7);
	hold(&A, embers, 30.0f);
	CHECK(A.d.mret > 0.2f && A.d.home_p > 0.1f, "embers (the review's): its home deal %.2f motif back, %.2f home",
		(double)A.d.mret, (double)A.d.home_p);
	/* the same seed deals the same */
	page_cfg(&A, 11);
	page_cfg(&B, 11);
	int same = 1;
	for (int t = 0; t < (int)(1000.0f * hz()); t++) {
		step(&A, umb);
		step(&B, umb);
		if (A.out.adventure != B.out.adventure || A.out.key != B.out.key || A.out.arc_shape != B.out.arc_shape)
			same = 0;
	}
	CHECK(same && A.out.arc_loop >= 4, "the same seed deals the same rounds (%d rounds)", A.out.arc_loop);
}

int main(int argc, char **argv)
{
	const int only = argc > 1 ? atoi(argv[1]) : 0;
	printf("Living LFO, Phase 0 checklist\n");
	if (!only || only == 1) test1();
	if (!only || only == 2) test2();
	if (!only || only == 3) test3();
	if (!only || only == 4) test4();
	if (!only || only == 5) test5();
	if (!only || only == 6) test6();
	if (!only || only == 7) test7();
	if (!only || only == 8) test8();
	printf("\n%s: %d failed\n", failures ? "FAILED" : "all passed", failures);
	return failures ? 1 : 0;
}

/* match SECONDS H: harbor H at x1: each part of v23's alone, and every instrument on the same notes: loudness */
#include "duo.h"
#include <time.h>
#ifdef NEW                              /* (only those added last) */
static const int VO[] = {NEW, -1};
#else
static const int VO[] = {3, 10, 42, 27, 23, 4, 40, 6, 28, 1, 11, 22, 32, 12, 43, 7, 34, 36, 29, 16, 37, 31, 8, 18, 30, 17, 13, 14, 9, 19, 0, 44, 2, 38, 5, 20, 21, 35, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111, -1};
#endif
#ifdef NEW
#define KITS 1
#define KIT(i) 223
#else
#define KITS 41
#define KIT(i) (200 + ((i) < 15 ? (i) : (i) < 19 ? 5 + (i) : 11 + (i)))
#endif
int main(int c, char **v)
{
	const int s = atoi(v[1]), h = atoi(v[2]), only = c > 3 ? atoi(v[3]) : -1;
	duo();
	const int nt = 100 * s, w0 = 200;
	tick_t *K = malloc(sizeof(tick_t) * (size_t)nt);
	float les[48];
	double ref[LG_N];
	static loud l;
	static tint own, his;
	/* the notes, once, with everything as it is */
	const float ts = c > 4 ? (float)atof(v[4]) : 1.0f;
	lw_time_set(ts);
	lc_init(7u + (unsigned)h);
	int have[LG_N] = {0};
	static float amp[LG_N][20000]; int na[LG_N] = {0};
	loud0(&l);
	lt_look = 1;
	float pad = 0; int npad = 0;
	for (int t = 0; t < nt; t++) {
		at(h);
		const float *p = lc_tick();
		keep(&K[t]);
		memcpy(K[t].out, p, sizeof K[t].out);
		if (t >= w0) loud1(&l, p, 480);
		for (int i = 0; i < lt_evn; i++) { const float *e = &lt_ev[LT_EVW * i]; const int g = (int)e[2], k = (int)e[1]; if (k != LE_OFF && k != LE_GOFF && k != LE_CHORD) { have[g]++; if (na[g] < 20000) amp[g][na[g]++] = e[4]; } }
		if (t >= w0) { pad += lt_ctl[LC_PAD]; npad++; }
	}
	memcpy(les, lc_les(), sizeof les);
	const double whole = lufs(&l);
	have[LG_PAD] = lt_sum[LG_PAD] > 0; have[LG_WIND] = lt_sum[LG_WIND] > 0; have[LG_SIREN] = lt_sum[LG_SIREN] > 0;
	printf("{\"h\":%d,\"whole\":%.1f,\"parts\":{", h, whole);
	int first = 1;
	for (int g = 0; g < LG_N; g++) {
		if (!have[g] || (only >= 0 && g != only)) continue;
		if ((h == 1) != (g >= LG_CH0)) continue;
		/* its level by itself */
		for (int k = 0; k < LG_N; k++) lc_part(k, k == g, 1.0f);
		lc_init(7u + (unsigned)h);
		loud0(&l); tint0(&own);
		for (int t = 0; t < nt; t++) { at(h); const float *p = lc_tick(); if (t >= w0) { loud1(&l, p, 480); tint1(&own, p, 480); } }
		ref[g] = lufs(&l);
		for (int i = 0; i < na[g]; i++) for (int j = i + 1; j < na[g] && na[g] < 3000; j++) if (amp[g][j] < amp[g][i]) { const float x = amp[g][i]; amp[g][i] = amp[g][j]; amp[g][j] = x; }
		const float r = g == LG_PAD ? pad / (float)npad : g >= LG_CH0 || g == LG_WIND || g == LG_SIREN || g == LG_HAMMER ? 1.0f : na[g] ? amp[g][na[g] * 3 / 4] : 1.0f;
		printf("%s\"%d\":{\"ref\":%.4g,\"own\":%.1f,\"by\":{", first ? "" : ",", g, r, ref[g]);
		first = 0;
		int ff = 1, kit = g == LG_DRUMS || g == LG_HATS || (h == 1 && g == LG_CH0), cp = g == LG_WIND || g == LG_SIREN || g == LG_HAMMER;
		for (int i = 0; ; i++) {
			int in;
			if (cp) { if (i) break; in = 400; }
			else if (kit) { if (i >= KITS) break; in = KIT(i); }
			else { if (VO[i] < 0) break; in = VO[i]; }
			for (int k = 0; k < LG_N; k++) q_set(k, 0, -1.0f);
			q_init(5u);
			q_world(2, h == 1);
			memcpy(q_les(), les, sizeof les);
			q_set(g, 0, (float)in);
			q_set(g, 12, r);
			q_set(g, 1, 1.0f);
			loud0(&l); tint0(&his);
			q_cost0();
			for (int t = 0; t < nt; t++) { const float *p = give(&K[t]); if (t >= w0) { loud1(&l, p, 480); tint1(&his, p, 480); } }
			printf("%s\"%d\":[%.1f,%.2f,%.1f,%.1f,%.1f]", ff ? "" : ",", in, lufs(&l), l.pk, q_cost(0), q_cost(1), apart(&own, &his));
			ff = 0;
		}
		printf("}}");
		fflush(stdout);
	}
	printf("}}\n");
	return 0;
}

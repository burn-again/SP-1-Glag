/* dials A OF: which dials change what each instrument plays: every A-th of OF. A line (1110's), a slow line (1001's), a pad's chords (1010's), a kit (1110's); 12 s */
#include "duo.h"
#ifdef NEW                              /* (only those added last) */
static const int VO[] = {33, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 223, -1};
#else
static const int VO[] = {3, 10, 42, 27, 23, 4, 40, 6, 28, 1, 11, 22, 32, 12, 43, 7, 34, 36, 29, 16, 37, 31, 8, 18, 30, 17, 13, 14, 9, 19, 0, 44, 2, 38, 5, 20, 21, 35, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
	200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214, 220, 221, 222, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, -1};
#endif
/* bit, field, value */
static const float D[][3] = {{1, 5, -0.6f}, {1, 5, 0.6f}, {2, 6, -0.6f}, {2, 6, 0.6f}, {4, 7, 0.6f}, {8, 8, 0.6f}, {16, 9, 0.0f}, {16, 9, 1.0f}, {32, 4, -1}, {64, 11, 1}, {128, 10, 1}, {256, 2, 500}, {256, 3, 800}};
int main(int c, char **v)
{
	const int A = atoi(v[1]), OF = atoi(v[2]), nt = 700;
	duo();
	static tick_t *K[4];
	static const int HG[4][2] = {{14, LG_ARP}, {9, LG_LOW}, {10, LG_PAD}, {14, LG_DRUMS}};
	static const float REF[4] = {0.133f, 0.25f, 0.86f, 0.75f};
	for (int k = 0; k < 4; k++) {
		K[k] = malloc(sizeof(tick_t) * (size_t)nt);
		lw_time_set(1.0f); lc_init(7u + (unsigned)HG[k][0]);
#ifndef NEW
		lc_quiet(1);
#endif
		for (int t = -1500; t < nt; t++) { at(HG[k][0]); const float *w = lc_tick(); if (t >= 0) { keep(&K[k][t]); memcpy(K[k][t].out, w, sizeof K[k][t].out); } }
		if (!A) { int n = 0; for (int t = 0; t < nt; t++) for (int i = 0; i < K[k][t].n; i++) n += (int)K[k][t].ev[9 * i + 2] == HG[k][1] && K[k][t].ev[9 * i + 1] != LE_OFF; fprintf(stderr, "%d: %d events\n", HG[k][0], n); }
	}
	static float a[1200 * 960];
	static tint x, y; static loud p, q; double n0 = 0, n1 = 0;
	for (int i = A; VO[i < 0 ? 0 : i] >= 0 && i < (int)(sizeof VO / sizeof VO[0]) - 1; i += OF) {
		int m = 0;
		for (int k = 0; k < 4; k++) {
			if ((VO[i] >= 200) != (k == 3)) continue;
			const int g = HG[k][1];
			/* (once more as it is: how far apart two runs of the same are) */
			for (int d = -2; d < (int)(sizeof D / sizeof D[0]); d++) {
				if (d >= 0 && (m & (int)D[d][0])) continue;
				for (int j = 0; j < LG_N; j++) { q_set(j, 0, -1.0f); for (int f = 1; f < 14; f++) q_set(j, f, f == 1 || f == 12 ? 1.0f : f == 9 ? -1.0f : 0.0f); }
				q_set(g, 0, (float)VO[i]); q_set(g, 12, REF[k]);
				if (d >= 0) q_set(g, (int)D[d][1], D[d][2]);
				q_init(5); q_world(2, 0);
				tint0(d == -2 ? &x : &y); loud0(d == -2 ? &p : &q);
				double e = 0, s = 0;
				for (int t = 0; t < nt; t++) {
					const float *o = give(&K[k][t]);
					if (d == -2) { memcpy(a + 960 * t, o, 960 * sizeof(float)); tint1(&x, o, 480); loud1(&p, o, 480); }
					else { for (int n = 0; n < 960; n++) { const float z = o[n] - a[960 * t + n]; e += (double)z * z; s += (double)a[960 * t + n] * a[960 * t + n]; } tint1(&y, o, 480); loud1(&q, o, 480); }
				}
				const double a1 = apart(&x, &y), l1 = fabs(lufs(&p) - lufs(&q));
				if (d == -1) { n0 = a1; n1 = l1; }
				if (d >= 0 && (a1 > 0.4 + 1.6 * n0 || l1 > 0.35 + 1.6 * n1)) m |= (int)D[d][0];
			}
		}
		printf("%d %d %.2f %.2f\n", VO[i], m, n0, n1);
		fflush(stdout);
	}
	return 0;
}

/* reach A OF: how high each instrument reaches as it is heard (A-weighted): over that frequency is a fiftieth of it, with notes at 36, 52 and 68, or the kit's three. For the high cut's slider -> build/reach.txt.
 * reach notes: each harbor's parts, the middle of their notes and near the highest -> build/notes.txt */
#include "duo.h"
#ifdef NEW                              /* (only those added last) */
static const int VO[] = {33, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 223, -1};
#else
static const int VO[] = {3, 10, 42, 27, 23, 4, 40, 6, 28, 1, 11, 22, 32, 12, 43, 7, 34, 36, 29, 16, 37, 31, 8, 18, 30, 17, 13, 14, 9, 19, 0, 44, 2, 38, 5, 20, 21, 35, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110, 111,
	200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214, 220, 221, 222, 230, 231, 232, 233, 234, 235, 236, 237, 238, 239, 240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, -1};
#endif
static double aw(double f) { const double q = f * f, r = 1.4884e8 * q * q / ((q + 424.36) * sqrt((q + 11599.29) * (q + 544496.41)) * (q + 1.4884e8)); return r * r; }
int main(int c, char **v)
{
	if (!strcmp(v[1], "notes")) {
		for (int h = 0; h < 16; h++) {
			static float n[LG_N][20000]; static int m[LG_N]; memset(m, 0, sizeof m);
			for (int k = 0; k < 2; k++) {
				lw_time_set(k ? 0.25f : 1.0f); lc_init(7u + (unsigned)h); lc_quiet(1);
				for (int t = 0; t < 6000; t++) { at(h); lc_tick(); for (int i = 0; i < lt_evn; i++) { const float *e = &lt_ev[9 * i]; const int g = (int)e[2], w = (int)e[1]; if ((w == LE_ON || w == LE_GON) && m[g] < 19000) n[g][m[g]++] = e[3]; if (w == LE_CHORD) for (int j = 0; j < 5 && m[0] < 19000; j++) if (e[3 + j] > 0) n[0][m[0]++] = e[3 + j]; } }
			}
			for (int g = 0; g < LG_N; g++) if (m[g]) { qsort(n[g], (size_t)m[g], sizeof(float), fcmp); printf("%d %d %.1f %.1f\n", h, g, n[g][m[g] / 2], n[g][m[g] * 9 / 10]); }
		}
		return 0;
	}
	duo();
	static tick_t K; K.space[0] = 0.3f; K.space[1] = 0.4f; K.space[2] = 3; K.space[3] = 0.1f; K.space[4] = 0.5f; K.space[5] = 90;
	for (int i = 0; i < 10; i++) for (int k = 0; k < LC_N; k++) K.ctl[LC_N * i + k] = k == LC_OPEN || k == LC_STIR ? 0 : k == LC_PAD_OPEN ? 3.5f : 1;
	for (int i = 0; i < 480; i++) K.out[2 * i] = K.out[2 * i + 1] = 0.2f * (float)((i % 160) - 80) / 80.0f;      /* (something to catch: a saw at 300 Hz) */
	for (int i = atoi(v[1]); i < (int)(sizeof VO / sizeof VO[0]) - 1; i += atoi(v[2])) {
		const int kit = VO[i] >= 200, g = kit ? LG_DRUMS : LG_BASS; printf("%d", VO[i]);
		for (int p = 0; p < (kit ? 1 : 3); p++) {
			for (int j = 0; j < LG_N; j++) { q_set(j, 0, -1.0f); for (int f = 1; f < 14; f++) q_set(j, f, f == 1 || f == 12 ? 1.0f : f == 9 ? -1.0f : 0.0f); }
			q_set(g, 0, (float)VO[i]); q_init(5); q_world(2, 0);
			static double e[512]; memset(e, 0, sizeof e); static float b[1024], re[1024], im[1024]; int n = 0;
			for (int t = 0; t < 300; t++) {
				K.n = 0;
				if (t % 60 == 10) { float *x = K.ev; K.n = 1; memset(x, 0, 36); x[1] = kit ? LE_DRUM : LE_ON; x[2] = (float)g; if (kit) { x[3] = (float)((t / 60) % 4 == 0 ? 0 : (t / 60) % 4 == 1 ? 1 : 3); x[4] = 0.7f; } else { x[3] = 36.0f + 16.0f * (float)p; x[4] = 0.8f; x[5] = 0.4f; x[6] = (float)t; x[7] = 0.8f; } }
				const float *o = give(&K);
				for (int j = 0; j < 480; j += 2) { b[n++] = 0.5f * (o[2 * j] + o[2 * j + 1]); if (n == 1024) { for (int k = 0; k < 1024; k++) { re[k] = b[k] * (0.5f - 0.5f * cosf(6.2831853f * (float)k / 1024.0f)); im[k] = 0; } fft(re, im); for (int k = 1; k < 512; k++) e[k] += (re[k] * re[k] + im[k] * im[k]) * aw(k * 23.4375); n = 0; } }
			}
			double all = 0, s = 0; for (int k = 1; k < 512; k++) all += e[k];
			int k = 511; for (; k > 1; k--) { s += e[k]; if (s > 0.02 * all) break; }
			printf(" %.0f", k * 23.4375);
		}
		puts(""); fflush(stdout);
	}
	return 0;
}

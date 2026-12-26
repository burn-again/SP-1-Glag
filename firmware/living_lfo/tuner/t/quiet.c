/* quiet A OF SECONDS: with every part let go, are the notes and the controls v23's own? For each harbor and three stops: events of each kind in both, how many of one are
 * found in the other (same tick +-1, kind, part, note), and the controls' mean difference */
#include "duo.h"
typedef struct { int t, k, g; float n, a; } E;
static E e[2][60000]; static int ne[2]; static float ct[2][13000][LC_N];
int main(int c, char **v)
{
	const int T = 100 * atoi(v[3]);
	static const float TS[3] = {1.0f, 0.125f, 8.0f};
	for (int i = atoi(v[1]); i < 48; i += atoi(v[2])) {
		const int h = i / 3;
		for (int m = 0; m < 2; m++) {
			for (int g = 0; g < LG_N; g++) lc_part(g, !m, 1.0f);
			lw_time_set(TS[i % 3]); lc_init(7u + (unsigned)h); ne[m] = 0;
			for (int t = 0; t < T; t++) {
				at(h); lc_tick();
				for (int j = 0; j < lt_evn && ne[m] < 60000; j++) { const float *q = lt_ev + 9 * j; e[m][ne[m]++] = (E){t, (int)q[1], (int)q[2], q[3], q[4]}; }
				memcpy(ct[m][t], lt_ctl + LC_N * 5, sizeof ct[m][t]);
			}
		}
		int hit = 0; double lv = 0; int j0 = 0; static char used[60000]; memset(used, 0, sizeof used);
		for (int a = 0; a < ne[0]; a++) {
			while (j0 < ne[1] && e[1][j0].t < e[0][a].t - 1) j0++;
			for (int b = j0; b < ne[1] && e[1][b].t <= e[0][a].t + 1; b++)
				if (!used[b] && e[0][a].k == e[1][b].k && e[0][a].g == e[1][b].g && fabsf(e[0][a].n - e[1][b].n) < 0.02f) { used[b] = 1; hit++; lv += fabs(e[0][a].a - e[1][b].a); break; }
		}
		printf("%2d x%-5g notes %5d %5d same %5.1f%% lev %.3f |", h, TS[i % 3], ne[0], ne[1], ne[0] ? 100.0 * hit / ne[0] : 100.0, hit ? lv / hit : 0);
		for (int k = 0; k < LC_N; k++) { double d = 0, s = 1e-9; for (int t = 0; t < T; t++) d += fabs(ct[0][t][k] - ct[1][t][k]), s += fabs(ct[0][t][k]); if (d / s > 0.03 && d / T > 1e-4) printf(" c%d %.2g/%.2g", k, d / T, s / T); }
		puts("");
	}
	return 0;
}

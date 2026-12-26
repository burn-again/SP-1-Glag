/* survey SECONDS H0 STEP: v23 as its page plays it: a harbor's parts at each stop, as JSON */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include "../lt.h"
float *lc_tick(void); void lc_init(uint32_t); void lw_faders(float, float, float, float); void lw_time_set(float); float *lc_seen(void); int lw_part_timbre(int); float *lw_state(void); float *lc_les(void);
static const int OF[9] = {LG_LOW, LG_ARP, LG_ARP, LG_ARP, LG_MEL, LG_ANS, LG_BASS, LG_COMP, LG_MORE};
static int cmp(const void *a, const void *b) { const float x = *(const float *)a, y = *(const float *)b; return x < y ? -1 : x > y; }
#define MX 20000
static float amp[LG_N][MX], len[LG_N][MX], note[LG_N][MX], ctl[LC_N][MX * 2];
int main(int c, char **v)
{
	const int s = atoi(v[1]), h0 = atoi(v[2]), st = atoi(v[3]);
	for (int h = h0; h < 16; h += st)
		for (int k = -3; k <= 3; k++) {
			lw_time_set(ldexpf(1.0f, k));
			lc_init(7u + (unsigned)h);
			lt_look = 1;
			int n[LG_N] = {0}, over = 0, lanes[9] = {0}, hats[3] = {0}, nc = 0, tm[LG_N][64] = {{0}}, tv[64], ntv = 0;
			double out = 0;
			for (int g = 0; g < LG_N; g++) lt_sum[g] = lt_act[g] = lt_seen[g] = 0;
			for (int t = 0; t < 100 * s; t++) {
				lw_faders((float)(h >> 3 & 1), (float)(h >> 2 & 1), (float)(h >> 1 & 1), (float)(h & 1));
				const float *p = lc_tick();
				for (int i = 0; i < 960; i++) out += p[i] * p[i];
				over += lt_evn >= LT_EVN;
				for (int i = 0; i < lt_evn; i++) {
					const float *e = &lt_ev[LT_EVW * i];
					const int g = (int)e[2], kd = (int)e[1];
					if (kd == LE_DRUM) lanes[(int)e[3]]++;
					if (kd == LE_HAT) hats[(int)e[3]]++;
					if (kd != LE_OFF && kd != LE_GOFF && n[g] < MX) { amp[g][n[g]] = e[4]; len[g][n[g]] = e[5]; note[g][n[g]] = e[3]; n[g]++; }
				}
				if (t % 10 == 0 && nc < 2 * MX) { for (int q = 0; q < LC_N; q++) ctl[q][nc] = lt_ctl[q]; nc++; }
				if (t % 25 == 0) for (int q = 0; q < 9; q++) {
					const int x = lw_part_timbre(q); int j;
					if (x < 0) continue;
					for (j = 0; j < ntv && tv[j] != x; j++) ;
					if (j == ntv && ntv < 64) tv[ntv++] = x;
					if (j < 64) tm[OF[q]][j]++;
				}
			}
			const float *q = lc_seen(), *S = lw_state();
			printf("{\"h\":%d,\"k\":%d,\"out\":%.2f,\"key\":%g,\"mode\":%g,\"over\":%d,\"parts\":{", h, k, 10 * log10(out / (96000.0 * s) + 1e-12), S[76], S[77], over);
			int f = 1;
			for (int g = 0; g < LG_N; g++) {
				if (!(lt_sum[g] > 0) && !n[g] && !(q[g] > 0)) continue;
				const int m = n[g];
				qsort(amp[g], (size_t)m, 4, cmp); qsort(len[g], (size_t)m, 4, cmp); qsort(note[g], (size_t)m, 4, cmp);
				printf("%s\"%d\":{\"db\":%.1f,\"pk\":%.1f,\"act\":%.3f,\"n\":%.1f", f ? "" : ",", g, lt_sum[g] > 0 ? 10 * log10(lt_sum[g] / (48000.0 * s)) : -99.0, q[g] > 0 ? 20 * log10(q[g]) : -99.0, lt_act[g] / (1000.0 * s), m * 60.0 / s);
				if (m) printf(",\"amp\":[%.4g,%.4g,%.4g],\"len\":[%.3g,%.3g,%.3g],\"note\":[%.0f,%.0f,%.0f]", amp[g][m / 10], amp[g][m / 2], amp[g][m * 9 / 10], len[g][m / 10], len[g][m / 2], len[g][m * 9 / 10], note[g][m / 20], note[g][m / 2], note[g][m * 19 / 20]);
				printf(",\"tm\":{");
				int ff = 1;
				for (int j = 0; j < ntv; j++) if (tm[g][j]) { printf("%s\"%d\":%d", ff ? "" : ",", tv[j], tm[g][j]); ff = 0; }
				printf("}}");
				f = 0;
			}
			printf("},\"lanes\":[");
			for (int i = 0; i < 9; i++) printf("%s%d", i ? "," : "", lanes[i]);
			printf("],\"hats\":[%d,%d,%d],\"ctl\":[", hats[0], hats[1], hats[2]);
			for (int i = 0; i < LC_N; i++) { qsort(ctl[i], (size_t)nc, 4, cmp); printf("%s[%.4g,%.4g,%.4g]", i ? "," : "", ctl[i][nc / 10], ctl[i][nc / 2], ctl[i][nc * 9 / 10]); }
			printf("],\"space\":[%.3g,%.3g,%.3g,%.3g,%.3g,%.4g],\"les\":[", lt_space[0], lt_space[1], lt_space[2], lt_space[3], lt_space[4], lt_space[5]);
			const float *z = lc_les();
			for (int i = 0; i < 48; i++) printf("%s%.3g", i ? "," : "", z[i]);
			printf("]}\n");
			fflush(stdout);
		}
	return (void)c, 0;
}

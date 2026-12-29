/* parts SECONDS H0 STEP: which of a harbor's parts sound, at each stop: rms dB, peak dB, how many at once, events a minute */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include "../lt.h"
float *lc_tick(void); void lw_init(uint32_t); void lw_faders(float, float, float, float); void lw_time_set(float); float *lc_seen(void);
int main(int c, char **v)
{
	const int s = atoi(v[1]), h0 = atoi(v[2]), st = atoi(v[3]);
	for (int h = h0; h < 16; h += st)
		for (int k = -3; k <= 3; k++) {
			lw_time_set(ldexpf(1.0f, k));
			lw_init(7u + (unsigned)h);
			lt_look = 1;
			int n[LG_N] = {0}, over = 0;
			for (int g = 0; g < LG_N; g++) lt_sum[g] = lt_act[g] = lt_seen[g] = 0;
			for (int t = 0; t < 100 * s; t++) {
				lw_faders((float)(h >> 3 & 1), (float)(h >> 2 & 1), (float)(h >> 1 & 1), (float)(h & 1));
				lc_tick();
				over += lt_evn >= LT_EVN;
				for (int i = 0; i < lt_evn; i++) {
					const float *e = &lt_ev[LT_EVW * i];
					if (e[1] != LE_OFF && e[1] != LE_GOFF) n[(int)e[2]]++;
				}
			}
			const float *q = lc_seen();
			printf("%d %d", h, k);
			for (int g = 0; g < LG_N; g++)
				printf(" %.1f/%.1f/%.2f/%.0f", lt_sum[g] > 0 ? 10 * log10(lt_sum[g] / (48000.0 * s)) : -99, q[g] > 0 ? 20 * log10(q[g]) : -99, lt_act[g] / (1000.0 * s), n[g] * 60.0 / s);
			printf("%s\n", over ? " OVER" : "");
		}
	return (void)c, 0;
}

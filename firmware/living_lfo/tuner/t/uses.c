/* SPDX-License-Identifier: MIT
 * which of v23's effects a harbor uses: uses H SECONDS TS -> how far its settings go, and how much goes in (dB) */
#include <stdio.h>
#include <stdlib.h>
double log10(double);
static double ic_, id_, ir_; static long n_;
#define LT_USES(cl, cr, d, v) (ic_ += (double)(cl) * (cl) + (double)(cr) * (cr), id_ += (double)(d) * (d), ir_ += (double)(v) * (v), n_++)
#include "../build/ll_uses.c"
float *lc_tick(void); void lc_init(uint32_t); void lw_faders(float, float, float, float); void lw_time_set(float);
int main(int c, char **v)
{
	const int h = atoi(v[1]), s = atoi(v[2]);
	float m[6] = {0}; double wet = 0;
	lw_time_set((float)atof(v[3]));
	lc_init(7u + (unsigned)h);
	for (int t = 0; t < 100 * s; t++) {
		lw_faders((float)(h >> 3 & 1), (float)(h >> 2 & 1), (float)(h >> 1 & 1), (float)(h & 1));
		lc_tick();
		const float x[6] = {0, snd[S_DLY_MIX] + arr_dly, 0, snd[S_WOW], snd[S_DRIVE], snd[S_LOFI]};
		for (int i = 0; i < 6; i++) m[i] = x[i] > m[i] ? x[i] : m[i];
	}
	printf("%2d x%-5s chorus in %6.1f dB  echo mix %.3f in %6.1f dB  tape %.3f  drive %.3f  lofi %.3f\n", h, v[3], 10 * log10(ic_ / n_ + 1e-20), m[1], 10 * log10(id_ / n_ + 1e-20), m[3], m[4], m[5]);
	return (void)c, (void)wet, 0;
}

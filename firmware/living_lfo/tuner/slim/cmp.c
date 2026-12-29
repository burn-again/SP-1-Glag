/* SPDX-License-Identifier: MIT
 * each part of a harbor by itself, before its sends and the effects, 24 kHz, as v23 has it or as its slim copy: cmp H SECONDS SLIM TS -> stdout, 13 at a time */
#include <stdio.h>
#include <stdlib.h>
extern float cap_out[]; extern int cap_n;
#define LT_TAP(g, x) (cap_n < 13 * 1024 ? cap_out[cap_n++] = (x) : 0.0f)
static int lane_ = -1, only_ = -1;
#define LT_NOT(d) (lane_ >= 0 && (d) != lane_)
#define LT_SHAPE(k, s, y)
#define LT_TR(x) (x)
#include "../ll_synth_c.c"
float *lc_tick(void); void lc_init(uint32_t); void lc_look(int); void lw_faders(float, float, float, float); void lw_time_set(float);
int main(int c, char **v)
{
	const int h = atoi(v[1]), s = atoi(v[2]), slim = atoi(v[3]);
	lw_time_set((float)atof(v[4]));
	lane_ = c > 5 ? atoi(v[5]) : -1;
	only_ = c > 6 ? atoi(v[6]) : -1;                     /* (one part alone slim) */
	for (int g = 0; g < LG_CH0; g++)
		lt_slims(g, slim && (only_ < 0 || g == only_), 0, 0, 1, 1, 1);
	lc_init(getenv("SEED") ? (unsigned)atoi(getenv("SEED")) : 7u + (unsigned)h);
	for (int t = 0; t < 100 * s; t++) {
		lw_faders((float)(h >> 3 & 1), (float)(h >> 2 & 1), (float)(h >> 1 & 1), (float)(h & 1));
		lc_look(1);
		cap_n = 0;
		lc_tick();
		fwrite(cap_out, 4, (size_t)cap_n, stdout);
	}
	return (void)c, 0;
}
float cap_out[13 * 1024]; int cap_n;

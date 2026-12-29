/* SPDX-License-Identifier: MIT
 * a harbor with its effects changed: cal H SECONDS chorus echo room tape drive glue [amount] -> stdout, 48 kHz stereo (cal.py) */
#include <stdio.h>
#include <stdlib.h>
#include "../lt.h"
float *lc_tick(void); void lc_init(uint32_t); void lw_faders(float, float, float, float); void lw_time_set(float);
int main(int c, char **v)
{
	const int h = atoi(v[1]), s = atoi(v[2]);
	lw_time_set(1.0f);
	for (int e = 0; e < 6; e++)
		lt_effects(e, atoi(v[3 + e]));
	lt_amounts(0, 0, -1, c > 9 ? atoi(v[9]) : 2);
	lc_init(7u + (unsigned)h);
	for (int t = 0; t < 100 * s; t++) {
		lw_faders((float)(h >> 3 & 1), (float)(h >> 2 & 1), (float)(h >> 1 & 1), (float)(h & 1));
		fwrite(lc_tick(), 4, 960, stdout);
	}
	return 0;
}

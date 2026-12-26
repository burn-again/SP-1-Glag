/* same N: is the untouched tuner v23's page to the sample? argv: seconds, first harbor, step */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#ifdef TUNER
#define T(x) x
float *lc_tick(void);
#else
#define T(x)
#endif
void lw_init(uint32_t); void lw_faders(float, float, float, float); void lw_time_set(float); float *lw_render(void);
void lw_source(int); void lw_cfg(int, float); void lw_play(int); void lw_volume(float);
/* v23's page as it opens (lc_init in lt_page.c, said again: the plain v23 has none) */
static void start(uint32_t seed)
{
	static const float SET[][2] = {{0, 0}, {1, 0}, {2, 0}, {3, 1}, {9, 0}, {4, 1}, {5, 50}, {13, 0}, {6, 0.85f}, {7, 0}, {8, 2}, {10, 16}, {11, 1}, {12, 1}, {14, 1}, {15, 1}, {16, 1}, {17, 1}, {18, 1}, {19, 1}};
	lw_source(0);
	for (unsigned i = 0; i < sizeof SET / sizeof SET[0]; i++)
		lw_cfg((int)SET[i][0], SET[i][1]);
	lw_play(1);
	lw_volume(0.7f);
	lw_init(seed);
}
int main(int c, char **v)
{
	const int s = atoi(v[1]), h0 = atoi(v[2]), st = atoi(v[3]);
	for (int h = h0; h < 16; h += st)
		for (int k = 0; k < 3; k++) {
			lw_time_set(k == 0 ? 1.0f : k == 1 ? 0.125f : 8.0f);
			start(7u + (unsigned)h);
			uint64_t x = 1469598103934665603ull;
			double e = 0;
			for (int t = 0; t < 100 * s; t++) {
				lw_faders((float)(h >> 3 & 1), (float)(h >> 2 & 1), (float)(h >> 1 & 1), (float)(h & 1));
				float *p =
#ifdef TUNER
					lc_tick();
#else
					lw_render();
#endif
				for (int i = 0; i < 960; i++) {
					uint32_t u;
					memcpy(&u, &p[i], 4);
					x = (x ^ u) * 1099511628211ull;
					e += p[i] * p[i];
				}
			}
			printf("%d %d %016llx %.4g\n", h, k, (unsigned long long)x, e);
		}
	return (void)c, 0;
}

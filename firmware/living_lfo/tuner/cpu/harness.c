/* v23 in full with side C's hooks, as the page runs it, on the cycle model: SCN_H, SCN_TS, WARM, MEAS in ticks of 10 ms;
 * SCN_OUT: a bit for each part that is let go (all: what is left is the note engine); SCN_SLIM: for each that its slim copy plays; SCN_FX: the kinds of its six effects */
#include <stddef.h>
#include <stdint.h>
#include "lt.h"
#define main harness_main_
#define tick harness_tick_
#define reset harness_reset_
#define vectors harness_vectors_
float *lc_tick(void); void lc_init(uint32_t); void lw_faders(float, float, float, float); void lw_time_set(float); void lc_part(int, int, float);
#undef main
#undef tick
#undef reset
#undef vectors
volatile uint32_t mark, lt_mk;
volatile float sink;
int main(void)
{
	lw_time_set(SCN_TS);
	for (int g = 0; g < LG_N; g++)
		if ((SCN_OUT) >> g & 1)
			lc_part(g, 0, 1.0f);
	static const uint8_t K[6] = {SCN_FX};
	for (int g = 0; g < LG_CH0; g++)
		if ((SCN_SLIM) >> g & 1)
			lt_slims(g, 1, 0, 0, 1, 1, 1);
	for (int e = 0; e < 6; e++)
		if (K[e])
			lt_effects(e, K[e]);
	lc_init(7u + SCN_H);
	const float f[4] = {(float)(SCN_H >> 3 & 1), (float)(SCN_H >> 2 & 1), (float)(SCN_H >> 1 & 1), (float)(SCN_H & 1)};
	for (int t = 0; t < WARM + MEAS; t++) {
		lw_faders(f[0], f[1], f[2], f[3]);
		if (t == WARM)
			lt_look = 1;                /* (lt_act: how much of each part sounds) */
		if (t >= WARM)
			mark = 1;
		sink = lc_tick()[7];
		if (t >= WARM)
			mark = 2;
	}
	mark = 3;
	for (;;) {
	}
}
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
static void reset(void)
{
	uint32_t *s = &_sidata, *d = &_sdata;
	while (d < &_edata) *d++ = *s++;
	for (d = &_sbss; d < &_ebss;) *d++ = 0;
	main();
}
__attribute__((used, section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};

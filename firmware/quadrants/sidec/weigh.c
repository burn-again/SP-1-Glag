/* a tuned side C harbor on the cycle model: the tuner's player engine alone, with the notes that v23 hands it. A block is 2 ms, as on the SP-1 */
#include <stddef.h>
#include <stdint.h>
volatile uint32_t mark, lt_mk;
static int measuring;
#define BLOCK_IN(ms) do { if (measuring && !((ms) & 1)) mark = 1; } while (0)
#define BLOCK_OUT(ms) do { if (measuring && ((ms) & 1)) mark = 2; } while (0)
#include "lq.c"
#include DATA
volatile float sink;
int main(void)
{
	lt_mk = 0;
	lq_init(7);
	/* first whoever takes one of Glag's channels */
	for (int g = 0; g < 17; g++) {
		for (int k = 1; k < 14; k++)
			lq_set(g, k, SET[g][k]);
		if (!lq_set(g, 0, SET[g][0]))
			lq_set(g, 0, -2.0f);
	}
	lq_world(0, WD[0]); lq_world(1, WD[1]); lq_world(5, WD[2]); lq_world(6, WD[3]);
	lq_world(2, 0.0f); lq_world(3, WD[4]); lq_world(4, WD[5]);
	lq_init(7u + HARB);
	for (int t = 0; t < WARM + MEAS; t++) {
		const int n = AT[t + 1] - AT[t];
		for (int i = 0; i < 9 * n; i++)
			lt_ev[i] = EV[9 * AT[t] + i];
		for (int ms = 0; ms < 10; ms++)
			for (int i = 0; i < 16; i++)
				lt_ctl[LC_N * ms + i] = CTL_[t][i];
		for (int i = 0; i < 6; i++)
			lt_space[i] = SP[t][i];
		measuring = t >= WARM;
		sink = lq_tick(n)[7];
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

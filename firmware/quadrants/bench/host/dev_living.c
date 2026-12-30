/* SPDX-License-Identifier: MIT
 * The cycle count of the living parts on a Cortex-M4F (dev_rows.py): 0-9 filters on the voice, 10-17 distortions, 20 the same on everything, 40-51 oscillators, 60 the ears alone. tag = job << 4 */
#include <stdint.h>
volatile uint32_t mark; volatile int32_t tag, units;
static int want;
#define MARK(slot, on) do { if ((slot) == want) { mark = (on) ? 1 : 2; if (!(on)) mark = 4; } } while (0)
#include "lab.c"
static float l[N], r[N];
static void weigh(int t, int s, int warm, int n) { want = -1; for (int i = 0; i < warm; i++) lab_block(l, r); tag = t; want = s; for (int i = 0; i < n; i++) lab_block(l, r); want = -1; }
static const unsigned char JOB[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 12, 13, 14, 15, 16, 17, 21, 22, 23, 24, 25, 26, 27, 28, 29, 31, 32, 33, 34, 35, 36, 37, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72};
int main(void)
{
	lab_init();
	for (int q = FROM; q < (int)sizeof JOB; q += STEP) {
		const int j = JOB[q]; if (j >= 60) { if (j - 60 + 76 < NRIG) { lab_load(j - 60 + 76); weigh(j << 4 | 0, 99, 900, 500); lab_load(j - 60 + 76); weigh(j << 4 | 1, 21, 900, 300); lab_load(j - 60 + 76); weigh(j << 4 | 2, 23, 900, 300); } continue; }
		lab_load(9); const int all = j > 20 && j < 40, b = all ? 4 : 0, k = all ? j - 20 : j; int s = all ? 23 : 21;
		if (j < 40) { lset(20 + 3 + b * NL + (k < 10 ? L_FT : L_DT), k < 10 ? k : k - 10); if (!k) { Y.b[0][L_CORD] = 5; Y.b[0][L_CORD + 1] = D_LEV; } }
		else { Y.b[0][L_CORD] = 5; Y.b[0][L_CORD + 1] = D_LEV; for (int i = 0; i < 4; i++) lset(3 + 5 * i, j - 40); s = 22; }
		weigh(j << 4, s, 300, 300);
	}
	mark = 3; for (;;) ;
}
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
static void reset(void) { uint32_t *s = &_sidata, *d = &_sdata; while (d < &_edata) *d++ = *s++; for (d = &_sbss; d < &_ebss;) *d++ = 0; main(); }
__attribute__((used, section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};

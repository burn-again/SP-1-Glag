/* SPDX-License-Identifier: MIT
 * The cycle count on a Cortex-M4F (dev_rows.py). Every rig with its faders in the middle, up and down; every character; every drum sound.
 * tag = job << 4 | faders */
#include <stdint.h>
volatile uint32_t mark; volatile int32_t tag, units;
static int want;
#define MARK(slot, on) do { if ((slot) == want) { mark = (on) ? 1 : 2; if (!(on)) mark = 4; } } while (0)
#include "lab.c"
static float l[N], r[N];
static void weigh(int t, int s, int warm, int n) { want = -1; for (int i = 0; i < warm; i++) lab_block(l, r); tag = t; want = s; for (int i = 0; i < n; i++) lab_block(l, r); want = -1; }
int main(void)
{
	lab_init();
	for (int j = FROM; j < 75 + 11 + 39; j += STEP) {
		if (j < 75) for (int hot = 0; hot < 3; hot++) { want = -1; lab_load(j); int s = G.star == NOTE ? NT[(int)G.mod[NOTE]].run ? NOTE : RHY : G.star < SLOTS ? G.star : 99; if (hot) { if (s == 99) continue; for (int k = 0; k < 4; k++) lab_set(I_FAD + k, hot == 1 ? 1.0f : 0.0f); } weigh(j << 4 | hot, s, s == 99 ? 900 : 500, s == 99 ? 500 : 300); }
		else if (j < 86) { const int k = j - 75; lab_load(9); if (k >= 1 && k <= 8) { lab_set(I_CHR, k); lab_apply(); lab_set(I_STR + K_AMT, 0.6f); } if (k == 9) lab_set(I_STR + K_LOW, 0.4f); if (k == 10) lab_set(I_STR + K_BRI, 0.6f); weigh(j << 4, 20, 300, 200); }
		else { lab_load(50); for (int q = 0; q < 4; q++) lab_set(I_DRUM + q, q == 1 ? j - 85 : 0); for (int i = 0; i < 40; i++) lab_block(l, r); lab_hit(); weigh(j << 4, HIT, 0, 150); }
	}
	mark = 3; for (;;) ;
}
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
static void reset(void) { uint32_t *s = &_sidata, *d = &_sdata; while (d < &_edata) *d++ = *s++; for (d = &_sbss; d < &_ebss;) *d++ = 0; main(); }
__attribute__((used, section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};

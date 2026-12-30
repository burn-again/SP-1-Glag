/* SPDX-License-Identifier: MIT
 * The cycle count: each part at its middle, on a Cortex-M4F (dev_rows.py). tag = slot << 8 | module << 4 | what; */
#include <stdint.h>
volatile uint32_t mark; volatile int32_t tag, units;
static int want;
#define MARK(slot, on) do { if ((slot) == want) { mark = (on) ? 1 : 2; if (!(on)) mark = 4; } } while (0)
#include "lab.c"
int main(void)
{
	static float l[N], r[N];
	lab_init();
	for (int id = FROM; id < TO; id++) for (int hot = 0; hot < 3; hot++) {
		want = -1; lab_load(id); want = G.star == NOTE ? RHY : G.star <= FX ? G.star : 99;   /* a note maker runs inside the rhythm maker: an upper bound */ const int s = want; want = -1;
		if (hot) for (int k = 0; k < 4; k++) lab_fader(k, hot == 1 ? 1.0f : 0.0f);
		for (int i = 0; i < 700; i++) lab_block(l, r);
		tag = id << 4 | hot; want = s;
		for (int i = 0; i < 400; i++) lab_block(l, r);
	}
	mark = 3; for (;;) ;
}
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
static void reset(void) { uint32_t *s = &_sidata, *d = &_sdata; while (d < &_edata) *d++ = *s++; for (d = &_sbss; d < &_ebss;) *d++ = 0; main(); }
__attribute__((used, section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};

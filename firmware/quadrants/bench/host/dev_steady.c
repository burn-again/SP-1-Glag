/* the seven steady voices (tag 0-6: plain, all faders up, all down), and the eight mixes of them whole (20-27) */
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
	for (int j = FROM; j < 15; j += STEP) {
		if (j < 7) for (int hot = 0; hot < 3; hot++) { lab_load(89 + j); if (hot) for (int k = 0; k < 4; k++) lab_set(I_PAR + VOX * 4 + k, hot == 1 ? 1.0f : 0.0f); weigh(j << 4 | hot, VOX, 400, 500); }
		else { lab_load(96 + j - 7); weigh((j + 13) << 4, 99, 900, 500); weigh((j + 13) << 4, 99, 1500, 300); }
	}
	mark = 3; for (;;) ;
}
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
static void reset(void) { uint32_t *s = &_sidata, *d = &_sdata; while (d < &_edata) *d++ = *s++; for (d = &_sbss; d < &_ebss;) *d++ = 0; main(); }
__attribute__((used, section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};

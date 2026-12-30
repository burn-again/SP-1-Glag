/* the few parts no tile stars: plain clock, slow clock, pluck, plain drums; and rig 75 whole */
#include <stdint.h>
volatile uint32_t mark; volatile int32_t tag, units;
static int want;
#define MARK(slot, on) do { if ((slot) == want) { mark = (on) ? 1 : 2; if (!(on)) mark = 4; } } while (0)
#include "lab.c"
static float l[N], r[N];
static void weigh(int t, int s, int warm, int n) { want = -1; for (int i = 0; i < warm; i++) lab_block(l, r); tag = t; want = s; for (int i = 0; i < n; i++) lab_block(l, r); want = -1; }
int main(void)
{
	static const unsigned char J[5][3] = {{75, RHY, 1}, {75, RHY, 2}, {75, VOX, 1}, {50, HIT, 1}, {75, 99, 0}};
	lab_init();
	for (int j = 0; j < 5; j++) for (int hot = 0; hot < 3; hot++) { want = -1; lab_load(J[j][0]); if (J[j][1] < 9) { lab_set(J[j][1], J[j][2]); lab_apply(); } if (hot && J[j][1] == 99) continue; if (hot) for (int k = 0; k < 4; k++) lab_set(I_PAR + J[j][1] * 4 + k, hot == 1 ? 1.0f : 0.0f); weigh(j << 4 | hot, J[j][1], j == 4 ? 900 : 400, 400); }
	mark = 3; for (;;) ;
}
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
static void reset(void) { uint32_t *s = &_sidata, *d = &_sdata; while (d < &_edata) *d++ = *s++; for (d = &_sbss; d < &_ebss;) *d++ = 0; main(); }
__attribute__((used, section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};

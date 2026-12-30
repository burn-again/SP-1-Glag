/* SPDX-License-Identifier: MIT
 * The player on the cycle model (cost.sh): -DFROM -DSTEP share the settings out. tag = setting * 1000 + place * 10 + kind; place: 0 to 6 the rocker, 7 sliders up, 8 down,
 * 9 the way in; kind: 1 one channel, 2 two */
#include <stdint.h>
#include "bp.h"
volatile uint32_t mark; volatile int32_t tag, units;
static int16_t b[192];
static void run(int n, int t) { while (n--) { tag = t; mark = 1; bp_render(b, 96, 1.0f); mark = 2; mark = 4; } }
int main(void)
{
	bp_init(777);
	for (int f = 0; f < 4; f++) { bp_fader(f, 0.5f); bp_hold(f, -1); }
	for (int s = FROM; s < TEN_N; s += STEP) {
		bp_mono(1); bp_ask(s, 9); bp_render(b, 96, 1.0f);
		while (!bp_look.ready) run(1, s * 1000 + 91);
		run(HOME, s * 1000 + (TEN[s].rock + 3) * 10 + 1); bp_mono(0); run(200, s * 1000 + (TEN[s].rock + 3) * 10 + 2); bp_mono(1);
#ifdef PLACES
		for (int r = -3; r <= 3; r++) if (r != TEN[s].rock) { bp_ask(-1, r); run(100, 0); run(PLACES, s * 1000 + (r + 3) * 10 + 1); }
		bp_ask(-1, 9);
		for (int q = 0; q < 2; q++) { for (int f = 0; f < 4; f++) bp_hold(f, 1 - q); run(150, 0); run(PLACES, s * 1000 + 71 + 10 * q); }
		for (int f = 0; f < 4; f++) bp_hold(f, -1);
#endif
	}
	mark = 3; for (;;) ;
}
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
static void reset(void) { uint32_t *s = &_sidata, *d = &_sdata; while (d < &_edata) *d++ = *s++; for (d = &_sbss; d < &_ebss;) *d++ = 0; main(); }
__attribute__((used, section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};

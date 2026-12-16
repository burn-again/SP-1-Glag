/* SPDX-License-Identifier: MIT
 * Bare-metal harness: the Living LFO engine on a Cortex-M4F, run under ll_cpu.py's emulator.
 * Each scenario: warm up, then 3000 ticks (30 s) bracketed by writes to `mark` so the host can
 * count each tick's cycles. mark: 0x100 + scenario at its start, 1 / 2 around a tick, 3 done.
 */
#include <stddef.h>
#include <stdint.h>

#include "living_lfo.h"

volatile uint32_t mark;
static ll_engine e;
static ll_event ev[LL_MAX_EVENTS];
volatile uint32_t sink;

void *memset(void *d, int c, size_t n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { uint8_t *p = d; const uint8_t *q = s; while (n--) *p++ = *q++; return d; }
void *memmove(void *d, const void *s, size_t n)
{
	uint8_t *p = d;
	const uint8_t *q = s;
	if (p < q)
		while (n--) *p++ = *q++;
	else
		while (n--) p[n] = q[n];
	return d;
}

static const float SCN[4][LL_NV] = {
	{0.3f, 1.0f, 0.3f, 0.3f},      /* 0: one voice (F2 up)       */
	{1.0f, 1.0f, 1.0f, 1.0f},      /* 1: unison (1111)           */
	{0.5f, 0.5f, 0.5f, 0.5f},      /* 2: open water              */
	{0.5f, 0.5f, 0.5f, 0.5f},      /* 3: open water, zeta, fold  */
};

int main(void)
{
	for (int s = 0; s < 4; s++) {
		ll_config c;
		ll_config_default(&c);
		if (s == 3)
			c.shape = LL_SHAPE_FOLD;
		ll_init(&e, &c, 1234);
		if (s == 3)
			ll_source_set(&e, LL_SRC_ZETA);
		mark = 0x100u + (uint32_t)s;
		for (int t = 0; t < 3500; t++) {
			ll_faders(&e, SCN[s]);
			if (t >= 500)
				mark = 1;
			const int n = ll_tick(&e, ev, LL_MAX_EVENTS);
			if (t >= 500)
				mark = 2;
			sink += (uint32_t)n;
		}
	}
	mark = 3;
	for (;;) {
	}
}

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
static void reset(void)
{
	uint32_t *s = &_sidata, *d = &_sdata;
	while (d < &_edata)
		*d++ = *s++;
	for (d = &_sbss; d < &_ebss;)
		*d++ = 0;
	main();
}
__attribute__((section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};

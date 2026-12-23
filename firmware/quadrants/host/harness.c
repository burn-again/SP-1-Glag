/* SPDX-License-Identifier: MIT
 * Bare-metal harness for the cycle count: the instrument on a Cortex-M4F, run under
 * ../../living_lfo/host/cpu/dev_cpu.py. One scenario a build (SCN_PRESET and SCN_F1 the arps, SCN_PERC
 * and SCN_F2 the percussion, SCN_TEX and SCN_F3 the textures, SCN_PLAY, SCN_SEED). WARM blocks
 * unweighed, then MEAS blocks of 96 frames (2 ms, as the firmware renders), each between writes
 * of 1 and 2 to `mark`; 3 is the end. */
#include <stddef.h>
#include <stdint.h>
#include "../quadrants.h"

volatile uint32_t mark;
volatile int32_t sink;

/* (the C library's, a word at a time when aligned, as the firmware's would be; kept through LTO) */
__attribute__((used)) void *memset(void *d, int c, size_t n)
{
	uint8_t *p = d;
	if ((((uintptr_t)p) & 3u) == 0)
		for (const uint32_t w = 0x01010101u * (uint8_t)c; n >= 4; n -= 4, p += 4)
			*(uint32_t *)p = w;
	while (n--)
		*p++ = (uint8_t)c;
	return d;
}
__attribute__((used)) void *memcpy(void *d, const void *s, size_t n)
{
	uint8_t *p = d;
	const uint8_t *q = s;
	if (((((uintptr_t)p) | ((uintptr_t)q)) & 3u) == 0)
		for (; n >= 4; n -= 4, p += 4, q += 4)
			*(uint32_t *)p = *(const uint32_t *)q;
	while (n--)
		*p++ = *q++;
	return d;
}
__attribute__((used)) void *memmove(void *d, const void *s, size_t n)
{
	uint8_t *p = d;
	const uint8_t *q = s;
	if (p < q)
		return memcpy(d, s, n);
	while (n--)
		p[n] = q[n];
	return d;
}
__attribute__((used)) int memcmp(const void *a, const void *b, size_t n)
{
	const uint8_t *p = a, *q = b;
	for (; n; n--, p++, q++)
		if (*p != *q)
			return *p - *q;
	return 0;
}

int main(void)
{
	static int16_t b[192];
	qd_init(SCN_SEED);
	qd_sea(0);
	qd_preset(0, SCN_PRESET);
	qd_preset(1, SCN_PERC);
	qd_preset(2, SCN_TEX);
#ifdef SCN_HEAVY
	qd_light(0);
#endif
	qd_fader(0, SCN_F1);
	qd_fader(1, SCN_F2);
	qd_fader(2, SCN_F3);
	qd_play(SCN_PLAY);
	for (int i = 0; i < WARM; i++)
		qd_render(b, 96, 1.0f);
	for (int i = 0; i < MEAS; i++) {
		mark = 1;
		qd_render(b, 96, 1.0f);
		mark = 2;
		sink = b[17];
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
__attribute__((used, section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};

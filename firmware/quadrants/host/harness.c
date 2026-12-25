/* SPDX-License-Identifier: MIT
 * Bare-metal harness for the cycle count: the instrument on a Cortex-M4F, run under
 * ../../living_lfo/host/cpu/dev_cpu.py. One scenario a build: SCN_AT the four sliders, SCN_PINS a preset for each
 * part or -1 (the nearest harbor's), SCN_SEED, SCN_STOP, SCN_HOLD the buttons held,
 * SCN_TO where the sliders go next, weighed SCN_SETTLE blocks later,
 * SCN_SIDE side B (side.c), with the sliders then at SCN_PUSH and the rocker at SCN_STOPS,
 * SCN_ROCK the rocker's stop, -3 to 2: then the weighing starts when that end's visitor comes; or, with SCN_NOIR, at
 * bar SCN_BAR (from 1) of that part of City pop's way down, 1 the dub, 2 the drift, 3 the noir band; SCN_UP: there the
 * rocker goes back to x1, and it starts with the way up. WARM blocks unweighed, then MEAS blocks of 96 frames
 * (2 ms, as the firmware renders), each between writes of 1 and 2 to `mark`; 3 is the end. */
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

#ifdef SCN_NOIR
static void until(int16_t *b, int part, int bar)
{
	for (int i = 0; i < 60000 && !(qd_look()->noir == part && qd_look()->noir_bar >= bar); i++)
		qd_render(b, 96, 1.0f);
}
#endif
int main(void)
{
	static int16_t b[192];
	static const signed char pin[4] = {SCN_PINS};
	static const float at[4] = {SCN_AT};
	qd_init(SCN_SEED);
#ifdef SCN_EVOLVE
	qd_evolve(SCN_EVOLVE);
#endif
	for (int i = 0; i < 4; i++) {
		qd_fader(i, at[i]);
		if (pin[i] >= 0)
			qd_preset(i, pin[i]);
	}
	for (int i = 0; i < WARM; i++)
		qd_render(b, 96, 1.0f);
#ifdef SCN_STOP
	qd_play(0);
	for (int i = 0; i < 2000; i++)
		qd_render(b, 96, 1.0f);
#endif
#ifdef SCN_SIDE
	/* the other side: over without the sound, but that SCN_SIDE is 2: then the way over is weighed */
	qd_flip();
#if SCN_SIDE == 2
	while (qd_look()->side_to == QD_NONE)
		qd_render(b, 96, 1.0f);
#else
	while (!qd_look()->side || qd_look()->side_to != QD_NONE)
		qd_skip(10);
	static const float push[4] = {SCN_PUSH};
	for (int i = 0; i < 4; i++)
		qd_fader(i, push[i]);
	qd_rock(SCN_STOPS);
	qd_skip(6000);
	for (int i = 0; i < 1000; i++)
		qd_render(b, 96, 1.0f);
#endif
#endif
#ifdef SCN_ROCK
	for (int n = SCN_ROCK; n; n += n < 0 ? 1 : -1) {
		qd_buttons(n < 0 ? QB_RWD : QB_FFWD);
		for (int i = 0; i < 50; i++)
			qd_render(b, 96, 1.0f);
		qd_buttons(0);
		for (int i = 0; i < 50; i++)
			qd_render(b, 96, 1.0f);
	}
#ifdef SCN_NOIR
	until(b, SCN_NOIR, SCN_BAR);
#ifdef SCN_UP
	qd_rock(0);
	until(b, 4, 1);
#endif
#else
	for (int i = 0; i < 12000 && !qd_look()->guest; i++)
		qd_render(b, 96, 1.0f);
#endif
#endif
#ifdef SCN_TO
	static const float to[4] = {SCN_TO};
	for (int i = 0; i < 4; i++)
		qd_fader(i, to[i]);
	for (int i = 0; i < SCN_SETTLE; i++)
		qd_render(b, 96, 1.0f);
#endif
#ifdef SCN_HOLD
	qd_buttons(SCN_HOLD);
	for (int i = 0; i < 500; i++)
		qd_render(b, 96, 1.0f);
#endif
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

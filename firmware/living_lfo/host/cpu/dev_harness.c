/* SPDX-License-Identifier: MIT
 * Bare-metal harness: the whole device build (the Living LFO engine, the lean synth, harbor
 * 0001's glue and Glag) on a Cortex-M4F, run under dev_cpu.py's emulator. One scenario a run
 * (SCN_H, SCN_TS set at compile time, so runs go in parallel): faders on the harbor's corner,
 * the page's defaults, WARM ticks unweighed, then MEAS ticks (10 ms each) bracketed by writes to
 * `mark`: 1 / 2 around a tick, 3 done.
 */
#include <stddef.h>
#include <stdint.h>

#include "living_lfo.h"
#include "ll_synth.h"

#ifndef SCN_H
#define SCN_H 1
#endif
#ifndef SCN_TS
#define SCN_TS 1.0f
#endif
#ifndef WARM
#define WARM 300
#endif
#ifndef MEAS
#define MEAS 400
#endif
#define TICK 480

volatile uint32_t mark;
volatile float sink;
static ll_engine E;
static ll_event ev[LL_MAX_EVENTS];
static float L[TICK], R[TICK];

/* (the C library's, a word at a time when aligned, as the firmware's would be; kept through LTO) */
__attribute__((used)) void *memset(void *d, int c, size_t n)
{
	uint8_t *p = d;
	if ((((uintptr_t)p) & 3u) == 0) {
		const uint32_t w = 0x01010101u * (uint8_t)c;
		for (; n >= 4; n -= 4, p += 4)
			*(uint32_t *)p = w;
	}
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
	if (((((uintptr_t)p) | ((uintptr_t)q)) & 3u) == 0)
		for (; n >= 4 && *(const uint32_t *)p == *(const uint32_t *)q; n -= 4, p += 4, q += 4) {
		}
	for (; n; n--, p++, q++)
		if (*p != *q)
			return *p - *q;
	return 0;
}

static void tick(const float f[4])
{
	ll_faders(&E, f);
	const int n = ll_tick(&E, ev, LL_MAX_EVENTS);
	ls_control(&E);
	int pos = 0;
	for (int i = 0; i < n; i++) {           /* (as ll_render.c places them) */
		int at = (int)(ev[i].frac * (float)TICK);
		at = at < pos ? pos : at > TICK - 1 ? TICK - 1 : at;
		if (at > pos) {
			ls_render(L + pos, R + pos, at - pos);
			pos = at;
		}
		ls_clock(((float)ev[i].tick + ev[i].frac) / E.cfg.tick_hz);
		ls_event(&ev[i]);
	}
	ls_render(L + pos, R + pos, TICK - pos);
	sink = L[17] + R[333];
}

int main(void)
{
	ll_config cfg;
	ll_config_default(&cfg);
	cfg.harbor_modes = 2;                   /* (the page's defaults, as ll_render.c's) */
	cfg.latch_s = 16.0f;
	cfg.roll = 1;
	cfg.time_shapes = 1;
	cfg.grid_lock = 1;
	cfg.phrasing = 1;
	cfg.gchords = 1;
	cfg.melody = 1;
	ll_init(&E, &cfg, 1);
	ll_source_set(&E, LL_SRC_LOGISTIC);
	E.out.time_scale = SCN_TS;
	ls_init(1u ^ 0xA5A5A5A5u);
	ls_volume(0.7f);
#ifdef SHED
	ls_shed(1);                             /* (the device running hot: the synth's textures out) */
#endif
	const float f[4] = {(float)((SCN_H >> 3) & 1), (float)((SCN_H >> 2) & 1), (float)((SCN_H >> 1) & 1),
		(float)(SCN_H & 1)};
	for (int t = 0; t < WARM; t++)
		tick(f);
	for (int t = 0; t < MEAS; t++) {
		mark = 1;
		tick(f);
		mark = 2;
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

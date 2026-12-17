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

#define NSCN 14
static const float SCN[NSCN][LL_NV] = {
	{0.3f, 1.0f, 0.3f, 0.3f},      /* 0: one voice (F2 up)       */
	{1.0f, 1.0f, 1.0f, 1.0f},      /* 1: unison (1111)           */
	{0.5f, 0.5f, 0.5f, 0.5f},      /* 2: open water              */
	{0.5f, 0.5f, 0.5f, 0.5f},      /* 3: open water, zeta, fold  */
	{1.0f, 1.0f, 1.0f, 1.0f},      /* 4: full bloom: its song form, Glag's chords, v5's hook */
	{1.0f, 1.0f, 0.0f, 0.0f},      /* 5: lamplight, v5: the trumpet's line, ornaments  */
	{0.5f, 0.5f, 0.5f, 0.5f},      /* 6: open water, v4, fading to a scene and back   */
	{0.0f, 0.0f, 0.0f, 1.0f},      /* 7: embers, v5: the sax's phrases, the answers   */
	{0.0f, 0.0f, 1.0f, 1.0f},      /* 8: v8, Geiger at x8: its top tier, polymeters   */
	{1.0f, 1.0f, 1.0f, 1.0f},      /* 9: v9, full bloom x1 -> /2.83: dusk, the glue    */
	{0.0f, 0.0f, 0.0f, 1.0f},      /* 10: v10, embers x1 -> /2.83: the pace's glue     */
	{0.0f, 0.0f, 1.0f, 0.0f},      /* 11: v9, wind at x4: chords on the step, the key  */
	{1.0f, 0.0f, 0.0f, 0.0f},      /* 12: v10, monolith: its voices never repeat      */
	{0.0f, 1.0f, 1.0f, 0.0f},      /* 13: v10, glass: phrases left open               */
};

int main(void)
{
	static const float bloom[LL_NV] = {1.0f, 1.0f, 1.0f, 1.0f};
	for (int s = 0; s < NSCN; s++) {
		ll_config c;
		ll_config_default(&c);
		if (s == 3)
			c.shape = LL_SHAPE_FOLD;
		if (s >= 4) {                /* v4 and v5: the page's settings */
			c.harbor_modes = 2;
			c.latch_s = 16.0f;
			c.roll = 1;
			c.time_shapes = 1;
			c.grid_lock = 1;
			c.phrasing = 1;
			c.gchords = 1;
			c.melody = 1;
		}
		ll_init(&e, &c, 1234);
		if (s == 8)
			e.out.time_scale = 8.0f;
		if (s == 11)
			e.out.time_scale = 4.0f;
		if (s == 3)
			ll_source_set(&e, LL_SRC_ZETA);
		mark = 0x100u + (uint32_t)s;
		for (int t = 0; t < 3500; t++) {
			if (s == 6 && t < 300)
				ll_faders(&e, bloom);    /* a scene saved at full bloom, then out to sea */
			else
				ll_faders(&e, SCN[s]);
			if (s == 6 && t == 299)
				ll_scene_save(&e, 0);
			if (s == 6 && t >= 500 && (t - 500) % 900 == 0)
				ll_scene_go(&e, 0);      /* there, back, there, ... */
			if ((s == 9 || s == 10) && t == 1800)
				e.out.time_scale = s == 9 ? 0.3f : 0.354f;   /* (past the latch: slowing, the glue) */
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

/* SPDX-License-Identifier: MIT
 * Bare-metal harness: the page's Glag voices (web/ll_gv.h, v12) on a Cortex-M4F, run under
 * gv_cpu.py, to set beside Glag's own cost for the same voices (its cpu_count.py, one channel).
 * Each scenario: one voice, a note every 0.4 s (so attack, decay and release all run, and up
 * to N notes ring at once), 2000 ms bracketed by writes to `mark` (1 / 2 around each ms; 0x100
 * + scenario at its start; 3 done). A millisecond here is Glag's control step and 24 samples at
 * 24 kHz through the half-band to 48, as the page runs it.
 */
#include <stddef.h>
#include <stdint.h>

#include "ll_synth.h"
#include "gv_prelude.h"

static int gv_echo_next;
#include "ll_gv.h"

volatile uint32_t mark;
volatile float sink;
volatile uint32_t notes_ms;          /* (the notes sounding, summed over the counted ms) */

void *memset(void *d, int c, size_t n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { uint8_t *p = d; const uint8_t *q = s; while (n--) *p++ = *q++; return d; }

#define NV 8
static const int VT[NV] = {T_MBOX, T_BREATH, T_FLUTE, T_RIBBON, T_SHIMMER, T_ORGAN, T_FUNK, T_UPR};
static const int VK[NV] = {K_LEAD, K_LEAD, K_LEAD, K_LEAD, K_LEAD, K_COMP, K_BASS, K_BASS};
#define POLY 4
static slot sl[POLY];

int main(void)
{
	gv_init();
	for (int v = 0; v < NV; v++) {
		for (int i = 0; i < POLY; i++)
			sl[i].on = 0;
		int next = 0, nv = 0;
		mark = 0x100u + (uint32_t)v;         /* (the last one's notes read here, then cleared) */
		notes_ms = 0;
		for (int ms = 0; ms < 2400; ms++) {
			if (ms % 400 == 0) {             /* a new note, on the next slot round */
				slot *s = &sl[nv++ % POLY];
				s->on = 1;
				s->kind = VK[v];
				s->amp = 0.5f;
				gv_start(s, VT[v], 57.0f + (float)(next++ % 5) * 2.0f, 0.8f, 0.0f, 0);
			}
			if (ms == 400)
				mark = 1;                    /* (counting from the second note) */
			if (ms >= 400)
				mark = 1;
			gv_vib += 5.1f * GV_DT;          /* Glag's vibrato and tremolo, once a ms */
			gv_vib -= (float)(int)gv_vib;
			gv_trem += 7.3f * GV_DT;
			gv_trem -= (float)(int)gv_trem;
			float acc = 0.0f;
			for (int i = 0; i < POLY; i++) {
				slot *s = &sl[i];
				if (!s->on)
					continue;
				if (!gv_block(s, s->amp, i))
					s->on = 0;
				else {
					acc += s->gbuf[0] + s->gbuf[SUB - 1];   /* (kept, not summed: the count is the voice's) */
					if (ms >= 400)
						notes_ms++;
				}
			}
			sink = acc;
			if (ms >= 400)
				mark = 2;
			if (ms % 400 == 300)             /* the note let go after 0.3 s */
				for (int i = 0; i < POLY; i++)
					if (sl[i].on && sl[i].gst != GST_REL)
						gv_stop(&sl[i]);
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

/* SPDX-License-Identifier: MIT
 * The bench's starred settings under the SP-1's sliders and buttons. The same code runs on the device (bench_dev.c) and on a computer (../../host).
 * bp_init, bp_fader, bp_buttons, bp_ask and bp_render are the audio thread's; anyone may read bp_look. */
#ifndef BP_H
#define BP_H
#include <stdint.h>
#include "ten.h"
enum { BB_T1 = 1, BB_T2 = 2, BB_T3 = 4, BB_T4 = 8, BB_PLAY = 16, BB_FFWD = 32, BB_RWD = 64, BB_FN = 128 };
typedef struct {
	volatile uint8_t at;            /* the setting, from 0 */
	volatile int8_t rock;           /* the rocker, -3 to 3 */
	volatile uint8_t playing, ready;/* not stopped; and not on the way to another setting */
	volatile uint8_t mute, has;     /* a bit each for voice, answer, drums, air: silenced; in this setting at all */
	volatile uint8_t taps;          /* counts rocker moves, for the lights */
	volatile uint8_t ease;          /* 0: all of it; 1: the filter of the whole in one channel; 2: without it; 3: and it has had to leave out blocks */
	volatile float level, peak;     /* of the last block, after the setting's own trim: mean square and the highest sample, 0 to 1 */
} bp_view;
extern bp_view bp_look;
void bp_init(uint32_t seed);
void bp_fader(int f, float v);
void bp_buttons(uint32_t down);
void bp_ask(int at, int rock);          /* another setting, as saved (at < 0: the same one goes on), and the rocker there (rock > 3: as saved) */
void bp_hold(int f, float v);           /* a slider moved by nobody: the tour's (v < 0: as saved) */
void bp_mono(int on);
int bp_is_mono(void);
void bp_load(float load);               /* after each block, the share of its time it took: bp_look.ease goes up while the chip can't keep up */
/* (what the engine looks at: it is compiled with -include bp.h) */
extern int bp_mono_, bp_ease_;
#define LAB_MONO (bp_mono_ || bp_ease_ > 0)
#define LAB_PLAIN (bp_ease_ > 1)
void bp_render(int16_t *b, int n, float fade);  /* n = 96: 2 ms of 48 kHz stereo; in mono only the left samples */
#endif

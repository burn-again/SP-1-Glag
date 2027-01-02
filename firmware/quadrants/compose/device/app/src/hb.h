/* SPDX-License-Identifier: MIT
 * Sixteen harbors of the composer's pieces under the SP-1's sliders and buttons, with open water between them. The same code runs on the device (hb_dev.c)
 * and on a computer. hb_init, hb_fader, hb_buttons, hb_ask, hb_glide, hb_load and hb_render are the audio thread's; anyone may read hb_look. */
#ifndef HB_H
#define HB_H
#include <stdint.h>
enum { BB_T1 = 1, BB_T2 = 2, BB_T3 = 4, BB_T4 = 8, BB_PLAY = 16, BB_FFWD = 32, BB_RWD = 64, BB_FN = 128 };
typedef struct {
	volatile uint8_t home;          /* the harbor whose key and scale are on, 0 to 15: F1 is 8, F4 is 1 */
	volatile int8_t stop;           /* the rocker, -3 to 3 */
	volatile uint8_t playing;
	volatile uint8_t still;         /* nothing is on its way: no slider, no player, no key or tempo */
	volatile uint8_t water;         /* 1: a slider is between two harbors */
	volatile uint8_t taps, enters;  /* count rocker moves, and harbors entered: for the lights */
	volatile uint8_t eased;         /* players resting because the chip had too much to do */
	volatile uint8_t at, going;     /* a saved place reached (1 to 4, 0 none), and one on the way to */
	volatile uint16_t in, want;     /* the players there, and those that should be: a bit a line */
	volatile float s[4];            /* the sliders, as the sound has them */
	volatile float peak, level;     /* of the last block: the highest sample, and the mean square, 0 to 1 */
	volatile float bpm;
	volatile int8_t glue, glue2;    /* what holds it together on the way: 0 to 6, and 7 to 11 (hb.c); -1 none */
	volatile uint8_t deals;         /* counts them */
	volatile float glued;           /* how much of it, 0 to 1 */
} hb_view;
extern hb_view hb_look;
void hb_init(uint32_t seed, const float *sliders);
void hb_fader(int f, float v);
void hb_buttons(uint32_t down);
void hb_glide(const float *to, float seconds);  /* the sliders move by themselves (the tour's); to = 0: back to where the hand has them */
void hb_ask(int stop);                          /* a stop of the rocker */
void hb_load(float load);                       /* after each block: the share of its time it took */
void hb_deal(void);                             /* other glues, now (the tour's) */
int hb_glues(char *b, uint32_t which);          /* their names, one bit each, glue 0 first: 72 bytes at most. Returns how many */
void hb_all(void);                              /* nobody rests, until the load says so again (the tour's) */
void hb_render(int16_t *b, int n, float fade);  /* n = 96: 2 ms of 48 kHz stereo */
#endif

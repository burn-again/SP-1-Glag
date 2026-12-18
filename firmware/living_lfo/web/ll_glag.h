/* v19: harbor 0001, Lesnoto Brass: the Glag engine itself (glag/, MIT) playing World Rhythms'
 * preset 7 with seed 4258188276, as the remake kit renders it, looping. */
#ifndef LL_GLAG_H
#define LL_GLAG_H
#include <stdint.h>

#define LG_SEED 4258188276u
#define LG_PIECE 185            /* the engine's number for World I's Lesnoto Brass */
#define LG_CYCLES 128           /* World Rhythms' play: 128 cycles of 7/8, then from the top */

/* Start the play from its first sample, as the page's Start does (the echo and reverb empty). */
void lg_start(void);
/* The time rocker's factor (1 as recorded): below 1 the tempo slows by it (75 BPM x t); from
 * x1.41 up the play murks: echo, reverb, a closing low-pass, distortion, echo throws and
 * repeats, wildest at x8. */
void lg_time(float t);
/* PLAY: off rests the play (no new notes, the tails ring on), on carries on. */
void lg_play(int on);
/* n stereo frames (any n) into l and r, at the kit's level (volume 0.8, the page's 0.944). */
void lg_render(float *l, float *r, int n);
/* where the play is: 0 cycles, 1 the pulse in the cycle, 2 times round, 3 the tempo in BPM */
float lg_info(int k);
/* the lean build: the other harbors through Glag's space */
extern void (*lg_feed)(float *hl, float *hr, float *e, float *v, int n);
void lg_weight(float w);
void lg_space(float dly, float rev, float bpm, int echo);
/* v22: away from 0001, the harbor's notes on Glag's voices (a gl_patch *, or 0 for none) */
void lg_away_patch(const void *hp);
int lg_midi_mode(void);
void lg_midi(int ch, int note, int vel);
#endif

/* SPDX-License-Identifier: MIT
 * Between quadrants.c (the clock, the chords, notes on and off, Glag's patch) and the quadrants
 * (arps.c, the others to come). A quadrant is four presets, one Glag channel. */
#ifndef QD_CORE_H
#define QD_CORE_H
#include "quadrants.h"
#include "../living_lfo/glag/glag_engine.h"

/* a line's ranges. A preset's step() may read len and div its own way: see arps.c */
typedef struct {
	uint8_t len, div;               /* steps, sixteenths a step */
	uint8_t base;                   /* the lowest note its chord tones may have */
	uint8_t span;                   /* how many chord tones up it walks */
	uint8_t cycles;                 /* its slow wave's length, in loops */
	uint8_t gate;                   /* a note's length, in 1/16 of a step */
	float enter, full;              /* F1: where the line starts to come in, where it is all in */
	float vel, dens0, dens1;        /* its loudest velocity; the share of steps at F1 0 and 1 */
} lane_def;

typedef struct {
	uint8_t voice;                  /* enum gl_voice */
	uint8_t chord_steps;            /* sixteenths a chord */
	float level, chr, echo, verb;   /* the channel's */
	const lane_def *lane;           /* QD_LANES of them */
	void (*rolled)(void);           /* after a new roll, or 0 */
	void (*step)(uint32_t k);       /* each sixteenth */
	void (*tick)(uint32_t inc);     /* each ms while playing, or 0; inc: the clock's, 2^32 a sixteenth */
	void (*patch)(float *c);        /* 50 times a second: tone, length and pan from F1 and the waves */
} preset_def;
extern const preset_def ARP[QD_PRESETS];

/* a line as rolled. The seed sets these; the presets read them */
#define ROOT (-1)
typedef struct {
	int8_t tone[QD_MAXSTEPS];       /* which chord tone, from the line's base up; ROOT: the chord's root */
	float when[QD_MAXSTEPS];        /* it plays once the line is this dense */
	float odd[QD_MAXSTEPS];         /* its own dice */
	uint32_t phase;                 /* its wave, 2^32 a turn */
	int off_ms, off_note;           /* the note sounding, for its end */
	int again_ms, again_note, again_vel;   /* a double hit's second half */
} loop_t;
extern loop_t lp[QD_LANES];
extern qd_view vw;
extern float f1s;                       /* F1, smoothed */
extern uint32_t clock_ph;               /* into the sixteenth, 2^32 one */

float rf(void);                         /* the dice, 0..1, from the seed */
int ri(int n);
float clamp01(float x);
float ramp01(float x, float a, float b);
int tone_note(int base, int tone);      /* a chord tone's MIDI note now */
int walk(int tone, int span);
void drift(int l);                      /* now and then, one of a loop's steps moves on */
float dens(int l);                      /* the share of its steps a loop plays now */
float step_ms(void);
void on(int l, int note, int vel, int ms);
void notes_now(void);                   /* the view's notes, from the tones */
#endif

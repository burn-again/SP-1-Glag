/* SPDX-License-Identifier: MIT
 * On the page only (with QD_DESCENTS), and each off until it is asked for: the rocker's stop past x4, a ducking to try, and one
 * part heard alone, for the stems of a clip (beyond.c). The SP-1's program has none of it: there these are nothing at all. */
#ifndef BEYOND_H
#define BEYOND_H
#include <stdint.h>
extern float stay;                      /* (quadrants.c: what is held, after a stop) */
#ifdef QD_DESCENTS
extern struct beyond_ {
	uint8_t busy;                   /* x8 is on, or on its way in or out: the mix goes through it */
	uint8_t moved;                  /* some level is not what it was a ms ago */
	float part[4], was[4];          /* each part's level, 1 as it is; and a ms ago */
	float dip, dipped;              /* the ducking's, over the arp and the pad */
} bey;
void beyond_init(void);
void beyond_ms(int sound);              /* each ms, after the notes; sound 0: nothing is rendered */
void beyond_note(int part, int note, int vel);          /* a note of the track begins */
void beyond_kick(int vel);              /* the kit's low drum */
int beyond_ducks(void);                 /* the ducking is on: Glag's own is not */
/* a voice of ours into Glag's mix, at its part's level */
void beyond_via(void (*f)(float *, float *, float *, float *), int part, float *hl, float *hr, float *e, float *v);
/* a ms of the mix of Glag i (1: the descents'). d: what was struck and held; hl to v: that and the textures */
void beyond_mix(int i, const float d[4][24], float *hl, float *hr, float *e, float *v);
#define X8 (vw.x8)
#define UNHEARD(q) (vw.x8 && (q) == 1 && bey.part[1] <= 0.0f)
#define PART_AT(q) (bey.part[q])
#define PARTS_MOVED (bey.moved)
#define DIP_AT(q) ((q) == 0 || (q) == 3 ? bey.dip : 1.0f)
#else
#define beyond_init() ((void)0)
#define beyond_ms(s) ((void)0)
#define beyond_note(p, n, v) ((void)0)
#define beyond_kick(v) ((void)0)
#define beyond_ducks() 0
#define beyond_via(f, q, hl, hr, e, v) f(hl, hr, e, v)
#define X8 0
#define UNHEARD(q) 0
#define PART_AT(q) (sidec.empty > 1 ? 0.0f : sidec.a) /* (1, but on the way to side C and back) */
#define PARTS_MOVED (sidec.moved || sidec.empty)
#define DIP_AT(q) 1.0f
#endif
#endif

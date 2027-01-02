/* SPDX-License-Identifier: MIT
 * The tuning page's overrides: which instrument plays each of a harbor's four parts, its level, cuts and sends, the
 * drums' kit, how they trade places and how far the rhythm is turned. The notes stay as they are. With QD_TUNE only. */
#ifndef TUNE_H
#define TUNE_H
#include <stdint.h>
#define TN_SETS 32                      /* side A's harbors; and from 16 on, a descent's second half */
#define TN_AIR 100                      /* voice: a Glag voice, or this and a light pad (airs.c), or -1, its own */
#define TN_LITE 20                      /* kit: Glag's Kit in one of its 15 tunings; from here on the Lite Kit, the brushes, the Pulse */
#define TN_LIGHT 30                     /* and light drums: the 14 kits of kits.c, then the tiny ones */
#define TN_TINY 8
typedef struct {
	int16_t voice, kit;             /* -1: its own. A texture's voice is its kind, 0..4 */
	uint8_t mute, rot, turn;        /* rot: 1, 2; 3 each bar, 4 each four bars, 5 a throw each bar; turn: sixteenths */
	int8_t oct;
	float gain, lp, hp;             /* 1, 0, 0 */
	float tone, len, echo, verb;    /* added to the harbor's */
	float chr;                      /* 0..1, or -1, the harbor's */
} tn_track;
extern tn_track TN[TN_SETS][4];
void tune_init(void);
void tune_set(int set, int track, int field, float v);
int tune_set_now(int track);            /* whose settings it plays with, -1 none */
float tune_match(int track);            /* the gain that makes its other instrument as loud, dB */
float tune_level(int track);            /* the level that a table would have for it, 0..1 */
#endif

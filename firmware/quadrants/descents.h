/* SPDX-License-Identifier: MIT
 * The descents: two harbors, each one of Glag's own pieces, played by a second Glag of its own (descents.c, side.c).
 * On the page only: with QD_DESCENTS. The SP-1 has room for one Glag. */
#ifndef DESCENTS_H
#define DESCENTS_H
#include <stdint.h>
enum { DS_BRIGHT, DS_LEAVING, DS_FALLING, DS_IN_THE_DARK };
enum { DS_FERRY, DS_TOWER };            /* Last Ferry Home, at 0111; Glass Tower, Lamp Lit, at 0110 */
extern struct ds_ {
	uint8_t on;                     /* one plays, or rings on */
	uint8_t st, bar, of;            /* where it is; the bar, and of how many (0: it stays) */
	uint8_t key;                    /* the key it is in now */
	uint8_t pos;                    /* its sixteenth of the bar, the next one */
	float bpm;                      /* and how fast it is to go */
	uint16_t chord;                 /* a number: ds_chord() has its name */
} ds;
#ifdef QD_DESCENTS
void ds_enter(int place, float bpm);    /* one of the two (DS_FERRY, DS_TOWER) from its start: its first note is a sixteenth from now */
void ds_leave(void);                    /* it is gone in a second and a half */
void ds_off(void);
void ds_roll(uint32_t seed);            /* new dice, from here on */
void ds_rock(int stop);                 /* -3 .. 2 */
void ds_hands(const float *slider, float loud, int fifth, int gap);     /* 50 times a second or oftener */
void ds_head(int p);                    /* the punch-ins, as gl_perform has them; 0 none */
void ds_slow(int on);
void ds_lean(int on);                   /* both worked out as an SP-1 could: the same notes, voices and room */
void ds_ms(int playing, float bpm, uint32_t phase);     /* each ms: to the instrument's clock */
void ds_add(int16_t *lr, float gain);   /* its ms, onto 48 frames */
const char *ds_chord(int chord);
extern void (*ds_note)(int ch, int note, int vel, int kind);    /* vel 0: it ended; kind 1 a drum (General MIDI's), 2 a bass, 3 chords, 0 a line */
#else                                   /* (without: nothing of it) */
#define ds_enter(n, b) ((void)0)
#define ds_leave() ((void)0)
#define ds_off() ((void)0)
#define ds_roll(s) ((void)0)
#define ds_rock(s) ((void)0)
#define ds_hands(a, b, c, d) ((void)0)
#define ds_head(p) ((void)0)
#define ds_slow(o) ((void)0)
#define ds_lean(o) ((void)0)
#define ds_ms(p, b, c) ((void)0)
#define ds_add(o, g) ((void)0)
#endif
#endif

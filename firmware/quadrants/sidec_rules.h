/* SPDX-License-Identifier: MIT
 * Side C's notes are made up as it plays (RULES.md): two sets of The Living LFO's rules, one for the piece that plays and one for the piece the sliders
 * head for. Each writes what it decides into a ring of its own, a little ahead; sidec.c reads it there, a ms at a time.
 *
 * The sound asks (rules_ask, rules_stop) and reads; sidec_compose() composes. It is called by a thread below the sound's, so the sound may
 * interrupt it anywhere, and never the other way round. */
#ifndef SIDEC_RULES_H
#define SIDEC_RULES_H
#include <stdint.h>
/* a record: when (ms, two bytes), what it is in the top three bits and more in the rest; then
 *   R_NOTE  its player; key, velocity, its number, ms until it begins, ms it is held (seven bits a byte)
 *   R_LET   its player; its number: let go
 *   R_HIT   which drum; how hard, two bytes
 *   R_CHORD its player; how many notes, velocity, keys
 *   R_KNOCK hz (x 16) and how hard, two bytes each
 *   R_MOVE  which level or filter; where it is to be in 40 ms, two bytes. R_SET: at once
 *   R_MARK  0 the chord has changed, 1 a bar begins, 2 the stop (a byte) and sixteenths a minute (a float), 16 and more: the echo's length */
enum { R_NOTE, R_HIT, R_CHORD, R_KNOCK, R_MOVE, R_SET, R_MARK, R_LET };
#define STREAMS 20
#define R_FRAME 40u                     /* ms composed at a time */
/* the movements: from what to what */
static const struct { float lo, by; } SPAN[STREAMS] = {{0, 2}, {-8, 24}, {0, 0}, {0, 1}, {0, 16384}, {0, 2}, {0, 2}, {0, 0}, {0, 0}, {0, 2}, {0, 2}, {0, 2}, {0, 2}, {0, 2}, {-8, 16}, {0, 0}, {0, 1}, {0, 1}, {0, 0}, {0, 1}};

/* ---- the sound's side ---- */
void rules_ask(int set, int h, int stop);       /* harbor h's piece, from the notes it was tuned with */
void rules_stop(int set, int stop);             /* the rocker's stop: from its next bar line */
void rules_rest(int set);                       /* it is not wanted any more */
int rules_there(int set);                       /* its beginning may be read */
int rules_ready(int set);                       /* and there are two bars of it */
uint32_t rules_first_bar(int set);              /* ms until its first bar line */
uint32_t rules_upto(int set);                   /* composed to, ms */
int rules_due(int set, uint32_t ms);            /* is there a record for that ms? Then the bytes are its: */
int rules_byte(int set);
uint32_t rules_when(int set);                   /* and that is when it was for */
uint32_t sidec_late(void);                      /* (sidec.c: how many ms its notes weren't there yet, in all) */
/* ---- below it ---- */
int sidec_compose(void);                        /* 40 ms more of one of them. 0: there is nothing to do */
#endif

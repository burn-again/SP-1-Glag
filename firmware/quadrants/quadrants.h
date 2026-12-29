/* SPDX-License-Identifier: MIT
 * Quadrants: an instrument of arps, breaks, pads and textures on Glag's voices. The files beside
 * this one decide the notes; Glag makes every sound but the textures (texs.c) and the hammer
 * (room.c). The notes are MIDI notes, but only inside: they are made, bent and played in here, and
 * none come in or go out over USB.
 *
 * Four sliders make one map. With every slider at an end the instrument is in one of sixteen
 * harbors, each with its key, chords, tempo and instruments (harbor.c); anywhere else is the sea,
 * where every slider pushes every part. Under it, four parts of up to six presets, one Glag channel
 * a part: arps on channel 0, percussion on 1, textures (made here, out of what Glag has just
 * played), pads on 3. HARBORS.md is the plan. */
#ifndef QUADRANTS_H
#define QUADRANTS_H
#include <stdint.h>

#define QD_PRESETS 20                   /* at most; qd_presets(q) is a part's own number */
#define QD_LANES 3                      /* lines in a preset */
#define QD_QUADS 4                      /* the parts: arps, percussion, textures, pads */
#define QD_ALL (QD_QUADS * QD_LANES)    /* lines: 0..2 the arps', 3..5 percussion, 6..8 textures, 9..11 pads */
#define QD_HARBORS 16
#define QD_NONE 255
#define QD_MAXSTEPS 16
#define QD_BPM_LO 40
#define QD_BPM_HI 130                   /* (Glag's echo follows the tempo up to 120) */

/* one line, for the lights and the page */
typedef struct {
	uint8_t len, div;               /* steps, and sixteenths a step */
	uint8_t pos;                    /* the step playing, or the bounce, or the string */
	uint8_t starts;                 /* counts up as the loop, the ball or the strum begins */
	uint8_t on[QD_MAXSTEPS];        /* 0 a rest, 1 would play now, 2 is too quiet or thinned out now */
	uint8_t note[QD_MAXSTEPS];      /* each step's MIDI note on this chord */
	float lfo;                      /* its slow wave, 0..1 */
	float level;                    /* how far in the line is, 0..1 (its quadrant's fader) */
	float glow;                     /* 1 on a note, falling */
} qd_lane_view;

enum qd_path { QP_HANDS, QP_GLIDE, QP_PLACE, QP_MIX };
/* the buttons, for qd_buttons() */
enum { QB_T1 = 1, QB_T2 = 2, QB_T3 = 4, QB_T4 = 8, QB_PLAY = 16, QB_FFWD = 32, QB_RWD = 64, QB_FN = 128 };

typedef struct {
	qd_lane_view lane[QD_ALL];
	uint32_t step;                  /* sixteenths since the start; a bar is 16 */
	float bpm;
	uint8_t playing, key, prog, chord;   /* key: a pitch class; chord: from 0, of the progression */
	uint8_t preset[QD_QUADS], light;
	uint32_t seed;
	/* the harbors */
	uint8_t harbor, due;            /* whose key and chords sound; the one all four are at, waiting for the bar (QD_NONE) */
	uint8_t to, turn;               /* the one on its way in, or QD_NONE; and in which of its four bars, 1..4 */
	uint8_t near_;                  /* the nearest to the sliders: bits F1 8, F2 4, F3 2, F4 1 */
	float hard, soft, remix;        /* the sliders on home, 0..1: more percussive, softer, remixed */
	uint8_t entries;                /* counts up as a harbor's key is taken */
	uint8_t lean;                   /* what sits out for the CPU's sake: 1 the texture, 2 a pad note, 3 the pad's voice */
	uint8_t open;                   /* bits: the parts that may start notes now */
	uint8_t swaps;                  /* counts up as an instrument is changed for another */
	float real[4], v[4], x[4];      /* the sliders; the virtual ones the sound follows; those with their drift */
	float cost;                     /* the CPU's points from the table (harbor.c) */
	/* the panel */
	uint8_t path;                   /* what moves the virtual sliders: enum qd_path */
	uint8_t place;                  /* the place they are at or on the way to, 0..3, or QD_NONE */
	uint8_t mine;                   /* bits, F1 1: the sliders a hand has taken back */
	uint8_t recording, moves;       /* a mix is being made; how many moves it, or the last one, has */
	uint8_t ask;                    /* 1: T1 + T2 held, the average load wanted on the lights; 2: T3 + T4, the worst */
	uint8_t arc;                    /* the bar of the eight F4 shapes, 0..7: 6 the rolls, 7 the pause */
	uint8_t build;                  /* FFWD is held */
	/* what stays with the sound, and the rocker */
	uint8_t chr, glue;              /* home: the last harbor entered; the glue playing, 1..11 (HARBORS.md, 3b), or 0 */
	uint8_t changes;                /* counts up as the four bars into a harbor end */
	int8_t stop, stop_to;           /* the rocker's stop, -3 the drone (1/8) .. 2 the rush (x4); and the one tapped to, from the next beat: 3 is x8 */
	uint8_t guest;                  /* what has come in at its end: 1 + the harbor's code, 17 + on the fast side, or 0 */
	uint8_t evolve, lift;           /* Room tone's chords on the move (qd_evolve): bit 0, they are; bit 1, swapped now; from bit 2, how many steps of the scale the
	                                 * first voice is up. And of the second voice's, the chord that is lifted this time round, 1..6 or 0, and from bit 3 how many steps */
	float evolve_s;                 /* seconds to the next swap, or to the end of this one */
	uint8_t noir, noir_bar;         /* City pop's way down: 0 not on, 1 the dub, 2 the drift, 3 the noir band, 4 the dub back up; and its bar, from 1 */
	uint8_t led[8];                 /* above T1..T4, then the side from the "••" end, 0..255 */
	uint8_t side, frozen;           /* the firmware's: 1 with side C playing (sidec.c); and the stop past 1/8, no drums and the echo held: stop is -3 then */
	uint8_t water, water2, rest;    /* the firmware's: the glue between two harbors (qd_core.h, O_), or 0, and the one on top of it; and the parts (bits) that sit this bar out */
	uint8_t x8;                     /* the stop is x8, which only the page has (beyond.c): stop is 0 then, and the pace x1's */
} qd_view;

void qd_init(uint32_t seed);
void qd_seed(uint32_t seed);            /* new loops, key and chords; the echo and reverb ring on */
/* q 0, the arps: clashing loops, two players, bouncing, strums. q 1, percussion: ratchets and zaps,
 * tissue and clank, sparse gongs, chaotic clicks. q 2, textures: grains, tape haze, tuned rain,
 * frozen chords. The harbors choose, and this holds a part to one; p -1 lets it go */
void qd_preset(int q, int p);
int qd_presets(int q);
void qd_light(int on);                  /* the reverb and the last stage: 1 (from the start) in integers, 0 Glag's own */
void qd_fader(int f, float v);          /* F1..F4 as 0..3 */
void qd_buttons(uint32_t down);         /* the buttons held now: QB_ bits. What they do is in panel.c */
float qd_place(int k, int i);           /* where T1..T4's (k 0..3) saved place has slider i */
void qd_hands(void);                    /* back to the real sliders over two bars, as a second tap does (the page's map) */
void qd_wake(uint32_t seed);            /* on again after standby: new lines, from where the sliders are; the places stay */
void qd_play(int on);                   /* (in the sea, PLAY does it) */
/* n stereo frames, 48 kHz, interleaved. n a multiple of 48: the notes are placed to 1 ms */
void qd_render(int16_t *lr, uint32_t n, float gain);
#ifdef QD_OPEN
/* A place between harbors, to come back to: what decides how it sounds. The notes go on being made up: the same players, not the same recording */
typedef struct {
	uint16_t f[4];                  /* the sliders, 0..1000 */
	uint32_t seed;
	uint16_t wave[4];               /* the four waves, 65536 a turn; and how much each is stirred, 0..255 */
	uint8_t stir[4];
	uint8_t at[4];                  /* whose version of each part plays; on side C the players that are the next piece's (bits, two bytes), the slider that leads, 0 */
	uint8_t side, home;
	int8_t stop;                    /* the rocker's; -4 is frozen */
	uint8_t key, prog, chord;       /* (the chord it was on, to know it by) */
	uint8_t glue, glue2;
	uint16_t bpm;                   /* tenths */
	int8_t lev, against;            /* dB, and against home: whoever keeps it fills these in; -128 not known */
} qd_zone;
void qd_keep(qd_zone *z);               /* what plays now. (Both between two qd_render) */
void qd_again(const qd_zone *z, int there);     /* there 0: at its home, the sliders at their ends: the lines and the key. 1: the sliders at its place: the players and the waves */
extern uint8_t qd_glues[2];             /* these two glues (O_) in place of the sliders' own, for measuring; or 0 */
#endif
void qd_skip(uint32_t ms);              /* the notes without the sound: the page before Start */
const qd_view *qd_look(void);
const char *qd_chord_name(int prog, int chord);   /* its degree and quality, "i9" */
int qd_chords(int prog);                /* how many a progression has */
int qd_chord_bars(int prog, int chord); /* the bars one lasts, or 0: the harbor's */
typedef struct { const char *name, *scale; uint8_t key, prog, bpm, bars, inst[QD_QUADS]; } qd_harbor;   /* bars: a chord's */
int qd_own(int h, int q);              /* the preset part q has there: the harbor's, or where it leaves the part out what a slider
                                         * brings up in its place; -1: nothing */
int qd_hard(int h);                     /* how percussive it is, 0..100: which way a slider bends home on its way there */
const qd_harbor *qd_harbor_at(int h);   /* h: the code F1 F2 F3 F4 as a number, 0..15 */
int qd_character(int h, int k);          /* a harbor's envelope, filter, gate, echo length, glue, swing: char.c's numbers */
void qd_evolve(int how);         /* Room tone's chords: 0 as drawn (as it starts), 1 octaves on the move, 2 an octave, a fifth or a seventh */
void qd_swap(void);              /* and the two voices swapped as the second one's loop next begins */
void qd_rock(int stop);                 /* the page's buttons: the rocker straight to a stop, -3 (1/8) to 2 (x4); on the page to 3 (x8) */
void qd_hush(void);                     /* stop, with every note let go: what rings, rings out */
#ifdef QD_DESCENTS                      /* (beyond.c) */
void qd_beyond(int h, int kind);        /* what x8 is in harbor h: 1 the room, 2 the last echo frozen, 3 a grain delay, 4 clicks */
int qd_beyond_at(int h);
void qd_duck(int on);                   /* the ducking to try */
const char *qd_side_name(int h, int scale);       /* a harbor a second Glag plays there (side.c): its name, or its scale's; "" if h is none */
int qd_side_number(int h, int k);       /* its key (k 0), its tempo (1) */
void qd_solo(int parts);                /* only these parts (bits: arp 1, drums 2, texture 4, pad 8), or 0: all */
#endif
/* every note as it plays: the lane, the MIDI note, velocity 1..127 (0: the note ends) and the
 * time in ms. For the page's picture and the checks; the firmware leaves it unset. */
extern void (*qd_note_hook)(int lane, int note, int vel, uint32_t ms);
#endif

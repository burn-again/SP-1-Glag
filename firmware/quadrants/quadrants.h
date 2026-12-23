/* SPDX-License-Identifier: MIT
 * Quadrants: an arpeggiating instrument on Glag's voices. This file and quadrants.c decide the
 * notes; Glag makes every sound but the textures (texs.c). The notes are MIDI notes, but only
 * inside: they are made, bent and played in here, and none come in or go out over USB.
 *
 * Four quadrants (arps, percussion, textures, punch-in effects) of four presets each, one Glag
 * channel a quadrant. So far: the arps on channel 0, percussion on 1, and the textures, which are
 * made here (texs.c) out of what Glag has just played and added to its mix. */
#ifndef QUADRANTS_H
#define QUADRANTS_H
#include <stdint.h>

#define QD_PRESETS 4
#define QD_LANES 3                      /* lines in a preset */
#define QD_QUADS 3                      /* quadrants written so far */
#define QD_ALL (QD_QUADS * QD_LANES)    /* lines: 0..2 the arps', 3..5 percussion, 6..8 textures */
#define QD_MAXSTEPS 16
#define QD_BPM_LO 40
#define QD_BPM_HI 120                   /* (Glag's echo follows the tempo up to 120) */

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

typedef struct {
	qd_lane_view lane[QD_ALL];
	uint32_t step;                  /* sixteenths since the start */
	uint8_t bpm, playing, key, prog, chord;   /* key: a pitch class; chord: 0..3 of the progression */
	uint8_t preset[QD_QUADS], light;
	uint32_t seed;
} qd_view;

void qd_init(uint32_t seed);
void qd_seed(uint32_t seed);            /* new loops, key and chords; the echo and reverb ring on */
/* q 0, the arps: clashing loops, two players, bouncing, strums. q 1, percussion: ratchets and zaps,
 * tissue and clank, sparse gongs, chaotic clicks. q 2, textures: grains, tape haze, tuned rain,
 * frozen chords */
void qd_preset(int q, int p);
void qd_light(int on);                  /* the reverb and the last stage: 1 (from the start) in integers, 0 Glag's own */
void qd_fader(int f, float v);          /* F1..F4 as 0..3: F1 the arps, F2 percussion, F3 textures (both 0 from the start: silent) */
void qd_bpm(int bpm);
void qd_play(int on);
/* n stereo frames, 48 kHz, interleaved. n a multiple of 48: the notes are placed to 1 ms */
void qd_render(int16_t *lr, uint32_t n, float gain);
void qd_skip(uint32_t ms);              /* the notes without the sound: the page before Start */
const qd_view *qd_look(void);
const char *qd_chord_name(int prog, int chord);   /* its degree and quality, "i9" */
/* every note as it plays: the lane, the MIDI note, velocity 1..127 (0: the note ends) and the
 * time in ms. For the page's picture and the checks; the firmware leaves it unset. */
extern void (*qd_note_hook)(int lane, int note, int vel, uint32_t ms);
#endif

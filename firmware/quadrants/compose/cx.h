/* SPDX-License-Identifier: MIT
 * The composer: one sequencer that plays three engines at once: Glag with Quadrants' light parts (lq.c), the Sound bench's voices, kits and
 * rhythm makers (bench/lab.c), and side A's textures (texs.c). This is what its files share. */
#ifndef CX_H
#define CX_H
#include <stdint.h>
#define NL 10                           /* lines */
#define LK 24                           /* settings a line */
#define GK 40                           /* settings for all of them, first */
enum { L_KIT, L_KIT2, L_BASS, L_ARP, L_ARP2, L_LOOP, L_TUNE, L_ANS, L_PAD, L_AIR };
enum { G_BPM, G_KEY, G_SCALE, G_CHORDS, G_CSPEED, G_SWING, G_TEMPO, G_TFAR, G_TOFTEN, G_FORM, G_FEVERY, G_FDEPTH, G_PAUSE, G_ECHO, G_ELEV, G_EFB, G_ELEN, G_ROOM, G_RLEV, G_RSIZE,
	G_SEED, G_LEVEL, G_AROUND, G_ASPEED, G_AWIDE, G_HAND, G_HFAR, G_HOFT, G_FX, G_FX0, G_FX1, G_FX2, G_FX3, G_ETYPE, G_EDARK, G_EROUGH, G_LIVE = 36, G_LTIME, G_LREP, G_LTHROW };      /* (from G_LIVE on: the hands on the page, which no piece keeps) */
enum { K_SND, K_TRICK, K_DB, K_OCT, K_STEP, K_LEN, K_HIGH, K_LOWC, K_ECH, K_ROM, K_D0, K_D1, K_D2, K_D3, K_ROLL, K_ALWAYS, K_OFF, K_TRIM, K_TURN, K_TONE, K_V0, K_V1, K_V2, K_V3 };                /* (V0 to V3: the sound's own four faders, -1 as made) */
/* sounds: 0.. Glag's voices, 100.. light pads, 200.. kits, 400 wind, 401 the far hammer, 500.. the bench's hits, 600.. its voices, 700.. its airs, 800.. side A's textures, 900.. the composer's own (own.h) */
/* the textures, in cx_tex.c */
void cx_tex_kind(int k, uint32_t seed);         /* -1 none */
void cx_tex_step(uint32_t k, int chord_from, int chord_len, float ms);
void cx_tex_level(float far, float gain_);
void cx_tex_chord(const int *pc, int n);        /* notes, for its drips and what it holds */
void cx_tex_ms(float *hl, float *hr, float *e, float *v);
#endif

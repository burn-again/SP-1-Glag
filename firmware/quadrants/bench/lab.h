/* SPDX-License-Identifier: MIT
 * The sound bench: small generators for the SP-1. Every part has four faders and seven deals, and any part can stand in for another.
 * 24 kHz, blocks of 48 (2 ms), float, no malloc, no libm. */
#ifndef LAB_H
#define LAB_H
#include <stdint.h>
typedef uint32_t u32;
#define SR 24000.0f
#define N 48
#define DT 0.002f
enum { RHY, NOTE, VOX, HIT, AIR, FX, ANS, ECHO, ROOM, SLOTS };
/* every setting has a number, and all of them go through lab_set and lab_get */
/* a firmware may keep the busiest functions in RAM, where nothing waits for the flash (LAB_HOT) */
#ifdef LAB_HOT
#define HOT __attribute__((noinline, section(".hot.lab")))
#else
#define HOT
#endif
enum { I_MOD = 0, I_DEAL = 9, I_PAR = 18, I_STR = 54, I_CHR = 90, I_ENV = 94, I_DRUM = 104, I_TIME = 108, I_BPM = 112, I_ROOT, I_SCALE, I_CHORDS, I_ANSK, I_OCT, I_OCT2, I_ELEV, I_RLEV, I_FAD, I_ROCK = 125, I_MUTE = 126, I_GAIN = 130, I_LIFE = 131, I_LFO = 134, I_LIV = 154, I_DRIVE = 254, I_ALL = 343, I_TIGHT = 343 };
void lab_init(void);
void lab_load(int id);
void lab_set(int id, float v);
float lab_get(int id);
void lab_apply(void);          /* change parts at once, not at the next quiet moment (2 ms later) */
void lab_hit(void);
void lab_strike(int lane);     /* 0 to 3 a lane's drum on its own, 4 to 7 the lane with all that hangs on it */
void lab_bypass(int on);       /* 1 without the effect, 2 without the living part, 4 without what the drums drive, or a sum of them */
void lab_block(float *l, float *r);
const float *lab_bus(int b);   /* the voice, its answer, the drums, the air: what each just did, in one channel */
int lab_seen(void);
const float *lab_live(void);   /* where the living parts are: 73 numbers, see living.h and drive.h */
int lab_ram(int slot, int mod);
int lab_n(int what);
void lab_seed(u32 s);
#endif

/* SPDX-License-Identifier: MIT
 * The sound bench: small generators for the SP-1, each with four faders and the rocker.
 * 24 kHz, blocks of 48 (2 ms), float, no malloc, no libm. */
#ifndef LAB_H
#define LAB_H
#include <stdint.h>
typedef uint32_t u32;
#define SR 24000.0f
#define N 48
#define DT 0.002f
enum { RHY, NOTE, VOX, HIT, AIR, FX, SLOTS };
void lab_init(void);
void lab_load(int id);
void lab_fader(int i, float v);
void lab_rock(int n);
void lab_pick(int slot, int mod);
int lab_get(int slot);
void lab_key(float bpm, int root, int scale, int prog);
void lab_hit(void);
void lab_bypass(int on);
void lab_block(float *l, float *r);
int lab_seen(void);
int lab_ram(int slot, int mod);
void lab_seed(u32 s);
#endif

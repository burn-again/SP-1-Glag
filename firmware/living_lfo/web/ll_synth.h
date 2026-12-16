/* SPDX-License-Identifier: MIT
 * Living LFO: the browser page's sound. A sketch, not the device's voice: a drone, four arp
 * voices through a low/band/high-pass morph, wind noise, crackle and a reverb, all following
 * the engine's live parameters. Float only and no libm, like the engine, so the same code
 * could be measured on the M4F model later; 48 kHz stereo. One instance. */
#ifndef LL_SYNTH_H
#define LL_SYNTH_H

#include "living_lfo.h"

#define LS_SR 48000

void ls_init(uint32_t seed);
/* After each ll_tick(): take the engine's live parameters, chord and play state. */
void ls_control(const ll_engine *e);
/* Start an event now (the caller renders up to its sample first). */
void ls_event(const ll_event *ev);
/* Render n samples (any n), added to nothing: L and R are overwritten. */
void ls_render(float *L, float *R, int n);
void ls_volume(float v);            /* master, 0..1 */
float ls_level(void);               /* output level, a slow peak meter, 0..1 */

#endif

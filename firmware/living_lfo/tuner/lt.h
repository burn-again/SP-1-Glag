/* SPDX-License-Identifier: MIT
 * Side C's tuner: what it needs of the Living LFO's page synth (ll_synth.c, with LL_TUNE only). Each of a harbor's parts can be
 * let go here: its notes, hits and movements are then handed on (lt_ev, lt_ctl) for another instrument, and it is silent. A
 * part nobody has touched sounds as it does in v23, to the sample. */
#ifndef LT_H
#define LT_H
#include <stdint.h>
enum lt_group { LG_PAD, LG_LOW, LG_ARP, LG_MEL, LG_ANS, LG_BASS, LG_COMP, LG_MORE, LG_DRUMS, LG_HATS, LG_WIND, LG_SIREN, LG_HAMMER, LG_CH0, LG_N = LG_CH0 + 4 };
enum lt_kind { LE_ON, LE_OFF, LE_DRUM, LE_HAT, LE_CHORD, LE_HAMMER, LE_GON, LE_GOFF, LE_GDRUM };
/* an event: where in the tick (samples), what, whose part; then
 *   LE_ON     note, level, seconds, its number, how hard it was meant (0..1), samples to wait
 *   LE_OFF    -, -, -, its number
 *   LE_DRUM   lane (ll_synth.c's), level          LE_HAT   0 a hat, 1 a ghost, 2 a click; level; -, -, -, samples to wait
 *   LE_CHORD  five notes: root, fifth, third, seventh, ninth
 *   LE_HAMMER Hz, level                           LE_GON, LE_GOFF, LE_GDRUM   Lesnoto's own: note or GM drum, velocity */
#define LT_EVN 256
#define LT_EVW 9
extern float lt_ev[LT_EVN * LT_EVW];
extern int lt_evn;
/* each of the tick's ten milliseconds */
enum lt_control { LC_PAD, LC_PAD_OPEN, LC_PAD_TREM, LC_WIND, LC_WIND_HZ, LC_WIND_LOW, LC_WIND_BAND, LC_SIREN, LC_SIREN_HZ, LC_LEAD, LC_BASS, LC_COMP, LC_DRUMS,
	LC_HATS, LC_OPEN, LC_STIR, LC_N };
extern float lt_ctl[10 * LC_N];
/* its echo and room: the echo's level, how much comes round again, its length in the grid's steps; the room's level, its size; the grid's tempo */
extern float lt_space[6];
extern float lt_seen[LG_N];             /* each part's peak since it was last set to 0: with lt_look only */
extern float lt_sum[LG_N], lt_act[LG_N];  /* and its level's square, summed; how many of its notes, hits or layers sound, summed each ms */
extern int lt_look;
extern float lt_sheds[8];
extern int lt_shed_own;
#ifndef LT_CAP
#define LT_CAP(k, s, y)                /* (slim/cap.c: each note by itself) */
#endif
void lt_tick(void);                     /* a tick begins */
void lt_part(int g, int on, float gain);
void lt_wipe(void);                     /* the chorus, the echo and the room let go of what they hold, over 50 ms, and come back */
void lt_quiet(int on);                  /* no sound at all, only what would be played: to work the cost out */
int lt_asleep(void);
void lt_event(int kind, int g, float a, float b, float c, float d, float e, float f);
#endif

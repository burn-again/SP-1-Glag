/* SPDX-License-Identifier: MIT
 * Living LFO: the browser page's sound. A sketch, not the device's voice, though written the way
 * the device's would be: float only, no libm, no malloc; 48 kHz stereo; one instance.
 *
 * The engine decides the notes and the harbor blend; this decides how each harbor sounds, from
 * a sound table of its own (S_*, 16 rows like the engine's harbor table) blended by the same
 * weights (out.wt), so every fader moves every one of these settings. Its parts:
 *   drone    detuned sine/triangle/saw/square stacks on the chord, a sub, swells, tremolo
 *   lead     the arp's voices 2-4: sine, triangle, saw, square, a Rhodes, vibes, a soft bell, a
 *            tenor sax, a trumpet; each note the blend's two strongest
 *   bass     the arp's voice 1 and the groove's bass line: the four waves and a double bass
 *   groove   on the engine's grid (LL_EV_STEP): eleven patterns blended (four on the floor, city
 *            pop's boogie and its D, a jazz ride, Glag's brushes, doom, breaks, dub, glitch, a
 *            heartbeat), each with drums, a bass line and comping; the drums after Glag's Lite
 *            Kit, plus a ride and Glag's brushes. In full bloom's song form the sections are
 *            arranged and the glue between them played
 *   effects  Glag's exciter, fuzz and XOR, chorus, a ping-pong delay in steps of the grid, a
 *            reverb, tape wow, lo-fi, Glag's overdrive, its glue compressor
 * With the engine's cfg.time_shapes, the time rocker is also a global envelope: slower, the
 * arp's notes and the comping swell in, sustain and ring out, the drone swells on every chord
 * and glides slowly, the drums thin to the beat and the room grows; faster, attacks are a
 * millisecond and notes short, for the engine's looping patterns.
 */
#ifndef LL_SYNTH_H
#define LL_SYNTH_H

#include "living_lfo.h"

#define LS_SR 48000

/* For host tools (ll_render -study): called as each note starts, with its kind (0 lead, 1 the
 * arp's low voice, 2 bass, 3 comping), MIDI note, length (s), level and main timbre. Null in
 * the page. */
extern void (*ls_note_hook)(int kind, float midi, float length, float amp, int timbre);

/* The sound table's columns. Levels and mixes are 0..1 unless noted. */
enum ls_param {
	S_PAD_SINE, S_PAD_TRI, S_PAD_SAW, S_PAD_SQR,  /* the drone's waves                      */
	S_PAD_SUB,       /* a sine two octaves under the chord's root                            */
	S_PAD_EXT,       /* the chord: 0 a triad, 0.5 with its seventh, 1 with the ninth too       */
	S_PAD_OCT,       /* register, semitones (taken to the nearest octave)                     */
	S_PAD_SWELL,     /* seconds to swell back after each chord change (0: none)               */
	S_PAD_TREM,      /* tremolo depth                                                         */
	S_PAD_CHORUS,    /* ensemble on the drone, the comping and the lead                       */
	S_LD_SINE, S_LD_TRI, S_LD_SAW, S_LD_SQR,
	S_LD_EP,         /* a Rhodes: FM 1:1, its bark fading in a third of a second (Glag's)      */
	S_LD_VIBE,       /* vibes: a sine and its fourth harmonic, the motor's tremolo (Glag's)    */
	S_LD_BELL,       /* a soft bell: FM 1:3.5                                                 */
	S_LD_OCT,        /* semitones (to the nearest octave): the brief's bells sat too high      */
	S_LD_ATT,        /* attack, seconds                                                       */
	S_LD_PLUCK,      /* how far the filter opens with each note                               */
	S_LD_VIB,        /* vibrato, cents                                                        */
	S_LD_LVL,
	S_BS_SINE, S_BS_TRI, S_BS_SAW, S_BS_SQR,
	S_BS_UPRIGHT,    /* a double bass: sine, octave, twelfth, the finger's thump (Glag's)      */
	S_BS_OCT,        /* semitones (to the nearest octave)                                     */
	S_BS_LVL,
	S_CP_LVL,        /* the groove's Rhodes comping                                           */
	S_DR_LVL,        /* the drums                                                             */
	/* the grooves, blended: each step's hit chance is the sum of the weights of those that
	 * hit there (see PAT in ll_synth.c) */
	S_PAT_FOUR,      /* four on the floor: at 16ths disco, at 8ths a half-time ballad          */
	S_PAT_CITY,      /* city pop: the boogie kick, 2 and 4, 16th hats, root-octave bass, stabs  */
	S_PAT_JAZZ,      /* a swung ride, feathered kick, ghosts, walking bass, Charleston comping  */
	S_PAT_DOOM,      /* after Bohren: a kick a bar, a snare on 3, long roots, a chord a bar     */
	S_PAT_BREAK, S_PAT_DUB, S_PAT_GLITCH,
	S_PAT_HEART,     /* a heartbeat: lub-dub                                                  */
	S_KICK_TUNE,     /* semitones                                                             */
	S_KICK_LEN,
	S_SNR_TONE,      /* 0 soft, 1 a bright crack                                              */
	S_HAT_LEN,
	S_BRUSH,         /* brushes for sticks: sweeps, and taps on the snare                     */
	S_CRUNCH,        /* the kit through drive and fewer bits                                  */
	S_DLY_MIX,       /* sends to the delay from the lead (full), the comping and the snares     */
	S_DLY_STEPS,     /* the echo's time in steps of the grid (3: a dotted eighth in 16ths)     */
	S_DLY_FB, S_DLY_TONE, S_DLY_PP,               /* feedback, brightness, ping-pong          */
	S_VERB_SIZE,     /* the room: 0.6 s to 10 s (its level is the engine's reverb)            */
	S_VERB_PRE,      /* pre-delay, 0..150 ms                                                  */
	S_WOW,           /* tape wow and flutter                                                  */
	S_LOFI,          /* fewer samples and bits, the whole mix                                 */
	S_DRIVE,         /* saturation, the whole mix                                             */
	S_CUT,           /* filters, octaves brighter (or darker) than the engine's morph says     */
	/* v4 */
	S_LD_SAX,        /* a tenor sax: reed and breath, a scoop up into each note, vibrato late  */
	S_LD_BRASS,      /* a trumpet: brighter the louder it plays, a short scoop                 */
	S_PAT_BRUSH,     /* Glag's Brushes: circling sweeps, taps on 2 and 4, a felt kick, a stir   */
	S_PAT_CITYD,     /* Glag's city pop D: kick 1, the a of 2, 3's and; ghosts; 16th hats       */
	S_CRK_VINYL,     /* how much of the crackle stays a crackle; the rest are hats on the grid  */
	S_CHEB,          /* Glag's Chebyshev exciter on the lead and comping, before the effects    */
	S_FUZZ,          /* Glag's fuzz (a biased hard clip) on the bass                          */
	S_XOR,           /* Glag's XOR: the kit crushed to fewer bits, XORed with its last sample   */
	S_GLUE,          /* Glag's master compressor: -10 to -22 dBFS, 1.5:1 to 6:1, soft knee      */
	/* v6 */
	S_LD_CELLO,      /* Glag's cello: a bowed saw, rosin, two poles, a body; slow bow, late vib  */
	S_LD_KOTO,       /* a plucked string on the lead (Glag's upright's pluck, up high): a koto   */
	S_LD_CHR,        /* Glag's character: the trumpet's Harmon, the sax's breath, the cello's
	                  * rosin and body, the vibes' motor (0..1)                                 */
	S_CP_VIBE,       /* the comping on vibes instead of the Rhodes                             */
	S_CRK_GRID,      /* how many crackles land on the grid as ghost notes                      */
	S_CRK_EUC,       /* ... on a Euclidean rhythm of this many pulses in 16 (0: the groove's gaps) */
	S_CRK_FORM,      /* a room that comes and goes, the crackles taking form in it              */
	S_CRK_TRAP,      /* the crackles play trap hats: eighths, sixteenths, rolls                */
	S_CRK_OFF,       /* no crackles                                                            */
	S_SNR_MUTE,      /* the snare muted: short and dark                                        */
	S_ANS_BASS,      /* the melody's answers on a soft low voice: a counterpoint                */
	S_THICK,         /* slower times: the noise glides down, the oscillators thicken            */
	S_WEAVE,         /* slower times: the layers weave in staggered Euclidean tremolos          */
	S_STUTTER,       /* faster times: stutters (a beat repeat) and vamps                       */
	/* v7 */
	S_WIND_LP,       /* the wind low-passed and softer, at every time                          */
	S_DUB_THROW,     /* dub throws: now and then a bass note sent into the echo                */
	/* v8 */
	S_HUM_MEL,       /* faster times: the hum finds a slow melody of its own                   */
	S_HAMMER,        /* a man hammering in a distant room: knocks in threes, now and then      */
	S_GUST,          /* the wind's swell on tangled cosines and parabolas; the chords glide    */
	S_TWINKLE,       /* slower times: a few high unresolved notes after the theme              */
	S_PHASE,         /* two players on one figure drifting apart (Reich), in the murk          */
	/* v9 */
	S_GKIT,          /* Geiger's own kit: the rim a ratchet, the tom a zap (no pitch)          */
	S_RIDE_OCT,      /* the ride's bell, octaves (fog: one down)                               */
	S_RIDE_NOISE,    /* the cymbals' metal taken out for noise (monolith)                      */
	S_LD_TOP,        /* the arp's upper notes folded down below this MIDI note (0 off)         */
	S_SWEEP_X,       /* the drone's filter on tangled waves, not the modulator's sine (tide)  */
	/* v11: Glag's voices, ported */
	S_LD_MBOX,       /* Glag's music box: a sine and two partials (2.76x, 5.4x) dying faster    */
	S_LD_BREATH,     /* Glag's breath: noise through a narrow band at the note, a sine under it */
	S_LD_FLUTE,      /* Glag's flute: a sine fed back on itself, breathier on the attack        */
	S_LD_RIBBON,     /* Glag's ribbon: a muted brass, two saws through a 24 dB low-pass         */
	S_LD_SHIMMER,    /* Glag's shimmer: FM, its modulator buzzing on its own feedback           */
	S_CP_ORGAN,      /* the comping on Glag's organ: four drawbars, a slow Leslie               */
	S_BS_FUNK,       /* Glag's funk bass: saw and square through an envelope filter's quack     */
	/* v14 */
	S_LD_LATE,       /* the lead's vibrato only late in long notes (Glag's), none on short ones */
	S_LD_SHAPE,      /* v15: the horn's shaped envelopes (Glag's 7): each note's contour by how it
	                  * arrives, held no longer than a breath, the vibrato on hard notes or the tail */
	/* v16 */
	S_RAIN,          /* the drone and wind sputter like rain as time speeds up (x4 and faster):
	                  * the level flutters, droplets ping high on the chord */
	S_TOP_LP,        /* a low-pass over the drone and wind's top (about the top third, from 2 kHz) */
	S_N
};
extern const float LS_SOUND[16][S_N];

void ls_init(uint32_t seed);
/* After each ll_tick(): take the engine's live parameters, weights, chord and play state. */
void ls_control(const ll_engine *e);
/* The time of the next event, in seconds (for the log only). */
void ls_clock(float t);
/* Start an event now (the caller renders up to its sample first). */
void ls_event(const ll_event *ev);
/* Render n samples (any n): L and R are overwritten. */
void ls_render(float *L, float *R, int n);
#ifdef LL_DEVICE
void ls_shed(int on);                /* device: 1 drops the synth's own textures (Glag's voices play on) */
#endif
void ls_volume(float v);            /* master, 0..1 */
/* v21: the parts as the roll draws them (0-3 the arp's voices, 4 the melody, 5 its answer and the
 * counter-lines, 6 the bass line, 7 the comping, 8 the others): what each last played (its top timbre |
 * the second's << 5 (31 none) | the top's share % << 10; -1 nothing yet), and the part editor: per harbor, level dB, cutoff 0..1 (1 open), envelope
 * -1 plucked .. +1 swelling */
int ls_part_timbre(int part);
void ls_part_set(int harbor, int part, float db, float cut, float env);
/* Shift + T1-T4: mute a layer (smoothly). 0 the drone and wind, 1 the lead (the arp's upper
 * voices), 2 the bass (the arp's low voice and the bass line), 3 the groove (drums, comping). */
void ls_mute(int layer, int on);
/* T4: the groove (drums, bass line, comping) drops out at once; off, it comes back on the next
 * bar (eight steps), after a fill over the half bar before it. */
void ls_drop(int on);
/* For the page: 0 the lead's attack (s), 1 its sustain (0..1), 2 its release (s, to -17 dB; 0
 * none), 3 note length (x), 4 the drop (0 in, 1 out, 2 waiting for the fill, 3 filling),
 * 5-8 the layers (1 on, 0 muted); v15: 9 the last ornament (OR_*, -1 none), 10 where (0 a
 * phrase's start, 1 a long note, 2 a peak, 3 an end), 11 seconds since, 12 the lane on. */
const float *ls_info(void);
float ls_level(void);               /* output level, a slow peak meter, 0..1 */
const float *ls_sound(void);        /* the sound table's blend at the last ls_control(), S_N values */
const char *ls_names(void);         /* the columns' names, one a line */
/* What the groove played since the last ls_log_clear(): rows of 5 (time, lane, note, vel,
 * length); lane 0-8 drums (kick, snare, clap, hat, open hat, ride, rim, tom, brush), 9 the
 * bass line, 10 the comping. */
const float *ls_log(void);
int ls_log_n(void);
int ls_voices(int kind);           /* notes sounding now (kind -1: all) */
/* v5: the device's load, estimated in Glag's model points (the README's table): what each
 * layer would cost as Glag's nearest voices, its space and output chain, and the governor that
 * sheds over the budget (68, Shuffle's), cheapest to lose first: two voices (as Glag's gives up
 * two), the wind, the shapers, the crackle's hats, the lead's second timbre, the drone, the
 * comping. Returns
 * [0] the total after shedding, [1] the budget, [2] the shed layers (bit k: LS_LY_ k),
 * [3] the total before, then LS_NLY layers' points. */
enum { LS_LY_SPACE, LS_LY_DRONE, LS_LY_LEAD, LS_LY_BASS, LS_LY_COMP, LS_LY_KIT, LS_LY_HATS,
       LS_LY_HISS, LS_LY_SHAPE, LS_LY_GLUE, LS_LY_LEAD2, LS_LY_POLY, LS_NLY };
const float *ls_load(void);
void ls_governor(int on);          /* shed layers over the budget (on by default) */
/* v15: the melody's ornament lane, after the field guide (on by default); off plays v14's lines */
void ls_ornaments(int on);
void ls_log_clear(void);

#endif

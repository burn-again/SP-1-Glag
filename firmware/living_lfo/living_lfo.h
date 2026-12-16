/* SPDX-License-Identifier: MIT
 * Living LFO: a generative "living LFO" engine for the SP-1. Phase 0: plain C, no hardware.
 *
 * Four faders feed four cross-coupled modulators; what comes out is a stream of events (notes,
 * crackle, drone chops, chord changes) and a set of live parameters for the sound to follow.
 * Moving any fader moves its own modulator and, through the coupling, the other three.
 *
 *   F1 Body (drone)   F2 Notes (arp)   F3 Brightness (filter)   F4 Space (reverb, texture)
 *
 * The sixteen fader corners are "harbors": stable, with fixed blended parameters. Between them,
 * "open water": the coupling and the logistic map make the music hard to repeat.
 *
 * Written the way Glag's engine is: float only (no double), no libm in the tick, no malloc,
 * no hardware. One ll_engine per instance; the caller owns the memory. The device build calls
 * ll_tick() at cfg.tick_hz from its control thread and turns events into notes.
 *
 * Everything tunable is in the config block at the top of living_lfo.c, and copied into an
 * ll_config at ll_init(), so a host test can change any of it at run time.
 */
#ifndef LIVING_LFO_H
#define LIVING_LFO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define LL_NV 4                 /* faders = modulators = voices */
#define LL_MAX_EVENTS 24        /* the most events one tick can return */

/* The harbor table's columns. The first eight are the brief's starter set; the last three were
 * added because some harbors could not be told apart without them (see living_lfo.c). */
enum ll_param {
	LP_BODY,         /* drone / pad level, 0..1                                    */
	LP_DETUNE,       /* pad detune voices, 1..7 (the device rounds)                 */
	LP_ARP_PROB,     /* chance an arp tick plays, 0..1                              */
	LP_ARP_RATE,     /* arp ticks per second                                        */
	LP_MORPH,        /* filter morph: 0 low-pass, 0.5 band-pass, 1 high-pass        */
	LP_RES,          /* resonance, 0..1                                             */
	LP_REVERB,       /* reverb mix, 0..1                                            */
	LP_CRACKLE,      /* crackle density, 0..1 (a Poisson rate, not wildness)        */
	LP_NOISE,        /* added: continuous noise level, 0..1 (wind)                  */
	LP_SWEEP,        /* added: how far the Brightness modulator sweeps the morph    */
	LP_DECAY,        /* added: a note's decay as a multiple of its gap              */
	LP_SWING,        /* added: swing at the harbor, of the grid (0 straight, 0.33 a
	                  * triplet feel), on top of the wildness swing                  */
	LP_CHORD,        /* added: seconds per chord at the harbor (with harbor_modes)   */
	LL_NP
};
extern const char *const LL_PARAM_NAME[LL_NP];

/* How a modulator's phase becomes its output. */
enum ll_shape {
	LL_SHAPE_SINE,   /* sin                                                          */
	LL_SHAPE_QUAD,   /* sin, with cos as its quadrature partner (lfo_q)              */
	LL_SHAPE_CHEB2,  /* T2(sin) = 2 sin^2 - 1: double rate                           */
	LL_SHAPE_CHEB3,  /* T3(d sin) = 4(d sin)^3 - 3 d sin: busier as depth d rises    */
	LL_SHAPE_FOLD,   /* sin(k sin), k from the modulator's own fader                 */
	LL_NSHAPE
};

/* Where a voice's notes come from. */
enum ll_source {
	LL_SRC_LOGISTIC, /* x -> lambda x (1 - x), one step per note                     */
	LL_SRC_SINE,     /* a plain sine, stepped                                        */
	LL_SRC_RIEMANN,  /* sum of sin(n^2 x) / n^2, four terms                          */
	LL_SRC_ZETA,     /* zeta(1/2 + i t) from the table; |zeta| near 0 thins notes    */
	LL_NSRC
};
extern const char *const LL_SOURCE_NAME[LL_NSRC];

/* What sets the gap after a note. */
enum ll_gapgen {
	LL_GAP_LOGISTIC, /* a second logistic map                                        */
	LL_GAP_ZETA,     /* the spacing of consecutive zeta zeros                        */
	LL_GAP_BALL,     /* a bouncing ball: each gap 0.8 of the last, reset by a kick   */
	LL_GAP_CROSS,    /* two coupled oscillators crossing                             */
	LL_NGAP
};

/* The scale's family; cfg.scale (out.scale) is the mode, a rotation of it. Every family is
 * seven degrees, so the chords, dyads and voice registers work the same in all of them: the
 * pentatonics fill their two missing degrees with a neighbour (major pentatonic C D E E G A A),
 * which makes their chords sixes and nines and their fourths suspended. */
enum ll_family {
	LL_FAM_MAJOR,    /* Ionian, Dorian, Phrygian, Lydian, Mixolydian, Aeolian, Locrian     */
	LL_FAM_MELODIC,  /* melodic minor: jazz minor, Dorian b2, Lydian augmented, Lydian
	                  * dominant, Mixolydian b6, Locrian nat2, altered                   */
	LL_FAM_HARMONIC, /* harmonic minor: harmonic minor, Locrian nat6, Ionian #5, Dorian #4,
	                  * Phrygian dominant, Lydian #2, ultralocrian                       */
	LL_FAM_HARMAJ,   /* harmonic major: harmonic major, Dorian b5, Phrygian b4, Lydian b3,
	                  * Mixolydian b2, Lydian augmented #2, Locrian bb7                 */
	LL_FAM_DOUBLE,   /* double harmonic: double harmonic major, Lydian #2 #6, ultraphrygian,
	                  * Hungarian minor, Oriental, Ionian #2 #5, Locrian bb3 bb7         */
	LL_FAM_PENT,     /* pentatonic (five modes; 5 and 6 are 0 and 1): major, suspended,
	                  * blues minor, yo, minor                                          */
	LL_NFAM
};

/* lambda for the logistic note source. */
enum ll_lambda { LL_LAMBDA_WILD, LL_LAMBDA_MONO };

/* Which voices one arp event reaches, by how many faders sit above the spread threshold. */
enum ll_spread {
	LL_SPREAD_SINGLE,     /* voice 0 (bass) alone                                     */
	LL_SPREAD_ROBIN_UP,   /* round-robin over the voices whose faders are up          */
	LL_SPREAD_ROBIN_ALL,  /* round-robin over all four                                */
	LL_SPREAD_UNISON,     /* all four at once                                         */
	LL_SPREAD_ROBIN_HIGH  /* round-robin over voices 2-4, the lead's                  */
};
/* Whole spread rules (for 0..4 faders up), as a harbor's roll picks them. */
enum { LL_SPREAD_BRIEF, LL_SPREAD_ROUND, LL_SPREAD_LEAD, LL_SPREAD_CHORDS, LL_NSPREAD };
extern const uint8_t LL_SPREAD_PRESET[LL_NSPREAD][LL_NV + 1];
extern const char *const LL_SPREAD_NAME[LL_NSPREAD];

/* LL_EV_STEP: every tick of the arp's grid, played or not (swung as the notes are): the beat,
 * for drums and anything else that keeps time. value: the step's number from ll_init (counting
 * only while playing); degree: the chord; gap: the grid's period, seconds.
 * LL_EV_LATCH: a harbor was hit (or T2 rolled again). degree: the latched harbor; value: how
 * many rolls so far, for a synth to vary its own patterns by. The harmony follows on the next
 * grid step (out.key, out.family, out.scale). */
enum ll_ev_type { LL_EV_NOTE, LL_EV_CRACKLE, LL_EV_CHOP, LL_EV_CHORD, LL_EV_STEP, LL_EV_LATCH };
#define LL_EVF_RATCHET 0x01u    /* a repeat inside a ratchet                           */
#define LL_EVF_UNISON  0x02u    /* one of a unison hit                                 */
#define LL_EVF_DYAD    0x04u    /* note2 sounds with note                              */
#define LL_EVF_NUDGED  0x08u    /* moved one step by the no-repeat rule                */
#define LL_EVF_FROZEN  0x10u    /* the voice is frozen: its note is held               */
#define LL_EVF_LOOP    0x20u    /* replayed from the pattern loop                      */

typedef struct {
	uint32_t tick;          /* when: (tick + frac) / tick_hz seconds from ll_init          */
	float frac;             /* 0..1 within that tick                                      */
	uint8_t type;           /* ll_ev_type                                                 */
	uint8_t voice;          /* 0..3                                                       */
	uint8_t flags;          /* LL_EVF_*                                                   */
	uint8_t source;         /* ll_source that made the note                               */
	int16_t degree;         /* scale degree from the key's root, voice offset included    */
	int16_t note;           /* MIDI note (-1 for non-note events)                         */
	int16_t note2;          /* dyad partner, -1 if none                                   */
	int16_t interval;       /* dyad interval in scale steps, 0 if none                    */
	float vel;              /* 0..1                                                       */
	float length;           /* decay, seconds (CHOP: how long the drone stays muted)      */
	float gap;              /* seconds from this arp event to the next arp tick           */
	float value;            /* the source's raw value 0..1 (for plots and tests)          */
} ll_event;

typedef struct {
	float tick_hz;              /* control rate                                          */
	int shape;                  /* ll_shape                                              */
	int lambda_mode;            /* ll_lambda                                             */
	int source_shared;          /* 0: each voice has its own source state; 1: one shared */
	int gapgen;                 /* ll_gapgen                                             */
	int dyads;                  /* 1: sources with two values play dyads                 */
	float snap;                 /* top and bottom of travel snapped to the rails         */
	float smooth;               /* one-pole fader smoothing per tick, 0..1               */
	float jitter;               /* fader jitter in the middle, fraction of travel (std)  */
	float mem_tau;              /* fader memory lag, seconds                             */
	float mem_amount;           /* how far the memory pulls the harbor blend             */
	float spread_threshold;     /* a fader "up" for the spread rule                      */
	uint8_t spread_rule[LL_NV + 1]; /* ll_spread for 0..4 faders up                      */
	float stagger_ms;           /* unison stagger at the threshold, shrinking to 0       */
	float norepeat_w;           /* no-repeat rule applies above this Notes wildness      */
	float coupling;             /* rate coupling strength                                */
	float depth_coupling;       /* depth coupling strength                               */
	float chaos;                /* coupled-LFO terms on the parameters                   */
	float ratchet_p;            /* ratchet chance per note at full wildness              */
	float swing;                /* swing at full wildness, fraction of the arp period    */
	float jit_ms;               /* timing jitter at full wildness (late only), ms        */
	float chop_p;               /* drone chop chance per note at full wildness           */
	float crackle_hz;           /* crackle rate at LP_CRACKLE = 1                        */
	float zeta_speed;           /* how fast t walks along the critical line, per second  */
	float zeta_thin;            /* |zeta| below which notes thin out                     */
	float zeta_floor;           /* |zeta| below which the arp is silent                  */
	float chord_s;              /* mean seconds between chord moves                      */
	int scale;                  /* the mode, 0..6, of cfg.family: in the major family
	                             * Ionian, Dorian, Phrygian, Lydian, Mixolydian, Aeolian,
	                             * Locrian                                               */
	int family;                 /* ll_family                                             */
	int key;                    /* MIDI note of the key's root                           */
	int harbor_modes;           /* 0: the brief: cfg.key, family and scale, and a drift
	                             * over I, IV, V, vi. 1: the harbor sets the family, the
	                             * mode and the progression (LL_HARBOR_*), chords move on
	                             * the bar (8 steps) every LP_CHORD seconds. 2: the key
	                             * too (LL_HARBOR_KEY)                                   */
	float latch_s;              /* > 0: a harbor, once hit (its blend weight past
	                             * LL_LATCH_ON), keeps the harmony at least this long and
	                             * until another is hit, however far the faders go.
	                             * 0: the nearest harbor sets it (with harbor_modes)     */
	int roll;                   /* 1: each hit rolls the note source, modulator shape,
	                             * gap generator, spread and loop length (from the seed) */
	int time_shapes;            /* 1: the time rocker shapes the rhythm too: slower, the
	                             * arp plays every 2nd, 4th or 8th step, notes longer;
	                             * faster, it loops its last pat_len notes, mutating     */
} ll_config;

/* What the device reads after every tick. */
typedef struct {
	float x[LL_NV];         /* conditioned fader positions, 0..1 (snapped, jittered)      */
	float mem[LL_NV];       /* each fader's slow memory                                   */
	float w[LL_NV];         /* wildness per fader: 4x(1-x)                                */
	float wg;               /* global wildness: mean of w                                 */
	float lfo[LL_NV];       /* modulator outputs, -1..1                                   */
	float lfo_q[LL_NV];     /* quadrature partners (LL_SHAPE_QUAD), else 0                */
	float phase[LL_NV];     /* 0..1                                                       */
	float rate[LL_NV];      /* Hz, after coupling and time scale                          */
	float depth[LL_NV];     /* 0..1, after coupling                                       */
	float coupling;         /* 0..1: how hard the modulators are pulling on each other    */
	float base[LL_NP];      /* the harbor blend alone                                     */
	float chaos[LL_NP];     /* the coupled-LFO terms (exactly 0 at the corners)           */
	float p[LL_NP];         /* live values: blend + harbor motion + chaos, clamped        */
	float lambda;           /* the logistic note source's lambda                          */
	float zeta_t, zeta_mag; /* where the zeta source is, and |zeta| there                 */
	float smooth_src[LL_NV];/* each voice's source, slewed: a smooth modulator           */
	int chord;              /* chord root, as a scale degree                              */
	int up;                 /* faders above the spread threshold                          */
	int drone_mute;         /* 1 while a chop has the drone muted                         */
	float time_scale;
	int playing;
	uint8_t led_track[LL_NV]; /* 0..255: the modulator's phase, a flash when it fires     */
	uint8_t led_side[LL_NV];  /* 0..255: a bar of coupling strength                       */
	float wt[16];           /* the blend's weight on each harbor (sums to 1)              */
	int harbor;             /* the nearest harbor, held a little (hysteresis)             */
	int scale;              /* the mode in use: cfg.scale, or the harbor's                */
	int family;             /* the family in use                                          */
	int key;                /* the key in use, MIDI                                       */
	int latched;            /* the harbor that set the harmony (-1: none yet)             */
	int harmony;            /* the harbor whose harmony is playing (differs while locked) */
	float latch_left;       /* seconds before another harbor can take over                */
	int locked;             /* 1: hits roll, but the harmony stays (T3)                   */
	int held;               /* 1: the arp repeats its loop exactly (T1)                   */
	int spread;             /* the spread preset (LL_SPREAD_BRIEF..), -1 if set by hand    */
	int pat_len;            /* the loop's length, arp ticks                               */
	int every;              /* the arp plays every this many grid steps (slow time)        */
	float mutate;           /* chance a loop step is played afresh (1: no loop)           */
	float tpos;             /* log2 of the time scale, -3..3                              */
	uint32_t rolls;         /* rolls since ll_init                                        */
} ll_out;

/* A pending event, waiting for its tick (ratchets, stagger, swing, jitter). */
#define LL_QUEUE 48

/* One step of the arp's loop: a rest, or the notes it played, as degrees from the chord's
 * root, so a replay follows the chords. */
#define LL_PAT_MAX 16
typedef struct {
	uint8_t valid, on, vmask, nrat;
	int8_t rel[LL_NV];       /* degree from the chord root                                */
	int8_t dy[LL_NV];        /* dyad interval in scale steps, 0 none                      */
	float vel[LL_NV];
} ll_pstep;

typedef struct {
	ll_config cfg;
	ll_out out;
	uint32_t tick;
	uint32_t rng_main, rng_jit, rng_crk;
	/* faders */
	float raw[LL_NV], sm[LL_NV], jn[LL_NV];
	int have_faders;
	/* modulators */
	float ph[LL_NV], kick[LL_NV];
	int frozen[LL_NV];
	/* note sources: [LL_NV] per voice, [LL_NV] is the shared one */
	int src_type;
	float lx[LL_NV + 1], sph[LL_NV + 1];
	float last_v[LL_NV + 1], last_v2[LL_NV + 1];
	int last_has2[LL_NV + 1];
	float zeta_walk;
	/* rhythm */
	float countdown, gap_ball, gx, cross_a, cross_b, cross_prev;
	int zero_i;
	uint32_t arp_n;
	int last_note, last_interval, robin, robin_dir, last_voice;
	int voice_last[LL_NV];     /* each voice's last note, for one of a unison */
	float flash[LL_NV];
	float chop_left, chord_left;
	int chord;
	uint32_t step_n;           /* grid steps played */
	int prog_i, chord_due;     /* harbor_modes: where in the progression; a move waiting for the bar */
	int chord_now;             /* the move goes on the next step, not the bar (a new harmony) */
	/* the latch */
	uint32_t rng_roll;
	int away, harm_due;
	float latch_left;
	/* the loop */
	ll_pstep pat[LL_PAT_MAX];
	uint32_t pat_pos;
	/* the queue */
	ll_event q[LL_QUEUE];
	int nq;
	uint32_t dropped;        /* events that did not fit the queue (should stay 0) */
} ll_engine;

void ll_config_default(ll_config *c);

/* Start (or restart) an engine. cfg may be NULL for the defaults. Deterministic for a seed. */
void ll_init(ll_engine *e, const ll_config *cfg, uint32_t seed);

/* The four faders' raw positions, 0..1 bottom to top, as the ADC gives them. Call any time;
 * the next tick smooths them. Pass only clean readings: on the SP-1 a ladder press sags every
 * fader (Wakes' sp1_fader_raw() already holds the last clean value). */
void ll_faders(ll_engine *e, const float raw[LL_NV]);

/* One control tick. Fills e->out and up to max events (LL_MAX_EVENTS is always enough).
 * Returns how many events fell in this tick, in time order. */
int ll_tick(ll_engine *e, ll_event *ev, int max);

/* Controls. */
void ll_kick(ll_engine *e, int voice);              /* track tap: jolt that modulator     */
void ll_freeze(ll_engine *e, int voice);            /* shift + track: freeze / unfreeze   */
void ll_time_step(ll_engine *e, int dir);           /* rocker: +1 faster, -1 slower       */
void ll_source_cycle(ll_engine *e, int dir);        /* shift + rocker: next note source   */
void ll_play(ll_engine *e, int on);                 /* play: start / stop new notes       */
void ll_source_set(ll_engine *e, int source);
void ll_hold(ll_engine *e, int on);                 /* T1: the arp repeats its loop       */
void ll_reroll(ll_engine *e);                       /* T2: roll the harbor's motion again */
void ll_lock(ll_engine *e, int on);                 /* T3: keep the harmony               */
void ll_spread_set(ll_engine *e, int preset, float threshold);
/* Latch harbor h now, without rolling (a patch code puts back the motion it had), and play
 * the given harmony from the next step. */
void ll_latch_to(ll_engine *e, int h, int key, int family, int mode);
/* The harmony again from cfg or the latched harbor, from the next step (after a cfg change). */
void ll_retune(ll_engine *e);
/* Right after ll_init: put the roll generator where it was after n rolls, so a patch code's
 * later rolls come out as they would have. */
void ll_rolls_set(ll_engine *e, uint32_t n);

/* The MIDI note of a scale degree (0 = the key's root) in the engine's key and scale: for the
 * drone, which plays the chord (out.chord, a degree) itself. */
int ll_midi(const ll_engine *e, int degree);

/* The harbor table, for tests and the README: row c is corner c, where c = F1<<3 | F2<<2 |
 * F3<<1 | F4 (so "1000", F1 up, is row 8). */
extern const float LL_HARBOR[16][LL_NP];
extern const char *const LL_HARBOR_NAME[16];
/* With cfg.harbor_modes: each harbor's family and mode (as cfg.family and cfg.scale), its key
 * (a pitch class, 0 C; MIDI 45-56) and chord progression (scale degrees from the key's root,
 * -1 ends it). */
extern const uint8_t LL_HARBOR_FAMILY[16];
extern const uint8_t LL_HARBOR_MODE[16];
extern const uint8_t LL_HARBOR_KEY[16];
extern const int8_t LL_HARBOR_PROG[16][8];
/* The MIDI root (45-56, A2 to G#3) of a pitch class. */
int ll_key_midi(int pitch_class);
/* Semitones above the root of degree 0..6 of a family's mode. */
int ll_scale_step(int family, int mode, int degree);

/* Filter morph to three crossfade gains (equal power): 0 all low-pass, 0.5 all band-pass,
 * 1 all high-pass. A state-variable filter gives all three outputs at once. */
void ll_morph_gains(float morph, float *lp, float *bp, float *hp);

/* Exposed for tests: the logistic step and the sine the engine uses (no libm). */
float ll_sin_turns(float t);   /* sin(2 pi t) */

#ifdef __cplusplus
}
#endif

#endif /* LIVING_LFO_H */

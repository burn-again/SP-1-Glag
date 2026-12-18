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
	LL_FAM_JAPAN,    /* v6, Japanese pentatonics: hirajoshi, in (miyako-bushi), insen, iwato,
	                  * kumoi                                                            */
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
/* LL_EV_SCENE: a scene's state took over, halfway through a morph (or the faders' own, on the
 * way back). note: the scene, 0..3, or -1 for the faders; degree: its harbor; value: its rolls,
 * as LL_EV_LATCH's. LL_EV_CHORD's value counts the chords. */
enum ll_ev_type { LL_EV_NOTE, LL_EV_CRACKLE, LL_EV_CHOP, LL_EV_CHORD, LL_EV_STEP, LL_EV_LATCH,
	LL_EV_SCENE };
#define LL_EVF_RATCHET 0x01u    /* a repeat inside a ratchet                           */
#define LL_EVF_UNISON  0x02u    /* one of a unison hit                                 */
#define LL_EVF_DYAD    0x04u    /* note2 sounds with note                              */
#define LL_EVF_NUDGED  0x08u    /* moved one step by the no-repeat rule                */
#define LL_EVF_FROZEN  0x10u    /* the voice is frozen: its note is held               */
#define LL_EVF_LOOP    0x20u    /* replayed from the pattern loop                      */
#define LL_EVF_PHRASE  0x40u    /* a phrase's last note, held (cfg.phrasing)           */
#define LL_EVF_ORN     0x80u    /* an ornament: a grace or a mordent's upper note      */
#define LL_EVF_MELODY  0x100u   /* v5: the melody writer's (cfg.melody)                */
#define LL_EVF_ANSWER  0x200u   /* v5: the responder's answer (the comping plays it)   */

typedef struct {
	uint32_t tick;          /* when: (tick + frac) / tick_hz seconds from ll_init          */
	float frac;             /* 0..1 within that tick                                      */
	uint8_t type;           /* ll_ev_type                                                 */
	uint8_t voice;          /* 0..3                                                       */
	uint16_t flags;         /* LL_EVF_*                                                   */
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
	int grid_lock;              /* 1: the grid keeps a steady pulse whatever the gap
	                             * generator does; the generator sets how many steps to
	                             * the next note (1, 2, 3, 4, 6 or 8), ratchets split a
	                             * step evenly. 0: the brief's free gaps                 */
	int phrasing;               /* 1: where a harbor asks (LL_HARBOR_PHRASE), the arp
	                             * plays in phrases of a few notes, the last one held,
	                             * then breathes, as Glag's noir leads do                 */
	int gchords;                /* 1 (with harbor_modes): the harbors with a progression
	                             * after Glag's (LL_HARBOR_GPROG) play its chromatic
	                             * chords, their notes the chord's own and its colours   */
	int melody;                 /* v5: 1 where a harbor asks (LL_HARBOR_MELODY), the lead
	                             * voice sings Glag's noir and city pop phrases: a motif,
	                             * again, an answer, a breath, and the comping answers   */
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
	/* cfg.gchords: the chord playing, when it is one of Glag's progressions */
	int gchord;             /* 1: a chromatic chord sets the notes (mel)                  */
	int chord_root;         /* its root, semitones above the key (-6..6, nearest the key) */
	int chord_n;            /* its tones, 3 or 4                                          */
	int8_t chord_iv[4];     /* the tones above its root                                   */
	uint16_t chord_col;     /* its colours, bits above its root (2 the ninth, 1 the flat
	                         * ninth, 5 the eleventh, 6 the sharp eleventh, 9 the 13th,
	                         * 11 the major seventh)                                      */
	int8_t mel[7];          /* degrees 0..6 now, semitones above the key: root, ninth,
	                         * third, eleventh, fifth, thirteenth, seventh (a tension
	                         * that would rub doubles the tone below it)                  */
	int prog;               /* the progression (LL_PROG_*), -1 none                       */
	int section;            /* a song form's section (full bloom): 0 verse,
	                         * 1 pre-chorus, 2 chorus, 3 bridge, 4 glue; -1 none          */
	int glue;               /* in a glue, its kind (LL_GLUE_*); -1 none                   */
	int lift;               /* 1 in the last chorus (a notch up)                          */
	float sec_pos;          /* how far through its section, 0..1                          */
	int sec_last;           /* 1 while the section's last chord plays (a fill is due)     */
	float bar_pos;          /* where in the bar the grid is, 0..1 (its steps: bar_len)    */
	int bar_len;            /* grid steps to the bar here: 8 (eighths) or 16 (sixteenths) */
	float rit;              /* the grid's tempo over the harbor's (v5: always 1)          */
	int world;              /* v6, full bloom: 0 city pop, 1 noir (slow), 2 bright (fast)  */
	float tf;               /* v6: the tempo's factor (full bloom's Glag-like shift)      */
	int tier;               /* v8, Geiger: the faster time's level, 0 (x1) .. 6 (x8), taken
	                         * up on a bar's line                                          */
	int tier_next;          /* v8: the level asked for (the bar before it comes)           */
	int wglue;              /* v9, full bloom: bars of glue left before the world changes
	                         * (3, 2, 1; 0 none): thinning, a wash, a fill                */
	int wglue_to;           /* v9: the world it is gluing into                            */
	float dusk;             /* v8, full bloom: 0 .. 1 from /2 toward the noir's crossing:
	                         * the band thins, the chords borrow from Aeolian              */
	int kshift;             /* semitones the song form has lifted the key (last chorus)   */
	int next_root;          /* the next chord's root, semitones above the key; -99 none   */
	float chord_steps;      /* grid steps before the chord moves                          */
	uint32_t chord_count;   /* chords since ll_init                                       */
	/* cfg.phrasing */
	float phrase;           /* how much the arp plays in phrases here, 0..1               */
	int in_phrase;          /* 1 inside a phrase, 0 breathing                             */
	/* cfg.melody (v5) */
	float melody;           /* how much the lead sings here, 0..1 (sings past 0.3)        */
	int mel_part;           /* -1 not singing, 0 a breath, 1 the motif, 2 again, 3 the
	                         * answer, 4 waiting for the responder                        */
	float arc;              /* the piece's arc, 0 sparest .. 1 fullest (Glag's C: over
	                         * four minutes, the lead's modulator in it): the phrases'
	                         * fullness, the breaths, the answers, the brushes            */
	/* v14: the visit (each arrival at a harbor deals its home; the arc starts again; each
	 * time round it deals bolder, then home again; two rounds home, a new home) */
	float arc_pos;          /* where in the arc, 0..1                                     */
	float arc_p;            /* the arc's own intensity there, 0.15..1 (o->arc less its floor
	                         * and the lead's modulator)                                  */
	int arc_loop;           /* times round the arc this visit, 0..7                       */
	float adventure;        /* how far this time round strays from home, 0 (home) .. 1    */
	int arc_shape;          /* 0 Glag's C (two peaks), 1 a slow build, 2 an early peak    */
	int kmove;              /* semitones the key has moved from home this time round      */
	float arc_s;            /* the arc's length now, seconds (240 at x1, by the time)     */
	/* scenes (ll_scene_*) */
	int scene_at;           /* the scene sounding, 0..3; -1 the faders                    */
	int scene_to;           /* a morph's target, 0..3 or -1 (the faders); -2 no morph     */
	float morph;            /* the morph, 0 (where it started) .. 1 (the target)          */
	int morph_dir;          /* 1 toward the target, -1 back                               */
	float morph_s;          /* its length, seconds                                        */
	uint8_t took;           /* faders taken back by hand during a scene (bit per fader)   */
	uint8_t scenes;         /* saved scenes (bit per scene)                               */
	float sound_x[LL_NV];   /* where the engine's faders are: the hand's, or a scene's    */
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

/* A scene: what was sounding when it was saved (T1-T4 held), to morph back to. */
#define LL_NSCENE 4
typedef struct {
	uint8_t valid, held, locked, pat_len, src, shape, gap, family, mode;
	int8_t harbor, harmony, spread, prog_a, prog_b;
	int16_t key;
	float x[LL_NV], ts, thr;
	uint32_t rolls;
	ll_pstep pat[LL_PAT_MAX];
	uint32_t pat_pos;
} ll_scene;

/* v14: what an arrival deals (the home) and each time round the arc changes (bolder) */
typedef struct {
	uint8_t arc, src, mshape, gap, spread, pat_len;
	int8_t reg, kmove;      /* the lead's register, semitones; the key's move              */
	float sthr;             /* the spread's threshold                                      */
	float mret;             /* a phrase opens on the visit's motif, varied (0..1)          */
	float home_p;           /* an answer comes home to the root                            */
	float space_k, sparse_k;   /* the manner's space and sparseness, scaled              */
	float arp_arc;          /* the arp's phrases and rests follow the arc (0..1)          */
	int ga, gb;             /* the progressions                                            */
} ll_deal;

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
	/* cfg.grid_lock: the pulse, and the steps to the next note */
	float grid_left, rat_sp;
	int arp_wait, cross_pend;
	/* cfg.phrasing */
	int ph_in, ph_left, ph_k, ph_n;
	/* cfg.melody (v5): the part, steps to its next note, the note in it; the motif (its
	 * long tone, its steps through the melody's set, its rhythm); what the phrase played, for
	 * the responder; the arc's clock */
	int m_part, m_wait, m_k, m_n, m_tone, m_role, m_last, m_hn, m_late;
	int m_split, m_gap;     /* v8: the breath inside a phrase: before note m_split, m_gap steps */
	int g_tier;             /* v8: Geiger's tier asked for, waiting for the bar             */
	uint32_t glue_seen;     /* v9: the step the glue last counted a bar on               */
	int ev_held, ev_harm;   /* v10: the every-nth step held through a glue, and for whom */
	int jp_step;            /* v11: glass's place on its path between the scales         */
	int m8_last[LL_NV];     /* v10: monolith's voices' last notes                       */
	uint8_t m_rhy[8], m_mrhy[8], m_mn, m_have;
	int8_t m_off[8], m_moff[8];
	int16_t m_hist[4];
	uint8_t m_hrhy[4];
	float m_lag, m_arc_t;
	/* v14: the visit: its harbor, its homes dealt, how long the faders have been away from
	 * it; the home's deal and this time round's */
	int v_h, v_loop, deal_due, v_key;
	int m_home;             /* the answer going home: its last note the root itself     */
	uint32_t v_n;
	float away_t;
	ll_deal d_home, d;
	/* cfg.gchords: the progressions (verse and chorus for a song form), where in them */
	uint32_t seed;
	int gact, gprog_a, gprog_b, gstep, form_i, gpass;
	float gsteps_left;
	/* the glue drawn between sections: the last, those used this pass */
	int glue_last;
	int glue_ext;        /* v16: full bloom's glue three bars, a chill break after a busy section */
	uint32_t glue_used;
	/* scenes: the four, where a morph started, the faders' own state while away */
	ll_scene scene[LL_NSCENE], orig, home;
	float hand[LL_NV], from[LL_NV], hand_ref[LL_NV], ts_from, ts_to, mu, mdur;
	int m_to, m_from, m_dir, m_switched, at;
	uint8_t took;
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

/* Scenes (the page's T1-T4): save what sounds now, the faders, time, harmony, motion and loop;
 * go to one over a morph (6 s at x1, longer at slower times, shorter at faster): the faders
 * glide, the harmony and motion change halfway. Go again to the scene you are going to: back
 * where you came from. Go to the one you are at: back to the faders. A fader moved by hand
 * during a scene glides back to the hand. ll_faders gives the hand's positions. */
void ll_scene_save(ll_engine *e, int k);
void ll_scene_go(ll_engine *e, int k);
void ll_scene_home(ll_engine *e);
void ll_scene_clear(ll_engine *e, int k);
const ll_scene *ll_scene_get(const ll_engine *e, int k);
void ll_scene_put(ll_engine *e, int k, const ll_scene *s);   /* a patch code's */
void ll_time_set(ll_engine *e, float ts);

/* Glag's progressions (cfg.gchords), and each harbor's (-1 ends; none: LL_HARBOR_PROG) */
enum { LL_PROG_LIFT, LL_PROG_RAIN, LL_PROG_PINES, LL_PROG_DOOM, LL_PROG_CLICHE, LL_PROG_WALL,
	LL_PROG_BALLAD, LL_PROG_CLICHE2, LL_PROG_ROYAL, LL_PROG_MARUSA, LL_PROG_TURN, LL_PROG_VAMP,
	LL_PROG_COAST, LL_PROG_LETTER, LL_PROG_FALL, LL_PROG_CIRCLE, LL_PROG_TWOFIVE,
	LL_PROG_DIMBALLAD, LL_PROG_WALKDOWN, LL_PROG_SOPH, LL_PROG_TRAVEL, LL_PROG_WIST,
	LL_PROG_INTER, LL_PROG_JTTOX, LL_PROG_RECIPE, LL_PROG_PRE1, LL_PROG_PRE2, LL_PROG_PRE3,
	LL_PROG_BR1, LL_PROG_LESNOTO, LL_PROG_LESBR, LL_PROG_MINV, LL_PROG_MINC, LL_PROG_MINP,
	LL_PROG_MINB, LL_PROG_MINC2, LL_PROG_DORB, LL_PROG_BOSSA, LL_PROG_LAMENT,
	LL_PROG_EMBERS, LL_PROG_NEAP, LL_PROG_UMBR, LL_PROG_UMBR2,
	LL_PROG_BERLIN, LL_PROG_BERLIN2, LL_PROG_BERLIN3, LL_PROG_TIDE, LL_NPROG };
/* Glag's glue between a song's sections (World II and city pop): the drums alone, the bass
 * alone, stop time (the band on the downbeat, the lead playing through), kime (the band hitting
 * a figure), a ritardando (v5: no harbor draws it), a wash (the drums out, the echo and reverb
 * up), a filter sweep, dub (stabs thrown into the echo), the half-time vamp */
enum { LL_GLUE_DRUMS, LL_GLUE_BASS, LL_GLUE_STOP, LL_GLUE_KIME, LL_GLUE_RIT, LL_GLUE_WASH,
	LL_GLUE_FILT, LL_GLUE_DUB, LL_GLUE_VAMP, LL_NGLUE };
extern const char *const LL_GLUE_NAME[LL_NGLUE];
extern const char *const LL_PROG_NAME[LL_NPROG];
extern const int8_t LL_HARBOR_GPROG[16][7];
extern const float LL_HARBOR_PHRASE[16];
extern const float LL_HARBOR_MELODY[16];   /* v5: how much each harbor's lead sings */

/* The MIDI note of a scale degree (0 = the key's root) in the engine's key and scale: for the
 * drone, which plays the chord (out.chord, a degree) itself. */
int ll_midi(const ll_engine *e, int degree);
int ll_r7_fix(const ll_engine *e, int m);   /* v18: the review's rule 7, a note off its chord tone */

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

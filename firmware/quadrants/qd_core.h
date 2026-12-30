/* SPDX-License-Identifier: MIT
 * Between quadrants.c (the clock, the chords, notes on and off, Glag's patch), harbor.c (which of
 * it all, and how far in) and the parts (arps.c, percs.c, texs.c, pads.c). A part is up to six presets, one Glag
 * channel, a fader and QD_LANES lines. A line's number l runs on through the parts: l / QD_LANES is
 * its part. */
#ifndef QD_CORE_H
#define QD_CORE_H
#include "quadrants.h"
#include "beyond.h"
#define GL_HOST_HITS                     /* (as qd_glag.c: the percussion's calls, the textures') */
#define GL_HOST_TEX
#define GL_HOST_PADS
#define GL_HOST_CROSS
#define GL_HOST_NAIL
#ifdef QD_SIDEC                          /* (side C: sidec.c, in the firmware only) */
#define GL_HOST_SIDEC
#endif
#include "../living_lfo/glag/glag_engine.h"
#ifdef QD_HOT                            /* (what runs every ms, in RAM: device/app/hot.ld) */
#define HOT __attribute__((noinline, section(".hot.qd")))
#else
#define HOT
#endif

/* a line's ranges. A preset's step() may read len and div its own way: see arps.c */
typedef struct {
	uint8_t len, div;               /* steps, sixteenths a step */
	uint8_t base;                   /* the lowest note its chord tones may have; 0: not notes, the preset fills its row */
	uint8_t span;                   /* how many chord tones up it walks */
	uint8_t cycles;                 /* its slow wave's length, in loops */
	uint8_t gate;                   /* a note's length, in 1/16 of a step */
	float enter, full;              /* the fader: where the line starts to come in, where it is all in */
	float vel, dens0, dens1;        /* its loudest velocity; the share of steps with the fader at 0 and 1 */
} lane_def;

typedef struct {
	uint8_t voice;                  /* enum gl_voice */
	float level, chr, echo, verb;   /* the channel's */
	const lane_def *lane;           /* QD_LANES of them */
	void (*rolled)(void);           /* after a new roll, or 0 */
	void (*step)(uint32_t k);       /* each sixteenth */
	void (*tick)(uint32_t inc);     /* each ms while playing, or 0; inc: the clock's, 2^32 a sixteenth */
	void (*patch)(float *c);        /* 50 times a second: tone, length and pan from the fader and the waves */
} preset_def;
extern const preset_def ARP[QD_PRESETS], PERC[QD_PRESETS], TEX[QD_PRESETS], PAD[QD_PRESETS];

/* a chord: five pitch classes above the key, and its root. Off-world's also have the bars each lasts (0: the harbor's), and
 * their seven tones as The Living LFO has them: root, ninth, third, fourth, fifth, sixth, seventh, in semitones over the
 * key. A progression is as many chords as it likes */
#define QD_PROGS 22                     /* (19 to 21 are those between Doom strums and Bouncing) */
#define QP_PIVOT QD_PROGS               /* on the page, the way into a harbor of side.c's and out: two chords made for it */
#define QD_ROOM 17                      /* Room tone's: more chords than a row has steps */
#define QD_SECOND 18                    /* and its second voice's, right after them: played over them (pads.c) */
enum { QP_DOWN = 14, QP_NOIR, QP_UP };     /* noir.c's: the pivot down, the noir's own line, the pivot back up */
typedef struct { uint8_t pc[5], root; const char *name; uint8_t bars; int8_t seven[7]; } chord_def;
extern const chord_def CHORDS[];
extern const uint8_t PROG_AT[QD_PROGS + 1];     /* where each begins */
#ifdef QD_DESCENTS
extern chord_def pivot_[2];
#define PROG(p) ((p) == QP_PIVOT ? (const chord_def *)pivot_ : &CHORDS[PROG_AT[p]])
#define CHORDS_IN(p) ((p) == QP_PIVOT ? 2 : PROG_AT[(p) + 1] - PROG_AT[p])
#else
#define PROG(p) (&CHORDS[PROG_AT[p]])
#define CHORDS_IN(p) (PROG_AT[(p) + 1] - PROG_AT[p])
#endif
void chord_seven(const chord_def *c, int key, int n[7]);        /* those tones' MIDI notes, the root from A2 to G sharp 3 less what is over a tritone */
int chord_drawn(const chord_def *c, int key, int half, int out[3]);      /* Room tone's, as its hum plays them (0: another's); out 0: how many halves such a chord has */
int drawn_steps(const chord_def *c, int half);          /* its sixteenths, or those of its first half */
int second_steps(int chord, int to, int turn);          /* those from one chord of the second voice's to another, on its turn'th time round */

/* a line as rolled. The seed sets these; the presets read them */
#define ROOT (-1)
typedef struct {
	int8_t tone[QD_MAXSTEPS];       /* which chord tone, from the line's base up; ROOT: the chord's root */
	float when[QD_MAXSTEPS];        /* it plays once the line is this dense */
	float odd[QD_MAXSTEPS];         /* its own dice */
	uint32_t phase;                 /* its wave, 2^32 a turn */
	int off_ms, off_note, sent;     /* the note sounding, for its end; sent: Glag is told of it */
	int again_ms, again_note, again_vel;   /* a double hit's second half */
} loop_t;
extern loop_t lp[QD_ALL];
extern qd_view vw;
extern float fader[QD_QUADS];           /* each part's fader: in the sea, worked out from all four sliders */
extern float fs[QD_QUADS];              /* the same, smoothed */
extern float gain[QD_QUADS];            /* a part's level under dropouts, moved once a ms: 1 all of it */
extern float stay;                      /* what is held: 1, and once PLAY is off down to 0 in two seconds */
extern uint32_t clock_ph;               /* into the sixteenth, 2^32 one */
extern uint32_t tick;                   /* sixteenths played since power-on: the step after this one */
extern gl_patch pt;

/* a part's own time: its steps last 2^-pace sixteenths; REST: it takes none. Bars and chords keep the clock's */
#define REST (-9)
#define QD_NONE_K 0xFFFFFFFFu
extern int8_t pace[QD_QUADS];
void part_pace(int q, int p);
uint32_t part_at(int q, uint32_t *ph);  /* the step it is on, and how far in */
void parts_from(uint32_t k);            /* every line begins again at sixteenth k */
float beat_ms(void);                    /* a sixteenth of the clock's; step_ms() is a step of the part at work */

const lane_def *ld(int l);              /* a line's ranges, in the preset playing */
float rf(void);                         /* the dice, 0..1, from the seed: each quadrant has its own */
int ri(int n);
float clamp01(float x);
float ramp01(float x, float a, float b);
int tone_note(int base, int tone);      /* a chord tone's MIDI note now */
int walk(int tone, int span);
void drift(int l);                      /* now and then, one of a loop's steps moves on */
float dens(int l);                      /* the share of its steps a loop plays now */
float step_ms(void);
void on(int l, int note, int vel, int ms);
void lent(int l, int note, int vel, int ms);    /* a visitor's note, in the voice it brought to the arps' channel */
void arps_back(void);                   /* the arps' channel changes voice: its notes end */
void lens_now(void);                    /* lines have other lengths: the view's, and each keeps its first notes */
void shown(int l, int note, int vel, int ms);   /* a hit made some other way, for the view */
/* a line that is a loop of steps: the step it is on if that one plays now, else -1 */
int turn(int l, uint32_t k);
float loud(int l, float accent);        /* how loud, 0..1: its velocity, its fader, its wave */
uint32_t chord_at(uint32_t k);          /* sixteenths into this chord, at step k */
int chord_steps(void);                  /* sixteenths a chord */
void patch_soon(void);                  /* the patch, as soon as there is a quiet block for it */
int may(int q);                         /* may this part start a note now? */
void let_go(int l);                     /* a held note's end */
int swap_to(int q, int p);              /* a part onto another preset, the clock running on: its lines anew */
uint32_t qd_now(void);                  /* ms since the start */
void parts_off(void);                   /* every note of the sequencer's ends */
void part_again(int q);                 /* a part puts its instrument on again: something else has had its channel */
void deal_all(void);                    /* those lines at once, not over the next five ms */
void deal_later(int on_);               /* the parts changed until 0: their lines one after another, over 20 ms */
float exp2_(float x);

/* ---- harbor.c ---- */
extern struct sea_ {
	float kit_tone, kit_len;        /* the kit's coupling, added to each hit's own (0 outside the sea) */
	float leap;                     /* the arps' chance of an octave up */
	float hammer;                   /* how much of it there is */
	uint32_t from, next;            /* the steps this chord began on, and the next one does */
	uint32_t mid;                   /* Room tone's: from its start to its fall, an octave down */
	uint32_t swing;                 /* how late the off steps are, 2^32 a step */
	uint8_t at[QD_QUADS];           /* whose version of each part plays: home's (chr.now); on the way into another harbor, more and more of its */
	uint8_t to;                     /* the harbor on its way in, or QD_NONE */
	/* the sliders away from home, 0..1: towards something percussive, or something that isn't; and how near the middle
	 * the nearest of them is */
	float hard, soft, remix;
	uint8_t punch;                  /* the punch-in held, 1..4, or 0 */
	uint8_t hold_pad;               /* the pad has let go for a while: the reverb is frozen */
} sea;
void sea_init(uint32_t seed);
void sea_seed(uint32_t seed);
int sea_begin(void);                    /* the first ms: everything where the sliders are, at once. 1 if this was it */
void sea_where(void);                   /* where the sliders are: 50 times a second, a block before the rest */
void sea_tick(void);                    /* 50 times a second, before the patch */
void sea_patch(void);                   /* and in it, after the presets' own */
void sea_step(uint32_t k);              /* a sixteenth begins, before the parts play it */
void sea_hold(int q, int p);            /* the page's: a part held to one preset, or let go (-1) */
const chord_def *sea_ahead(uint32_t k, uint32_t *left, int *key);      /* the chord after this one, in how many sixteenths */
int sea_leap(void);                     /* the arps' dice for it */
void sea_long(void);                    /* how long a chord lasts, worked out again: the rocker has moved */
int sea_home(int up, int prog);         /* on the next bar line, the key so many semitones up and these chords; prog -1, the harbor's own */
void sea_back(int key, uint32_t k);     /* City pop again after its noir: from the third of its chords, in this key */
void sea_stop(void);                    /* the key and the chords the rocker's stop has, in the harbor that has others at each */
int sea_plain(void);                    /* no other home, no fifth and no drop is waiting for the bar line */
float sea_level(int q, int h);          /* the level part q has in harbor h with the sliders where they are */
int sea_wanted(int q);                  /* the preset a part should play, or QD_NONE */
void sea_fifth(int up);                 /* the key up so many semitones, on the next bar line */
void sea_build(int on);                 /* FFWD held; let go, the drop (drama.c) */

/* Bouncing (1001) and Doom strums (1011) are one harbor, whichever end F3 is at, and the rocker goes from one to the other: Doom
 * strums at 1/8 and 1/4, Bouncing at x4, and at the three stops between something of both */
int joined(int h);                      /* is h that one */
int row_at(int h);                      /* where the tables have harbor h now: h, or for that one 11, 16, 17, 18 or 9 */
int as_one(int h);                      /* h; for that one the one of the two it is nearer to, 11 or 9 */
float sea_mix(void);                    /* and where the rocker has it: 0 Doom strums, 1 Bouncing */
int sea_corner(void);                   /* the harbor all four sliders are at or on their way to, or -1 */
void sea_land(int h, uint32_t k);       /* the sequencer again after side.c's, in harbor h, its first sixteenth k */

/* ---- side.c: the two harbors a second Glag plays, on the page ---- */
#include "descents.h"
struct side_ {
	uint8_t on;                     /* it has the players, and not the sequencer */
	uint8_t busy, soon, take;       /* the four bars over; they begin at the next bar line; it takes the players now */
	uint8_t at, key;                /* the harbor that is wanted; the key it is in */
	uint8_t fifth;                  /* semitones the key is to be up there */
	uint32_t k0;                    /* the bar line the way over began on */
	int t;                          /* sixteenths into it */
	float a, out;                   /* how loud the sequencer is, 1 but on the way; and the other */
};
#ifdef QD_DESCENTS
extern struct side_ side;
void side_init(void);
int side_over(int h);                   /* is harbor h one that this plays */
int side_begin(int h);
void side_a(uint32_t k);                /* a sixteenth of the sequencer's begins */
void side_step(uint32_t k);             /* one of its own does */
void side_take(void);
void side_ms(void);
void side_held(void);
void side_hush(void);                   /* every note let go */
void side_tick(void);                   /* 50 times a second */
void side_patch(void);
void side_tick_a(void);                 /* and with the sequencer, on the way */
void side_patch_a(void);
float side_bpm(void);
void side_seed(uint32_t seed);
void side_fifth(int up);
#else                                   /* (without: nothing of it) */
static const struct side_ side = {.a = 1.0f};
#define side_init() ((void)0)
#define side_over(h) 0
#define side_begin(h) 0
#define side_a(k) ((void)0)
#define side_step(k) ((void)(k))
#define side_take() ((void)0)
#define side_ms() ((void)0)
#define side_held() ((void)0)
#define side_hush() ((void)0)
#define side_tick() ((void)0)
#define side_patch() ((void)0)
#define side_tick_a() ((void)0)
#define side_patch_a() ((void)0)
#define side_bpm() vw.bpm
#define side_seed(s) ((void)(s))
#define side_fifth(u) ((void)(u))
#endif

/* ---- sidec.c: side C, twelve pieces of The Living LFO's whose notes are stored, past the rocker's x4 ---- */
#ifdef QD_SIDEC
extern struct sidec_ {
	uint8_t on;                     /* it has the players, and not the sequencer */
	uint8_t at;                     /* whose piece */
	uint8_t moved;                  /* a has: Glag's channels are to know */
	uint8_t empty;                  /* ms until Glag has emptied its channels: side A's not heard before */
	float a;                        /* how loud the sequencer is, 1 but on the way over */
	float out;                      /* Glag's output, times this: a piece's level */
} sidec;
void sidec_init(void);
int sidec_has(int h);                   /* has harbor h one */
int sidec_ms(void);                     /* each ms, with it on or not. 1: the sequencer is to begin */
void sidec_patch(void);                 /* the sequencer's patch is made */
void sidec_mix(float *hl, float *hr, float *e, float *v);
void sidec_hush(void);                  /* every note let go */
float sidec_cost(void);                 /* what it takes, in the table's points */
float sidec_fall(float x);              /* 2^x for an x under 0, as the tuner had it: under 0.9993, so what rings long rings shorter. Its drums and pads were tuned by that */
#else                                   /* (without: nothing of it) */
static const struct { uint8_t on, at, moved, empty; float a, out; } sidec = {.a = 1.0f, .out = 1.0f};
#define sidec_init() ((void)0)
#define sidec_has(h) 0
#define sidec_ms() 0
#define sidec_patch() ((void)0)
#define sidec_mix(hl, hr, e, v) ((void)0)
#define sidec_hush() ((void)0)
#define sidec_cost() 0.0f
#define sidec_fall(x) exp2_(x)
#endif

/* ---- open.c: a slider on its way from one harbor to the next ---- */
enum { O_ECHO = 1, O_REMIX, O_SLICE, O_FROZEN, O_HELD, O_GRAINS, O_HAZE };
struct open_ {
	uint8_t on;                     /* a slider is partway, or a part still plays another harbor's */
	uint8_t glue, glue2, tape;      /* the glues, O_ or 0: the slider's nearest its middle, and the next one's; the texture that is one, 1 + its preset */
	uint8_t rest;                   /* parts (bits) that sit this bar out */
	uint8_t head, slice;            /* the echo's read head, and how many sixteenths it repeats */
	uint8_t hold;                   /* the reverb is held */
	uint8_t ice;                    /* frozen between two harbors (side C's too): what rang then is held, texs.c */
	uint8_t alone, back;            /* the pad holds only its lowest note; it swells into the next chord */
	uint8_t half;                   /* parts (bits) at half their speed */
	uint8_t turn[2];                /* steps the arps' bar and the kit's are turned by */
	uint8_t len[6];                 /* the steps a line of the arps' or the kit's has, or 0 */
	uint8_t beat;                   /* the pattern (char.c's) the pad is cut in, */
	int8_t oct[QD_LANES];           /* semitones each line of the arps' is up */
	float groove, accent;           /* how deep; and the notes that aren't in it are so much softer */
	float thin;                     /* the share of the kit's hits left out */
	float much, cut;                /* the glue's texture's strength; how much of the remix there is */
	float lift;                     /* the whole of side A this much louder, where what plays is quieter than home; or softer */
};
#define O_TEXTURE(g) ((g) == O_FROZEN || (g) == O_GRAINS || (g) == O_HAZE)
#define O_IS(g) (open_.glue == (g) || open_.glue2 == (g))
#ifdef QD_OPEN
extern struct open_ open_;
void open_init(void);
void open_where(const float *v, const float *s);        /* 50 times a second: where the sliders are, 0..1, and their waves, -1..1 */
float open_stir(int i);                 /* how much of slider i's there is: all of it after a pull, a third after eight bars at rest */
void open_step(uint32_t k);             /* a sixteenth begins */
float open_part(int q);                 /* what is left of a part's own level */
void open_patch(void);
int open_slider(void);                  /* the slider that leads, or QD_NONE */
void open_zone(qd_zone *z, int set);    /* quadrants.h: qd_keep and qd_again, side A's part, */
void sidec_zone(qd_zone *z, int set);   /* side C's, */
uint32_t *sea_waves(void);              /* and side A's waves */
void sea_key(int key, int prog);        /* on the next bar line */
float sea_weight(int h);                /* how much of harbor h the sliders are at */
int sea_up(void);                       /* the parts (bits) that play, a glue's texture aside */
#define OPEN_LIMIT 71.0f                /* the points up to which everybody plays between side A's harbors: its limit (75), less 2 for headphones and 2 to spare */
#define OPEN_LIMIT_C 62.0f              /* and between side C's pieces: some of them take more than was reckoned */
#define ICE_F 0.63f                     /* frozen between two harbors: where F3 is for the texture, */
#define ICE_MUCH 0.6f                   /* and how much of the glue there is */
void tex_ice(float loud);               /* what rings is held from now on, that loud; 0: let go of it */
float sea_plan(void);                   /* what is about to play takes, before anything sits out */
float sea_part(int q);                  /* what a part takes */
int open_glue(int h, int i);            /* the glue between harbor h and the one slider i leads to */
int pad_airs(int p);                    /* the light pad (AIR_) preset p plays, or 0 */
void tex_wear(int p);                   /* a glue's texture, on side C */
void tex_turn(uint32_t k);              /* a step of the textures, or QD_NONE_K: a ms; on side C */
int sidec_chord(int what, int x);       /* side C's chord: 0 its sixteenths, 1 how many are gone, 2 is note x of it */
int drama_pause(void);                  /* the pause before the return, in sixteenths */
int char_len(int h, int l);             /* the steps a line has in harbor h, or 0 without that part */
int char_gate(int h);                   /* the pattern a harbor cuts its pad in, or would, */
int char_beat(int g, uint32_t s);       /* and is it open in sixteenth s */
#else                                   /* (without: nothing of it) */
static const struct open_ open_ = {.cut = 1.0f, .lift = 1.0f};
#define char_beat(g, s) 1
#define open_init() ((void)0)
#define open_where(v, s) ((void)0)
#define open_stir(i) 1.0f
#define open_step(k) ((void)0)
#define open_part(q) 1.0f
#define open_patch() ((void)0)
#endif

/* ---- char.c: what stays with the sound until another harbor is entered ---- */
enum { G_WASH = 1, G_STOP, G_FILTER, G_SLOWING, G_KIT, G_STUTTER, G_THROW, G_ROOT, G_HITS, G_VAMP, G_FILL };
extern struct chr_ {
	uint8_t now;                    /* home: the harbor whose character sounds */
	uint8_t glue;                   /* the glue playing (G_), or 0 */
	uint8_t alone;                  /* the pad holds only its lowest note */
	uint8_t head;                   /* the echo's read head, for a stutter */
	uint8_t back;                   /* the pad starts a chord early and swells into it */
	float sink, lean;               /* every tone lower, 0..1; the tempo's lean back, 1 none */
	float a, d, s, r, f0, f1, ft;   /* the held notes' envelope, seconds; their filter's start, end and time */
	float pad;                      /* the pad's level now, under the gate and the dropouts */
	uint16_t cast[QD_QUADS];        /* ms a part goes on into the echo */
} chr;
void char_init(void);
void char_start(int h);
void char_bar(void);                    /* a bar line */
int char_glue(uint32_t s, int up);      /* the parts open in the glue's sixteenth s */
void char_tick(void);                   /* 50 times a second */
void char_ms(void);
void char_patch(void);
int char_drop(uint32_t e);              /* the harbor's own dropouts: the parts open in eighth e */
int char_own(void);                     /* has it any? */
int len_now(int l);                     /* the steps an arps' or a kit's line should have: the harbor's, a visitor's, its own */
#define len_of(l) ((int)vw.lane[l].len) /* and has: set as each sixteenth begins */
int euclid(uint32_t s, int hits, int steps);    /* does step s of so many play, with the hits spread evenly? */
int char_euclid(void);
void cast(int h, int q, int ms);        /* harbor h throws this note of part q's into the echo */

/* ---- rocker.c: the stops of time, and what comes in at its ends ---- */
#define SLOW(h) (1 + (h))               /* a visitor's number: a harbor's on the drone's side, and on the rush's */
#define FAST(h) (17 + (h))
extern struct guest_ {
	uint8_t on;                     /* the visitor that is here, or 0 */
	uint8_t len[QD_LANES * 2];      /* lines it gives other lengths, or 0 */
	uint8_t head;                   /* the echo's read head: 1 repeating, shorter each time, 3 backwards */
	uint8_t sink;                   /* semitones the held pad is down */
	int8_t lift;                    /* and the arps up */
	uint8_t mask;                   /* the only parts to be heard, or 0 */
	uint8_t string;                 /* the echo tuned to the root */
	float thin, soft;               /* the share of the arps' notes left; the arps' and the kit's loudness */
	float gate;                     /* the pad's level, or under 0 the harbor's own gate */
} guest;
void time_init(uint32_t seed);
void time_tap(int by);                  /* the rocker tapped: a stop slower (-1), faster (1) */
int time_due(void);                     /* it is not yet where it is wanted */
void time_take(void);                   /* and now it is */
void time_step(uint32_t k);             /* a sixteenth begins */
void guest_beat(int q, uint32_t k);     /* and each part's turn to play in it */
void guest_ms(void);
void guest_patch(void);
void guest_leave(void);
void paces_now(void);                   /* each part's pace again: something else has changed it */

/* ---- noir.c: City pop at the rocker's slow stops ---- */
extern struct noir_ {
	uint8_t on;                     /* Glag's City to Noir has the players */
	uint8_t kit, sparse;            /* the drums are still City pop's; only their kick is left */
	uint8_t mute;                   /* nothing is rendered (qd_skip): it can't begin */
	float level;                    /* the drums' level */
} noir;
int stop_at(int h);                     /* the rocker's stop as harbor h's parts take it: at City pop the slow ones divide nothing */
void noir_init(void);
void noir_step(uint32_t k);             /* a sixteenth begins, after the sea's own */
void noir_leave(uint32_t t);            /* sixteenth t of the way into another harbor */
void noir_ms(void);
void noir_tick(float t);                /* 50 times a second; t: sixteenths into another harbor */
void noir_patch(void);
float noir_level(int q, float now, float own);  /* a part's next level: now it is at now, and City pop would have it at own */
float noir_tempo(void);                 /* over City pop's */
float noir_cost(void);
int noir_ends(int *key);                /* does City pop come back at the next bar line, and in which key */

/* ---- drama.c ---- */
extern struct drama_ {
	uint8_t lead;                   /* parts (bits) whose turn begins on this sixteenth: they are to play something */
	uint8_t home;                   /* the return after a pause: on the root, with a kick or the hammer */
	int8_t lift;                    /* semitones the arps are up */
	float dry;                      /* the dry sound under a punch-in */
} drama;
void drama_init(uint32_t seed);
void drama_step(uint32_t k);
int drama_glue(void);                   /* does the arc want a bar of glue now? */
void drama_restart(void);
void drama_ms(void);
float drama_grow(void);
float drama_push(void);
int drama_lands(void);
int drama_waits(void);                  /* FFWD's build, or its drop, is on */
void perc_lead(int home);               /* percs.c: a hit, now, whatever the pattern has */

/* ---- room.c: the hammer ---- */
void room_init(uint32_t seed);
void room_step(float amount);           /* each sixteenth */
void room_ms(float amount);
void room_hit(float vel);               /* a knock, now */
void room_call(int knocks, float gap, float shrink);    /* this many now, gap ms apart, each gap so much of the last */
void room_mix(float *hl, float *hr, float *e, float *v);

/* ---- drums.c: how a light drum is made; kits.c: which, and when ---- */
enum { BODY_ = 1, NOISE_, MODES_, SHAKER_, STRING_, RUNGLER_, GENDY_ };
typedef struct {
	uint8_t kind, out;              /* which partials (MODES_), or the filter's side (NOISE_: low, band, high) */
	uint8_t with;                   /* another sound struck with it */
	float hz, level;                /* 0 Hz: the note it is given */
	float ring, rise, hold;         /* seconds to -60 dB, up, and in between */
	float a, b, c, hit;             /* its kind's own (drum_hit); a knock of noise at the start */
} drum_def;
void drums_init(uint32_t seed);
void drum_hit(int l, const drum_def *d, float note, float vel, float ring, float bright);
void drum_bus(int l, float left, float right, float echo, float verb);
void drums_mix(float *hl, float *hr, float *e, float *v);
void drums_cut(void);                   /* silent, at once */
int drums_busy(void);                   /* voices sounding */
#define QD_HEAVY 5                      /* the percussion's presets on Glag's voices; after them the light ones */
#define QD_LIGHT 14
extern const lane_def KIT_LINES[QD_LIGHT][QD_LANES];
void light_rolled(void);
void light_step(uint32_t k);
void light_tick(uint32_t inc);
void light_patch(float *c);
void light_drum(int lane, int note, float vel);
void side_drum(int kit, int role, int soft, float vel, float ring);     /* side C's: a kick, a snare or a hat of one of these kits, or of Glag's Lich ones (from QD_LIGHT) */
void side_drums(int kit, float level, float echo, float verb);          /* and how loud, and how far into the echo and the reverb */
void perc_tap(int l, float vel);        /* the arps' line l has a note */
uint32_t weave(void);                   /* the twelve steps of Bells and skins: a bit for each the bars play */
int twelfth(int q);                     /* and the one part q is on */
int remix_beat(int q, int b);           /* the beat of the bar a remix has put at beat b */

/* ---- airs.c: the light pads ---- */
enum { AIR_HUM = 1, AIR_IRON, AIR_CHOIR, AIR_WIND, AIR_WAVE, AIR_CHORD, AIR_REED, AIR_FLUTES, AIR_BOWS, AIR_GLASS, AIR_TONES, AIRS };
void airs_init(uint32_t seed);
void air_wear(int kind);                /* from now on this one; 0: none of them */
void air_shape(float a, float r);       /* its notes' shape: home's (chr), but a seconds up and r to nothing */
void air_own(int i, float a, float d, float s);         /* the hum's next one, its own: seconds up, seconds down to where it stays, and where that is */
void second(int i, int note);           /* a note of the hum's second voice, 0..2; 0 lets it go */
void air_note(int i, int note, int vel);
void air_end(int i);
void air_cut(void);                     /* silent, at once */
extern const float *air_dials;          /* a channel's numbers in place of the pads' (side C), or 0 */
int airs_busy(void);
void airs_mix(float *hl, float *hr, float *e, float *v);

/* ---- offworld.c: harbor 0010's own pad, music box and tenor ---- */
#define OFF_LINES 7                     /* its presets' numbers: an arp, a texture, a pad */
#define OFF_BOX 4
#define OFF_SAWS 17
void saws_init(uint32_t seed);
void saws_chord(const int n[4]);        /* the root, fifth, third and seventh, from now on */
void saws_end(float s);                 /* let go: seconds to -60 dB */
void saws_how(int alone, int thin);     /* the root alone; twelve saws, from the next chord on */
void saws_bass(int fifth, int ms);      /* the bass, for so long: the root, or the fifth below it */
extern uint8_t saws_on;                 /* anything of it sounds */
void saws_mix(float *hl, float *hr, float *e, float *v);
extern uint8_t bells_on;                /* a note of its music box does */
void bells_mix(float *hl, float *hr, float *e, float *v);
extern const lane_def BOX[QD_LANES], TENOR[QD_LANES];
void box_rolled(void);
void box_step(uint32_t k);
void box_tick(uint32_t inc);
void box_patch(float *c);
void tenor_rolled(void);
void tenor_step(uint32_t k);
void tenor_tick(uint32_t inc);
void tenor_patch(float *c);
void off_ask(void);                     /* its visitor at the slow end begins; and sixteenth t of it */
void off_beat(int t);

/* ---- pads.c ---- */
void pads_init(uint32_t seed);
int pad_air(void);                      /* the light pad that plays (AIR_), or 0: one on Glag's voices */
int pad_holds(void);                    /* it holds its notes, and does not strike them */
void pads_worn(void);                   /* another pad has been put on */
void pads_beat(uint32_t k);             /* a sixteenth of the clock's: the chords */
void pads_lead(void);                   /* a stab, now (the held ones have none) */

/* ---- percs.c ---- */
void perc_drum(int lane, int note, float vel, float len);       /* one drum of the kit, now: 0 a kick, 1 a snare, 2 a hat, 7 a ghost */
void perc_ring(int note, float vel, int ms);                    /* a gong on the arps' channel, lent to it */

/* ---- panel.c ---- */
void panel_init(void);
void panel_start(void);                 /* with the hands, where the sliders are */
void panel_ms(void);
void panel_aim(float v[4]);             /* where the virtual sliders are, or where a glide is taking them */
void tex_init(void);                    /* the textures' place in Glag's mix */
int in_chord(int note);                  /* is it one of the chord's tones, in any octave */
void notes_now(void);                   /* the view's notes, from the tones */
#endif

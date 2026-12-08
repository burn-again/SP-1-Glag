/* Glag: the world pieces (179 to 190, audition builds only). Included by glag_engine.c after
 * glag_play.h (it plays its notes through voice_note, the arpeggiator's and MIDI's way in).
 *
 * Twelve after music the sixteenth-note bar doesn't hold: Afrobeat's interlocking ostinatos,
 * Ethio-jazz in 12/8, the mbira's two interlocking parts, a Gnawa night speeding up, Congolese
 * sebene, the West African bell over 12/8, a Macedonian brass band's 7/8, a Bulgarian 11/8, an
 * Anatolian 9/8, a tala of ten beats, Balinese kotekan, Peruvian chicha. Approximations of the
 * styles' devices, no one's tune in them.
 *
 * Each piece has a cycle (its meter): so many pulses (the engine's step is the pulse), grouped
 * ("322" for 7/8: long, short, short), accents on the groups' starts. The drums are written as a
 * pattern per lane, the melodic channels as parts: a riff (scale steps, ties, rests; a pattern may
 * run over several cycles, so parts can cross), a lead (a template of strong and weak onsets the
 * player fills with a motif, repeats with changes, then rests: call and response), stabs (the
 * chord's notes), a hand drum (low, high, both). The chords change on the cycle, not the bar.
 * None of it runs unless one of these pieces is loaded (wm_x), so every other piece renders as it
 * did.
 *
 * World II (gl_world_style 1, wm_sf): the same twelve as songs, each with a form of its own (an
 * intro the players come into one by one, verses, choruses with a head the piece keeps, a bridge on
 * other chords, a solo, breaks, an outro and an ending), the glue between drawn afresh each play
 * (a drum break, the bass alone, stop time, a kime, a wash, a trade, a ritardando, a dub, a filter
 * sweep), each part's dynamics written note by note (accents, short notes, notes let ring), three
 * versions of every pattern for the sections, and the plucked strings' brightness following how
 * hard they are played. World I is the code above World II's, as it was. */

enum { WK_NONE, WK_RIFF, WK_LEAD, WK_STAB, WK_DRUM, WK_OWN };
#define WMF_ACCEL 1u                       /* the tempo creeps up, then eases back (a Gnawa night) */
#define WMF_ORN 2u                         /* the lead ornaments: graces, mordents */
#define WMF_FILL 4u                        /* the drums fill the last group of every eighth cycle */
#define WMF_KEEP 8u                        /* (World II) the piece's own dynamics and colour, as World I's */
#define WMF_MINI 16u                       /* (World II) now and then a small fill inside a section */

typedef struct {
	const char *pat;                   /* one char per pulse (it may run over several cycles) */
	uint8_t kind, ref;                 /* ref 0: steps from the chord's root; 1: from the key's tonic */
	int8_t oct;                        /* semitones off the channel's register */
	float vel;
	const char *acc;                   /* (World II) each pulse's dynamics: 1..9 a level, a..i that level
	                                    * short, A..I let ring, '.' the meter's lean */
} wm_part;
/* (World II) a section: its kind, progression bars, which channels play (0: all), its flags, its
 * versions (2 bits each: the drums' patterns, then each channel's part, then the progression; 0 the
 * kind's own, 1 A, 2 B, 3 C; the progression 1 the verse's, 2 the chorus', 3 the bridge's), its tempo
 * (percent; 0 the kind's) */
typedef struct { uint8_t kind, bars, on, fl; uint16_t var; uint8_t tk; } wm_sec;
typedef struct {
	uint8_t len, cyc;                  /* pulses in the cycle; cycles to the progression's bar */
	const char *grp;                   /* the cycle's groups, as lengths */
	uint8_t prog, scale, f;
	float swing;                       /* the off pulses (odd within a group) late, of a pulse */
	float tk;                          /* the pulse's rate over the patch's tempo */
	const char *kit[6];                /* kick, snare, hats, bell, shaker, toms */
	wm_part part[4];
	float room, echo;
	int8_t det[4];                     /* each channel's detuning, cents (Bali's ombak) */
	/* (World II) the patterns' B and C (a lane 0: A's; "" silent; a part of kind 0: A's), the chorus'
	 * and the bridge's progressions, the form, the glue it draws from, the intro's entries (each
	 * channel's bar, '-' not in it), the head (a template the piece's melody is made for), the kime's
	 * strokes, the lead's channel and its partner in a trade (9 none), the fills' kind, the plucked
	 * strings' brightness, a guitar's own fuzz */
	const char *kitB[6], *kitC[6];
	wm_part partB[4], partC[4];
	uint8_t prog2, prog3;
	const wm_sec *form;
	uint8_t nform;
	const char *glue, *stag, *head, *kime;
	uint8_t lead, trade, ft;
	float bright, fz;
} wm_def;

/* the drums' letters: X an accent, x a hit, v soft, ? now and then; the snare's g a ghost, s the
 * squashed snare; the hats' o open (O loud); the toms a to d (A to D loud) */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"   /* (the tables leave World II's fields, or the rest of a part, zero) */
static const wm_def WM[WM_N] = {
	/* 1 Lagos Ostinato: Afrobeat. 4/4 in sixteenths, a little swung; the drums' open hats and
	 * ghosted snare, a shekere, a clave; the bass's ostinato, the rhythm guitar's muted scratch
	 * round a tenor line, a horn riffing and resting. D Dorian, i7 IV7 i7 */
	{16, 1, "4444", 57, 0, WMF_FILL, 0.12f, 1.0f,
	 {"X......xX.....x.", "....X..g..g.X.gg", "xxoxxx.xxxoxx.xx", "v..v..v...v.v...", ".X.x.X.x.X.x.X.x", ""},
	 {{0, WK_NONE, 0, 0, 0.0f}, {"1..1..c.1..3.4..1..1..c.1..5.4.3", WK_RIFF, 0, 0, 1.0f},
	  {"3.5m3.5m3.5m6m5m", WK_RIFF, 0, 12, 0.85f}, {"X..x..X.x...X.......x.x.X..x..X.", WK_LEAD, 0, -5, 1.0f}},
	 0.8f, 0.7f, {0, 0, 0, 0}},
	/* 2 Addis Chik-Chika: Ethio-jazz. 12/8 (four beats of three), the chik-chika shuffle on the
	 * hats; the bass walking the tizita's five notes, the vibes improvising, a trumpet's
	 * written head. F, the tizita minor (Hirajoshi's steps), i bVImaj7 i */
	{12, 1, "3333", 58, 7, WMF_ORN, 0.0f, 1.0f,
	 {"X.....x.x...", "...X..g..X..", "X.xX.xX.xX.x", "", "", ""},
	 {{0, WK_NONE, 0, 0, 0.0f}, {"1..4..6.54..1..4..3.21..", WK_RIFF, 0, 0, 1.0f},
	  {"X..x.xX.....X.x..xX.....", WK_LEAD, 0, 0, 0.9f},
	  {"4..5.43..2.1-----.......4..5.4.6..5.4-----......", WK_RIFF, 1, -7, 0.9f}},
	 0.9f, 0.8f, {0, 0, 0, 0}},
	/* 3 Mbira Cycle: Shona mbira. A cycle of 48 in four phrases of twelve, the kushaura's notes on
	 * the beat, the kutsinhira's between them (each alone a broken line, together a stream), the
	 * hosho's triplet shake, a voice singing over it. G Mixolydian, I I IV ii */
	{12, 1, "3333", 59, 0, 0, 0.0f, 1.0f,
	 {"v.....v.....", "", "", "", "X.xX.xX.xX.x", ""},
	 {{0, WK_NONE, 0, 0, 0.0f},
	  {"g.3.e.5.c.7.g.3.e.5.b.8.g.3.d.6.b.8.f.4.d.6.b.8.", WK_RIFF, 1, 0, 1.0f},
	  {".1.5.3.7.5.9.1.5.3.7.6.3.1.5.4.8.6.3.2.6.4.8.6.3", WK_RIFF, 1, 0, 0.85f},
	  {"X--x--X-----......X--x-X-----......X--------....", WK_LEAD, 0, 5, 1.0f}},
	 1.0f, 0.7f, {0, 0, 0, 0}},
	/* 4 Gnawa Lila: Morocco. A triplet grid, the qraqeb's iron clack on the hats, handclaps, a big
	 * drum; the guembri's riff, a voice calling; the night speeding up and easing back. E minor
	 * pentatonic, one chord */
	{12, 1, "3333", 60, 0, WMF_ACCEL, 0.0f, 1.0f,
	 {"X.....x.....", "...x.....x.x", "X.xX.xX.xX.x", "", "", ""},
	 {{0, WK_NONE, 0, 0, 0.0f}, {"1..1.21..b.c1..1.21..3.2", WK_RIFF, 1, 0, 1.0f},
	  {"X--x-X--..X--x-X-x-X--..", WK_LEAD, 0, 7, 1.0f}, {"B..n..B..n.n", WK_DRUM, 0, 0, 0.9f}},
	 1.0f, 0.6f, {0, 0, 0, 0}},
	/* 5 Sebene: Congolese soukous, the dance break. Four on the floor, the rim's syncopation, the
	 * hats' sixteenths; the bass busy, the lead guitar's arpeggios, a second guitar's line
	 * between. E, I IV V IV */
	{16, 1, "4444", 61, 0, WMF_FILL, 0.0f, 1.0f,
	 {"X...X...X...X...", "..x..x.X..x..x.X", "XxxxXxxxXxxxXxxx", "", "", ""},
	 {{0, WK_NONE, 0, 0, 0.0f}, {"1.1..5.38.5.3.1.", WK_RIFF, 0, 0, 1.0f},
	  {"1353135313531353", WK_RIFF, 0, 12, 0.8f}, {"3.5.3.2.1...5.3.4.6.4.3.2...4.2.", WK_RIFF, 0, 0, 0.8f}},
	 0.7f, 0.6f, {0, 0, 0, 0}},
	/* 6 Bell & Kora: West Africa, 12/8. The standard bell (seven strokes of twelve), a rattle, the
	 * high drum's offbeats on a tom; the kora's ostinato, a balafon improvising, a log drum. F
	 * Lydian, I II */
	{12, 1, "3333", 62, 0, 0, 0.0f, 1.0f,
	 {"X.....x..x..", "", "", "X.x.xx.x.x.x", "x.xx.xx.xx.x", ".c..c..c..c."},
	 {{0, WK_NONE, 0, 0, 0.0f}, {"153.85153.75264.96264.85", WK_RIFF, 1, 0, 0.9f},
	  {"X.xx.xX.x..xX.x.xx..X...", WK_LEAD, 0, -12, 0.9f}, {"B..n.bB..n..", WK_DRUM, 0, 0, 0.8f}},
	 0.9f, 0.7f, {0, 0, 0, 0}},
	/* 7 Lesnoto Brass: a Macedonian brass band's 7/8 (3+2+2, slow quick quick). The tapan's beater
	 * on the groups, its switch between; the tuba's oom, the sax's afterbeats, the trumpet's line
	 * ornamented. G harmonic minor, i iv V7, two cycles each */
	{7, 2, "322", 63, 1, WMF_ORN, 0.0f, 1.0f,
	 {"X..x.x.", ".gx.g.x", "", "", "", ""},
	 {{0, WK_NONE, 0, 0, 0.0f}, {"1..5.5.1..c.3.", WK_RIFF, 0, 0, 1.0f},
	  {"X--x-x-X----x-X--x-X-X-----.", WK_LEAD, 0, 0, 1.0f}, {".5..5.5.3..3.3", WK_RIFF, 0, 0, 0.75f}},
	 0.8f, 0.6f, {0, 0, 0, 0}},
	/* 8 Kopanitsa: Bulgaria, 11/8 (2+2+3+2+2), fast. The drums on every group, the bass on its
	 * starts, an organ's held chord for the accordion's, the reed's runs, ornamented. D, the
	 * Ukrainian Dorian (its sharp fourth), i II7 i */
	{11, 2, "22322", 64, 13, WMF_ORN | WMF_FILL, 0.0f, 1.3f,
	 {"X.x.X..x.x.", ".x.x.xg.x.x", "XxXxXxxXxXx", "", "", ""},
	 {{0, WK_NONE, 0, 0, 0.0f}, {"1.5.1..5.3.", WK_RIFF, 0, 0, 1.0f},
	  {0, WK_OWN, 0, 0, 0.0f}, {"XxXxXxxXxXxXxXxXxxXxXx", WK_LEAD, 0, -5, 1.0f}},
	 0.7f, 0.5f, {0, 0, 0, 0}},
	/* 9 Karsilama Fuzz: Anatolian psych, 9/8 (2+2+2+3). The darbuka's dum and tek on the kick and
	 * the snare, its ka on the hats; the bass's flat second, an organ's held chord, a guitar's
	 * line, hammered. E Phrygian dominant (Hijaz), I bII I */
	{9, 1, "2223", 65, 3, WMF_ORN, 0.0f, 1.0f,
	 {"X...X....", "..x...xx.", ".x.x.x..x", "", "", ""},
	 {{0, WK_NONE, 0, 0, 0.0f}, {"1.1.c.21.", WK_RIFF, 0, 0, 1.0f},
	  {0, WK_OWN, 0, 0, 0.0f}, {"X.x.X.x.X-xX.x.Xx-", WK_LEAD, 0, 0, 1.0f}},
	 1.0f, 0.75f, {0, 0, 0, 0}},
	/* 10 Jhaptal: India, ten beats (2+3+2+3), two pulses each. The tabla's theka (dhi na, dhi dhi
	 * na, ti na, dhi dhi na), the tanpura's drone, a plucked line coming home to the first beat, a
	 * flute's breaths. C#, Bhairav (the double harmonic), one chord */
	{20, 1, "4646", 66, 4, WMF_ORN, 0.0f, 1.0f,
	 {"", "", "", "", "", ""},
	 {{"D.n.D.D.n.t.n.D.D.n.", WK_DRUM, 0, 0, 1.0f}, {0, WK_OWN, 0, 0, 0.0f},
	  {"X.x.X.xxX.x.X.x.xxX.", WK_LEAD, 0, 0, 1.0f}, {0, WK_OWN, 0, 0, 0.0f}},
	 1.0f, 0.6f, {0, 0, 0, 0}},
	/* 11 Kotekan: Bali. A cycle of 32, the gong at its start and the kempur halfway; the kempli
	 * keeping the beat on the bell, the ceng-ceng's clatter on the hats, the kendang; two
	 * metallophones interlocking (polos on the beat, sangsih between, together one stream), the
	 * second tuned 18 cents sharp so their shared notes shimmer. Pelog, no chords to speak of */
	{32, 1, "44444444", 67, 12, 0, 0.0f, 1.0f,
	 {"X.....x...x.....X.....x...x.x...", "..x.x...g.x..x...x..x.x..g..x.x.", "x.xox.xxx.xox.xxx.xox.xxx.xox.xx",
	  "x...x...x...x...x...x...x...x...", "", ""},
	 {{0, WK_NONE, 0, 0, 0.0f}, {"1...............c...............", WK_RIFF, 1, 0, 1.0f},
	  {"1.12.21.2.23.32.3.34.43.2.23.32.", WK_RIFF, 1, 0, 0.9f}, {".3.23..3.4.34..4.5.45..5.4.34..4", WK_RIFF, 1, 0, 0.9f}},
	 1.0f, 0.5f, {0, 0, 0, 18}},
	/* 12 Chicha Mirage: Peru, cumbia amazonica. The guiro's scrape on the shaker, the timbal on the
	 * backbeat, congas on the toms; the bass's root and fifth, an electric piano chopping the
	 * offbeats, a guitar's surf-bright line into a long echo. A minor, i iv V7 */
	{16, 1, "4444", 68, 0, WMF_FILL, 0.06f, 1.0f,
	 {"X.......X..x....", "....X.......X..g", "", "..x...x...x...x.", "X.xxX.xxX.xxX.xx", "......cd......cc"},
	 {{0, WK_NONE, 0, 0, 0.0f}, {"1..c.c..1..c.c..1..c.c..1..3.5..", WK_RIFF, 0, 0, 1.0f},
	  {"..x...x...X...x...x...x...X.m.x.", WK_STAB, 0, 0, 0.8f}, {"X.x.X.x.X...x.x.X.x.X.xxX.......", WK_LEAD, 0, 0, 1.0f}},
	 0.9f, 0.85f, {0, 0, 0, 0}},
};
#pragma GCC diagnostic pop

static int wm_slen(const char *s)
{
	int n = 0;
	while (s && s[n])
		n++;
	return n;
}
/* ---- the cycle: its length, the progression's bar in pulses, each pulse's place in its group ---- */
static uint8_t wm_len = 16, wm_gin[32], wm_kl[6], wm_pl[4];
static uint32_t wm_gmask;                  /* the groups' starts */
/* the lead's state, each channel: its motif (scale steps over the chord's root, one per pulse of
 * its template), repeats played and to play, cycles to rest, the last step and when */
static int8_t wm_mot[GL_NCH][48];
static uint8_t wm_rep[GL_NCH], wm_rmax[GL_NCH], wm_rest[GL_NCH], wm_on[GL_NCH], wm_cycles;
static int8_t wm_lastd[GL_NCH];
static uint32_t wm_lastp[GL_NCH];
static int wm_lastn[GL_NCH];
/* notes waiting a moment (a strum's strings, a grace's main note, a mordent) */
typedef struct { float t, vel, gate; int8_t note; uint8_t ch, how; } wm_wait;
static wm_wait wm_q[48];                   /* (World I uses 24 of them, World II all) */
static float wm_acc_t;                     /* the accelerando's clock */
/* the piece playing (World I's or World II's), the patterns and parts playing now (World II: the
 * section's versions), the pulse they start from (World II: the section's first; World I: 0) */
static const wm_def *wm_d = &WM[0];
static const char *wm_kp[6];
static const wm_part *wm_pt[4] = {&WM[0].part[0], &WM[0].part[1], &WM[0].part[2], &WM[0].part[3]};
static uint32_t wm_p0;

static int wm_vox_on(int ch)
{
	return wm_x && CH[ch].voice == GV_CHOIR && wm_pt[ch]->kind == WK_LEAD;
}
static float wm_step_s(void) { return 15.0f / (gl_tempo_bpm(P.g[GP_TEMPO]) * cp2_tk); }

/* the key's scale step nearest the pitch class (its index in scale_pc) */
static int wm_idx(int pc)
{
	int best = 0, bd = 99;
	for (int i = 0; i < scale_n; i++) {
		int d = (pc - scale_pc[i] + 12) % 12;
		d = d > 6 ? 12 - d : d;
		if (d < bd) {
			bd = d;
			best = i;
		}
	}
	return best;
}
/* a scale step's note: d steps from the reference (index ri), the reference placed near base */
static int wm_note_of(int ri, int d, int base)
{
	const int t0 = scale_pc[0];
	const int rr = (scale_pc[ri] - t0 + 12) % 12;
	const int lo = base - 6 - rr;
	const int tonic = lo + ((t0 - lo) % 12 + 12) % 12;  /* the tonic, so that the reference falls in base-6 .. base+5 */
	int n = ri + d, o = 0;
	while (n < 0) {
		n += scale_n;
		o--;
	}
	while (n >= scale_n) {
		n -= scale_n;
		o++;
	}
	return tonic + 12 * o + (scale_pc[n] - t0 + 12) % 12;
}
/* a note clashing with the chord (a semitone from one of its tones, not among the melody's notes
 * this chord allows) moved onto that chord tone */
static int wm_fit(int note)
{
	const int pc = ((note % 12) + 12) % 12;
	if ((mel_mask >> pc) & 1u)
		return note;
	if ((chord_mask >> ((pc + 1) % 12)) & 1u)
		return note + 1;
	if ((chord_mask >> ((pc + 11) % 12)) & 1u)
		return note - 1;
	if ((mel_mask >> ((pc + 1) % 12)) & 1u)
		return note + 1;
	return (mel_mask >> ((pc + 11) % 12)) & 1u ? note - 1 : note;
}
static int wm_is_chord(int ri, int d)
{
	int n = ri + d;
	n = ((n % scale_n) + scale_n) % scale_n;
	return (chord_mask >> scale_pc[n]) & 1u;
}
static int wm_snap(int ri, int d)
{
	for (int k = 0; k < 4; k++) {
		if (wm_is_chord(ri, d + k))
			return d + k;
		if (wm_is_chord(ri, d - k))
			return d - k;
	}
	return d;
}

static void wm_pluck(chan *c, int ch, int note, float vel, float gate, int how);
static void wm_damp_add(int ch, nvoice *v, float t);
/* ---- one note, in the channel's own voice (how: 1 muted, 2 slurred; World II's 4 short, 8 let ring) ---- */
static void wm_note(chan *c, int ch, int note, float vel, float gate, int how)
{
	const int v = c->voice;
	if (v == GV_TRUMPET || v == GV_SAX || v == GV_CELLO || v == GV_CHOIR) {
		int lo, hi;
		ph_range(v, reg_base(c, ch), &lo, &hi);         /* the instrument's middle */
		while (note > hi)
			note -= 12;
		while (note < lo)
			note += 12;
	}
	vel = clampf(vel, 0.05f, 1.0f);
	switch (v) {
	case GV_HARP:
		if (wm_sf) {
			wm_pluck(c, ch, note, vel, gate, how);
			break;
		}
		voice_note(c, ch, note, vel, gate);
		break;
	case GV_KALIMBA:
	case GV_KOTO: {
		if (wm_sf) {
			wm_pluck(c, ch, note, vel, gate, how);
			break;
		}
		const int koto = v == GV_KOTO, n = koto ? 4 : 3, k = c->ks_next;
		if (!c->ks_len[k] && budget_used() + (koto ? 1 : 2) > fm_cap)
			return;
		c->ks_next = (uint8_t)((k + 1) % n);
		const float hz = mtof(ivl_note(ch, (float)note)) * speed * pbend, tone = eff_tone(ch);
		if (koto)
			ks_pluck(c, k, hz, vel, KOTO_EA0 + KOTO_EA1 * tone, 0.62f + 0.33f * tone, expmap(P.ch[ch][CP_LENGTH], 0.5f, 5.0f), 1);
		else
			ks_pluck(c, k, hz, vel, 0.15f + 0.8f * tone, 0.5f + 0.45f * P.ch[ch][CP_CHAR], expmap(P.ch[ch][CP_LENGTH], 0.4f, 6.0f), 0);
		c->glow = vel;
		break;
	}
	case GV_TRUMPET:
	case GV_SAX:
	case GV_CELLO:
		ph_slur_now = (uint8_t)((how & 3) == 2);
		line_fire(c, ch, note, vel, gate, (how & 3) == 2 ? 0.2f : 0.6f);
		ph_slur_now = 0;
		c->glow = vel;
		break;
	case GV_CHOIR:
		if (wm_vox_on(ch)) {
			vox_fire(c, ch, note, vel, gate, 0.7f);
			break;
		}
		voice_note(c, ch, note, vel, gate);
		break;
	case GV_GUITAR:
		guitar_pluck(c, note, vel, gate, (how & 3) == 1);
		break;
	default: {
		if (wm_sf && (v == GV_VIBES || v == GV_MARIMBA) && note > 64)
			vel *= clampf(1.0f - (float)(note - 64) * 0.025f, 0.72f, 1.0f);   /* (World II: the high bars softer) */
		nvoice *nv = voice_note(c, ch, note, vel, gate);
		if (wm_sf && (how & 4) && nv)
			wm_damp_add(ch, nv, gate);                 /* (World II: a short note damped) */
		break;
	}
	}
}
static void wm_later(int ch, int note, float vel, float gate, int how, float t)
{
	if (t <= 0.0005f) {
		wm_note(&CH[ch], ch, note, vel, gate, how);
		return;
	}
	const int qn = wm_sf ? 48 : 24;
	for (int i = 0; i < qn; i++)
		if (wm_q[i].t <= 0.0f) {
			wm_q[i].t = t;
			wm_q[i].vel = vel;
			wm_q[i].gate = gate;
			wm_q[i].note = (int8_t)note;
			wm_q[i].ch = (uint8_t)ch;
			wm_q[i].how = (uint8_t)how;
			return;
		}
}

/* the pulse's accent: the cycle's first strongest, a group's start strong, the rest varied */
static float wm_acc(int pos)
{
	return pos == 0 ? 1.0f : (wm_gmask >> pos) & 1u ? 0.86f : 0.64f + 0.1f * rnd();
}
static float wm_swing(int pos) { return (wm_gin[pos] & 1u) ? wm_d->swing * wm_step_s() : 0.0f; }
/* a pattern's run of ties after position i: the note's length in pulses */
static int wm_held(const char *pat, int L, int i)
{
	int n = 1;
	while (n < L && pat[(i + n) % L] == '-')
		n++;
	return n;
}

/* ---- a riff ---- */
static void wm_riff(chan *c, int ch, const wm_part *pt, uint32_t p)
{
	const int L = wm_pl[ch], i = (int)((p - wm_p0) % (uint32_t)L), pos = (int)(p % wm_len);
	const char k = pt->pat[i];
	if (k == '.' || k == '-')
		return;
	const float act = eff_activity(ch);
	if (!((wm_gmask >> pos) & 1u) && rnd() < 0.35f * (1.0f - act))
		return;                                        /* thinned, off the groups' starts */
	const int base = reg_base(c, ch) + pt->oct;
	const int ri = pt->ref ? 0 : wm_idx(chord_pc[0]);
	int note;
	int how = 0;
	if (k >= '1' && k <= '9')
		note = wm_note_of(ri, k - '1', base);
	else if (k >= 'a' && k <= 'i')
		note = wm_note_of(ri, -(k - 'a' + 1), base);
	else if (k == 'm') {
		note = wm_note_of(ri, 0, base);
		how = 1;
	} else
		note = place(chord_pc[rndi(chord_n)], (float)base, base - 5, base + 7);
	if (how == 0 && k != '*' && rnd() < 0.05f * act)   /* now and then a neighbour */
		note = wm_note_of(ri, (k >= 'a' ? -(k - 'a' + 1) : k - '1') + (rnd() < 0.5f ? 1 : -1), base);
	note = wm_fit(note);
	const float ss = wm_step_s();
	const float gate = (float)wm_held(pt->pat, L, i) * ss * (0.45f + 0.8f * P.ch[ch][CP_LENGTH]);
	float vel = pt->vel * wm_acc(pos) * (how == 1 ? 0.75f : 1.0f);
	if (c->voice == GV_GUITAR && how == 1) {           /* a scratch: two strings, muted */
		wm_later(ch, note, vel, 0.05f, 1, wm_swing(pos));
		wm_later(ch, note + 7, vel * 0.9f, 0.05f, 1, wm_swing(pos) + 0.008f);
		return;
	}
	wm_later(ch, note, vel, gate, how, wm_swing(pos));
}

/* ---- stabs: the chord's upper notes on the pattern's onsets (a guitar strums them) ---- */
static void wm_stab(chan *c, int ch, const wm_part *pt, uint32_t p)
{
	const int L = wm_pl[ch], i = (int)((p - wm_p0) % (uint32_t)L), pos = (int)(p % wm_len);
	const char k = pt->pat[i];
	if (k != 'x' && k != 'X' && k != 'm')
		return;
	if (k == 'x' && rnd() < 0.3f * (1.0f - eff_activity(ch)))
		return;
	const int base = reg_base(c, ch) + pt->oct;
	int nt[3], n = 0;
	for (int j = 1; j <= 3; j++, n++)
		nt[n] = place(chord_pc[j % chord_n], (float)(base + 4 * n), base - 2, base + 12);
	const float gate = (k == 'm' ? 0.06f : 1.0f) * wm_step_s() * (0.5f + 0.8f * P.ch[ch][CP_LENGTH]);
	const float vel = pt->vel * (k == 'X' ? 1.0f : k == 'm' ? 0.5f : 0.72f + 0.1f * rnd());
	const float sw = wm_swing(pos);
	for (int j = 0; j < n; j++)
		wm_later(ch, nt[j], vel * (j ? 0.85f : 1.0f), gate, k == 'm', sw + (c->voice == GV_GUITAR ? 0.011f * (float)j : 0.0f));
}

/* ---- a hand drum: B low, N high, T between, D low and high together, ? a ghost now and then ---- */
static void wm_drum(chan *c, int ch, const wm_part *pt, uint32_t p)
{
	const int L = wm_pl[ch], i = (int)((p - wm_p0) % (uint32_t)L), pos = (int)(p % wm_len);
	char k = pt->pat[i];
	const float act = eff_activity(ch);
	if (k == '.' && rnd() < 0.07f * act)
		k = '?';                                       /* an ornament between the strokes */
	if (k == '.' || k == '-')
		return;
	if (k == '?' && rnd() < 0.5f)
		return;
	const int base = reg_base(c, ch) + pt->oct, r = chord_pc[0];
	const int lo = place(r, (float)(base - 12), base - 18, base - 7);
	const int hi = place(r, (float)base, base - 3, base + 8);
	const int mid = place((r + 7) % 12, (float)(base - 5), base - 11, base + 1);
	const float up = k >= 'A' && k <= 'Z' ? 1.0f : k == '?' ? 0.38f : 0.66f + 0.08f * rnd();
	const float vel = pt->vel * up * (0.9f + 0.1f * wm_acc(pos));
	const float sw = wm_swing(pos);
	if (k == 'D' || k == 'B' || k == 'b')
		wm_later(ch, lo, vel, 0.3f, 0, sw);
	if (k == 'D' || k == 'N' || k == 'n' || k == '?')
		wm_later(ch, hi, vel * (k == 'D' ? 0.85f : 1.0f), 0.2f, 0, sw);
	if (k == 'T' || k == 't')
		wm_later(ch, mid, vel, 0.2f, 0, sw);
}

/* ---- the lead: its template's X strong onsets, x weak, - held, . rests. A motif made for the
 * template (stepwise mostly, a leap now and then, the strong onsets and the last on the chord's
 * tones), played two to four times with changes (a note turned, the motif moved a step, its second
 * half answered afresh), then a rest of a template or two: call and response ---- */
static void wm_motif(int ch, const char *t, int L, int ri)
{
	int d = rnd() < 0.5f ? 0 : rnd() < 0.5f ? 2 : 4, last = -1;
	for (int i = 0; i < L; i++) {
		if (t[i] != 'X' && t[i] != 'x')
			continue;
		const float r = rnd();
		int s = r < 0.34f ? -1 : r < 0.68f ? 1 : r < 0.8f ? 0 : r < 0.92f ? (rnd() < 0.5f ? -2 : 2) : (rnd() < 0.5f ? -3 : 4);
		d += s;
		if (d > 7)
			d = 14 - d;
		if (d < -4)
			d = -8 - d;
		if (t[i] == 'X')
			d = wm_snap(ri, d);
		wm_mot[ch][i] = (int8_t)d;
		last = i;
	}
	if (last >= 0)
		wm_mot[ch][last] = (int8_t)wm_snap(ri, wm_mot[ch][last]);
}
static void wm_vary(int ch, const char *t, int L, int ri)
{
	const float r = rnd();
	if (r < 0.3f) {                                    /* a note turned */
		for (int tries = 0; tries < 8; tries++) {
			const int i = 1 + rndi(L - 1);
			if (t[i] == 'X' || t[i] == 'x') {
				wm_mot[ch][i] = (int8_t)(wm_mot[ch][i] + (rnd() < 0.5f ? 1 : -1));
				break;
			}
		}
	} else if (r < 0.48f) {                            /* the motif a step up or down */
		const int s = rnd() < 0.5f ? 1 : -1;
		for (int i = 0; i < L; i++)
			if (t[i] == 'X' || t[i] == 'x')
				wm_mot[ch][i] = (int8_t)(t[i] == 'X' ? wm_snap(ri, wm_mot[ch][i] + s) : wm_mot[ch][i] + s);
	} else if (r < 0.62f) {                            /* its second half answered afresh */
		int d = wm_mot[ch][0];
		for (int i = L / 2; i < L; i++)
			if (t[i] == 'X' || t[i] == 'x') {
				d += rnd() < 0.5f ? -1 : 1;
				d = d > 9 ? 8 : d < -3 ? -2 : d;
				wm_mot[ch][i] = (int8_t)(t[i] == 'X' ? wm_snap(ri, d) : d);
			}
	}
}
static void wm_lead(chan *c, int ch, const wm_part *pt, uint32_t p)
{
	const wm_def *d = wm_d;
	const int L = wm_pl[ch], i = (int)((p - wm_p0) % (uint32_t)L), pos = (int)(p % wm_len);
	const int ri = wm_idx(chord_pc[0]);
	const float act = eff_activity(ch);
	if (i == 0) {
		if (wm_rest[ch]) {
			wm_rest[ch]--;
			wm_on[ch] = 0;
		} else {
			if (wm_rep[ch] == 0) {
				wm_motif(ch, pt->pat, L, ri);
				wm_rmax[ch] = (uint8_t)(2 + rndi(3));
			} else
				wm_vary(ch, pt->pat, L, ri);
			wm_on[ch] = 1;
			if (++wm_rep[ch] >= wm_rmax[ch]) {         /* a rest: a template or two (a long one: one, or none) */
				wm_rep[ch] = 0;
				if ((float)L * wm_step_s() > 4.0f)
					wm_rest[ch] = (uint8_t)(rnd() < 0.35f ? 0 : 1);
				else
					wm_rest[ch] = (uint8_t)(rnd() < 0.3f + 0.4f * act ? 1 : 2);
			}
		}
	}
	if (!wm_on[ch])
		return;
	const char k = pt->pat[i];
	if (k != 'X' && k != 'x')
		return;
	if (k == 'x' && rnd() > 0.5f + 0.5f * act)
		return;                                        /* the weak onsets, as busy as the channel */
	const int base = reg_base(c, ch) + pt->oct;
	int dg = wm_mot[ch][i], lo, hi;
	if (c->voice == GV_TRUMPET || c->voice == GV_SAX || c->voice == GV_CELLO || c->voice == GV_CHOIR)
		ph_range(c->voice, reg_base(c, ch), &lo, &hi);
	else {
		lo = base - 9;
		hi = base + 14;
	}
	/* past the instrument's edge the line turns back (mirrored there, not folded an octave) */
	if (wm_note_of(ri, dg, base) > hi) {
		int e = dg;
		while (e > -12 && wm_note_of(ri, e, base) > hi)
			e--;
		dg = 2 * e - dg;
	} else if (wm_note_of(ri, dg, base) < lo) {
		int e = dg;
		while (e < 12 && wm_note_of(ri, e, base) < lo)
			e++;
		dg = 2 * e - dg;
	}
	wm_mot[ch][i] = (int8_t)dg;
	int note = wm_fit(wm_note_of(ri, dg, base));
	const float ss = wm_step_s(), sw = wm_swing(pos) * 0.5f;
	const int held = wm_held(pt->pat, L, i);
	const float gate = (float)held * ss * (0.55f + 0.7f * P.ch[ch][CP_LENGTH]);
	float vel = pt->vel * (k == 'X' ? 0.88f : 0.68f + 0.1f * rnd()) * (0.92f + 0.08f * wm_acc(pos));
	if (wm_rep[ch] == 1 && i == 0)
		vel *= 1.06f;
	const int line = c->voice == GV_TRUMPET || c->voice == GV_SAX || c->voice == GV_CELLO;
	int how = 0;
	if (line && p - wm_lastp[ch] <= 2u && (note - wm_lastn[ch] <= 2 && wm_lastn[ch] - note <= 2) && rnd() < 0.5f)
		how = 2;                                       /* slurred from the last, stepwise and close */
	if ((d->f & WMF_ORN) && rnd() < (k == 'X' ? 0.3f : 0.1f) * (0.4f + 0.6f * act)) {
		const int up = wm_fit(wm_note_of(ri, dg + 1, base));
		if (k == 'X' || held >= 2) {                   /* a grace from above, crushed into the note */
			wm_later(ch, up, vel * 0.7f, 0.05f, 0, sw);
			wm_later(ch, note, vel, gate, line ? 2 : 0, sw + 0.055f);
		} else {                                       /* a mordent: the note, the one above, the note */
			wm_later(ch, note, vel, ss * 0.3f, how, sw);
			wm_later(ch, up, vel * 0.8f, ss * 0.3f, line ? 2 : 0, sw + ss * 0.33f);
			wm_later(ch, note, vel * 0.9f, gate * 0.6f, line ? 2 : 0, sw + ss * 0.66f);
		}
	} else
		wm_later(ch, note, vel, gate, how, sw);
	wm_lastd[ch] = (int8_t)dg;
	wm_lastn[ch] = note;
	wm_lastp[ch] = p;
}

static int wm2_step(chan *c, int ch);
static void wm2_kit(chan *c, int ch, uint32_t step);
/* the sequencer's share, each channel but the drums': 1 done (the voice's own way skipped) */
static int wm_step(chan *c, int ch)
{
	if (c->voice == GV_KIT)
		return 0;                                      /* (the Kit: kit_step, which hands its pattern to wm_kit) */
	if (wm_sf)
		return wm2_step(c, ch);                        /* (World II) */
	const wm_part *pt = wm_pt[ch];
	const uint32_t p = step_n;
	if (ch == 0 && p % wm_len == 0u && p)
		wm_cycles = (uint8_t)(wm_cycles + 1u);
	switch (pt->kind) {
	case WK_RIFF: wm_riff(c, ch, pt, p); return 1;
	case WK_LEAD: wm_lead(c, ch, pt, p); return 1;
	case WK_STAB: wm_stab(c, ch, pt, p); return 1;
	case WK_DRUM: wm_drum(c, ch, pt, p); return 1;
	case WK_OWN: return 0;
	default: return 1;
	}
}

/* ---- the drums: each lane's pattern, swung off the groups' beats; a fill in the last group of
 * every eighth cycle (the toms down through it) ---- */
static void wm_kit(chan *c, int ch, uint32_t step)
{
	if (wm_sf) {
		wm2_kit(c, ch, step);                          /* (World II) */
		return;
	}
	const wm_def *d = wm_d;
	const int pos = (int)(step % wm_len);
	const float act = eff_activity(ch), sw = wm_swing(pos);
	if (c == &CH[0] && step % wm_len == 0u && step)
		wm_cycles = (uint8_t)(wm_cycles + 1u);         /* (the cycles counted on channel 0: here, or wm_step) */
	/* the fill: the last group of every eighth cycle */
	if ((d->f & WMF_FILL) && (step / wm_len) % 8u == 7u) {
		int g0 = wm_len - 1;
		while (g0 > 0 && !((wm_gmask >> g0) & 1u))
			g0--;
		if (pos >= g0) {
			const int k = pos - g0;
			kit_later(c, ch, 10 + (3 - (k % 4)), 0.8f + 0.15f * (float)(k == 0), sw);
			if (k == 0)
				kit_later(c, ch, 0, 0.85f, 0.0f);
			if (pos == wm_len - 1)
				kit_later(c, ch, 1, 0.95f, sw + 0.5f * wm_step_s());
			return;
		}
	}
	if (pos == 0 && (d->f & WMF_FILL) && (step / wm_len) % 8u == 0u && step)
		kit_later(c, ch, 6, 0.9f, 0.0f);               /* the fill's landing: the open hat */
	static const uint8_t LANE[6] = {0, 1, 2, 3, 4, 10};
	for (int r = 0; r < 6; r++) {
		if (!wm_kl[r])
			continue;
		const char k = wm_kp[r][(step - wm_p0) % wm_kl[r]];
		int lane = LANE[r];
		float vel;
		switch (k) {
		case 'X': vel = 0.97f; break;
		case 'x': vel = 0.7f + 0.1f * rnd(); break;
		case 'v': vel = 0.45f + 0.05f * rnd(); break;
		case '?': if (rnd() < 0.5f) continue; vel = 0.55f; break;
		case 'g': lane = 7; vel = 0.42f + 0.1f * rnd(); break;
		case 's': lane = 9; vel = 0.8f; break;
		case 'o': lane = 6; vel = 0.72f + 0.08f * rnd(); break;
		case 'O': lane = 6; vel = 0.95f; break;
		case 'a': case 'b': case 'c': case 'd': lane = 10 + (k - 'a'); vel = 0.68f + 0.1f * rnd(); break;
		case 'A': case 'B': case 'C': case 'D': lane = 10 + (k - 'A'); vel = 0.95f; break;
		case '.':
			if (r == 1 && act > 0.5f && rnd() < 0.04f * act) {   /* a ghost now and then */
				lane = 7;
				vel = 0.32f + 0.08f * rnd();
				break;
			}
			continue;
		default: continue;
		}
		if (k == 'x' && rnd() < 0.06f * (1.0f - act))
			continue;                                  /* (a hit let go) */
		if (vel < 0.9f)                                /* (the group's start leaned on) */
			vel *= (wm_gmask >> pos) & 1u ? 1.06f : 0.96f;
		kit_later(c, ch, lane, clampf(vel, 0.05f, 0.98f), sw);
	}
}

/* ---- each control tick: the waiting notes; the accelerando (two and a half minutes creeping up
 * to a third faster, a quarter minute there, back over six seconds) ---- */
static void wm2_tick(float dt, float sdt);
static void wm_tick(float dt)
{
	const float sdt = dt * speed;
	const int qn = wm_sf ? 48 : 24;
	for (int i = 0; i < qn; i++)
		if (wm_q[i].t > 0.0f) {
			wm_q[i].t -= sdt;
			if (wm_q[i].t <= 0.0f) {
				wm_q[i].t = 0.0f;
				if (playing)
					wm_note(&CH[wm_q[i].ch], wm_q[i].ch, wm_q[i].note, wm_q[i].vel, wm_q[i].gate, wm_q[i].how);
			}
		}
	if (wm_sf) {
		wm2_tick(dt, sdt);                             /* (World II: its tempo, its space, its colour) */
		return;
	}
	const wm_def *d = wm_d;
	if (d->f & WMF_ACCEL) {
		wm_acc_t += sdt;
		const float up = 150.0f, top = 15.0f, down = 6.0f;
		float x;
		if (wm_acc_t < up) {
			const float u = wm_acc_t / up;
			x = u * u * (3.0f - 2.0f * u);
		} else if (wm_acc_t < up + top)
			x = 1.0f;
		else if (wm_acc_t < up + top + down)
			x = 1.0f - (wm_acc_t - up - top) / down;
		else {
			x = 0.0f;
			wm_acc_t = 0.0f;
		}
		cp2_tk = d->tk * (1.0f + 0.34f * x);
	} else
		cp2_tk = d->tk;
}

static void wm2_setup(void);
/* a piece set (or started afresh): its cycle measured, the players' memories cleared */
static void wm_setup(void)
{
	const wm_def *d = wm_d;
	wm_len = d->len;
	wm_bar = (uint16_t)(d->len * d->cyc);
	wm_gmask = 0;
	int at = 0;
	for (const char *g = d->grp; *g && at < 32; g++) {
		const int n = *g - '0';
		wm_gmask |= 1u << at;
		for (int k = 0; k < n && at < 32; k++)
			wm_gin[at++] = (uint8_t)k;
	}
	wm_p0 = 0;
	for (int r = 0; r < 6; r++) {
		wm_kp[r] = d->kit[r];
		wm_kl[r] = (uint8_t)wm_slen(d->kit[r]);
	}
	for (int c = 0; c < 4; c++) {
		wm_pt[c] = &d->part[c];
		wm_pl[c] = (uint8_t)wm_slen(d->part[c].pat);
		if (!wm_pl[c] && d->part[c].kind != WK_OWN && d->part[c].kind != WK_NONE)
			wm_pl[c] = 1;
		wm_det[c] = (float)d->det[c] * 0.01f;
		wm_rep[c] = wm_rest[c] = wm_on[c] = 0;
		wm_rmax[c] = 2;
		wm_lastp[c] = 0;
		wm_lastn[c] = 0;
		wm_lastd[c] = 0;
	}
	memset(wm_mot, 0, sizeof wm_mot);
	memset(wm_q, 0, sizeof wm_q);
	wm_cycles = 0;
	wm_acc_t = 0.0f;
	cp2_tk = cp2_tkt = d->tk;
	if (wm_sf)
		wm2_setup();
}
static void wm_fresh(void)
{
	if (wm_x)
		wm_setup();
}

/* ================================================================ World II
 * The twelve as songs (gl_world_style 1). Each section plays one of three versions of the drums'
 * patterns and of each part (A the verse's, B the chorus', C the bridge's, unless the section says);
 * a section's tone, level, wetness and tempo come from its kind; the glue between the big sections
 * is drawn afresh each play from the piece's own list, never the same twice running. */
enum { WS_INTRO, WS_VERSE, WS_CHORUS, WS_BRIDGE, WS_SOLO, WS_BREAK, WS_OUTRO, WS_END,
       WS_DRUMS, WS_BASS, WS_STOP, WS_KIME, WS_WASH, WS_TRADE, WS_RIT, WS_DUB, WS_FILT, WS_ACCEL, WS_GLUE, WS_NK };
#define SF_STAG 1u      /* the players come in one by one (the piece's stag) */
#define SF_FILL 2u      /* a fill into the next, where the kind has none */
#define SF_BIG 4u       /* its fill two groups long */
#define SF_STOP 8u      /* its last cycle stops after the downbeat (a kime: silent until the kime but a first hit) */
#define SF_LIFT 16u     /* the last chorus: a notch up */
#define SF_HEAD 32u     /* the head played here too (an intro) */
#define SF_NOHEAD 64u   /* no head here */
#define SF_NOFILL 128u  /* no fill out of it */
#define SEC(k, b, on, fl) {k, b, on, fl, 0, 0}
#define SECV(k, b, on, fl, var, tk) {k, b, on, fl, var, tk}
#define VR(kv, p0, p1, p2, p3, pr) (uint16_t)((kv) | (p0) << 2 | (p1) << 4 | (p2) << 6 | (p3) << 8 | (pr) << 10)
#define FORM(x) .form = x, .nform = (uint8_t)(sizeof x / sizeof x[0])
enum { FT_TOMS, FT_SNARE, FT_TAPAN, FT_HAND, FT_KEND };

/* 1 Lagos: the guitar down an octave and darker, its scratches short and soft, only the beat's
 * note leaned on; the bass's ostinato with its pushes; the sax's head in the choruses */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"   /* (the tables leave World II's fields, or the rest of a part, zero) */
static const wm_sec F_LAGOS[] = {
	SEC(WS_INTRO, 8, 0, SF_STAG | SF_HEAD | SF_FILL), SEC(WS_VERSE, 8, 0, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_GLUE, 2, 0, 0),
	SEC(WS_VERSE, 8, 0, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_BRIDGE, 8, 0, 0), SEC(WS_GLUE, 2, 0, 0),
	SEC(WS_SOLO, 8, 0, 0), SEC(WS_BREAK, 4, 0x3, 0), SEC(WS_CHORUS, 8, 0, SF_LIFT | SF_BIG), SEC(WS_OUTRO, 8, 0, 0), SEC(WS_END, 2, 0, 0)};
/* 2 Addis: the bass shuffling (long, short) through the tizita, an octave leap in the chorus; the
 * vibes improvising in the verses, stabbing in the choruses; the trumpet's written head */
static const wm_sec F_ADDIS[] = {
	SEC(WS_INTRO, 6, 0x7, SF_STAG), SEC(WS_VERSE, 8, 0x7, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_GLUE, 2, 0, 0),
	SEC(WS_VERSE, 8, 0x7, 0), SEC(WS_CHORUS, 8, 0, 0), SECV(WS_BRIDGE, 8, 0x7, 0, VR(0, 0, 0, 1, 0, 0), 0),
	SECV(WS_SOLO, 8, 0, 0, VR(0, 0, 0, 2, 0, 0), 0), SEC(WS_GLUE, 2, 0, 0), SEC(WS_CHORUS, 8, 0, SF_LIFT), SEC(WS_OUTRO, 4, 0, 0), SEC(WS_END, 2, 0, 0)};
/* 3 Mbira: the kalimbas dark, the left thumb's low notes leaned on, the right thumb's soft; the
 * kutsinhira softer still; a verse with the kushaura alone under the voice; the bridge's notes
 * let ring */
static const wm_sec F_MBIRA[] = {
	SEC(WS_INTRO, 8, 0x7, SF_STAG), SEC(WS_VERSE, 16, 0, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_GLUE, 4, 0, 0),
	SEC(WS_VERSE, 16, 0xB, 0), SEC(WS_BRIDGE, 12, 0x7, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_GLUE, 4, 0, 0),
	SEC(WS_VERSE, 12, 0x7, 0), SEC(WS_CHORUS, 8, 0, SF_LIFT), SEC(WS_OUTRO, 8, 0x3, 0), SEC(WS_END, 2, 0, 0)};
/* 4 Gnawa: the guembri's riff with its pulls and slaps (three versions), a sax for the voice, the
 * night speeding up section by section */
static const wm_sec F_GNAWA[] = {
	SECV(WS_INTRO, 8, 0xB, SF_STAG, 0, 92), SECV(WS_VERSE, 12, 0, 0, 0, 98), SECV(WS_CHORUS, 8, 0, 0, 0, 104), SECV(WS_GLUE, 2, 0, 0, 0, 106),
	SECV(WS_VERSE, 8, 0, 0, 0, 108), SECV(WS_CHORUS, 8, 0, 0, 0, 112), SECV(WS_BRIDGE, 8, 0, 0, 0, 116), SECV(WS_SOLO, 8, 0, 0, 0, 120),
	SECV(WS_GLUE, 2, 0, 0, 0, 124), SECV(WS_TRADE, 8, 0, SF_BIG, 0, 128), SECV(WS_CHORUS, 8, 0, SF_LIFT, 0, 132), SECV(WS_OUTRO, 6, 0, 0, 0, 134),
	SECV(WS_END, 2, 0, 0, 0, 134)};
/* 5 Sebene: a rumba first (slower, the clave, the guitars' gentle lines), then the band speeds up
 * into the sebene (four on the floor, the second guitar's arpeggios, the lead's solo) */
static const wm_sec F_SEBENE[] = {
	SECV(WS_INTRO, 4, 0, SF_STAG, 0, 82), SECV(WS_VERSE, 8, 0, 0, 0, 82), SECV(WS_CHORUS, 8, 0, 0, 0, 82),
	SECV(WS_VERSE, 8, 0, 0, 0, 82), SECV(WS_CHORUS, 8, 0, SF_FILL, 0, 82), SECV(WS_ACCEL, 4, 0, SF_BIG, VR(2, 0, 0, 0, 0, 0), 100),
	SECV(WS_BRIDGE, 16, 0, 0, VR(3, 0, 3, 2, 3, 3), 100), SECV(WS_GLUE, 2, 0, 0, 0, 0), SECV(WS_SOLO, 8, 0, 0, VR(3, 0, 3, 3, 3, 3), 100),
	SECV(WS_BREAK, 4, 0xB, 0, VR(3, 0, 3, 0, 3, 3), 100), SECV(WS_BRIDGE, 8, 0, SF_LIFT, VR(3, 0, 3, 3, 3, 3), 100),
	SECV(WS_OUTRO, 4, 0, 0, VR(3, 0, 3, 2, 3, 3), 100), SECV(WS_END, 2, 0, 0, 0, 0)};
/* 6 Bell & Kora: the kora's thumb notes leaned on, the fingers' short and soft; its runs in the
 * bridge; the balafon's head and its solo */
static const wm_sec F_KORA[] = {
	SEC(WS_INTRO, 8, 0xB, SF_STAG), SEC(WS_VERSE, 12, 0, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_GLUE, 2, 0, 0),
	SEC(WS_VERSE, 8, 0, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_BRIDGE, 8, 0xB, 0), SEC(WS_GLUE, 2, 0, 0),
	SEC(WS_SOLO, 12, 0, 0), SEC(WS_BREAK, 4, 0x9, 0), SEC(WS_CHORUS, 8, 0, SF_LIFT), SEC(WS_OUTRO, 6, 0, 0), SEC(WS_END, 2, 0, 0)};
/* 7 Lesnoto: as it was (its sounds, its patterns, its dynamics), made a song: the trumpet's line
 * improvised in the verses, a head made for it in the choruses, a bridge on other chords, a solo */
static const wm_sec F_LESNOTO[] = {
	SEC(WS_INTRO, 4, 0xB, SF_STAG), SEC(WS_VERSE, 8, 0, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_GLUE, 2, 0, 0),
	SEC(WS_VERSE, 8, 0, 0), SECV(WS_BRIDGE, 8, 0, 0, VR(1, 0, 1, 1, 1, 3), 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_GLUE, 2, 0, 0),
	SECV(WS_SOLO, 8, 0, 0, VR(1, 0, 0, 0, 0, 0), 0), SEC(WS_CHORUS, 8, 0, SF_LIFT), SEC(WS_OUTRO, 4, 0, 0), SEC(WS_END, 1, 0, 0)};
/* 8 Kopanitsa: slower; three drum patterns and small fills; the bass's notes fewer, short and let
 * ring by turns; the drums trading with the sax */
static const wm_sec F_KOPAN[] = {
	SEC(WS_INTRO, 4, 0x7, SF_STAG), SEC(WS_VERSE, 8, 0, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_GLUE, 2, 0, 0),
	SEC(WS_VERSE, 8, 0, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_BRIDGE, 8, 0, 0), SEC(WS_GLUE, 2, 0, 0),
	SEC(WS_SOLO, 8, 0, 0), SEC(WS_TRADE, 4, 0, 0), SEC(WS_CHORUS, 8, 0, SF_LIFT | SF_BIG), SEC(WS_OUTRO, 4, 0, 0), SEC(WS_END, 1, 0, 0)};
/* 9 Karsilama: the organ's drone gone; a saz (the koto's buzz) and a fuzz guitar with the bass in a
 * unison riff for the choruses; the saz's tremolo in the bridge; the guitar's solo */
static const wm_sec F_KARSI[] = {
	SECV(WS_INTRO, 8, 0, SF_STAG, VR(0, 0, 2, 2, 2, 0), 0), SEC(WS_VERSE, 16, 0, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_GLUE, 2, 0, 0),
	SEC(WS_VERSE, 16, 0, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_BRIDGE, 8, 0, 0), SEC(WS_GLUE, 2, 0, 0),
	SEC(WS_SOLO, 16, 0, 0), SEC(WS_BREAK, 4, 0x3, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_CHORUS, 8, 0, SF_LIFT), SEC(WS_OUTRO, 4, 0, 0),
	SEC(WS_END, 2, 0, 0)};
/* 10 Jhaptal: an alap (the drone and the sarangi's cello alone), a jor (the santoor's pulse), the
 * gat with the tabla (te-re, ka, ge among its strokes), a solo, the tabla answering it, the jhala
 * speeding up, a tihai to end */
static const wm_sec F_JHAP[] = {
	SECV(WS_INTRO, 6, 0xA, 0, 0, 80), SECV(WS_VERSE, 8, 0xE, 0, 0, 90), SECV(WS_CHORUS, 4, 0, SF_FILL, 0, 100), SECV(WS_GLUE, 2, 0, 0, 0, 100),
	SECV(WS_SOLO, 8, 0, 0, VR(0, 2, 0, 2, 0, 0), 105), SECV(WS_TRADE, 4, 0, 0, 0, 110), SECV(WS_CHORUS, 4, 0, 0, 0, 112),
	SECV(WS_ACCEL, 6, 0, 0, VR(0, 3, 0, 3, 3, 0), 125), SECV(WS_KIME, 2, 0, 0, 0, 125), SECV(WS_END, 1, 0, 0, 0, 0)};
/* 11 Kotekan: the kebyar's opening (a hit, then the kime), the slow pengawak, the interlock, its
 * fast telu; the metallophones darker, their notes leaned on by turns */
static const wm_sec F_KOTEKAN[] = {
	SECV(WS_KIME, 1, 0, SF_STOP, VR(2, 0, 1, 2, 2, 0), 108), SECV(WS_VERSE, 8, 0, 0, 0, 78), SECV(WS_CHORUS, 4, 0, 0, VR(1, 0, 3, 1, 1, 0), 78),
	SECV(WS_GLUE, 1, 0, 0, 0, 0), SECV(WS_VERSE, 4, 0, 0, 0, 78), SECV(WS_BRIDGE, 8, 0, SF_FILL, VR(2, 0, 1, 2, 2, 0), 110),
	SECV(WS_SOLO, 8, 0, 0, VR(3, 0, 3, 3, 3, 0), 114), SECV(WS_GLUE, 1, 0, 0, 0, 0), SECV(WS_CHORUS, 6, 0, SF_LIFT, VR(2, 0, 1, 2, 2, 0), 110),
	SECV(WS_OUTRO, 3, 0, 0, VR(1, 0, 1, 1, 1, 0), 88), SECV(WS_END, 1, 0, 0, 0, 0)};
/* 12 Chicha: the guitar's head opening it, the bass's notes short and let ring by turns, the
 * piano's chops accented, the congas' fills */
static const wm_sec F_CHICHA[] = {
	SEC(WS_INTRO, 4, 0, SF_STAG | SF_HEAD), SEC(WS_VERSE, 8, 0, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_GLUE, 2, 0, 0),
	SEC(WS_VERSE, 8, 0, 0), SEC(WS_CHORUS, 8, 0, 0), SEC(WS_BRIDGE, 8, 0, 0), SEC(WS_SOLO, 8, 0, 0), SEC(WS_BREAK, 4, 0x3, 0),
	SEC(WS_GLUE, 2, 0, 0), SEC(WS_CHORUS, 8, 0, SF_LIFT), SEC(WS_OUTRO, 6, 0, 0), SEC(WS_END, 2, 0, 0)};

/* the drums' digits: 1 to 9 a level (0.29 to 1), the lane's own sound */
static const wm_def WM2[WM_N] = {
	/* 1 Lagos Ostinato */
	{.len = 16, .cyc = 1, .grp = "4444", .prog = 57, .scale = 0, .f = WMF_MINI, .swing = 0.12f, .tk = 1.0f,
	 .kit = {"9......68.....5.", "....X..g..g.X.gg", "73o3535373o35353", "5..4..5...4.5...", ".6.4.6.4.6.4.6.4", ""},
	 .kitB = {"9..5...68..5..5.", "....9..g..g.9.gg", "7353o3537353o3o3", 0, "4746474647464746", 0},
	 .kitC = {"9.......7.......", "....8.......8..g", "3.3.o.3.3.3.o.3.", 0, 0, "......c.......cd"},
	 .part = {{0, WK_NONE}, {"1..1..c.1..3.4..1..1..c.1..5.4.3", WK_RIFF, 0, 0, 1.0f, "9..e..f.8..e.f..9..e..f.8..f.e.d"},
	          {"3.5m3.5m3.5m6m5m", WK_RIFF, 0, 0, 0.7f, "7.4b5.4b6.4b5b4b"},
	          {"X..x..X.x...X.......x.x.X..x..X.", WK_LEAD, 0, -5, 1.0f}},
	 .partB = {{0}, {"1..1.51.c..1.3.41..1.51.c..5.4.3", WK_RIFF, 0, 0, 1.0f, "9..d.c8.f..e.d.f9..d.c8.f..f.e.d"},
	           {"3m5m3m5m6m5m3m2m", WK_RIFF, 0, 0, 0.66f, "6b4b5b4b6b4b5b3b"}, {0}},
	 .partC = {{0}, {"1------.5---3...1------.c---b...", WK_RIFF, 0, 0, 0.95f, "8.......7...5...8.......6...5..."},
	           {"1...3...5...3...", WK_RIFF, 0, 0, 0.6f, "F...4...5...4..."},
	           {"X.xX.x.xX.x..xX.X.xX.x.xX-x-X...", WK_LEAD, 0, -5, 1.0f}},
	 .room = 0.8f, .echo = 0.7f, .prog2 = 57, .prog3 = 69, FORM(F_LAGOS), .glue = "DSKUBF", .stag = "0246",
	 .head = "X..x.xX.X...x...X..x.xX.x-X-X...", .kime = "X..X..X", .lead = 3, .trade = 2, .ft = FT_TOMS, .bright = 0.5f},
	/* 2 Addis Chik-Chika */
	{.len = 12, .cyc = 1, .grp = "3333", .prog = 58, .scale = 7, .f = WMF_ORN, .swing = 0.0f, .tk = 1.0f,
	 .kit = {"9.....6.7...", "...8..g..8..", "7.36.37.36.4", "", "", ""},
	 .kitB = {"9..5..6.7..5", "...9..g..9.g", "o.36.3o.36.4", 0, "5.35.35.35.3", 0},
	 .kitC = {"9.....5.....", "......8.....", "5.35.35.35.3", 0, 0, "..........cd"},
	 .part = {{0, WK_NONE}, {"1.14.54.32.11.34.65.43.2", WK_RIFF, 0, 0, 1.0f, "8.d7.d8.d6.c8.d7.e8.d6.c"},
	          {"X..x.xX.....X.x..xX.....", WK_LEAD, 0, 0, 0.85f},
	          {"4..5.43..2.1-----.......4..5.4.6..5.4-----......", WK_RIFF, 1, -7, 0.9f, "8..6.57..5.7............8..6.5.9..6.7..........."}},
	 .partB = {{0}, {"1.16.54.32.16.34.65.43.2", WK_RIFF, 0, 0, 1.0f, "8.d7.d8.d6.c8.d7.e8.d6.c"},
	           {"X....x..x...", WK_STAB, 0, 0, 0.7f}, {0}},
	 .partC = {{0}, {"1.33.54.32.1", WK_RIFF, 0, 0, 0.95f, "8.c6.d7.c6.c"},
	           {"x..X.....x..", WK_STAB, 0, 0, 0.65f},
	           {"X..x.xX.x..xX.x.xX.xX.x.", WK_LEAD, 0, 0, 0.95f}},
	 .room = 0.9f, .echo = 0.8f, .prog2 = 58, .prog3 = 70, FORM(F_ADDIS), .glue = "TSBDWK", .stag = "204-",
	 .kime = "X..X..X", .lead = 3, .trade = 2, .ft = FT_TOMS, .bright = 0.5f},
	/* 3 Mbira Cycle */
	{.len = 12, .cyc = 1, .grp = "3333", .prog = 59, .scale = 0, .f = 0, .swing = 0.0f, .tk = 1.0f,
	 .kit = {"5.....4.....", "", "", "", "7.36.37.36.3", ""},
	 .kitB = {"6.....5.....", 0, 0, 0, "8.48.48.48.4", 0},
	 .kitC = {"", 0, 0, 0, "6..6..6..6..", 0},
	 .part = {{0, WK_NONE},
	          {"g.3.e.5.c.7.g.3.e.5.b.8.g.3.d.6.b.8.f.4.d.6.b.8.", WK_RIFF, 1, 0, 1.0f, "G.3.6.4.6.5.7.3.6.4.6.6.G.3.5.4.6.5.6.3.5.4.7.5."},
	          {".1.5.3.7.5.9.1.5.3.7.6.3.1.5.4.8.6.3.2.6.4.8.6.3", WK_RIFF, 1, 0, 0.72f, ".3.4.3.4.3.5.3.4.3.4.4.3.3.4.3.5.3.3.3.4.3.5.3.3"},
	          {"X--x--X-----......X--x-X-----......X--------....", WK_LEAD, 0, 5, 0.9f}},
	 .partB = {{0}, {"g.3.e.5.c.7.g.3.e.5.b.8.g.3.d.6.b.8.f.4.d.6.b.8.", WK_RIFF, 1, 0, 1.0f, "H.4.7.4.6.5.8.4.7.4.6.6.H.4.6.4.7.5.7.4.6.4.8.5."},
	           {".1.5.3.7.5.9.1.5.3.7.6.3.1.5.4.8.6.3.2.6.4.8.6.3", WK_RIFF, 1, 0, 0.76f, ".4.5.4.5.4.6.4.5.4.5.5.4.4.5.4.6.4.4.4.5.4.6.4.4"}, {0}},
	 .partC = {{0}, {"g...e...c...g...e...b...g...d...b...f...d...b...", WK_RIFF, 1, 0, 0.95f, "G...5...5...G...5...5...G...5...5...G...5...5..."},
	           {"...3.....5.....7.....8.....6.....5.....4.....3..", WK_RIFF, 1, 0, 0.7f, "...E.....E.....E.....F.....E.....E.....E.....E.."},
	           {0}},
	 .room = 1.0f, .echo = 0.7f, .prog3 = 71, FORM(F_MBIRA), .glue = "WBS", .stag = "402-",
	 .head = "X--x--X--x--X-----......X--x--X--x--X-----......", .lead = 3, .trade = 9, .ft = FT_HAND, .bright = 0.55f},
	/* 4 Gnawa Lila */
	{.len = 12, .cyc = 1, .grp = "3333", .prog = 60, .scale = 0, .f = WMF_ACCEL | WMF_ORN, .swing = 0.0f, .tk = 1.0f,
	 .kit = {"9.....6.....", "...6.....5.6", "8.48.47.48.4", "", "", ""},
	 .kitB = {"9..5..7..5..", "...7..g..6.7", "8.58.58.58.5", 0, 0, 0},
	 .kitC = {"9.....7.....", "", "7.47.47.47.4", 0, 0, 0},
	 .part = {{0, WK_NONE}, {"1.11.21.cb.c1.11.21.53.2", WK_RIFF, 1, 0, 1.0f, "8.b5.6c.6b.c8.b5.6c.75.6"},
	          {"X--x-X--..X--x-X-x-X--..", WK_LEAD, 0, 0, 0.9f}, {"B..n.rB..n.n", WK_DRUM, 0, 0, 0.85f}},
	 .partB = {{0}, {"1..6.51..3.21..6.54..3.2", WK_RIFF, 1, 0, 1.0f, "8..7.58..6.58..7.67..6.5"},
	           {0}, {"B.nn.rB.nB.n", WK_DRUM, 0, 0, 0.9f}},
	 .partC = {{0}, {".1.1c.1.b.c..1.1c.5.3.2.", WK_RIFF, 1, 0, 1.0f, ".7.5c.7.5.6..7.5c.7.5.6."},
	           {"X.xX.xX-xX.xX.xX.xX-x-X.", WK_LEAD, 0, 0, 0.95f}, {"B.rn.rB.rnBr", WK_DRUM, 0, 0, 0.9f}},
	 .room = 1.0f, .echo = 0.6f, .prog2 = 60, .prog3 = 72, FORM(F_GNAWA), .glue = "DBSK", .stag = "40-6",
	 .head = "X-x-X--.X-x-X--.X-xX----", .kime = "X..X..X", .lead = 2, .trade = 1, .ft = FT_HAND, .bright = 0.5f},
	/* 5 Sebene */
	{.len = 16, .cyc = 1, .grp = "4444", .prog = 73, .scale = 0, .f = WMF_MINI, .swing = 0.0f, .tk = 1.0f,
	 .kit = {"9.......6.......", "..4..4.6..4..4.6", "5.3.5.3.5.3.5.3.", "6..5..6...5.6...", "", ""},
	 .kitB = {"9.......7...5...", "..5..5.7..5..5.7", "6.4.6.4.6.4.6.4.", 0, 0, 0},
	 .kitC = {"9...8...9...8...", "..5..5.8..5..5.8", "8443844384438443", "", 0, 0},
	 .part = {{0, WK_NONE}, {"1..1...51..1...5", WK_RIFF, 0, 0, 1.0f, "8..5...67..5...6"},
	          {"X..x.x.X..x.....X..x.x.X.x-X....", WK_LEAD, 0, 0, 0.85f},
	          {"1.3.5.3.1.3.5.3.", WK_RIFF, 0, 0, 0.6f, "6.c.5.c.6.c.5.c."}},
	 .partB = {{0}, {"1..1.5.31..1.5.3", WK_RIFF, 0, 0, 1.0f, "8..5.6.48..5.6.4"},
	           {"5.3.1.3.5...3.2.1.2.3.5.6.5.3...", WK_RIFF, 0, 0, 0.8f, "7.4.5.4.8...5.4.6.4.5.4.8.6.5..."},
	           {"1.3.5.3.6.5.3.5.", WK_RIFF, 0, 0, 0.6f, "6.c.5.c.6.c.5.c."}},
	 .partC = {{0}, {"1.1..5.38.5.3.1.", WK_RIFF, 0, 0, 1.0f, "9.c..6.48.5.4.6."},
	           {"X.xXx.X.xX.xX.x.", WK_LEAD, 0, 0, 0.85f},
	           {"1353135313531353", WK_RIFF, 0, 0, 0.55f, "6b4b5b4b6b4b5c4b"}},
	 .room = 0.7f, .echo = 0.6f, .prog2 = 73, .prog3 = 61, FORM(F_SEBENE), .glue = "SDBK", .stag = "2103",
	 .kime = "X.X.X", .lead = 2, .trade = 3, .ft = FT_SNARE, .bright = 0.5f},
	/* 6 Bell & Kora */
	{.len = 12, .cyc = 1, .grp = "3333", .prog = 62, .scale = 0, .f = 0, .swing = 0.0f, .tk = 1.0f,
	 .kit = {"8.....5..5..", "", "", "8.5.66.5.6.5", "4.34.34.34.3", ".c..c..c..c."},
	 .kitB = {"9..5..6..5..", 0, 0, "9.5.76.5.7.5", "5.45.45.45.4", ".c..c.dc..c."},
	 .kitC = {"9.....6.....", 0, 0, "7.4.55.4.5.4", "", "........c.dc"},
	 .part = {{0, WK_NONE}, {"153.85153.75264.96264.85", WK_RIFF, 1, 0, 0.85f, "7c5.4c6c5.4c7c5.4c6c5.4c"},
	          {"X.xx.xX.x..xX.x.xx..X...", WK_LEAD, 0, -12, 0.85f}, {"B..n.bB..n..", WK_DRUM, 0, 0, 0.8f}},
	 .partB = {{0}, {"153.85153.75264.96264.85", WK_RIFF, 1, 0, 0.9f, "8c6.5c7d6.5c8c6.5c7d6.6c"},
	           {0}, {"B..n.bB.nn.r", WK_DRUM, 0, 0, 0.85f}},
	 .partC = {{0}, {"1234.543.1..2345.654.2..", WK_RIFF, 1, 0, 0.85f, "6345.645.7..5456.657.6.."},
	           {"X.xxXx.xX.xxX.xX.xxXx.x.", WK_LEAD, 0, -12, 0.9f}, {"B.rn.bBrnn.r", WK_DRUM, 0, 0, 0.85f}},
	 .room = 0.9f, .echo = 0.7f, .prog2 = 62, .prog3 = 74, FORM(F_KORA), .glue = "DTSKW", .stag = "20-4",
	 .head = "X.xX..X.x...X.xX..X-x---", .kime = "X..X..X", .lead = 2, .trade = 1, .ft = FT_TOMS, .bright = 0.5f},
	/* 7 Lesnoto Brass */
	{.len = 7, .cyc = 2, .grp = "322", .prog = 63, .scale = 1, .f = WMF_ORN | WMF_KEEP, .swing = 0.0f, .tk = 1.0f,
	 .kit = {"X..x.x.", ".gx.g.x", "", "", "", ""},
	 .kitB = {"X..X.x.", ".gx.gxx", 0, 0, 0, 0},
	 .kitC = {"X.xX.x.", "xgx.gxx", 0, 0, 0, 0},
	 .part = {{0, WK_NONE}, {"1..5.5.1..c.3.", WK_RIFF, 0, 0, 1.0f},
	          {"X--x-x-X----x-X--x-X-X-----.", WK_LEAD, 0, 0, 1.0f}, {".5..5.5.3..3.3", WK_RIFF, 0, 0, 0.75f}},
	 .partC = {{0}, {0}, {"X-xX-x-X-xX-x-X-xX-xX-x-X---", WK_LEAD, 0, 0, 1.0f}, {0}},
	 .room = 0.8f, .echo = 0.6f, .prog2 = 63, .prog3 = 75, FORM(F_LESNOTO), .glue = "DBSKR", .stag = "01-2",
	 .head = "X--x-x-X----x-X--x-X-X-----.", .kime = "X..X.X.", .lead = 2, .trade = 3, .ft = FT_TAPAN, .bright = 0.5f},
	/* 8 Kopanitsa */
	{.len = 11, .cyc = 2, .grp = "22322", .prog = 64, .scale = 13, .f = WMF_ORN | WMF_MINI, .swing = 0.0f, .tk = 1.0f,
	 .kit = {"9...7......8...6......", "..5....5.6...5....5.7.", "5353533535363535336353", "", "", ""},
	 .kitB = {"9...7..6...9.5.7..6.5.", "..6.g..6.7.g.6.g..6g8.", "o353533535363535335o53", 0, 0, 0},
	 .kitC = {"9......6...9......6.5.", "", "3.3.3..3.3.3.3.3..3.3.", 0, 0, "....b.c........b.c.d.a"},
	 .part = {{0, WK_NONE}, {"1...5......1...3..5...", WK_RIFF, 0, 0, 1.0f, "8...F......7...5..c..."},
	          {0, WK_OWN, 0, 0, 0.0f}, {"XxXx.xX.x..XxXxXx-X---", WK_LEAD, 0, -5, 0.95f}},
	 .partB = {{0}, {"1.5.1..5.3.1...5..3.2.", WK_RIFF, 0, 0, 1.0f, "8.c.7..e.5.8...F..5.d."}, {0}, {0}},
	 .partC = {{0}, {"1----------5----------", WK_RIFF, 0, 0, 0.95f, "F..........E.........."}, {0},
	           {"XxXxXxxXxXxXxXxXxxXxXx", WK_LEAD, 0, -5, 0.95f}},
	 .room = 0.7f, .echo = 0.5f, .prog2 = 64, .prog3 = 76, FORM(F_KOPAN), .glue = "DSKBF", .stag = "012-",
	 .head = "X.xXx.xX.x.X.x.Xx-.X--", .kime = "X.X.X", .lead = 3, .trade = 0, .ft = FT_TOMS, .bright = 0.5f},
	/* 9 Karsilama Fuzz */
	{.len = 9, .cyc = 1, .grp = "2223", .prog = 65, .scale = 3, .f = WMF_ORN, .swing = 0.0f, .tk = 1.0f,
	 .kit = {"9...7....", "..6...65.", ".4.4.4..5", "", "", ""},
	 .kitB = {"9.5.8....", "..7...76.", "5454545.6", 0, 0, 0},
	 .kitC = {"9........", "......7..", ".4...4..4", 0, 0, "....c..dc"},
	 .part = {{0, WK_NONE}, {"1.1.c.21.", WK_RIFF, 0, 0, 1.0f, "8.c.6.75."},
	          {"1.5.1.4.3", WK_RIFF, 0, 0, 0.85f, "7.4.6.4.5"}, {"X.x.X.x.X-xX.x.Xx-", WK_LEAD, 0, 0, 0.9f}},
	 .partB = {{0}, {"1.2.3.43.2.1.b.1..", WK_RIFF, 1, 0, 1.0f, "8.5.6.75.6.7.5.8.."},
	           {"1.2.3.43.2.1.b.1..", WK_RIFF, 1, 0, 0.85f, "7.4.5.64.5.6.4.7.."},
	           {"1.2.3.43.2.1.b.1..", WK_RIFF, 1, 0, 0.85f, "8.5.6.75.6.7.5.8.."}},
	 .partC = {{0}, {"1........c........", WK_RIFF, 0, 0, 0.95f, "F........E........"},
	           {"1111.....3333.....", WK_RIFF, 0, 12, 0.75f, "6345.....6345....."},
	           {"X.xXx.X.xX.xXx.X-x", WK_LEAD, 0, 0, 0.95f}},
	 .room = 1.0f, .echo = 0.75f, .prog2 = 65, .prog3 = 77, FORM(F_KARSI), .glue = "DSKTB", .stag = "4200",
	 .kime = "X.X.X", .lead = 3, .trade = 2, .ft = FT_TOMS, .bright = 0.45f, .fz = 0.6f},
	/* 10 Jhaptal */
	{.len = 20, .cyc = 1, .grp = "4646", .prog = 66, .scale = 4, .f = WMF_ORN, .swing = 0.0f, .tk = 1.0f,
	 .kit = {"", "", "", "", "", ""},
	 .part = {{"D.n.D.Drn.t.n.D.Drnk", WK_DRUM, 0, 0, 1.0f, "9.5.7.846.4.5.7.8463"}, {0, WK_OWN, 0, 0, 0.0f},
	          {"1...5...8.......5...", WK_RIFF, 1, 0, 0.8f, "F...6...E.......5..."},
	          {"X-----x-X-----..X---", WK_LEAD, 0, 0, 0.9f}},
	 .partB = {{"D.nrD.Drnkt.nrD.Drnk", WK_DRUM, 0, 0, 1.0f, "9.547.84634.547.8463"}, {0},
	           {"1.585.3.585.1.585.3.", WK_RIFF, 0, 0, 0.75f, "7.4c4.6.4c4.7.4c4.6."}, {0}},
	 .partC = {{"DrDrnkDrnkt.ntDrDrnk", WK_DRUM, 0, 0, 1.0f, "94746384635.54748464"}, {0},
	           {"18181818151515151313", WK_RIFF, 0, 0, 0.7f, "7b5b6b5b7b5b6b5b7b5b"},
	           {"X-xX.xX-x.X-xX.xX-x.", WK_LEAD, 0, 0, 0.95f}},
	 .room = 1.0f, .echo = 0.6f, .prog2 = 66, .prog3 = 66, FORM(F_JHAP), .glue = "DSK",
	 .head = "X.x.X.xxX.x.X.x.xxX.", .kime = "X.x.X.x.X", .lead = 3, .trade = 0, .ft = FT_HAND, .bright = 0.5f},
	/* 11 Kotekan */
	{.len = 32, .cyc = 1, .grp = "44444444", .prog = 67, .scale = 12, .f = 0, .swing = 0.0f, .tk = 1.0f,
	 .kit = {"8...............6...............", "........5...............5..g....", "3...3...3...3...3...3...3...3...",
	         "6...4...5...4...6...4...5...4...", "", ""},
	 .kitB = {"9.....6...5.....8.....6...5.5...", "..5.4...g.5..4...5..4.5..g..5.4.", "5.3o4.345.3o4.345.3o4.345.3o4.34",
	          "7...4...5...4...7...4...5...4...", 0, 0},
	 .kitC = {"9...5...6...5...9...5...6...5...", "..5...5...5...5...5...5...5...5.", "63636363636363636363636363636363",
	          "8...5...6...5...8...5...6...5...", 0, 0},
	 .part = {{0, WK_NONE}, {"1...............c...............", WK_RIFF, 1, 0, 1.0f, "F...............D..............."},
	          {"1...3...2...1...5...4...3...2...", WK_RIFF, 1, 0, 0.8f, "E...5...5...5...E...5...5...5..."},
	          {"..3...5...4...3...7...6...5...4.", WK_RIFF, 1, 0, 0.75f, "..5...4...4...4...5...4...4...4."}},
	 .partB = {{0}, {0},
	           {"1.12.21.2.23.32.3.34.43.2.23.32.", WK_RIFF, 1, 0, 0.85f, "7.46.45.6.46.45.6.46.45.6.46.45."},
	           {".3.23..3.4.34..4.5.45..5.4.34..4", WK_RIFF, 1, 0, 0.85f, ".5.46..5.5.46..5.5.46..5.5.46..5"}},
	 .partC = {{0}, {"1.......c.......c.......c.......", WK_RIFF, 1, 0, 1.0f, "F.......C.......C.......C......."},
	           {"1.2.1.2.3.2.3.2.3.4.3.4.3.2.1.2.", WK_RIFF, 1, 0, 0.8f, "6.4.5.4.6.4.5.4.6.4.5.4.6.4.5.4."},
	           {".2.3.2.3.4.3.4.3.4.5.4.5.4.3.2.3", WK_RIFF, 1, 0, 0.8f, ".4.3.4.3.4.3.4.3.4.3.4.3.4.3.4.4"}},
	 .room = 1.0f, .echo = 0.5f, .det = {0, 0, 0, 18}, FORM(F_KOTEKAN), .glue = "SK",
	 .kime = "X.x.X", .lead = 9, .trade = 9, .ft = FT_KEND, .bright = 0.5f},
	/* 12 Chicha Mirage */
	{.len = 16, .cyc = 1, .grp = "4444", .prog = 68, .scale = 0, .f = WMF_MINI, .swing = 0.06f, .tk = 1.0f,
	 .kit = {"9.......8..5....", "....7.......8..g", "", "..5...4...6...4.", "7.347.346.347.35", "......cd......Cc"},
	 .kitB = {"9.......8..6..5.", "....8.......9.gg", 0, "..6...5...7...5.", "8.458.457.458.46", "....c.cd....c.Cc"},
	 .kitC = {"9...............", "............7...", 0, "", "5.3.5.3.5.3.5.3.", "c..d..c.c..d.cC."},
	 .part = {{0, WK_NONE}, {"1..c.c..1..c.c..1..c.c..1..3.5..", WK_RIFF, 0, 0, 1.0f, "8..e.F..7..e.E..8..e.F..7..5.G.."},
	          {"..x...x...X...x...x...x...X.m.x.", WK_STAB, 0, 0, 0.8f, "..5...4...7...4...5...4...8.c.4."},
	          {"X.x.X.x.X...x.x.X.x.X.xxX.......", WK_LEAD, 0, 0, 0.95f}},
	 .partB = {{0}, {"1..c.c.31..c.c.51..c.c.31..3.5.4", WK_RIFF, 0, 0, 1.0f, "9..e.6.c8..e.6.c9..e.6.c8..5.6.d"},
	           {"..x.x.x...X.x.x...x.x.x...X.m.x.", WK_STAB, 0, 0, 0.8f, "..5.3.6...8.3.5...5.3.6...8.c.5."}, {0}},
	 .partC = {{0}, {"1.......c.......1.......3.......", WK_RIFF, 0, 0, 0.95f, "F.......E.......F.......E......."},
	           {"X-------........X-------........", WK_STAB, 0, 0, 0.7f, "G...............F..............."},
	           {"X.xX.xX.x.xX.xX.X.xX.x.xX-x-X.x.", WK_LEAD, 0, 0, 0.95f}},
	 .room = 0.9f, .echo = 0.85f, .prog2 = 68, .prog3 = 78, FORM(F_CHICHA), .glue = "DUSKF", .stag = "2230",
	 .head = "X.xX.x.xX...X...X.xX.x.xX-x-X...", .kime = "X..X..X", .lead = 3, .trade = 2, .ft = FT_TOMS, .bright = 0.5f},
};
#pragma GCC diagnostic pop


/* ---- World II's state: the form drawn for this play, the section playing (its kind, flags, cycles
 * played and to play), the versions playing, the lead's way (its part, the head, a solo, a trade), the
 * trade's turn, a fill's place, the landing after it, the kime's figure, the head made for the piece,
 * the targets the tempo, the space and each channel's colour glide to ---- */
enum { LM_PART, LM_HEAD, LM_SOLO, LM_TRADE };
static wm_sec wm_form[24];
static uint8_t wm_fn, wm_s, wm_kind, wm_fl, wm_started, wm_done, wm_lm, wm_turn, wm_land, wm_fzon, wm_fz0;
static uint8_t wm_kv = 1, wm_pv[4] = {1, 1, 1, 1}, wm_prog, wm_stag_w;
static uint16_t wm_sc, wm_scn = 1;
static int16_t wm_ks0;
static uint8_t wm_kpl, wm_kg, wm_klf, wm_kns;
static int8_t wm_reg, wm_hmot[48];
static uint8_t wm_hl, wm_hlast, wm_hfirst, wm_hend, wm_hrep, wm_hmade;
static float wm_tkt = 1.0f, wm_wet, wm_wett, wm_tonet[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f}, wm_ak[GL_NCH] = {1.0f, 1.0f, 1.0f, 1.0f};
static wm_part wm_ts, wm_tp;                /* the trade's lines: the lead's, its partner's */
static float wm_ksd[GL_NCH][KS_N];          /* the plucked strings' dampers: seconds until each falls */
static float wm_fs[GL_NCH][6];              /* the fuzz's filters, each side */
static uint8_t wm_sn;
static float wm_sdl = -1.0f, wm_srv = -1.0f;
typedef struct { float t, note; uint8_t ch, vi, on; } wm_dmp_t;
static wm_dmp_t wm_dmp[12];                 /* the other voices' short notes, to be damped */

/* each kind's levels (percent, by channel), colour, wetness, busyness, versions (0: the last
 * section's), whether it fills into the next, the lead's register, the drums' lanes it keeps */
static const uint8_t WS_GAIN[WS_NK][4] = {
	{82, 88, 86, 84}, {86, 90, 84, 84}, {100, 100, 96, 100}, {86, 94, 96, 90}, {94, 96, 86, 100}, {104, 98, 80, 80},
	{88, 92, 90, 92}, {100, 100, 100, 100}, {106, 90, 80, 80}, {72, 108, 70, 70}, {100, 100, 100, 100}, {100, 100, 100, 100},
	{60, 72, 88, 82}, {90, 92, 96, 100}, {90, 94, 94, 94}, {84, 96, 76, 70}, {96, 96, 96, 94}, {94, 96, 96, 96}, {100, 100, 100, 100}};
static const uint8_t WS_TONE[WS_NK] = {85, 88, 100, 90, 100, 90, 90, 100, 100, 85, 100, 100, 75, 95, 90, 80, 90, 95, 100};
static const uint8_t WS_WET[WS_NK] = {30, 0, 0, 20, 10, 0, 35, 100, 0, 10, 30, 0, 160, 0, 40, 180, 20, 0, 0};
static const uint8_t WS_ACT[WS_NK] = {85, 92, 108, 95, 110, 100, 90, 100, 115, 100, 100, 100, 55, 105, 90, 80, 100, 105, 100};
static const uint8_t WS_KV[WS_NK] = {1, 1, 2, 3, 2, 3, 2, 2, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t WS_PV[WS_NK] = {1, 1, 2, 3, 1, 1, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t WS_FILL[WS_NK] = {0, 1, 1, 1, 1, 1, 0, 0, 1, 1, 1, 0, 0, 1, 1, 1, 1, 1, 0};
static const int8_t WS_REG[WS_NK] = {0, -2, 2, 0, 3, 0, 2, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0};
static const uint8_t WS_LANES[WS_NK] = {63, 63, 63, 63, 63, 63, 63, 63, 63, 0x05, 63, 63, 0x18, 63, 63, 0x03, 63, 63, 63};
static const float WM_PHR[4] = {1.0f, 0.94f, 0.98f, 1.04f};   /* a four-bar phrase's breath */

static float wm_act(int ch) { return clampf(eff_activity(ch) * wm_ak[ch], 0.0f, 1.0f); }
static float wm_phrase(void) { return (wm_d->f & WMF_KEEP) ? 1.0f : WM_PHR[(wm_sc / wm_d->cyc) & 3u]; }
static int wm_hw(float gm) { return gm < 0.5f ? 4 : gm > 1.5f ? 8 : 0; }
/* a pulse's dynamics from the part's accents (World I's lean where it has none); *gm the length's
 * factor (short, let ring) */
static float wm_dyn(const wm_part *pt, int i, int pos, float *gm)
{
	*gm = 1.0f;
	const char a = pt->acc ? pt->acc[i] : '.';
	float v;
	if (a >= '1' && a <= '9')
		v = 0.2f + 0.09f * (float)(a - '0');
	else if (a >= 'a' && a <= 'i') {
		v = 0.2f + 0.09f * (float)(a - 'a' + 1);
		*gm = 0.35f;
	} else if (a >= 'A' && a <= 'I') {
		v = 0.2f + 0.09f * (float)(a - 'A' + 1);
		*gm = 1.8f;
	} else
		return wm_acc(pos);
	return v * (0.94f + 0.1f * rnd());                 /* (a little human) */
}

/* ---- the plucked strings (kalimba, koto, harp): softer notes darker and shorter, the piece's
 * brightness a ceiling; a short note's damper falling after it ---- */
static void wm_ks_damp(chan *c, int k, float T)
{
	c->ks_g[k] = fexp2(-9.9658f * (float)c->ks_len[k] / (VSR * T));
	c->ks_kd[k] = fexp2(-9.9658f * (float)GL_SUB / (GL_SR * T));
}
static void wm_pluck(chan *c, int ch, int note, float vel, float gate, int how)
{
	const int v = c->voice, koto = v == GV_KOTO, harp = v == GV_HARP;
	int k;
	if (harp) {
		k = ks_take(c);
		if (k < 0)
			return;
	} else {                                           /* the quietest string (an idle one first) */
		const int n = koto ? 4 : 3;
		k = 0;
		for (int j = 0; j < n; j++) {
			if (!c->ks_len[j]) {
				k = j;
				break;
			}
			if (c->ks_env[j] < c->ks_env[k])
				k = j;
		}
		if (!c->ks_len[k] && budget_used() + (koto ? 1 : 2) > fm_cap)
			return;
	}
	if (!(how & 16) && c->ks_len[k] && c->ks_env[k] > 0.02f) {
		wm_ks_damp(c, k, 0.008f);                      /* (still ringing: stilled over a few milliseconds, then */
		wm_ksd[ch][k] = 0.0f;                          /* plucked, not cut off by the pluck) */
		wm_later(ch, note, vel, gate, how | 16, 0.006f);
		return;
	}
	const float nn = ivl_note(ch, (float)note), hz = mtof(nn) * speed * pbend, tone = eff_tone(ch);
	const float s = clampf((0.3f + 0.7f * vel * vel) * 2.0f * wm_d->bright, 0.2f, 1.2f);
	float ea, a, T, amp = vel;
	if (harp) {
		ea = (0.07f + 0.25f * tone) * s;
		a = 0.5f + 0.2f * tone * (0.5f + 0.5f * s);
		T = expmap(P.ch[ch][CP_LENGTH], 1.5f, 9.0f) * clampf(1.0f - (nn - 60.0f) * 0.025f, 0.35f, 1.3f);
		amp = vel * 2.0f * clampf(1.0f - (60.0f - nn) * 0.035f, 0.45f, 1.0f);
	} else if (koto) {
		ea = (KOTO_EA0 + KOTO_EA1 * tone) * s;
		a = 0.62f + 0.33f * tone * (0.5f + 0.5f * s);
		T = expmap(P.ch[ch][CP_LENGTH], 0.5f, 5.0f);
	} else {
		ea = (0.15f + 0.8f * tone) * s;
		a = 0.5f + 0.45f * P.ch[ch][CP_CHAR] * (0.5f + 0.5f * s);
		T = expmap(P.ch[ch][CP_LENGTH], 0.4f, 6.0f);
	}
	T *= (0.6f + 0.4f * vel) * ((how & 8) ? 1.6f : 1.0f);
	amp *= 1.0f / (0.35f + 0.65f * s);                 /* (a darker pluck has less in it: made up, part way) */
	ks_pluck(c, k, hz, amp, clampf(ea, 0.02f, 0.98f), clampf(a, 0.5f, 0.97f), T, koto || harp);
	wm_ksd[ch][k] = (how & 4) ? (gate > 0.06f ? gate : 0.06f) : 0.0f;
	c->glow = vel;
}
/* the other voices' short notes: damped once their time is up */
static void wm_damp_add(int ch, nvoice *v, float t)
{
	for (int i = 0; i < 12; i++)
		if (!wm_dmp[i].on) {
			wm_dmp[i].t = t > 0.05f ? t : 0.05f;
			wm_dmp[i].note = v->note;
			wm_dmp[i].ch = (uint8_t)ch;
			wm_dmp[i].vi = (uint8_t)(v - CH[ch].v);
			wm_dmp[i].on = 1;
			return;
		}
}

/* ---- a channel's own fuzz (the guitar's in Karsilama): driven, biased (its even harmonics),
 * clipped softly, the fizz above 3 kHz rolled off ---- */
static void wm_fuzz(int c, float *a, float *b)
{
	const float drive = 6.0f + 30.0f * wm_fz[c], mk = 0.3f;
	for (int s = 0; s < 2; s++) {
		float *x = s ? b : a;
		if (!x)
			break;
		float *st = &wm_fs[c][3 * s];
		float l1 = st[0], l2 = st[1], dc = st[2];
		for (uint32_t i = 0; i < VSUB; i++) {
			float u = x[i] * drive + 0.12f;
			u = u / (1.0f + (u < 0.0f ? -u : u));
			dc += 0.0015f * (u - dc);
			u -= dc;
			l1 += 0.5f * (u - l1);
			l2 += 0.5f * (l1 - l2);
			x[i] = l2 * mk;
		}
		st[0] = l1;
		st[1] = l2;
		st[2] = dc;
	}
}

/* ---- the form: the piece's sections, its glue drawn (never the same twice running, each once
 * before any again) ---- */
static int wm_glue_kind(char g)
{
	switch (g) {
	case 'D': return WS_DRUMS;
	case 'B': return WS_BASS;
	case 'K': return WS_KIME;
	case 'W': return WS_WASH;
	case 'T': return WS_TRADE;
	case 'R': return WS_RIT;
	case 'U': return WS_DUB;
	case 'F': return WS_FILT;
	case 'A': return WS_ACCEL;
	default: return WS_STOP;
	}
}
static uint8_t wm_glue_on(int k)
{
	const wm_def *d = wm_d;
	if (k == WS_DRUMS) {
		uint8_t m = 1;
		for (int c = 1; c < 4; c++)
			if (d->part[c].kind == WK_DRUM)
				m |= (uint8_t)(1u << c);               /* (a hand drum with the drums) */
		return m;
	}
	if (k == WS_BASS)
		return 0x3;
	if (k == WS_WASH && d->lead < 4)
		return (uint8_t)(0xF & ~(1u << d->lead));
	return 0xF;
}
static void wm_form_make(void)
{
	const wm_def *d = wm_d;
	const int ng = wm_slen(d->glue);
	uint32_t used = 0;
	int last = -1;
	wm_fn = 0;
	for (int s = 0; s < d->nform && wm_fn < 24; s++) {
		wm_sec S = d->form[s];
		if (S.kind == WS_GLUE) {
			int pick = -1;
			for (int tries = 0; ng && tries < 32 && pick < 0; tries++) {
				const int j = rndi(ng);
				if ((j != last || ng == 1) && (!((used >> j) & 1u) || tries >= 16))
					pick = j;
			}
			if (ng && pick < 0)
				pick = 0;
			last = pick;
			if (pick >= 0)
				used |= 1u << pick;
			S.kind = (uint8_t)(pick >= 0 ? wm_glue_kind(d->glue[pick]) : WS_STOP);
			if ((S.kind == WS_TRADE && (d->lead > 3 || d->trade > 3)) || (S.kind == WS_KIME && !d->kime))
				S.kind = WS_STOP;
			if (!S.on)
				S.on = wm_glue_on(S.kind);
		}
		wm_form[wm_fn++] = S;
	}
}

/* the head: a melody made once for the piece's template (rising to its peak three fifths in, its
 * strong onsets on the tonic's triad, stepping between); played the same each chorus, its last note
 * the fifth (a question) then the tonic (the answer) */
static void wm_head_make(void)
{
	const char *t = wm_d->head;
	const int L = wm_slen(t);
	int n = 0;
	for (int i = 0; i < L && i < 48; i++)
		n += t[i] == 'X' || t[i] == 'x';
	wm_hmade = 1;
	wm_hl = 0;
	if (!n)
		return;
	const int t0 = scale_pc[0];
	uint32_t tri = 0;
	wm_hend = 2;
	for (int i = 0; i < scale_n; i++) {
		const int iv = (scale_pc[i] - t0 + 12) % 12;
		if (iv == 0 || iv == 3 || iv == 4 || iv == 7)
			tri |= 1u << i;
		if (iv == 7)
			wm_hend = (uint8_t)i;
	}
	const int peak = (3 * n) / 5;
	int j = 0, d = 0;
	for (int i = 0; i < L && i < 48; i++) {
		if (t[i] != 'X' && t[i] != 'x')
			continue;
		const float u = j <= peak ? (peak ? (float)j / (float)peak : 1.0f) : (float)(n - 1 - j) / (float)(n - 1 - peak > 0 ? n - 1 - peak : 1);
		const int tgt = (int)(u * 5.0f + 0.5f);
		const float r = rnd();
		if (j == 0)
			d = r < 0.5f ? 0 : 2;
		else
			d += tgt > d ? (r < 0.75f ? 1 : 2) : tgt < d ? (r < 0.75f ? -1 : -2) : (r < 0.5f ? 0 : r < 0.75f ? 1 : -1);
		if (t[i] == 'X')
			for (int kk = 0; kk < 4; kk++) {
				const int up = ((d + kk) % scale_n + scale_n) % scale_n, dn = ((d - kk) % scale_n + scale_n) % scale_n;
				if ((tri >> up) & 1u) {
					d += kk;
					break;
				}
				if ((tri >> dn) & 1u) {
					d -= kk;
					break;
				}
			}
		wm_hmot[i] = (int8_t)d;
		if (j == 0)
			wm_hfirst = (uint8_t)i;
		wm_hlast = (uint8_t)i;
		j++;
	}
	wm_hl = (uint8_t)(L < 48 ? L : 48);
}

/* ---- a section begun: its progression from the first chord, its versions, the lead's way, who
 * plays (the intro's players waiting their bars), each channel's level, colour and busyness, the
 * space's and the tempo's targets, a kime's place ---- */
static const wm_part *wm_part_of(int c, int v)
{
	const wm_def *d = wm_d;
	if (v == 2 && d->partB[c].kind)
		return &d->partB[c];
	if (v == 3 && d->partC[c].kind)
		return &d->partC[c];
	return &d->part[c];
}
static void wm_lanes(void)
{
	const wm_def *d = wm_d;
	const uint8_t mask = WS_LANES[wm_kind];
	for (int r = 0; r < 6; r++) {
		const char *L = d->kit[r];
		if (wm_kv == 2 && d->kitB[r])
			L = d->kitB[r];
		else if (wm_kv == 3 && d->kitC[r])
			L = d->kitC[r];
		if (!L || !((mask >> r) & 1u))
			L = "";
		wm_kp[r] = L;
		wm_kl[r] = (uint8_t)wm_slen(L);
	}
}
static int wm_is_ks(int c) { return CH[c].voice == GV_KALIMBA || CH[c].voice == GV_KOTO || CH[c].voice == GV_HARP; }
static void wm_quiet(int c)
{
	f2_quiet(c);
	if (wm_is_ks(c))
		for (int k = 0; k < KS_N; k++)
			if (CH[c].ks_len[k])
				wm_ks_damp(&CH[c], k, 0.5f);
}
static void wm_wake(int c)
{
	f2_wake(c);
	wm_rep[c] = wm_rest[c] = wm_on[c] = 0;
}
static void wm_enter(int s)
{
	const wm_def *d = wm_d;
	const wm_sec *S = &wm_form[s];
	int k = S->kind;
	const int glue = k >= WS_DRUMS, keep = (d->f & WMF_KEEP) != 0;
	const int prevk = wm_kind;
	wm_land = (uint8_t)(wm_started == 2 && (wm_fzon == 1 || prevk == WS_KIME));
	if (k == WS_KIME && !d->kime)
		k = WS_STOP;
	wm_kind = (uint8_t)k;
	wm_fl = S->fl;
	wm_sc = 0;
	wm_scn = (uint16_t)(S->bars * d->cyc);
	if (!wm_scn)
		wm_scn = 1;
	wm_p0 = step_n;
	/* the progression (a glue keeps the last section's), from its first chord */
	int pr = (S->var >> 10) & 3;
	if (!pr && !glue)
		pr = k == WS_CHORUS || k == WS_OUTRO || k == WS_END ? 2 : k == WS_BRIDGE ? 3 : 1;
	if (pr)
		wm_prog = pr == 2 && d->prog2 ? d->prog2 : pr == 3 && d->prog3 ? d->prog3 : d->prog;
	prog_x = wm_prog;
	prog_i = 0;
	prog_bars = 0;
	chord_pending = 0;
	chord_build();
	/* the versions */
	int kv = S->var & 3;
	if (!kv)
		kv = glue ? (k == WS_DRUMS ? 3 : 0) : WS_KV[k];
	if (kv)
		wm_kv = (uint8_t)kv;
	wm_lanes();
	for (int c = 0; c < 4; c++) {
		int pv = (S->var >> (2 + 2 * c)) & 3;
		if (!pv)
			pv = glue ? (k == WS_BASS && c == 1 ? 3 : 0) : (k == WS_SOLO && c == d->lead ? 3 : WS_PV[k]);
		if (pv)
			wm_pv[c] = (uint8_t)pv;
		wm_pt[c] = wm_part_of(c, wm_pv[c]);
		wm_pl[c] = (uint8_t)wm_slen(wm_pt[c]->pat);
		if (!wm_pl[c] && wm_pt[c]->kind != WK_OWN && wm_pt[c]->kind != WK_NONE)
			wm_pl[c] = 1;
	}
	/* the lead's way */
	wm_lm = LM_PART;
	if (d->lead < 4) {
		if (k == WS_SOLO)
			wm_lm = LM_SOLO;
		else if (k == WS_TRADE && d->trade < 4)
			wm_lm = LM_TRADE;
		else if (d->head && !(S->fl & SF_NOHEAD) && (k == WS_CHORUS || k == WS_OUTRO || (S->fl & SF_HEAD)))
			wm_lm = LM_HEAD;
		wm_rep[d->lead] = wm_rest[d->lead] = 0;            /* (a phrase afresh each section) */
	}
	if (wm_lm == LM_HEAD && !wm_hmade)
		wm_head_make();
	if (wm_lm == LM_HEAD && !wm_hl)
		wm_lm = LM_PART;
	wm_hrep = 0;
	wm_reg = (int8_t)(WS_REG[k] + ((S->fl & SF_LIFT) ? 2 : 0));
	if (wm_lm == LM_TRADE) {
		const wm_part *a = &d->partC[d->lead];
		if (a->kind != WK_LEAD)
			a = &d->part[d->lead];
		if (a->kind != WK_LEAD)
			a = &d->partB[d->lead];
		wm_ts = *a;
		if (wm_ts.kind != WK_LEAD) {
			wm_ts.pat = d->head;
			wm_ts.kind = WK_LEAD;
			wm_ts.ref = 0;
			wm_ts.oct = d->part[d->lead].oct;
			wm_ts.vel = 0.9f;
			wm_ts.acc = 0;
		}
		wm_tp = wm_ts;
		wm_tp.oct = wm_pt[d->trade]->oct;
		wm_tp.vel = 0.85f;
		wm_tp.acc = 0;
		wm_turn = 0;
		if (!wm_ts.pat)
			wm_lm = LM_PART;
	}
	/* who plays */
	const uint8_t on = S->on ? S->on : 0xF;
	const int stag = (S->fl & SF_STAG) && d->stag && wm_slen(d->stag) >= 4;
	uint8_t woke = 0;
	wm_stag_w = 0;
	for (int c = 0; c < 4; c++) {
		int want = (on >> c) & 1u;
		if (stag && d->stag[c] == '-')
			want = 0;
		if (stag && want && d->stag[c] > '0' && d->stag[c] <= '9') {
			wm_stag_w |= (uint8_t)(1u << c);
			want = 0;
		}
		if (!want && !cp2_mute[c]) {
			cp2_mute[c] = 1;
			wm_quiet(c);
		} else if (want && cp2_mute[c]) {
			cp2_mute[c] = 0;
			wm_wake(c);
			woke |= (uint8_t)(1u << c);
		}
	}
	/* each channel's level, colour, busyness */
	for (int c = 0; c < 4; c++) {
		float g = 0.01f * (float)WS_GAIN[k][c];
		if (keep)
			g = 1.0f + (g - 1.0f) * 0.4f;
		if (S->fl & SF_LIFT)
			g *= 1.05f;
		cp2_gt[c] = g;
		if ((woke >> c) & 1u)
			cp2_g[c] = 0.35f * g;                      /* (coming in: swelling up) */
		const int perc = CH[c].voice == GV_KIT || wm_pt[c]->kind == WK_DRUM;
		wm_tonet[c] = keep || perc ? 1.0f : 0.01f * (float)WS_TONE[k] + ((S->fl & SF_LIFT) ? 0.06f : 0.0f);
		wm_ak[c] = 0.01f * (float)WS_ACT[k] * (k == WS_SOLO && c == d->lead ? 1.1f : 1.0f);
	}
	/* the space, the tempo, the filter */
	wm_wett = 0.01f * (float)WS_WET[k] * (keep ? 0.5f : 1.0f);
	if (S->tk)
		wm_tkt = 0.01f * (float)S->tk;
	else if (k == WS_RIT)
		wm_tkt *= 0.82f;
	else if (k == WS_ACCEL)
		wm_tkt *= 1.12f;
	else if (!glue && k != WS_END)
		wm_tkt = 1.0f;
	if (prevk == WS_FILT && k != WS_FILT)
		filt_tgt = P.g[GP_FILTER];
	/* a kime: three times its figure, its last stroke the next section's first */
	if (k == WS_KIME) {
		const char *t = d->kime;
		wm_kpl = (uint8_t)wm_slen(t);
		wm_kns = 0;
		wm_klf = 0;
		for (int i = 0; i < wm_kpl; i++)
			if (t[i] == 'X' || t[i] == 'x') {
				wm_kns++;
				wm_klf = (uint8_t)i;
			}
		const int T = (int)wm_scn * (int)wm_len;
		int g = wm_len >= 16 ? wm_len / 8 : wm_len >= 9 ? 2 : 1;
		int s0 = T - 2 * (wm_kpl + g) - wm_klf;
		if (s0 < 0) {
			g = 1;
			s0 = T - 2 * (wm_kpl + g) - wm_klf;
		}
		wm_kg = (uint8_t)g;
		wm_ks0 = (int16_t)(s0 < 0 ? 0 : s0);
	}
}

/* ---- each cycle: the intro's players coming in, the trade's turns, the outro thinning, a dub's
 * throws, the fills (the section's last cycle into the next; now and then a small one) ---- */
static void wm_cycle(void)
{
	const wm_def *d = wm_d;
	const int last = wm_sc + 1 >= wm_scn;
	if (wm_sc)
		wm_land = 0;
	wm_fzon = 0;
	if (wm_stag_w) {
		const uint8_t on = wm_form[wm_s].on ? wm_form[wm_s].on : 0xF;
		for (int c = 0; c < 4; c++)
			if (((wm_stag_w >> c) & 1u) && wm_sc >= (uint16_t)((d->stag[c] - '0') * d->cyc)) {
				wm_stag_w &= (uint8_t)~(1u << c);
				if (cp2_mute[c] && ((on >> c) & 1u)) {
					cp2_mute[c] = 0;
					wm_wake(c);
					cp2_g[c] = 0.35f * cp2_gt[c];
				}
			}
	}
	if (wm_lm == LM_TRADE) {
		const int tl = (float)wm_len * wm_step_s() >= 3.0f ? 1 : 2;   /* (turns of a cycle, or two short ones) */
		const uint8_t t = (uint8_t)((wm_sc / tl) & 1u);
		if (wm_sc == 0 || t != wm_turn) {
			wm_turn = t;
			const int who = t ? d->trade : d->lead;
			wm_rep[who] = wm_rest[who] = 0;
		}
	}
	if (wm_kind == WS_OUTRO && 2 * wm_sc >= wm_scn) {
		for (int c = 0; c < 4; c++)
			cp2_gt[c] *= 0.93f;
		wm_wett += 0.08f;
		if (last && wm_form[wm_s].tk <= 100)
			wm_tkt *= 0.9f;
	}
	if (wm_kind == WS_DUB && (wm_sc & 1u))
		for (int c = 1; c < 4; c++)
			cp2_thr[c] = 0.5f * (float)wm_len * wm_step_s();
	if (last) {
		const int nk = wm_s + 1 < wm_fn ? wm_form[wm_s + 1].kind : WS_END;
		const int nfl = wm_s + 1 < wm_fn ? wm_form[wm_s + 1].fl : 0;
		int want = (wm_fl & SF_FILL) || (WS_FILL[wm_kind] && !(wm_fl & SF_NOFILL) && nk != WS_END);
		if (wm_kind == WS_KIME)
			want = 0;
		if (want) {
			const int ng = (wm_fl & SF_BIG) || (nfl & SF_LIFT) ? 2 : 1;
			int g0 = wm_len;
			for (int n = 0; n < ng && g0 > 0; n++) {
				g0--;
				while (g0 > 0 && !((wm_gmask >> g0) & 1u))
					g0--;
			}
			wm_fzon = 1;
			wm_fz0 = (uint8_t)g0;
		}
	} else if ((d->f & WMF_MINI) && (wm_sc & 3u) == 3u && rnd() < 0.6f) {
		wm_fzon = 2;
		wm_fz0 = (uint8_t)(wm_len - (wm_len >= 12 ? 3 : 2));
	}
}

/* the song's clock, each pulse: a section's end, the next begun (after the end, the song again,
 * its glue drawn afresh); the filter's sweep */
static void wm_clock(void)
{
	const uint32_t p = step_n;
	if (p % wm_len == 0u) {
		if (!wm_started) {
			wm_started = 1;
			wm_form_make();
			wm_s = 0;
			wm_enter(0);
		} else if (++wm_sc >= wm_scn) {
			wm_started = 2;
			if (wm_kind == WS_END) {
				wm_done = (uint8_t)(wm_done + 1u);
				wm_form_make();
				wm_hmade = 0;
				wm_s = 0;
			} else
				wm_s = (uint8_t)(wm_s + 1u < wm_fn ? wm_s + 1u : 0u);
			wm_enter(wm_s);
		}
		wm_cycle();
	}
	if (wm_kind == WS_FILT) {
		const float u = ((float)wm_sc * (float)wm_len + (float)(p % wm_len)) / ((float)wm_scn * (float)wm_len);
		filt_tgt = 0.5f - 0.3f * sin_u((uint32_t)(u * 2147483648.0f));
	}
}

/* what a pulse is for a channel in its section: 0 its part; 1 nothing; 2 the band's hit (the end's,
 * stop time's, a kime's stroke) */
static int wm_gate(int ch, uint32_t p)
{
	const int q = (int)(p - wm_p0), pos = (int)(p % wm_len);
	const int fill = ch == 0 && wm_fzon == 1 && pos >= wm_fz0;
	switch (wm_kind) {
	case WS_END:
		return q == 0 ? 2 : 1;
	case WS_STOP:
		if (fill)
			return 0;
		if (ch == wm_d->lead && wm_pt[ch]->kind == WK_LEAD)
			return 0;                                  /* (the lead playing on through the stops) */
		return pos == 0 ? 2 : 1;
	case WS_KIME: {
		const int r = q - wm_ks0;
		if (r < 0)
			return (wm_fl & SF_STOP) ? (q == 0 ? 2 : 1) : 0;
		const int per = wm_kpl + wm_kg, j = r / per, w = r % per;
		if (j >= 3 || w >= wm_kpl || (j == 2 && w == wm_klf))
			return 1;                                  /* (the gaps; the last stroke is the next section's) */
		return wm_d->kime[w] == 'X' || wm_d->kime[w] == 'x' ? 2 : 1;
	}
	default:
		break;
	}
	if ((wm_fl & SF_STOP) && wm_sc + 1 >= wm_scn && pos > 0 && !fill)
		return 1;
	return 0;
}
static int wm_kime_stroke(uint32_t p, int *strong)
{
	const int r = (int)(p - wm_p0) - wm_ks0, w = r < 0 ? 0 : r % (wm_kpl + wm_kg);
	int j = 0;
	for (int i = 0; i < w && i < wm_kpl; i++)
		j += wm_d->kime[i] == 'X' || wm_d->kime[i] == 'x';
	*strong = r < 0 || wm_d->kime[w] == 'X';
	return j;
}
static void wm_hit(chan *c, int ch, uint32_t p)
{
	const wm_part *pt = wm_pt[ch];
	if (pt->kind == WK_OWN || pt->kind == WK_NONE)
		return;
	const float ss = wm_step_s();
	int strong = 1, j = 0;
	if (wm_kind == WS_KIME)
		j = wm_kime_stroke(p, &strong);
	const float vel = pt->vel * (strong ? 0.95f : 0.75f);
	const int base = reg_base(c, ch) + pt->oct;
	if (pt->kind == WK_DRUM) {                         /* a hand drum: both heads */
		const int r0 = chord_pc[0];
		wm_later(ch, place(r0, (float)(base - 12), base - 18, base - 7), vel, 0.3f, 0, 0.0f);
		wm_later(ch, place(r0, (float)base, base - 3, base + 8), vel * 0.85f, 0.2f, 0, 0.0f);
		return;
	}
	int note;
	float gate;
	if (wm_kind == WS_KIME) {
		note = wm_note_of(0, 2 * (wm_kns - 1 - j), base);   /* (down the thirds to the tonic) */
		gate = 0.8f * ss;
	} else {
		const int tn = ch == 1 ? 0 : ch == 2 ? 1 : 2;        /* (the bass the root, the others the third, the fifth) */
		note = place(chord_pc[tn % chord_n], (float)base, base - 5, base + 7);
		gate = wm_kind == WS_END ? 2.5f : 0.4f;
	}
	wm_later(ch, wm_fit(note), vel, gate, wm_kind == WS_END ? 8 : 0, 0.0f);
}

/* ---- World II's players ---- */
static void wm2_riff(chan *c, int ch, const wm_part *pt, uint32_t p)
{
	const int L = wm_pl[ch];
	if (!L || !pt->pat)
		return;
	const int i = (int)((p - wm_p0) % (uint32_t)L), pos = (int)(p % wm_len);
	const char k = pt->pat[i];
	if (k == '.' || k == '-')
		return;
	const float act = wm_act(ch);
	float gm;
	const float dv = wm_dyn(pt, i, pos, &gm);
	if (!((wm_gmask >> pos) & 1u) && dv < 0.62f && rnd() < 0.3f * (1.0f - act))
		return;                                        /* (a soft note off the groups' starts, thinned) */
	const int base = reg_base(c, ch) + pt->oct;
	const int ri = pt->ref ? 0 : wm_idx(chord_pc[0]);
	int note, how = 0;
	if (k >= '1' && k <= '9')
		note = wm_note_of(ri, k - '1', base);
	else if (k >= 'a' && k <= 'i')
		note = wm_note_of(ri, -(k - 'a' + 1), base);
	else if (k == 'm') {
		note = wm_note_of(ri, 0, base);
		how = 1;
	} else
		note = place(chord_pc[rndi(chord_n)], (float)base, base - 5, base + 7);
	if (how == 0 && k != '*' && dv < 0.7f && rnd() < 0.04f * act)   /* now and then a neighbour, on a soft note */
		note = wm_note_of(ri, (k >= 'a' ? -(k - 'a' + 1) : k - '1') + (rnd() < 0.5f ? 1 : -1), base);
	note = wm_fit(note);
	const float ss = wm_step_s(), sw = wm_swing(pos);
	float gate = (float)wm_held(pt->pat, L, i) * ss * (0.45f + 0.8f * P.ch[ch][CP_LENGTH]) * gm;
	if (gm > 1.5f) {                                   /* (let ring: on through the rests to the next note) */
		int n = 1;
		while (n < L && (pt->pat[(i + n) % L] == '.' || pt->pat[(i + n) % L] == '-'))
			n++;
		if ((float)n * ss * 0.92f > gate)
			gate = (float)n * ss * 0.92f;
	}
	float vel = pt->vel * dv * wm_phrase() * (how == 1 ? 0.75f : 1.0f);
	if (wm_land && p == wm_p0)
		vel *= 1.1f;
	if (c->voice == GV_GUITAR && how == 1) {           /* a scratch: two strings, muted */
		wm_later(ch, note, vel, 0.05f, 1, sw);
		wm_later(ch, note + 7, vel * 0.85f, 0.05f, 1, sw + 0.008f);
		return;
	}
	wm_later(ch, note, vel, gate, how | wm_hw(gm), sw);
}
static void wm2_stab(chan *c, int ch, const wm_part *pt, uint32_t p)
{
	const int L = wm_pl[ch];
	if (!L || !pt->pat)
		return;
	const int i = (int)((p - wm_p0) % (uint32_t)L), pos = (int)(p % wm_len);
	const char k = pt->pat[i];
	if (k != 'x' && k != 'X' && k != 'm')
		return;
	if (k == 'x' && rnd() < 0.25f * (1.0f - wm_act(ch)))
		return;
	const int base = reg_base(c, ch) + pt->oct;
	int nt[3];
	for (int j = 0; j < 3; j++)
		nt[j] = place(chord_pc[(j + 1) % chord_n], (float)(base + 4 * j), base - 2, base + 12);
	float gm = 1.0f;
	const float lv = pt->acc ? wm_dyn(pt, i, pos, &gm) : (k == 'X' ? 1.0f : k == 'm' ? 0.5f : 0.72f + 0.1f * rnd());
	const float gate = (k == 'm' ? 0.06f : (float)wm_held(pt->pat, L, i)) * wm_step_s() * (0.5f + 0.8f * P.ch[ch][CP_LENGTH]) * gm;
	float vel = pt->vel * lv * wm_phrase();
	if (wm_land && p == wm_p0)
		vel *= 1.1f;
	const int hw = (k == 'm' ? 1 | 4 : 0) | wm_hw(gm);
	const float sw = wm_swing(pos);
	for (int j = 0; j < 3; j++)
		wm_later(ch, nt[j], vel * (j ? 0.82f : 1.0f), gate, hw, sw + (c->voice == GV_GUITAR ? 0.011f * (float)j : 0.0f));
}
/* a hand drum: B low, N high, T between, D both (d soft), r te-re (two quick soft strokes), k ka (a
 * flat stroke), g ge (the low drum let ring), ? a ghost now and then; its flurry into the next */
static void wm2_drum(chan *c, int ch, const wm_part *pt, uint32_t p)
{
	const int L = wm_slen(pt->pat);
	if (!L)
		return;
	const int i = (int)((p - wm_p0) % (uint32_t)L), pos = (int)(p % wm_len);
	const float act = wm_act(ch), sw = wm_swing(pos), ss = wm_step_s();
	const int base = reg_base(c, ch) + pt->oct, r = chord_pc[0];
	const int lo = place(r, (float)(base - 12), base - 18, base - 7);
	const int hi = place(r, (float)base, base - 3, base + 8);
	const int mid = place((r + 7) % 12, (float)(base - 5), base - 11, base + 1);
	if (wm_fzon == 1 && pos >= wm_fz0) {
		const int k = pos - wm_fz0, n = wm_len - wm_fz0;
		const float u = n > 1 ? (float)k / (float)(n - 1) : 1.0f, v = pt->vel * (0.55f + 0.4f * u);
		if (pos == wm_len - 1) {
			wm_later(ch, lo, v, 0.3f, 0, sw);
			wm_later(ch, hi, v * 0.85f, 0.2f, 0, sw);
		} else if (k & 1)
			wm_later(ch, lo, v * 0.9f, 0.2f, 0, sw);
		else {
			wm_later(ch, hi, v, 0.15f, 0, sw);
			wm_later(ch, hi, v * 0.6f, 0.1f, 0, sw + 0.5f * ss);
		}
		return;
	}
	char k = pt->pat[i];
	if (k == '.' && rnd() < 0.06f * act)
		k = '?';
	if (k == '.' || k == '-')
		return;
	if (k == '?' && rnd() < 0.5f)
		return;
	float gm;
	const float dv = pt->acc ? wm_dyn(pt, i, pos, &gm) : 0.9f + 0.1f * wm_acc(pos);
	const float up = k >= 'A' && k <= 'Z' ? 1.0f : k == '?' ? 0.38f : pt->acc ? 0.85f : 0.7f;
	float vel = pt->vel * dv * up;
	if (wm_land && p == wm_p0)
		vel *= 1.1f;
	switch (k) {
	case 'D': case 'd':
		wm_later(ch, lo, vel * (k == 'd' ? 0.7f : 1.0f), 0.3f, 0, sw);
		wm_later(ch, hi, vel * (k == 'd' ? 0.6f : 0.85f), 0.2f, 0, sw);
		break;
	case 'B': case 'b':
		wm_later(ch, lo, vel, 0.3f, 0, sw);
		break;
	case 'N': case 'n': case '?':
		wm_later(ch, hi, vel, 0.2f, 0, sw);
		break;
	case 'T': case 't':
		wm_later(ch, mid, vel, 0.2f, 0, sw);
		break;
	case 'r': case 'R':
		wm_later(ch, hi, vel * 0.7f, 0.1f, 4, sw);
		wm_later(ch, hi, vel * 0.55f, 0.1f, 4, sw + 0.5f * ss);
		break;
	case 'k': case 'K':
		wm_later(ch, lo, vel * 0.6f, 0.06f, 4, sw);
		break;
	case 'g': case 'G':
		wm_later(ch, lo, vel, 0.7f, 8, sw);
		break;
	default:
		break;
	}
}
/* the lead: as World I's (a motif made for its template, played with changes, then a rest), and
 * its register the section's, its dynamics the template's and the line's (higher a little louder),
 * a phrase's start leaned on, its end longer and thrown into the echo when a rest follows; a solo
 * plays three to five times before a new motif and never rests */
static void wm2_lead(chan *c, int ch, const wm_part *pt, uint32_t p, int solo)
{
	const wm_def *d = wm_d;
	const int L = wm_slen(pt->pat);
	if (!L)
		return;
	const int i = (int)((p - wm_p0) % (uint32_t)L), pos = (int)(p % wm_len);
	const int ri = wm_idx(chord_pc[0]);
	const float act = wm_act(ch), ss = wm_step_s();
	if (i == 0) {
		if (wm_rest[ch]) {
			wm_rest[ch]--;
			wm_on[ch] = 0;
		} else {
			if (wm_rep[ch] == 0) {
				wm_motif(ch, pt->pat, L, ri);
				wm_rmax[ch] = (uint8_t)(solo ? 3 + rndi(3) : 2 + rndi(3));
			} else
				wm_vary(ch, pt->pat, L, ri);
			wm_on[ch] = 1;
			if (++wm_rep[ch] >= wm_rmax[ch]) {
				wm_rep[ch] = 0;
				if (solo)
					wm_rest[ch] = 0;
				else if ((float)L * ss > 4.0f)
					wm_rest[ch] = (uint8_t)(rnd() < 0.35f ? 0 : 1);
				else
					wm_rest[ch] = (uint8_t)(rnd() < 0.3f + 0.4f * act ? 1 : 2);
			}
		}
	}
	if (!wm_on[ch])
		return;
	const char k = pt->pat[i];
	if (k != 'X' && k != 'x')
		return;
	if (k == 'x' && rnd() > (solo ? 0.7f : 0.5f) + 0.5f * act)
		return;
	int lastk = L - 1;
	while (lastk > 0 && pt->pat[lastk] != 'X' && pt->pat[lastk] != 'x')
		lastk--;
	const int base = reg_base(c, ch) + pt->oct + wm_reg;
	int dg = wm_mot[ch][i], lo, hi;
	if (c->voice == GV_TRUMPET || c->voice == GV_SAX || c->voice == GV_CELLO || c->voice == GV_CHOIR)
		ph_range(c->voice, reg_base(c, ch), &lo, &hi);
	else {
		lo = base - 9;
		hi = base + 14;
	}
	if (wm_note_of(ri, dg, base) > hi) {
		int e = dg;
		while (e > -12 && wm_note_of(ri, e, base) > hi)
			e--;
		dg = 2 * e - dg;
	} else if (wm_note_of(ri, dg, base) < lo) {
		int e = dg;
		while (e < 12 && wm_note_of(ri, e, base) < lo)
			e++;
		dg = 2 * e - dg;
	}
	wm_mot[ch][i] = (int8_t)dg;
	const int note = wm_fit(wm_note_of(ri, dg, base));
	const float sw = wm_swing(pos) * 0.5f;
	const int held = wm_held(pt->pat, L, i);
	float gate = (float)held * ss * (0.55f + 0.7f * P.ch[ch][CP_LENGTH]);
	float gm = 1.0f;
	float vel = pt->acc ? wm_dyn(pt, i, pos, &gm) : (k == 'X' ? 0.9f : 0.7f + 0.1f * rnd()) * (0.92f + 0.08f * wm_acc(pos));
	vel *= pt->vel * (0.95f + 0.025f * (float)(dg < -2 ? -2 : dg > 6 ? 6 : dg));
	gate *= gm;
	const int lastrep = wm_rep[ch] == 0;               /* (the motif's last time before a new one) */
	if (wm_rep[ch] == 1 && i == 0)
		vel *= 1.06f;
	if (i == lastk) {
		gate *= 1.3f;                                  /* (the phrase's end: longer, softer) */
		vel *= 0.92f;
		if (lastrep && wm_rest[ch])
			cp2_thr[ch] = gate + 0.35f;                /* (thrown into the echo, a rest after it) */
	}
	if (wm_land && p == wm_p0)
		vel *= 1.08f;
	const int line = c->voice == GV_TRUMPET || c->voice == GV_SAX || c->voice == GV_CELLO;
	int how = wm_hw(gm);
	if (line && p - wm_lastp[ch] <= 2u && (note - wm_lastn[ch] <= 2 && wm_lastn[ch] - note <= 2) && rnd() < 0.5f)
		how |= 2;
	if ((d->f & WMF_ORN) && rnd() < (k == 'X' ? 0.3f : 0.1f) * (0.4f + 0.6f * act)) {
		const int upn = wm_fit(wm_note_of(ri, dg + 1, base));
		if (k == 'X' || held >= 2) {
			wm_later(ch, upn, vel * 0.7f, 0.05f, 0, sw);
			wm_later(ch, note, vel, gate, line ? 2 : 0, sw + 0.055f);
		} else {
			wm_later(ch, note, vel, ss * 0.3f, how, sw);
			wm_later(ch, upn, vel * 0.8f, ss * 0.3f, line ? 2 : 0, sw + ss * 0.33f);
			wm_later(ch, note, vel * 0.9f, gate * 0.6f, line ? 2 : 0, sw + ss * 0.66f);
		}
	} else
		wm_later(ch, note, vel, gate, how, sw);
	wm_lastd[ch] = (int8_t)dg;
	wm_lastn[ch] = note;
	wm_lastp[ch] = p;
}
/* the head: the piece's melody, the same each time, its last note the question then the answer */
static void wm2_head(chan *c, int ch, uint32_t p)
{
	const wm_def *d = wm_d;
	const int L = wm_hl;
	if (!L)
		return;
	const int i = (int)((p - wm_p0) % (uint32_t)L), pos = (int)(p % wm_len);
	if (i == 0)
		wm_hrep++;
	const char k = d->head[i];
	if (k != 'X' && k != 'x')
		return;
	const int base = reg_base(c, ch) + d->part[ch].oct + 2 + ((wm_fl & SF_LIFT) ? 2 : 0);
	int dg = wm_hmot[i];
	if (i == wm_hlast)
		dg = (wm_hrep & 1u) ? wm_hend : 0;
	const int note = wm_fit(wm_note_of(0, dg, base));
	const float ss = wm_step_s(), sw = wm_swing(pos) * 0.5f;
	const int held = wm_held(d->head, L, i);
	float gate = (float)held * ss * (0.6f + 0.6f * P.ch[ch][CP_LENGTH]);
	float vel = d->part[ch].vel * (k == 'X' ? 0.95f : 0.74f) * (i == wm_hfirst ? 1.05f : 1.0f) * (0.95f + 0.08f * rnd());
	if (i == wm_hlast) {
		gate *= 1.3f;
		if (!(wm_hrep & 1u))
			cp2_thr[ch] = gate + 0.3f;                 /* (the answer's end into the echo) */
	}
	if (wm_land && p == wm_p0)
		vel *= 1.08f;
	const int line = c->voice == GV_TRUMPET || c->voice == GV_SAX || c->voice == GV_CELLO;
	int how = 0;
	if (line && p - wm_lastp[ch] <= 2u && (note - wm_lastn[ch] <= 2 && wm_lastn[ch] - note <= 2) && rnd() < 0.5f)
		how = 2;
	if ((d->f & WMF_ORN) && k == 'X' && held >= 2 && rnd() < 0.25f) {
		const int upn = wm_fit(wm_note_of(0, dg + 1, base));
		wm_later(ch, upn, vel * 0.7f, 0.05f, 0, sw);
		wm_later(ch, note, vel, gate, line ? 2 : 0, sw + 0.055f);
	} else
		wm_later(ch, note, vel, gate, how, sw);
	wm_lastn[ch] = note;
	wm_lastp[ch] = p;
}
/* the sequencer's share in World II, each channel but the Kit's */
static int wm2_step(chan *c, int ch)
{
	const wm_def *d = wm_d;
	const uint32_t p = step_n;
	const int g = wm_gate(ch, p);
	if (g == 1)
		return 1;
	if (g == 2) {
		wm_hit(c, ch, p);
		return 1;
	}
	const wm_part *pt = wm_pt[ch];
	if (ch == d->lead) {
		if (wm_lm == LM_HEAD) {
			wm2_head(c, ch, p);
			return 1;
		}
		if (wm_lm == LM_TRADE) {
			if (!wm_turn)
				wm2_lead(c, ch, &wm_ts, p, 1);
			return 1;
		}
		if (wm_lm == LM_SOLO && pt->kind == WK_LEAD) {
			wm2_lead(c, ch, pt, p, 1);
			return 1;
		}
	}
	if (wm_lm == LM_TRADE && ch == d->trade && wm_turn) {   /* the partner's turn */
		if (pt->kind == WK_DRUM) {
			wm2_drum(c, ch, d->partC[ch].kind == WK_DRUM ? &d->partC[ch] : pt, p);
			return 1;
		}
		if (pt->kind != WK_OWN) {
			wm2_lead(c, ch, &wm_tp, p, 1);
			return 1;
		}
	}
	switch (pt->kind) {
	case WK_RIFF: wm2_riff(c, ch, pt, p); return 1;
	case WK_LEAD: wm2_lead(c, ch, pt, p, 0); return 1;
	case WK_STAB: wm2_stab(c, ch, pt, p); return 1;
	case WK_DRUM: wm2_drum(c, ch, pt, p); return 1;
	case WK_OWN: return 0;
	default: return 1;
	}
}
/* the drums' fill, by the piece's kind of fill (a small one softer and shorter) */
static void wm_kfill(chan *c, int ch, int pos, float sw, float ss)
{
	const int k = pos - wm_fz0, n = wm_len - wm_fz0, endp = pos == wm_len - 1, big = wm_fzon == 1;
	const float u = n > 1 ? (float)k / (float)(n - 1) : 1.0f, v = (0.6f + 0.35f * u) * (big ? 1.0f : 0.7f);
	switch (wm_d->ft) {
	case FT_SNARE:                                     /* a snare roll, rising, doubling */
		kit_later(c, ch, (k & 1) ? 7 : 1, v * ((k & 1) ? 0.8f : 1.0f), sw);
		if (u > 0.5f)
			kit_later(c, ch, 7, v * 0.7f, sw + 0.5f * ss);
		if (k == 0 && big)
			kit_later(c, ch, 0, 0.8f, 0.0f);
		break;
	case FT_TAPAN:                                     /* the big drum and the switch by turns */
		kit_later(c, ch, (k & 1) ? 1 : 0, v, sw);
		if (endp)
			kit_later(c, ch, 1, v, sw + 0.5f * ss);
		break;
	case FT_HAND:                                      /* the toms by turns, the shaker under */
		kit_later(c, ch, (k & 1) ? 11 : 12, v * 0.9f, sw);
		kit_later(c, ch, 4, v * 0.6f, sw);
		if (endp && big)
			kit_later(c, ch, 0, 0.9f, sw);
		break;
	case FT_KEND:                                      /* the kendang's high and low, doubling */
		kit_later(c, ch, (k & 1) ? 10 : 13, v, sw);
		if (u > 0.4f)
			kit_later(c, ch, (k & 1) ? 13 : 10, v * 0.7f, sw + 0.5f * ss);
		break;
	default:                                           /* the toms down the chord */
		kit_later(c, ch, 10 + (3 - (k * 4) / (n > 0 ? n : 1)), v, sw);
		if (k == 0 && big)
			kit_later(c, ch, 0, 0.85f, 0.0f);
		if (endp && big)
			kit_later(c, ch, 1, 0.95f, sw + 0.5f * ss);
		break;
	}
}
/* the drums in World II: the section's version of each lane, its digits' levels; the hits; the
 * landing's crash; the fills; the partner's patterns in a trade; a soft hit let go now and then, a
 * hat opened before a group's start, ghosts */
static void wm2_kit(chan *c, int ch, uint32_t step)
{
	const wm_def *d = wm_d;
	const int pos = (int)(step % wm_len), keep = (d->f & WMF_KEEP) != 0;
	const float act = wm_act(ch), sw = wm_swing(pos), ss = wm_step_s();
	const int g = wm_gate(ch, step);
	if (g == 1)
		return;
	if (g == 2) {
		int strong = 1;
		if (wm_kind == WS_KIME)
			wm_kime_stroke(step, &strong);
		kit_later(c, ch, 0, strong ? 0.97f : 0.8f, 0.0f);
		kit_later(c, ch, 1, strong ? 0.92f : 0.7f, 0.0f);
		if (strong)
			kit_later(c, ch, 6, 0.9f, 0.0f);
		return;
	}
	if (wm_land && step == wm_p0)
		kit_later(c, ch, 6, 0.95f, 0.0f);              /* (the landing: the open hat, loud, for a crash) */
	if (wm_fzon && pos >= wm_fz0) {
		wm_kfill(c, ch, pos, sw, ss);
		return;
	}
	const int trade = wm_lm == LM_TRADE && d->trade == 0 && wm_turn;
	static const uint8_t LANE[6] = {0, 1, 2, 3, 4, 10};
	for (int r = 0; r < 6; r++) {
		const char *L = wm_kp[r];
		int n = wm_kl[r];
		if (trade) {
			L = d->kitC[r] ? d->kitC[r] : d->kit[r];
			n = wm_slen(L);
		}
		if (!n)
			continue;
		const char k = L[(step - wm_p0) % (uint32_t)n];
		int lane = LANE[r];
		float vel;
		if (k >= '1' && k <= '9') {
			vel = 0.2f + 0.09f * (float)(k - '0');
			if (vel < 0.6f && rnd() < 0.08f * (1.0f - act))
				continue;                              /* (a soft one let go) */
			if (r == 2 && pos + 1 < wm_len && ((wm_gmask >> (pos + 1)) & 1u) && rnd() < 0.04f * act)
				lane = 6;                              /* (the hat opened into the group's start) */
		} else
			switch (k) {
			case 'X': vel = 0.97f; break;
			case 'x': vel = 0.7f + 0.1f * rnd(); break;
			case 'v': vel = 0.45f + 0.05f * rnd(); break;
			case '?': if (rnd() < 0.5f) continue; vel = 0.55f; break;
			case 'g': lane = 7; vel = 0.42f + 0.1f * rnd(); break;
			case 's': lane = 9; vel = 0.8f; break;
			case 'o': lane = 6; vel = 0.72f + 0.08f * rnd(); break;
			case 'O': lane = 6; vel = 0.95f; break;
			case 'a': case 'b': case 'c': case 'd': lane = 10 + (k - 'a'); vel = 0.68f + 0.1f * rnd(); break;
			case 'A': case 'B': case 'C': case 'D': lane = 10 + (k - 'A'); vel = 0.95f; break;
			case '.':
				if (r == 1 && act > 0.5f && rnd() < 0.04f * act) {
					lane = 7;
					vel = 0.32f + 0.08f * rnd();
					break;
				}
				continue;
			default: continue;
			}
		if (k == 'x' && rnd() < 0.06f * (1.0f - act))
			continue;
		if (vel < 0.9f)
			vel *= (wm_gmask >> pos) & 1u ? 1.06f : 0.96f;
		if (!keep)
			vel *= 0.95f + 0.08f * rnd();
		kit_later(c, ch, lane, clampf(vel, 0.05f, 0.98f), sw);
	}
}

/* each control tick: the tempo gliding to the section's (slowly, speeding up), the space's
 * wetness (the space derived again as it moves), each channel's colour, the dampers falling */
static void wm2_tick(float dt, float sdt)
{
	const wm_def *d = wm_d;
	const float tg = d->tk * wm_tkt;
	const float tau = (d->f & WMF_ACCEL) || wm_kind == WS_ACCEL ? 16.0f : wm_kind == WS_RIT ? 6.0f : 2.5f;
	cp2_tk += (tg - cp2_tk) * (1.0f - dcoef(tau, dt));
	wm_wet += (wm_wett - wm_wet) * (1.0f - dcoef(4.0f, dt));
	P.g[GP_REVERB] = clampf(Pb.g[GP_REVERB] + 0.2f * wm_wet, 0.0f, 1.0f);
	P.g[GP_DELAY] = clampf(Pb.g[GP_DELAY] + 0.22f * wm_wet, 0.0f, 1.0f);
	if (++wm_sn >= 10) {
		wm_sn = 0;
		const float a = P.g[GP_DELAY] - wm_sdl, b = P.g[GP_REVERB] - wm_srv;
		if (a > 0.004f || a < -0.004f || b > 0.004f || b < -0.004f) {
			wm_sdl = P.g[GP_DELAY];
			wm_srv = P.g[GP_REVERB];
			space_derive(gl_tempo_bpm(P.g[GP_TEMPO]));
		}
	}
	for (int c = 0; c < GL_NCH; c++) {
		wm_tone[c] += (wm_tonet[c] - wm_tone[c]) * (1.0f - dcoef(3.0f, dt));
		for (int k = 0; k < KS_N; k++)
			if (wm_ksd[c][k] > 0.0f) {
				wm_ksd[c][k] -= sdt;
				if (wm_ksd[c][k] <= 0.0f) {
					wm_ksd[c][k] = 0.0f;
					if (CH[c].ks_len[k])
						wm_ks_damp(&CH[c], k, 0.12f);
				}
			}
	}
	for (int i = 0; i < 12; i++) {
		wm_dmp_t *m = &wm_dmp[i];
		if (!m->on)
			continue;
		if (m->t > 0.0f) {
			m->t -= sdt;
			continue;
		}
		nvoice *v = &CH[m->ch].v[m->vi];
		if (v->note != m->note || v->stage == ST_ATT || v->stage == ST_IDLE)
			m->on = 0;                                 /* (struck again, or done) */
		else {
			v->env *= dcoef(0.12f, sdt);
			if (v->env < 0.0005f)
				m->on = 0;
		}
	}
}
static void wm2_setup(void)
{
	wm_started = wm_done = 0;
	wm_fn = wm_s = 0;
	wm_kind = WS_INTRO;
	wm_fl = 0;
	wm_sc = 0;
	wm_scn = 1;
	wm_lm = LM_PART;
	wm_turn = wm_land = wm_fzon = wm_fz0 = 0;
	wm_kv = 1;
	wm_stag_w = 0;
	wm_hmade = wm_hrep = wm_hl = 0;
	wm_tkt = 1.0f;
	wm_wet = wm_wett = 0.0f;
	wm_sdl = wm_srv = -1.0f;
	wm_sn = 0;
	wm_prog = wm_d->prog;
	for (int c = 0; c < GL_NCH; c++) {
		wm_pv[c] = 1;
		wm_tonet[c] = wm_tone[c] = wm_ak[c] = 1.0f;
		for (int k = 0; k < KS_N; k++)
			wm_ksd[c][k] = 0.0f;
		for (int j = 0; j < 6; j++)
			wm_fs[c][j] = 0.0f;
	}
	memset(wm_dmp, 0, sizeof wm_dmp);
}
void gl_world_style(int v) { wm_v2 = (uint8_t)(v ? 1 : 0); }
/* (for a page: section s of the form drawn for this play: 0 its kind, 1 bars, 2 tempo (percent; 0
 * the kind's), 3 who plays (a bit a channel), 4 its flags; -1 none) */
int gl_wm_sec(int s, int what)
{
	if (!wm_sf || !wm_started || (unsigned)s >= (unsigned)wm_fn)
		return -1;
	const wm_sec *S = &wm_form[s];
	switch (what) {
	case 0: return S->kind;
	case 1: return S->bars;
	case 2: return S->tk;
	case 3: return S->on ? S->on : 15;
	case 4: return S->fl;
	default: return -1;
	}
}
#ifdef WM_CHECK
#include <stdio.h>
/* (the harness's: every World II pattern's length and letters, its accents' lengths, the forms) */
int gl_wm_check(void)
{
	int bad = 0;
	for (int x = 0; x < WM_N; x++) {
		const wm_def *d = &WM2[x];
		const int len = d->len;
		const char *const *K[3] = {d->kit, d->kitB, d->kitC};
		for (int v = 0; v < 3; v++)
			for (int r = 0; r < 6; r++) {
				const char *L = K[v][r];
				if (!L)
					continue;
				const int n = wm_slen(L);
				if (n % len) {
					printf("piece %d kit %c lane %d: length %d, not a multiple of %d\n", x + 1, 'A' + v, r, n, len);
					bad++;
				}
				for (int i = 0; i < n; i++)
					if (!((L[i] >= '1' && L[i] <= '9') || L[i] == '.' || L[i] == 'X' || L[i] == 'x' || L[i] == 'v' || L[i] == '?' ||
					      L[i] == 'g' || L[i] == 's' || L[i] == 'o' || L[i] == 'O' || (L[i] >= 'a' && L[i] <= 'd') || (L[i] >= 'A' && L[i] <= 'D'))) {
						printf("piece %d kit %c lane %d: letter '%c'\n", x + 1, 'A' + v, r, L[i]);
						bad++;
					}
			}
		const wm_part *PP[3] = {d->part, d->partB, d->partC};
		for (int v = 0; v < 3; v++)
			for (int c = 0; c < 4; c++) {
				const wm_part *pt = &PP[v][c];
				if (!pt->kind || pt->kind == WK_OWN)
					continue;
				const int n = wm_slen(pt->pat);
				if (!n || n % len) {
					printf("piece %d part %c ch %d: length %d (cycle %d)\n", x + 1, 'A' + v, c, n, len);
					bad++;
				}
				if (pt->acc && wm_slen(pt->acc) != n) {
					printf("piece %d part %c ch %d: accents %d, pattern %d\n", x + 1, 'A' + v, c, wm_slen(pt->acc), n);
					bad++;
				}
				if (pt->acc)
					for (int i = 0; i < n && pt->acc[i]; i++) {
						const char a = pt->acc[i], q = pt->pat[i];
						const int onset = q != '.' && q != '-';
						if ((a != '.') != onset && pt->kind != WK_LEAD) {
							printf("piece %d part %c ch %d: pulse %d accent '%c' on '%c'\n", x + 1, 'A' + v, c, i, a, q);
							bad++;
						}
					}
			}
		if (d->head && (wm_slen(d->head) % len || wm_slen(d->head) > 48)) {
			printf("piece %d head: length %d\n", x + 1, wm_slen(d->head));
			bad++;
		}
		if (d->stag && wm_slen(d->stag) != 4) {
			printf("piece %d stag: length %d\n", x + 1, wm_slen(d->stag));
			bad++;
		}
		for (int s = 0; s < d->nform; s++)
			if (!d->form[s].bars || d->form[s].kind >= WS_NK) {
				printf("piece %d section %d: bars %d kind %d\n", x + 1, s, d->form[s].bars, d->form[s].kind);
				bad++;
			}
		for (const char *gl = d->glue; gl && *gl; gl++)
			if (!strchr("DBSKWTRUFA", *gl)) {
				printf("piece %d glue '%c'\n", x + 1, *gl);
				bad++;
			}
	}
	return bad;
}
#endif

/* (for a page: 0 the pulse's place in the cycle; 1 the cycle's length; 2 cycles played; 3 which of
 * the twelve, 1 to 12, or 0; 4 the tempo's factor now, percent; World II's: 5 the section playing, 6
 * its kind, 7 cycles into it, 8 the form's sections, 9 times the song has ended, 10 World II on) */
int gl_wm_info(int k)
{
	switch (k) {
	case 0: return wm_x ? (int)((step_n + wm_len - 1u) % wm_len) : 0;
	case 1: return wm_len;
	case 2: return wm_cycles;
	case 3: return wm_x;
	case 4: return (int)(cp2_tk * 100.0f + 0.5f);
	case 5: return wm_sf ? wm_s : 0;
	case 6: return wm_sf ? wm_kind : 0;
	case 7: return wm_sf ? wm_sc : 0;
	case 8: return wm_sf && wm_started ? wm_fn : 0;
	case 9: return wm_sf ? wm_done : 0;
	case 10: return wm_sf;
	default: return 0;
	}
}

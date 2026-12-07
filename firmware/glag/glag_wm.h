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
 * did. */

enum { WK_NONE, WK_RIFF, WK_LEAD, WK_STAB, WK_DRUM, WK_OWN };
#define WMF_ACCEL 1u                       /* the tempo creeps up, then eases back (a Gnawa night) */
#define WMF_ORN 2u                         /* the lead ornaments: graces, mordents */
#define WMF_FILL 4u                        /* the drums fill the last group of every eighth cycle */

typedef struct {
	const char *pat;                   /* one char per pulse (it may run over several cycles) */
	uint8_t kind, ref;                 /* ref 0: steps from the chord's root; 1: from the key's tonic */
	int8_t oct;                        /* semitones off the channel's register */
	float vel;
} wm_part;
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
} wm_def;

/* the drums' letters: X an accent, x a hit, v soft, ? now and then; the snare's g a ghost, s the
 * squashed snare; the hats' o open (O loud); the toms a to d (A to D loud) */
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
static wm_wait wm_q[24];
static float wm_acc_t;                     /* the accelerando's clock */

static int wm_vox_on(int ch)
{
	return wm_x && CH[ch].voice == GV_CHOIR && WM[wm_x - 1].part[ch].kind == WK_LEAD;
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

/* ---- one note, in the channel's own voice ---- */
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
	case GV_KALIMBA:
	case GV_KOTO: {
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
		ph_slur_now = (uint8_t)(how == 2);
		line_fire(c, ch, note, vel, gate, how == 2 ? 0.2f : 0.6f);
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
		guitar_pluck(c, note, vel, gate, how == 1);
		break;
	default:
		voice_note(c, ch, note, vel, gate);
		break;
	}
}
static void wm_later(int ch, int note, float vel, float gate, int how, float t)
{
	if (t <= 0.0005f) {
		wm_note(&CH[ch], ch, note, vel, gate, how);
		return;
	}
	for (int i = 0; i < 24; i++)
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
static float wm_swing(int pos) { return (wm_gin[pos] & 1u) ? WM[wm_x - 1].swing * wm_step_s() : 0.0f; }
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
	const int L = wm_pl[ch], i = (int)(p % (uint32_t)L), pos = (int)(p % wm_len);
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
	const int L = wm_pl[ch], i = (int)(p % (uint32_t)L), pos = (int)(p % wm_len);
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
	const int L = wm_pl[ch], i = (int)(p % (uint32_t)L), pos = (int)(p % wm_len);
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
	const wm_def *d = &WM[wm_x - 1];
	const int L = wm_pl[ch], i = (int)(p % (uint32_t)L), pos = (int)(p % wm_len);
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

/* the sequencer's share, each channel but the drums': 1 done (the voice's own way skipped) */
static int wm_step(chan *c, int ch)
{
	if (c->voice == GV_KIT)
		return 0;                                      /* (the Kit: kit_step, which hands its pattern to wm_kit) */
	const wm_part *pt = &WM[wm_x - 1].part[ch];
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
	const wm_def *d = &WM[wm_x - 1];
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
		const char k = d->kit[r][step % wm_kl[r]];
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
static void wm_tick(float dt)
{
	const float sdt = dt * speed;
	for (int i = 0; i < 24; i++)
		if (wm_q[i].t > 0.0f) {
			wm_q[i].t -= sdt;
			if (wm_q[i].t <= 0.0f) {
				wm_q[i].t = 0.0f;
				if (playing)
					wm_note(&CH[wm_q[i].ch], wm_q[i].ch, wm_q[i].note, wm_q[i].vel, wm_q[i].gate, wm_q[i].how);
			}
		}
	const wm_def *d = &WM[wm_x - 1];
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

/* a piece set (or started afresh): its cycle measured, the players' memories cleared */
static void wm_setup(void)
{
	const wm_def *d = &WM[wm_x - 1];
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
	for (int r = 0; r < 6; r++)
		wm_kl[r] = (uint8_t)wm_slen(d->kit[r]);
	for (int c = 0; c < 4; c++) {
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
}
static void wm_fresh(void)
{
	if (wm_x)
		wm_setup();
}

/* (for a page: 0 the pulse's place in the cycle; 1 the cycle's length; 2 cycles played; 3 which of
 * the twelve, 1 to 12, or 0; 4 the tempo's factor now, percent) */
int gl_wm_info(int k)
{
	switch (k) {
	case 0: return wm_x ? (int)((step_n + wm_len - 1u) % wm_len) : 0;
	case 1: return wm_len;
	case 2: return wm_cycles;
	case 3: return wm_x;
	case 4: return (int)(cp2_tk * 100.0f + 0.5f);
	default: return 0;
	}
}

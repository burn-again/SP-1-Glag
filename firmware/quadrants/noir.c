/* SPDX-License-Identifier: MIT
 * City pop goes down to noir (README.md, "Down to noir"). At this harbor (1110) the rocker's slow stops divide nothing: they
 * lead to Glag's City to Noir, City Pop II's D+ with its first shift preset, played by Glag's own players and song
 * form (glag_new2.h, gl_cross_). This file starts it on a bar line, gives it each sixteenth of this clock, says
 * which band is wanted, plays the old band's drums as it has them, and hands the parts back.
 *
 * 1/2: the crossing down, then brushes, the upright in two, an open Rhodes, a trumpet. 1/4: no trumpet. 1/8: the
 * drift alone, the Prophet and the upright. Back up to x1: four bars of its other pivot, then City pop. */
#include "qd_core.h"
#define NO QD_NONE
#define POP 14
struct noir_ noir;
static gl_cross_t at;
static struct {
	uint8_t armed, going;           /* begun, from the next bar line on; on the way to another harbor */
	uint8_t key;                    /* City pop's */
	float u, now;                   /* how far its space is the piece's own; and less the way out */
	float rest[2];                  /* the chords' and the lead's level under a punch-in */
} N;

/* the rocker's stop as harbor h's parts take it */
int stop_at(int h) { return h == POP && (vw.stop < 0 || noir.on) ? 0 : vw.stop; }

/* its players' notes, for the view: the lead in the arps' rows, the upright in the texture's, the chords in the pad's */
static void heard(int ch, float note, float vel)
{
	static const uint8_t ROW[GL_NCH] = {QD_LANES, 2 * QD_LANES, 3 * QD_LANES, 0};
	static uint8_t next;
	const int n = (int)(note + 0.5f), v = (int)(127.0f * clamp01(vel));
	int l = ROW[ch & 3];
	if (ch == 2) {
		l += next;
		next = (uint8_t)((next + 1) % QD_LANES);
	}
	shown(l, n, v < 1 ? 1 : v, (int)((ch == 1 ? 6.0f : ch == 2 && at.section == 1 ? 24.0f : 4.0f) * beat_ms()));
}

static void chords(void)
{
	/* Glag's numbers for its two pivots; the rest is the noir's own line */
	const uint8_t p = at.prog == 43 ? QP_DOWN : at.prog == 47 ? QP_UP : QP_NOIR, key = (uint8_t)((N.key + (p == QP_DOWN ? 0 : 9)) % 12);
	if (p == vw.prog && at.chord == vw.chord && key == vw.key)
		return;
	vw.prog = p;                            /* (the lines' own notes rest: nothing of City pop's that is tuned plays) */
	vw.chord = (uint8_t)(at.chord % CHORDS_IN(p));
	vw.key = key;
}
static void over(void)
{
	static const gl_cross_t Z;
	at = Z;
	if (!noir.on && !N.armed)
		return;
	gl_cross_end();
	gl_play(1);
	noir.on = noir.kit = noir.sparse = N.armed = N.going = vw.noir = vw.noir_bar = 0;
	paces_now();
	patch_soon();
}
void noir_init(void)
{
	over();
	gl_cross_hook = heard;
	if (N.now > 0.0f)
		gl_cross_room(N.now = 0.0f);
}
/* sixteenth t of the four bars into another harbor: its parts take their channels as they change hands */
void noir_leave(uint32_t t)
{
	if (!noir.on)
		return;
	N.going = 1;
	if (t >= 15u)
		gl_cross_give(2);
	if (t >= 31u)
		gl_cross_give(13);
	if (t >= 32u)
		over();
}
/* a sixteenth begins */
void noir_step(uint32_t k)
{
	const uint32_t s = k % 16u;
	if (N.armed && s == 0u) {
		N.armed = 0;
		if (sea.to != NO || side.busy) {
			over();
			return;
		}
		noir.on = 1;
		noir.kit = 1;
		noir.level = 1.0f;
		N.u = N.now;
		N.rest[0] = N.rest[1] = 1.0f;
		guest_leave();
		paces_now();
	}
	if (!noir.on) {
		if (s == 15u && vw.stop < 0 && !noir.mute && chr.now == POP && vw.harbor == POP && sea.to == NO && vw.due == NO && !chr.glue && !side.busy && !side.soon && sea_plain()) {
			N.armed = 1;
			N.key = vw.key;
			gl_cross_begin(vw.key, 3);
		}
		return;
	}
	if (s == 0u && at.step && at.section == 3 && at.bar + 1 >= at.bars && !N.going) {       /* up again */
		over();
		sea_back(N.key, k);
		return;
	}
	if (sea.to != NO || side.busy)
		gl_cross_want(GL_CROSS_STAY);
	else {
		N.going = 0;
		if (s)                          /* (the voices for a bar line are made ready in the sixteenth before it) */
			gl_cross_want(vw.stop >= 0 ? GL_CROSS_UP : vw.stop == -1 ? GL_CROSS_NOIR : vw.stop == -2 ? GL_CROSS_NO_LEAD : GL_CROSS_DRIFT);
	}
	if (s == 8u && at.section == 3 && at.bar + 1 >= at.bars && !N.going)
		gl_cross_give(9);               /* (the guitar and City pop's own Rhodes, for the bar line) */
	gl_cross_step();
}
/* does City pop come back at the next bar line? Its parts' faders are up for it by then */
static int near_(void) { return !N.going && at.section == 3 && at.bar + 1 >= at.bars && (vw.step - 1u) % 16u >= 8u; }
int noir_ends(int *key)
{
	if (!noir.on || !near_())
		return 0;
	*key = N.key;
	return 1;
}
/* each ms, before the parts play */
void noir_ms(void)
{
	if (!noir.on)
		return;
	gl_cross_look(&at);
	if (!at.step)
		return;
	const int kit = noir.kit = at.drums;
	noir.sparse = (uint8_t)((at.section == 0 || at.section == 3) && at.bar > 0);
	noir.level = at.level;
	if (!N.going)
		chords();
	/* the guitar has the dub's first bar to go in. What another harbor has brought may play */
	uint8_t open = 12;
	open |= (uint8_t)(sea.at[0] != POP || (at.section == 0 && at.bar == 0));
	open |= (uint8_t)((sea.at[1] != POP || (kit && at.plays)) << 1);
	vw.open = open;
	if (vw.lane[QD_LANES].glow < gl_glow[0] && !kit)
		vw.lane[QD_LANES].glow = gl_glow[0];
	vw.noir = (uint8_t)(1 + at.section);
	vw.noir_bar = (uint8_t)(1 + at.bar);
}
/* a part's level here. The guitar goes over a bar, City pop's own Rhodes has given its chords to Glag's, the drums are
 * its as long as Glag has the old Kit on */
float noir_level(int q, float now, float own)
{
	const float to = near_() || (q == 1 && noir.kit) ? own : 0.0f, most = q || to > now ? 0.15f : 20.0f / (12.0f * beat_ms());
	return to > now + most ? now + most : to < now - most ? now - most : to;
}
/* 50 times a second: its space, the sliders, and the way out */
void noir_tick(float t)
{
	const int away = sea.to != NO || side.busy;
	if (!noir.on) {                         /* (back home, over five seconds, as what the dub added to them goes) */
		if (N.now > 0.0f)
			gl_cross_room(N.now = N.now > 0.004f ? N.now - 0.004f : 0.0f);
		return;
	}
	N.u = N.u < 0.991f ? N.u + 0.009f : 1.0f;       /* (there within a bar) */
	N.now = away ? N.u * (1.0f - ramp01(t, 0.0f, 32.0f)) : N.u;
	gl_cross_room(N.now);
	/* F2 the brushes, F3 the chords, F1 the lead, as far down as any part goes at home */
	static const uint8_t PART[GL_NCH] = {1, 0, 3, 0};
	const float in = away ? 1.0f - ramp01(t, 0.0f, 15.0f) : 1.0f, held = away ? 1.0f - ramp01(t, 16.0f, 31.0f) : 1.0f;
	/* (a punch-in is paid for: the lead rests under it, and under the frozen reverb the chords too, as the pads do) */
	const float r2 = sea.punch == 4 ? 0.0f : 1.0f, r3 = sea.punch ? 0.0f : 1.0f;
	N.rest[0] += N.rest[0] < r2 ? 0.25f : N.rest[0] > r2 ? -0.25f : 0.0f;
	N.rest[1] += N.rest[1] < r3 ? 0.25f : N.rest[1] > r3 ? -0.25f : 0.0f;
	for (int c = 0; c < GL_NCH; c++)
		gl_cross_level(c, (c == 1 ? 1.0f : sea_level(PART[c], POP)) * (c == 2 ? held : in) * (c >= 2 ? N.rest[c - 2] : 1.0f));
}
/* in the patch, after everything else's: the recipe's echo and reverb, 0.30 and 0.52, where City pop at home has a
 * half of each; and in the dub what is left of the drums goes into the echo */
void noir_patch(void)
{
	if (N.now <= 0.0f)
		return;
	pt.g[GP_DELAY] = clamp01(pt.g[GP_DELAY] - 0.20f * N.now);
	pt.g[GP_REVERB] = clamp01(pt.g[GP_REVERB] + 0.02f * N.now);
	if (noir.on && noir.kit && (at.section == 0 || at.section == 3))
		pt.ch[1][CP_ECHO] = 0.95f;
}
float noir_tempo(void) { return at.step ? at.tk : 1.0f; }
float noir_cost(void)
{
	static const float C[4] = {16.5f, 21.0f, 23.0f, 16.6f};         /* (host/measure.sh, less the space) */
	return C[at.section & 3u];
}

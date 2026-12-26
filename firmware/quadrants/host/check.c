/* SPDX-License-Identifier: MIT
 * The checks of HARBORS.md, section 11, on this computer: about a minute on four cores.
 * usage: check [NAME...]     each runs in a process of its own: Glag keeps state from one start to the next */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../quadrants.h"

static const qd_view *q;
static int16_t b[192];
static uint32_t blocks;                 /* 2 ms each */
static float at[4];
static int sounding[QD_ALL + QD_LANES], started[QD_ALL + QD_LANES], stuck;      /* (and the hum's second voice) */
static uint32_t since[QD_ALL + QD_LANES];
static void hook(int l, int note, int vel, uint32_t ms)
{
	(void)note;
	sounding[l] = vel > 0;
	started[l] += vel > 0;
	since[l] = ms;
}
static void hold_to(float A, float B, float C, float D)
{
	at[0] = A; at[1] = B; at[2] = C; at[3] = D;
	for (int i = 0; i < 4; i++)
		qd_fader(i, at[i]);
}
static void harbor_to(int h) { hold_to((float)(h >> 3 & 1), (float)(h >> 2 & 1), (float)(h >> 1 & 1), (float)(h & 1)); }
/* the sound's loudness, and its sharpest corner: a click is a corner nothing played explains */
static double sq, kw[2][4];              /* (loudness as BS.1770 weighs it: a low drone is less loud than its size) */
static double weigh(double x, double *z)
{
	const double y = 1.53512485958697 * x + z[0];
	z[0] = -2.69169618940638 * x + 1.69065929318241 * y + z[1];
	z[1] = 1.19839281085285 * x - 0.73248077421585 * y;
	const double o = y + z[2];
	z[2] = -2.0 * y + 1.99004745483398 * o + z[3];
	z[3] = y - 0.99007225036621 * o;
	return o;
}
static uint32_t frames;
static long corner;
static int y1, y2, quiet, longest;      /* 2 ms blocks of silence in a row */
static uint64_t sum = 14695981039346656037u;
static void run(void)
{
	qd_render(b, 96, 1.0f);
	blocks++;
	int loud = 0;
	for (int i = 0; i < 192; i++) {
		const double w = weigh((double)b[i], kw[i & 1]);
		sq += w * w;
		loud |= abs(b[i]) > 16;
		sum = (sum ^ (uint16_t)b[i]) * 1099511628211u;
	}
	frames += 96;
	quiet = loud ? 0 : quiet + 1;
	longest = quiet > longest ? quiet : longest;
	for (int i = 0; i < 192; i += 2) {
		const long d = labs((long)b[i] - 2 * y1 + y2);
		corner = d > corner ? d : corner;
		y2 = y1;
		y1 = b[i];
	}
	for (int l = 0; l < QD_ALL; l++)
		if (sounding[l] && blocks * 2u - since[l] > (l < 9 ? 15000u : 60000u))
			stuck = 1 + l;          /* (a pad holds a note over the chords that share it) */
}
static void go(float secs) { for (int i = 0; i < (int)(secs * 500.0f); i++) run(); }
static float db(void) { const double x = 10.0 * log10(sq / frames / 1073741824.0 + 1e-12) - 0.691; sq = 0; frames = 0; return (float)x; }
static void begin(uint32_t seed, int h)
{
	qd_note_hook = hook;
	qd_init(seed);
	harbor_to(h);
	q = qd_look();
}
static int bad;
#define NEED(ok, ...) do { if (!(ok)) { if (bad++ < 12) { printf("   FAIL "); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* Bouncing's place and Doom strums' are one harbor, F3 at either end */
static int one(int a, int b) { return (a | 2) == 11 && (b | 2) == 11; }
/* 1: all sixteen in turn, thrown there at once from one that is never a neighbour: over four bars from a bar line,
 * the key from the first chord at the middle of them, the tempo gliding all the way, and never a silence */
static void enter(void)
{
	float most = 0.0f, still = 0.0f;
	begin(5, 0);
	go(3);
	for (int n = 1; n <= 16; n++) {
		const int h = (n * 7) & 15, from = q->harbor;
		const uint32_t step = q->step;
		const uint8_t done = q->changes;
		harbor_to(h);
		uint32_t s0 = 0, key = 0, end = 0;
		float bpm = q->bpm, x[4] = {0};
		db();
		longest = quiet = 0;
		for (int k = 0; k < 20000 && !end; k++) {
			const int was = q->harbor, to = q->to, open = q->open;
			run();
			const uint32_t s = q->step - 1u;
			if (q->to != to && q->to != QD_NONE)
				s0 = s;
			if (q->harbor != was)
				key = s;
			if (q->changes != done)
				end = s;
			if (s0 && !end)
				NEED(open == 15 || s == s0, "%s to %s: a part stopped in sixteenth %u", qd_harbor_at(from)->name, qd_harbor_at(h)->name, s - s0);
			const float d = fabsf(q->bpm - bpm);
			bpm = q->bpm;
			most = d > most ? d : most;
			if (s0 && !end && x[(s - s0) / 16u & 3u] == 0.0f)
				x[(s - s0) / 16u & 3u] = 1.0f;
		}
		const float gap = (float)longest * 0.002f / (240.0f / q->bpm);
		still = gap > still ? gap : still;
		NEED(end && q->harbor == h && q->chr == h, "%s was not entered", qd_harbor_at(h)->name);
		NEED(s0 % 16u == 0u && s0 - step <= 16u, "%s began on step %u of a bar, after %u", qd_harbor_at(h)->name, s0 % 16u, s0 - step);
		NEED(key - s0 == 32u && end - s0 == 64u, "%s: its key after %u sixteenths, all of it after %u", qd_harbor_at(h)->name, key - s0, end - s0);
		NEED(gap < 0.25f, "%s to %s: silent for %.2f bars", qd_harbor_at(from)->name, qd_harbor_at(h)->name, (double)gap);
		go(3);
		NEED(fabsf(q->bpm - (float)qd_harbor_at(h)->bpm) < 0.1f, "%s: %.2f BPM", qd_harbor_at(h)->name, (double)q->bpm);
		NEED(q->key == qd_harbor_at(h)->key && q->prog == qd_harbor_at(h)->prog, "%s: key %d, chords %d", qd_harbor_at(h)->name, q->key, q->prog);
		for (int p = 0; p < 4; p++)
			NEED(qd_harbor_at(h)->inst[p] == QD_NONE || q->preset[p] == qd_harbor_at(h)->inst[p], "%s: part %d plays %d", qd_harbor_at(h)->name, p, q->preset[p]);
	}
	printf("   sixteen harbors entered; the tempo never moved more than %.2f BPM in 2 ms, longest silence %.2f bars\n", (double)most, (double)still);
}
/* 2: ten minutes at sea: the key never changes. (The notes alone, without the sound) */
static uint32_t rnd = 7;
static float r01(void) { rnd = rnd * 1664525u + 1013904223u; return (float)(rnd >> 8) / 16777216.0f; }
static void wander(void)
{
	begin(9, 14);
	qd_skip(3000);
	const uint8_t n = q->entries;
	float to[4];
	for (int i = 0; i < 4; i++)
		to[i] = 0.5f;
	uint32_t chords = 0, was = 9;
	for (int ms = 0; ms < 600000; ms += 20) {
		if (ms % 4000 == 0)
			do
				for (int i = 0; i < 4; i++)
					to[i] = r01() * 1.2f - 0.1f;
			while (to[0] < 0.05f || to[0] > 0.95f);       /* (one slider always off its ends) */
		float x[4];
		for (int i = 0; i < 4; i++)
			x[i] = at[i] + (fminf(1.0f, fmaxf(0.0f, to[i])) - at[i]) * 0.02f;
		hold_to(x[0], x[1], x[2], x[3]);
		if (ms > 2000)
			NEED(q->entries == n && q->key == 7 && q->prog == qd_harbor_at(14)->prog, "at %d s the key changed", ms / 1000);
		chords += q->chord != was;
		was = q->chord;
		qd_skip(20);
	}
	printf("   ten minutes: %u chords, all of City pop's; %d swaps\n", chords, q->swaps);
}
/* 3: every way between neighbours, and corner to corner: no part missing, no note stuck. The
 * sharpest corner in the sound is printed, not judged: a drum has one too */
static void glide_between(int from, int to, uint32_t seed, long *most)
{
	begin(seed, from);
	go(6);
	corner = 0;
	float a[4];
	for (int i = 0; i < 4; i++)
		a[i] = at[i];
	for (int t = 0; t < 500 * 45 && !q->changes; t++) {     /* (ten seconds of slider, then four bars) */
		const float x = t < 5000 ? (float)t / 5000.0f : 1.0f;
		hold_to(a[0] + ((float)(to >> 3 & 1) - a[0]) * x, a[1] + ((float)(to >> 2 & 1) - a[1]) * x,
		        a[2] + ((float)(to >> 1 & 1) - a[2]) * x, a[3] + ((float)(to & 1) - a[3]) * x);
		run();
	}
	go(4);
	NEED(q->harbor == to && q->changes == !one(from, to), "%s to %s: not entered", qd_harbor_at(from)->name, qd_harbor_at(to)->name);
	*most = corner;
	memset(started, 0, sizeof started);
	go(10);
	for (int p = 0; p < QD_QUADS; p++) {
		const uint8_t in = qd_harbor_at(to)->inst[p];
		if (in == QD_NONE || qd_presets(p) < 2)
			continue;
		NEED(started[3 * p] + started[3 * p + 1] + started[3 * p + 2] > 0, "%s to %s: part %d plays nothing", qd_harbor_at(from)->name, qd_harbor_at(to)->name, p);
		NEED(q->preset[p] == (in < qd_presets(p) ? in : 0), "%s to %s: part %d plays %d", qd_harbor_at(from)->name, qd_harbor_at(to)->name, p, q->preset[p]);
	}
	NEED(!stuck, "%s to %s: a stuck note on line %d", qd_harbor_at(from)->name, qd_harbor_at(to)->name, stuck - 1);
	for (int l = 0; l < QD_ALL; l++)        /* (and a part that has gone has let go of everything) */
		if (q->lane[l].level < 0.02f)
			NEED(!sounding[l], "%s to %s: line %d is silent and still holds a note", qd_harbor_at(from)->name, qd_harbor_at(to)->name, l);
}
static void ms_(int ms) { qd_skip((uint32_t)ms); }
static void wait_bars(float n)          /* by the clock, whatever the tempo does */
{
	const uint32_t to = q->step + (uint32_t)(16.0f * n);
	while (q->step < to)
		ms_(2);
}
/* 9: until another harbor is entered, home is home (but for a pad on its cheaper voice for the CPU's sake): each slider of each harbor to 0.9 of its throw and left there, then all of
 * them anywhere: the key, the chords, the tempo and the instruments stay. In the first bar of a crossing it can be taken
 * back. (The notes alone) */
static void home(void)
{
	int kept = 0;
	float hard = 0.0f, soft = 0.0f, remix = 0.0f;
	for (int n = 0; n < 64; n++) {
		const int from = n >> 2, i = n & 3;
		const qd_harbor *h = qd_harbor_at(from);
		begin(5u + (uint32_t)n, from);
		qd_skip(5000);
		const float bpm = q->bpm;
		int slowed = 0;                         /* (Doom's glues lean on the tempo; it is worked out 20 ms later) */
		float a[4];
		for (int j = 0; j < 4; j++)
			a[j] = at[j];
		for (int t = 0; t < 60000; t += 20) {
			float x = t < 10000 ? (float)t / 10000.0f : 1.0f;
			x *= 0.9f;
			float y[4];
			for (int j = 0; j < 4; j++)
				y[j] = j == i ? a[j] + (1.0f - 2.0f * a[j]) * x : t < 40000 ? a[j] : 0.5f;
			hold_to(y[0], y[1], y[2], y[3]);
			qd_skip(20);
			remix = fmaxf(remix, q->remix);
			hard = fmaxf(hard, q->hard);
			soft = fmaxf(soft, q->soft);
			NEED(q->chr == from && q->harbor == from && q->to == QD_NONE && q->due == QD_NONE, "%s, F%d: left for %d", h->name, i + 1, q->to);
			slowed = q->glue ? 4 : slowed ? slowed - 1 : 0;
			NEED(q->key == h->key && q->prog == h->prog && fabsf(q->bpm - bpm) < (slowed ? 0.16f * bpm : 0.1f), "%s, F%d: key %d, %.2f BPM", h->name, i + 1, q->key, (double)q->bpm);
			for (int p = 0; p < 4; p++)
				NEED(h->inst[p] == QD_NONE || q->preset[p] == h->inst[p] || (p == 3 && q->preset[3] == 3), "%s, F%d: part %d plays %d", h->name, i + 1, p, q->preset[p]);
			kept++;
		}
		/* over, and back before the bar is out */
		hold_to(a[0], a[1], a[2], a[3]);
		wait_bars(2.0f);
		harbor_to(from ^ (8 >> i));
		if (one(from, from ^ (8 >> i))) {
			wait_bars(6.0f);
			NEED(q->to == QD_NONE && !q->changes && q->chr == (from ^ 2) && q->key == h->key && q->prog == h->prog, "%s, F%d: it is not one harbor", h->name, i + 1);
			hold_to(a[0], a[1], a[2], a[3]);
			qd_skip(100);
			NEED(q->chr == from, "%s, F%d: not the place it was at", h->name, i + 1);
			continue;
		}
		while (q->to == QD_NONE)
			qd_skip(2);
		wait_bars(0.5f);
		hold_to(a[0], a[1], a[2], a[3]);
		qd_skip(100);
		NEED(q->to == QD_NONE, "%s, F%d: it was not taken back", h->name, i + 1);
		wait_bars(3.0f);
		NEED(q->harbor == from && q->chr == from && fabsf(q->bpm - bpm) < 0.3f, "%s, F%d: not home again", h->name, i + 1);
	}
	printf("   64 sliders, %d looks: home stayed home; at most %.2f remixed, %.2f more percussive, %.2f softer\n", kept, (double)remix, (double)hard, (double)soft);
}
/* the rocker, by taps, to a stop */
static void rock_to(int n)
{
	while (q->stop_to != n) {
		qd_buttons(q->stop_to < n ? QB_FFWD : QB_RWD);
		qd_skip(100);
		qd_buttons(0);
		qd_skip(60);
		blocks += 80;                   /* (run()'s clock) */
	}
}
/* 12: at 1/4 the visitor comes within four bars, and is gone two bars after the rocker is back at x1. And over
 * two minutes at each end it has notes or a gesture of its own, and nothing is left hanging */
static void visitors(void)
{
	int never = 0;
	for (int n = 0; n < 64; n++) {
		static const int8_t STOP[4] = {-2, -3, 1, 2};
		const int h = n >> 2, stop = STOP[n & 3];
		if (h == 14 && stop < 0)        /* (its noir: 13) */
			continue;
		begin(5u + (uint32_t)n, h);
		qd_skip(6000);
		rock_to(stop);
		uint32_t s0 = q->step;
		while (!q->guest && q->step - s0 < 1600u)
			qd_skip(5);
		const float bars = (float)(q->step - s0) / 16.0f;
		if (stop != 1)
			NEED(bars <= 4.0f, "%s, stop %d: the visitor came after %.1f bars", qd_harbor_at(h)->name, stop, (double)bars);
		never += !q->guest;
		uint32_t here = 0, all = 0, visits = 0;
		int was = q->guest;
		s0 = q->step;
		for (; q->step - s0 < 16u * 64u; all++) {
			qd_skip(5);
			here += q->guest != 0;
			visits += q->guest && !was;
			was = q->guest;
			NEED(!q->guest || q->guest == (stop < 0 ? 1 : 17) + (one(h, h) ? stop < 0 ? 11 : 9 : h), "%s, stop %d: visitor %d", qd_harbor_at(h)->name, stop, q->guest);
		}
		if (stop != 1)
			NEED(visits >= 3, "%s, stop %d: %u more visits in 64 bars", qd_harbor_at(h)->name, stop, visits);
		if (getenv("LOUD"))
			printf("   %-20s stop %2d: first after %.1f bars, %u more, here %2.0f %% of the time\n", qd_harbor_at(h)->name, stop, (double)bars, visits, 100.0 * here / all);
		while (!q->guest && q->step - s0 < 3200u)
			qd_skip(5);
		rock_to(0);
		wait_bars(2.0f);
		NEED(!q->guest && q->stop == 0, "%s, stop %d: the visitor stayed", qd_harbor_at(h)->name, stop);
	}
	printf("   31 visitors at 62 stops; %d never came at x2\n", never);
}
/* 16: Doom strums and Bouncing, one harbor: up the rocker from the one to the other and down again, at both of its places. At
 * each stop the notes, the chords, the instruments and the tempo that belong there, three bars on; nothing stuck, no silence; and
 * at every stop F3 goes from end to end and it is still the same harbor */
static void both(void)
{
	static const struct { uint8_t key, prog, arp, pad; float bpm; } AT[6] = {
		{11, 6, 3, 13, 54}, {11, 6, 3, 13, 54}, {11, 24, 16, 13, 61}, {11, 25, 16, 13, 69}, {11, 26, 16, 0, 78}, {4, 3, 2, 0, 88}};
	long most = 0;
	for (int n = 0; n < 2; n++) {
		blocks = 0;
		begin(5u + (uint32_t)n, n ? 9 : 11);
		go(8);
		corner = 0;
		for (int i = 0; i < 16; i++) {
			const int to = i < 3 ? -i - 1 : i < 8 ? i - 5 : i < 12 ? 9 - i : 0;       /* down to 1/8, up to x4, back to x1 */
			rock_to(to);
			longest = quiet = 0;
			const uint32_t s0 = q->step, bars = to <= -2 ? 9u : 5u;
			while (q->step - s0 < 16u * bars) {
				const float x = (float)((q->step - s0) % 64u) / 64.0f, v = i & 1 ? x < 0.5f ? 2.0f * x : 2.0f - 2.0f * x : 0.0f;
				hold_to(1, 0, at[2] > 0.5f && !(i & 1) ? 1.0f : i & 1 ? v : 0.0f, 1);
				run();
			}
			const int r = to + 3;
			NEED(q->to == QD_NONE && !q->changes && one(q->chr, q->harbor), "stop %d: it left, for %d", to, q->to);
			NEED(q->key == AT[r].key && q->prog == AT[r].prog, "stop %d: key %d, chords %d", to, q->key, q->prog);
			NEED(q->preset[0] == AT[r].arp && q->preset[3] == AT[r].pad, "stop %d: arp %d, pad %d", to, q->preset[0], q->preset[3]);
			NEED(q->glue || fabsf(q->bpm - AT[r].bpm) < 0.6f, "stop %d: %.2f BPM", to, (double)q->bpm);
			NEED((float)longest * 0.002f < 0.5f * 240.0f / q->bpm, "stop %d: silent for %.2f s", to, (double)((float)longest * 0.002f));
			if (to > -2 && i > 5)           /* (at 1/8 two chords that share a note hold it for over a minute) */
				NEED(!stuck, "stop %d: a stuck note on line %d", to, stuck - 1);
			stuck = 0;
		}
		most = corner > most ? corner : most;
	}
	printf("   32 stops at two places: sharpest corner %ld\n", most);
}
/* 13: City pop's way down at each slow stop, bar by bar, back up from every part of it, and out of it */
static uint32_t in_part(int part)          /* until noir's part is another one: its sixteenths */
{
	const uint32_t s0 = q->step;
	while (q->noir == part && q->step - s0 < 1600u)
		run();
	return q->step - s0;
}
static void noir_(void)
{
	for (int stop = -1; stop >= -3; stop--) {
		begin(7u, 14);
		memset(sounding, 0, sizeof sounding);
		blocks = 0;                     /* (the instrument counts from its start) */
		go(6);
		rock_to(stop);
		const uint32_t s0 = q->step;
		while (!q->noir && q->step - s0 < 64u)
			run();
		NEED(q->noir == 1 && q->step % 16u == 1u && q->step - s0 <= 17u, "stop %d: the dub began at sixteenth %u, after %u", stop, q->step, q->step - s0);
		const uint32_t dub = in_part(1), drift = stop == -3 ? 0u : in_part(2);
		NEED(dub == 64u && (stop == -3 || drift == 192u), "stop %d: %u and %u sixteenths", stop, dub, drift);
		go(stop == -3 ? 70 : 20);
		NEED(q->noir == (stop == -3 ? 2 : 3) && fabsf(q->bpm - 77.76f) < 0.3f && q->key == 4, "stop %d: part %d, %.1f BPM, key %d", stop, q->noir, (double)q->bpm, q->key);
		longest = 0;
		db();
		go(30);
		printf("   at 1/%d %.1f LUFS, longest silence %.2f bars\n", 1 << -stop, (double)db(), (double)((float)longest * 0.002f / (240.0f / q->bpm)));
		rock_to(0);
		const uint32_t s1 = q->step;
		while (q->noir != 4 && q->step - s1 < 64u)
			run();
		NEED(q->step - s1 <= 17u && in_part(4) == 64u && !q->noir, "stop %d: the way back up", stop);
		go(6);
		NEED(q->harbor == 14 && q->key == 7 && fabsf(q->bpm - 108.0f) < 0.3f && !stuck, "stop %d: back at %.1f BPM, key %d, stuck %d", stop, (double)q->bpm, q->key, stuck);
	}
	for (int n = 0; n < 12; n++) {
		static const uint8_t TO[4] = {0, 7, 10, 15}, WAIT[3] = {8, 30, 60};
		const int to = TO[n & 3];
		begin(9u + (uint32_t)n, 14);
		memset(sounding, 0, sizeof sounding);
		blocks = 0;                     /* (the instrument counts from its start) */
		go(4);
		rock_to(-1);
		go(WAIT[n >> 2]);
		const int part = q->noir;
		harbor_to(to);
		for (const uint32_t s0 = q->step; q->step - s0 < 84u;)
			run();
		go(4);
		const float bpm = q->bpm;
		NEED(part == 1 + (n >> 2) && !q->noir && q->harbor == to && !stuck, "from part %d into %s: part %d, harbor %d, stuck %d", part, qd_harbor_at(to)->name, q->noir, q->harbor, stuck);
		rock_to(0);
		go(6);
		NEED(fabsf(q->bpm - bpm) < 0.3f, "into %s: %.1f BPM, then %.1f", qd_harbor_at(to)->name, (double)bpm, (double)q->bpm);
	}
	printf("   down to three stops and back up, and out into four harbors from each of its parts\n");
}
/* 11, the sound's half: every harbor at 1/8 and at x4 for forty seconds: no note stuck, nothing silent for long. */
static void ends_of(int h, int stop, float *r)
{
	begin(3u + (uint32_t)h, h);
	go(4);
	rock_to(stop);
	go(6);
	db();
	longest = quiet = 0;
	corner = 0;
	go(40);
	r[0] = db();
	r[1] = (float)longest * 0.002f / (240.0f / q->bpm);
	r[2] = (float)corner;
	NEED(!stuck, "%s at stop %d: a stuck note on line %d", qd_harbor_at(h)->name, stop, stuck - 1);
	rock_to(0);
	go(6);
	NEED(!stuck, "%s back from stop %d: a stuck note on line %d", qd_harbor_at(h)->name, stop, stuck - 1);
}
static void ends(int stop, int odd)
{
	for (int h = odd; h < 16; h += 2) {
		int fd[2], s;
		float r[3] = {0};
		if (pipe(fd))
			exit(1);
		fflush(stdout);
		if (!fork()) {
			ends_of(h, stop, r);
			fflush(stdout);
			if (write(fd[1], r, sizeof r) < 0)
				_exit(1);
			_exit(bad ? 1 : 0);
		}
		close(fd[1]);
		if (read(fd[0], r, sizeof r) < 0)
			bad++;
		close(fd[0]);
		wait(&s);
		bad += s != 0;
		printf("   %-22s at %-3s %6.1f LUFS, longest silence %.2f bars, sharpest corner %.0f\n", qd_harbor_at(h)->name, stop < 0 ? "1/8" : "x4", (double)r[0], (double)r[1], (double)r[2]);
		NEED(r[1] <= 1.0f, "%s at stop %d is silent for %.2f bars", qd_harbor_at(h)->name, stop, (double)r[1]);
	}
}
static void ends0(void) { ends(-3, 0); }
static void ends1(void) { ends(-3, 1); }
static void ends2(void) { ends(2, 0); }
static void ends3(void) { ends(2, 1); }
static void glides(int part)
{
	int n = 0;
	for (int h = 0; h < 16; h++)
		for (int i = 0; i < 4; i++) {
			if (h & (1 << i) || n++ % 4 != part)
				continue;
			int fd[2];
			if (pipe(fd))
				exit(1);
			fflush(stdout);
			if (!fork()) {
				long most = 0;
				glide_between(h, h | 1 << i, 3u + (uint32_t)h, &most);
				fflush(stdout);
				if (write(fd[1], &most, sizeof most) < 0)
					_exit(1);
				_exit(bad ? 1 : 0);
			}
			int s;
			long most = 0;
			close(fd[1]);
			if (read(fd[0], &most, sizeof most) < 0)
				bad++;
			close(fd[0]);
			wait(&s);
			bad += s != 0;
			corner = most > corner ? most : corner;
		}
	if (part == 0) {
		long most;
		glide_between(0, 15, 3, &most);
		corner = most > corner ? most : corner;
	}
	printf("   part %d of the ways between neighbours: sharpest corner %ld\n", part + 1, corner);
	/* (parked in the harbors the drums' own attacks reach about 9000; a cut or a jump of a tenth of full scale is 3300 on its own
	 * but lands on top of them) */
}
static void glides0(void) { glides(0); }
static void glides1(void) { glides(1); }
static void glides2(void) { glides(2); }
static void glides3(void) { glides(3); }
/* 4 and 5: how loud each harbor is, and nothing silent for longer than a bar */
static float level_of(int h, uint32_t seed, float *hush_bars)
{
	int fd[2];
	float r[2] = {0};
	if (pipe(fd))
		exit(1);
	fflush(stdout);
	if (!fork()) {
		begin(seed, h & 15);
		if (h == 16)
			hold_to(0.5f, 0.5f, 0.5f, 0.5f);
		go(8);
		db();
		longest = quiet = 0;
		go(40);
		r[0] = db();
		r[1] = (float)longest * 0.002f / (240.0f / q->bpm);
		if (write(fd[1], r, sizeof r) < 0)
			_exit(1);
		_exit(0);
	}
	close(fd[1]);
	if (read(fd[0], r, sizeof r) < 0)
		bad++;
	close(fd[0]);
	int s;
	wait(&s);
	*hush_bars = r[1];
	return r[0];
}
static void levels(void)
{
	float l[17], hush[17], s[16];
	for (int h = 0; h < 17; h++)
		l[h] = level_of(h, 11, &hush[h]);
	memcpy(s, l, sizeof s);
	for (int i = 1; i < 16; i++)
		for (int j = i; j > 0 && s[j - 1] > s[j]; j--) {
			const float t = s[j];
			s[j] = s[j - 1];
			s[j - 1] = t;
		}
	const float mid = 0.5f * (s[7] + s[8]);
	for (int h = 0; h < 17; h++) {
		const char *n = h == 16 ? "the centre" : qd_harbor_at(h)->name;
		const int low = h < 4;          /* F1 and F2 down */
		printf("   %-22s %6.1f LUFS, %+5.1f from the middle one; longest silence %.2f bars\n", n, (double)l[h], (double)(l[h] - mid), (double)hush[h]);
		NEED(l[h] - mid < 6.0f && l[h] - mid > (low ? -10.0f : -6.0f), "%s is %+.1f dB from the middle one", n, (double)(l[h] - mid));
		NEED(hush[h] <= 1.0f, "%s is silent for %.2f bars", n, (double)hush[h]);
	}
}
/* the panel: each row of sections 4 to 6 (the notes alone, but for the drag) */
static void press(uint32_t down, int ms) { qd_buttons(down); ms_(ms); }
static int at_code(int h) { for (int i = 0; i < 4; i++) if (fabsf(q->v[i] - (float)(h >> (3 - i) & 1)) > 0.02f) return 0; return 1; }
static void to_bar(void) { while (q->step % 16u != 1u) ms_(1); }
static void hands(void)
{
	begin(4, 0);
	ms_(3000);
	/* T tapped: there in two bars, half way after one */
	press(QB_T1, 100); press(0, 10);
	NEED(q->path == QP_GLIDE && q->place == 0, "T1 tapped: no glide");
	wait_bars(1.0f);
	NEED(fabsf(q->v[2] - 0.5f) < 0.12f, "half way at %.2f", (double)q->v[2]);
	wait_bars(1.2f);
	NEED(q->path == QP_PLACE && at_code(2), "T1 did not arrive at Off-world");
	ms_(6000);
	NEED(q->harbor == 2, "Off-world was not entered by a glide");
	/* again: back to the real sliders */
	press(QB_T1, 100); press(0, 10);
	wait_bars(2.2f);
	NEED(q->path == QP_HANDS && at_code(0), "T1 again: not back with the hands");
	/* during its glide: it turns round, in as long as it took */
	press(QB_T4, 100); press(0, 10);
	wait_bars(0.75f);
	const float there = q->v[0];
	press(QB_T4, 100); press(0, 10);
	NEED(fabsf(q->v[0] - there) < 0.1f, "turning round it jumped from %.2f to %.2f", (double)there, (double)q->v[0]);
	wait_bars(1.0f);
	NEED(at_code(0) && q->path == QP_HANDS, "it did not turn round");
	/* another T, from wherever it is */
	press(QB_T4, 100); press(0, 10);
	wait_bars(1.0f);
	press(QB_T3, 100); press(0, 10);
	wait_bars(2.2f);
	NEED(q->place == 2 && at_code(3), "T3 from part way to T4 did not arrive");
	/* a real slider moved: that one is the hand's, within a beat; the others stay */
	hold_to(0, 0.7f, 0, 0);
	ms_(20);
	NEED(q->mine == 2 && q->v[1] < 0.3f, "F2 jumped");
	wait_bars(0.4f);
	NEED(fabsf(q->v[1] - 0.7f) < 0.01f && q->v[2] > 0.99f && q->v[3] > 0.99f, "F2 at %.2f, F3 %.2f, F4 %.2f", (double)q->v[1], (double)q->v[2], (double)q->v[3]);
	/* held 1.5 s: saved, and not a tap; the sliders hold still under a finger */
	press(QB_T2, 1000);
	hold_to(1, 1, 1, 1);
	press(QB_T2, 700); press(0, 0);
	NEED(fabsf(qd_place(1, 1) - 0.7f) < 0.01f && qd_place(1, 2) > 0.99f && qd_place(1, 0) < 0.01f, "T2 did not save");
	NEED(q->place == 2, "holding T2 was taken for a tap");
	/* two T's: neither a tap nor a save, and the load is asked for */
	hold_to(0, 0.7f, 0, 0);
	press(QB_T1, 60); press(QB_T1 | QB_T2, 60);
	NEED(q->ask == 1, "T1 + T2 did not ask for the load");
	press(QB_T2, 60); press(0, 20);
	NEED(q->place == 2 && !q->ask, "T1 + T2 let go was taken for a tap");
	press(QB_T3 | QB_T4, 100);
	NEED(q->ask == 2, "T3 + T4 did not ask for the worst load");
	press(0, 20);
	/* PLAY tapped: stop, start */
	press(QB_PLAY, 100); press(0, 20);
	NEED(!q->playing, "PLAY did not stop it");
	press(QB_PLAY, 100); press(0, 20);
	NEED(q->playing, "PLAY did not start it");
	/* the rocker */
	ms_(4000);
	const float bpm = q->bpm;
	press(QB_FFWD, 100); press(0, 100); press(QB_FFWD, 100); press(0, 100); press(QB_FFWD, 100); press(0, 100);
	NEED(q->stop_to == 2, "FFWD three times: stop %d", q->stop_to);
	wait_bars(0.5f);
	NEED(q->stop == 2 && fabsf(q->bpm - bpm) < 1.5f, "x4: stop %d, %.1f to %.1f BPM", q->stop, (double)bpm, (double)q->bpm);
	for (int i = 0; i < 6; i++) {
		press(QB_RWD, 100); press(0, 100);
	}
	wait_bars(0.5f);
	NEED(q->stop == -3, "RWD six times: stop %d", q->stop);
	for (int i = 0; i < 3; i++) {
		press(QB_FFWD, 100); press(0, 100);
	}
	wait_bars(0.5f);
	NEED(q->stop == 0, "back at x1: stop %d", q->stop);
	while (q->to != QD_NONE || q->due != QD_NONE)
		ms_(50);
	const int key = q->key;
	press(QB_FN | QB_FFWD, 100); press(0, 0);
	to_bar();
	NEED(q->key == (key + 7) % 12, "a fifth up: %d to %d", key, q->key);
	press(QB_FN | QB_RWD, 100); press(0, 0);
	ms_(400);                               /* (out of the sixteenth the bar began with) */
	to_bar();
	NEED(q->key == key, "and down: %d", q->key);
	/* the next harbor sets both again */
	press(QB_FN | QB_FFWD, 100); press(0, 0);
	press(QB_T4, 100); press(0, 0);
	wait_bars(7.0f);
	NEED(q->harbor == 14 && q->key == 7 && fabsf(q->bpm - 108.0f) < 0.2f, "City pop in key %d at %.2f BPM", q->key, (double)q->bpm);
	/* "••" + PLAY: new lines; the key and the places stay */
	const uint32_t seed = q->seed;
	press(QB_FN | QB_PLAY, 100); press(0, 0);
	NEED(q->seed != seed && q->playing && q->key == 7 && q->harbor == 14 && qd_place(1, 1) > 0.69f, "new lines");
	printf("   places, glides, the hand, two T's, PLAY and the rocker\n");
}
/* mixes: made, looped, a slider taken out of it, off and on, left for a place */
static void mixes(void)
{
	begin(4, 0);
	ms_(2000);
	press(QB_PLAY, 100); press(0, 20);                      /* (stopped: PLAY held starts it, so a mix can begin from nothing) */
	ms_(3000);
	press(QB_PLAY, 300);
	NEED(q->playing, "PLAY held did not start it");
	/* T1, T2, T3, T4, four beats or so apart, badly timed */
	static const uint32_t T_[4] = {QB_T1, QB_T2, QB_T3, QB_T4};
	const uint32_t first = q->step;
	for (int i = 0; i < 4; i++) {
		press(QB_PLAY | T_[i], 200);
		NEED(q->recording && q->moves == i + 1 && q->place == i, "press %d of a mix", i + 1);
		press(QB_PLAY, 0);
		wait_bars(1.0f);
	}
	press(0, 20);
	NEED(q->path == QP_MIX && q->moves == 4 && !q->recording, "letting go did not loop it");
	/* the loop: at each press's beat it is at that press's place */
	(void)first;
	ms_(5000);
	int seen[4] = {0};
	const uint32_t from = q->step;
	while (q->step < from + 16u * 12u) {
		ms_(2);
		static const uint8_t AT[4] = {2, 6, 3, 14};
		for (int i = 0; i < 4; i++)
			seen[i] += at_code(AT[i]) != 0;
	}
	NEED(seen[0] && seen[1] && seen[2] && seen[3], "the loop reached %d %d %d %d", seen[0], seen[1], seen[2], seen[3]);
	/* F4 moved: only F4 is taken */
	hold_to(0, 0, 0, 0.4f);
	wait_bars(1.0f);
	float lo = 1, hi = 0, d0 = 1, d1 = 0;
	for (int i = 0; i < 20000; i += 5) {
		ms_(5);
		lo = fminf(lo, q->v[1]); hi = fmaxf(hi, q->v[1]);
		d0 = fminf(d0, q->v[3]); d1 = fmaxf(d1, q->v[3]);
	}
	NEED(q->mine == 8 && hi - lo > 0.9f && d1 - d0 < 0.001f && fabsf(d0 - 0.4f) < 0.001f, "F4 in the mix: %.2f to %.2f, mine %d", (double)d0, (double)d1, q->mine);
	/* off: with the hands in two bars. On: the slider is given back */
	press(QB_PLAY, 700); press(0, 20);
	NEED(q->path == QP_GLIDE && q->place == QD_NONE && q->playing, "PLAY held did not turn the mix off");
	wait_bars(2.2f);
	NEED(q->path == QP_HANDS, "not back with the hands");
	press(QB_PLAY, 700); press(0, 20);
	NEED(q->path == QP_MIX && !q->mine, "PLAY held did not turn the mix on");
	/* a T leaves it */
	press(QB_T2, 100); press(0, 20);
	wait_bars(2.2f);
	NEED(q->path == QP_PLACE && q->place == 1, "T2 did not leave the mix");
	printf("   a mix made from silence, looped, a slider taken, off, on, left\n");
}
/* the drama: with F4 up a pause at the end of every eight bars, as long as it should be, from a beat to
 * a bar line, and the return on the root; FFWD held and let go: a silence, then everything on a bar line, the
 * first chord, the arc begun again */
static void drama_(void)
{
	static const struct { float d; } P_[3] = {{0.45f}, {0.75f}, {1.0f}};
	for (int c = 0; c < 3; c++) {
		begin(4, 12);
		ms_(500);
		hold_to(1, 1, 0, P_[c].d);
		wait_bars(9.0f);
		uint32_t pauses = 0, was = q->step, heard = 0;
		const uint32_t end = q->step + 16u * 24u;
		while (q->step < end) {
			ms_(1);
			if (q->step == was)
				continue;
			was = q->step;
			const uint32_t s = (q->step - 1u) % 16u;        /* the sixteenth that just began */
			/* (the slider drifts off its ends: a pause may be one size down; and a pattern's own rest may come before it) */
			if (q->arc == 7u && s >= 16u - (P_[c].d < 1.0f ? 4u : 16u))
				heard += q->open != 0;
			if (s == 0u && q->arc == 0u) {
				NEED(!heard, "F4 at %.2f: %u sixteenths of the pause are not silent", (double)P_[c].d, heard);
				NEED(q->open == 15, "the return leaves %d out", 15 ^ q->open);
				pauses++;
				heard = 0;
			}
		}
		NEED(pauses >= 2, "F4 at %.2f: %u pauses in 24 bars", (double)P_[c].d, pauses);
	}
	begin(4, 14);
	ms_(6000);
	for (int n = 0; n < 6; n++) {
		press(QB_FFWD, 2000 + 777 * n);
		NEED(q->build, "FFWD held: no build");
		press(0, 0);
		int quiet_ms = 0;
		const uint32_t s0 = q->step;
		while (quiet_ms < 5000 && !(q->arc == 0 && q->open == 15 && quiet_ms > 100)) {
			ms_(1);
			quiet_ms++;
		}
		const float beat = 60000.0f / q->bpm;
		NEED((float)quiet_ms > 0.6f * beat && (float)quiet_ms < 2.1f * beat, "the drop came after %d ms, a beat is %.0f", quiet_ms, (double)beat);
		NEED((q->step - 1u) % 16u == 0u && q->chord == 0 && q->step > s0, "the drop: step %u, chord %d", (q->step - 1u) % 16u, q->chord);
		ms_(3000);
	}
	/* the punch-ins hold and let go, and the pad comes back after the freeze */
	begin(4, 3);
	ms_(4000);
	press(QB_FN | QB_T4, 1500);
	NEED(!sounding[9] && !sounding[10], "the pad plays on under the freeze");
	press(0, 1500);
	NEED(sounding[9] && sounding[10], "the pad did not come back");
	NEED(q->path == QP_HANDS, "a punch-in was taken for a tap");
	printf("   pauses, returns, six drops, the freeze\n");
}
/* 6 and 10: a mix loops for ten minutes, at x1, 1/8 and x4, without drifting off the beat: at each press's beat it is at that press's
 * place, on every turn, whatever the tempo has been */
static void drift_at(int stop)
{
	begin(8, 1);
	ms_(2000);
	to_bar();
	press(QB_PLAY, 50);
	press(QB_PLAY | QB_T4, 100); press(QB_PLAY, 0);
	wait_bars(2.0f);
	press(QB_PLAY | QB_T1, 100); press(QB_PLAY, 0);
	wait_bars(1.0f);
	press(QB_PLAY | QB_T3, 100); press(QB_PLAY, 0);
	wait_bars(1.0f);
	press(0, 20);
	NEED(q->path == QP_MIX, "no mix");
	rock_to(stop);
	/* the loop is 4 bars, or as many as the first press's rounding makes it: find the turn's own length and hold it to that */
	wait_bars(8.0f);
	uint32_t was = 0, len = 0, turns = 0;
	float before = q->v[0];
	int rising = 0;
	for (int ms = 0; ms < 600000; ms++) {
		ms_(1);
		/* F1 is up only at T4's place: its top is the beat T4 was pressed on */
		if (q->v[0] > before)
			rising = 1;
		else if (q->v[0] < before && rising && before > 0.99f) {
			const uint32_t s = q->step - 1u;
			if (was) {
				if (!len)
					len = s - was;
				NEED(s - was == len, "turn %u is %u sixteenths, the first was %u", turns, s - was, len);
				NEED(s % 4u == 0u, "turn %u is off the beat", turns);
			}
			was = s;
			turns++;
			rising = 0;
		}
		before = q->v[0];
	}
	NEED(turns > 20, "only %u turns", turns);
	NEED(len == 64u, "at stop %d a turn is %u sixteenths", stop, len);
	printf("   stop %d: %u turns of %u sixteenths, all on the beat\n", stop, turns, len);
}
static void drift_(void) { drift_at(0); drift_at(-3); drift_at(2); }
/* 7: the same seed and the same moves, the same samples */
static uint64_t voyage(void)
{
	int fd[2];
	uint64_t r = 0;
	if (pipe(fd))
		exit(1);
	fflush(stdout);
	if (!fork()) {
		begin(21, 2);
		go(4);
		hold_to(0.5f, 0.5f, 0.5f, 0.5f);
		go(8);
		harbor_to(13);
		go(8);
		if (write(fd[1], &sum, sizeof sum) < 0)
			_exit(1);
		_exit(0);
	}
	close(fd[1]);
	if (read(fd[0], &r, sizeof r) < 0)
		bad++;
	close(fd[0]);
	int s;
	wait(&s);
	return r;
}
/* Bells and skins: the thumb pianos and the skins share twelve steps, and are never both on one */
int twelfth(int q);                     /* (kits.c) */
static struct { int notes, hits, both; long last[2]; } W;
static void woven(int l, int note, int vel, uint32_t ms)
{
	(void)note;
	(void)ms;
	if (vel <= 0 || l > 4 || l == 2)        /* (the octave and the little bell go along) */
		return;
	const int k = l > 2;
	const long at = (long)((q->step - 1) / 16) * 12 + twelfth(k);
	W.both += W.last[!k] == at;
	W.last[k] = at;
	W.notes += !k;
	W.hits += k;
}
static void skins(void)
{
	begin(5, 12);
	ms_(4000);
	W.last[0] = W.last[1] = -1;
	qd_note_hook = woven;
	ms_(300000);
	qd_note_hook = 0;
	NEED(W.both == 0 && W.notes > 400 && W.hits > 200, "%d notes, %d hits, %d together", W.notes, W.hits, W.both);
	printf("   five minutes: %d notes, %d hits, %d together\n", W.notes, W.hits, W.both);
}
static void same(void)
{
	const uint64_t one = voyage(), two = voyage();
	NEED(one == two && one, "two runs differ");
	printf("   twice the same 20 s\n");
}

static const struct { const char *name, *what; void (*run)(void); } T[] = {
	{"enter", "1 entering all 16", enter},
	{"wander", "2 the key holds at sea", wander},
	{"glides0", "3 gliding between neighbours", glides0}, {"glides1", "3 the same", glides1}, {"glides2", "3 the same", glides2}, {"glides3", "3 the same", glides3},
	{"levels", "4 loudness, 5 silences", levels},
	{"hands", "the panel, row by row", hands}, {"mixes", "mixes, row by row", mixes}, {"drama", "breaks, the arc, the drop", drama_}, {"drift", "6 a mix keeps to the beat", drift_},
	{"same", "7 the same again", same}, {"skins", "8 thumb pianos and skins take turns", skins},
	{"home", "9 home is home until another harbor is entered", home}, {"visitors", "12 the visitors come and go", visitors}, {"both", "16 Doom strums and Bouncing are one harbor", both},
	{"noir", "13 City pop goes down to noir", noir_},
	{"ends0", "11 the drone in every harbor", ends0}, {"ends1", "11 the same", ends1}, {"ends2", "11 the rush in every harbor", ends2}, {"ends3", "11 the same", ends3},
};
int main(int c, char **v)
{
	const int n = (int)(sizeof T / sizeof T[0]);
	int live = 0, failed = 0;
	setvbuf(stdout, 0, _IOFBF, 1 << 16);
	for (int i = 0; i < n; i++) {
		int want = c < 2;
		for (int k = 1; k < c; k++)
			want |= !strncmp(T[i].name, v[k], strlen(v[k]));
		if (!want)
			continue;
		if (live == 4) {
			int s;
			wait(&s);
			failed += s != 0;
			live--;
		}
		fflush(stdout);
		if (!fork()) {
			printf("%s\n", T[i].what);
			T[i].run();
			if (bad)
				printf("   %d failures\n", bad);
			fflush(stdout);
			_exit(bad != 0);
		}
		live++;
	}
	for (int s; live; live--) {
		wait(&s);
		failed += s != 0;
	}
	printf(failed ? "FAILED: %d of the checks\n" : "all checks pass\n", failed);
	return failed != 0;
}

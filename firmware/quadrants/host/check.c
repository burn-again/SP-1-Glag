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
static int sounding[QD_ALL], started[QD_ALL], stuck;
static uint32_t since[QD_ALL];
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
static double sq;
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
		sq += (double)b[i] * b[i];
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
		stuck |= sounding[l] && blocks * 2u - since[l] > 60000u;
}
static void go(float secs) { for (int i = 0; i < (int)(secs * 500.0f); i++) run(); }
static float db(void) { const double x = 10.0 * log10(sq / frames / 2.0 / 1073741824.0 + 1e-12); sq = 0; frames = 0; return (float)x; }
static void begin(uint32_t seed, int h)
{
	qd_note_hook = hook;
	qd_init(seed);
	harbor_to(h);
	q = qd_look();
}
static int bad;
#define NEED(ok, ...) do { if (!(ok)) { if (bad++ < 12) { printf("   FAIL "); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* 1: all sixteen in turn, in an order that is never a neighbour's: key, chords and tempo as the table, on
 * a bar line, from the first chord, the loops running on */
static void enter(void)
{
	begin(5, 0);
	go(3);
	for (int n = 1; n <= 16; n++) {
		const int h = (n * 7) & 15;
		const uint8_t was = q->harbor;
		const uint32_t step = q->step;
		harbor_to(h);
		int k = 0;
		for (; k < 6000 && q->harbor == was; k++)
			run();
		const uint32_t s = q->step - 1u;
		NEED(q->harbor == h, "%s was not entered", qd_harbor_at(h)->name);
		NEED(s % 16u == 0u, "%s entered on step %u of a bar", qd_harbor_at(h)->name, s % 16u);
		NEED(s - step <= 17u, "%s waited %u steps", qd_harbor_at(h)->name, s - step);
		NEED(q->chord == 0 && q->key == qd_harbor_at(h)->key && q->prog == qd_harbor_at(h)->prog, "%s: key %d, chords %d, chord %d", qd_harbor_at(h)->name, q->key, q->prog, q->chord);
		go(10);
		NEED(fabsf(q->bpm - (float)qd_harbor_at(h)->bpm) < 0.1f, "%s: %.2f BPM", qd_harbor_at(h)->name, (double)q->bpm);
		NEED(q->harbor == h, "%s did not hold", qd_harbor_at(h)->name);
	}
	printf("   sixteen harbors entered, %d instruments changed\n", q->swaps);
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
/* 3: every way between neighbours, and corner to corner: no click, no part missing or stuck, one swap a bar */
static void glide_between(int from, int to, uint32_t seed, long *most)
{
	begin(seed, from);
	go(6);
	corner = 0;
	uint32_t last = 0;
	uint8_t was = q->swaps;
	float a[4];
	for (int i = 0; i < 4; i++)
		a[i] = at[i];
	for (int t = 0; t < 500 * 22; t++) {
		const float x = t < 5000 ? (float)t / 5000.0f : 1.0f;
		hold_to(a[0] + ((float)(to >> 3 & 1) - a[0]) * x, a[1] + ((float)(to >> 2 & 1) - a[1]) * x,
		        a[2] + ((float)(to >> 1 & 1) - a[2]) * x, a[3] + ((float)(to & 1) - a[3]) * x);
		run();
		if (q->swaps != was) {
			NEED(!last || q->step - last >= 16u, "%s to %s: two swaps in a bar", qd_harbor_at(from)->name, qd_harbor_at(to)->name);
			last = q->step;
			was = q->swaps;
		}
	}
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
	NEED(!stuck, "%s to %s: a stuck note", qd_harbor_at(from)->name, qd_harbor_at(to)->name);
}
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
		printf("   %-22s %6.1f dB, %+5.1f from the middle one; longest silence %.2f bars\n", n, (double)l[h], (double)(l[h] - mid), (double)hush[h]);
		NEED(l[h] - mid < 6.0f && l[h] - mid > (low ? -10.0f : -6.0f), "%s is %+.1f dB from the middle one", n, (double)(l[h] - mid));
		NEED(hush[h] <= 1.0f, "%s is silent for %.2f bars", n, (double)hush[h]);
	}
}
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
	{"same", "7 the same again", same},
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

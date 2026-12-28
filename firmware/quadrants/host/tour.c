/* SPDX-License-Identifier: MIT
 * The test firmware's tour (device/app/src/qd_tour.h) on a computer: the same steps in the same order, played by the
 * engine as fast as it goes. What it prints as the load is made up, the plan times 1.45; the rest is real.
 * usage: tour ROUNDS [touch] (touch: a hand on a slider in the third step, PLAY stopped in the ninth) */
#include <stdio.h>
#include <stdlib.h>
#include "../quadrants.h"
#define TOUR_PRINTF(...) (printf("[%02u:%02u] ", now_ms / 60000u, now_ms / 1000u % 60u), printf(__VA_ARGS__))
#define TOUR_LOCK()
#define TOUR_UNLOCK()
#define TOUR_VERSION "Quadrants tour, on a computer"
static uint32_t now_ms;
static void tour_end(void) { printf("\n"); }
#include "../device/app/src/qd_tour.h"
int main(int c, char **v)
{
	const int rounds = c > 1 ? atoi(v[1]) : 1, touch = c > 2;
	qd_init(4711);
	tour_enter();
	for (int i = 0; i < 4; i++)
		qd_fader(i, TR.f[i]);
	qd_wake(4711);
	int16_t b[192];
	uint32_t before = 0, shown = 0, from = 0;
	const qd_view *q = qd_look();
	for (now_ms = 0; TR.round <= rounds || TR.print >= 0; now_ms += 8) {
		float hand[4] = {0.3f, 0.6f, 0.9f, 0.1f}, f[4];
		uint32_t press = now_ms < 500u ? QB_FN : 0;     /* (the finger that turned it on) */
		if (touch) {                    /* a slider moved for a second; PLAY tapped, and again a minute later */
			hand[1] = now_ms > 60000u ? 0.2f : 0.6f;
			if ((now_ms > 200000u && now_ms < 200120u) || (now_ms > 260000u && now_ms < 260120u))
				press = QB_PLAY;
			if (now_ms > 300000u && now_ms < 300120u)
				press = QB_T2;
		}
		const uint32_t down = tour_tick(now_ms, hand, press, f);
		tour_print();
		for (int i = 0; i < 4; i++)
			qd_fader(i, f[i]);
		qd_buttons(down);
		for (int k = 0; k < 4; k++) {
			tour_audio();
			qd_render(b, 96, 1.0f);
			tour_load(q->cost * 0.0145f);
		}
		if (TR.row + 1000u * TR.phase != shown) {        /* where the time goes */
			before = shown;
			shown = TR.row + 1000u * TR.phase;
			if (getenv("TIMES"))
				printf("   %s %s phase %u after %.1f s in %u\n", tour_bits(tour_harbor((int)(shown % 1000u))), TOUR_KIND[tour_kind((int)(shown % 1000u))].name, shown / 1000u, 0.001 * (now_ms - from), before / 1000u);
			from = now_ms;
		}
	}
	printf("%u:%02u for %d round(s)\n", now_ms / 60000u, now_ms / 1000u % 60u, rounds);
	return 0;
}

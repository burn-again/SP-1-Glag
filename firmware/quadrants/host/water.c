/* SPDX-License-Identifier: MIT
 * The tour of open water (device/app/src/qd_water.h) on a computer: the same steps in the same order, played by the engine as fast as it goes. What it
 * prints as the load is made up: the plan times 0.91 on side A and 1.04 on side C, what an SP-1 took. The rest is real.
 * usage: water ROUNDS [touch] (touch: T4, T3 and T1 tapped, a block that takes too long, a hand on a slider) */
#include <stdio.h>
#include <stdlib.h>
#include "../quadrants.h"
#define TOUR_PRINTF printf
#define TOUR_LOCK()
#define TOUR_UNLOCK()
#define TOUR_SPIN(us) (spun = (float)(us) * (1.0f / 2000.0f))
#define TOUR_LATE() 0
#define TOUR_VERSION "Quadrants tour, on a computer"
static uint32_t now_ms;
static float spun;
static void tour_end(void) { printf("\n"); }
#include "../device/app/src/qd_water.h"
int main(int c, char **v)
{
	const int rounds = c > 1 ? atoi(v[1]) : 1, touch = c > 2;
	qd_init(4711);
	water_enter();
	(void)water_light(0);
	for (int i = 0; i < 4; i++)
		qd_fader(i, TR.f[i]);
	qd_wake(4711);
	int16_t b[192];
	const qd_view *q = qd_look();
	int part = -1;
	for (now_ms = 0; TR.round <= rounds || TR.print >= 0; now_ms += 8) {
		float hand[4] = {0.3f, 0.6f, 0.9f, 0.1f}, f[4];
		uint32_t press = now_ms < 500u ? QB_FN : 0;     /* (the finger that turned it on) */
		if (touch) {
			const uint32_t t = now_ms / 1000u, tap = now_ms % 1000u < 120u;
			press |= tap && (t == 16 || t == 36 || t == 78 || t == 103 || t == 200) ? QB_T4 : 0;
			press |= tap && t == 40 ? QB_T3 : 0;
			press |= tap && (t == 55 || t == 80) ? QB_T1 : 0;
			hand[1] = now_ms > 180000u ? 0.2f : 0.6f;
			if (now_ms > 260000u)
				break;
		}
		const uint32_t down = water_tick(now_ms, hand, press, f);
		water_print();
		for (int i = 0; i < 4; i++)
			qd_fader(i, f[i]);
		qd_buttons(down);
		for (int k = 0; k < 4; k++) {
			water_audio();
			qd_render(b, 96, 1.0f);
			water_sound(b, 96, 1.0f);
			spun = 0.0f;
			water_work();
			water_load(q->cost * (q->side ? 0.0104f : 0.0091f) + spun + (touch && k == 1 && now_ms >= 45000u && now_ms < 45020u ? 0.7f : 0.0f));
		}
		if (water_part(TR.row) != part) {
			part = water_part(TR.row);
			printf("   (part %d from %u:%02u)\n", part + 1, now_ms / 60000u, now_ms / 1000u % 60u);
		}
	}
	printf("%u:%02u for %d round(s)\n", now_ms / 60000u, now_ms / 1000u % 60u, rounds);
	return 0;
}

/* SPDX-License-Identifier: MIT
 * The hammer, far off: the Living LFO's (../living_lfo/web/ll_synth.c). Now and then a few knocks, three,
 * four or six, three of them in the time of four beats; the third may come late, the nail being set
 * straight. A sine that falls onto the chord's root and a knock of noise, nearly all of it reverb. */
#include "qd_core.h"

#define LOUD 0.35f
static struct {
	float env, ph, f, lp, vel;
	uint32_t rng;
	int n, left, wait, gap;
	uint8_t k;
} R;
static float dice(void)
{
	R.rng = R.rng * 1664525u + 1013904223u;
	return (float)(R.rng >> 8) * (1.0f / 16777216.0f);
}
void room_hit(float vel)
{
	/* the root from 58 to 104 Hz: the original's 72 to 82, in tune */
	static const float HZ[12] = {65.41f, 69.30f, 73.42f, 77.78f, 82.41f, 87.31f, 92.50f, 98.00f, 103.83f, 55.00f, 58.27f, 61.74f};
	R.f = HZ[(vw.key + PROG[vw.prog][vw.chord].root) % 12];
	R.env = 1.0f;
	R.ph = 0.0f;
	R.n = 0;
	R.vel = vel;
}
/* a sixteenth: is it time for some? amount 0..1 */
void room_step(float amount)
{
	if (amount < 0.05f || R.left || dice() >= 0.06f * amount)
		return;
	const float u = dice();
	R.left = u < 0.5f ? 3 : u < 0.8f ? 6 : 4;
	R.gap = (int)(step_ms() * 16.0f / 3.0f);
	R.wait = 1 + (int)(300.0f * dice());
	R.k = 0;
}
void room_ms(float amount)
{
	if (!R.left || --R.wait > 0)
		return;
	static const float ACC[3] = {1.0f, 0.62f, 0.75f};
	if (amount > 0.02f)
		room_hit(ACC[R.k % 3u] * (0.85f + 0.3f * dice()) * amount);
	R.k++;
	R.left--;
	R.wait = R.gap + (R.k % 3u == 2u && dice() < 0.3f ? R.gap / 2 : 0);
}
void room_init(uint32_t seed)
{
	R.env = 0.0f;
	R.left = 0;
	R.rng = seed ^ 0x5BD1E995u;
}
/* into Glag's mix, a ms at 24 kHz: the two sides, and the reverb, which takes every other sample */
void room_mix(float *hl, float *hr, float *v)
{
	static uint32_t w = 1;
	if (R.env < 1e-4f)
		return;
	const float df = R.f * (1.0f / 24000.0f), k = LOUD * R.vel;
	for (int i = 0; i < 24; i++) {
		R.ph += df * (1.0f + 0.8f * R.env * R.env);
		if (R.ph >= 1.0f)
			R.ph -= 1.0f;
		const float x = 2.0f * R.ph - 1.0f, p = 4.0f * x * (1.0f - (x < 0.0f ? -x : x));
		float y = (0.775f * p + 0.225f * p * (p < 0.0f ? -p : p)) * -R.env;
		if (R.n < 200) {
			w = w * 1664525u + 1013904223u;
			R.lp += ((float)(int32_t)w * (1.0f / 2147483648.0f) - R.lp) * 0.1536f;
			y += 0.6f * R.lp * (R.n < 168 ? 1.0f : (float)(200 - R.n) * (1.0f / 32.0f));
		}
		R.n++;
		R.env *= 0.9993f;
		y *= k;
		hl[i] += 0.08f * y;
		hr[i] += 0.065f * y;
		if (!(i & 1))
			v[i] += 2.0f * y;
	}
}

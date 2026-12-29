/* SPDX-License-Identifier: MIT
 * Glag's tape echo and its four reverbs by themselves (glag/glag_space.h, unchanged), for v23's own parts on side C's tuner: 24 samples at 24 kHz a call.
 * What the engine around them would give them is here; set and routed as Quadrants' Glag has them (space_block). */
#undef GL_DEMO_PIECES
/* (its own, beside the other Glag in the page) */
#define GL_ECHO_NAME gs_GL_ECHO_NAME
#define GL_ECHO_ORDER gs_GL_ECHO_ORDER
#define GL_REVERB_NAME gs_GL_REVERB_NAME
#define GL_SHIMMER_NAME gs_GL_SHIMMER_NAME
#define gl_rv_cut gs_gl_rv_cut
#define gl_rv_drift gs_gl_rv_drift
#define gl_rv_fixed gs_gl_rv_fixed
#define gl_rv_fx gs_gl_rv_fx
#define gl_rv_is_fixed gs_gl_rv_is_fixed
#define gl_rv_shim_ratio gs_gl_rv_shim_ratio
#define gl_rooms gs_gl_rooms
#define gl_rooms_rt gs_gl_rooms_rt
#define gl_rooms_kind gs_gl_rooms_kind
#define GL_ROOMS                        /* (a small room of its own, and size and tail for all of them) */
#include "../glag/glag_engine.h"
#include <string.h>
#define GL_RV_FIXED                     /* (the Chamber in integers, as in Quadrants) */
#define TBL_SHIFT 20
#define GL_UNROLL4
#ifndef GL_HOT
#define GL_HOT                          /* (the SP-1's busiest code goes to RAM) */
#endif
#define dcoef dcoef_calc
#ifdef __clang__
#pragma clang diagnostic ignored "-Wunknown-pragmas"
#endif
static float SIN[4097];
static inline float sin_u(uint32_t ph) { return SIN[ph >> TBL_SHIFT]; }
static float fexp2(float x)
{
	if (x < -125.0f)
		return 0.0f;
	int i = (int)(x + (x >= 0.0f ? 0.5f : -0.5f));
	float y = (x - (float)i) * 0.69314718f;
	float p = 1.0f + y * (1.0f + y * (0.5f + y * (0.16666667f + y * (0.04166667f + y * 0.00833333f))));
	union { float f; int32_t i; } u;
	u.f = p;
	u.i += i * (1 << 23);
	return u.f;
}
static float flog2(float x)
{
	union { float f; int32_t i; } u;
	u.f = x;
	float e = (float)(((u.i >> 23) & 255) - 128);
	u.i = (u.i & 0x007FFFFF) | 0x3F800000;
	float m = u.f;
	return e + (-0.34484843f * m + 2.02466578f) * m - 0.67487759f;
}
static void clear32(void *p, uint32_t n)
{
	volatile uint32_t *w = (volatile uint32_t *)p;
	for (n >>= 2; n; n--)
		*w++ = 0u;
}
static float mtof(float m) { return 440.0f * fexp2((m - 69.0f) * (1.0f / 12.0f)); }
static inline float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static inline float dcoef_calc(float t, float dt) { return fexp2(-9.9658f * dt / t); }
static inline int16_t to16(float x)
{
	x *= 16384.0f;
#if defined(__ARM_ARCH) && defined(__ARM_FEATURE_SAT)
	return (int16_t)__builtin_arm_ssat((int32_t)x, 16);
#else
	return (int16_t)(x > 32767.0f ? 32767.0f : x < -32767.0f ? -32767.0f : x);
#endif
}
static inline float from16(int16_t v) { return (float)v * (1.0f / 16384.0f); }
static struct { uint8_t space[8]; float g[8]; } P;
static struct { uint8_t head; } pf;
static struct { uint8_t type, amt, post; } dist;
static float room_x = 1.0f, echo_x = 1.0f, freeze_in = 1.0f, sp_duck = 1.0f;
static int tp_hold, w_pingpong = 1, chord_pc[4], scale_n, scale_pc[12], root_pc;
static uint8_t rv_hold;
static int8_t room_lock = -1;
static void dist_block(float *x, uint32_t n, int path) { (void)x; (void)n; (void)path; }
static void reverse_block(float *a, float *b, uint32_t n) { (void)a; (void)b; (void)n; }
static void haze_write(const float *a, const float *b, uint32_t n) { (void)a; (void)b; (void)n; }
#include "../glag/glag_space.h"
#include "lt_gspace.h"
void gs_init(const float *sin4096)
{
	for (int i = 0; i < 4096; i++)
		SIN[i] = sin4096[i];
	SIN[4096] = SIN[0];
	P.space[GL_SP_REVERB] = GR_CHAMBER;
	P.space[GL_SP_ECHO] = 0;
	P.g[GP_DELAY] = P.g[GP_REVERB] = 0.5f;
	tape_derive(120.0f, 0.5f, 0);
	space_init();
	memset(sp_lp, 0, sizeof sp_lp);
	space_settle();
}
/* the harbor's echo (0..1), its room (0..1), its tempo, the echo's length (glag_engine.h), which room (gl_reverb) */
void gs_set(float d, float r, float bpm, int echo, int room)
{
	P.g[GP_DELAY] = d;
	P.g[GP_REVERB] = r;
	P.space[GL_SP_ECHO] = (uint8_t)echo;
	P.space[GL_SP_REVERB] = (uint8_t)room;
}
void gs_rooms(float size, float tail, float level) { gl_rooms(size, tail, level); }
void gs_ms(float bpm)
{
	space_derive(bpm);
	space_control(0.001f, 0);
}
void gs_settle(void) { space_settle(); }
void gs_empty(int echo, int room)
{
	if (echo) {
		memset(tape, 0, sizeof tape);
		memset(sp_lp, 0, sizeof sp_lp);
		tp.acc = tp.lp = tp.hp = tp.l0 = tp.r0 = tp.l1 = tp.r1 = 0.0f;
	}
	if (room) {
		rv_layout(P.space[GL_SP_REVERB] % GR_ALL);
		rv_derive(P.g[GP_REVERB]);
		rv.fade = 1.0f;
	}
}
/* the echo's two heads, as loud as they go into the mix */
void gs_echo(const float *e, float *l, float *r)
{
	float x[24];
	tb4(x, e, 0.5f, sp_lp, 24);
	tape_block(x, l, r, 24);
	tb4(l, l, 1.0f, sp_lp + 4, 24);
	tb4(r, r, 1.0f, sp_lp + 8, 24);
}
float gs_emix(void) { return tp.mix; }
/* v: what is sent to it, and a quarter of the echo's two (space_block) */
void gs_room(float *v, float *l, float *r)
{
	rv_block(v, l, r);
	const float f = rv.fade;
	if (f != 1.0f)
		for (int i = 0; i < 24; i++) {
			l[i] *= f;
			r[i] *= f;
		}
}
/* for what follows the dials: the echo's length and its second head's in ms, what comes round again, how long the room rings (s) */
void gs_tail(float *t)
{
	t[0] = tp.len * (1000.0f / TAPE_SR);
	t[1] = (w_pingpong ? 0.5f : 0.75f) * t[0];
	t[2] = tp.fb;
	t[3] = tp.mix;
	t[4] = rv.rt;
}

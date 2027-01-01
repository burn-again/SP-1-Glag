/* SPDX-License-Identifier: MIT
 * What our own players take on a Cortex-M4F (../../bench/host/dev_rows.py): each at work on its own, 2 ms at a time. tag: which one */
#include <stdint.h>
volatile uint32_t mark; volatile int32_t tag, units;
#define LAB_RAIN
#define LAB_NOTAP
#define LAB_TIGHT
#define tk tight_kit_
#include "../../bench/lab.c"
#undef tk
#define NL 10
#include "../own.h"
#include "../meld.h"
static struct { float to, g, l, r, ech, rom, pan, far, snd, low, hp[2]; } ol_[NL];
static float bo[4][N];
#include "mix.h"
static float x[N], y[N];
#define AT_(t, n, body) { tag = (t); for (int i_ = 0; i_ < (n); i_++) { mark = 1; body; mark = 2; mark = 4; } }
int main(void)
{
	lab_init(); q_clear(); own_clear(); for (int i = 0; i < 4; i++) oap[i] = 0.6f; ol_[0].to = 1; ol_[0].ech = ol_[0].rom = 0.3f;
	for (int h = 0; h < 2; h++) { ac[0].hollow = h; acp[0].cut = 0.4f; acp[0].res = 0.6f; acp[0].dep = 0.5f; acp[0].dec = 0.4f; acp[0].acc = 1; ac_on(0, 45, 0.9f, 0.3f); AT_(1 + h, 60, ac_run(0, x)) }
	okused[0] = 1; for (int i = 0; i < 6; i++) nz_[i] = 0;
	for (int k = 0; k < 4; k++) { ZERO(th_); ZERO(pf_); for (int i = 0; i < k; i++) th_[i].e = 1, th_[i].k = 0.999f, th_[i].y = 1, th_[i].c = 0.02f, th_[i].cb = 0.02f; AT_(3 + k, 12, ok_run()) }
	for (int k = 0; k < 4; k++) { ZERO(th_); ZERO(pf_); for (int i = 0; i < k; i++) pf_[i].e = 1, pf_[i].k = 0.999f, pf_[i].hi = 0.3f, pf_[i].lo = 0.05f; AT_(7 + k, 12, nzok = 0; ok_run()) }
	for (int a = 0; a < 4; a++) { ZERO(oa); ZERO(mu); shv.own = 1; if (!a) shove_(0.5f, 1, 0); for (int i = 0; i < 40; i++) { nzok = 0; OA_[a](); } AT_(11 + a, 200, nzok = 0; OA_[a]()) }
	for (int k = 0; k < 6; k++) { ZERO(me_); mep[3][0] = 0.6f; mep[3][1] = 0.4f; mep[3][2] = 0.99f; mep[3][3] = 0.5f; me_on(3, k, 57, 0.8f, 9); AT_(50 + k, 200, nzok = 1; meused[3] = 1; me_run(0)) }
	for (int i = 0; i < NH; i++) hear[i] = 0.1f * (i % 7 - 3); meld_clear(); for (int i = 0; i < 4; i++) oap[i] = 0.5f; for (int i = 0; i < 300; i++) oa_strings(); AT_(56, 100, oa_strings()) for (int i = 0; i < 20; i++) oa_vocoder(); AT_(57, 100, oa_vocoder())
	AT_(15, 12, hbs = 1; mixh_(0, x, y)) AT_(17, 12, mixk_(0, x)) AT_(18, 12, hbs = 1; half_up()) ol_[0].low = 0.4f; AT_(16, 12, mixh_(0, x, y))
	stepms = 150; G.root = 45; for (int m = 21; m < 23; m++) for (int k = 0; k < 4; k++) { wear_: G.mod[VOX] = m; clear(); for (int q = 0; q < 4; q++) P[VOX][q] = DEF[VOX][m][q]; EC[0].a = 1; EC[0].d = 0; EC[0].s = 1; EC[0].r = -0.01f; EC[0].gate = 9; use(0); dur_ = 9; for (int i = 0; i < k; i++) VT[m].play(50 + 5 * i, 0.8f); for (int i = 0; i < 20; i++) { ZERO(BU); VT[m].run(P[VOX]); } AT_(20 + (m - 21) * 4 + k, 24, VT[m].run(P[VOX])) }
	for (int q = 0; q < 4; q++) P[HIT][q] = 0.45f; for (int j = 0; j < 4; j++) HT[6].play(j, 0.8f, 0); AT_(30, 24, HT[6].run(P[HIT]))
	for (int a = 7; a < 10; a++) { for (int q = 0; q < 4; q++) P[AIR][q] = 0.5f; for (int i = 0; i < 60; i++) { newstep = i % 6 == 0; AT[a].run(P[AIR]); } AT_(24 + a, 60, newstep = i_ % 6 == 0; AT[a].run(P[AIR])) }
	for (int i = 0; i < N; i++) x[i] = y[i] = 0.2f * (i % 12 - 6); const float p[4] = {0.5f, 0.5f, 0.4f, 0.5f}; AT_(40, 20, oc_run(x, y, p)) newstep = 1; AT_(41, 20, sf_run(x, y, p)) { float a[N], b[N]; oe_on(); AT_(42, 20, oe_run(x, a, b, p, 1)) AT_(43, 20, xr_run(x, a, b, p)) }
	mark = 3; for (;;) ;
}
extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
static void reset(void) { uint32_t *s = &_sidata, *d = &_sdata; while (d < &_edata) *d++ = *s++; for (d = &_sbss; d < &_ebss;) *d++ = 0; main(); }
__attribute__((used, section(".vectors"))) const void *vectors[2] = {&_estack, (void *)reset};

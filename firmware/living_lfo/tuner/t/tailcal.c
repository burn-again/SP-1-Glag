/* what Glag's reverb gives back: a tenth of a second of noise into it, the energy of what comes out over what went in, and how long it rings, to set TT_RV: cc ... t/tailcal.c && build/tailcal */
#include "../lq_glag.c"
#include <math.h>
#include <stdio.h>
int main(void)
{
	static gl_patch p;
	for (int kind = 0; kind < 4; kind++) for (int k = 0; k < 4; k++) {
		const float rvv = 0.15f + 0.25f * (float)k;
		gl_init(1); gl_rv_fixed(1); gl_out_fixed(1);
		p.g[GP_REVERB] = rvv; p.space[GL_SP_REVERB] = (uint8_t)kind; gl_post_patch(&p);
		int16_t b[96]; for (int i = 0; i < 1500; i++) gl_render(b, 48, 0.0f);
		unsigned rn = 1; double in = 0, o[8] = {0}, all = 0, B[5][8] = {{0}}, in5[5] = {0}, al5[5] = {0}; float z[2][4] = {{0}}, zi[4] = {0};
		for (int ms = 0; ms < 8000; ms++) {
			float E[24] = {0}, V[24] = {0}, L[24] = {0}, R[24] = {0};
			for (int i = 0; i < 24 && ms < 100; i++) { rn = rn * 1664525u + 1013904223u; V[i] = 0.1f * (float)(int)rn / 2147483648.0f; in += V[i] * V[i]; }
			for (int i = 0; i < 24; i++) { float was = 0; for (int b = 0; b < 5; b++) { float y; if (b < 4) { zi[b] += TT_K[b] * (V[i] - zi[b]); y = zi[b] - was; was = zi[b]; } else y = V[i] - was; in5[b] += y * y; } }
			space_block(E, V, L, R, 1); double e = 0; for (int i = 0; i < 24; i++) e += L[i] * L[i] + R[i] * R[i]; all += e; for (int i = 0; i < 24; i++) for (int j = 0; j < 2; j++) { const float x = j ? R[i] : L[i]; float was = 0; for (int b = 0; b < 5; b++) { float y; if (b < 4) { z[j][b] += TT_K[b] * (x - z[j][b]); y = z[j][b] - was; was = z[j][b]; } else y = x - was; B[b][ms / 1000] += y * y; al5[b] += y * y; } } o[ms / 1000] += e;
		}
		const float dec = clampf(0.75f + 0.22f * rv.last_rv, 0.0f, 0.975f), rt = 3.0f * 0.725f / (-4.0f * flog2(dec) * 0.30103f) * rv.d->rt_k;
		printf("%-8s %.2f said %5.2f s;", GL_REVERB_NAME[kind], rvv, rt);
		for (int b = 0; b < 5; b++) { const double r = 60 / (10 * log10(B[b][0] / B[b][2]) / 2), keep = pow(10, -0.006 / r); printf("  %5.2f s (x%.2f) TT_RV %.5f", r, r / rt, al5[b] / in5[b] / 0.25 * (1 - keep)); }
		puts("");
	}
}

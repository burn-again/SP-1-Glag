/* SPDX-License-Identifier: MIT
 * What each of the four sounds goes through on its own: a low cut, a brightness, a character, and for the drums and the air a shape.
 * B: 0 the voice, 1 its answer, 2 the drums, 3 the air. */
enum { K_LEV, K_LOW, K_BRI, K_AMT, K_COL, K_ECHO, K_ROOM, K_A, K_B, NK };
static float SS[4][NK], ST_[4][NK];
static struct { svs lo[2], hi[2]; float d[2], hc, hold[2], l1[2], env, gate, tide, ph, ph2, pa, pb, dac, dcs, vca, vt; u32 rp, reg; svs f[2]; int quiet; } str_[4];
#ifdef CX_DEVICE                         /* (only the two voices have a comb) */
#define NSDL 2
#else
#define NSDL 4
#endif
static int16_t sdl[NSDL][1024]; static int sdw, bri_[4];                /* bri_: a drum moves its brightness, so the filter stays in */
#ifdef CX_DEVICE
static int strip_one;
#endif
static void strip(int b, float *l, float *r)
{
	const float *s = SS[b]; const int kind = G.ck[b]; float *c[2] = {l, r};
#ifdef CX_DEVICE                         /* (one speaker: the middle alone, and in two only where its character makes two of it) */
	const int both = strip_one && !(kind > 2 && kind < 8 && s[K_AMT] > 0.004f) ? 1 : 2;
	if (strip_one) for (int i = 0; i < N; i++) l[i] = (l[i] + r[i]) * 0.5f;
	if (strip_one && both == 2) for (int i = 0; i < N; i++) r[i] = l[i];
#else
	enum { both = 2 };
#endif
	float pk = 0; for (int i = 0; i < N; i += 3) { const float a = ab(l[i]) + ab(both > 1 ? r[i] : l[i]); if (a > pk) pk = a; }
	if (pk < 1e-5f) { if (++str_[b].quiet > 700) return; } else str_[b].quiet = 0;
	str_[b].env += (pk - str_[b].env) * (pk > str_[b].env ? 0.6f : 0.02f);
	const float a = s[K_AMT], q = s[K_COL];
	if (kind && a > 0.004f) switch (kind) {
	case 1: { const float d = 1 + 7 * a, g = 1 / (1 + 2.3f * a), k = 0.12f + 0.85f * q * q; for (int j = 0; j < both; j++) { float z = str_[b].l1[j]; for (int i = 0; i < N; i++) { const float x = c[j][i] * d + 0.12f * a, y = soft(x) * 1.2f; z += (y - z) * k; c[j][i] = mix(c[j][i], z * g, cl(a * 3, 0, 1)); } str_[b].l1[j] = z; } break; }      /* warm: driven, and its top rolled off */
	case 2: { const float e = str_[b].env * 0.55f + 0.004f, ie = 1 / e, d = (0.30f + 1.5f * a) * 0.25f, bi = 0.30f * q * a, w = cl(a * 3, 0, 1); str_[b].dac += (sin_u(tu(1 + bi)) - str_[b].dac) * 0.1f; const float dc = str_[b].dac; for (int j = 0; j < both; j++) for (int i = 0; i < N; i++) { const float x = cl(c[j][i] * ie, -2, 2); c[j][i] = mix(c[j][i], (sin_u((u32)(int32_t)((x * d + bi) * 1073741824.0f) * 4u) - dc) * e * 0.8f, w); } break; }   /* folded back on itself, as far at any loudness */
	case 3: { const float hold = 1 + a * a * 26, st = ex2(10 - 8.2f * q * cl(a * 1.6f, 0, 1)), is = 1 / st; for (int i = 0; i < N; i++) { if ((str_[b].hc += 1) >= hold) { str_[b].hc -= hold; for (int j = 0; j < both; j++) str_[b].hold[j] = (float)(int)(c[j][i] * st + (c[j][i] > 0 ? 0.5f : -0.5f)) * is; } l[i] = str_[b].hold[0]; r[i] = str_[b].hold[1]; } break; }   /* crushed */
	case 4: { const float e = str_[b].env * 0.6f + 0.004f, ie = 127 / e, oe = e / 127; const int m = 1 << (2 + (int)(q * 4.99f)); const int on = ((stepn * 5 + (stepn >> 2) * 3) & 7) < 1 + (int)(a * 7.99f); for (int i = 0; i < N; i++) { str_[b].dcs += ((on ? cl(a * 1.6f, 0, 1) : 0) - str_[b].dcs) * 0.02f; for (int j = 0; j < both; j++) { const int v = (int)cl(c[j][i] * ie, -127, 127) + 128; c[j][i] = mix(c[j][i], ((v ^ m) - 128) * oe, str_[b].dcs); } } break; }     /* one bit of every sample turned over, in time */
	case 5: { const float hz = mtof(G.root + 12) * (q < 0.5f ? 0.03f + q * 1.94f : 1 + (int)((q - 0.5f) * 11.9f) * 0.5f); const u32 inc = inc_hz(hz); u32 p = str_[b].rp; for (int i = 0; i < N; i++) { const float w = 1 - a + a * sin_u(p) * 1.35f; p += inc; l[i] *= w; r[i] *= w; } str_[b].rp = p; break; }      /* ring */
	case 6: case 7: {
		int16_t *D = sdl[b]; const int w0 = sdw;
		if (kind == 6) { str_[b].ph += DT * mix(0.35f, 5.5f, q * q); if (str_[b].ph > 1) str_[b].ph -= 1; str_[b].ph2 += DT * 0.23f; if (str_[b].ph2 > 1) str_[b].ph2 -= 1; const float dep = a * a * mix(330, 26, q), t0 = 40 + dep * (1 + sin_u(tu(str_[b].ph)) * 0.8f + 0.2f * sin_u(tu(str_[b].ph2))), t1 = 40 + dep * (1 + sin_u(tu(str_[b].ph) + 0x30000000u) * 0.8f + 0.2f * sin_u(tu(str_[b].ph2))), d0 = (t0 - str_[b].pa) / N, d1 = (t1 - str_[b].pb) / N, wet = cl(a * 4, 0, 1) * mix(1, 0.55f, q);
			for (int i = 0; i < N; i++) { D[(w0 + i) & 1023] = (int16_t)(cl((l[i] + r[i]) * 0.5f, -1.9f, 1.9f) * 17000); str_[b].pa += d0; str_[b].pb += d1; float x = str_[b].pa; int k = (int)x; float f = x - k; const float y0 = (D[(w0 + i - k) & 1023] * (1 - f) + D[(w0 + i - k - 1) & 1023] * f) * (1 / 17000.0f); x = str_[b].pb; k = (int)x; f = x - k; const float y1 = (D[(w0 + i - k) & 1023] * (1 - f) + D[(w0 + i - k - 1) & 1023] * f) * (1 / 17000.0f); l[i] += (y0 - l[i]) * wet; r[i] += (y1 - r[i]) * wet; } }      /* wobble: a worn tape, or a chorus */
		else { float hz = mtof(G.root) * ex2((int)(q * 3.99f)); while (hz < 26) hz *= 2; const int k = (int)(SR / hz); const float fb = 0.55f + 0.42f * a, dk = 0.75f - 0.35f * q; float z = str_[b].l1[0]; for (int i = 0; i < N; i++) { const float in = (l[i] + r[i]) * 0.5f, x = D[(w0 + i - k) & 1023] * (1 / 17000.0f); z += (x - z) * dk; D[(w0 + i) & 1023] = (int16_t)(soft(in * (1 - 0.6f * a) + z * fb) * 17000); l[i] = l[i] * (1 - 0.5f * a) + z * a * 1.1f; r[i] = r[i] * (1 - 0.5f * a) + z * a * 0.95f; } str_[b].l1[0] = z; }      /* a comb tuned to the key */
		break; }
	case 8: { str_[b].pa += DT * mix(1.2f, 19, q * q); if (str_[b].pa >= 1) { str_[b].pa -= 1; str_[b].pb += 0.381f + 0.21f * str_[b].dac; if (str_[b].pb >= 1) str_[b].pb -= 1; str_[b].reg = (str_[b].reg << 1 | ((str_[b].pb > 0.5f) ^ (str_[b].reg >> 7 & 1))) & 255; str_[b].dac = (str_[b].reg & 7) / 7.0f; } str_[b].dcs += (str_[b].dac - str_[b].dcs) * 0.22f; svc k; sv_set(&k, 5200 * ex2(-a * 5.2f * (1 - str_[b].dcs)), 0.55f); for (int j = 0; j < both; j++) for (int i = 0; i < N; i++) { float bp; const float y = sv_lp(&str_[b].f[j], &k, c[j][i], &bp); c[j][i] = mix(c[j][i], y + bp * 0.35f, cl(a * 3, 0, 1)); } break; }   /* rungler: a shift register works the filter */
	}
	if (s[K_LOW] > 0.012f) { const float f = 22 * ex2(s[K_LOW] * 6.6f), k = 1 - ex2(-f * 9.0647f / SR); for (int j = 0; j < both; j++) { float z = str_[b].d[j]; svs *h = &str_[b].hi[j]; float z2 = h->a; for (int i = 0; i < N; i++) { z += (c[j][i] - z) * k; const float y = c[j][i] - z; z2 += (y - z2) * k; c[j][i] = y - z2; } str_[b].d[j] = z; h->a = z2; } }
	if (s[K_BRI] < 0.988f || bri_[b]) { svc k; sv_set(&k, 110 * ex2(s[K_BRI] * 6.3f), 1.25f); for (int j = 0; j < both; j++) for (int i = 0; i < N; i++) c[j][i] = sv_lp(&str_[b].lo[j], &k, c[j][i], 0); }
	if (b == 2 && (s[K_A] > 0.01f || s[K_B] < 0.99f)) {      /* the drums' shape: each hit swells in, and is let go */
		const float up = 48.0f / (SR * 0.002f * ex2(s[K_A] * 8)), T = 0.03f * ex2(s[K_B] * 6.5f), dn = ex2(-9.966f * DT / T); if (str_[b].gate > 0) { str_[b].vt += up; if (str_[b].vt >= 1) { str_[b].vt = 1; str_[b].gate = 0; } } else str_[b].vt *= s[K_B] < 0.99f ? dn : 1;
		const float d = (str_[b].vt - str_[b].vca) / N; for (int i = 0; i < N; i++) { str_[b].vca += d; l[i] *= str_[b].vca; if (both > 1) r[i] *= str_[b].vca; }
	}
	if (b == 3 && s[K_A] > 0.01f) {      /* the air's tide: it comes and goes */
		str_[b].tide += DT * 0.012f * ex2(s[K_B] * 6); if (str_[b].tide > 1) str_[b].tide -= 1; const float w = 0.5f + 0.5f * sin_u(tu(str_[b].tide)), g = 1 - s[K_A] * (1 - w * w), d = (g - str_[b].vca) / N; for (int i = 0; i < N; i++) { str_[b].vca += d; l[i] *= str_[b].vca; if (both > 1) r[i] *= str_[b].vca; }
	} else if (b == 3) str_[b].vca = 1;
#ifdef CX_DEVICE
	if (strip_one && both == 2) for (int i = 0; i < N; i++) l[i] = (l[i] + r[i]) * 0.5f;
#endif
}
static void strip_strike(void) { str_[2].gate = 1; if (SS[2][K_A] > 0.01f) str_[2].vt *= 0.25f; }

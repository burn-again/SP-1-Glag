/* SPDX-License-Identifier: MIT
 * What side C's players are given (sidec_rules.c), from the beginning of a piece: rules H STOP SECONDS. host/rules.py compares it. */
#include <stdio.h>
#include <stdlib.h>
#include "sidec_rules.h"
static int set;
static uint32_t many(void)
{
	uint32_t x = 0, b;
	int n = 0;
	do {
		b = (uint32_t)rules_byte(set);
		x |= (b & 127u) << n;
		n += 7;
	} while (b & 128u);
	return x;
}
static uint32_t two(void) { const uint32_t a = (uint32_t)rules_byte(set); return a | (uint32_t)rules_byte(set) << 8; }
int main(int c, char **v)
{
	const int h = atoi(v[1]), stop = atoi(v[2]), T = atoi(v[3]) * 1000;
	unsigned bytes = 0, moves = 0, late = 0;
	(void)c;
	rules_ask(set, h, stop);
	while (!rules_ready(set) && sidec_compose())
		;
	fprintf(stderr, "%d: ready with %u ms, first bar %u", h, rules_upto(set), rules_first_bar(set));
	for (int t = 0; t < T; t++) {
		if (t % 8 == 0)
			while (sidec_compose())
				;
		late += (uint32_t)t >= rules_upto(set);
		while (rules_due(set, (uint32_t)t)) {
			const int b = rules_byte(set), x = b & 31;
			bytes += 3;
			switch (b >> 5) {
			case R_NOTE: {
				const int k = rules_byte(set), l = rules_byte(set), no = rules_byte(set);
				const int w = (int)many(), ms = (int)many();
				printf("N %d %d %d %d %d %d\n", t + w, x, k, l, ms, no);
				bytes += 6;
				break;
			}
			case R_LET: printf("L %d %d %d\n", t, x, rules_byte(set)); break;
			case R_HIT: printf("D %d %d %u\n", t, x, two()); bytes += 2; break;
			case R_CHORD: {
				int n = rules_byte(set);
				const int l = rules_byte(set);
				printf("C %d %d %d", t, x, l);
				bytes += 2 + (unsigned)n;
				while (n--)
					printf(" %d", rules_byte(set));
				printf("\n");
				break;
			}
			case R_KNOCK: { const unsigned hz = two(); printf("K %d %u %u\n", t, hz, two()); break; }
			case R_MOVE: case R_SET: { const float y = (float)two() / 65535.0f; printf("M %d %d %.4f\n", t, x, (double)(SPAN[x].lo + y * SPAN[x].by)); bytes += 2; moves++; break; }
			default:
				if (x == 2) {
					union { float f; uint8_t b[4]; } u;
					const int st = (int8_t)rules_byte(set);
					for (int i = 0; i < 4; i++)
						u.b[i] = (uint8_t)rules_byte(set);
					printf("T %d %d %.4f\n", t, st, (double)u.f);
				} else
					printf("%c %d %d\n", x > 15 ? 'E' : x ? 'B' : 'c', t, x & 15);
			}
		}
	}
	fprintf(stderr, "; %.0f bytes a second, %.1f moves; late %u\n", 1000.0 * bytes / T, 1000.0 * moves / T, late);
	return 0;
}

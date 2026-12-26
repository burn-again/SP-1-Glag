/* shed A OF: how many layers v23's governor keeps silent, by harbor and stop, tick by tick for 40 s: runs of "number:ticks" (lt_shed.py makes lt_shed.h of it) */
#include "duo.h"
int main(int c, char **v)
{
	for (int i = atoi(v[1]); i < 112; i += atoi(v[2])) {
		const int h = i / 7, k = i % 7 - 3;
		int was = -1, run = 0;
		lt_look = 0;
		lw_time_set(exp2f((float)k)); lc_init(7u + (unsigned)h);
		printf("%d %d", h, k);
		for (int t = 0; t < 4600; t++) {
			at(h);
			if (t == 600) lt_look = 1;
			for (int j = 0; j < 8; j++) lt_sheds[j] = 0;
			lc_tick();
			if (t < 600) continue;
			int n = 0;
			for (int j = 0; j < 8; j++) n = lt_sheds[j] > 0 ? j : n;
			if (n != was) { if (run) printf(" %d:%d", was, run); was = n; run = 0; }
			run++;
		}
		printf(" %d:%d\n", was, run);
	}
	return 0;
}

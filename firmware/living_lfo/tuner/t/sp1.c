/* the SP-1's side C on a computer: harbor h turned over to, and its samples from there on to stdout (t/sp1.js) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "quadrants.h"
#include "qd_core.h"
int main(int c, char **v)
{
	const int h = atoi(v[1]), sec = atoi(v[2]);
	static int16_t b[192];
	int on = -1;
	qd_init(3);
	for (int i = 0; i < 4; i++)
		qd_fader(i, h >> (3 - i) & 1 ? 1.0f : 0.0f);
	for (int i = 0; i < 4; i++)
		qd_render(b, 96, 1.0f);
	qd_play(1);
	for (int i = 0; i < 50; i++)
		qd_render(b, 96, 1.0f);
	qd_rock(3);
	for (int i = 0; on < 0 || i < on + 500 * sec; i++) {
		qd_render(b, 96, 1.0f);
		if (on < 0 && sidec.on)
			on = i;
		if (on >= 0)
			fwrite(b, 2, 192, stdout);
	}
	return c < 3;
}

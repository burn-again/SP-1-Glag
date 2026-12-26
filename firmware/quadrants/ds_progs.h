/* SPDX-License-Identifier: MIT
 * The descents' chords (descents.c), after Glag's own (its progressions 1 to 78): chords only, no memory to speak of. */
/* 79 the lamp, eight bars: i(add9), bVImaj9(#11), iv m9, V suspended; i m9, bIIImaj9, ii half-diminished, V7(b9) */
static const prog_step PG_D_LAMP[] = {
	{0, 3, {0, 3, 7}, C9, 1}, {8, 4, {0, 4, 7, 11}, C9 | CS11, 1}, {5, 4, {0, 3, 7, 10}, C9, 1}, {7, 4, {0, 5, 7, 10}, C9, 1},
	{0, 4, {0, 3, 7, 10}, C9, 1}, {3, 4, {0, 4, 7, 11}, C9, 1}, {2, 4, {0, 3, 6, 10}, 0, 1}, {7, 4, {0, 4, 7, 10}, CB9, 1}};
#define DS_PROGS {PG_D_LAMP, 8}

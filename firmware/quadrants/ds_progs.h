/* SPDX-License-Identifier: MIT
 * The descents' chords (descents.c), after Glag's own (its progressions 1 to 78): chords only, no memory to speak of.
 * A pivot is two chords, two bars each, named from the key being left; the second is the V7(b9) of the
 * key it lands in. */
/* 79 out of a Phrygian key into the minor a fourth up: i11, then its major as V7(b9) */
static const prog_step PG_DP_PHRY[] = {{0, 4, {0, 3, 7, 10}, C11, 2}, {0, 4, {0, 4, 7, 10}, CB9, 2}};
/* 80 out of Dorian into the minor a fifth up: iv m9 of it, V7(b9) */
static const prog_step PG_DP_DOR[] = {{0, 4, {0, 3, 7, 10}, C9, 2}, {2, 4, {0, 4, 7, 10}, CB9, 2}};
/* 81 out of a minor key into the minor on its flat sixth, as Bohren turn a page: bVImaj9, bIII7(b9) */
static const prog_step PG_DP_PAGE[] = {{8, 4, {0, 4, 7, 11}, C9, 2}, {3, 4, {0, 4, 7, 10}, CB9, 2}};
/* 82 the bowed drift: i m9, bVImaj9(#11), iv m9, v m11 */
static const prog_step PG_D_BOWED[] = {
	{0, 4, {0, 3, 7, 10}, C9, 2}, {8, 4, {0, 4, 7, 11}, C9 | CS11, 2}, {5, 4, {0, 3, 7, 10}, C9, 2}, {7, 4, {0, 3, 7, 10}, C11, 2}};
/* 83 the lamp, eight bars: i(add9), bVImaj9(#11), iv m9, V suspended; i m9, bIIImaj9, ii half-diminished, V7(b9) */
static const prog_step PG_D_LAMP[] = {
	{0, 3, {0, 3, 7}, C9, 1}, {8, 4, {0, 4, 7, 11}, C9 | CS11, 1}, {5, 4, {0, 3, 7, 10}, C9, 1}, {7, 4, {0, 5, 7, 10}, C9, 1},
	{0, 4, {0, 3, 7, 10}, C9, 1}, {3, 4, {0, 4, 7, 11}, C9, 1}, {2, 4, {0, 3, 6, 10}, 0, 1}, {7, 4, {0, 4, 7, 10}, CB9, 1}};
/* 84 dub's two chords: i m9, iv m9 */
static const prog_step PG_D_DUB[] = {{0, 4, {0, 3, 7, 10}, C9, 2}, {5, 4, {0, 3, 7, 10}, C9, 2}};
/* 85 Bohren's all-minor chords (4), two bars each */
static const prog_step PG_D_DOOM[] = {
	{0, 3, {0, 3, 7}, C9, 2}, {8, 3, {0, 3, 7}, C9, 2}, {5, 4, {0, 3, 7, 10}, C9, 2}, {7, 3, {0, 3, 7}, C9 | C11, 2}};
#define DS_PROGS {PG_DP_PHRY, 2}, {PG_DP_DOR, 2}, {PG_DP_PAGE, 2}, {PG_D_BOWED, 4}, {PG_D_LAMP, 8}, {PG_D_DUB, 2}, {PG_D_DOOM, 4}

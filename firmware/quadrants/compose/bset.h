/* SPDX-License-Identifier: MIT
 * The Sound bench's players as its starred settings have them: the part, its four faders, its envelope (attack, fall, level, fade, longest),
 * its character (kind, amount, color) and its brightness. */
typedef struct { signed char mod; float p[4], e[5]; signed char ck; float amt, col, bri; } bvoice;
static const bvoice BV_[] = {
	{14, {0.41f, 0.287f, 0.236f, 0.086f}, {0.003f, 5, 0, 0.5f, 3}, 2, 0.204f, 0.719f, 0.769f},           /* 600 felt piano */
	{10, {0.4f, 0, 0.15f, 0.25f}, {0.07f, 2.8f, 0, 0.6f, 4}, 0, 0, 0.5f, 0.711f},                        /* 601 glow */
	{9, {0, 0, 1, 0.69f}, {0.002f, 1.062f, 0, 0.02f, 0.05f}, 7, 1, 0, 1},                                /* 602 rungler, combed */
	{1, {0, 0, 0, 0}, {0.002f, 0.212f, 0.454f, 0.3f, 4}, 7, 0.284f, 0.792f, 1},                          /* 603 pluck */
	{18, {0.051f, 0.301f, 0.66f, 1}, {0.005f, 12, 0.34f, 8, 6.521f}, 0, 0, 0.5f, 0.30f},                 /* 604 nylon, dark (0.072 there, under the bench's own room) */
	{1, {0, 1, 0, 0}, {0.002f, 12, 0, 0.3f, 4}, 7, 0.233f, 0.031f, 1},                                   /* 605 pluck, scattered */
	{18, {0.336f, 0.707f, 0.477f, 0}, {0.002f, 8, 0, 0.35f, 4}, 0, 0, 0.5f, 1},                          /* 606 nylon */
	{9, {0.35f, 0.4f, 0.35f, 0.25f}, {0.006f, 1.4f, 0.25f, 0.4f, 0.7f}, 6, 0.889f, 0.174f, 1},           /* 607 rungler, wobbling */
	{7, {0.35f, 0.1f, 0.15f, 0.4f}, {0.11f, 2.2f, 0.2f, 0.65f, 1.4f}, 0, 0, 0.5f, 1},                    /* 608 ribbon */
	{13, {0.3f, 0.3f, 0.4f, 0.3f}, {0.035f, 0.1f, 0.251f, 8, 3}, 6, 0.889f, 0.174f, 1},                  /* 609 electric piano */
	{6, {0.1f, 0.6f, 0.55f, 0.45f}, {0.004f, 1.9f, 0, 0.4f, 4}, 0, 0, 0.5f, 1},                          /* 610 two sines */
};
#define NBV ((int)(sizeof BV_ / sizeof BV_[0]))
typedef struct { signed char mod, dl[4]; float p[4]; signed char ck; float amt, col, bri; } bhits;
static const bhits BH_[] = {
	{5, {5, 22, 29, 37}, {0.43f, 0.393f, 0.409f, 0.256f}, 0, 0, 0.5f, 0.682f},      /* 500 felt */
	{5, {6, 17, 26, 27}, {0.466f, 0.296f, 0.505f, 0.102f}, 0, 0, 0.5f, 1},          /* 501 heavy dub */
	{3, {0, 0, 0, 0}, {0.051f, 0.086f, 1, 0.186f}, 4, 0.358f, 0.927f, 0.35f},       /* 502 crumbs */
	{5, {4, 22, 29, 37}, {0.405f, 0.336f, 0.471f, 0.279f}, 0, 0, 0.5f, 1},          /* 503 felt and brush */
	{5, {5, 21, 28, 37}, {0.5f, 0.4f, 0.5f, 0.2f}, 0, 0, 0.5f, 1},                  /* 504 brush sweep */
	{2, {0, 0, 0, 0}, {0.45f, 0.45f, 0.4f, 0.35f}, 0, 0, 0.5f, 1},                  /* 505 shrapnel */
	{1, {0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0.5f, 1},                                 /* 506 plain drums */
	{4, {0, 0, 0, 0}, {0.45f, 0.45f, 0.4f, 0.35f}, 0, 0, 0.5f, 1},                  /* 507 lake ice */
	{5, {4, 20, 28, 21}, {0.5f, 0.4f, 0.5f, 0.2f}, 0, 0, 0.5f, 1},                  /* 508 brushes */
	{5, {9, 12, 25, 11}, {0.5f, 0.4f, 0.5f, 0.2f}, 0, 0, 0.5f, 1},                  /* 509 rungler */
	{5, {3, 15, 25, 32}, {0.5f, 0.4f, 0.5f, 0.2f}, 0, 0, 0.5f, 1},                  /* 510 clean machine */
	{5, {8, 13, 33, 14}, {0.5f, 0.4f, 0.5f, 0.2f}, 0, 0, 0.5f, 1},                  /* 511 gendy */
	{5, {8, 23, 31, 25}, {0.5f, 0.4f, 0.5f, 0.2f}, 0, 0, 0.5f, 1},                  /* 512 hands (a hat for its skin: no toms) */
	{5, {2, 34, 38, 35}, {0.5f, 0.4f, 0.5f, 0.2f}, 0, 0, 0.5f, 1},                  /* 513 iron and breath */
	{5, {1, 24, 33, 36}, {0.5f, 0.4f, 0.5f, 0.2f}, 0, 0, 0.5f, 1},                  /* 514 water */
	{6, {0, 0, 0, 0}, {0.45f, 0.45f, 0.45f, 0}, 0, 0, 0.5f, 1},                     /* 515 a kit in 44 bytes */
};
#define NBH ((int)(sizeof BH_ / sizeof BH_[0]))
typedef struct { signed char mod; float p[4]; } bair;
static const bair BA_[] = {{4, {0.4f, 0.45f, 0.3f, 0.25f}}, {6, {0.6f, 0.5f, 0.35f, 0.6f}}, {5, {0.45f, 0.35f, 0.6f, 0.45f}}, {1, {0.4f, 0.4f, 0.4f, 0.4f}},
	{7, {0.35f, 0.6f, 0.3f, 0.12f}}, {8, {0.55f, 0.5f, 0.1f, 0.5f}}, {9, {0.45f, 0.55f, 0.2f, 0.3f}}};      /* 700 dissolve, 701 rain, 702 pond, 703 bubbles, 704 drops on the chord, 705 surf, 706 eight strings */
#define NBA ((int)(sizeof BA_ / sizeof BA_[0]))

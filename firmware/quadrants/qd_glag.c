/* SPDX-License-Identifier: MIT
 * Glag (../living_lfo/glag, MIT), as this instrument uses it. The page, the cycle count and the
 * firmware all compile this one file, so an option set here is set in all three and the page
 * can never play something the device does not.
 *
 * GL_KS_FIXED: the harp's and the koto's ringing strings in integers: a third fewer cycles.
 * KS_N: the harp has six strings, not eight; each one ringing costs about 1.1 % of the CPU. */
#define GL_KS_FIXED
#define KS_N 6
#include "../living_lfo/glag/glag_engine.c"

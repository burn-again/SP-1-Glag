/* SPDX-License-Identifier: MIT
 * Part 4, the pads, on Glag channel 3. */
#include "qd_core.h"
static const lane_def NONE[QD_LANES] = {{4, 4, 0, 1, 1, 0, 0.0f, 0.0f, 0, 0, 0}, {4, 4, 0, 1, 1, 0, 0.0f, 0.0f, 0, 0, 0}, {4, 4, 0, 1, 1, 0, 0.0f, 0.0f, 0, 0, 0}};
static void nothing(uint32_t k) { (void)k; }
static void still(float *c) { (void)c; }
const preset_def PAD[QD_PRESETS] = {
	{GV_MARIMBA, 0, 0, 0.5f, 0, 0, NONE, 0, nothing, 0, still},
};

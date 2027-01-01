/* SPDX-License-Identifier: MIT
 * What our own players take, hundredths of the SP-1's processor: each run on its own on the cycle model (own/) */
static const float OC_AC[2] = {1.33f, 1.50f}, OC_MIXH = 0.85f, OC_LOW = 0.3f, OC_UP = 1.7f;      /* (OC_ME: meld.h's six voices, one note of each) an acid voice; a line mixed at 12 kHz; its low cut; the way up to 24, once */
static const float OC_KIT = 2.15f, OC_TH = 0.35f, OC_NZ = 0.45f, OC_PF = 0.9f;                      /* a kit while it rings; a thump; the noise; a puff of it */
static const float OC_AIR[6] = {1.42f, 1.90f, 1.6f, 2.5f, 6.2f, 7.84f}, OC_ME[6] = {1.45f, 1.43f, 1.43f, 2.70f, 1.40f, 3.30f}, OC_FX[3] = {0, 3.1f, 2.8f}, OC_ECHO = 4.9f, OC_ROOM = 4.5f, OC_ON = 0.4f;

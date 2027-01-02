/* SPDX-License-Identifier: MIT
 * Glag (../living_lfo/glag, MIT), as this instrument uses it. The page, the cycle count and the
 * firmware all compile this one file, so an option set here is set in all three and the page
 * can never play something the device does not.
 *
 * GL_KS_FIXED: the harp's and the koto's ringing strings in integers: a third fewer cycles.
 * KS_N: the harp has six strings, not eight; each one ringing costs about 1.1 % of the CPU.
 * GL_RV_FIXED, GL_OUT_FIXED: the Chamber reverb and the last stage (up to 48 kHz, the soft clip)
 * in integers. Glag's own are still here, for qd_light(0).
 * GL_HOST_HITS: the percussion's hits, each with its own note and character; the Kit without the
 * resonators and chorus Glag puts after it.
 * GL_HOST_TEX: the echo's tape and the reverb's output, for the textures to read.
 * GL_HOST_PADS: the pads' attack and release, and each channel's level under the dropouts.
 * GL_HOST_CROSS: City to Noir under this instrument's clock (noir.c).
 * GL_HOST_NAIL: a harp on its way to being a koto (arps.c, the strums that fall).
 * GL_HOST_SIDEC, GL_ROOMS: what side C needs of it (sidec.c), in the firmware only.
 * GL_HOST_SMALL, GL_SIN_FLASH: 42 KB of Glag's RAM back: two blocks of strings and two Kits for its
 * four voices, no table for what nothing here plays (in every firmware); the sine table in flash (with side C).
 * GL_HOST_MONO: one channel for the SP-1's own speaker (in the firmware only).
 * GL_HOT: what runs every ms from RAM (in the firmware only: device/app/hot.ld).
 * GL_NO_REVERSE_RAM: no reverse reverb. It was never on here; the textures have its 32 KB. */
#define GL_KS_FIXED
#define KS_N 6
#define GL_RV_FIXED
#define GL_OUT_FIXED
#define GL_HOST_HITS
#define GL_HOST_TEX
#define GL_HOST_PADS
#ifndef GL_HOST_DESCENTS                /* (the second one has no need of it, and Glag's own brushes: descents.c) */
#define GL_HOST_CROSS
#define GL_HOST_NAIL
#endif
#ifdef QD_SIDEC
#define GL_HOST_SIDEC
#define GL_ROOMS
#define GL_SIN_FLASH
#endif
#if defined(QD_SIDEC) || defined(QD_DEVICE)
#define GL_HOST_SMALL
#endif
#ifdef QD_DEVICE
#define GL_HOST_MONO
#endif
#ifdef QD_HOT
#define GL_HOT __attribute__((noinline, section(".hot.glag")))
#endif
#define GL_NO_REVERSE_RAM
#ifdef GL_HOST_TUNE                      /* (the tuning pages' small instruments: tune_hits.h) */
#define TN_HITS
#define GL_ROOMS
#endif
#include "../living_lfo/glag/glag_engine.c"

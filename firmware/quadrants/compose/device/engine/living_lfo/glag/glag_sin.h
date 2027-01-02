/* SPDX-License-Identifier: MIT
 * The sine table (glag_engine.c, SIN) worked out by the compiler, for a host that would rather
 * read it from flash than give it 16 KB of RAM (GL_SIN_FLASH). The same series, in the same
 * order, as gl_init() writes: number for number the same table. */
#define SN_X(i) ((float)((i) % (TBL / 2)) * (6.2831853f / TBL))
#define SN_Y(i) (SN_X(i) > 1.5707963f ? 3.1415927f - SN_X(i) : SN_X(i))
#define SN_Q(i) (SN_Y(i) * SN_Y(i))
#define SN_S(i) (SN_Y(i) * (1.0f - SN_Q(i) / 6.0f * (1.0f - SN_Q(i) / 20.0f * (1.0f - SN_Q(i) / 42.0f * (1.0f - SN_Q(i) / 72.0f * (1.0f - SN_Q(i) / 110.0f))))))
#define SN_1(i) ((i) % TBL < TBL / 2 ? SN_S(i) : -SN_S(i)),
#define SN_8(i) SN_1(i) SN_1(i + 1) SN_1(i + 2) SN_1(i + 3) SN_1(i + 4) SN_1(i + 5) SN_1(i + 6) SN_1(i + 7)
#define SN_64(i) SN_8(i) SN_8(i + 8) SN_8(i + 16) SN_8(i + 24) SN_8(i + 32) SN_8(i + 40) SN_8(i + 48) SN_8(i + 56)
#define SN_512(i) SN_64(i) SN_64(i + 64) SN_64(i + 128) SN_64(i + 192) SN_64(i + 256) SN_64(i + 320) SN_64(i + 384) SN_64(i + 448)
static const float SIN[TBL + 1] = {
	SN_512(0) SN_512(512) SN_512(1024) SN_512(1536) SN_512(2048) SN_512(2560) SN_512(3072) SN_512(3584) 0.0f};
_Static_assert(TBL == 4096, "the table is written out for 4096 points");

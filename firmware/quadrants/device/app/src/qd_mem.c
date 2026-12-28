/* SPDX-License-Identifier: MIT
 * memset, memcpy and memcmp, four bytes at a time. The C library's here go byte by byte, to be small: clearing and copying blocks of a few KB, as a harbor
 * turns over, took ten times as long. (Built with -fno-builtin and -fno-tree-loop-distribute-patterns, or they would call themselves.) */
#include <stddef.h>
#include <stdint.h>
typedef uint32_t __attribute__((may_alias)) w32;
typedef struct __attribute__((packed, may_alias)) { uint32_t w; } any32;        /* (wherever it lies) */
void *memset(void *d, int c, size_t n)
{
	uint8_t *p = d;
	const uint32_t w = 0x01010101u * (uint8_t)c;
	for (; n && ((uintptr_t)p & 3u); n--)
		*p++ = (uint8_t)c;
	for (; n >= 16u; n -= 16u, p += 16) {
		w32 *q = (w32 *)p;
		q[0] = w;
		q[1] = w;
		q[2] = w;
		q[3] = w;
	}
	for (; n >= 4u; n -= 4u, p += 4)
		*(w32 *)p = w;
	while (n--)
		*p++ = (uint8_t)c;
	return d;
}
void *memcpy(void *restrict d, const void *restrict s, size_t n)
{
	uint8_t *p = d;
	const uint8_t *q = s;
	for (; n && ((uintptr_t)p & 3u); n--)
		*p++ = *q++;
	if (((uintptr_t)q & 3u) == 0u)
		for (; n >= 16u; n -= 16u, p += 16, q += 16) {
			const uint32_t a = ((const w32 *)q)[0], b = ((const w32 *)q)[1], c = ((const w32 *)q)[2], e = ((const w32 *)q)[3];
			((w32 *)p)[0] = a;
			((w32 *)p)[1] = b;
			((w32 *)p)[2] = c;
			((w32 *)p)[3] = e;
		}
	for (; n >= 4u; n -= 4u, p += 4, q += 4)
		*(w32 *)p = ((const any32 *)q)->w;
	while (n--)
		*p++ = *q++;
	return d;
}
int memcmp(const void *a, const void *b, size_t n)
{
	const uint8_t *p = a, *q = b;
	for (; n >= 4u && ((const any32 *)p)->w == ((const any32 *)q)->w; n -= 4u) {
		p += 4;
		q += 4;
	}
	for (; n; n--, p++, q++)
		if (*p != *q)
			return *p - *q;
	return 0;
}

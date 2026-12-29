/* (the C library's, a word at a time, as dev_harness.c has them) */
#include <stddef.h>
#include <stdint.h>
void *memset(void *d, int c, size_t n) { uint8_t *p = d; if (((uintptr_t)p & 3u) == 0) { const uint32_t w = 0x01010101u * (uint8_t)c; for (; n >= 4; n -= 4, p += 4) *(uint32_t *)p = w; } while (n--) *p++ = (uint8_t)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { uint8_t *p = d; const uint8_t *q = s; if ((((uintptr_t)p | (uintptr_t)q) & 3u) == 0) for (; n >= 4; n -= 4, p += 4, q += 4) *(uint32_t *)p = *(const uint32_t *)q; while (n--) *p++ = *q++; return d; }
void *memmove(void *d, const void *s, size_t n) { uint8_t *p = d; const uint8_t *q = s; if (p < q) return memcpy(d, s, n); while (n--) p[n] = q[n]; return d; }
int memcmp(const void *a, const void *b, size_t n) { const uint8_t *p = a, *q = b; for (; n; n--, p++, q++) if (*p != *q) return *p - *q; return 0; }

/* NetHack RP6502 port: insertion sort in place of the C library qsort().
 * qsort() costs about 1.8 KB of RAM-resident code. The arrays NetHack sorts
 * (rooms, loot and spell lists, savefile name lists) are small, so the
 * quadratic cost is harmless. Unlike qsort() this sort is stable: elements
 * that compare equal keep their order.
 */
#ifndef RP6502_SORT_H
#define RP6502_SORT_H

#include <stddef.h>

static inline void
rp6502_isort(void *base, size_t n, size_t size,
             int (*cmp)(const void *, const void *))
{
    char *b = (char *) base;
    size_t i, j, k;

    for (i = 1; i < n; i++) {
        for (j = i; j > 0 && cmp(b + (j - 1) * size, b + j * size) > 0; j--) {
            char *p = b + (j - 1) * size, *q = b + j * size;
            for (k = 0; k < size; k++) {
                char t = p[k];
                p[k] = q[k];
                q[k] = t;
            }
        }
    }
}

#endif /* RP6502_SORT_H */

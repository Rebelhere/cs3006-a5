#ifndef PA5_QUICKSORT_INTERNAL_H
#define PA5_QUICKSORT_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    size_t less_end;
    size_t greater_begin;
} qs_partition_t;

static inline uint32_t qs_median3(uint32_t x, uint32_t y, uint32_t z)
{
    if (x < y) {
        if (y < z) return y;
        return x < z ? z : x;
    }
    if (x < z) return x;
    return y < z ? z : y;
}

static inline qs_partition_t qs_partition3(uint32_t *a, size_t m)
{
    const uint32_t pivot = qs_median3(a[0], a[m / 2], a[m - 1]);
    size_t less = 0;
    size_t scan = 0;
    size_t greater = m;

    while (scan < greater) {
        if (a[scan] < pivot) {
            const uint32_t tmp = a[less];
            a[less++] = a[scan];
            a[scan++] = tmp;
        } else if (a[scan] > pivot) {
            const uint32_t tmp = a[--greater];
            a[greater] = a[scan];
            a[scan] = tmp;
        } else {
            ++scan;
        }
    }

    return (qs_partition_t){less, greater};
}

#endif

#include "quicksort.h"
#include "quicksort_internal.h"

enum { INSERTION_SORT_LIMIT = 32 };

static void insertion_sort(uint32_t *a, size_t m)
{
    for (size_t i = 1; i < m; ++i) {
        const uint32_t value = a[i];
        size_t j = i;
        while (j > 0 && a[j - 1] > value) {
            a[j] = a[j - 1];
            --j;
        }
        a[j] = value;
    }
}

static void quicksort_range(uint32_t *a, size_t m)
{
    while (m > INSERTION_SORT_LIMIT) {
        const qs_partition_t part = qs_partition3(a, m);
        const size_t left = part.less_end;
        const size_t right = m - part.greater_begin;

        if (left < right) {
            quicksort_range(a, left);
            a += part.greater_begin;
            m = right;
        } else {
            quicksort_range(a + part.greater_begin, right);
            m = left;
        }
    }

    insertion_sort(a, m);
}

void quicksort_seq(uint32_t *a, size_t m)
{
    if (m > 1) quicksort_range(a, m);
}

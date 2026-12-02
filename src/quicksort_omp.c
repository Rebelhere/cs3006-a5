#include "quicksort.h"
#include "quicksort_internal.h"

#include <omp.h>

static void quicksort_task(uint32_t *a, size_t m, size_t cutoff)
{
    if (m <= cutoff) {
        quicksort_seq(a, m);
        return;
    }

    const qs_partition_t part = qs_partition3(a, m);
    const size_t left = part.less_end;
    const size_t right = m - part.greater_begin;

    if (left > cutoff) {
        #pragma omp task default(none) firstprivate(a, left, cutoff)
        quicksort_task(a, left, cutoff);
    } else {
        quicksort_seq(a, left);
    }

    if (right > cutoff) {
        uint32_t *right_start = a + part.greater_begin;
        #pragma omp task default(none) firstprivate(right_start, right, cutoff)
        quicksort_task(right_start, right, cutoff);
    } else {
        quicksort_seq(a + part.greater_begin, right);
    }

    #pragma omp taskwait
}

void quicksort_omp(uint32_t *a, size_t m, size_t cutoff)
{
    if (m < 2) return;
    if (cutoff == 0) cutoff = 1;
    if (m <= cutoff) {
        quicksort_seq(a, m);
        return;
    }

    #pragma omp parallel default(none) shared(a, m, cutoff)
    {
        #pragma omp single
        quicksort_task(a, m, cutoff);
    }
}

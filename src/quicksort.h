#ifndef PA5_QUICKSORT_H
#define PA5_QUICKSORT_H

#include <stddef.h>
#include <stdint.h>

void quicksort_seq(uint32_t *a, size_t m);
void quicksort_omp(uint32_t *a, size_t m, size_t cutoff);

#endif

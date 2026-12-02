#include "src/quicksort.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

enum { VALUE_RANGE = 128 };

static uint32_t test_value(size_t i, size_t n, unsigned pattern)
{
    switch (pattern) {
    case 0: return (uint32_t)((i * 37u + 11u) % 97u);
    case 1: return (uint32_t)(i % VALUE_RANGE);
    case 2: return (uint32_t)((n - i) % VALUE_RANGE);
    default: return (uint32_t)(i % 3u);
    }
}

static int check_case(size_t n, unsigned pattern, size_t cutoff, int use_omp)
{
    uint32_t *values = malloc((n == 0 ? 1 : n) * sizeof(*values));
    size_t expected[VALUE_RANGE] = {0};
    size_t actual[VALUE_RANGE] = {0};
    if (values == NULL) return 0;

    for (size_t i = 0; i < n; ++i) {
        values[i] = test_value(i, n, pattern);
        ++expected[values[i]];
    }

    if (use_omp) quicksort_omp(values, n, cutoff);
    else quicksort_seq(values, n);

    int ok = 1;
    for (size_t i = 1; i < n; ++i) {
        if (values[i - 1] > values[i]) ok = 0;
    }
    for (size_t i = 0; i < n; ++i) ++actual[values[i]];
    for (size_t i = 0; i < VALUE_RANGE; ++i) {
        if (expected[i] != actual[i]) ok = 0;
    }
    free(values);
    return ok;
}

int main(void)
{
    static const size_t sizes[] = {0, 1, 2, 31, 32, 33, 257, 4096};
    for (size_t s = 0; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
        for (unsigned pattern = 0; pattern < 4; ++pattern) {
            if (!check_case(sizes[s], pattern, 1, 0) ||
                !check_case(sizes[s], pattern, 16, 1) ||
                !check_case(sizes[s], pattern, 256, 1)) {
                fprintf(stderr, "quicksort test failed (n=%zu, pattern=%u)\n",
                        sizes[s], pattern);
                return EXIT_FAILURE;
            }
        }
    }
    puts("quicksort tests: OK");
    return EXIT_SUCCESS;
}

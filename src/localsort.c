#define _POSIX_C_SOURCE 200809L

#include "quicksort.h"
#include "pa5_common.h"

#include <errno.h>
#include <inttypes.h>
#include <omp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static int parse_u64(const char *text, uint64_t *value)
{
    char *end = NULL;
    if (text == NULL || *text == '\0' || *text == '-') return 0;
    errno = 0;
    const unsigned long long parsed = strtoull(text, &end, 10);
    if (errno == ERANGE || end == text || *end != '\0') return 0;
    *value = (uint64_t)parsed;
    return 1;
}

static double seconds(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        perror("clock_gettime");
        exit(EXIT_FAILURE);
    }
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static int is_sorted(const uint32_t *a, size_t m)
{
    for (size_t i = 1; i < m; ++i) {
        if (a[i - 1] > a[i]) return 0;
    }
    return 1;
}

static int same_fingerprint(pa5_fp_t a, pa5_fp_t b)
{
    return a.sum == b.sum && a.x == b.x;
}

int main(int argc, char **argv)
{
    uint64_t n64, seed, cutoff64;
    if (argc != 4 ||
        !parse_u64(argc > 1 ? argv[1] : NULL, &n64) ||
        !parse_u64(argc > 2 ? argv[2] : NULL, &seed) ||
        !parse_u64(argc > 3 ? argv[3] : NULL, &cutoff64) ||
        n64 > SIZE_MAX / sizeof(uint32_t) || cutoff64 > SIZE_MAX) {
        fprintf(stderr, "Usage: %s <n> <seed> <cutoff>\n", argv[0]);
        return EXIT_FAILURE;
    }

    const size_t n = (size_t)n64;
    const size_t cutoff = (size_t)cutoff64;
    const size_t bytes = n * sizeof(uint32_t);
    const size_t allocation_size = bytes == 0 ? sizeof(uint32_t) : bytes;
    uint32_t *input = malloc(allocation_size);
    uint32_t *seq = malloc(allocation_size);
    uint32_t *omp = malloc(allocation_size);
    if (input == NULL || seq == NULL || omp == NULL) {
        fprintf(stderr, "Unable to allocate three arrays of %zu keys\n", n);
        free(input);
        free(seq);
        free(omp);
        return EXIT_FAILURE;
    }

    for (uint64_t i = 0; i < n64; ++i) input[i] = pa5_key(seed, i);
    if (bytes != 0) {
        for (size_t i = 0; i < n; ++i) {
            seq[i] = input[i];
            omp[i] = input[i];
        }
    }
    const pa5_fp_t input_fp = pa5_fingerprint(input, n64);

    const double seq_start = seconds();
    quicksort_seq(seq, n);
    const double seq_time = seconds() - seq_start;

    const double omp_start = seconds();
    quicksort_omp(omp, n, cutoff);
    const double omp_time = seconds() - omp_start;

    const int ok = is_sorted(seq, n) && is_sorted(omp, n) &&
                   same_fingerprint(input_fp, pa5_fingerprint(seq, n64)) &&
                   same_fingerprint(input_fp, pa5_fingerprint(omp, n64));
    printf("%" PRIu64 ",%d,%zu,%.6f,%.6f,%s\n",
           n64, omp_get_max_threads(), cutoff, seq_time, omp_time,
           ok ? "OK" : "FAIL");

    free(input);
    free(seq);
    free(omp);
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}

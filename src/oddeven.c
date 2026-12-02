#define _POSIX_C_SOURCE 200809L

#include "quicksort.h"
#include "pa5_common.h"

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <mpi.h>
#include <omp.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RANK_LINE_CAP = 512 };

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

static int block_is_sorted(const uint32_t *block, uint64_t count)
{
    for (uint64_t i = 1; i < count; ++i) {
        if (block[i - 1] > block[i]) return 0;
    }
    return 1;
}

static void merge_keep_lower(const uint32_t *local, uint64_t local_count,
                             const uint32_t *other, uint64_t other_count,
                             uint32_t *output)
{
    uint64_t i = 0, j = 0;
    for (uint64_t k = 0; k < local_count; ++k) {
        if (j == other_count ||
            (i < local_count && local[i] <= other[j])) {
            output[k] = local[i++];
        } else {
            output[k] = other[j++];
        }
    }
}

static void merge_keep_higher(const uint32_t *local, uint64_t local_count,
                              const uint32_t *other, uint64_t other_count,
                              uint32_t *output)
{
    uint64_t i = local_count, j = other_count;
    for (uint64_t k = local_count; k > 0; --k) {
        if (j == 0 || (i > 0 && local[i - 1] >= other[j - 1])) {
            output[k - 1] = local[--i];
        } else {
            output[k - 1] = other[--j];
        }
    }
}

static void abort_with_message(int rank, const char *message)
{
    if (rank == 0) fprintf(stderr, "%s\n", message);
    MPI_Abort(MPI_COMM_WORLD, EXIT_FAILURE);
}

int main(int argc, char **argv)
{
    int provided = MPI_THREAD_SINGLE;
    if (MPI_Init_thread(&argc, &argv, MPI_THREAD_FUNNELED, &provided) != MPI_SUCCESS) {
        fprintf(stderr, "MPI_Init_thread failed\n");
        return EXIT_FAILURE;
    }

    int rank, process_count;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &process_count);

    if (provided < MPI_THREAD_FUNNELED) {
        abort_with_message(rank, "MPI does not provide MPI_THREAD_FUNNELED");
    }

    uint64_t n, seed, cutoff64;
    if (argc != 4 ||
        !parse_u64(argc > 1 ? argv[1] : NULL, &n) ||
        !parse_u64(argc > 2 ? argv[2] : NULL, &seed) ||
        !parse_u64(argc > 3 ? argv[3] : NULL, &cutoff64) ||
        cutoff64 > SIZE_MAX) {
        if (rank == 0) {
            fprintf(stderr, "Usage: %s <n> <seed> <cutoff>\n", argv[0]);
        }
        MPI_Finalize();
        return EXIT_FAILURE;
    }
    if (n < (uint64_t)process_count) {
        if (rank == 0) {
            fprintf(stderr, "Error: n (%" PRIu64 ") must be at least p (%d)\n",
                    n, process_count);
        }
        MPI_Finalize();
        return EXIT_FAILURE;
    }

    const uint64_t local_count = pa5_block_count(n, process_count, rank);
    const uint64_t max_count = n / (uint64_t)process_count +
                               (n % (uint64_t)process_count != 0);
    if (max_count > INT_MAX || max_count > SIZE_MAX / sizeof(uint32_t)) {
        abort_with_message(rank, "A local block exceeds the supported MPI count or memory size");
    }

    const size_t local_bytes = (size_t)local_count * sizeof(uint32_t);
    const size_t receive_bytes = (size_t)max_count * sizeof(uint32_t);
    uint32_t *block = malloc(local_bytes);
    uint32_t *received = malloc(receive_bytes);
    uint32_t *temporary = malloc(local_bytes);
    char *rank_lines = rank == 0
        ? malloc((size_t)process_count * RANK_LINE_CAP)
        : NULL;
    int allocation_ok = block != NULL && received != NULL && temporary != NULL &&
                        (rank != 0 || rank_lines != NULL);
    int all_allocations_ok = 0;
    MPI_Allreduce(&allocation_ok, &all_allocations_ok, 1, MPI_INT, MPI_LAND,
                  MPI_COMM_WORLD);
    if (!all_allocations_ok) {
        free(block);
        free(received);
        free(temporary);
        free(rank_lines);
        abort_with_message(rank, "Unable to allocate the required sort buffers");
    }

    const uint64_t first_index = pa5_block_lo(n, process_count, rank);
    for (uint64_t i = 0; i < local_count; ++i) {
        block[i] = pa5_key(seed, first_index + i);
    }
    const pa5_fp_t input_local = pa5_fingerprint(block, local_count);
    pa5_fp_t input_global;
    MPI_Allreduce(&input_local.sum, &input_global.sum, 1, MPI_UINT64_T, MPI_SUM,
                  MPI_COMM_WORLD);
    MPI_Allreduce(&input_local.x, &input_global.x, 1, MPI_UINT64_T, MPI_BXOR,
                  MPI_COMM_WORLD);

    double local_time = 0.0, comm_time = 0.0, merge_time = 0.0;
    MPI_Barrier(MPI_COMM_WORLD);
    const double total_start = MPI_Wtime();
    const double local_start = MPI_Wtime();
    quicksort_omp(block, (size_t)local_count, (size_t)cutoff64);
    local_time = MPI_Wtime() - local_start;

    for (int phase = 0; phase < process_count; ++phase) {
        int partner = ((rank & 1) == (phase & 1)) ? rank + 1 : rank - 1;
        if (partner < 0 || partner >= process_count) continue;

        const uint64_t partner_count = pa5_block_count(n, process_count, partner);
        const double comm_start = MPI_Wtime();
        const int mpi_status = MPI_Sendrecv(
            block, (int)local_count, MPI_UINT32_T, partner, 0,
            received, (int)partner_count, MPI_UINT32_T, partner, 0,
            MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        comm_time += MPI_Wtime() - comm_start;
        if (mpi_status != MPI_SUCCESS) {
            abort_with_message(rank, "MPI_Sendrecv failed during odd-even sort");
        }

        const double merge_start = MPI_Wtime();
        if (rank < partner) {
            merge_keep_lower(block, local_count, received, partner_count, temporary);
        } else {
            merge_keep_higher(block, local_count, received, partner_count, temporary);
        }
        merge_time += MPI_Wtime() - merge_start;

        uint32_t *swap = block;
        block = temporary;
        temporary = swap;
    }

    MPI_Barrier(MPI_COMM_WORLD);
    const double elapsed = MPI_Wtime() - total_start;
    const double local_times[4] = {elapsed, local_time, comm_time, merge_time};
    double max_times[4] = {0.0, 0.0, 0.0, 0.0};
    MPI_Reduce(local_times, max_times, 4, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);

    int local_ok = block_is_sorted(block, local_count);
    uint32_t left_max = 0;
    const int left = rank == 0 ? MPI_PROC_NULL : rank - 1;
    const int right = rank == process_count - 1 ? MPI_PROC_NULL : rank + 1;
    const int boundary_status = MPI_Sendrecv(
        &block[local_count - 1], 1, MPI_UINT32_T, right, 1,
        &left_max, 1, MPI_UINT32_T, left, 1,
        MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    if (boundary_status != MPI_SUCCESS) {
        abort_with_message(rank, "MPI_Sendrecv failed during boundary verification");
    }
    if (rank > 0 && block[0] < left_max) local_ok = 0;

    const pa5_fp_t sorted_local = pa5_fingerprint(block, local_count);
    pa5_fp_t sorted_global;
    MPI_Allreduce(&sorted_local.sum, &sorted_global.sum, 1, MPI_UINT64_T, MPI_SUM,
                  MPI_COMM_WORLD);
    MPI_Allreduce(&sorted_local.x, &sorted_global.x, 1, MPI_UINT64_T, MPI_BXOR,
                  MPI_COMM_WORLD);
    if (sorted_global.sum != input_global.sum || sorted_global.x != input_global.x) {
        local_ok = 0;
    }
    int global_ok = 0;
    MPI_Allreduce(&local_ok, &global_ok, 1, MPI_INT, MPI_LAND, MPI_COMM_WORLD);

    char hostname[MPI_MAX_PROCESSOR_NAME + 1];
    int hostname_length = 0;
    if (MPI_Get_processor_name(hostname, &hostname_length) != MPI_SUCCESS) {
        abort_with_message(rank, "MPI_Get_processor_name failed");
    }
    hostname[hostname_length] = '\0';
    char rank_line[RANK_LINE_CAP];
    snprintf(rank_line, sizeof(rank_line),
             "rank %d on %s: threads=%d keys=%" PRIu64
             " local=%.6f comm=%.6f merge=%.6f",
             rank, hostname, omp_get_max_threads(), local_count,
             local_time, comm_time, merge_time);

    MPI_Gather(rank_line, RANK_LINE_CAP, MPI_CHAR,
               rank_lines, RANK_LINE_CAP, MPI_CHAR, 0, MPI_COMM_WORLD);
    if (rank == 0) {
        for (int r = 0; r < process_count; ++r) {
            printf("%s\n", rank_lines + (size_t)r * RANK_LINE_CAP);
        }
        printf("RESULT,%d,%" PRIu64 ",%.6f,%.6f,%.6f,%.6f,%s\n",
               process_count, n, max_times[0], max_times[1], max_times[2],
               max_times[3], global_ok ? "OK" : "FAIL");
    }

    free(block);
    free(received);
    free(temporary);
    free(rank_lines);
    MPI_Finalize();
    return global_ok ? EXIT_SUCCESS : EXIT_FAILURE;
}

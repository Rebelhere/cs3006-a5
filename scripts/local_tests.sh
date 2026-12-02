#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
mkdir -p logs
output="logs/local_tests.txt"
: > "$output"

for p in 1 2 3 4 5 7; do
    for n in 7 1000 1000003 4000037; do
        echo "Testing p=$p n=$n" >&2
        run_output="$(OMP_NUM_THREADS=1 mpirun --oversubscribe -np "$p" \
            ./oddeven "$n" 3006 4096)"
        result="$(printf '%s\n' "$run_output" | grep '^RESULT,')"
        if [[ "$result" != *,OK ]]; then
            printf '%s\n' "$run_output" >&2
            echo "Test failed for p=$p n=$n" >&2
            exit 1
        fi
        printf '%s\n' "$result" | tee -a "$output"
    done
done

if [[ "$(grep -c '^RESULT,' "$output")" -ne 24 ]]; then
    echo "Expected 24 RESULT lines in $output" >&2
    exit 1
fi

echo "All 24 local MPI cases passed; saved to $output"

#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
physical_cores="${1:-}"
cutoff="${2:-}"
if [[ ! "$physical_cores" =~ ^[1-9][0-9]*$ || ! "$cutoff" =~ ^[1-9][0-9]*$ ]]; then
    echo "Usage: $0 <physical-cores> <best-cutoff>" >&2
    exit 2
fi

threads_to_test=()
for ((threads = 1; threads <= physical_cores; threads *= 2)); do
    threads_to_test+=("$threads")
done
if (( (physical_cores & (physical_cores - 1)) != 0 )); then
    threads_to_test+=("$physical_cores")
fi

mkdir -p results
output="results/a4_threads.csv"
printf 'n,seed,threads,cutoff,rep,t_seq,t_omp,status\n' > "$output"
n=134217728
seed=3006

for threads in "${threads_to_test[@]}"; do
    for rep in 1 2 3; do
        echo "Threads=$threads repetition=$rep cutoff=$cutoff" >&2
        result="$(OMP_NUM_THREADS="$threads" ./localsort "$n" "$seed" "$cutoff")"
        IFS=, read -r result_n actual_threads result_cutoff t_seq t_omp status <<< "$result"
        if [[ "$status" != "OK" ]]; then
            echo "localsort failed: $result" >&2
            exit 1
        fi
        printf '%s,%s,%s,%s,%s,%s,%s,%s\n' \
            "$result_n" "$seed" "$actual_threads" "$result_cutoff" "$rep" \
            "$t_seq" "$t_omp" "$status" | tee -a "$output"
    done
done

echo "Saved thread-scaling measurements to $output"

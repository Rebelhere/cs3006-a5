#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"
physical_cores="${1:-}"
if [[ ! "$physical_cores" =~ ^[1-9][0-9]*$ ]]; then
    echo "Usage: $0 <physical-cores>" >&2
    exit 2
fi

mkdir -p results
output="results/a4_cutoff.csv"
printf 'n,seed,threads,cutoff,rep,t_seq,t_omp,status\n' > "$output"
n=134217728
seed=3006

for cutoff in 4096 65536 1048576; do
    for rep in 1 2 3; do
        echo "Cutoff=$cutoff repetition=$rep threads=$physical_cores" >&2
        result="$(OMP_NUM_THREADS="$physical_cores" ./localsort "$n" "$seed" "$cutoff")"
        IFS=, read -r result_n threads result_cutoff t_seq t_omp status <<< "$result"
        if [[ "$status" != "OK" ]]; then
            echo "localsort failed: $result" >&2
            exit 1
        fi
        printf '%s,%s,%s,%s,%s,%s,%s,%s\n' \
            "$result_n" "$seed" "$threads" "$result_cutoff" "$rep" \
            "$t_seq" "$t_omp" "$status" | tee -a "$output"
    done
done

echo "Saved cutoff measurements to $output"

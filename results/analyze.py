#!/usr/bin/env python3

import argparse
import csv
import statistics
from collections import defaultdict
from pathlib import Path

import matplotlib.pyplot as plt


ROOT = Path(__file__).resolve().parents[1]
RESULTS = ROOT / "results"


def load_rows(path):
    with path.open(newline="", encoding="utf-8") as handle:
        rows = list(csv.DictReader(handle))
    if not rows:
        raise ValueError(f"No measurements found in {path}")
    for row in rows:
        if row["status"] != "OK":
            raise ValueError(f"Non-OK result in {path}: {row}")
    return rows


def median_by(rows, key, time_key):
    grouped = defaultdict(list)
    for row in rows:
        grouped[int(row[key])].append(float(row[time_key]))
    return {value: statistics.median(times) for value, times in grouped.items()}


def analyze_a4():
    cutoff_rows = load_rows(RESULTS / "a4_cutoff.csv")
    thread_rows = load_rows(RESULTS / "a4_threads.csv")
    cutoff_medians = median_by(cutoff_rows, "cutoff", "t_omp")
    best_cutoff = min(cutoff_medians, key=cutoff_medians.get)

    seq_by_threads = median_by(thread_rows, "threads", "t_seq")
    omp_by_threads = median_by(thread_rows, "threads", "t_omp")
    thread_counts = sorted(omp_by_threads)

    table_lines = [
        "# Part A4 measurements",
        "",
        "Cutoff medians (three runs per cutoff):",
        "",
        "| Cutoff | Median sequential (s) | Median OpenMP (s) |",
        "|---:|---:|---:|",
    ]
    seq_cutoff_medians = median_by(cutoff_rows, "cutoff", "t_seq")
    for cutoff in sorted(cutoff_medians):
        table_lines.append(
            f"| {cutoff} | {seq_cutoff_medians[cutoff]:.6f} | "
            f"{cutoff_medians[cutoff]:.6f} |"
        )
    table_lines.extend(
        [
            "",
            f"Fastest measured cutoff: **{best_cutoff}** "
            f"(median OpenMP time {cutoff_medians[best_cutoff]:.6f} s).",
            "",
            "Thread-scaling medians (three runs per thread count):",
            "",
            "| Threads | Median sequential (s) | Median OpenMP (s) | Speedup |",
            "|---:|---:|---:|---:|",
        ]
    )
    speedups = []
    for threads in thread_counts:
        seq_time = seq_by_threads[threads]
        omp_time = omp_by_threads[threads]
        speedup = seq_time / omp_time
        speedups.append(speedup)
        table_lines.append(
            f"| {threads} | {seq_time:.6f} | {omp_time:.6f} | {speedup:.3f} |"
        )

    (RESULTS / "tables.md").write_text(
        "\n".join(table_lines) + "\n", encoding="utf-8"
    )

    plt.figure(figsize=(7, 4.5))
    plt.plot(thread_counts, speedups, marker="o", label="Measured speedup")
    plt.plot(thread_counts, thread_counts, linestyle="--", label="Ideal speedup")
    plt.xlabel("OpenMP threads")
    plt.ylabel("Speedup (sequential time / OpenMP time)")
    plt.title("Part A4: OpenMP thread scaling")
    plt.xticks(thread_counts)
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()
    plt.savefig(RESULTS / "a4_speedup.png", dpi=160)
    plt.close()
    print(f"Wrote {RESULTS / 'tables.md'}")
    print(f"Wrote {RESULTS / 'a4_speedup.png'}")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--a4-only", action="store_true")
    args = parser.parse_args()
    if not args.a4_only:
        parser.error("Only --a4-only is available before the team-cluster stage")
    analyze_a4()


if __name__ == "__main__":
    main()

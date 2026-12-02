# CS3006 PA5 — Stage 1

This repository contains the individual Part A and Part B implementation. The
four-machine setup and measurements are intentionally left for the team stage.

## Requirements

- GCC with OpenMP support
- Open MPI 4.1.6 development tools (`mpicc` and `mpirun`)
- Python 3 and Matplotlib 3.9+ for A4 plots

Build both programs with `make`; `make localsort` builds only the Part A driver.
`make test` runs focused sequential/OpenMP quicksort tests.

## Part A

```bash
OMP_NUM_THREADS=4 ./localsort 134217728 3006 65536
```

The output is one CSV line: `n,threads,cutoff,t_seq,t_omp,OK|FAIL`.
Generation and fingerprint checks are outside the measured sort intervals.

Run the three-cutoff experiment with the physical core count, choose the cutoff
with the smallest median OpenMP time, and then run the thread-scaling experiment:

```bash
bash scripts/a4_cutoff.sh <physical-cores>
bash scripts/a4_threads.sh <physical-cores> <best-cutoff>
python3 results/analyze.py --a4-only
```

The experiment scripts store all repetitions under `results/`. `analyze.py`
generates the A4 summary table and `results/a4_speedup.png`.
Install the plotting dependency in a virtual environment with
`python3 -m venv .venv && .venv/bin/pip install -r requirements-a4.txt`, then
run the analysis with `.venv/bin/python results/analyze.py --a4-only`.

## Part B

```bash
OMP_NUM_THREADS=1 mpirun --oversubscribe -np 4 \
  ./oddeven 1000003 3006 4096
```

`oddeven` generates each rank's block locally, performs exactly `p` odd-even
compare-split phases, and checks block order, rank boundaries, and the global
input fingerprint. Rank 0 prints per-rank timing lines and a `RESULT` CSV line.

Run the required local MPI test matrix with:

```bash
bash scripts/local_tests.sh
```

This writes `logs/local_tests.txt`; each of its 24 result lines must end in
`OK`. Do not commit generated binaries or object files.

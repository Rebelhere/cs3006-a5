# Part A4 measurements

Cutoff medians (three runs per cutoff):

| Cutoff | Median sequential (s) | Median OpenMP (s) |
|---:|---:|---:|
| 4096 | 15.321669 | 7.276589 |
| 65536 | 15.573211 | 6.066816 |
| 1048576 | 15.792484 | 7.619515 |

Fastest measured cutoff: **65536** (median OpenMP time 6.066816 s).

Thread-scaling medians (three runs per thread count):

| Threads | Median sequential (s) | Median OpenMP (s) | Speedup |
|---:|---:|---:|---:|
| 1 | 15.590188 | 16.290173 | 0.957 |
| 2 | 16.483978 | 11.058590 | 1.491 |
| 4 | 15.756570 | 7.778536 | 2.026 |

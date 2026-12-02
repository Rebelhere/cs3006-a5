CC = gcc
MPICC = mpicc
CFLAGS = -O3 -std=c11 -Wall -Wextra -Wpedantic
CPPFLAGS += -I.
OMPFLAGS = -fopenmp

QS_OBJECTS = src/quicksort_seq.o src/quicksort_omp.o

.PHONY: all clean test local-tests

all: localsort oddeven

localsort: src/localsort.o $(QS_OBJECTS)
	$(CC) $(CFLAGS) $(OMPFLAGS) $^ -o $@

oddeven: src/oddeven.o $(QS_OBJECTS)
	$(MPICC) $(CFLAGS) $(OMPFLAGS) $^ -o $@

test_quicksort: tests/test_quicksort.o $(QS_OBJECTS)
	$(CC) $(CFLAGS) $(OMPFLAGS) $^ -o $@

src/oddeven.o: src/oddeven.c src/quicksort.h pa5_common.h
	$(MPICC) $(CPPFLAGS) $(CFLAGS) $(OMPFLAGS) -c $< -o $@

src/%.o: src/%.c src/quicksort.h src/quicksort_internal.h pa5_common.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(OMPFLAGS) -c $< -o $@

tests/%.o: tests/%.c src/quicksort.h
	$(CC) $(CPPFLAGS) $(CFLAGS) $(OMPFLAGS) -c $< -o $@

test: test_quicksort
	OMP_NUM_THREADS=4 ./test_quicksort

local-tests: oddeven
	bash scripts/local_tests.sh

clean:
	rm -f localsort oddeven test_quicksort src/*.o tests/*.o

# Sortowanie bitoniczne.
# Rozwiązanie: src/<wersja>/  ->  bin/bitonic_<wersja>  ->  results/<wersja>.csv
# Wspólna biblioteka wszystkich wersji: src/common/.

CC      := gcc
# -falign-functions=64: gorąca pętla sortowania zaczyna się w każdym programie tak samo
# względem linii 64 B. Bez tego sam układ kodu zmieniał czas tej samej funkcji o ~13%
# (seq 5.2 s vs omp p=1 4.5 s dla 2^24), co fałszowało przyspieszenie.
CFLAGS  := -std=c11 -O2 -falign-functions=64 -Wall -Wextra -Isrc/common
LDLIBS  := -lm

BIN        := bin
# bitonic = algorytm, verify = weryfikacja, run = rama programu (argumenty, dane, czas, CSV).
COMMON_SRC := src/common/bitonic.c src/common/verify.c src/common/run.c
COMMON_HDR := src/common/bitonic_common.h src/common/bitonic.h src/common/verify.h src/common/run.h
COMMON     := $(COMMON_SRC) $(COMMON_HDR)

.PHONY: all seq omp proc clean calibrate

all: seq omp proc

seq: $(BIN)/bitonic_seq

omp: $(BIN)/bitonic_omp

proc: $(BIN)/bitonic_proc

$(BIN):
	mkdir -p $(BIN)

$(BIN)/bitonic_seq: src/seq/bitonic_seq.c $(COMMON) | $(BIN)
	$(CC) $(CFLAGS) -o $@ src/seq/bitonic_seq.c $(COMMON_SRC) $(LDLIBS)

# Wersja na wątkach: OpenMP.
$(BIN)/bitonic_omp: src/omp/bitonic_omp.c $(COMMON) | $(BIN)
	$(CC) $(CFLAGS) -fopenmp -o $@ src/omp/bitonic_omp.c $(COMMON_SRC) $(LDLIBS)

# Wersja procesowa: fork() + mmap + bariera pthread (PROCESS_SHARED).
$(BIN)/bitonic_proc: src/proc/bitonic_proc.c $(COMMON) | $(BIN)
	$(CC) $(CFLAGS) -pthread -o $@ src/proc/bitonic_proc.c $(COMMON_SRC) $(LDLIBS)

clean:
	rm -rf $(BIN)

# Kalibracja log2_n od 20 do 28. Cel: około 120 s.
calibrate: $(BIN)/bitonic_seq
	@mkdir -p results
	@echo "Sequential calibration: log2_n from 20 to 28 (target ~120 s)."
	@echo "Rows are appended to results/calibrate.csv (run id = log2_n)."
	@for k in 20 21 22 23 24 25 26 27 28; do \
		echo "---- log2_n=$$k ----"; \
		$(BIN)/bitonic_seq $$k 1 1 results/calibrate.csv $$k || exit $$?; \
	done
	@echo "Choose n_max as the log2_n whose time_s is closest to 120 seconds."

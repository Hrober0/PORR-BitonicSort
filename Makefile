# Sortowanie bitoniczne.
# Rozwiązanie: src/<wersja>/  ->  bin/bitonic_<wersja>  ->  results/<wersja>.csv
# Wspólna biblioteka wszystkich wersji: src/common/.

CC      := gcc
CFLAGS  := -std=c11 -O2 -Wall -Wextra -Isrc/common
LDLIBS  := -lm

BIN        := bin
# bitonic = algorytm, verify = weryfikacja, run = rama programu (argumenty, dane, czas, CSV).
COMMON_SRC := src/common/bitonic.c src/common/verify.c src/common/run.c
COMMON_HDR := src/common/bitonic_common.h src/common/bitonic.h src/common/verify.h src/common/run.h
COMMON     := $(COMMON_SRC) $(COMMON_HDR)

.PHONY: all seq proc clean calibrate

all: seq proc

seq: $(BIN)/bitonic_seq

proc: $(BIN)/bitonic_proc

$(BIN):
	mkdir -p $(BIN)

$(BIN)/bitonic_seq: src/seq/bitonic_seq.c $(COMMON) | $(BIN)
	$(CC) $(CFLAGS) -o $@ src/seq/bitonic_seq.c $(COMMON_SRC) $(LDLIBS)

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

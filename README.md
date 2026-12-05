# Bitonic sort

Sortowanie bitoniczne w C11: wersja sekwencyjna, wersje równoległe (Etap 1) i rozproszone (Etap 2). Długość tablicy to zawsze potęga dwójki: `n = 2^log2_n`.

## Struktura

Zasada: **wszystko w `src/` to rozwiązanie** (kod oddawany prowadzącemu), **wszystko w `tools/` to narzędzia pomocnicze** (pomiary, wykresy), które nie są częścią rozwiązania. Nazwa wersji jest wszędzie taka sama: katalog `src/<wersja>/` → program `bin/bitonic_<wersja>` → wyniki `results/<wersja>.csv`.

```
src/                 ROZWIĄZANIE
  common/            biblioteka wspólna dla wszystkich wersji:
    bitonic_common.h wszystkie moduły poniżej w jednym nagłówku
    bitonic.h/.c     ALGORYTM: compare_exchange, bitonic_sort_seq, bitonic_merge_seq, bitonic_merge_split
    verify.h/.c      WERYFIKACJA: kryterium Cauchy'ego, residual, suma kontrolna
    run.h/.c         RAMA PROGRAMU: argumenty, gen_data, timer, raport + CSV
  seq/               wersja sekwencyjna                       (Etap 1)
  omp/               wątki – OpenMP                           (Etap 1)
  proc/              procesy – fork() + mmap                  (Etap 1)
  cuda/              GPGPU – CUDA                             (Etap 2)
  k8s/               harmonogram klastra – Kubernetes         (Etap 2)
  mpi/               przesyłanie komunikatów – MPI            (Etap 2, opcjonalnie)
  hybrid/            MPI + OpenMP                             (Etap 2, opcjonalnie)
tools/               NARZĘDZIA POMOCNICZE (nie są częścią rozwiązania)
  bench.sh           seria pomiarów -> results/<wersja>.csv
  plot.py            mediana, przyspieszenie, tabela i wykresy
bin/                 skompilowane programy (tworzone przez make, nie w repo)
results/             wyniki pomiarów: <wersja>.csv, summary.csv, machine.txt, plots/
report/              raporty
meetings/            notatki ze spotkań
```

## Uruchomienie

```bash
make
bin/bitonic_seq <log2_n> <p> <seed> [results.csv] [run_id]
```

Przykład: `bin/bitonic_seq 20 1 1`. Wersja sekwencyjna zapisuje `p=1`. Domyślny plik wyniku to `results/seq.csv`. `status=OK` oznacza, że norma Cauchy'ego i residual są równe `0`. Czas obejmuje tylko `bitonic_sort_seq`.

Kalibracja rozmiaru, cel około 120 s:

```bash
make calibrate
```

Na maszynie testowej `n_max` to `log2_n = 27` (około 84 s). `2^28` zajmuje 165–190 s.

## Wersja na wątkach (`src/omp/`)

```bash
make omp
bin/bitonic_omp <log2_n> <p> <seed> [results.csv] [run_id]
```

Przykład: `bin/bitonic_omp 24 4 1` (n = 2^24, 4 wątki OpenMP). Ten sam schemat co wersja na procesach, tylko workerami są wątki jednego procesu: `#pragma omp parallel num_threads(p)`, rank z `omp_get_thread_num()`, synchronizacja przez `#pragma omp barrier`. Tablica to zwykły `malloc`, bo wątki dzielą pamięć procesu. Program wymusza dokładnie `p` wątków (`omp_set_dynamic(0)`); jeśli środowisko da mniej (np. `OMP_THREAD_LIMIT`), przebieg kończy się `status=FAIL`. Wynik trafia do `results/omp.csv`. Czas obejmuje start zespołu wątków, sortowanie, scalanie i zakończenie regionu równoległego.

## Wersja na procesach (`src/proc/`)

```bash
make proc
bin/bitonic_proc <log2_n> <p> <seed> [results.csv] [run_id]
```

Przykład: `bin/bitonic_proc 24 4 1` (n = 2^24, 4 procesy). `p` musi być potęgą dwójki i nie większe niż `n`. Wynik trafia do `results/proc.csv` w tym samym formacie co `seq`.

Jak to działa: tablica leży w pamięci współdzielonej (`mmap`, `MAP_SHARED`), rodzic tworzy `p-1` procesów przez `fork()` i sam pracuje jako proces 0. Każdy proces sortuje swój blok `n/p` funkcją `bitonic_sort_seq`, potem procesy wykonują `log p * (log p + 1) / 2` kroków compare-split z partnerem `rank ^ j`. Po każdym kroku jest bariera `pthread_barrier_t` dzielona między procesami (`PTHREAD_PROCESS_SHARED`). Czas obejmuje tworzenie procesów, sortowanie, scalanie i `waitpid`.

## Pomiary i wykresy

Wymagany Linux albo WSL (w zwykłym Windowsie nie ma `fork` ani `mmap`). Jednorazowo w WSL:

```bash
sudo apt install build-essential python3-matplotlib
cd /mnt/c/<ścieżka do repo>/PORR-BitonicSort
```

Pomiary rób na tej samej maszynie, bez innych obciążających programów w tle. Liczba wątków procesora (`nproc`) mówi, do jakiego `p` warto testować.

```bash
make
bash tools/bench.sh                         # seq + proc (i omp, jeśli zbudowane)
SIZES="20 22 24" PROCS="1 2 4 8" RUNS=3 bash tools/bench.sh
python3 tools/plot.py                       # tabela + wykresy
```

`tools/bench.sh` dopisuje wyniki do `results/<wersja>.csv` i zapisuje opis maszyny w `results/machine.txt`. `tools/plot.py` liczy medianę z powtórzeń, przyspieszenie `S(p) = T_seq / T_p` (za `T(n, 1)` z definicji z wykładu bierze czas wersji `seq`) i efektywność `E(p) = S(p) / p`, zapisuje `results/summary.csv`, wykresy `results/plots/<wersja>_speedup.png` i wypisuje tabelę w Markdown. Przed nową serią usuń stare pliki `results/*.csv`, bo wiersze są dopisywane.

## Wyniki: wersja na procesach (WSL)

Maszyna: AMD Ryzen 5 5600H (6 rdzeni, 12 wątków), WSL2 Ubuntu 22.04, 6 GB RAM dla WSL, gcc 11.3, `-O2`. Seed 1, 5 powtórzeń (3 dla `2^27`), w tabeli mediana. Wszystkie 138 przebiegów (120 + 18) dało `status=OK`. Surowe dane, opis maszyny, logi i wykres: `results/wsl/` (`proc.csv`, `seq.csv`, `summary.csv`, `machine.txt`, `bench1.log`, `bench2.log`, `plots/proc_speedup.png`).

Uruchomione polecenia:

```bash
SIZES="20 22 24 26" PROCS="1 2 4 8 16" RUNS=5 bash tools/bench.sh
SIZES="27"          PROCS="1 2 4 8 16" RUNS=3 bash tools/bench.sh
python3 tools/plot.py
```

Mediana czasu [s] i przyspieszenie `S(p) = T_seq / T_p`:

| n | seq | p=1 | p=2 | p=4 | p=8 | p=16 |
|---|---|---|---|---|---|---|
| 2^20 | 0.513 | 0.513 (1.00) | 0.239 (2.14) | 0.138 (3.71) | 0.081 (6.35) | 0.092 (5.55) |
| 2^22 | 2.416 | 2.552 (0.95) | 1.327 (1.82) | 0.783 (3.09) | 0.609 (3.97) | 0.455 (5.31) |
| 2^24 | 10.877 | 10.827 (1.00) | 5.768 (1.89) | 3.790 (2.87) | 3.443 (3.16) | 3.013 (3.61) |
| 2^26 | 50.901 | 49.968 (1.02) | 26.639 (1.91) | 16.556 (3.07) | 14.713 (3.46) | 14.397 (3.54) |
| 2^27 | 110.777 | 109.047 (1.02) | 58.732 (1.89) | 36.681 (3.02) | 36.819 (3.01) | 34.798 (3.18) |

Jak czytać wyniki:

- `p=1` ma ten sam czas co `seq`, więc `fork`, `mmap` i bariery praktycznie nic nie kosztują, a porównanie jest uczciwe.
- Dla `p=2` przyspieszenie wynosi prawie 2 przy każdym `n`, a dla `p=4` około 3–3.7. Zrównoleglenie wyraźnie skraca czas: przy `2^27` z 111 s do około 35–37 s.
- Dla `n = 2^20` (8 MB) dane mieszczą się w pamięci podręcznej L3 procesora (16 MB), więc przyspieszenie rośnie do 6.35 przy `p=8`. Dla dużych `n` (od 128 MB wzwyż) zatrzymuje się na około 3–3.5. Sortowanie bitoniczne wykonuje około `log²n / 2` przejść po całej tablicy, a przy dużej tablicy procesy ograniczają się wzajemnie, bo dzielą przepustowość pamięci RAM.
- Procesor ma 6 fizycznych rdzeni. `p=8` i `p=16` korzystają z hyper-threadingu albo mają więcej procesów niż wątków sprzętowych, dlatego zysk jest już mały, a efektywność `E(p)` spada.
- Rozrzut czasów w WSL na laptopie jest większy niż na maszynie bez obciążenia (dla `2^27` min–max różni się nawet o 20–25%, pełne zakresy w `summary.csv`), dlatego w tabeli jest mediana. Różnica między `p=4` a `p=8` przy `2^27` mieści się w tym rozrzucie.
- `S > p` dla `n = 2^20, p = 2` (2.14) nie jest błędem. Każdy proces sortuje blok `n/p`, czyli wykonuje `log²(n/p)/2` zamiast `log²n/2` przejść, a mniejszy blok lepiej mieści się w cache.

Uwaga: jeśli któryś proces zginie w trakcie (np. `kill -9` na jednym dziecku), pozostałe czekają na barierze w nieskończoność. Ctrl+C w terminalu kończy wszystkie procesy naraz, bo należą do tej samej grupy. Przy normalnym działaniu, w tym przy błędzie `malloc` albo `fork`, program kończy się poprawnie: `fork` zabija już utworzone dzieci, a błąd `malloc` jest zgłaszany wszystkim przed pierwszą barierą.

## Kolejne kroki

Gotowy szkielet `main` jest opisany w `src/common/run.h` (używa go `omp`; `seq` i `proc` korzystają bezpośrednio z pojedynczych funkcji, np. `gen_data`, `check_cauchy`, `append_result_csv`): `bitonic_parse_args` → alokacja → `gen_data` → `bitonic_ref_init` → pomiar czasu **własnego sortowania** → `bitonic_report` (weryfikacja, wypis, CSV). W pliku nowej wersji zostaje wtedy tylko to, czym się ona różni: sposób uruchomienia workerów i synchronizacja. Wersje równoległe i rozproszone używają z `bitonic.h`: `bitonic_sort_seq` do sortowania bloku oraz `bitonic_merge_split` (z `bitonic_half` / `bitonic_dir`) do kroków compare-split (`bitonic_merge_seq` się do tego nie nadaje, bo wymaga ciągu bitonicznego).

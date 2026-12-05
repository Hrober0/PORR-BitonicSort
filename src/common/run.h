#ifndef RUN_H
#define RUN_H

/*
 * RAMA PROGRAMU: wszystko wokół sortowania, takie samo w każdej wersji:
 * argumenty wiersza poleceń, dane wejściowe, pomiar czasu, raport + CSV.
 *
 * Szkielet main każdej wersji:
 *   bitonic_parse_args -> alokacja -> gen_data -> bitonic_ref_init
 *   -> t0 = timer_now() -> SORTOWANIE (część specyficzna dla wersji) -> timer_now() - t0
 *   -> bitonic_report
 */

#include "verify.h"

#define BITONIC_LOG2_N_MAX 31
#define BITONIC_P_MAX      1024

/* Rodzaj wersji: jak traktować argument p. */
typedef enum {
    BITONIC_SEQUENTIAL = 0, /* p ignorowane (z ostrzeżeniem), zapisywane p = 1 */
    BITONIC_PARALLEL   = 1  /* p = liczba workerów, potęga dwójki, 1..min(n, P_MAX) */
} bitonic_kind_t;

/* Argumenty wywołania: <log2_n> <p> <seed> [results.csv] [run_id]. */
typedef struct {
    const char *version;   /* nazwa wersji: seq, omp, proc, ... (kolumna version w CSV) */
    int log2_n;
    long n;                /* n = 2^log2_n */
    int p;                 /* liczba workerów (seq: 1) */
    int seed;
    int run_id;
    const char *csv_path;  /* argv[4] albo default_csv */
    char default_csv[64];  /* results/<version>.csv */
} bitonic_args_t;

/*
 * Parsowanie i walidacja argumentów. Przy błędzie wypisuje usage
 * i zwraca -1 (main powinien zwrócić 2), inaczej 0.
 */
int bitonic_parse_args(int argc, char **argv, const char *version,
                       bitonic_kind_t kind, bitonic_args_t *args);

/* Deterministyczne dane wejściowe: ten sam seed = ta sama tablica w każdej wersji. */
void gen_data(double *a, long n, int seed);

/* Czas monotoniczny w sekundach. */
double timer_now(void);

/*
 * Po sortowaniu: weryfikacja (Cauchy + residual), zwolnienie ref, wypisanie
 * wyniku na stdout i dopisanie wiersza do CSV. run_ok = 0, jeśli sama wersja
 * zgłosiła błąd (np. worker się nie powiódł). Zwraca kod wyjścia dla main (0/1).
 */
int bitonic_report(const bitonic_args_t *args, double time_s,
                   const double *sorted, bitonic_ref_t *ref, int run_ok);

/* Dopisanie wiersza wyniku do CSV (nagłówek, jeśli plik jest nowy). */
int append_result_csv(const char *path, const char *version, long n, int p,
                      int run, int seed, double time_s, double cauchy_norm,
                      double residual, int ok);

#endif /* RUN_H */

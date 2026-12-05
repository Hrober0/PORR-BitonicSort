#ifndef BITONIC_COMMON_H
#define BITONIC_COMMON_H

/* Wspólny interfejs sortowania bitonicznego. */

#include <stdint.h>

/* Próg n dla porównania z qsort. */
#define BITONIC_QSORT_MAX_N (1L << 25)

/* Deterministyczne generowanie tablicy. */
void gen_data(double *a, long n, int seed);

/* Kierunek sortowania / porównania. */
typedef enum {
    BITONIC_DESC = 0, /* malejąco: po compare_exchange a[i] >= a[j] */
    BITONIC_ASC  = 1  /* rosnąco:  po compare_exchange a[i] <= a[j] */
} bitonic_dir_t;

/*
 * Kierunek w sieci bitonicznej dla elementu (lub bloku) o indeksie idx
 * przy budowie ciągu bitonicznego długości k: bit k indeksu wybiera kierunek.
 */
static inline bitonic_dir_t bitonic_dir(long idx, long k)
{
    /* (idx & k) == 0 daje 1 (BITONIC_ASC) albo 0 (BITONIC_DESC). */
    return (bitonic_dir_t)((idx & k) == 0);
}

/*
 * Zamiana pary a[i], a[j] (i < j), jeśli nie są w kolejności dir.
 * Bez rozgałęzienia po kierunku: (a[i] > a[j]) to 0/1, a dir to 0/1
 * (BITONIC_DESC/BITONIC_ASC), więc zamiana zachodzi, gdy są równe.
 */
static inline void compare_exchange(double *a, long i, long j, bitonic_dir_t dir)
{
    if ((a[i] > a[j]) == dir) {
        double tmp = a[i];
        a[i] = a[j];
        a[j] = tmp;
    }
}

/*
 * Która połowa zostaje po compare-split dwóch posortowanych bloków
 * (blok-owy odpowiednik compare_exchange w wersjach równoległych).
 */
typedef enum {
    BITONIC_KEEP_HIGH = 0, /* m największych elementów */
    BITONIC_KEEP_LOW  = 1  /* m najmniejszych elementów */
} bitonic_half_t;

/*
 * Połowa dla bloku rank w parze z partner przy kierunku dir:
 * rosnąco mniejszy rank bierze dolną połowę, malejąco odwrotnie.
 */
static inline bitonic_half_t bitonic_half(long rank, long partner, bitonic_dir_t dir)
{
    return (rank < partner) == dir;
}

/* Sekwencyjne sortowanie bitoniczne (rosnąco). */
void bitonic_sort_seq(double *a, long n);

/* Scalanie bitoniczne ciągu bitonicznego w kierunku dir. */
void bitonic_merge_seq(double *a, long n, bitonic_dir_t dir);

/*
 * Compare-split dwóch posortowanych rosnąco bloków po m elementów
 * (używane przez wszystkie wersje równoległe). Wynik w out (rosnąco):
 * m najmniejszych (BITONIC_KEEP_LOW) albo m największych (BITONIC_KEEP_HIGH).
 */
void bitonic_merge_split(const double *mine, const double *other, double *out,
                         long m, bitonic_half_t half);

/* Czas monotoniczny w sekundach. */
double timer_now(void);

/* Norma różnicy po dodatkowym scaleniu. */
double check_cauchy(const double *sorted, long n);

/* Odległość wyniku od referencji. */
double check_residual(const double *sorted, const double *original, long n);

/* Suma i XOR bitów tablicy. */
void array_checksum(const double *a, long n, uint64_t *sum_bits, uint64_t *xor_bits);

/* Weryfikacja dużego n przez sumę kontrolną. */
double check_residual_checksum(const double *sorted, long n,
                               uint64_t sum_bits, uint64_t xor_bits);

/* Dopisanie wyniku do CSV. */
int append_result_csv(const char *path, const char *version, long n, int p,
                      int run, int seed, double time_s, double cauchy_norm,
                      double residual, int ok);

#endif /* BITONIC_COMMON_H */

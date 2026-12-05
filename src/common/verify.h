#ifndef VERIFY_H
#define VERIFY_H

/*
 * WERYFIKACJA: sprawdzenie poprawności wyniku (wymagane przez zasady projektu).
 * Nie wchodzi do mierzonego czasu.
 */

#include <stdint.h>

/* Próg n dla porównania z qsort; powyżej tylko suma kontrolna + brak inwersji. */
#define BITONIC_QSORT_MAX_N (1L << 25)

/* Referencja zapamiętana przed sortowaniem: kopia wejścia albo suma kontrolna. */
typedef struct {
    long n;
    double *copy;       /* kopia wejścia (n <= BITONIC_QSORT_MAX_N), inaczej NULL */
    uint64_t sum_bits;  /* suma kontrolna (n > BITONIC_QSORT_MAX_N) */
    uint64_t xor_bits;
} bitonic_ref_t;

/* Zapamiętanie referencji dla nieposortowanego a. Zwraca 0 albo -1 (brak pamięci). */
int bitonic_ref_init(bitonic_ref_t *ref, const double *a, long n);

/* Residual posortowanego wyniku względem referencji (0 = poprawny). */
double bitonic_ref_residual(const bitonic_ref_t *ref, const double *sorted);

/* Zwolnienie referencji. */
void bitonic_ref_free(bitonic_ref_t *ref);

/* Kryterium Cauchy'ego: norma różnicy po dodatkowym scaleniu (0 = poprawny). */
double check_cauchy(const double *sorted, long n);

/* Odległość wyniku od qsort kopii wejścia (0 = poprawny). */
double check_residual(const double *sorted, const double *original, long n);

/* Suma i XOR bitów tablicy. */
void array_checksum(const double *a, long n, uint64_t *sum_bits, uint64_t *xor_bits);

/* Weryfikacja dużego n przez sumę kontrolną i brak inwersji (0 = poprawny). */
double check_residual_checksum(const double *sorted, long n,
                               uint64_t sum_bits, uint64_t xor_bits);

#endif /* VERIFY_H */

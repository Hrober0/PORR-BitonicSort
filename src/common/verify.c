/* WERYFIKACJA: sprawdzenie poprawności wyniku (patrz verify.h). */

#include "verify.h"
#include "bitonic.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Alokacja tablicy double. */
static int alloc_doubles(long n, double **out)
{
    if (n <= 0 || (unsigned long)n > ULONG_MAX / sizeof(double)) {
        return -1;
    }
    *out = (double *)malloc((size_t)n * sizeof(double));
    return (*out == NULL) ? -1 : 0;
}

/* Porównanie wartości double. */
static int same_double(double x, double y)
{
    uint64_t bx;
    uint64_t by;

    if (x == y) {
        return 1;
    }
    bx = 0;
    by = 0;
    memcpy(&bx, &x, sizeof(bx));
    memcpy(&by, &y, sizeof(by));
    return bx == by;
}

/* Odległość euklidesowa tablic. */
static double euclidean_diff(const double *x, const double *y, long n)
{
    double sum_sq;
    long i;

    sum_sq = 0.0;
    for (i = 0; i < n; i++) {
        double d;

        if (same_double(x[i], y[i])) {
            continue;
        }
        d = x[i] - y[i];
        if (!isfinite(d)) {
            return INFINITY;
        }
        sum_sq += d * d;
    }
    if (!isfinite(sum_sq)) {
        return INFINITY;
    }
    return sqrt(sum_sq);
}

/* Liczba sąsiednich inwersji. */
static long count_adjacent_inversions(const double *a, long n)
{
    long count;
    long i;

    count = 0;
    for (i = 0; i + 1 < n; i++) {
        if (!(a[i] <= a[i + 1])) {
            count++;
        }
    }
    return count;
}

/* Komparator dla qsort. */
static int compare_doubles(const void *lhs, const void *rhs)
{
    double x;
    double y;

    x = *(const double *)lhs;
    y = *(const double *)rhs;
    if (x < y) {
        return -1;
    }
    if (x > y) {
        return 1;
    }
    return 0;
}

/* Suma i XOR bitów tablicy. */
void array_checksum(const double *a, long n, uint64_t *sum_bits, uint64_t *xor_bits)
{
    uint64_t sum;
    uint64_t xorb;
    long i;

    sum = 0;
    xorb = 0;
    if (a != NULL && n > 0) {
        for (i = 0; i < n; i++) {
            uint64_t bits;

            bits = 0;
            memcpy(&bits, &a[i], sizeof(bits));
            sum += bits;
            xorb ^= bits;
        }
    }
    if (sum_bits != NULL) {
        *sum_bits = sum;
    }
    if (xor_bits != NULL) {
        *xor_bits = xorb;
    }
}

/* Norma różnicy po dodatkowym scaleniu. */
double check_cauchy(const double *sorted, long n)
{
    double *work;
    double norm;

    if (sorted == NULL || n < 0) {
        return INFINITY;
    }
    if (n <= 1) {
        return 0.0;
    }

    if (alloc_doubles(n, &work) != 0) {
        fprintf(stderr, "check_cauchy: out of memory for n=%ld\n", n);
        return INFINITY;
    }

    memcpy(work, sorted, (size_t)n * sizeof(double));
    bitonic_merge_seq(work, n, BITONIC_ASC);
    norm = euclidean_diff(work, sorted, n);
    free(work);
    return norm;
}

/* Weryfikacja dużego n przez sumę kontrolną. */
double check_residual_checksum(const double *sorted, long n,
                               uint64_t sum_bits, uint64_t xor_bits)
{
    uint64_t got_sum;
    uint64_t got_xor;
    long inversions;

    if (sorted == NULL || n < 0) {
        return INFINITY;
    }
    if (n == 0) {
        return 0.0;
    }

    inversions = count_adjacent_inversions(sorted, n);
    array_checksum(sorted, n, &got_sum, &got_xor);

    if (inversions == 0 && got_sum == sum_bits && got_xor == xor_bits) {
        return 0.0;
    }
    if (inversions > 0) {
        return (double)inversions;
    }
    return 1.0;
}

/* Odległość wyniku od referencji. */
double check_residual(const double *sorted, const double *original, long n)
{
    double *ref;
    double norm;
    long inversions;
    uint64_t sum_bits;
    uint64_t xor_bits;

    if (sorted == NULL || original == NULL || n < 0) {
        return INFINITY;
    }
    if (n == 0) {
        return 0.0;
    }

    if (n > BITONIC_QSORT_MAX_N) {
        array_checksum(original, n, &sum_bits, &xor_bits);
        return check_residual_checksum(sorted, n, sum_bits, xor_bits);
    }

    if (alloc_doubles(n, &ref) != 0) {
        fprintf(stderr, "check_residual: out of memory for n=%ld\n", n);
        return INFINITY;
    }
    memcpy(ref, original, (size_t)n * sizeof(double));
    qsort(ref, (size_t)n, sizeof(double), compare_doubles);

    norm = euclidean_diff(sorted, ref, n);
    inversions = count_adjacent_inversions(sorted, n);
    free(ref);

    if (inversions > 0 && norm == 0.0) {
        return 1.0;
    }
    return norm;
}

/* Zapamiętanie referencji dla nieposortowanego a. */
int bitonic_ref_init(bitonic_ref_t *ref, const double *a, long n)
{
    ref->n = n;
    ref->copy = NULL;
    ref->sum_bits = 0;
    ref->xor_bits = 0;

    if (n <= BITONIC_QSORT_MAX_N) {
        if (alloc_doubles(n, &ref->copy) != 0) {
            fprintf(stderr, "error: failed to allocate the reference copy\n");
            return -1;
        }
        memcpy(ref->copy, a, (size_t)n * sizeof(double));
    } else {
        array_checksum(a, n, &ref->sum_bits, &ref->xor_bits);
    }
    return 0;
}

/* Residual posortowanego wyniku względem referencji. */
double bitonic_ref_residual(const bitonic_ref_t *ref, const double *sorted)
{
    if (ref->copy != NULL) {
        return check_residual(sorted, ref->copy, ref->n);
    }
    return check_residual_checksum(sorted, ref->n, ref->sum_bits, ref->xor_bits);
}

/* Zwolnienie referencji. */
void bitonic_ref_free(bitonic_ref_t *ref)
{
    free(ref->copy);
    ref->copy = NULL;
}

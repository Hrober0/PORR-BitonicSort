/* ALGORYTM: sortowanie bitoniczne (patrz bitonic.h). */

#include "bitonic.h"

#include <stddef.h>

/* Sekwencyjne sortowanie bitoniczne. */
void bitonic_sort_seq(double *a, long n)
{
    long k;
    long j;
    long i;

    if (a == NULL || n <= 1) {
        return;
    }

    for (k = 2; k <= n; k <<= 1) {
        for (j = k >> 1; j > 0; j >>= 1) {
            for (i = 0; i < n; i++) {
                long l = i ^ j;
                if (l > i) {
                    compare_exchange(a, i, l, bitonic_dir(i, k));
                }
            }
        }
    }
}

/* Scalanie bitoniczne ciągu bitonicznego w kierunku dir. */
void bitonic_merge_seq(double *a, long n, bitonic_dir_t dir)
{
    long j;
    long i;

    if (a == NULL || n <= 1) {
        return;
    }

    for (j = n >> 1; j > 0; j >>= 1) {
        for (i = 0; i < n; i++) {
            long l = i ^ j;
            if (l > i) {
                compare_exchange(a, i, l, dir);
            }
        }
    }
}

/*
 * Compare-split dwóch posortowanych rosnąco bloków po m elementów.
 * half = BITONIC_KEEP_LOW:  do out trafia m najmniejszych elementów z mine i other,
 * half = BITONIC_KEEP_HIGH: m największych. Wynik w out jest posortowany rosnąco.
 */
void bitonic_merge_split(const double *mine, const double *other, double *out,
                         long m, bitonic_half_t half)
{
    long i;
    long j;
    long k;

    if (half == BITONIC_KEEP_LOW) {
        i = 0;
        j = 0;
        for (k = 0; k < m; k++) {
            if (mine[i] <= other[j]) {
                out[k] = mine[i++];
            } else {
                out[k] = other[j++];
            }
        }
    } else {
        i = m - 1;
        j = m - 1;
        for (k = m - 1; k >= 0; k--) {
            if (mine[i] >= other[j]) {
                out[k] = mine[i--];
            } else {
                out[k] = other[j--];
            }
        }
    }
}

/* Równoległe sortowanie bitoniczne na wątkach: OpenMP (pamięć wspólna procesu). */

#include "bitonic.h"
#include "run.h"
#include "verify.h"

#include <omp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VERSION_NAME "omp"

/*
 * Praca jednego wątku (rank 0..p-1), wywoływana wewnątrz regionu równoległego:
 * 1) sortuje swój blok n/p funkcją bitonic_sort_seq,
 * 2) wykonuje log p * (log p + 1) / 2 kroków compare-split z partnerem rank ^ j.
 * Ustawia *is_error, jeśli coś się nie udało. Każdy wątek musi dojść do każdej
 * bariery, dlatego błąd nie przerywa pętli w połowie, tylko jest sprawdzany
 * przez wszystkie wątki po tej samej barierze.
 */
static void worker(int rank, int p, double *a, long n, bool *is_error)
{
    long m;
    double *my_block;
    double *tmp;
    bool any_thread_failed;
    int k;
    int j;

    m = n / p;
    my_block = a + (long)rank * m;

    bitonic_sort_seq(my_block, m);
    if (p == 1) {
        return;
    }

    /* Prywatny bufor wątku (zmienna lokalna = prywatna w regionie równoległym). */
    tmp = (double *)malloc((size_t)m * sizeof(double));
    if (tmp == NULL) {
        #pragma omp atomic write
        *is_error = true;
    }
    /* Wszystkie bloki posortowane lub błąd alokacji widoczny dla wszystkich. */
    #pragma omp barrier
    #pragma omp atomic read
    any_thread_failed = *is_error;
    if (any_thread_failed) {
        free(tmp);
        return;
    }

    /* Sieć bitoniczna na poziomie bloków: "elementem" jest cały blok. */
    for (k = 2; k <= p; k <<= 1) {
        for (j = k >> 1; j > 0; j >>= 1) {
            int partner = rank ^ j;
            bitonic_half_t half = bitonic_half(rank, partner, bitonic_dir(rank, k));

            /* Czytamy blok partnera, piszemy tylko do prywatnego tmp. */
            bitonic_merge_split(my_block, a + (long)partner * m, tmp, m, half);
            /* Partner musi skończyć czytać nasz blok, zanim go nadpiszemy. */
            #pragma omp barrier
            memcpy(my_block, tmp, (size_t)m * sizeof(double));
            /* Wszyscy muszą zapisać wynik, zanim ktoś zacznie kolejny krok. */
            #pragma omp barrier
        }
    }

    free(tmp);
}

/* Uruchomienie zespołu p wątków. Zwraca 0 przy sukcesie. */
static int run_parallel(int p, double *a, long n)
{
    bool is_error = false;

    /* Dokładnie p wątków: bez dynamicznego zmniejszania zespołu. */
    omp_set_dynamic(0);

    #pragma omp parallel num_threads(p) default(none) shared(a, n, p, is_error)
    {
        /*
         * Środowisko (np. OMP_THREAD_LIMIT) może dać mniej wątków niż p.
         * Wtedy podział na bloki byłby zły - wszystkie wątki widzą tę samą
         * liczbę, więc wszystkie zgodnie pomijają pracę.
         */
        if (omp_get_num_threads() != p) {
            #pragma omp atomic write
            is_error = true;
        } else {
            worker(omp_get_thread_num(), p, a, n, &is_error);
        }
    }
    /* Koniec regionu równoległego = niejawna bariera: wszystkie wątki skończyły. */
    return is_error ? -1 : 0;
}

int main(int argc, char **argv)
{
    bitonic_args_t args;
    bitonic_ref_t reference;
    double *data;
    double start_time;
    double sort_time_s;
    int parallel_status;
    int exit_code;

    if (bitonic_parse_args(argc, argv, VERSION_NAME, BITONIC_PARALLEL, &args) != 0) {
        return 2;
    }

    /* Zwykły malloc wystarcza: wątki dzielą przestrzeń adresową procesu. */
    data = (double *)malloc((size_t)args.n * sizeof(double));
    if (data == NULL) {
        fprintf(stderr, "error: failed to allocate %ld doubles\n", args.n);
        return 1;
    }
    gen_data(data, args.n, args.seed);
    if (bitonic_ref_init(&reference, data, args.n) != 0) {
        free(data);
        return 1;
    }

    /* Czas obejmuje start zespołu wątków, sortowanie, compare-split i join. */
    start_time = timer_now();
    parallel_status = run_parallel(args.p, data, args.n);
    sort_time_s = timer_now() - start_time;
    if (parallel_status != 0) {
        fprintf(stderr, "error: the parallel region failed "
                        "(allocation error or fewer than p threads)\n");
    }

    exit_code = bitonic_report(&args, sort_time_s, data, &reference, parallel_status == 0);
    free(data);
    return exit_code;
}

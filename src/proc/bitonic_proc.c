/* Równoległe sortowanie bitoniczne na procesach: fork() + pamięć współdzielona mmap. */

#define _GNU_SOURCE

#include "bitonic_common.h"

#include <errno.h>
#include <limits.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define VERSION_NAME "proc"
#define DEFAULT_CSV  "results/proc.csv"
#define DEFAULT_RUN  1
#define LOG2_N_MAX   31
#define P_MAX        1024

/* Dane współdzielone przez wszystkie procesy (w mmap). */
typedef struct {
    pthread_barrier_t barrier; /* bariera między procesami */
    int error;                 /* != 0, jeśli któryś proces miał błąd */
} shared_ctl_t;

/* Instrukcja wywołania. */
static void usage(const char *argv0)
{
    fprintf(stderr,
            "usage: %s <log2_n> <p> <seed> [results.csv] [run_id]\n"
            "  log2_n       n = 2^log2_n, integer in 0..%d\n"
            "  p            number of processes, power of two, 1..min(n, %d)\n"
            "  seed         LCG seed (same seed => same input in every version)\n"
            "  results.csv  output CSV (default: %s)\n"
            "  run_id       run number written to the CSV (default: %d)\n",
            argv0, LOG2_N_MAX, P_MAX, DEFAULT_CSV, DEFAULT_RUN);
}

/* Parsowanie liczby całkowitej. */
static int parse_i32(const char *text, int *out)
{
    char *end;
    long value;

    errno = 0;
    value = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' ||
        value < (long)INT_MIN || value > (long)INT_MAX) {
        return -1;
    }
    *out = (int)value;
    return 0;
}

/* Alokacja pamięci współdzielonej (widocznej po fork we wszystkich procesach). */
static void *shared_alloc(size_t bytes)
{
    void *ptr;

    ptr = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
               MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    return (ptr == MAP_FAILED) ? NULL : ptr;
}

/*
 * Compare-split dwóch posortowanych rosnąco bloków po m elementów.
 * half = BITONIC_KEEP_LOW:  do out trafia m najmniejszych elementów z mine i other,
 * half = BITONIC_KEEP_HIGH: m największych. Wynik w out jest posortowany rosnąco.
 */
static void merge_split(const double *mine, const double *other, double *out,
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

/*
 * Praca jednego procesu (rank 0..p-1):
 * 1) sortuje swój blok n/p funkcją bitonic_sort_seq,
 * 2) wykonuje log p * (log p + 1) / 2 kroków compare-split z partnerem rank ^ j.
 * Zwraca 0 przy sukcesie.
 */
static int worker(int rank, int p, double *a, long n, shared_ctl_t *ctl)
{
    long m;
    double *my_block;
    double *tmp;
    int k;
    int j;

    m = n / p;
    my_block = a + (long)rank * m;

    bitonic_sort_seq(my_block, m);
    if (p == 1) {
        return 0;
    }

    /* Prywatny bufor procesu (po fork każdy proces ma swój). */
    tmp = (double *)malloc((size_t)m * sizeof(double));
    if (tmp == NULL) {
        ctl->error = 1;
    }
    pthread_barrier_wait(&ctl->barrier);
    if (ctl->error) {
        free(tmp);
        return 1;
    }

    /* Sieć bitoniczna na poziomie bloków: "elementem" jest cały blok. */
    for (k = 2; k <= p; k <<= 1) {
        for (j = k >> 1; j > 0; j >>= 1) {
            int partner = rank ^ j;
            bitonic_half_t half = bitonic_half(rank, partner, bitonic_dir(rank, k));

            /* Czytamy blok partnera, piszemy tylko do prywatnego tmp. */
            merge_split(my_block, a + (long)partner * m, tmp, m, half);
            /* Partner musi skończyć czytać nasz blok, zanim go nadpiszemy. */
            pthread_barrier_wait(&ctl->barrier);
            memcpy(my_block, tmp, (size_t)m * sizeof(double));
            /* Wszyscy muszą zapisać wynik, zanim ktoś zacznie kolejny krok. */
            pthread_barrier_wait(&ctl->barrier);
        }
    }

    free(tmp);
    return 0;
}

/* Uruchomienie p procesów: rodzic = rank 0, dzieci = rank 1..p-1. */
static int run_parallel(int p, double *a, long n, shared_ctl_t *ctl)
{
    pid_t pids[P_MAX];
    int rank;
    int created;
    int rc;
    int r;

    created = 0;
    for (rank = 1; rank < p; rank++) {
        pid_t pid = fork();

        if (pid < 0) {
            /* Nie da się utworzyć wszystkich procesów - bariera by się zablokowała. */
            perror("fork");
            for (r = 0; r < created; r++) {
                kill(pids[r], SIGKILL);
                waitpid(pids[r], NULL, 0);
            }
            return -1;
        }
        if (pid == 0) {
            /* Proces potomny: wykonuje swoją część i kończy się przez _exit. */
            _exit(worker(rank, p, a, n, ctl) == 0 ? 0 : 1);
        }
        pids[created++] = pid;
    }

    rc = worker(0, p, a, n, ctl);

    for (r = 0; r < created; r++) {
        int status;

        if (waitpid(pids[r], &status, 0) < 0 ||
            !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            rc = -1;
        }
    }
    return rc;
}

int main(int argc, char **argv)
{
    int log2_n;
    int p;
    int seed;
    int run_id;
    int ok;
    int csv_rc;
    int par_rc;
    long n;
    size_t bytes;
    const char *csv_path;
    double *a;
    double *original;
    shared_ctl_t *ctl;
    pthread_barrierattr_t battr;
    uint64_t sum_bits;
    uint64_t xor_bits;
    double t0;
    double t1;
    double time_s;
    double cauchy_norm;
    double residual;

    if (argc < 4 || argc > 6) {
        usage(argv[0]);
        return 2;
    }
    if (parse_i32(argv[1], &log2_n) != 0 || log2_n < 0 || log2_n > LOG2_N_MAX) {
        fprintf(stderr, "error: log2_n must be an integer in 0..%d\n", LOG2_N_MAX);
        usage(argv[0]);
        return 2;
    }
    n = 1L << log2_n;
    if (parse_i32(argv[2], &p) != 0 || p < 1 || p > P_MAX ||
        (p & (p - 1)) != 0 || (long)p > n) {
        fprintf(stderr, "error: p must be a power of two in 1..min(n, %d)\n", P_MAX);
        usage(argv[0]);
        return 2;
    }
    if (parse_i32(argv[3], &seed) != 0) {
        fprintf(stderr, "error: seed must be an integer\n");
        usage(argv[0]);
        return 2;
    }

    csv_path = DEFAULT_CSV;
    run_id = DEFAULT_RUN;
    if (argc >= 5) {
        csv_path = argv[4];
        if (csv_path[0] == '\0') {
            fprintf(stderr, "error: results.csv path is empty\n");
            return 2;
        }
    }
    if (argc >= 6 && parse_i32(argv[5], &run_id) != 0) {
        fprintf(stderr, "error: run_id must be an integer\n");
        usage(argv[0]);
        return 2;
    }

    if ((unsigned long)n > ULONG_MAX / sizeof(double)) {
        fprintf(stderr, "error: n=%ld does not fit in memory\n", n);
        return 1;
    }
    bytes = (size_t)n * sizeof(double);

    /* Tablica i struktura sterująca w pamięci współdzielonej. */
    a = (double *)shared_alloc(bytes);
    ctl = (shared_ctl_t *)shared_alloc(sizeof(shared_ctl_t));
    if (a == NULL || ctl == NULL) {
        fprintf(stderr, "error: mmap failed for n=%ld\n", n);
        return 1;
    }
    ctl->error = 0;

    /* Bariera dzielona między procesami (PTHREAD_PROCESS_SHARED). */
    if (pthread_barrierattr_init(&battr) != 0 ||
        pthread_barrierattr_setpshared(&battr, PTHREAD_PROCESS_SHARED) != 0 ||
        pthread_barrier_init(&ctl->barrier, &battr, (unsigned)p) != 0) {
        fprintf(stderr, "error: cannot create a process-shared barrier\n");
        return 1;
    }
    pthread_barrierattr_destroy(&battr);

    gen_data(a, n, seed);

    /* Kopia wejścia albo suma kontrolna, zależnie od n (jak w wersji seq). */
    original = NULL;
    sum_bits = 0;
    xor_bits = 0;
    if (n <= BITONIC_QSORT_MAX_N) {
        original = (double *)malloc(bytes);
        if (original == NULL) {
            fprintf(stderr, "error: failed to allocate the reference copy\n");
            return 1;
        }
        memcpy(original, a, bytes);
    } else {
        array_checksum(a, n, &sum_bits, &xor_bits);
    }

    fprintf(stderr, "bitonic_proc: sorting n=%ld (p=%d, seed=%d, run=%d)\n",
            n, p, seed, run_id);
    fflush(stderr);
    fflush(stdout); /* żeby dzieci nie powieliły buforów stdio */

    /* Czas obejmuje tworzenie procesów, sortowanie, compare-split i waitpid. */
    t0 = timer_now();
    par_rc = run_parallel(p, a, n, ctl);
    t1 = timer_now();
    time_s = t1 - t0;

    if (par_rc != 0) {
        fprintf(stderr, "error: a worker process failed\n");
    }

    cauchy_norm = check_cauchy(a, n);
    if (original != NULL) {
        residual = check_residual(a, original, n);
        free(original);
    } else {
        residual = check_residual_checksum(a, n, sum_bits, xor_bits);
    }

    pthread_barrier_destroy(&ctl->barrier);
    munmap(ctl, sizeof(shared_ctl_t));
    munmap(a, bytes);

    ok = (par_rc == 0 && cauchy_norm == 0.0 && residual == 0.0);

    printf("n=%ld\n", n);
    printf("p=%d\n", p);
    printf("time_s=%.6f\n", time_s);
    printf("cauchy_norm=%.6e\n", cauchy_norm);
    printf("residual=%.6e\n", residual);
    printf("status=%s\n", ok ? "OK" : "FAIL");

    csv_rc = append_result_csv(csv_path, VERSION_NAME, n, p, run_id,
                               seed, time_s, cauchy_norm, residual, ok);
    if (csv_rc != 0) {
        return 1;
    }
    return ok ? 0 : 1;
}

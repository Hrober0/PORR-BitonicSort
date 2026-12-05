/* RAMA PROGRAMU: argumenty, dane, czas, raport + CSV (patrz run.h). */

#define _POSIX_C_SOURCE 200809L

#include "run.h"

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Instrukcja wywołania. */
static void usage(const char *argv0, const char *version, bitonic_kind_t kind)
{
    fprintf(stderr,
            "usage: %s <log2_n> <p> <seed> [results.csv] [run_id]\n"
            "  log2_n       n = 2^log2_n, integer in 0..%d\n",
            argv0, BITONIC_LOG2_N_MAX);
    if (kind == BITONIC_PARALLEL) {
        fprintf(stderr,
                "  p            number of workers, power of two, 1..min(n, %d)\n",
                BITONIC_P_MAX);
    } else {
        fprintf(stderr,
                "  p            worker count (sequential version records p=1)\n");
    }
    fprintf(stderr,
            "  seed         LCG seed (same seed => same input in every version)\n"
            "  results.csv  output CSV (default: results/%s.csv)\n"
            "  run_id       run number written to the CSV (default: 1)\n",
            version);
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

/* Parsowanie i walidacja argumentów. */
int bitonic_parse_args(int argc, char **argv, const char *version,
                       bitonic_kind_t kind, bitonic_args_t *args)
{
    int p_arg;

    args->version = version;
    snprintf(args->default_csv, sizeof(args->default_csv), "results/%s.csv", version);
    args->csv_path = args->default_csv;
    args->run_id = 1;

    if (argc < 4 || argc > 6) {
        usage(argv[0], version, kind);
        return -1;
    }
    if (parse_i32(argv[1], &args->log2_n) != 0 ||
        args->log2_n < 0 || args->log2_n > BITONIC_LOG2_N_MAX) {
        fprintf(stderr, "error: log2_n must be an integer in 0..%d\n", BITONIC_LOG2_N_MAX);
        usage(argv[0], version, kind);
        return -1;
    }
    args->n = 1L << args->log2_n;
    if ((unsigned long)args->n > ULONG_MAX / sizeof(double)) {
        fprintf(stderr, "error: n=%ld does not fit in memory\n", args->n);
        return -1;
    }

    if (parse_i32(argv[2], &p_arg) != 0) {
        fprintf(stderr, "error: p must be an integer\n");
        usage(argv[0], version, kind);
        return -1;
    }
    if (kind == BITONIC_PARALLEL) {
        if (p_arg < 1 || p_arg > BITONIC_P_MAX ||
            (p_arg & (p_arg - 1)) != 0 || (long)p_arg > args->n) {
            long max_p = (args->n < BITONIC_P_MAX) ? args->n : BITONIC_P_MAX;
            fprintf(stderr, "error: p=%d must be a power of two in 1..%ld\n", p_arg, max_p);
            usage(argv[0], version, kind);
            return -1;
        }
        args->p = p_arg;
    } else {
        if (p_arg != 1) {
            fprintf(stderr,
                    "warning: sequential version ignores p=%d and records p=1\n",
                    p_arg);
        }
        args->p = 1;
    }

    if (parse_i32(argv[3], &args->seed) != 0) {
        fprintf(stderr, "error: seed must be an integer\n");
        usage(argv[0], version, kind);
        return -1;
    }
    if (argc >= 5) {
        if (argv[4][0] == '\0') {
            fprintf(stderr, "error: results.csv path is empty\n");
            return -1;
        }
        args->csv_path = argv[4];
    }
    if (argc >= 6 && parse_i32(argv[5], &args->run_id) != 0) {
        fprintf(stderr, "error: run_id must be an integer\n");
        usage(argv[0], version, kind);
        return -1;
    }

    fprintf(stderr, "bitonic_%s: sorting n=%ld (p=%d, seed=%d, run=%d)\n",
            version, args->n, args->p, args->seed, args->run_id);
    fflush(stderr);
    return 0;
}

/* Parametry generatora LCG. */
#define LCG_MULTIPLIER 6364136223846793005ULL
#define LCG_INCREMENT  1442695040888963407ULL

/* Deterministyczne dane wejściowe (własny LCG, nie rand()). */
void gen_data(double *a, long n, int seed)
{
    uint64_t state;
    long i;

    if (a == NULL || n <= 0) {
        return;
    }

    state = (uint64_t)(uint32_t)seed;
    for (i = 0; i < n; i++) {
        state = state * LCG_MULTIPLIER + LCG_INCREMENT;
        a[i] = (double)(state >> 11) * 0x1p-53;
    }
}

/* Czas monotoniczny w sekundach. */
double timer_now(void)
{
    struct timespec ts;

    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0.0;
    }
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

/* Weryfikacja, wypisanie wyniku i zapis do CSV. */
int bitonic_report(const bitonic_args_t *args, double time_s,
                   const double *sorted, bitonic_ref_t *ref, int run_ok)
{
    double cauchy_norm;
    double residual;
    int ok;

    cauchy_norm = check_cauchy(sorted, args->n);
    residual = bitonic_ref_residual(ref, sorted);
    bitonic_ref_free(ref);

    ok = (run_ok && cauchy_norm == 0.0 && residual == 0.0);

    printf("n=%ld\n", args->n);
    printf("p=%d\n", args->p);
    printf("time_s=%.6f\n", time_s);
    printf("cauchy_norm=%.6e\n", cauchy_norm);
    printf("residual=%.6e\n", residual);
    printf("status=%s\n", ok ? "OK" : "FAIL");

    if (append_result_csv(args->csv_path, args->version, args->n, args->p,
                          args->run_id, args->seed, time_s, cauchy_norm,
                          residual, ok) != 0) {
        return 1;
    }
    return ok ? 0 : 1;
}

/* Sprawdzenie, czy plik jest pusty. */
static int file_missing_or_empty(const char *path)
{
    FILE *fp;
    int c;

    fp = fopen(path, "r");
    if (fp == NULL) {
        return 1;
    }
    c = fgetc(fp);
    fclose(fp);
    return c == EOF;
}

/* Znacznik czasu UTC. */
static void format_utc_timestamp(char *buf, size_t buflen)
{
    time_t now;
    struct tm tm_utc;

    now = time(NULL);
    if (gmtime_r(&now, &tm_utc) == NULL ||
        strftime(buf, buflen, "%Y-%m-%dT%H:%M:%S", &tm_utc) == 0) {
        snprintf(buf, buflen, "1970-01-01T00:00:00");
    }
}

/* Dopisanie wyniku do CSV. */
int append_result_csv(const char *path, const char *version, long n, int p,
                      int run, int seed, double time_s, double cauchy_norm,
                      double residual, int ok)
{
    int write_header;
    FILE *fp;
    char timestamp[32];
    int rc;

    if (path == NULL || path[0] == '\0' || version == NULL) {
        fprintf(stderr, "append_result_csv: missing path or version\n");
        return -1;
    }

    write_header = file_missing_or_empty(path);
    fp = fopen(path, "a");
    if (fp == NULL) {
        fprintf(stderr, "append_result_csv: cannot open %s\n", path);
        return -1;
    }

    rc = 0;
    if (write_header) {
        if (fprintf(fp,
                    "version,n,p,run,seed,time_s,cauchy_norm,residual,ok,timestamp\n") < 0) {
            rc = -1;
        }
    }

    format_utc_timestamp(timestamp, sizeof(timestamp));
    if (rc == 0 &&
        fprintf(fp, "%s,%ld,%d,%d,%d,%.6f,%.6e,%.6e,%d,%s\n",
                version, n, p, run, seed, time_s, cauchy_norm, residual, ok,
                timestamp) < 0) {
        rc = -1;
    }

    if (fclose(fp) == EOF) {
        rc = -1;
    }
    if (rc != 0) {
        fprintf(stderr, "append_result_csv: write failed for %s\n", path);
    }
    return rc;
}

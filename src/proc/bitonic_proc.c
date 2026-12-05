#define _GNU_SOURCE

#include "bitonic_common.h"

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

typedef struct {
    pthread_barrier_t barrier;
    int error;
} shared_control_t;

void *shared_alloc(size_t bytes)
{
    void *ptr = mmap(NULL, bytes, PROT_READ | PROT_WRITE,
                     MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    return (ptr == MAP_FAILED) ? NULL : ptr;
}

shared_control_t *create_shared_control(int num_procs)
{
    shared_control_t *control = shared_alloc(sizeof(shared_control_t));
    if (control == NULL) {
        fprintf(stderr, "error: mmap failed for the control structure\n");
        return NULL;
    }
    control->error = 0;

    // PTHREAD_PROCESS_SHARED: bariera ma działać między procesami, a nie tylko wątkami
    pthread_barrierattr_t barrier_attr;
    if (pthread_barrierattr_init(&barrier_attr) != 0 ||
            pthread_barrierattr_setpshared(&barrier_attr, PTHREAD_PROCESS_SHARED) != 0 ||
            pthread_barrier_init(&control->barrier, &barrier_attr, (unsigned)num_procs) != 0) {
        fprintf(stderr, "error: cannot create a process-shared barrier\n");
        return NULL;
    }
    pthread_barrierattr_destroy(&barrier_attr);
    return control;
}

void destroy_shared_memory(double *data, size_t bytes, shared_control_t *control)
{
    munmap(control, sizeof(shared_control_t));
    munmap(data, bytes);
}

int worker(int process_index, int num_procs, double *data, long array_size, shared_control_t *control)
{
    long block_size = array_size / num_procs;
    double *my_block = data + process_index * block_size; // Wskaźnik na początek bloku we wspólnej tablicy

    bitonic_sort_seq(my_block, block_size);
    if (num_procs == 1) {
        return 0;
    }

    double *new_block = malloc((size_t)block_size * sizeof(double));
    if (new_block == NULL) {
        control->error = 1;
    }
    pthread_barrier_wait(&control->barrier);
    if (control->error) {
        free(new_block);
        return 1;
    }

    // k = liczba bloków w aktualnie porządkowanej grupie, j = odległość między indeksami porównywanych bloków
    for (int k = 2; k <= num_procs; k *= 2) {
        for (int j = k / 2; j > 0; j /= 2) {
            int partner_process_index = process_index ^ j;
            double *partner_block = data + partner_process_index * block_size;
            bitonic_half_t half_to_keep = bitonic_half(process_index, partner_process_index, bitonic_dir(process_index, k));

            bitonic_merge_split(my_block, partner_block, new_block, block_size, half_to_keep); // Obliczamy nową zawartość my_block i zapisujemy ją w new_block
            pthread_barrier_wait(&control->barrier); // Czekamy na zakończenie odczytów
            memcpy(my_block, new_block, (size_t)block_size * sizeof(double));
            pthread_barrier_wait(&control->barrier); // Czekamy na zakończenie zapisów
        }
    }

    free(new_block);
    return 0;
}

void kill_children(pid_t *pids, int count)
{
    for (int i = 0; i < count; i++) {
        kill(pids[i], SIGKILL);
        waitpid(pids[i], NULL, 0);
    }
}

int run_parallel(int num_procs, double *data, long array_size, shared_control_t *control)
{
    pid_t pids[num_procs];
    int created = 0;

    fflush(stdout);
    for (int process_index = 1; process_index < num_procs; process_index++) {
        pid_t pid = fork();

        if (pid < 0) {
            perror("fork");
            kill_children(pids, created);
            return -1;
        }
        if (pid == 0) {
            _exit(worker(process_index, num_procs, data, array_size, control));
        }
        pids[created] = pid;
        created++;
    }

    int result = worker(0, num_procs, data, array_size, control);

    for (int i = 0; i < created; i++) {
        int status;
        if (waitpid(pids[i], &status, 0) < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            result = -1;
        }
    }
    return result;
}

int main(int argc, char **argv)
{
    bitonic_args_t args;
    if (bitonic_parse_args(argc, argv, "proc", BITONIC_PARALLEL, &args) != 0) {
        return 2;
    }
    size_t bytes = (size_t)args.n * sizeof(double);

    double *data = shared_alloc(bytes);
    if (data == NULL) {
        fprintf(stderr, "error: mmap failed for n=%ld\n", args.n);
        return 1;
    }
    shared_control_t *control = create_shared_control(args.p);
    if (control == NULL) {
        return 1;
    }

    gen_data(data, args.n, args.seed);

    // Sortujemy w miejscu, więc wejście trzeba zapamiętać do sprawdzenia wyniku
    bitonic_ref_t ref;
    if (bitonic_ref_init(&ref, data, args.n) != 0) {
        return 1;
    }

    // Czas obejmuje tworzenie procesów, sortowanie, compare-split i waitpid
    double start_time = timer_now();
    int workers_status = run_parallel(args.p, data, args.n, control);
    double time_s = timer_now() - start_time;

    if (workers_status != 0) {
        fprintf(stderr, "error: a worker process failed\n");
    }

    int exit_code = bitonic_report(&args, time_s, data, &ref, workers_status == 0);
    destroy_shared_memory(data, bytes, control);
    return exit_code;
}

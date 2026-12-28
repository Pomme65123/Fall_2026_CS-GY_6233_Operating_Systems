#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>
#include <semaphore.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>

#define NUM_THREADS 4
#define NUM_POINTS  1000000

typedef struct {
    int count;
    sem_t sem;
} shared_data_t;

void *compute_area(void *arg) {
    shared_data_t *shared = (shared_data_t *)arg;

    unsigned int rand_state = (unsigned int)time(NULL);

    for (int i = 0; i < NUM_POINTS; i++) {
        double x = ((double)rand_r(&rand_state) / RAND_MAX) * 2.0 - 1.0;
        double y = ((double)rand_r(&rand_state) / RAND_MAX) * 2.0 - 1.0;

        if (x * x + y * y <= 1.0) {
            sem_wait(&shared->sem);
            shared->count++;
            sem_post(&shared->sem);
        }
    }

    return NULL;
}

int main(void) {
    shared_data_t *shared = mmap(NULL, sizeof(shared_data_t),
                                 PROT_READ | PROT_WRITE,
                                 MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (shared == MAP_FAILED) {
        perror("mmap");
        return 1;
    }

    shared->count = 0;

    if (sem_init(&shared->sem, 1, 1) != 0) {
        perror("sem_init");
        return 1;
    }

    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }

    pthread_t worker;
    if (pthread_create(&worker, NULL, compute_area, shared) != 0) {
        perror("pthread_create");
        return 1;
    }

    compute_area(shared);

    pthread_join(worker, NULL);

    if (pid == 0) {
        exit(0);
    } else {
        wait(NULL);

        double total_points = (double)NUM_THREADS * NUM_POINTS;
        double pi_estimate = 4.0 * shared->count / total_points;

        printf("Points inside circle: %d / %.0f\n", shared->count, total_points);
        printf("Estimated area:  %.6f\n", pi_estimate);

        sem_destroy(&shared->sem);
        munmap(shared, sizeof(shared_data_t));
    }

    return 0;
}
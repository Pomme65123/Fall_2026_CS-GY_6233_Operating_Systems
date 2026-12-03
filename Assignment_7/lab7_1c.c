#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <time.h>
#include <sys/mman.h>
#include <sys/wait.h>

#include <errno.h>
#include <limits.h>
#include <math.h>

#include <semaphore.h>
#include <signal.h>
#include <stdatomic.h>



#define BUF_SZ 5

struct shared_q {
    size_t in;
    size_t out;
    double buffer[BUF_SZ];
    sem_t empty;
    sem_t full;
    atomic_int producer_failed;
};

static int wait_semaphore(sem_t *sem) {
    while (sem_wait(sem) == -1) {
        if (errno != EINTR) {
            perror("sem_wait");
            return -1;
        }
    }
    return 0;
}

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <n> <d>\n", argv[0]);
        return EXIT_FAILURE;
    }

    char *end;
    errno = 0;
    long parsed_n = strtol(argv[1], &end, 10);
    if (errno != 0 || end == argv[1] || *end != '\0' ||
        parsed_n <= 1 || parsed_n > INT_MAX) {
        fprintf(stderr, "n must be an integer greater than 1.\n");
        return EXIT_FAILURE;
    }

    errno = 0;
    double d = strtod(argv[2], &end);
    if (errno != 0 || end == argv[2] || *end != '\0' || !isfinite(d)) {
        fprintf(stderr, "d must be a finite double.\n");
        return EXIT_FAILURE;
    }
    int n = (int)parsed_n;
    const float init_value = 91.1f;

    struct shared_q *shm_ptr = mmap(NULL, sizeof(*shm_ptr), PROT_READ | PROT_WRITE,
                                      MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (shm_ptr == MAP_FAILED) {
        perror("mmap");
        return EXIT_FAILURE;
    }

    shm_ptr->in = 0;
    shm_ptr->out = 0;
    atomic_init(&shm_ptr->producer_failed, 0);
    if (!atomic_is_lock_free(&shm_ptr->producer_failed)) {
        fprintf(stderr, "Process-shared failure flag is not lock-free.\n");
        munmap(shm_ptr, sizeof(*shm_ptr));
        return EXIT_FAILURE;
    }
    if (sem_init(&shm_ptr->empty, 1, BUF_SZ) == -1) {
        perror("sem_init");
        munmap(shm_ptr, sizeof(*shm_ptr));
        return EXIT_FAILURE;
    }
    if (sem_init(&shm_ptr->full, 1, 0) == -1) {
        perror("sem_init");
        sem_destroy(&shm_ptr->empty);
        munmap(shm_ptr, sizeof(*shm_ptr));
        return EXIT_FAILURE;
    }

    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        sem_destroy(&shm_ptr->full);
        sem_destroy(&shm_ptr->empty);
        munmap(shm_ptr, sizeof(*shm_ptr));
        return EXIT_FAILURE;
    }
    if (pid == 0) {
        unsigned int random_state = (unsigned int)time(NULL) ^ (unsigned int)getpid();

        for (int i = 0; i < n; i++) {
            int wait_time_ms = (int)(rand_r(&random_state) % 7000);
            struct timespec delay = {wait_time_ms / 1000,
                                     (wait_time_ms % 1000) * 1000000L};
            while (nanosleep(&delay, &delay) == -1) {
                if (errno != EINTR) {
                    perror("nanosleep");
                    goto producer_error;
                }
            }

            float element = init_value + (i * d);
            if (wait_semaphore(&shm_ptr->empty) == -1) {
                goto producer_error;
            }
            shm_ptr->buffer[shm_ptr->in] = (double)element;
            shm_ptr->in = (shm_ptr->in + 1) % BUF_SZ;
            if (sem_post(&shm_ptr->full) == -1) {
                perror("sem_post");
                goto producer_error;
            }
        }
        _exit(EXIT_SUCCESS);

producer_error:
        atomic_store(&shm_ptr->producer_failed, 1);
        if (sem_post(&shm_ptr->full) == -1) {
            perror("sem_post");
        }
        _exit(EXIT_FAILURE);
    }

    int result = EXIT_SUCCESS;
    for (int i = 0; i < n; i++) {
        if (wait_semaphore(&shm_ptr->full) == -1) {
            result = EXIT_FAILURE;
            break;
        }
        if (atomic_load(&shm_ptr->producer_failed)) {
            fprintf(stderr, "Producer failed before completing the sequence.\n");
            result = EXIT_FAILURE;
            break;
        }
        double element = shm_ptr->buffer[shm_ptr->out];
        shm_ptr->out = (shm_ptr->out + 1) % BUF_SZ;
        if (sem_post(&shm_ptr->empty) == -1) {
            perror("sem_post");
            result = EXIT_FAILURE;
            break;
        }
        if (printf("Received: %f\n", element) < 0 || fflush(stdout) == EOF) {
            perror("stdout");
            result = EXIT_FAILURE;
            break;
        }
    }

    if (result != EXIT_SUCCESS && kill(pid, SIGTERM) == -1 && errno != ESRCH) {
        perror("kill");
    }
    int status;
    pid_t waited;
    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);
    if (waited == -1) {
        perror("waitpid");
        result = EXIT_FAILURE;
    } else if (!WIFEXITED(status) || WEXITSTATUS(status) != EXIT_SUCCESS) {
        result = EXIT_FAILURE;
    }

    if (sem_destroy(&shm_ptr->full) == -1) {
        perror("sem_destroy");
        result = EXIT_FAILURE;
    }
    if (sem_destroy(&shm_ptr->empty) == -1) {
        perror("sem_destroy");
        result = EXIT_FAILURE;
    }
    if (munmap(shm_ptr, sizeof(*shm_ptr)) == -1) {
        perror("munmap");
        result = EXIT_FAILURE;
    }
    return result;
}

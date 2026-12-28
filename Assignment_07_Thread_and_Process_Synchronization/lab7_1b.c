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

#include <pthread.h>
#include <string.h>



#define BUF_SZ 5

struct shared_q {
    size_t in;
    size_t out;
    size_t count;
    double buffer[BUF_SZ];
    int producer_failed;
    int stop;
    pthread_mutex_t mutex;
    pthread_cond_t not_empty;
    pthread_cond_t not_full;
};

static void pthread_error(const char *operation, int error) {
    fprintf(stderr, "%s: %s\n", operation, strerror(error));
}

static int lock_queue(struct shared_q *shm_ptr) {
    int error = pthread_mutex_lock(&shm_ptr->mutex);
    if (error != 0) {
        pthread_error("pthread_mutex_lock", error);
        return -1;
    }
    return 0;
}

static int unlock_queue(struct shared_q *shm_ptr) {
    int error = pthread_mutex_unlock(&shm_ptr->mutex);
    if (error != 0) {
        pthread_error("pthread_mutex_unlock", error);
        return -1;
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
    shm_ptr->count = 0;
    shm_ptr->producer_failed = 0;
    shm_ptr->stop = 0;

    int result = EXIT_FAILURE;
    int mutex_ready = 0, not_empty_ready = 0, not_full_ready = 0;
    pthread_mutexattr_t mutex_attr;
    pthread_condattr_t cond_attr;
    int error = pthread_mutexattr_init(&mutex_attr);
    if (error != 0) {
        pthread_error("pthread_mutexattr_init", error);
        goto cleanup;
    }
    error = pthread_mutexattr_setpshared(&mutex_attr, PTHREAD_PROCESS_SHARED);
    if (error == 0) {
        error = pthread_mutex_init(&shm_ptr->mutex, &mutex_attr);
        if (error == 0) {
            mutex_ready = 1;
        } else {
            pthread_error("pthread_mutex_init", error);
        }
    } else {
        pthread_error("pthread_mutexattr_setpshared", error);
    }
    int destroy_error = pthread_mutexattr_destroy(&mutex_attr);
    if (destroy_error != 0) {
        pthread_error("pthread_mutexattr_destroy", destroy_error);
    }
    if (error != 0 || destroy_error != 0) {
        goto cleanup;
    }

    error = pthread_condattr_init(&cond_attr);
    if (error != 0) {
        pthread_error("pthread_condattr_init", error);
        goto cleanup;
    }
    error = pthread_condattr_setpshared(&cond_attr, PTHREAD_PROCESS_SHARED);
    if (error != 0) {
        pthread_error("pthread_condattr_setpshared", error);
    } else {
        error = pthread_cond_init(&shm_ptr->not_empty, &cond_attr);
        if (error == 0) {
            not_empty_ready = 1;
            error = pthread_cond_init(&shm_ptr->not_full, &cond_attr);
            if (error == 0) {
                not_full_ready = 1;
            }
        }
        if (error != 0) {
            pthread_error("pthread_cond_init", error);
        }
    }
    destroy_error = pthread_condattr_destroy(&cond_attr);
    if (destroy_error != 0) {
        pthread_error("pthread_condattr_destroy", destroy_error);
    }
    if (error != 0 || destroy_error != 0) {
        goto cleanup;
    }

    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        goto cleanup;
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
            if (lock_queue(shm_ptr) == -1) {
                goto producer_error;
            }
            while (shm_ptr->count == BUF_SZ && !shm_ptr->stop) {
                error = pthread_cond_wait(&shm_ptr->not_full, &shm_ptr->mutex);
                if (error != 0) {
                    pthread_error("pthread_cond_wait", error);
                    unlock_queue(shm_ptr);
                    goto producer_error;
                }
            }
            if (shm_ptr->stop) {
                unlock_queue(shm_ptr);
                _exit(EXIT_FAILURE);
            }
            shm_ptr->buffer[shm_ptr->in] = (double)element;
            shm_ptr->in = (shm_ptr->in + 1) % BUF_SZ;
            shm_ptr->count++;
            error = pthread_cond_signal(&shm_ptr->not_empty);
            if (error != 0) {
                pthread_error("pthread_cond_signal", error);
            }
            if (unlock_queue(shm_ptr) == -1 || error != 0) {
                goto producer_error;
            }
        }
        _exit(EXIT_SUCCESS);

producer_error:
        if (lock_queue(shm_ptr) == 0) {
            shm_ptr->producer_failed = 1;
            error = pthread_cond_signal(&shm_ptr->not_empty);
            if (error != 0) {
                pthread_error("pthread_cond_signal", error);
            }
            unlock_queue(shm_ptr);
        }
        _exit(EXIT_FAILURE);
    }

    result = EXIT_SUCCESS;
    for (int i = 0; i < n; i++) {
        if (lock_queue(shm_ptr) == -1) {
            result = EXIT_FAILURE;
            break;
        }
        while (shm_ptr->count == 0 && !shm_ptr->producer_failed) {
            error = pthread_cond_wait(&shm_ptr->not_empty, &shm_ptr->mutex);
            if (error != 0) {
                pthread_error("pthread_cond_wait", error);
                break;
            }
        }
        if (error != 0 || shm_ptr->producer_failed) {
            if (shm_ptr->producer_failed) {
                fprintf(stderr, "Producer failed before completing the sequence.\n");
            }
            unlock_queue(shm_ptr);
            result = EXIT_FAILURE;
            break;
        }
        double element = shm_ptr->buffer[shm_ptr->out];
        shm_ptr->out = (shm_ptr->out + 1) % BUF_SZ;
        shm_ptr->count--;
        error = pthread_cond_signal(&shm_ptr->not_full);
        if (error != 0) {
            pthread_error("pthread_cond_signal", error);
        }
        if (unlock_queue(shm_ptr) == -1 || error != 0) {
            result = EXIT_FAILURE;
            break;
        }
        if (printf("Received: %f\n", element) < 0 || fflush(stdout) == EOF) {
            perror("stdout");
            result = EXIT_FAILURE;
            break;
        }
    }

    if (result != EXIT_SUCCESS && lock_queue(shm_ptr) == 0) {
        shm_ptr->stop = 1;
        error = pthread_cond_signal(&shm_ptr->not_full);
        if (error != 0) {
            pthread_error("pthread_cond_signal", error);
        }
        unlock_queue(shm_ptr);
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

cleanup:
    if (not_full_ready && (error = pthread_cond_destroy(&shm_ptr->not_full)) != 0) {
        pthread_error("pthread_cond_destroy", error);
        result = EXIT_FAILURE;
    }
    if (not_empty_ready && (error = pthread_cond_destroy(&shm_ptr->not_empty)) != 0) {
        pthread_error("pthread_cond_destroy", error);
        result = EXIT_FAILURE;
    }
    if (mutex_ready && (error = pthread_mutex_destroy(&shm_ptr->mutex)) != 0) {
        pthread_error("pthread_mutex_destroy", error);
        result = EXIT_FAILURE;
    }
    if (munmap(shm_ptr, sizeof(*shm_ptr)) == -1) {
        perror("munmap");
        result = EXIT_FAILURE;
    }
    return result;
}

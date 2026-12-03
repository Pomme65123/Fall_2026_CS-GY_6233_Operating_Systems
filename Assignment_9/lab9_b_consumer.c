#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define BUF_SZ 5
#define SHM_NAME "/lab9_shm"

struct shared_queue {
    atomic_uint in;
    atomic_uint out;
    int count;
    double buffer[BUF_SZ];
};

_Static_assert(ATOMIC_INT_LOCK_FREE == 2,
               "Requires lock-free atomic integers");

int n = 1;

static int parse_arguments(int argc, char **argv)
{
    char *end;
    long parsed_n;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s <n>\n", argv[0]);
        return -1;
    }

    errno = 0;
    parsed_n = strtol(argv[1], &end, 10);
    if (errno != 0 || end == argv[1] || *end != '\0' ||
        parsed_n <= 1 || parsed_n > INT_MAX) {
        fprintf(stderr, "n must be an integer greater than 1\n");
        return -1;
    }
    n = (int)parsed_n;
    return 0;
}

int main(int argc, char **argv)
{
    int shm_fd;
    struct shared_queue *shared;
    unsigned int out = 0;

    if (parse_arguments(argc, argv) == -1) {
        return EXIT_FAILURE;
    }

    shm_fd = shm_open(SHM_NAME, O_RDWR, 0);
    if (shm_fd == -1) {
        perror("shm_open");
        return EXIT_FAILURE;
    }

    shared = mmap(NULL, sizeof(*shared), PROT_READ | PROT_WRITE, MAP_SHARED,
                  shm_fd, 0);
    if (shared == MAP_FAILED) {
        perror("mmap");
        close(shm_fd);
        return EXIT_FAILURE;
    }

    if (shared->count != n) {
        fprintf(stderr, "mismatch: producer used %d, consumer used %d\n",
                shared->count, n);
        munmap(shared, sizeof(*shared));
        close(shm_fd);
        return EXIT_FAILURE;
    }

    printf("Consumer: n address = %p\n", (void *)&n);
    printf("Consumer: shared buffer address = %p\n", (void *)shared->buffer);
    fflush(stdout);

    for (int i = 0; i < n; i++) {
        double value;

        while (out == atomic_load_explicit(&shared->in,
                                           memory_order_acquire)) {
            struct timespec pause = {.tv_sec = 0, .tv_nsec = 1000000L};
            nanosleep(&pause, NULL);
        }

        value = shared->buffer[out];
        out = (out + 1U) % BUF_SZ;
        atomic_store_explicit(&shared->out, out, memory_order_release);

        printf("Received: %.6f\n", value);
        fflush(stdout);
    }

    if (munmap(shared, sizeof(*shared)) == -1) {
        perror("munmap");
        close(shm_fd);
        return EXIT_FAILURE;
    }
    if (close(shm_fd) == -1) {
        perror("close");
        return EXIT_FAILURE;
    }
    if (shm_unlink(SHM_NAME) == -1) {
        perror("shm_unlink");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

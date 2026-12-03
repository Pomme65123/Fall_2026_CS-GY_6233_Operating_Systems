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
#define INIT_VALUE 91.1

struct shared_queue {
    atomic_uint in;
    atomic_uint out;
    int count;
    double buffer[BUF_SZ];
};

_Static_assert(ATOMIC_INT_LOCK_FREE == 2,
               "Requires atomic integers");

int n = 1;

static int parse_arguments(int argc, char **argv, double *step)
{
    char *end;
    long parsed_n;
    double parsed_step;

    if (argc != 3) {
        fprintf(stderr, "Usage: %s <n> <d>\n", argv[0]);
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

    errno = 0;
    parsed_step = strtod(argv[2], &end);
    if (errno != 0 || end == argv[2] || *end != '\0') {
        fprintf(stderr, "d must be a valid number\n");
        return -1;
    }
    *step = parsed_step;
    return 0;
}

static void sleep_random_interval(void)
{
    struct timespec delay;
    long milliseconds = rand() % 7000;

    delay.tv_sec = milliseconds / 1000;
    delay.tv_nsec = (milliseconds % 1000) * 1000000L;
    while (nanosleep(&delay, &delay) == -1 && errno == EINTR) {
    }
}

int main(int argc, char **argv)
{
    double step;
    int shm_fd;
    struct shared_queue *shared;
    unsigned int in = 0;

    if (parse_arguments(argc, argv, &step) == -1) {
        return EXIT_FAILURE;
    }

    if (shm_unlink(SHM_NAME) == -1 && errno != ENOENT) {
        perror("shm_unlink");
        return EXIT_FAILURE;
    }

    shm_fd = shm_open(SHM_NAME, O_CREAT | O_EXCL | O_RDWR, 0600);
    if (shm_fd == -1) {
        perror("shm_open");
        return EXIT_FAILURE;
    }
    if (ftruncate(shm_fd, (off_t)sizeof(*shared)) == -1) {
        perror("ftruncate");
        close(shm_fd);
        shm_unlink(SHM_NAME);
        return EXIT_FAILURE;
    }

    shared = mmap(NULL, sizeof(*shared), PROT_READ | PROT_WRITE, MAP_SHARED,
                  shm_fd, 0);
    if (shared == MAP_FAILED) {
        perror("mmap");
        close(shm_fd);
        shm_unlink(SHM_NAME);
        return EXIT_FAILURE;
    }

    atomic_init(&shared->in, 0);
    atomic_init(&shared->out, 0);
    shared->count = n;

    printf("Producer: n address = %p\n", (void *)&n);
    printf("Producer: shared buffer address = %p\n", (void *)shared->buffer);
    fflush(stdout);

    srand((unsigned int)time(NULL));
    for (int i = 0; i < n; i++) {
        unsigned int next;
        float value;

        sleep_random_interval();
        value = INIT_VALUE + (double)i * step;

        next = (in + 1U) % BUF_SZ;
        while (next == atomic_load_explicit(&shared->out,
                                            memory_order_acquire)) {
            struct timespec pause = {.tv_sec = 0, .tv_nsec = 1000000L};
            nanosleep(&pause, NULL);
        }

        shared->buffer[in] = value;
        atomic_store_explicit(&shared->in, next, memory_order_release);
        in = next;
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
    return EXIT_SUCCESS;
}

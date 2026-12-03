#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    char *end;
    long n;
    double d;
    pid_t pid;
    int status;

    if (argc != 3) {
        fprintf(stderr, "Usage: %s <n> <d>\n", argv[0]);
        return EXIT_FAILURE;
    }

    errno = 0;
    n = strtol(argv[1], &end, 10);
    if (errno || end == argv[1] || *end != '\0' || n <= 0 ||
        n > LONG_MAX - 2) {
        fprintf(stderr, "n must be a positive integer no greater than %ld\n",
                LONG_MAX - 2);
        return EXIT_FAILURE;
    }
    errno = 0;
    d = strtod(argv[2], &end);
    if (errno || end == argv[2] || *end != '\0' || !isfinite(d)) {
        fprintf(stderr, "d must be a finite number\n");
        return EXIT_FAILURE;
    }

    pid = fork();
    if (pid < 0) {
        perror("fork");
        return EXIT_FAILURE;
    }
    if (pid == 0) {
        for (long k = 0; k < n; k++)
            printf("Child: %.6f\n", (double)k * d);
        if (fflush(stdout) == EOF) {
            perror("fflush");
            return EXIT_FAILURE;
        }
        return EXIT_SUCCESS;
    }

    while (waitpid(pid, &status, 0) == -1) {
        if (errno != EINTR) {
            perror("waitpid");
            return EXIT_FAILURE;
        }
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        fprintf(stderr, "Child did not exit successfully\n");
        return EXIT_FAILURE;
    }

    for (int offset = 0; offset < 3; offset++)
        printf("Parent: %.6f\n", (double)(n + offset) * d);
    return EXIT_SUCCESS;
}

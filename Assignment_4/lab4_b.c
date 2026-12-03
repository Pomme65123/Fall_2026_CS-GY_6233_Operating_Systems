#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static int create_process_tree(void)
{
    pid_t pid;

    pid = fork();
    if (pid < 0) {
        perror("fork first child");
        return -1;
    }
    if (pid == 0)
        return 1;

    pid = fork();
    if (pid < 0) {
        perror("fork second child");
        return -1;
    }
    if (pid == 0) {
        pid = fork();
        if (pid < 0) {
            perror("fork third child");
            return -1;
        }
        return pid == 0 ? 3 : 2;
    }

    pid = fork();
    if (pid < 0) {
        perror("fork fourth child");
        return -1;
    }
    return pid == 0 ? 4 : 0;
}

int main(void)
{
    int role = create_process_tree();
    int result = role < 0 ? EXIT_FAILURE : EXIT_SUCCESS;
    int status;
    pid_t pid;

    if (role >= 0) {
        printf("role=%d pid=%ld parent=%ld\n", role, (long)getpid(),
               (long)getppid());
        fflush(stdout);
    }

    for (;;) {
        pid = wait(&status);
        if (pid > 0) {
            if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
                result = EXIT_FAILURE;
        } else if (errno == ECHILD) {
            break;
        } else if (errno != EINTR) {
            perror("wait");
            result = EXIT_FAILURE;
            break;
        }
    }
    return result;
}

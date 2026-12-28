#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <sys/time.h>

#define DEVICE_PATH "/dev/lab8"
#define BUF_SIZE 128

int main(void) {
    int fd;
    char buf[BUF_SIZE];
    ssize_t n;
    struct timeval t_before, t_after;
    long user_elapsed_ms;

    gettimeofday(&t_before, NULL);

    fd = open(DEVICE_PATH, O_RDONLY);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    memset(buf, 0, sizeof(buf));
    size_t total = 0;
    while (total < sizeof(buf) - 1) {
        n = read(fd, buf + total, sizeof(buf) - 1 - total);
        if (n < 0) {
            perror("read");
            close(fd);
            return 1;
        }
        if (n == 0)
            break;
        total += n;
    }

    gettimeofday(&t_after, NULL);

    close(fd);

    user_elapsed_ms = (t_after.tv_sec - t_before.tv_sec) * 1000
                     + (t_after.tv_usec - t_before.tv_usec) / 1000;




    long driver_elapsed_ms;
    int driver_pid;
    if (sscanf(buf, "%ld\n%d", &driver_elapsed_ms, &driver_pid) != 2) {
        fprintf(stderr, "Driver Error: %s\n", buf);
        return 1;
    }

    printf("Device Path: %s \n%s\n", DEVICE_PATH, buf);
    printf("Elapsed Time: %ld ms\n", user_elapsed_ms);
    printf("Driver Elaspse Time: %ld ms\n", driver_elapsed_ms);
    printf("Driver PID: %d\n", driver_pid);
    printf("getpid(): %d\n", getpid());

    return 0;
}

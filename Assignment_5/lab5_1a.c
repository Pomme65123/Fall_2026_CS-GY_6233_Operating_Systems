#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <time.h>

#define BUF_SZ 5

struct shared_q {
    int in;
    int out;
    double buffer[BUF_SZ];
};

int main(int argc, char *argv[]) {
    
    if (argc != 3) {
        printf("Incorrect Format: %s <n> <d>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    int n = atoi(argv[1]);
    double d = atof(argv[2]);

    if (n <= 1) {
        printf("Less than 2 parameters\n");
        exit(EXIT_FAILURE);
    }

    // float init_value = 0;
    float init_value = 91.1; // S(83) + Q(81)/10 = 91.1


    const char *shm_name = "/os_hw5_shm"; // Virtual file
    

    int shm_fd = shm_open(shm_name, O_CREAT | O_RDWR, 0666);
    
    if (shm_fd == -1) {
        perror("shm_open");
        exit(EXIT_FAILURE);
    }

    ftruncate(shm_fd, sizeof(struct shared_q));

    struct shared_q *shm_ptr = mmap(0, sizeof(struct shared_q), PROT_READ | PROT_WRITE, MAP_SHARED, shm_fd, 0);
    if (shm_ptr == MAP_FAILED) {
        perror("mmap");
        exit(EXIT_FAILURE);
    }

    shm_ptr->in = 0;        //write
    shm_ptr->out = 0;       //read

    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        exit(EXIT_FAILURE);
    } 
    else if (pid == 0) {

        srand(time(NULL));

        for (int i = 0; i < n; i++) {

            int wait_time_ms = rand() % 7000;
            usleep(wait_time_ms * 1000);

            float element = init_value + (i * d);

            while (((shm_ptr->in + 1) % BUF_SZ) == shm_ptr->out);

            shm_ptr->buffer[shm_ptr->in] = (double)element;
            shm_ptr->in = (shm_ptr->in + 1) % BUF_SZ;
        }
        exit(EXIT_SUCCESS);
    } 
    else {
        for (int i = 0; i < n; i++) {

            while (shm_ptr->in == shm_ptr->out);

            float element = (float)shm_ptr->buffer[shm_ptr->out];
            shm_ptr->out = (shm_ptr->out + 1) % BUF_SZ;

            printf("Received: %f\n", element);
            fflush(stdout);
        }

        wait(NULL);

        munmap(shm_ptr, sizeof(struct shared_q));
        shm_unlink(shm_name);   // https://man7.org/linux/man-pages/man2/unlink.2.html
    }

    return 0;
}
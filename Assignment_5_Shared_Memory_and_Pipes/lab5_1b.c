#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>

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
    
    int pipefd[2];
    if (pipe(pipefd) == -1) {
        perror("pipe");
        exit(EXIT_FAILURE);
    }

    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        exit(EXIT_FAILURE);
    } 
    else if (pid == 0) {
        close(pipefd[0]);
        srand(time(NULL)); 

        for (int i = 0; i < n; i++) {
            int wait_time_ms = rand() % 7000;
            usleep(wait_time_ms * 1000); 

            float element = init_value + (i * d);

            write(pipefd[1], &element, sizeof(float));
        }
        
        close(pipefd[1]);
        exit(EXIT_SUCCESS);
    } 
    else {
        close(pipefd[1]);
        
        for (int i = 0; i < n; i++) {
            float element;
            read(pipefd[0], &element, sizeof(float));
            
            printf("Received: %f\n", element);
            fflush(stdout);
        }

        close(pipefd[0]);
        wait(NULL);
    }

    return 0;
}
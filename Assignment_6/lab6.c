#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <time.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/wait.h>

#define PORT 8080

int main(int argc, char *argv[]) {
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <n> <d>\n", argv[0]);
        return 1;
    }

    int n = atoi(argv[1]);
    double d = atof(argv[2]);
    
    if (n <= 1) {
        fprintf(stderr, "n must be > 1\n");
        return 1;
    }

    float init_value = 91.1f; 

    pid_t pid = fork();

    if (pid < 0) {
        perror("Fork failed");
        return 1;
    }

    if (pid > 0) {
        int server_fd, new_socket;
        struct sockaddr_in address;
        int addrlen = sizeof(address);

        if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
            perror("Socket failed");
            exit(EXIT_FAILURE);
        }

        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(PORT);

        if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
            perror("Bind failed");
            exit(EXIT_FAILURE);
        }

        srand(time(NULL));
        int wait_time = 3 + (rand() % 4);
        sleep(wait_time);

        if (listen(server_fd, 3) < 0) {
            perror("Listen failed");
            exit(EXIT_FAILURE);
        }

        if ((new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen)) < 0) {
            perror("Accept failed");
            exit(EXIT_FAILURE);
        }

        float received_val;
        for (int i = 0; i < n; i++) {
            read(new_socket, &received_val, sizeof(float));
            printf("Received element %d: %f\n", i, received_val);
            fflush(stdout);
        }

        close(new_socket);
        close(server_fd);
        wait(NULL);

    } else {
        int sock = 0;
        struct sockaddr_in serv_addr;

        srand(time(NULL));

        if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
            perror("Socket creation error");
            exit(EXIT_FAILURE);
        }

        serv_addr.sin_family = AF_INET;
        serv_addr.sin_port = htons(PORT);

        if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
            perror("Invalid address/ Address not supported");
            exit(EXIT_FAILURE);
        }

        while (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
            usleep(100000);
        }

        for (int k = 0; k < n; k++) {
            int random_ms = rand() % 7000;
            usleep(random_ms * 1000); 

            float element = init_value + (k * d);
            write(sock, &element, sizeof(float));
        }

        close(sock);
        exit(0);
    }

    return 0;
}

#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

static volatile sig_atomic_t stop_server = 0;

static void handle_signal(int signal_number)
{
    (void)signal_number;
    stop_server = 1;
}

int main(void)
{
    signal(SIGINT, handle_signal);
    signal(SIGTERM, handle_signal);

    int fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);

    if (fd == -1) {
        perror("shm_open");
        return 1;
    }

    if (ftruncate(fd, sizeof(SharedData)) == -1) {
        perror("ftruncate");
        close(fd);
        shm_unlink(SHM_NAME);
        return 1;
    }

    SharedData *data = mmap(
        NULL,
        sizeof(SharedData),
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fd,
        0
    );

    close(fd);

    if (data == MAP_FAILED) {
        perror("mmap");
        shm_unlink(SHM_NAME);
        return 1;
    }

    memset(data, 0, sizeof(SharedData));

    pthread_mutexattr_t attr;

    if (pthread_mutexattr_init(&attr) != 0 ||
        pthread_mutexattr_setpshared(
            &attr, PTHREAD_PROCESS_SHARED
        ) != 0 ||
        pthread_mutex_init(&data->mutex, &attr) != 0) {

        fprintf(stderr, "Cannot initialize process-shared mutex.\n");
        munmap(data, sizeof(SharedData));
        shm_unlink(SHM_NAME);
        return 1;
    }

    pthread_mutexattr_destroy(&attr);

    data->server_running = 1;
    data->next_client_id = 1;
    data->next_game_id = 1;

    printf("=================================\n");
    printf("      BULLS AND COWS SERVER\n");
    printf("=================================\n");
    printf("Server started.\n");
    printf("Waiting for clients...\n");
    printf("Press Ctrl+C to stop.\n\n");

    while (!stop_server) {
        pthread_mutex_lock(&data->mutex);

        process_commands(data);

        pthread_mutex_unlock(&data->mutex);

        usleep(10000);
    }

    pthread_mutex_lock(&data->mutex);
    data->server_running = 0;

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (data->clients[i].connected) {
            snprintf(
                data->clients[i].message,
                sizeof(data->clients[i].message),
                "Server is shutting down."
            );

            data->clients[i].success = 0;
            data->clients[i].response_ready = 1;
        }
    }

    pthread_mutex_unlock(&data->mutex);

    sleep(1);

    pthread_mutex_destroy(&data->mutex);
    munmap(data, sizeof(SharedData));
    shm_unlink(SHM_NAME);

    printf("\nServer stopped.\n");

    return 0;
}

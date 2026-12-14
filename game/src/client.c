
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

static SharedData *data = NULL;
static ClientSlot *my_slot = NULL;
static int my_slot_index = -1;
static int my_game_id = -1;

static int connect_to_server(void)
{
    int fd = shm_open(SHM_NAME, O_RDWR, 0666);

    if (fd == -1) {
        printf("Cannot connect. Start the server first.\n");
        return 0;
    }

    data = mmap(
        NULL,
        sizeof(SharedData),
        PROT_READ | PROT_WRITE,
        MAP_SHARED,
        fd,
        0
    );

    close(fd);

    if (data == MAP_FAILED) {
        data = NULL;
        perror("mmap");
        return 0;
    }

    pthread_mutex_lock(&data->mutex);

    if (!data->server_running) {
        pthread_mutex_unlock(&data->mutex);
        printf("Server is not running.\n");
        munmap(data, sizeof(SharedData));
        data = NULL;
        return 0;
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (!data->clients[i].connected) {
            my_slot_index = i;
            my_slot = &data->clients[i];

            memset(my_slot, 0, sizeof(ClientSlot));

            my_slot->connected = 1;
            my_slot->client_id = data->next_client_id++;
            my_slot->game_id = -1;

            printf(
                "Connected. Your client ID: %d\n",
                my_slot->client_id
            );

            pthread_mutex_unlock(&data->mutex);
            return 1;
        }
    }

    pthread_mutex_unlock(&data->mutex);

    printf("Server is full.\n");
    munmap(data, sizeof(SharedData));
    data = NULL;

    return 0;
}

static int send_command(CommandType command)
{
    pthread_mutex_lock(&data->mutex);

    if (!data->server_running || !my_slot->connected) {
        pthread_mutex_unlock(&data->mutex);
        printf("Connection to server lost.\n");
        return 0;
    }

    my_slot->success = 0;
    my_slot->response_ready = 0;
    my_slot->command = command;

    pthread_mutex_unlock(&data->mutex);

    while (1) {
        usleep(10000);

        pthread_mutex_lock(&data->mutex);

        if (!data->server_running) {
            pthread_mutex_unlock(&data->mutex);
            printf("Server stopped.\n");
            return 0;
        }

        if (my_slot->response_ready) {
            printf("\n%s\n", my_slot->message);

            int success = my_slot->success;

            if (success) {
                my_game_id = my_slot->game_id;
            }

            my_slot->response_ready = 0;

            pthread_mutex_unlock(&data->mutex);
            return success;
        }

        pthread_mutex_unlock(&data->mutex);
    }
}

static int get_game_status(void)
{
    int status = GAME_FINISHED;

    pthread_mutex_lock(&data->mutex);

    for (int i = 0; i < MAX_GAMES; i++) {
        if (data->games[i].active &&
            data->games[i].id == my_game_id) {
            status = data->games[i].status;
            break;
        }
    }

    pthread_mutex_unlock(&data->mutex);

    return status;
}

static void wait_for_game_start(void)
{
    printf("Waiting for other players...\n");

    while (1) {
        if (!data->server_running) {
            printf("Server stopped.\n");
            return;
        }

        int status = get_game_status();

        if (status == GAME_RUNNING) {
            printf("All players joined. Game started!\n");
            return;
        }

        if (status == GAME_FINISHED) {
            printf("Game has finished or is unavailable.\n");
            return;
        }

        usleep(100000);
    }
}

static void play_game(void)
{
    while (1) {
        if (!data->server_running) {
            printf("Server stopped.\n");
            break;
        }

        int status = get_game_status();

        if (status != GAME_RUNNING) {
            printf("Game is over.\n");
            break;
        }

        char input[32];

        printf(
            "\nEnter your four-digit number (or q to quit): "
        );

        if (scanf("%31s", input) != 1) {
            break;
        }

        if (strcmp(input, "q") == 0 ||
            strcmp(input, "Q") == 0) {
            break;
        }

        if (strlen(input) != NUMBER_LENGTH) {
            printf("Enter exactly four digits.\n");
            continue;
        }

        int valid = 1;
        int guess[NUMBER_LENGTH];

        for (int i = 0; i < NUMBER_LENGTH; i++) {
            if (input[i] < '0' || input[i] > '9') {
                valid = 0;
                break;
            }

            guess[i] = input[i] - '0';
        }

        if (!valid) {
            printf("Only digits are allowed.\n");
            continue;
        }

        pthread_mutex_lock(&data->mutex);

        if (!data->server_running || !my_slot->connected) {
            pthread_mutex_unlock(&data->mutex);
            printf("Connection lost.\n");
            break;
        }

        for (int i = 0; i < NUMBER_LENGTH; i++) {
            my_slot->guess[i] = guess[i];
        }

        my_slot->success = 0;
        my_slot->response_ready = 0;
        my_slot->command = CMD_GUESS;

        pthread_mutex_unlock(&data->mutex);

        while (1) {
            usleep(10000);

            pthread_mutex_lock(&data->mutex);

            if (!data->server_running) {
                pthread_mutex_unlock(&data->mutex);
                printf("Server stopped.\n");
                return;
            }

            if (my_slot->response_ready) {
                printf("%s\n", my_slot->message);

                if (my_slot->success) {
                    printf("Bulls: %d\n", my_slot->bulls);
                    printf("Cows: %d\n", my_slot->cows);
                }

                my_slot->response_ready = 0;

                pthread_mutex_unlock(&data->mutex);
                break;
            }

            pthread_mutex_unlock(&data->mutex);
        }
    }
}

static void disconnect_client(void)
{
    if (data == NULL || my_slot == NULL) {
        return;
    }

    pthread_mutex_lock(&data->mutex);

    if (data->server_running && my_slot->connected) {
        my_slot->response_ready = 0;
        my_slot->command = CMD_DISCONNECT;
    }

    pthread_mutex_unlock(&data->mutex);

    /* ∆дЄм, пока сервер освободит слот клиента. */
    for (int i = 0; i < 100; i++) {
        usleep(10000);

        pthread_mutex_lock(&data->mutex);

        int disconnected = !my_slot->connected;

        pthread_mutex_unlock(&data->mutex);

        if (disconnected) {
            break;
        }
    }

    munmap(data, sizeof(SharedData));

    data = NULL;
    my_slot = NULL;
}

int main(void)
{
    printf("=================================\n");
    printf("       BULLS AND COWS CLIENT\n");
    printf("=================================\n\n");

    if (!connect_to_server()) {
        return 1;
    }

    printf("\n1. Create a game\n");
    printf("2. Find a game\n");
    printf("Choose: ");

    int choice;

    if (scanf("%d", &choice) != 1) {
        disconnect_client();
        return 1;
    }

    int joined = 0;

    if (choice == 1) {
        int players;

        printf(
            "Enter number of players (2-%d): ",
            MAX_PLAYERS
        );

        if (scanf("%d", &players) != 1) {
            disconnect_client();
            return 1;
        }

        pthread_mutex_lock(&data->mutex);
        my_slot->requested_players = players;
        pthread_mutex_unlock(&data->mutex);

        joined = send_command(CMD_CREATE_GAME);
    } else if (choice == 2) {
        joined = send_command(CMD_FIND_GAME);
    } else {
        printf("Invalid choice.\n");
        disconnect_client();
        return 1;
    }

    if (!joined) {
        disconnect_client();
        return 0;
    }

    wait_for_game_start();

    if (get_game_status() == GAME_RUNNING) {
        play_game();
    }

    disconnect_client();

    printf("Disconnected from server.\n");

    return 0;
}

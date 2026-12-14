
#ifndef GAME_H
#define GAME_H

#include <pthread.h>

#define SHM_NAME "/bulls_cows_shared_memory"

#define MAX_CLIENTS 16
#define MAX_GAMES 8
#define MAX_PLAYERS 4
#define NUMBER_LENGTH 4

typedef enum {
    CMD_NONE = 0,
    CMD_CREATE_GAME,
    CMD_FIND_GAME,
    CMD_GUESS,
    CMD_DISCONNECT
} CommandType;

typedef enum {
    GAME_WAITING = 0,
    GAME_RUNNING,
    GAME_FINISHED
} GameStatus;

typedef struct {
    int active;
    int id;
    int player_count;
    int max_players;

    int secret_number[NUMBER_LENGTH];
    int winner_id;

    int player_slots[MAX_PLAYERS];

    GameStatus status;
} Game;

typedef struct {
    int connected;
    int client_id;
    int game_id;

    CommandType command;

    int requested_players;
    int guess[NUMBER_LENGTH];

    int response_ready;
    int success;

    int bulls;
    int cows;

    char message[128];
} ClientSlot;

typedef struct {
    pthread_mutex_t mutex;

    int server_running;
    int next_client_id;
    int next_game_id;

    Game games[MAX_GAMES];
    ClientSlot clients[MAX_CLIENTS];

} SharedData;

void process_commands(SharedData *data);

#endif

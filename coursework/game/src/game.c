
#include "game.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_message(ClientSlot *client, const char *message)
{
    snprintf(client->message, sizeof(client->message), "%s", message);
}

static Game *find_game(SharedData *data, int game_id)
{
    for (int i = 0; i < MAX_GAMES; i++) {
        if (data->games[i].active &&
            data->games[i].id == game_id) {
            return &data->games[i];
        }
    }

    return NULL;
}

static void generate_number(int number[NUMBER_LENGTH])
{
    int digits[10];

    for (int i = 0; i < 10; i++) {
        digits[i] = i;
    }

    for (int i = 9; i > 0; i--) {
        int j = rand() % (i + 1);
        int temp = digits[i];
        digits[i] = digits[j];
        digits[j] = temp;
    }

    if (digits[0] == 0) {
        int temp = digits[0];
        digits[0] = digits[1];
        digits[1] = temp;
    }

    for (int i = 0; i < NUMBER_LENGTH; i++) {
        number[i] = digits[i];
    }
}

static void notify_game_players(
    SharedData *data,
    Game *game,
    const char *message
)
{
    for (int i = 0; i < game->max_players; i++) {
        int slot_index = game->player_slots[i];

        if (slot_index < 0 || slot_index >= MAX_CLIENTS) {
            continue;
        }

        ClientSlot *player = &data->clients[slot_index];

        if (!player->connected) {
            continue;
        }

        set_message(player, message);
        player->success = 1;
        player->response_ready = 1;
    }
}

static void create_game(SharedData *data, int slot_index)
{
    ClientSlot *client = &data->clients[slot_index];
    int players = client->requested_players;

    if (players < 2 || players > MAX_PLAYERS) {
        set_message(client, "Player count must be between 2 and 4.");
        client->success = 0;
        return;
    }

    Game *game = NULL;

    for (int i = 0; i < MAX_GAMES; i++) {
        if (!data->games[i].active) {
            game = &data->games[i];
            break;
        }
    }

    if (game == NULL) {
        set_message(client, "No free game rooms.");
        client->success = 0;
        return;
    }

    memset(game, 0, sizeof(Game));

    game->active = 1;
    game->id = data->next_game_id++;
    game->max_players = players;
    game->player_count = 1;
    game->winner_id = -1;
    game->status = GAME_WAITING;

    for (int i = 0; i < MAX_PLAYERS; i++) {
        game->player_slots[i] = -1;
    }

    game->player_slots[0] = slot_index;

    generate_number(game->secret_number);

    client->game_id = game->id;
    client->success = 1;

    char message[128];

    snprintf(
        message,
        sizeof(message),
        "Game #%d created. Waiting for %d more player(s).",
        game->id,
        players - 1
    );

    set_message(client, message);

    printf(
        "Game #%d created. Players: %d\n",
        game->id,
        players
    );
}

static void find_available_game(SharedData *data, int slot_index)
{
    ClientSlot *client = &data->clients[slot_index];
    Game *game = NULL;

    for (int i = 0; i < MAX_GAMES; i++) {
        if (data->games[i].active &&
            data->games[i].status == GAME_WAITING &&
            data->games[i].player_count <
                data->games[i].max_players) {

            game = &data->games[i];
            break;
        }
    }

    if (game == NULL) {
        set_message(client, "No available games. Create a new game.");
        client->success = 0;
        return;
    }

    int position = -1;

    for (int i = 0; i < game->max_players; i++) {
        if (game->player_slots[i] == -1) {
            position = i;
            break;
        }
    }

    if (position == -1) {
        set_message(client, "Game is full.");
        client->success = 0;
        return;
    }

    game->player_slots[position] = slot_index;
    game->player_count++;

    client->game_id = game->id;
    client->success = 1;

    char message[128];

    snprintf(
        message,
        sizeof(message),
        "Joined game #%d. Players: %d/%d.",
        game->id,
        game->player_count,
        game->max_players
    );

    set_message(client, message);

    if (game->player_count == game->max_players) {
        game->status = GAME_RUNNING;

        notify_game_players(
            data,
            game,
            "All players joined. Game started!"
        );

        printf("Game #%d started!\n", game->id);
    }
}

static void handle_guess(SharedData *data, int slot_index)
{
    ClientSlot *client = &data->clients[slot_index];
    Game *game = find_game(data, client->game_id);

    if (game == NULL || game->status != GAME_RUNNING) {
        set_message(client, "Game is not running or has finished.");
        client->success = 0;
        return;
    }
    printf("DEBUG: Secret number = ");
    for (int i = 0; i < NUMBER_LENGTH; i++) {
        printf("%d", game->secret_number[i]);
    }
    printf("\n");

    int seen[10] = {0};

    for (int i = 0; i < NUMBER_LENGTH; i++) {
        int digit = client->guess[i];

        if (digit < 0 || digit > 9 || seen[digit]) {
            set_message(
                client,
                "Invalid number. Use four different digits."
            );

            client->success = 0;
            return;
        }

        seen[digit] = 1;
    }

    if (client->guess[0] == 0) {
        set_message(client, "The first digit cannot be zero.");
        client->success = 0;
        return;
    }

    int bulls = 0;
    int cows = 0;

    for (int i = 0; i < NUMBER_LENGTH; i++) {
        if (client->guess[i] == game->secret_number[i]) {
            bulls++;
        } else {
            for (int j = 0; j < NUMBER_LENGTH; j++) {
                if (client->guess[i] == game->secret_number[j]) {
                    cows++;
                    break;
                }
            }
        }
    }

    client->bulls = bulls;
    client->cows = cows;
    client->success = 1;

    char message[128];

    if (bulls == NUMBER_LENGTH) {
        game->status = GAME_FINISHED;
        game->winner_id = client->client_id;

        snprintf(
            message,
            sizeof(message),
            "Player #%d won game #%d! The number was guessed.",
            client->client_id,
            game->id
        );

        notify_game_players(data, game, message);

        printf(
            "Game #%d finished. Winner: client #%d\n",
            game->id,
            client->client_id
        );
    } else {
        snprintf(
            message,
            sizeof(message),
            "Result: %d bulls, %d cows.",
            bulls,
            cows
        );

        set_message(client, message);
    }
}

static void disconnect_client(SharedData *data, int slot_index)
{
    ClientSlot *client = &data->clients[slot_index];
    Game *game = find_game(data, client->game_id);

    if (game != NULL) {
        if (game->status != GAME_FINISHED) {

            for (int i = 0; i < game->max_players; i++) {
                if (game->player_slots[i] == slot_index) {
                    game->player_slots[i] = -1;
                    game->player_count--;
                    break;
                }
            }

            if (game->status == GAME_RUNNING) {
                game->status = GAME_FINISHED;
                game->winner_id = -1;

                notify_game_players(
                    data,
                    game,
                    "Game ended because a player disconnected."
                );
            }
        }

        if (game->player_count == 0) {
            game->active = 0;
        }
    }

    printf("Client #%d disconnected.\n", client->client_id);

    memset(client, 0, sizeof(ClientSlot));
}

void process_commands(SharedData *data)
{
    for (int i = 0; i < MAX_CLIENTS; i++) {
        ClientSlot *client = &data->clients[i];

        if (!client->connected || client->command == CMD_NONE) {
            continue;
        }

        switch (client->command) {
            case CMD_CREATE_GAME:
                create_game(data, i);
                break;

            case CMD_FIND_GAME:
                find_available_game(data, i);
                break;

            case CMD_GUESS:
                handle_guess(data, i);
                break;

            case CMD_DISCONNECT:
                disconnect_client(data, i);
                continue;

            default:
                set_message(client, "Unknown command.");
                client->success = 0;
                break;
        }

        client->command = CMD_NONE;
        client->response_ready = 1;
    }
}

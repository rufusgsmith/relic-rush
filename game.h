#ifndef GAME_H
#define GAME_H

/*==================== SECTION A: TYPES AND CONSTANTS ====================*/


#define MAP_W 43
#define MAP_H 16
#define MAP_CELLS (MAP_W * MAP_H)
#define MAX_RELICS 6
#define MAX_LEADERBOARD 10
#define DELIVERIES_PER_LEVEL 5
#define MAX_LEVEL 5

typedef struct { int x, y; } Position;

typedef enum { MODE_SOLO = 0, MODE_LOCAL = 1, MODE_VS_AI = 2 } GameMode;
typedef enum { SEARCH_BFS = 0, SEARCH_DIJKSTRA = 1, SEARCH_ASTAR = 2 } SearchAlgorithm;

typedef struct {
    Position position;
    int value;             /* 10 = standard, 20 = gold */
    int active;
} Relic;

typedef struct {
    Position position;
    Position base;
    Position heading;       /* Cardinal direction, moves automatically each tick. */
    int blocked;            /* A hit stops motion until heading changes. */
    int vertical_wait;      /* 1 = skip the next vertical step (cells are ~2x taller than wide) */
    int score;
    int carrying;          /* 0 when empty, otherwise treasure value */
    int deliveries;
    char name[20];
} Robot;

typedef struct {
    unsigned int random_state;
    unsigned int seed;
    GameMode mode;
    SearchAlgorithm algorithm;
    int duration_seconds;
    int fog_enabled;
    int level;             /* Shared across both players and starts at 1. */
    unsigned char wall[MAP_H][MAP_W];
    unsigned char trap[MAP_H][MAP_W];
    unsigned char explored[MAP_H][MAP_W];
    Relic relics[MAX_RELICS];
    Robot robots[2];
    char message[128];
} Game;

/* Rules / world. No terminal code in this module, so it can be unit-tested. */
void game_init(Game *game, unsigned int seed, GameMode mode,
               SearchAlgorithm algorithm, int duration_seconds, int fog_enabled,
               const char *name_red, const char *name_blue);
/* Heading changes do not move the robot, the shared timer calls tick_player. */
int game_set_heading(Game *game, int player, int dx, int dy);
int game_tick_player(Game *game, int player);
/* Single-cell low-level move, also resolves automatic pickup and delivery. */
int game_move(Game *game, int player, int dx, int dy);
int game_tick_ms(const Game *game);
int game_count_walls(const Game *game);
int game_count_traps(const Game *game);
void game_reveal(Game *game);
int game_walkable(const Game *game, int x, int y);
int game_relic_at(const Game *game, int x, int y);
int game_active_player_count(const Game *game);
int game_connected(const Game *game);
int game_count_relics(const Game *game);

/* Returns 1 when a route exists, and writes the next step along the route. */
int search_next_step(const Game *game, Position start, Position target,
                     SearchAlgorithm algorithm, Position *next, int *total_cost);
/* One AI move; handles pickup and delivery as part of the turn. */
void game_ai_step(Game *game);

#endif
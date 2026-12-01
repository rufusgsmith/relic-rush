/*
 * UCL COMP0204 - ASSESSMENT 5: RELIC RUSH
 * STUDENT STARTER FILE 
 *
 * IMPORTANT: Complete the TODOs!
 * All code (structs, game rules, search, UI and main) is in ONE C file.
 * You do not need to understand multi-file C projects to begin building 
 * your game but it is good practice to separate code into multiple files in larger projects 
 *
 * UBUNTU / VIRTUALBOX SETUP :
 *   sudo apt update
 *   sudo apt install build-essential libncurses-dev
 *
 * COMPILE (from the folder containing this file):
 *   gcc -std=c11 -Wall -Wextra -Wpedantic \
 *       starter_relic_rush.c -lncurses -o relic_rush
 *
 * RUN:
 *   ./relic_rush
 *
 * Use a terminal that is at least 80 columns by 25 rows.
 * When you first run this STARTER, the menu and map display, but robots
 * cannot move/collect, there are no relics, and only Solo is selectable
 * until the corresponding TODOs are completed. That is EXPECTED.
 * Build up features gradually.
 *
 * RECOMMENDED ORDER (each TODO is labelled where you should edit):
 *   P1  - Player names and menu text
 *   P2  - Heading, steering, world-tick movement, robot arrow
 *   P3A - Spawn relics, automatic pick-up and base delivery
 *   P3B - Shared level changes and difficulty
 *   P3C - Walls, traps, robot-to-robot collisions
 *   P4  - Local player-2 steering, BFS, weighted search and bot behaviour
 *   P5  - HUD, game-over screen and leaderboard file
 *   P6  - Your own features, code quality and testing
 *
 * The provided code includes helper functions for random numbers, ncurses
 * drawing, maze generation/connectivity, timing and data structures.
 * YOU are responsible for the missing behaviour described in the slides.
 * The slide marking scheme is out of 32 marks (convert to 20 if required).
 * Read the coursework specification for the complete requirements.
 *
 * IMPORTANT SEARCH NOTE:
 *   BFS and weighted search are INTENTIONALLY INCOMPLETE in this version.
 *   They are assessed in Part 4 of the supplied marking scheme.
 *   The helper function search_next_step() is NOT fully functional yet.
 */



/*
 * NOTE TO STUDENTS:
 * A function with a TODO may currently return early or do nothing.
 * That is intentional. You can change any of this file, including the
 * provided functions, as long as your final game meets the specification.
 * To find your tasks, search this file for the word "TODO".
 */

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L /* For clock_gettime() on Ubuntu */
#endif

/* All required headers are together at the top. */
#include <ctype.h>
#include <limits.h>
#include <locale.h>
#include <ncurses.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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


/*==================== FORWARD DECLARATIONS ====================*/
void run_application(void);



/*==================== SECTION B: WORLD AND GAME RULES ====================*/



static int pos_equal(Position a, Position b) {
    return a.x == b.x && a.y == b.y;
}

static unsigned int random_number(Game *g) {
    /* xorshift32: reproducible, no global RNG state. */
    unsigned int x = g->random_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->random_state = x;
    return x;
}

static int random_range(Game *g, int min_value, int max_value) {
    return min_value + (int)(random_number(g) %
                            (unsigned)(max_value - min_value + 1));
}

int game_active_player_count(const Game *g) {
    return (g->mode == MODE_SOLO) ? 1 : 2;
}

int game_walkable(const Game *g, int x, int y) {
    return x >= 0 && x < MAP_W && y >= 0 && y < MAP_H && !g->wall[y][x];
}

int game_relic_at(const Game *g, int x, int y) {
    for (int i = 0; i < MAX_RELICS; ++i) {
        if (g->relics[i].active &&
            g->relics[i].position.x == x && g->relics[i].position.y == y)
            return i;
    }
    return -1;
}

int game_count_relics(const Game *g) {
    int count = 0;
    for (int i = 0; i < MAX_RELICS; ++i) count += g->relics[i].active != 0;
    return count;
}

int game_connected(const Game *g) {
    /* All open cells must be reachable, including both bases. */
    unsigned char seen[MAP_H][MAP_W] = {{0}};
    Position queue[MAP_CELLS];
    int head = 0, tail = 0, open_cells = 0;
    const Position directions[4] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
    Position start = g->robots[0].base;

    if (!game_walkable(g, start.x, start.y)) return 0;
    queue[tail++] = start;
    seen[start.y][start.x] = 1;
    for (int y = 0; y < MAP_H; ++y)
        for (int x = 0; x < MAP_W; ++x)
            open_cells += game_walkable(g, x, y);

    while (head < tail) {
        Position p = queue[head++];
        for (int d = 0; d < 4; ++d) {
            int x = p.x + directions[d].x;
            int y = p.y + directions[d].y;
            if (game_walkable(g, x, y) && !seen[y][x]) {
                seen[y][x] = 1;
                queue[tail++] = (Position){x, y};
            }
        }
    }
    return tail == open_cells;
}

static int near_base(const Game *g, int x, int y) {
    for (int p = 0; p < 2; ++p) {
        Position b = g->robots[p].base;
        int distance = (x > b.x ? x - b.x : b.x - x) +
                       (y > b.y ? y - b.y : b.y - y);
        if (distance <= 3) return 1;
    }
    return 0;
}

static void generate_ruins(Game *g, int target_wall_cells) {
    /* Random mirrored walls give both players equivalent starting terrain.
       Revert any placement that would disconnect the maze. */
    int placed = game_count_walls(g);
    for (int attempt = 0; attempt < 6000 && placed < target_wall_cells; ++attempt) {
        Position cells[12];
        int count = 0;
        int x = random_range(g, 2, MAP_W / 2 - 2);
        int y = random_range(g, 1, MAP_H - 2);
        /* Short mirrored segments, increasingly numerous each level. */
        int remaining_pairs = (target_wall_cells - placed) / 2;
        int len = random_range(g, 1, remaining_pairs < 3 ? remaining_pairs : 3);
        int horizontal = (int)(random_number(g) & 1u);
        int valid = 1;
        for (int i = 0; i < len; ++i) {
            int xx = x + (horizontal ? i : 0);
            int yy = y + (horizontal ? 0 : i);
            if (xx >= MAP_W / 2 || yy >= MAP_H - 1 ||
                near_base(g, xx, yy) || near_base(g, MAP_W - 1 - xx, yy) ||
                g->wall[yy][xx] || g->wall[yy][MAP_W - 1 - xx] ||
                g->trap[yy][xx] || g->trap[yy][MAP_W - 1 - xx] ||
                game_relic_at(g, xx, yy) >= 0 ||
                game_relic_at(g, MAP_W - 1 - xx, yy) >= 0) {
                valid = 0;
                break;
            }
            cells[count++] = (Position){xx, yy};
            cells[count++] = (Position){MAP_W - 1 - xx, yy};
        }
        if (!valid) continue;
        /* Never place new walls under either player, even during a level-up. */
        for (int i = 0; i < count; ++i)
            for (int p = 0; p < game_active_player_count(g); ++p)
                if (pos_equal(cells[i], g->robots[p].position)) valid = 0;
        if (!valid) continue;
        for (int i = 0; i < count; ++i)
            g->wall[cells[i].y][cells[i].x] = 1;
        if (!game_connected(g)) {
            for (int i = 0; i < count; ++i)
                g->wall[cells[i].y][cells[i].x] = 0;
        } else {
            placed += count;
        }
    }
}

static int free_for_object(const Game *g, int x, int y) {
    if (!game_walkable(g, x, y) || g->trap[y][x] || near_base(g, x, y) ||
        game_relic_at(g, x, y) >= 0) return 0;
    for (int p = 0; p < game_active_player_count(g); ++p)
        if (g->robots[p].position.x == x && g->robots[p].position.y == y)
            return 0;
    return 1;
}

/* TODO P3A (1.5 marks across relic spawning tasks):
   Add ONE relic in a random free cell when this function is called.
   Helper functions random_range() and free_for_object() are provided.
   There are MAX_RELICS slots; an inactive slot has active == 0.
   1) Choose an inactive slot. If none is available, return.
   2) Try random coordinates inside the board (not the boundary).
   3) Only accept a cell if free_for_object(g, x, y) is true.
   4) Store position, value (10 or occasionally 20), and active = 1.
   At game start, game_init() calls this MAX_RELICS times.
   After a delivery, call this function to replace the collected relic.
 */
static void spawn_relic(Game *g) {
    int slot = -1;
    for (int i = 0; i < MAX_RELICS; ++i) {
        if (!g->relics[i].active) {
            slot = i;
            break;
        }
    }
    if (slot == -1) return; /* no empty slot */

    for (int attempt = 0; attempt < 1000; ++attempt) {
        int x = random_range(g, 1, MAP_W - 2);
        int y = random_range(g, 1, MAP_H - 2);
        if (!free_for_object(g, x, y)) continue;

        /* TODO P3A: assign g->relics[slot] fields here.
           HINT: g->relics[slot].position.x = x;
                 g->relics[slot].position.y = y;
           Set value = 10 for most relics and = 20 for some relics.
           Set active = 1, then return to avoid adding multiple relics.
         */
        break; /* starter guard: remove or replace when implementing */
    }
}

static void spawn_traps(Game *g, int target_traps) {
    int placed = game_count_traps(g);
    for (int attempt = 0; attempt < 1000 && placed < target_traps; ++attempt) {
        int x = random_range(g, 2, MAP_W / 2 - 2);
        int y = random_range(g, 1, MAP_H - 2);
        int mx = MAP_W - 1 - x;
        if (!free_for_object(g, x, y) ||
            !free_for_object(g, mx, y)) continue;
        g->trap[y][x] = 1;
        g->trap[y][mx] = 1;
        placed += 2;
    }
}

/* PROVIDED: fog reveals tiles at Manhattan distance <= 4 from either robot.
   Shared explored map; it remembers tiles previously seen. The search code
   still has access to the FULL wall/trap map, even while fog is enabled. */
void game_reveal(Game *g) {
    for (int p = 0; p < game_active_player_count(g); ++p) {
        Position robot = g->robots[p].position;
        for (int dy = -4; dy <= 4; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                int x = robot.x + dx;
                int y = robot.y + dy;
                if (x >= 0 && x < MAP_W && y >= 0 && y < MAP_H &&
                    (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= 4)
                    g->explored[y][x] = 1;
            }
        }
    }
}

void game_init(Game *g, unsigned int seed, GameMode mode,
               SearchAlgorithm algorithm, int duration_seconds, int fog_enabled,
               const char *name_red, const char *name_blue) {
    memset(g, 0, sizeof(*g));
    g->seed = seed ? seed : 1u;
    g->random_state = g->seed;
    g->mode = mode;
    g->algorithm = algorithm;
    g->duration_seconds = duration_seconds;
    g->fog_enabled = fog_enabled;
    g->robots[0].base = (Position){3, MAP_H - 3};
    g->robots[1].base = (Position){MAP_W - 4, MAP_H - 3};
    for (int p = 0; p < 2; ++p) g->robots[p].position = g->robots[p].base;
    snprintf(g->robots[0].name, sizeof(g->robots[0].name), "%s",
             name_red && name_red[0] ? name_red : "RED");
    snprintf(g->robots[1].name, sizeof(g->robots[1].name), "%s",
             name_blue && name_blue[0] ? name_blue : "BLUE");
    g->level = 1;
    g->robots[0].heading = (Position){1, 0};
    g->robots[1].heading = (Position){-1, 0};
    generate_ruins(g, 24);
    spawn_traps(g, 4);
    for (int i = 0; i < MAX_RELICS; ++i) spawn_relic(g);
    game_reveal(g);
    snprintf(g->message, sizeof(g->message),
             "Steer with WASD / IJKL. Pickup and home-base delivery are automatic!");
}

/* Change direction without moving; changing to a DIFFERENT direction
   re-enables motion following a collision. Repeating the same direction does
   not clear a collision lock, so there can only be one penalty per impact. */
/* TODO P2: Change heading (do NOT move here).
   Directions must be cardinal unit vectors. Turning to a DIFFERENT
   heading unlocks the robot after a collision; repeating the same
   direction does not unlock it. */
int game_set_heading(Game *g, int player, int dx, int dy) {
    if (player < 0 || player >= game_active_player_count(g) ||
        (dx == 0 && dy == 0) || (dx != 0 && dy != 0) ||
        dx < -1 || dx > 1 || dy < -1 || dy > 1) return 0;
    /* TODO P2: update g->robots[player].heading and blocked. */
    return 0;
}

int game_count_walls(const Game *g) {
    int count = 0;
    for (int y = 0; y < MAP_H; ++y)
        for (int x = 0; x < MAP_W; ++x) count += (g->wall[y][x] != 0);
    return count;
}

int game_count_traps(const Game *g) {
    int count = 0;
    for (int y = 0; y < MAP_H; ++y)
        for (int x = 0; x < MAP_W; ++x) count += (g->trap[y][x] != 0);
    return count;
}

int game_tick_ms(const Game *g) {
    static const int tick_ms[MAX_LEVEL] = {400, 340, 280, 230, 190};
    int level = g->level;
    if (level < 1) level = 1;
    if (level > MAX_LEVEL) level = MAX_LEVEL;
    return tick_ms[level - 1];
}

/* TODO P3B: Each 5 combined deliveries raises the common level (up to MAX_LEVEL).
   Use generate_ruins() and spawn_traps() to ADD obstacles without
   disconnecting the map. Helper functions are provided above. */
static void update_level(Game *g) {
    (void)g;
    /* TODO P3B: calculate level from combined deliveries;
       increase wall/trap targets at each level; do not remove existing walls. */
}

/* Automatically act when ENTERING a reward cell or the robot's own base.
   Pickup does not score; delivery increases score and may advance the level. */
/* TODO P3A: Apply automatic PICKUP when entering an active relic tile,
   and automatic DROP-OFF only when the carrying robot enters ITS OWN base.
   A delivery adds the carried relic value (10/20), increments deliveries,
   creates one replacement relic, and may call update_level().
   Reusing the provided game_relic_at() / spawn_relic() helps. */
static void resolve_cell(Game *g, int player) {
    (void)g;
    (void)player;
    /* TODO P3A: Write pickup/delivery logic here. */
    (void)update_level;  /* call after a successful delivery */
    (void)pos_equal;     /* useful helper when implementing deliveries */
}

/* TODO P2/P3A/P3C: Move a robot ONE CELL in a cardinal direction.
   Suggested order: validate direction, check wall / opponent, apply a
   one-time penalty and mark blocked, or move; then handle traps, reveal
   the map and resolve pickup / delivery.
   - wall/boundary -2; other robot -1; entering a trap -4
   - do not move into walls or another robot
   - traversing traps is allowed; scores may be negative
   - game_tick_player() must prevent repeated impact penalties.
   The placeholder deliberately does not move a robot yet. */
int game_move(Game *g, int player, int dx, int dy) {
    if (player < 0 || player >= game_active_player_count(g) ||
        (dx == 0 && dy == 0) || (dx != 0 && dy != 0) ||
        dx < -1 || dx > 1 || dy < -1 || dy > 1) return 0;
    Robot *r = &g->robots[player];
    int target_x = r->position.x + dx;
    int target_y = r->position.y + dy;
    (void)target_x;
    (void)target_y;
    /* TODO P2/P3A/P3C: implement movement, collision and trap logic.
       After a successful move: game_reveal(g); resolve_cell(g, player); */
    (void)resolve_cell;  /* remove when implementing movement */
    return 0;
}

/* TODO P2: During each world tick, move in the CURRENT heading without
   requiring another key press; stop while blocked until a DIFFERENT
   heading is selected. Keep one movement opportunity per player per tick. */
int game_tick_player(Game *g, int player) {
    if (player < 0 || player >= game_active_player_count(g)) return 0;
    Robot *r = &g->robots[player];
    if (r->blocked) return 0;
    /* TODO P2: call game_move(g, player, r->heading.x, r->heading.y). */
    return 0;

}



/*==================== SECTION C: SEARCH AND AUTONOMOUS BOT ====================*/



static int cell_id(int x, int y) { return y * MAP_W + x; }
static Position id_position(int id) { return (Position){id % MAP_W, id / MAP_W}; }
static int manhattan(Position a, Position b) {
    return abs(a.x - b.x) + abs(a.y - b.y);
}

/* Provided helper for weighted search: traps are passable, but costly.
   Normal cell = 1; trap = 10. This is a planning cost, not score loss. */
static int enter_cost(const Game *g, Position p) {
    return 1 + (g->trap[p.y][p.x] ? 9 : 0);
}

/* TODO P4: Complete the two small search sections below before you
   expect this function to return meaningful routes. This interface returns
   1 if a route exists and optionally writes its NEXT cell and total cost.
   Each open map cell is a node with up to four neighbours. */
int search_next_step(const Game *g, Position start, Position target,
                     SearchAlgorithm algorithm, Position *next, int *total_cost) {
    const Position dirs[4] = {{0, -1}, {-1, 0}, {1, 0}, {0, 1}};
    int distance[MAP_CELLS], parent[MAP_CELLS];
    unsigned char visited[MAP_CELLS] = {0};
    int queue[MAP_CELLS], front = 0, back = 0;
    int start_id, target_id;

    if (!game_walkable(g, start.x, start.y) ||
        !game_walkable(g, target.x, target.y)) return 0;
    start_id = cell_id(start.x, start.y);
    target_id = cell_id(target.x, target.y);
    for (int i = 0; i < MAP_CELLS; ++i) {
        distance[i] = INT_MAX / 4;
        parent[i] = -1;
    }
    distance[start_id] = 0;

    if (algorithm == SEARCH_BFS) {
        /* Queue-based unweighted shortest path. */
        queue[back++] = start_id;
        visited[start_id] = 1;
        while (front < back) {
            int current = queue[front++];
            Position p = id_position(current);
            if (current == target_id) break;
            for (int d = 0; d < 4; ++d) {
                int x = p.x + dirs[d].x;
                int y = p.y + dirs[d].y;
                if (!game_walkable(g, x, y)) continue;
                int n = cell_id(x, y);
                if (visited[n]) continue;
                /* TODO P4 - BFS (assessed):
                   Mark this neighbour as visited, set its distance,
                   remember its parent, and push it onto the queue.
                   Use visited[n], distance[n], parent[n], queue[back++].
                   The queue, neighbour loop, start and destination are
                   already set up for you above. */
            }
        }
    } else {
        /* Dijkstra (h=0) / A* (h=Manhattan) with a simple array-based
           priority selection. O(V^2) is fine for our small teaching grid. */
        for (int step = 0; step < MAP_CELLS; ++step) {
            int current = -1, best = INT_MAX;
            for (int i = 0; i < MAP_CELLS; ++i) {
                if (visited[i] || distance[i] >= INT_MAX / 4) continue;
                int h = algorithm == SEARCH_ASTAR ?
                        manhattan(id_position(i), target) : 0;
                int priority = distance[i] + h;
                if (priority < best) { best = priority; current = i; }
            }
            if (current < 0) break;
            if (current == target_id) break;
            visited[current] = 1;
            Position p = id_position(current);
            for (int d = 0; d < 4; ++d) {
                Position npos = {p.x + dirs[d].x, p.y + dirs[d].y};
                if (!game_walkable(g, npos.x, npos.y)) continue;
                int n = cell_id(npos.x, npos.y);
                int cost = distance[current] + enter_cost(g, npos);
                if (!visited[n] && cost < distance[n]) {
                    /* TODO P4 - WEIGHTED SEARCH (assessed):
                       Relax this edge by updating distance[n] and
                       parent[n] when a cheaper route has been found.
                       cost is already calculated using enter_cost().
                       The array-selection loop above supports Dijkstra
                       (h = 0) and A* (Manhattan heuristic). */
                }
            }
        }
    }

    if (distance[target_id] >= INT_MAX / 4) return 0;
    if (total_cost) *total_cost = distance[target_id];
    if (start_id == target_id) {
        if (next) *next = start;
        return 1;
    }
    int current = target_id;
    while (parent[current] != start_id) {
        if (parent[current] < 0) return 0;
        current = parent[current];
    }
    if (next) *next = id_position(current);
    return 1;
}

/* TODO P4: Human vs AI (BLUE only). Called at most once on a shared
   movement tick (same speed as RED). This project provides
   search_next_step() AFTER completing the BFS and weighted-search TODOs
   above. Both the search implementation and AI decision logic are assessed.

   Core behaviour (for the basic AI requirement):
     - if carrying a relic: choose BLUE's base as the goal
     - otherwise choose an active, reachable relic
     - use search_next_step() to find the next neighbouring tile
     - update heading and move at most ONE tile per shared tick

   Possible improvements (the AI need not be perfect):
     - with fog enabled, only target relics on explored cells;
       if none is known, explore a reachable unknown cell
     - re-plan when walls, other players or goals change
     - handle a blocked robot by trying a different valid heading.

   Important: the supplied pathfinding helper sees the true wall/trap map.
   Fog hides unknown relic locations from target selection, not the full map.
   Never claim this is fully unknown-map navigation. */
void game_ai_step(Game *g) {
    if (g->mode != MODE_VS_AI) return;
    /* TODO P4: implement one autonomous decision and movement. */
}



/*==================== SECTION D: NCURSES AND USER INPUT ====================*/



#define MIN_COLS 80
#define MIN_ROWS 25
#define BOARD_X 1
#define BOARD_Y 3
#define PANEL_X 48

#define CP_RED 1
#define CP_BLUE 2
#define CP_WALL 3
#define CP_RELIC 4
#define CP_GOLD 5
#define CP_TRAP 6
#define CP_BASE 7
#define CP_UNKNOWN 8

typedef struct {
    int score;
    char name[20];
    char mode[20];
} ScoreEntry;

typedef struct {
    GameMode mode;
    SearchAlgorithm algorithm;
    int duration;
    int fog;
    char name_red[20];
    char name_blue[20];
} Options;

static const char *search_name(SearchAlgorithm algorithm) {
    switch (algorithm) {
        case SEARCH_BFS: return "BFS";
        case SEARCH_DIJKSTRA: return "Dijkstra";
        case SEARCH_ASTAR: return "A*";
    }
    return "Unknown";
}

static const char *mode_name(GameMode mode) {
    if (mode == MODE_SOLO) return "Solo";
    if (mode == MODE_LOCAL) return "2 Players";
    return "Human vs AI";
}

/* PROVIDED: monotonic clock utility. Used for game ticks and round timer. */
static long long current_milliseconds(void) {
    struct timespec clock_value;
    clock_gettime(CLOCK_MONOTONIC, &clock_value);
    return (long long)clock_value.tv_sec * 1000 + clock_value.tv_nsec / 1000000;
}

static void prepare_color(void) {
    if (!has_colors()) return;
    start_color();
    use_default_colors();
    init_pair(CP_RED, COLOR_RED, -1);
    init_pair(CP_BLUE, COLOR_CYAN, -1);
    init_pair(CP_WALL, COLOR_WHITE, -1);
    init_pair(CP_RELIC, COLOR_GREEN, -1);
    init_pair(CP_GOLD, COLOR_YELLOW, -1);
    init_pair(CP_TRAP, COLOR_MAGENTA, -1);
    init_pair(CP_BASE, COLOR_WHITE, -1);
    init_pair(CP_UNKNOWN, COLOR_BLUE, -1);
}

static void color_on(int pair) {
    if (has_colors()) attron(COLOR_PAIR(pair));
}

static void color_off(int pair) {
    if (has_colors()) attroff(COLOR_PAIR(pair));
}

static int terminal_ready(void) { return COLS >= MIN_COLS && LINES >= MIN_ROWS; }

static void small_terminal_screen(void) {
    erase();
    mvprintw(1, 2, "RELIC RUSH needs at least %d columns x %d rows.",
             MIN_COLS, MIN_ROWS);
    mvprintw(3, 2, "Current terminal: %d x %d", COLS, LINES);
    mvprintw(5, 2, "Please enlarge your terminal window. Press Q to leave.");
    refresh();
}

static void sanitize_name(char *str) {
    size_t len = strlen(str);
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)str[i];
        if (!(isalnum(c) || c == '-' || c == '_')) str[i] = '_';
    }
}

/* TODO P1: Ask for a player's name, validate/sanitize it and store it
   in `name` (max size-1 chars, null terminated). Enter may keep the default.
   `sanitize_name` above is a provided helper you may reuse. */
static void ask_name(char *name, size_t size, const char *prompt) {
    (void)name;
    (void)size;
    (void)prompt;
    (void)sanitize_name;  /* remove when implementing name entry */
    /* TODO P1: display a prompt and call getnstr() safely. */
}

static int score_compare(const void *a, const void *b) {
    const ScoreEntry *left = a;
    const ScoreEntry *right = b;
    if (left->score != right->score)
        return left->score < right->score ? 1 : -1;
    return strcmp(left->name, right->name);
}

static int load_scores(ScoreEntry *scores, int capacity) {
    FILE *file = fopen("leaderboard.txt", "r");
    if (!file) return 0;
    char line[120];
    int count = 0;
    while (count < capacity && fgets(line, sizeof(line), file)) {
        ScoreEntry entry = {0};
        if (sscanf(line, "%d\t%19[^\t]\t%19[^\n]", &entry.score,
                   entry.name, entry.mode) == 3)
            scores[count++] = entry;
    }
    fclose(file);
    qsort(scores, (size_t)count, sizeof(scores[0]), score_compare);
    return count;
}

/* TODO P5: Update leaderboard.txt using file I/O.
   Store at most MAX_LEADERBOARD entries ordered by score (descending).
   Handle a missing/empty file and possible file-open errors gracefully.
   load_scores() and score_compare() above are helpers. */
static int save_score(const char *name, int score, const char *mode) {
    (void)name;
    (void)score;
    (void)mode;
    /* TODO P5: append the new result, sort and write the top 10.
       Useful functions: load_scores(), qsort(), fopen(), fprintf(), fclose().
       Return 1 on success; 0 if the file cannot be written. */
    return 0;
}

static void draw_leaderboard(int x, int y, int max_rows) {
    ScoreEntry scores[MAX_LEADERBOARD] = {0};
    int count = load_scores(scores, MAX_LEADERBOARD);
    mvprintw(y, x, "TOP SCORES");
    if (count == 0) mvprintw(y + 1, x, "No scores yet");
    for (int i = 0; i < count && i < max_rows; ++i) {
        mvprintw(y + i + 1, x, "%2d. %-12.12s %5d",
                 i + 1, scores[i].name, scores[i].score);
    }
}

/* TODO P1: Customise the opening screen with clear instructions,
   the three available modes and controls. A sample menu is provided. */
static void draw_menu(const Options *options) {
    erase();
    if (!terminal_ready()) {
        small_terminal_screen();
        return;
    }
    color_on(CP_GOLD);
    mvprintw(1, 5, "=====================================================");
    mvprintw(2, 5, "   RELIC RUSH: THE ANCIENT VAULT   [C / ncurses]   ");
    mvprintw(3, 5, "=====================================================");
    color_off(CP_GOLD);
    mvprintw(5, 6, "Explore a mystery vault, pick up relics, and deliver them!");
    mvprintw(7, 8, "1   SOLO CHALLENGE");
    mvprintw(8, 8, "2   TWO PLAYERS (one keyboard)");
    mvprintw(9, 8, "3   HUMAN vs AI ROBOT");
    mvprintw(11, 6, "OPTIONS (press keys to change):");
    mvprintw(12, 8, "A   AI pathfinding  : %-12s", search_name(options->algorithm));
    mvprintw(13, 8, "F   Mystery fog     : %s", options->fog ? "ON" : "OFF");
    mvprintw(14, 8, "T   Round duration  : %d seconds", options->duration);
    mvprintw(16, 6, "Player 1: W A S D to STEER (automatic movement)");
    mvprintw(17, 6, "Player 2: I J K L to STEER (or arrow keys)");
    mvprintw(18, 6, "Pass over relic to pick up; over YOUR base to score.");
    mvprintw(20, 6, "P = pause, H = help, F = toggle fog, Q = quit round");
    mvprintw(22, 6, "Press 1, 2 or 3 to play. Press Q here to exit.");
    refresh();
}

static int pick_mode(Options *options) {
    timeout(100);
    for (;;) {
        draw_menu(options);
        int key = getch();
        if (key == KEY_RESIZE) continue;
        if (key == ERR) continue;
        if (key >= 0 && key < 256) key = tolower((unsigned char)key);
        if (key == 'q') return 0;
        if (key == '1') {             /* PROVIDED: solo mode works as a demo. */
            options->mode = MODE_SOLO;
            return 1;
        }
        if (key == '2' || key == '3') {
            /* TODO P1: implement the two other menu options.
               '2' means MODE_LOCAL; '3' means MODE_VS_AI.
               Store the selected mode in options->mode and return 1.
               Until you do, these two menu options are not active. */
        }
        if (key == 'a') {
            options->algorithm = (SearchAlgorithm)((options->algorithm + 1) % 3);
        } else if (key == 'f') {
            options->fog = !options->fog;
        } else if (key == 't') {
            options->duration = options->duration == 90 ? 120 :
                                options->duration == 120 ? 180 : 90;
        }
    }
}

static void render_game(const Game *g, int seconds_left, int paused, int show_help) {
    erase();
    if (!terminal_ready()) { small_terminal_screen(); return; }
    color_on(CP_GOLD);
    mvprintw(0, 1, "RELIC RUSH: THE ANCIENT VAULT");
    color_off(CP_GOLD);
    mvprintw(1, 1, "%-11.11s | %3ds | Level %d/%d | %3dms/tick | %s",
             mode_name(g->mode), seconds_left, g->level, MAX_LEVEL,
             game_tick_ms(g), g->fog_enabled ? "FOG ON" : "FOG OFF");

    /* Board outline. */
    mvaddch(BOARD_Y - 1, BOARD_X - 1, '+');
    mvhline(BOARD_Y - 1, BOARD_X, '-', MAP_W);
    mvaddch(BOARD_Y - 1, BOARD_X + MAP_W, '+');
    for (int y = 0; y < MAP_H; ++y) {
        mvaddch(BOARD_Y + y, BOARD_X - 1, '|');
        mvaddch(BOARD_Y + y, BOARD_X + MAP_W, '|');
        for (int x = 0; x < MAP_W; ++x) {
            int col = CP_BASE;
            char character = ' ';
            if (g->fog_enabled && !g->explored[y][x]) {
                character = '?';
                col = CP_UNKNOWN;
            } else if (g->wall[y][x]) {
                character = '#';
                col = CP_WALL;
            } else if (g->trap[y][x]) {
                character = '^';
                col = CP_TRAP;
            } else {
                int relic = game_relic_at(g, x, y);
                if (relic >= 0) {
                    character = g->relics[relic].value == 20 ? '$' : '*';
                    col = g->relics[relic].value == 20 ? CP_GOLD : CP_RELIC;
                }
            }
            if (x == g->robots[0].base.x && y == g->robots[0].base.y) {
                character = 'R'; col = CP_RED;
            }
            if (g->mode != MODE_SOLO && x == g->robots[1].base.x &&
                y == g->robots[1].base.y) {
                character = 'B'; col = CP_BLUE;
            }
            for (int p = 0; p < game_active_player_count(g); ++p) {
                if (g->robots[p].position.x == x && g->robots[p].position.y == y) {
                    /* TODO P2 (robot drawing): Currently the body is '1'/'2'.
                       Enhance the robot drawing to show its current heading
                       using <, >, ^ or v as a head/indicator. You can either
                       replace the body symbol or draw a separate adjacent
                       character as long as the direction is clear. */
                    character = p == 0 ? '1' : '2';
                    col = p == 0 ? CP_RED : CP_BLUE;
                }
            }
            color_on(col);
            mvaddch(BOARD_Y + y, BOARD_X + x, character);
            color_off(col);
        }
    }
    mvaddch(BOARD_Y + MAP_H, BOARD_X - 1, '+');
    mvhline(BOARD_Y + MAP_H, BOARD_X, '-', MAP_W);
    mvaddch(BOARD_Y + MAP_H, BOARD_X + MAP_W, '+');

    /* TODO P5: Create a clear scoreboard showing name, current score,
       deliveries and carried relic value for each active player.
       In Human vs AI mode also show the search algorithm. */
    mvprintw(3, PANEL_X, "SCOREBOARD - TODO P5");
    mvprintw(5, PANEL_X, "Display player data here");
    mvprintw(13, PANEL_X, "Level: %d", g->level);
    mvprintw(14, PANEL_X, "LEGEND");
    mvprintw(15, PANEL_X, "* relic +10");
    mvprintw(16, PANEL_X, "$ gold  +20");
    mvprintw(17, PANEL_X, "^ trap  -4");
    mvprintw(18, PANEL_X, "# wall  -2");
    mvprintw(19, PANEL_X, "R/B = home bases");

    mvprintw(21, 1, "Event: %-70.70s", g->message);
    if (show_help) {
        mvprintw(22, 1, "RED: WASD to turn   BLUE: IJKL / arrows to turn");
        mvprintw(23, 1, "Auto-move; touch relic to collect, pass over R/B to score.");
    } else {
        mvprintw(22, 1, "WASD / IJKL steer | one penalty per hit; turn to resume");
        mvprintw(23, 1, "P pause   H help   F fog   Q menu   R restart");
    }
    if (paused) {
        attron(A_BOLD);
        mvprintw(1, 56, "[PAUSED]");
        attroff(A_BOLD);
    }
    refresh();
}

static int process_key(Game *g, int key, int *pause, int *help, int *restart) {
    if (key == ERR || key == KEY_RESIZE) return 0;
    if (key >= 0 && key < 256) key = tolower((unsigned char)key);
    if (key == 'q') return -1;
    if (key == 'p') { *pause = !*pause; return 0; }
    if (key == 'h') { *help = !*help; return 0; }
    if (key == 'f') { g->fog_enabled = !g->fog_enabled; return 0; }
    if (key == 'r') { *restart = 1; return 0; }
    if (*pause) return 0;
    /* TODO P2: map W/A/S/D to heading for RED (player 0).
       In MODE_LOCAL, map I/J/K/L (and optionally arrow keys) to
       heading for BLUE (player 1). Keep the global controls above.
       A single key selects heading; movement occurs on a world tick. */
    (void)g;
    return 0;
}

/* Returns: 0=menu, 1=replay, 2=exit program. */
static int end_screen(const Game *g, int save_ok) {
    timeout(100);
    for (;;) {
        erase();
        if (!terminal_ready()) { small_terminal_screen(); }
        else {
            color_on(CP_GOLD);
            mvprintw(2, 6, "================ ROUND COMPLETE ================");
            color_off(CP_GOLD);
            /* TODO P5: Show final score(s), player name(s), winner/draw
               in two-player modes, and the game mode. */
            mvprintw(5, 8, "Mode: %s", mode_name(g->mode));
            mvprintw(7, 8, "Final score / winner: TODO P5");
            mvprintw(12, 8, "%s", save_ok ?
                     "Scores saved in leaderboard.txt" :
                     "Unable to write leaderboard.txt (check permissions)");
            draw_leaderboard(8, 14, 6);
            mvprintw(23, 8, "R replay    M main menu    Q quit");
            refresh();
        }
        int key = getch();
        if (key == KEY_RESIZE) continue;
        if (key >= 0 && key < 256) key = tolower((unsigned char)key);
        if (key == 'r') return 1;
        if (key == 'm') return 0;
        if (key == 'q') return 2;
    }
}

/* One shared movement tick. Alternate who moves first to avoid always
   favouring RED when two robots want the same relic/cell simultaneously. */
static void world_tick(Game *game, int tick_index) {
    if (game->mode == MODE_SOLO) {
        game_tick_player(game, 0);
        return;
    }
    for (int n = 0; n < 2; ++n) {
        int p = ((tick_index & 1) + n) % 2;
        if (p == 1 && game->mode == MODE_VS_AI)
            game_ai_step(game);
        else
            game_tick_player(game, p);
    }
}

static int play_round(const Options *options, unsigned int seed) {
    Game game;
    game_init(&game, seed, options->mode, options->algorithm,
              options->duration, options->fog,
              options->name_red, options->name_blue);
    /* PROVIDED LOOP SCAFFOLD: time limit and automatic ticks are wired up.
       TODO P2: Read this loop and make sure your game correctly responds
       to direction changes, pause, round end, and the current tick speed. */
    long long started = current_milliseconds();
    long long last_tick = started;
    long long paused_at = 0;
    long long paused_total = 0;
    int paused = 0, show_help = 0, restart = 0, tick_index = 0;
    timeout(30);

    for (;;) {
        long long now = current_milliseconds();
        if (!terminal_ready()) {
            if (!paused) { paused = 1; paused_at = now; }
            small_terminal_screen();
        }
        int key = getch();
        if (key == KEY_RESIZE) continue;
        int was_paused = paused;
        if (terminal_ready()) {
            if (process_key(&game, key, &paused, &show_help, &restart) == -1)
                return 0;
            /* Drain queued presses; both humans can steer between ticks. */
            timeout(0);
            for (int n = 0; n < 15; ++n) {
                key = getch();
                if (key == ERR) break;
                if (process_key(&game, key, &paused, &show_help, &restart) == -1)
                    return 0;
            }
            timeout(30);
        }
        if (restart) return 1;
        now = current_milliseconds();
        if (!was_paused && paused) paused_at = now;
        if (was_paused && !paused) {
            paused_total += now - paused_at;
            last_tick = now; /* no burst of catch-up moves after pause */
        }
        long long elapsed = (paused ? paused_at : now) - started - paused_total;
        int seconds_left = options->duration - (int)(elapsed / 1000);
        if (seconds_left < 0) seconds_left = 0;
        if (!paused && seconds_left > 0 &&
            now - last_tick >= game_tick_ms(&game)) {
            world_tick(&game, tick_index++);
            last_tick = now; /* level changes adjust the very next interval */
        }
        render_game(&game, seconds_left, paused, show_help);
        if (!paused && seconds_left == 0) {
            int saved = save_score(game.robots[0].name, game.robots[0].score,
                                   mode_name(game.mode));
            if (game.mode == MODE_LOCAL)
                saved &= save_score(game.robots[1].name, game.robots[1].score,
                                    mode_name(game.mode));
            return end_screen(&game, saved);
        }
    }
}

void run_application(void) {
    Options options = {MODE_SOLO, SEARCH_BFS, 120, 1, "RED", "BLUE"};
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    prepare_color();
    unsigned int seed = (unsigned int)time(NULL);
    int exit_app = 0;

    while (!exit_app && pick_mode(&options)) {
        ask_name(options.name_red, sizeof(options.name_red), "Player RED - enter a name:");
        if (options.mode == MODE_LOCAL)
            ask_name(options.name_blue, sizeof(options.name_blue),
                     "Player BLUE - enter a name:");
        else if (options.mode == MODE_VS_AI)
            snprintf(options.name_blue, sizeof(options.name_blue), "AI");
        for (;;) {
            int outcome = play_round(&options, ++seed);
            if (outcome == 1) continue;
            if (outcome == 2) exit_app = 1;
            break;
        }
    }
    endwin();
}



/*==================== SECTION E: MAIN ====================*/


int main(void) {
    setlocale(LC_ALL, "");
    run_application();
    return 0;
}
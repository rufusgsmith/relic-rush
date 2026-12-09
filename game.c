#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "game.h"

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

/* adds one relic in a random free cell. called MAX_RELICS times at the
   start and once after each delivery so there's always 6 on the map */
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

        g->relics[slot].position.x = x;
        g->relics[slot].position.y = y;
        /* roughly 1 in 4 is gold, any more and normal relics weren't worth going for */
        if (random_range(g, 1, 4) == 1) {
            g->relics[slot].value = 20;
        } else {
            g->relics[slot].value = 10;
        }
        g->relics[slot].active = 1;
        return;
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
    /* fog mode 2 (fog of war): wipe what was seen before so only the area
       around the robots is visible, explore mode keeps it */
    if (g->fog_enabled == 2) memset(g->explored, 0, sizeof(g->explored));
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
/* Change heading (do NOT move here).
   Directions must be cardinal unit vectors. Turning to a DIFFERENT
   heading unlocks the robot after a collision; repeating the same
   direction does not unlock it. */
int game_set_heading(Game *g, int player, int dx, int dy) {
    if (player < 0 || player >= game_active_player_count(g) ||
        (dx == 0 && dy == 0) || (dx != 0 && dy != 0) ||
        dx < -1 || dx > 1 || dy < -1 || dy > 1) return 0;
    Robot *r = &g->robots[player];
    if (r->heading.x == dx && r->heading.y == dy) {
        return 0;
    }

    r->heading = (Position){dx, dy};
    r->blocked = 0;
    return 1;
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

/* Every 5 combined deliveries raises the shared level (up to MAX_LEVEL).
   generate_ruins() and spawn_traps() only ADD obstacles and never
   disconnect the map, so the existing map is kept. */
static void update_level(Game *g) {
    /* both robots count towards the level, in solo blue just stays on 0 */
    int total_deliveries = g->robots[0].deliveries + g->robots[1].deliveries;
    int new_level = 1 + total_deliveries / DELIVERIES_PER_LEVEL;

    if (new_level > MAX_LEVEL) new_level = MAX_LEVEL;
    /* only regenerate when the level goes up, otherwise every delivery
       would add more walls */
    if (new_level <= g->level) return;
    g->level = new_level;

    /* 24 walls +20 per level and 4 traps +4 per level. tick speed comes
       from g->level in game_tick_ms() so nothing else to do for that */
    generate_ruins(g, 24 + 20 * (new_level - 1));
    spawn_traps(g, 4 * new_level);
    snprintf(g->message, sizeof(g->message),
             "LEVEL %d! The vault shifts: more walls, more traps, faster.",
             new_level);
}

/* Automatically act when ENTERING a reward cell or the robot's own base.
   Pickup does not score; delivery increases score and may advance the level. */
static void resolve_cell(Game *g, int player) {
    Robot *r = &g->robots[player];
    int relic = game_relic_at(g, r->position.x, r->position.y);

    /* can only carry one at a time, so if already carrying just drive over it */
    if (relic >= 0 && r->carrying == 0) {
        r->carrying = g->relics[relic].value;
        g->relics[relic].active = 0;
        snprintf(g->message, sizeof(g->message),
                 "%s picked up %s. Pass over your home base to deliver!",
                 r->name, r->carrying == 20 ? "GOLD" : "a relic");
    }

    /* has to be your own base, the other one doesn't count */
    if (r->carrying > 0 && pos_equal(r->position, r->base)) {
        r->score += r->carrying;
        r->deliveries++;
        snprintf(g->message, sizeof(g->message),
                 "%s delivered +%d!", r->name, r->carrying);
        r->carrying = 0;
        spawn_relic(g);
        update_level(g);
    }
}

/* Move a robot ONE CELL in a cardinal direction.
   Suggested order: validate direction, check wall / opponent, apply a
   one-time penalty and mark blocked, or move; then handle traps, reveal
   the map and resolve pickup / delivery.
   - wall/boundary -2; other robot -1; entering a trap -4
   - do not move into walls or another robot
   - traversing traps is allowed; scores may be negative
   - game_tick_player() must prevent repeated impact penalties. */
int game_move(Game *g, int player, int dx, int dy) {
    if (player < 0 || player >= game_active_player_count(g) ||
        (dx == 0 && dy == 0) || (dx != 0 && dy != 0) ||
        dx < -1 || dx > 1 || dy < -1 || dy > 1) return 0;
    Robot *r = &g->robots[player];
    int target_x = r->position.x + dx;
    int target_y = r->position.y + dy;

    /* wall or edge: -2. setting blocked stops game_tick_player() moving us
       again until the heading changes, otherwise it'd be -2 every tick */
    if (!game_walkable(g, target_x, target_y)) {
        r->score -= 2;
        r->blocked = 1;
        snprintf(g->message, sizeof(g->message),
                 "%s hit a wall! -2. Turn to move again.", r->name);
        return 0;
    }

    /* in solo the blue robot isn't on the map so skip this */
    if (game_active_player_count(g) == 2) {
        Position target = {target_x, target_y};
        /* same as hitting a wall but only -1 */
        if (pos_equal(target, g->robots[1 - player].position)) {
            r->score -= 1;
            r->blocked = 1;
            snprintf(g->message, sizeof(g->message),
                     "%s bumped into the other robot! -1.", r->name);
            return 0;
        }
    }

    r->position.x = target_x;
    r->position.y = target_y;

    /* traps dont stop you, you just lose 4 */
    if (g->trap[target_y][target_x]) {
        r->score -= 4;
        snprintf(g->message, sizeof(g->message),
                 "%s stepped on a trap! -4.", r->name);
    }

    game_reveal(g);
    resolve_cell(g, player);
    return 1;
}

/* terminal characters are about twice as tall as they are wide, so moving
   up/down every tick looked way faster than left/right. this skips every
   other vertical step. returns 1 if this tick should be skipped */
static int skip_vertical_tick(Robot *r) {
    if (r->heading.y == 0) {
        r->vertical_wait = 0;
        return 0;
    }
    r->vertical_wait = !r->vertical_wait;
    return !r->vertical_wait;
}

/* During each world tick, move in the CURRENT heading without
   requiring another key press; stop while blocked until a DIFFERENT
   heading is selected. Keep one movement opportunity per player per tick. */
int game_tick_player(Game *g, int player) {
    if (player < 0 || player >= game_active_player_count(g)) return 0;
    Robot *r = &g->robots[player];
    if (r->blocked) return 0;
    if (skip_vertical_tick(r)) return 0;
    return game_move(g, player, r->heading.x, r->heading.y);
}



/*==================== SECTION C: SEARCH AND AUTONOMOUS BOT ====================*/



static int cell_id(int x, int y) { return y * MAP_W + x; }
static Position id_position(int id) { return (Position){id % MAP_W, id / MAP_W}; }

/* Provided helper for weighted search: traps are passable, but costly.
   Normal cell = 1; trap = 10. This is a planning cost, not score loss. */
static int enter_cost(const Game *g, Position p) {
    return 1 + (g->trap[p.y][p.x] ? 9 : 0);
}

/* Pathfinding with BFS (fewest steps) or Dijkstra (cheapest; traps
   cost 10). Returns 1 if a route exists and optionally writes its NEXT cell
   and total cost. Each open map cell is a node with up to four neighbours. */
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
                /* mark it when it's queued not when it's popped, or the same
                   cell can end up in the queue more than once */
                visited[n] = 1;
                distance[n] = distance[current] + 1;
                parent[n] = current;   /* used to walk the path back at the end */
                queue[back++] = n;
            }
        }
    } else {
        /* Dijkstra with a simple array-based
           priority selection. O(V^2) is fine for our small teaching grid. */
        for (int step = 0; step < MAP_CELLS; ++step) {
            int current = -1, best = INT_MAX;
            for (int i = 0; i < MAP_CELLS; ++i) {
                if (visited[i] || distance[i] >= INT_MAX / 4) continue;
                if (distance[i] < best) { best = distance[i]; current = i; }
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
                    /* found a cheaper way to n */
                    distance[n] = cost;
                    parent[n] = current;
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

/* picks where the ai should go. if it's carrying something it heads home,
   otherwise it runs the search to every relic and takes the cheapest one
   (not just the closest in a straight line, a relic behind a wall can be far).
   returns 0 if nothing is reachable. the search uses the real map even with
   fog on, so the ai isnt affected by fog */
static int ai_choose_goal(const Game *g, Position *goal) {
    const Robot *r = &g->robots[1];
    int best_cost = INT_MAX;
    int found = 0;

    if (r->carrying > 0) {
        *goal = r->base;
        return 1;
    }
    for (int i = 0; i < MAX_RELICS; ++i) {
        int cost = 0;
        if (!g->relics[i].active) continue;
        if (!search_next_step(g, r->position, g->relics[i].position,
                              g->algorithm, NULL, &cost)) continue;
        if (cost < best_cost) {
            best_cost = cost;
            *goal = g->relics[i].position;
            found = 1;
        }
    }
    return found;
}

/* Human vs AI (BLUE only). Called at most once per shared tick, so the
   AI is never faster than RED. Re-plans every tick, so it reacts when
   walls, relics or RED change. */
void game_ai_step(Game *g) {
    if (g->mode != MODE_VS_AI) return;
    Robot *r = &g->robots[1];
    Position goal;
    Position next;

    if (!ai_choose_goal(g, &goal)) return;
    if (!search_next_step(g, r->position, goal, g->algorithm, &next, NULL)) return;
    /* already standing on the goal */
    if (pos_equal(next, r->position)) return;
    /* if red is in the way just wait, walking into it costs -1 */
    if (pos_equal(next, g->robots[0].position)) return;

    game_set_heading(g, 1, next.x - r->position.x, next.y - r->position.y);
    if (skip_vertical_tick(r)) return;   /* so the ai isn't faster vertically than red */
    game_move(g, 1, r->heading.x, r->heading.y);
}



/* Unit tests for the game rules in game.c (no ncurses needed).
   Run with: make test */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../game.h"

/* Fresh game with no walls, traps or relics, so each test sets up exactly
   what it needs. */
static void empty_game(Game *g, GameMode mode) {
    game_init(g, 1, mode, SEARCH_BFS, 120, 0, "RED", "BLUE");
    memset(g->wall, 0, sizeof(g->wall));
    memset(g->trap, 0, sizeof(g->trap));
    memset(g->relics, 0, sizeof(g->relics));
}

static void place(Game *g, int player, int x, int y, int dx, int dy) {
    g->robots[player].position = (Position){x, y};
    g->robots[player].heading = (Position){dx, dy};
    g->robots[player].blocked = 0;
    g->robots[player].vertical_wait = 0;
}

static void test_init(void) {
    for (unsigned seed = 1; seed <= 20; ++seed) {
        Game g;
        game_init(&g, seed, MODE_LOCAL, SEARCH_BFS, 120, 0, "Ann", "Bob");
        assert(g.level == 1);
        assert(strcmp(g.robots[0].name, "Ann") == 0);
        for (int p = 0; p < 2; ++p) {
            assert(g.robots[p].position.x == g.robots[p].base.x);
            assert(g.robots[p].position.y == g.robots[p].base.y);
            assert(g.robots[p].score == 0 && g.robots[p].carrying == 0);
        }
        assert(game_count_relics(&g) == MAX_RELICS);
        for (int i = 0; i < MAX_RELICS; ++i) {
            Relic r = g.relics[i];
            assert(r.value == 10 || r.value == 20);
            assert(game_walkable(&g, r.position.x, r.position.y));
            assert(!g.trap[r.position.y][r.position.x]);
        }
        assert(game_connected(&g));
    }
}

static void test_default_names(void) {
    Game g;
    game_init(&g, 1, MODE_LOCAL, SEARCH_BFS, 120, 0, "", NULL);
    assert(strcmp(g.robots[0].name, "RED") == 0);
    assert(strcmp(g.robots[1].name, "BLUE") == 0);
}

static void test_set_heading(void) {
    Game g;
    empty_game(&g, MODE_SOLO);
    assert(game_set_heading(&g, 0, 1, 1) == 0);   /* diagonal */
    assert(game_set_heading(&g, 0, 0, 0) == 0);   /* no direction */
    assert(game_set_heading(&g, 0, 2, 0) == 0);   /* not a unit step */
    assert(game_set_heading(&g, 1, 0, 1) == 0);   /* no BLUE in solo */
    assert(game_set_heading(&g, 0, 0, -1) == 1);
    assert(g.robots[0].heading.x == 0 && g.robots[0].heading.y == -1);

    /* Repeating the same heading does not unblock; a new one does. */
    g.robots[0].blocked = 1;
    assert(game_set_heading(&g, 0, 0, -1) == 0);
    assert(g.robots[0].blocked == 1);
    assert(game_set_heading(&g, 0, 1, 0) == 1);
    assert(g.robots[0].blocked == 0);
}

static void test_tick_moves_one_cell(void) {
    Game g;
    empty_game(&g, MODE_SOLO);
    place(&g, 0, 10, 5, 1, 0);
    assert(game_tick_player(&g, 0) == 1);
    assert(g.robots[0].position.x == 11 && g.robots[0].position.y == 5);
    /* Setting a heading alone never moves the robot. */
    game_set_heading(&g, 0, 0, 1);
    assert(g.robots[0].position.x == 11 && g.robots[0].position.y == 5);
    assert(game_tick_player(&g, 0) == 1);
    assert(g.robots[0].position.y == 6);
}

static void test_vertical_half_speed(void) {
    Game g;
    empty_game(&g, MODE_SOLO);
    /* Sideways: one cell every tick. */
    place(&g, 0, 10, 5, 1, 0);
    for (int i = 0; i < 6; ++i) game_tick_player(&g, 0);
    assert(g.robots[0].position.x == 16);
    /* Up/down: first step straight away, then one cell every other tick. */
    place(&g, 0, 10, 2, 0, 1);
    assert(game_tick_player(&g, 0) == 1 && g.robots[0].position.y == 3);
    assert(game_tick_player(&g, 0) == 0 && g.robots[0].position.y == 3);
    for (int i = 0; i < 4; ++i) game_tick_player(&g, 0);
    assert(g.robots[0].position.y == 5);
    /* Turning sideways goes back to full speed on the next tick. */
    game_set_heading(&g, 0, 1, 0);
    assert(game_tick_player(&g, 0) == 1);
    assert(game_tick_player(&g, 0) == 1);
}

static void test_fog_modes(void) {
    for (int fog = 1; fog <= 2; ++fog) {
        Game g;
        empty_game(&g, MODE_SOLO);
        g.fog_enabled = fog;
        place(&g, 0, 5, 5, 1, 0);
        game_reveal(&g);
        assert(g.explored[5][5]);
        for (int i = 0; i < 10; ++i) game_tick_player(&g, 0);   /* now at x = 15 */
        assert(g.explored[5][15]);
        /* EXPLORE remembers the start; FOG OF WAR forgets it. */
        assert(g.explored[5][5] == (fog == 1));
    }
}

static void test_wall_penalty_once(void) {
    Game g;
    empty_game(&g, MODE_SOLO);
    place(&g, 0, 10, 5, 1, 0);
    g.wall[5][11] = 1;
    assert(game_tick_player(&g, 0) == 0);
    assert(g.robots[0].position.x == 10);
    assert(g.robots[0].score == -2 && g.robots[0].blocked);
    /* Later ticks do not repeat the penalty. */
    for (int i = 0; i < 5; ++i) game_tick_player(&g, 0);
    assert(g.robots[0].score == -2);
    /* Turning frees the robot. */
    game_set_heading(&g, 0, 0, 1);
    assert(game_tick_player(&g, 0) == 1);
}

static void test_map_edge_is_a_wall(void) {
    Game g;
    empty_game(&g, MODE_SOLO);
    place(&g, 0, 0, 5, -1, 0);
    assert(game_tick_player(&g, 0) == 0);
    assert(g.robots[0].position.x == 0);
    assert(g.robots[0].score == -2 && g.robots[0].blocked);
}

static void test_robot_collision(void) {
    Game g;
    empty_game(&g, MODE_LOCAL);
    place(&g, 0, 10, 5, 1, 0);
    place(&g, 1, 11, 5, -1, 0);
    assert(game_tick_player(&g, 0) == 0);
    assert(g.robots[0].position.x == 10);
    assert(g.robots[0].score == -1 && g.robots[0].blocked);
    assert(g.robots[1].score == 0);   /* only the mover is penalised */

    /* In solo, BLUE is not on the map, so its old position is free. */
    empty_game(&g, MODE_SOLO);
    place(&g, 0, 10, 5, 1, 0);
    g.robots[1].position = (Position){11, 5};
    assert(game_tick_player(&g, 0) == 1);
}

static void test_trap_penalty_keeps_moving(void) {
    Game g;
    empty_game(&g, MODE_SOLO);
    place(&g, 0, 10, 5, 1, 0);
    g.trap[5][11] = 1;
    assert(game_tick_player(&g, 0) == 1);
    assert(g.robots[0].position.x == 11);
    assert(g.robots[0].score == -4 && !g.robots[0].blocked);
    assert(game_tick_player(&g, 0) == 1);   /* rolls straight on */
    assert(g.robots[0].score == -4);
}

static void test_pickup(void) {
    Game g;
    empty_game(&g, MODE_SOLO);
    g.relics[0] = (Relic){{11, 5}, 20, 1};
    g.relics[1] = (Relic){{12, 5}, 10, 1};
    place(&g, 0, 10, 5, 1, 0);
    game_tick_player(&g, 0);
    assert(g.robots[0].carrying == 20);
    assert(!g.relics[0].active);
    assert(g.robots[0].score == 0);           /* pickup does not score */
    /* Already carrying: the next relic stays on the map. */
    game_tick_player(&g, 0);
    assert(g.robots[0].carrying == 20);
    assert(g.relics[1].active);
}

static void test_delivery(void) {
    Game g;
    empty_game(&g, MODE_LOCAL);
    Position base = g.robots[0].base;
    place(&g, 0, base.x - 1, base.y, 1, 0);
    g.robots[0].carrying = 10;
    game_tick_player(&g, 0);
    assert(g.robots[0].score == 10);
    assert(g.robots[0].deliveries == 1);
    assert(g.robots[0].carrying == 0);
    assert(game_count_relics(&g) == 1);       /* a replacement relic spawned */

    /* The other robot's base does not accept a delivery. */
    Position other = g.robots[1].base;
    place(&g, 1, 20, 2, 1, 0);                /* move BLUE off its base */
    place(&g, 0, other.x, other.y - 1, 0, 1);
    g.robots[0].carrying = 20;
    game_tick_player(&g, 0);
    assert(g.robots[0].carrying == 20);
    assert(g.robots[0].score == 10);
}

static void deliver_once(Game *g) {
    Position base = g->robots[0].base;
    memset(g->wall, 0, sizeof(g->wall));    /* keep the path clear */
    memset(g->trap, 0, sizeof(g->trap));
    place(g, 0, base.x - 1, base.y, 1, 0);
    g->robots[0].carrying = 10;
    game_tick_player(g, 0);
}

static void test_level_up(void) {
    Game g;
    game_init(&g, 7, MODE_SOLO, SEARCH_BFS, 120, 0, "RED", "BLUE");
    int walls = game_count_walls(&g), traps = game_count_traps(&g);
    assert(game_tick_ms(&g) == 400);
    for (int i = 0; i < DELIVERIES_PER_LEVEL - 1; ++i) {
        Position base = g.robots[0].base;
        place(&g, 0, base.x - 1, base.y, 1, 0);
        g.wall[base.y][base.x - 1] = 0;
        g.trap[base.y][base.x - 1] = 0;
        g.robots[0].carrying = 10;
        game_tick_player(&g, 0);
    }
    assert(g.level == 1);
    Position base = g.robots[0].base;
    place(&g, 0, base.x - 1, base.y, 1, 0);
    g.wall[base.y][base.x - 1] = 0;
    g.trap[base.y][base.x - 1] = 0;
    g.robots[0].carrying = 10;
    game_tick_player(&g, 0);
    assert(g.level == 2);
    assert(game_count_walls(&g) > walls);     /* obstacles only ever added */
    assert(game_count_traps(&g) > traps);
    assert(game_tick_ms(&g) == 340);          /* and the game speeds up */
    assert(game_connected(&g));

    /* Level never goes past MAX_LEVEL. */
    for (int i = 0; i < 40; ++i) deliver_once(&g);
    assert(g.level == MAX_LEVEL);
    assert(game_tick_ms(&g) == 190);
}

static int enter_cost(const Game *g, Position p) {
    return g->trap[p.y][p.x] ? 10 : 1;
}

static void test_bfs(void) {
    for (unsigned seed = 1; seed <= 20; ++seed) {
        Game g;
        game_init(&g, seed, MODE_SOLO, SEARCH_BFS, 120, 0, "R", "B");
        Position s = g.robots[0].position, next;
        int cost;
        assert(search_next_step(&g, s, s, SEARCH_BFS, &next, &cost) == 1);
        assert(cost == 0);
        for (int y = 0; y < MAP_H; ++y) for (int x = 0; x < MAP_W; ++x) {
            Position t = {x, y}, n2;
            int cost2;
            if (!game_walkable(&g, x, y) || (x == s.x && y == s.y)) continue;
            assert(search_next_step(&g, s, t, SEARCH_BFS, &next, &cost) == 1);
            assert(abs(next.x - s.x) + abs(next.y - s.y) == 1);
            assert(cost >= abs(t.x - s.x) + abs(t.y - s.y));
            /* The first step is on a shortest path. */
            if (next.x != t.x || next.y != t.y) {
                assert(search_next_step(&g, next, t, SEARCH_BFS, &n2, &cost2));
                assert(cost2 == cost - 1);
            }
        }
    }
}

static void test_weighted(void) {
    int trap_routes = 0;
    for (unsigned seed = 1; seed <= 20; ++seed) {
        Game g;
        game_init(&g, seed, MODE_SOLO, SEARCH_DIJKSTRA, 120, 0, "R", "B");
        Position s = g.robots[0].position;
        for (int y = 0; y < MAP_H; ++y) for (int x = 0; x < MAP_W; ++x) {
            Position t = {x, y}, nd, na, nb, n2;
            int cd, ca, cb, c2;
            if (!game_walkable(&g, x, y) || (x == s.x && y == s.y)) continue;
            assert(search_next_step(&g, s, t, SEARCH_DIJKSTRA, &nd, &cd));
            assert(search_next_step(&g, s, t, SEARCH_ASTAR, &na, &ca));
            assert(search_next_step(&g, s, t, SEARCH_BFS, &nb, &cb));
            assert(cd == ca);   /* A* finds the same cheapest cost */
            assert(cd >= cb);   /* every step costs at least 1 */
            if (cd > cb) trap_routes++;
            if (nd.x != t.x || nd.y != t.y) {
                assert(search_next_step(&g, nd, t, SEARCH_DIJKSTRA, &n2, &c2));
                assert(c2 == cd - enter_cost(&g, nd));
            }
        }
    }
    assert(trap_routes > 0);    /* traps really change some costs */
}

static void test_search_no_route(void) {
    Game g;
    empty_game(&g, MODE_SOLO);
    Position s = {5, 5}, t = {20, 8}, next;
    int cost;
    /* Box the target in with walls. */
    g.wall[7][20] = g.wall[9][20] = g.wall[8][19] = g.wall[8][21] = 1;
    for (int a = 0; a < 3; ++a)
        assert(search_next_step(&g, s, t, (SearchAlgorithm)a, &next, &cost) == 0);
    /* A wall is never a valid target. */
    assert(search_next_step(&g, s, (Position){20, 7}, SEARCH_BFS, &next, &cost) == 0);
}

static void test_ai(void) {
    for (int a = 0; a < 3; ++a) {
        int delivered = 0;
        for (unsigned seed = 1; seed <= 10; ++seed) {
            Game g;
            game_init(&g, seed, MODE_VS_AI, (SearchAlgorithm)a, 120, 0, "R", "AI");
            Position red = g.robots[0].position;
            for (int t = 0; t < 300; ++t) {
                Position before = g.robots[1].position;
                game_ai_step(&g);
                Position after = g.robots[1].position;
                assert(abs(after.x - before.x) + abs(after.y - before.y) <= 1);
                assert(after.x != red.x || after.y != red.y);
                assert(game_walkable(&g, after.x, after.y));
            }
            assert(g.robots[0].position.x == red.x && g.robots[0].position.y == red.y);
            delivered += g.robots[1].deliveries;
        }
        assert(delivered > 0);
    }

    /* The AI does nothing outside Human vs AI mode. */
    Game g;
    game_init(&g, 1, MODE_LOCAL, SEARCH_BFS, 120, 0, "R", "B");
    Position before = g.robots[1].position;
    for (int t = 0; t < 20; ++t) game_ai_step(&g);
    assert(g.robots[1].position.x == before.x && g.robots[1].position.y == before.y);
}

#define RUN(test) do { test(); printf("PASS  %s\n", #test); } while (0)

int main(void) {
    RUN(test_init);
    RUN(test_default_names);
    RUN(test_set_heading);
    RUN(test_tick_moves_one_cell);
    RUN(test_vertical_half_speed);
    RUN(test_fog_modes);
    RUN(test_wall_penalty_once);
    RUN(test_map_edge_is_a_wall);
    RUN(test_robot_collision);
    RUN(test_trap_penalty_keeps_moving);
    RUN(test_pickup);
    RUN(test_delivery);
    RUN(test_level_up);
    RUN(test_bfs);
    RUN(test_weighted);
    RUN(test_search_no_route);
    RUN(test_ai);
    puts("All tests passed.");
    return 0;
}

#define _POSIX_C_SOURCE 200809L /* clock_gettime on Ubuntu; must come before any #include */

#include <ctype.h>
#include <ncurses.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "game.h"
#include "ui.h"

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

/* Fog settings: 0 off, 1 explore (stays revealed), 2 fog of war. */
static const char *fog_name(int fog) {
    static const char *names[] = {"OFF", "EXPLORE", "FOG OF WAR"};
    return names[fog];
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

/* Ask for a player's name; Enter on an empty line keeps the current one. */
static void ask_name(char *name, size_t size, const char *prompt) {
    char input[64] = "";
    int max = (int)(size - 1 < sizeof(input) - 1 ? size - 1 : sizeof(input) - 1);

    clear();
    mvprintw(5, 8, "%s", prompt);
    mvprintw(6, 8, "(max %d chars, Enter keeps \"%s\")", max, name);
    mvprintw(8, 8, "> ");
    refresh();

    timeout(-1); /* menus leave input non-blocking; getnstr must wait */
    echo();
    curs_set(1);
    int ok = getnstr(input, max);
    noecho();
    curs_set(0);

    if (ok == ERR || input[0] == '\0') return;
    sanitize_name(input);
    snprintf(name, size, "%s", input);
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

/* Adds one result to leaderboard.txt and keeps the top
   MAX_LEADERBOARD scores, highest first. Returns 1 on success, 0 if the
   file cannot be written. */
static int save_score(const char *name, int score, const char *mode) {
    /* One spare slot so the new score fits before we cut back to 10. */
    ScoreEntry scores[MAX_LEADERBOARD + 1] = {0};
    int count = load_scores(scores, MAX_LEADERBOARD); /* 0 if no file yet */
    FILE *file = NULL;

    /* Add the new result at the end of the list. */
    scores[count].score = score;
    snprintf(scores[count].name, sizeof(scores[count].name), "%s", name);
    snprintf(scores[count].mode, sizeof(scores[count].mode), "%s", mode);
    count++;

    /* Sort highest first, then keep only the top 10. */
    qsort(scores, (size_t)count, sizeof(scores[0]), score_compare);
    if (count > MAX_LEADERBOARD) count = MAX_LEADERBOARD;

    /* "w" rewrites the whole file; fail gracefully if it cannot open. */
    file = fopen("leaderboard.txt", "w");
    if (!file) return 0;
    /* Same tab-separated format that load_scores() reads back. */
    for (int i = 0; i < count; ++i) {
        fprintf(file, "%d\t%s\t%s\n",
                scores[i].score, scores[i].name, scores[i].mode);
    }
    fclose(file);
    return 1;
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

/* Home screen: title, the three modes, options and controls. */
static void draw_menu(const Options *options) {
    erase();
    if (!terminal_ready()) {
        small_terminal_screen();
        return;
    }
    box(stdscr, 0, 0);
    attron(A_BOLD);
    color_on(CP_GOLD);
    mvprintw(1, 14, " ___  ___  _     ___   ___    ___  _   _  ___  _  _ ");
    mvprintw(2, 14, "| _ \\| __|| |   |_ _| / __|  | _ \\| | | |/ __|| || |");
    mvprintw(3, 14, "|   /| _| | |__  | | | (__   |   /| |_| |\\__ \\| __ |");
    mvprintw(4, 14, "|_|_\\|___||____||___| \\___|  |_|_\\ \\___/ |___/|_||_|");
    color_off(CP_GOLD);
    color_on(CP_TRAP);
    mvprintw(6, 21, "~ T H E   A N C I E N T   V A U L T ~");
    color_off(CP_TRAP);
    color_on(CP_BLUE);
    mvprintw(9, 8, "PLAY");
    mvprintw(9, 44, "OPTIONS");
    mvprintw(14, 8, "HOW TO PLAY");
    color_off(CP_BLUE);
    attroff(A_BOLD);
    mvprintw(10, 8, "1   Solo challenge");
    mvprintw(11, 8, "2   Two players (one keyboard)");
    mvprintw(12, 8, "3   Human vs AI robot");
    mvprintw(10, 44, "A   AI search : %-8s", search_name(options->algorithm));
    mvprintw(11, 44, "F   Fog       : %s", fog_name(options->fog));
    mvprintw(12, 44, "T   Duration  : %d seconds", options->duration);
    color_on(CP_RED);
    mvprintw(15, 8, "RED");
    color_off(CP_RED);
    printw("   W A S D to steer");
    color_on(CP_BLUE);
    mvprintw(15, 44, "BLUE");
    color_off(CP_BLUE);
    printw("  I J K L (or arrow keys)");
    mvprintw(16, 8, "Robots move on their own: grab relics, then cross YOUR base to score.");
    mvprintw(17, 8, "P = pause, H = help, F = toggle fog, R = restart, Q = quit round");
    mvprintw(19, 8, "* relic +10     $ gold +20     ^ trap -4     # wall -2");
    color_on(CP_GOLD);
    attron(A_BOLD | A_BLINK);
    mvprintw(22, 20, "PRESS 1, 2 OR 3 TO BEGIN   *   Q TO EXIT");
    attroff(A_BOLD | A_BLINK);
    color_off(CP_GOLD);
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
        if (key == '2') {
            options->mode = MODE_LOCAL;
            return 1;
        }
        if (key == '3') {
            options->mode = MODE_VS_AI;
            return 1;
        }
        if (key == 'a') {
            options->algorithm = (SearchAlgorithm)((options->algorithm + 1) % 3);
        } else if (key == 'f') {
            options->fog = (options->fog + 1) % 3;
        } else if (key == 't') {
            options->duration = options->duration == 90 ? 120 :
                                options->duration == 120 ? 180 : 90;
        }
    }
}

/* Returns the arrow for a robot's heading so players can see which way it
   will roll next. Headings are always one of the four unit directions. */
static char heading_symbol(Position heading) {
    if (heading.x == 1) return '>';
    if (heading.x == -1) return '<';
    if (heading.y == -1) return '^';
    return 'v';
}

/* Draws one player's block of the side panel, starting at row y. */
static void draw_player_panel(const Game *g, int player, int y) {
    const Robot *r = &g->robots[player];
    int colour = CP_RED;
    const char *label = "RED";

    /* BLUE gets its own colour and label. */
    if (player == 1) {
        colour = CP_BLUE;
        label = "BLUE";
    }
    color_on(colour);
    mvprintw(y, PANEL_X, "%s: %s", label, r->name);
    color_off(colour);
    /* Fixed columns keep the numbers lined up. */
    mvprintw(y + 1, PANEL_X, "Score:      %6d", r->score);
    mvprintw(y + 2, PANEL_X, "Delivered:  %6d", r->deliveries);
    mvprintw(y + 3, PANEL_X, "Carrying:   %6d", r->carrying);
}

/* Panic mode: the last 10 seconds run 25% faster. */
static int round_tick_ms(const Game *g, int seconds_left) {
    return game_tick_ms(g) * (seconds_left <= 10 ? 3 : 4) / 4;
}

static void render_game(const Game *g, int seconds_left, int paused, int show_help) {
    erase();
    if (!terminal_ready()) { small_terminal_screen(); return; }
    color_on(CP_GOLD);
    mvprintw(0, 1, "RELIC RUSH: THE ANCIENT VAULT");
    color_off(CP_GOLD);
    mvprintw(1, 1, "%-11.11s | %3ds | Level %d/%d | %3dms/tick | %s",
             mode_name(g->mode), seconds_left, g->level, MAX_LEVEL,
             round_tick_ms(g, seconds_left), fog_name(g->fog_enabled));
    if (seconds_left <= 10) {   /* panic: red timer, flashing 4 times a second */
        color_on(CP_RED);
        attron(A_BOLD | ((current_milliseconds() / 250) % 2 ? A_REVERSE : 0));
        mvprintw(1, 15, "%3ds", seconds_left);
        attroff(A_BOLD | A_REVERSE);
        color_off(CP_RED);
    }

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
                    /* The body shows its heading; colour tells RED from BLUE. */
                    character = heading_symbol(g->robots[p].heading);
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

    /* RED always plays; BLUE only in two-robot modes. */
    draw_player_panel(g, 0, 3);
    if (game_active_player_count(g) == 2) {
        draw_player_panel(g, 1, 8);
    }
    /* In Human vs AI, show which search the AI is using. */
    if (g->mode == MODE_VS_AI) {
        mvprintw(12, PANEL_X, "AI search: %s", search_name(g->algorithm));
    }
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
    if (key == 'f') { g->fog_enabled = (g->fog_enabled + 1) % 3; game_reveal(g); return 0; }
    if (key == 'r') { *restart = 1; return 0; }
    if (*pause) return 0;
    /* Keys only change the heading; world_tick() does the moving.
       RED (player 0) steers with W A S D in every mode. */
    if (key == 'w') game_set_heading(g, 0, 0, -1);
    else if (key == 'a') game_set_heading(g, 0, -1, 0);
    else if (key == 's') game_set_heading(g, 0, 0, 1);
    else if (key == 'd') game_set_heading(g, 0, 1, 0);
    /* A human BLUE only exists in 2 Players mode (the AI steers itself). */
    if (g->mode == MODE_LOCAL) {
        if (key == 'i' || key == KEY_UP) game_set_heading(g, 1, 0, -1);
        else if (key == 'j' || key == KEY_LEFT) game_set_heading(g, 1, -1, 0);
        else if (key == 'k' || key == KEY_DOWN) game_set_heading(g, 1, 0, 1);
        else if (key == 'l' || key == KEY_RIGHT) game_set_heading(g, 1, 1, 0);
    }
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
            mvprintw(5, 8, "Mode: %s", mode_name(g->mode));
            /* RED always played, so always show its result. */
            mvprintw(7, 8, "RED   %-19s %5d pts (%d deliveries)",
                     g->robots[0].name, g->robots[0].score,
                     g->robots[0].deliveries);
            /* Two-robot modes: show BLUE and name the winner. */
            if (game_active_player_count(g) == 2) {
                mvprintw(8, 8, "BLUE  %-19s %5d pts (%d deliveries)",
                         g->robots[1].name, g->robots[1].score,
                         g->robots[1].deliveries);
                /* Higher score wins; equal scores are a draw. */
                if (g->robots[0].score > g->robots[1].score) {
                    mvprintw(10, 8, "WINNER: %s", g->robots[0].name);
                } else if (g->robots[1].score > g->robots[0].score) {
                    mvprintw(10, 8, "WINNER: %s", g->robots[1].name);
                } else {
                    mvprintw(10, 8, "DRAW!");
                }
            }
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
       Game loop checked: keys only set the heading (process_key); P freezes
       the clock and the ticks; the round ends at 0 s (end screen) or on Q
       (menu); a world tick runs every game_tick_ms(), which gets shorter as
       the level rises. */
    /* 3... 2... 1... GO! before the clock starts, so no round time is lost. */
    for (int n = 3; n >= 0; --n) {
        render_game(&game, options->duration, 0, 0);
        attron(A_REVERSE | A_BOLD);
        mvprintw(BOARD_Y + MAP_H / 2, BOARD_X + MAP_W / 2 - 2,
                 n ? "  %d  " : " GO! ", n);
        attroff(A_REVERSE | A_BOLD);
        refresh();
        napms(n ? 1000 : 500);
    }
    flushinp();   /* drop keys pressed during the countdown */
    long long started = current_milliseconds();
    long long last_tick = started;
    long long paused_at = 0;
    long long paused_total = 0;
    int paused = 0, show_help = 0, restart = 0, tick_index = 0;
    int last_level = game.level;
    long long flash_until = 0;   /* level-up banner shows until this time */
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
            now - last_tick >= round_tick_ms(&game, seconds_left)) {
            world_tick(&game, tick_index++);
            last_tick = now; /* level changes adjust the very next interval */
            if (game.level > last_level) {
                last_level = game.level;
                flash_until = now + 1500;
            }
        }
        render_game(&game, seconds_left, paused, show_help);
        if (now < flash_until) {
            attron(A_REVERSE | A_BOLD);
            mvprintw(BOARD_Y + MAP_H / 2, BOARD_X + (MAP_W - 31) / 2,
                     "  THE VAULT SHIFTS... LEVEL %d  ", game.level);
            attroff(A_REVERSE | A_BOLD);
            refresh();
        }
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
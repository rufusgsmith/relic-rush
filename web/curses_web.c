/* Browser implementation of web/ncurses.h. Keys come from a JS queue,
   waiting uses emscripten_sleep (needs -sASYNCIFY) so the page stays live. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <emscripten.h>

#include "ncurses.h"

#define ROWS 25
#define COLS_N 80
/* box() corners/edges: JS maps these control codes to line-drawing chars */
#define BOX_TL 1
#define BOX_TR 2
#define BOX_BL 3
#define BOX_BR 4
#define BOX_H 5
#define BOX_V 6

static WINDOW screen_window;
WINDOW *stdscr = &screen_window;
int LINES = ROWS, COLS = COLS_N;

static chtype cells[ROWS * COLS_N];
static chtype current_attr;
static int cur_y, cur_x, delay_ms = -1, echo_on, cursor_on = 1;
static short pair_fg[16];

EM_JS(void, js_draw, (const chtype *buf, int rows, int cols, const short *fg,
                      int cy, int cx, int cursor), {
    Module.drawScreen(HEAPU32.subarray(buf >> 2, (buf >> 2) + rows * cols),
                      rows, cols, HEAP16.subarray(fg >> 1, (fg >> 1) + 16),
                      cursor ? cy * cols + cx : -1);
});
EM_JS(int, js_next_key, (void), { return Module.nextKey(); });
EM_JS(void, js_flush_keys, (void), { Module.keys.length = 0; });
EM_JS(void, js_exit, (void), { Module.onQuit(); });

WINDOW *initscr(void) { erase(); return stdscr; }
int endwin(void) { refresh(); js_exit(); return OK; }
int cbreak(void) { return OK; }
int echo(void) { echo_on = 1; return OK; }
int noecho(void) { echo_on = 0; return OK; }
int keypad(WINDOW *win, bool on) { (void)win; (void)on; return OK; }
int curs_set(int v) { int old = cursor_on; cursor_on = v; return old; }
bool has_colors(void) { return TRUE; }
int start_color(void) { return OK; }
int use_default_colors(void) { return OK; }
int init_pair(short pair, short fg, short bg) {
    (void)bg;
    if (pair > 0 && pair < 16) pair_fg[pair] = fg;
    return OK;
}
int attron(chtype a) { current_attr |= a; return OK; }
int attroff(chtype a) { current_attr &= ~a; return OK; }

int erase(void) {
    for (int i = 0; i < ROWS * COLS_N; ++i) cells[i] = ' ';
    cur_y = cur_x = 0;
    return OK;
}
int clear(void) { return erase(); }

int refresh(void) {
    js_draw(cells, ROWS, COLS_N, pair_fg, cur_y, cur_x, cursor_on);
    return OK;
}

int move(int y, int x) {
    if (y < 0 || y >= ROWS || x < 0 || x >= COLS_N) return ERR;
    cur_y = y;
    cur_x = x;
    return OK;
}

/* writes at the cursor and advances it, like waddch */
static void put(chtype ch) {
    unsigned char c = (unsigned char)(ch & 0xFF);
    if (c == '\n') { cur_x = 0; if (cur_y < ROWS - 1) ++cur_y; return; }
    if (cur_x >= COLS_N) return;
    cells[cur_y * COLS_N + cur_x] = c | (ch & ~0xFFu) | current_attr;
    ++cur_x;
}

int mvaddch(int y, int x, chtype ch) {
    if (move(y, x) == ERR) return ERR;
    put(ch);
    return OK;
}

int mvhline(int y, int x, chtype ch, int n) {
    for (int i = 0; i < n && x + i < COLS_N; ++i) mvaddch(y, x + i, ch);
    return move(y, x);
}

static int vprint(const char *fmt, va_list args) {
    char text[512];
    vsnprintf(text, sizeof text, fmt, args);
    for (const char *p = text; *p; ++p) put((unsigned char)*p);
    return OK;
}

int printw(const char *fmt, ...) {
    va_list args;
    va_start(args, fmt);
    vprint(fmt, args);
    va_end(args);
    return OK;
}

int mvprintw(int y, int x, const char *fmt, ...) {
    if (move(y, x) == ERR) return ERR;
    va_list args;
    va_start(args, fmt);
    vprint(fmt, args);
    va_end(args);
    return OK;
}

int box(WINDOW *win, chtype v, chtype h) {
    (void)win; (void)v; (void)h;
    for (int x = 1; x < COLS_N - 1; ++x) { mvaddch(0, x, BOX_H); mvaddch(ROWS - 1, x, BOX_H); }
    for (int y = 1; y < ROWS - 1; ++y) { mvaddch(y, 0, BOX_V); mvaddch(y, COLS_N - 1, BOX_V); }
    mvaddch(0, 0, BOX_TL); mvaddch(0, COLS_N - 1, BOX_TR);
    mvaddch(ROWS - 1, 0, BOX_BL); mvaddch(ROWS - 1, COLS_N - 1, BOX_BR);
    return OK;
}

void timeout(int delay) { delay_ms = delay; }

int getch(void) {
    refresh();   /* real getch refreshes stdscr too */
    int key = js_next_key();
    if (key != ERR || delay_ms == 0) return key;
    if (delay_ms > 0) {
        emscripten_sleep(delay_ms);
        return js_next_key();
    }
    while ((key = js_next_key()) == ERR) emscripten_sleep(16);
    return key;
}

int getnstr(char *str, int n) {
    int len = 0;
    int saved_delay = delay_ms;
    delay_ms = -1;
    for (;;) {
        int key = getch();
        if (key == '\n' || key == '\r') break;
        if ((key == KEY_BACKSPACE || key == 127 || key == 8) && len > 0) {
            --len;
            if (echo_on) { mvaddch(cur_y, cur_x - 1, ' '); move(cur_y, cur_x - 1); }
        } else if (key >= 32 && key < 127 && len < n) {
            str[len++] = (char)key;
            if (echo_on) put((chtype)key);
        }
    }
    str[len] = '\0';
    delay_ms = saved_delay;
    return OK;
}

int flushinp(void) { js_flush_keys(); return OK; }
int napms(int ms) { refresh(); emscripten_sleep(ms); return OK; }

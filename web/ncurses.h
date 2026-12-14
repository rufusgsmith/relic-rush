/* Tiny ncurses stand-in for the browser build: only what ui.c uses.
   Cells are drawn into a buffer and handed to JavaScript on refresh(). */
#ifndef WEB_NCURSES_H
#define WEB_NCURSES_H

#include <stdbool.h>

typedef unsigned int chtype;
typedef struct { int unused; } WINDOW;
extern WINDOW *stdscr;
extern int LINES, COLS;

#define TRUE 1
#define FALSE 0
#define OK 0
#define ERR (-1)

/* chtype layout: bits 0-7 char, 8-11 colour pair, 12+ attributes */
#define COLOR_PAIR(n) ((chtype)(n) << 8)
#define A_BOLD    (1u << 12)
#define A_REVERSE (1u << 13)
#define A_BLINK   (1u << 14)

#define COLOR_BLACK 0
#define COLOR_RED 1
#define COLOR_GREEN 2
#define COLOR_YELLOW 3
#define COLOR_BLUE 4
#define COLOR_MAGENTA 5
#define COLOR_CYAN 6
#define COLOR_WHITE 7

/* same key codes as real ncurses */
#define KEY_DOWN 0402
#define KEY_UP 0403
#define KEY_LEFT 0404
#define KEY_RIGHT 0405
#define KEY_BACKSPACE 0407
#define KEY_RESIZE 0632

WINDOW *initscr(void);
int endwin(void);
int cbreak(void);
int echo(void);
int noecho(void);
int keypad(WINDOW *win, bool on);
int curs_set(int visibility);
bool has_colors(void);
int start_color(void);
int use_default_colors(void);
int init_pair(short pair, short fg, short bg);
int attron(chtype attrs);
int attroff(chtype attrs);
int clear(void);
int erase(void);
int refresh(void);
int move(int y, int x);
int mvaddch(int y, int x, chtype ch);
int mvhline(int y, int x, chtype ch, int n);
int printw(const char *fmt, ...);
int mvprintw(int y, int x, const char *fmt, ...);
int box(WINDOW *win, chtype verch, chtype horch);
void timeout(int delay);
int getch(void);
int getnstr(char *str, int n);
int flushinp(void);
int napms(int ms);

#endif

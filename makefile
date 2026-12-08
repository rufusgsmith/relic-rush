CFLAGS = -std=c11 -Wall -Wextra -Wpedantic

relic_rush: main.c ui.c game.c game.h ui.h
        gcc $(CFLAGS) main.c ui.c game.c -lncurses -o relic_rush

test: tests/test_game.c game.c game.h
        gcc $(CFLAGS) tests/test_game.c game.c -o test_game
        ./test_game

clean:
        rm -f relic_rush test_game
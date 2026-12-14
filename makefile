CFLAGS = -std=c11 -Wall -Wextra -Wpedantic

relic_rush: main.c ui.c game.c game.h ui.h
	gcc $(CFLAGS) main.c ui.c game.c -lncurses -o relic_rush

test: tests/test_game.c game.c game.h
	gcc $(CFLAGS) tests/test_game.c game.c -o test_game
	./test_game

.PHONY: web serve
# browser build: web/index.html + relic_rush.js + relic_rush.wasm (needs emcc)
web: main.c ui.c game.c game.h ui.h web/curses_web.c web/ncurses.h
	emcc -O2 -std=c11 -Iweb main.c ui.c game.c web/curses_web.c \
		-sASYNCIFY -sEXPORTED_RUNTIME_METHODS=FS -o web/relic_rush.js

serve: web
	python3 -m http.server 8000 -d web

clean:
	rm -f relic_rush test_game web/relic_rush.js web/relic_rush.wasm
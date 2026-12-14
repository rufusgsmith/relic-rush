# Relic Rush: The Ancient Vault

## Build and run (Ubuntu in VirtualBox)

1. Install the compiler, make and ncurses (only needed once):

```
sudo apt update
sudo apt install build-essential libncurses-dev
```

2. In this folder, build and run the game:

```
make
./relic_rush
```

The terminal has to be at least 80 columns x 25 rows.

3. Optional: run the unit tests (no ncurses needed):

```
make test
```

`make clean` removes the built files.

## Play in a browser

The same C code compiles to WebAssembly. A small ncurses stand-in (`web/ncurses.h`, `web/curses_web.c`) draws the screen into a terminal-style page. You need [Emscripten](https://emscripten.org) (`brew install emscripten` on macOS).

```
make web     # builds web/relic_rush.js and web/relic_rush.wasm
make serve   # http://localhost:8000
```

To host it, upload the `web/` folder (`index.html`, `relic_rush.js`, `relic_rush.wasm`) to any static host, such as GitHub Pages or Netlify. The leaderboard is saved in each player's browser.

## Files

```
main.c             entry point
game.c, game.h     game rules, map, relics, levels, pathfinding, AI (no ncurses)
ui.c, ui.h         ncurses menu, drawing, input, game loop, leaderboard
tests/test_game.c  unit tests for game.c
web/               browser version: index.html + ncurses stand-in for Emscripten
makefile           build rules (make, make test, make clean)
leaderboard.txt    top 10 scores, read and written by the game
```

## Controls

Robots keep moving on their own, keys only change direction.

Main menu:

```
1    Solo challenge
2    Two players on one keyboard
3    Human (RED) vs AI robot (BLUE)
A    AI search: BFS / Dijkstra
F    Fog: OFF / EXPLORE / FOG OF WAR
T    Round length: 90 / 120 / 180 seconds
Q    Exit
```

In a round:

```
W A S D             steer RED
I J K L or arrows   steer BLUE (two player mode)
P   pause           H   help
F   change fog      R   restart round
Q   back to menu
```

End screen: R replay, M main menu, Q quit.

## How to play

Drive over a relic to pick it up (one at a time), then drive over your own base (R or B) to deliver it.

```
*   relic        +10 when delivered
$   gold relic   +20 when delivered
#   wall / edge  -2 once, robot stops until you turn
    other robot  -1 once, robot stops until you turn
^   trap         -4, robot keeps moving
```

Every 5 deliveries (both players combined) the level goes up, to a max of 5. Each level adds more walls and traps and makes the tick faster (400 ms down to 190 ms).

## Implemented features

Core:
- Player names, title screen and all three game modes.
- One cell per tick in the robot's heading (with arrows showing direction).
- Six relics (10 or 20 points) with auto pick-up, deliver to own base.
- Level up every 5 deliveries: more walls and traps.
- Penalties for collisions: wall -2, player -1, trap -4.
- Pathfinding: BFS, Dijkstra.
- AI robot (BLUE) chases the cheapest relic and avoids RED.
- Vertical moves every other tick so speed looks even.
- HUD, game-over screen with winner and leaderboard.txt.

Extras:
- Fog: OFF / EXPLORE (fog clears as you move and stays cleared) / FOG OF WAR (you only see the area around the robots, fog comes back behind you).
- 3-2-1-GO countdown before each round.
- Level up flash banner.
- Panic mode: in the last 10 s the timer flashes red and the game speeds up.
- Round length 90 / 120 / 180 s.
- Unit tests: `make test`.

# RELIC RUSH: THE ANCIENT VAULT

BUILD AND RUN (Ubuntu in VirtualBox)
------------------------------------
1. Install the compiler, make and the ncurses library (once):

     sudo apt update
     sudo apt install build-essential libncurses-dev

2. In this folder, build and run the game:

     make
     ./relic_rush

   The terminal must be at least 80 columns x 25 rows.

3. Optional: run the unit tests (no ncurses needed):

     make test

   "make clean" removes the built files.

Files:
  main.c            entry point
  game.c, game.h    game rules, map, relics, levels, pathfinding, AI (no ncurses)
  ui.c, ui.h        ncurses menu, drawing, input, game loop, leaderboard
  tests/test_game.c unit tests for game.c
  makefile          build rules (make, make test, make clean)
  leaderboard.txt   top 10 scores, read and written by the game


## Controls

> **Note:** Robots move automatically—keys only change their direction.

### Main Menu

| Key | Action |
| :---: | :--- |
| <kbd>1</kbd> | Solo challenge |
| <kbd>2</kbd> | Two players on one keyboard |
| <kbd>3</kbd> | Human (`RED`) vs. AI robot (`BLUE`) |
| <kbd>A</kbd> | Toggle AI search (`BFS` / `Dijkstra`) |
| <kbd>F</kbd> | Toggle fog (`OFF` / `EXPLORE` / `FOG OF WAR`) |
| <kbd>T</kbd> | Set round length (`90` / `120` / `180` seconds) |
| <kbd>Q</kbd> | Exit game |

### In-Round

| Key | Action |
| :---: | :--- |
| <kbd>W</kbd> <kbd>A</kbd> <kbd>S</kbd> <kbd>D</kbd> | Steer `RED` robot |
| <kbd>I</kbd> <kbd>J</kbd> <kbd>K</kbd> <kbd>L</kbd> or <kbd>↑</kbd> <kbd>↓</kbd> <kbd>←</kbd> <kbd>→</kbd> | Steer `BLUE` robot (two-player mode) |
| <kbd>P</kbd> | Pause game |
| <kbd>H</kbd> | Open help |
| <kbd>F</kbd> | Change fog mode |
| <kbd>R</kbd> | Restart round |
| <kbd>Q</kbd> | Back to main menu |

### End Screen

| Key | Action |
| :---: | :--- |
| <kbd>R</kbd> | Replay |
| <kbd>M</kbd> | Main menu |
| <kbd>Q</kbd> | Quit |

---

## How to Play

Drive over a relic to pick it up (**one at a time**), then drive over **your own base** (`R` or `B`) to deliver it.

### Board Legend & Scoring

| Symbol | Element | Points | Effect |
| :---: | :--- | :---: | :--- |
| `*` | **Relic** | `+10` | Awarded when delivered to your base |
| `$` | **Gold Relic** | `+20` | Awarded when delivered to your base |
| `#` | **Wall / Edge** | `-2` | Applied once; robot stops until you turn |
| — | **Other Robot** | `-1` | Applied once; robot stops until you turn |
| `^` | **Trap** | `-4` | Robot keeps moving |

### Level Progression

* **Level Up.** Every **5 deliveries** (both players combined) increases the level, up to a maximum of **Level 5**.
* **Difficulty Scaling.** Each new level adds more walls and traps while increasing game speed (tick rate speeds up from `400 ms` to `190 ms`).



IMPLEMENTED FEATURES
--------------------
Core:
- Player names, title screen and all three game modes.
- One cell per tick in the robot's heading (with arrows showing direction).
- Six relics (10 or 20 points) with auto pick-up, deliver to own base.
- Level up every 5 deliveries: more walls and traps
- Penalties for collisions: wall -2, player -1, trap -4.
- Pathfinding: BFS, Dijkstra.
- AI robot (BLUE) chases the cheapest relic and avoids RED.
- Vertical moves every other tick so speed looks even.
- HUD, game-over screen with winner and leaderboard.txt.

Extras:
- Fog: OFF / EXPLORE (fog clears as you move) / FOG OF WAR (fog stays as you move).
- 3-2-1-GO countdown before each round.
- Level up flash banner.
- Panic mode: in the last 10 s the timer flashes red and the game speeds up.
- Round length 90 / 120 / 180 s.
- Unit tests: "make test".
RELIC RUSH: THE ANCIENT VAULT
=============================

Name:        Rufus Smith
Student ID:  26096472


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


CONTROLS
--------
Main menu:
  1         Solo challenge
  2         Two players on one keyboard
  3         Human (RED) vs AI robot (BLUE)
  A         AI search: BFS / Dijkstra / A*
  F         Fog: OFF / EXPLORE / FOG OF WAR
  T         Round length: 90 / 120 / 180 seconds
  Q         Exit

In a round:
  W A S D               steer RED
  I J K L or arrows     steer BLUE (two-player mode)
  P   pause             H   help
  F   change fog        R   restart round
  Q   back to menu

End screen:
  R replay    M main menu    Q quit

Robots keep moving on their own; keys only change direction.


HOW TO PLAY
-----------
Drive over a relic to pick it up (one at a time), then drive over YOUR
OWN base (R or B) to deliver it.
  *  relic        +10 when delivered
  $  gold relic   +20 when delivered
  #  wall / edge  -2 once, robot stops until you turn
     other robot  -1 once, robot stops until you turn
  ^  trap         -4, robot keeps moving
Every 5 deliveries (both players combined) the level goes up, to a
maximum of 5: more walls and traps, and a faster tick (400 ms -> 190 ms).


IMPLEMENTED FEATURES
--------------------
Core:
- Player names (validated), custom title screen, all three game modes.
- Heading-based movement, one cell per shared world tick, direction
  arrows (< > ^ v) on the robots, no trail.
- Six relics (10 or 20 points) that never spawn on walls, traps, robots,
  bases or other relics; automatic pick-up and own-base delivery; a new
  relic after each delivery.
- Levels every 5 deliveries: walls and traps are added to the existing
  map, never on robots, bases or relics, and a flood-fill check keeps
  every open cell reachable.
- Collision rules: wall/edge -2 and robot -1 (once, then stopped until
  the robot turns), trap -4 (keeps moving). Scores can go negative.
- Pathfinding: BFS (fewest steps), Dijkstra and A* (cheapest route;
  a trap costs 10, a normal cell 1), selectable from the menu.
- AI robot (BLUE): goes for the cheapest relic, returns home when
  carrying, re-plans every tick, moves at most one cell per tick and
  waits rather than bumping into RED.
- HUD: names, scores, deliveries, carried relic, level, tick speed, time
  left, fog mode and (vs AI) the search in use.
- Game-over screen with final scores and the winner or a draw.
- leaderboard.txt: read and written, top 10 kept, sorted by score.

Extras:
- Fog with three settings: OFF, EXPLORE (seen cells stay visible) and
  FOG OF WAR (only cells near a robot right now are visible).
- Up/down moves happen every other tick, so vertical and horizontal speed
  look equal (terminal cells are about twice as tall as they are wide).
- "3... 2... 1... GO!" countdown before each round (does not use round time).
- Level-up banner "THE VAULT SHIFTS... LEVEL n" flashes for 1.5 s.
- Panic mode: in the last 10 seconds the timer turns red and flashes and
  the tick is 25% faster.
- Selectable round length (90 / 120 / 180 s).
- Unit tests (tests/test_game.c, "make test"): movement, collisions,
  traps, pick-up, delivery, levels, fog, BFS / Dijkstra / A* and the AI.

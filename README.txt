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
  A         AI search: BFS / Dijkstra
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

Robots keep moving on their own, keys only change direction.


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
- Fog: OFF / EXPLORE (fog clears as you move and stays cleared) / FOG OF WAR (you only see the area around the robots, fog comes back behind you).
- 3-2-1-GO countdown before each round.
- Level up flash banner.
- Panic mode: in the last 10 s the timer flashes red and the game speeds up.
- Round length 90 / 120 / 180 s.
- Unit tests: "make test".
- Memory checked with valgrind on Ubuntu: 0 bytes definitely lost (the only
  "possibly lost" blocks come from ncurses initscr, not the game code).

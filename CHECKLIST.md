# Relic Rush checklist

## P1: Names and menu
- [x] Ask for player name (ask_name)
- [x] Customise home screen (draw_menu)
- [x] Enable menu options 2 and 3 (pick_mode)

## P2: Movement
- [x] Change heading on key press (game_set_heading)
- [x] Move one step per world tick (game_tick_player)
- [x] Move one cell (game_move)
- [x] Map W/A/S/D to RED, I/J/K/L to BLUE
- [x] Draw robot arrow (< > ^ v)
- [x] Check game loop handles heading, pause, round end, speed
- [x] Make vertical speed look equal to horizontal (terminal cells are taller than wide)

## P3A: Relics
- [x] Spawn relics (value 10 or 20)
- [x] Auto pick-up and base delivery (resolve_cell)

## P3B: Levels
- [x] Level up every 5 deliveries, add walls and traps (update_level)

## P3C: Obstacles
- [x] Walls, traps, robot collisions (game_move)

## P4: AI
- [x] BFS search
- [x] Weighted search
- [x] AI bot moves BLUE

## P5: Scores
- [x] Scoreboard in side panel
- [x] Game-over screen with scores and winner
- [x] Save leaderboard.txt (save_score)

## P6: Extras
- [ ] Your own features (creativity, 3 marks: e.g. power-ups)
  - [x] Fog of war: add a FOG OF WAR setting to the F fog option (OFF / EXPLORE / FOG OF WAR), it only shows cells near each robot now
  - [x] Level-up flash: brief "THE VAULT SHIFTS" banner in reversed colours
  - [ ] Countdown before the round: big "3... 2... 1... GO!" in the centre of the map
  - [ ] Last 10 seconds panic mode: timer turns red and blinks, tick speeds up slightly
- [x] Code quality
- [x] Testing
- [ ] Check for memory leaks with valgrind on Linux (full game, not just tests)

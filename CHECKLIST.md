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
- [ ] AI bot moves BLUE

## P5: Scores
- [ ] Scoreboard in side panel
- [ ] Game-over screen with scores and winner
- [ ] Save leaderboard.txt (save_score)

## P6: Extras
- [ ] Your own features
- [x] Code quality
- [ ] Testing

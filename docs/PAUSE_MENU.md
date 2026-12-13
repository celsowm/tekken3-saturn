# The fight's pause menu

Every fight mode but practice and Tekken Ball now has the original's pause menu. Practice keeps its own
menu (`PRACTICE_MODE.md`). The rules are the original's (`third_party/Tekken3Remake/docs/research/code/modes.md`,
"Pause"; FUN_8002B9EC, FUN_80078498, FUN_8007854C, FUN_800B4EF8).

## What it does

- **Start** from an active player, during a round in progress (RoundFlow state 1, so not on the READY
  countdown, the VS screen or a round end), opens the menu for that player. The pad that pressed Start
  drives it.
- **Up and down** move the cursor and wrap. **A face button or Start** picks the item. **Only CANCEL
  resumes**: Start does not unpause on its own.
- **CANCEL** resumes the fight. **COMMAND** opens the move list (the practice list, the same screen);
  a face button or Start returns to the menu. **RESET** leaves the fight (`restart_program(PHASE_MENU)`).
- The menu takes no press for 2 frames after it opens and after the list closes.
- While the menu is open the fight stands still: `ticks = 0` in the frame loop, as practice does.

## Where it lives

- `src/game/pause_menu.{h,c}`: the state and the step (portable, host-tested by `tests/test_pause_menu.c`).
- `src/saturn/practice_hud.c` `t3_pause_menu_draw`: the box, the `1P PAUSE` / `2P PAUSE` title and the
  three items, in the original font.
- `src/saturn/main.c`: the input block (before the Team Battle and Ogre branches, so the arcade ladder
  cannot clear Start first), the tick gate, and the drawing in `draw_hud`. The fight loads the practice
  font (`PFONT.BIN`) and icons (`PKEYS.BIN`) too, so the menu and the move list are drawn in the original
  font. Without those files the menu falls back to the debug font.
- `scripts/pause_menu_check.py`: drives the menu on Ymir (Start, COMMAND, the list, RESET).

## Not in this version

- **Music does not dim** while the menu is open (the original drops the volume to 0x1E). The three music
  paths (arcade SCSP, ADX, CDDA) each need their own volume call.
- **HOW TO** (Tekken Ball's page) is not here, because the Ball program does not carry the menu.
- **RESET in the arcade ladder** goes to the menu like any fight; what happens to the run's score and record is not checked.
- **The move list needs `T3_LOCAL_PRACTICE_COMMANDS`** (`assets/imported/practice-menu/practice-commands.c`,
  from `scripts/extract_command_lists.py`). Without it the COMMAND page opens empty, as practice does.

## Checks

- Host: `fight_pause_menu` in `ctest` (135/135 with the rest).
- Build: the shipping disc and the Ball program both link. The Ball program is short of Work RAM High, so
  the menu, its font and its icons are compiled out of it (`T3_BALL_PROGRAM`).
- Full game: `scripts/play_mednafen.py` `missing_features` on `tekken3.cue` is empty.
- Ymir, `scripts/pause_menu_check.py --pause 5200` (arcade fight, port 1 Start): the menu opens with CANCEL
  on the cursor, DOWN moves to COMMAND, A opens the list with its moves and arrows, A closes it, DOWN
  moves to RESET, A leaves to the title. Screenshots in `build/pause-check/run/`. The run ends on the
  title, so the probe's diagnostics decode fails and exits 1 by design.

Not yet checked on the SAROO. Nothing here is a hardware timing result.

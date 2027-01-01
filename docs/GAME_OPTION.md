# GAME OPTION

The options page's GAME OPTION list (Tekken3Remake `docs/research/code/modes.md`, "Options": the item table, the copy
into the fight at `FUN_800DAF2C`, and the round timer's `(option + 2) · 600`). It is reached from the main menu's
OPTION MODE page, the first row.

## What it does

- **Nine items**, wrapping through their values: DIFFICULTY LEVEL (EASY, MEDIUM, HARD), FIGHT COUNT (1 to 5 rounds
  to win), ROUND TIME (20 to 60 seconds, then INFINITY), CHARACTER CHANGE AT CONTINUE, GUARD DAMAGE, SELECT CURSOR
  HOLD, QUICK SELECT, BGM SELECT (ARRANGE, ARCADE, SILENT) and SPEAKER OUT (MONO, STEREO). The defaults are the
  original's: MEDIUM, 2, 40 seconds, NO, NO, NO, NO, ARRANGE, STEREO.
- **Up and down** move the cursor and wrap. **Left, right, A or X** change the value. **B or Start** goes back to
  OPTION MODE; the values are saved in the internal backup when they changed.
- **Saved** as the record `T3OPTION` (`src/saturn/options_save.c`): a version byte and two packed bytes
  (`src/game/game_options.c`). A damaged or foreign record gives the defaults.
- **Sent to each fight** in the boot argument (`ARG_OPTIONS`, two bytes; `BOOT_ARG_BYTES` is 18 now). The fight reads
  them at boot and sends them back on each restart, so the select screen and the next fight agree.

## What each item does in the port

| Item | Effect |
|---|---|
| DIFFICULTY LEVEL | The CPU's AI group (`t3_move_probe_set_cpu`) in arcade, survival, time attack and Team Battle. Tekken Ball and practice keep their own. |
| FIGHT COUNT | Rounds to win (`to_win`), and the most rounds `2·to_win − 1`. Survival and Team Battle use one round per bout regardless of this setting. |
| ROUND TIME | The round's timer, `(option + 2) · 600` frames (the HUD shows it). |
| ROUND TIME INFINITY | The timer stops (`timer_stopped`) and the HUD shows the infinity mark, as Tekken Ball's. |
| GUARD DAMAGE | Chip damage on a guarded hit (`chip_enabled`, as `0x800AFF20`). |
| SELECT CURSOR HOLD | Each cursor starts on its last pick; off, it starts on the first character. |
| CHARACTER CHANGE AT CONTINUE | Off: a CONTINUE restarts the same fight with the same fighters. On: the select screen runs again. |
| BGM SELECT SILENT | The fight's music is off. |

## Not in this version

- **QUICK SELECT** is saved but has no effect. The original's quick select is a separate resident screen (state 10,
  `FUN_80055878`, a 3 × 7 grid), and the port has only the full select screen.
- **BGM SELECT ARCADE** is saved but plays the same track as ARRANGE: the port's fight music is one track.
- **SPEAKER OUT MONO** is saved but plays stereo: the port's sound has no mono switch (the voices pan per voice).
- **The GAME OPTION picture** of the modes each item applies to (`FUN_800DC914`) is not drawn.
- **The page's look** is simplified: a black page, not the original's option backdrop; the values are centred
  rather than right-aligned; the cursor is a bar that alternates two colours, not the original's pulsing bar. The
  letters are the original font (`TEXT.BIN`'s per-letter cells, `scripts/pack_menu_art.py` `OPTION_CHARS`), in
  white, not gold for the cursor row.
- **The other pages** of the options screen (RECORDS, MEMORY CARD, KEY CONFIGURATION, DISPLAY ADJUST) are not here.
- **Tekken Ball** keeps its own rules. Its build does not carry the option code: the Ball program is short of Work RAM
  High (as with the pause menu).

## Checks

- Host: `game_option_settings` in `ctest` (defaults, value counts, the round timer table, every combination packed and
  unpacked, the damaged records refused).
- Build: the menu, the fight, the Ball program, the intro, the Force program and the shipping disc (`tekken3.cue`)
  all link. `play_mednafen`'s feature check on the disc is empty.
- Ymir, `scripts/game_option_check.py`: GAME OPTION opens from OPTION MODE; DOWN twice reaches ROUND TIME; RIGHT makes
  it 50 SEC; B leaves; a fight starts and the HUD timer reads 45 five seconds in, so it counts from 50, not 40.
- Ymir, the same backup image in a second run (`--backup-ram`, `--reopen`): the page opens with ROUND TIME 50 SEC, so
  the save carries over a boot. Screenshots in `build/game-option-check/run/` and `build/game-option-reopen/run/`.

Not yet checked: CHARACTER CHANGE AT CONTINUE (a continue in the arcade ladder), SELECT CURSOR HOLD (across two
fights), GUARD DAMAGE (chip on a guarded hit), and any of this on the SAROO. Nothing here is a hardware result.

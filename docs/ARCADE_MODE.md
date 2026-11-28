# Arcade mode

ARCADE MODE is the original's one-player run: ten fights against a drawn
ladder of CPU opponents, CONTINUE? after a loss, True Ogre after the tenth
fight's first round, then a closing screen. VS MODE is the two-player match.
The rules come from the pinned Tekken3Remake research
(`docs/research/code/modes.md`, ArcadeBuildLadder `0x800B2494`, and
`FUN_800502D8` for the continue screen). They are adapted in C with attribution.

| Part | Where | Rule |
|---|---|---|
| Ladder | `src/game/arcade_ladder.c` | Fights 1–4 draw from the ten original characters (ids 0–9). Fights 5–8 draw from everyone else left, without Heihachi, Ogre or True Ogre. Fight 9 is Heihachi (Jin for a Heihachi player). Fight 10 is Ogre. Each draw is `x = x·5 + 1`, `pool[x mod count]`, and the pool's last entry fills the gap. |
| CPU level | `t3_arcade_level` | The fight index, 0–9. |
| Pick | `menu_main.c` `select_flow` | Player 1 picks only their fighter, even with a second pad plugged in. The VS screen shows `STAGE n` and the drawn opponent, and the fight uses the opponent's home stage and music. |
| Next fight | `menu_main.c` `main` | After a win the menu skips the select and goes straight to the next VS screen, as FightMain's sub-state 2. |
| Continue | `main.c` `ladder_step`, `menu_main.c` `ladder_start` | `CONTINUE? n` runs for 808 fields and shows `(left + 90) / 90`. A face button takes 90 fields off. START returns to the select screen (`LADDER_RETRY`); the new pick keeps the fight index and the seed, and goes to that fight's VS screen. |
| Game over | `ladder_step` | `GAME OVER` for 121 fields, then the title. |
| Ogre scene | `main.c` `PHASE_OGRE`, `psx_match.c` `t3_psx_match_scene_step`, `psx_camera.c` `t3_psx_camera_reel` | At fight 10, once the player wins a round against Ogre, the fight program restarts itself with the player's fighter replaced by the stage-9 boss (Heihachi, or Jin for a Heihachi player). Both stand at the origin facing +x. From script frame 10 the boss plays Ogre's slot 0x8B4 and Ogre plays 0x8B3, pose frames 1-256, with transition blending off. The camera is reel 2: camera id 0x4B from Ogre's list, a stream of his bank, halved, H 450, moved along the view line to the actual H. From frame 192 everything fades to white at 4 a frame, held two frames after 256. START skips it. Music track 5 (XA stream 40, 3.9 s) starts at frame 2: `build_stage_themes.py` appends it after the fighter themes on the CD-DA track, padded to 6 s so the repeating range does not restart it. There is no HUD and there are no fight sounds. |
| True Ogre | `ladder_step`, `psx_match` `start_wins` | After the Ogre scene, the fight reloads against True Ogre and keeps both sides' round wins and the rounds played. |
| Ending | `intro_main.c`, `menu_main.c` `ending_flow` | After fight 10, INTRO.BIN plays the winner's ending movie, `ENDnn.MOV`. START skips it. Then a closing screen with the winner's name plate, and the title. Doctor B. and True Ogre play Yoshimitsu's and Ogre's endings, as in the original's lookup table. |
| New challenger | `ladder_step` | START on the other pad shows `A NEW CHALLENGER ENTERS!!` for 66 fields, then both players pick and fight a VS match. If port 2's player wins, they carry the run on from the same fight on the swapped pads. If port 1's player wins, the run goes on as before. A draw repeats the match. |

## Ending movies

`scripts/pack_ending_movies.py` cuts the twenty ending STRs from the owner's USA disc and packs them like the
opening: 240 pixels wide, Cinepak and IMA ADPCM, sound lined up with the first frame, each stopped at its
descriptor's last frame. In the USA `ending.ovl`, character c uses descriptor 3 + c, and descriptor 3 + c uses
sector row c + 1. The rows are the twenty STRs in disc order, except that rows 18 and 19 belong to characters 18
and 17. The output is game data and stays private:

```sh
python3 scripts/pack_ending_movies.py --libsaturn ../lib-saturn        # build/ending-movies/END00-END18.MOV
cmake -B build -DT3_LOCAL_ENDING_MOVIES=$PWD/build/ending-movies
```

The boot argument that carries the run between the programs is in
`src/saturn/boot_arg.h`: the fight index, a 32-bit seed, the ladder flags, and
the carried score.

## Differences from the original

- The seed is drawn from the frame counter and the free-running timer when the pick is made. The ladder uses the original's `x*5+1` generator and pool rules, but the original's state is the whole game's running generator (every earlier draw and its timing), so the same pick can never give the PlayStation's ladder: this is inherent, not a missing piece.
- Unlock progression is ported (`src/game/unlocks.c`, host test `test_unlocks`; saved as `T3UNLOCK` by `unlock_save.c`): clears, play counts, Gon (beaten as the CPU), Doctor B. (Tekken Force). The select screen, the ladder roster and Team Battle read the mask. Verified on Ymir in one session (`arcade_ladder_check.py --select-after`): after Paul's cleared run the select screen shows the ten originals, the rest covered black, and one extra character open in the second row. Not verified on a cold-booted disc or hardware.
- Costumes: the arcade pick's button chooses the costume as the original's (C or Z the second, Y or START the Start costume once its bit is in the Start-costume mask, else costume 0; `t3_arcade_pick_costume`). Ladder opponents wear costume 1 when the player's costume is not 0, Ogre and True Ogre always 0. The costumes travel in the top two bits of the boot argument's picks (`boot_arg.h`), and the fight opens their packs from `BOSSPAK.BIN` as Team Battle does (a key without a model there falls back to costume 0). The VS screen and the portraits keep the character's one picture. A clear records the costume (Panda and Tiger set the second clear mask). Watched on Ymir with `-DT3_LADDER_SELFTEST=ON -DT3_LADDER_SELFTEST_STAGE=9 -DT3_LADDER_SELFTEST_KEY=34` (Tiger: his model and name through Ogre, the scene and True Ogre, then his disco ending) and `=45` (Panda, then her ending with Kuma's caption).
- The Ogre scene (modes.md, "Ogre scene") is ported and watched on Ymir with the self-test ladder; its music was checked in an audio capture of that run (correlation 0.9995 with track 5). Differences:
  - Before frame 10 the fighters hold their first pose; the original draws nothing for those frames.
  - After the reel's last frame the view stays where it is; the original runs the fight camera director there.
  - There is no letterbox: the original clears only the top 100 lines from frame 5.
  - Loading it takes as long as any fight load, about 13 seconds on Ymir.

  To make room in Work RAM High, the fight program reserves 13 KB of Master stack instead of the SDK's 16 KB. The deepest the stack reached in arcade fights was 10,940 bytes, measured with `-DCMAKE_C_FLAGS=-DT3_STACK_PAINT` and a RAM dump below `__bss_end`.
- The closing screen stands in for the staff roll. The captions the original draws over five endings (Nina, Xiaoyu, Eddy, Bryan's slot, Gun Jack: the USA set) are burnt into the movie frames when `scripts/pack_ending_movies.py` packs them (`scripts/ending_captions.py` reads them from the USA `ending.ovl`; the blended outline is approximated as alpha 0.75). Checked on the encoded video (Nina, frame 20: `Mishima Financial Empire Research Lab` in place and legible), not on the Saturn; the Ymir ladder run plays Paul's ending, which has none. Julia's ending has no caption on the USA disc. The costume endings follow ending.ovl's lookup (`t3_arcade_ending`): Tiger (Eddy, costume 2) plays END21 (descriptor 22, STR 19, 694 frames) and Panda (Kuma, costume 1) END22 (descriptor 23: Kuma's STR played on to frame 450, with Kuma's captions); a disc without them plays the character's own. Six packed endings (Law, King, Kuma, Mokujin, Anna and Panda) had a frame packet over the player's old 24 KiB limit and never played; LibSaturn now takes 32 KiB and `satmovie.py` refuses a longer packet.
- After the ending and after a Survival or Time Attack result, `ranking_flow` (MENU.BIN) shows the original's three pages (character time records, greatest survivors, character usage) from `run_records` v3 (top-ten survivors, each character's fastest Time Attack, and the names entered for both) and the unlock save's usage counts. It keeps the original's order and its five-row groups held 150 frames with rank 1-5 last, but slides one group down in 24 frames between groups instead of scrolling 12 pixels a frame (watched on Ymir at 6-field steps: ranks 6-10 slide down and 1-5 settle in). Each page has the original's header picture (the USA `ranking.ovl` archive, record 11, packed by `scripts/pack_ranking_art.py` into `RANKHEAD.BIN`, 60 colours each, read once in the dark into the two portrait slots). Behind it, a stage's panorama turns at the original's 3 angle units a frame (1.5 of its 2,048 columns): the stage comes from the original's cycle 0-4, 8-11, picked by the total of the usage counts rather than the original's saved position. Only the panorama is drawn, as VDP2 cells (`STGnn.BIN`), not the floor or the stage's models that the original's camera circles at radius 5,000. Loading it takes about 3 s, behind black. Watched on Ymir with `-DT3_RANKING_PROBE=0` (the three pages over stage 1's panorama, then the title) and `=12` (the name entry). Verified on Ymir with the self-test ladder: fight 10, True Ogre, ending movie, closing screen, then the time page and the usage page (PAUL 100%).
- A Time Attack record or a Survival run that places in the top ten opens the ranking on that page with the name entry (`src/game/name_entry.c`, ranking.ovl FUN_800C3480). The rules are the original's: the 40 symbols in the disc's order (`A-Z 0-9 < = . space`), `<` steps back and `=` ends, there is a 3,000-frame timer, START takes the character's name, the rejected names (`   `, AAA, SEX, SOB, AUM) become the character's first three letters, and the name GON unlocks Gon. The name is saved, and the screen ends 120 frames later. The differences: the cursor repeat is local (every 4 frames after 20 held) rather than the pad's repeat; the page opens at the record's group without the scroll; the timer shows in seconds beside the title; and the music stays the result's. The entry uses the records the result just made, so it runs even when the backup is missing or full. Verified on Ymir with `-DT3_RANKING_PROBE=12` and `scripts/ranking_entry_check.py`: WINS 12 / NEW RECORD, then GREATEST SURVIVORS with G, GL, then GON typed and shown, then the fade out. Ymir's backup is unformatted, so neither the save nor the Gon unlock persisted across boots there; `tests/test_name_entry.c` covers the rules.
- `A NEW CHALLENGER` uses message colour 8; the original's colour 7 is not among the extracted HUD colours.
- CONTINUE? plays its prompt sound (Ymir, ordinary build, CPU wins fight 1: CONTINUE? 9 reached, 0 failed plays, 0 unmapped sounds, no panic; the counters cannot tell which sound played), START its confirm sound and GAME OVER its sound (`extract_psx_sfx.py --with-arcade`). The per-digit ticks (system sounds 5-12) are left out: the fight program has 28 bytes of High WRAM left.

## Checks

- `tests/test_arcade_ladder.c` (ctest `arcade_ladder_rules`) checks the ladder's rules for every player over 200 seeds, the first draw, the levels and the countdown digits.
- `-DT3_LADDER_SELFTEST=ON` wins each fight by itself after 240 fields, and at fight 10 it first hands over to True Ogre. `scripts/arcade_ladder_check.py` drives that build on Ymir from the title to the closing screen, keeping a screenshot every 400 fields. On an ordinary build the same script leaves the pad idle after the pick, so the CPU wins and the run shows CONTINUE? and GAME OVER. `--challenger 4700 --challenger-attacks` brings in port 2 during fight 1. Port 2 walks in with low kicks, wins the VS match, and carries the run on from STAGE 1 with its own fighter on the swapped pads. Without `--challenger-attacks` the match is a draw, and the challenge starts again.

`scripts/arcade_ladder_check.py --continue-start FIELD` presses START on CONTINUE? and picks again; on Ymir (2026-11-28) it went CONTINUE? -> select -> STAGE 1 with the same opponent -> fight, `first_error` 0.

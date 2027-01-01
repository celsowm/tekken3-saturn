# The whole roster

All 21 original fighters are selectable and playable on the Saturn, against the
CPU or a second pad, in any pairing including mirrors. This replaces the earlier
compile-time Paul and Law build; `SECOND_CHARACTER.md` is history.

Ids follow the original: 0 Paul, 1 Law, 2 Lei, 3 King, 4 Yoshimitsu, 5 Nina,
6 Hwoarang, 7 Xiaoyu, 8 Eddy, 9 Jin, 10 Julia, 11 Kuma, 12 Bryan, 13 Heihachi,
14 Ogre, 15 Mokujin, 16 Gun Jack, 17 Gon, 18 Anna, 19 Doctor B, 20 True Ogre.
Gon, Anna, Doctor B and True Ogre borrow banks (19, 17, 18 and 14), and Mokujin
uses bank 9.

## How it works

- **One pack per fighter.** `scripts/build_fighter_packs.py` writes `Fnn.BIN`
  (hot tables, SKA1 mesh archive, logic bank, camera streams, flipbook, voices,
  PCM, name sheets) and `t3_roster.h`, whose largest counts size the fixed
  buffers. `src/saturn/fighter_pack.c` reads the two chosen packs. Every pack is
  402,360 to 582,664 bytes; the whole set is 21 files on a 14 MB data track.
- **Restart per pairing.** The title and select are their own program,
  `MENU.BIN` (`src/saturn/menu_main.c`), run before anything is loaded: `0.BIN`
  hands a cold boot to it, and it hands the picks back through `sat_exec`
  (`PHASE_FIGHT`), so each fight starts on a clean machine whatever the last left
  in VRAM, CRAM and Sound RAM. START on a finished match restarts into the select
  (`PHASE_SELECT`).
- **Title and select at 704x448.** `MENU.BIN` runs the double-density interlace
  mode; the fight stays 320x224. Each screen is one 352x448 VDP2 bitmap
  (`TITLEBG.BIN`, `SELBG.BIN`) shown at 2x width, baked by
  `scripts/pack_menu_art.py` from the original title and select overlays (logo,
  frame, face grid). Only what moves is VDP1: text, cursors, glow and the two
  126x208 portraits (92 colours each, cached together from `PORTS.BIN` before
  the select music starts). Hi-res VDP1 draws codes of one 256-colour CRAM bank, so
  codes are split: cursors 1-7, portrait slots 8-99 and 100-191 (92 colours each), glow
  192-203, bars 204-206, text palettes at 16.. (title) or 208/224/240 (select). The title follows `modes.md`: NAMCO PRESENTS, white flash, fade in
  from white and 300 frames with the blinking prompt. START opens the mode list. The
  frame counter is the original's 60 Hz clock; a hi-res picture takes two
  fields, so each frame advances it by 2.
- **Select rules.** Cursor rules live in `src/game/select_grid.c`. In VS each
  pad picks its own fighter. When P1 picks two fighters, B on the second slot
  returns to the first pick. Solo Arcade, Force and Ball each ask for one
  fighter. Ball then asks for the ball type.
- **Select details.** The steel background is the original's 8 x 8 tile map
  (select.ovl `0x80118BDC`, ten 48 x 64 tiles) scrolling on its own VDP2 layer
  (`TILEBG.BIN`, NBG1); the names are the original name pictures (`NAMES.BIN`); the panel behind a portrait takes that portrait's
  dominant colour; the side with nobody yet shows the original silhouette; the
  timer is the big gold two-digit counter; sparks rise from the portraits every
  4th tick. The select music is the original XA stream 0x11, decoded by
  `scripts/extract_select_music.py` and placed first on the CD-DA track (60 s,
  4500 sectors); the fight starts the stage theme after it. All 22 portraits are
  read before the music starts, because a data read stops CD-DA.
- **Original fonts.** Every title and mode-list string (NAMCO PRESENTS, the prompt,
  the copyright lines, the mode names, INSERT COIN, the 1P/2P/CPU tags and the
  timer digits) is drawn with the system fonts' own glyphs and colour rows,
  baked into `TEXT.BIN` by `scripts/pack_menu_art.py` (fonts 0-2 of the USA
  executable, the PS1 capture picking the colour rows). The SDK font is left on
  the option and result pages only.
- **Checking against the PS1.** `scripts/capture_ps1_menus.py` plays the USA disc
  in PCSX-Redux and saves the original mode list and select screens
  (`build/ps1-menus/`); the mode list ring, highlight bar, colours, silhouette,
  panel glow, plates and timer follow them. `scripts/menu_flow.py` captures ours.
- **Attract demonstration.** If nobody presses anything for the title's 300 ticks,
  `MENU.BIN` fades out and starts a CPU-vs-CPU fight (`PHASE_DEMO`, a short
  rotation of pairs); any button or the end of the match returns through the
  title sequence. The full disc includes the opening movie.
- **Menu sounds.** The original cursor, pick, list and START sounds
  (`scripts/extract_menu_sfx.py`: codes 0x55F5, 0x50F4, 0x546C, 0x4D87 and 0x4CC0
  from the combat bank VAB 0) play through the SDK audio (`MENUSFX.BIN`).
- **Practice.** Choose both fighters, then press START in the arena to open
  the practice menu. It includes 1P Freestyle, VS CPU, Combo Training,
  Player Select and Reset. The mode has a standing or configurable dummy,
  attack data, command lists and combo replay. See the
  [Practice controls and verification](PRACTICE_MODE.md).
- **Survival.** Pick one fighter. Each bout lasts one round, regardless of
  FIGHT COUNT. A win advances directly to the next VS screen with the same
  player and a new CPU opponent. The draw in `src/game/run_rules.c` follows
  `modes.md` and FUN_800B2B98. It starts with the original ten, expands after
  seven wins and adds Ogre and True Ogre after 17. It excludes the last four
  opponents and favours the least encountered fighters. From 20 wins the
  draw includes fighters up to four encounters above the minimum. The menu
  passes the history and random seed through `sat_exec`. The opponent's
  costume follows the frame counter's parity; the win counter and encounter
  counts saturate at 255. Each fight starts with full health. The first loss
  ends the run. Press START on the result
  screen to reach the ranking. A top-ten finish opens name entry, where
  entering GON unlocks Gon. One win qualifies on a fresh save.
- **Time Attack.** Ten wins end the run. A loss repeats the stage. The wins
  and seconds travel in bytes 5–7 of the boot argument and bits 2–3 of byte 4
  identify the run. Both modes use the records in `src/game/run_records.c`.
- **Loading.** The menu caches the ISO directory and reads all 22 portraits
  together. Between Survival fights it skips the select assets and composes
  the VS screen directly. Fights use the face buffer for larger stage reads
  before rendering. The ranking uses the menu's bitmap buffer for the same
  purpose. On Ymir the first visible Survival grid moved from between fields
  1800 and 2200 to between 1350 and 1450 with the same selection at field 1100.
  The control used the mixed-mode disc and the comparison used the data track.
  These timings are specific to Ymir.
- **Phase 0 spike.** `tests/spike_hires_menu.c` (`-DT3_HIRES_SPIKE=ON`, built after
  the menus, though the plan wanted it first) checks the approach on its own: a
  352-wide VDP2 bitmap shown 2x wide, a VDP1 8-bit sprite and text over it, and a
  colour-offset fade from white, all at 704x448 on Ymir. All four work. It cannot
  show interlace flicker: screenshots composite both fields, so flicker is not
  measured anywhere in this work.
- **Other modes and options.** Tekken Ball has a solo CPU match, ball type
  selection and in-match help. Local two-player Ball and its unlock path are open.
  Tekken Force starts its separate executable (`FORCE.BIN`).
  [Force and Ball verification](TEKKEN_FORCE_BALL_FINISH_PLAN.md)
  Option Mode offers Debug and Music. Team Battle supports team selection,
  fighter swaps, the VS screen, results and the available alternate-costume
  packs. [Team Battle verification](TEAM_BATTLE_RESULTS.md)
  Full costume selection is pending. THEATER MODE is the mode list's entry before OPTION, offered once all ten original characters are cleared (as the original, modes.md#theater): a list of the opening and each ending (locked ones show `???`; Kuma becomes Panda after the second clear, Yoshimitsu and Ogre open for Doctor B. and True Ogre), played by the intro program (`PHASE_THEATER`) and handed back to the page on the same entry. The original's thumbnail grid, the Tekken 1/2 discs and the sound player are not ported.

## Menu and controller verification

The headless Ymir replays entered Time Attack with both ports connected. P1
selected both fighters and the CPU took side two. In Survival, Paul beat
Xiaoyu in one round, advanced automatically to Nina, then lost and reached
the result with one win and a new record. A separate VS replay let each pad pick its fighter and reached a
match with both sides under pad control. With port 2 disconnected, selecting
the dim VS row leaves the mode menu in place. Team Battle was enabled later;
its one- and two-controller checks are in [Team Battle verification](TEAM_BATTLE_RESULTS.md).
The idle replay returned from the mode list to the title sequence and reopened
the menu on START. Survival and Time Attack omit the second-pad prompt.

After leaving Option Mode open past the main menu timeout, B returned to the
Option row. Reopening it preserved both in-session settings. In Tekken Ball,
the replay spent 2,250 fields in the ball picker, pressed B, returned to the
fighter grid with 17 seconds displayed, picked King and started a match
against CPU Gon with both pads still connected. Screenshots, controller
scripts and CPU-mask reads are under `build/force-ball-finish/modes/`.

The full mixed-mode disc passed the launcher feature check, and all 64,898
data sectors matched the ISO. The `music.bin` SHA-256 is
`250e2434c5a5a46105c52fa36c64a06c27d10d70e1be55a2c751f1bad9b9902e`.
The host suite recorded 120 passes, eight fixture-dependent skips and zero
failures.
- **Fire and gas.** `src/game/psx_effect_fire.c` ports effect types 6-11, 19 and
  20; burn and projectile hit points live in `psx_match_effects.c` and
  `psx_match.c`. Kuma and True Ogre use the adjusted distance, and True Ogre has
  its sway.

## SDK changes

On LibSaturn `main` from `d9787ca`, which the game now needs:

- `sat_character_asset_compact` moves a decoded character out of its archive
  without the texture pixels, once they are uploaded. About 70% of a textured
  archive is dropped, which is what lets two stores fit in High WRAM.
- `init_ntsc_320x224` now writes SPCTL. `sat_exec` clears VDP2, and the SDK relied
  on the BIOS's value at 320 pixels, so every RGB sprite vanished in a restarted
  program that did not configure sprites itself. On the Saturn this showed as a
  select screen with text and no portraits.

## Memory

| Limit | Use | Margin |
| --- | --- | --- |
| High WRAM, below the 16 KiB Master stack reserve at `0x060FC000` | `__bss_end` `0x060FB498` | 2,920 bytes |
| Low WRAM, below the 512 bytes `sat_exec` reserves at `0x002FFE00` | `__wram_l_end` `0x002FFD00` | 256 bytes |

Both are nearly full, and the linker refuses any overflow. To stay inside, the
files in the `T3_FIGHTER_PACKS` block of `CMakeLists.txt` build with `-Os`.
Compiling `main.c` this way cost 3,346 images against 3,358 over 6,000 frames of
Paul vs Law on Ymir (-0.4%). The merged SDK's extra code later ran over the
reserve, so `psx_ground.c`, `psx_ik.c` and `stage_backdrop.c` joined them: 3,337
images over the same run.

`scripts/map_sizes.py MAP` lists what fills a RAM range.

## Verification

Commands: `docs/FIGHT_ORACLE.md` for the oracles; `scripts/roster_smoke.py` for
the Ymir pairs; `--boot-fighters P1 P2` builds a pairing that skips the menus.

- **Original-code oracles, without effects:** Paul 7 of 7 cases to the end of the
  tape, Law `oracle-law-s1` 3000/3000, CPU cases `cpu-law-s1`, `cpu-law-s2`,
  `cpu-paul-s2`, `cpu-both-s3` to the end of the tape, Ogre vs Yoshimitsu
  3000/3000.
- **Original-code oracles from round start, with effects:** Gon vs Xiaoyu
  (fireball, burn, smoke, KO by fire) 1976 ticks, Doctor B vs Paul (clouds) 2408,
  Ogre vs Gon 2138 and 2615, True Ogre vs Paul 2964 with two aim fields differing
  on one tick. These cases stop at camera `rand` when a KO replay re-creates
  sparks, as explained below.
- **Ymir, final code:** the release flow title, select, King vs Ogre with AI, KO,
  select, King vs True Ogre; the two-pad flow King vs Nina (no AI calls, P2's
  button presses produce swings). `roster_smoke.py` boots pairings for every
  fighter with both orders of some, with pose, event, combat and stack checks.
- **Host:** ctest 94/94.

Other pairs have only been exercised by the smoke run's AI, so a move-level
difference in a fighter with no oracle case would not show there.

## Known gaps

- **KO replays** do not re-create sparks or burn, because the effect log is not
  ported. The camera RNG then differs by 52 draws after each KO replay. It is
  cosmetic, but it is why the round-start oracles stop there.
- **Fire** is drawn with the glow sprites, not the 32x32 flipbooks. Gas has not
  been exercised by a real move; the AI did not use it. Gon's fireball and Doctor
  B's clouds were seen with forced spawns on Ymir and match the oracle in logic.
- **Costume attachments sway only at the rest rotation.** The spring is ported and
  checked against the original (`src/game/psx_attachment.c`) but needs 2,164 bytes of
  High WRAM the fight program lacks, so it is behind `T3_ATTACHMENT_DYNAMICS`
  (off); see FIGHTER_FIDELITY.md. True Ogre's wings and its row 22, and Gon's
  eye and mouth texture tricks, are not done either.
- **Mokujin** keeps one bank, where the original picks one per round, which would
  need a disc read mid-match. It has no voices, and its stick appears only with
  the Yoshimitsu bank. The alternate-model sections 11 and 12 are unused.
- **True Ogre** uses Kuma's voice bank.
- **Content:** one stage (Paul's), costume 0 only, and a silent select screen.
- **`saturn_workload.py`** still profiles Paul vs Law only.
- **Frame rate** was measured for Paul vs Law and Nina vs Ogre, not for every
  pair; `submitted_frames` for each pair is in the smoke output.

# Team Battle implementation plan

## Completion plan (2026-11-26)

This checklist supersedes the historical implementation steps below. Team
Battle is already playable; the current evidence and its limits are in
[TEAM_BATTLE_RESULTS.md](TEAM_BATTLE_RESULTS.md). Do not treat an unchecked
item as a confirmed defect: compare with the original before changing it.

### 1. Establish the reference and baseline

- [x] Record the current game and LibSaturn revisions, build options, disc hash,
  BIOS, emulator settings and dirty-tree state. Check `du -sh build
  assets/imported` before the run batch and follow AGENTS.md's disk limits.
- [x] Run the Team Battle host tests, CPU-fill oracle and costume/memory audit;
  record skipped or unavailable fixtures separately. Run the existing Ymir
  `two-player`, `two-player-size` and `carry` scenarios on the full disc and
  preserve their logs and stills. Verify the disc with `scripts/play_mednafen.py`.
- [ ] Consult Tekken3Remake's `modes.md`, `resident-functions.md`,
  `game-bugs.md` and its verification harnesses first. Capture focused USA PS1
  evidence where region-specific behavior, presentation or timing is unclear.
  Resolve disagreements against the original before implementing changes.

The baseline revisions, disc hashes and test evidence are recorded in
[TEAM_BATTLE_RESULTS.md](TEAM_BATTLE_RESULTS.md). The complete host suite
passed 126 tests and skipped six fixture-dependent tests. A fresh `carry` Ymir
run reached the next-bout handoff with no runtime error or discarded fields;
it is injected emulator evidence, not natural-play or backup-persistence
verification. The two-player-size, full-disc launcher and Mednafen checks
remain open. Follow-up: the two-player-size probe reached the dual-controller
team-size screen, and the full-game staging check found no missing files. The
probe did not dump diagnostics; PS1 parity and VS/Arcade regressions remain
unverified. The health carry test now exercises exact eighth thresholds and
adjacent values for both winner sides, plus zero health and saturation; a
fresh original RAM trace at each boundary is still needed for full oracle
qualification. A two-process Backup RAM replay confirmed `TEAMMET.BIN` counts
persist and increment across cold emulator starts. Full-device and unavailable
device behavior, external cartridge handling and real hardware remain open.

### 2. Close selection and match rules

- [ ] Compare one- and two-controller selection with the original: sizes 1–8,
  CPU fill, unlocked roster, duplicate and costume rules, cancellation,
  confirmation, timeout and both player sides. Exercise the maximum-size
  handoff and all available costume packs, including mirrors. Preserve the
  original CPU-fill quirk if the reference confirms it.
- [ ] Verify KO, timeout and draw transitions, including simultaneous final
  eliminations, both winners and a maximum-length sequence. Check 170 maximum
  health, all eight recovery brackets and exact carried health at boundaries;
  compare the existing recovery calculation with original traces rather than
  the simplified pseudocode in the historical section below.
- [ ] Check CPU difficulty, round camera, member order, the handoff and met-count
  updates against the original. Verify the intended persistence over a cold
  boot and behavior when backup memory is unavailable or full; establish the
  original behavior first. Add focused oracle cases for any uncovered rule.

### 3. Finish presentation and controls

- [ ] Compare synchronized USA PS1 and Saturn captures of selection, each VS
  transition, fight HUD and results for both sides, unequal team sizes, a draw
  and eight-member teams. Check portraits, costumes, dimming, icons, layout,
  text, color, timing, sounds and line animation. Fix demonstrated differences
  and document any hardware-specific adaptation with before/after evidence.
- [ ] Verify result message toggling, replay, timeout and restart for either
  controller, including the Saturn mapping for the PS1 Select action. Confirm
  that the next selection starts cleanly and no stale handoff survives.

### 4. Qualify performance and integration

- [x] (no eight-entry build links: High WRAM is 1,620 bytes short, docs/TEAM_BATTLE_RESULTS.md) Measure the four-entry pose cache against a comparable eight-entry
  control on the same input, scenes, build settings and SDK. Report submitted
  images, committed and discarded ticks, and worst intervals. If the larger
  cache cannot fit with Team Battle, report that constraint and compare a
  valid pre-Team control; do not claim an isolated cache comparison from
  different code or scenes. Investigate material regressions without dropping
  fidelity.
- [ ] Check worst-case team and costume combinations against High/Low WRAM,
  stack, VRAM and draw-command limits. Low WRAM was already exactly at its
  permitted limit in the last report; retain the existing reserve and make
  space before adding data. Check for errors, rejected draws and lost ticks.
- [ ] Run the affected host suite and full-disc Arcade and two-pad VS
  regressions, plus a normal menu-to-result Team Battle on Mednafen. Retain
  short screenshots, diagnostics and logs; delete any recording immediately
  after inspection. Check real Saturn behavior separately when hardware is
  available, and report it as unverified until actually tested.

### Completion criteria

Team Battle is complete when the original-rule comparisons and the selection,
transition, presentation, persistence and regression checks above pass on the
final full-game build, with fixture skips and measured performance explicitly
reported. Record commands, revisions, inputs, comparisons and unresolved
differences in [TEAM_BATTLE_RESULTS.md](TEAM_BATTLE_RESULTS.md). Emulator
completion does not by itself establish real-hardware or whole-game 1:1 parity.

## Historical implementation plan

Purpose: enable Mode 2 Team Battle in the Saturn port, matching the verified rules documented in `third_party/Tekken3Remake/docs/research/code/modes.md` (sourced from the original PS1 code via Ghidra/decompilation).

This is the original implementation plan, not a current status checklist. For
the tested behavior and remaining work see [TEAM_BATTLE_RESULTS.md](TEAM_BATTLE_RESULTS.md).

Current state
- Team selection sends compact member keys and outcome history through the 64-byte `sat_exec` argument. Each bout restarts the fight program and loads the next pair's fighter packs. The CPU fill and bout progression have host checks; Ymir has shown a two-member team advance from Paul to King.
- The result screen shows the real portraits (TEAMFACE.BIN), defeated faces, bout rows and the verdict; the fight HUD shows the team icons (TEAMHUD.BIN). See the 2026-12-16 entry of TEAM_BATTLE_RESULTS.md for the Ymir evidence.
- Not measured: the four-entry pose cache's frame rate on hardware, and result-screen parity with an original capture.

Reference sources
- **Tekken3Remake research docs** (`docs/research/code/`): `modes.md` (team battle CPU fill, rules, result screen), `resident-functions.md` (health values, health carry), `game-bugs.md#60` (CPU fill bug), `hud.md` (winner text), `usa-version.md` (voice differences).
- **Verification harnesses** in `tools/research/` (Python): `screens_sim.py` (`team_fill`, `survival_pick`), `select_sim.py`, `verify_screens_sim.py` — these are **verification ports** of the original PS1 routines, not the Godot remake. They are used to validate the C implementation against the original byte-for-byte.

Key original rules (Japan Rev.1, from research docs)
- Team size: 1–8 per side (`n PLAYERS ON TEAM`, modes.md:448)
- Max health per fighter: 170 (16.16 = 0xAA0000) vs normal 144 (resident-functions.md:298)
- Health carry: the winner recovers a share of maximum health determined by the eighth containing their remaining health (resident-functions.md:318)
- CPU level: `difficulty + 3 + (option & 3)` +1 with two CPU members left, or +3 with one (modes.md:109)
- Team round flag `g_teamRound = 1` suppresses loser camera (psx_round_flow.c:43)
- CPU team fill `FUN_800B2724` → `screens_sim.team_fill`: pool from unlocked chars `0x800982D0 & 0x1F7FFF` minus chosen, least-used member rule (bug #60: passes active flag instead of CPU flag), least-met from `0x800AFFC4`, shuffle, costume clash avoidance
- Pre-fight VS screen: team bars type 2, member portraits after current fighter, defeated dimmed, locked beyond count (modes.md:512)
- Caption bar: RGB 240,48,24 width 216 (modes.md:509)
- Result screen state 12: `TEAM BATTLE RESULT` with per-fight replay lines, `YOU WIN!/LOSE!/DRAW GAME` by members left (modes.md:648)
- Met counts `0x800AFFC4` increment per member after team fight

Implementation steps

1. Menu enable
- `src/saturn/menu_main.c`: add `MODE_TEAM` to `mode_playable`.
- Add team mode flag in `g_arg[4]` (reuse `ARG_FLAGS` bits or add new bit). `TX_MODE*` text exists.

2. Selection (extend `select_grid.c` / `menu_main.c`)
- Two-step select for team mode:
  * Step 1: team size 1–8 per side (`n PLAYERS ON TEAM`)
  * Step 2: pick members from 21 portraits, per-side availability mask, costume clash rule (later picker swaps unless only other side is human; 0/1 swap, 2/3→0)
  * Quick select path: resident state 10 (3×7 grid) when `FUN_80051204` bytes set (VS/team/ball)
- Temporary team buffers in menu RAM (Low WRAM).

3. Team data transfer
- The original 16-byte argument remains unchanged for other modes. Team Battle appends a 32-byte handoff to it; `SAT_EXEC_ARG_MAX` is 64 bytes.
- The handoff packs each character and costume into a key, carries the active indexes and health, and records up to 15 bout outcomes. The fight and result programs receive it through `sat_exec`.

4. Core simulation (`psx_match_config_t`, `psx_match.c`)
- Add to `t3_psx_match_config_t`:
  ```c
  uint8_t team_size[2];
  uint8_t team_member[2][8];
  uint8_t team_costume[2][8];
  uint8_t team_round_index[2];   // current member index per side
  uint8_t team_health_eighths[2]; // carried health as eighths (0-8)
  uint8_t max_health_override;   // 170 for team battle
  ```
- `psx_round_flow_t` additions:
  ```c
  int32_t team_wins[2];      // rounds won per team
  int32_t team_members_left[2];
  ```
- Fight setup: `facts.team_round = 1`, `max_health_q16 = 170<<16`
- On round end (KO):
  * Loser: `team_round_index++`, spawn next member with stored char/bank/costume
  * Winner: `team_health_eighths = (health_q16 >> 16) / (max_health/8)` (eighths)
  * Next fight starts with winner health = `team_health_eighths * (max_health/8)`
  * Team wins increment only when a team has no members left
- CPU level per team fight: base `difficulty + 3 + (option & 3)` + human advantage

5. CPU team fill (`src/game/team_fill.c`)
- Port `screens_sim.team_fill` (verified Python port of `FUN_800B2724`):
  * Pool = unlocked `0x800982D0 & 0x1F7FFF` minus chosen
  * First free slot (CPU team): least-used member (plays+losses+draws, `FUN_8004D13C()&1`) — **bug #60**: original passes active flag (1 for human) instead of CPU flag (0 for CPU). Reproduce or fix via gameplay-fix flag.
  * Remaining slots: least-met from `0x800AFFC4`, widen window
  * Shuffle into free places, avoid costume clash with opponent team
  * Increment met counts `0x800AFFC4` per member after team fight
- Host tests against `verify_screens_sim.py` traces (which run the Python port against the original MIPS in Unicorn).

6. HUD / overlay (fight program)
- Team member portraits overlay `FUN_800B3928`:
  * Show members after current fighter, then defeated dimmed (flags 0x68), locked beyond count
  * Positions from `0x800B0B9C` (per side x, y, step, x for 8 members)
  * Light grey frame type 6, team bars type 2
- Mode caption bar: RGB 240,48,24 width 216

7. Result screen (`menu_main.c` / result flow)
- State 12 team battle result:
  * Both teams portraits in rows y 100 / 192+30·(5-(n1+n2+1)/3)
  * Replay each fight 11 frames: line over 8 frames, red P1 win / yellow P2 / grey draw
  * Grid of per-fight boxes with both portraits (`FUN_800EE870`)
  * Message slides in over 30 frames + sound 0x50F4:
    - 1 human: `YOU WIN!` / `YOU LOSE!` / `DRAW GAME` by members left
    - 2 humans: `PLAYER-1 WINS!` / `PLAYER-2 WINS!` / `DRAW GAME`
  * Ends after 1800 frames; face button toggles message; START → new team battle; SELECT → replay from start

8. Persistence
- Team battle met counts `0x800AFFC4` (u16 per character) increment per member after team fight
- No save table change; existing `run_records` for Survival/Time Attack only

9. Testing
- Host unit tests for `team_fill` against `verify_screens_sim.py` traces (Python port vs original MIPS in Unicorn)
- Ymir/Mednafen smoke: team 2v2 Paul/Law vs CPU, verify swap on KO, health eighths carry, camera suppression, HUD update
- Verify no regression on VS/Arcade

Deliverables
- `docs/TEAM_BATTLE_PLAN.md` (this file)
- `src/saturn/menu_main.c` – mode un-disabled, team select flow, TEAM.BIN write
- `src/game/team_fill.c/.h` – CPU team fill with bug #60 option
- `src/game/psx_match.c` – team member swap, health eighths carry, max health 170
- `src/game/psx_round_flow.c` – team round tracking, wins, members left
- `src/game/select_grid.c` – team size + member pick logic
- `src/saturn/team_data.c` – TEAM.BIN read/write (small, <1 KB)

Constraints
- High/Low WRAM: team buffers ≈ 2×8×2 = 32 bytes + config struct
- No disc reads during fight; team data read once at fight startup
- Bug #60: reproduce original behavior (CPU teams never get least-used) or fix via gameplay-fix flag
- Keep compatibility with existing 16-byte boot arg for non-team modes

Next action: un-disable `MODE_TEAM` in `menu_main.c:404`, add team select flow writing `TEAM.BIN`, add team fields to `psx_match_config_t`, implement `team_fill`.

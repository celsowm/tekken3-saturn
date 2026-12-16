# Team Battle verification

## 2026-11-26: completion work baseline and carry replay

Game revision `1f45a72fdfe7f812ad28468e42252258b211e47c`; pinned
Tekken3Remake revision `c02225683cf16772e2cca17782d2d2c3f62e41af`. The worktree
was dirty (47 paths at baseline), so these results describe the current
workspace and are not attributed to a clean commit. The mixed-mode disc was
`build/saturn/disc/music.cue` (SHA-256
`c2de93c3ad328c459005db6f0baf328c1c6fe81241dd84616d7ed648bf7a0cee`); its
`music.bin` SHA-256 was
`74507d4842c91c55344173734dc8ad8ee2ba33e9e3a45a774b4eb2a5f8c366e3`.
`T3_LOCAL_POSE_CACHE_ENTRIES=4`, original HUD and HUD bars were enabled.
Ymir used the USA BIOS, injected mode, synchronous video readback, nominal
60 Hz and SH-2 cache emulation off. Inventory before runs: build 3.6 GB,
imports 5.1 GB.

The three Team Battle host tests passed, including the CPU-fill comparison
against the verified reference. The full host suite passed 126/132; six
fixture-dependent tests were skipped, with no failures. The costume audit
reported all 20 alternate packs fit and all 1,681 ordered fighter-pack
pairings fit the shared arena (maximum 734,672 bytes, zero incompatible shared
banks).

The health-carry host test now covers the exact eighth thresholds, adjacent
health values on either side, both winner sides, zero health and saturation.
This follows the original `FUN_80051AD4` rule documented in
`resident-functions.md`: select `min((health << 3) / maximum, 7)`, then add the
table share in 1/256 units. All three Team Battle tests passed after the
extension. This is a formula-level boundary regression; it does not replace a
new original RAM trace at each boundary.

Fresh `scripts/ymir_team_flow.py --scenario carry --frames 10000 --diagnostics`
evidence is under `build/team-finish-20261126-carry/`. The handoff entered the
second bout with health `[11141120, 8822784]` (16.16), matching the previously
reported damaged-survivor case. Diagnostics reported `first_error=0`, zero
rejected or skipped faces, zero draw timeouts, 451 scheduled and committed
ticks, and zero discarded fields. The replay used injected input, had no
backup-memory cartridge enabled, and did not qualify cold-boot persistence,
natural progression, real display cadence or presentation parity. No video
was recorded.

The same build passed the full-game staging check in `scripts/play_mednafen.py`
(`missing_features` returned an empty list). A fresh 15,000-field
`two-player-size` Ymir replay is under
`build/team-finish-20261126-two-player-size/`; its field-13,500 screenshot
shows both controller columns on the team-size screen. This establishes that
the route reaches the two-player size UI. It does not establish exact original
selection rules, all sizes, a completed two-player match, or standard VS and
Arcade regressions. The probe run had no diagnostic dump enabled.

Internal Backup RAM persistence was then tested across two fresh probe
processes. Both used `--scenario two-player-size --frames 15000` and the same
file-backed image at `build/team-finish-20261126-persistence/backup.bup`.
Ymir reported a valid header and a 42-byte `TEAMMET.BIN` record after each
process. The big-endian counts changed from fighter 0 = 2 and fighter 3 = 1
after boot 1 to fighter 0 = 4 and fighter 3 = 2 after boot 2; every count
doubled as expected for the same completed selection route. This proves the
internal Backup RAM record is read and updated across cold emulator starts.
It does not cover full Backup RAM, an absent/unavailable device, the external
cartridge path or physical hardware.

## 2026-11-22: initial bout transition

Ymir ran `build/saturn/disc/music.cue` with the USA BIOS and the field-scripted
route retained in `build/team-ymir/team.pad`. The route selected Team Battle,
chose two human-side members and a two-member CPU team, and left both fighters
without further player input. Screenshots at fields 3100 and 3500 showed the
team-size screen; field 6500 showed Paul against Ogre. Field 9800 showed the
second bout, King against Ogre. The 11000-field RAM dump contained team sizes
2 and 2, indices 1 and 0, round count 1, and outcome 2 (player 2 won).

A 15000-field run reached the team result. Its handoff state contained indices
2 and 0, round count 2, and two player-2 wins. The result displayed YOU LOSE.
The original result layout used placeholder blocks and an overlapping
background. A second Ymir run with the revised screen (`scripts/ymir_team_flow.py`)
showed a readable list of the real teams, both bout pairings and YOU LOSE at
field 13500. Its handoff again recorded two player-2 wins. The fight HUD shows
the current member number and team size; it does not yet display portraits.

Host verification includes a 300-case comparison of CPU filling against the
Tekken3Remake Python port verified against the original MIPS routine, and tests
for bout progression, draw elimination and the health recovery calculation.
The fight program linked with a four-entry local-pose cache while retaining the
16 KiB master stack reserve. Its frame rate relative to the eight-entry cache
has not been measured.

Open at that point: verify a bout where the surviving fighter carries non-full health,
verify the terminal and restart flows for both
human sides, check standard VS and Arcade regressions, and measure the cache
change. The team portrait HUD, original result portraits and selectable
alternate fighter costumes remain incomplete.

## 2026-11-23: selection and result controls

The size screen now requires at least one human side. The B button undoes a
member pick without also confirming a new pick. Either controller can toggle
the result message, and L restarts its presentation (the Saturn pad has no
Select button). The message is drawn throughout its slide-in.

The initial black capture was a `SAT_ERR_CAPACITY` panic when uploading team
faces after the menu's other textures. Team screens now reuse the two large
portrait slots. Their framebuffer is indexed 8-bit, so a shared 63-color
palette replaces the unsuitable RGB LUT4 sprites. Ymir subsequently showed
the team selection, VS, both bouts, and a result with recognizable portraits.
The second VS displayed FIGHT 2, the next fighter, and the defeated fighter's
dimmed portrait. A two-controller 1v1 finished in a draw and player 2's Start
returned to team selection. These captures were made with the standalone data
disc; the full mixed-mode image was also built with hardware diagnostics off.
On the mixed-mode disc, the second controller selected a two-member team,
undid and repeated a pick, reached `PLAYER-2 WINS!`, and restarted the team
selection. Reproduce with `--scenario two-player-size`.

Alternate costumes reuse the private Tekken Force boss archive. A two-player
Paul mirror showed the red and black costumes. The fight program now omits
texture-owner and face-material arrays that its native-texture and immutable
topology paths never use; this leaves room to size the fighter buffers for all
20 alternate entries while retaining the 16 KiB Master stack reserve. With
the Team Battle HUD included, the executable ends High WRAM BSS at `0x060FBB24`
and Low WRAM at `0x002FFE00` (the latter exactly at its permitted limit).
`scripts/team_costume_coverage.py --build build/saturn` checks those limits,
all 1,681 ordered pack pairings and shared-bank hashes. Ymir reached fights
with each of the seven variants that previously exceeded the limits (Lei 1,
Yoshimitsu 1, Nina 1, Hwoarang 1, Jin 2, Julia 1 and Gun Jack 1), each with
the requested member key and `first_error` zero. The match setup test also checks
non-full carried health, and the recovery test checks all eight brackets.
Ymir also verified a damaged survivor on the next bout: the handoff carried
8,822,784 in 16.16 health (134.625/170), and at field 10,000 the live fight
diagnostics reported `[11,141,120, 8,822,784]` for the newly entered opponent
and surviving fighter, with `first_error` zero. Reproduce with
`scripts/ymir_team_flow.py --scenario carry --frames 10000 --diagnostics --out <directory>`.
The four-entry pose cache has no eight-entry control to be measured against: with
`-DT3_LOCAL_POSE_CACHE_ENTRIES=8` the fight program does not link (2026-12-16,
`__bss_end` 0x060FD454, so `__bss_end + 0x3200` passes 0x6100000 by 1,620 bytes: High WRAM
is short). Four entries is the only linkable size with the fighter packs, so no
frame-rate difference can be reported; the cost is the cache's hit rate, which the
probe counters read (`hits`, `misses`, `evictions`). The results page shows the numbered
per-fight portrait grid, animates colored lines between the participating
team portraits, and dims defeated members. Ymir verified the grid for two
bouts; pixel-level parity with the original remains open. The fight HUD now
draws the original live and defeated member icons extracted from the USA disc;
the 2v1 carry route showed the defeated and remaining members in the next bout.

The host suite completed with 124 passing tests and eight skips for unavailable
reference traces. The full-game staging check reported no missing required
files. No video was recorded.

Arcade ran on the mixed-mode disc with 5,088 AI calls and no reported error
(`scripts/ai_cost.py --build build/saturn --scenario arcade --frames 6000`).
Before and after removing the redundant arrays, the run had the same pad hash
`0x640e32c0`, 3,077 simulated fields, zero discarded fields, and a maximum AI
cost of 0.631 field; submitted frames were 2,214 and 2,216 respectively. This
compares that change only; it does not compare the four-entry pose cache with
the older eight-entry configuration.
A separate two-pad VS route reached Paul versus Law and the fight screen
(`scripts/ymir_frontend_smoke.py --out <directory>`).
The two-player Team Battle timeline can be reproduced with
`scripts/ymir_team_flow.py --scenario two-player --out <directory>`.

## 2026-12-16: member select panic fixed, full routes in Ymir

Release disc `build/saturn/disc/tekken3.cue` (`missing_features` empty), LibSaturn
prefix as of 2026-12-14 20:31 (it added exec read progress and loading bars).

Found and fixed: `team_member_select` uploaded text group 1 a second time after
the size page had uploaded it; `sat_tex_upload_indexed8` returned
`SAT_ERR_CAPACITY` and `SAT_PANIC_IF_ERROR` (`menu_main.c:446`) stopped the menu
with a black screen. The Ymir probe's `g_sat_last_panic` showed `PANC`,
`menu_main.c`, line 446, result -3. The page now reuses the upload. The size page's
gold highlight rectangle, drawn after the text, covered the selected number; it
is gone and the active side's heading is gold instead.

Ymir (`scripts/ymir_team_flow.py`, injected boot, no video):
- `--scenario cpu`: size page, member select, VS screen with the team portraits
  (fight 1 Paul vs Law), fight with the team icons in the HUD, VS screen for
  fight 2 (King vs Law), second fight, then the TEAM BATTLE RESULT screen with
  real portraits, defeated faces, the bout rows and YOU LOSE (field 14000).
- `--scenario two-player`: one-member mirror, TEAM BATTLE RESULT with DRAW GAME
  (field 10500), then the title.
- VS and Arcade smoke (`scripts/ymir_frontend_smoke.py`) both render fights.
- Host: the three team tests pass.

Release link: the High WRAM `.bss` overran the Master stack reserve by 4 bytes
because the newer LibSaturn grew by about 288 bytes of code. `g_lut_id`
(practice icons) and, in the Ball program only, `g_how_to_palette` moved to Low WRAM.

Not established: result-screen parity with an original capture, hardware
behaviour, the pose cache's frame rate. `--diagnostics` still reports an
unsupported magic/version at the final field because the final field is a menu.

## 2026-12-16: original result screen captured

`scripts/pcsx_redux_team_result.lua` (run through `scripts/capture_ps1_menus.py --lua ... --names
menu-team size1 picked picked2 result-a result-b result-c result-d`) drives the USA disc in PCSX-Redux:
title, TEAM BATTLE MODE, one member a side, then it zeroes the opponent's health (guest write, capture
only) so the bout ends. The original `TEAM BATTLE RESULTS` is in `docs/reference/ps1-team-result.png`; the
Saturn's current one (Ymir, `ymir_team_flow.py --scenario two-player`) is in
`docs/reference/saturn-team-result-before.png`.

Result: the screens do not match. The original has a red title bar with `TEAM BATTLE RESULTS`, the
scrolling tile background with the `THE KING OF IRON FIST TOURNAMENT 3` banner, a `PLAYER 1` label with
a red stripe, eight framed slots per side (the fought member with a red check mark), a yellow connecting
line, the `YOU LOSE!` banner in the middle of the screen, a `CPU` label with a yellow stripe, and the
numbered fight box at the bottom left. The Saturn draws plain black with a different title font, no
frames, no labels and the message at the bottom. The gap is open; it is a layout port, not a data one.

The layout is now ported (`team_result_flow`, `menu_main.c`) and the differences are closed except one:

- Background: the original's gradient with the gold `TEKKEN 3` strip and the `THE KING OF IRON FIST TOURNAMENT 3`
  band, baked from the disc by `scripts/pack_team_result_art.py` (tile table of result.ovl, the system textures, font 2;
  the gradient's stops are measured from the capture). `docs/reference/ps1-team-result-no-message.png` is the
  original with the message hidden (a face button), taken with `scripts/pcsx_redux_team_bg.lua`.
- Fonts: the original's own (TEXT.BIN group 4): title and labels font 1 white, verdict font 2 teal, bout numbers and
  VS font 0.
- Translucency: slots, bout boxes and the verdict's brown band are VDP1 mesh sprites over the picture. VDP2 colour
  calculation showed no blend on this 704-wide screen, so the mesh (a checkerboard) is what is used.
- Label stripes: five steps fading away from the label.
- Faces: `team_faces_load` now also copies the face palette into the master palette; the text uploads that
  follow write the whole master palette back to colour RAM and had turned the faces to noise.

Still different: the banner strip and its text do not scroll (the original moves them every frame; the picture
is one baked bitmap, and the two move at different speeds and periods), and the bouts' boxes are a mesh over the
gradient where the original's are black. Result: `docs/reference/saturn-team-result-after.png` (Ymir, CPU run, YOU LOSE!).
Ymir with a different pad timing once stopped on the `FIGHT 2` VS screen (King against Yoshimitsu) for 7000
frames; two other timings reach the result. Not investigated.

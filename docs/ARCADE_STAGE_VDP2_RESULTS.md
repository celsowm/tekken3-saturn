# Arcade stages as VDP2 layers: results

The stock PS1 v4 packs remain the default. Set `T3_ARCADE_STAGES=ON` and
`T3_ARCADE_ROMS` to a private arcade set to use v5. This edition requires
a working 4 MiB cart. CMake derives `T3_ARCADE_CART` from the edition.
The emulator runs cover the 12 reachable arcade stages. Physical Saturn and SAROO checks remain open.

## Phase 0: host bake study

The following command and table describe the initial bake. Phase 2 supersedes its floor, sky and prop measurements.

```sh
python3 scripts/build_arcade_stage_packs.py --roms ~/Downloads/tekken3 \
  --output build/arcade-stage-bake --stages 0,1,2,3,4,5,6,7,8,9,10,11,12 \
  --source assets/imported/stages-usa --compare-dir build/saturn/generated/private_stage \
  --supersample 2 --jobs 4 --contact-sheet
```

| Stage | Scene tris | Sky | Span | Chars / unique / merged | RMS | Box half | Floor colours | Cut | Bytes | PS1 chars / RMS / bytes |
|---:|---:|---|---:|---|---:|---:|---:|---|---:|---|
| 0 | 1584 | tiles | 48 | 5676 / 5676 / 0 | 0.600 | 13066 | 32 | no | 360448 | 5337 / 0.46 / 350208 |
| 1 | 1665 | tiles | 36 | 3551 / 3551 / 0 | 0.466 | 13067 | 49 | no | 292864 | 5004 / 0.485 / 339968 |
| 2 | 1229 | tiles | 40 | 6206 / 6206 / 0 | 0.426 | 16000 | 30 | no | 376832 | 6825 / 0.388 / 397312 |
| 3 | 1538 | gradient | — | 2796 / 2796 / 0 | 0.744 | 12580 | 26 | no | 268288 | 3888 / 0.799 / 303104 |
| 4 | 1506 | tiles | 40 | 3547 / 3547 / 0 | 0.415 | 12649 | 163 | no | 292864 | 3937 / 0.43 / 305152 |
| 5 | 1552 | tiles | 47 | 5879 / 5879 / 0 | 0.510 | 12500 | 33 | no | 366592 | 5308 / 0.382 / 348160 |
| 6 | 1996 | fill | — | 3040 / 3040 / 0 | 0.404 | 13704 | 35 | no | 276480 | 2751 / 0.316 / 266240 |
| 7 | 1598 | tiles | 48 | 3781 / 3781 / 0 | 0.405 | 16000 | 50 | no | 301056 | no PS1 stage |
| 8 | 2010 | tiles | 69 | 7680 / 8517 / 837 | 0.459 | 12500 | 51 | yes | 423936 | 7680 / 0.331 / 423936 |
| 9 | 3026 | tiles | 48 | 3571 / 3571 / 0 | 0.464 | 14317 | 14 | no | 292864 | 4312 / 0.359 / 317440 |
| 10 | 1290 | tiles | 36 | 4426 / 4426 / 0 | 0.472 | 12905 | 117 | yes | 321536 | 5368 / 0.533 / 350208 |
| 11 | 616 | tiles | 40 | 2386 / 2386 / 0 | 0.483 | 12500 | 49 | no | 256000 | 1857 / 0.531 / 239616 |
| 12 | 1528 | tiles | 40 | 5614 / 5614 / 0 | 0.417 | 16000 | 88 | no | 358400 | 4945 / 0.371 / 337920 |

Notes:

- All 13 stages bake. Every floor palette fits the 255-colour budget (maximum 163,
  stage 4). The 2048 x 352 cylinders are fully opaque (the arcade sky fills the
  cylinder; `scripts/stage_cells.py` appends one unused blank cell as character 0
  for a fully opaque picture).
- Stage 8 has 8,517 unique cells and is merged by the existing `stage_cells.py`
  limit to 7,680 characters (837 merged, RMS 0.459). The PS1 v4 bake of stage 8
  also merges (8,615 -> 7,680, RMS 0.331), so this is within the existing format's
  behaviour.
- The sky is seamless when the cell-map width is a multiple of the texture tile
  row width (all stages except 5 and 8). Stages 5 and 8 are not, so their last
  `--seam-blend 48` columns are faded toward the first column; recorded as
  `seamless: false`, `seam_blend: 48`.
- `box_half` is 0.9 x the harmonic mean of scene hit distances, clamped to at
  least the arcade floor half-extent (12,500) and at most the backdrop mapping's
  16,000 limit (`src/game/stage_backdrop.c`). Stages 2, 7 and 12 hit the 16,000
  clamp; an early run with box halves 16,081/16,317 failed at runtime with
  `SAT_ERR_UNSUPPORTED` (stage 2 and 12), which is why the clamp exists.
- Floor bitmap: the arcade 128 x 128 quarter-tile pattern is averaged 2 x 2 to
  64 x 64 dots per 2,500-unit tile (majority opaque; opaque-sample colour mean).
  The 512 x 256 bitmap holds 8 x 4 tiles, starting at pattern tile row/column 5
  like the PS1 bake; stages 8 and 10 are not periodic with that 8 x 4 window
  (`floor_pattern_cut: true`).
- Stage 7 is baked but not reachable in the roster (no character has home stage 7
  in the USA roster, and there is no PS1 stage 7 control pack). Its metadata
  falls back to defaults when the source lacks `raw/043.bin`; the Phase 0 preview
  used `assets/imported/stages-usa`.
- Props (stages 3, 11) and the fire-bowl texture animation (stages 6, 12) are
  decoded and recorded in the manifests but not baked; the scene uses the initial
  atlas frame, as the arcade shows it before the first animation copy.
- The PS1 game's metadata (fighter shadow colour, floor spot/True Ogre levels)
  is kept for all stages 0-12; `back` is black (the arcade clear colour).

## Phase 1: format v5 and runtime

- `src/game/stage_format.h`: version 5 (`T3_STAGE_ARCADE_VERSION`), header words
  `T3_STAGE_WORD_FLOOR_TILE_UNITS` (word 8, 2,500 for arcade, 1,800 default for
  v4) and `T3_STAGE_WORD_SOURCE` (word 9, `T3_STAGE_SOURCE_ARCADE`), plus pure
  floor-scale helpers (`t3_stage_floor_density`, `t3_stage_floor_origin`).
- `src/saturn/stage_vdp2.c`: accepts v4 or v5 for fight stages, validates the v5
  floor tile units (1..8192), stores them in `g_floor_tile_units`, and uses the
  helpers (SH-2 on-chip divider, not libgcc `__divdi3` on the hot path) in
  `t3_stage_vdp2_prepare`. VDP2 layer setup and cell/name loaders are unchanged.
- `scripts/build_stage_packs.py`: `pack_cells` can emit v5 (v4 default unchanged).
- `CMakeLists.txt`: `T3_ARCADE_ROMS` (directory or zip) and `T3_ARCADE_STAGES`
  (default OFF). With `T3_ARCADE_STAGES=ON`, stages 0-12 build into
  `generated/private_stage_arcade` with the arcade baker; stages 13, 14 and 19
  keep the PS1/current packs. Without the option or ROM path the build is
  unchanged.
- Tests: `tests/test_stage_packs.py` (v5 pack layout, opaque picture blank cell),
  `tests/test_stage_format.c` (v5 header constants and floor scale), and
  `tests/test_arcade_stage_bake.py` (synthetic scene placement/culling/cast,
  RGB555 round trip, strip seam, box filter). `ctest` stage/format/converter/
  arcade-bake tests pass.

## Phase 2 — final single-cylinder bake

The v5 head adds X tile units in word 8, the art source in word 9, Y tile
units in word 10 and the panorama column at world yaw zero in word 11.
A zero Y value inherits X. The v4 reader uses 1,800 on both axes and zero
column bias. The PS1 camera, backdrop turn, collision, floor rules and
fight simulation drive both builds.

| Stage | P2 with Paul | Characters | Column offset | Sky scroll ratio | Floor X × Y |
|---:|---:|---:|---:|---:|---:|
| 0 | 12 | 5,647 | 932 | 1.138 | 2500 × 2500 |
| 1 | 1 | 3,608 | 1239 | 0.852 | 2500 × 2500 |
| 2 | 4 | 6,396 | 1206 | 0.948 | 2500 × 2500 |
| 3 | 7 | 2,826 | 0 | gradient | 2500 × 2500 |
| 4 | 6 | 3,950 | 932 | 0.948 | 2500 × 2500 |
| 5 | 2 | 5,854 | 915 | 1.113 | 2500 × 2500 |
| 6 | 14 | 3,037 | 0 | fill | 2500 × 2500 |
| 7 | unreachable | 3,800 | 1058 | 1.138 | 2500 × 2500 |
| 8 | 9 | 7,680 | 813 | 1.636 | 2500 × 3125 |
| 9 | 5 | 3,587 | 949 | 1.138 | 2500 × 2500 |
| 10 | 8 | 4,456 | 1051 | 0.852 | 3125 × 6250 |
| 11 | 3 | 6,219 | 768 | 0.948 | 2500 × 2500 |
| 12 | 10 | 5,751 | 768 | 0.948 | 2500 × 2500 |

All 13 bakes fit the 7,680-character ceiling and the 255-colour floor
budget. Stage 10 used 178 colours. Stage 8 merged 769 of 8,449 cells
(RMS 0.466). Stage 11 grew from 2,386 to 6,219 characters (RMS 0.492).

- **Floor.** The 64 × 64 base entries supply the floor directly. Per-axis
  resampling fits whole pattern periods in 512 × 256 dots. Every manifest
  reports `pattern_cut=false`. The arcade’s near-camera quarter tiles are
  omitted.
- **Sky.** The 512-pixel 4:3 strip is sampled at
  K = 2π × (256 × 500 / 184) = 4,370.91 pixels per turn. Tile art and the
  cell map repeat independently. A search within ±45° of the rear view
  places the wrap and the 48-column cross-fade behind the default camera.
  Static feature scale is 1.0. The world-fixed scroll ratio K / turn_pixels
  ranges from 0.852 to 1.636. A turn can expose the blend, and the single
  cylinder approximates scene depth and translation parallax.
- **Props.** Stage 3 includes 240 carousel corners at round start. Stage 11
  omits the helicopter, which appears after round end and in replays.
  Stages 6 and 12 use fire-bowl frame 0 in place of the initial placeholder.
  The carousel and bowls stay frozen.

### Emulator coverage

The fixed-pair measurement builds skip the intro and menus. The Phase 2
cart-off candidate and PS1 control use pair 0;12. Their ISO sizes were
137,299,968 and 137,242,624 bytes respectively. All STG files including
13, 14 and 19 totalled 4,984,832 and 4,927,488 bytes. The full stock
disc passed the `play_mednafen.py` feature check.

- **Ymir.** The improved bake and control ran 3,220 fields per reachable
  stage. The sheets show fields 2400, 2800 and 3200 plus a distinct wide
  view triggered at `g_image_round + 12` = 30. The recorded VDP2 registers
  matched in all 12 pairs, including BGON = 19. The views cover round
  starts, fights and round ends. These samples leave scripted sidesteps,
  replay transitions and swap timing unverified.
- **Mednafen.** The earlier bake and control rendered all 12 reachable
  stages at 92, 97 and 102 seconds, except stage 4 where both recordings
  ended early and only second 92 survived. Stage 0 took about 85–90 seconds
  from CD boot to fight in the original checks. This includes the boot path
  and does not isolate stage I/O. The cart-off stage 0 check showed the round start at 88 seconds and a hit at 94 seconds. Both frames show the arcade floor and panorama.
- **Stage prepare.** The split probe sampled 3,000 Ymir fields. Mean ticks
  per prepare differed by less than 1% in the two measured pairs.

| Stage | Candidate calls | Candidate ticks | Mean | Control calls | Control ticks | Mean |
|---:|---:|---:|---:|---:|---:|---:|
| 0 | 850 | 598,200 | 703.8 | 851 | 602,670 | 708.2 |
| 8 | 886 | 627,929 | 708.7 | 886 | 627,201 | 707.9 |

The Phase 2 manifests, Ymir sheets and probe counters are under
`build/arcade-stage-bake-new`. The earlier Mednafen matrices are under
`build/arcade-stage-bake/mednafen`. Recordings were deleted after extraction.

## Phase 3 — VRAM and CRAM

`scripts/arcade_layer_budget.py` measured 8,576 free bytes in A1, 42,496
in B1 and zero in B0. The 51,072-byte total includes fragmented space.
The largest contiguous B1 interval is 32,768 bytes. The 11 tiled skies
need 56,992–161,152 character bytes before names or scroll tables. Even
the smallest exceeds the free space by 5,920 bytes. Five skies exceed the
48 free 16-colour palettes, with demand ranging from 20 to 79. Native maps
span up to 5,120 dots.

The host planner accepted the current NBG0 and NBG1 configuration, the
RBG0 floor validation and a hypothetical B1 NBG2 layer. Capacity rules out
a common native sky layer under this layout. The renderer keeps the single
cylinder and the existing floor and effects layers.

## Phase 4 — mandatory 4 MiB stage arena

`scripts/build_arcade_cart.py` writes a big-endian T3S1 version 1 header
(2,048 bytes) with 16-byte stage, offset, size and flags entries. The 12
reachable stages use 4,040,704 bytes including the header, leaving 153,600
bytes. Production pads to 4 MiB. The `--trim` option writes only used bytes.
Stage 7 is excluded by default.

The Saturn loader checks the SAROO signature at `0x25807000`, sets the
`0x3000` SS_CTRL bits and tries ASR0 timings `0x34403440`, `0x38803880`
and `0x23301FF0`. An ordinary 4 MiB cart uses the last value. After the
ID and read/write checks, the loader reads the first sector of CART.BIN
and validates the directory bounds and entry order. The arcade
disc carries `CART.BIN` for stages 0–6 and 8–12. Stages 13, 14 and the
Ball court use their individual disc packs.

The intro checks the cart before playback. The fight program also checks
the hardware and caches the selected stage before loading fighters. Missing RAM,
1 MiB RAM or a failed memory test stops at the Gon screen. A failed image
load has a separate text message. `scripts/pack_cart_warning.py` converts
the private `T3_CART_WARNING_IMAGE` to a 320 × 224 RGB555 picture with a
512-dot stride in `GONCART.BIN`. The default source is
`assets/imported/arcade-cart/gon.jpeg`. A missing or unreadable picture
uses the text warning.

The first full arcade candidate passed the `play_mednafen.py` feature check.
All 12 entries matched their original bakes byte for byte. Ymir showed
the Gon screen at field 490 with no cart and with 1 MiB. With 4 MiB it
showed the opening at field 890, the VS screen at 3950 and Paul fighting
King at 7700. A separate fixed-pair probe reported status 2, mask
`0x1F7F` and 13 reads with the official ASR0 timing. Evidence is under
`build/arcade-stage-bake-new/mandatory`.

### Earlier optional-cart measurements

Ymir ran the padded image for 2,800 fields per configuration. Stage 0
rendered from the 4 MiB cart at field 2600. Both fallback runs were still
on the stage loading screen at that field and reached BGON = 19 by field
2800. The captures at 2600 therefore compare different points in the boot.

| Ymir cart | Status | Stage mask | Cartridge reads | ASR0 selected |
|---|---:|---:|---:|---|
| 4 MiB | 2 | 0x1F7F | 13 | 0x23301FF0 |
| 1 MiB | 3 | 0 | 0 | none |
| Absent | 3 | 0 | 0 | none |

The SAROO flag was zero throughout. The preloaded path, first-copy cost,
physical timing and pose-cache interaction still need hardware A/B checks.

## Mandatory-cart qualification with the original whole-image loader

The 12 fixed-pair Ymir runs used 3,600 fields each with the same PS1 control
pairs. Each arcade run loaded the full arena from disc and used the selected
stage from cart. The PS1 control used CDFS. The timing probe measures the
arena copy, stage load and stage init independently. The table combines
stage load and init, excluding the arena and the rest of boot. The two
builds have different amounts of fight time within the 3,600 fields, so
CPU figures are FRT ticks per prepare. These are emulator measurements.

| Stage | Cart load + init (ms) | PS1 load + init (ms) | Cart ticks | PS1 ticks | Cart swaps |
|---:|---:|---:|---:|---:|---:|
| 0 | 131 | 1800 | 704.06 | 705.97 | 430 |
| 1 | 115 | 1732 | 705.15 | 701.04 | 470 |
| 2 | 148 | 1997 | 709.44 | 707.34 | 467 |
| 3 | 114 | 1598 | 709.27 | 710.53 | 454 |
| 4 | 115 | 1598 | 704.91 | 704.34 | 477 |
| 5 | 133 | 1797 | 709.30 | 707.65 | 452 |
| 6 | 114 | 1481 | 702.20 | 704.02 | 366 |
| 8 | 149 | 2115 | 708.49 | 706.83 | 422 |
| 9 | 114 | 1715 | 702.88 | 700.57 | 425 |
| 10 | 131 | 1831 | 709.09 | 710.66 | 454 |
| 11 | 148 | 1349 | 708.28 | 706.14 | 462 |
| 12 | 132 | 1767 | 709.36 | 717.39 | 448 |

The first 4 MiB copy cost 23,713–23,714 ms in Ymir. The average of the
12 stage means was 706.87 ticks in both builds. VDP2 register snapshots
matched for each pair. The swap probe sampled TVSTAT at both ends of the
combined panorama and floor writes. All 5,327 arcade updates and 13,768
control updates started and ended in VBlank. The
per-stage dumps and screenshots are in
`build/arcade-stage-bake-new/qualification`.

The initial matrix revealed black rectangles in the stage 1 sky. The
strip sampler was replacing tint and lower-fill cells with black after
decoding their colours. A synthetic regression test covers the four
cell codes. Stages 1 and 5 had non-black fills and were rebaked. Stage 1
grew by 2,048 bytes. Stage 5 retained its file size. The table uses the
repeat runs with the corrected packs.

The full-game Ymir input sequence tapped Up and Down in a Paul–King fight.
The captures show the fighters changing sides between fields 7390 and
7490, a KO at 8800, the result at 9100 and a second round at 9500.
A second run on the rebuilt disc showed the REPLAY caption at 8840 and
8900, the victory pose at 8960 and the next round at 9400.

Mednafen used the 4 MiB cartridge setting and the fixed Paul–Hwoarang
pair on stage 4. The first copy took 51,537 ms. Stage load took 73 ms
and initialization took 141 ms. The 155-second run captured a fight
at seconds 139, 145 and 151. All 679 combined publishes started and
finished in VBlank. The recording and profile were deleted. The other
11 stages still have earlier Mednafen evidence and mandatory-cart Ymir
coverage. Physical Saturn and SAROO checks are deferred.

## On-demand cart loading

The arcade fight program now reads the 2,048-byte directory and streams
only the selected stage on a miss. One CD play covers the stage. The face
store serves as a 16-sector ring until scene initialization. The SH-2
copies arriving sectors into the stage's fixed slot in expansion RAM.
The loader clears the resident bit before transfer and sets it after
validating the v5 header. A stalled stream times out after five seconds
without progress.

The T3S1 directory stores a CRC32 of the packed payload at byte 0x14.
This identifies a bake when comparing the disc directory to the cart.
Byte 0x18 holds the resident mask in RAM. A changed directory clears the
mask. A hit checks the selected stage header and skips its payload read.
All slots can coexist. The CRC identifies the image at build time.

The probe measured the same interval from the cart check through stage
availability, excluding fighter and HUD loading and VDP2 initialization.

| Emulator and stage | Whole-image setup | On-demand setup |
|---|---:|---:|
| Ymir, stage 0 | 23,713 ms | 1,272 ms |
| Ymir, stage 4 | 23,713–23,714 ms | 1,092 ms |
| Ymir, stage 8 | 23,713–23,714 ms | 1,478 ms |
| Mednafen, stage 4 | 51,537 ms | 1,515 ms |

All 12 Ymir fixed-pair runs matched the requested stage bytes against the
disc pack. Cold setup took 980–1,478 ms. VDP2 register snapshots matched
the earlier matrix and all 9,027 combined swaps began and ended in VBlank.
Mednafen stage 4 took another 74 ms for stage load and 140 ms for init.
All 617 swaps stayed in VBlank. The recording and temporary profile were
deleted. Seven host tests passed.

The full arcade disc builds with size optimization on practice and menu
code to accommodate the CD stream reader. The Master stack retains its
16 KiB reservation. The playable-disc feature check passed. Ymir showed
Gon with no cart and with 1 MiB, and reached the Paul–King fight, replay
and next round with 4 MiB. Evidence is under
`build/arcade-stage-bake-new/cache`. The timings cover emulators only.

### Same-fighter Continue

With CHARACTER CHANGE AT CONTINUE off, the original restarts the same
fight (Tekken3Remake `docs/research/code/modes.md`, Continue). The menu
handoff previously asked to present a VS screen before composing it and
panicked with SAT_ERR_INVALID_ARG. The menu now composes that screen.
The arcade edition also takes the existing in-place match reset for this
case, clearing the countdown, result wait and carried score. Character
change enabled still goes through selection.

Ymir used the full default Arcade menu flow and pressed START at field
10050 on Continue. With the menu fix alone, the cart status changed from
2 (disc load) at 3860 to 1 (cache hit) at 10554. The fight was underway
at 12300. With the in-place reset, the only load was at 3860. The timer
and round score reset by 10060, Round 1 and full health appeared by
10120, and the fight was underway at 10240. No panic was recorded.
The two traces are in `cache/continue` and `cache/resident`. The ladder
and game option tests passed.

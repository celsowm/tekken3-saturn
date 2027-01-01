# Arcade stages as VDP2 layers: plan

Phases 0–1 delivered the optional v5 packs. Phase 2 covered the 12 reachable
stages in both emulators. The mandatory-cart build now has a 12-stage Ymir
matrix and a Mednafen stage 4 run. The other 11 Mednafen runs used the
earlier disc-backed bake.
Phase 3 retained one cylinder after the capacity study. Phase 4 made a
4 MiB cart mandatory for the arcade edition. Physical A/B remains open.
See [results](ARCADE_STAGE_VDP2_RESULTS.md) for the coverage and limits.

The scope is optional arcade-derived VDP2 stage packs for Tekken 3
stages 0-12, using the user-owned Namco System 12 ROM set (`~/Downloads/tekken3`)
through the pinned `third_party/Tekken3Remake` arcade research. This is a
visual-fidelity path, not a 60 FPS optimisation. The PlayStation-derived
`STGnn.BIN` packs remain the default for the stock edition.

## What already exists

- `src/saturn/stage_vdp2.c` draws a fight stage as NBG0 (2048 x 352, 4-bit
  cells, 16 palettes) over RBG0 (512 x 256 8-bit floor bitmap). The panorama is
  baked once from the PS1 stage TMD (`scripts/build_stage_packs.py`,
  `scripts/panorama_raycast.py`) and mapped per screen line from the real
  camera and backdrop turn (`src/game/stage_backdrop.c`).
- Stage format v4 (`src/game/stage_format.h`) is head + floor palette +
  panorama palette + 512 x 256 floor + 256 x 44 two-word cell names + up to
  7680 4-bit characters. Files are 305-400 KB.
- `third_party/Tekken3Remake/tools/remake_import/arcade.py` already decodes
  the arcade stages 0-12: scene TMDs + 1024 x 1024 TIM pages (atlas),
  64 x 64 tiled sky + cell map, 10 x 10 floor descriptor + 64 x 64 tiles, and
  animated props (stages 3, 11) and fire-bowl texture cycles (6, 12).
  `arcade.json` records placement (`scene_scale` 10, `scene_height`,
  `scene_y_scale`), sky rules and floor parameters.
- The TTT Saturn reference uses the same broad shape: the 4 MB cart holds stage
  data, stage setup DMAs it into VDP2 VRAM/CRAM, and the runtime updates VDP2
  background/backdrop/colour-offset registers while VDP1 draws fighters. See
  `docs/RAM_CART_60FPS_STUDY.md`.
- The VF3 examples show the target VDP2 layout: RBG0 for the floor, NBG
  panorama/pattern-name layers for the hall and near objects, no per-frame
  stage 3D geometry (`../lib-saturn/examples/vf3_fight/`,
  `../lib-saturn/examples/vdp2_vf3_lion/`).

## Non-goals

- Do not replace the PS1 game logic, camera, collision or floor rules with the
  arcade game's rules. Stage numbering and fight behaviour stay PS1.
- Keep the stock PS1 edition playable on internal RAM. The arcade edition
  requires a working 4 MiB expansion cart.
- Do not make arcade art the default until it is qualified. A build without
  `T3_ARCADE_ROMS` or with `T3_ARCADE_STAGES=OFF` must remain byte-identical
  to the PS1 stage build.
- Do not commit arcade ROMs, converted art, screenshots or bakes. Only scripts,
  format/code changes and aggregate results in docs.

## Phase 0: measure the bake and the budget (host only)

1. Add `scripts/build_arcade_stage_packs.py` (private input: the MAME `tekken3`
   directory/zip). Reuse `arcade.py` decoders (or run its `convert_stage` into
   a temporary ignored directory) to obtain per stage: scene triangles + atlas,
   sky picture/cell map/fills, floor tile pattern and parameters, prop meshes.
   Do not reimplement the System 12 decoders.
2. Bake a candidate 2048 x 352 cylinder from the arcade scene and sky using the
   existing camera conventions (`TAN_TOP`, `ROWS_PER_TAN`, eye at 1100 units,
   scene scale 10, per-stage `scene_height` and y-scale). Handle the sky
   special cases explicitly: stage 3 gradient, stage 6 single tile, stage 5
   flipped row, skipped cells retouched as `arcade.py` does, fills/tint.
   Decide whether the sky is baked into the same cylinder or kept as a
   separate layer after comparing seam/parallax error at several cameras.
3. Bake the arcade floor into the current 512 x 256 8-bit floor bitmap from the
   10 x 10 tile pattern. Record how much of the 10 x 10 pattern repeats inside
   512 x 256 (`floor_pattern_cut`) and the colour count; if the coarse 64 x 64
   tiles lose too much of the arcade quarter-tile detail, note it as a
   follow-up rather than enlarging the bitmap now.
4. Produce contact sheets and per-stage JSON: characters/palettes, RMS
   quantisation, top/bottom opaque rows, floor colours/cut, file bytes, bake
   time. Compare against the PS1 v4 bake of the same stage.
5. Gate: every stage 0-12 bakes without error, fits 7680 characters / 16
   palettes / 256 floor colours, and the cylinder has no seam gap. If a stage
   cannot fit, stop and report which budget fails.

## Phase 1: stage format v5 and the single-layer runtime

1. Extend `src/game/stage_format.h` with version 5 for arcade-derived stages:
   same cell payload as v4 plus at least `FLOOR_TILE_UNITS` (2500 for arcade,
   1800 for v4), a source flag and reserved header words for later layer
   sections. Keep version 4 untouched and supported.
2. Update `scripts/build_stage_packs.py` (or the new builder) to emit v5, and
   keep `T3_STAGE_VERSION`/v4 validation for existing PS1 packs.
3. `src/saturn/stage_vdp2.c`:
   - accept version 5 in `t3_stage_vdp2_load` with the same head/size checks;
   - read `FLOOR_TILE_UNITS` and replace the hard-coded `1800` in the floor
     scale and midpoint phase with that value (default 1800 for v4);
   - keep the existing NBG0 cell loader, line-scroll mapping and RBG0 floor
     code path unchanged.
4. CMake: add `T3_ARCADE_ROMS` (path to the user's `tekken3` set) and
   `T3_ARCADE_STAGES` (default OFF). When ON, stages 0-12 build with the arcade
   baker; stages 13, 14 and 19 keep their PS1/current packs. No arcade ROM path
   means no change to the existing build.
5. Gate: host parser/pack tests pass; the Saturn binary links and boots; a
   frozen-camera screenshot of one stage (suggest stage 0) shows the arcade
   panorama and floor; the PS1 v4 path still renders unchanged.

## Phase 2: qualification against the control

1. Render the 12 reachable arcade stages on Ymir and Mednafen at three cameras each
   (round start, sidestep/turn, high/wide camera), with the PS1 v4 pack as the
   control. Keep only the candidate build and the control build.
2. Check gameplay/camera regression: stage load, round start, side step,
   backdrop turn, KO/replay, next round, and floor/panorama swap timing. Stage
   prepare CPU work and VDP2 layer count must not increase over v4.
3. Measure stage boot time and disc size for the reachable set. Check the disk
   budget and delete intermediate bakes by explicit list.
4. Gate: no gameplay/camera regression, no VDP2 cycle-plan rejection, load time
   acceptable, and visual inspection accepts the arcade stage (document known
   differences: no animated props/fire bowls yet, floor quarter-tile detail
   reduced, single-layer parallax).

## Phase 3: optional near layer and sky layer

Only after phase 2 is accepted. The current VRAM layout is tight: NBG0
characters occupy A0/A1 up to 240 KB, RBG0 floor B0 128 KB, NBG0 names B1
`0x68000-0x77fff`, particles/HUD use the rest of B1, and CRAM bank 7 holds all
16 NBG0 palettes. Therefore:

1. Decide the layer split from the VF3/TTT examples: e.g. NBG0 far cylinder
   (scene + sky), NBG1 near props/foreground strip with separate scroll, or a
   separate sky NBG layer using the arcade sky's native yaw scroll. Prefer the
   split that needs the fewest new characters/names and no new CRAM bank.
2. Budget study first: free VRAM bytes in A1/B1 and the cost of splitting
   CRAM bank 7 (e.g. 8 + 8 palettes) or sharing palettes. Confirm LibSaturn's
   `sat_vdp2_layers_commit` cycle planner accepts NBG0 cells + NBG1 + RBG0 with
   the chosen banks/reductions; add a host planner test before game code.
3. If the near layer fits, bake it as a second 4-bit cell layer with its own
   line scroll/zoom table and palette range; add its section to stage format
   v5 and load it through the existing 16 KiB boot buffer. If it does not fit,
   record the measurement and leave the single-layer version.
4. Optional stage extras: static bake of the carousel/helicopter at one pose,
   or animated VDP2 tile/CLUT updates for the fire bowls. Treat each as a
   separate experiment with its own gate; do not block the base plan on them.

## Phase 4: mandatory arcade cart arena (TTT-style)

The arcade edition fills the mandatory cart arena one stage at a time.

- Pack the arcade stage blobs into the 4 MB cart using the TTT pattern (cart
  base `0x22400000`, header + offsets, `TTS1`-style signature).
- Detect SAROO and select timings following `docs/RAM_CART_60FPS_STUDY.md`.
  Show the private Gon warning and stop on missing, undersized or failed RAM.
- Stage setup reads cart bytes into the existing Work RAM scratch buffer.
  The standard loader uploads the data to VDP2 VRAM and CRAM.
- Read the directory and stream only the selected stage into its slot.
  Retain completed slots across fights and invalidate them on a changed bake.
- Ship the reachable arcade stages in `CART.BIN` and retain disc packs for
  stages 13, 14 and 19. The stock build uses its original disc packs.

## Validation checklist

- Host: `ctest` stage/backdrop tests plus new v5 parser, floor-scale and
  arcade-bake unit tests; no game data in tests.
- Emulator: Ymir + Mednafen stage matrix for stages 0-12, frozen-camera
  screenshots candidate vs PS1 control, boot/load timing, VDP2 cycle plan
  diagnostics.
- Hardware/SAROO: physical stage load and visual check when the card is
  available; keep hardware A/B separate from Ymir screening.
- Disk: one candidate build and one control; delete intermediate arcade bakes
  and probe builds explicitly; `assets/imported` and `build` within the AGENTS
  budget.

## Main risks

- **Single cylinder loses depth parallax.** The arcade scene has real depth;
  one bake is still much closer than the PS1 flat box but cannot match a
  multi-layer VF3 look until phase 3.
- **Sky mapping.** The arcade sky is an infinite 2D scroll, not a box wall;
  baking it into the cylinder can drift on camera translation. Compare before
  committing; keep it as a separate layer if the error is visible.
- **Floor pattern/detail.** Per-axis units fit whole pattern periods into the
  512 x 256 bitmap. The bake uses the 64 x 64 base entries and omits the
  near-camera quarter-tile detail.
- **CRAM/VRAM for extra layers.** Bank 7 is full and A0/A1 is near full;
  phase 3 may be limited to the single-layer result.
- **Animated extras.** Props and fire-bowl texture cycles are omitted or
  frozen in the first delivery; they are separate follow-ups.
- **Data ownership.** Arcade ROMs and converted art stay under ignored paths;
  never commit or publish them.

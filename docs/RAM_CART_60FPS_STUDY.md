# 4 MiB RAM cartridge and the 60 fps target

2027-01-01 · Feasibility study · No change to release defaults

## Answer

**SAROO already provides the native 4 MiB RAM cart — and the user's
`sa2-saturn` has already used it successfully — but it cannot reach 60 fps on
this port by itself.** It adds capacity, not CPU or VDP throughput, and it is
slower than both internal Work RAM banks. The cartridge is data-only, uncached
(P2), 16 bits wide on the A-Bus, and Sega specifies about **four times the
access time of Work RAM Low** (`STN-47`, Expansion RAM Cartridge Manual v1.02).
At the current hardware cadence of 16.9 images/s, 60 images/s would require
about **3.55×** the throughput; the measured limit is compute on both SH-2s,
not storage space.

There is one bounded, worthwhile experiment: use the cartridge as cold storage
to free High WRAM for a larger local-pose cache, or back a large pose cache in
the cartridge. That can reduce the Slave's animation work, but it does not cut
the Master's renderer by 3× and therefore cannot deliver 60 images/s. Keep the
stock-RAM baseline and do not make a RAM cartridge a requirement.

## Hardware contract

Primary reference: [STN-47 Expansion Ram Cartridge Manual v1.02](https://docs.exodusemulator.com/Archives/SSDDV25/segahtml/info/hon/stn47.htm),
also summarised in `../lib-saturn/docs/RAM_EXPANSION_CARTRIDGE.md`.

| Item | Value |
| --- | --- |
| Address | P2 uncached `0x22400000..0x227FFFFF` (two 2 MiB banks for the 4 MiB / 32 Mbit cart) |
| Bus | A-Bus CS0/CS1, 16-bit, external to the SH-2 |
| Speed | Sega: "takes about 4 times as much as WORKRAM-L" |
| Code | **Prohibited** by STN-47: "Only data can be transferred to the expansion ram cartridge; it is prohibited to store program code, whether directly executed or transferred and executed." |
| Coherency | P2 is uncached; the two SH-2 caches are not coherent through the cartridge |
| Lifetime | Volatile; contents are not guaranteed after a system-clock change |
| Access | Reads: byte/word/longword/burst; writes: byte/word/longword, no burst. SCU DMA can read it, cannot write it. |

LibSaturn's `src/hal/storage/ram_cart.cpp` implements the documented
initialisation: ID check at `0x24FFFFFF` (`0x5C` = 4 MiB), word write `1` to
`0x257EFFFE`, ASR0 `0x23301FF0` (CS0 3 waits, CS1 15 waits with external wait,
16-bit), AREF `0x13`, and returns bank bases at `0x22400000` and `0x22600000`.
The allocator deliberately never treats the two banks as one contiguous
pointer.

### SAROO has the 4 MiB RAM cart built in

The SAROO occupies the cartridge slot, so a physical 4 MiB cartridge and a
SAROO cannot be used at the same time — but no physical cartridge is needed.
SAROO natively provides the 1 MiB / 4 MiB accelerator cart in its FPGA and
shared SDRAM. The local SAROO source maps the 4 MiB RAM at CS0
`0x02400000..0x027FFFFF` (P2 uncached `0x22400000..0x227FFFFF`), and its
firmware selects `CS0_RAM4M` in both `cdblock_on()` and `cdblock_off()`
(`Firm_Saturn/cdblock.c`), so the 4 MiB cart is present by default for a game
like Tekken that has no per-game RAM-cart override. `exmem_1M` / `exmem_4M`
in `saroocfg.txt` can override the selection. This makes the cold-spill /
pose-cache experiment below directly testable on the existing SAROO, with no
new hardware.

It is still A-Bus SDRAM shared with the STM32/CD side, not faster than internal
WRAM:

- The FPGA has a small 8-byte read cache for the cart (`FPGA/cachebus.v`,
  `cacheblk.v`), so repeated reads within one 8-byte block avoid an SDRAM wait,
  but writes and cache misses wait for the shared SDRAM and the programmed
  A-Bus waits still apply.
- Stock SAROO firmware uses ASR0 `0x38803880` (8 waits plus external wait) and
  patches games that switch to the official RAM-cart timing, because the stock
  FPGA cannot meet the 3-wait deadline (`Firm_Saturn/game_load.c`, `crt0.S`).
  Community FPGA/firmware work (SAROO PR #387, Nov 2026) makes the official
  3-wait timing work on tested boards, but the access is still A-Bus SDRAM.
- LibSaturn's `sat_ram_cart_init()` writes the **official** ASR0 value
  `0x23301FF0`. That path is already used successfully by the user's
  `sa2-saturn` on SAROO, so it is not an open blocker in practice. Tekken Tag
  Tournament Saturn (below) takes the more defensive route: it detects SAROO
  and selects SAROO-specific ASR0 timings before falling back to the official
  value. A tiny timing probe can confirm the behavior on other boards/firmware.

## Tekken Tag Tournament Saturn (Yaul) as a reference

`TTT_Sat_V1.4.zip` (Ardiloso, SegaXtreme) is a Windows disc builder, not a
prebuilt Saturn image; it needs the PS2 Redump ISO and the arcade
`tektagt.zip`. Its README states the game runs at 60 FPS (352x240 after V1.2)
with a **mandatory 4 MB RAM cart**, tested on real hardware with a 4 MB Action
Replay cart and on Ymir; V1.1 added experimental SAROO support and the latest
build was not tested on the author's broken-SD SAROO. The builder embeds two
about 670 KiB Yaul SH-2 programs (NTSC and PAL); their entry is `0x06004000`
with a 16 KiB stack below the code. They are not LibSaturn programs, and the
source is not included.

Static inspection of the extracted NTSC program shows how TTT uses the cart:

- **SAROO-aware cart setup.** It reads `0x25807000` and compares it with
  `0x5253` ("SR"). If SAROO is present it sets `SS_CTRL` (`0x25897004`) bit
  mask `0x3000` (CS0 4 MB), then tries SAROO-specific A-Bus timings
  `0x34403440` (4 waits + external wait) and `0x38803880` (8 waits + external
  wait). On a non-SAROO cart it writes the official `0x23301FF0` ASR0 value
  and AREF `0x13`. It tests eight 512 KiB blocks across
  `0x22400000..0x22780000` with patterns and stress checks, and shows
  distinct messages for no cart, a 1 MB cart and a non-working cart. This is
  a concrete example of why simply writing the official ASR0 value can be
  fragile on stock SAROO firmware; Tekken can adopt the same SAROO detection
  if it uses the cart.
- **Cart as a large asset arena.** The builder packs converted stage, fighter,
  move and hit-spark data into the 4 MB cart and refuses a stage or hit-spark
  set that "does not fit its space in the cartridge". The program keeps the
  cart base `0x22400000` in globals, checks a `TTS1` signature at the cart
  base, allocates/loads blobs with cart-relative offsets, and reads stage
  headers/textures and runtime stage data from the cart. Code, stack and hot
  working state remain in internal Work RAM.
- **Reuse between fights.** The V1.4 README reports keeping the player's
  team resident across fights. Heavy teams save up to 2.8 seconds between
  the win pose and the next fight, with a 0.2–0.4 second cost on the first
  fight. It also reports a roughly two-second restart on a continue with
  unchanged characters. These are the author's timings. The static analysis
  establishes the cart layout and stage transfers. The exact disc read
  schedule and placement of the retained team need a runtime trace.
- **VDP2 stages, not per-frame 3D stage geometry (static inspection).** The
  stage loader at `0x060361ac` takes the stage header at cart `+0x40`, DMAs
  stage data from the cart into VDP2 VRAM (`0x25E20000`, `0x25E62000`, ...)
  and three 256-colour palettes into CRAM (`0x25F00000`, `+0x200`, `+0x400`),
  and the runtime updates VDP2 shadow registers for `BGON`, backdrop `BKTA`,
  colour offset `COAR/COAG/COAB` and cycle patterns `CYCB0/1`; startup also
  programs `CHCTLA`, NBG0 scroll/zoom and `PRINA`. Together with the README's
  "multi-layered backgrounds", this indicates TTT's stages are VDP2 layers fed
  from the cart while VDP1 draws the 3D fighters/effects, much like the VF3
  example's RBG0 floor + NBG panoramas. This is static disassembly, not a
  runtime trace; the exact layer split is not fully decoded.
- **What it proves.** A full 3D arcade fighting game can run at 60 FPS on a
  Saturn with a 4 MB cart used as a large data store, using a lean Yaul engine
  at 352x240. It does **not** show the cart as faster CPU/stack memory, and
  the 60 FPS result also depends on TTT's converted arcade assets and engine,
  which are not in Tekken 3's renderer. For Tekken 3 the cart is still best
  used as cold/data storage (pose cache or cold spill), not as a replacement
  for internal RAM or as an execution target.

### Arcade data in Tekken3Remake

The pinned `third_party/Tekken3Remake` already documents the Namco System 12
arcade version, and the local `~/Downloads/tekken3` directory holds the 15
ROM files. Its `--arcade` converter adds the arcade's polygonal stages 0–12
(scene, sky, floor, animated props) and replaces character models for costume
slots 0–40; the game logic and disc still come from the PlayStation release.
The arcade motion decoder (`tools/research/arcade_motion.py`) is research
tooling, not wired into the remake converter. Arcade motions use 57 `s16`
channels, keyframes every 16 frames and no IK, but differ from the
PlayStation poses by 10–36 model units on average (up to 0.5–1 m on fast
frames), so they are not a bit-exact PS1 substitute.

The arcade stages should **not** be drawn as VDP1 3D on the Saturn. They map
naturally onto the same VDP2 stage technique as lib-saturn's `vf3_fight` and
`vdp2_vf3_lion` examples, which draw no stage geometry per frame:

- **Sky.** The arcade sky is already a scrolling tiled panorama (64x64 4-bit
  tiles, cell map, horizontal yaw scroll, per-stage fills/gradient), so it can
  become an NBG pattern-name layer (or be folded into the far panorama) with
  the original scroll rule.
- **Floor.** The arcade floor is the same kind of repeating 64x64 tile
  descriptor as the PlayStation floor, only with 2,500-unit tiles and
  10x10 quarter-tile entries. A reduced repeating tile or pattern can feed
  RBG0 as in the current `T3_VDP2_FLOOR` path; the full 1,280x1,280 4-bit
  pattern is too large for VDP2 VRAM, so it must be reduced to one or a few
  repeating tiles.
- **Scene.** The polygonal scene (312–1,541 primitives, TMD + 1024x1024 TIMs)
  can be baked offline, once, into a cylinder panorama like `vf3_fight`'s
  `panorama_picture()`: ray-cast the TMD from the fight camera into a
  1024x240 or 2048x168 NBG0 picture. The existing
  `scripts/panorama_raycast.py` already does this for the PlayStation TMD; it
  would need the arcade TMD/TIM layout and its 1024-row texture pages. Near
  props or a foreground strip can be a second, separately scrolled NBG1
  4bpp tile layer for parallax. Runtime cost is then the same as today's
  NBG0 line-scroll panorama plus RBG0 floor, not per-frame 3D.

This is a **visual-upgrade path**, not a 60 FPS lever: VDP2 stage cost stays
roughly where the PlayStation panorama + RBG0 floor already is, while the
Master's ~50 ms fighter/HUD renderer and the Slave tick cost are unchanged.
VDP2 VRAM is tight but workable: the current NBG0 1024x256 8-bit bitmap takes
banks A0/A1 (256 KiB), while RBG0 uses only ~14 KiB of B0/B1, leaving room for
one 4bpp NBG1 near layer. The baked stage file would be generated offline like
`PAUL.STG` (no arcade ROM or arcade runtime code on the disc). The phased
implementation plan is `docs/ARCADE_STAGE_VDP2_PLAN.md`.

Arcade character models are heavier (0–56% more triangles, typically ~15%;
Paul 1,275 against 1,081), so they are not a performance win either. The one
interesting research angle is the arcade motion stream without IK, which could
reduce pose-solver work, but it would be a separate arcade-fidelity experiment
and still would not cut the Master renderer by 3x.

## Current budget (hardware and P19C)

From `docs/PERF_PLAN_2026-12-19.md`, `docs/PERF_PLAN_2026-12-11.md`,
`docs/FRAME_TIMELINE_CONSOLE.md` and the retained P19C profile
(`assets/imported/p19-ymir-ctrl`):

| Measurement | Value |
| --- | ---: |
| Physical SAROO, STG candidate | 16.9 images/s at 95% speed (689 images, 2,319 ticks, 132 drops) |
| Mean ticks per image | 3.37 |
| Mean image interval | about 59 ms (target 16.7 ms for 60 images/s) |
| Ticks/s | about 57 (95% of 60 Hz) |
| Slave stores | 17,536 per field; 76.5% to the simulation stack; about 5.01 ms at 7.7 cycles/store |
| Master work per image | about 50 ms without DEBUG (waiting about 34 ms for the Slave in the earlier timeline) |
| Slave tick on the console | about 15–19 ms (older timeline: 17–19 ms inclusive) |
| High WRAM headroom, current P19C link | 3,280 B above the 0x3200 Master stack reserve (`__bss_end 0x060fc130`) |
| Low WRAM headroom | 1,776 B below the linker limit (`__wram_l_end 0x002ff710`, limit `0x002ffe00`) |
| Local pose cache | 4 entries; 252 hits / 2,384 misses / 2,380 evictions in the retained P19C diagnostics |
| Pose cache storage | 440 B per entry; 4-entry total 5,796 B; 128 entries needs +54,560 B; 256 needs +110,880 B |

The Ymir P19C marked rate (41.30 images/s) is a screening control only; the
real-hardware 16.9 images/s is the number that matters. On hardware the Slave
tick alone is around a field, and the Master's per-image work is roughly three
times the 16.7 ms budget of a 60 fps image.

## Why direct uses do not work

| Use | Why it does not reach 60 fps |
| --- | --- |
| Put the Slave stack, temporaries or hot state in the cart | The cart is about 4× slower than **Low** WRAM, which is already slower than High WRAM (measured Low store 13.9 cycles Master / 20.4 cycles Slave versus 3.4 / 7.6 High; Low line miss about 8× High). The Slave's 17,536 stores/field, mostly stack, are the measured bottleneck; moving them to the cart multiplies that cost. |
| Run code or overlays from the cart | STN-47 prohibits storing/executing program code. Even where a modified SAROO stress test permits it, A-Bus instruction fetch is slower than WRAM and thrashes the 4 KiB SH-2 cache. Copying code into WRAM does not make it faster than the code already there. |
| Expand VRAM, textures or the framebuffer | VDP1 and VDP2 cannot read the cartridge. Data must be copied into VRAM through the CPU or SCU DMA. VRAM/texture residency is not the measured bottleneck (VDP1 waits are rare; textures occupy about 92 KB). |
| Store fighter packs/stages/roster assets to avoid CD | Loads happen behind the VS screen, not in the fight loop. More resident assets improve load times, not fight cadence. The active pair already fits in Low WRAM. |
| Store music or voice data | CD-DA contention is about 1 image/s class in the hardware report, and ADX decoding costs CPU (about 10% in the IMA stream experiment). 4 MiB is only about 23 s of uncompressed 44.1 kHz stereo 16-bit audio, and streaming/decoding it from the cart adds A-Bus traffic instead of removing CPU work. |
| Replace the Slave private-RAM experiment | Orthogonal and opposite in effect: the SH-2's on-chip 2 KiB RAM is faster; the cart is slower than Work RAM. Private on-chip RAM targets the measured store cost; the cart targets capacity only. |

## What the cartridge can realistically buy

### 1. Cold spill to free High WRAM for a larger local-pose cache

The P19C bus profile shows several High-WRAM objects with almost no bus-line
accesses during the fight window. Safe candidates to move out first total
about **60 KiB** (all sizes in bytes):

| Object | Bytes | Bus-line accesses/field in the P19C window |
| --- | ---: | ---: |
| `g_stage_world_scratch` | 14,712 | 0 |
| `g_geometry_source_ranges` | 6,648 | 0 |
| `palette_registry` | 4,130 | 0 |
| `g_lut` | 3,072 | 0 |
| `g_tex` | 2,088 | 0 |
| `g_volume` | 2,068 | 2 |
| `g_replay_history` | 30,004 | 28 (21 writes) |
| Total | **60,654** | |

Do not blindly move `g_texture_descriptors`, `g_material_commands`,
`g_probe_tiles`, `g_effect_pool` or the renderer's hot arrays: earlier native
controls show that High WRAM placement of material programs/descriptors helps
(`docs/MATERIAL_TABLE_MEMORY.md`), and particles/effects make probe/effect
buffers hot when they run. `T3_HIGH_GEOMETRY_SCRATCH` is already effectively
High in the fighter-pack build; it does not free another target.

About 60 KiB is enough for the **128-entry local-pose cache** (+54,560 B) but
not the 256-entry cache (+110,880 B). The current 4-entry cache misses almost
every call in the retained profile (252 hits against 2,384 misses), while the
earlier qualified 128-entry experiment (`docs/LOCAL_POSE_REUSE_PERFORMANCE.md`)
improved neutral submission cadence by about 12% over disabled and improved
simulation roots by 4–18% depending on workload. The local pose miss on the
console measured about 2.44 ms per call (`docs/PERF_PLAN_2026-12-11.md`), and
the older console timeline attributed 4.5–4.9 ms per tick to LOCAL_POSE for two
fighters. A 128-entry cache could therefore recover a useful part of the
Slave tick — plausibly **10–25% of tick work**, not 3×. It also leaves the
Master renderer untouched.

A 256-entry cache would need another ~50 KiB, which means also moving cold Low
buffers (`g_faces` 33,280 B, `g_load_words` 16,384 B, both boot/stage-load
buffers) to the cart or moving risky High objects. That is a larger placement
change for a smaller expected gain; not the first experiment.

### 2. Cartridge-backed pose cache (uses the 4 MiB capacity)

A pose cache entry is 440 bytes, so 4 MiB holds about **9,500 entries** (one
2 MiB bank holds about 4,766). A lazy cache could hold all visited stream
frames of a fight without the 4-entry eviction thrash, and because the pose
result is deterministic given the stream, frame and immutable tables, a hit
only needs a copy-out of the entry.

Order-of-magnitude estimate, using STN-47's "4× Low WRAM" and the measured
Low uncached 32-bit read of 881 ns (including the loop):

- 440 B = 110 longword reads; at 4× Low uncached that is roughly **0.39 ms
  per hit** (if sequential/cart burst behaviour is not better; stock SAROO
  timing can be worse).
- Two pose lookups per tick would cost roughly 0.8 ms/tick, versus about
  2.44 ms per recomputed pose miss. If hit rate approaches 100%, that could
  remove several ms/tick from the Slave.
- It still does **not** help the Master renderer, and every hit competes for
  the A-Bus/SAROO SDRAM. A 4 MiB array also cannot be obtained as one
  contiguous LibSaturn allocation; it needs bank-aware indexing or two cache
  halves. This is a research experiment requiring hardware timing, not a
  claimed win.

There is not enough room for all precomputed local poses of a pair: the two
active fighter packs contain roughly 26k and 56k unique stream frames for
fighters 0 and 3 (about 82k frames, 36 MiB at 440 B each). Only a lazy cache
of visited frames fits in 4 MiB.

### 3. Other capacity-only uses

Caching the full roster or stage assets, replay history, or audio in the cart
only changes loading or cold storage. Freeing Low WRAM is worth little by
itself: the retained P19C profile prices all Low WRAM stalls at only about
0.39 ms/field on the Master and 0.34 ms/field on the Slave, and moving hot
buffers from High to Low would make that worse.

## What 60 fps actually requires

A 60 images/s target at 60 committed ticks/s means one tick and one complete
new image in every 16.7 ms field:

| Resource | Current hardware | 60 fps budget | Required change |
| --- | ---: | ---: | ---: |
| Image interval | about 59 ms | 16.7 ms | about 3.55× |
| Slave tick | about 15–19 ms | ≤16.7 ms with contention margin | fit one tick per field, then shrink for margin |
| Master work per image | about 50 ms | ≤16.7 ms | about 3× reduction |
| Combined CPU work per image | roughly 50 ms Master + several ticks Slave | 2 × 16.7 ms total | about 3× total compute reduction |

The work is not storage-bound:

- **Slave:** 17,536 stores/field, 76.5% stack; `sample_one`/`evaluate`, IK,
  compose, blend and skinning all execute at 1.5–2.4× Ymir's instruction cost
  because stores leave the write-through cache at about 7.7 cycles each. The
  levers are the private on-chip 2 KiB RAM, fewer/wider stores, register-based
  sampler/evaluate, assembly IK/compose/blend, and copy elimination.
- **Master:** projection, skinning, culling, sorting, command emission and
  stage preparation make up about 50 ms/image. The levers are renderer work
  reduction (compiled renderer/leaner paths, fewer faces/effects, lower
  geometry/particle load), not more RAM. Retail Virtua Fighter 2 shows a 60 fps
  target is possible with a much leaner scene (about 517 distorted-sprite quads
  plus 25 polygons, no Gouraud, both CPUs about half idle); the Tekken port's
  current scene has roughly 709 quads plus 92 sprites, Gouraud lighting,
  particles and HUD with both CPUs saturated.

If "60 fps" means only **60 committed logic ticks/s** (not 60 new images/s),
the current SAROO run is already at 95% (about 57 ticks/s). A cold-spill +
128-entry pose-cache experiment, the private on-chip RAM, and the sampler/IK
assembly work could plausibly close that last 5% and reduce dropped fields.
It would still leave the image rate near 17–20 images/s, not 60.

## Recommendation

1. **Do not make a 4 MiB RAM cartridge part of the 60 fps path.** Keep stock
   RAM as the baseline and keep the existing 20 then 30 images/s milestones.
2. SAROO already has the 4 MiB cart, and `sa2-saturn` has already exercised
   `sat_ram_cart_init()` on SAROO. Record that firmware/timing and add a small
   timing probe when convenient: verify the ID, read/write latency versus
   High/Low WRAM (including the FPGA 8-byte read cache and write path), and
   absence of corruption/timeouts. Treat the stock-firmware timing difference
   as a compatibility check for other boards/firmware, not as a blocker for
   the current SAROO setup.
3. Then try one bounded candidate against the P19C control:
   - move only verified-cold buffers (~60 KiB) into SAROO's built-in 4 MiB
     cart, with guards and a stock-RAM fallback;
   - enable the 128-entry local pose cache;
   - A/B on SAROO and record pose-cache hits/misses, tick time, images/s,
     discarded fields, pad hash and pixel/combat gates.
   Reject it if the hardware cadence gain does not exceed control variation,
   or if SAROO timing/audio/BUP interaction regresses.
4. In parallel, spend the effort where the measured budget is: private on-chip
   Slave RAM, register-based `sample_one`/`evaluate`, assembly IK/compose/blend,
   and Master renderer cuts. Those are the only plausible route to 20 → 30
   images/s and, if 60 images/s is ever attempted, the required ~3× compute
   reduction.

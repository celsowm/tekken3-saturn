# Frame timeline on the console

A measurement disc: DEBUG pages that show, on a real Saturn, when each stage of one image ran on the Master
and on the Slave, what one simulation tick costs part by part, and where each CPU spends its time. A photo
or a video of the screen is the whole result. Never a release.

## Building

Two discs, because Work RAM High holds only one of the optional pages:

```
# The timeline and the tick parts:
cmake -S . -B build/saturn -DT3_FRAME_TIMELINE=ON -DT3_SIM_PROFILE=ON -DT3_PC_SAMPLE=OFF
# or the timeline and the two profiles (where each CPU spends its time):
cmake -S . -B build/saturn -DT3_FRAME_TIMELINE=ON -DT3_SIM_PROFILE=OFF -DT3_PC_SAMPLE=ON
cmake --build build/saturn
# copy build/saturn/disc/tekken3.{cue,bin} and build/saturn/tekken3_saturn.elf out, then turn it back off:
cmake -S . -B build/saturn -DT3_FRAME_TIMELINE=OFF -DT3_SIM_PROFILE=OFF -DT3_PC_SAMPLE=OFF
cmake --build build/saturn
```

Keep the `.elf` with the disc: the profile's addresses only mean something against the program that ran.

Work RAM High has no room for it otherwise:

- With `T3_FRAME_TIMELINE` the fight program leaves the practice command lists out, so the practice menu's
  command list is empty on this disc. Tekken Ball keeps its list (`CMDLIST.BIN`).
- The full `T3_SIM_PROFILE` does not fit either, so with `T3_FRAME_TIMELINE` it builds as
  `T3_SIM_PROFILE_LITE`: inclusive time per stage, every actor together (`src/saturn/sim_profile.c`).
- The fight program keeps 268 bytes (tick parts) or 1.8 KB (profiles) above the Master stack reserve.
- The Ball program builds without the timeline and the profile.

For a look in Ymir, add `-DCMAKE_C_FLAGS=-DT3_TL_TEST_DEBUG`, which turns DEBUG on whatever the menu says.
Never use it on a disc.

## Using it

1. Turn DEBUG on in the menu's options.
2. Start a fight.

The overlay changes page every 360 fields (6 s):

| Page | Shows |
|------|-------|
| 0 | The usual report (LOOP, TICK, DROP, the rate meter) |
| 1 | The timeline |
| 2 | The tick parts (with `T3_SIM_PROFILE`) |
| 2, 3 | PC MASTER, then PC SLAVE (with `T3_PC_SAMPLE`) |

Record about a minute, so each page comes round several times. Values are averages over 60 fields and
start again at each page change. A page right after a change can show N 0.

## Page 1: TIMELINE

**Top row:** `IMG FLD` is the fields the last image covered, and `TK` the ticks it simulated.

**Bars:** the bars span 10 fields.

- **M** is the Master's phases, one colour per phase, matching the squares below.
- **S** is the Slave's spans:

  | Colour | Span |
  |--------|------|
  | Dark green | Actor preparation |
  | Light green | Ticks |
  | Cyan | Stage work |

  The Slave's time is converted onto the Master's clock by the clock handshake at boot.
- The marks underneath are field boundaries.

**Master phases, in 0.1 ms per image:**

| Phase | What runs |
|-------|-----------|
| TOP | Waiting for the VBlank |
| LOGIC | Pads, menus, sound |
| LEAD | Waiting for the Slave's leading ticks |
| MTICK | Ticks on the Master |
| PREP | Camera, stage and actors |
| FLUSH | Sort and emit |
| HUD | The game's HUD |
| LIGHT | Work done while the Slave still runs |
| JOIN | Waiting for the deferred ticks |
| POST | Stage sync and presentation bookkeeping |
| DIAG | This overlay |
| PRES | `sat_end_frame` |

**Bottom rows:**

- `IMG`: 0.1 ms per image.
- `TKx10`: ticks per image × 10.
- `FLDx10`: fields per image × 10.
- `SYNC`: the handshake's round trip in FRT ticks. 9999 means the clocks did not sync, so the S bar is not
  aligned.

**Right column, in 0.1 ms:**

| Value | Meaning |
|-------|---------|
| S PREP, S TICK, S STG | Per image |
| SOLO | Mean tick while the Master only waited (LEAD/JOIN) |
| PAR | Mean tick while the Master worked |
| SOLO N, PAR N | How many ticks each mean covers |
| ERR | Spans lost to a full lane |

PAR minus SOLO estimates what bus contention adds to a tick. It is near zero in the emulators, which do
not model contention.

## Page 2: TICK PARTS

Microseconds per tick for each simulation stage. The values are inclusive: a stage includes the stages it
calls, so they do not add up.

- `TICK` is the whole tick.
- `N` is the number of ticks measured.
- `STEP` is most of `TICK`.
- `COMPO`, `IK`, `LPOSE`, `SAMPL` and `AI` are the parts to compare.

Timing costs the Slave about two counter reads per stage. Page 2 is the only page that profiles, so the
other pages measure the game without that cost.

## Pages PC MASTER and PC SLAVE

Where each CPU spends its time, sampled about 2,300 times a second by the CPU's watchdog timer (LibSaturn
`saturn/pc_sample.h`). Cache misses and bus waits are included, so this is the console's own answer, which no
emulator gives. The samplers run on every page; each profile page starts its counts again when it comes up,
so it shows its own 6 s.

- **Top row:** `B` is the block size in bytes (512 for the Master, 256 for the Slave), `N` the samples so
  far, and `OUT` the samples outside the program's code (BIOS, or code run from elsewhere). `OUT 9999` on PC
  SLAVE means the Slave's sampler did not start.
- **Rows:** the 36 busiest blocks, busiest first, down each column. Each row is `ADDR PER C`:
  - `ADDR`: the block's address without the leading 06 (`6EA00` is 0x0606EA00);
  - `PER`: its share of the samples, per thousand;
  - `C`: a check digit, the sum of the eight digits before it modulo 16 (hex).

To read a video, type the rows into a text file, a `MASTER` or `SLAVE` line before each page's rows:

```
MASTER
6EA00 168 D
5B800 147 4
SLAVE
65400 212 4
```

Then map them to functions with the disc's `.elf`:

```
tools/pc_sample_report.py --elf tekken3_saturn.elf --rows rows.txt --blocks 20
```

A row whose check digit fails is reported and skipped. In Ymir, `--dump-wram-high` gives the whole histogram
instead: `tools/pc_sample_report.py --elf build/saturn/tekken3_saturn.elf --dump wramh.bin`.

A block can hold several small functions; the script shares a block among them by size, so read the busiest
blocks (`--blocks`) and not only the per-function totals. The Slave's idle wait (the mailbox poll in
`dual_sh2`) shows up as a busy block too: it is the time the Slave has to spare.

## Ymir reference (2026-12-05, attract fight, Paul vs King)

These are emulator numbers, not console numbers:

- **Page 1:**
  - IMG 21.8 ms, FLD 1.3, TK 1.3.
  - PREP 13.5 ms, FLUSH 3.1 ms, DIAG 2.2 ms.
  - S TICK 9.5–10.5 ms per image.
  - All ticks were PAR; LEAD was 0.
  - SYNC 5, ERR 0.
- **Page 2:** TICK 4.3–8.1 ms. IK about 1.0 ms, LPOSE 1.3–2.3 ms, SAMPL 0.5–1.0 ms, AI about 1.1 ms.

## Console result (2026-12-05, SAROO, arcade Paul vs Eddy, 160 s video)

- **Page 1:**
  - IMG 127 ms, FLD 7.6–7.8, TK 6.0. Every image runs at the catch-up cap, and DROP keeps rising.
  - Master per image: LEAD 39.4 ms + JOIN 41.0 ms of waiting (63%), PREP 21.4, LIGHT 13.4–14.0, FLUSH 5.9,
    DIAG 3.2, LOGIC 1.2, HUD 0.6.
  - Slave per image: S TICK 116.8 ms (19.5 ms per tick), so it is always busy.
  - SOLO 19.1 ms and PAR 18.8–19.8 ms are the same: bus contention with the Master is not the cost.
  - SYNC 6, ERR 0.
- **Page 2 (inclusive µs per tick):**
  - TICK 17.0–18.8 ms, STEP 16.6–18.5 ms.
  - COMPOSE 8.6–9.1 ms, LOCAL_POSE 4.5–4.9 ms, SAMPLE 1.7–2.1 ms, IK 1.9 ms, PARTS 1.5 ms, BLEND 1.3 ms,
    ROOT 1.1 ms, AI 1.2–3.2 ms, CAMERA 0.85 ms, BODIES 0.6–0.7 ms.
  - Each stage costs 2–4× its Ymir value.
- **Conclusion:** a tick costs more than a field on its own (19 ms against 16.7 ms), so no Master-side change
  can raise the rate. The Slave tick has to shrink, or be shared with the Master, which waits 80 ms per image.

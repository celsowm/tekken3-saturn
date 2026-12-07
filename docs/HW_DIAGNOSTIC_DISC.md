# Hardware diagnostic disc

A build for one player whose console fails in a way no emulator reproduces. It is never a release.

## Why

A player on a SAROO (MCU/SS 260212, FPGA 06, Japanese BIOS) showed V0.5.1 with corrupt opening movies, and a
fight with the VDP2 backdrop drawing and the camera moving, but no RBG0 floor and no VDP1 output. Mednafen, with
the US BIOS and with the Japanese BIOS v1.00, plays the same disc cleanly. So the BIOS and region are not the
cause. Two explanations remain: CD data still arrives damaged on that firmware, or the VDP1/RBG0 fails on that
console. The disc tells them apart from photographs.

## Building

```
cmake -S . -B build/saturn -DT3_HW_DIAGNOSTICS=ON
cmake --build build/saturn
# copy build/saturn/disc/tekken3.{cue,bin} out, then turn it back off:
cmake -S . -B build/saturn -DT3_HW_DIAGNOSTICS=OFF && cmake --build build/saturn
```

`T3_HW_DIAGNOSTICS` adds `src/saturn/hw_diag.c` to INTRO.BIN and puts `DIAGSUM.BIN` on the disc
(`scripts/make_disc_checksums.py`: a CRC-32 for every sector of six disc files, and the expected packet
count and signature of LSINTRO.MOV and INTRO.MOV). The disc is otherwise the full game, and
`scripts/play_mednafen.py` accepts it.

## The pages

Everything is drawn by the CPU on an NBG0 bitmap, so it stays readable when the VDP1 draws nothing.

1. **System**: the video standard and refresh rate, VBlanks counted in one second, the Master and Slave cache
   registers, and whether DIAGSUM.BIN read with a valid CRC. On the right, the VDP1 draws a red box (an
   untextured polygon) and the HUD text "VDP1 OK" (textured sprites). Both visible means the VDP1 draws; the box
   alone means textures fail; nothing means the VDP1 draws nothing.
2. **CD read test**: the six files (LSINTRO.MOV, STG08.BIN, F00.BIN, F05.BIN, MOTION.BIN, TITLEBG.BIN; 1352
   sectors) are read four ways, and every sector is compared with the table:
   - A: `sat_cd_block_read_sectors`, as the game reads;
   - B: raw, one sector per Get Then Delete Sector Data (0x63), 16-bit data port;
   - C: raw, one sector, 32-bit port, a short wait after DRDY;
   - D: raw, up to 16 sectors per 0x63, 32-bit port (the behaviour before LibSaturn 4eb0270e).

   Each line gives the time, bad sectors and bad files, and for the first bad sector its file and index,
   `SHIFT±n` when it equals a neighbouring sector (a misplaced read), and `REP seen/expected`, the 16-bit words
   equal to the word before them (a data port that did not advance).
3. **Movie reports**, one after each movie: status, packets and signature next to the expected ones, and the
   `T3_MOVIE_DIAGNOSTICS` counters. Both movies play whatever the first one did.

Then the game continues as usual, so the player can also photograph a fight.

## Reading the answers

| Result | Meaning |
| --- | --- |
| All four strategies 0 bad, movie signatures match, movies still look wrong | Data arrives; the fault is in the display (VDP2 bitmap or timing) |
| A bad, B or C clean | The library's transfer is wrong on that firmware; adopt the clean method |
| All bad, high REP | The data port repeats words: the SAROO FIFO fault, still present |
| All bad, SHIFT | Sectors arrive out of place: buffer or selector handling |
| No red box | The VDP1 draws nothing on that console: the fight fault is VDP1, not CD |

## Mednafen reference (Japanese BIOS v1.00, region JP)

NTSC 60 Hz, 61 VBlanks in one second, Master cache 01, Slave 00, DIAGSUM on the first try, red box and text
visible. Every strategy read 0/1352 bad (A 24991 ms, B 15063 ms, C 15065 ms, D 15060 ms). LSINTRO.MOV: 192
packets, 8DD78ACF; INTRO.MOV: 1950 packets, 827A2B20; both match, with no errors.

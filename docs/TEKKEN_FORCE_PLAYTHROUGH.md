# Tekken Force: played campaign evidence

**There is no valid evidence yet of a played four-level clear, the third key or the Doctor B. rescue.**

## Retracted: the 2026-12-03 runs

The `keys3-earn.pad` and `doctor-b.pad` runs in `build/force-play/final/` were recorded on a build with
temporary, uncommitted debug cheats: 999 player HP, every enemy set to zero health each frame, 30000-frame
timers, timer expiry disabled and the easy AI group. The screenshots show the 99-second clock, Doctor B. falls
without an attack press, and the pad timelines have no attack input in the boss fight. Their saves, screenshots
and logs prove nothing about the game's rules. The cheats were reverted.

## What acceptance needs

A run on a disc built from clean sources, from the normal menu, with `--pad-script` or a human on the pad and
without `--pad-bot`. Saves must come from the game itself, not from `force_save_inspect.py --set-keys`.

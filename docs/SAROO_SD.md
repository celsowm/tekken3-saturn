# SAROO SD card

The user's SAROO reads discs from an exFAT SD card (`/Volumes/Untitled` on the Mac,
volume name `Untitled`). Layout:

    SAROO/ssfirm.bin, mcuapp.bin, saroocfg.txt   firmware and config, do not touch
    SAROO/ISO/<NAME>/tekken3.cue, tekken3.bin   one folder per disc

Working folders so far: `TEKKEN3`, `TIMELINE`, `T3_TIMELINE`, `T3_TIMELINE_OS`,
`T3_PCSAMPLE`, `T3_TIMELINE_HELPER`.

## Copying a disc

1. `mkdir SAROO/ISO/<NAME>`; copy the `.cue` and `.bin`; `cmp` both.
2. Make sure the card root has `.metadata_never_index` and no `.fseventsd` or
   `.Spotlight-V100`.
3. `sync`, then `diskutil eject /Volumes/Untitled`.

## Incident, 2026-12-06

After copying `T3_TIMELINE_HELPER2` the SAROO no longer opened its menu and the
Saturn went to the CD player screen. The discs were byte-identical to the working
ones and the boot header matched; `diskutil verifyVolume disk4s1` reported the
exFAT as fine. Removing `SAROO/ISO/T3_TIMELINE_HELPER2`, `.fseventsd` and
`.Spotlight-V100` (the two were removed together, so the cause is not isolated)
restored the menu. Whether the new folder or the macOS metadata caused it is
unknown; the next copy should say.

## Checking the card

`diskutil verifyVolume disk4s1` unmounts it and runs `fsck_exfat -n` without sudo.
Remount with `diskutil mount disk4s1`.

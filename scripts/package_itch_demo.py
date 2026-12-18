#!/usr/bin/env python3
"""Create a Saturn demo ZIP from a locally built mixed-mode disc."""
import argparse
import hashlib
import json
from pathlib import Path
import zipfile

from play_mednafen import missing_features
from release_version import version

ROOT = Path(__file__).resolve().parents[1]
README = '''TEKKEN 3 {version} - SEGA SATURN FAN PORT (DEMO)

HOW TO PLAY
Open tekken3.cue in a Saturn emulator (Mednafen, Ymir...) with a compatible Saturn
BIOS, or use a Saturn disc loader. Keep tekken3.bin next to tekken3.cue. A BIOS and
emulator are not included.

WHAT IS NEW IN {version}
- NO MORE SLOWDOWN ON SPECIAL MOVES: the power glows, sparks and flames are drawn on a cheaper path (they no longer
  hide behind the fighters' bodies; the tiny impact streaks and the old stand-in cross on each hit are gone). The fighters keep their lighting.
- TEKKEN BALL FOR TWO PLAYERS: connect a second controller, press START on it at the character select, and each of you
  picks a fighter; the first to finish picks the ball. Both controllers keep their sides in the fight.
- THEATER MODE: the opening and the arcade endings, unlocked by clearing the arcade with the ten original fighters.
- KEY CONFIGURATION (OPTION MODE): thirteen actions on the Saturn pad's buttons, for each player, kept in the internal memory.
- RECORDS (OPTION MODE) opens the ranking pages; BACKUP MEMORY copies the game's records between the internal memory and a
  memory cartridge.
- TEKKEN BALL: the court's centre band and side lines are drawn behind the fighters, also in close-ups.
- PAUSE MENU: START during a round opens CANCEL, COMMAND (the move list) and RESET (back to the title).
- GAME OPTION (from OPTION MODE): DIFFICULTY LEVEL, FIGHT COUNT (1 to 5 rounds to win), ROUND TIME (20 to 60
  seconds, or INFINITY), CHARACTER CHANGE AT CONTINUE, GUARD DAMAGE, SELECT CURSOR HOLD, BGM SELECT (SILENT
  turns the music off). The settings are kept in the Saturn's internal memory.
- Not in this release yet: DISPLAY ADJUST, WINNING AVERAGE, AUTO SAVE, QUICK SELECT, BGM ARCADE, SPEAKER OUT MONO,
  and the full costume choice.
- ARCADE MODE COMPLETE: the Ogre scene before True Ogre (with its music), the ending
  captions, the ranking screen after the ending (name entry, page headers, the turning
  stage), and the unlock progression: clear the arcade to open the hidden fighters, Gon
  included, and the Start costumes (Tiger for Eddy, Panda for Kuma) with their own endings.
- COSTUMES: the button you pick a fighter with chooses the costume, as in the original.
- TEAM BATTLE MODE.
- The run records and unlocks are now saved to the Saturn's internal memory and kept
  across power-ons.

WHAT CAME IN V0.5.1
- SAROO MOVIE FIX: the movies read the disc one sector at a time.
- TEKKEN BALL: the court's side lines stay on the sand behind the fighters.

WHAT CAME IN V0.5
- LIT FIGHTERS: every fighter is now shaded with VDP1 Gouraud shading from the stage
  lighting, relit as the fighter turns, in place of the flat colours of V0.4. It is
  on by default.
- TEKKEN BALL MODE: the beach ball (BEGINNER), the gum ball (EXPERT) and the iron
  ball (GRAND MASTER), with the original's court, flames, sparks and point flash.
  START opens the pause menu: CANCEL, COMMAND, RESET and HOW TO.
- PRACTICE MODE: 1P FREESTYLE, VS CPU and COMBO TRAINING, with the training dummy
  settings, attack data, hit markers, HIT ANALYSIS (FREEZE SIGNAL) and the input
  recorder with COMBO REPLAY. START opens its menu.
- SURVIVAL and TIME ATTACK: your best results are kept in the Saturn's internal
  memory and shown on the result screen.
- Redrawn stage backdrops.
- Smoother fights: the benchmark fight runs at about 33 images per second in Mednafen with the lighting on,
  against about 29.5 in V0.4.
Still from V0.4: TEKKEN FORCE MODE (four levels, the bosses and Doctor B.).
Still from V0.3: ARCADE MODE (the ten-fight ladder with all 14 stages, CONTINUE?,
True Ogre, the endings and NEW CHALLENGER), VS MODE, the boot intro and the VS
screen.

PLAYING
Press START at the title, then pick a mode. ARCADE, TEAM BATTLE, TEKKEN FORCE, TEKKEN BALL, SURVIVAL, TIME ATTACK
and PRACTICE are one player; VS MODE is two players (connect a second controller first).
Saturn pad: D-pad moves, X/Y punches, A/B kicks, L guard, R crouch, C jump.
In OPTION MODE, UP/DOWN picks a row and LEFT/RIGHT changes it: DEBUG shows a
performance report, MUSIC turns the CD music off.
Example Mednafen keys: arrows move, A/S punch, Z/X kick, C jump, Q guard,
W crouch, Return START. Set these in your emulator.

Not in yet: the staff roll (a closing screen stands in for it).

SAVED DATA
Tekken Force's keys and high score, Doctor B., the best Survival and Time Attack
results, the arcade ranking and the unlocked fighters and costumes are saved to the Saturn's internal memory (a few free blocks; it never
formats the memory).

REAL SATURN
This build has run in emulators. On a real Saturn it is not verified: the movie
streaming (CD drive speed) and the fight speed and music are untested, and
earlier builds had speed and music problems. If you try it, please send a clip
of the intro and 30 seconds of a fight with DEBUG ON, and say which device you
used (Satiator, SAROO, Fenrir...), its firmware, your Saturn's region, whether
the movies and music played and whether it felt slow.

Unofficial fan project; not affiliated with Bandai Namco. Tekken 3 and its
characters, artwork and sounds belong to their respective owners.
See NOTICE.md and LICENSE for code and research attribution.
'''
HW_DIAGNOSTIC_README = '''TEKKEN 3 {version} - SEGA SATURN HARDWARE DIAGNOSTIC DISC

This disc is for consoles and loaders (SAROO, Satiator...) where the game shows broken movies or missing
graphics. It is the full {version} game with diagnostic pages before the intro. Please photograph every
page and send the photos with your device, its firmware version and your Saturn's region.

1. SYSTEM: the video mode, the CPU caches and a VDP1 test. A red box and "VDP1 OK" on the right should
   both be visible. Press START.
2. CD READ TEST (about 2 minutes): the same disc files are read four ways and every sector is checked.
   Press START.
3. MOVIE REPORTS: one after each opening movie.
Then the game goes on as usual: a photo of a fight helps too.

Open tekken3.cue in an emulator, or put tekken3.cue and tekken3.bin on your loader. No BIOS is included.
Unofficial fan project; not affiliated with Bandai Namco. See NOTICE.md and LICENSE.
'''


def digest(path):
    sha = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            sha.update(block)
    return sha.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, required=True)
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--hw-diagnostic', action='store_true',
                        help='package a T3_HW_DIAGNOSTICS disc (docs/HW_DIAGNOSTIC_DISC.md) with its own README')
    args = parser.parse_args()
    build, out = args.build.resolve(), args.out.resolve()
    if (ROOT / 'build').resolve() not in out.parents:
        parser.error('output must be under build/')
    if out.exists():
        parser.error('output already exists')
    cue, binary = build / 'disc/tekken3.cue', build / 'disc/tekken3.bin'
    elf = build / 'tekken3_saturn.elf'
    cue_text = cue.read_text()
    if not cue_text.startswith('FILE "tekken3.bin" BINARY\n') or 'TRACK 02 AUDIO' not in cue_text:
        parser.error('expected mixed-mode CUE pointing to tekken3.bin')
    missing = missing_features(cue)
    if missing is None or missing:
        parser.error('not the full game (scripts/play_mednafen.py would refuse it): '
                     + ('; '.join(missing) if missing else 'no staged disc root'))
    is_diagnostic = (build / 'disc/tekken3_saturn.iso_root/DIAGSUM.BIN').exists()
    if is_diagnostic != args.hw_diagnostic:
        parser.error('a T3_HW_DIAGNOSTICS disc needs --hw-diagnostic, and only it' if is_diagnostic
                     else '--hw-diagnostic, but the disc has no DIAGSUM.BIN')
    files = {'tekken3.cue': cue, 'tekken3.bin': binary, 'LICENSE': ROOT / 'LICENSE',
             'NOTICE.md': ROOT / 'NOTICE.md'}
    manifest = {'elf_sha256': digest(elf), 'files': {name: digest(path) for name, path in files.items()}}
    with zipfile.ZipFile(out, 'x', zipfile.ZIP_DEFLATED, compresslevel=6, allowZip64=True) as archive:
        archive.writestr('README.txt', (HW_DIAGNOSTIC_README if args.hw_diagnostic else README).format(version=version()))
        archive.writestr('MANIFEST.json', json.dumps(manifest, indent=2) + '\n')
        for name, path in files.items():
            archive.write(path, name)
    with zipfile.ZipFile(out) as archive:
        if archive.testzip() is not None:
            raise ValueError('ZIP verification failed')
    print(json.dumps({'path': str(out), 'sha256': digest(out), 'bytes': out.stat().st_size,
                      'manifest': manifest}, indent=2))


if __name__ == '__main__':
    main()

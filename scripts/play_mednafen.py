#!/usr/bin/env python3
"""Open a built disc in Mednafen to play it, with sound and the whole picture.

The title and select run 704 wide. With ss.correct_aspect on, Mednafen keeps
the dots where they are and cuts the picture at 660, so the last 44 dots on the
right are lost and centred art looks shifted right. Both settings are passed
for this run only.
"""
import argparse
import os
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
# What the playable game must carry. A build configured without the private inputs still boots, but
# silently drops the feature: no opening movie, the plain loading bar instead of the VS screen.
REQUIRED = {'INTRO.MOV': 'the Tekken 3 opening movie (-DT3_LOCAL_INTRO_MOVIE)',
            'VSBG0.BIN': 'the VS screen (-DT3_LOCAL_VS_RECORDS and -DT3_LOCAL_ARCADE_OVERLAY)',
            'MENU.BIN': 'the title and select menus', 'INTRO.BIN': 'the intro program',
            'TEAMHUD.BIN': 'the fight HUD and Team Battle member icons',
            'END00.MOV': 'the arcade ending movies (-DT3_LOCAL_ENDING_MOVIES, scripts/pack_ending_movies.py)',
            'FORCE.BIN': 'the Tekken Force program (-DT3_LOCAL_FORCE_LEVELS)',
            **{f'LEV{level}.BIN': f'Tekken Force level {level} (-DT3_LOCAL_FORCE_LEVELS, scripts/build_force_levels.py)'
               for level in range(1, 5)},
            **{f'F{slot}.BIN': f'Tekken Force enemy pack {slot} (-DT3_LOCAL_FORCE_LEVELS)'
               for slot in range(21, 25)},
            'BOSS.BIN': 'the Tekken Force boss table (-DT3_LOCAL_FORCE_LEVELS)',
            'BOSSPAK.BIN': 'the Tekken Force bosses (scripts/build_force_boss_packs.py)',
            'TRIG.BIN': 'the Tekken Force trigonometry table (-DT3_LOCAL_FORCE_LEVELS)',
            'TABLES.BIN': 'the Tekken Force rules tables (-DT3_LOCAL_FORCE_LEVELS)',
            'KEYS.BIN': 'the Tekken Force key art (-DT3_LOCAL_FORCE_LEVELS)',
            'FHUD.BIN': 'the Tekken Force HUD (scripts/extract_force_hud.py)',
            'LOAD.BIN': 'the Tekken Force loading screen',
            'FSFX.BIN': 'the Tekken Force sounds (-DT3_FORCE_SFX=ON with -DT3_LOCAL_SFX)',
            'BALL.BIN': 'the Tekken Ball program (-DT3_LOCAL_BALL_DATA and -DT3_LOCAL_BALL_PICTURES)',
            'STG19.BIN': "Tekken Ball's court (scripts/build_ball_stage.py)",
            'BALLSPIN.BIN': 'the Tekken Ball type selector (scripts/pack_ball_spin.py)',
            'BALLSML.BIN': 'the Tekken Ball select preview (scripts/pack_ball_spin.py)',
            'BHUD.BIN': 'the Tekken Ball HUD (scripts/extract_ball_hud.py)',
            'BSFX.BIN': 'the Tekken Ball sounds (-DT3_LOCAL_SFX)',
            'CMDLIST.BIN': 'the Tekken Ball command list (-DT3_LOCAL_PRACTICE_COMMANDS)',
            'HOWTO.BIN': "Tekken Ball's HOW TO page (scripts/pack_ball_howto.py)",
            'FIRE.BIN': 'the fire, smoke, cloud and gas flipbooks (scripts/extract_psx_fire_flipbook.py)'}


def missing_features(disc):
    """The REQUIRED files absent from the unpacked disc next to this cue, or None if it has no
    staging root. LibSaturn stages each disc in <name>.iso_root; the mixed-mode tekken3.cue is built
    from tekken3_saturn's."""
    roots = [disc.parent / f'{disc.stem}.iso_root', disc.parent / 'tekken3_saturn.iso_root']
    iso_root = next((r for r in roots if r.is_dir()), None)
    if iso_root is None:
        return None
    missing = [f'{name}: {what}' for name, what in REQUIRED.items() if not (iso_root / name).is_file()]
    # A measurement build carries the movies but its intro program does not play them.
    cache = disc.parent.parent / 'CMakeCache.txt'
    config = cache.read_text(errors='replace') if cache.is_file() else ''
    if 'T3_ARCADE_STAGES:BOOL=ON' in config and not (iso_root / 'CART.BIN').is_file():
        missing.append('CART.BIN for the 4 MiB arcade edition')
    if 'T3_TEST_SKIP_INTRO:BOOL=ON' in config:
        missing.append('the opening movies are skipped (-DT3_TEST_SKIP_INTRO=OFF)')
    return missing


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--disc', type=Path, default=ROOT/'build/roster/disc/tekken3.cue')
    p.add_argument('--mednafen', default='mednafen')
    p.add_argument('--force', action='store_true', help='play a disc even if it lacks the features')
    args = p.parse_args()
    missing = missing_features(args.disc)
    if missing and not args.force:
        sys.exit('this disc is not the full game, it lacks:\n  ' + '\n  '.join(missing)
                 + '\nreconfigure the build (scripts/print_release_configure.py) or pass --force')
    os.execvp(args.mednafen, [args.mednafen, '-sound', '1', '-ss.correct_aspect', '0', str(args.disc)])


if __name__ == '__main__':
    main()

#!/usr/bin/env python3
"""Exercise a two-member Team Battle in Ymir without recording a video.

The route selects Team Battle, gives player 1 two members, chooses a CPU team,
and leaves the fight idle. The CPU normally wins twice, causing a fighter-pack
reload followed by the result screen. Screenshots and the final handoff are
retained in --out. Timings depend on the built disc and emulator configuration.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]


def pad_script():
    events = [(0, 'NONE')]
    def tap(frame, button):
        events.extend([(frame, button), (frame + 6, 'NONE')])
    for frame in (1700, 1760, 2250): tap(frame, 'START')
    for frame in (2330, 2350): tap(frame, 'DOWN')
    tap(2380, 'START')
    tap(3300, 'DOWN')           # two members for player 1
    tap(3330, 'RIGHT')
    tap(3360, 'UP')             # player 2 is CPU; it copies the size
    tap(3390, 'START')
    tap(4300, 'A')
    tap(4330, 'RIGHT')
    tap(4360, 'A')
    return ''.join(f'{frame} {buttons}\n' for frame, buttons in sorted(events))


def two_player_script():
    """A one-member mirror, then restart the result from the second pad."""
    events = [(0, 1, 'NONE'), (0, 2, 'NONE')]
    def tap(frame, port, button):
        events.extend([(frame, port, button), (frame + 6, port, 'NONE')])
    for frame in (1700, 1760, 2250): tap(frame, 1, 'START')
    for frame in (2330, 2350): tap(frame, 1, 'DOWN')
    tap(2380, 1, 'START')
    tap(3390, 1, 'START')
    tap(4300, 1, 'A')
    tap(4450, 2, 'A')
    tap(9500, 2, 'START')
    return ''.join(f'{frame} {port} buttons={buttons}\n' for frame, port, buttons in sorted(events))


def two_player_size_script():
    """Let pad 2 choose two members, undo a pick, and restart the result."""
    events = [(0, 1, 'NONE'), (0, 2, 'NONE')]
    def tap(frame, port, button):
        events.extend([(frame, port, button), (frame + 6, port, 'NONE')])
    for frame in (1700, 1760, 2250): tap(frame, 1, 'START')
    for frame in (2330, 2350): tap(frame, 1, 'DOWN')
    tap(2380, 1, 'START')
    tap(3300, 2, 'DOWN')
    tap(3390, 1, 'START')
    tap(4300, 1, 'A')
    tap(4450, 2, 'A')
    tap(4480, 2, 'B')
    tap(4510, 2, 'A')
    tap(4540, 2, 'RIGHT')
    tap(4570, 2, 'A')
    tap(9500, 2, 'START')
    return ''.join(f'{frame} {port} buttons={buttons}\n' for frame, port, buttons in sorted(events))


def carry_script():
    """Exercise health carry with one player against a two-member team."""
    events = [(0, 1, 'NONE'), (0, 2, 'NONE')]
    def tap(frame, port, buttons, duration=6):
        events.extend([(frame, port, buttons), (frame + duration, port, 'NONE')])
    for frame in (1700, 1760, 2250): tap(frame, 1, 'START')
    for frame in (2330, 2350): tap(frame, 1, 'DOWN')
    tap(2380, 1, 'START')
    tap(3300, 1, 'DOWN')
    tap(3390, 1, 'START')
    tap(4300, 1, 'A')
    tap(4330, 1, 'RIGHT')
    tap(4360, 1, 'A')
    tap(4450, 2, 'A')
    # The second fighter attacks first; the first team then attacks throughout
    # the bouts. The sole fighter can survive with damaged health.
    for frame in range(5800, 6500, 40): tap(frame, 2, 'LEFT+A', 12)
    for frame in range(6300, 6800, 40): tap(frame, 1, 'RIGHT+A', 12)
    for frame in range(6800, 8500, 40): tap(frame, 1, 'DOWN+A', 12)
    for frame in range(6900, 8500, 120): tap(frame, 2, 'LEFT+A', 12)
    return ''.join(f'{frame} {port} buttons={buttons}\n' for frame, port, buttons in sorted(events))


def costume_script(character, costume):
    """Select an alternate costume against a one-member CPU team."""
    cells = ((7, 4, 5, 1, 6, 8, 0, 3, 2, 9, 17),
             (19, 12, 11, 13, 14, 20, 10, 16, 15, 18, 17))
    found = next(((row, col) for row in range(2) for col in range(11)
                  if cells[row][col] == character), None)
    if found is None:
        raise ValueError(f'character {character} is not selectable')
    row, column = found
    events = [(0, 'NONE')]
    def tap(frame, buttons):
        events.extend([(frame, buttons), (frame + 6, 'NONE')])
    for frame in (1700, 1760, 2250): tap(frame, 'START')
    for frame in (2330, 2350): tap(frame, 'DOWN')
    tap(2380, 'START')
    tap(3300, 'RIGHT')
    tap(3330, 'UP')
    tap(3390, 'START')
    frame = 4150
    if row:
        tap(frame, 'DOWN')
        frame += 30
    delta = (column - 6) % 11
    button = 'RIGHT' if delta <= 5 else 'LEFT'
    for _ in range(delta if delta <= 5 else 11 - delta):
        tap(frame, button)
        frame += 30
    tap(max(frame, 4500), 'C' if costume == 1 else 'Y')
    return ''.join(f'{frame} {buttons}\n' for frame, buttons in sorted(events))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build', type=Path, default=ROOT / 'build/saturn')
    parser.add_argument('--disc', type=Path, help='disc to test (default: the build\'s mixed-mode tekken3.cue)')
    parser.add_argument('--probe', type=Path, default=ROOT.parent / 'lib-saturn/harness/build-macos/probe')
    parser.add_argument('--bios', type=Path, default=ROOT / 'assets/imported/ymir/profile/roms/ipl/saturn_101a_us.bin')
    parser.add_argument('--out', type=Path, required=True)
    parser.add_argument('--backup-ram', type=Path,
                        help='file-backed internal Backup RAM image shared with later probe runs')
    parser.add_argument('--device-script', type=Path, help='two-port device timeline; otherwise use the default one-player route')
    parser.add_argument('--scenario', choices=('cpu', 'two-player', 'two-player-size', 'carry', 'costume'), default='cpu',
                        help='CPU fight, two-player mirror, damaged-health carry, or alternate costume')
    parser.add_argument('--character', type=int, default=5, help='selectable character ID for the costume scenario')
    parser.add_argument('--costume', type=int, choices=(1, 2), default=1,
                        help='alternate costume for the costume scenario')
    parser.add_argument('--frames', type=int, default=15000)
    parser.add_argument('--diagnostics', action='store_true', help='dump and decode the fight diagnostics at the final field')
    parser.add_argument('--shots', type=int, nargs='*', default=[3100, 4000, 6500, 9800, 13500])
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    pad = args.out / 'team.pad'
    pad.write_text(costume_script(args.character, args.costume) if args.scenario == 'costume' else pad_script())
    symbols = subprocess.check_output(['sh2eb-elf-nm', '-S', str(args.build / 'tekken3_saturn.elf')], text=True)
    match = re.search(r'^([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+\w\s+_g_team_handoff$', symbols, re.M)
    if not match: raise SystemExit('fight ELF has no team handoff symbol')
    address, size = (int(value, 16) for value in match.groups())
    disc = args.disc or args.build / 'disc/tekken3.cue'
    cmd = [str(args.probe), '--iso', str(disc), '--bin', str(args.build / 'tekken3_saturn.app.bin'),
           '--bios', str(args.bios), '--frames', str(args.frames), '--out', str(args.out / 'run.json'),
           '--dump-mem', f'{address:#x}:{size}:{args.out / "team-state.bin"}']
    if args.backup_ram:
        args.backup_ram.parent.mkdir(parents=True, exist_ok=True)
        cmd += ['--backup-ram', str(args.backup_ram)]
    if args.diagnostics:
        match = re.search(r'^([0-9a-fA-F]+)\s+([0-9a-fA-F]+)\s+\w\s+_g_t3_diagnostics$', symbols, re.M)
        if not match:
            raise SystemExit('fight ELF has no diagnostics symbol')
        diag_address, diag_size = (int(value, 16) for value in match.groups())
        cmd += ['--dump-mem', f'{diag_address:#x}:{diag_size}:{args.out / "diagnostics.bin"}']
    if args.device_script or args.scenario in ('two-player', 'two-player-size', 'carry'):
        device = args.device_script or args.out / f'{args.scenario}.devices'
        if not args.device_script:
            scenario = {'two-player': two_player_script, 'two-player-size': two_player_size_script,
                        'carry': carry_script}
            device.write_text(scenario[args.scenario]())
        cmd += ['--port-device', '1:pad', '--port-device', '2:pad', '--device-script', str(device)]
    else:
        cmd += ['--pad-script', str(pad)]
    for frame in args.shots:
        if frame < args.frames: cmd += ['--screenshot', f'{frame}:{args.out / f"{frame}.png"}']
    with (args.out / 'probe.log').open('w') as log:
        subprocess.run(cmd, stdout=log, stderr=subprocess.STDOUT, check=True)
    if args.diagnostics:
        from saturn_probe import IncompleteSnapshotError, decode
        try:
            decoded = decode((args.out / 'diagnostics.bin').read_bytes())
        except (ValueError, IncompleteSnapshotError) as exc:
            raise SystemExit(f'fight diagnostics unavailable at final field: {exc}') from exc
        (args.out / 'diagnostics.json').write_text(json.dumps(decoded, indent=2) + '\n')
    print(args.out)


if __name__ == '__main__':
    main()

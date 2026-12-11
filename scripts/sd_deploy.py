#!/usr/bin/env python3
"""Copy the built disc to the SAROO card and eject it, always into the same folder.

    scripts/sd_deploy.py            card already inserted
    scripts/sd_deploy.py --wait     start first, insert the card whenever convenient

A macOS notification says when the card can be taken out (or that it must be ejected by hand).
"""
import argparse
import hashlib
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FILES = ('tekken3.bin', 'tekken3.cue')


def find_card() -> Path | None:
    for volume in Path('/Volumes').iterdir():
        if (volume / 'SAROO' / 'ISO').is_dir():
            return volume
    return None


def digest(path: Path) -> str:
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def notify(text: str) -> None:
    print(text, flush=True)
    subprocess.run(['osascript', '-e', f'display notification "{text}" with title "Tekken 3 SD" sound name "Glass"'],
                   check=False)


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('--build', type=Path, default=ROOT / 'build' / 'saturn' / 'disc')
    p.add_argument('--folder', default='TEKKEN3', help='folder under SAROO/ISO (default: %(default)s)')
    p.add_argument('--wait', action='store_true', help='wait for the card to be inserted')
    p.add_argument('--no-eject', action='store_true', help='leave the card mounted (another disc follows)')
    a = p.parse_args()

    sources = [a.build / name for name in FILES]
    missing = [str(s) for s in sources if not s.is_file()]
    if missing:
        sys.exit('not built: ' + ', '.join(missing))

    card = find_card()
    if card is None and not a.wait:
        sys.exit('no SAROO card mounted (use --wait)')
    while card is None:
        time.sleep(2)
        card = find_card()

    target = card / 'SAROO' / 'ISO' / a.folder
    target.mkdir(exist_ok=True)
    changed = [s for s in sources if not (target / s.name).is_file() or digest(s) != digest(target / s.name)]
    for source in changed:
        print(f'copying {source.name}', flush=True)
        shutil.copyfile(source, target / source.name)
    # No macOS metadata on the card (docs/SAROO_SD.md): the SAROO fell to the CD player screen with it.
    (card / '.metadata_never_index').touch()
    for name in ('.fseventsd', '.Spotlight-V100'):
        shutil.rmtree(card / name, ignore_errors=True)
    subprocess.run(['sync'], check=True)
    # Unmounting flushes the card; the comparison reads what was written (macOS may serve it from cache).
    bad = [s.name for s in changed if digest(s) != digest(target / s.name)]
    if bad:
        notify('ERRO: copia diferente em ' + ', '.join(bad))
        return 1
    if a.no_eject:
        print(f'{a.folder} gravado e conferido; o cartao continua montado.', flush=True)
        return 0
    for _ in range(5):
        if subprocess.run(['diskutil', 'eject', str(card)], capture_output=True).returncode == 0:
            notify(f'{a.folder} gravado. Pode tirar o cartao.')
            return 0
        time.sleep(3)
    notify(f'{a.folder} gravado, mas o macOS nao ejetou: ejete pelo Finder.')
    return 2


if __name__ == '__main__':
    sys.exit(main())

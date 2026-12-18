#!/usr/bin/env python3
"""Put a new release block on top of an itch description: the old "New in ..." sections stay below it.

    scripts/itch_add_release.py CURRENT.html BLOCK.html OUT.html --version RC2

CURRENT is the editor's HTML (scripts/safari_tab.sh js 'document.querySelector(".redactor-layer").innerHTML'), BLOCK the new
section. The first sentence's version name is replaced and the block goes before the first "New in" paragraph.
"""
import argparse
import re
from pathlib import Path


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('current', type=Path)
    p.add_argument('block', type=Path)
    p.add_argument('out', type=Path)
    p.add_argument('--version', required=True)
    args = p.parse_args()
    html = args.current.read_text()
    html, count = re.subn(r'Tekken 3 Saturn \w+ is a Sega Saturn', f'Tekken 3 Saturn {args.version} is a Sega Saturn', html, count=1)
    assert count == 1, 'no "Tekken 3 Saturn <version> is a Sega Saturn" sentence'
    marker = '<p><strong>New in '
    assert marker in html, 'no "New in" section to go above'
    html = html.replace(marker, args.block.read_text().rstrip() + '\n\n' + marker, 1)
    args.out.write_text(html)


if __name__ == '__main__':
    main()

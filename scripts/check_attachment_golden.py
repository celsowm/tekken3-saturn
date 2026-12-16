#!/usr/bin/env python3
"""Run the costume attachments' dynamics against the original routine.

Generates random cases in the pinned research harness (the original code run on a CPU emulator,
tools/research/attachment_cases.py), then feeds them to tests/test_psx_attachment.c. Needs the
harness's venv (third_party/Tekken3Remake/work/venv), the Japan Rev.1 executable it extracted and
real pose tables (assets/imported/allchars-demo/pose-tables). Writes a case file into --out, a
new folder that this script deletes afterwards. Required Notice: Copyright (c) 2026 n0madic
(PolyForm Noncommercial 1.0.0).
"""
import argparse
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
REMAKE = ROOT / 'third_party/Tekken3Remake'


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out', type=Path, required=True, help='new scratch folder')
    p.add_argument('--cases', type=int, default=1500)
    p.add_argument('--tables', type=Path, default=ROOT / 'assets/imported/allchars-demo/pose-tables')
    p.add_argument('--include', type=Path, help='LibSaturn include directory', default=Path.home() / 'dev/saturn-prefix/include')
    args = p.parse_args()
    args.out = args.out.resolve()
    args.out.mkdir(parents=True)
    try:
        cases = args.out / 'attachments.bin'
        subprocess.run([str(REMAKE / 'work/venv/bin/python'), '-c',
                        f'import attachment_cases;open({str(cases)!r},"wb").write(attachment_cases.generate({args.cases}))'],
                       cwd=REMAKE / 'tools/research', check=True)
        runner = args.out / 'runner'
        sources = [ROOT / 'tests/test_psx_attachment.c'] + [ROOT / f'src/game/{n}.c' for n in
                   ('psx_attachment', 'psx_blend_math', 'psx_pose', 'psx_ground')]
        subprocess.run(['cc', '-O1', '-Wall', '-Wextra', f'-I{ROOT / "src/game"}', f'-I{ROOT / "src"}',
                        f'-I{args.include}', *map(str, sources), '-o', str(runner)], check=True)
        result = subprocess.run([str(runner), str(cases), str(args.tables), str(REMAKE / 'work/jp_rev1/exe.bin')])
        sys.exit(result.returncode)
    finally:
        shutil.rmtree(args.out, ignore_errors=True)


if __name__ == '__main__':
    main()

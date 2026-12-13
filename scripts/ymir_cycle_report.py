#!/usr/bin/env python3
"""Top functions by execution cycles for one CPU, from a Ymir probe run with --debug-profile.

    scripts/ymir_cycle_report.py build/master-run --fields 1200 --cpu master --top 25
"""
import argparse
import bisect
import csv
import subprocess
from collections import defaultdict
from pathlib import Path

NM = Path.home() / 'dev/saturn-tools/bin/sh2eb-elf-nm'
FIELD_MS = 1000 / 59.94


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('run', type=Path)
    p.add_argument('--fields', type=int, required=True)
    p.add_argument('--cpu', default='master')
    p.add_argument('--top', type=int, default=25)
    a = p.parse_args()
    syms = sorted((int(l.split()[0], 16), l.split()[2]) for l in
                  subprocess.check_output([str(NM), '-n', str(a.run / 'profile.elf')], text=True).splitlines()
                  if len(l.split()) == 3 and l.split()[1] in 'tTwW')
    starts = [s[0] for s in syms]
    cyc, ins = defaultdict(int), defaultdict(int)
    for r in csv.DictReader(open(a.run / 'debug.pc.csv')):
        if r['cpu'] != a.cpu:
            continue
        pc = int(r['pc']) & 0x07FFFFFF
        i = bisect.bisect_right(starts, pc) - 1
        name = syms[i][1] if i >= 0 else '?'
        cyc[name] += int(r['execution_cycles'])
        ins[name] += int(r['instructions'])
    total = sum(cyc.values())
    print(f'{a.cpu}: {total / a.fields:.0f} cycles a field')
    print(f'  {"cyc/fld":>9} {"%":>5} {"ins/fld":>9}  function')
    for n, c in sorted(cyc.items(), key=lambda kv: -kv[1])[:a.top]:
        print(f'  {c / a.fields:9.0f} {100 * c / total:5.1f} {ins[n] / a.fields:9.0f}  {n[:70]}')


if __name__ == '__main__':
    main()

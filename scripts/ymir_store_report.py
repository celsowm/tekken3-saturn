#!/usr/bin/env python3
"""Who stores, and where, per CPU, from a Ymir probe run with --debug-profile.

Every store leaves the SH-2 for the bus (the cache is write-through). On the console a store costs
3.4 cycles on the Master and about 7.7 on the Slave (docs/PERF_PLAN_2026-12-11.md, trips 4 and 5),
so a CPU's store count prices a large part of its time.

Two tables per CPU:
  - by function: store instructions executed (debug.pc.csv counts every instruction, crossed with the
    ELF's disassembly), split into register pushes (@-r15), stack slots (@(n,r15)) and other stores
    (through any other pointer, which may also point into the stack);
  - by data object: the bus writes per 16-byte line (debug.lines.csv) mapped to ELF symbols.

    scripts/ymir_store_report.py build/storebus-run --fields 1200
"""
import argparse
import bisect
import csv
import re
import subprocess
from collections import defaultdict
from pathlib import Path

TOOLS = Path.home() / 'dev/saturn-tools/bin'
CYCLE_NS = 37.1
STORE_CYCLES = {'master': 3.4, 'slave': 7.7}


def disassembly(elf):
    out = subprocess.check_output([str(TOOLS / 'sh2eb-elf-objdump'), '-d', '--no-show-raw-insn', str(elf)],
                                  text=True)
    ins, fn, cur = {}, {}, '?'
    for line in out.splitlines():
        m = re.match(r'^([0-9a-f]+) <(.+)>:', line)
        if m:
            cur = m.group(2)
            continue
        m = re.match(r'^\s*([0-9a-f]+):\s+(\S+)\s*([^!]*)', line)
        if m:
            a = int(m.group(1), 16)
            ins[a] = (m.group(2), m.group(3).strip())
            fn[a] = cur
    return ins, fn


def store_kind(op, args):
    if not op.startswith(('mov', 'sts.l', 'stc.l')) or ',' not in args:
        return None
    src, dst = args.split(',', 1)
    if '@' in src or '@' not in dst:
        return None
    if '@-r15' in dst:
        return 'push'
    return 'stack' if re.search(r'r15\)?$', dst) else 'other'


def objects(elf):
    out = subprocess.check_output([str(TOOLS / 'sh2eb-elf-nm'), '-n', '-S', '-C', str(elf)], text=True)
    objs = []
    for line in out.splitlines():
        p = line.split(None, 3)
        if len(p) == 4 and p[2] in 'bBdDrR':
            objs.append((int(p[0], 16), int(p[1], 16), p[3]))
    objs.sort()
    return objs


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('run', type=Path, help='saturn_probe --out directory (debug.*.csv, profile.elf)')
    p.add_argument('--fields', type=int, required=True, help='fields traced (--trace-frames)')
    p.add_argument('--top', type=int, default=25)
    args = p.parse_args()
    elf = args.run / 'profile.elf'
    ins, fn = disassembly(elf)
    per_fn = defaultdict(lambda: defaultdict(lambda: defaultdict(int)))
    with open(args.run / 'debug.pc.csv') as f:
        for row in csv.DictReader(f):
            a = int(row['pc']) & 0x07FFFFFF
            if a in ins:
                k = store_kind(*ins[a])
                if k:
                    per_fn[row['cpu']][fn[a]][k] += int(row['instructions'])
    objs = objects(elf)
    starts = [o[0] for o in objs]
    per_obj = defaultdict(lambda: defaultdict(int))
    with open(args.run / 'debug.lines.csv') as f:
        for row in csv.DictReader(f):
            if int(row['kind']) & 3 != 3:
                continue
            a = int(row['line']) & 0x07FFFFFF
            i = bisect.bisect_right(starts, a) - 1
            name = objs[i][2] if i >= 0 and a < objs[i][0] + objs[i][1] else f'?{a & ~0xFFF:#x}'
            per_obj[row['cpu']][name] += int(row['count'])
    F = args.fields
    for cpu in ('slave', 'master'):
        ms = STORE_CYCLES[cpu] * CYCLE_NS / 1e6
        fns = per_fn[cpu]
        total = sum(sum(d.values()) for d in fns.values())
        print(f'== {cpu.upper()}: {total / F:.0f} stores per field, about {total / F * ms:.2f} ms on the console '
              f'at {STORE_CYCLES[cpu]} cycles each')
        print(f'   {"push":>6} {"stack":>6} {"other":>6} {"ms":>6}  function')
        for name, d in sorted(fns.items(), key=lambda kv: -sum(kv[1].values()))[:args.top]:
            n = sum(d.values())
            print(f'   {d["push"] / F:6.0f} {d["stack"] / F:6.0f} {d["other"] / F:6.0f} {n / F * ms:6.3f}  {name[:70]}')
        objs_cpu = per_obj[cpu]
        writes = sum(objs_cpu.values())
        print(f'   bus writes by object ({writes / F:.0f} per field):')
        for name, n in sorted(objs_cpu.items(), key=lambda kv: -kv[1])[:12]:
            print(f'   {n / F:6.0f} {100 * n / writes:5.1f}%  {name[:70]}')
        print()


if __name__ == '__main__':
    main()

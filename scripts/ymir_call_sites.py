#!/usr/bin/env python3
"""Call sites of a function, with how often each ran, from a Ymir probe run with --debug-profile.

GCC calls through a register loaded from the literal pool (mov.l @(n,pc),rN ... jsr @rN); objdump
names the loaded address in a comment. Each jsr after such a load is a call site; its count is the
jsr's instruction count in debug.pc.csv. A constant size in r6 (memcpy's third argument) is shown
when the call site sets it with an immediate or a literal.

    scripts/ymir_call_sites.py build/storebus-run --fields 1200 memcpy saturn_copy_halfwords
"""
import argparse
import csv
import re
import subprocess
from collections import defaultdict
from pathlib import Path

TOOLS = Path.home() / 'dev/saturn-tools/bin'


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('run', type=Path)
    p.add_argument('--fields', type=int, required=True)
    p.add_argument('callee', nargs='+')
    args = p.parse_args()
    counts = defaultdict(lambda: defaultdict(int))
    with open(args.run / 'debug.pc.csv') as f:
        for row in csv.DictReader(f):
            counts[row['cpu']][int(row['pc']) & 0x07FFFFFF] += int(row['instructions'])
    out = subprocess.check_output([str(TOOLS / 'sh2eb-elf-objdump'), '-d', '--no-show-raw-insn',
                                   str(args.run / 'profile.elf')], text=True)
    fn, reg_target, r6 = '?', {}, None
    sites = []
    for line in out.splitlines():
        m = re.match(r'^[0-9a-f]+ <_?(.+)>:', line)
        if m:
            fn, reg_target, r6 = m.group(1), {}, None
            continue
        m = re.match(r'^\s*([0-9a-f]+):\s+(\S+)\s*([^!]*)!?\s*(.*)$', line)
        if not m:
            continue
        a, op, operands, note = int(m.group(1), 16), m.group(2), m.group(3).strip(), m.group(4)
        dst = operands.split(',')[-1].strip() if ',' in operands else None
        named = re.search(r'<_?([^>+]+)>', note)
        if op == 'mov.l' and dst and named:
            reg_target[dst] = named.group(1)
        if dst == 'r6':
            imm = re.match(r'#(-?\d+)$', operands.split(',')[0])
            lit = re.match(r'([0-9a-f]+)$', note.strip()) if '@(' in operands and 'pc' in operands or '<' in operands else None
            r6 = int(imm.group(1)) if imm else int(lit.group(1), 16) if lit else None
        if op in ('jsr', 'jmp'):
            target = reg_target.get(operands.strip('@'))
            if target in args.callee:
                sites.append((a, fn, target, r6))
    for cpu in ('slave', 'master'):
        rows = [(counts[cpu][a] / args.fields, fn, t, size, a) for a, fn, t, size in sites if counts[cpu][a]]
        if not rows:
            continue
        print(f'== {cpu.upper()} (calls per field, size in r6 when constant)')
        for n, fn, t, size, a in sorted(rows, key=lambda r: (-r[0], r[4])):
            print(f'   {n:7.2f}  {size if size is not None else "?":>5}  {t:<22} {fn[:60]} @{a:#x}')


if __name__ == '__main__':
    main()

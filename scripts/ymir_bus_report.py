#!/usr/bin/env python3
"""Who touches Low and High WRAM, per function, from a Ymir probe bus count.

Reads PREFIX.bus.csv (cpu, pc, region, kind, count) that the LibSaturn harness writes with
--debug-profile (saturn_probe.py --debug-profile), maps each PC to its ELF function, and prices
every access with the costs measured on the console by the bench disc's memory page
(docs/REAL_HARDWARE.md, "Results on the SAROO"). The counts are exact for the emulated run;
the prices are the hardware's extra cost over a cache hit, so the totals estimate stall time.

    scripts/ymir_bus_report.py build/lowbus-rc1/debug.bus.csv build/lowbus-rc1/profile.elf --fields 60
"""
import argparse
import bisect
import csv
import subprocess
from collections import defaultdict
from pathlib import Path

NM = Path.home() / 'dev/saturn-tools/bin/sh2eb-elf-nm'
REGIONS = ('LOW', 'HIGH', 'OTHER')
KINDS = ('hit', 'miss', 'through', 'write')
# Extra ns over a cache hit, measured on the SAROO (2026-12-10). OTHER is not priced.
PRICE = {('LOW', 'miss'): 2118, ('HIGH', 'miss'): 269, ('LOW', 'through'): 533, ('HIGH', 'through'): 269,
         ('LOW', 'write'): 230, ('HIGH', 'write'): 0}


def functions(elf):
    out = subprocess.check_output([str(NM), '-n', '-C', str(elf)], text=True)
    starts, names = [], []
    for line in out.splitlines():
        parts = line.split(None, 2)
        if len(parts) == 3 and parts[1] in 'tTwW':
            starts.append(int(parts[0], 16))
            names.append(parts[2])
    return starts, names


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('bus', type=Path)
    p.add_argument('elf', type=Path)
    p.add_argument('--fields', type=int, required=True, help='fields traced (--trace-frames)')
    p.add_argument('--top', type=int, default=20)
    p.add_argument('--lines', type=Path, help='PREFIX.lines.csv: also rank data objects (Low hot, High cold)')
    p.add_argument('--code', action='store_true', help='also rank functions by instruction line fills')
    args = p.parse_args()
    starts, names = functions(args.elf)

    def name(pc):
        i = bisect.bisect_right(starts, pc & 0x07FFFFFF) - 1   # the cache-through alias runs the same code
        return names[i] if i >= 0 else '?'

    totals = defaultdict(lambda: defaultdict(int))        # cpu -> (region, kind, fetch) -> count
    per_fn = defaultdict(lambda: defaultdict(lambda: defaultdict(int)))  # cpu -> fn -> (region, kind, fetch)
    with open(args.bus) as f:
        for row in csv.DictReader(f):
            cpu = row['cpu']
            kind = int(row['kind'])
            key = (REGIONS[int(row['region'])], KINDS[kind & 3], bool(kind & 4))
            n = int(row['count'])
            totals[cpu][key] += n
            per_fn[cpu][name(int(row['pc']))][key] += n

    def cost(counts):
        return sum(n * PRICE.get((r, k), 0) for (r, k, _), n in counts.items())

    for cpu in ('master', 'slave'):
        t = totals[cpu]
        print(f'== {cpu.upper()}: per field (of {args.fields})')
        for fetch in (False, True):
            for r in REGIONS:
                row = [t[(r, k, fetch)] / args.fields for k in KINDS]
                if any(row):
                    print(f'   {"code" if fetch else "data"} {r:5} ' +
                          '  '.join(f'{k} {v:9.0f}' for k, v in zip(KINDS, row)))
        print(f'   estimated stall: {cost(t) / args.fields / 1e6:.2f} ms per field '
              f'(Low {sum(n * PRICE.get((r, k), 0) for (r, k, _), n in t.items() if r == "LOW") / args.fields / 1e6:.2f})')
        ranked = sorted(per_fn[cpu].items(), key=lambda kv: -cost(kv[1]))
        print(f'   {"ms/field":>8} {"Low miss":>9} {"Low thru":>9} {"Low wr":>8} {"Hi miss":>8}  function')
        for fn, c in ranked[:args.top]:
            def g(r, k):
                return (c[(r, k, False)] + c[(r, k, True)]) / args.fields
            print(f'   {cost(c) / args.fields / 1e6:8.3f} {g("LOW", "miss"):9.0f} {g("LOW", "through"):9.0f} '
                  f'{g("LOW", "write"):8.0f} {g("HIGH", "miss"):8.0f}  {fn[:90]}')
        print()
    if args.code:
        code_report(args, per_fn, starts, names)
    if args.lines:
        data_report(args)


def code_report(args, per_fn, starts, names):
    """Instruction line fills per function: what to group so the hot code stops evicting itself."""
    sizes = {names[i]: starts[i + 1] - starts[i] for i in range(len(starts) - 1)}
    for cpu in ('master', 'slave'):
        fills = {fn: sum(n for (r, k, fetch), n in c.items() if fetch and k == 'miss') for fn, c in per_fn[cpu].items()}
        hits = {fn: sum(n for (r, k, fetch), n in c.items() if fetch and k == 'hit') for fn, c in per_fn[cpu].items()}
        total = sum(fills.values())
        print(f'== {cpu.upper()} code line fills: {total / args.fields:.0f} per field')
        print(f'   {"fills/fld":>9} {"share":>6} {"cum":>6} {"hit%":>6} {"bytes":>6}  function')
        cum = 0
        for fn, n in sorted(fills.items(), key=lambda kv: -kv[1])[:args.top]:
            cum += n
            rate = 100 * hits[fn] / max(1, hits[fn] + n)
            print(f'   {n / args.fields:9.0f} {100 * n / total:5.1f}% {100 * cum / total:5.1f}% {rate:5.1f}% '
                  f'{sizes.get(fn, 0):6}  {fn[:80]}')
        print()


def data_report(args):
    """Per data symbol: who is hot in Low WRAM, and which large High WRAM objects are cold."""
    out = subprocess.check_output([str(NM), '-n', '-S', '-C', str(args.elf)], text=True)
    objects = []
    for line in out.splitlines():
        parts = line.split(None, 3)
        if len(parts) == 4 and parts[2] in 'bBdDrR':
            start, size = int(parts[0], 16), int(parts[1], 16)
            if size >= 64 and (start & 0x07F00000) in (0x00200000, 0x06000000):
                objects.append((start, size, parts[3]))
    objects.sort()
    starts = [o[0] for o in objects]
    use = defaultdict(lambda: defaultdict(int))   # symbol index -> (cpu, kind) -> count
    with open(args.lines) as f:
        for row in csv.DictReader(f):
            line = int(row['line'])
            i = bisect.bisect_right(starts, line) - 1
            if i >= 0 and line < objects[i][0] + objects[i][1]:
                use[i][(row['cpu'], KINDS[int(row['kind']) & 3])] += int(row['count'])

    def price(i):
        region = 'LOW' if objects[i][0] & 0x07F00000 == 0x00200000 else 'HIGH'
        return sum(n * PRICE.get((region, k), 0) for (_, k), n in use[i].items()) / args.fields / 1e6

    def counts(i):
        u = use[i]
        return ' '.join(f'{c[0].upper()}:{"/".join(f"{u[(c, k)] / args.fields:.0f}" for k in KINDS)}'
                        for c in ('master', 'slave'))

    print('== LOW WRAM objects by estimated stall (ms per field); per CPU hit/miss/through/write per field')
    low = [i for i in range(len(objects)) if objects[i][0] & 0x07F00000 == 0x00200000]
    for i in sorted(low, key=lambda i: -price(i))[:args.top]:
        print(f'   {price(i):6.3f}  {objects[i][1]:7}  {objects[i][2][:40]:40} {counts(i)}')
    print('\n== HIGH WRAM objects of 2 KB or more, fewest accesses per field first')
    high = [i for i in range(len(objects)) if objects[i][0] & 0x07F00000 == 0x06000000 and objects[i][1] >= 2048]
    for i in sorted(high, key=lambda i: sum(use[i].values()))[:args.top * 2]:
        print(f'   {sum(use[i].values()) / args.fields:8.0f}  {objects[i][1]:7}  {objects[i][2][:40]:40} {counts(i)}')


if __name__ == '__main__':
    main()

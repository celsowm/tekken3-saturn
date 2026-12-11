#!/usr/bin/env python3
"""Map LibSaturn PC-sampling profiles (saturn/pc_sample.h) to functions.

Two sources:

  --dump WRAMH.BIN   A Work RAM High dump (Ymir probe --dump-wram-high). Reads
                     both samplers (g_t3_pc_master, g_t3_pc_slave) in full.
  --rows FILE        Rows read off the console's PC MASTER / PC SLAVE pages, one
                     per line: "ADDR PER CHK" (e.g. "1A3C0 087 7"). Lines
                     starting with "MASTER" or "SLAVE" switch the CPU (the block
                     size follows it: 512 and 256 bytes, or the size given after
                     it, as "MASTER 16" for the bench disc's 16B pages). The
                     check digit is verified, so a misread row is reported, not
                     mapped.

Each block is shared out among the functions it overlaps, in proportion to the
bytes of each in the block (a sample's address within a block is unknown). The
per-function totals are therefore approximate where small functions share a
block with a hot loop: read them with --blocks, which shows each busy block and
everything in it.

Example:
  tools/pc_sample_report.py --elf build/saturn/tekken3_saturn.elf --dump wramh.bin
"""
import argparse
import bisect
import collections
import struct
import subprocess
import sys

WRAM_H = 0x06000000
CACHE_THROUGH = 0x20000000
SHIFT = {"MASTER": 9, "SLAVE": 8}
SAMPLER = {"MASTER": "_g_t3_pc_master", "SLAVE": "_g_t3_pc_slave"}


def symbols(elf, nm):
    def table(demangle):
        flags = ["-S", "--defined-only"] + (["-C"] if demangle else [])
        return subprocess.run([nm] + flags + [elf], check=True, capture_output=True, text=True).stdout.splitlines()
    funcs, data = [], {}
    for line in table(False):   # the link names, to find the samplers
        parts = line.split()
        if len(parts) >= 3:
            data[parts[-1]] = int(parts[0], 16)
    for line in table(True):    # readable names, to report
        parts = line.split(maxsplit=3)
        if len(parts) == 4 and parts[2] in "tT":
            addr, size = int(parts[0], 16), int(parts[1], 16)
            if size:
                funcs.append((addr, addr + size, parts[3]))
    funcs.sort()
    return funcs, data


def share(funcs, starts, base, size):
    """{function: fraction of the block [base, base+size)}."""
    end = base + size
    out = collections.Counter()
    i = max(bisect.bisect_right(starts, base) - 1, 0)
    covered = 0
    while i < len(funcs) and funcs[i][0] < end:
        a, b, name = funcs[i]
        overlap = min(b, end) - max(a, base)
        if overlap > 0:
            out[name] += overlap
            covered += overlap
        i += 1
    if covered < size:
        out["(no symbol)"] += size - covered
    return {k: v / size for k, v in out.items()}


def from_dump(path, data):
    ram = open(path, "rb").read()

    def word(addr):
        off = (addr & ~CACHE_THROUGH) - WRAM_H
        return struct.unpack(">I", ram[off:off + 4])[0]

    result = {}
    for cpu, sym in SAMPLER.items():
        if sym not in data:
            sys.exit(f"{sym} not in the ELF: was it built with T3_PC_SAMPLE?")
        s = data[sym]
        blocks, base, _limit, shift = word(s), word(s + 4), word(s + 8), word(s + 12)
        total, outside, count = word(s + 16), word(s + 20), word(s + 28)
        off = (blocks & ~CACHE_THROUGH) - WRAM_H
        hist = struct.unpack(f">{count}H", ram[off:off + 2 * count])
        rows = [(base + (i << shift), h * 1000.0 / total) for i, h in enumerate(hist) if h] if total else []
        result[cpu] = (1 << shift, total, outside, rows)
    return result


def from_rows(path):
    result, cpu, bad = {}, None, 0
    for n, line in enumerate(open(path), 1):
        text = line.strip().upper()
        if not text or text.startswith("#"):
            continue
        words = text.split()
        if words[0] in SHIFT:
            cpu = words[0]
            size = int(words[1]) if len(words) > 1 else 1 << SHIFT[cpu]
            if cpu in result and result[cpu][0] != size:
                sys.exit(f"{path}:{n}: {cpu} given twice with different block sizes")
            result.setdefault(cpu, (size, None, None, []))
            continue
        if cpu is None:
            sys.exit(f"{path}:{n}: a MASTER or SLAVE line must come first")
        try:
            addr, per, check = text.split()
            digits = [int(c, 16) for c in addr] + [int(c) for c in per]
            ok = len(addr) == 5 and len(per) == 3 and sum(digits) % 16 == int(check, 16)
        except ValueError:
            ok = False
        if not ok:
            print(f"{path}:{n}: check failed, skipped: {line.rstrip()}", file=sys.stderr)
            bad += 1
            continue
        result[cpu][3].append((0x06000000 | int(addr, 16), float(per)))
    if bad:
        print(f"{bad} row(s) skipped", file=sys.stderr)
    return result


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--elf", required=True)
    src = ap.add_mutually_exclusive_group(required=True)
    src.add_argument("--dump")
    src.add_argument("--rows")
    ap.add_argument("--top", type=int, default=25, help="functions per CPU (default 25)")
    ap.add_argument("--blocks", type=int, default=0, help="also list the busiest N blocks")
    ap.add_argument("--nm", default="sh2eb-elf-nm")
    args = ap.parse_args()

    funcs, data = symbols(args.elf, args.nm)
    starts = [f[0] for f in funcs]
    profiles = from_dump(args.dump, data) if args.dump else from_rows(args.rows)

    for cpu, (size, total, outside, rows) in profiles.items():
        head = f"== {cpu}: {size}-byte blocks"
        if total is not None:
            head += f", {total} samples, {outside} outside the code"
        print(head)
        per_func = collections.Counter()
        for addr, per in rows:
            for name, frac in share(funcs, starts, addr, size).items():
                per_func[name] += per * frac
        shown = sum(per for _, per in rows)
        print(f"   {'per mille':>9}  function   (rows cover {shown:.0f} per mille)")
        for name, per in per_func.most_common(args.top):
            print(f"   {per:9.1f}  {name.lstrip('_')}")
        if args.blocks:
            print("   busiest blocks:")
            for addr, per in sorted(rows, key=lambda r: -r[1])[:args.blocks]:
                names = sorted(share(funcs, starts, addr, size).items(), key=lambda kv: -kv[1])
                print(f"   {addr:08X} {per:6.1f}  " + ", ".join(f"{n.lstrip('_')} {f:.0%}" for n, f in names[:3]))
        print()


if __name__ == "__main__":
    main()

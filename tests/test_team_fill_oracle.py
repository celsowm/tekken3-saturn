#!/usr/bin/env python3
"""Compare CPU team selection to the upstream port verified against MIPS."""
from pathlib import Path
import random
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root / 'third_party/Tekken3Remake/tools/research'))
import screens_sim as original
from fight_sim import Ram

rng = random.Random(20261122)
cases, expected = [], []
for _ in range(300):
    seed = rng.getrandbits(32)
    size = rng.randrange(1, 9)
    unlocked = rng.choice([0x3ff, 0x1fffff, 0x3ff | rng.getrandbits(21)])
    opponent, opcost, costume = rng.randrange(21), rng.randrange(2), rng.randrange(2)
    met = [rng.randrange(8) for _ in range(21)]
    ram = Ram(bytearray(0x200000))
    team, other = 0x801f7e00, 0x801f7e10
    ram.put(original.LCG2, 'I', seed)
    ram.put(0x800982d0, 'I', unlocked)
    for i, value in enumerate(met): ram.put(original.TEAM_MET + 2*i, 'H', value)
    ram.put(team+10, 'B', 0)
    ram.put(team+11, 'B', costume)
    ram.put(team+12, 'B', size)
    ram.put(other, 'B', opponent*4+opcost)
    ram.put(other+10, 'B', 1)
    original.team_fill(ram, 0, team, other)
    cases.append(' '.join(map(str, [seed,size,unlocked,opponent,opcost,costume,*met])))
    expected.append([ram.u32(original.LCG2), *[ram.u8(team+i) for i in range(size)],
                     *[ram.u16(original.TEAM_MET+2*i) for i in range(21)]])
result = subprocess.run([sys.argv[1]], input='\n'.join(cases)+'\n', text=True,
                        capture_output=True, check=True)
actual = [[int(x) for x in line.split()] for line in result.stdout.splitlines()]
if actual != expected:
    for i, (a, b) in enumerate(zip(actual, expected)):
        if a != b: raise AssertionError(f'case {i}: input={cases[i]} got={a} expected={b}')
    raise AssertionError(f'row count {len(actual)} != {len(expected)}')
print(f'{len(actual)} team fill cases matched the verified reference')

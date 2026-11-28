#!/usr/bin/env python3
"""Extract the combat sound effects the Saturn build plays from the USA executable.

Reads VAB 0 (the combat bank in SLUS_004.02: VH at 0x16050, body at 0xC3E6C),
resolves selected sound IDs through the USA executable's sound table, decodes
the PS-ADPCM samples and writes one private blob plus a table: `psx_sfx.bin` is
8-bit signed PCM, `psx_sfx.tsv` has `name request vag rate offset samples` per
sound. Sound codes, playback rate and
the ADPCM rule follow third_party/Tekken3Remake/docs/research/{code/sound.md,
formats/vab-banks.md} (PolyForm Noncommercial; rules re-implemented here, see
NOTICE.md). The output is retail data: keep it under assets/imported/.
"""
import argparse
import hashlib
import struct
from pathlib import Path

VH, VB, VAB_BYTES = 0x16050, 0xC3E6C, 252880
# name -> fighter sound request (low 12 bits index the sound table)
SOUNDS = {
    'swing': 0x604A,        # id 0x4A, one frame before an attack's active window
    'guard_hand': 0x704D,   # blocked hit from joints below 12
    'guard_foot': 0x704E,   # blocked hit from joint 12 and up
    'hit': 0x7081,          # id 0x81, clean-hit impact
}
# Codes FighterSounds requests (psx_fighter_sounds.c): impacts by joint, landing
# and air sounds and the other effect tones seen in live Paul-Law runs.
for _code in (0x7041, 0x7042, 0x7043, 0x7044, 0x7045, 0x7046, 0x7047, 0x7048, 0x7059, 0x7064, 0x6049, 0x104F, 0x1051, 0x1053, 0x1054, 0x1057, 0x105A, 0x7056):
    SOUNDS['fx_%04x' % _code] = _code
# The system bank (VAB 1, VH at 0x17270, body at 0x10081c): the round announcer.
SYS_VH, SYS_VB, SYS_BYTES = 0x17270, 0x10081C, 103552
ANNOUNCER = {
    'ann_round': 0x3B,
    'ann_final': 0x3A,
    'ann_one': 0x34,
    'ann_two': 0x35,
    'ann_three': 0x36,
    'ann_fight': 0x3C,
}
FILTERS = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))
# Tekken Force's level runner plays raw sound codes (bits 14-15: the VAB, 4-5: program, 0-3: tone): the tally line
# (FUN_800B4A1C), the key and final-stage lines, the item pickup and its LIFE UP!, the rescue and the 5..1 countdown.
FORCE_SOUNDS = {
    'tally': 0x4C6C, 'key': 0x4CEB, 'pickup': 0x4E6A, 'lifeup': 0x87C0, 'rescue': 0x50F4,
    'count5': 0x8694, 'count4': 0x8693, 'count3': 0x8652, 'count2': 0x8711, 'count1': 0x86D0,
}
# Tekken Ball's ball plays raw sound codes too (SoundPlayFighter(0, code, 0), modes.md/tekken_ball.gd; all in VAB 0): the serve,
# the reset, the bounce, the touch, the set, the spike and the charged ball, the guarded charge, the weak charged ball.
BALL_SOUNDS = {
    'serve': 0x4CE8, 'reset': 0x4CE9, 'bounce': 0x4E6E, 'touch': 0x704E, 'set': 0x7082, 'spike': 0x4DAF,
    'guarded': 0x7043, 'weak': 0x4E6D,
}
# The arcade run's CONTINUE? and GAME OVER (modes.md, Match flow): system sounds 0x16 (the prompt), 5-12 (digit n=1..8 plays
# 4+n, FUN_800502D8), 0x17 (game over) and the raw code 0x4CC0 (START continues). Key bank 3, raw codes.
ARCADE_SOUNDS = {
    'cont_prompt': 0x8685, 'game_over': 0x86C6, 'cont_start': 0x4CC0,
}
USA_EXE_SHA256 = 'fbda8b68e5799dbef4af39a161783bc670c15b0aa0e87dce65e210717da19b8c'
# g_soundTable at USA 0x80097050, mapped from Rev.1 0x80097474.
SOUND_TABLE_OFFSET, SOUND_TABLE_COUNT = 0x87850, 212


def effect_code(exe, request):
    """Resolve FighterSoundById's low 12-bit ID to a VAB 0 sound code."""
    index = request & 0xfff
    if not request >> 12 or index >= SOUND_TABLE_COUNT:
        raise ValueError('invalid fighter sound request')
    code = struct.unpack_from('<H', exe, SOUND_TABLE_OFFSET + index * 2)[0]
    if code >> 14 != 1:
        raise ValueError('fighter sound request does not select VAB 0')
    return code


def system_code(exe, index):
    if not 0 <= index < SOUND_TABLE_COUNT:
        raise ValueError('invalid system sound ID')
    code = struct.unpack_from('<H', exe, SOUND_TABLE_OFFSET + index * 2)[0]
    if code >> 14 != 2:
        raise ValueError('system sound ID does not select VAB 1')
    return code


def decode(frames):
    """PS-ADPCM frames -> 16-bit samples; the zero lead-in and IRQ end block are dropped."""
    prev = older = 0
    out = []
    for i in range(0, len(frames), 16):
        f = frames[i:i + 16]
        shift, flt, flag = f[0] & 15, f[0] >> 4, f[1]
        if flag == 7 or (f[1] == 0x07 and f[2:] == b'\x77' * 14):
            break
        c1, c2 = FILTERS[min(flt, 4)]
        for byte in f[2:]:
            for nib in (byte & 15, byte >> 4):
                r = nib - 16 if nib >= 8 else nib
                v = (r << 12) >> shift
                t = prev * c1 + older * c2
                v += int(t / 64)
                older, prev = prev, v
                out.append(max(-32768, min(32767, v)))
    return out[28:]


def rate(center, shift, key):
    n = key - (center - 60) + ((shift >> 3) >> 4)
    pitch = int(4096 * 2 ** (((n % 12) * 16 + ((shift >> 3) & 15)) / 192))
    octave = 5 - n // 12
    pitch = pitch >> octave if octave >= 0 else pitch << -octave
    return 44100 * pitch // 4096


def vab_sound(vh, body, code):
    """Decode the tone `code` selects (program bits 4-5, tone bits 0-3) from a VAB."""
    programs, vags = vh[0x12], struct.unpack_from('<H', vh, 0x16)[0]
    sizes = struct.unpack_from('<256H', vh, 0x820 + programs * 0x200)
    starts = [0]
    for size in sizes[1:vags]:
        starts.append(starts[-1] + (size << 3))
    prog, tone = (code >> 4) & 3, code & 15
    slot = vh[0x820 + prog * 0x200 + tone * 32:][:32]
    vag = struct.unpack_from('<H', slot, 22)[0]
    samples = decode(body[starts[vag - 1]:starts[vag - 1] + (sizes[vag] << 3)])
    return vag, rate(slot[4], slot[5], 60 + tone), samples


def voice_codes(d, char):
    """The fighter's own sound codes: (attack shouts, damage voices, a KO voice: category 2, as FighterSounds draws 0x4nnn) from g_charVoices."""
    off = lambda a: a - 0x80010000 + 0x800
    p0, p1, p2 = struct.unpack_from('<III', d, 0xB554 + 24 * char)
    counts = struct.unpack_from('<4h', d, off(p0))
    codes = struct.unpack_from('<%dH' % sum(counts), d, off(p0) + 8)
    lists, at = [], 0
    for n in counts:
        lists.append(codes[at:at + n])
        at += n
    resolve = lambda voice: lists[(voice >> 12) - 2][voice & 0xFFF]
    shouts_n = struct.unpack_from('<h', d, off(p1))[0]
    shouts = struct.unpack_from('<%dH' % shouts_n, d, off(p1) + 2)
    light, heavy = struct.unpack_from('<2h', d, off(p2))
    damage = struct.unpack_from('<%dH' % (light + heavy), d, off(p2) + 4)
    unique = lambda seq: list(dict.fromkeys(resolve(v) for v in seq))
    return unique(shouts), unique(damage), list(dict.fromkeys(lists[2]))


def all_voice_codes(d, char):
    """Every distinct sound code in the four g_charVoices lists of a character."""
    off = lambda a: a - 0x80010000 + 0x800
    p0 = struct.unpack_from('<I', d, 0xB554 + 24 * char)[0]
    counts = struct.unpack_from('<4h', d, off(p0))
    return list(dict.fromkeys(struct.unpack_from('<%dH' % sum(counts), d, off(p0) + 8)))


def arc_member(arc, index):
    offset, size = struct.unpack_from('<II', arc, 4 + 8 * index)
    return arc[offset:offset + size]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--exe', type=Path, default=Path('assets/imported/tekken3-usa/SLUS_004.02'))
    p.add_argument('--out', type=Path, default=Path('assets/imported/tekken3-usa/sfx'))
    p.add_argument('--voice', action='append', default=[], metavar='SLOT:CHAR:VH:ARC',
                   help='a fighter slot\'s character id, voice header (BNS 72+4n) and ARC (73+4n); '
                        'adds f<slot>_shout0/1 and f<slot>_hurt0..2')
    p.add_argument('--generated', type=Path,
                   help='also write SFX.BIN and t3_local_sfx.h (the Saturn build\'s inputs) here')
    p.add_argument('--with-force', action='store_true',
                   help='also add Tekken Force\'s runner sounds (key bank 3) to SFX.BIN: the Force disc\'s file')
    p.add_argument('--with-arcade', action='store_true',
                   help='also add the arcade run\'s CONTINUE? and GAME OVER sounds (raw codes, key bank 3) to SFX.BIN')
    p.add_argument('--with-ball', action='store_true',
                   help='also add Tekken Ball\'s ball sounds (raw codes, key bank 3) to SFX.BIN: the Ball program\'s file')
    p.add_argument('--force', action='store_true',
                   help='only Tekken Force\'s runner sounds, written as FORCESFX.BIN and t3_local_force_sfx.h (T3_FORCE_SFX_*)')
    args = p.parse_args()
    d = args.exe.read_bytes()
    if hashlib.sha256(d).hexdigest() != USA_EXE_SHA256:
        raise SystemExit('unsupported USA executable')
    vh = d[VH:VH + 0x1220]
    if vh[:4] != b'pBAV' or struct.unpack_from('<I', vh, 12)[0] != VAB_BYTES:
        raise SystemExit('not the USA VAB 0')
    if args.force:
        sys_len = 0x820 + d[SYS_VH + 0x12] * 0x200 + 0x200
        banks = {1: (vh, d[VB:VB + VAB_BYTES - 0x1220]), 2: (d[SYS_VH:SYS_VH + sys_len], d[SYS_VB:SYS_VB + SYS_BYTES - sys_len])}
        jobs = [(name, *banks[code >> 14], code, 3, 0, code) for name, code in FORCE_SOUNDS.items()]
        return write(args, jobs, 'FORCESFX.BIN', 't3_local_force_sfx.h', 'T3_LOCAL_FORCE_SFX_H', 'T3_FORCE_SFX')
    # key kinds match the match's sound requests: 0 effect (VAB 0), 1 system, 2 voice
    jobs = [(name, vh, d[VB:VB + VAB_BYTES - 0x1220], request, 0, 0,
             effect_code(d, request)) for name, request in SOUNDS.items()]
    sys_vh_len = 0x820 + d[SYS_VH + 0x12] * 0x200 + 0x200
    sys_vh = d[SYS_VH:SYS_VH + sys_vh_len]
    if sys_vh[:4] != b'pBAV' or struct.unpack_from('<I', sys_vh, 12)[0] != SYS_BYTES:
        raise SystemExit('not the USA VAB 1')
    jobs += [(name, sys_vh, d[SYS_VB:SYS_VB + SYS_BYTES - sys_vh_len], request, 1, 0,
              system_code(d, request)) for name, request in ANNOUNCER.items()]
    for spec in args.voice:
        slot, char, vh_path, arc_path = spec.split(':', 3)
        char_vh, body = Path(vh_path).read_bytes(), arc_member(Path(arc_path).read_bytes(), 2)
        shouts, hurts, kos = voice_codes(d, int(char))
        jobs += [(f'f{slot}_shout{i}', char_vh, body, c, 2, int(slot), c) for i, c in enumerate(shouts)]
        jobs += [(f'f{slot}_hurt{i}', char_vh, body, c, 2, int(slot), c) for i, c in enumerate(hurts)]
        jobs += [(f'f{slot}_ko{i}', char_vh, body, c, 2, int(slot), c) for i, c in enumerate(kos)]
        named = set(shouts) | set(hurts) | set(kos)
        jobs += [(f'f{slot}_v{c:04x}', char_vh, body, c, 2, int(slot), c)
                 for c in all_voice_codes(d, int(char)) if c not in named]
    if args.with_force:
        banks = {1: (vh, d[VB:VB + VAB_BYTES - 0x1220]), 2: (sys_vh, d[SYS_VB:SYS_VB + SYS_BYTES - sys_vh_len])}
        jobs += [(name, *banks[code >> 14], code, 3, 0, code) for name, code in FORCE_SOUNDS.items()]
    if args.with_arcade:
        banks = {1: (vh, d[VB:VB + VAB_BYTES - 0x1220]), 2: (sys_vh, d[SYS_VB:SYS_VB + SYS_BYTES - sys_vh_len])}
        jobs += [(name, *banks[code >> 14], code, 3, 0, code) for name, code in ARCADE_SOUNDS.items()]
    if args.with_ball:
        jobs += [('ball_' + name, vh, d[VB:VB + VAB_BYTES - 0x1220], code, 3, 0, code) for name, code in BALL_SOUNDS.items()]
    return write(args, jobs, 'SFX.BIN', 't3_local_sfx.h', 'T3_LOCAL_SFX_H', 'T3_SFX')


def write(args, jobs, bin_name, header_name, guard, prefix):
    pcm, rows = bytearray(), []
    for name, job_vh, body, code, bank, slot, tone_code in jobs:
        vag, hz, samples = vab_sound(job_vh, body, tone_code)
        data = bytes((v >> 8) & 255 for v in samples)
        same = [r for r in rows if r[5] == len(data) and r[3] == hz and bytes(pcm[r[4]:r[4] + r[5]]) == data]
        if same:                    # identical sound (in any key bank): share the bytes; the loader makes one Sound RAM copy
            rows.append((name, code, vag, hz, same[0][4], len(samples), bank, slot))
            continue
        while len(pcm) & 3:
            pcm.append(0)
        rows.append((name, code, vag, hz, len(pcm), len(samples), bank, slot))
        pcm += data
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / ('psx_force_sfx' if prefix == 'T3_FORCE_SFX' else 'psx_sfx')).with_suffix('.bin').write_bytes(pcm)
    (args.out / ('psx_force_sfx' if prefix == 'T3_FORCE_SFX' else 'psx_sfx')).with_suffix('.tsv').write_text(''.join('\t'.join(map(str, r)) + '\n' for r in rows))
    if args.generated:
        args.generated.mkdir(parents=True, exist_ok=True)
        (args.generated / bin_name).write_bytes(pcm)
        lines = [f'#ifndef {guard}', f'#define {guard}',
                 f'#define {prefix}_FILE_BYTES {len(pcm)}u', f'#define {prefix}_COUNT {len(rows)}u',
                 f'#define {prefix}_MAX_SAMPLES {max(r[5] for r in rows)}u']
        lines += [f'#define {prefix}_{r[0].upper()} {i}u' for i, r in enumerate(rows)]
        lines += [f'#define {prefix}_TABLE \\'] + [f'    {{{r[4]}u,{r[5]}u,{r[3]}u}}, \\' for r in rows]
        lines[-1] = lines[-1].rstrip(' \\')
        lines += [f'#define {prefix}_KEY_TABLE \\'] + [f'    {{{r[6]}u,{r[7]}u,0x{r[1]:04X}u}}, \\' for r in rows]
        lines[-1] = lines[-1].rstrip(' \\')
        (args.generated / header_name).write_text('\n'.join(lines + ['#endif', '']))
    for r in rows:
        print(*r)

if __name__ == '__main__':
    main()

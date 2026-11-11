#!/usr/bin/env python3
"""prof_report.py <samples.prof> <program> <lib-functions.txt> [--top N]

Where GLTron's timedemo spends its time, from a PC-sample file written with
GLTronProfile=<file> (amiga/prof_amiga.c, RadeonGL's pcprof sampler).

Unlike RadeonGL's tools/profile.py this reads the library's symbols from a
function list ("offset name" per line, offsets from the start of the code
hunk -- RadeonGL build/map-0.11/minigl-0.11-functions.txt has globals AND
statics of the released 0.11), so static functions get their own names.
The program's symbols come from m68k-amigaos-nm on the unstripped binary.

File: 'PROF', anchor_lib (the library's glTexCoord2f hook), anchor_prog
(the program's main), count, then per sample the task state and N
longwords at its saved stack pointer; the PC is the slot (nearly) always
inside known code with the most distinct values.
"""
import argparse
import bisect
import collections
import os
import struct
import subprocess

NM = os.environ.get('GCC_NM', os.path.expanduser('~/amiga-arm/bin/m68k-amigaos-nm'))


def prog_symbols(path):
    out = subprocess.run([NM, '-n', path], capture_output=True, text=True).stdout
    syms = []
    for line in out.splitlines():
        p = line.split()
        if len(p) == 3 and p[1] in 'tT':
            syms.append((int(p[0], 16), p[2]))
    syms.sort()
    return syms


def lib_symbols(path):
    syms = []
    for line in open(path):
        if line.startswith('#') or not line.strip():
            continue
        off, name = line.split()[:2]
        syms.append((int(off, 16), name))
    syms.sort()
    return syms


def lookup(syms, off):
    i = bisect.bisect_right([s[0] for s in syms], off) - 1
    return syms[i][1] if i >= 0 else '?'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('samples')
    ap.add_argument('prog')
    ap.add_argument('libfuncs')
    ap.add_argument('--top', type=int, default=40)
    ap.add_argument('--libsize', type=lambda x: int(x, 0), default=0x29130)
    a = ap.parse_args()

    data = open(a.samples, 'rb').read()
    magic, hook, mainaddr, n = struct.unpack('>4I', data[:16])
    assert magic == 0x50524f46, 'not a profile file'
    rec = (len(data) - 16) // (4 * n)
    samples = [struct.unpack('>%dI' % rec, data[16 + i * rec * 4:16 + (i + 1) * rec * 4])
               for i in range(n)]

    lsyms = lib_symbols(a.libfuncs)
    psyms = prog_symbols(a.prog)
    loff = dict((nm, o) for o, nm in lsyms)
    poff = dict((nm, o) for o, nm in psyms)
    hookname = [k for k in loff if k.endswith('Hook_GLTexCoord2f')][0]
    lbase = hook - loff[hookname]
    pbase = mainaddr - poff['_main']
    psize = psyms[-1][0] + 0x100

    def where(pc):
        if lbase <= pc < lbase + a.libsize:
            return 'lib', lookup(lsyms, pc - lbase)
        if pbase <= pc < pbase + psize:
            return 'prog', lookup(psyms, pc - pbase)
        return None

    running = [s for s in samples if s[0] != 4]
    best = None
    for slot in range(1, rec):
        vals = [s[slot] for s in running]
        known = sum(1 for v in vals if where(v))
        distinct = len(set(vals))
        if known >= 0.8 * len(vals):
            if best is None or distinct > best[1]:
                best = (slot, distinct, known)
    slot = best[0]
    cnt = collections.Counter()
    side = collections.Counter()
    for s in running:
        w = where(s[slot])
        if w is None:
            cnt[('other', 'outside (OS, ROM, other code)')] += 1
            side['other'] += 1
        else:
            cnt[w] += 1
            side[w[0]] += 1
    tot = len(running)
    print('%d samples, PC slot %d; library %.1f%%, program %.1f%%, other %.1f%%'
          % (tot, slot, 100.0 * side['lib'] / tot, 100.0 * side['prog'] / tot,
             100.0 * side['other'] / tot))
    for (kind, name), c in cnt.most_common(a.top):
        print('  %5.1f%% %6d  %-5s %s' % (100.0 * c / tot, c, kind, name))


if __name__ == '__main__':
    main()

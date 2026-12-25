#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: the 32-bit set (dist/brick/armhf.tar.xz): every library in it is
32-bit ARM and finds what it needs in the set, what ports ask for is there,
each package has its license, and the two 64-bit helpers are 64-bit.

  tools/armhf-check.py ARMHF.tar.xz PACKAGES32.txt ports-ask-for-32.txt"""
import os, re, struct, sys, tarfile

A = 'usr/lib/arm-linux-gnueabihf/'


def elf32(b):
    """machine, hard float, what it needs, its name"""
    if b[:5] != b'\x7fELF\x01':
        return None
    mach, = struct.unpack_from('<H', b, 18)
    flags, = struct.unpack_from('<I', b, 36)
    ph, = struct.unpack_from('<I', b, 28)
    size, n = struct.unpack_from('<HH', b, 42)
    loads, dyn = [], None
    for i in range(n):
        t, off, va, _, fsz = struct.unpack_from('<5I', b, ph + i * size)
        if t == 1:
            loads.append((va, off, fsz))
        elif t == 2:
            dyn = (off, fsz)
    d = [struct.unpack_from('<iI', b, dyn[0] + i) for i in range(0, dyn[1], 8)] if dyn else []
    tab = next((v for t, v in d if t == 5), 0)
    base = next((tab - va + off for va, off, s in loads if va <= tab < va + s), 0)
    s = lambda o: b[base + o:b.index(b'\0', base + o)].decode()
    return mach, flags & 0x400, [s(v) for t, v in d if t == 1], next((s(v) for t, v in d if t == 14), None)


def main():
    bad, have, needs, lic, links = [], set(), {}, set(), {}
    with tarfile.open(sys.argv[1]) as t:
        for m in t:
            b = os.path.basename(m.name)
            if m.name.startswith('Licenses/'):
                lic.add(b)
            elif m.issym():
                links[b] = m.linkname
            elif m.isfile() and (m.name.startswith(A) or m.name == 'lib/ld-linux-armhf.so.3'):
                e = elf32(t.extractfile(m).read())
                if not e or e[0] != 40 or not e[1]:
                    bad.append('%s is not a 32-bit ARM, hard-float library' % m.name)
                    continue
                have.add(b)
                needs[b] = e[2]
                if e[3] and e[3] != b:
                    bad.append('%s calls itself %s' % (b, e[3]))
            elif m.name.startswith('usr/lib/chaos-ports/') and m.isfile():
                h = t.extractfile(m).read(20)
                have.add(b)
                if h[4] != 2 or struct.unpack_from('<H', h, 18)[0] != 183 or not m.mode & 0o111:
                    bad.append('%s is not a 64-bit ARM program' % m.name)
            elif m.isfile() and m.name != 'usr/share/alsa32/alsa.conf':
                bad.append('%s: what is it for?' % m.name)
    for b in links:
        if links[b] not in have:
            bad.append('%s points at nothing' % b)
    for b in sorted(needs):
        bad += ['%s needs %s, which nothing has' % (b, x) for x in needs[b] if x not in have]
    for x in ('gl32', 'snd32', 'libchaos-gl32.so', 'libasound_module_pcm_chaos32.so', 'libSDL2-2.0.so.0'):
        if x not in have:
            bad.append('no ' + x)
    for l in open(sys.argv[2]):
        f = l.split()
        if l.startswith('#') or not f or f[4] == '-':
            continue
        if f[0] + '.txt' not in lic:
            bad.append('no license for ' + f[0])
        bad += ['%s: %s is listed and not there' % (f[0], x) for x in f[4].split(',') if x not in have]
    n = 0
    for l in open(sys.argv[3]):
        if l.startswith('#') or not l.strip():
            continue
        n += 1
        if l.split()[0] not in have:
            bad.append('ports ask for %s, which nothing has' % l.split()[0])
    for b in bad:
        print('armhf: ' + b)
    if bad:
        return 1
    print('armhf: ok (%d libraries, %d the ports ask for)' % (len(needs), n))
    return 0


sys.exit(main())

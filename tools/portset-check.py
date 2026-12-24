#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: the libraries every port can count on (dist/brick/portset.tar.xz),
against the system they stand on.

  tools/portset-check.py PORTSET.tar.xz PORTLIBS.tar.xz ROOT [NEEDS.txt]

ROOT is a Brick's root, or a file of its libraries' names. Fails if one of the
set is a library the root or the port libraries have already (/usr/lib would
hold two), if one needs a library that none of them has, if a package's
license is missing, or if one is there that must never be. With NEEDS.txt,
what the catalog's ports asked for (tools/ports-survey.py), each is there.

What broke: half of PulseAudio was in the set without the two libraries that
half needs, and nothing said so until real ports were loaded with it: about
sixty that worked would have stopped (2026-12-23, before any release).
"""
import importlib.util, io, os, sys, tarfile

here = os.path.dirname(os.path.abspath(__file__))
spec = importlib.util.spec_from_file_location('ps', os.path.join(here, 'ports-survey.py'))
ps = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ps)

# The Brick's GL is its driver's alone, and a libudev costs ports their
# buttons (res/ports/run.sh). SDL2 and ALSA are ChaOS's and the system's.
NEVER = ('libGL.so', 'libGLX.so', 'libOpenGL.so', 'libGLdispatch.so', 'libEGL.so', 'libGLES', 'libgbm.so',
         'libudev.so', 'libasound.so', 'libSDL2-2.0.so', 'libc.so', 'libstdc++.so', 'ld-linux')
# libGLU draws through the libGL a port brings (gl4es)
ALLOWED = {('libGLU.so.1', 'libGL.so.1')}


def main():
    setf, libsf, root = sys.argv[1:4]
    bad = []
    if os.path.isdir(root):
        names = set()
        for d in ('lib', 'usr/lib'):
            names |= {n for n in os.listdir(os.path.join(root, d)) if '.so' in n}
    else:
        names = {l.strip() for l in open(root) if l.strip() and not l.startswith('#')}
    with tarfile.open(libsf) as t:
        own = {os.path.basename(m.name) for m in t if '.so' in m.name}
    mine, needs, lic, progs = set(), {}, set(), {}
    with tarfile.open(setf) as t:
        for m in t:
            if not m.isfile():
                continue
            b = os.path.basename(m.name)
            if m.name.startswith('usr/share/fonts/'):
                needs[b] = []
            elif m.name.startswith('usr/'):
                info = ps.elf_needed(t.extractfile(m).read())
                if not info or info[2] != 183:
                    bad.append('%s is not a 64-bit ARM program or library' % m.name)
                    continue
                if m.name.startswith('usr/lib/') and '/chaos-ports/tools/' not in m.name:
                    mine.add(b)
                    if info[0] and info[0] != b:
                        bad.append('%s calls itself %s' % (b, info[0]))
                needs[b] = info[1]
            elif m.name.startswith('Licenses/'):
                lic.add(b)
    for b in sorted(mine & (names | own)):
        bad.append('%s is on the Brick already' % b)
    for b in sorted(mine):
        if b.startswith(NEVER):
            bad.append('%s must not be in the set' % b)
    every = names | own | mine
    for b in sorted(needs):
        for x in needs[b]:
            if x not in every and (b, x) not in ALLOWED:
                bad.append('%s needs %s, which nothing has' % (b, x))
    listed = os.path.join(here, '..', 'dist', 'brick', 'portset', 'PACKAGES.txt')
    for l in open(listed):
        if l.startswith('#') or not l.strip():
            continue
        pkg, _, _, _, libs = l.split()
        if libs == '-':
            continue
        if pkg + '.txt' not in lic:
            bad.append('no license for %s' % pkg)
        for x in libs.split(','):
            if x.split(':')[-1] not in needs:
                bad.append('%s: %s is listed and not there' % (pkg, x))
    n = 0
    if len(sys.argv) > 4:
        for l in open(sys.argv[4]):
            if l.startswith('#') or not l.strip():
                continue
            n += 1
            if l.split()[0] not in every:
                bad.append('ports ask for %s, which nothing has' % l.split()[0])
    for b in bad:
        print('portset: ' + b)
    if bad:
        return 1
    print('portset: ok (%d libraries, %d the ports ask for)' % (len(mine), n))
    return 0


if __name__ == '__main__':
    sys.exit(main())

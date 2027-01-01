#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: a strncmp against a literal counts that literal's letters.

What broke (found 2026-12-31): the launcher looked for Diatom's "GLASS\\tpath="
with a length one too long, so it compared the literal's end as well and never
matched. The panel as the player saw it, shader and overlay, was written at
every pause and thrown away, and Take Screenshot kept the bare game.

A length over the literal's never matches anything longer. One under it is a
prefix on purpose (told apart by what follows) and is let be.
"""
import glob, os, re, sys

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
rx = re.compile(r'\bstrn(?:case)?cmp\(\s*[^;]*?,\s*"((?:[^"\\]|\\.)*)",\s*(\d+)\s*\)')
bad = seen = 0
for f in sorted(glob.glob(root + '/src/**/*.[ch]', recursive=True)):
    text = open(f, encoding='utf-8').read()
    for m in rx.finditer(text):
        seen += 1
        want = len(m.group(1).encode('latin-1', 'replace').decode('unicode_escape'))
        if int(m.group(2)) > want:
            bad += 1
            print('%s:%d: "%s" is %d long, not %s' % (os.path.relpath(f, root), text.count('\n', 0, m.start()) + 1,
                                                     m.group(1), want, m.group(2)))
if seen < 50:
    sys.exit('strncmp-lint: only %d found: the pattern no longer fits the code' % seen)
if bad:
    sys.exit(1)
print('ok: %d strncmp lengths are their words\'' % seen)

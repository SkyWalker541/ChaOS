#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""check-battery: what the launcher itself (native) makes of a battery, through
the stand-in gauge (/tmp/tortos_fake_batt and _mv): whether Auto Off counts,
the low (1) and blinking (2) warning, whether an update may be written, and
what a running port is told.

Broken until 2.8.12-test: plugged in and not charging, Auto Off counted and an
update was refused. power-check tests the state; this, what is done with it."""
import os, re, shutil, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
B, MV = '/tmp/tortos_fake_batt', '/tmp/tortos_fake_batt_mv'
T = tempfile.mkdtemp(prefix='battery')
bad = 0

#    gauge         mV    Auto Off, warning, update, port
CASES = [('80',         4000, (1, 0, 0, 0)),
         ('80 plugged', 4000, (0, 0, 1, 0)),
         ('8',          3600, (1, 1, 0, 0)),
         ('8 plugged',  3600, (0, 1, 1, 0)),
         ('8 plugged',  3400, (0, 1, 0, 0)),    # a weak source: no margin to write on
         ('3',          3300, (1, 2, 0, 1)),
         ('3 plugged',  3300, (0, 2, 0, 1))]    # the cable in, still watched

if os.path.exists(B) or os.path.exists(MV):
    sys.exit('battery: %s is in use' % B)
try:
    subprocess.run(['sh', 'tools/mkstage.sh', T + '/s'], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    for gauge, mv, want in CASES:
        open(B, 'w').write(gauge + '\n')
        open(MV, 'w').write('%d\n' % mv)
        r = subprocess.run(['sh', 'tools/shot.sh', T + '/s', T + '/x.png', '--battery-say'], cwd=ROOT,
                           env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'), capture_output=True, text=True, errors='replace')
        m = re.search(r'battery-say auto-off=(\d) warning=(\d) update=(\d) port=(-?\d)', r.stdout + r.stderr)
        got = tuple(map(int, m.groups())) if m else None
        if got != want:
            bad += 1
            print('  FAIL %s, %d mV: %s, not %s' % (gauge, mv, got, want))
            if not m:
                print((r.stdout + r.stderr)[-600:])
finally:
    for p in (B, MV):
        if os.path.exists(p):
            os.remove(p)
    shutil.rmtree(T, ignore_errors=True)
if bad:
    sys.exit('battery: %d of %d failed' % (bad, len(CASES)))
print('ok: the launcher goes by the cable for Auto Off and updates, by the battery for its warnings')

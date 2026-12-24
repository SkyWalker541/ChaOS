#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: a game's start on the real launcher (native), with a stand-in for
Diatom on its socket: what it is told to resume from, what is kept, and what
is remembered as the game ends (src/resumepick.h, start_from_save)."""
import os, shutil, socket, subprocess, sys, tempfile, threading, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
T = tempfile.mkdtemp(prefix='rsp')
S, SOCK = T + '/s', T + '/d.sock'
SRM = S + '/card/Saves/Hollow Keep.srm'
AUTO = S + '/card/Saves/States/Game Boy/Hollow Keep.gb.auto.state'
KEPT = S + '/card/Saves/.romm-backup/States'
bad = good = 0
ends = {}          # what the stand-in writes as the game ends: {path: bytes}


def ck(ok, what):
    global bad, good
    good, bad = good + bool(ok), bad + (not ok)
    if not ok:
        print('  FAIL', what)


def put(p, b, when=None):
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, 'wb') as f:
        f.write(b)
    if when:
        os.utime(p, (when, when))


def read(p):
    return open(p, 'rb').read() if os.path.exists(p) else None


def diatom(srv, said, die):
    while True:
        try:
            c, _ = srv.accept()
        except OSError:
            return
        c.sendall(b'READY\tproto=13\tstate=idle\n')
        buf = b''
        while True:
            try:
                d = c.recv(65536)
            except OSError:
                break
            if not d:
                break
            buf += d
            while b'\n' in buf:
                l, buf = buf.split(b'\n', 1)
                l = l.decode(errors='replace')
                said.append(l)
                if l.startswith('RUN\t'):
                    c.sendall(b'RUNNING\n')
                    time.sleep(0.3)
                    for p, b in ends.items():       # the save, then the state
                        put(p, b)
                    if die:
                        c.close()
                        return
                    c.sendall(b'EXIT\treason=user\n')


def play(die=False, game='GB\tHollow Keep.gb'):
    """one game started and left; the RUN's fields and all that was said"""
    if os.path.exists(SOCK):
        os.unlink(SOCK)
    srv, said = socket.socket(socket.AF_UNIX), []
    srv.bind(SOCK)
    srv.listen(4)
    threading.Thread(target=diatom, args=(srv, said, die), daemon=True).start()
    e = dict(os.environ, TORTOS_ROOT=S + '/root', TORTOS_ROMS=S + '/roms', TORTOS_CARD=S + '/card', TORTOS_USERDATA=S + '/ud',
             TORTOS_SHARED=S + '/root', TORTOS_FONT='res/fonts/menu.ttf', TORTOS_NAMES='res/fonts/names',
             SDL_VIDEODRIVER='offscreen', TORTOS_DIATOM_SOCKET=SOCK, TORTOS_AUTOLAUNCH=game, ASAN_OPTIONS='detect_leaks=0')
    r = subprocess.run(['timeout', '60', './build-native/tortos'], cwd=ROOT, env=e, capture_output=True, text=True, errors='replace')
    srv.close()
    run = [l for l in said if l.startswith('RUN\t')]
    if not run:
        print((r.stdout + r.stderr)[-1500:])
        ck(False, 'the game was started')
        return {}, said, r.stderr
    return dict(f.split('=', 1) for f in run[0].split('\t')[1:] if '=' in f), said, r.stderr


def stage():
    subprocess.run(['sh', 'tools/mkstage.sh', S], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    ends.clear()


def note(said):
    return any(l.startswith('OVERLAY\t') and 'ms=5000' in l for l in said)


def main():
    now = int(time.time())
    # an ordinary start, and the end noted
    stage()
    put(SRM, b'MINE', now - 5000)
    put(AUTO, b'STATE', now - 4000)
    ends.update({SRM: b'MINE-2', AUTO: b'STATE-2'})
    f, said, _ = play()
    ck(f.get('resume') == AUTO and f.get('exit_state') == AUTO, 'it goes on where it was left: %r' % f.get('resume'))
    ck(not note(said) and not os.path.isdir(KEPT), 'nothing said, nothing kept')
    # its dates moved by a copy of the card: the save is what it was left with
    os.utime(AUTO, (now - 9000, now - 9000))
    ends.clear()
    f, said, _ = play()
    ck(f.get('resume') == AUTO, 'the same save, dated later: still where it was left')

    # a newer save from another device
    put(SRM, b'OTHER-DEVICE', now - 100)
    ends.update({AUTO: b'STATE-3'})
    f, said, err = play()
    ck(f.get('resume') == '' and f.get('exit_state') == AUTO, 'a newer save: started from it: %r' % f)
    ck(note(said), 'and it says so')
    ck([read(KEPT + '/' + n) for n in os.listdir(KEPT)] == [b'STATE-2'], 'where it was left is kept')
    ck(read(AUTO) == b'STATE-3' and read(SRM) == b'OTHER-DEVICE', 'and the game ends as any does')
    f, said, _ = play()
    ck(f.get('resume') == AUTO and not note(said), 'the next start goes on from there')

    # the first start after the update, nothing remembered yet
    stage()
    put(SRM, b'OTHER-DEVICE', now - 100)
    put(AUTO, b'STATE', now - 4000)
    f, said, _ = play()
    ck(f.get('resume') == '' and len(os.listdir(KEPT)) == 1, 'nothing remembered: the newer save too')

    # the power gone in a game started from the newer save: the older resume is
    # still on the card, and is not gone back to over what was played since
    stage()
    put(SRM, b'OTHER-DEVICE', now - 100)
    put(AUTO, b'STATE', now - 4000)
    ends.update({SRM: b'PLAYED-ON'})
    f, said, _ = play(die=True)
    ck(f.get('resume') == '', 'started from the newer save')
    ends.clear()
    put(S + '/root/.playing', b'GB\nHollow Keep.gb\n')
    f, said, _ = play()
    ck(f.get('resume') == '' and read(SRM) == b'PLAYED-ON', 'the power gone mid-game: from the save again: %r' % f.get('resume'))
    ck(len(os.listdir(KEPT)) == 1, 'and the resume kept once: %r' % os.listdir(KEPT))

    # a save dated ahead of this clock, the server's being ahead, resumed and
    # left with nothing saved: an ordinary end, and the next goes on from there
    stage()
    put(SRM, b'MINE', now - 5000)
    put(AUTO, b'STATE', now - 4000)
    ends.update({AUTO: b'STATE-2'})
    play()
    os.utime(SRM, (now + 240, now + 240))
    ends.update({AUTO: b'STATE-3'})
    f, said, _ = play()
    ck(f.get('resume') == AUTO, 'the same save dated ahead: resumed')
    put(SRM, b'SYNCED', now + 240)
    ends.update({AUTO: b'STATE-LONGER'})   # another size: the ends here are within exFAT's 2 s
    f, said, _ = play()
    ck(f.get('resume') == '', 'a synced one dated ahead: from it')
    ends.update({AUTO: b'STATE-4'})
    f, said, _ = play()
    ck(f.get('resume') == AUTO, 'and once left, on from there, though the save is still dated later: %r' % f.get('resume'))
    ends.clear()

    # the resume couldn't be written as the game ended (a full card): the one
    # there is from before the save, so the save it is
    stage()
    put(SRM, b'MINE', now - 5000)
    put(AUTO, b'STATE', now - 4000)
    ends.update({SRM: b'SAVED'})
    play()
    ends.clear()
    f, said, _ = play()
    ck(f.get('resume') == '', 'a resume not written with the save: from the save: %r' % f.get('resume'))

    # another console's game of the same name, whose save is the same file
    stage()
    put(S + '/card/Saves/States/NES/Hollow Keep.nes.auto.state', b'NES-STATE', now - 9000)
    put(SRM, b'MINE', now - 9100)
    ends.update({SRM: b'GB-PLAYED', AUTO: b'STATE'})
    play()
    ends.clear()
    f, said, _ = play(game='NES\tHollow Keep.nes')
    ck(f.get('resume', '').endswith('NES/Hollow Keep.nes.auto.state'), "a save the other one of its name wrote is no other device's: %r" % f.get('resume'))

    # what can't be kept isn't put at risk
    stage()
    put(SRM, b'OTHER-DEVICE', now - 100)
    put(AUTO, b'STATE', now - 4000)
    put(S + '/card/Saves/.romm-backup', b'a file where the folder goes')
    f, said, _ = play()
    ck(f.get('resume') == AUTO, 'nowhere to keep it: resumed')


try:
    main()
finally:
    shutil.rmtree(T, ignore_errors=True)
if bad:
    sys.exit('%d of %d checks FAILED' % (bad, bad + good))
print('ok: on the launcher, a newer save is started from and the resume kept (%d checks)' % good)

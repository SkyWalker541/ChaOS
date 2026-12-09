#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: RomM's Sync Saves on the real launcher (native), against the
stand-in server (tools/romm-mock.py): whatever a sync replaces, on the card or
on the server, is kept first, and what can't be kept isn't replaced.

Broken until 2.8.10-test: Saves/.romm-backup/States was made without
.romm-backup, so on a card no save had been replaced on yet every state's
backup failed, and the state was replaced all the same."""
import json, os, shutil, socket, subprocess, sys, tempfile, time, urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
T = tempfile.mkdtemp(prefix='rommsync')
S = T + '/s'
SAVES = S + '/card/Saves'
STATES = SAVES + '/States/Game Boy'
BAK = SAVES + '/.romm-backup'
STATE = 'Tetris.gb.1.state'
NEW, OLD = '2030-01-01T00:00:00+00:00', '2020-01-01T00:00:00+00:00'
DOWN = [{'action': 'download', 'rom_id': 2, 'save_id': 41, 'file_name': 'Tetris.srm'}]
bad = good = 0

with socket.socket() as k:
    k.bind(('127.0.0.1', 0))
    PORT = k.getsockname()[1]
URL = 'http://127.0.0.1:%d' % PORT


def ck(ok, what):
    global bad, good
    if ok:
        good += 1
    else:
        bad += 1
        print('  FAIL', what)


def post(p, j):
    q = urllib.request.Request(URL + p, json.dumps(j).encode(), {'Content-Type': 'application/json'})
    return json.load(urllib.request.urlopen(q, timeout=10))


def put(p, text, when=None):
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, 'w') as f:
        f.write(text)
    if when:
        os.utime(p, (when, when))


def read(p):
    try:
        with open(p) as f:
            return f.read()
    except OSError:
        return None


def kept(sub=''):
    """what the backup folder holds, by content"""
    d = BAK + sub
    return sorted(read(d + '/' + n) for n in os.listdir(d) if os.path.isfile(d + '/' + n)) if os.path.isdir(d) else []


def stage(state=None, save=None, server=None, server_save='SERVER-SAVE', fail=None, name='Tetris', plan=None,
          race=None, save_when=OLD, save_more=None):
    subprocess.run(['sh', 'tools/mkstage.sh', S], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    shutil.rmtree(S + '/roms')
    put(S + '/roms/Game Boy/%s.gb' % name, 'ROM')
    for f, v in (('server', URL), ('token', 'rmm_testtoken'), ('device', 'dev-brick-1'), ('user', 'player'),
                 ('games.tsv', '2\tGame Boy\t%s.gb' % name)):
        put(S + '/ud/romm/' + f, v + '\n')
    if state:
        put(STATES + '/%s.gb.1.state' % name, *state)
    if save:
        put(SAVES + '/%s.srm' % name, *save)
    st = {}
    if server:
        st = {60: {'rom_id': 2, 'file_name': '%s.gb.1.state' % name, 'content': server[0], 'updated_at': server[1]}}
    post('/__set', {'saves': {41: {'rom_id': 2, 'file_name': 'Tetris.srm', 'content': server_save,
                                         'updated_at': save_when, **(save_more or {})}},
                    'states': st, 'fail': fail or {}, 'plan': DOWN if plan is None else plan, 'race': race})


def sync():
    e = dict(os.environ, ASAN_OPTIONS='detect_leaks=0')
    r = subprocess.run(['sh', 'tools/shot.sh', S, T + '/x.png', '--romm', 'sync'], cwd=ROOT, env=e,
                       capture_output=True, text=True, errors='replace')
    out = r.stdout + r.stderr
    if 'romm: sync sent' not in out:
        print(out[-1500:])
        ck(False, 'the sync ran')
    return out


def server_state():
    return {v['file_name']: v['content'] for v in post('/__state', {})['states'].values()}


def main():
    now = int(time.time())
    st, sv = STATES + '/' + STATE, SAVES + '/Tetris.srm'

    # the state on the server is newer, on a card with no .romm-backup. No
    # .srm here, so the save's own backup doesn't make the folder first
    stage(state=('MY-STATE', now - 9000), server=('SERVER-STATE', NEW))
    sync()
    ck(read(st) == 'SERVER-STATE', "RomM's newer state comes down")
    ck(kept('/States') == ['MY-STATE'], 'and the one here is kept, on a card with no backups yet: %r' % kept('/States'))

    # both have the slot, never synced, mine newer
    stage(state=('MY-STATE', now), server=('SERVER-STATE', OLD))
    sync()
    ck(server_state().get(STATE) == 'MY-STATE', 'my newer state goes up')
    ck(kept('/States') == ['SERVER-STATE'], "and RomM's is kept, the first time too: %r" % kept('/States'))

    # the server's copy can't be fetched to keep: nothing is sent over it
    stage(state=('MY-STATE', now), server=('SERVER-STATE', OLD), fail={'/api/states/60/content': 99})
    sync()
    ck(server_state().get(STATE) == 'SERVER-STATE' and read(st) == 'MY-STATE', "RomM's state unkept is not replaced")
    # once is a dropped connection, and tried again
    stage(state=('MY-STATE', now), server=('SERVER-STATE', OLD), fail={'/api/states/60/content': 1})
    sync()
    ck(server_state().get(STATE) == 'MY-STATE' and kept('/States') == ['SERVER-STATE'], 'a fetch that fails once is tried again')

    # a save coming down
    stage(save=('MY-SAVE', now - 9000), save_when=NEW)
    sync()
    ck(read(sv) == 'SERVER-SAVE' and kept() == ['MY-SAVE'], 'a save replaced is kept: %r' % kept())
    ck(post('/__state', {})['downloaded'] == [41], 'and RomM told it is here')
    ck(not [n for n in os.listdir(SAVES) if n.startswith('.romm-get') or n.endswith(('.romm', '.part'))], 'nothing left over')
    stage()
    sync()
    ck(read(sv) == 'SERVER-SAVE' and kept() == [], 'a first save comes down with nothing to keep')
    stage(save=('SERVER-SAVE', now - 9000))
    sync()
    ck(kept() == [], 'the same save makes no backup')

    # RomM plans down a save older than the one here: it stays
    stage(save=('MY-SAVE', now), save_when=OLD, save_more={'slot': 'autosave'}, plan=DOWN)
    sync()
    ck(read(sv) == 'MY-SAVE' and post('/__state', {})['downloaded'] == [], "an older save from RomM doesn't replace a newer one: %r" % read(sv))
    stage(save=('MY-SAVE', now - 9000), save_when=NEW, fail={'/api/saves': 'cut'})
    sync()
    ck(read(sv) == 'MY-SAVE', 'nor one whose date could not be had')

    # no place for a backup: a file where the folder goes
    stage(save=('MY-SAVE', now - 9000), state=('MY-STATE', now - 9000), server=('SERVER-STATE', NEW), save_when=NEW)
    put(BAK, 'in the way')
    sync()
    ck(read(sv) == 'MY-SAVE' and read(st) == 'MY-STATE', 'no backup, nothing replaced: %r %r' % (read(sv), read(st)))
    ck(post('/__state', {})['downloaded'] == [], "and RomM isn't told the save is here")

    # an empty answer is no save
    stage(save=('MY-SAVE', now - 9000), server_save='', save_when=NEW)
    sync()
    ck(read(sv) == 'MY-SAVE' and kept() == [], 'an empty save from the server replaces nothing')

    # a state the server refuses every time: its copy is kept once, not at each sync
    stage(state=('MY-STATE', now), server=('SERVER-STATE', OLD), fail={'PUT': 1}, plan=[])
    sync(); sync(); sync()
    ck(kept('/States') == ['SERVER-STATE'], 'three refused uploads, one backup: %r' % kept('/States'))
    # an empty state on the server, or one whose file is gone, is nothing to keep
    stage(state=('MY-STATE', now), server=('', OLD), plan=[])
    sync()
    ck(server_state().get(STATE) == 'MY-STATE', 'an empty state on the server blocks nothing')
    stage(state=('MY-STATE', now), server=('GONE', OLD), fail={'gone': 60}, plan=[])
    sync()
    ck(server_state().get(STATE) == 'MY-STATE', 'nor one whose file is gone')
    # the same on both sides, with no record of it: nothing to do
    stage(state=('SAME', now), server=('SAME', OLD), plan=[])
    sync()
    ck(kept('/States') == [], 'the same state makes no backup')
    # another device's arrives just after ours came down: it comes next time,
    # and isn't taken for one this card has had and written over
    stage(state=('MY-STATE', now - 9000), server=('V1', NEW), race='V2', plan=[])
    sync()
    ck(read(st) == 'V1', 'the one planned comes down')
    sync()
    ck(read(st) == 'V2' and 'V1' in kept('/States'), 'and the one that came meanwhile, next time: %r' % read(st))
    # nothing more to do means nothing is done
    b = kept('/States')
    out = sync()
    ck('sync sent 0, got 0, 0 failed' in out and kept('/States') == b, 'a third sync has nothing to do')

    # a save going up over the server's, which RomM does without looking
    up = [{'action': 'upload', 'rom_id': 2, 'save_id': None, 'file_name': 'Tetris.srm'}]
    srv = lambda: post('/__state', {})['saves']['41']['content']
    stage(save=('MY-SAVE', now), plan=up)
    sync()
    ck(srv() == 'MY-SAVE' and kept() == ['SERVER-SAVE'], "my newer save goes up, RomM's kept: %r %r" % (srv(), kept()))
    sync()
    ck(kept() == ['SERVER-SAVE'], 'and again, nothing more')
    stage(save=('MY-SAVE', now - 9000), plan=up, save_when=NEW)
    sync()
    ck(srv() == 'SERVER-SAVE' and read(sv) == 'MY-SAVE', "RomM's newer save isn't written over: %r" % srv())
    stage(save=('MY-SAVE', now), plan=up, fail={'/api/saves/41/content': 99})
    sync()
    ck(srv() == 'SERVER-SAVE', 'nor one that could not be kept')

    # a list that came half is not an empty list
    stage(save=('MY-SAVE', now), plan=up, fail={'/api/saves': 'cut'})
    sync()
    ck(srv() == 'SERVER-SAVE', "half a list of saves: RomM's not written over")
    stage(state=('MY-STATE', now), server=('SERVER-STATE', NEW), plan=[], fail={'/api/states': 'cut'})
    sync()
    ck(list(server_state().values()) == ['SERVER-STATE'] and read(st) == 'MY-STATE', 'half a list of states: nothing sent')
    stage(save=('MY-SAVE', now), plan=up, server_save='')
    sync()
    ck(srv() == 'MY-SAVE', 'an empty save on the server blocks nothing')
    # RomM refuses one over another device's: older than mine, and kept
    stage(save=('MY-SAVE', now), plan=up, save_more={'stale': True})
    sync()
    ck(srv() == 'MY-SAVE' and kept() == ['SERVER-SAVE'], 'a 409 is settled once the other is kept: %r' % srv())
    # this card's own upload, dated later than the game's next save: still mine to send
    stage(save=('FIRST', now), plan=up, save_more={'next': NEW})
    sync()
    ck(srv() == 'FIRST', 'the first goes up')
    put(sv, 'SECOND', now + 5)
    sync()
    ck(srv() == 'SECOND', "and the next, though RomM's date for the first is later: %r" % srv())
    b, out = kept(), sync()
    ck('sync sent 0, got 0, 0 failed' in out and kept() == b, 'then nothing to do')
    # a save in one of RomM's slots is another save
    stage(save=('MY-SAVE', now - 9000), plan=up, save_when=NEW, save_more={'slot': 'autosave', 'file_name': 'Tetris.srm'})
    sync()
    ck(kept() == [], 'a slot is left alone')

    # more states on RomM than were once looked at: this one's still found
    stage(state=('MY-STATE', now - 9000), plan=[])
    many = {i: {'rom_id': 2, 'file_name': 'Other %d.state' % i, 'content': 'X', 'updated_at': OLD} for i in range(100, 200)}
    many[300] = {'rom_id': 2, 'file_name': STATE, 'content': 'SERVER-STATE', 'updated_at': NEW}
    post('/__set', {'states': many, 'plan': []})
    sync()
    ck(read(st) == 'SERVER-STATE' and server_state()[STATE] == 'SERVER-STATE', 'the 101st state is compared too: %r' % read(st))

    # a comma, and the other things curl's form would trip on
    for name in ('Zelda, The (USA)', 'A; B', 'Q"uo\\te, d'):
        stage(save=('MY-SAVE', now), state=('MY-STATE', now), plan=up, name=name,
              save_more={'file_name': name + '.srm'})
        out = sync()
        ck('sync sent 2, got 0, 0 failed' in out, '%s: its save and state go up: %s' % (name, out[out.find('romm: sync sent'):][:50]))

    # names so long that the date, or the download's own ending, won't fit
    for name in ('L' * 244, 'テ' * 81):
        stage(save=('MY-SAVE', now - 9000), state=('MY-STATE', now - 9000), server=('SERVER-STATE', NEW), name=name, save_when=NEW)
        sync()
        ck(read(SAVES + '/%s.srm' % name) == 'SERVER-SAVE' and kept() == ['MY-SAVE'], 'a %d-byte name, its save' % len(name.encode()))
        ck(read(STATES + '/%s.gb.1.state' % name) == 'SERVER-STATE' and kept('/States') == ['MY-STATE'], 'and its state')


os.chdir(ROOT)
srv = subprocess.Popen([sys.executable, 'tools/romm-mock.py', str(PORT)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
try:
    for _ in range(100):
        try:
            urllib.request.urlopen(URL + '/api/heartbeat', timeout=1)
            break
        except OSError:
            time.sleep(0.05)
    main()
finally:
    srv.terminate()
    srv.wait()
    shutil.rmtree(T, ignore_errors=True)
if bad:
    sys.exit('rommsync: %d of %d failed' % (bad, bad + good))
print("ok: RomM's sync keeps whatever it replaces (%d checks, on the launcher)" % good)

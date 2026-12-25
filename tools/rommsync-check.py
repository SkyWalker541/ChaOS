#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: RomM's Sync Saves on the real launcher (native), against the
stand-in server (tools/romm-mock.py): whatever a sync replaces, on the card or
on the server, is kept first, and what can't be kept isn't replaced.

Broken until 2.8.10-test: Saves/.romm-backup/States was made without
.romm-backup, so on a card no save had been replaced on yet every state's
backup failed, and the state was replaced all the same."""
import hashlib, json, os, re, shutil, socket, subprocess, sys, tempfile, time, urllib.request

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
          race=None, save_when=OLD, save_more=None, plus=None):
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
    post('/__set', {'saves': {41: {'rom_id': 2, 'file_name': 'Tetris.srm', 'slot': 'autosave', 'content': server_save,
                                         'updated_at': save_when, **(save_more or {})}},
                    'names': {'2': name + '.gb'}, 'states': st, 'fail': fail or {}, 'plan': DOWN if plan is None else plan, 'race': race,
                    'plus': plus})


def sync():
    e = dict(os.environ, ASAN_OPTIONS='detect_leaks=0')
    r = subprocess.run(['sh', 'tools/shot.sh', S, T + '/x.png', '--romm', 'sync'], cwd=ROOT, env=e,
                       capture_output=True, text=True, errors='replace')
    out = r.stdout + r.stderr
    if 'romm: sync sent' not in out:
        print(out[-1500:])
        ck(False, 'the sync ran')
    # Until 2.8.14-test ChaOS sent no slot, and RomM pairs saves by game and
    # slot: a save with none is archival, never paired, so ChaOS's never
    # reached another device (a real RomM, 2026-12-11)
    s = post('/__state', {})
    neg = (s.get('negotiated') or {}).get('saves', [])
    ck(all(x.get('slot') == 'autosave' for x in neg), 'every save asked about is in the autosave slot: %r' % neg[:2])
    ck(not s.get('noslot'), 'no save goes up without a slot (%r)' % s.get('noslot'))
    return out


def head(rom=2):
    """the content of the slot's save: the newest in autosave"""
    v = [x for x in post('/__state', {})['saves'].values() if x['rom_id'] == rom and x.get('slot') == 'autosave']
    return max(v, key=lambda x: (x.get('updated_at') or '', x['id']))['content'] if v else None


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
    stage(save=('SERVER-SAVE', now - 9000), save_when=NEW)
    sync()
    ck(kept() == [], 'the same save makes no backup')

    # What the review of 19d9e36 found (2.8.12-test).
    # RomM plans the newest of each slot, in no order: the newer save wins
    # whichever comes first. A save that came was dated the moment it arrived,
    # so the older one, come first, kept the newer one out for good.
    hour = lambda h: time.strftime('%Y-%m-%dT%H:%M:%S+00:00', time.gmtime(now - h * 3600))
    slot = lambda i, c, h: {i: {'rom_id': 2, 'file_name': 'Tetris.srm', 'slot': 's%d' % i, 'content': c, 'updated_at': hour(h)}}
    for said in (False, True):              # the plan gives the date, or the list does
        op = lambda i, h: dict({'action': 'download', 'rom_id': 2, 'save_id': i, 'file_name': 'Tetris.srm'},
                               **({'server_updated_at': hour(h)} if said else {}))
        for mine in (None, ('MY-SAVE', now - 9 * 3600)):
            for order in ((op(41, 2), op(42, 1)), (op(42, 1), op(41, 2))):
                stage(save=mine, plan=list(order))
                post('/__set', {'saves': {**slot(41, 'SLOT-OLD', 2), **slot(42, 'SLOT-NEW', 1)}, 'plan': list(order)})
                sync()
                what = 'two slots, %d first, %s, dated by the %s' % (order[0]['save_id'], 'a save here' if mine else 'none here',
                                                                     'plan' if said else 'list')
                ck(read(sv) == 'SLOT-NEW', '%s: the newer wins: %r' % (what, read(sv)))
                ck(not mine or 'MY-SAVE' in kept(), what + ': mine is kept')
                b, out = kept(), sync()
                ck(read(sv) == 'SLOT-NEW' and kept() == b and 'sync sent 0, got 0, 0 failed' in out, what + ': then nothing to do')
    # one that came, then played on a Brick whose clock is behind: the same
    # one, planned again, doesn't go over what was played
    stage(save=None, plan=[op(41, 0)])
    post('/__set', {'saves': slot(41, 'SERVER-SAVE', 0), 'plan': [op(41, 0)]})
    sync()
    put(sv, 'PROGRESS', now - 240)
    sync()
    ck(read(sv) == 'PROGRESS', "the same save planned again isn't taken over what was played since: %r" % read(sv))
    # but another device's, later, is
    post('/__set', {'saves': slot(41, 'LATER', -1), 'plan': [op(41, -1)]})
    sync()
    ck(read(sv) == 'LATER' and 'PROGRESS' in kept(), 'a later one is: %r' % read(sv))
    # nor does one from between the two, the clock here behind
    stage(save=None, plan=[op(41, 0)])
    post('/__set', {'saves': slot(41, 'SERVER-SAVE', 0), 'plan': [op(41, 0)]})
    sync()
    put(sv, 'PROGRESS', now - 240)
    mid = {42: dict(slot(42, 'BETWEEN', 0)[42], updated_at=hour(1 / 30))}
    post('/__set', {'saves': mid, 'plan': [dict(op(42, 0), server_updated_at=hour(1 / 30))]})
    sync()
    ck(read(sv) == 'PROGRESS', "nor an older slot's, dated after the Brick's slow clock: %r" % read(sv))
    # a card an earlier version brought the older slot to: dated by its arrival,
    # and no record. It is known by its content, and the newer one comes.
    h = lambda t: hashlib.md5(t.encode()).hexdigest()
    two = [dict(op(41, 5), server_content_hash=h('SLOT-OLD')), dict(op(42, 3), server_content_hash=h('SLOT-NEW'))]
    for order in (two, two[::-1]):
        stage(save=('SLOT-OLD', now - 3600), plan=order)
        post('/__set', {'saves': {**slot(41, 'SLOT-OLD', 5), **slot(42, 'SLOT-NEW', 3)}, 'plan': order})
        sync()
        ck(read(sv) == 'SLOT-NEW', 'after an update, the newer slot still comes: %r' % read(sv))
    # an old save from a slot doesn't then go up over another Brick's newer one
    up1 = {'action': 'upload', 'rom_id': 2, 'save_id': None, 'file_name': 'Tetris.srm'}
    other = {42: {'rom_id': 2, 'file_name': 'Tetris.srm', 'slot': 'autosave', 'content': 'OTHER-BRICK', 'updated_at': hour(1)}}
    web = dict(op(41, 50), server_content_hash=h('OLD-WEB'))
    srv42 = head
    for mine, first in ((None, [web]), (('OLD-WEB', now - 60), [up1, web])):
        stage(save=mine, plan=first)
        post('/__set', {'saves': {**slot(41, 'OLD-WEB', 50), **other}, 'plan': first})
        sync()
        post('/__set', {'plan': [up1]})
        out = sync()
        ck(srv42() == 'OTHER-BRICK' and ', 0 failed' in out, "a slot's old save isn't sent over a newer one: %r" % srv42())
    # the slot it came from deleted there: the card's is the only one, and goes up
    stage(save=None, plan=[web])
    post('/__set', {'saves': slot(41, 'OLD-WEB', 50), 'plan': [web]})
    sync()
    post('/__set', {'saves': {}, 'plan': [up1]})
    gone = sync()
    ck([u['ok'] for u in post('/__state', {})['uploads']] == [True] and 'sync sent 1, got 0, 0 failed' in gone,
       'its slot gone there, the card\'s is the only one: it goes up again')
    # but not over a newer save in another slot, from another device
    stage(save=None, plan=[web])
    post('/__set', {'saves': slot(41, 'OLD-WEB', 50), 'plan': [web]})
    sync()
    post('/__set', {'saves': slot(43, 'NEWER-SLOT', 1), 'plan': [up1]})
    sent = len(post('/__state', {})['uploads'])
    out = sync()
    ck(len(post('/__state', {})['uploads']) == sent and 'sync sent 0, got 0, 0 failed' in out
       and 'a newer one is in another slot' in out,
       'its slot gone, a newer one in another slot: not sent over it')
    stage(save=mine, plan=first)
    post('/__set', {'saves': {**slot(41, 'OLD-WEB', 50), **other}, 'plan': first})
    sync()
    post('/__set', {'plan': [up1]})
    sync()
    put(sv, 'PLAYED', now + 5)
    sync()
    ck(srv42() == 'PLAYED' and 'OTHER-BRICK' in kept(), 'played here since, it is, and the other kept: %r' % srv42())
    # what can't be dated isn't called older, nor the sync complete
    stage(save=('MY-SAVE', now - 9000), save_more={'updated_at': None})
    out = sync()
    ck(read(sv) == 'MY-SAVE' and ', 1 failed' in out and 'is newer\n' not in out, 'no date: left, and said')
    stage(save=('MY-SAVE', now + 300 * 86400), save_when=hour(1))
    out = sync()
    ck(read(sv) == 'MY-SAVE' and ', 1 failed' in out, 'a save here dated next year: left, and said')
    # the same save, dated earlier there: RomM is told it is here
    stage(save=('SERVER-SAVE', now), plan=[dict(DOWN[0], server_updated_at=OLD, server_content_hash=hashlib.md5(b'SERVER-SAVE').hexdigest())])
    sync()
    ck(post('/__state', {})['downloaded'] == [41] and kept() == [], 'the same save here already: RomM is told')
    # a plan for a big library: 256 were read, the rest left out unsaid
    far = [{'action': 'upload', 'rom_id': 999, 'save_id': None, 'file_name': 'x.srm'}] * 700
    stage(save=('MY-SAVE', now - 9000), save_when=NEW, plan=far + DOWN)
    sync()
    ck(read(sv) == 'SERVER-SAVE', 'the 701st of the plan is done too: %r' % read(sv))
    # a plan over 1 MB (STATE.md, Known bugs, 2026-12-09): the reply was read
    # into 1 MB and cut, and the same tail (here the one download, last) was
    # missed at every sync. 3,000 entries with nothing to do, about 1.2 MB.
    idle = [{'action': 'no_op', 'rom_id': 7, 'save_id': None, 'file_name': 'n' * 300 + '.srm'}] * 3000
    stage(save=('MY-SAVE', now - 9000), save_when=NEW, plan=idle + DOWN)
    out = sync()
    ck(read(sv) == 'SERVER-SAVE' and 'cut short' not in out,
       'a plan over 1 MB is read whole, its last done: %r' % read(sv))
    # a plan cut short: its last is half a one (game 23 read as game 2), not done
    half = {'action': 'upload', 'rom_id': 23, 'save_id': None, 'file_name': 'x.srm'}
    stage(save=('MY-SAVE', now), plan=[half], fail={'plan': 'cut'})
    out = sync()
    ck(post('/__state', {})['saves']['41']['content'] == 'SERVER-SAVE' and ', 1 failed' in out, 'half an op is not done, and said')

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
    srv = head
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
    # a newer save with no slot (ChaOS's before 2.8.14-test, a manual upload)
    # is archival: mine goes up into the slot, and that one is left as it is
    stage(save=('MY-SAVE', now), plan=up, save_when=NEW, save_more={'slot': None})
    sync()
    sv41 = post('/__state', {})['saves']['41']
    ck(head() == 'MY-SAVE' and sv41['content'] == 'SERVER-SAVE' and kept() == [],
       'a save with no slot is left alone, mine goes into the slot: %r %r %r' % (head(), sv41['content'], kept()))
    # the slot keeps versions: of three, the newest is the slot's save
    stage(save=('MY-SAVE', now - 9000), plan=up, save_when=NEW)
    post('/__set', {'saves': {41: {'rom_id': 2, 'file_name': 'Tetris [a].srm', 'slot': 'autosave', 'content': 'V1', 'updated_at': OLD},
                              44: {'rom_id': 2, 'file_name': 'Tetris [c].srm', 'slot': 'autosave', 'content': 'V3', 'updated_at': NEW},
                              43: {'rom_id': 2, 'file_name': 'Tetris [b].srm', 'slot': 'autosave', 'content': 'V2', 'updated_at': OLD}},
                    'plan': up})
    out = sync()
    ck(head() == 'V3' and 'the server\'s is newer' in out and kept() == ['V3'],
       "of the slot's versions the newest is compared, and isn't gone over: %r %r" % (head(), kept()))
    stage(save=('MY-SAVE', now), plan=up)
    post('/__set', {'saves': {41: {'rom_id': 2, 'file_name': 'Tetris [a].srm', 'slot': 'autosave', 'content': 'V1', 'updated_at': OLD},
                              43: {'rom_id': 2, 'file_name': 'Tetris [b].srm', 'slot': 'autosave', 'content': 'V2', 'updated_at': OLD,
                                   'stale': True}},
                    'plan': up})
    sync()
    ck(head() == 'MY-SAVE' and kept() == ['V2'], 'a 409 on a tie in date: the later id is the slot\'s, kept, then gone over: %r %r' % (head(), kept()))

    # A save put back from .romm-backup, older content than the slot's: RomM
    # 4.9 answers with the old version that holds it and doesn't make it the
    # slot's, so it was "sent" at every sync and reached no one (the review,
    # 2026-12-11); 5.5 makes it the slot's. Either way it ends the slot's.
    for era in ('4.9', '5.5'):
        two = {41: {'rom_id': 2, 'file_name': 'Tetris [a].srm', 'slot': 'autosave', 'content': 'VERSION-A', 'updated_at': hour(3)},
               43: {'rom_id': 2, 'file_name': 'Tetris [b].srm', 'slot': 'autosave', 'content': 'VERSION-B', 'updated_at': hour(2)}}
        stage(save=('VERSION-B', now - 3 * 3600), plan=up)
        post('/__set', {'saves': two, 'plan': up, 'era': era, 'strict': True, 'synced': [['dev-brick-1', 43]]})
        sync()                                   # the two agree: B
        put(sv, 'VERSION-A', now)                # put back as it was before
        out = sync()
        ck(head() == 'VERSION-A' and 'sync sent 1' in out, '%s: a save put back becomes the slot\'s: %r' % (era, head()))
        ck(('sent again' in out) == (era == '4.9'), '%s: sent again only where RomM gave the old one back' % era)
        out = sync()
        ck('sync sent 0, got 0, 0 failed' in out, '%s: then nothing to do: %s' % (era, out[out.find('romm: sync sent'):][:40]))
    # RomM refuses an upload over a slot's save this device never synced, as
    # every first one after the update over another device's is: it is kept,
    # then gone over
    stage(save=('MY-SAVE', now), plan=up, save_when=OLD)
    post('/__set', {'saves': {41: {'rom_id': 2, 'file_name': 'Tetris [x].srm', 'slot': 'autosave', 'content': 'GROUT',
                                   'updated_at': OLD}}, 'plan': up, 'strict': True})
    out = sync()
    ck(head() == 'MY-SAVE' and kept() == ['GROUT'] and 'sync sent 1' in out,
       'a 409 over a save never synced here: kept, then gone over: %r %r' % (head(), kept()))

    # A device registered before 2.8.14-test, as push_pull (a device RomM
    # reaches over SSH; RomM's push-pull task warned of it at each run): set
    # to api at the first sync, once; not taken, tried again
    modes = lambda: post('/__state', {}).get('modes', [])
    stage(plan=[])
    n0 = len(modes())
    sync()
    ck(modes()[n0:] == [['dev-brick-1', 'api']], 'a device from before is set to api: %r' % modes()[n0:])
    sync()
    ck(len(modes()) == n0 + 1, 'once: %r' % modes()[n0:])
    stage(plan=[], fail={'device': 1})
    n0 = len(modes())
    out = sync()
    ck(modes()[n0:] == [] and 'tried again next sync' in out and 'sync sent' in out, 'not taken: the sync goes on')
    # the refusal's log line: the path, without the device's id in it (the review)
    ck('dev-brick-1' not in out and '/api/devices/(this Brick) answered 500' in out, 'and no device id in the log')
    post('/__set', {'plan': []})
    sync()
    ck(modes()[n0:] == [['dev-brick-1', 'api']], 'and the next sync sets it')
    with open(S + '/ud/romm/device', 'w') as f:      # another sign-in, another device
        f.write('dev-brick-9\n')
    sync()
    ck(modes()[-1:] == [['dev-brick-9', 'api']], 'another device, set too: %r' % modes()[-1:])
    # a new Brick registers as api
    stage(plan=[])
    os.remove(S + '/ud/romm/device')
    sync()
    dv = post('/__state', {})['devices']
    ck(dv and dv[-1].get('sync_mode') == 'api', 'a new Brick registers as an API device: %r' % (dv[-1:] or None))

    # more states on RomM than were once looked at: this one's still found
    stage(state=('MY-STATE', now - 9000), plan=[])
    many = {i: {'rom_id': 2, 'file_name': 'Other %d.state' % i, 'content': 'X', 'updated_at': OLD} for i in range(100, 200)}
    many[300] = {'rom_id': 2, 'file_name': STATE, 'content': 'SERVER-STATE', 'updated_at': NEW}
    post('/__set', {'states': many, 'plan': []})
    sync()
    ck(read(st) == 'SERVER-STATE' and server_state()[STATE] == 'SERVER-STATE', 'the 101st state is compared too: %r' % read(st))

    # more than are compared: none touched, and said
    stage(state=('MY-STATE', now), plan=[])
    post('/__set', {'states': {i: {'rom_id': 2, 'file_name': 'Other %d.state' % i if i != 1500 else STATE, 'content': 'X',
                                   'updated_at': OLD} for i in range(1000, 2025)}, 'plan': []})
    out = sync()
    ck(server_state()[STATE] == 'X' and len(server_state()) == 1025 and ', 1 failed' in out, '1025 states: left alone, and said')

    # a + in a name, which RomM 4.9 takes out and newer ones leave: one state
    # all the same. Mine went up over another device's, with no copy kept.
    P, C = STATES + '/Zelda+.gb.1.state', 'Zelda.gb.1.state'
    theirs = {60: {'rom_id': 2, 'file_name': C, 'content': 'THEIRS', 'updated_at': NEW}}
    stage(state=('MINE', now - 9000), name='Zelda+', plan=[])
    post('/__set', {'states': theirs, 'plan': []})
    sync()
    ck(read(P) == 'THEIRS' and kept('/States') == ['MINE'] and server_state() == {C: 'THEIRS'},
       'a newer one under the cleaned name comes down: %r %r %r' % (read(P), kept('/States'), server_state()))
    theirs[60]['updated_at'] = OLD
    stage(state=('MINE', now), name='Zelda+', plan=[])
    post('/__set', {'states': theirs, 'plan': []})
    sync()
    ck(server_state() == {C: 'MINE'} and kept('/States') == ['THEIRS'], 'an older one is kept before mine goes over it: %r %r' % (server_state(), kept('/States')))
    stage(name='Zelda+', plan=[])
    post('/__set', {'states': theirs, 'plan': []})
    sync()
    ck(read(P) == 'THEIRS' and os.listdir(STATES) == ['Zelda+.gb.1.state'], "with none here it comes under the game's own name: %r" % os.listdir(STATES))
    for plus in (False, True):
        stage(state=('MINE', now), name='Zelda+', plan=[], plus=plus)
        sync()
        ck(server_state() == {('Zelda+.gb.1.state' if plus else C): 'MINE'}, 'mine goes up: %r' % server_state())
        out = sync()
        ck('sync sent 0, got 0, 0 failed' in out and os.listdir(STATES) == ['Zelda+.gb.1.state'],
           'and then nothing to do (%s RomM): %s' % ('a newer' if plus else "4.9's", out[out.find('romm: sync sent'):][:50]))

    # a comma, and the other things curl's form would trip on
    for name in ('Zelda, The (USA)', 'A; B', 'Q"uo\\te, d'):
        stage(save=('MY-SAVE', now), state=('MY-STATE', now), plan=up, name=name,
              save_more={'file_name': name + '.srm'})
        out = sync()
        ck('sync sent 2, got 0, 0 failed' in out, '%s: its save and state go up: %s' % (name, out[out.find('romm: sync sent'):][:50]))

    # A second sync asks for the one list and names no game (until 2.9.3-test
    # each game was asked about, "Syncing Tetris's states" on screen for every
    # one, and it looked as if all went again: a user, 2026-12-24)
    stage(state=('MY-STATE', now - 9000), plan=[])
    sync()
    asked = lambda: post('/__state', {})['asked']
    ck(server_state().get(STATE) == 'MY-STATE', 'a state goes up')
    post('/__set', {'plan': []})
    out = sync()
    ck('sync sent 0, got 0, 0 failed' in out and asked() == [None], 'synced again: one question, nothing sent: %r' % asked())
    # its date moved (a card copied to another), the same bytes: nothing goes,
    # then or after. Each went up again, new to every other device
    for t in (now - 5000, now - 20000):
        os.utime(st, (t, t))
        post('/__set', {'plan': []})
        out = sync()
        ck('sync sent 0, got 0, 0 failed' in out and asked() == [None], 'its date moved: nothing sent: %r' % asked())
    # new bytes under the very same date still go, on the next look at them:
    # a date is all that is read when it hasn't moved, so with another date
    put(st, 'PLAYED-ON', now - 100)
    out = sync()
    ck('sync sent 1' in out and server_state().get(STATE) == 'PLAYED-ON', 'played on: it goes')
    # a record from before 2.9.3-test, with no md5: nothing sent for it
    p = S + '/ud/romm/states-sync'
    rec = read(p)
    ck(len(rec.split('\t')[0].split()) == 5, 'the record says what the state held: %r' % rec)
    put(p, ' '.join(rec.split('\t')[0].split()[:4]) + '\t' + rec.split('\t')[1])
    out = sync()
    ck('sync sent 0, got 0, 0 failed' in out and read(p) == rec, 'an older record is taken as it is: %r' % read(p))
    # a new card, the state copied to it and nothing remembered: RomM's is the
    # same one, so nothing came
    os.unlink(p)
    os.utime(st, (now - 90000, now - 90000))
    out = sync()
    ck('sync sent 0, got 0, 0 failed' in out and kept('/States') == [] and int(os.stat(st).st_mtime) == now - 90000,
       'a new card with the same state: nothing sent or fetched: %s' % out[out.find('romm: sync sent'):][:50])

    # what comes is dated as RomM has it, so a save and a resume state that
    # come together are told apart by which was made later (resumepick.h)
    t1, t2 = now - 7001, now - 3001
    z = lambda t: time.strftime('%Y-%m-%dT%H:%M:%S+00:00', time.gmtime(t))
    stage(server=('SERVER-STATE', z(t1)), save_when=z(t2),
          plan=[dict(DOWN[0], server_updated_at=z(t2))])
    sync()
    ck(int(os.stat(st).st_mtime) == t1 - t1 % 2 and int(os.stat(sv).st_mtime) == t2 - t2 % 2, 'both dated as on RomM: %d %d' % (
        int(os.stat(st).st_mtime) - t1, int(os.stat(sv).st_mtime) - t2))
    post('/__set', {'plan': []})
    ck('sync sent 0, got 0, 0 failed' in sync(), 'and nothing goes back for it')

    # RomM's library set up again: every game another number. The old ones
    # were kept for good and every sync failed for every game
    roms = S + '/roms'
    tsv, up = S + '/ud/romm/games.tsv', [{'action': 'upload', 'rom_id': 2, 'save_id': None, 'file_name': 'Tetris.srm'}]
    stage(save=('MY-SAVE', now - 9000), state=('MY-STATE', now - 9000), plan=up)
    put(tsv, '77\tGame Boy\tTetris.gb\n')
    out = sync()
    ck(read(tsv) == '2\tGame Boy\tTetris.gb\n' and ', 0 failed' in out and server_state().get(STATE) == 'MY-STATE',
       'a number RomM no longer has: matched again by name: %r' % read(tsv))
    # on a new server the old number can be another game's: never synced to it
    stage(save=('MY-SAVE', now - 9000), state=('MY-STATE', now - 9000), plan=[])
    put(tsv, '1\tGame Boy\tTetris.gb\n')
    put(S + '/ud/romm/games-of', 'dev-of-the-old-server\n')
    sync()
    ck(read(tsv) == '2\tGame Boy\tTetris.gb\n', "another game's number: matched again by name: %r" % read(tsv))
    ck({v['rom_id'] for v in post('/__state', {})['states'].values()} == {2}, "and nothing went to that game")
    # held against this server once: not asked game by game again
    post('/__set', {'plan': []})
    sync()
    ck(post('/__state', {})['asked_rom'] == [], 'then not game by game again')
    # what the separate review found (2026-12-24): good lines dropped
    # - one file of a game of several, downloaded alone: its own name
    stage(plan=[])
    put(tsv, '3\tTurboGrafx-16\tYs.bin\n')
    sync()
    ck('3\tTurboGrafx-16\tYs.bin\n' in read(tsv), 'one of a game\'s files stays its: %r' % read(tsv))
    # - one the player hides on RomM: out of the list, there all the same
    stage(state=('MY-STATE', now - 9000), plan=[])
    put(S + '/ud/romm/games-of', 'dev-brick-1\n')
    post('/__set', {'ids': [1, 3], 'plan': []})
    sync()
    ck(read(tsv) == '2\tGame Boy\tTetris.gb\n' and server_state().get(STATE) == 'MY-STATE', 'a hidden game stays: %r' % read(tsv))
    # - one renamed on RomM since, on a card from before this check: its bytes
    stage(state=('MY-STATE', now - 9000), plan=[])
    put(roms + '/Game Boy/Tetris.gb', 'TETRIS-GB')
    post('/__set', {'names': {'2': 'Called Something Else.gb'}, 'plan': []})
    sync()
    ck(read(tsv) == '2\tGame Boy\tTetris.gb\n' and server_state().get(STATE) == 'MY-STATE', 'one renamed there stays: %r' % read(tsv))
    # but neither its name nor its bytes, on such a card: another game's by
    # now, for all that can be told, so never by that number. And not put back
    # when the matching by name couldn't run (it was, and sent there for good)
    stage(state=('MY-STATE', now - 9000), plan=[])
    put(tsv, '1\tGame Boy\tTetris.gb\n1\tGame Boy\tZelda (USA).gb\n')
    post('/__set', {'noplat': True, 'plan': []})
    subprocess.run(['sh', 'tools/shot.sh', S, T + '/x.png', '--romm', 'sync'], cwd=ROOT, capture_output=True, env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'))
    ck(read(tsv) == '1\tGame Boy\tZelda (USA).gb\n' and server_state() == {}, 'nothing by a number that is another game\'s: %r %r' % (read(tsv), server_state()))
    post('/__set', {'plan': []})
    sync()
    ck('2\tGame Boy\tTetris.gb\n' in read(tsv) and [v['rom_id'] for v in post('/__state', {})['states'].values()] == [2],
       'and matched once it can be: %r' % read(tsv))
    # - another server, and it can't say which game a number is: nothing is
    # sent, where Tetris's save went to the game that has its old number
    stage(save=('MY-SAVE', now - 9000), state=('MY-STATE', now - 9000), plan=[])
    put(tsv, '1\tGame Boy\tTetris.gb\n')
    put(S + '/ud/romm/games-of', 'dev-of-the-old-server\n')
    post('/__set', {'rom_fail': True, 'plan': [dict(up[0], rom_id=1)]})
    was = len(post('/__state', {})['uploads'])
    r = subprocess.run(['sh', 'tools/shot.sh', S, T + '/x.png', '--romm', 'sync'], cwd=ROOT, capture_output=True, text=True, errors='replace',
                       env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'))
    ck('romm: sync sent' not in r.stdout + r.stderr and len(post('/__state', {})['uploads']) == was and server_state() == {}
       and read(tsv) == '1\tGame Boy\tTetris.gb\n', 'another server that can\'t say: no sync, nothing changed')

    # - one game alone RomM fails to give (500): the others sync all the same.
    # It stopped every game's, at each sync, on a card just updated
    stage(state=('MY-STATE', now - 9000), plan=[])
    put(tsv, '1\tGame Boy\tGone.gb\n2\tGame Boy\tTetris.gb\n')
    post('/__set', {'rom_broken': [1], 'plan': []})
    sync()
    ck(read(tsv) == '2\tGame Boy\tTetris.gb\n' and [v['rom_id'] for v in post('/__state', {})['states'].values()] == [2],
       'one broken there holds up no other: %r' % read(tsv))
    # - the same title for another console, by its file's ending
    stage(state=('MY-STATE', now - 9000), plan=[])
    put(tsv, '2\tGame Boy\tTetris.gb\n')
    post('/__set', {'names': {'2': 'Tetris.nes'}, 'plan': [], 'noplat': True})
    put(roms + '/Game Boy/Tetris.gb', 'NOT-THOSE-BYTES')
    subprocess.run(['sh', 'tools/shot.sh', S, T + '/x.png', '--romm', 'sync'], cwd=ROOT, capture_output=True, env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0'))
    ck(read(tsv) == '' and server_state() == {}, 'another console\'s of the same title is another game: %r' % read(tsv))
    # - no device id yet (registering failed at sign-in): it is asked for
    # before the numbers are checked, not after, which skipped the check
    stage(state=('MY-STATE', now - 9000), plan=[])
    dev = S + '/ud/romm/device'
    had = read(dev)
    ck(bool(had), 'the device id is where this check has it')
    os.unlink(dev)
    put(tsv, '1\tGame Boy\tTetris.gb\n')
    post('/__set', {'plan': []})
    sync()
    ck(read(tsv) == '2\tGame Boy\tTetris.gb\n' and [v['rom_id'] for v in post('/__state', {})['states'].values()] == [2],
       'no device id yet: checked all the same: %r' % read(tsv))
    put(dev, had)

    # no list of numbers, or none in it (a library being read again): as it was
    for how in ({'noids': True}, {'ids': [0]}):
        stage(state=('MY-STATE', now - 9000), plan=[])
        put(tsv, '2\tGame Boy\tTetris.gb\n')
        put(S + '/ud/romm/games-of', 'dev-brick-1\n')       # held against this server before
        post('/__set', dict(how, plan=[]))
        sync()
        ck(read(tsv).endswith('2\tGame Boy\tTetris.gb\n'), 'the games stay with %r: %r' % (how, read(tsv)))

    # RomM 4.9 has no address for a state by its number: 404, which was taken
    # for one deleted there. None came down, and another device's was written
    # over with nothing kept (seen on a real 4.9.2, 2026-12-24)
    for name in ('Tetris', 'A & B #1 100% (USA) é'):
        F = name + '.gb.1.state'
        P49 = STATES + '/' + F
        old = {60: {'rom_id': 2, 'file_name': F, 'content': 'THEIRS', 'updated_at': NEW}}
        stage(state=('MINE', now - 9000), name=name, plan=[])
        post('/__set', {'era': '4.9', 'plus': True, 'states': old, 'plan': []})
        sync()
        ck(read(P49) == 'THEIRS' and kept('/States') == ['MINE'], "4.9: a newer state comes down (%s): %r %r" % (name, read(P49), kept('/States')))
        old[60]['updated_at'] = OLD
        stage(state=('MINE', now), name=name, plan=[])
        post('/__set', {'era': '4.9', 'plus': True, 'states': old, 'plan': []})
        sync()
        ck(server_state().get(F) == 'MINE' and kept('/States') == ['THEIRS'], "4.9: another's is kept before mine goes over it: %r" % kept('/States'))

    # ---- Install on device (RomM 5.4), as the shelf's loop has it
    roms = S + '/roms'
    q = lambda *ids: [{'id': 'aaaa-%d' % i, 'rom_id': i} for i in ids]

    def installs(**env):
        r = subprocess.run(['sh', 'tools/shot.sh', S, T + '/x.png', '--romm', 'installs'], cwd=ROOT,
                           env=dict(os.environ, ASAN_OPTIONS='detect_leaks=0', **env), capture_output=True, text=True, errors='replace')
        return r.stdout + r.stderr, post('/__state', {})

    stage(plan=[])
    os.unlink(roms + '/Game Boy/Tetris.gb')
    post('/__set', {'installs_on': True, 'queue': q(2, 1, 3, 4, 999)})
    put(roms + '/Game Boy/Zelda (USA).gb', 'HERE')
    out, s = installs()
    ck(s['caps'] == [{'remote_install': True}], 'RomM is told games may be sent: %r' % s['caps'])
    ck(s['reports'] == [['aaaa-2', 'done', None], ['aaaa-1', 'already_installed', None], ['aaaa-3', 'done', None],
                        ['aaaa-4', 'failed', 'ChaOS has no shelf for this console'],
                        ['aaaa-999', 'failed', "The server doesn't have that"]], 'each answered: %r' % s['reports'])
    ck(read(roms + '/Game Boy/Tetris.gb') == 'TETRIS-GB' and read(roms + '/Game Boy/Zelda (USA).gb') == 'HERE'
       and read(roms + '/TurboGrafx-16/Ys I & II/Ys.bin') == 'BIN', 'the games are on their shelves, one there already left')
    ck('3\tTurboGrafx-16\tYs I & II/Ys.cue' in read(tsv), "and known as RomM's, for their saves")
    ck('dev-brick' not in out.replace(S, ''), "the device's number isn't in the log")
    out, s = installs()
    ck(len(s['caps']) == 1 and s['claims'] >= 2, 'told once, asked again: %r %r' % (s['caps'], s['claims']))
    # a folder left by an unpacking cut short isn't the game
    os.makedirs(roms + '/TurboGrafx-16/Ys I & II X')
    shutil.rmtree(roms + '/TurboGrafx-16/Ys I & II')
    os.makedirs(roms + '/TurboGrafx-16/Ys I & II')
    put(tsv, '2\tGame Boy\tTetris.gb\n')
    post('/__set', {'installs_on': True, 'queue': q(3)})
    out, s = installs()
    ck(s['reports'] == [['aaaa-3', 'done', None]] and read(roms + '/TurboGrafx-16/Ys I & II/Ys.bin') == 'BIN', 'an empty folder is filled: %r' % s['reports'])
    ck([n for n in os.listdir(roms + '/TurboGrafx-16') if n.startswith('.romm-')] == [], 'and nothing left over')
    # one that takes a while: beside the launcher, how far it is for the pill
    slow = b''.join(bytes([i]) * 100000 for i in range(20))
    raw = lambda n: open(roms + '/Game Boy/' + n, 'rb').read() if os.path.exists(roms + '/Game Boy/' + n) else None
    left = lambda: [n for n in os.listdir(roms + '/Game Boy') if '.part' in n]
    post('/__set', {'installs_on': True, 'queue': q(77)})
    out, s = installs()
    pc = [int(x) for x in re.findall(r'romm: pill: RomM (\d+)% . The Slow and Winding', out)]
    ck(raw('Slow.gb') == slow and s['reports'] == [['aaaa-77', 'done', None]], 'a slow one comes whole: %r' % s['reports'])
    ck(len(pc) >= 2 and pc == sorted(pc) and pc[-1] <= 99, 'and says how far: %r %r' % (pc, re.findall('pill: .*', out)))
    # a game played meanwhile: stopped, not a byte, then on to the end
    os.unlink(roms + '/Game Boy/Slow.gb')
    post('/__set', {'installs_on': True, 'queue': q(77)})
    out, s = installs(CHAOS_RINST_HOLD='2500')
    ck('romm: held: nothing came, stopped' in out, 'stopped for a game: %r' % re.findall('held: .*', out))
    ck(raw('Slow.gb') == slow and s['reports'] == [['aaaa-77', 'done', None]], 'and it comes whole after it: %r' % s['reports'])
    # the server hung up while it was stopped: on from what it has, or, from
    # one that can't do that, from the start; whole either way
    inc = lambda: [os.path.join(r, f) for r, _, fs in os.walk(S + '/ud/romm/incoming') for f in fs]
    for norange in (False, True):
        os.unlink(roms + '/Game Boy/Slow.gb')
        post('/__set', {'installs_on': True, 'queue': q(77), 'slow_cut': 1, 'slow_norange': norange})
        out, s = installs(CHAOS_RINST_HOLD='1500')
        ck(raw('Slow.gb') == slow and s['reports'] == [['aaaa-77', 'done', None]] and inc() == [], 'hung up on while stopped: %r %r' % (s['reports'], inc()))
        ck(s['slow_from'][0] == 0 and (s['slow_from'][1:] == [0, 0] if norange else len(s['slow_from']) == 2 and s['slow_from'][1] >= 100000),
           'goes on from where it was%s: %r' % (' only where it can' if norange else '', s['slow_from']))
    # nothing of a half of one is among the games, where Syncthing would send
    # it on; ended with the launcher, it is kept to go on from
    os.unlink(roms + '/Game Boy/Slow.gb')
    tmp = lambda: set(n for n in os.listdir('/tmp') if n.startswith('chaos-get-'))
    had = tmp()
    post('/__set', {'installs_on': True, 'queue': q(77)})
    out, s = installs(CHAOS_RINST_DROP='end')
    ck(raw('Slow.gb') is None and left() == [] and len(inc()) == 1 and s['reports'] == [], 'ended with the launcher: %r %r %r' % (left(), inc(), s['reports']))
    ck(tmp() == had, "the sign-in isn't left in /tmp: %r" % (tmp() - had))
    # turned off by its own row, or signed out, in the middle: ended, and the
    # rest of the queue with it, though the shelf goes on
    for how in ('off', 'out'):
        post('/__set', {'installs_on': True, 'queue': q(77, 2), 'slow_from': []})
        if os.path.exists(roms + '/Game Boy/Tetris.gb'):
            os.unlink(roms + '/Game Boy/Tetris.gb')
        out, s = installs(CHAOS_RINST_DROP=how)
        time.sleep(0.3)
        ck(raw('Slow.gb') is None and raw('Tetris.gb') is None and s['slow_asked'] == 1 and s['reports'] == [] and inc() == [] and left() == [],
           '%s in the middle: %r %r %r' % (how, s['slow_asked'], s['reports'], inc()))
        ck(subprocess.run(['pgrep', '-f', '--', '--romm-install aaaa-77'], capture_output=True).returncode != 0, 'and nothing of it runs on')
        if how == 'off':
            subprocess.run(['python3', '-c', "import sqlite3,sys,glob\nfor p in glob.glob(sys.argv[1]+'/ud/**/*.db',recursive=True):\n c=sqlite3.connect(p); "
                            "c.execute(\"insert or replace into settings values('romm_installs','1')\"); c.commit()", S], check=True)
            os.unlink(S + '/ud/romm/installs')
    stage(plan=[])
    os.unlink(roms + '/Game Boy/Tetris.gb')
    post('/__set', {'installs_on': True, 'queue': []})
    installs()                # its settings made
    # turned off on the Brick: RomM told, nothing asked for
    subprocess.run(['python3', '-c', "import sqlite3,sys,glob\nfor p in glob.glob(sys.argv[1]+'/ud/**/*.db',recursive=True):\n c=sqlite3.connect(p); "
                    "c.execute(\"insert or replace into settings values('romm_installs','0')\"); c.commit()", S], check=True)
    post('/__set', {'installs_on': True, 'queue': q(2)})
    out, s = installs()
    ck(s['caps'] == [{'remote_install': False}] and s['claims'] == 0 and s['reports'] == [], 'off: said, and not asked: %r' % [s['caps'], s['claims']])
    # an older RomM: asked once whether it has it, never for a queue
    stage(plan=[])
    post('/__set', {'installs_old': True, 'queue': q(2)})
    out, s = installs()
    ck(len(s['caps']) == 1 and s['claims'] == 0 and not os.path.exists(S + '/ud/romm/installs'), 'an older RomM: %r' % [s['caps'], s['claims']])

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

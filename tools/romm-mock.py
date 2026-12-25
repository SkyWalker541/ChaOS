#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: a stand-in RomM server, for `make check-romm` (tools/romm-check.c).

    tools/romm-mock.py PORT [--old]

Answers the parts of RomM's API ChaOS uses (src/romm.h), as RomM 5 does, or
with --old as RomM 4 does (no device pairing, a pairing code instead): a
user, two platforms with games (one of them in several files), firmware, and
save sync with the server's plan. Pairing is approved on the second poll.
State lives for the life of the process; POST /__state shows it."""
import calendar, hashlib, io, json, re, sys, time, zipfile
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import urlparse, parse_qs, unquote

OLD = '--old' in sys.argv
TOKEN = 'rmm_testtoken'
state = {'polls': 0, 'saves': {}, 'next_save': 1, 'uploads': [], 'downloaded': [], 'completed': [],
         'devices': [], 'synced': set(), 'era': '5.5', 'strict': None}
# a server save for rom 2, newer than anything the device has
state['saves'][41] = {'id': 41, 'rom_id': 2, 'file_name': 'Tetris.srm', 'content': b'SERVER-SAVE'}
# ChaOS 2.7.3: states, by id, as /api/states keeps them
state['states'] = {60: {'id': 60, 'rom_id': 2, 'file_name': 'Tetris.gb.1.state', 'content': b'SERVER-STATE',
                        'updated_at': '2026-11-20T10:00:00.123456+00:00'}}
# rom 3: a server naming states out of the folder (ChaOS 2.8.1: refused)
for sid, name in ((57, 'Pac-Man.gb.1.state'), (58, '../../escape.state'), (59, '.hidden'),
                  (56, 'sub/dir.state')):
    state['states'][sid] = {'id': sid, 'rom_id': 3, 'file_name': name, 'content': b'X',
                            'updated_at': '2026-11-20T10:00:00+00:00'}
state['next_state'] = 61


def part_of(raw, name):
    # the file in a multipart body under form field `name`
    i = raw.find(b'name="' + name + b'"')
    if i < 0:
        return None
    j = raw.find(b'\r\n\r\n', i)
    k = raw.find(b'\r\n--', j)
    return raw[j + 4:k] if j >= 0 and k >= 0 else None


def cleaned(name):
    """RomM's sanitize_filename (backend/utils/filesystem.py): 4.9 takes a + out
    of a name, newer ones leave it ('plus' set)"""
    name = re.sub(r'[\\/:|]', '-', name.replace('%22', '"'))
    return re.sub(r'[*?"<>]' if state.get('plus') else r'[*?"<>+]', '', name).strip()


PLATFORMS = [
    {'id': 1, 'slug': 'gb', 'fs_slug': 'gb', 'name': 'Game Boy', 'custom_name': '', 'rom_count': 2, 'firmware_count': 1},
    {'id': 2, 'slug': 'tg16', 'fs_slug': 'tg16', 'name': 'TurboGrafx-16', 'custom_name': 'PC Engine',
     'rom_count': 1, 'firmware_count': 0},
    {'id': 3, 'slug': 'ps2', 'fs_slug': 'ps2', 'name': 'PlayStation 2', 'custom_name': '', 'rom_count': 9, 'firmware_count': 0},
]
ROMS = [
    {'id': 1, 'platform_id': 1, 'name': 'Link\'s "Awakening"', 'fs_name': 'Zelda (USA).gb', 'fs_size_bytes': 12,
     'has_multiple_files': False, 'path_cover_small': '/assets/romm/resources/roms/1/1/cover/small.png?ts=2026-12-24 07:29:19',  # a space, as RomM's
     'files': [{'id': 7, 'file_name': 'Zelda manual.pdf', 'category': 'manual'},
               {'id': 8, 'file_name': 'Zelda (USA).gb', 'category': None}]},
    {'id': 2, 'platform_id': 1, 'name': 'Tetris', 'fs_name': 'Tetris.gb', 'fs_size_bytes': 9,
     'has_multiple_files': False, 'url_cover': 'https://images.igdb.com/t.jpg',
     'files': [{'id': 9, 'file_name': 'Tetris.gb'}]},
    {'id': 4, 'platform_id': 3, 'name': 'Elsewhere', 'fs_name': 'Elsewhere.iso', 'fs_size_bytes': 9, 'has_multiple_files': False,
     'files': [{'id': 12, 'file_name': 'Elsewhere.iso'}]},
    {'id': 3, 'platform_id': 2, 'name': 'Ys Book I & II', 'fs_name': 'Ys I & II', 'fs_size_bytes': 30,
     'has_multiple_files': True, 'files': [{'id': 10, 'file_name': 'Ys.cue'}, {'id': 11, 'file_name': 'Ys.bin'}]},
]
CONTENT = {8: b'ZELDA-ROM-12', 9: b'TETRIS-GB'}
# Reached by its number only: a game that takes two seconds to come, for one
# sent from RomM's page (rommsync-check). 'slow_cut': the server hangs up in
# the middle that many times first.
SLOW = {'id': 77, 'platform_id': 1, 'name': 'The Slow and Winding Tale of a Brick', 'fs_name': 'Slow.gb', 'fs_size_bytes': 2000000,
        'has_multiple_files': False, 'files': [{'id': 78, 'file_name': 'Slow.gb', 'file_size_bytes': 2000000}]}

# Paging (ChaOS 2.7.8): platforms the list reaches by id, not shown in
# /api/platforms. 4: 282 PlayStation games, each listing many files, so 100
# of them pass ChaOS's 1 MB reply (a tester's list stopped at 42 of 282);
# 5: a server that caps a page at 30; 6: pages without a total.
BIG = [{'id': 1000 + i, 'platform_id': 4, 'name': 'PS Game %03d' % i, 'fs_name': 'PS Game %03d' % i,
        'fs_size_bytes': 700000000, 'has_multiple_files': True,
        'files': [{'id': 100000 + i * 40 + f, 'file_name': 'PS Game %03d (Disc %d) (Track %02d).bin' % (i, f // 20 + 1, f % 20),
                   'category': None, 'file_path': 'roms/psx/PS Game %03d/' % i + 'x' * 160} for f in range(40)]}
       for i in range(282)]
CAPPED = [{'id': 5000 + i, 'platform_id': 5, 'name': 'Capped %03d' % i, 'fs_name': 'Capped %03d.nes' % i,
           'fs_size_bytes': 9, 'has_multiple_files': False, 'files': [{'id': 50000 + i, 'file_name': 'Capped %03d.nes' % i}]}
          for i in range(75)]
NOTOTAL = [{'id': 6000 + i, 'platform_id': 6, 'name': 'Bare %03d' % i, 'fs_name': 'Bare %03d.nes' % i,
            'fs_size_bytes': 9, 'has_multiple_files': False, 'files': [{'id': 60000 + i, 'file_name': 'Bare %03d.nes' % i}]}
           for i in range(130)]


class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def date_time_string(self, timestamp=None):
        import time as _t
        return super().date_time_string((timestamp or _t.time()) + state.get('skew', 0))

    def send(self, code, obj=None, raw=None, ctype='application/json'):
        body = raw if raw is not None else json.dumps(obj).encode()
        self.send_response(code)
        self.send_header('Content-Type', ctype)
        self.send_header('Content-Length', str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def authed(self):
        if self.headers.get('Authorization') != 'Bearer ' + TOKEN:
            self.send(401, {'detail': 'Not authenticated'})
            return False
        return True

    def body(self):
        n = int(self.headers.get('Content-Length') or 0)
        return self.rfile.read(n) if n else b''

    def do_GET(self):
        u = urlparse(self.path)
        q = parse_qs(u.query)
        p = u.path
        if p.startswith('/assets/'):
            return self.send(200, raw=b'\x89PNG cover', ctype='image/png')
        # The clock check before Save Sync (ChaOS 2.7.9): the server's Date,
        # set N seconds off by /mock/skew/N
        if p.startswith('/mock/skew/'):
            state['skew'] = int(p.rsplit('/', 1)[1])
            return self.send(200, {})
        if p == '/api/heartbeat':
            return self.send(200, {'SYSTEM': {'VERSION': '4.4.0'}})
        if not self.authed():
            return
        if p == '/api/users/me':
            return self.send(200, {'id': 1, 'username': 'player'})
        if p == '/api/platforms' and state.get('noplat'):
            return self.send(500, {'detail': 'made to fail'})
        if p == '/api/platforms':
            # a big collection's: a hundred others by name before ChaOS's
            return self.send(200, ([{'id': 500 + i, 'slug': 'other-%d' % i, 'fs_slug': 'other-%d' % i, 'name': 'Other %d' % i,
                                     'custom_name': '', 'rom_count': 1, 'firmware_count': 0} for i in range(100)]
                                   if state.get('many') else []) + PLATFORMS)
        if p == '/api/roms':
            pid = int((q.get('platform_ids') or q.get('platform_id') or ['0'])[0])
            off, lim = int(q.get('offset', ['0'])[0]), int(q.get('limit', ['50'])[0])
            state.setdefault('pages', []).append((pid, off, lim))
            if pid == 6:
                return self.send(200, {'items': NOTOTAL[off:off + lim], 'limit': lim, 'offset': off})
            if pid == 5:
                lim = min(lim, 30)
            items = BIG if pid == 4 else CAPPED if pid == 5 else [dict(r, **({'name': state['names'][str(r['id'])], 'fs_name': state['names'][str(r['id'])], 'files': [dict(r['files'][0], file_name=state['names'][str(r['id'])])]} if str(r['id']) in (state.get('names') or {}) else {})) for r in ROMS if r['platform_id'] == pid]
            return self.send(200, {'items': items[off:off + lim], 'total': len(items), 'limit': lim, 'offset': off})
        if p == '/api/roms/identifiers':
            if state.get('noids'):
                return self.send(500, {'detail': 'made to fail'})
            return self.send(200, state.get('ids') or [r['id'] for r in ROMS])
        if p.startswith('/api/roms/') and '/content/' in p:
            rid = int(p.split('/')[3])
            if rid == 77:
                state['slow_asked'] = state.get('slow_asked', 0) + 1
                cut = state.get('slow_cut', 0) > 0
                if cut:
                    state['slow_cut'] -= 1
                whole = b''.join(bytes([i]) * 100000 for i in range(20))
                at = self.headers.get('Range') if not state.get('slow_norange') else None
                at = int(at.split('=')[1].split('-')[0]) if at else 0
                state.setdefault('slow_from', []).append(at)
                self.send_response(206 if at else 200)
                if at:
                    self.send_header('Content-Range', 'bytes %d-1999999/2000000' % at)
                self.send_header('Content-Length', str(2000000 - at))
                self.end_headers()
                try:
                    for i in range(at, 600000 if cut else 2000000, 100000):
                        self.wfile.write(whole[i:min(i + 100000, 600000 if cut else 2000000)])
                        self.wfile.flush()
                        time.sleep(0.1)
                except OSError:
                    pass
                self.close_connection = True
                return
            rom = next(r for r in ROMS if r['id'] == rid)
            if rom['has_multiple_files']:
                b = io.BytesIO()
                with zipfile.ZipFile(b, 'w') as z:
                    z.writestr('Ys.cue', 'FILE "Ys.bin" BINARY\n')
                    z.writestr('Ys.bin', 'BIN')
                return self.send(200, raw=b.getvalue(), ctype='application/zip')
            fid = int(q.get('file_ids', ['0'])[0])
            return self.send(200, raw=CONTENT[fid], ctype='application/octet-stream')
        # the test's own name for game 2 (rommsync-check's), and games given
        # each other's numbers: a library set up again
        def named(r):
            pf = next((x for x in PLATFORMS if x['id'] == r['platform_id']), {})
            r = dict(r, platform_slug=pf.get('slug', ''), platform_fs_slug=pf.get('fs_slug', ''))
            n = (state.get('names') or {}).get(str(r['id']))
            r['files'] = [dict(f, md5_hash=hashlib.md5(CONTENT.get(f['id'], b'?')).hexdigest()) for f in r['files']]
            return dict(r, name=n, fs_name=n, files=[dict(r['files'][0], file_name=n)]) if n else r
        if p.startswith('/api/roms/') and p.count('/') == 3:
            # a game, with its files (the file picker, ChaOS 2.7.8)
            rid = int(p.split('/')[3])
            rom = next((named(r) for r in ROMS + BIG + [SLOW] if r['id'] == rid), None)
            if rid == 77 and state.get('slow_name'):
                rom = dict(rom, fs_name=state['slow_name'], files=[dict(rom['files'][0], file_name=state['slow_name'])])
            state.setdefault('asked_rom', []).append(rid)
            if state.get('rom_fail'):
                return self.send(int(state['rom_fail']) if state['rom_fail'] is not True else 503, {'detail': 'made to fail'})
            if rid in (state.get('rom_broken') or []):
                return self.send(500, {'detail': 'made to fail'})
            if not rom:
                return self.send(404, {'detail': 'Not found'})
            return self.send(200, dict(rom, files=[dict(f, file_size_bytes=f.get('file_size_bytes', 1536))
                                                   for f in rom['files']]))
        if p == '/api/firmware':
            if q.get('platform_id') == ['1']:
                return self.send(200, [{'id': 5, 'file_name': 'gb_bios.bin', 'file_size_bytes': 4, 'md5_hash': 'x'},
                                       {'id': 6, 'file_name': '../evil.bin', 'file_size_bytes': 4}])
            return self.send(200, [])
        if p.startswith('/api/firmware/') and '/content/' in p:
            return self.send(200, raw=b'BIOS', ctype='application/octet-stream')
        if state.get('fail', {}).get(p) == 'cut':
            # a connection that drops twelve bytes in
            self.send_response(200)
            self.send_header('Content-Length', '500')
            self.end_headers()
            self.wfile.write(b'[{"id": 41, ')
            self.close_connection = True
            return
        if p == '/api/saves':
            rid = int(q.get('rom_id', ['0'])[0])
            return self.send(200, [{'id': v['id'], 'rom_id': v['rom_id'], 'file_name': v['file_name'], 'slot': v.get('slot'),
                                    'updated_at': v.get('updated_at', '2026-11-20T10:00:00+00:00'),
                                    'file_size_bytes': len(v['content'])}
                                   for v in state['saves'].values() if v['rom_id'] == rid])
        if p == '/api/states':
            # no rom_id: every one, as RomM 4.9 to 5.5 answer
            rid = int(q['rom_id'][0]) if 'rom_id' in q else None
            state.setdefault('asked', []).append(rid)
            return self.send(200, [{'id': v['id'], 'rom_id': v['rom_id'], 'file_name': v['file_name'],
                                    'updated_at': v['updated_at'], 'file_size_bytes': len(v['content']),
                                    # 4.9 hands it out by its file's path, as it is; 5.0 on by its number
                                    'download_path': '/api/raw/assets/users/x/states/gb/%d/%s?timestamp=%s' % (v['rom_id'], v['file_name'], v['updated_at'])
                                    if state.get('era') == '4.9' else '/api/states/%d/content?timestamp=x' % v['id']}
                                   for v in state['states'].values() if rid is None or v['rom_id'] == rid])
        gone = state.get('fail', {}).get('gone')
        if gone and p == '/api/states/%d/content' % gone:
            return self.send(404, {'detail': 'Not Found'})
        for k in state.get('fail', {}):
            if p == k and isinstance(state['fail'][k], int) and state['fail'][k] > 0:
                state['fail'][k] -= 1
                return self.send(500, {'detail': 'made to fail'})
        if state.get('era') == '4.9' and p.startswith('/api/states/'):
            return self.send(404, {'detail': 'Not Found'})
        if p.startswith('/api/raw/assets/') and state.get('era') == '4.9':
            rid, fn = unquote(p).split('/')[-2:]
            v = next((v for v in state['states'].values() if str(v['rom_id']) == rid and v['file_name'] == fn), None)
            return self.send(200, raw=v['content'], ctype='application/octet-stream') if v else self.send(404, {'detail': 'Asset not found'})
        if p.startswith('/api/states/') and p.endswith('/content'):
            v = state['states'].get(int(p.split('/')[3]))
            if not v:
                return self.send(404, {'detail': 'Not Found'})
            self.send(200, raw=v['content'], ctype='application/octet-stream')
            if state.get('race'):      # another device's, the moment after
                v.update(content=state['race'].encode(), updated_at='2031-01-01T00:00:00+00:00')
                state['race'] = None
            return
        if p.startswith('/api/saves/') and p.endswith('/content'):
            sid = int(p.split('/')[3])
            return self.send(200, raw=state['saves'][sid]['content'], ctype='application/octet-stream')
        self.send(404, {'detail': 'Not Found'})

    def do_POST(self):
        u = urlparse(self.path)
        q = parse_qs(u.query)
        p = u.path
        raw = self.body()
        if p == '/__set':
            # tools/rommsync-check.py: this server's saves and states, and how
            # many times each path (its start) answers 500 first
            j = json.loads(raw)
            for k in ('saves', 'states'):
                if k in j:
                    state[k] = {int(i): dict(v, id=int(i), content=v['content'].encode()) for i, v in j[k].items()}
            state['fail'] = j.get('fail', {})
            state['plan'] = j.get('plan')
            state['race'] = j.get('race')
            state['plus'] = j.get('plus')
            state['many'] = j.get('many')
            state['ids'], state['noids'], state['asked'], state['asked_rom'] = j.get('ids'), j.get('noids'), [], []
            state['queue'], state['installs_on'], state['installs_old'] = j.get('queue', []), j.get('installs_on'), j.get('installs_old')
            state['slow_asked'], state['slow_cut'], state['slow_name'] = 0, j.get('slow_cut', 0), j.get('slow_name')
            state['slow_from'], state['slow_norange'] = [], j.get('slow_norange')
            state['reports'], state['caps'], state['claims'] = [], [], 0
            state['rom_fail'], state['noplat'] = j.get('rom_fail'), j.get('noplat')
            state['rom_broken'] = j.get('rom_broken')
            if 'names' in j:
                state['names'] = j['names']
            state['downloaded'], state['completed'], state['noslot'] = [], [], 0
            # 'era' 4.9: content an older version holds comes back as that one
            # (5.5 makes it the slot's); 'strict': a device's upload over a
            # slot's save it never synced is refused, as both do
            state['era'], state['strict'] = j.get('era', '5.5'), j.get('strict')
            state['synced'] = set(tuple(x) for x in j.get('synced', []))
            return self.send(200, {})
        if p == '/__state':
            s = dict(state)
            s['synced'] = sorted(state['synced'])
            s['saves'] = {k: {kk: (vv.decode() if isinstance(vv, bytes) else vv) for kk, vv in v.items()}
                          for k, v in state['saves'].items()}
            s['states'] = {k: {kk: (vv.decode() if isinstance(vv, bytes) else vv) for kk, vv in v.items()}
                           for k, v in state['states'].items()}
            return self.send(200, s)
        if p == '/api/auth/device/init':
            if OLD:
                return self.send(404, {'detail': 'Not Found'})
            # RomM 5.4's DeviceAuthInitPayload: client_device_identifier,
            # name, client and requested_scopes are required, refused as
            # FastAPI refuses a body (a user's 422, 2026-11-23)
            body = json.loads(raw)
            state['init'] = body
            for need in ('client_device_identifier', 'name', 'client', 'requested_scopes'):
                if not body.get(need):
                    return self.send(422, {'detail': [{'type': 'missing', 'loc': ['body', need],
                                                       'msg': 'Field required', 'input': None}]})
            return self.send(201, {'device_code': 'dc-1', 'user_code': 'WXYZ-1234',
                                   'verification_path': '/pair/device',
                                   'verification_path_complete': '/pair/device?user_code=WXYZ-1234',
                                   'expires_in': 600, 'interval': 1})
        if p == '/api/auth/device/token':
            state['polls'] += 1
            if json.loads(raw).get('device_code') != 'dc-1':
                return self.send(400, {'detail': 'invalid_grant'})
            if state['polls'] < 2:
                return self.send(400, {'detail': 'authorization_pending'})
            return self.send(200, {'access_token': TOKEN, 'device_id': 'dev-brick-1', 'scopes': [],
                                   'expires_at': None})
        if p == '/api/client-tokens/exchange':
            if json.loads(raw).get('code') == 'ABCD1234':
                return self.send(200, {'raw_token': TOKEN, 'name': 'ChaOS', 'scopes': []})
            return self.send(400, {'detail': 'Invalid or expired pairing code'})
        if not self.authed():
            return
        if p == '/api/devices':
            state['devices'].append(json.loads(raw))
            return self.send(201, {'device_id': 'dev-brick-2', 'name': 'x'})
        if re.fullmatch('/api/devices/[^/]+/installs/claim', p):
            # RomM 5.4: every request there is, taken, till each is answered
            state['claims'] = state.get('claims', 0) + 1
            if not state.get('installs_on'):
                return self.send(404, {'detail': 'Installing on devices is disabled on this server.'})
            return self.send(200, [dict(r, user_id=1, device_id=p.split('/')[3], file_ids=[1], status='taken', reason=None)
                                   for r in state.get('queue', [])])
        if p == '/api/sync/negotiate':
            req = json.loads(raw)
            ops = []
            for s in req['saves']:
                ops.append({'action': 'upload', 'rom_id': s['rom_id'], 'save_id': None,
                            'file_name': s['file_name'], 'reason': 'device newer'})
            ops.append({'action': 'download', 'rom_id': 2, 'save_id': 41, 'file_name': 'Tetris.srm',
                        'reason': 'server newer'})
            ops.append({'action': 'download', 'rom_id': 999, 'save_id': 42, 'file_name': 'Other.srm',
                        'reason': 'not here'})
            state['negotiated'] = req
            if state.get('plan') is not None:
                ops = state['plan']
            if state.get('fail', {}).get('plan') == 'cut':
                # as much as fitted: the last op half there, its game's number too
                b = json.dumps({'session_id': 77, 'operations': ops}).encode()
                return self.send(200, raw=b[:b.rfind(b'"rom_id": ') + len(b'"rom_id": 2')])
            return self.send(200, {'session_id': 77, 'operations': ops, 'total_upload': len(req['saves']),
                                   'total_download': 2, 'total_conflict': 0, 'total_no_op': 0})
        if p == '/api/saves':
            ctype = self.headers.get('Content-Type', '')
            ok = 'multipart/form-data' in ctype and b'name="saveFile"' in raw
            fn = raw.split(b'filename="', 1)[1].split(b'"', 1)[0].decode() if b'filename="' in raw else ''
            rid = int(q.get('rom_id', ['0'])[0])
            slot = q.get('slot', [None])[0]
            if ok and slot:
                # in a slot, as RomM 4.9 to 5.5 keep them (tried on real
                # servers, 2026-12-11; its plan, though, is the test's own):
                # each new content a version of its own,
                # named with the time it came; the slot's save is its newest;
                # what the slot's newest already holds isn't stored again; and
                # one changed since this device last had it is refused, unless
                # overwrite
                mine = [v for v in state['saves'].values() if v['rom_id'] == rid and v.get('slot') == slot]
                head = max(mine, key=lambda v: (v.get('updated_at') or '', v['id'])) if mine else None
                data = part_of(raw, b'saveFile')
                dev = q.get('device_id', [''])[0]
                over = q.get('overwrite') == ['true']
                if head and not over and (head.get('stale') or
                                          state.get('strict') and (dev, head['id']) not in state['synced']):
                    return self.send(409, {'detail': 'Slot has a newer save since your last sync'})
                if head and head['content'] == data:
                    state['synced'].add((dev, head['id']))
                    return self.send(200, {'id': head['id'], 'updated_at': head.get('updated_at')})
                old = [v for v in mine if v['content'] == data]
                if old and not over:
                    v = old[0]
                    if state.get('era') != '4.9':      # 5.5: made the slot's
                        v['updated_at'] = time.strftime('%Y-%m-%dT%H:%M:%S+00:00', time.gmtime())
                        state['synced'].add((dev, v['id']))
                    return self.send(200, {'id': v['id'], 'updated_at': v.get('updated_at')})
                # dated when it came, as RomM dates it; 'next' to make it otherwise
                when = (head or {}).get('next') or time.strftime('%Y-%m-%dT%H:%M:%S+00:00', time.gmtime())
                sid = max([state['next_save']] + [v['id'] + 1 for v in state['saves'].values()])
                state['next_save'] = sid + 1
                stem = fn.rsplit('.', 1)[0]
                state['saves'][sid] = {'id': sid, 'rom_id': rid, 'slot': slot, 'content': data, 'updated_at': when,
                                       'file_name': '%s [2026-12-06_00-00-%02d-000].srm' % (stem, sid % 60)}
                if (head or {}).get('next'):     # a server dating every one ahead: the next a second on
                    t = time.strptime(when[:19], '%Y-%m-%dT%H:%M:%S')
                    state['saves'][sid]['next'] = time.strftime('%Y-%m-%dT%H:%M:%S+00:00', time.gmtime(calendar.timegm(t) + 1))
                state['synced'].add((dev, sid))
                state['uploads'].append({'rom_id': str(rid), 'device_id': dev, 'ok': True,
                                         'slot': slot, 'has': data.count(b'LOCAL-SAVE') > 0})
                return self.send(200, {'id': sid, 'updated_at': when})
            # no slot: archival, written over the one of that name. ChaOS
            # sends a slot since 2.8.14-test: one without is counted
            state['noslot'] = state.get('noslot', 0) + 1
            for v in state['saves'].values():
                if ok and v['rom_id'] == rid and v['file_name'] == fn and not v.get('slot'):
                    # RomM's: one changed since this device last had it
                    if v.get('stale') and q.get('overwrite') != ['true']:
                        return self.send(409, {'detail': 'Save has been updated since your last sync'})
                    when = v.get('next', '2026-12-06T00:00:00+00:00')
                    v.update(content=part_of(raw, b'saveFile'), updated_at=when, stale=False)
                    return self.send(201, {'id': v['id'], 'updated_at': when})
            state['uploads'].append({'rom_id': q.get('rom_id', [''])[0], 'device_id': q.get('device_id', [''])[0],
                                     'ok': ok, 'has': raw.count(b'LOCAL-SAVE') > 0})
            return self.send(201 if ok else 400, {'id': 50})
        if p == '/api/states':
            data = part_of(raw, b'stateFile')
            fn = raw.split(b'filename="', 1)[1].split(b'"', 1)[0].decode() if b'filename="' in raw else ''
            if data is None or not fn:
                return self.send(400, {'detail': 'no stateFile'})
            fn = cleaned(fn)
            # written over one of that name, as RomM does, whoever's it was
            for v in state['states'].values():
                if v['rom_id'] == int(q.get('rom_id', ['0'])[0]) and v['file_name'] == fn:
                    v.update(content=data, updated_at='2026-11-21T09:00:00+00:00')
                    return self.send(201, {'id': v['id'], 'updated_at': v['updated_at']})
            sid = state['next_state']
            state['next_state'] += 1
            state['states'][sid] = {'id': sid, 'rom_id': int(q.get('rom_id', ['0'])[0]), 'file_name': fn,
                                    'content': data, 'updated_at': '2026-11-21T09:00:00+00:00'}
            return self.send(201, {'id': sid})
        if p.startswith('/api/saves/') and p.endswith('/downloaded'):
            # RomM: device_id: str = Body(..., embed=True)
            if not json.loads(raw or b'{}').get('device_id'):
                return self.send(422, {'detail': [{'type': 'missing', 'loc': ['body', 'device_id'],
                                                   'msg': 'Field required', 'input': None}]})
            state['downloaded'].append(int(p.split('/')[3]))
            state.setdefault('synced', set()).add((json.loads(raw)['device_id'], int(p.split('/')[3])))
            return self.send(200, {})
        if p.startswith('/api/sync/sessions/') and p.endswith('/complete'):
            state['completed'].append(json.loads(raw))
            return self.send(200, {'session': {'id': 77}})
        self.send(404, {'detail': 'Not Found'})


    def do_PUT(self):
        u = urlparse(self.path)
        p = u.path
        raw = self.body()
        if not self.authed():
            return
        if state.get('fail', {}).get('PUT'):
            return self.send(413, {'detail': 'made to fail'})
        if re.fullmatch('/api/devices/[^/]+/installs/[^/]+', p):
            rid, j = p.split('/')[5], json.loads(raw)
            if rid not in [r['id'] for r in state.get('queue', [])]:
                return self.send(404, {'detail': 'gone'})
            state['queue'] = [r for r in state['queue'] if r['id'] != rid]
            state.setdefault('reports', []).append([rid, j['status'], j.get('reason')])
            return self.send(200, {'id': rid, 'status': j['status']})
        if p.startswith('/api/devices/') and 'capabilities' in json.loads(raw):
            # told what the device can do: 5.4 on says it back, older ones drop it
            state.setdefault('caps', []).append(json.loads(raw)['capabilities'])
            return self.send(200, dict({'id': p.split('/')[3]}, **({} if state.get('installs_old') else
                                                                  {'capabilities': json.loads(raw)['capabilities']})))
        if p.startswith('/api/devices/'):
            # RomM's DeviceUpdatePayload (4.9 to 5.5): ChaOS sets sync_mode
            if state.get('fail', {}).get('device'):
                return self.send(500, {'detail': 'made to fail'})
            state.setdefault('modes', []).append([p.split('/')[3], json.loads(raw).get('sync_mode')])
            return self.send(200, {'id': p.split('/')[3]})
        if p.startswith('/api/states/'):
            v = state['states'].get(int(p.split('/')[3]))
            data = part_of(raw, b'stateFile')
            if not v or data is None:
                return self.send(404 if not v else 400, {'detail': 'no'})
            v['content'] = data
            v['updated_at'] = '2026-11-21T09:30:00+00:00'
            return self.send(200, {'id': v['id']})
        self.send(404, {'detail': 'Not Found'})


if __name__ == '__main__':
    ThreadingHTTPServer(('127.0.0.1', int(sys.argv[1])), H).serve_forever()

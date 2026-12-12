#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: a RomM address typed without http:// or https:// (src/main.c's
romm_server_typed), on the real launcher (native), against a server here that
answers in https and one that answers in plain http.

Broken until 2.8.14-test (a user, 2026-12-11): an address with no scheme was
always taken as http://, and the address shown to edit left out the one kept,
so an https server came back as http:// once OK was pressed. On an https-only
server (most out of the house) the sign-in then failed."""
import http.server, os, shutil, socket, ssl, subprocess, sys, tempfile, threading

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
T = tempfile.mkdtemp(prefix='rommurl')
S = T + '/s'
bad = good = 0


def ck(ok, what):
    global bad, good
    if ok:
        good += 1
    else:
        bad += 1
        print('  FAIL', what)


class H(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        b = b'{"SYSTEM": {"VERSION": "5.5.2"}}' if self.path == '/api/heartbeat' else b'{}'
        self.send_response(200 if self.path == '/api/heartbeat' else 404)
        self.send_header('Content-Type', 'application/json')
        self.send_header('Content-Length', str(len(b)))
        self.end_headers()
        self.wfile.write(b)

    def log_message(self, *a):
        pass


def serve(tls):
    s = http.server.ThreadingHTTPServer(('127.0.0.1', 0), H)
    if tls:
        c = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        c.load_cert_chain(T + '/srv.pem', T + '/srv.key')
        s.socket = c.wrap_socket(s.socket, server_side=True)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s.server_address[1]


def free_port():
    with socket.socket() as k:
        k.bind(('127.0.0.1', 0))
        return k.getsockname()[1]


def typed(text, kept=None, token=None):
    """the address typed, on a card that kept `kept` (signed in with `token`):
    what is kept after, and whether still signed in"""
    subprocess.run(['sh', 'tools/mkstage.sh', S], cwd=ROOT, check=True, stdout=subprocess.DEVNULL)
    os.makedirs(S + '/ud/romm', exist_ok=True)
    shutil.copy(T + '/ca.pem', S + '/root/cacert.pem')   # the launcher's own (net_set_ca_path)
    for f, v in (('server', kept), ('token', token), ('user', token and 'player')):
        if v:
            with open(S + '/ud/romm/' + f, 'w') as o:
                o.write(v + '\n')
    e = dict(os.environ, ASAN_OPTIONS='detect_leaks=0', CHAOS_ROMM_TYPED=text)
    r = subprocess.run(['sh', 'tools/shot.sh', S, T + '/x.png', '--romm', 'server'], cwd=ROOT, env=e,
                       capture_output=True, text=True, errors='replace')
    out = r.stdout + r.stderr
    try:
        with open(S + '/ud/romm/server') as f:
            now = f.read().strip()
    except OSError:
        now = ''
    return now, 'signed in' in out, out


def main():
    # a CA of this check's own, and the server's certificate from it
    o = lambda *a: subprocess.run(['openssl'] + list(a), cwd=T, check=True, capture_output=True)
    o('req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-keyout', 'ca.key', '-out', 'ca.pem', '-days', '2',
      '-subj', '/CN=rommurl-check CA')
    o('req', '-newkey', 'rsa:2048', '-nodes', '-keyout', 'srv.key', '-out', 'srv.csr', '-subj', '/CN=127.0.0.1')
    with open(T + '/ext', 'w') as f:
        f.write('subjectAltName=IP:127.0.0.1\n')
    o('x509', '-req', '-in', 'srv.csr', '-CA', 'ca.pem', '-CAkey', 'ca.key', '-CAcreateserial', '-out', 'srv.pem',
      '-days', '2', '-extfile', 'ext')
    tls, plain, none = serve(True), serve(False), free_port()

    now, _, out = typed('127.0.0.1:%d' % tls)
    ck(now == 'https://127.0.0.1:%d' % tls, 'an https server typed bare is kept at https: %r' % now)
    now, _, _ = typed('127.0.0.1:%d' % plain)
    ck(now == 'http://127.0.0.1:%d' % plain, 'a plain one at http, as on a home network: %r' % now)
    now, _, _ = typed('http://127.0.0.1:%d' % tls)
    ck(now == 'http://127.0.0.1:%d' % tls, 'a scheme typed is kept as typed: %r' % now)
    now, signed, _ = typed('  127.0.0.1:%d/ ' % tls, kept='https://127.0.0.1:%d' % tls, token='rmm_x')
    ck(now == 'https://127.0.0.1:%d' % tls and signed, 'the same https server again: kept, still signed in: %r' % now)
    # one answering both ways, signed in at http: retyped bare, it stays so
    both = serve(False)
    now, signed, _ = typed('127.0.0.1:%d' % both, kept='http://127.0.0.1:%d' % both, token='rmm_x')
    ck(now == 'http://127.0.0.1:%d' % both and signed, 'signed in at http, retyped bare: kept, signed in: %r' % now)
    # nothing answering: the server kept stays, signed in; a new one as before
    now, signed, out = typed('127.0.0.1:%d' % none, kept='https://127.0.0.1:%d' % none, token='rmm_x')
    ck(now == 'https://127.0.0.1:%d' % none and signed and 'unanswered' in out,
       'no answer, the same server: kept as it was, signed in: %r %r' % (now, signed))
    now, _, _ = typed('127.0.0.1:%d' % none)
    ck(now == 'http://127.0.0.1:%d' % none, 'no answer, a new one: http, as before: %r' % now)
    now, _, out = typed('has space.local')
    ck(now == '', 'not an address: nothing kept: %r' % now)
    # the edit box: shown as kept, http:// or https:// and all
    with open(os.path.join(ROOT, 'src/main.c')) as f:
        src = f.read()
    ck('snprintf(typed, sizeof typed, "%s", u);' in src, 'the address to edit is shown with its scheme')


os.chdir(ROOT)
try:
    main()
finally:
    shutil.rmtree(T, ignore_errors=True)
if bad:
    print('rommurl: %d of %d failed' % (bad, bad + good))
    sys.exit(1)
print('ok: a RomM address finds its https or http (%d checks, on the launcher)' % good)

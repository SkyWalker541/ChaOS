#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ChaOS: Deadcast's side of the launcher's protocol (its core/deadcast/
launcher.cpp, from dist/brick/deadcast-source.tar.xz, the source that is
shipped), with a game that isn't one (tools/deadcast/launcher-game.cpp): the
states, the pad's mapping, the menu's hand-over and every way out.

    launcher-check.py <launcher-game> <a folder of its own>"""
import os, socket, struct, subprocess, sys, threading, time, queue

GAME, D = os.path.abspath(sys.argv[1]), sys.argv[2]
bad = 0

def ck(ok, what):
    global bad
    if not ok:
        bad += 1
        print("  FAIL:", what)

class Play:
    def __init__(self, *args, connect=True, **env):
        self.sock = os.path.join(D, "s")
        e = dict(os.environ, CHAOS_SOCKET=self.sock, CHAOS_PREVIEW=os.path.join(D, "pv.bmp"),
                 CHAOS_EXIT_STATE=os.path.join(D, "auto.state"), CHAOS_RESUME=os.path.join(D, "auto.state"))
        e.update(env)
        self.p = subprocess.Popen([GAME, *args], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  stderr=subprocess.DEVNULL, env=e, text=True, bufsize=1)
        self.out, self.lines, self.log = queue.Queue(), queue.Queue(), []
        threading.Thread(target=lambda: [self.out.put(l.rstrip("\n")) for l in self.p.stdout], daemon=True).start()
        if connect:
            self.connect()

    def connect(self):
        self.lines = queue.Queue()
        for _ in range(200):
            try:
                self.c = socket.socket(socket.AF_UNIX); self.c.connect(self.sock); break
            except OSError:
                time.sleep(0.01)
        def rd(c):
            buf = b""
            while True:
                try: b = c.recv(4096)
                except OSError: b = b""
                if not b: self.lines.put(None); return
                buf += b
                *whole, buf = buf.split(b"\n")
                for l in whole: self.lines.put(l.decode())
        threading.Thread(target=rd, args=(self.c,), daemon=True).start()

    def say(self, l): self.c.sendall((l + "\n").encode())
    def key(self, *ks):
        for k in ks: self.p.stdin.write(k + "\n"); self.p.stdin.flush()
    def wait(self, q, want, t=3.0):
        end = time.time() + t
        while time.time() < end:
            try: l = q.get(timeout=max(0.01, end - time.time()))
            except queue.Empty: return None
            if l is None: return None
            if l.startswith(want): return l
        return None
    def hear(self, want, t=3.0): return self.wait(self.lines, want, t)
    def did(self, want, t=3.0): return self.wait(self.out, want, t)
    def none(self, q, t=0.25):
        time.sleep(t); got = []
        while not q.empty(): got.append(q.get())
        return got
    def moment(self):
        self.key("moment"); return int(self.did("moment").split()[1])
    def end(self):
        try: return self.p.wait(5)
        except subprocess.TimeoutExpired: self.p.kill(); return "stuck"

os.makedirs(D, exist_ok=True)
A = os.path.join(D, "auto.state")
S = os.path.join(D, "g.1.state")

# --- a first game: played, saved, menu, quit
g = Play()
ck(g.hear("READY\tproto=13\tstate=idle") is not None, "it says it is there, and speaks 13")
ck(g.hear("RUNNING") is not None, "and that the game runs")
g.none(g.out)
g.say("SAVE\tpath=%s\tpreview=%s.bmp" % (S, S))
ck(g.hear("SAVED\tpath=" + S) is not None, "a save in the game is answered")
ck(g.did("saved while stopped") is not None, "with the game stopped for it")
ck(open(S + ".bmp", "rb").read(2) == b"BM", "and its picture written")
ck(not os.path.exists(S + ".new"), "nothing half written left")
at = struct.unpack("i", open(S, "rb").read(4))[0]
g.say("SAVE\tpath=%s/no/folder.state" % D)
ck((g.hear("ERROR") or "").startswith("ERROR\tcode=save_failed"), "a save that can't be written says so")
time.sleep(0.3)
now = g.moment()
ck(now > at, "the game goes on after")
g.say("LOAD\tpath=" + S); ck(g.hear("LOADED") is not None, "and is loaded")
ck(g.moment() < now, "back at the save")
g.say("UNDOLOAD"); ck(g.hear("UNDONE") is not None and g.moment() >= now, "Undo Load goes back to before it")
g.say("UNDOLOAD"); ck(g.hear("UNDONE") is not None and g.moment() < now, "and again, to the load")
open(os.path.join(D, "junk"), "wb").write(b"\1\0\0\0")
was = g.moment()
g.say("LOAD\tpath=%s/junk" % D)
ck((g.hear("ERROR") or "").startswith("ERROR\tcode=state_rejected") and g.moment() >= was,
   "a file that is no state is refused, and the game is as it was")
g.say("LOAD\tpath=%s/none" % D); ck(g.hear("ERROR\tcode=state_rejected") is not None, "and one that isn't there")

# the menu
g.key("menu")
ck(g.hear("PREVIEW\tpath=") is not None and g.hear("PAUSED") is not None, "MENU: the picture, then the pause")
m = g.moment(); time.sleep(0.2); ck(g.moment() == m, "nothing moves while it is up")
g.none(g.out); g.key("0 1", "0 0")
g.say("SETDISC\tindex=1"); ck(g.hear("DISC") == "DISC\tcount=2\tindex=1", "a disc picked in the menu")
g.say("RESUME"); time.sleep(0.2); ck(g.moment() == m, "RESUME alone starts nothing: the screen isn't its own yet")
g.say("SCREEN"); ck(g.did("disc 2") is not None, "SCREEN: the disc goes in")
time.sleep(0.2); ck(g.moment() > m, "and the game goes on")
g.say("SAVE\tpath=" + S); g.hear("SAVED")
g.key("menu"); g.hear("PAUSED"); g.say("SETDISC\tindex=0"); g.hear("DISC"); g.say("RESUME"); g.say("SCREEN"); g.did("disc 1")
g.say("LOAD\tpath=" + S); ck(g.did("disc 2") is not None, "a state puts back the disc it was saved with")
ck(sorted(f for f in os.listdir(D) if f.startswith("g.1.")) == ["g.1.state", "g.1.state.bmp"],
   "the disc kept in the state: no file beside it for Undo Save to miss")

# the launcher's music (2.9.6-test): the game is quiet with it, its sound closed and opened again between
# frames, and at once when it is paused, for the drawer
g.none(g.out)
g.say("SETQUIET\ton=1"); ck(g.did("quiet") == "quiet 1 while stopped", "quiet: the game stopped for the change")
m = g.moment(); time.sleep(0.2); ck(g.moment() > m, "and it goes on")
g.none(g.out); g.say("SETQUIET\ton=1"); ck(g.none(g.out) == [], "said again, nothing stops")
g.key("menu"); g.hear("PAUSED"); g.say("SETQUIET\ton=0"); ck(g.did("quiet") == "quiet 0 while stopped", "and paused, before it goes on")
m = g.moment(); time.sleep(0.2); ck(g.moment() == m, "which that doesn't start")
g.say("RESUME"); g.say("SCREEN"); g.did("disc")

# the options
g.key("menu"); g.hear("PAUSED")
g.say("OPTIONS")
ck(g.hear("OPTIONS") == "OPTIONS\tcount=4", "its options, counted")
o = g.hear("OPTION\t") or ""
ck("\tkey=Region\tvalue=1\tflag=0\tvalues=0|1|2|3\tlabels=Japan|USA|Europe|Default\tname=Region" in o, "and each whole: " + o)
g.say("SETOPT\tkey=Region\tvalue=2"); g.say("SETOPT\tkey=Region\tvalue=9")
ck(g.hear("ERROR\tcode=bad_option") is not None, "a value it hasn't is refused")
g.say("OPTIONS"); ck("\tvalue=2\t" in (g.hear("OPTION\t") or ""), "one it has is taken")
m = g.moment(); g.say("REDRAW\trow=1536\trows=768")
ck(g.hear("PREVIEW") is not None and g.hear("PAUSED") is not None, "REDRAW: the picture again, then paused again")
n = g.moment(); ck(m < n <= m + 5, "a frame or two on, no more: %d" % (n - m)); time.sleep(0.2); ck(g.moment() == n, "and it holds still")
g.say("RESET"); g.say("RESUME"); g.say("SCREEN")
ck(g.did("restarted") is not None and g.hear("RESETDONE") is not None, "Reset starts it over")
ck(g.moment() < 1100, "from its beginning, not its resume")

# --- the pad
g.none(g.out)
g.key("0 1", "0 0"); ck(g.did("down 1") is not None and g.did("up 1") is not None, "the Brick's A is the Dreamcast's B, by place")
g.key("4 1", "6 1", "4 0"); ck(g.none(g.out) == ["down 4"], "L1 and L2 are both L: one let go leaves it held")
g.key("6 0"); ck(g.did("up 4") is not None, "and the other lets it go")
g.key("8 1", "8 0"); ck(g.none(g.out) == [], "Select is nothing: no button of the Dreamcast's pad")
g.say("SETMAP\tmap=a:b,b:none,x:x,y:y,l1:select,r1:r2,l2:l2,r2:r2,select:none,start:start"); time.sleep(0.1); g.none(g.out)
g.key("0 1", "0 0", "1 1", "1 0", "8 1", "8 0"); ck(g.none(g.out) == ["down 0", "up 0"], "Button Mapping: A as B is; None and Select unset do nothing")
g.key("4 1", "4 0"); ck(g.none(g.out) == [], "nor is a mapping of 2.9.5-test's draft to it")
g.say("SETMAP\tmap=a:b~3"); time.sleep(0.1); g.none(g.out)
g.key("0 1"); time.sleep(0.6); g.key("0 0"); t = g.none(g.out)
ck(8 <= len(t) <= 16 and t[-1] == "up 0" and t[0] == "down 0", "turbo presses and lets go, ten a second: %d" % len(t))
g.key("stick 30000 0"); ck(g.none(g.out) == [], "the left stick is no d-pad")
g.say("SETSTICKDPAD\ton=1"); time.sleep(0.1); g.key("stick 30000 0", "stick 0 0")
ck(g.did("down 259") is not None and g.did("up 259") is not None, "until it is asked to be")
g.say("SETMAP\tmap="); g.key("0 1"); g.did("down 1"); g.key("menu"); g.hear("PAUSED"); g.say("RESUME"); g.say("SCREEN"); time.sleep(0.2); g.none(g.out)
g.key("0 0", "0 1"); ck(g.none(g.out) == ["down 1"], "a button held into the menu isn't held after it")
g.key("0 0")

# --- shortcuts and notices
for k in ("save", "load", "prev", "next"):
    g.key(k); ck(g.hear("HOTKEY") == "HOTKEY\tkey=" + k, "MENU's " + k)
g.key("ff"); ck(g.hear("SPEED") == "SPEED\tx=2", "fast forward on"); g.key("ff"); ck(g.hear("SPEED") == "SPEED\tx=1", "and off")
n = os.path.join(D, "n.dtov")
open(n, "wb").write(b"DTOV" + struct.pack("<HH", 400, 100) + b"\xff" * 160000)
g.say("OVERLAY\tpath=%s\tms=300" % n); ck(g.did("notice") == "notice 250x62", "a notice, at the size of the game's screen")
ck(g.did("no notice") is not None, "and gone after its time")
open(n, "wb").write(b"DTOV" + struct.pack("<HH", 4000, 100)); g.say("OVERLAY\tpath=%s\tms=300" % n)
ck(g.none(g.out) == ["no notice"], "one that isn't whole is none")
g.say("SETIDLE\tms=400"); ck(g.hear("IDLE", 1.5) is not None, "nobody there: said once"); ck(g.hear("IDLE", 0.7) is None, "and once")
g.key("quit")
ck(g.hear("PREVIEW") is not None and g.hear("EXIT") == "EXIT\treason=user", "MENU+Select: its place kept, then the end")
ck(os.path.exists(A), "in the Auto state"); ck(g.end() == 0, "and it ends")
ck(not os.path.exists(os.path.join(D, "s")), "its socket gone")
kept = struct.unpack("i", open(A, "rb").read(4))[0]

# --- a game drawing nothing (loading) has no new picture: the page would hold the menu
g = Play(GAME_STILL="1"); g.hear("RUNNING"); g.key("menu"); g.hear("PAUSED"); g.say("REDRAW\trow=1536\trows=768")
ck(g.hear("P", 2) == "PAUSED", "REDRAW with nothing drawn: paused again, and no picture"); g.say("STOP"); g.hear("EXIT"); g.say("SCREEN"); g.end()

# --- the next start
vmu = os.path.join(D, "vmu"); open(vmu, "w").close(); os.utime(vmu, (1, 1))
g = Play(GAME_VMU=vmu); g.hear("RUNNING"); ck(kept <= int(g.did("moment").split()[1]) < kept + 100, "it goes back to where it was")
g.key("menu"); g.hear("PAUSED"); os.remove(os.path.join(D, "pv.bmp")); g.say("STOP")
ck(g.hear("EXIT") == "EXIT\treason=user", "STOP in the menu: saved and ended at once")
ck(not os.path.exists(os.path.join(D, "pv.bmp")), "with no picture of the menu taken for the game's")
time.sleep(0.2); ck(g.p.poll() is None, "still there till the screen is given back"); g.say("SCREEN"); ck(g.end() == 0, "then gone")
os.utime(vmu, (time.time() + 60,) * 2)
g = Play(GAME_VMU=vmu); ck(g.hear("NEWERSAVE") is not None, "a memory card saved to since is the newer save")
ck(g.did("moment") == "moment 1000", "so the game starts from its beginning")
g.say("STOP"); ck(g.hear("EXIT") is not None and g.end() == 0, "STOP while it plays")
g = Play(GAME_ONE_DISC="1"); g.hear("RUNNING"); g.say("DISC"); ck(g.hear("DISC") == "DISC\tcount=0\tindex=-1", "one disc: none to change")
g.say("PAUSE"); ck(g.hear("PAUSED") is not None, "PAUSE is MENU")
g.c.shutdown(socket.SHUT_RDWR); g.c.close(); time.sleep(0.3); m = g.moment(); time.sleep(0.2)
ck(g.moment() > m, "the launcher gone with its menu up: the game goes on")
g.key("menu"); ck(g.did("nobody") is not None, "and MENU has nobody to open one")
g.connect(); ck(g.hear("READY") is not None, "till one is back"); g.say("STOP"); g.end()
# another game's state, or one cut short: from the beginning, said, and not again
def auto(b): open(A, "wb").write(b)
g = Play(GAME_ID="T-1"); g.hear("RUNNING"); g.say("SAVE\tpath=" + A); g.hear("SAVED"); g.say("STOP"); g.end()
whole = open(A, "rb").read()
g = Play(GAME_ID="T-2"); ck(g.hear("NOTRESUMED") is not None and g.hear("RUNNING") is not None and g.did("moment") == "moment 1000", "another game's state isn't gone back into")
ck(not os.path.exists(A) and open(A + ".refused", "rb").read() == whole, "and is kept aside"); g.say("STOP"); g.end()
auto(b"\1\0"); g = Play(); ck(g.hear("NOTRESUMED") is not None and g.hear("RUNNING") is not None, "one cut short doesn't keep the game from starting"); g.say("STOP"); g.end()
auto(b"\1\0\0\0"); g = Play(); ck(g.hear("NOTRESUMED") is not None and g.did("moment") == "moment 1000", "nor one refused halfway in"); g.say("STOP"); g.end()
auto(whole); g = Play(GAME_ID="T-1"); ck(g.did("moment") != "moment 1000", "its own is"); g.say("STOP"); g.end()
g = Play("--broken"); ck(g.hear("ERROR") == "ERROR\tcode=rom_unreadable\tmsg=not a disc", "a game that can't start says why")
ck(g.hear("EXIT", 0.5) is None, "and isn't said to have been left"); g.end()

print("launcher-check: %s" % ("%d FAILED" % bad if bad else "ok"))
sys.exit(1 if bad else 0)

#!/bin/sh
# ChaOS: UI CRT Filter on the pictures the CPU puts on the panel itself: a Dreamcast
# game's Loading (and so its menus and Saving, the same program), and the power menu over
# a port or PICO-8. Each is run for real, with a file for the Brick's screen
# (tools/fakefb.c), with the filter off and on.
#
# Dreamcast's had none in 2.9.9-test's sixth test image: it is a launcher of its own,
# which played the game before it had read the filter's settings (the maintainer,
# 2027-01-02). Popups over a running game take the look too, and nothing around them.
set -e
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
cc -shared -fPIC -O1 -o "$t/fakefb.so" tools/fakefb.c -ldl
mkdir -p "$t/root" "$t/roms/Dreamcast" "$t/card" "$t/ud"
cp config/systems.cfg "$t/root/"; : > "$t/roms/Dreamcast/A Game.chd"

run() {      # the filter's look, In-Game Menus, what to run
	rm -f "$t/ud/tortos.db" "$t/fb"
	head -c $((4096 * 1536)) /dev/zero | tr '\0' '\140' > "$t/fb"      # the game: gray all over
	python3 - "$t/ud/tortos.db" "$1" "$2" <<'P'
import sqlite3, sys
c = sqlite3.connect(sys.argv[1])
c.execute("CREATE TABLE IF NOT EXISTS settings(key TEXT PRIMARY KEY NOT NULL, value TEXT NOT NULL)")
for k, v in {"crt": sys.argv[2], "crt.menus": sys.argv[3]}.items(): c.execute("INSERT OR REPLACE INTO settings VALUES(?,?)", (k, v))
c.commit()
P
	[ "$3" = --dreamcast ] && printf 'A Game.chd\nA Game\n' > /tmp/chaos-dreamcast
	env FAKEFB="$t/fb" LD_PRELOAD="$t/fakefb.so" TORTOS_ROOT="$t/root" TORTOS_ROMS="$t/roms" TORTOS_CARD="$t/card" TORTOS_USERDATA="$t/ud" \
	    TORTOS_SHARED="$t/root" TORTOS_FONT=res/fonts/menu.ttf SDL_VIDEODRIVER=offscreen CHAOS_NOTE="$t/note" \
	    timeout -s KILL 6 ./build-native/tortos $3 > "$t/log" 2>&1 || true
	rm -f /tmp/chaos-dreamcast /tmp/chaos-dreamcast-after
	cp "$t/fb" "$t/$4"
	[ -f "$t/note" ] && mv "$t/note" "$t/$4.note" || true
}
run off 1 --dreamcast dc-off;  run grille 1 --dreamcast dc-on
run off 1 --port-prompt pw-off; run grille 1 --port-prompt pw-on; run grille 0 --port-prompt pw-no
python3 - "$t" <<'P'
import sys
W, H = 1024, 768
bad = 0
def load(n):
    d = open(f"{sys.argv[1]}/{n}", "rb").read()
    return [d[p * W * H * 4:(p + 1) * W * H * 4] for p in range(2)]
def ck(ok, what):
    global bad
    print("  ok   " if ok else "  FAIL ", what); bad += not ok
def drawn(p): return sum(1 for i in range(0, len(p), 4001) if p[i:i + 3] != b"\x60\x60\x60") > 40
def striped(off, on):      # where off is one flat color, on has the filter's lines in it
    lines = 0
    for y in range(4, H - 24, 24):
        for x in range(8, W - 24, 48):
            at = lambda p, yy: p[(yy * W + x) * 4:(yy * W + x) * 4 + 3]
            a = [at(off, y + k) for k in range(12)]
            if len(set(a)) == 1 and max(a[0]) > 20 and len(set(at(on, y + k) for k in range(12))) > 2: lines += 1
    return lines
o, n = load("dc-off"), load("dc-on")
ck(all(drawn(p) for p in o), "a Dreamcast game's Loading is drawn, on both pages")
ck(all(striped(a, b) > 5 for a, b in zip(o, n)), "and has the filter")
o, n, z = load("pw-off"), load("pw-on"), load("pw-no")
ck(all(drawn(p) for p in o), "the power menu over a port or PICO-8 is drawn, on both pages")
ck(all(striped(a, b) > 200 for a, b in zip(o, n)), "and has the filter over the whole screen, the game behind it too")
ck(z == o, "and none with In-Game Menus off")
o, n, z = (open(f"{sys.argv[1]}/{x}.note", "rb").read() for x in ("pw-off", "pw-on", "pw-no"))
ck(len(o) > 1000 and len(o) == len(n) and o != n and z == o, "a popup over a running game has it, and none with In-Game Menus off")
ck(o[8 + 3::4] == n[8 + 3::4], "as see-through at its edges as before")
sys.exit(bad != 0)
P
echo "all ok"

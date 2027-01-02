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
for k, v in {"crt": sys.argv[2], "crt.menus": sys.argv[3], "crt.corners": "3"}.items(): c.execute("INSERT OR REPLACE INTO settings VALUES(?,?)", (k, v))
c.commit()
P
	[ "$3" = --dreamcast ] && printf 'A Game.chd\nA Game\n' > /tmp/chaos-dreamcast
	env FAKEFB="$t/fb" LD_PRELOAD="$t/fakefb.so" TORTOS_ROOT="$t/root" TORTOS_ROMS="$t/roms" TORTOS_CARD="$t/card" TORTOS_USERDATA="$t/ud" \
	    TORTOS_SHARED="$t/root" TORTOS_FONT=res/fonts/menu.ttf SDL_VIDEODRIVER=offscreen CHAOS_NOTE="$t/note" CHAOS_SHOTDIR="$t/shots" $5 \
	    timeout -s KILL 6 ./build-native/tortos $3 > "$t/log" 2>&1 || true
	mkdir -p "$t/$4.shots"; [ -d "$t/shots" ] && mv "$t"/shots/* "$t/$4.shots/" 2>/dev/null || true
	rm -f /tmp/chaos-dreamcast /tmp/chaos-dreamcast-after
	cp "$t/fb" "$t/$4"; cp "$t/log" "$t/$4.log"
	[ -f "$t/note" ] && mv "$t/note" "$t/$4.note" || true
}
run off 1 --dreamcast dc-off;  run grille 1 --dreamcast dc-on
run off 1 --port-prompt pw-off; run grille 1 --port-prompt pw-on; run grille 0 --port-prompt pw-no
run grille 1 --port-prompt gpu "CHAOS_SHOTGPU=1 SDL_RENDER_DRIVER=opengles2 LIBGL_ALWAYS_SOFTWARE=1"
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
# screenshots: what is on the screen, the filter too (the maintainer, 2027-01-02)
import glob, os, struct, zlib
def png(path):      # a screenshot's pixels, R G B, with Python alone: GitHub has no Pillow
    d = open(path, "rb").read(); i = 8; z = b""; said = False
    while i < len(d):
        n, k = struct.unpack(">I4s", d[i:i + 8]); c = d[i + 8:i + 8 + n]; i += n + 12
        if k == b"IHDR": w, h, depth, kind = struct.unpack(">IIBB", c[:10]); assert depth == 8 and kind in (2, 6), (depth, kind)
        elif k == b"IDAT": z += c
        elif k == b"tEXt": said |= c == b"ChaOS\0UI CRT Filter"; assert zlib.crc32(k + c) == struct.unpack(">I", d[i - 4:i])[0]
    b = 4 if kind == 6 else 3; z = zlib.decompress(z); line = w * b; up = bytearray(line); out = bytearray()
    for y in range(h):
        f = z[y * (line + 1)]; r = bytearray(z[y * (line + 1) + 1:(y + 1) * (line + 1)])
        if f == 1:
            for x in range(b, line): r[x] = (r[x] + r[x - b]) & 255
        elif f == 2:
            r = bytearray((p + q) & 255 for p, q in zip(r, up))
        elif f == 3:
            for x in range(line): r[x] = (r[x] + ((r[x - b] if x >= b else 0) + up[x]) // 2) & 255
        elif f == 4:
            for x in range(line):
                l, u, c = (r[x - b] if x >= b else 0), up[x], (up[x - b] if x >= b else 0)
                e = l + u - c; pl, pu, pc = abs(e - l), abs(e - u), abs(e - c)
                r[x] = (r[x] + (l if pl <= pu and pl <= pc else u if pu <= pc else c)) & 255
        out += r; up = r
    if b == 4: del out[3::4]
    return bytes(out), said
def panel(p):
    o = bytearray(W * H * 3); o[0::3], o[1::3], o[2::3] = p[2::4], p[1::4], p[0::4]
    return bytes(o)
def shots(n): return [png(p) for p in sorted(glob.glob(f"{sys.argv[1]}/{n}.shots/*.png"), key=os.path.getmtime)]
def rows(i): return len({i[(y * W + 500) * 3:(y * W + 500) * 3 + 3] for y in range(300, 312)})
a, b = shots("pw-off"), shots("pw-on")
ck(len(a) == 3 and len(b) == 3, "MENU + X in a port, in a Dreamcast game's menu and in the power menu over a port")
if len(a) == 3 and len(b) == 3:
    ck(a[0][0] == b[0][0] and rows(b[0][0]) == 1 and not b[0][1], "the port as it is played, with no filter and not said to have one")
    ck(rows(a[1][0]) == 1 and rows(b[1][0]) > 2 and b[1][1] and not a[1][1], "a Dreamcast game's menu with its filter, and said to have it")
    # either page may be the one on show
    ck(b[2][0] in [panel(p) for p in load("pw-on")] and b[2][1], "the power menu, pixel for pixel what is on the panel")
g = shots("gpu")
# Dark Corners too, in each of them (the maintainer, 2027-01-02)
def light(i, x0, y0): return sum(sum(i[(y * W + x) * 3:(y * W + x) * 3 + 3]) for y in range(y0, y0 + 24) for x in range(x0, x0 + 24))
def corners(i): m = light(i, 500, 372); return all(light(i, x, y) < m * .75 for x in (0, W - 24) for y in (0, H - 24))
if len(a) == 3 and len(b) == 3:
    ck(corners(b[1][0]) and not corners(a[1][0]), "Dark Corners in a screenshot of a Dreamcast game's menu")
    ck(corners(b[2][0]) and not corners(b[0][0]), "and of the power menu, and not of the port itself")
if g and g[0][1]: ck(corners(g[0][0]), "and of the launcher's own screens")
if "can't be drawn here" in open(f"{sys.argv[1]}/gpu.log").read() or not g: print("  --    the launcher's own screens: no GPU here to say")
else: ck(rows(g[0][0]) > 2 and g[0][1], "the launcher's own screens with the filter, and said to have it")
sys.exit(bad != 0)
P
echo "all ok"

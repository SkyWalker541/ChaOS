#!/usr/bin/env python3
# ChaOS: what tools/webshots.sh adds to tools/mkstage.sh's stage for the
# website's screenshots: drawn box art, invented music and audiobooks, and a
# read-along EPUB 3 whose text and narration are made here (the narration is
# a quiet tone: nothing to listen to, only to time the words by). Every name,
# picture and word is invented, so nothing in a screenshot is anyone else's.
#
#   tools/webstage.py STAGE_DIR
#
# Needs Pillow and ffmpeg.
import os, random, subprocess, sys, zipfile
from PIL import Image, ImageDraw

S = sys.argv[1]
ROMS, CARD = os.path.join(S, "roms"), os.path.join(S, "card")
rng = random.Random(541)

PALETTES = [
    [(255, 122, 47), (57, 197, 214), (34, 30, 44)],
    [(155, 225, 93), (40, 60, 70), (244, 234, 213)],
    [(255, 79, 90), (255, 194, 61), (30, 28, 40)],
    [(169, 139, 255), (91, 140, 255), (20, 22, 36)],
    [(255, 111, 181), (61, 214, 255), (36, 24, 40)],
]


def art(path, title, w=480, h=480, seed=0):
    """An invented cover: bands, circles and a title bar, all shapes."""
    r = random.Random(seed)
    pal = PALETTES[seed % len(PALETTES)]
    im = Image.new("RGB", (w, h), pal[2])
    d = ImageDraw.Draw(im)
    for i in range(6):
        y = r.randrange(h)
        d.rectangle([0, y, w, y + r.randrange(8, 40)], fill=tuple(c // 2 + 40 for c in pal[i % 2]))
    for _ in range(7):
        x, y, rad = r.randrange(w), r.randrange(h), r.randrange(20, w // 4)
        d.ellipse([x - rad, y - rad, x + rad, y + rad], outline=pal[r.randrange(2)], width=r.randrange(3, 9))
    d.rectangle([0, 0, w, h // 7], fill=(10, 10, 14))
    d.text((w // 16, h // 28), title, fill=(240, 236, 224))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    im.save(path, format="PNG" if path.endswith(".img") else None)


def tone(path, seconds, meta=None, freq=220):
    cmd = ["ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi", "-i",
           f"sine=frequency={freq}:duration={seconds}", "-af", "volume=0.05",
           "-ac", "1", "-ar", "22050", "-b:a", "32k"]
    for k, v in (meta or {}).items():
        cmd += ["-metadata", f"{k}={v}"]
    os.makedirs(os.path.dirname(path), exist_ok=True)
    subprocess.run(cmd + [path], check=True)


# --- box art for every game mkstage made ------------------------------------
n = 0
for sysdir in sorted(os.listdir(ROMS)):
    full = os.path.join(ROMS, sysdir)
    if not os.path.isdir(full):
        continue
    for f in sorted(os.listdir(full)):
        if f.startswith(".") or not os.path.isfile(os.path.join(full, f)):
            continue
        name = os.path.splitext(f)[0]
        art(os.path.join(full, ".media", name + ".png"), name, 400, 400 if "Game Boy" in sysdir else 560, n)
        n += 1

# --- music --------------------------------------------------------------------
MUSIC = {
    ("Paper Lanterns", "Harbor Lights"): ["Low Tide", "Signal Fires", "The Long Pier", "Salt and Static", "Lamplighter"],
    ("Paper Lanterns", "North Window"): ["Frost Line", "Wool Coat", "Kettle Song", "Small Hours"],
    ("Juniper Static", "Cassette Weather"): ["Rewind", "Side B", "Tape Hiss", "Chrome Sky", "Auto Reverse", "Fade Out"],
    ("The Quiet Arcade", "Insert Coin"): ["Attract Mode", "High Score", "Continue?", "Credits Roll"],
}
for i, ((artist, album), tracks) in enumerate(MUSIC.items()):
    d = os.path.join(CARD, "Music", artist, album)
    for k, t in enumerate(tracks, 1):
        tone(os.path.join(d, f"{k:02d} {t}.mp3"), 3,
             {"artist": artist, "album_artist": artist, "album": album, "title": t, "track": k}, 200 + 20 * k)
    art(os.path.join(d, "cover.jpg"), album, 500, 500, 10 + i)

# --- audiobooks: a folder of files, and a read-along EPUB ---------------------
BOOKS = {
    ("Ada Whitlock", "Tidewater"): 4,
    ("Ada Whitlock", "Gull Point"): 3,
    ("Tomas Reyna", "Small Rivers"): 5,
}
for i, ((author, title), parts) in enumerate(BOOKS.items()):
    d = os.path.join(CARD, "Audiobooks", author, title)
    for k in range(1, parts + 1):
        tone(os.path.join(d, f"{title} {k:02d}.mp3"), 4,
             {"artist": author, "album_artist": author, "album": title, "title": f"Part {k}", "track": k}, 180)
    art(os.path.join(d, "cover.jpg"), title, 400, 600, 20 + i)

# The read-along book: two chapters, each sentence timed in its overlay
SENTENCES = [
    ["The Clockmaker's Garden", None],
    ["Chapter One: The Ticking Hedge", None],
    ["Every morning, Ines walked the gravel path between the hedges and listened.", 4.0],
    ["The garden ticked.", 1.5],
    ["It had ticked for as long as anyone in the village could remember, a soft and patient sound, like rain deciding whether to fall.", 6.5],
    ["Her grandfather had planted it, and her grandfather had built the clocks that hid among its roots.", 5.0],
    ["Some were no bigger than a thimble.", 2.0],
    ["One, under the old pear tree, was as tall as a door, and nobody had ever seen it open.", 4.5],
    ["Ines knelt beside it now and pressed her ear to the wood.", 3.0],
    ["Somewhere inside, a gear turned over, and the whole garden seemed to hold its breath.", 4.5],
]
CH2 = [
    ["Chapter Two: The Key in the Pear Tree", None],
    ["The key was not where she expected it to be.", 2.5],
    ["It hung from the lowest branch of the pear tree, swinging gently, as if someone had just set it there.", 5.0],
    ["Ines looked back along the path, but the garden was empty except for the ticking.", 4.0],
]


def chapter_files(name, sents, audio):
    body, pars, t = [], [], 0.0
    for k, (s, dur) in enumerate(sents):
        sid = f"s{k}"
        if dur is None:
            tag = "h1" if k == 0 else "h2"
            body.append(f'<{tag} id="{sid}">{s}</{tag}>')
            pars.append((sid, t, t + 1.5)); t += 1.5
        else:
            body.append(f'<p><span id="{sid}">{s}</span></p>')
            pars.append((sid, t, t + dur)); t += dur
    xhtml = ('<?xml version="1.0" encoding="UTF-8"?>\n<!DOCTYPE html>\n'
             '<html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops">'
             f'<head><title>{sents[0][0]}</title></head><body><section>' + "".join(body) + '</section></body></html>')
    smil = ('<smil xmlns="http://www.w3.org/ns/SMIL" xmlns:epub="http://www.idpf.org/2007/ops" version="3.0"><body>'
            f'<seq epub:textref="../text/{name}.xhtml">' +
            "".join(f'<par><text src="../text/{name}.xhtml#{i}"/><audio src="../audio/{audio}" '
                    f'clipBegin="{a:.3f}s" clipEnd="{b:.3f}s"/></par>' for i, a, b in pars) +
            '</seq></body></smil>')
    return xhtml, smil, t


rd_dir = os.path.join(CARD, "Audiobooks", "Ines Calder", "The Clockmaker's Garden")
os.makedirs(rd_dir, exist_ok=True)
tmp = os.path.join(S, "epub-tmp")
os.makedirs(tmp, exist_ok=True)
x1, s1, d1 = chapter_files("ch1", SENTENCES, "ch1.mp3")
x2, s2, d2 = chapter_files("ch2", CH2, "ch2.mp3")
tone(os.path.join(tmp, "ch1.mp3"), d1 + 1, None, 196)
tone(os.path.join(tmp, "ch2.mp3"), d2 + 1, None, 196)
art(os.path.join(tmp, "cover.jpg"), "The Clockmaker's Garden", 400, 600, 33)
opf = f'''<?xml version="1.0" encoding="UTF-8"?>
<package xmlns="http://www.idpf.org/2007/opf" version="3.0" unique-identifier="id">
 <metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
  <dc:identifier id="id">chaos-webstage-clockmaker</dc:identifier>
  <dc:title>The Clockmaker's Garden</dc:title>
  <dc:creator>Ines Calder</dc:creator>
  <dc:language>en</dc:language>
  <meta property="media:duration" refines="#ov1">0:00:{d1:06.3f}</meta>
  <meta property="media:duration" refines="#ov2">0:00:{d2:06.3f}</meta>
  <meta property="media:duration">0:00:{d1 + d2:06.3f}</meta>
  <meta property="media:active-class">-epub-media-overlay-active</meta>
 </metadata>
 <manifest>
  <item id="nav" href="nav.xhtml" media-type="application/xhtml+xml" properties="nav"/>
  <item id="c1" href="text/ch1.xhtml" media-type="application/xhtml+xml" media-overlay="ov1"/>
  <item id="c2" href="text/ch2.xhtml" media-type="application/xhtml+xml" media-overlay="ov2"/>
  <item id="ov1" href="smil/ch1.smil" media-type="application/smil+xml"/>
  <item id="ov2" href="smil/ch2.smil" media-type="application/smil+xml"/>
  <item id="a1" href="audio/ch1.mp3" media-type="audio/mpeg"/>
  <item id="a2" href="audio/ch2.mp3" media-type="audio/mpeg"/>
  <item id="pic" href="images/cover.jpg" media-type="image/jpeg" properties="cover-image"/>
 </manifest>
 <spine><itemref idref="c1"/><itemref idref="c2"/></spine>
</package>'''
nav = ('<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE html><html xmlns="http://www.w3.org/1999/xhtml" '
       'xmlns:epub="http://www.idpf.org/2007/ops"><head><title>Contents</title></head><body>'
       '<nav epub:type="toc"><ol><li><a href="text/ch1.xhtml">Chapter One</a></li>'
       '<li><a href="text/ch2.xhtml">Chapter Two</a></li></ol></nav></body></html>')
container = ('<?xml version="1.0"?><container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">'
             '<rootfiles><rootfile full-path="OEBPS/content.opf" media-type="application/oebps-package+xml"/>'
             '</rootfiles></container>')
with zipfile.ZipFile(os.path.join(rd_dir, "The Clockmaker's Garden.epub"), "w") as z:
    z.writestr(zipfile.ZipInfo("mimetype"), "application/epub+zip", compress_type=zipfile.ZIP_STORED)
    z.writestr("META-INF/container.xml", container, compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/content.opf", opf, compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/nav.xhtml", nav, compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/text/ch1.xhtml", x1, compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/text/ch2.xhtml", x2, compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/smil/ch1.smil", s1, compress_type=zipfile.ZIP_DEFLATED)
    z.writestr("OEBPS/smil/ch2.smil", s2, compress_type=zipfile.ZIP_DEFLATED)
    # the audio stored, as a book made to be read along stores it
    for f in ("ch1.mp3", "ch2.mp3"):
        z.write(os.path.join(tmp, f), "OEBPS/audio/" + f, compress_type=zipfile.ZIP_STORED)
    z.write(os.path.join(tmp, "cover.jpg"), "OEBPS/images/cover.jpg", compress_type=zipfile.ZIP_STORED)
subprocess.run(["rm", "-rf", tmp], check=True)

# --- ports: PortMaster installed, and three invented ports --------------------
ports = os.path.join(ROMS, "Ports")
for d in (ports, os.path.join(ROMS, "PICO-8")):        # mkstage's stand-ins
    for f in os.listdir(d) if os.path.isdir(d) else []:
        if os.path.isfile(os.path.join(d, f)):
            os.remove(os.path.join(d, f))
            m = os.path.join(d, ".media", os.path.splitext(f)[0] + ".png")
            if os.path.exists(m):
                os.remove(m)
os.makedirs(os.path.join(ports, "PortMaster"), exist_ok=True)
open(os.path.join(ports, "PortMaster", "control.txt"), "w").write("# stage\n")
for i, name in enumerate(["Lantern Run", "Star Warren", "Moss Kingdom"]):
    open(os.path.join(ports, name + ".sh"), "w").write("#!/bin/bash\n")
    art(os.path.join(ports, ".media", name + ".png"), name, 640, 480, 40 + i)

# --- PICO-8: its two files (a stand-in pico8_64 that only looks like the
# Raspberry Pi one, an arm64 ELF header) and three carts ---------------------
p8 = os.path.join(CARD, "PICO-8")
os.makedirs(p8, exist_ok=True)
hdr = bytearray(64)
hdr[0:4] = b"\x7fELF"; hdr[4] = 2; hdr[5] = 1; hdr[6] = 1; hdr[18] = 183
open(os.path.join(p8, "pico8_64"), "wb").write(bytes(hdr))
open(os.path.join(p8, "pico8.dat"), "wb").write(b"stage")
carts = os.path.join(ROMS, "PICO-8")
os.makedirs(carts, exist_ok=True)
for i, name in enumerate(["Garnet Isle", "Tiny Orbit", "Fold"]):
    open(os.path.join(carts, name + ".p8"), "w").write("pico-8 cartridge\n")
    art(os.path.join(carts, ".media", name + ".png"), name, 256, 256, 50 + i)

# --- a cheat file, for the Cheats screens ---------------------------------
cht = os.path.join(S, "cheats.cht")
codes = ["Infinite Lives", "Infinite Time", "Start With 99 Coins", "Always Have the Cape", "Moon Jump"]
with open(cht, "w") as f:
    f.write(f"cheats = {len(codes) + 1}\n\n")
    for k, c in enumerate(codes):
        f.write(f'cheat{k}_desc = "{c}"\ncheat{k}_code = "00{k}1-AB-0{k}"\ncheat{k}_enable = {"true" if k < 2 else "false"}\n\n')
    k = len(codes)
    f.write(f'cheat{k}_desc = "Choose Your World"\ncheat{k}_code = "00F0-??"\ncheat{k}_enable = false\n')
# the cheat database's list of files, as Get Cheats reads it
with open(os.path.join(S, "cheats-index.txt"), "w") as f:
    f.write("# 0123456789abcdef stage\n")
    for n in ["Hollow Keep (USA)", "Hollow Keep (USA) (Game Genie)", "Hollow Keep (World) (Action Replay)",
              "Hollow Keep II (USA)", "Night Harbor (Europe)", "Starfold (Japan)", "Tiny Tide (USA)"]:
        f.write(n + "\n")

# --- PlayStation: a game on discs in its folder, and loose discs to combine ---
psx = os.path.join(ROMS, "PlayStation")
game = os.path.join(psx, "Starfall Saga")
os.makedirs(game, exist_ok=True)
with open(os.path.join(game, "Starfall Saga.m3u"), "w") as f:
    for k in (1, 2, 3):
        open(os.path.join(game, f"Starfall Saga (Disc {k}).chd"), "wb").close()
        f.write(f"Starfall Saga (Disc {k}).chd\n")
art(os.path.join(psx, ".media", "Starfall Saga.png"), "Starfall Saga", 400, 400, 60)
for name, discs in (("Moonlit Keep", 2), ("Echo Reef", 2), ("Night Racer", 3)):
    for k in range(1, discs + 1):
        open(os.path.join(psx, f"{name} (Disc {k}).chd"), "wb").close()

# --- Get Homebrew: a catalogue for two consoles, and one game's page ---------
itch = os.path.join(S, "ud", "itch")
os.makedirs(os.path.join(itch, "covers"), exist_ok=True)


def djb2(s):
    h = 5381
    for ch in s.encode():
        h = (h * 33 + ch) & 0xFFFFFFFF
    return h


CATALOGUE = {
    "Game Boy Color": [("Lantern Ferry", "Puzzle, Pixel Art"), ("Moss & Lantern", "Adventure")],
    "Game Boy": [("Brick Bridge", "Platformer"), ("Fernwood", "Role Playing")],
    "Game Boy Advance": [("Ion Drift", "Shooter"), ("Tiny Tide", "Puzzle")],
    "NES": [("Pocket Comet", "Action"), ("Kettle Knight", "Platformer")],
}
for i, (folder, games) in enumerate(CATALOGUE.items()):
    with open(os.path.join(itch, folder + ".list"), "w") as f:
        f.write("#chaos-itch 3 1796400000 whole\n")
        for k, (title, tags) in enumerate(games):
            slug = title.lower().replace(" & ", "-and-").replace(" ", "-")
            img = f"https://img.itch.zone/stage/{slug}.png"
            price = "$2.00" if k == 0 and i == 0 else ""
            f.write(f"{title}\thttps://example-game{i}{k}.itch.io/{slug}\t{img}\t{price}\t{1796000000 - 86400 * (i * 3 + k)}\t{tags}\n")
            art(os.path.join(itch, "covers", f"{djb2(img):08x}.img"), title, 630, 500, 70 + 3 * i + k)
shots = [f"https://img.itch.zone/stage/lantern-ferry-{k}.png" for k in range(1, 4)]
for k, u in enumerate(shots):
    art(os.path.join(itch, "covers", f"{djb2(u):08x}.img"), f"Lantern Ferry {k + 1}", 640, 576, 90 + k)
import json
json.dump({"price": "$0.00", "suggested_price": "$2.00", "title": "Lantern Ferry",
           "authors": [{"name": "Example Studio", "url": "https://example-game00.itch.io"}],
           "screenshots": shots, "cover_image": "https://img.itch.zone/stage/lantern-ferry.png",
           "links": {"self": "https://example-game00.itch.io/lantern-ferry"}, "id": 1,
           "tags": ["adventure", "gameboy-color", "gbstudio", "puzzle", "pixel-art"]},
          open(os.path.join(itch, "shot-data.json"), "w"))
open(os.path.join(itch, "shot-page.html"), "w").write(
    '<div class="formatted_description user_formatted"><p>Lantern Ferry is a short, cozy puzzle game about '
    'the last ferry of the night. Carry passengers across a dark lake, light the lanterns along the shore, '
    'and learn where everyone is going.</p><p>Features</p><ul><li>Six islands to visit</li>'
    '<li>Twelve passengers, each with a story</li><li>A soundtrack written for the Game Boy Color</li></ul></div>')

# --- RomM: signed in to an invented server -------------------------------------
romm = os.path.join(S, "ud", "romm")
os.makedirs(romm, exist_ok=True)
for k, v in (("server", "http://nas.local:8080"), ("token", "stage"), ("user", "player")):
    open(os.path.join(romm, k), "w").write(v + "\n")

print(f"webstage: box art for {n} games, {len(MUSIC)} albums, {len(BOOKS) + 1} books (one read-along) in {S}")

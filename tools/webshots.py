#!/usr/bin/env python3
# ChaOS: every screenshot on the website (web/img/*.webp), retaken from this
# checkout's native build on an invented stage, so the site shows the screens
# as this release has them. Run after `make native`:
#
#   tools/webshots.py [NAME ...]        # all, or only these
#
# The stage is tools/mkstage.sh's and tools/webstage.py's; each shot sets the
# settings it needs (theme, layout, list view) in the stage's database first,
# and runs under faketime so the clock in the headings is the same in all.
# chaos-transfer is ChaOS Transfer's PIN page (res/web) in headless Chrome,
# served as the Brick serves it. gb-sort needs ROMs whose headers say they are
# in the wrong folder: made for that one picture, and taken away after it.
#
# Taken from the Public build, whose version About and Updates show; and
# PRE, what only Pre-Release has, from that one (its CHAOS_VERSION says).
#
# Needs faketime, cwebp, Pillow, ffmpeg and, for chaos-transfer, Chrome.
import os, sqlite3, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STAGE = os.environ.get("WEBSHOTS_STAGE", "/tmp/chaos-webstage")
OUT = os.path.join(ROOT, "web", "img")
CLOCK = "2026-12-04 16:55:00"

PN = {"cards": "pixelbig"}           # Pixel Names, the site's default look
PJ = {"cards": "classic"}            # Plain Jane
FP = {"cards": "fancy"}              # Fancy Pants
PM = {"cards": "media"}              # Physical Media
PC = {"cards": "pixel"}              # Pixel Cards
PB = {"cards": "pixelburst"}         # Pixel Burst
# --sys counts the shelves, by release date. Dreamcast's came to the stage and
# moved all after it along by one: Lore's picture was Ports', and PortMaster's
# PICO-8's (2027-01-01). So they are counted from this list, and stage() stops
# if the stage has others.
SHELVES = ["NES", "Master System", "Game Boy", "Genesis", "TurboGrafx-16", "Game Gear", "SNES", "PlayStation",
           "Neo Geo Pocket", "Game Boy Color", "Neo Geo Pocket Color", "Dreamcast", "Game Boy Advance", "PICO-8", "Ports"]
NES, MS, GB, PS, DC, GBA, PICO8, PORTS = (str(SHELVES.index(s)) for s in (
    "NES", "Master System", "Game Boy", "PlayStation", "Dreamcast", "Game Boy Advance", "PICO-8", "Ports"))
LORE = str(len(SHELVES))             # after the consoles

# name: (settings, flags)
SHOTS = {
    # the systems row in each theme and layout
    "home-pixelnames":   (PN, ["--sys", MS, "--pixnames", "-1"]),
    "home-pixelcards":   (PC, ["--sys", MS, "--pixnames", "-1"]),
    "home-pixelburst":   (PB, ["--sys", NES, "--pixnames", "-1"]),
    "home-plainjane":    (PJ, ["--sys", MS]),
    "home-fancy":        (FP, ["--sys", MS]),
    "home-media":        (PM, ["--sys", MS]),
    "home-media-ps":     (PM, ["--sys", PS]),
    "home-vertical":     ({**PJ, "cards_dir": "vertical"}, ["--sys", MS]),
    "home-cubic":        ({**PJ, "cards_dir": "both"}, ["--sys", MS]),
    "ps-shelf":          (FP, ["--sys", PS]),
    "dc-shelf":          (FP, ["--sys", DC]),
    "pico8-shelf":       (FP, ["--sys", PICO8]),
    # a shelf of games
    "games-fancy":       (FP, ["--sys", GB, "--screen", "games"]),
    "games-pixelcards":  (PC, ["--sys", GB, "--screen", "games"]),
    "games-pixelburst":  ({**PB, "game_view": "list-art-left"}, ["--sys", GBA, "--screen", "games"]),
    "letter":            (FP, ["--sys", GB, "--screen", "games", "--letter", "S"]),
    "listview":          ({**PJ, "game_view": "list"}, ["--sys", GB, "--screen", "games"]),
    "listview-letter":   ({**PJ, "game_view": "list"}, ["--sys", GB, "--screen", "games", "--letter", "N"]),
    "listview-art-left": ({**PJ, "game_view": "list-art-left"}, ["--sys", GB, "--screen", "games"]),
    "listview-art-right": ({**PJ, "game_view": "list-art-right"}, ["--sys", GBA, "--screen", "games"]),
    "info":              (PJ, ["--sys", MS, "--screen", "games", "--info"]),
    "ps-games":          (FP, ["--sys", PS, "--screen", "games"]),
    "pico8-games":       (FP, ["--sys", PICO8, "--screen", "games"]),
    "pm-home":           (FP, ["--sys", PORTS, "--screen", "games"]),
    "pm-list":           ({**PB, "game_view": "list-art-left"}, ["--sys", PORTS, "--screen", "games"]),
    # Lore and Muse
    "lore-card":         (PJ, ["--sys", LORE]),
    "lore-shelf":        (PJ, ["--sys", LORE, "--screen", "games"]),
    "lore-np":           (PJ, ["--nowplaying", "4", "1", "74"]),
    "lore-read":         (PJ, ["--nowplaying", "6", "0", "13", "--readalong"]),
    "muse-np":           (PJ, ["--nowplaying", "1", "2", "71"]),
    # menus
    "chaos-menu":        (PN, ["--menu", "0"]),
    "menu":              (PN, ["--syspage", "0"]),
    "menu-pixelburst":   (PB, ["--menu", "0"]),
    "appearance":        (PN, ["--appearance", "0"]),
    "chaos-appearance":  (PN, ["--appearance", "3"]),
    "shelves":           (PN, ["--shelves", "4"]),
    "about":             (PN, ["--about"]),
    "updates":           (PN, ["--updates", "0"]),
    "datetime":          (PN, ["--datetime", "0"]),
    "controls":          (PN, ["--controls", "0"]),
    "keyboard":          (PN, ["--keyboard", "0", "correct horse", "Wi-Fi password"]),
    "hare":              (PN, ["--hare", "192.168.1.42", "1 connected", "receiving Starfold.gba"]),
    "art":               (PN, ["--art", "Night Harbor"]),
    "rom-management":    (PN, ["--rompage", "1"]),
    "romm":              (PN, ["--romm", "home"]),
    "homebrew-home":     (PN, ["--hb", "home"]),
    "homebrew":          (PN, ["--hb", "browse"]),
    "homebrew-game":     (PN, ["--hb", "game"]),
    "sync":              (PN, ["--sync", "on"]),
    "sync-get":          (PN, ["--sync", "get"]),
    "sync-pair":         (PN, ["--sync", "pair"]),
    "gb-sort-ask":       (PN, ["--gbask", "3"]),
    "gb-sort":           (PN, ["--gbsort", "0"]),
    "multidisc-ask":     (PN, ["--dsask", "3"]),
    "multidisc":         (PN, ["--ds", "1"]),
    "power":             (PN, ["--port-power", "0"]),
    # the Brick Pro's own screens
    "pro-sticks":        (PN, ["--sticks", "1"]),
    "pro-btntest":       (PN, ["--btntest", "14"]),
    "pro-stick":         (PN, ["--stickpage", "10"]),
    "pro-lights":        (PN, ["--lights", "21"]),
    # Pre-Release's own: taken only from that build, as Public has no such row
    "pro-home":          (PN, ["--page", "13", "1"]),
    # Glass and Lights
    "glass-menu":        (FP, ["--glass", "purple", "--sys", MS, "--menu", "4"]),
    "glass-game":        (FP, ["--glass", "ice", "--sys", GBA, "--screen", "games", "--gmenu", "1"]),
    "glass-muse":        (FP, ["--glass", "purple", "--cl", "0,0,0,2"]),
    "glass-np":          (FP, ["--glass", "smoke", "--nowplaying", "1", "2", "71"]),
    "glass-pixelburst":  (PB, ["--glass", "crt", "--sys", MS, "--menu", "4"]),
    "glass-book":        (FP, ["--cl", "1,92,14,2"]),
    "lights":            (PN, ["--lights", "11"]),
    "lights-custom":     (PN, ["--lights", "21"]),
    "screentest":        (PN, ["--scrtest", "903"]),
    # a console's menu and the in-game menu
    "sysmenu":           (PN, ["--sys", MS, "--screen", "games", "--menu", "0"]),
    "performance":       (PN, ["--sys", MS, "--screen", "games", "--menu", "6"]),
    "ports-layout":      (PN, ["--sys", PORTS, "--screen", "games", "--menu", "6"]),
    "slots":             (PN, ["--sys", GBA, "--slots", "1"]),
    "gmenu-cheats":      (PN, ["--sys", NES, "--screen", "games", "--gmenu", "6"]),
    "overscan":          (PN, ["--sys", NES, "--screen", "games", "--gmpage", "2", "--gmenu", "3"]),
    "ps-gm":             (PN, ["--sys", PS, "--screen", "games", "--gmdisc", "2", "--gmenu", "3"]),
    "ps-disc":           (PN, ["--sys", PS, "--screen", "games", "--gmdisc", "2", "--discpage", "1"]),
    "ps-how":            (PN, ["--sys", PS, "--screen", "games", "--gmdisc", "2", "--discpage", "11", "how"]),
    "cheatpick":         (PN, ["--sys", NES, "--screen", "games", "--cheatpick", "0", "@cheats-index.txt", "Hollow Keep"]),
    "cheats":            (PN, ["--sys", NES, "--screen", "games", "--cheats", "3", "@cheats.cht"]),
    "cheats-cant":       (PN, ["--sys", NES, "--screen", "games", "--cheats", "8", "@cheats.cht"]),
    "cheats-empty":      (PN, ["--sys", NES, "--screen", "games", "--cheats", "0", "@none.cht"]),
    "gmenu":             (PN, ["--sys", GBA, "--screen", "games", "--gmenu", "0"]),
    "chaos-shader":      (PN, ["--sys", NES, "--screen", "games", "--shader", "-1", "3"]),
    "shader-gb":         (PN, ["--sys", GB, "--screen", "games", "--shader", "-1", "0"]),
    "shader-reflective": ({**PN, "shader.GB.pt_style": "5"}, ["--sys", GB, "--screen", "games", "--shader", "-1", "3"]),
    "shader-gb-speed":   (PN, ["--sys", GB, "--screen", "games", "--shader", "-1", "0", "--speed", "5.2", "11.8", "16.7", "1"]),
    "shader-est":        (PN, ["--sys", GB, "--screen", "games", "--shader", "-1", "0", "--speed", "5.0", "10.9", "16.7", "0"]),
    "speed":             (PN, ["--sys", MS, "--screen", "games", "--shader", "-1", "0", "--speed", "3.1", "9.5", "16.6", "1"]),
}

PRE = {"pro-home"}
IS_PRE = "-test" in open(os.path.join(ROOT, "CHAOS_VERSION")).read()


def stage():
    subprocess.run(["sh", os.path.join(ROOT, "tools", "mkstage.sh"), STAGE], check=True, stdout=subprocess.DEVNULL)
    subprocess.run([sys.executable, os.path.join(ROOT, "tools", "webstage.py"), STAGE], check=True)
    have = set(os.listdir(os.path.join(STAGE, "roms")))
    if have != set(SHELVES):
        sys.exit(f"webshots: the stage's shelves aren't SHELVES: {sorted(have ^ set(SHELVES))}")


def misfiled():
    """Invented games in the wrong folder, by their headers (src/gamecore.c)"""
    made = []
    for folder, name, color in (("Game Boy", "Moonlit Hollow.gb", 0xC0), ("Game Boy", "Lantern Light.gb", 0x80),
                                ("Game Boy Color", "Paper Pilot.gbc", 0), ("Neo Geo Pocket", "Tide Racer.ngp", None)):
        r = bytearray(0x8000)
        if color is None:
            r[0:28] = b"COPYRIGHT BY SNK CORPORATION"
            r[0x23] = 0x10
        else:
            r[0x143] = color
        made.append(os.path.join(STAGE, "roms", folder, name))
        with open(made[-1], "wb") as f:
            f.write(r)
    return made


def settings(kv):
    db = os.path.join(STAGE, "ud", "tortos.db")
    base = {"cards": "pixelbig", "cards_dir": "horizontal", "game_view": "normal",
            "shader.GB.pt_style": "0"}
    base.update(kv)
    c = sqlite3.connect(db)
    c.execute("CREATE TABLE IF NOT EXISTS settings(key TEXT PRIMARY KEY NOT NULL, value TEXT NOT NULL)")
    for k, v in base.items():
        c.execute("INSERT OR REPLACE INTO settings(key, value) VALUES(?, ?)", (k, v))
    c.commit()
    c.close()


def shot(name, kv, flags):
    png = os.path.join(STAGE, "shots", name + ".png")
    os.makedirs(os.path.dirname(png), exist_ok=True)
    settings(kv)
    flags = [os.path.join(STAGE, f[1:]) if f.startswith("@") else f for f in flags]
    env = dict(os.environ, TORTOS_ROOT=f"{STAGE}/root", TORTOS_ROMS=f"{STAGE}/roms",
               TORTOS_CARD=f"{STAGE}/card", TORTOS_USERDATA=f"{STAGE}/ud",
               TORTOS_SHARED=f"{STAGE}/root", TORTOS_FONT=os.path.join(ROOT, "res/fonts/menu.ttf"),
               SDL_VIDEODRIVER="offscreen")
    # every Brick has lights, so Appearance has their row
    env["TORTOS_LIGHTS"] = "pro" if name.startswith("pro-") else "brick"
    env["TORTOS_TOPUSB"] = "1"       # and the top USB-C port its own
    made = misfiled() if name == "gb-sort" else []
    with open("/tmp/tortos_fake_batt", "w") as f:
        f.write("76\n")
    try:
        r = subprocess.run(["faketime", CLOCK, "timeout", "60", os.path.join(ROOT, "build-native", "tortos"),
                            "--shot", png] + flags, env=env, cwd=ROOT, capture_output=True, text=True)
    finally:
        os.remove("/tmp/tortos_fake_batt")
        for f in made:
            os.remove(f)
    if not os.path.exists(png) or os.path.getsize(png) == 0:
        sys.exit(f"webshots: {name} failed\n{r.stderr[-800:]}")
    subprocess.run(["cwebp", "-quiet", "-q", "82", png, "-o", os.path.join(OUT, name + ".webp")], check=True)
    return png


def transfer():
    """ChaOS Transfer's PIN page as a browser shows it: res/web served at
    /web/ with the menu font beside it, as the Brick's server lays it out."""
    import shutil, threading, http.server, functools
    srv = os.path.join(STAGE, "xfer")
    shutil.rmtree(srv, ignore_errors=True)
    shutil.copytree(os.path.join(ROOT, "res", "web"), os.path.join(srv, "web"))
    shutil.copy(os.path.join(ROOT, "res", "fonts", "menu.ttf"), os.path.join(srv, "web"))
    shutil.copy(os.path.join(srv, "web", "index.html"), os.path.join(srv, "index.html"))
    h = http.server.ThreadingHTTPServer(("127.0.0.1", 0),
                                        functools.partial(http.server.SimpleHTTPRequestHandler, directory=srv))
    threading.Thread(target=h.serve_forever, daemon=True).start()
    png = os.path.join(STAGE, "shots", "chaos-transfer.png")
    os.makedirs(os.path.dirname(png), exist_ok=True)
    chrome = shutil.which("google-chrome") or shutil.which("chromium")
    subprocess.run([chrome, "--headless=new", "--no-sandbox", "--disable-gpu", "--hide-scrollbars",
                    "--window-size=600,460", "--screenshot=" + png, f"http://127.0.0.1:{h.server_port}/"],
                   check=True, capture_output=True)
    h.shutdown()
    subprocess.run(["cwebp", "-quiet", "-q", "82", png, "-o", os.path.join(OUT, "chaos-transfer.webp")], check=True)


if __name__ == "__main__":
    want = sys.argv[1:] or (sorted(PRE) if IS_PRE else [n for n in SHOTS if n not in PRE] + ["chaos-transfer"])
    if any((n in PRE) != IS_PRE for n in want if n != "chaos-transfer"):
        sys.exit("webshots: the site shows Public's screens, and Pre-Release's only for " + ", ".join(sorted(PRE)))
    stage()
    for n in want:
        if n == "chaos-transfer":
            transfer()
        else:
            shot(n, *SHOTS[n])
        print("webshots:", n)

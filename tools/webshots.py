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
# served as the Brick serves it. gb-sort-ask.webp and gb-sort.webp need ROMs
# with real headers, so they are taken by hand (the commit that last changed
# them says how).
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
MS, GB, GBA, PS, NES = "1", "2", "11", "7", "0"   # --sys, release order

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
    # dc-shelf is taken by hand: the stage has no Dreamcast games (--sys, on a
    # stage with some in Roms/Dreamcast)
    "pico8-shelf":       (FP, ["--sys", "12"]),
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
    "pico8-games":       (FP, ["--sys", "12", "--screen", "games"]),
    "pm-home":           (FP, ["--sys", "13", "--screen", "games"]),
    "pm-list":           ({**PB, "game_view": "list-art-left"}, ["--sys", "13", "--screen", "games"]),
    # Lore and Muse
    "lore-card":         (PJ, ["--sys", "14"]),
    "lore-shelf":        (PJ, ["--sys", "14", "--screen", "games"]),
    "lore-np":           (PJ, ["--nowplaying", "4", "1", "74"]),
    "lore-read":         (PJ, ["--nowplaying", "6", "0", "13", "--readalong"]),
    "muse-np":           (PJ, ["--nowplaying", "1", "2", "71"]),
    # menus
    "chaos-menu":        (PN, ["--menu", "0"]),
    "menu":              (PN, ["--syspage", "1"]),
    "menu-pixelburst":   (PB, ["--menu", "0"]),
    "appearance":        (PN, ["--appearance", "0"]),
    "chaos-appearance":  (PN, ["--appearance", "3"]),
    "shelves":           (PN, ["--shelves", "5"]),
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
    "multidisc-ask":     (PN, ["--dsask", "3"]),
    "multidisc":         (PN, ["--ds", "1"]),
    "power":             (PN, ["--port-power", "0"]),
    # the Brick Pro's own screens
    "pro-sticks":        (PN, ["--sticks", "1"]),
    "pro-btntest":       (PN, ["--btntest", "14"]),
    "pro-stick":         (PN, ["--stickpage", "10"]),
    "pro-lights":        (PN, ["--lights", "21"]),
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
    "performance":       (PN, ["--sys", MS, "--screen", "games", "--menu", "9"]),
    "ports-layout":      (PN, ["--sys", "13", "--screen", "games", "--menu", "6"]),
    "slots":             (PN, ["--sys", GBA, "--slots", "1"]),
    "gmenu-cheats":      (PN, ["--sys", NES, "--screen", "games", "--gmenu", "10"]),
    "overscan":          (PN, ["--sys", NES, "--screen", "games", "--gmenu", "8"]),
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
    "shader-gb-speed":   (PN, ["--sys", GB, "--screen", "games", "--shader", "-1", "0", "--speed", "5.2", "11.8", "16.7", "1"]),
    "shader-est":        (PN, ["--sys", GB, "--screen", "games", "--shader", "-1", "0", "--speed", "5.0", "10.9", "16.7", "0"]),
    "speed":             (PN, ["--sys", MS, "--screen", "games", "--shader", "-1", "0", "--speed", "3.1", "9.5", "16.6", "1"]),
}


def stage():
    subprocess.run(["sh", os.path.join(ROOT, "tools", "mkstage.sh"), STAGE], check=True, stdout=subprocess.DEVNULL)
    subprocess.run([sys.executable, os.path.join(ROOT, "tools", "webstage.py"), STAGE], check=True)


def settings(kv):
    db = os.path.join(STAGE, "ud", "tortos.db")
    base = {"cards": "pixelbig", "cards_dir": "horizontal", "game_view": "normal"}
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
    if name.startswith("pro-"):
        env["TORTOS_LIGHTS"] = "pro"
    elif name.startswith("lights"):
        env["TORTOS_LIGHTS"] = "brick"
    with open("/tmp/tortos_fake_batt", "w") as f:
        f.write("76\n")
    try:
        r = subprocess.run(["faketime", CLOCK, "timeout", "60", os.path.join(ROOT, "build-native", "tortos"),
                            "--shot", png] + flags, env=env, cwd=ROOT, capture_output=True, text=True)
    finally:
        os.remove("/tmp/tortos_fake_batt")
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
    want = sys.argv[1:] or list(SHOTS) + ["chaos-transfer"]
    stage()
    for n in want:
        if n == "chaos-transfer":
            transfer()
        else:
            shot(n, *SHOTS[n])
        print("webshots:", n)

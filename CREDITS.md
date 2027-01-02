# Credits and third-party notices

*Draft for **ChaOS**, the fork. It grows as parts are added; every
part the OS carries or builds on is listed here with its author, its licence and
where it came from. On the card it goes in `Licenses/`, beside the notices the
parts carry themselves.*

---

## Where this OS comes from

ChaOS is made with AI-assisted programming: ChaOS's changes to TortOS, and
its website, are written by **SkyWalker541** working with **Claude**,
Anthropic's AI. SkyWalker541 decides what ChaOS does, tests every release on a
Brick, and approves each change before it ships.

**TortOS** by **Eric Reinsmidt** - https://github.com/ericreinsmidt/TortOS

This OS is a fork of TortOS: the launcher, menus, Muse, Over The Hare, box art,
RetroAchievements and the rest of what makes it work on the Brick are Eric's
(Over The Hare and Down To The Wire are ChaOS Transfer and ChaOS Wire here)
work. Licence: **GNU General Public License, version 3 or later**. TortOS
releases up to v1.6.0 were MIT. This fork stays under GPL-3.0-or-later, so its
full source is published with every build that is shared.

From TortOS 2.4.0: Lore's ebooks and autoread, and Tidy names from the tags.

**The fonts an ebook is read in**, unchanged, each under the SIL Open Font
License 1.1 (`Licenses/*-OFL.txt` on the card):
- **Literata** by TypeTogether - https://github.com/googlefonts/literata
- **Crimson Pro** by Jacques Le Bailly - https://github.com/googlefonts/CrimsonPro
- **Atkinson Hyperlegible Next** by the Braille Institute, Applied Design Works,
  Elliott Scott, Megan Eiswerth and Letters From Sweden -
  https://github.com/googlefonts/atkinson-hyperlegible-next
- **Inter** by Rasmus Andersson - https://github.com/googlefonts/inter

**Diatom** by **Eric Reinsmidt** - https://github.com/ericreinsmidt/diatom

The libretro frontend games run in. Licence: **Mozilla Public License 2.0**
(MIT up to 2026-10-25). Files this fork changes or adds are MPL-2.0 too and are
published.
Diatom carries, under their own licences:
- `libretro.h`, Copyright (C) 2010-2024 The RetroArch team, MIT-style licence
  scoped to that header;
- part of **rcheevos**, Copyright (c) 2018 RetroAchievements.org, MIT.

**plastron** by **Eric Reinsmidt** - https://github.com/ericreinsmidt/plastron

The system libraries TortOS and Diatom link against on the device (SDL2,
SQLite, curl, FFmpeg and others). Their licences are in plastron's package
list, `Licenses/plastron-packages.md` on the card. Its `usbrole` (GPL-3.0),
which looks after what is plugged into the USB-C port, is ChaOS's build of it
with one change (`tools/usbrole`).

**The Brick's graphics driver and Wi-Fi firmware** are their makers' own,
closed: there is no source to publish, and they are not under ChaOS's
license. They are in the image as TortOS's system carries them, unchanged,
because the Brick's screen and Wi-Fi don't work without them.
- **Imagination Technologies**: the PowerVR driver's libraries (`libEGL`,
  `libGLESv2`, `libGLESv1_CM`, `libsrv_um`, `libusc`, `libglslcompiler` and
  those beside them) and the GPU's firmware (`rgx.fw.22.102.54.38`). The
  driver's kernel part, `pvrsrvkm`, is open: MIT or GPL-2.0.
  Since 2.9.6-test the whole system runs the same driver's newer version, with
  Vulkan (DDK 1.19; in 2.9.5-test, Dreamcast games alone): those libraries,
  `libVK_IMG`, `libvulkan`, `libufwriter` and its firmware, as TrimUI's own
  firmware has them, from https://github.com/knulli-cfw/ge8300-drivers. TortOS
  has the older one;
  ChaOS puts these in. Its kernel part is open, MIT or GPL-2.0: **PocketForge**'s
  gpu-km-tsp (https://github.com/pocketforge-os/gpu-km-tsp), with fixes to
  its display half by Tarik Caramanico, from **ZyperOS**
  (https://github.com/tarikbc/ZyperOS), which runs it for its whole system.
- **XRadio Technology**: the XR829 chip's Wi-Fi and Bluetooth firmware
  (`fw_xr829.bin`, `fw_xr829_bt.bin`, `boot_xr829.bin`, `sdd_xr829.bin`). Its
  kernel drivers are open: GPL.

---

## Shaders

**PT SkyWalker541** by **SkyWalker541** - https://github.com/SkyWalker541/PT-SkyWalker541

The pixel transparency shader for Game Boy, Game Boy Color and Game Boy
Advance, ported from GLSL to C to run on the Brick's CPU (in ChaOS-diatom,
`shaders/pt/`). Licence:
**MIT**, Copyright (c) 2026 SkyWalker541.

It builds on:
- **"Hash without Sine"** by **David Hoskins** (https://www.shadertoy.com/view/4djSRW),
  the hash behind the backing grain. Licence: **MIT**, Copyright (c) 2014
  David Hoskins; full text below.
- LCD Dot mode is **inspired by Themaister's dot shader**, which is public
  domain. No code is taken from it.

**crt-lottes-fast**: **[CRTS] "Public Domain CRT-Styled Scalar"** by
**Timothy Lottes** (https://www.shadertoy.com/view/MtSfRK), adapted for
RetroArch by **hunterk**, from libretro's glsl-shaders
(https://github.com/libretro/glsl-shaders, `crt/shaders/crt-lottes-fast.glsl`).
The CRT look for the NES, SNES, Genesis, Master System and TurboGrafx-16,
ported from GLSL to C to run on the Brick's CPU (in ChaOS-diatom,
`shaders/crt/`). Licence: **the Unlicense** (public domain); its full text is
in the original's header, kept beside the port.

**lcd3x** by **Gigaherz**, from libretro's glsl-shaders
(`handheld/shaders/lcd3x.glsl`). The handheld-LCD look for the Game Gear and
the Neo Geo Pocket and Pocket Color, ported the same way (ChaOS-diatom,
`shaders/lcd/`). Licence: **public domain**, as its header says.

**Scanlines**: **Resolution-Independent Scanlines**, based on **"Scanlines
Sine Absolute Value"** by **RiskyJumps**, from libretro's glsl-shaders
(`scanlines/shaders/res-independent-scanlines.glsl`). The lighter CRT
choice, ported the same way (ChaOS-diatom, `shaders/scan/`). Licence:
**public domain**, as its header says.

**Soft CRT**, **Bright CRT** and Dreamcast's **Scanlines + Grille** are ChaOS's
own. **Reflective LCD** is ChaOS's own code, **inspired by the work of**
**Electrical_Ride7461**, whose six screens for the Brick it is after,
**Prashant Vaibhav** (slot, https://github.com/pvaibhav/slot), and **Harlequin**
(https://github.com/HarlequinVG/shaders) and **hi-ban**, with colors after
measurements by **Pokefan531**
(https://github.com/Pokefan531/Handheld-Colorspace-Shaders) and references by
**TWB64**, **PixelShift** and **BGB** (https://bgb.bircd.org).
**LCD Grid** is ChaOS's, worked from Gigaherz's lcd3x without its
color stripes (ChaOS-diatom, `shaders/tv/` and `shaders/lcd/`).

**Smooth**: **MMPX** by **Morgan McGuire** and **Mara Gagiu**
(https://casual-effects.com/research/McGuire2021PixelArt/), adapted for GLSL by
**hunterk**, ported the same way (ChaOS-diatom, `shaders/mmpx/`). Licence:
**MIT**, Copyright 2020 Morgan McGuire & Mara Gagiu; its text is beside the
port, as below.

**Dot** by **Themaister**, from libretro's glsl-shaders
(`handheld/shaders/dot.glsl`), ported the same way (ChaOS-diatom,
`shaders/dot/`). Licence: **public domain**.

**Sharp Pixels**: **sharp-bilinear-simple** by **rsn8887**, after
**Themaister**, from libretro's glsl-shaders
(`interpolation/shaders/sharp-bilinear-simple.glsl`), ported the same way
(ChaOS-diatom, `shaders/cpu_shader.c`). Licence: **public domain**.

---

## Boot animation

ChaOS's boot animation is packed for plastron's splash in the format of
plastron's `scripts/make-splash-frames.py --brick` by Eric Reinsmidt
(https://github.com/ericreinsmidt/plastron, GPL-3.0), whose packing
`tools/genchaosmotion.py` repeats. The animation and the logo are ChaOS's own.

## Overlays

**Brick overlays** by **SkyWalker541** - https://github.com/SkyWalker541/TrimUI-Brick-Overlays,
as collected in NextUI Community Overlays (https://github.com/LoveRetro/nextui-community-overlays).

The Game Boy, Game Boy Color and Game Boy Advance overlays made for the Brick's
screen at a whole-number scale, which ChaOS puts in the card's `Overlays/`
folder at first boot. Renamed for the menu, pictures unchanged; the list is in
`res/overlays/SOURCE.md`. Licence: **CC0 1.0** (public domain dedication), in
`res/overlays/LICENSE-SkyWalker541.txt`.

**Brick overlays** by **KrutzOtrem** - https://github.com/KrutzOtrem/Trimui-Brick-Overlays,
as collected in NextUI Community Overlays. His Brick designs made for a
whole-number scale ("native", the Blank version of each) for Game Boy, Game
Boy Color, Game Boy Advance, Game Gear and Neo Geo Pocket Color, named
"KrutzOtrem - <design>" in the menu, pictures unchanged; which file is which
is in `res/overlays/SOURCE.md`. Licence: **MIT**, Copyright (c) 2025
KrutzOtrem, in `res/overlays/LICENSE-KrutzOtrem.txt`.

**Brick overlays** by **Electrical_Ride7461** - https://www.reddit.com/user/Electrical_Ride7461.
The seven of their TrimUI Brick LCD 1.2.1 for Game Boy, Game Boy Color and
Game Boy Advance, named "Electrical_Ride7461 - <design>" in the menu, pictures
unchanged; which file is which is in `res/overlays/SOURCE.md`. Used and
changeable with their permission (2026-12-31).

## Names and logos

Nintendo, Game Boy, Game Boy Color and Game Boy Advance, NES, Super NES and Pokémon are trademarks of Nintendo (Pokémon with Creatures and Game Freak); PlayStation is Sony's; Genesis, Master System, Game Gear and Dreamcast are SEGA's; the other names and logos shown here and in ChaOS, its overlays and its art included, belong to their owners too. They are there only to say which console is meant. ChaOS is a free, unofficial project: none of these companies makes it, sponsors it or has approved it. ChaOS comes with no games and no BIOS files.

---

## Emulator cores

Unchanged binaries from the libretro buildbot, as TortOS ships them. Each is
its authors' work.

| Core | Systems | Licence | Source |
|------|---------|---------|--------|
| FCEUmm | NES | GPL-2.0-or-later | https://github.com/libretro/libretro-fceumm |
| Beetle SuperGrafx | SuperGrafx games (ChaOS's own build, `tools/build-supergrafx.sh`; its second-game crash was found by Tarik Caramanico for **ZyperOS**) | GPL-2.0 | https://github.com/libretro/beetle-supergrafx-libretro |
| Beetle PCE Fast | TurboGrafx-16 and CD | GPL-2.0 | https://github.com/libretro/beetle-pce-fast-libretro |
| Beetle NeoPop | Neo Geo Pocket and Color | GPL-2.0 | https://github.com/libretro/beetle-ngp-libretro |
| PCSX-ReARMed | PlayStation (ChaOS's own build, `tools/build-pcsx.sh`) | GPL-2.0 | https://github.com/libretro/pcsx_rearmed |
| mGBA | Game Boy, Color and Advance | MPL-2.0 | https://github.com/libretro/mgba |
| Snes9x 2010 | SNES | **Non-commercial** | https://github.com/libretro/snes9x2010 |
| Genesis Plus GX | Genesis, Master System, Game Gear | **Non-commercial** | https://github.com/libretro/Genesis-Plus-GX |
| Deadcast 1.3.5 by tyrannotorus, built on Flycast by flyinghead | Dreamcast (ChaOS's own build with its changes, `tools/build-deadcast.sh`; a program of its own, not a core) | GPL-2.0-or-later | https://github.com/tyrannotorus/emulator-dreamcast-deadcast, https://github.com/flyinghead/flycast |
| chdman, from MAME 0.273 by Aaron Giles and the MAME team | Convert Discs to CHD (`tools/chdman/build.sh`) | BSD-3-Clause | https://github.com/mamedev/mame |

**Snes9x 2010 and Genesis Plus GX forbid commercial use.** This OS may not be
sold, put behind a paywall, or shipped with a device that is sold.

---

## Code ChaOS carries

- **QR Code generator library** by **Project Nayuki** (https://www.nayuki.io/page/qr-code-generator-library), `src/qrcodegen.c` and `src/qrcodegen.h`, unchanged from https://github.com/nayuki/QR-Code-generator (commit bcfe1b0): the QR code on a Get Homebrew game's page. Licence: **MIT**, Copyright (c) Project Nayuki; the notice is in the files.
- **7-Zip's C decoder** by **Igor Pavlov** (https://7-zip.org), `lib/7z/src`, unchanged from https://github.com/ip7z/7zip (26.06): games in `.7z` archives, in ChaOS and in ChaOS-diatom. Licence: **public domain**, as the files say.

## What ChaOS brings for ports

Programs ports ask the Brick for, which it hasn't got. Each one's licence text goes on the card beside it.

- **Python** 3.11 (https://www.python.org, https://github.com/python/cpython), built by `tools/build-python.sh`: what PortMaster's own app and some ports' scripts run on. Licence: **Python Software Foundation License** (`Licenses/ports/python-LICENSE.txt`).
- **Zip** 3.0 by **Info-ZIP** (https://infozip.sourceforge.net), built by `tools/build-zip.sh`: for ports whose patchers pack files. Licence: the **Info-ZIP license** (`ChaOS/ports/pybin/zip-LICENSE.txt`).
- **libudev-zero** 1.0.3 by **illiliti** (https://github.com/illiliti/libudev-zero), built by `tools/build-libudev.sh`: the udev library Weston ports look for. Licence: **ISC** (`ChaOS/ports/lib/libudev-LICENSE.txt`).

## Ideas from players

- **Trebuchet**: Turbo Speed, how fast a turbo button presses (Button Mapping). Thank you.
- **ppy** (on Discord): found that the codec's DAC compressor squashed the
  sound on the Brick's speaker and headphones (Super Mario Bros.' coins at
  different loudness, a crescendo in Muse flattened), and how to turn it
  off. ChaOS turns it off in the device tree, on the Brick and the Brick
  Pro (2.9.2-test). Thank you.
- **Aquilus** (on Discord): a port's log grown to 800 MB, now capped at
  8 MB; Einhänder's box art, now found when a card writes it "Einhaender";
  and the Windows installer's false alarm. Thank you.

## Art, fonts and data

- **Josefin Sans** by **Santiago Orozco**: the UI and wordmark font. SIL Open
  Font License 1.1; full text in `res/fonts/OFL.txt`.
- **Jost** by **Owen Earl** (indestructible type): ChaOS's fallback for the
  letters Josefin Sans doesn't have, Russian's Cyrillic,
  `res/fonts/menu-more.ttf`. SIL Open Font License 1.1; full text in
  `res/fonts/OFL-jost.txt`.
- **Noto Sans** (Google, and for Japanese, Chinese and Korean, Adobe), 39
  files, and **Noto Serif Tibetan** (`res/fonts/names`), unchanged, as
  Debian packages them: names in every other language. SIL Open Font License
  1.1; full text in `res/fonts/OFL-noto.txt`. They are put together by
  **FreeType**, **HarfBuzz** (MIT) and **FriBidi** (LGPL-2.1-or-later), which
  are among the port libraries below.
- **Galmuri11** (Lee Minseo) and **Tiny5** (the
  Tiny5 Project Authors, Stefan Schmidt): the ChaOS Pixel Burst theme's
  fonts, `res/fonts/pixel.ttf` and `pixel-head.ttf`. SIL Open Font License 1.1;
  notes in `res/fonts/PIXEL-FONTS.md`, full texts in `res/fonts/OFL-pixel-galmuri.txt` and `OFL-pixel-tiny5.txt`.
- **Console photographs** by **Evan Amos** (Vanamo Online Game Museum,
  Wikimedia Commons): the "Fancy Pants" shelf cards. Public domain, released
  by the author. Console designs belong to their makers and appear here to
  identify each platform.
- **Cartridges and discs** recreated by **SkyWalker541** to match the
  original physical media: the "Physical Media" shelf cards
  (`res/cards/media/SOURCE.md`). Console makers' names and marks belong to
  their makers and appear here to identify each platform.
- **Mozilla's root certificate list**, as published by the curl project: used
  to check HTTPS servers. MPL-2.0.
- **Libraries for ports**, added to the image's `/usr/lib` because ports expect any system to have them: **OpenAL Soft** 1.24.3 (LGPL-2.1-or-later), **mpg123** (LGPL-2.1), **libsndfile** 1.2.2 (LGPL-2.1-or-later), **Ogg**, **Vorbis**, **FLAC**, **Opus**, **opusfile** and **Speex** (BSD-3-Clause, Xiph.Org), **bzip2** 1.0.8 (bzip2 licence), **Zstandard** 1.5.7 (BSD), **libmodplug** (public domain), **FluidSynth** 2.5.7 (LGPL-2.1-or-later, with **GCEM**, Apache-2.0, built in), **SDL2_mixer** 2.8.1, **SDL2_net** 2.2.0 and **SDL2_gfx** (zlib), and, for ports alone in `/usr/lib/chaos-ports`, **SDL2** 2.32.10 with plastron's PowerVR driver and ChaOS's changes (`res/ports/sdl2`). Built by `tools/build-portlibs.sh` from `dist/brick/portlibs-source.tar.xz`, which is in each release's sources archive and says where each came from; their licences are in `Licenses/ports/` on the card.

- **The rest of the libraries ports count on**, in the image's `/usr/lib` too, with **stat** and sha256sum (GNU coreutils), GNU **find**, **grep** and **tar** (GPL-3.0-or-later), **bzip2** and **rsync** (GPL-3.0-or-later): X11's, Wayland's and PulseAudio's client libraries, cairo, pixman, fontconfig, OpenSSL 1.1, ICU, libevdev, libtheora and about a hundred more, and the **DejaVu** fonts, each under its own licence, unchanged from **Ubuntu** 20.04's packages (SDL 1.2, as **sdl12-compat**, from 24.04 and **{fmt}** from 25.10); and, built by ChaOS, **FFmpeg** 4.4.2 (https://ffmpeg.org, LGPL-2.1-or-later, its own decoders alone) and **ICU** 63's data (Unicode's licence). `dist/brick/portset/PACKAGES.txt` lists every package and library, `SOURCES.txt` every source, all of which are in each release's sources archive; the licences are in `Licenses/ports/` on the card. Built by `tools/build-portset.sh`.
- **For ports whose program is 32-bit alone**, the same from Ubuntu 20.04's 32-bit packages: the **GNU C Library** (LGPL-2.1-or-later), GCC's **libstdc++** and libgcc (GPL-3.0 with the runtime exception), **OpenAL Soft** (LGPL-2.0-or-later), FreeType, OpenSSL, **SDL2_ttf** (zlib), **Vorbis** and **Ogg** (BSD-3-Clause), **libmodplug** (public domain) and about forty more, unchanged (`dist/brick/portset/PACKAGES32.txt`); **alsa-lib** 1.2.2 (LGPL-2.1-or-later), built from Ubuntu's source with the name of one setting changed; and **SDL2** and **SDL2_mixer** as ChaOS builds them for ports. Their licences are in `Licenses/ports/32-bit/` on the card. What draws and plays for them, `tools/gl32` and `tools/snd32`, is ChaOS's. Built by `tools/build-armhf.sh`.
- **ChaOS's own pieces that load inside a game** (its screen and sound helpers' halves, and two small ALSA libraries) are GPL-3.0-or-later like the rest of ChaOS, with an additional permission under section 7, at the head of each source file, to be loaded by any program.
- **The lights** (Appearance > LED Lights, and their kernel module) are ChaOS's own code. What the lights are, their order, their colors' order, how bright they may go and the pin that powers them were learned from **TrimUI**'s own kernel for the Brick and Brick Pro (https://github.com/trimui), and **spruce** (https://github.com/spruceUI/spruceOS), with its team's permission, is where that pin was confirmed. **Direction**, a stick's ring showing the way it is pushed, is after **CRKD**'s controllers. No code of theirs is in it.
- **The stick pages** (Stick Settings: dead zone, full push and response, drawn live) were made with the **MCON** controller's app as the one to live up to. Nothing of it is used.
- **The wallpapers** that come with ChaOS are its own drawing (`tools/make-wallpapers.py`).
- **Glass** (Appearance > Menu Color & Glass) is ChaOS's own drawing, after two ideas: the see-through handhelds of the late nineties, **Nintendo**'s Atomic Purple above all, and **Apple**'s Liquid Glass.
- **spruce** (https://github.com/spruceUI/spruceOS), with its team's kind permission: the guide to which libraries ports need on a Brick, from the set spruce ships with its PortMaster, and to telling PortMaster how many sticks a device has. No file of spruce's is in ChaOS.
- **GNU bash** 5.1.16 (https://www.gnu.org/software/bash/, GPL-3.0-or-later): `/bin/bash` in the image, unchanged, for ports. Its licence is `Licenses/bash.txt` on the card and its source is in each release's sources archive (`dist/brick/bash-source.tar.xz`, built by `tools/build-bash.sh`).
- **squashfs-tools** 4.6.1's **unsquashfs** (https://github.com/plougher/squashfs-tools, GPL-2.0-or-later), built static with **zlib** 1.3.1 (zlib licence), **xz** 5.6.3 (0BSD and public domain), **Zstandard** 1.5.6 (BSD) and **LZ4** 1.10.0 (BSD-2-Clause): unpacks ports' runtimes on the card (`TortOS/ports/bin/unsquashfs`), unchanged. Its licence is `Licenses/squashfs-tools.txt` on the card and its source is in each release's sources archive (`dist/brick/unsquashfs-source.tar.xz`, built by `tools/build-unsquashfs.sh`).
- **The Favorites, Muse, Recently Played, Ports and PICO-8 cards** are ChaOS's own, with no third-party images: in Plain Jane on the drawn set's own card (`tools/cardstyle.py`, `tools/genpico8card.py`), in Fancy Pants the PICO-8 card is rendered in 3D (`tools/raymarch.py`, `tools/genpico8fancy.py`) and the other four are pictures made for ChaOS, below. The PICO-8 cards are a generic cartridge with a pixel heart, nothing of PICO-8's own logo; their pink is a color of its palette. Muse's Fancy Pants card is a first-generation iPod, its picture by SkyWalker541 for ChaOS (`res/cards/fancy/source/muse-ipod.png`), cleaned and framed by `tools/genmusephoto.py`; it replaces TortOS's iPod photograph, whose source was never recorded. Favorites' and Recently Played's Fancy Pants cards are a red heart and a wall clock, their pictures by SkyWalker541, generated with Gemini for ChaOS (`res/cards/fancy/source/favorites-heart.jpg`, `recent-clock.jpg`), cut by `tools/genfavrecentphoto.py`.
- **ChaOS logo** ("Handheld burst"): original pixel art made for ChaOS, drawn
  pixel by pixel in `tools/genlogo.py` with no third-party images or fonts;
  see `res/logo/SOURCE.md`.

---

## The website

The site at https://skywalker541.github.io/ChaOS/ (`web/`) is ChaOS's own:
its pictures are ChaOS's screens, captured from the launcher, and its opening
is the boot animation's own squares and paths (`tools/genwebboot.py`, from
`tools/genchaosmotion.py`). It uses **Josefin Sans** by Santiago Orozco (SIL
Open Font License 1.1, `web/OFL.txt`). The games on its screens are invented
names, and the port screenshot shown is from PortMaster's catalog.

---

## Services

- **libretro-database**'s cheat files (https://github.com/libretro/libretro-database,
  `cht/`, CC BY-SA 4.0, by libretro and its contributors): not in the image. The
  Brick fetches a game's file when the player asks (Get Cheats); the website's
  lists of those files (`cheats/`, made by `tools/cheat-index.py`) are shared
  under the same licence, with a LICENSE.txt saying so. ChaOS-diatom applies
  RetroArch's memory cheats as RetroArch's cheat manager does, written from
  its behaviour rather than its code.
- **RetroAchievements** (https://retroachievements.org): achievements.
- **libretro thumbnails** (https://thumbnails.libretro.com): box art.
- **MusicBrainz Cover Art Archive** (https://musicbrainz.org): album art.
- **itch.io** (https://itch.io): homebrew games and their box art (Get Homebrew, and Search itch.io for a game's cover), from its public tag feeds, its download pages and, with the player's own API key, its API. Each game and cover is its developer's; ChaOS keeps nothing of itch.io's and is not affiliated with it.
- **NextUI-Itchio-Pak** by Christophe Vanlancker (https://github.com/carroarmato0/NextUI-Itchio-Pak, MIT): how to read itch.io's tag feeds on a handheld and how its free and paid downloads work, which ChaOS's own itch.io code (src/itch.c, src/itchdl.c, src/hbcat.c) follows, and what Get Homebrew's catalogue, game pages and content warnings offer. Six of its test files are in `tools/fixtures/itch` (MIT, unchanged).
- **PortMaster** (https://portmaster.games, https://github.com/PortsMaster/PortMaster-GUI, MIT): ports, and the files they run with. Not in the image: the Brick downloads PortMaster's own release only when you choose **Get PortMaster**. Each port's screenshot in ChaOS's PortMaster browser comes from PortMaster's catalog and is its porter's or developer's. ChaOS's settings for it (`res/ports/mod_ChaOS.txt`, MIT) follow its other systems' `mod_*.txt`.
- **minui-portmaster** by ben16w (https://github.com/ben16w/minui-portmaster, MIT), which NextUI's PortMaster pak now points to: the reference for running PortMaster on a TrimUI Brick.
- **Syncthing** (https://syncthing.net, https://github.com/syncthing/syncthing, MPL-2.0): keeps folders the same across the player's devices. Not in the image: the Brick downloads Syncthing's own arm64 release, the version and its SHA-256 pinned in `src/syncthing.h`, only when you choose **Get Syncthing**, and runs it unchanged. ChaOS talks to it through its REST API; no Syncthing code is in ChaOS.
- **PICO-8** by Lexaloffle Games (https://www.lexaloffle.com/pico-8.php), proprietary: not included and never downloaded by ChaOS. ChaOS runs the player's own purchased copy (its Raspberry Pi build) from the card's `PICO-8` folder. Running it through a `wget` that hands Splore's downloads to curl (`res/pico8/bin/wget`) is **spruceUI**'s approach (https://github.com/spruceUI/spruceOS, `Emu/PICO8`); ChaOS's script is its own, written for the two calls PICO-8 makes.
- **RomM** support speaks [RomM](https://github.com/rommapp/romm)'s own API (AGPL-3.0 server, not included), as its handheld client [Grout](https://github.com/rommapp/grout) (MIT) uses it; no code from either is in ChaOS.

---

## Links

Where to find those named above without a link beside their name. Everyone the
website credits is in this file, which goes on every card (`make check-credits`).

- **Eric Reinsmidt**: https://github.com/ericreinsmidt
- **SkyWalker541**: https://github.com/SkyWalker541
- **ChaOS-diatom**: https://github.com/SkyWalker541/ChaOS-diatom
- **Claude, by Anthropic**: https://claude.ai
- **tyrannotorus (Deadcast)**: https://github.com/tyrannotorus
- **flyinghead (Flycast)**: https://github.com/flyinghead
- **crt-lottes-fast**: https://github.com/libretro/glsl-shaders/blob/master/crt/shaders/crt-lottes-fast.glsl
- **lcd3x**: https://github.com/libretro/glsl-shaders/blob/master/handheld/shaders/lcd3x.glsl
- **Resolution-Independent Scanlines**: https://github.com/libretro/glsl-shaders/blob/master/scanlines/shaders/res-independent-scanlines.glsl
- **MMPX**: https://casual-effects.com/research/McGuire2021PixelArt/
- **Dot**: https://github.com/libretro/glsl-shaders/blob/master/handheld/shaders/dot.glsl
- **sharp-bilinear-simple**: https://github.com/libretro/glsl-shaders/blob/master/interpolation/shaders/sharp-bilinear-simple.glsl
- **Themaister**: https://github.com/Themaister
- **libretro**: https://www.libretro.com
- **Evan Amos**: https://commons.wikimedia.org/wiki/User:Evan-Amos
- **Josefin Sans**: https://github.com/googlefonts/josefinsans
- **Jost**: https://github.com/indestructible-type/Jost
- **Noto**: https://fonts.google.com/noto
- **Galmuri11**: https://github.com/quiple/galmuri
- **Tiny5**: https://github.com/Gissio/font_tiny5
- **NextUI (ports' buttons, as PortMaster sets them, follow its lead)**: https://github.com/LoveRetro/NextUI
- **RomM**: https://romm.app
- **Cover Art Archive**: https://coverartarchive.org
- **SDL**: https://www.libsdl.org
- **OpenAL Soft**: https://openal-soft.org
- **FluidSynth**: https://www.fluidsynth.org
- **libsndfile**: https://github.com/libsndfile/libsndfile
- **Xiph.Org**: https://xiph.org
- **FreeType**: https://freetype.org
- **HarfBuzz**: https://github.com/harfbuzz/harfbuzz
- **FriBidi**: https://github.com/fribidi/fribidi
- **rsync**: https://rsync.samba.org
- **Ubuntu**: https://ubuntu.com
- **MAME (chdman)**: https://www.mamedev.org

---

## Licence texts not carried elsewhere

### Hash without Sine (MIT)

```
Copyright (c) 2014 David Hoskins.

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

### PT SkyWalker541 (MIT)

The full text is in ChaOS-diatom, `shaders/pt/LICENSE`.

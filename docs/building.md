# Building TortOS

Both devices run TortOS on [plastron](https://github.com/ericreinsmidt/plastron),
and plastron's build is what builds TortOS for them: it runs `mk/cross.mk`
with its own cross-compiler and libraries, and `mk/payload.sh` to lay out what
goes on the card, from this working tree (its Makefile's `TORTOS_SRC`). This
Makefile is for everything else. The host needs Docker (for plastron and the
mGBA core) and, for regenerating art, Python with Pillow, plus ffmpeg.

```sh
make check      # every check below, offline, in a second or two (also plain `make`)
make vendor     # the six libretro cores  -> vendor/
make native     # host build of the launcher, for working on how it looks
make boot       # regenerate the boot animation
```

**The cores come from [scutes](https://github.com/ericreinsmidt/scutes)**,
which keeps the exact files TortOS ships, and they don't change: a save state
records the version of the core that wrote it, and Diatom refuses any other,
so a new core would cost players their states. One of the six is our own
build. Every MBC2 Game Boy cartridge segfaults on the buildbot's mGBA -
Kirby's Pinball Land, Wave Race, Golf, X, both Final Fantasy Legends - a
regression reported as mgba-emu/mgba#3859 and fixed upstream the same day, so
`mk/build-mgba-bridge.sh` built libretro's pinned tree with only upstream's
own fix applied, hardened to match the official build. That file is the one
on scutes, and the script stays as the record of how it was made.

`make check` runs before every commit. Each part can be run alone, and each
exists because something once broke in a way nothing noticed:

| | |
|---|---|
| `check-menus` | what each menu CONTAINS in a given state, with no renderer and no device |
| `check-menu-hints` | every hint written in the source fits the widest panel, measured in the menu font and Pixel Burst's (`tools/menu-hints.py`, the launcher's `--fit-hints`) |
| `check-audioout` | where sound goes given a cable, a headset and a setting - all eight combinations |
| `check-shoulder` | L1 and R1 in Muse and Lore: a tap skips on release, a hold seeks and never skips (a held shoulder used to skip about eleven tracks a second) |
| `check-idle` | the Auto Off clock, including the charger case and the counter wrapping |
| `check-battlog` | the battery audit's boot line waits for the gauge's first percent, written once, with a give-up after 30 s |
| `check-power` | plugged in, charging and running on the battery told apart from the kernel's own files; the low and empty points still watched with the cable in and not charging |
| `check-portbatt` | a port warned of a low battery once and ended cleanly at empty, frozen with its screen off too: the launcher's own wait loop on a real child |
| `check-battery` | the launcher itself, on a made-up battery: Auto Off and updates by the cable, the warnings and ports by the battery |
| `check-ovlfit` | which overlays fit a console at which Display Mode and where (an offset window moves the picture into it), what each draws (a frame, a tint, or a grid, which is never offered with a shader on), and every overlay shipped measured with those rules |
| `check-rommbak` | what RomM's sync replaces is kept first: long and Japanese names, a full card, a dropped connection, and every file call cut short or failed, the player's save whole after each |
| `check-rommsync` | Sync Saves on the real launcher against the stand-in server, on a card with no backup folder yet above all (until 2.8.10-test every state's backup failed there, and the state was replaced) |
| `check-dreamcast` | Dreamcast: the GPU's driver changed for a game and changed back, in every way that can go wrong (in use, won't load, finds no GPU), with stand-ins for the kernel's; what Deadcast is handed; the request between the two launchers; a `.gdi`'s tracks not shown as games; and Deadcast's side of the launcher's protocol (its `launcher.cpp`, from the source shipped) with a game that isn't one: states, Undo, discs, Button Mapping, shortcuts, notices, every way out |
| `check-cdconv` | disc games made `.chd` files: what is found, playlists and shared tracks, `.zip` files read by ChaOS itself (damaged, lying about their size, or naming a path outside), and that the original is whole when it fails or is stopped; `CHDMAN=<a chdman for this machine>` tries the real one |
| `check-display` | Display Mode's default for each console, kept and read back, PT at every mode; and Aspect Shape there for NES and SNES at Aspect alone, each row beside it moving only its own setting, on the shelf and in a game |
| `check-drawer` | Muse's and Lore's drawer (`src/drawer.h`): the slider's place says whether it is open; the blur behind it; and mute's two keys, through `src/device/brick.c` itself |
| `check-wallpaper` | Wallpaper and Glow (`src/wallpaper.h`): which files are pictures, sizes and turns read from damaged ones, each way up and every size made the screen's, and each wallpaper that ships |
| `check-crtfilter` | CRT Filter (`src/crtfilter.h`): each look at every setting as light as no filter, gray, and whole pixels; Dark Corners dark only there |
| `check-crtpaths` | the same filter where the CPU draws, each run for real with a file for the Brick's screen (`tools/fakefb.c`): a Dreamcast game's Loading, the power menu over a port or PICO-8, and popups over a running game |
| `check-glass` | Glass, the menus' look (`src/glass.h`): each plastic by its name, pieces of every size painted inside their bounds, and a menu's words light enough against each plastic whatever is behind it |
| `check-shelfcolors` | every shelf's color, the consoles' and ChaOS's own, far enough from every other |
| `check-reader-look` | an open ebook's options in the book's own colors, the same with Appearance's Glass on as off, and its own Glass its own |
| `check-bubbles` | the chosen row of each menu, in every theme, with Glass and without: its words and its arrow inside the bubble, and on the middle of it |
| `check-lights` | The Brick's lights (`src/lights.c`): what every style, effect and alert asks of them, on both devices, charging, low, in a game; that a part's settings are read back as they were kept |
| `check-brickleds` | Their kernel module, `dist/brick/plastron/source/brick-leds.c` as it is, on a stand-in kernel and light controller: whole pictures only, never with the supply off, nothing sent while nothing moves, and nothing left behind; and that the built module is that source's |
| `check-drawer` | Muting, a gap in the pad's queue, and a port's screen kept opaque (`plat_port_opaque_keep`) |
| `check-btvol` | Who turns a Bluetooth headset down, it or ChaOS (`src/btvol.h`) |
| `check-stickcal` | Calibrate Sticks' steps (`src/stickcal.h`) |
| `check-displayer` | The volume line over a port (`src/displayer.h`): which layers of the display engine's it asks for, beside whatever else is shown; and that no device's address reaches a log (`src/logaddr.h`) |
| `check-usbrole` | a USB headset plugged in: its microphone's monitor is off and its music at full, told apart by how the headset says it is wired, not by names; and every other DAC's controls as before |
| `check-supergrafx` | the SuperGrafx core as it ships: a game made here sees a SuperGrafx's memory and a TurboGrafx's does not, twice over in one run (the second game crashed it) |
| `check-pcsxcard` | the PlayStation core as it ships: resumed, a game has its own memory card and not a new one (every resume used to look like a card swap, which some games won't save after); a card changed since is still new, and an older core's states still load |
| `check-resumepick` | a game starts from its save when that is newer than where it was left and came from another device, the resume kept first; from where it was left in every other case (dates moved, the power gone mid-game, nowhere to keep it), on the launcher with a stand-in Diatom |
| `check-cheevos` | the achievement half: parsing and filtering |
| `check-rahash` | the C and Python ROM hashers agree, over the whole library |
| `check-raset` | the C and Python set converters agree (needs `RA_USER`/`RA_PASS`) |
| `check-artscrape` | two name normalizers agree on every candidate |
| `check-artrun` | whole Box Art runs against a fake network: Replace keeps a cover it cannot better, and a checksum names the ROM in a zip, not the readme beside it |
| `check-hare` | nothing on the file server is reachable without the PIN |
| `check-httpd` | request parsing, including the malformed ones |
| `check-xfer` | upload paths cannot escape the directory they were aimed at |
| `check-config` | systems.cfg fills the shelf's slots: 30 named, and a slot each for the shelves the launcher adds, so none drops off a card with systems added |
| `check-db` | a shipped default never overwrites a choice, and the two scopes stay apart |
| `check-stats` | play time is recorded, and a LAUNCH still writes nothing |
| `check-sort` | a shelf sorts the way it says it does, and the same shelf twice the same way |
| `check-bt` | a device name from the air is only ever data; an address is validated |
| `check-radio` | no screen waits for Wi-Fi or Bluetooth (`src/radio.h`): both made slow, no frame of a menu or the Wi-Fi screen waits, an answer from before a change is dropped, nothing is asked with no screen up, and closing ends what they were waiting for |
| `check-notices` | the pill at the top of the shelf (`src/notices.h`): one at a time, what B hides and for how long, each switch its own, a failure always told |
| `check-btloop` | Bluetooth's reconnect loop, TortOS's own in launch.sh, run with stand-ins: asleep on its pipe while Bluetooth is off, woken by the menu (bt_loop_wake), it dials a remembered headset and the sound follows; turned off, it withdraws the headset and sleeps again without spinning |
| `check-bluetooth-state` | Where headsets' pairings are kept: TortOS 2.3.0's Bluetooth script, changed as the image's is (tools/chaos-bluetooth.sh), on a card with the partition for them, without it, and with a broken one |
| `check-datapart` | The games partition is called ChaOS: TortOS 2.3.0's datapart, changed as the image's is (tools/chaos-datapart.sh), run in each state a boot finds the card in, rootswitch's early mount included |
| `check-testimage` | A test image's boot rule (tools/testimage-rule.sh), in a ChaOS release's own init.d/tortos (tools/fixtures/init.d-tortos), against a card in each state: a test image over a release, over another test image, over a card numbered far above it, the same one not copied twice, the real release over a test image, the same test image put back after its release, a release never over a higher one; in sh and busybox ash. Test images were once numbered past their release, and the card then refused the real draft |
| `check-wifilock` | The boot's wifi_on (sd/brick/launch.sh) run twice at once against fake commands, in sh and busybox ash: one supplicant start, one DHCP client, and the locks it shares with src/wifi.c free afterwards with the client still running. The Wi-Fi screen opened during the boot's start could start either twice |
| `check-portaudio` | ports' sound through the Brick's own ALSA, OpenAL Soft and SDL (arm64, under qemu-user) with the ALSA helper preloaded, and a port's default device is what its log says, and on a headset SDL plays in short periods; needs `gcc-aarch64-linux-gnu` and `qemu-user` |
| `check-portset` | the libraries every port can count on (`dist/brick/portset`): none the Brick has already, none missing one of its own, every license there, and all that PortMaster's catalog and runtimes ask for |
| `check-portmap` | Button Mapping for ports: a port's list of keys found and read as its mapper reads it, each row changing its own button alone, every key of the picture reached; and a port started with changed keys, on both mappers, with nothing in PortMaster's folder or the port's different after |
| `check-portenv` | what ports and PortMaster's app are told of the sticks: two on a Brick Pro, none on a Brick |
| `check-portfit` | ports' SDL: a window smaller than the screen fills it in its own shape, one larger is made to fit, and a game's own OpenGL state is as it left it |
| `check-portold` | old ports' scripts: they start (PortMaster's pad list is too long for them), and their saves are the port's own, in `Saves/Ports`, though the card holds no links |
| `check-portsys` | which mounts a port left are taken off after it (loop devices' alone), whatever is in their names |
| `check-portmount` | a port's runtime: mounted as it is on ChaOS's kernel, unpacked on one before it or where the mount is refused, and the unpacked copy kept only while it is needed |
| `check-names` | names in every language (`src/names.c`): a sample of each language with every letter from a font, joined and ordered as its script asks (Arabic, Hebrew, Hindi, Thai), names cut to fit and lines ended at whole characters, any bytes at all taken, and the launcher as before with no fonts there. `build-native/names-check res/fonts out.png` draws them all to look at |
| `check-armhf` | 32-bit ports: the library set (`dist/brick/armhf.tar.xz`) whole and all 32-bit; a program that draws every way a port may gets the same from this machine's OpenGL ES itself and through the bridge (`tools/gl32`); and a tone comes out whole, on time, and goes on after running dry (`tools/snd32`) |
| `check-portfollow` | a port's sound follows the Bluetooth headset (the follow plugin, `tools/alsafollow/chaos-follow.c`): on the Brick's own ALSA with each way a port plays, to stand-in devices, a headset that drops mid-play sends the sound to the mixer and back when it returns, one on the mixer moves to a headset that connects unless Audio Output says not, through the configuration `res/ports/sound.sh` writes, and the plugin in `dist/brick` does the same; needs `gcc-aarch64-linux-gnu`, `qemu-user` and ALSA's headers |
| `check-musec` | the launcher's side of Muse against a stand-in: a pause for a port or power-off waits for Muse's LETGO, and a track ending in that wait starts no next one until after the port |
| `check-musedec` | Muse's decoder through FFmpeg 6.1.1 (the Brick's): a song plays at its own level, with no peak clipped, its length and position kept; needs FFmpeg's `-dev` packages |

They are offline and need no device. A screen's rows are a pure function of
its state precisely so the first two can exist.

The host build renders exactly what the handheld renders, and can be asked for
a single frame:

```sh
TORTOS_ROOT=… TORTOS_ROMS=… TORTOS_FONT=res/fonts/menu.ttf \
  build-native/tortos --shot /tmp/shelf.png --screen games
```

`--menu [row]` draws the TortOS menu over that shelf, and `--slots <n>
[aspect]` draws one frame of the save/load carousel over synthetic game
frames - the two screens that otherwise need a game running on a device before
they can be looked at. `--jump <n>` applies n letter-jumps first (negative for
up), so where the d-pad lands on a real library can be checked without a hand
on the device. Every shot names the screen and the focused item on stderr, so
a sequence of them reads back as a list of what was actually drawn.

## On device

Build in plastron's checkout: `make brick BRICK_TARGET=tortos-rebuild` for the
Brick, or `make` for the Pixel 2's whole card image. A full `make brick` also
writes a card image.

A plastron development build has SSH on the USB cable, with the key in
plastron's `local/authorized_keys`: `ssh root@10.55.0.2` on the Brick, `ssh
root@10.42.0.1` on the Pixel 2. Files go over `scp -O` (there is no SFTP
server), to `/tmp` first: compare checksums on both ends before moving one
into place in `/mnt/SDCARD/TortOS/`. A release has no key and starts no SSH
server.

## Layout

```
src/            the launcher (GPL-3.0-or-later)
docs/           the guide, and building
mk/             the device build plastron runs, the payload, the cores
tools/          the boot-animation and card generators, the achievement
                fetcher, and the checks
res/            the boot animation, the system cards, the font, Over The
                Hare's page, and the marks and screenshots the README shows
config/         systems.cfg as shipped; the rest is compiled in
sd/             each device's launch.sh, and bt-alsa.sh, as they land on the card
vendor/         the libretro cores, hash-pinned from scutes, and XZ
                Embedded for the updater
```

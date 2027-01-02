# TortOS. The device builds, for the TrimUI Brick and the GKD Pixel 2, are
# plastron's (github.com/ericreinsmidt/plastron): its Buildroot builds the
# launcher and Muse with mk/cross.mk and lays out the card with mk/payload.sh,
# and the version below is read from here. What this Makefile does is the rest:
# the offline checks, a host build of the launcher, the cores, and the assets.
# docs/building.md says how to work on a device.

.PHONY: all clean native vendor boot chaosboot checkmark \
        check check-cheevos check-hare check-httpd check-idle check-battlog check-power check-portbatt check-battery check-ovlfit check-rahash \
        check-raset check-rasession check-wificonf check-xfer check-menus check-artscrape check-artrun check-audioout \
        check-db check-stats check-sort check-bt check-radio check-notices check-ss check-update check-asan \
        check-release check-updater check-chaos-names check-itch check-itchdl check-hbcat check-discset check-cover check-ports check-portset check-portenv check-portmap check-portold check-portfit check-portsys check-portmount check-armhf check-romm check-cheats check-overscan check-pico8 check-syncthing check-gamecore check-gbsort check-lbox check-picload check-menu-hints check-config

all: check

# Everything offline, in one command. There was no umbrella target: every check
# had to be remembered by name, which is a suite in the same sense that a list
# of good intentions is a plan. A check nobody runs is a check that does not
# exist, and check-menus was about to join eight others in that state.
CHECKS = check-display check-cheevos check-hare check-httpd check-idle check-rahash \
         check-raset check-rasession check-wificonf check-xfer check-menus check-artscrape check-artrun check-audioout \
         check-db check-stats check-sort check-bt check-radio check-notices check-ss \
         check-muselib check-tags check-epub check-readpage check-readstyle check-musesink check-musec check-musedec check-musequeue check-museart check-artfind check-controls check-logpack \
         check-clock check-update check-remap check-shots check-pixfont \
         check-release check-updater check-chaos-names check-itch check-itchdl check-hbcat check-discset check-cover check-ports check-portset check-portenv check-portmap check-portold check-portfit check-portsys check-portmount check-armhf check-romm check-cheats check-overscan check-pico8 check-syncthing check-gamecore check-gbsort check-lbox check-picload check-config check-menu-keys check-menu-hints check-menu-lint check-pro-detect check-proamp check-protrim check-logcat check-perf check-pm-gui-art check-cleanup check-fbhold check-portsticks check-cpumode check-alsafix check-portaudio check-btloop check-bluetooth-state check-datapart check-testimage check-keep check-wifilock check-shelf-switch check-hwtest check-strncmp check-clcolors check-btvol check-stickcal check-stslot check-battlog check-power check-portbatt check-battery check-ovlfit check-rommbak check-rommsync check-rommurl check-portfollow check-cardsets check-webcounts check-credits check-list-under check-pico8stick check-shoulder check-sleepoff check-muse-menu check-tagindex check-playlist check-teecap check-names check-pcsxcard check-resumepick check-dreamcast check-cdconv check-usbrole check-drawer check-glass check-bubbles check-reader-look check-shelfcolors check-displayer check-lights check-brickleds check-wallpaper check-crtfilter check-crtpaths check-supergrafx

check: check-sevenz
	@fail=0; for c in $(CHECKS); do \
		printf '\n=== %s ===\n' "$$c"; \
		$(MAKE) --no-print-directory "$$c" || fail=1; \
	done; \
	if [ $$fail -ne 0 ]; then printf '\nsome checks FAILED\n' >&2; exit 1; fi; \
	printf '\nok: every check passed\n'

# The same checks, built with AddressSanitizer and UndefinedBehaviorSanitizer,
# so an overrun, a use after free or undefined behavior fails a check instead
# of passing it. Not part of `check`: it takes about 20 s where `check` takes a
# few. Run it before a release and after touching a parser. Leaks aren't
# caught: macOS's AddressSanitizer has no leak detection. The binaries land in
# build-native/ as usual, and the next `make check` rebuilds them plain.
SANITIZE = -fsanitize=address,undefined -fno-omit-frame-pointer \
           -fno-sanitize-recover=undefined
check-asan:
	@$(MAKE) --no-print-directory check CC="$(CC) $(SANITIZE)"

# One version number: plastron reads it from here for the card and the About
# page (its package/tortos/tortos.mk). ChaOS: the TortOS release ChaOS's code
# has taken in, which About shows as "Built on TortOS"; ChaOS's own version
# is CHAOS_VERSION. 2.2.1, upstream's newest (2026-11-26).
VERSION ?= 2.3.0

# The ScreenScraper developer pair, from .screenscraper.env in this directory
# (gitignored, never committed). A value already in the environment wins, and
# no file is still a supported build: the defines come out empty and art falls
# back to libretro. plastron's build reads the same file for the devices.
SS_ENV := .screenscraper.env
ss_value = $(shell [ -f $(SS_ENV) ] && sed -n 's/^$(1)=//p' $(SS_ENV) | head -1)
SS_DEVID ?= $(call ss_value,SS_DEVID)
SS_DEVPASS ?= $(call ss_value,SS_DEVPASS)
export SS_DEVID SS_DEVPASS

# The check binaries are rebuilt every time, deliberately.
#
# They take about a second each, and make's mtime comparison is second-granular
# - so editing a source and re-running a check inside the same second silently
# tests the PREVIOUS binary. That is not theoretical: it happened three times on
# 2026-08-30 while checking whether a check actually catches the bug it claims
# to, and each time a clean source read as a failing one.
#
# A check that quietly tests the wrong binary is worse than no check.
FORCE:

# The achievement half, checked on the host. It parses a file and filters a
# list - no SDL, no device, no emulator - and every one of its claims fails
# invisibly on hardware, which is the argument for checking it here.
check-cheevos: build-native/cheevos-check
	@./build-native/cheevos-check

build-native/cheevos-check: tools/cheevos-check.c src/cheevos.c src/cheevos.h \
                            src/atomic.c src/atomic.h src/db.c src/db.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/cheevos-check.c src/cheevos.c src/atomic.c src/db.c -lsqlite3

# Hare's routes: is anything reachable without the PIN? check-xfer proves a
# path cannot climb out of a root; this proves the routes actually ask it, and
# that they are behind the lock - separate claims, and the ones that regress
# when an endpoint is added.
check-hare: build-native/hare-check
	@./build-native/hare-check

build-native/hare-check: tools/hare-check.c src/hare.c src/httpd.c src/xfer.c src/muselib.c \
                         src/epub.c src/release.c src/rajson.c src/net.c src/atomic.c src/update.c src/tags.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -D_GNU_SOURCE -O1 -g \
	      -DTORTOS_VERSION='"check"' -DUPDATE_IMAGE_PREFIX='"TortOS"' \
	      -o $@ tools/hare-check.c src/hare.c src/httpd.c src/xfer.c src/muselib.c \
	      src/epub.c src/release.c src/rajson.c src/net.c src/atomic.c src/update.c src/tags.c -lz

# Hare's transport, driven by a real client over a real socket. An HTTP parser
# is where "looks right" and "is right" part company: every browser sends the
# well-formed case, and only the interesting failures send anything else.
check-httpd: build-native/httpd-check
	@./build-native/httpd-check

build-native/httpd-check: tools/httpd-check.c src/httpd.c src/httpd.h src/xfer.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/httpd-check.c src/httpd.c

# Hare's path safety: can a browser on the LAN climb out of the three roots?
# Every other check in here protects a feature; this one protects the device.
check-xfer: build-native/xfer-check
	@./build-native/xfer-check

# What a menu contains, for a given state. The point of the menu design: a
# screen's build function takes state and produces rows with no renderer and
# no device, so this is answerable here instead of by looking at a handheld.
# Every menu defect this screen has had was some form of "nobody noticed the
# list was wrong", and every one of them needed a device to see.
#
# It links the pure halves of the screens and NOT SDL. If it ever needs SDL to
# link, the menu design has failed - reopen it rather than adding the flag.
# A menu's key handler acts on what a row is (menu_row.id), never on where it
# is: the regression of 0.10.2, 2.7.0 and 2026-11-25 (tools/menu-lint.py)
check-menu-lint:
	@python3 tools/menu-lint.py src/*.c

check-menus: build-native/menu-check
	@./build-native/menu-check

# Where sound goes, given a cable, a headset and a setting. Eight combinations
# and a five-line rule, which is exactly the kind of thing that is obviously
# right until a headset connects mid-game and it is not.
check-audioout: build-native/audioout-check
	@./build-native/audioout-check

build-native/audioout-check: tools/audioout-check.c src/audioout.c \
                            src/audioout.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/audioout-check.c src/audioout.c

# What MENU > Controls says: every button on exactly one page, and rows short
# enough to sit still. The page is the device's own copy of the controls list,
# so what it omits is invisible until somebody goes looking for a button.
# ChaOS: Button Mapping's tables
# ChaOS: the pixel names' letters and layout (src/pixfont.c)
check-pixfont: build-native/pixfont-check
	@./build-native/pixfont-check

build-native/pixfont-check: tools/pixfont-check.c src/pixfont.c src/pixfont.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -O1 -g -o $@ tools/pixfont-check.c src/pixfont.c

# ChaOS: screenshots, per game (src/shots.c)
# ChaOS: the ChaOS menu's every page, in both Game List Views and every UI
# Direction, built and keyed by the launcher itself: a key must land on the
# row drawn (2.7.0's Shelves page didn't). Needs the native build; an empty
# card in a scratch folder.
# Every menu hint written in the source fits the widest panel, in the menu
# font and in Pixel Burst's: a wider one slides instead of being read. Nothing
# measured hints; the Controls Layout hint overflowed in 2.8.0-test3 and was
# found by eye (tools/menu-hints.py, the launcher's --fit-hints).
check-menu-hints: native
	@t=$$(mktemp -d) && mkdir -p $$t/root $$t/roms $$t/card $$t/ud && cp config/systems.cfg $$t/root/ && \
	python3 tools/menu-hints.py src/*.c > $$t/hints && \
	TORTOS_ROOT=$$t/root TORTOS_ROMS=$$t/roms TORTOS_CARD=$$t/card TORTOS_USERDATA=$$t/ud \
	TORTOS_SHARED=$$t/root TORTOS_FONT=res/fonts/menu.ttf SDL_VIDEODRIVER=offscreen \
	./build-native/tortos --shot $$t/x.png --fit-hints $$t/hints 2>/dev/null > $$t/out; r=$$?; \
	cat $$t/out; rm -rf $$t; if [ $$r -ne 0 ]; then echo "menu hints: FAILED" >&2; exit 1; fi

check-menu-keys: native
	@t=$$(mktemp -d) && mkdir -p $$t/root $$t/roms $$t/card $$t/ud && cp config/systems.cfg $$t/root/ && \
	grep '^sys|' config/systems.cfg | while IFS='|' read -r _ _ dir _ _ _ _ ext; do \
		mkdir -p "$$t/roms/$$dir" && : > "$$t/roms/$$dir/Game.$${ext%%,*}"; done && \
	TORTOS_ROOT=$$t/root TORTOS_ROMS=$$t/roms TORTOS_CARD=$$t/card TORTOS_USERDATA=$$t/ud \
	TORTOS_SHARED=$$t/root TORTOS_FONT=res/fonts/menu.ttf SDL_VIDEODRIVER=offscreen \
	./build-native/tortos --shot $$t/x.png --menu-ids 2>/dev/null > $$t/out; r=$$?; \
	grep -c "ok " $$t/out | sed 's/^/menu keys: pages checked: /'; grep 'FAIL\|the page stays' $$t/out; rm -rf $$t; \
	if [ $$r -ne 0 ]; then echo "menu keys: FAILED" >&2; exit 1; fi; echo "ok: every key lands on its row"

# Show Lore and Show Muse, each pressed as the menu presses a row, moving
# its own card on the systems row and nothing else (shelf_switch_check in
# src/main.c), on a card with music and books.
check-shelf-switch: native
	@t=$$(mktemp -d) && mkdir -p $$t/root $$t/roms $$t/ud "$$t/card/Music/An Artist/An Album" \
		"$$t/card/Audiobooks/An Author/A Book" "$$t/card/Audiobooks/An Author/B Book" && : > "$$t/card/Audiobooks/An Author/B Book/B 01.mp3" && cp config/systems.cfg $$t/root/ && \
	for i in 01 02; do : > "$$t/card/Music/An Artist/An Album/$$i Song.mp3"; \
		: > "$$t/card/Audiobooks/An Author/A Book/A Book $$i.mp3"; done && \
	grep '^sys|' config/systems.cfg | while IFS='|' read -r _ _ dir _ _ _ _ ext; do \
		mkdir -p "$$t/roms/$$dir" && : > "$$t/roms/$$dir/Game.$${ext%%,*}"; done && \
	TORTOS_ROOT=$$t/root TORTOS_ROMS=$$t/roms TORTOS_CARD=$$t/card TORTOS_USERDATA=$$t/ud \
	TORTOS_SHARED=$$t/root TORTOS_FONT=res/fonts/menu.ttf SDL_VIDEODRIVER=offscreen \
	./build-native/tortos --shot $$t/x.png --shelf-switch-check 2>/dev/null > $$t/out; r=$$?; \
	grep FAIL $$t/out; rm -rf $$t; \
	if [ $$r -ne 0 ]; then echo "shelf switches: FAILED" >&2; exit 1; fi; echo "ok: Show Lore and Show Muse each move their own card"

# ChaOS: Muse's and Lore's MENU, every setting row pressed: each moves
# its own setting and nothing else (the row rule; Style is shown only sometimes)
check-muse-menu: native
	@t=$$(mktemp -d) && mkdir -p $$t/root $$t/roms $$t/ud "$$t/card/Music/An Artist/An Album" \
		"$$t/card/Audiobooks/An Author/A Book" && cp config/systems.cfg $$t/root/ && \
	for i in 01 02; do : > "$$t/card/Music/An Artist/An Album/$$i Song.mp3"; \
		: > "$$t/card/Audiobooks/An Author/A Book/A Book $$i.mp3"; done && \
	TORTOS_ROOT=$$t/root TORTOS_ROMS=$$t/roms TORTOS_CARD=$$t/card TORTOS_USERDATA=$$t/ud \
	TORTOS_SHARED=$$t/root TORTOS_FONT=res/fonts/menu.ttf SDL_VIDEODRIVER=offscreen \
	./build-native/tortos --shot $$t/x.png --muse-menu-check 2>/dev/null > $$t/out; r=$$?; \
	grep FAIL $$t/out; n=$$(grep -c ' ok  ' $$t/out); rm -rf $$t; \
	if [ $$r -ne 0 ]; then echo "muse menu: FAILED" >&2; exit 1; fi; \
	echo "ok: Muse's and Lore's MENU, each row its own setting ($$n)"

# Each shelf's MENU over its game List, the List as long as the MENU: the
# MENU's highlight on its row, not pulled toward the List's (src/main.c,
# menu_motion; the PICO-8 shelf's, 2026-12-12). PICO-8 made ready, and a port.
# And PICO-8's Left Stick as D-Pad pressed: off to begin with, its own only.
check-list-under: native
	@t=$$(mktemp -d) && mkdir -p $$t/root $$t/roms $$t/ud $$t/card/PICO-8 && cp config/systems.cfg $$t/root/ && \
	printf '\177ELF\002\001\000\000\000\000\000\000\000\000\000\000\000\000\267\000' > $$t/card/PICO-8/pico8_64 && \
	echo dat > $$t/card/PICO-8/pico8.dat && mkdir -p $$t/roms/Ports/PortMaster && : > $$t/roms/Ports/PortMaster/control.txt && \
	grep '^sys|' config/systems.cfg | while IFS='|' read -r _ _ dir _ _ _ _ ext; do \
		mkdir -p "$$t/roms/$$dir" && for g in 01 02 03 04 05 06 07 08 09 10 11 12 13 14; do \
		: > "$$t/roms/$$dir/Game $$g.$${ext%%,*}"; done; done && \
	TORTOS_ROOT=$$t/root TORTOS_ROMS=$$t/roms TORTOS_CARD=$$t/card TORTOS_USERDATA=$$t/ud \
	TORTOS_SHARED=$$t/root TORTOS_FONT=res/fonts/menu.ttf SDL_VIDEODRIVER=offscreen \
	./build-native/tortos --shot $$t/x.png --list-under-check > $$t/out 2>&1; r=$$?; \
	n=$$(grep -c ' ok  ' $$t/out); grep FAIL $$t/out; rm -rf $$t; \
	if [ $$r -ne 0 ] || [ $$n -lt 18 ]; then echo "MENU over the List: FAILED ($$n ok)" >&2; exit 1; fi; \
	echo "ok: every shelf's MENU keeps its highlight over the List, and PICO-8's Left Stick as D-Pad is its own ($$n ok)"

# Each console's Display Mode before a choice (TV consoles Aspect, handhelds
# Integer, since 2026-11-25), and a choice kept or forgotten as it should be.
check-display: native
	@t=$$(mktemp -d) && mkdir -p $$t/root $$t/roms $$t/card $$t/ud && cp config/systems.cfg $$t/root/ && \
	grep '^sys|' config/systems.cfg | while IFS='|' read -r _ _ dir _ _ _ _ ext; do \
		mkdir -p "$$t/roms/$$dir" && : > "$$t/roms/$$dir/Game.$${ext%%,*}"; done && \
	TORTOS_ROOT=$$t/root TORTOS_ROMS=$$t/roms TORTOS_CARD=$$t/card TORTOS_USERDATA=$$t/ud \
	TORTOS_SHARED=$$t/root TORTOS_FONT=res/fonts/menu.ttf SDL_VIDEODRIVER=offscreen \
	./build-native/tortos --shot $$t/x.png --display-check 2>/dev/null; r=$$?; rm -rf $$t; \
	if [ $$r -ne 0 ]; then echo "display modes: FAILED" >&2; exit 1; fi

check-shots: build-native/shots-check
	@./build-native/shots-check

build-native/shots-check: tools/shots-check.c src/shots.c src/shots.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/shots-check.c src/shots.c

check-remap: build-native/remap-check
	@./build-native/remap-check

build-native/remap-check: tools/remap-check.c src/remap.c src/remap.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/remap-check.c src/remap.c

# ChaOS: updates over Wi-Fi, what src/update.c decides without the network
check-update: build-native/update-check
	@./build-native/update-check
	@# Every message the Updates screen can show is explained on the website (web/index.html)
	@missing=0; grep -o 'fail("[^"]*")' src/update.c | sed 's/^fail("//; s/")$$//' | sort -u | \
	 while read -r m; do grep -qF "$$m" web/index.html || { echo "  FAIL the website does not explain: $$m"; exit 1; }; done && \
	 echo "ok: the website explains every update message"

build-native/update-check: tools/update-check.c src/update.c src/update.h src/net.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      '-DNET_CHECK_CURL="/tmp/chaos-update-check-curl"' \
	      -o $@ tools/update-check.c src/update.c src/net.c

# Muse's and Lore's drawer's blur (tools/drawer-check.c); the slider as mute and
# the pad's queue (tools/mutekeys-check.c)
check-drawer: FORCE
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -Werror -O1 -Isrc -o build-native/drawer-check tools/drawer-check.c src/drawer.c
	@./build-native/drawer-check
	@$(CC) -std=gnu11 -w -O1 -Isrc -D_GNU_SOURCE $(shell pkg-config --cflags sdl2) -o build-native/mutekeys-check tools/mutekeys-check.c $(shell pkg-config --libs sdl2) -lm -fno-pie -no-pie -Wl,--unresolved-symbols=ignore-all
	@./build-native/mutekeys-check

# Every chosen row's words and arrow inside its bubble, and in the middle of it
# (tools/bubble-check.sh), in every theme, with Glass and without
check-bubbles: native
	@sh tools/bubble-check.sh

# Every shelf a color of its own (tools/shelfcolors-check.py)
check-shelfcolors: FORCE
	@python3 tools/shelfcolors-check.py

# An open ebook in its own colors, the same with Glass on as off
check-reader-look: native
	@sh tools/reader-look-check.sh

# Wallpaper and Glow (src/wallpaper.c), and each wallpaper that ships
check-wallpaper: FORCE
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -Werror -g -O1 -fsanitize=address,undefined -fno-sanitize-recover -D_GNU_SOURCE -Isrc \
		-o build-native/wallpaper-check tools/wallpaper-check.c src/wallpaper.c
	@./build-native/wallpaper-check

# CRT Filter's picture (src/crtfilter.c), at every setting
check-crtfilter: FORCE
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -Werror -g -O1 -fsanitize=address,undefined -fno-sanitize-recover -D_GNU_SOURCE -Isrc \
		-o build-native/crtfilter-check tools/crtfilter-check.c src/crtfilter.c -lm
	@./build-native/crtfilter-check

# and where the CPU draws: Dreamcast's screens, a port's power menu, popups in a game
check-crtpaths: native
	@sh tools/crtpaths-check.sh

# Glass, the menus' look (tools/glass-check.c): its plastics, and that words read on each
check-glass: FORCE
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -Werror -g -O1 -fsanitize=address,undefined -fno-sanitize-recover -Isrc \
		-o build-native/glass-check tools/glass-check.c src/glass.c -lm
	@./build-native/glass-check

# usbrole, ChaOS's (tools/build-usbrole.sh): a USB headset's microphone isn't
# played in its own earphones (tools/usbrole-check.c says what broke)
check-usbrole: FORCE
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -Werror -Wno-unused-function -g -O1 -fsanitize=address,undefined -fno-sanitize-recover \
		-Itools -o build-native/usbrole-check tools/usbrole-check.c
	@./build-native/usbrole-check

# ChaOS: every Pre-Release carries Pro Detect and the Brick Pro's boot files
# (the maintainer's rule, 2026-11-25): tools/pro-detect-check.sh says why.
# ChaOS: the Brick Pro's speaker amp gate, kernel patch 0060's code run here
# (tools/proamp-check.c says what broke)
PROAMP_PATCH := dist/brick/plastron/source/0060-ChaOS-the-Brick-Pro-s-speaker-amp-on-only-while-sound-plays.patch
check-proamp: FORCE
	@mkdir -p build-native
	@sed -n '/^+ \* ChaOS: the amp gate, for/,/^+ \* ChaOS: the gain trim/p' $(PROAMP_PATCH) | \
		sed -e '$$d' -e 's/^+//' | sed '$$d' | { echo '/*'; cat; } > build-native/proamp-gate.c
	@$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Werror -O1 -DGATE_C='"proamp-gate.c"' \
		-Ibuild-native -o build-native/proamp-check tools/proamp-check.c
	@./build-native/proamp-check

# ChaOS: the Pro's speaker trim (0060) never boosting: it raised the DAC's
# gain and loud music clipped once the compressor was off (2026-12-18)
check-protrim: FORCE
	@mkdir -p build-native
	@sed -n '/^+ \* ChaOS: the gain trim/,/^+EXPORT_SYMBOL_GPL(sunxi_codec_trim_apply);/p' $(PROAMP_PATCH) | \
		sed 's/^+//' | { echo '/*'; tail -n +2; } > build-native/protrim-trim.c
	@$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Werror -O1 -DTRIM_C='"protrim-trim.c"' \
		-Ibuild-native -o build-native/protrim-check tools/protrim-check.c
	@./build-native/protrim-check

check-pro-detect: FORCE
	@sh tools/pro-detect-check.sh .

check-controls: build-native/controls-check
	@./build-native/controls-check

build-native/controls-check: tools/controls-check.c src/controls.c \
                            src/controls.h src/menu.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/controls-check.c src/controls.c

build-native/menu-check: tools/menu-check.c src/wifi_menu.c src/wifi.c src/wificonf.c \
                        src/radio.c src/radio.h src/bt.c \
                        src/sys_menu.c src/menu.c src/game_menu.c \
                        src/audioout.c src/wifi_menu.h src/sys_menu.h \
                        src/game_menu.h src/menu.h src/audioout.h \
                        src/look.c src/look.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g -o $@ \
	      tools/menu-check.c src/wifi_menu.c src/wifi.c src/wificonf.c src/sys_menu.c \
	      src/radio.c src/bt.c src/menu.c src/game_menu.c src/audioout.c src/look.c -lm -lpthread

# ChaOS: the pill at the top of the shelf (src/notices.h)
check-notices:
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -O1 -g -o build-native/notices-check tools/notices-check.c src/notices.c
	@./build-native/notices-check

# ChaOS: a screen never waits for Wi-Fi or Bluetooth: MENU stood still while
# bluetoothctl or wpa_cli was slow to answer (tools/radio-check.c)
check-radio: build-native/radio-check build-native/radiorun-check
	@./build-native/radio-check
	@./build-native/radiorun-check

build-native/radiorun-check: tools/radiorun-check.c src/wifi.c src/bt.c src/wificonf.c FORCE
	@mkdir -p build-native/radiorun
	@printf '#!/bin/sh\nsleep 0.05\nprintf "wpa_state=COMPLETED\\nssid=Home\\nip_address=10.0.0.2\\n"\n' > build-native/radiorun/wpa_cli
	@printf '#!/bin/sh\nsleep 0.05\necho "Device 00:11:22:33:44:55 My Headset"\n' > build-native/radiorun/bluetoothctl
	@chmod +x build-native/radiorun/wpa_cli build-native/radiorun/bluetoothctl
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g $(RADIO_SAN) \
	      -DWPA_CLI='"build-native/radiorun/wpa_cli"' -DBLUETOOTHCTL='"build-native/radiorun/bluetoothctl"' \
	      -U_FORTIFY_SOURCE -include poll.h -Dpoll=chk_poll -c -o build-native/radiorun/wifi.o src/wifi.c
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g $(RADIO_SAN) \
	      -DWPA_CLI='"build-native/radiorun/wpa_cli"' -DBLUETOOTHCTL='"build-native/radiorun/bluetoothctl"' \
	      -U_FORTIFY_SOURCE -include poll.h -Dpoll=chk_poll -c -o build-native/radiorun/bt.o src/bt.c
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g $(RADIO_SAN) -o $@ tools/radiorun-check.c \
	      build-native/radiorun/wifi.o build-native/radiorun/bt.o src/wificonf.c -lpthread

build-native/radio-check: tools/radio-check.c src/radio.c src/radio.h src/wifi_menu.c \
                          src/wifi_menu.h src/bt_menu.c src/main.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      $(RADIO_SAN) -o $@ tools/radio-check.c src/radio.c src/wifi_menu.c src/bt_menu.c src/menu.c -lpthread

build-native/xfer-check: tools/xfer-check.c src/xfer.c src/xfer.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/xfer-check.c src/xfer.c

# Auto Off's clock. It has broken five times, once in this arithmetic and four
# times in wiring; this covers the arithmetic, and `grep -n idle_due src/main.c`
# covers the wiring by listing every screen that honors it.
# ChaOS: L1 and R1 in Muse and Lore, a tap to skip and a hold to seek: a
# held shoulder used to skip eleven tracks a second (src/shoulder.h)
check-shoulder: build-native/shoulder-check
	@./build-native/shoulder-check
	@sh tools/transport-check.sh

build-native/shoulder-check: tools/shoulder-check.c src/shoulder.c src/shoulder.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/shoulder-check.c src/shoulder.c

# The volume line over a port, on the display engine's layers; and no address
# in a log
check-displayer: build-native/displayer-check
	@./build-native/displayer-check

build-native/displayer-check: tools/displayer-check.c src/logstamp.c src/displayer.h src/logaddr.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -fsanitize=address,undefined -o $@ tools/displayer-check.c src/logstamp.c -lpthread

# ChaOS: the Sleep Timer's power off (src/sleepoff.h)
check-sleepoff: build-native/sleepoff-check
	@./build-native/sleepoff-check

build-native/sleepoff-check: tools/sleepoff-check.c src/sleepoff.c src/sleepoff.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -fsanitize=address,undefined -o $@ tools/sleepoff-check.c src/sleepoff.c

# ChaOS: Muse Classic's tag index, kept, refreshed and mended (src/tagindex.h)
check-tagindex: build-native/tagindex-check
	@./build-native/tagindex-check

build-native/tagindex-check: tools/tagindex-check.c src/tagindex.c src/tagindex.h src/tags.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -fsanitize=address,undefined -o $@ tools/tagindex-check.c src/tagindex.c

# ChaOS: the ports' tee, each log at most 8 MB (res/ports/bin/tee)
check-teecap:
	@sh tools/teecap-check.sh
	@if command -v busybox >/dev/null; then d=$$(mktemp -d); ln -s $$(command -v busybox) $$d/awk; PATH=$$d:$$PATH sh tools/teecap-check.sh; rm -rf $$d; fi

# ChaOS: Muse's playlists as M3U files, read, written, added to, mended (src/playlist.h)
check-playlist: build-native/playlist-check
	@./build-native/playlist-check

build-native/playlist-check: tools/playlist-check.c src/playlist.c src/playlist.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -fsanitize=address,undefined -o $@ tools/playlist-check.c src/playlist.c

check-idle: build-native/idle-check
	@./build-native/idle-check

build-native/idle-check: tools/idle-check.c src/idle.c src/idle.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/idle-check.c src/idle.c

# ChaOS: which overlays fit and where, and every overlay shipped measured
# with the rules (src/ovlfit.c, tools/ovlfit-check.c). OVLFIT_SAY=1 lists each.
check-ovlfit: build-native/ovlfit-check
	@./build-native/ovlfit-check 2>/dev/null   # libpng says each sRGB profile it dislikes

build-native/ovlfit-check: tools/ovlfit-check.c src/ovlfit.c src/ovlfit.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g $(shell pkg-config --cflags sdl2) \
	      -o $@ tools/ovlfit-check.c src/ovlfit.c -lSDL2_image $(shell pkg-config --libs sdl2)

# The battery audit's boot line: waits for the gauge's first percent, once,
# with a give-up (2.8.5-test logged "?%" on three boots of four) - see
# tools/battlog-check.c.
check-battlog: build-native/battlog-check
	@./build-native/battlog-check

build-native/battlog-check: tools/battlog-check.c src/battlog.c src/battlog.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/battlog-check.c src/battlog.c src/power.c

# where the power comes from (src/power.c)
check-power: build-native/power-check
	@./build-native/power-check

build-native/power-check: tools/power-check.c src/power.c src/power.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -o $@ tools/power-check.c src/power.c

# the battery while a port runs: plat_run_port itself, on a real child
check-portbatt: build-native/portbatt-check
	@./build-native/portbatt-check

build-native/portbatt-check: tools/portbatt-check.c src/platform.c src/platform.h src/power.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -ffunction-sections -Wl,--gc-sections -Isrc $$(pkg-config --cflags sdl2) \
	      -o $@ tools/portbatt-check.c src/platform.c src/crtfilter.c $$(pkg-config --libs sdl2) -lm

# what the launcher itself makes of it: Auto Off, the warnings, updates, ports
check-battery: native
	@python3 tools/battery-check.py

# Date & Time: each row moving only itself, the 12-hour words, and the zone
# list running west to east - see tools/clock-check.c.
check-clock: build-native/clock-check
	@./build-native/clock-check

build-native/clock-check: tools/clock-check.c src/clock.c src/clock.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/clock-check.c src/clock.c

# The updater against the installer's rules: what an update writes on each
# device's card, every card it refuses, writing and reading back a small card
# in a file, and its SHA-256 against the standard's vectors - see
# tools/updater-check.c. (TortOS's check-update.)
check-updater: build-native/updater-check
	@./build-native/updater-check

build-native/updater-check: tools/updater-check.c tools/tortos-update/plan.c \
                           tools/tortos-update/plan.h tools/tortos-update/write.c \
                           tools/tortos-update/write.h tools/tortos-update/sha256.c \
                           tools/tortos-update/sha256.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -Itools \
	      -o $@ tools/updater-check.c tools/tortos-update/plan.c tools/tortos-update/write.c \
	      tools/tortos-update/sha256.c

# The updater's own screens (tools/tortos-update/screen.c), as BMPs in
# build-native/updater-shots, to look at beside their mockups. Not part of
# check: it needs vendor/xz-embedded (make vendor).
updater-shots:
	@mkdir -p build-native/updater-shots
	$(CC) -std=gnu11 -Wall -Wextra -O1 -g -Itools/tortos-update -Ivendor/xz-embedded \
	      -o build-native/updater-shots-tool tools/updater-shots.c tools/tortos-update/screen.c \
	      vendor/xz-embedded/xz_crc32.c vendor/xz-embedded/xz_dec_stream.c \
	      vendor/xz-embedded/xz_dec_lzma2.c
	@./build-native/updater-shots-tool build-native/updater-shots

# TortOS's half of updating over Wi-Fi: reading GitHub's answer for the
# latest release, the version rule, and the answer kept on the card, from
# saved replies in tools/fixtures/release. No network.
check-release: build-native/release-check
	@./build-native/release-check

build-native/release-check: tools/release-check.c src/release.c src/release.h src/rajson.c \
                            src/net.c src/atomic.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -DTORTOS_VERSION='"check"' -DUPDATE_IMAGE_PREFIX='"TortOS"' \
	      -o $@ tools/release-check.c src/release.c src/rajson.c src/net.c src/atomic.c

# ChaOS: check-release and check-hare again, with ChaOS's image names, as the
# device builds them. Those two build with UPDATE_IMAGE_PREFIX TortOS, as their
# saved replies are TortOS's; here the checks and the replies are copied with
# every TortOS-v made ChaOS-v (and the updater's "updated to ChaOS"), so the
# name ChaOS ships with is the one checked: its 7 letters where TortOS's were
# 8, in hare.c's scan of .update/ and in release.c's.
CHAOS_NAMES = build-native/chaos-names
check-chaos-names: FORCE
	@rm -rf $(CHAOS_NAMES) && mkdir -p $(CHAOS_NAMES)/fixtures/release
	@for f in tools/fixtures/release/*; do \
		sed 's/TortOS-v/ChaOS-v/g' "$$f" > $(CHAOS_NAMES)/fixtures/release/$${f##*/}; \
	done
	@sed 's/TortOS-v/ChaOS-v/g; s/updated to TortOS/updated to ChaOS/g; s|#include "../src/|#include "../../src/|; s|"tools/fixtures/release/%s"|"$(CHAOS_NAMES)/fixtures/release/%s"|' \
		tools/release-check.c > $(CHAOS_NAMES)/release-check.c
	@sed 's/TortOS-v/ChaOS-v/g; s/updated to TortOS/updated to ChaOS/g; s|#include "../src/|#include "../../src/|' \
		tools/hare-check.c > $(CHAOS_NAMES)/hare-check.c
	@grep -q 'ChaOS-v' $(CHAOS_NAMES)/release-check.c && grep -q 'ChaOS-v' $(CHAOS_NAMES)/hare-check.c
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -DTORTOS_VERSION='"check"' -Isrc \
	      -o $(CHAOS_NAMES)/release-check $(CHAOS_NAMES)/release-check.c src/release.c src/rajson.c \
	      src/net.c src/atomic.c
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -D_GNU_SOURCE -O1 -g -DTORTOS_VERSION='"check"' -Isrc \
	      -o $(CHAOS_NAMES)/hare-check $(CHAOS_NAMES)/hare-check.c src/hare.c src/httpd.c src/xfer.c \
	      src/muselib.c src/epub.c src/release.c src/rajson.c src/net.c src/atomic.c src/update.c src/tags.c -lz
	@./$(CHAOS_NAMES)/release-check
	@./$(CHAOS_NAMES)/hare-check

# ChaOS: multi-disc games found and made playlists, on a card made in /tmp;
# see src/discset.h.
check-discset: build-native/discset-check
	@./build-native/discset-check

build-native/discset-check: tools/discset-check.c src/discset.c src/discset.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -Isrc -o $@ tools/discset-check.c src/discset.c

# ChaOS: itch.io's download pages read and a game's file chosen, from pages in
# itch.io's format (tools/fixtures/itch); no network - see src/itchdl.h.
check-itchdl: build-native/itchdl-check
	@./build-native/itchdl-check

build-native/itchdl-check: tools/itchdl-check.c src/itchdl.c src/itchdl.h src/pico8.c src/pico8.h src/net.c src/rajson.c \
                           src/urlenc.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -DTORTOS_VERSION='"check"' \
	      -DCHAOS_VERSION='"check"' -Isrc -o $@ tools/itchdl-check.c src/itchdl.c src/pico8.c src/net.c \
	      src/rajson.c src/urlenc.c

# ChaOS: itch.io's feeds read, titles matched and the card's list kept, from a
# feed page itch.io served (tools/fixtures/itch); no network - see src/itch.h.
check-itch: build-native/itch-check
	@./build-native/itch-check

build-native/itch-check: tools/itch-check.c src/itch.c src/itch.h src/artscrape.c src/net.c build-native/7z.o \
                         src/urlenc.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -DTORTOS_VERSION='"check"' \
	      -DCHAOS_VERSION='"check"' -Isrc -o $@ tools/itch-check.c src/itch.c src/artscrape.c build-native/7z.o \
	      src/net.c src/urlenc.c

# ChaOS: Get Homebrew's catalogue (src/hbcat.h): its view, a game's page,
# content warnings; no network.
check-hbcat: build-native/hbcat-check
	@./build-native/hbcat-check

build-native/hbcat-check: tools/hbcat-check.c src/hbcat.c src/hbcat.h src/itch.c src/rajson.c \
                          src/artscrape.c src/net.c src/urlenc.c FORCE build-native/7z.o
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -DTORTOS_VERSION='"check"' \
	      -DCHAOS_VERSION='"check"' -Isrc -o $@ tools/hbcat-check.c src/hbcat.c src/itch.c \
	      src/rajson.c src/artscrape.c src/net.c src/urlenc.c build-native/7z.o

# ChaOS: ports (src/ports.h): the Ports shelf's scan, the scripts refused,
# and PortMaster fetched from a file:// zip and put in place; no network.
check-ports: build-native/ports-check
	@./build-native/ports-check

build-native/ports-check: tools/ports-check.c src/ports.c src/ports.h src/library.c src/pico8.c src/net.c \
                          src/urlenc.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -DTORTOS_VERSION='"check"' \
	      -DCHAOS_VERSION='"check"' -Isrc -o $@ tools/ports-check.c src/ports.c src/library.c src/pico8.c \
	      src/net.c src/urlenc.c

# ChaOS: the libraries every port can count on (tools/build-portset.sh):
# none twice, none missing, and what the catalog's ports ask for is there
check-portset:
	@python3 tools/portset-check.py dist/brick/portset.tar.xz dist/brick/portlibs.tar.xz \
	        tools/fixtures/brick-root-libs.txt tools/fixtures/ports-ask-for.txt

# ChaOS: what ports are told the device has: sticks (res/ports/mod_ChaOS.txt)
check-portenv:
	@sh tools/portenv-check.sh

# Button Mapping for ports: the lists read, the screen's rows, and a port
# started with changed keys, PortMaster's files untouched
check-portmap: build-native/portmap-check
	@./build-native/portmap-check
	@sh tools/portmap-check.sh

build-native/portmap-check: tools/portmap-check.c src/portmap.c src/portmap.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -fsanitize=address,undefined -o $@ tools/portmap-check.c src/portmap.c

# old ports' scripts on a card without links (res/ports/run.sh, bin/ln)
check-portold:
	@bash tools/portold-check.sh

# a port's window smaller than the screen fills it (res/ports/sdl2/0011)
check-portfit:
	@sh tools/portfit-check.sh $(CURDIR)/build-native/portfit

# ChaOS: what the system does for a port while it runs (src/portsys.h), and a
# port's runtime mounted (res/ports/bin/mount)
check-portsys:
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -Isrc -o build-native/portsys-check tools/portsys-check.c src/portsys.c
	@./build-native/portsys-check

check-portmount:
	@sh tools/portmount-check.sh

# ChaOS: 32-bit ports: their libraries, their OpenGL ES and their sound
# (tools/build-armhf.sh)
check-armhf:
	@sh tools/armhf-check.sh build-native/armhf

# ChaOS: RomM (src/romm.h) against a stand-in server (tools/romm-mock.py)
check-overscan:
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -O1 -Isrc -o build-native/overscan-check tools/overscan-check.c src/overscan.c
	@./build-native/overscan-check

# ChaOS: PICO-8 (src/pico8.h): the folder's files judged, a download's zip
# taken apart, and its carts on the shelf
# ChaOS: Syncthing (src/syncthing.h): its REST answers read and its folders
# written. STH_LIVE=<x86 syncthing> build-native/syncthing-check also runs two
# real ones paired and syncing, by hand.
build-native/syncthing-check: tools/syncthing-check.c src/syncthing.c src/syncthing.h src/rajson.c \
                              src/net.c src/urlenc.c tools/tortos-update/sha256.c FORCE
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -DTORTOS_VERSION='"check"' \
	      -DCHAOS_VERSION='"check"' -Isrc -o $@ tools/syncthing-check.c src/syncthing.c src/rajson.c \
	      src/net.c src/urlenc.c tools/tortos-update/sha256.c

check-syncthing: build-native/syncthing-check
	@./build-native/syncthing-check

# ChaOS: Game Boy games into their folders (src/gbsort.h)
check-gbsort: build-native/7z.o
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -Isrc -o build-native/gbsort-check tools/gbsort-check.c src/gbsort.c src/gamecore.c build-native/7z.o -lz
	@./build-native/gbsort-check

# ChaOS: one game's core options (src/gamecore.h)
check-gamecore: build-native/7z.o
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -Isrc -o build-native/gamecore-check tools/gamecore-check.c src/gamecore.c build-native/7z.o -lz
	@./build-native/gamecore-check

# systems.cfg into the shelf's slots: 30 named, the added shelves a slot each
# beyond (tools/config-check.c says what broke)
check-config:
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -o build-native/config-check tools/config-check.c src/config.c
	@./build-native/config-check

# The Brick Pro's left stick as PICO-8's d-pad: run.sh's own mapping, on the
# SDL PICO-8 loads, under qemu-user (tools/pico8stick-check.sh); needs
# gcc-aarch64-linux-gnu, qemu-user and busybox
check-pico8stick: FORCE
	@sh tools/pico8stick-check.sh $(CURDIR)/build-native/pico8stick

# The PlayStation core as committed: a resume gives a game its own memory card
# back, not a new one (tools/pcsx-card-check.c), under qemu-user
check-pcsxcard: FORCE
	@sh tools/pcsx-card-check.sh

# The SuperGrafx's core, two kinds of game twice in one run (tools/supergrafx-check.c)
check-supergrafx: FORCE
	@sh tools/supergrafx-check.sh

# ChaOS: Dreamcast (src/dreamcast.h, res/deadcast)
# ChaOS: disc games made .chd files (src/cdconv.h), what is left of them when
# it goes wrong included; with chdman itself where this machine can run it
.PHONY: check-cdconv
check-cdconv:
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -Isrc -o build-native/cdconv-check tools/cdconv-check.c src/cdconv.c -lz
	@./build-native/cdconv-check $(CHDMAN)

.PHONY: check-dreamcast
check-dreamcast: native
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -Isrc -o build-native/dreamcast-check tools/dreamcast-check.c src/library.c src/pico8.c
	@./build-native/dreamcast-check
	@sh tools/dreamcast-check.sh
	@sh tools/launcher-check.sh
	@sh tools/dcoff-check.sh

check-pico8:
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -Isrc -o build-native/pico8-check tools/pico8-check.c src/pico8.c src/library.c
	@./build-native/pico8-check

check-cheats: build-native/cheats-check
	@./build-native/cheats-check

build-native/cheats-check: tools/cheats-check.c src/cheats.c src/cheats.h src/artscrape.c src/net.c src/urlenc.c FORCE build-native/7z.o
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g -Isrc \
	      -DTORTOS_VERSION='"check"' -DCHAOS_VERSION='"check"' \
	      -o $@ tools/cheats-check.c src/cheats.c src/artscrape.c src/net.c src/urlenc.c build-native/7z.o

check-romm: build-native/romm-check
	@./build-native/romm-check

build-native/romm-check: tools/romm-check.c src/romm.c src/romm.h src/net.c src/urlenc.c src/rajson.c \
                         tools/romm-mock.py FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -DCHAOS_VERSION='"check"' -Isrc -o $@ \
	      tools/romm-check.c src/romm.c src/net.c src/urlenc.c src/rajson.c

# ChaOS: what RomM's sync replaces, kept first (src/rommbak.h): every file
# call cut short or failed; then the sync itself, on the launcher, against
# the stand-in server
check-rommbak:
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -Isrc \
	      -Wl,--wrap=rename,--wrap=unlink,--wrap=fsync,--wrap=read,--wrap=write \
	      -o build-native/rommbak-check tools/rommbak-check.c src/rommbak.c
	@./build-native/rommbak-check

check-rommsync: native
	@python3 tools/rommsync-check.py

# ChaOS: a game starts from a newer save from another device (src/resumepick.h),
# the rule on its own and then a game's start on the launcher
check-resumepick: native
	@rm -rf build-native/resumepick; mkdir -p build-native/resumepick
	@$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -Isrc -o build-native/resumepick-check tools/resumepick-check.c \
	      src/resumepick.c src/rahash.c src/rahash_disc.c build-native/chd.o build-native/7z.o -lz
	@./build-native/resumepick-check build-native/resumepick
	@python3 tools/resumepick-check.py

# ChaOS: a RomM address typed bare finds https, else http (tools/rommurl-check.py)
check-rommurl: native
	@python3 tools/rommurl-check.py

# ChaOS: every card set from files has every card (tools/cardsets-check.sh)
check-cardsets: FORCE
	@sh tools/cardsets-check.sh .

# ChaOS: everyone the website credits is in CREDITS.md, which every card carries
check-credits: FORCE
	@python3 tools/credits-check.py

# ChaOS: the website's download counts (web/counts.js, tools/webcounts-check.js)
check-webcounts: FORCE
	@node tools/webcounts-check.js

# ChaOS: a port's sound follows the Bluetooth headset (tools/portfollow-check.sh)
check-portfollow:
	@sh tools/portfollow-check.sh $(CURDIR)/build-native/portfollow

# ChaOS: a game's cover from ChaOS Transfer's page (src/cover.c), on a card
# in /tmp; CHAOS_NET_CHECKS=1 make check-cover follows real links too.
check-cover: build-native/cover-check
	@./build-native/cover-check

build-native/cover-check: tools/cover-check.c src/cover.c src/cover.h src/net.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -DTORTOS_VERSION='"check"' \
	      -DCHAOS_VERSION='"check"' -Isrc $$(pkg-config --cflags SDL2_image) -o $@ \
	      tools/cover-check.c src/cover.c src/net.c $$(pkg-config --libs SDL2_image)

# The device's title matcher against the host tool's. A drift here does not
# fail, it just finds fewer games - see tools/artscrape-check.c.
check-artscrape: build-native/artscrape-check
	@ART_SCORING=1 ./build-native/artscrape-check
	@python3 tools/artscrape-check.py

build-native/artscrape-check: tools/artscrape-check.c src/artscrape.c src/artscrape.h src/urlenc.c build-native/7z.o
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g -Isrc \
	      -DTORTOS_VERSION='"check"' \
	      -o $@ tools/artscrape-check.c src/artscrape.c src/net.c src/urlenc.c build-native/7z.o

# Replace fetches over a cover rather than deleting it first. The real scraper
# against a stubbed network, so a hit and a miss are both pinned with no device
# and no download - see tools/artrun-check.c.
check-artrun: build-native/artrun-check
	@./build-native/artrun-check

build-native/artrun-check: tools/artrun-check.c src/artscrape.c src/artscrape.h src/urlenc.c FORCE build-native/7z.o
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g -Isrc -DSS_BUSY_WAIT=0 -DART_QUIET '-DART_WAITS_MS={ 0, 0, 0 }' \
	      -o $@ tools/artrun-check.c src/artscrape.c src/urlenc.c build-native/7z.o

# The two hashers - one C for the device, one Python for the host tools - over
# every ROM in the library. A wrong rule does not crash; it produces a hash RA
# has never seen, which is indistinguishable from a game RA does not know.
check-rahash: build-native/rahash-check
	@python3 tools/rahash-check.py

# ChaOS: libchdr, for a .chd's hash (src/rahash_disc.c), built once
# ChaOS: .7z ROMs, read as a .zip is (lib/7z)
check-sevenz: build-native/7z.o
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -O1 -Ilib/7z -o build-native/sevenz-check tools/sevenz-check.c build-native/7z.o -lz
	@build-native/sevenz-check

# ChaOS: a cover read on a thread, at the size it is drawn (src/picload.h)
check-picload:
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -Isrc $$(pkg-config --cflags SDL2_image) -o build-native/picload-check tools/picload-check.c src/picload.c src/artshrink.c $$(pkg-config --libs SDL2_image)
	@build-native/picload-check

# ChaOS: LaunchBox's pages read for box art (src/lbox.h), against saved copies
check-lbox:
	@mkdir -p build-native
	$(CC) -Wl,--wrap=clock_gettime -std=gnu11 -Wall -Wextra -O1 -Isrc -o build-native/lbox-check tools/lbox-check.c src/lbox.c
	@build-native/lbox-check

# ChaOS: 7-Zip's C decoder, for .7z ROMs (lib/7z/sevenz.h)
build-native/7z.o: lib/7z/chaos_7z.c lib/7z/sevenz.h
	@mkdir -p build-native
	$(CC) -c -O2 -w -o $@ $<

build-native/chd.o: lib/libchdr/chaos_chd.c
	@mkdir -p build-native
	$(CC) -c -O2 -w -DCHDR_SYSTEM_ZLIB -Ilib/libchdr/include -o $@ $<

build-native/rahash-check: tools/rahash-check.c src/rahash.c src/rahash_disc.c src/rahash.h build-native/chd.o build-native/7z.o FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/rahash-check.c src/rahash.c src/rahash_disc.c build-native/chd.o build-native/7z.o -lz

# The two set converters - one C on the device, one Python in the bulk tool -
# over real RetroAchievements responses. Needs credentials and a network;
# skips cleanly without them.
check-raset: build-native/raset-check
	@python3 tools/raset-check.py

build-native/raset-check: tools/raset-check.c src/rafetch.c src/rajson.c src/rahash.c src/rahash_disc.c src/net.c src/atomic.c src/db.c build-native/chd.o build-native/7z.o FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g -DTORTOS_VERSION='"check"' \
	      -o $@ tools/raset-check.c src/rafetch.c src/rajson.c src/rahash.c src/rahash_disc.c src/net.c src/atomic.c src/db.c build-native/chd.o build-native/7z.o -lsqlite3 -lz

# ChaOS: a launch starts a RetroAchievements session, so the game shows on the
# player's profile (2026-12-16); offline, the network stood in for.
check-rasession: build-native/rasession-check
	@./build-native/rasession-check

build-native/rasession-check: tools/rasession-check.c src/rafetch.c src/rajson.c src/rafetch.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/rasession-check.c src/rafetch.c src/rajson.c

# ChaOS: Wi-Fi's saved networks read back by wpa_supplicant, every kind of
# name and password (2026-12-16); the live half runs a real wpa_supplicant on
# the loopback when there is one (WPA_SUPPLICANT, WPA_CLI), and skips without.
check-wificonf: build-native/wificonf-check
	@./build-native/wificonf-check
	@python3 tools/wificonf-live.py

build-native/wificonf-check: tools/wificonf-check.c src/wificonf.c src/wificonf.h src/wifi.c src/wifi.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/wificonf-check.c src/wificonf.c src/wifi.c

# Whether this build can reach ScreenScraper, and whether an account survives
# a restart. The live half needs a network and .screenscraper.env, and skips
# cleanly without them - the same bargain check-raset makes.
check-ss: build-native/ss-check
	@./build-native/ss-check

build-native/ss-check: tools/ss-check.c src/ss.c src/ss.h src/ssfetch.c src/ssfetch.h src/db.c src/net.c src/urlenc.c src/rajson.c FORCE
	@mkdir -p build-native
	@$(MAKE) -f mk/native.mk creds
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g -Ibuild-native \
	      -DTORTOS_VERSION='"check"' \
	      -o $@ tools/ss-check.c src/ss.c src/ssfetch.c src/db.c src/net.c src/urlenc.c src/rajson.c -lsqlite3

# Host build of the launcher, for working on how the shelf looks.
native:
	$(MAKE) -f mk/native.mk VERSION=$(VERSION)

# The libretro cores TortOS redistributes, hash-pinned, from scutes
# (github.com/ericreinsmidt/scutes). Needed once, before the first payload. No
# runtime libraries: the cores need only what the device's firmware already has.
vendor:
	./mk/fetch-vendor.sh

# Assets in res/ are committed ready to ship; nothing needs generating to build.
#
# The boot animation still has a generator. The system cards no longer do: they
# are drawn by hand, gencards.py could not reproduce any of the nine, and its
# only remaining effect would have been to overwrite three of them. Their accent
# rule is kept in step with config/systems.cfg by tools/recolor-cards.py.
boot:
	python3 tools/genboot.py

# ChaOS's boot (plastron's splash frames) and the shutdown's squares
chaosboot:
	python3 tools/genchaosmotion.py

# Fourteen config files became two databases, so properties that used to be
# obvious from looking at a text file now need asserting - chiefly that a
# shipped default never overwrites a choice, which is a bug this project
# already shipped once.
check-db: build-native/db-check
	@./build-native/db-check

build-native/db-check: tools/db-check.c src/db.c src/db.h src/atomic.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/db-check.c src/db.c src/atomic.c -lsqlite3

# Play time. The assertion that earns this its place is that a LAUNCH writes
# nothing: that is a claim about a path nobody watches, and it stops being true
# one reasonable-looking write at a time.
check-stats: build-native/stats-check
	@./build-native/stats-check

build-native/stats-check: tools/stats-check.c src/stats.c src/stats.h src/db.c src/atomic.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/stats-check.c src/stats.c src/db.c src/atomic.c -lsqlite3

# What order a shelf ends up in. Two of the four orders read the session rows,
# so this links stats and the database - but not library.c: game_entry is a
# struct in the header and nothing here scans a directory.
check-sort: build-native/sort-check
	@./build-native/sort-check

build-native/sort-check: tools/sort-check.c src/sort.h src/library.h src/stats.c \
                         src/stats.h src/db.c src/atomic.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/sort-check.c src/stats.c src/db.c src/atomic.c -lsqlite3

# Bluetooth. A device NAME is arbitrary bytes chosen by whoever owns the
# headset, arriving over the air into a process running as root; an ADDRESS is
# the one value handed back to bluetoothctl. This checks the boundary between
# them.
check-bt: build-native/bt-check
	@./build-native/bt-check

build-native/bt-check: tools/bt-check.c src/bt.c src/bt.h src/bt_menu.c src/bt_menu.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/bt-check.c src/bt.c src/bt_menu.c

# Muse taking the Bluetooth headset back from Diatom, through src/muse/muse.c
# itself with a fake sound device: 2.8.0-test6 put Muse on the speaker every
# time it came back from a game or a port (tools/musesink-check.c).
check-musesink: build-native/musesink-check
	@./build-native/musesink-check

build-native/musesink-check: tools/musesink-check.c src/muse/muse.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers \
	      -D_GNU_SOURCE -O1 -g -c -o build-native/musesink-muse.o src/muse/muse.c \
	      -Dmain=muse_main '-DSOCK_PATH=muse_sock_path' \
	      -include tools/musesink-check.h
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -o $@ tools/musesink-check.c \
	      build-native/musesink-muse.o -lpthread

# The launcher's side of Muse (src/musec.c) against a stand-in Muse: a
# pause for a port waits for LETGO, and a track ending in that wait starts
# no next one until after the port (tools/musec-check.c; found in review).
check-musec: build-native/musec-check
	@./build-native/musec-check /tmp/musec-check-$$$$.sock

build-native/musec-check: tools/musec-check.c src/musec.c src/musec.h src/muselib.c src/epub.c src/musequeue.c FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      $$(pkg-config --cflags sdl2) '-DMUSE_SOCK=getenv("MUSEC_SOCK")' \
	      -o $@ tools/musec-check.c src/musec.c src/muselib.c src/epub.c src/musequeue.c -lpthread -lz

# Muse's decoder, src/muse/dec.c itself, through FFmpeg 6.1.1 (the Brick's;
# Ubuntu 24.04's here and in CI): a song at its own level, no peak clipped,
# its length and position kept. Until 2.8.3 Muse played 2 dB under games,
# ports and PICO-8 (tools/musedec-check.c).
check-musedec: build-native/musedec-check
	@d=$$(mktemp -d) && ./build-native/musedec-check "$$d"; r=$$?; rm -rf "$$d"; exit $$r

build-native/musedec-check: tools/musedec-check.c src/muse/dec.c src/muse/dec.h src/epub.c src/epub.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers \
	      -D_GNU_SOURCE -O1 -g $$(pkg-config --cflags libavformat libavcodec libavfilter libavutil) \
	      -o $@ tools/musedec-check.c src/muse/dec.c src/epub.c \
	      $$(pkg-config --libs libavformat libavcodec libavfilter libswresample libavutil) -lz -lm

# Muse's view of the Music folder: the two shapes it reads, the litter a Mac
# leaves beside every track, and where an album's cover is kept.
check-tags: build-native/tags-check
	@./build-native/tags-check

build-native/tags-check: tools/tags-check.c src/tags.c src/tags.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/tags-check.c src/tags.c

# Lore's read-along books (#102): an EPUB 3's chapters, its overlays' timings
# and its words, from books built here. EPUB=path also reads a real one.
check-epub: build-native/epub-check
	@./build-native/epub-check $(EPUB)

build-native/epub-check: tools/epub-check.c src/epub.c src/epub.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/epub-check.c src/epub.c -lz

# How a book to read looks (#110): each font's sizes against its table
check-readstyle: build-native/readstyle-check
	@./build-native/readstyle-check

build-native/readstyle-check: tools/readstyle-check.c src/readstyle.c src/readstyle.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g $(shell pkg-config --cflags sdl2 SDL2_ttf) \
	      -o $@ tools/readstyle-check.c src/readstyle.c $(shell pkg-config --libs sdl2 SDL2_ttf)

# Lore's reading pages (#102): a chapter's words broken into lines and pages
check-readpage: build-native/readpage-check
	@./build-native/readpage-check

build-native/readpage-check: tools/readpage-check.c src/readpage.c src/uniline.c src/uniline.h src/readpage.h src/epub.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/readpage-check.c src/readpage.c src/uniline.c

# Names in every language (src/names.c): each sample's letters from a font,
# joined and ordered as its script asks, cut and wrapped whole
check-names: build-native/names-check
	@./build-native/names-check res/fonts

build-native/names-check: tools/names-check.c src/names.c src/names.h src/shapelib.h src/han.h src/ui.c src/ui.h src/glass.c src/glass.h src/uniline.c src/uniline.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -Isrc $$(pkg-config --cflags sdl2 SDL2_ttf SDL2_image freetype2 harfbuzz) \
	      -o $@ tools/names-check.c src/ui.c src/glass.c src/uniline.c $$(pkg-config --libs sdl2 SDL2_ttf SDL2_image) -lm -lpthread -ldl

check-muselib: build-native/muselib-check
	@./build-native/muselib-check

build-native/muselib-check: tools/muselib-check.c src/muselib.c src/muselib.h src/tags.h src/epub.c src/epub.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/muselib-check.c src/muselib.c src/epub.c -lz

# The logs pack: names and Bluetooth addresses masked, and a whole pack
# unpacked with the same tar and read back.
# ChaOS: About ChaOS > Logging's groups, with every kind of line the launcher
# writes sorted into one (tools/logcat-check.c)
# ChaOS: Logging > Performance's readings, on this machine's /proc
check-perf: FORCE
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -Werror -O1 -D_GNU_SOURCE -o build-native/perf-check tools/perf-check.c src/perf.c
	@./build-native/perf-check

# ChaOS: art for ports PortMaster's own app installed (main.c pm_gui_art)
check-pm-gui-art: native
	@sh tools/pm-gui-art-check.sh

check-logcat: FORCE
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -Werror -O1 -o build-native/logcat-check tools/logcat-check.c src/logcat.c
	@grep -ohE 'fprintf\(stderr, "[a-zA-Z0-9 _-]+:' src/*.c src/device/*.c | sed -E 's/.*"//; s/:$$//' | sort -u | \
		./build-native/logcat-check

check-logpack: build-native/logpack-check
	@./build-native/logpack-check

build-native/logpack-check: tools/logpack-check.c src/logpack.c src/logpack.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/logpack-check.c src/logpack.c

# The play modes: the last track, the first, a shuffle running out, a track
# that will not open, and a mode changed under a playing track.
check-musequeue: build-native/musequeue-check
	@./build-native/musequeue-check

build-native/musequeue-check: tools/musequeue-check.c src/musequeue.c src/musequeue.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/musequeue-check.c src/musequeue.c

# Album covers from MusicBrainz: the rule that picks the record, against what
# MusicBrainz said about the first card's albums, and a run on stubbed network.
check-museart: build-native/museart-check
	@./build-native/museart-check

build-native/museart-check: tools/museart-check.c src/museart.c src/museart.h \
                            src/urlenc.c src/rajson.c tools/fixtures/musicbrainz/*.json FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g \
	      -o $@ tools/museart-check.c src/museart.c src/urlenc.c src/rajson.c

# ChaOS: Change Artwork in Muse and Lore: its searches, and the files it writes
check-artfind: build-native/artfind-check
	@./build-native/artfind-check

build-native/artfind-check: tools/artfind-check.c src/artfind.c src/artfind.h src/urlenc.c src/rajson.c \
                            tools/fixtures/musicbrainz/*.json FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -Wno-missing-field-initializers -D_GNU_SOURCE -O1 -g -fsanitize=address,undefined \
	      -o $@ tools/artfind-check.c src/artfind.c src/urlenc.c src/rajson.c

# src/main.c hand-keeps a copy of the mark that C cannot import from
# tools/markdef.py. Run it before a release, for the same reason payload.sh
# refuses a card whose systems.cfg names cores vendor/ does not have: the
# failure is silent otherwise, and it ships.
checkmark:
	python3 tools/checkmark.py

clean:
	rm -rf build build-native out

# ChaOS: Calibrate Sticks moves on a button only (src/stickcal.h)
check-stickcal: build-native/stickcal-check
	@./build-native/stickcal-check

build-native/stickcal-check: tools/stickcal-check.c src/stickcal.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -O1 -g -Isrc -o $@ tools/stickcal-check.c

# ChaOS: who turns a Bluetooth headset down, it or ChaOS (src/btvol.h)
check-btvol: FORCE
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -O1 -g -Isrc -o build-native/btvol-check tools/btvol-check.c
	@./build-native/btvol-check

# ChaOS: Muse's and Lore's Colors can be read, and Dark Mode carries over
check-clcolors: FORCE
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -O1 -g -Isrc -o build-native/clcolors-check tools/clcolors-check.c src/readstyle.c -lm
	@./build-native/clcolors-check

# ChaOS: a strncmp against a literal counts that literal (Take Screenshot lost
# the shader and the overlay to one that didn't)
check-strncmp: FORCE
	@# a time kept as "now | 1" is ahead of now half the time (ms_mark, platform.h)
	@if grep -nE '(plat_now_ms|SDL_GetTicks)\(\) *\| *1' src/*.c src/*.h src/device/*.c; then echo "times: use ms_mark (platform.h)" >&2; exit 1; fi
	@python3 tools/strncmp-lint.py

# ChaOS: the Brick's lights: what each setting asks of them (src/lights.c), and
# their kernel module, as it is, on a stand-in kernel and controller
check-lights: FORCE
	@mkdir -p build-native
	@$(CC) -std=gnu11 -Wall -Wextra -O1 -g -fsanitize=address,undefined -Isrc -o build-native/lights-check tools/lights-check.c src/lights.c
	@./build-native/lights-check

check-brickleds: FORCE
	@mkdir -p build-native/klinux/linux
	@for h in $$(grep -o 'linux/[a-z_]*[.]h' dist/brick/plastron/source/brick-leds.c); do : > build-native/klinux/$$h; done
	@$(CC) -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare -O1 -g -fsanitize=address,undefined -Ibuild-native/klinux -Isrc \
	      -o build-native/brickleds-check tools/brickleds-check.c src/lights.c
	@./build-native/brickleds-check
	@grep -qa "chaos=$$(cat dist/brick/plastron/source/brick-leds.c src/lightfx.h | sha256sum | cut -c1-16)" dist/brick/plastron/brick-leds.ko || \
		{ echo "FAIL: dist/brick/plastron/brick-leds.ko isn't its source's: tools/build-brick-leds.sh"; exit 1; }

# ChaOS: Hardware Test's button list and summary (src/hwtest.h)
check-hwtest: build-native/hwtest-check
	@./build-native/hwtest-check

build-native/hwtest-check: tools/hwtest-check.c src/hwtest.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -O1 -g -Isrc -o $@ tools/hwtest-check.c

# ChaOS: Bluetooth's reconnect loop as the card has it (the script says why)
check-btloop: FORCE
	@sh tools/btloop-check.sh $(CURDIR)/build-native/btloop
	@# and in the card's shell, busybox ash, where there is one (checks.yml installs it)
	@if command -v busybox > /dev/null; then SH="busybox sh" sh tools/btloop-check.sh $(CURDIR)/build-native/btloop-ash; \
	 else echo "btloop-check: no busybox here, run in sh only"; fi

check-bluetooth-state: FORCE
	@sh tools/bluetooth-check.sh | grep -v '^ok' || true
	@sh tools/bluetooth-check.sh > /dev/null && echo "bluetooth-check: ok"

check-datapart: FORCE
	@sh tools/datapart-check.sh $(CURDIR)/build-native/datapart

# ChaOS: the boot's Wi-Fi start and the screen's take turns (tools/wifilock-check.sh)
check-wifilock: FORCE
	@sh tools/wifilock-check.sh

# ChaOS: a test image's boot rule (tools/testimage-rule.sh), in the boot's
# own start(), in sh and in the card's busybox ash where there is one
# ChaOS: Favorites, Recently Played, saves and states over a new version's starts
check-keep: native
	@sh tools/keep-check.sh

check-testimage: FORCE
	@sh tools/testimage-check.sh
	@if command -v busybox > /dev/null; then BOOT_SH="busybox sh" sh tools/testimage-check.sh > build-native/testimage-ash.log 2>&1 || \
	   { cat build-native/testimage-ash.log; exit 1; }; tail -1 build-native/testimage-ash.log; \
	 else echo "testimage-check: no busybox here, run in sh only"; fi

# ChaOS: ports' sound through the Brick's own ALSA, OpenAL and SDL, under
# qemu-user, and what a port's default device really is (the script says why)
check-portaudio: FORCE
	@sh tools/portaudio-check.sh $(CURDIR)/build-native/portaudio

# ChaOS: the ports' ALSA helper, preloaded before a stand-in ALSA
check-alsafix: build-native/alsafix-check
	@LD_PRELOAD=$(CURDIR)/build-native/chaos-alsafix.so LD_LIBRARY_PATH=$(CURDIR)/build-native ./build-native/alsafix-check
	@LD_PRELOAD=$(CURDIR)/build-native/chaos-alsafix.so LD_LIBRARY_PATH=$(CURDIR)/build-native/fakealsa ./build-native/alsafix-dlopen-check

build-native/alsafix-check: tools/alsafix-check.c tools/alsafix/chaos-alsafix.c FORCE
# The compiler alone, never the sanitizers check-asan adds: a preloaded
# library ahead of their runtime stops the program before it starts
	@mkdir -p build-native
	$(firstword $(CC)) -std=gnu11 -Wall -Wextra -O1 -shared -fPIC -DFAKE_ALSA -o build-native/libfakealsa.so tools/alsafix-check.c
	$(firstword $(CC)) -std=gnu11 -Wall -Wextra -O1 -shared -fPIC -o build-native/chaos-alsafix.so tools/alsafix/chaos-alsafix.c -ldl
	$(firstword $(CC)) -std=gnu11 -Wall -Wextra -O1 -o $@ tools/alsafix-check.c -Lbuild-native -lfakealsa
	@mkdir -p build-native/fakealsa
	$(firstword $(CC)) -std=gnu11 -Wall -Wextra -O1 -shared -fPIC -DFAKE_ALSA -Wl,-soname,libasound.so.2 -o build-native/fakealsa/libasound.so.2 tools/alsafix-check.c
	$(firstword $(CC)) -std=gnu11 -Wall -Wextra -O1 -DDLOPEN_CHECK -o build-native/alsafix-dlopen-check tools/alsafix-check.c -ldl

# ChaOS: Performance's modes (src/cpumode.h)
check-cpumode: build-native/cpumode-check
	@./build-native/cpumode-check

build-native/cpumode-check: tools/cpumode-check.c src/cpumode.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -O1 -g -Isrc -o $@ tools/cpumode-check.c

# ChaOS: the Brick Pro's sticks for ports (src/portsticks.h)
check-portsticks: build-native/portsticks-check
	@./build-native/portsticks-check

build-native/portsticks-check: tools/portsticks-check.c src/portsticks.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -O1 -g -Isrc -o $@ tools/portsticks-check.c -lm

# ChaOS: power off's logo in every framebuffer page (src/fbhold.h)
check-fbhold: build-native/fbhold-check
	@./build-native/fbhold-check

build-native/fbhold-check: tools/fbhold-check.c src/fbhold.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -O1 -g -Isrc -o $@ tools/fbhold-check.c

# ChaOS: what old releases left on a card, removed once per version (src/cleanup.h)
# ChaOS: the state chords' slots and Undo Save (src/stslot.c)
check-stslot: build-native/stslot-check
	@./build-native/stslot-check

build-native/stslot-check: tools/stslot-check.c src/stslot.c src/stslot.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -Isrc -o $@ tools/stslot-check.c src/stslot.c

check-cleanup: build-native/cleanup-check
	@./build-native/cleanup-check

build-native/cleanup-check: tools/cleanup-check.c src/cleanup.c src/cleanup.h FORCE
	@mkdir -p build-native
	$(CC) -std=gnu11 -Wall -Wextra -D_GNU_SOURCE -O1 -g -Isrc -o $@ tools/cleanup-check.c src/cleanup.c

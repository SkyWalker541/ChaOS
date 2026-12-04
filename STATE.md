# Where ChaOS stands

Read this, CLAUDE.md, and the newest entries of the engineering log before
starting. The log is on the maintainer's computer only (CLAUDE.md, "Reports
and the engineering log"): when this session can't reach it - the computer
not linked - ask the maintainer to link it or attach the log before work it
bears on, and don't start that work from this file alone.

Bring this file up to date before ending a session, in place: it says what
is true now, not a history (the log keeps that).

*Updated 2026-12-03.*

## Released

- **Next Pre-Release version: 2.8.5-test** (no number; each raises X.Y.Z:
  CLAUDE.md, Versions).
- **2.8.4-test is a draft** (`testing`, c458db2, 2026-12-03): base TortOS
  2.3.0 and Lore, wip/lore's tree whole (below), on the maintainer's word.
  A full update by ChaOS Installer (its ChaOS-ota.txt says base
  2.3.0+p2). make check, check-asan and check-pro-detect passed. Needs a
  Brick, and a Brick Pro, before publishing (the list below). It replaces
  2.8.3-test, which stays an unpublished draft.
- **Pre-Release:** 2.8.0-test6 published. **2.8.3-test is a draft**
  (`testing`, 8b170d9, 2026-12-02; a full update), waiting for the
  maintainer's Brick test. On top of 2.8.2-test1 (draft; headphones work
  with PICO-8 and ports, confirmed on a Brick):
  - ports' and PICO-8's sound no longer late on a headset: SDL patch 0009,
    CHAOS_ALSA_PERIOD_MS from sound.sh (b34ce99, 07422d9);
  - Muse as loud as games: a limiter in place of -2 dB (3be7ba9,
    check-musedec);
  - Muse on a headset fades in and out and ends on silence before letting
    go (protocol 4, LETGO); the launcher waits for it before a port,
    PICO-8 or power-off (606b5f9, 834d804, 8081479; check-musesink,
    check-musec).
  Separate reviews done for both batches; findings fixed. Left as nits: a
  SEEK/SPEED/PLAY/STOP during an ending drops at once; a track ending
  during an ending leaves Muse paused there; a SINK back to the same
  headset during an ending still moves.
  **Before publishing:** the four ports on a Brick with sound (CLAUDE.md,
  Ports), Celeste Classic with the headset (sound in step), and the
  maintainer's ears on pause, resume and power-off with music on the
  headset. Watch: crackle from SDL_mixer ports on the headset (shorter
  periods); a game started right after pausing Muse landing on the
  speaker (Muse's ending against the launcher's 2.2 s, logged as "ended
  on silence after N ms"). 2.8.1-test1/-test2 and 2.8.2-test1 are drafts
  never to publish.
- **Headset delay measured on 2.8.3-test (2026-12-02):** the headset
  reports 200 ms itself (bluealsa-cli's Delay); SDL's periods are short as
  meant (512 x 3). PICO-8 and Celeste still sound later than games (about
  300 ms against 240 ms): SDL's buffer and PICO-8's mixing on top of the
  headset's 200. PICO-8's mix_buffer_size 512 made no audible difference.
  Further cuts are about 50 ms at most; not pursued unless the maintainer
  wants them (engineering log, same day).
- **Headphones, the maintainer's aim (2026-12-02):** they work with
  everything and hand over between Muse, games, ports and PICO-8, and the
  sound moves between the Brick and the headphones. Next: ports and
  PICO-8 switching live when headphones connect or drop mid-run (today
  they keep what they started with); fades for games and ports starting
  and stopping on a headset, if the distortion is still heard there.
- **PortMaster (2026-12-02):** the maintainer keeps ChaOS's setup as it
  is. spruceOS's bundle was compared: its extra libraries (libgme, libxmp,
  libwavpack, libwebp, libtiff, libavif, libdav1d) serve its own SDL2
  builds and PortMaster's app, and none is in the library pack made from
  ChaOS's survey of what ports lack (tools/ports-survey.py, 2026-11-13;
  not re-run); its LÖVE 11.5 is
  PortMaster's own runtime, which ports fetch on ChaOS too.
- **Public:** 2.7.7 (`main`). Public 2.8.0 is staged: see below.
- **Diatom:** 0.9.25 (`chaos-diatom` main). **Installer:** 1.1.0.

## Staged, waiting for the maintainer

- **Public 2.8.0**, pushed as `wip/pub-2.8.0` (90a5527, with the drafts
  commit): Pre-Release's tree minus Pro Detect (`PLASTRON_REV`,
  `dist/brick/plastron`) and minus the Hardware Test kit, with main's
  `pages.yml` and the website's 2.8.0 additions (headphones, Turbo Speed,
  Trebuchet's credit; no test kit). Base 2.2.0. It needs the fixes below
  cherry-picked in if they go Public too (at least b37d7ae's pipefail in
  checks.yml and release.yml, and the shortened hints), a launcher rebuilt
  for 2.8.0, and the maintainer's word. Then Pages deploys the site with
  the release.
- **Before Public:** the maintainer tests test6 (ports with sound, with and
  without a headset; Bluetooth turned on from the menu; Turbo Speed) and an
  update from 2.7.6 and 2.7.7 (card fully copied first: `dd`).

## In 2.8.1-test1 (draft), from `wip/next`

The 2026-11-27 list, with the separate review's findings fixed (log
entries 2026-12-02). Cherry-picked onto `testing` whole (the tree the same
as wip/next's) and released as a draft: CHAOS_VERSION 2.8.1-test1, the
launcher rebuilt for it. Try it with ChaOS Installer's Update and
CHAOS_IMAGE set to the draft's ChaOS-v2.8.1-test1-brick.img.xz.

- Muse keeps the Bluetooth headset after a game or a port (0d1c336).
- No compiler warnings, native or Brick (`src/fits.h`: a cut path is given
  up on, cut text is `cut_ok`); CI fails on a new one. CI's `make check`,
  the release's image build and the Brick build now fail when they fail
  (pipefail: from d8c47e0 to b37d7ae a failed check went green).
- RomM: a save state named out of its folder by the server isn't used.
- `make check-menu-hints`: every hint measured in both fonts; four that
  slid shortened (RomM, Sync Saves, itch.io Key, Sort Game Boy Games).
- PICO-8 plays through a connected headset, as ports do.
- Bluetooth: the reconnect loop dials as TortOS's does, games included
  (the maintainer's exception to gaming first, in CLAUDE.md); "starting"
  while boot brings it up (90 s at most); on saved only when it came on; a
  failed power says so.
- From TortOS 2.3.0: refused uploads say why (1f6fa00), a shared
  track-name start left off (50bb486, with ChaOS's rename follower made to
  match), "Open in a web browser" (f31dfe8), the systems limit (db7390c by
  hand: 30 listed, a slot each for Favorites, Recently Played and Muse).

Needs a Brick before it goes out (each commit says what):
- Muse -> game (in-game menu) -> Muse and Muse -> port -> Muse with a
  headset: chaos.log "muse: sink bt_.. after N tries".
- PICO-8 (a cart and Splore) with a headset; the volume keys in it.
- A headset switched on mid-game comes back to the game's sound.
- Bluetooth screen opened just after a boot with it on: "starting", then on.
- Tidy names on an audiobook folder whose files share a start: the place
  kept.
- A refused upload in ChaOS Transfer says why.

For the maintainer to decide: refused uploads are now read in full before
the answer (upstream's way), unauthenticated ones too - a client without
the PIN can hold a connection while it trickles; keep closing at once for
401/403? A set left alone for a name too long says "Name taken" (wrong
reason, rare).

Next on the list: Muse Shuffle All; the Game + Muse Screen Lock
investigation. Waiting on the Brick Pro: its L3/R3 for ports (probably SDL
b17/b18, `src/portsticks.h`) once the ChaOS Pad Test shows them
(`docs/brick-pro-test-plan.md`).

## Proposed, not yet approved

Ideas the maintainer means to come back to: bring these up when asked
what else could go into ChaOS. Discussed 2026-12-03 unless dated.

- **Update from the card:** install a downloaded release (a draft included)
  from the card, without wiping it.
- **Muse: Shuffle All:** a play mode that shuffles every song in the
  library, not one album; books stay out (Lore plays in order). Builds on
  musequeue's shuffle, already a bag (each track once, then reshuffled):
  the new part is a queue of the whole library handed to Muse (check its
  memory and the protocol with a large library) and the play-mode row.
  Check the reshuffle never starts on the track that just ended. Keep the
  bag across power-off too: music's place (TortOS 86167cd, in 2.8.4-test)
  brings back the song and position paused but shuffles the rest afresh.
  A proposal the maintainer shared, "TortOS Muse: Persistent Music
  Playback Resume", is otherwise what 86167cd does; its one other gap, a
  saved position past the end of a file since made shorter, is untested.
- **Muse: track order and names from tags:** within an album, disc number
  then track number then file name; the title tag for the name shown;
  optionally year to order an artist's albums, album artist so a
  compilation stays one album. Folders still decide which album a song is
  in (a bad tag can't scatter one). No renaming needed; no tags, file-name
  order as now. Boot stays quick: names are read at boot as now, with
  numbers remembered from before (the settings db, keyed by path, size and
  date); new or changed files are read after boot while on the shelves or
  in menus, never during a game, and Rescan Folder reads them too. An album
  already playing isn't reordered under the player. src/tags.c (Lore's)
  reads ID3 and MP4 tags: add TRCK/TPOS and trkn/disk; FLAC, Ogg and Opus
  need a Vorbis-comment reader; WAV has none. About 1 ms a file on the
  Brick (2026-11-16), so the read-after-boot matters for big libraries.
  From a proposal the maintainer shared, "TortOS Muse: Metadata Track
  Ordering + Shuffle All".
- **Save import, rename-style first** (Aquilus: renaming is usually enough,
  conversions risk corruption): a `<game>.sav` (or a PS1 `.mcr`) in Saves/
  with no `.srm` of its own, a plausible size for its system, offered as a
  prompt like the Game Boy wrong-folder one. Accepted: copied to
  `<game>.srm`, the copy checked, then the original MOVED out of Saves/ to
  a backup folder outside it (say ChaOS/Backups/Saves/): left beside the
  `.srm` it goes stale, and Syncthing would carry it to a device that reads
  `.sav`. Never over an existing `.srm` without asking and backing it up
  there; never while its game runs or RomM sync writes. Backups outside
  Saves/ because Syncthing shares all of Saves/ (RomM's own backups, in
  Saves/.romm-backup, already go to every paired device: move those too)
  and RomM reads `.srm` there. Conversions (GBA EEPROM byte order, GB clock
  data, one PS1 save into a card) later, only with a tested converter. A
  PS1 save in ChaOS is one 128 KB card, `Saves/<game>.srm`, nothing beside
  it; Aquilus mentioned an `.ldci` for PS1, which neither ChaOS nor Diatom
  uses: ask which system it comes from. The full proposal ("ChaOS
  Universal Save Import & Migration") stays the long-term reference: never
  match on extension alone, never overwrite, no import mid-game.

- **Neo Geo Pocket wrong-folder sorting:** not in ChaOS yet (checked
  2026-12-03): only Game Boy and Game Boy Color have the wrong-folder
  prompt (`GBS_GB`/`GBS_GBC` in src/main.c). Extend that same prompt, not a
  second sorter: the header's mode byte (0x23: 0x00 mono, 0x10 color),
  with Beetle NeoPop's three overrides (Neo-Neo, cat 0 sub 16, is color;
  Cool Cool Jam, 0x1234/0xA1, is color; Dokodemo Mahjong, 51/33, is mono).
  Zipped games are read inside the zip or left alone. From the proposal
  "Unified ROM Sorting System".
- **Battery accuracy, audit first** (the maintainer's "Battery_Plan"):
  measure before changing anything. Keep the 3310/3270 mV safety
  thresholds. Start with one log line at power-off and one at boot giving
  percent and mV (no names or IDs), so a card's log answers Aquilus's
  question (2026-12-03: 63% to 55% in about 24 h off, 91% to 85% in the
  hour after charging, same as stock): if the mV fell too, the Brick is
  drawing power while off (about 10 mA, high for a real power-off: ChaOS
  does run busybox `poweroff`); if the mV held and the percent moved, it
  is the gauge re-estimating at boot. An optional Battery Info screen
  after that. The load-compensated estimator ("Replace Kernel Battery
  Percentage": OCV table, EMA, monotonic clamp) only if the audit shows
  the kernel's figure is wrong, and kept in the launcher's memory (it is
  resident during games), not a /tmp file; nothing extra runs in a game.
- **Languages (i18n):** a language row, strings by key with English as the
  fallback, translation files on the card, completeness shown per
  language. Large: every menu string moves to keys, `make check-menus`
  and the fit checks run per language (longer words overflow), and Chinese,
  Japanese and Korean need a font with those glyphs (size on the card and
  in memory). Regional date/number formats after. From
  "ChaOS i18n Foundation". Borrow from Knulli (the maintainer recalls it
  has the widest language coverage): Knulli is a Batocera fork, so its
  menus' translations are Batocera's EmulationStation ones, gettext .po
  files (batocera-emulationstation is MIT), kept up by Batocera's
  translators. Use the same format (.po, the English text as the key) so
  their translators and tools fit ours, and take their wording for shared
  terms; check the licence of each file taken (the Batocera-specific
  strings live in batocera.linux, under its own terms) and credit it. Then
  list for the maintainer every string with no match: for each, the
  maintainer gives a plain name to translate, or keeps it as a ChaOS
  name left untranslated in every language (Muse, Lore).
- **Dreamcast through Deadcast** (a standalone Flycast fork for the
  tg5040, Vulkan to /dev/fb0): run like a port, the launcher handing off
  and waiting, with its saves and VMUs in Saves/ and BIOS in Bios/, not
  NextUI's .pak paths; its wrapper's performance governor restored after.
  Check its Vulkan and libcurl needs against the ChaOS root, that it is
  quiet in the background (no network during a game), its licence, and
  how it plays on the Brick and the Pro before any row for it. From
  "Integrating Deadcast into ChaOS".

- **LED control** (2026-12-03, the maintainer's brief "ChaOS Native LED
  Control Suite"): colours for the light bar, shoulder and F1/F2 LEDs, and
  the Pro's stick rings: theme colour, box-art colour, brightness, and
  sleep, charging and low-battery states, from NextUI's LED settings and
  Eric's LED'oh!. What the code says (checked 2026-12-03): ChaOS writes no
  LED today, only lists the light nodes at boot (`lights:` in the log).
  The brief's `/sys/class/led_anim` (frame_hex, effect_enable) is TrimUI's
  stock kernel's engine and isn't on plastron: TortOS d729ba2 found 69
  plain channels in `/sys/class/leds` (sunxi-leds, all off until set) and
  led_anim's opens failing. So it's built on those channels, and the
  probe walks them, not led_anim's indices; on the Pro too, where the
  stick rings' count and order are only a guess until probed. No
  separate led_daemon: the launcher, resident during games, sets the
  colours when something changes (a game starting, charging, low
  battery) and nothing runs during a game; animation only where a kernel
  trigger runs it without the CPU, else still colours. A "Lights" sub-menu
  (rows by id). Off by default, so nothing changes for anyone who doesn't
  turn it on. Same on the Brick and the Pro.

## Base TortOS 2.3.0 and Lore: drafted as 2.8.4-test

Both pushed, every GitHub check green, the committed launcher each
branch's own build (brick-build.yml); wip/lore's tree is 2.8.4-test's.
Engineering log, 2026-12-03. Brick Pro USB-C: held (the maintainer), lifted for 2.8.5-test with the Pro on the new base (below).

- **`wip/base-2.3.0`** (f51bae0, from wip/next 03e16f7): the card image on
  TortOS 2.3.0 (TORTOS_BASE, VERSION). A card says 2.3.0+p2, so a 2.2.0
  card is sent to ChaOS Installer: a full update, which writes the new
  kernel too (update.c refuses another base over Wi-Fi).
  - Bluetooth: Eric's ead491b loop (launch.sh's bt_loop, asleep on
    /tmp/tortos_bton, the launcher's bt_loop_wake) in place of ChaOS's
    bt-reconnect.sh; check-btloop runs his loop.
  - USB-C headphones (708a1f6), the DAC on ChaOS's night ladder. Not for
    ports or PICO-8 (sound.sh knows the headset and the mixer only).
  - The games partition's ChaOS name after rootswitch's early mount
    (tools/chaos-datapart.sh, check-datapart).
  - Brick Pro: keeps ChaOS's 2.2.0-based kernel and tree; 2.3.0's usbrole
    is left asleep there (chaos-usbrole), so no USB-C headphones on a Pro.
    To give it them: rebuild ImagePro.lz4 and brickpro.dtb on plastron's
    2.3.0 kernel (its patches 0046-0053, which clash in number with
    ChaOS's 0046-0048 in dist/brick/plastron/source).
  - Not taken: f497fb9 (faster boot) doesn't apply to ChaOS.
- **`wip/lore`** (a940682, on wip/base-2.3.0): TortOS 2.3.0's Lore, every
  upstream commit in order: Lore's own card and shelf (START opens it as
  SELECT opens Muse), covers whole, parchment, places kept across
  power-off, book names from tags, read-along EPUB books (narration played
  inside the EPUB, the words on screen with X), the guide. ChaOS's own:
  Show Lore beside Show Muse (the maintainer, 2026-12-03); Muse's cards
  attach and detach per card (shelf_move, muse_back_to, g_muse_visit);
  Lore's Plain Jane card in ChaOS's style, its Fancy card TortOS's; Muse's
  protocol 5 (ChaOS's LETGO was 4); dist/brick/muse rebuilt with the EPUB
  reader. New checks: check-shelf-switch, cue cases in check-musesink,
  EPUB narration in check-musedec. Separate review done; its two real
  defects (Show switches turned inside Muse) and the cue cutting a fade
  are fixed. Left, as upstream has it: a menu wake lost in the instant the
  Bluetooth loop goes back to sleep; off, the headset withdrawn within
  about a second, not at once.
- **Needs a Brick before 2.8.4-test is published:**
  - a TortOS card's first ChaOS boot (named ChaOS on a computer after);
    an update from 2.8.3-test and from Public 2.7.7 by ChaOS Installer,
    saves and settings kept;
  - Bluetooth on from the menu after a boot with it off, a headset then;
  - a USB-C adapter: Muse and a game, volume, mute, pulled mid-game;
  - a Brick Pro booting it: buttons, sticks, no kernel log line every 10 s;
  - Lore: its card, START from the shelf, menus and the in-game menu,
    SELECT/START switching, a song and a book back paused after power-off
    (with a headset too), a read-along book playing and its words;
  - the four ports with sound (CLAUDE.md, Ports): ports' SDL and libraries
    are unchanged, but the base under them isn't.
- **Next:** the maintainer tests the 2.8.4-test draft and publishes it,
  or says "publish 2.8.4-test". wip/next held nothing beyond 2.8.3-test;
  new work starts from wip/lore. No Public release yet: Public 2.8.0 stays
  staged on base 2.2.0.
- On updated cards a stale ChaOS/bt-reconnect.sh is left (nothing runs
  it); init.d/tortos only ever adds.

## Approved next: 2.8.5-test (the maintainer, 2026-12-03)

One new chat, from `wip/lore` (2.8.4-test's work) on a new `wip/next-2.8.5`.
Hardware testing stays with the maintainer; say plainly what wasn't tried.

1. **Stale ChaOS/bt-reconnect.sh on updated cards:** removed on update
   (nothing runs it since 2.8.4-test). Update path: full review, a
   separate reviewer, fresh install and update from 2.8.3-test and
   2.8.4-test. Check nothing loads it by name first (CLAUDE.md, Clean up).
2. **Pro patch numbers:** ChaOS's Pro patches 0046-0048 in
   dist/brick/plastron/source clash with plastron 2.3.0's 0046-0053:
   renumber ours after upstream's (needed by item 5 anyway).
3. **Bluetooth wake race and the 1 s off delay:** check Eric's newest
   TortOS for a fix to take before writing one.
4. **Battery log lines:** percent and mV at power-off and at boot (no
   names or IDs). The audit's first step (Proposed: Battery accuracy):
   answers Aquilus's "is it really off?" from a card's log.
5. **Neo Geo Pocket wrong-folder sorting:** extend the Game Boy prompt
   (Proposed: Neo Geo Pocket). Every row tested by what it is (CLAUDE.md:
   a row always does what it says); a check with a mono, a color and each
   of the three NeoPop overrides.
6. **Brick Pro on the 2.3.0 base:** rebuild ImagePro.lz4 and brickpro.dtb
   on plastron 2.3.0's kernel with ChaOS's Pro patches on top (Pro
   Detect, M1/M2 as F1/F2, the left stick). Boot: every path, a separate
   reviewer, `make check-pro-detect`, the Brick's boot unchanged.
   **Goal (the maintainer, 2026-12-03): the Pro does everything the
   Brick does, 100%.** The USB-C hold is lifted with this: on the rebuilt
   kernel usbrole finds the Pro's host controller and runs as on the
   Brick (USB-C headphones), which also ends its every-10-s restart on a
   Pro (2.8.4-test's chaos-usbrole sleep). Check the Pro's USB-C is wired
   like the Brick's in its tree before relying on that; keep
   chaos-usbrole as the guard for a kernel without the controller. List
   every other way the Pro still differs from the Brick and close each,
   or tell the maintainer why it can't be. Needs the maintainer's Brick Pro (and a Brick) to
   be called working: boot, buttons, sticks, sleep, Wi-Fi, Bluetooth,
   sound, a game and a port.

Then `make check` (GitHub runs the full suite on the wip branch), the
report and engineering-log entry, sample images of the Neo Geo prompt,
and 2.8.5-test drafted only when the maintainer says to push it.

## For a new session

- Attach all three repositories (chaos, chaos-diatom, chaos-installer)
  with push access (add_repo, access "push": read-only can't take a
  change) and
  link the maintainer's computer: the engineering log is there, and the
  card when it is mounted.
- Work in progress is on GitHub, not only in a container: `wip/next` (the
  next Pre-Release's work), `wip/base-2.3.0` and `wip/lore` (above) and
  `wip/pub-2.8.0` (Public 2.8.0, staged). Start from those branches, never
  from a local copy that may be stale. STATE.md is the same on wip/next and
  wip/lore.
- TortOS upstream is ericreinsmidt/TortOS (git remote `upstream`; its
  release images download from github.com without the API). A base image's
  root and boot files: tools/chaos-image.sh's own GPT reading, unsquashfs
  and mtools.
- **The website:** live from `main`'s `web/`. The 2.8.0 site changes are on
  `wip/pub-2.8.0` only, and go live when Public 2.8.0 is published (pages.yml
  then). A website-only fix in between goes to `main` and deploys at once,
  unless a Public draft is waiting (pages.yml holds then).
- Muse (`dist/brick/muse`) is built with `tools/build-muse.sh`, which needs
  the TortOS base image's root (download `TortOS-v<base>-brick.img.xz` from
  Eric's releases and take the `plastron-root` partition, as chaos-image.sh
  does) and, from Lore, src/epub.c and the root's zlib. Diatom's Brick
  build is plastron's.
- Only one session on a task at a time: two sessions on the same repository
  at once committed over each other here (2026-11-27).

## How work goes now

- **Work branches:** push to `wip/<name>` freely; they never release.
  GitHub then runs every check (`checks.yml`), builds the Brick launcher
  (`brick-build.yml`: whether the committed `dist/brick/tortos.elf` is that
  source's build, in its summary and its log - `gh run view <id> --log`
  - since the API gives no summary; a Claude session can't download
  artifacts through its proxy, so it builds locally from
  tools/fixtures/brick-sysroot and the runner's aarch64 gcc, and GitHub
  confirms the match) and takes screenshots (`shots.yml`,
  `tools/shots.list`; by hand with other screens). Locally, run only the
  checks for what changed. A cloud session needs `apt install
  libsdl2-dev libsdl2-ttf-dev libsdl2-image-dev libsqlite3-dev zlib1g-dev
  gcc-aarch64-linux-gnu qemu-user busybox` first, as checks.yml does.
- `testing` and `main` only with the maintainer's word, as CLAUDE.md says.
- **Releases are drafts** (from 2026-12-02): a version pushed builds its
  release as a draft, which only the maintainer sees. They try it and
  publish it on GitHub, or say "publish <version>" in chat
  (`gh release edit v<version> --draft=false`). Publishing moves the testing
  channel (`release-published.yml`) and deploys the website (`pages.yml`,
  which waits while a Public draft does).
- **Logs from a card:** `tools/logsummary.sh <card>` first; the full logs
  only for what it points at.
- **Separate reviewer:** for update, boot, saves, settings and shared code;
  one per batch of changes.
- Diatom (`dist/brick/diatom`) and Muse (`dist/brick/muse`,
  `tools/build-muse.sh`) are still built locally.

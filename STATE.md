# Where ChaOS stands

Read this, CLAUDE.md, and the newest entries of the engineering log before
starting. The log is on the maintainer's computer only (CLAUDE.md, "Reports
and the engineering log"): when this session can't reach it - the computer
not linked - ask the maintainer to link it or attach the log before work it
bears on, and don't start that work from this file alone.

Bring this file up to date before ending a session, in place: it says what
is true now, not a history (the log keeps that).

*Updated 2026-12-02.*

## Released

- **Next Pre-Release version: 2.8.4-test** (no number; each raises X.Y.Z:
  CLAUDE.md, Versions).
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

- **Update from the card:** install a downloaded release (a draft included)
  from the card, without wiping it.

## Upstream TortOS 2.3.0 (released 2026-12-01)

- **Taken** onto `wip/next`: see above. Not taken: f497fb9 (faster boot)
  doesn't apply - ChaOS has no release-feed toast, and its loop asks the
  network with getifaddrs, no fork, before the first frame.
- **Lore's two** (dbeb0f9 book covers whole, bca6316 Lore's parchment)
  applied as text but don't build without Lore (LORE_ACCENT, the books
  shelf): they come with the Lore port.
- **Base 2.3.0:** a test image of ChaOS on it built as far as two of
  tools/chaos-image.sh's patches: the TORTOS-to-ChaOS card rename (datapart
  now mounts the games partition early, in rootswitch; `repair $games`
  moved and is skipped then) and the reconnect loop (replaced upstream). The
  rest applied. Before shipping: check the Pre-Release's Brick Pro boot
  files (our plastron build) against 2.3.0's rebuilt system and modules.
  Its own Pre-Release, full update testing.
- **Bluetooth:** take Eric's fix (ead491b: launch.sh's bt_loop sleeps on a
  pipe, the launcher's bt_loop_wake) in place of ours (tools/chaos-btloop.sh,
  bt_loop_start/stop) with the base; ports' and games' headset routing reads
  the same /tmp/tortos_btsink and needs nothing. His loop runs as he made
  it, games included (CLAUDE.md's exception to gaming first).
- **Maintainer's decision (2026-12-02): pull in as much of TortOS 2.3.0 as
  possible, the way TortOS does it**, changing only what ChaOS's own
  additions need. So Lore as upstream has it: books leave Muse for their own
  card and shelf, START opens Lore as SELECT opens Muse (START is free on
  every screen where upstream uses it), Muse's Music/Books switch goes, and
  read-along books and resume come with it. ChaOS keeps its own: Home on
  F1/F2, Muse's Screen Lock (F1 + F2), M1/M2, the Controls pages' layout
  (the Anywhere page has room for START its own row), ports, PICO-8,
  Performance, Turbo Speed. Lore adds a shelf: `CFG_MAX_SYSTEMS` needs +4
  then (config.h).
- **Lore's sound (checked 2026-12-02):** upstream's Lore is Muse's own
  player and musec ("Lore's books and Muse's music are one player"), so
  ChaOS's headset handovers, endings and fades (606b5f9, 8081479), LETGO
  and the limiter carry over. Merge with care: upstream 2407ea0 changes
  src/muse/ (narration from inside an EPUB) where ChaOS's endings are;
  check-musesink and check-musec must still pass, and Lore is tried on the
  headset like Muse.
- **2.8.3-test's notes** overclaim "no longer late": the maintainer may edit
  the draft's text on GitHub (this session can't edit releases); the
  Brick's Updates screen reads ChaOS-notes.txt, which keeps the old line.
- How to port: upstream's commits in order on a `wip/` branch from `next`,
  resolving each against ChaOS's code, each upstream check brought over
  with its change. A commit that applies is not done until it builds and
  its checks pass.
- Proposed order: next Pre-Release (wip/next as it is); then base 2.3.0
  with his Bluetooth fix and USB-C headphones; then Lore. Public 2.8.0 can
  go first on the current base.

## For a new session

- Attach all three repositories (chaos, chaos-diatom, chaos-installer)
  with push access (add_repo, access "push": read-only can't take a
  change) and
  link the maintainer's computer: the engineering log is there, and the
  card when it is mounted.
- Work in progress is on GitHub, not only in a container: `wip/next` (the
  next Pre-Release's work) and `wip/pub-2.8.0` (Public 2.8.0, staged). Start
  from those branches, never from a local copy that may be stale.
- **The website:** live from `main`'s `web/`. The 2.8.0 site changes are on
  `wip/pub-2.8.0` only, and go live when Public 2.8.0 is published (pages.yml
  then). A website-only fix in between goes to `main` and deploys at once,
  unless a Public draft is waiting (pages.yml holds then).
- Muse (`dist/brick/muse`) is built with `tools/build-muse.sh`, which needs
  the TortOS base image's root (download `TortOS-v<base>-brick.img.xz` from
  Eric's releases and take the `plastron-root` partition, as chaos-image.sh
  does). Diatom's Brick build is plastron's.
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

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

- **Pre-Release:** 2.8.0-test6 (`testing`, b970cd5).
- **Public:** 2.7.7 (`main`). Public 2.8.0 is staged, not pushed: see below.
- **Diatom:** 0.9.25 (`chaos-diatom` main). **Installer:** 1.1.0.

## Staged, waiting for the maintainer

- **Public 2.8.0**, branch `pub-2.8.0` (89d3655), local only: Pre-Release's
  tree minus Pro Detect (`PLASTRON_REV`, `dist/brick/plastron`) and minus the
  Hardware Test kit, with main's `pages.yml` and the website's 2.8.0
  additions (headphones, Turbo Speed, Trebuchet's credit; no test kit). Base
  2.2.0. It needs the fixes below cherry-picked in if they go Public too, a
  launcher rebuilt for 2.8.0, and the maintainer's word. Then Pages deploys
  the site with the release.
- **Before Public:** the maintainer tests test6 (ports with sound, with and
  without a headset; Bluetooth turned on from the menu; Turbo Speed) and an
  update from 2.7.6 and 2.7.7 (card fully copied first: `dd`).

## In progress: branch `next` (from test6), for the next Pre-Release

Done and committed: pmcat.c removed (unused since 2.7.9); Muse keeps the
headset after a game or a port (below).

To do, asked for 2026-11-27:

1. **Compiler warnings:** 79 sites, nearly all `-Wformat-truncation`, listed
   by `make check`. `src/fits.h` (`fits()`, `cut_ok()`) is written for them,
   untracked so far: a path that didn't fit is given up on (cleanup.c and
   bt.c delete files by built paths), display text is `cut_ok`. Also two
   `-Wunused-result` in `tools/bt-check.c` (`system()`), one `-Wnonnull` in
   `tools/artscrape-check.c`.
2. **Menu check catches hint overflow** (`make check-menus` measures rows'
   text, not hints; the Controls Layout hint once overflowed).
3. **PICO-8 through Bluetooth headphones**, as ports now do (`port_launch`
   in main.c, `res/ports/sound.sh`, the volume hook in `plat_run_port`).
4. **Bluetooth review items:** the reconnect loop's polling during games
   (Gaming first); a failed start retried at every boot; "off" shown while
   bluetoothd is still starting; `bt_power` failure reported as "On".

Waiting on the Brick Pro: map its L3/R3 for ports (probably SDL b17/b18,
`src/portsticks.h`) once the ChaOS Pad Test shows them
(`docs/brick-pro-test-plan.md`). Still on the list: Muse Shuffle All; the
Game + Muse Screen Lock investigation.

## Sound leaving the headset (reported 2026-12-01): fixed on `next`

Diagnosed from the card's chaos.log (2026-12-02): every time the headset
came back to Muse from a game or a port, Muse logged "set params on bt_...:
Device or resource busy; falling back to default", ~200 ms before Diatom
let go. Muse waits up to a second for a busy headset, but only for a SINK
that arrives while it plays; since 2.8.0 it closes the device when paused,
so the launcher's SINK came while paused and the RESUME right after opened
the headset once. Fixed in src/muse/muse.c (`open_handed`, used by both
opens); `make check-musesink` builds muse.c with a fake device and fails
without the fix. dist/brick/muse rebuilt (tools/build-muse.sh; the
unchanged source rebuilt byte-identical first).

Still to do: the separate reviewer (with the rest of the next batch); the
maintainer's repro on a Brick (Muse -> game -> in-game menu -> Muse, and
Muse -> port -> Muse, with a headset), chaos.log showing "muse: sink bt_..
after N tries"; the engineering log entry.

## Upstream TortOS 2.3.0 (released 2026-12-01), looked at 2026-12-02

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
  the same /tmp/tortos_btsink and needs nothing.
- **Cherry-picked cleanly onto `next` in a trial:** 28883a5, dadf695,
  6209854, 13d6809, 7ade040 (upstream's 2.3.0 commits; book covers whole,
  Lore's parchment, refused uploads say why, shared track-name starts, "Open
  in a web browser"). The systems limit (db7390c) and the faster boot
  (f497fb9) need small manual ports.
- **Lore and read-along books:** the core commit (2453031) conflicts with
  ChaOS's menus and Muse, and START opens Lore upstream (ChaOS's controls
  differ: the maintainer decides). A port by hand, its own Pre-Release.
- **Maintainer's decision (2026-12-02): pull in as much of TortOS 2.3.0 as
  possible, the way TortOS does it**, changing only what ChaOS's own
  additions need. So Lore as upstream has it: books leave Muse for their own
  card and shelf, START opens Lore as SELECT opens Muse (START is free on
  every screen where upstream uses it), Muse's Music/Books switch goes, and
  read-along books and resume come with it. ChaOS keeps its own: Home on
  F1/F2, Muse's Screen Lock (F1 + F2), M1/M2, the Controls pages' layout
  (the Anywhere page has room for START its own row), ports, PICO-8,
  Performance, Turbo Speed. The systems limit (db7390c) before Lore, which
  adds a shelf (18 of 20 slots today).
- How to port: upstream's commits in order on a `wip/` branch from `next`,
  resolving each against ChaOS's code (the 5 clean ones first), and each
  upstream check (tools/*-check.c) brought over with its change.
- Proposed order: the headset bug; next Pre-Release (the work below plus the
  clean upstream fixes and the systems limit); then base 2.3.0 with his
  Bluetooth fix and USB-C headphones; then Lore if wanted. Public 2.8.0 can
  go first on the current base.

## For a new session

- Attach all three repositories (chaos, chaos-diatom, chaos-installer) and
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
  (`brick-build.yml`: its summary says whether the committed
  `dist/brick/tortos.elf` is that source's build; a Claude session can't
  download artifacts through its proxy, so it builds locally from
  tools/fixtures/brick-sysroot and GitHub confirms the match) and takes screenshots (`shots.yml`, `tools/shots.list`; by
  hand with other screens). Locally, run only the checks for what changed.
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

# Where ChaOS stands

Read this, CLAUDE.md, and the newest entries of the engineering log before
starting. The log is on the maintainer's computer only (CLAUDE.md, "Reports
and the engineering log"): when this session can't reach it - the computer
not linked - ask the maintainer to link it or attach the log before work it
bears on, and don't start that work from this file alone.

Bring this file up to date before ending a session, in place: it says what
is true now, not a history (the log keeps that).

*Updated 2026-12-01.*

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

Done and committed: pmcat.c removed (unused since 2.7.9).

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

## How work goes now

- **Work branches:** push to `wip/<name>` freely; they never release.
  GitHub then runs every check (`checks.yml`), builds the Brick launcher
  (`brick-build.yml`: download its artifact and commit it as
  `dist/brick/tortos.elf`; its summary says whether the committed one is
  that source's) and takes screenshots (`shots.yml`, `tools/shots.list`; by
  hand with other screens). Locally, run only the checks for what changed.
- `testing` and `main` only with the maintainer's word, as CLAUDE.md says.
- **Logs from a card:** `tools/logsummary.sh <card>` first; the full logs
  only for what it points at.
- **Separate reviewer:** for update, boot, saves, settings and shared code;
  one per batch of changes.
- Diatom (`dist/brick/diatom`) and Muse (`dist/brick/muse`,
  `tools/build-muse.sh`) are still built locally.

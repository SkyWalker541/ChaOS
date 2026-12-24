/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_CLEANUP_H
#define CHAOS_CLEANUP_H

#include <stdbool.h>

/* ChaOS: what older releases left on a card that nothing uses any more,
 * removed once per version (the first start after an update), and only what
 * is known to be ChaOS's own leftovers - never a save, a setting, a game, a
 * port or anything a player put there:
 *
 *   .userdata/<dev>/ports/ports.json      the old PortMaster screens' catalog
 *   .userdata/<dev>/ports/installed/      their install manifests, once their
 *                                         pictures were retired (ports/
 *                                         .img-retired, or no ports/img)
 *   .userdata/<dev>/ports/python.new      a Python unpack cut short
 *   .userdata/<dev>/ports/lib/libudev.so.1  a test copy: ChaOS ships its own
 *                                         for Weston ports, and one here was
 *                                         on every port's path
 *   .userdata/<dev>/ports/lib/X           the nine libraries of the port library
 *   .userdata/<dev>/ports/libpack.json    pack (to 2.9.2-test), its list and its
 *   .userdata/<dev>/ports/checked/        marks: the system has them all now. A
 *                                         library a player put in ports/lib
 *                                         stays, and the folder with it
 *   Roms/Ports/.chaos-*.zip               the old screens' downloads, cut short
 *   Roms/Ports/PortMaster/libs/.chaos/X   an unpacked runtime whose image
 *                                         (libs/X.squashfs) is gone, and any
 *                                         unpack cut short (X.new)
 *   ChaOS/bt-reconnect.sh                 ChaOS's own Bluetooth reconnect loop
 *                                         (2.8.0-test to 2.8.3-test): from
 *                                         2.8.4-test launch.sh runs TortOS's
 *                                         own, and nothing runs this one; an
 *                                         update only ever adds to ChaOS/, so
 *                                         it stayed on updated cards
 *
 * `root` is the card's ChaOS folder (P_ROOT), `userdata` .userdata/<dev>,
 * `roms` the card's Roms. The version done is
 * kept in userdata/cleanup; a later release adds to the list and runs again.
 * Returns how many things it removed, -1 if it had already run for
 * `version`. Logs each to stderr. */
int cleanup_run(const char *root, const char *userdata, const char *roms, const char *version);

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: what the system does for a port while it runs, and takes back when
 * it ends, however it ends (closed by force too: the launcher does it, not
 * the port's script).
 *
 * - A swap in memory, compressed (zram, LZ4): a big port that
 *   runs out of the Brick's 1 GB has the pages it uses least compressed,
 *   where the kernel would have ended it. Only while a port runs: nothing at
 *   boot, and games and the shelf are as they were.
 * - What a port left mounted: a runtime, a squashfs on a loop device
 *   (res/ports/bin/mount), would keep the card in use, and the card must be
 *   free to be put away cleanly at power off.
 *
 * Both need ChaOS's kernel from PLASTRON_REV p8 on. On one before (the
 * fallback kernel) there is no /dev/zram0 and no loop device, and nothing
 * here does anything. */
#ifndef CHAOS_PORTSYS_H
#define CHAOS_PORTSYS_H

#include <stdbool.h>
#include <stddef.h>

/* The swap on, before a port: true if it is on after. Logs to stderr. */
bool portsys_swap_on(void);
/* And off, its memory given back. */
void portsys_swap_off(void);
/* As the launcher starts: off, if one that died with a port running left it
 * on. One look at a file in memory when there is nothing to do. */
void portsys_recover(void);

/* The next loop device's mount point in /proc/mounts' text, from *at on, its
 * octal escapes turned back, into `point`: false when there are no more. */
bool portsys_loop_mount(const char *mounts, size_t *at, char *point, size_t n);
/* Unmounts them all; how many. */
int portsys_unmount_loops(void);

/* Whether this kernel mounts a runtime as it is (loop devices, and
 * squashfs's gzip, which came with them): else it is unpacked. */
bool portsys_can_mount(void);

#endif

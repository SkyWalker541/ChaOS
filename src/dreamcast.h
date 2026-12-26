/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_DREAMCAST_H
#define CHAOS_DREAMCAST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* ChaOS: Dreamcast, on Deadcast (https://github.com/tyrannotorus/
 * emulator-dreamcast-deadcast, GPL-2.0-or-later), a Flycast made for the
 * Brick's GPU: a program of its own, not a core Diatom loads. ChaOS's build of
 * it answers the lines Diatom does (its core/deadcast/launcher.cpp), so the
 * in-game menu, save slots, shortcuts and notices are the ones every console
 * has, and its own menu never opens.
 *
 * It draws with Vulkan, which TortOS's PowerVR driver (DDK 1.11) hasn't got.
 * TrimUI's (1.19) has, and is the whole system's since 2.9.6-test
 * (tools/gpu119-all.sh). Before, the driver was changed for the game and back
 * after it (res/deadcast/gpu.sh, which on one driver does nothing but note
 * the game), which is why it is run so. A driver can't be changed while a
 * program has it open, and the launcher's own hold on it (threads, mappings,
 * descriptors of a closed library) ends for certain only with the process. So:
 *
 *   the launcher writes DC_REQUEST, closes down as it does for a restart, and
 *   becomes `tortos.elf --dreamcast` (main's end): the same process to
 *   launch.sh, with nothing of the old one left;
 *   that changes the driver, runs the game beside it as Diatom's are, draws
 *   the in-game menu and the drawer without the GPU (plat_soft_begin), has
 *   Muse play on in it (DC_AFTER says what was playing, each way; Deadcast
 *   is told to be quiet: SETQUIET), changes the driver back and ends, and launch.sh starts the launcher again, as it does
 *   after any exit, which finds its place on the shelf and, in DC_AFTER, what
 *   is left to say or do. */

/* systems.cfg's core field for the shelf */
#define DC_CORE "deadcast"

/* Deadcast's socket, in Diatom's place */
#define DC_SOCKET "/tmp/chaos-deadcast.sock"

/* The game to run: its file on the shelf and its title, a line each, and
 * "menu" for one gone back into at start-up, which opens with the menu up */
#define DC_REQUEST "/tmp/chaos-dreamcast"
/* For the launcher started after it, a line each: "off" (Power Off chosen, or
 * the battery empty), "music" or "book" (Muse or Lore was playing), "say
 * <words>", a "|" where a line of it ends */
#define DC_AFTER "/tmp/chaos-dreamcast-after"

/* In the root: Deadcast, its settings and scripts, and the driver's files */
#define DC_DIR "/usr/lib/chaos-deadcast"
#define DC_GPU_DIR "/usr/lib/chaos-gpu"

/* The player's BIOS: Bios/dc_boot.bin, or Bios/DC/dc_boot.bin where other
 * firmwares keep it. `card` is the card's folder. */
static inline bool dc_bios_there(const char *card)
{
	char p[512];

	snprintf(p, sizeof p, "%s/Bios/dc_boot.bin", card);
	if (access(p, R_OK) == 0) return true;
	snprintf(p, sizeof p, "%s/Bios/DC/dc_boot.bin", card);
	return access(p, R_OK) == 0;
}

static inline bool dc_request_write(const char *path, const char *file, const char *title, bool menu)
{
	FILE *f;

	if (!file[0] || strchr(file, '\n')) return false;
	if (!(f = fopen(path, "w"))) return false;
	fprintf(f, "%s\n%.*s\n%s", file, (int)strcspn(title, "\n"), title, menu ? "menu\n" : "");
	return fclose(f) == 0;
}

/* False for none, or one that isn't whole. Taken: the file is gone after, so
 * a game that ends the launcher isn't started again by the next one */
static inline bool dc_request_take(const char *path, char *file, size_t fn, char *title, size_t tn, bool *menu)
{
	char more[16] = "";
	FILE *f = fopen(path, "r");
	bool ok;

	if (!f) return false;
	ok = fgets(file, (int)fn, f) && strchr(file, '\n') && fgets(title, (int)tn, f);
	*menu = ok && fgets(more, sizeof more, f) && !strcmp(more, "menu\n");
	fclose(f);
	unlink(path);
	if (!ok) return false;
	file[strcspn(file, "\n")] = '\0';
	title[strcspn(title, "\n")] = '\0';
	return file[0] != '\0';
}

#endif

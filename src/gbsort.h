/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_GBSORT_H
#define CHAOS_GBSORT_H

#include <stdbool.h>
#include <stddef.h>

/* ChaOS: Game Boy and Neo Geo Pocket games into the folder their cartridge is
 * for.
 *
 * Game Boy and Game Boy Color take each other's files (systems.cfg) and play
 * each on its own machine wherever it is (gamecore.h), so a game in the
 * "wrong" folder works. This tidies it: a cartridge made for the Color (its
 * header's 0x143 top bit, 0x80 or 0xC0) belongs in Game Boy Color, any other
 * in Game Boy. Only files a Game Boy shelf lists (.gb .gbc .cgb .dmg .zip),
 * and only ones whose header can be read.
 *
 * The two Neo Geo Pockets are the same: one core on two shelves, each taking
 * the other's files (systems.cfg), the cartridge deciding (gc_ngp_color: its
 * header's mode byte, with Beetle NeoPop's three overrides). Only .ngp .ngc
 * .ngpc .npc .zip .7z, and only a header that is SNK's.
 *
 * What's found is the player's to move or not: ChaOS asks once, in the
 * background after the update that brings this, after ChaOS Transfer sends
 * anything and once a week, and again whenever MENU >
 * ROM Management > Sort Mono and Color Games is chosen.
 *
 * A move takes the game's things with it. The files are here (gbs_move_files):
 * the ROM, its box art (Roms/<folder>/.media/<name>.*), its states and their
 * pictures (Saves/States/<folder>/<file>.*) and its cheats
 * (Cheats/<folder>/<name>.cht). The launcher moves what's in its databases:
 * favorites, play time (and with it Recently Played), scraped game info and
 * RomM's record of it. Saves need nothing: they are Saves/<name>.srm, one
 * folder for every console.
 *
 * The answers are kept (gbsort.cache in the userdata, by file, size and
 * date), so a second look reads only what's new. */

#define GBS_GB   "Game Boy"
#define GBS_GBC  "Game Boy Color"
#define GBS_NGP  "Neo Geo Pocket"
#define GBS_NGPC "Neo Geo Pocket Color"
#define GBS_MAX 1024

typedef struct {
	char file[256];      /* relative to Roms/<from> */
	char name[256];      /* its name on the shelf: the file less its extension */
	const char *from, *to;   /* GBS_GB and GBS_GBC, or GBS_NGP and GBS_NGPC:
	                          * these very pointers (gbs_folder) */
	bool clash;          /* <to> already has a file of that name: left alone */
} gbs_move;

/* The games in the other folder for their cartridge, up to `max`. `cache` may
 * be NULL. -1 if neither folder could be read. */
int gbs_scan(const char *roms, const char *cache, gbs_move *out, int max);

/* The files of one move. `shared` is .userdata/shared, `card` the card's
 * root. False if the ROM itself couldn't be moved (then nothing was). */
bool gbs_move_files(const char *roms, const char *shared, const char *card, const gbs_move *m);

/* Which folder a Game Boy header's flag belongs in */
const char *gbs_home(int flag);

/* One of the four folders by its name, as the pointer gbs_move holds; NULL
 * for any other */
const char *gbs_folder(const char *name);

/* Whether a folder is a Neo Geo Pocket's (else a Game Boy's) */
bool gbs_is_ngp(const char *folder);

#endif

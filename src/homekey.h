/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the Brick Pro's Home button, under its volume keys: what it does is the
 * player's (System Settings > Home Button; the maintainer's four, 2027-01-01).
 * In a Diatom game Diatom does it (SETHOME); everywhere else, main.c. */
#ifndef CHAOS_HOMEKEY_H
#define CHAOS_HOMEKEY_H

#include <string.h>

typedef enum { HK_HOME, HK_PLAYER, HK_SPEED, HK_NONE, HK_COUNT } home_key;

static const struct { const char *id, *name, *hint; } HOME_KEY[HK_COUNT] = {
	[HK_HOME]   = { "home",   "Go Home",      "To the shelves. In a game, saves it first" },
	[HK_PLAYER] = { "player", "Mini Player",  "Muse or Lore, over your game too" },
	[HK_SPEED]  = { "ff",     "Fast Forward", "In a game, as F2. Not Dreamcast or ports" },
	[HK_NONE]   = { "none",   "Nothing",      "For a button you press by accident" },
};

/* What is saved, or Go Home for none or one not known */
static inline int home_key_index(const char *id)
{
	int i;

	for (i = 0; id && i < HK_COUNT; i++) if (!strcmp(HOME_KEY[i].id, id)) return i;
	return HK_HOME;
}

#endif

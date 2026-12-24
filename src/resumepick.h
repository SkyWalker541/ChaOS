/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_RESUMEPICK_H
#define CHAOS_RESUMEPICK_H

#include <stdbool.h>
#include <stddef.h>

/* ChaOS: a game started from its save, not where it was left, when the save
 * is the newer of the two (2.9.3-test).
 *
 * A game starts from its resume state, made as it was last left, laid over
 * its .srm. A save brought from another device since - RomM's sync, Syncthing,
 * a copy onto the card - was then never seen: the game went on from the older
 * point, and a core whose states hold the save (the NES's) put the old one
 * back over it on the card.
 *
 * WHEN A SAVE IS NEWER. Diatom writes the .srm and then the state as a game
 * ends, so after any ordinary end the state is the later one. A .srm dated
 * after it came from elsewhere, unless dates lie: a card copied to another
 * without them. So what the .srm held as the game was last left is noted too
 * (rsp_note, kept in the library's db), and one with the same bytes is no
 * newer save, whatever its date.
 *
 * A game that ended without an end (the power gone) leaves its own later save
 * the newer too, and that is right: the resume is from before it. A resume that
 * couldn't be written notes nothing, for the same reason.
 *
 * SDL-free: tools/resumepick-check.c. */

#define RSP_NOTE 40

/* What the save holds, to note as a game ends; "" for none */
void rsp_note(const char *srm, char out[RSP_NOTE]);

/* True when the game should start from its save. `noted`: rsp_note's from
 * when it was last left, "" if there is none. */
bool rsp_save_newer(const char *srm, const char *state, const char *noted);

#endif

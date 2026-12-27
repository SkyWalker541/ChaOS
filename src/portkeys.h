/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Fix Double Buttons, for ports. A port set up for PortMaster's button
 * mapper (gptokeyb: the pad as a keyboard) whose game opens the pad itself as
 * well does two things for every button, and volume, which is on the pad,
 * presses some of its own (Need For Speed II SE, the maintainer, 2026-12-26).
 * On, the pad is hidden from the game (res/ports/mod_ChaOS.txt), never from
 * the mapper. Off is the port as its maker has it: some take the buttons from
 * the mapper and the sticks from the pad, on purpose. Offered where a script
 * starts the mapper with a list of keys; on by itself for a port known to need it. No SDL here,
 * for tools/menu-check.c. */
#ifndef CHAOS_PORTKEYS_H
#define CHAOS_PORTKEYS_H

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* A shell line without the comment at its end */
static inline void portkeys_uncomment(char *s)
{
	char q = 0;
	const char *was = s;

	for (; *s; s++) {
		if (q) { if (*s == q) q = 0; }
		else if (*s == '"' || *s == '\'') q = *s;
		else if (*s == '#' && s > was && (s[-1] == ' ' || s[-1] == '\t')) { *s = '\0'; return; }
	}
}

/* What a port's script says: whether it starts the mapper, and whether it is
 * one of those found to need the fix, by its folder */
static inline void portkeys_read(const char *script, bool *mapper, bool *known)
{
	static const char *const NEED[] = { "nfs2se" };
	FILE *f = fopen(script, "r");
	char *line = NULL;
	size_t room = 0;
	size_t i;
	bool mod = false;

	*mapper = *known = false;
	if (!f) return;
	while (getline(&line, &room, f) >= 0) {
		const char *p = line + strspn(line, " \t");

		if (*p == '#') continue;
		portkeys_uncomment(line);
		/* and takes ChaOS's word for how it is started (mod_ChaOS.txt):
		 * a few never read it, so nothing here could reach them */
		if (strstr(p, "mod_$")) mod = true;
		/* with a list of keys (-c): a third of PortMaster's ports start it
		 * without, only to quit by, and read the pad themselves; hidden from
		 * those, no button is left (its catalog, 2026-12-26) */
		if ((strstr(p, "$GPTOKEYB") || strstr(p, "${GPTOKEYB")) && strstr(p, " -c")) *mapper = true;
		for (i = 0; i < sizeof NEED / sizeof NEED[0]; i++) {
			const char *q = strstr(p, "/ports/");
			size_t l = strlen(NEED[i]);

			for (; q; q = strstr(q, "/ports/")) {
				q += 7;
				if (!strncmp(q, NEED[i], l) && !strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-", q[l] ? q[l] : ' '))
					*known = true;
			}
		}
	}
	free(line);
	fclose(f);
	if (!mod) *mapper = false;
	if (!*mapper) *known = false;
}

/* The words before it is turned on, a line to a row: five, with the two
 * answers under them, are all that show at once */
#define PORTKEYS_TITLE "Fix Double Buttons"
#define PORTKEYS_SAY \
	"If one press does two things, or\n" \
	"volume presses buttons in the game,\n" \
	"this makes each button do one thing.\n" \
	"If a stick or button stops working,\n" \
	"turn this off. Your saves are safe."

#endif

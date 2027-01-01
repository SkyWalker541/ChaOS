/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Muse's and Lore's Colors (Settings in both, one choice for both).
 *
 * Light and Charcoal are Classic's two, Charcoal being what Dark Mode was
 * until 2.9.7-test; the other four are the ebook reader's (readstyle.c), made
 * into whole pages: a bar, a rule and a highlight for each. The reader keeps
 * a choice of its own, "Match Muse & Lore" first. 0xRRGGBB, no SDL, for
 * tools/clcolors-check.c, which holds the words to being readable. */
#ifndef CHAOS_CLCOLORS_H
#define CHAOS_CLCOLORS_H

#include <stdbool.h>
#include <string.h>

typedef struct {
	const char *key, *label;
	bool dark;
	/* the page, its top line, rules; words, quieter words; the chosen row and
	 * its words; the read page's words not being read; the keyboard's field
	 * and its chips; gold, for what is Lore's */
	unsigned bg, bar, rule, ink, soft, hi, hi_ink, dim, field, chip, gold;
} cl_look;

#define CL_LOOKS 6
#define CL_LOOK_LIGHT 0
#define CL_LOOK_CHARCOAL 1

static const cl_look CL_LOOK_LIST[CL_LOOKS] = {
	{ "light", "Light", false, 0xF4F4F1, 0xE2E2DE, 0xBEBEB8, 0x1C1C1E, 0x6A6A68, 0x9C9EA4, 0xFFFFFF, 0x7C7C78, 0xFFFFFF, 0xD4D4CF, 0x8A5A24 },
	{ "charcoal", "Charcoal", true, 0x161619, 0x242429, 0x3C3C43, 0xECECEE, 0x9A9AA2, 0x555A66, 0xFFFFFF, 0x82828A, 0x0E0E10, 0x3C3C43, 0xD8BB8C },
	{ "night", "Night", true, 0x100C08, 0x1E1811, 0x3A3024, 0xDEC8A4, 0xA08C6C, 0x5E4A30, 0xFFF3DC, 0x827056, 0x080604, 0x3A3024, 0xD8BB8C },
	{ "dusk", "Dusk", true, 0x2B241E, 0x3A3129, 0x55493C, 0xE2D2B8, 0xB2A288, 0x6E5A44, 0xFFF6E6, 0x968670, 0x1E1914, 0x55493C, 0xE2C28E },
	{ "amber", "Amber", true, 0x0A0704, 0x1A1209, 0x3D2A14, 0xD6964E, 0xA87338, 0x5C3A14, 0xFFCF94, 0x7A5228, 0x050302, 0x3D2A14, 0xE0A058 },
	{ "sepia", "Sepia", false, 0xE9DABB, 0xDCCBA6, 0xB9A47C, 0x3A2C1C, 0x6A563A, 0x94764A, 0xFFFFFF, 0x7E6A4C, 0xF6ECD6, 0xCDB98F, 0x8A5A24 },
};

/* A saved choice's place, or -1 for none this version knows */
static inline int cl_look_index(const char *key)
{
	int i;

	for (i = 0; key && i < CL_LOOKS; i++) if (!strcmp(CL_LOOK_LIST[i].key, key)) return i;
	return -1;
}

/* What a card starts with: its Colors, or from a release before them its Dark
 * Mode. */
static inline int cl_look_saved(const char *colors, bool was_dark)
{
	int i = cl_look_index(colors);

	return i >= 0 ? i : was_dark ? CL_LOOK_CHARCOAL : CL_LOOK_LIGHT;
}

#endif

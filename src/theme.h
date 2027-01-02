/* The menus' accent color (ChaOS): the panels' border and glow, the heading's
 * rule, the systems row, ChaOS Transfer's and every other launcher menu. A
 * console's own menu keeps that console's color from systems.cfg.
 *
 * Chosen in MENU > Menu Color and kept in the device database as "menu_color",
 * by id, so a renamed or reordered list keeps everyone's choice. ChaOS, the
 * logo's orange, is the default; ChaOS Cyan and Cream are the logo's other
 * two colors. TortOS Cyan, the accent ChaOS started from, was on the list until
 * 2.9.9 and was all but ChaOS Cyan: a card that has it has that now.
 *
 * Pure, so tools/menu-check.c can link it. */
#ifndef CHAOS_THEME_H
#define CHAOS_THEME_H

#include <stdbool.h>
#include <string.h>

typedef struct {
	const char *id;      /* what is stored */
	const char *name;    /* what the row says */
	unsigned    rgb;     /* 0xRRGGBB */
	/* A color that can't be both the border and the marks inside a menu (its
	 * rule, its dots, the caret), which are drawn on a dark panel: `rgb` is
	 * then the marks', and the border is this, `edge_a` of it (0 none). All
	 * zero for the rest. Transparent is a menu with no border, the menu itself
	 * as solid as ever (the maintainer, 2026-12-25). */
	bool          own;
	unsigned      edge;
	unsigned char edge_a;
} menu_color;

static const menu_color MENU_COLORS[] = {
	{ .id = "chaos",       .name = "ChaOS Orange", .rgb = 0xFF7A2Fu },
	{ .id = "cyan",        .name = "ChaOS Cyan",   .rgb = 0x39C5D6u },
	{ .id = "cream",       .name = "Cream",        .rgb = 0xF4EAD5u },
	{ .id = "red",         .name = "Red",          .rgb = 0xFF4F5Au },
	{ .id = "coral",       .name = "Coral",        .rgb = 0xFF8A73u },
	{ .id = "copper",      .name = "Copper",       .rgb = 0xD08A5Au },
	{ .id = "gold",        .name = "Gold",         .rgb = 0xFFC23Du },
	{ .id = "yellow",      .name = "Yellow",       .rgb = 0xFFE94Au },
	{ .id = "lime",        .name = "Lime",         .rgb = 0x9BE15Du },
	{ .id = "green",       .name = "Green",        .rgb = 0x3CC46Au },
	{ .id = "mint",        .name = "Mint",         .rgb = 0x8FF0C4u },
	{ .id = "teal",        .name = "Teal",         .rgb = 0x1FA99Bu },
	{ .id = "blue",        .name = "Blue",         .rgb = 0x5B8CFFu },
	{ .id = "indigo",      .name = "Indigo",       .rgb = 0x6A5CFFu },
	{ .id = "purple",      .name = "Purple",       .rgb = 0xA98BFFu },
	{ .id = "magenta",     .name = "Magenta",      .rgb = 0xF04BE0u },
	{ .id = "pink",        .name = "Pink",         .rgb = 0xFF6FB5u },
	{ .id = "white",       .name = "White",        .rgb = 0xFFFFFFu },
	{ .id = "silver",      .name = "Silver",       .rgb = 0xA9B0BDu },
	{ .id = "black",       .name = "Black",        .rgb = 0x8A909Cu, .own = true, .edge = 0x000000u,
	  .edge_a = 255 },
	{ .id = "transparent", .name = "Transparent",  .rgb = 0xC4C9D4u, .own = true, .edge = 0x000000u,
	  .edge_a = 0 },
};
#define MENU_COLOR_COUNT ((int)(sizeof MENU_COLORS / sizeof MENU_COLORS[0]))

/* The color stored as `id`, or ChaOS Orange for none or one not known. */
static inline int menu_color_index(const char *id)
{
	int i;

	if (id && !strcmp(id, "tortos")) id = "cyan";      /* (no longer on the list) */
	for (i = 0; id && i < MENU_COLOR_COUNT; i++) {
		const char *a = MENU_COLORS[i].id, *b = id;
		while (*a && *a == *b) { a++; b++; }
		if (!*a && !*b) return i;
	}
	return 0;
}

/* The next or previous color, going round. */
static inline int menu_color_step(int i, int d)
{
	return ((i + d) % MENU_COLOR_COUNT + MENU_COLOR_COUNT) % MENU_COLOR_COUNT;
}

#endif

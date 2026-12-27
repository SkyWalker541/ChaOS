/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_LBOX_H
#define CHAOS_LBOX_H

#include <stdbool.h>
#include <stddef.h>

/* ChaOS: box art from the LaunchBox Games Database (gamesdb.launchbox-app.com),
 * to search and pick by hand. Aquilus's suggestion, 2026-11-19: it has covers
 * for romhacks and homebrew that libretro's No-Intro-named thumbnails never
 * will, and needs no account.
 *
 * It has no API, so this reads the two web pages a person would use, as
 * served (no script runs on them):
 *
 *   /games/results/<words>?searchText=<words>
 *       a card per game: <a href="/games/details/<id>-slug"> ... <h3>title</h3>
 *       <p>platform</p>
 *   /games/images/<id>
 *       a tile per picture: <a href="https://images.launchbox-app.com/<guid>.png"
 *       data-title="<game> - Box - Front Image (North America)"> ...
 *       <img src="<thumbnail>">
 *
 * Read 2026-11-19. If LaunchBox changes its pages these find nothing, and the
 * screen says nothing was found rather than anything worse. The parsers are
 * separate from the fetching so tools/lbox-check can hold them to the pages
 * as they were. */

#define LBOX_STR 160

typedef struct {
	int  id;
	char title[LBOX_STR];
	char platform[64];
} lbox_game;

typedef struct {
	char kind[64];       /* "Box - Front", "Screenshot - Game Title", ... */
	char region[48];     /* "North America", "" when none */
	char url[256];       /* the picture */
	char thumb[256];     /* a smaller one, "" when none */
} lbox_image;

/* The games a search page lists, in its order, at most `max`. */
int lbox_parse_results(const char *html, lbox_game *out, int max);

/* A game's pictures that can be a cover, best first: box fronts (the region
 * `prefer` first, if given), then 3D boxes, cartridges, title screens. */
int lbox_parse_images(const char *html, lbox_image *out, int max, const char *prefer);

/* LaunchBox's name for a console, from ChaOS's tag ("gba"), or NULL. */
const char *lbox_platform(const char *tag);

/* A LaunchBox console's name short enough to sit beside a game's title: "PS1",
 * "SNES", "GBA". One not listed keeps its name without its maker's, cut to
 * fit LBOX_SHORT. An unlisted one's answer holds until 64 more are asked for:
 * a list is at most LB_GAMES (main.c). */
#define LBOX_SHORT 16
const char *lbox_short(const char *platform);

/* The words to ask LaunchBox for, best first, at most LBOX_TRIES: as typed;
 * then with a file name's stand-ins undone, "X, The - Y" as "The X: Y" (a
 * colon can't be in a file name, so cards have " - " for it, and LaunchBox
 * finds "RayCrisis: Series Termination" but not "RayCrisis - Series
 * Termination": a tester, 2026-12-23); then the title before the " - "
 * alone. How many there are. */
#define LBOX_TRIES 3
int lbox_words(const char *typed, char out[LBOX_TRIES][LBOX_STR]);

/* Whether two titles are the same but for case, punctuation and where "The"
 * is. */
bool lbox_same_title(const char *a, const char *b);

/* Fetching: blocking, a few seconds at most a page. -1 when the site can't be
 * reached, else how many were found. The search puts the console's own games
 * first when `tag` names one, and in each those of the very title typed. Both
 * the words as typed and with the colon are always asked for, and what they
 * find listed together, none twice: two games can differ by that alone (the
 * maintainer, 2026-12-23). The title alone is asked for only when nothing at
 * all was found. */
/* Who fetches a page for these two on this thread's behalf, from malloc, or
 * NULL for the plain way; the launcher's reads the buttons meanwhile, and
 * answers NULL to stop. Set just before, and back to NULL after. */
void  lbox_fetch_by(char *(*fn)(const char *url, int secs_most));
char *lbox_page(const char *path);      /* a page it put in a file, as they want it */
int lbox_search(const char *words, const char *tag, lbox_game *out, int max);
int lbox_images(int id, const char *tag, lbox_image *out, int max);

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: a line of text in any language.
 *
 * The menu's face, Josefin Sans, has Western and Vietnamese letters and no
 * others, and SDL_ttf draws a string in one face: what that face lacks is
 * left blank. A song named Місто drew as "М сто", a Japanese one as nothing
 * (testers, 2.9.2-test). Here a line the face can't draw whole is put
 * together from pieces: its own letters in the menu's face, as ever, and the
 * rest in Noto Sans (res/fonts/names), joined and ordered as its script asks
 * (Arabic, Hebrew, Hindi, Thai), by HarfBuzz and FriBidi.
 *
 * A line the face has every letter of never comes here (ui.c), and nothing
 * here is opened until one does. With the fonts or the libraries not there
 * (an older system), names_* say no and ui.c draws as it used to. */
#ifndef CHAOS_NAMES_H
#define CHAOS_NAMES_H
#include <SDL.h>
#include <SDL_ttf.h>
#include <stdbool.h>

/* The faces of the theme's own to try first, in order: the one asked for,
 * then its stand-ins. The size of Noto's letters goes by the first's. */
#define NAMES_FACES 3
typedef struct { TTF_Font *f[NAMES_FACES]; int n; } names_faces;

/* The line's width in pixels, or -1 for "can't" */
int names_width(const names_faces *fs, const char *s);
/* The line, as TTF_RenderUTF8_Blended's, or NULL for "can't". Its top belongs
 * *dy below where the first face's own line would start: less than nothing
 * for letters taller than that face's. */
SDL_Surface *names_render(const names_faces *fs, const char *s, SDL_Color col, int *dy);
/* Does the line read from the right? */
bool names_rtl(const char *s);
/* Fonts are about to be closed: forget the lines laid out in them */
void names_forget(void);
/* Everything closed */
void names_quit(void);

#endif

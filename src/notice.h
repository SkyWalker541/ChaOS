/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TORTOS_NOTICE_H
#define TORTOS_NOTICE_H

#include <SDL.h>
#include <stdbool.h>

/* A line of text, rendered to the file Diatom composites over a running game.
 *
 * This exists because the display has exactly one owner at a time. While a
 * game runs, that is Diatom, and this process must not present - so it cannot
 * put anything on screen itself. Diatom can, and already does for the volume
 * bar, but it has no font and is not getting one. So the text is rendered
 * here, to pixels, and carried over.
 *
 * Safe to call mid-game: rendering to a surface touches no display. Only
 * SDL_RenderPresent would, and nothing here presents.
 *
 * Its own file rather than part of cheevos.c because that one is deliberately
 * SDL-free - `make check-cheevos` links it with no SDL at all, and the parsing
 * and filtering it checks should not need a window to be tested.
 */

/* Writes `path` in Diatom's overlay format: "DTOV", uint16 w, uint16 h, then
 * w*h BGRA rows. False if there is no font or the file cannot be written. */
bool notice_render(const char *heading, const char *body, const char *path);

/* ChaOS: the same with a picture at its left, from the BMP or PNG at `bmp`
 * (a save slot's frame); none, or one that won't load, gives notice_render's */
bool notice_render_pic(const char *heading, const char *body, const char *bmp,
                       const char *path);

/* ChaOS: the same picture for the launcher's own screens, so a popup there is
 * the one a game has; NULL without a font. The caller's to destroy. */
/* And as pixels, w x h of straight-alpha BGRA, malloc'd; NULL without a font */
unsigned char *notice_pixels(const char *heading, const char *body, int *w, int *h);

SDL_Texture *notice_texture(SDL_Renderer *r, const char *heading, const char *body);

/* ChaOS: what a popup shown over a running game goes through last, w x h of
 * straight-alpha BGRA (UI CRT Filter); not notice_texture's, which the launcher's
 * own screens show, under the filter over all of them. NULL: nothing */
extern void (*notice_over)(unsigned char *px, int w, int h);

/* ChaOS: the border's color, the menus' accent (0xRRGGBB). */
void notice_set_accent(unsigned rgb, int a);   /* and how much of it, 0 to 255 */

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_WALLPAPER_H
#define CHAOS_WALLPAPER_H

/* ChaOS: Appearance > Wallpaper, a picture of the player's own behind the
 * home shelf, in any theme: one of ChaOS's, or from Wallpapers/ on the card; and Appearance > Glow,
 * how strong the light behind the cards is.
 *
 * No SDL here: tools/wallpaper-check.c links it. */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define WALL_DIR  "Wallpapers"
#define WALL_MAX  300           /* listed; more are left unlisted */
#define WALL_NAME 256
/* A picture of more than this isn't opened: a Brick has 1 GB for everything.
 * Opened, one takes three or four bytes a pixel (a 48 megapixel phone's, 150 to
 * 190 MB for a moment), and a progressive JPEG up to nine, all of it at once. */
#define WALL_MOST_PIXELS      (50LL * 1000 * 1000)
#define WALL_MOST_PROGRESSIVE (17LL * 1000 * 1000)
#define WALL_HEAD (1024 * 1024)      /* what wall_peek is given: past EXIF, its thumbnail, and color profiles */

/* The pictures' file names (.png, .jpg, .jpeg), A to Z whatever their case.
 * Returns how many; 0 for none or no folder. */
int wall_list(const char *dir, char (*names)[WALL_NAME], int max);

/* ChaOS's own, drawn by tools/make-wallpapers.py into res/wallpapers, each to
 * go with a theme (its id, as it is kept): known by this before their name,
 * which no file of the player's can have */
#define WALL_OURS "chaos/"
typedef struct { const char *file, *theme; } wall_own;
#define WALLS_OURS 18
extern const wall_own WALLS[WALLS_OURS];
/* The theme's id, or NULL for one of the player's */
const char *wall_theme(const char *name);

/* A name as the menus say it: less its extension */
void wall_label(const char *name, char *out, size_t n);

/* A file's size in pixels and which way up it is (1 to 8, as EXIF counts; 1 is
 * as it is), and whether a JPEG is progressive, read from its first bytes. False for one that is neither a PNG
 * nor a JPEG. */
bool wall_peek(const unsigned char *b, size_t n, int *w, int *h, int *turn, bool *progressive);

/* The middle of a w by h picture, as large as it can be in the shape of W by H */
void wall_crop(int w, int h, int W, int H, int *x, int *y, int *cw, int *ch);

/* One row of the picture as 0xAARRGGBB, `w` of them; valid until the next */
typedef const uint32_t *(*wall_row)(void *ctx, int y);

/* The picture of w by h made into W by H at `out`: turned the right way up,
 * its middle filling it, averaged down or smoothed up, and what is see-through
 * on `ground`. With `shade`, for a player's own, it darkens toward the top and
 * bottom, where the shelf's words are; ChaOS's are drawn for them. False without the memory for it. */
bool wall_make(wall_row row, void *ctx, int w, int h, int turn, uint32_t ground,
               uint32_t *out, int W, int H, bool shade);

/* How light row y of H is kept, of 256 */
int wall_shade(int y, int H);

/* Glow's steps of ten, and the wallpaper's Brightness', going round: 0 to 100, and 10 to 100 */
int glow_step(int v, int d);
int wall_bright_step(int v, int d);

#endif

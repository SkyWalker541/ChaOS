/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: a picture read from a file on a thread of its own, made no larger
 * than it is drawn, for a screen that goes on answering the buttons.
 *
 * Why (the maintainer, 2026-12-26): browsing LaunchBox's covers froze ChaOS.
 * The originals run to 3000 pixels a side and more, and the picker read them,
 * whole, in the loop that reads the buttons; then gave the GPU a texture that
 * size, which it can refuse, and the picker said "Loading..." for good.
 *
 * One at a time. Called from the main thread alone. */
#ifndef CHAOS_PICLOAD_H
#define CHAOS_PICLOAD_H

#include <SDL.h>
#include <stdbool.h>

/* A PNG or JPEG of more pixels than this isn't read: 24 million take about
 * 200 MB on the way, more for a rare kind */
#define PICLOAD_MOST 24000000L

/* Start reading `path`, to come back at most `max_px` a side. `ours`: the file
 * is a download of ours, and a larger picture is written back over it at the
 * new size, so the next reading of it is quick. False while another is being
 * read, an abandoned one too: ask again. */
bool picload_start(const char *path, int max_px, bool ours);

/* 0 still reading; 1 here, *out the caller's to free; -1 it couldn't be read,
 * or nothing was asked for. */
int picload_poll(SDL_Surface **out);

/* The one being read isn't wanted: it finishes by itself, and its file goes
 * if it is ours. Never waits. */
void picload_abandon(void);

/* Before a game, which nothing runs beside, and before IMG_Quit: waits for
 * the one in hand. */
void picload_stop(void);

/* A PNG's or JPEG's size from its first bytes; false for anything else. */
bool picload_size(const char *path, long *w, long *h);

#endif

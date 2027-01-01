/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the drawer, Muse and Lore over a paused game, slid down from the top
 * (the maintainer, 2026-12-25). MENU + F1 opens it and closes it; from 2.9.4 to
 * 2.9.6-test the slider switch did, which is mute again (2026-12-31).
 *
 * What is here needs no screen, so tools/drawer-check.c can try it: the picture
 * behind it, blurred, and the two mixed. The drawing is in src/main.c (mini_*). */
#ifndef CHAOS_DRAWER_H
#define CHAOS_DRAWER_H

#include <stdbool.h>
#include <stdint.h>

/* A picture, 32 bits a pixel, made `div` times smaller, blurred and darkened to
 * `keep`/256 of its light, into `out` (w/div by h/div, 32 bits, opaque). False
 * when there isn't the memory. */
bool drawer_blur(const void *px, int pitch, int w, int h, int div, int radius, int keep, uint32_t *out);

/* `t`/256 of the way from `a` to `b`, two opaque pictures of w by h with no gaps
 * between their rows, into `out`, but for the pixels [x0, x1) of the rows
 * [y0, y1), which something opaque goes over. For Dreamcast's drawer, which
 * the CPU draws alone: SDL's own way took several times as long. */
void drawer_between(uint32_t *out, int pitch, const uint32_t *a, const uint32_t *b, int w, int h, int t,
                    int x0, int y0, int x1, int y1);

/* A see-through page, its colors with their clearness in them already, over
 * `ground`, into `out`: w by h, each with its own pitch in bytes. */
void drawer_over(uint32_t *out, int opitch, const uint32_t *page, int ppitch, const uint32_t *ground, int gpitch,
                 int w, int h);

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the drawer, Muse and Lore over a paused game, which the slider switch
 * slides down from the top (the maintainer, 2026-12-25).
 *
 * Down opens it and up closes it, and nothing else does: where the switch is
 * says whether the drawer is there, always, so the two are never at odds (his
 * word, 2026-12-25). A game started, or come back to at power on, with the
 * switch down opens it over the game, paused.
 *
 * What is here needs no screen, so tools/drawer-check.c can try it: when it
 * opens, the picture behind it blurred, and mute's two keys. The drawing is in
 * src/main.c (mini_*). */
#ifndef CHAOS_DRAWER_H
#define CHAOS_DRAWER_H

#include <stdbool.h>
#include <stdint.h>

typedef struct { bool wait_up; } drawer_slider;

/* True when the drawer should be open */
bool drawer_slider_step(drawer_slider *s, bool down);
/* It couldn't be: not asked again until the switch has been up, or the game
 * would stop and go on for as long as it is down */
void drawer_slider_failed(drawer_slider *s);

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

/* Mute's keys while a game runs, which has them for the level: Volume Up and
 * Down together turn mute over, and one alone, let go of, brings the sound
 * back. With MENU held they are brightness and neither. */
enum { MUTEK_UP, MUTEK_DOWN, MUTEK_MENU };
enum { MUTEK_NONE, MUTEK_TURN, MUTEK_OFF };
typedef struct { bool up, dn, menu, alone; } mute_keys;
int mute_key(mute_keys *k, int key, bool down, bool muted);

#endif

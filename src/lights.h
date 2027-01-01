/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the Brick's lights, as the player has them (System Settings > Lights).
 *
 * What is chosen, and what that asks of the lights now: in the menus or a game,
 * charging, low on battery. The asking is a few lines of text handed to the
 * kernel module (dist/brick/plastron/source/brick-leds.c), which does the rest
 * by itself, so nothing of the launcher's runs while a game does. No SDL and
 * no device in here: tools/lights-check.c has all of it. */
#ifndef CHAOS_LIGHTS_H
#define CHAOS_LIGHTS_H

#include <stdbool.h>
#include <stddef.h>

#include "lightfx.h"

typedef struct {
	unsigned char effect, speed, bright;      /* LFX_*, 1 to 10, 5 to 100 (%) */
	unsigned a, b;
} lights_zone;

enum { LIGHTS_FROM_STYLE, LIGHTS_FROM_MENU, LIGHTS_FROM_CONSOLE, LIGHTS_FROM_COUNT };
enum { LIGHTS_GAME_SAME, LIGHTS_GAME_DIM, LIGHTS_GAME_OFF, LIGHTS_GAME_COUNT };
enum { LIGHTS_CHARGE_NO, LIGHTS_CHARGE_BAR, LIGHTS_CHARGE_ALL, LIGHTS_CHARGE_COUNT };

typedef struct {
	bool on;
	int  style;                       /* into LIGHTS_STYLE; LIGHTS_OWN for the player's own */
	int  bright;                      /* 5 to 100, of all of them */
	int  from;                        /* whose colors */
	int  games;
	int  charge;
	bool low, cheevo;
	lights_zone own[LFX_ZONES];
} lights_cfg;

/* What is going on, which the launcher knows */
typedef struct {
	bool     game;                    /* a game, a port or Dreamcast is being played */
	bool     charging, full;
	int      pct;                     /* the battery, -1 for not known */
	unsigned menu, console;           /* the Menu Color, the shelf's or the game's console's */
} lights_now;

typedef struct { const char *id, *name, *hint; lights_zone z[LFX_ZONES]; } lights_style;
extern const lights_style LIGHTS_STYLE[];
extern const int LIGHTS_STYLES;
#define LIGHTS_OWN (-1)

/* The colors to pick from: LIGHTS_COLS across, by color, and down from pale to
 * deep, white and the warm whites first */
#define LIGHTS_COLS 12
#define LIGHTS_ROWS 5
unsigned lights_color(int row, int col);

const char *lights_effect_name(int e);
const char *lights_effect_hint(int e);
/* The effects a part of the device is offered, in order, into `out`; how many */
int  lights_effects(int zone, bool pro, int out[LFX_EFFECTS]);
bool lights_two_colors(int e);        /* whether the second color does anything */
bool lights_one_color(int e);         /* and the first */
bool lights_has_speed(int e);
/* A part's name on this device, NULL where it has none */
const char *lights_zone_name(int zone, bool pro);

void lights_defaults(lights_cfg *c);
/* What a part is set to: the style's or the player's own */
const lights_zone *lights_zone_of(const lights_cfg *c, int zone);
/* A change to one part, or with `zone` LFX_ZONES to every one (the color,
 * effect and so on that `z` has): a style becomes the player's own first, with
 * the rest of it as it was. An effect a part doesn't have isn't given to it. */
void lights_set_zone(lights_cfg *c, int zone, const lights_zone *z, bool pro);

/* One part as it is kept ("effect aaaaaa bbbbbb speed bright"), and back: false
 * for anything that isn't one, `z` untouched */
int  lights_zone_write(const lights_zone *z, char *out, size_t n);
bool lights_zone_read(const char *s, lights_zone *z);

/* What every part is to do now */
void lights_scene(const lights_cfg *c, const lights_now *now, bool pro, lfx_set out[LFX_ZONES]);
/* and for a moment, for an achievement: how long, in ms; 0 for not at all */
int  lights_cheer(const lights_cfg *c, const lights_now *now, bool pro, lfx_set out[LFX_ZONES]);
/* A scene as the module reads it */
int  lights_text(const lfx_set s[LFX_ZONES], char *out, size_t n);

/* Hue 0 to 359, the other two 0 to 100, and a color */
unsigned lights_hsv(int h, int s, int v);
void     lights_to_hsv(unsigned rgb, int *h, int *s, int *v);

#endif

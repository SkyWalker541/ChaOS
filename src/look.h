/* How a console's games look (ChaOS): its shader and its settings, and the
 * overlay drawn over it.
 *
 * Pure: no SDL, no database, no files except look_write_cfg. The menus that
 * show these settings and main.c, which keeps them, both go through here, and
 * tools/menu-check.c links it to hold the rows to what they should say.
 *
 * Each console has a shader made for it, drawn by Diatom (ChaOS-diatom,
 * shaders/), and a console no shader suits has none and shows none:
 *
 *   Game Boy, Game Boy Color, Game Boy Advance   PT SkyWalker541 (MIT, by
 *                                                SkyWalker541)
 *   NES, SNES, Genesis, Master System,           crt-lottes-fast (Timothy
 *   TurboGrafx-16                                Lottes, public domain), or
 *                                                the lighter Scanlines
 *                                                (RiskyJumps, public domain):
 *                                                the Style row
 *   Game Gear, Neo Geo Pocket (Color)            lcd3x (Gigaherz, public
 *                                                domain)
 *
 * and, since 2026-12-26, others for the same kind of screen, on the Style row
 * (look.c's CRT_STYLES, PT_STYLES and LCD_STYLES): Soft CRT and Bright CRT,
 * ChaOS's own, and Smooth for a television; lcd3x, LCD Grid (it without its
 * stripes), Dot and Reflective LCD (ChaOS's own) for a handheld's LCD; Sharp Pixels, which is no effect but
 * even pixels at any size, for both. The one above is where each starts.
 *
 * This file only names their settings: the table below is each shader's own
 * parameter list, with the GLSL names Diatom reads, its defaults and ranges,
 * in its order. What the launcher adds is grouping, words for the values, and
 * which rows matter when.
 */
#ifndef TORTOS_LOOK_H
#define TORTOS_LOOK_H

#include <stdbool.h>
#include <stddef.h>

/* The consoles with a shader, by systems.cfg tag. Any other console has no
 * shader, and its menus show none. */
typedef enum {
	LOOK_NONE, LOOK_GB, LOOK_GBC, LOOK_GBA,
	LOOK_NES, LOOK_SMS, LOOK_MD, LOOK_PCE, LOOK_SFC,
	LOOK_GG, LOOK_NGP, LOOK_NGPC, LOOK_PS,
	LOOK_CONSOLES
} look_console;

look_console look_console_of(const char *tag);
const char  *look_console_name(look_console c);   /* "gb", for Diatom */

/* The shaders. LS_PT is 0 so that the table's PT rows need not say so. */
typedef enum { LS_PT, LS_CRT, LS_LCD, LS_SOFT, LS_BRIGHT, LS_SMOOTH, LS_GRID, LS_DOT,
               LS_SHARP, LS_REFLECT, LS_NONE } look_shader;

look_shader  look_shader_of(look_console c);
/* ChaOS: a console's look too heavy for Auto's clocks, so a game left on
 * Auto runs at Performance with it (cpumode.h, cpumode_with_look): only
 * crt-lottes-fast on the PlayStation, on, for now. What broke: a PlayStation
 * game flashed half-drawn frames with it at Auto (Colin McRae Rally 2.0 at
 * 640x512, 20-24 ms of a 20 ms frame, PCSX's GPU thread and the shader's
 * three on the same four cores); at Performance or Max it didn't (the
 * maintainer's Brick Pro, 2026-12-10). Another console joins only once a
 * log shows its shader too slow at Auto. */
const char  *look_shader_name(look_shader s);     /* "PT SkyWalker541" */

/* Every shader's parameters, each shader's in its own order: PT's, then
 * crt-lottes-fast's, then lcd3x's. */
typedef enum {
	LP_GAME_SYSTEM, LP_WHITE_LEVEL, LP_TRANSPARENT_PIXELS, LP_TRANSPARENCY,
	LP_MIN_WHITE_TRANSPARENCY, LP_BACKING_COLOR, LP_BACKING_STRENGTH,
	LP_GLARE_AND_SHEEN, LP_GLARE_STRENGTH, LP_GLARE_SPREAD, LP_SHEEN_STRENGTH,
	LP_SHEEN_DENSITY, LP_SHEEN_HUE, LP_SHEEN_RIPPLE, LP_SHEEN_RIPPLE_SIZE,
	LP_LIGHT_X, LP_LIGHT_Y, LP_LIGHT_DRIFT, LP_DARKEN, LP_PIXEL_EFFECT,
	LP_GAP_COLOR, LP_GRID_WIDTH, LP_GRID_OPACITY, LP_DOT_SIZE, LP_DOT_SOFTNESS,
	LP_DOT_GAP_OPACITY, LP_DOT_MIN_BRIGHTNESS, LP_SHADOW_OPACITY,
	LP_SHADOW_DISTANCE, LP_SHADOW_DIRECTION, LP_BEZEL_SHADOW,
	/* crt-lottes-fast */
	LP_CRT_MASK, LP_CRT_MASK_INTENSITY, LP_CRT_SCANLINE_THINNESS, LP_CRT_SCAN_BLUR,
	LP_CRT_CURVATURE, LP_CRT_TRINITRON, LP_CRT_CORNER, LP_CRT_GAMMA,
	/* lcd3x */
	LP_LCD_SCANLINES, LP_LCD_STRIPES,
	/* a CRT console's Style, by its place in CRT_STYLES: crt-lottes-fast (0),
	 * Scanlines (1)..., and the Scanlines' own (res-independent-scanlines.glsl) */
	LP_CRT_STYLE, LP_SCAN_AMP, LP_SCAN_LINES_BLACK,
	/* a Game Boy console's Style: PT SkyWalker541 (0), lcd3x (1), whose
	 * own settings are lcd3x's above, and on */
	LP_PT_STYLE,
	/* an lcd3x console's: lcd3x (0) and on */
	LP_LCD_STYLE,
	/* Soft CRT, Bright CRT, LCD Grid and Dot */
	LP_SOFT_BRIGHT, LP_SOFT_LINES, LP_SOFT_GLOW, LP_SOFT_MASK, LP_SOFT_BLUR,
	LP_BRIGHT_BRIGHT, LP_BRIGHT_LINES, LP_BRIGHT_GLOW, LP_BRIGHT_MASK, LP_BRIGHT_BLUR,
	LP_GRID_ROWS, LP_GRID_COLS,
	LP_DOT_GAMMA, LP_DOT_BLEND,
	/* Reflective LCD */
	LP_RF_SCREEN, LP_RF_SHADOW, LP_RF_OFFSET, LP_RF_DIRECTION, LP_RF_GRID, LP_RF_CONTRAST, LP_RF_SPARKLE,
	LP_COUNT
} look_param;

/* PT's settings are grouped into pages, after Game System, which is on the
 * shader's own page because it decides most of the rest. The other shaders
 * have few enough to sit on their own page (LG_PAGE). */
typedef enum { LG_SCREEN, LG_PIXELS, LG_SHADOWS, LG_LIGHT, LG_COUNT,
               LG_PAGE = LG_COUNT } look_group;

typedef struct {
	const char *name;    /* the GLSL name, which is what Diatom reads */
	const char *label;   /* the row's label */
	float def, min, max, step;
	look_group group;
	int fmt;             /* how the value reads: see look.c */
	const char *const *words;   /* for a value that is a choice, its names */
	look_shader shader;  /* whose it is */
} look_param_info;

extern const look_param_info look_params[LP_COUNT];
const char *look_group_label(look_group g);

/* One console's settings. */
typedef struct {
	bool  on;
	float v[LP_COUNT];
	/* Not kept: whether the console's Display Mode may draw at a size that
	 * is no whole-number scale (Aspect, Stretch). Until 2026-12-19 PT was
	 * drawn only at Integer and lcd3x stood in for it there; Diatom 0.9.32
	 * draws PT's Grid and LCD Dot at any scale, so nothing chooses by this
	 * now. The launcher keeps it true (main.c, look_size_sync). */
	bool  any_size;
} look_settings;

/* What a console starts from, and what Reset puts back: on, and for PT the
 * shader README's recommended Game system and Backing color for it, for
 * crt-lottes-fast a flat screen (ChaOS-diatom's shading.c says why), the rest
 * the shader's own defaults. */
void look_recommended(look_console c, look_settings *out);
/* ChaOS: see look_shader_of's note above */
bool look_heavy(look_console c, const look_settings *s);

/* One step left (-1) or right (+1), `mult` steps at a time while held, kept
 * in range and on the step's grid. A choice wraps; a number stops at its
 * ends. Returns whether the value changed. */
bool look_step(look_settings *s, look_param p, int dir, int mult);

/* The value as the row shows it: "Grid", "35%", "Off", "1.5". */
void look_format(const look_settings *s, look_param p, char *out, size_t n);

/* What the row does, for the menu's hint footer: a line, plain words. Some
 * say what the value chosen means (Game System's Game Boy covers the DMG and
 * the Pocket; which Backing Color suits which console). Never NULL. */
const char *look_param_hint(const look_settings *s, look_param p);
const char *look_group_hint(look_group g);

/* Does the row matter with the settings as they are? A Grid's line width with
 * LCD Dot chosen does not, and is not shown. */
bool look_param_shown(const look_settings *s, look_param p);

/* A group's rows that are shown, in order, of shader sh's parameters (for
 * LG_PAGE, the rows on its own page). Returns how many. */
int look_group_rows(const look_settings *s, look_shader sh, look_group g, look_param *out);
/* and all that this Style has there, with those that wait on another (look_param_shown
 * false), so that a page keeps its rows as they are changed */
int look_group_all(const look_settings *s, look_shader sh, look_group g, look_param *out);

/* The Style row's parameter for a console: which of its shaders draws it.
 * LP_COUNT for a console with none. */
look_param look_style_param(look_console c);

/* The shader's name as the Style row shows it */
const char *look_style_name(look_console c, const look_settings *s);

/* The shader a console's games are drawn with as set: its Style's. (Scanlines
 * is LS_CRT too, its settings beside crt-lottes-fast's.) */
look_shader look_active_shader(look_console c, const look_settings *s);

/* Is p one of the console's settings, kept for it: its Style, and those of
 * every shader its Style may be? */
bool look_param_kept(look_console c, look_param p);

/* Is p an Off/On choice, drawn as a switch (menu.h, toggle)? */
bool look_param_is_switch(look_param p);

/* The file Diatom's SETSHADER reads: console, enabled, the style for a CRT
 * console, every parameter of the shader in use. Returns false when it could
 * not be written. */
bool look_write_cfg(const char *path, look_console c, const look_settings *s);

/* A stored value back into the settings, by GLSL name. False for a name the
 * table does not have, which a newer or older launcher may have left. */
bool look_set_named(look_settings *s, const char *name, float v);

/* The overlay's row text from its file name: "Clean Frame" for
 * "Clean Frame.png". */
void look_overlay_label(const char *file, char *out, size_t n);

/* ChaOS: the overlays Electrical_Ride7461 drew each for a screen of its own,
 * which Reflective LCD draws: the two are made as one picture, so choosing the
 * overlay brings its screen (the maintainer, 2026-12-31: what must go together
 * goes together, and may be mixed after). look_overlay_screen is that screen
 * (LP_RF_SCREEN's value) for an overlay's file, or -1 for any other overlay;
 * look_pair puts it on, false for a console without Reflective LCD; and
 * look_is_pair says whether it is on, as it was put. */
int  look_overlay_screen(const char *file);
bool look_pair(look_console c, look_settings *s, int screen);
bool look_is_pair(look_console c, const look_settings *s, int screen);

#endif

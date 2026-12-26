/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Control Center, the panel the slider switch slides down from the top
 * (the maintainer, 2026-12-25; "Drawer", the one of three looks he chose).
 *
 * Down opens it and up closes it: the switch is the panel's place, not a
 * button. So it opens only where the screen under it can wait, and when the
 * switch is already down as the launcher starts, or B has closed the panel,
 * it stays shut until the switch has been up again.
 *
 * What is here is the part that needs no screen, so tools/ccenter-check.c can
 * try it: when it opens, and where the d-pad goes. The drawing and what the
 * buttons do are in src/main.c (cc_run). */
#ifndef CHAOS_CCENTER_H
#define CHAOS_CCENTER_H

#include <stdbool.h>

typedef struct { bool wait_up; } cc_slider;

/* As the launcher starts, with the switch where it is */
void cc_slider_begin(cc_slider *s, bool down);
/* True when the panel should open now. `can`: this screen lets it. One that
 * doesn't leaves the switch waiting, and the next that does opens it. */
bool cc_slider_step(cc_slider *s, bool down, bool can);
/* Closed with the switch still down (B, a button that goes elsewhere) */
void cc_slider_shut(cc_slider *s);

/* The round buttons, left to right */
typedef enum {
	CC_WIFI, CC_BT, CC_PHONES, CC_PLANE, CC_DND, CC_MUTE, CC_WHISPER,
	CC_DARK, CC_SYNC, CC_XFER, CC_LOCK, CC_BUTTONS
} cc_button;

/* Up and Down go between these; Left and Right act in them: choose on the
 * music and the buttons, change the two bars */
typedef enum { CC_ROW_MUSIC, CC_ROW_BRIGHT, CC_ROW_VOLUME, CC_ROW_BUTTONS, CC_ROWS } cc_row;

typedef struct {
	int row;
	int button;           /* cc_button: kept while another row is on */
	int music;            /* 0 back, 1 play or pause, 2 on */
} cc_focus;

/* Up (-1) or Down (+1). `music`: something is loaded, so its row is there. */
void cc_focus_row(cc_focus *f, int d, bool music);
/* Left (-1) or Right (+1) on a row that chooses; the ends stay the ends */
void cc_focus_side(cc_focus *f, int d);

/* Airplane Mode: what was on when it came on, to be put back */
#define CC_AIR_ON   1
#define CC_AIR_WIFI 2
#define CC_AIR_BT   4
int  cc_air_begin(bool wifi, bool bt);
/* Whether it still is: either radio turned on elsewhere ends it */
bool cc_air_still(int air, bool wifi, bool bt);

/* Mute's keys while a game runs, which has them for the level: Volume Up and
 * Down together turn mute over, and one alone, let go of, brings the sound
 * back. With MENU held they are brightness and neither. */
enum { CC_KEY_UP, CC_KEY_DOWN, CC_KEY_MENU };
enum { CC_MUTE_NONE, CC_MUTE_TURN, CC_MUTE_OFF };
typedef struct { bool up, dn, menu, alone; } cc_mute_keys;
int cc_mute_key(cc_mute_keys *k, int key, bool down, bool muted);

#endif

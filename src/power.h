/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_POWER_H
#define CHAOS_POWER_H

#include <stdbool.h>

/* ChaOS: where the power comes from, from the kernel's two answers: whether
 * power comes in at the port (the USB supply's `online`) and what the battery
 * does (its `status`).
 *
 * Two facts, never one. The Brick's driver says "Discharging" whenever its
 * charger isn't running, the cable in or not, and ChaOS went by that alone:
 * plugged in and not charging was "unplugged", so Auto Off counted down and an
 * update asked to be plugged in (until 2.8.12-test). But a cable in is no
 * reason to stop watching the battery: from a weak source it still runs down.
 * So Auto Off asks power_in, and the low and empty points ask power_charging.
 *
 * No SDL: tools/power-check.c. */
typedef enum {
	POWER_BATTERY,     /* nothing plugged in, or it couldn't be told */
	POWER_CHARGING,
	POWER_FULL,        /* plugged in, the battery full */
	POWER_PLUGGED      /* plugged in, the battery not charging */
} power_state;

/* Power comes in at the port */
static inline bool power_in(power_state p) { return p != POWER_BATTERY; }
/* ...and the battery isn't running down */
static inline bool power_charging(power_state p) { return p == POWER_CHARGING || p == POWER_FULL; }

/* Power enough to write an update, whatever the percent: charging, or plugged
 * in with the battery well clear of empty. Not charging, it may be running
 * down on a weak source, and writing pulls the voltage down: 3.5 V, where the
 * low and empty points are 3.31 and 3.27. `mv` 0 when it can't be read: no. */
#define POWER_UPDATE_MV 3500
static inline bool power_for_update(power_state p, int mv) { return power_charging(p) || (power_in(p) && mv >= POWER_UPDATE_MV); }

/* For a line that says it after the percent: "", "charging", "plugged in" */
const char *power_word(power_state p);

/* `online`: 1, 0, or -1 when the kernel doesn't say; `status`: the battery's,
 * "" when it doesn't. `feeds`: the port gives power out, to a USB-C adapter:
 * whatever `online` then says, nothing comes in. */
power_state power_from(int online, const char *status, bool feeds);

/* The same, read: the battery's and the USB supply's folders (NULL for a
 * device without one) and the class folder of the kernel's port watchers */
power_state power_read(const char *battery, const char *usb, const char *extcon);

#endif

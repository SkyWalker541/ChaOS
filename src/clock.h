/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Date & Time: the arithmetic and the words, with no SDL and no device.
 *
 * The GKD Pixel 2 has no network to take the time from, so its clock is
 * whatever it is set to here, and the hardware clock keeps it while the
 * device is off. The Brick sets its clock over Wi-Fi, but had no way to choose
 * a time zone either, so both get the same screen.
 *
 * Split out of main.c, like sys_menu.c: tools/clock-check.c links this file
 * alone. Setting the clock itself is plat_clock_set. */
#ifndef CLOCK_H
#define CLOCK_H

#include <stdbool.h>
#include <stddef.h>
#include <time.h>

/* The screen's rows that change the time, in order. Time Zone follows them
 * and is not a field of the time. */
typedef enum {
	CLK_YEAR, CLK_MONTH, CLK_DAY, CLK_HOUR, CLK_MINUTE, CLK_FIELDS
} clock_field;

/* `t` with one field moved by `d` (local time), and the seconds at zero:
 * setting a clock by hand starts the minute it is set on. Each field wraps
 * within the one above it - the minute past 59 is 0 of the same hour - so a
 * row changes only itself. A day past the end of the new month comes back to
 * its last day. The year is the exception: it stops at 2000 and 2099. */
time_t clock_step(time_t t, clock_field f, int d);

/* What the field's row says for `t`: "2026", "October", "3", "6 AM", "05". */
void clock_field_label(time_t t, clock_field f, char *out, size_t n);

/* The menu row's value: "Oct 3, 6:12 AM". 12-hour, Eric's call 2026-10-03. */
void clock_label(time_t t, char *out, size_t n);

/* The status bar's clock: "6:12 PM" or "18:12", by `h24`. */
void clock_hhmm(time_t t, bool h24, char *out, size_t n);

/* The time zones on offer, by city. Not the four hundred the zone database
 * has, because stepping through those would take minutes; every offset
 * anyone lives in is here, picked an offset and then a city (Date & Time's
 * Time Zone list). */
typedef struct {
	const char *id;     /* the zone database's name, which TZ takes */
	const char *city;   /* what the row shows */
	int std_min;        /* its standard (winter) offset from UTC, in minutes */
} clock_zone;

extern const clock_zone CLOCK_ZONES[];
extern const int CLOCK_ZONE_COUNT;

/* The list's entry for a zone id, or -1 when it is not on the list (a setting
 * from before the list, or edited by hand). */
int clock_zone_find(const char *id);

/* The entry `d` steps from `id`'s, stopping at the ends. An id not on the list
 * steps onto it from New York, the shipped default. */
int clock_zone_step(const char *id, int d);

/* An offset from UTC in seconds (tm_gmtoff), as the row shows it: "UTC-8",
 * "UTC+5:30", "UTC" */
void clock_offset_label(long gmtoff, char *out, size_t n);

/* ChaOS: the time this card last saw, noted on it (main.c's clock_keep_*),
 * so a hardware clock that lost its time - a Brick Pro's first boot read
 * 2020-01-29 (2026-12-09), and any Brick drained flat does the same - starts
 * from there and not years back, until Wi-Fi sets it exactly. Saves, states
 * and RomM's "the newer save wins" all go by these dates.
 *
 * A noted time is only believed between CLOCK_KEPT_MIN (2026-01-01, before
 * any ChaOS that notes one) and CLOCK_KEPT_MAX (2100). */
#define CLOCK_KEPT_MIN ((time_t)1767225600)
#define CLOCK_KEPT_MAX ((time_t)4102444800)

/* The note's text, whole seconds since 1970 and nothing else but white
 * space around them, into *out. False for anything else, or a time outside
 * the range above: a damaged note is ignored, never acted on. */
bool clock_kept_parse(const char *text, time_t *out);

/* What the clock should read at boot: `kept`, the noted time, only when the
 * clock has plainly lost its time - it reads before CLOCK_KEPT_MIN, as every
 * reset clock does (the Pro's read 2020) - and `kept` is later; otherwise
 * `now` as it is. A clock that reads a believable time is never touched, so a
 * wrong note (a date set a year ahead by mistake, then corrected) can't keep
 * coming back. Never past a time this card has already seen. */
time_t clock_floor(time_t now, time_t kept);

#endif

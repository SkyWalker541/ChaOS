/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * ChaOS: which of a USB headset's playback controls are its microphone's
 * monitor (sidetone), the wearer's own voice put into the earphones.
 *
 * Their names don't say. The kernel names a control after what feeds it, and
 * a headset's microphone and its earphones are both "Headset": Apple's USB-C
 * EarPods have two "Headset Playback Volume", the first the microphone's. So
 * usbrole, which passes over names with Mic or Sidetone in them, turned that
 * one on and to full with the music's (a player, 2026-12-25).
 *
 * The headset's own descriptors do say: each control belongs to a unit, and
 * the units are wired to each other. One that only microphones feed,
 * with no sound from the USB bus, plays nothing but them. Which unit a
 * control is of is in the card's /proc/asound/card<n>/usbmixer.
 *
 * Only reading what it is given, so tools/usbrole-check.c can try it here.
 */
#ifndef CHAOS_USBROLE_MONITOR_H
#define CHAOS_USBROLE_MONITOR_H

#include <stdio.h>
#include <string.h>

#define MON_STREAM  1   /* fed by sound from the USB bus: the music */
#define MON_MIC     2   /* fed by a microphone, or a headset's or handset's */
#define MON_OTHER   4   /* fed by a line in and the like: left as it was */
#define MON_UNKNOWN 8   /* something here isn't understood */

/* The audio control interface's units, by id, in the configuration's
 * descriptors as sysfs gives them (the device's first, then the rest) */
struct mon_units {
	const unsigned char *unit[256];
};

static void mon_units_read(struct mon_units *u, const unsigned char *d, size_t n)
{
	int control = 0;   /* inside an audio control interface */

	memset(u, 0, sizeof *u);
	for (size_t at = 0; at + 2 <= n && d[at] >= 2 && at + d[at] <= n; at += d[at]) {
		const unsigned char *p = d + at;

		if (p[1] == 0x04 && p[0] >= 9)          /* an interface */
			control = p[5] == 1 && p[6] == 1;
		else if (p[1] == 0x24 && control && p[0] >= 5 && p[2] >= 0x02 &&
		         !u->unit[p[3]])                /* one of its units */
			u->unit[p[3]] = p;
	}
}

/* USB Audio 2.0, by its control interface's protocol */
static int mon_is_uac2(const unsigned char *d, size_t n)
{
	for (size_t at = 0; at + 2 <= n && d[at] >= 2 && at + d[at] <= n; at += d[at])
		if (d[at + 1] == 0x04 && d[at] >= 9 && d[at + 5] == 1 && d[at + 6] == 1)
			return d[at + 7] == 0x20;
	return 0;
}

/* What feeds a unit, all the way up: MON_ bits. `uac2` for USB Audio 2.0,
 * whose types after the feature unit are numbered one on. `seen` keeps units
 * wired in a circle from going round for ever. */
static int mon_feeds(const struct mon_units *u, int id, int uac2, unsigned char *seen)
{
	const unsigned char *p = u->unit[id & 255];
	int first, pins, what = 0;

	if (!p) return MON_UNKNOWN;
	if (seen[id & 255]) return 0;
	seen[id & 255] = 1;
	switch (p[2]) {
	case 0x02:                                      /* an input terminal */
		if (p[0] < 6) return MON_UNKNOWN;
		return p[5] == 0x01 ? MON_STREAM :
		       p[5] == 0x02 || p[5] == 0x04 ? MON_MIC : MON_OTHER;
	case 0x06:                                      /* a feature unit */
		return p[0] >= 5 ? mon_feeds(u, p[4], uac2, seen) : MON_UNKNOWN;
	case 0x04: case 0x05:                           /* a mixer, a selector */
		if (p[0] < 6) return MON_UNKNOWN;
		pins = p[4]; first = 5;
		break;
	case 0x07: case 0x08: case 0x09:                /* processing, extensions */
		if (p[2] == 0x07 && uac2)               /* 2.0: an effect */
			return p[0] >= 7 ? mon_feeds(u, p[6], uac2, seen) : MON_UNKNOWN;
		if (p[0] < 8 || (p[2] == 0x09 && !uac2)) return MON_UNKNOWN;
		pins = p[6]; first = 7;
		break;
	default:
		return MON_UNKNOWN;
	}
	if (!pins || first + pins > p[0]) return MON_UNKNOWN;
	for (int i = 0; i < pins; i++)
		what |= mon_feeds(u, p[first + i], uac2, seen);
	return what;
}

/* A microphone's alone: nothing from the bus, nothing not understood */
static int mon_only_monitor(const struct mon_units *u, int id, int uac2)
{
	unsigned char seen[256] = { 0 };

	return mon_feeds(u, id, uac2, seen) == MON_MIC;
}

/* The unit of a control, by its name and number, in the text of usbmixer:
 *   Unit: 7
 *     Control: name="Headset Playback Volume", index=0
 * -1 when it isn't there. */
static int mon_unit_of(const char *mixer, const char *name, unsigned int index)
{
	char want[128];
	int unit = -1, n;
	size_t len;

	n = snprintf(want, sizeof want, "    Control: name=\"%s\", index=%u", name, index);
	if (n < 0 || (size_t)n >= sizeof want) return -1;
	len = (size_t)n;
	for (const char *l = mixer; l && *l; l = strchr(l, '\n'), l = l ? l + 1 : NULL) {
		if (!strncmp(l, "USB Mixer:", 10)) unit = -1;
		else if (!strncmp(l, "  Unit: ", 8)) {
			if (sscanf(l + 8, "%d", &unit) != 1) unit = -1;
		} else if (!strncmp(l, want, len) && (l[len] == '\n' || l[len] == '\0'))
			return unit;
	}
	return -1;
}

#endif

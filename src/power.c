/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: where the power comes from. See power.h. */
#include "power.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>

const char *power_word(power_state p)
{
	return power_charging(p) ? "charging" : p == POWER_PLUGGED ? "plugged in" : "";
}

power_state power_from(int online, const char *status, bool feeds)
{
	bool chg = !strncmp(status, "Charging", 8), full = !strncmp(status, "Full", 4);

	if (online == 0) return POWER_BATTERY;   /* whatever the battery last said */
	/* the Brick's own 5 V out to an adapter, which its power chip can take for
	 * a charger's: nothing comes in, so the low battery is still watched */
	if (feeds && online == 1) return POWER_BATTERY;
	if (chg) return POWER_CHARGING;
	if (full) return POWER_FULL;
	return online == 1 ? POWER_PLUGGED : POWER_BATTERY;
}

/* A file's first line, "" if it can't be read */
static bool line_of(const char *dir, const char *name, char *out, int n)
{
	char p[400];
	FILE *f;

	out[0] = '\0';
	if (snprintf(p, sizeof p, "%s/%s", dir, name) >= (int)sizeof p || !(f = fopen(p, "r"))) return false;
	if (!fgets(out, n, f)) out[0] = '\0';
	fclose(f);
	return out[0] != '\0';
}

/* Something that wants power is in the port, a USB-C headphone adapter: the
 * kernel gives it 5 V and says so in an extcon's state, "USB-HOST=1", or
 * "USB_HOST=1" from Linux 4.9 */
static bool feeds_port(const char *extcon)
{
	DIR *d = extcon ? opendir(extcon) : NULL;
	struct dirent *e;
	bool yes = false;

	if (!d) return false;
	while (!yes && (e = readdir(d))) {
		char p[400], l[64];
		FILE *f;

		if (e->d_name[0] == '.' ||
		    snprintf(p, sizeof p, "%s/%s/state", extcon, e->d_name) >= (int)sizeof p || !(f = fopen(p, "r"))) continue;
		while (!yes && fgets(l, sizeof l, f))
			yes = !strncmp(l, "USB-HOST=1", 10) || !strncmp(l, "USB_HOST=1", 10);
		fclose(f);
	}
	closedir(d);
	return yes;
}

power_state power_read(const char *battery, const char *usb, const char *extcon)
{
	char st[32], on[8];
	int online = -1;

	line_of(battery, "status", st, sizeof st);
	if (usb && line_of(usb, "online", on, sizeof on) && (on[0] == '0' || on[0] == '1')) online = on[0] - '0';
	/* asked only where it decides */
	return power_from(online, st, online == 1 && feeds_port(extcon));
}

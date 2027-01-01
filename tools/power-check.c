/* SPDX-License-Identifier: GPL-3.0-or-later */
/* check-power: where the power comes from (src/power.c), from a battery's and
 * a USB supply's files as the Brick's kernel writes them.
 *
 * What broke, until 2.8.12-test: the AXP2202's driver says "Discharging"
 * whenever its charger isn't running, so a Brick plugged in and not charging
 * read as unplugged: Auto Off counted down and an update wanted the cable.
 * And what mustn't break with it: the cable in is never by itself a reason to
 * stop watching the battery. */
#include "../src/power.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int fails;
static char T[] = "/tmp/powerXXXXXX";

#define CHECK(cond, ...) do { \
	if (!(cond)) { fprintf(stderr, "FAIL: " __VA_ARGS__); fputc('\n', stderr); fails++; } \
} while (0)

/* A file under T, gone when `text` is NULL */
static void put(const char *name, const char *text)
{
	char p[200];
	FILE *f;

	snprintf(p, sizeof p, "%s/%s", T, name);
	unlink(p);
	if (text && (f = fopen(p, "w"))) { fputs(text, f); fclose(f); }
}

static power_state rd(void)
{
	char b[64], u[64], e[64];

	snprintf(b, sizeof b, "%s/bat", T);
	snprintf(u, sizeof u, "%s/usb", T);
	snprintf(e, sizeof e, "%s/extcon", T);
	return power_read(b, u, e);
}

int main(void)
{
	static const struct { const char *online, *status; power_state want; } c[] = {
		{ "0\n",  "Discharging\n",  POWER_BATTERY },
		{ "1\n",  "Charging\n",     POWER_CHARGING },
		{ "1\n",  "Full\n",         POWER_FULL },
		{ "1\n",  "Discharging\n",  POWER_PLUGGED },    /* the bug */
		{ "1\n",  "Not charging\n", POWER_PLUGGED },
		{ "1\n",  "Unknown\n",      POWER_PLUGGED },
		{ "1\n",  NULL,             POWER_PLUGGED },
		{ "0\n",  "Charging\n",     POWER_BATTERY },    /* just pulled out */
		{ "0\n",  "Full\n",         POWER_BATTERY },
		/* no word of the cable: by the battery alone, as before */
		{ NULL,   "Charging\n",     POWER_CHARGING },
		{ NULL,   "Full\n",         POWER_FULL },
		{ NULL,   "Discharging\n",  POWER_BATTERY },
		{ "",     "Charging\n",     POWER_CHARGING },
		{ "junk", "Discharging\n",  POWER_BATTERY },
		{ "-1\n", "Discharging\n",  POWER_BATTERY },
		{ NULL,   NULL,             POWER_BATTERY },
	};
	char p[200];
	size_t i;

	if (!mkdtemp(T)) return 1;
	for (i = 0; i < 4; i++) {
		static const char *const d[] = { "bat", "usb", "extcon", "extcon/extcon0" };

		snprintf(p, sizeof p, "%s/%s", T, d[i]);
		mkdir(p, 0755);
	}
	for (i = 0; i < sizeof c / sizeof *c; i++) {
		put("usb/online", c[i].online);
		put("bat/status", c[i].status);
		CHECK(rd() == c[i].want, "online %s status %s: %d", c[i].online ? c[i].online : "-",
		      c[i].status ? c[i].status : "-", rd());
	}
	/* a USB-C headphone adapter: the port gives 5 V, and may then say it has it */
	put("usb/online", "1\n");
	put("bat/status", "Discharging\n");
	put("extcon/extcon0/state", "USB_HOST=1\n");
	CHECK(rd() == POWER_BATTERY, "a USB-C adapter fed by the Brick isn't a charger");
	put("extcon/extcon0/state", "USB=1\nUSB-HOST=1\n");
	CHECK(rd() == POWER_BATTERY, "nor by the name newer kernels have");
	put("bat/status", "Charging\n");
	CHECK(rd() == POWER_BATTERY, "the Brick's own 5 V out read as charging: Auto Off and the low battery held off");
	put("bat/status", "Full\n");
	CHECK(rd() == POWER_BATTERY, "nor full, on its own 5 V");
	put("bat/status", "Charging\n");
	put("extcon/extcon0/state", "USB_HOST=0\n");
	CHECK(rd() == POWER_CHARGING, "a charger charges");
	put("bat/status", "Discharging\n");
	put("extcon/extcon0/state", "USB_HOST=0\n");
	CHECK(rd() == POWER_PLUGGED, "no adapter: plugged in");

	/* Auto Off by the first, the low and empty battery by the second */
	CHECK(!power_in(POWER_BATTERY) && power_in(POWER_CHARGING) && power_in(POWER_FULL) && power_in(POWER_PLUGGED), "power_in");
	CHECK(power_charging(POWER_CHARGING) && power_charging(POWER_FULL), "charging: the battery isn't running down");
	CHECK(!power_charging(POWER_PLUGGED) && !power_charging(POWER_BATTERY), "plugged in and not charging: still watched");
	CHECK(power_for_update(POWER_CHARGING, 3300) && power_for_update(POWER_FULL, 0), "an update: charging is enough");
	CHECK(power_for_update(POWER_PLUGGED, 3500) && !power_for_update(POWER_PLUGGED, 3499) && !power_for_update(POWER_PLUGGED, 0),
	      "an update: plugged in and not charging needs a margin, and a reading");
	CHECK(!power_for_update(POWER_BATTERY, 4200), "an update: on the battery it goes by the percent");
	CHECK(!strcmp(power_word(POWER_BATTERY), "") && !strcmp(power_word(POWER_FULL), "charging") &&
	      !strcmp(power_word(POWER_PLUGGED), "plugged in"), "the words");

	put("usb/online", NULL); put("bat/status", NULL); put("extcon/extcon0/state", NULL);
	for (i = 4; i-- > 0;) {
		static const char *const d[] = { "bat", "usb", "extcon", "extcon/extcon0" };

		snprintf(p, sizeof p, "%s/%s", T, d[i]);
		rmdir(p);
	}
	rmdir(T);
	if (!fails) printf("ok: plugged in, charging and running down are told apart\n");
	return fails != 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* check-battlog: the battery audit's boot line (src/battlog.c).
 *
 * What broke: 2.8.5-test wrote "battery: at boot" the moment the launcher
 * started, about half a second before the gauge had a percent, so three
 * boots of four logged "?%" (2026-12-04). The line now waits for the first
 * reading that has one. This checks it waits, is written exactly once, gives
 * up with "?%" after BATTLOG_GIVE_UP_MS (wrap included), and the words. */
#include "../src/battlog.h"

#include <stdio.h>
#include <string.h>

static int fails;

#define CHECK(cond, what) do { \
	if (!(cond)) { fprintf(stderr, "FAIL: %s\n", what); fails++; } \
} while (0)

int main(void)
{
	battlog_boot b;
	char line[96];
	int writes, t;

	/* Known at once: written at boot, never again. */
	CHECK(battlog_boot_start(&b, 1000, true), "known at boot: written at boot");
	CHECK(!battlog_boot_poll(&b, 2000, true), "known at boot: not written again");
	CHECK(!battlog_boot_poll(&b, 99000, false), "known at boot: not written on give-up");

	/* The 2.8.5-test case: no percent at boot, one at the first reading
	 * about 1.3 s later. */
	CHECK(!battlog_boot_start(&b, 1000, false), "unknown at boot: waits");
	CHECK(b.pending, "unknown at boot: pending");
	CHECK(!battlog_boot_poll(&b, 1500, false), "still unknown: waits");
	CHECK(battlog_boot_poll(&b, 2300, true), "first known reading: written");
	CHECK(!battlog_boot_poll(&b, 7300, true), "written once only");

	/* A gauge that never answers: written once, at the give-up. */
	battlog_boot_start(&b, 500, false);
	writes = 0;
	for (t = 500; t <= 500 + 3 * (int)BATTLOG_GIVE_UP_MS; t += 5000)
		if (battlog_boot_poll(&b, (unsigned)t, false)) {
			writes++;
			CHECK((unsigned)t - 500 >= BATTLOG_GIVE_UP_MS, "give-up not early");
		}
	CHECK(writes == 1, "never known: written exactly once");

	/* Across the clock's wrap. */
	battlog_boot_start(&b, 0xFFFFF000u, false);
	CHECK(!battlog_boot_poll(&b, 0x00000100u, false), "wrap: not a give-up");
	CHECK(battlog_boot_poll(&b, 0xFFFFF000u + BATTLOG_GIVE_UP_MS, false), "wrap: gives up on time");

	/* The words, as 2.8.5-test wrote them. */
	battlog_format(line, sizeof line, "at boot", 63, 3812, POWER_BATTERY);
	CHECK(!strcmp(line, "battery: at boot, 63%, 3812 mV\n"), "line: at boot");
	battlog_format(line, sizeof line, "at power off", 55, 3790, POWER_CHARGING);
	CHECK(!strcmp(line, "battery: at power off, 55%, 3790 mV, charging\n"), "line: charging");
	battlog_format(line, sizeof line, "at power off", 80, 4010, POWER_PLUGGED);
	CHECK(!strcmp(line, "battery: at power off, 80%, 4010 mV, plugged in\n"), "line: plugged in");
	battlog_format(line, sizeof line, "at boot", -1, 3801, POWER_BATTERY);
	CHECK(!strcmp(line, "battery: at boot, ?%, 3801 mV\n"), "line: no percent");
	battlog_format(line, sizeof line, "at boot", 0, 0, POWER_BATTERY);
	CHECK(!strcmp(line, "battery: at boot, 0%, ? mV\n"), "line: 0% is a percent");
	battlog_format(line, 8, "at boot", 63, 3812, POWER_BATTERY);
	CHECK(strlen(line) == 7, "line: cut, not overrun");

	if (fails) return 1;
	printf("battlog: the boot line waits for a percent, once, with a give-up\n");
	return 0;
}

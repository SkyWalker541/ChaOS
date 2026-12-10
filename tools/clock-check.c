/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Does Date & Time step and read the way its rows say?
 *
 *     make check-clock
 *
 * Each row moves only itself, so the edges are the whole of it: the minute
 * after 59, the day after the month's last, January 31 moved to February, a
 * leap year, noon and midnight in 12-hour time, and the zone list's ends.
 * Run in New York, the shipped zone, so daylight saving is in play.
 *
 * No SDL, no device, and the clock is never set: time is a number this file
 * chooses.
 */
#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../src/clock.h"

static int failures;

#define CHECK(cond, ...)                                                      \
	do {                                                                      \
		if (!(cond)) {                                                        \
			printf("  FAIL: ");                                               \
			printf(__VA_ARGS__);                                              \
			printf("\n        at %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
			failures++;                                                       \
		}                                                                     \
	} while (0)

/* Local time, from its parts */
static time_t at(int year, int mon, int day, int hour, int min)
{
	struct tm tm = { 0 };

	tm.tm_year = year - 1900; tm.tm_mon = mon - 1; tm.tm_mday = day;
	tm.tm_hour = hour; tm.tm_min = min; tm.tm_isdst = -1;
	return mktime(&tm);
}

static int part(time_t t, clock_field f)
{
	struct tm tm;

	localtime_r(&t, &tm);
	switch (f) {
	case CLK_YEAR:   return tm.tm_year + 1900;
	case CLK_MONTH:  return tm.tm_mon + 1;
	case CLK_DAY:    return tm.tm_mday;
	case CLK_HOUR:   return tm.tm_hour;
	case CLK_MINUTE: return tm.tm_min;
	default:         return tm.tm_sec;
	}
}

static int label_is(time_t t, clock_field f, const char *want)
{
	char got[32];

	clock_field_label(t, f, got, sizeof got);
	if (strcmp(got, want)) { printf("  (read \"%s\")\n", got); return 0; }
	return 1;
}

int main(void)
{
	char s[32];
	time_t t;

	setenv("TZ", "America/New_York", 1);
	tzset();

	printf("stepping:\n");
	t = clock_step(at(2026, 10, 3, 18, 59) + 30, CLK_MINUTE, +1);
	CHECK(part(t, CLK_MINUTE) == 0 && part(t, CLK_HOUR) == 18,
	      "the minute after 59 is 0 of the same hour");
	CHECK(part(t, -1) == 0, "and the seconds are zero");
	t = clock_step(at(2026, 10, 31, 9, 0), CLK_DAY, +1);
	CHECK(part(t, CLK_DAY) == 1 && part(t, CLK_MONTH) == 10,
	      "the day after the 31st is the 1st of the same month");
	t = clock_step(at(2026, 1, 31, 9, 0), CLK_MONTH, +1);
	CHECK(part(t, CLK_MONTH) == 2 && part(t, CLK_DAY) == 28,
	      "January 31 moved to February is February 28");
	t = clock_step(at(2028, 1, 31, 9, 0), CLK_MONTH, +1);
	CHECK(part(t, CLK_DAY) == 29, "and February 29 in a leap year");
	t = clock_step(at(2026, 12, 15, 9, 0), CLK_MONTH, +1);
	CHECK(part(t, CLK_MONTH) == 1 && part(t, CLK_YEAR) == 2026,
	      "December's next month is January of the same year");
	t = clock_step(at(2026, 10, 3, 23, 10), CLK_HOUR, +1);
	CHECK(part(t, CLK_HOUR) == 0 && part(t, CLK_DAY) == 3,
	      "the hour after 11 PM is midnight of the same day");
	t = clock_step(at(2026, 10, 3, 0, 10), CLK_HOUR, -1);
	CHECK(part(t, CLK_HOUR) == 23, "and back again");
	t = clock_step(at(2099, 6, 1, 9, 0), CLK_YEAR, +1);
	CHECK(part(t, CLK_YEAR) == 2099, "the year stops at 2099");
	t = clock_step(at(2000, 6, 1, 9, 0), CLK_YEAR, -1);
	CHECK(part(t, CLK_YEAR) == 2000, "and at 2000");
	t = clock_step(at(2018, 9, 4, 10, 43), CLK_YEAR, +8);
	CHECK(part(t, CLK_YEAR) == 2026 && part(t, CLK_MONTH) == 9,
	      "an unset Pixel's 2018 steps up to now");
	/* Daylight saving: July is EDT, January EST, and the hour shown stays
	 * the hour that was set */
	t = clock_step(at(2026, 7, 4, 15, 0), CLK_MONTH, +6);
	CHECK(part(t, CLK_MONTH) == 1 && part(t, CLK_HOUR) == 15,
	      "moving across daylight saving keeps the hour on the clock face");

	printf("words:\n");
	t = at(2026, 10, 3, 18, 5);
	CHECK(label_is(t, CLK_YEAR, "2026"), "the year");
	CHECK(label_is(t, CLK_MONTH, "October"), "the month by name");
	CHECK(label_is(t, CLK_DAY, "3"), "the day without a leading zero");
	CHECK(label_is(t, CLK_HOUR, "6 PM"), "the hour in 12-hour time");
	CHECK(label_is(t, CLK_MINUTE, "05"), "the minute with one");
	CHECK(label_is(at(2026, 10, 3, 0, 0), CLK_HOUR, "12 AM"), "midnight is 12 AM");
	CHECK(label_is(at(2026, 10, 3, 12, 0), CLK_HOUR, "12 PM"), "noon is 12 PM");
	clock_label(t, s, sizeof s);
	CHECK(!strcmp(s, "Oct 3, 6:05 PM"), "the menu row reads \"%s\"", s);
	clock_label(at(2026, 1, 9, 0, 30), s, sizeof s);
	CHECK(!strcmp(s, "Jan 9, 12:30 AM"), "and just after midnight \"%s\"", s);

	printf("status bar clock:\n");
	clock_hhmm(t, false, s, sizeof s);
	CHECK(!strcmp(s, "6:05 PM"), "12-hour, the status bar's words \"%s\"", s);
	clock_hhmm(t, true, s, sizeof s);
	CHECK(!strcmp(s, "18:05"), "24-hour, two digits \"%s\"", s);
	clock_hhmm(at(2026, 1, 9, 0, 30), false, s, sizeof s);
	CHECK(!strcmp(s, "12:30 AM"), "just after midnight is 12:30 AM \"%s\"", s);
	clock_hhmm(at(2026, 1, 9, 0, 30), true, s, sizeof s);
	CHECK(!strcmp(s, "00:30"), "and 00:30 in 24-hour \"%s\"", s);

	printf("zones:\n");
	CHECK(clock_zone_find("America/New_York") >= 0, "the shipped zone is on the list");
	CHECK(clock_zone_find("Mars/Olympus_Mons") < 0, "a zone not on it is not");
	CHECK(clock_zone_step("Mars/Olympus_Mons", +1) == clock_zone_find("America/New_York"),
	      "and steps onto it from New York");
	CHECK(clock_zone_step(CLOCK_ZONES[0].id, -1) == 0, "the west end stops");
	CHECK(clock_zone_step(CLOCK_ZONES[CLOCK_ZONE_COUNT - 1].id, +1) == CLOCK_ZONE_COUNT - 1,
	      "and so does the east");
#define ZI(id) clock_zone_find(id)
	CHECK(!strcmp(CLOCK_ZONES[clock_zone_step("America/New_York", +1)].city, "Toronto"),
	      "one east of New York is Toronto, on the same offset");
	{
		/* Every city of the list before 2.7.9, so no one's setting changes */
		static const char *const old[] = {
			"Pacific/Honolulu", "America/Anchorage", "America/Los_Angeles", "America/Phoenix",
			"America/Denver", "America/Chicago", "America/Mexico_City", "America/New_York",
			"America/Halifax", "America/St_Johns", "America/Sao_Paulo", "UTC", "Europe/London",
			"Europe/Paris", "Europe/Berlin", "Africa/Lagos", "Europe/Athens", "Africa/Johannesburg",
			"Europe/Moscow", "Asia/Dubai", "Asia/Karachi", "Asia/Kolkata", "Asia/Dhaka",
			"Asia/Bangkok", "Asia/Shanghai", "Asia/Singapore", "Asia/Tokyo", "Australia/Adelaide",
			"Australia/Sydney", "Pacific/Auckland", NULL };
		int k, missing = 0;

		for (k = 0; old[k]; k++) if (ZI(old[k]) < 0) { missing++; printf("  missing %s\n", old[k]); }
		CHECK(!missing, "every zone of the old list is still on it");
	}
	{
		char o[16];

		clock_offset_label(-28800, o, sizeof o); CHECK(!strcmp(o, "UTC-8"), "%s", o);
		clock_offset_label(19800, o, sizeof o);  CHECK(!strcmp(o, "UTC+5:30"), "%s", o);
		clock_offset_label(-12600, o, sizeof o); CHECK(!strcmp(o, "UTC-3:30"), "%s", o);
		clock_offset_label(45900, o, sizeof o);  CHECK(!strcmp(o, "UTC+12:45"), "%s", o);
		clock_offset_label(0, o, sizeof o);      CHECK(!strcmp(o, "UTC"), "%s", o);
	}
	{
		/* Each zone's standard offset is the zone database's (the lesser of
		 * January's and July's, so either hemisphere's winter), and the list
		 * goes west to east by it. A misspelled id reads as UTC and fails
		 * the first, unless it is meant to be on UTC: so each one's file is
		 * looked for too. Ids, not just offsets, matter: daylight saving is
		 * the zone database's to keep. */
		int i, bad = 0, order = 0, nofile = 0;
		int prev = -24 * 60;

		for (i = 0; i < CLOCK_ZONE_COUNT; i++) {
			const time_t jan = 1768478400, jul = 1784116800;   /* 2026-01-15, 2026-07-15 12:00 UTC */
			struct tm a, b;
			long m;
			char f[160];

			setenv("TZ", CLOCK_ZONES[i].id, 1);
			tzset();
			localtime_r(&jan, &a);
			localtime_r(&jul, &b);
			m = (a.tm_gmtoff < b.tm_gmtoff ? a.tm_gmtoff : b.tm_gmtoff) / 60;
			if (m != CLOCK_ZONES[i].std_min) {
				bad++;
				printf("  %s: standard %ld, the list says %d\n", CLOCK_ZONES[i].id, m, CLOCK_ZONES[i].std_min);
			}
			if (CLOCK_ZONES[i].std_min < prev) { order++; printf("  %s is out of order\n", CLOCK_ZONES[i].id); }
			prev = CLOCK_ZONES[i].std_min;
			snprintf(f, sizeof f, "/usr/share/zoneinfo/%s", CLOCK_ZONES[i].id);
			if (access(f, R_OK) != 0) { nofile++; printf("  no zone file for %s\n", CLOCK_ZONES[i].id); }
		}
		CHECK(!bad, "every zone's standard offset is the zone database's (%d zones)", CLOCK_ZONE_COUNT);
		CHECK(!order, "west to east by standard time");
		CHECK(!nofile, "and every id is a zone the database has");
	}

	/* ChaOS: the time noted on the card. What broke: a Brick Pro whose
	 * hardware clock had lost its time booted at 2020-01-29 (2026-12-09), and
	 * stayed there for two hours until Wi-Fi set it; its log, and anything
	 * dated in that time, said 2020. */
	{
		const time_t pro_rtc = 1580301685;   /* 2020-01-29 12:41:25, that boot's */
		const time_t noted = 1796857925;     /* 2026-12-09 23:12:05 */
		time_t t;

		CHECK(clock_kept_parse("1796857925\n", &t) && t == noted, "a note reads back as its time");
		CHECK(clock_kept_parse("  1796857925  ", &t) && t == noted, "white space around it is fine");
		CHECK(!clock_kept_parse("", &t) && !clock_kept_parse("\n", &t), "an empty note is no time");
		CHECK(!clock_kept_parse("-1796857925", &t) && !clock_kept_parse("+1796857925", &t),
		      "a signed number is no time");
		CHECK(!clock_kept_parse("1796857925x", &t) && !clock_kept_parse("17968 57925", &t),
		      "a note with anything else in it is ignored");
		CHECK(!clock_kept_parse("1580301685", &t), "a time before 2026 is not believed (the reset clock's)");
		CHECK(!clock_kept_parse("4102444800", &t), "nor one from 2100 on");
		CHECK(!clock_kept_parse("99999999999999999999999", &t), "nor one that overflows");
		CHECK(clock_floor(pro_rtc, noted) == noted, "a clock behind the note is moved up to it");
		CHECK(clock_floor(noted + 3600, noted) == noted + 3600, "a clock ahead of the note is left alone");
		/* the separate review (2026-12-09): a clock that reads a believable
		 * time is never moved back up to a note, so a date set a year ahead
		 * by mistake and corrected doesn't come back at the next boot */
		CHECK(clock_floor(noted - 86400 * 30, noted) == noted - 86400 * 30,
		      "a believable clock behind the note is left alone");
		CHECK(clock_floor(CLOCK_KEPT_MIN - 1, noted) == noted, "one second short of believable is moved");
		CHECK(clock_floor(noted, noted) == noted, "and one at the note");
		CHECK(clock_floor(pro_rtc, 0) == pro_rtc, "no note: the clock is left alone");
		CHECK(clock_floor(pro_rtc, CLOCK_KEPT_MAX) == pro_rtc, "a note out of range moves nothing");
	}

	if (failures) { printf("\n%d check(s) failed\n", failures); return 1; }
	printf("\nok: every check passed\n");
	return 0;
}

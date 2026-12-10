/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_BATTLOG_H
#define CHAOS_BATTLOG_H

#include "power.h"

#include <stdbool.h>
#include <stddef.h>

/* ChaOS: the battery audit's log lines (STATE.md, "Battery accuracy"):
 *
 *   battery: at boot, 63%, 3812 mV
 *   battery: at power off, 55%, 3790 mV, charging
 *
 * Only the percent, the mV and whether it is charging or plugged in: no names, no IDs.
 *
 * The boot line used to be written the moment the launcher started, about
 * half a second before the gauge has a percent: three boots of four said
 * "?%" (2.8.5-test, 2026-12-04), the line the audit needs most. Now it waits
 * for the first reading the launcher takes anyway (battery_empty, every five
 * seconds, from every screen's loop and the game's wait loop) and is written
 * then, so nothing
 * extra is read and the boot is never held up. A gauge that never gives a
 * percent still gets its line, with "?%", once BATTLOG_GIVE_UP_MS have gone.
 *
 * Policy here, where tools/battlog-check.c reaches it; the reading stays in
 * the launcher. Times are milliseconds from any monotonic source, compared by
 * unsigned difference, so the source may wrap. */

#define BATTLOG_GIVE_UP_MS 30000u

typedef struct {
	bool     pending;   /* the boot line is still to be written */
	unsigned since_ms;  /* when the launcher started waiting for it */
} battlog_boot;

/* At boot, with whether the gauge gave a percent. True when the boot line is
 * to be written now; otherwise it waits for battlog_boot_poll. */
bool battlog_boot_start(battlog_boot *b, unsigned now_ms, bool pct_known);

/* At each later reading. True once: the first time the percent is known, or
 * once BATTLOG_GIVE_UP_MS have gone without one. False ever after. */
bool battlog_boot_poll(battlog_boot *b, unsigned now_ms, bool pct_known);

/* The line, newline included: pct < 0 is "?%", mv <= 0 is "? mV". */
void battlog_format(char *out, size_t n, const char *when, int pct, int mv,
                    power_state pw);

#endif

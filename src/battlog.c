/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: when the battery audit's boot line is written, and its words.
 * See battlog.h. */
#include "battlog.h"

#include <stdio.h>

bool battlog_boot_start(battlog_boot *b, unsigned now_ms, bool pct_known)
{
	b->pending = !pct_known;
	b->since_ms = now_ms;
	return pct_known;
}

bool battlog_boot_poll(battlog_boot *b, unsigned now_ms, bool pct_known)
{
	if (!b->pending) return false;
	if (!pct_known && now_ms - b->since_ms < BATTLOG_GIVE_UP_MS) return false;
	b->pending = false;
	return true;
}

void battlog_format(char *out, size_t n, const char *when, int pct, int mv,
                    power_state pw)
{
	char p[16] = "?%", m[16] = "? mV";

	if (!n) return;
	if (pct >= 0) snprintf(p, sizeof p, "%d%%", pct);
	if (mv > 0) snprintf(m, sizeof m, "%d mV", mv);
	snprintf(out, n, "battery: %s, %s, %s%s%s\n", when, p, m, power_in(pw) ? ", " : "", power_word(pw));
}

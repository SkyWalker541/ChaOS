/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the pill at the top of the shelf (src/notices.h): what it says when
 * two have something to say, what B hides and for how long, what a switch
 * turns off, and that a failure is always told. */
#include <stdio.h>
#include <string.h>

#include "../src/notices.h"

static int bad, n;
#define OK(c, ...) do { n++; if (!(c)) { bad++; printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); } } while (0)
static const char *at(unsigned t) { unsigned u; const char *s = notices_shown(t, &u); return s ? s : "-"; }
#define IS(t, want) do { const char *s_ = at(t); OK(!strcmp(s_, want), "line %d: \"%s\", not \"%s\"", __LINE__, s_, want); } while (0)

int main(void)
{
	unsigned t = 1000, u;
	int k;

	for (k = 0; k < NT_COUNT; k++) OK(notices_allowed((notice_kind)k), "%d isn't on to begin with", k);
	IS(t, "-");
	OK(!notices_hide(t), "B took a press with nothing up");
	/* going on, its words followed, then over */
	notices_doing(NT_SYNC, "sync 1", t); IS(t, "sync 1");
	notices_doing(NT_SYNC, "sync 2", t); IS(t, "sync 2");
	/* B hides it, and it stays hidden while it goes on */
	OK(notices_hide(t), "B hid nothing"); IS(t, "-");
	notices_doing(NT_SYNC, "sync 3", t += 60000); IS(t, "-");
	OK(!notices_hide(t), "B took a press for a hidden one");
	/* a pause for breath is the same sync; a new one later says so again */
	notices_doing(NT_SYNC, NULL, t); notices_doing(NT_SYNC, "sync 4", t += 5000); IS(t, "-");
	notices_doing(NT_SYNC, "", t); notices_doing(NT_SYNC, "sync 5", t += NOTICE_REST_MS); IS(t, "sync 5");
	notices_doing(NT_SYNC, NULL, t); IS(t, "-");
	/* two at once: one shown; B on it leaves the other */
	notices_doing(NT_SYNC, "sync", t); notices_doing(NT_ROMM, "romm", t); IS(t, "romm");
	OK(notices_hide(t), "hide"); IS(t, "sync"); OK(notices_hide(t), "hide"); IS(t, "-");
	notices_doing(NT_ROMM, NULL, t); notices_doing(NT_SYNC, NULL, t); t += NOTICE_REST_MS;
	notices_doing(NT_ROMM, NULL, t); notices_doing(NT_SYNC, NULL, t);
	/* something that happened: over what goes on, for its time, from when it
	 * is first drawn (a menu was open) */
	notices_doing(NT_SYNC, "sync", t);
	notices_say(NT_FAVORITES, "added", 1500);
	t += 60000; IS(t, "added"); IS(t + 1499, "added"); IS(t + 1500, "sync"); t += 1500;
	(void)notices_shown(t, &u); OK(u == 0, "what goes on has no end of its own");
	notices_say(NT_UPDATE_NEW, "update", 7000); IS(t, "update"); (void)notices_shown(t, &u); OK(u == t + 7000, "when it ends");
	OK(notices_hide(t), "hide"); IS(t, "sync");
	/* the clock going round */
	notices_say(NT_UPDATE_NEW, "late", 7000); IS(0xFFFFF000u, "late"); IS(0xFFFFF000u + 6999, "late"); IS(0xFFFFF000u + 7000, "sync");
	/* switches: each its own, and nothing else's */
	for (k = 0; k < NT_COUNT; k++) {
		int j;

		if (!NOTICE[k].key) continue;
		OK(NOTICE[k].label && NOTICE[k].hint, "%d has no row", k);
		for (j = 0; j < k; j++) OK(!NOTICE[j].key || strcmp(NOTICE[j].key, NOTICE[k].key), "two with one key");
		notices_doing(NT_SYNC, NULL, t);
		notices_allow((notice_kind)k, false);
		notices_doing((notice_kind)k, "work", t += NOTICE_REST_MS); notices_say((notice_kind)k, "word", 1000); IS(t, "-");
		for (j = 0; j < NT_COUNT; j++) OK(j == k || notices_allowed((notice_kind)j), "turning %d off turned %d off", k, j);
		/* on again while it still goes on: said; not the old word */
		notices_allow((notice_kind)k, true); IS(t, "work");
		notices_doing((notice_kind)k, NULL, t);
	}
	/* a failure can't be turned off, and wins */
	notices_allow(NT_FAILED, false); notices_doing(NT_SYNC, "sync", t += NOTICE_REST_MS);
	notices_say(NT_FAVORITES, "added", 1000); notices_say(NT_FAILED, "it failed", 10000); IS(t, "it failed");
	OK(notices_hide(t), "but B puts it away"); IS(t, "added");

	if (bad) printf("notices: %d of %d FAILED\n", bad, n);
	else printf("ok: the shelf's notices (%d)\n", n);
	return bad != 0;
}

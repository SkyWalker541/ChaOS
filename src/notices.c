/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See notices.h. */
#include "notices.h"

#include <stdio.h>
#include <string.h>

const notice_def NOTICE[NT_COUNT] = {
	[NT_FAILED]     = { NULL, NULL, NULL },
	[NT_SYNC]       = { "notice.syncthing", "Syncthing Syncing", "While Syncthing sends or receives files" },
	[NT_ROMM]       = { "notice.romm", "Games from RomM", "While a game sent from RomM's page downloads" },
	[NT_UPDATE_NEW] = { "notice.update", "Update Available", "Once, when a new ChaOS is out" },
	[NT_UPDATE_GET] = { "notice.updating", "Update Downloading", "How far an update's download has got" },
	[NT_FAVORITES]  = { "notice.favorites", "Favorites", "When Y adds or removes a favorite" },
};

static struct {
	bool off;             /* its switch */
	char doing[240];      /* "" for nothing going on */
	bool hidden;          /* what is going on, by B */
	unsigned over_at;     /* when it was last over, for `hidden` */
	bool over;
	char said[240];
	unsigned said_ms, said_until;   /* until: 0 before it is first drawn */
} g[NT_COUNT];
static int g_up = -1;     /* the kind last shown, and which of the two */
static bool g_up_said;

void notices_allow(notice_kind k, bool on) { g[k].off = !on && NOTICE[k].key; }
bool notices_allowed(notice_kind k) { return !g[k].off; }

static bool g_quiet;
void notices_set_quiet(bool on) { g_quiet = on; }
bool notices_quiet(void) { return g_quiet; }
static bool off(int k) { return g[k].off || (g_quiet && NOTICE[k].key); }

void notices_doing(notice_kind k, const char *words, unsigned now)
{
	if (!words || !words[0]) {
		if (g[k].doing[0]) { g[k].over = true; g[k].over_at = now; }
		g[k].doing[0] = '\0';
		if (g[k].over && now - g[k].over_at >= NOTICE_REST_MS) { g[k].over = false; g[k].hidden = false; }
		return;
	}
	if (g[k].over && now - g[k].over_at >= NOTICE_REST_MS) g[k].hidden = false;
	g[k].over = false;
	snprintf(g[k].doing, sizeof g[k].doing, "%s", words);
}

void notices_say(notice_kind k, const char *words, unsigned ms)
{
	snprintf(g[k].said, sizeof g[k].said, "%s", words);
	g[k].said_ms = ms;
	g[k].said_until = 0;
}

const char *notices_shown(unsigned now, unsigned *until)
{
	int k;

	*until = 0;
	g_up = -1;
	for (k = 0; k < NT_COUNT; k++)
		if (g[k].said_until && (int)(now - g[k].said_until) >= 0) { g[k].said[0] = '\0'; g[k].said_until = 0; }
	/* what happened before what goes on: it is the one that passes */
	for (k = 0; k < NT_COUNT; k++) {
		if (off(k)) { g[k].said[0] = '\0'; g[k].said_until = 0; continue; }
		if (!g[k].said[0]) continue;
		if (!g[k].said_until) g[k].said_until = now + g[k].said_ms ? now + g[k].said_ms : 1;
		*until = g[k].said_until;
		g_up = k;
		g_up_said = true;
		return g[k].said;
	}
	for (k = 0; k < NT_COUNT; k++)
		if (!off(k) && g[k].doing[0] && !g[k].hidden) {
			g_up = k;
			g_up_said = false;
			return g[k].doing;
		}
	return NULL;
}

bool notices_hide(unsigned now)
{
	unsigned until;

	if (!notices_shown(now, &until)) return false;
	if (g_up_said) { g[g_up].said[0] = '\0'; g[g_up].said_until = 0; }
	else g[g_up].hidden = true;
	return true;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* RetroAchievements: a game's launch starts a session (ChaOS, 2026-12-16).
 *
 * What broke: a player's games never showed as played on their
 * RetroAchievements profile, though their achievements loaded and unlocked.
 * The profile shows a game from a session (startsession), and ChaOS never
 * started one: the request behind each launch asked "unlocks", which only
 * reads what the account holds. Now that request is startsession, whose
 * answer holds the same unlocks (rcheevos' rc_client reads them from it).
 *
 * The network is stood in for here (net_* below), so this needs none: it
 * checks what is sent (r=startsession, the game, casual), that both of the
 * answer's lists are read, a refusal and a failure, that the account's login
 * and token reach no log line, and that nothing is sent signed out.
 *
 *     rasession-check            exit 0 when all pass
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../src/db.h"
#include "../src/net.h"
#include "../src/rafetch.h"
#include "../src/rahash.h"

static int fails;
#define CK(cond, what) do { int ck_ = !!(cond); printf("  %s  %s\n", ck_ ? "ok  " : "FAIL", what); if (!ck_) fails++; } while (0)

/* ---- the stand-ins ------------------------------------------------------ */

static const char *g_answer;          /* the body the "server" sends */
static int  g_answer_rc = 1;          /* what net_async_poll says */
static char g_sent[1024];             /* k=v&... of the last request */
static int  g_posts;

bool net_online(void) { return true; }
bool net_post_async(const net_field *f, int n, const char *path, int timeout_s)
{
	FILE *o;
	int i;

	(void)timeout_s;
	g_posts++;
	g_sent[0] = '\0';
	for (i = 0; i < n; i++) {
		strncat(g_sent, f[i].k, sizeof g_sent - strlen(g_sent) - 1);
		strncat(g_sent, "=", sizeof g_sent - strlen(g_sent) - 1);
		strncat(g_sent, f[i].v, sizeof g_sent - strlen(g_sent) - 1);
		strncat(g_sent, "&", sizeof g_sent - strlen(g_sent) - 1);
	}
	if (!(o = fopen(path, "w"))) return false;
	if (g_answer) fputs(g_answer, o);
	fclose(o);
	return true;
}
int  net_async_poll(void) { return g_answer_rc; }
int  net_async_http(void) { return g_answer_rc == 1 ? 200 : 503; }
void net_async_abort(void) { }
long net_post_buf(const net_field *f, int n, char *out, size_t outn, int timeout_s, int *http)
{
	(void)f; (void)n; (void)out; (void)outn; (void)timeout_s; (void)http;
	return -1;
}
void ra_md5_hex(const void *p, size_t n, char *out) { (void)p; (void)n; memset(out, '0', 32); out[32] = 0; }
static const char *USER = "PlayerName", *TOKEN = "tok3n5ecret";
db *db_dev(void) { return NULL; }
bool db_get_str(db *d, const char *k, char *out, size_t n, const char *def)
{
	(void)d;
	snprintf(out, n, "%s", !strcmp(k, "ra.user") ? USER : !strcmp(k, "ra.token") ? TOKEN : def);
	return true;
}
bool db_set_str(db *d, const char *k, const char *v) { (void)d; (void)k; (void)v; return true; }

/* ---- the cases ---------------------------------------------------------- */

static int run(const char *answer, int rc, int *ids, int *n)
{
	int got;

	g_answer = answer;
	g_answer_rc = rc;
	ra_sync_begin(2265);
	got = ra_sync_poll(ids, 64, n);
	return got;
}

static bool has(const int *ids, int n, int v)
{
	int i;
	for (i = 0; i < n; i++) if (ids[i] == v) return true;
	return false;
}

int main(void)
{
	int ids[64], n = 0, rc;
	char logf[] = "/tmp/rasession-log-XXXXXX";
	int lfd = mkstemp(logf);
	FILE *lf;
	char line[512];
	bool leaked = false;

	if (lfd < 0) return 2;
	fflush(stderr);
	dup2(lfd, 2);

	ra_sync_begin(2265);
	CK(g_posts == 0, "nothing is sent signed out");

	CK(ra_creds_load(), "signed in");
	rc = run("{\"Success\":true,\"Unlocks\":[{\"ID\":101,\"When\":1700000000},"
	         "{\"ID\":102,\"When\":1700000001}],\"HardcoreUnlocks\":[{\"ID\":103,"
	         "\"When\":1700000002},{\"ID\":101,\"When\":1700000003}],\"ServerNow\":1700000100}",
	         1, ids, &n);
	CK(strstr(g_sent, "r=startsession&") == g_sent, "the launch's request is startsession");
	CK(strstr(g_sent, "&g=2265&") != NULL, "for the game");
	CK(strstr(g_sent, "&h=0&") != NULL, "casual, as every unlock ChaOS sends");
	CK(strstr(g_sent, "r=unlocks") == NULL, "no longer \"unlocks\"");
	CK(rc == 1 && n == 3 && has(ids, n, 101) && has(ids, n, 102) && has(ids, n, 103),
	   "both lists are held, 101 once though in both");

	rc = run("{\"Success\":true}", 1, ids, &n);
	CK(rc == 1 && n == 0, "a session with nothing held yet: started, none held");

	rc = run("{\"Success\":false,\"Error\":\"Invalid user/token\"}", 1, ids, &n);
	CK(rc == -1 && n == 0, "a refusal is no answer, and holds nothing");

	rc = run(NULL, -1, ids, &n);
	CK(rc == -1 && n == 0, "a failed request is no answer");

	rc = run("not json", 1, ids, &n);
	CK(rc == -1 && n == 0, "a body that isn't the answer is no answer");

	rc = run("{\"Success\":true,\"Unlocks\":[{\"When\":1},{\"ID\":0},{\"ID\":\"7\"}]}", 1, ids, &n);
	CK(rc == 1 && !has(ids, n, 0), "entries without a good ID are left out");

	fflush(stderr);
	lf = fopen(logf, "r");
	while (lf && fgets(line, sizeof line, lf)) {
		if (strstr(line, USER) || strstr(line, TOKEN)) leaked = true;
		fputs(line, stdout);
	}
	if (lf) fclose(lf);
	unlink(logf);
	CK(!leaked, "no log line holds the login or the token");

	if (fails) { printf("rasession: %d failed\n", fails); return 1; }
	printf("ok: a launch starts a RetroAchievements session\n");
	return 0;
}

/* ChaOS: Syncthing (src/syncthing.h) - its answers read, a folder's config
 * written, on Syncthing's own replies as v2.1.7 gives them.
 *
 * With STH_LIVE=<an x86 syncthing binary> it runs the real thing too: two
 * Syncthings in a temporary folder, the second asking to pair with the
 * first, the first accepting and sharing its Saves, the file arriving, and a
 * stop and go-on in between. Not part of make check (it needs the binary
 * and a minute); run by hand: STH_LIVE=... build-native/syncthing-check */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../src/net.h"
#include "../src/syncthing.h"

static int fails;
#define CK(c, ...) do { if (!(c)) { printf("  FAIL "); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

static const char *STATUS = "{\"alloc\":5262696,\"myID\":\"PQVYOOZ-D4QN3KW-JSH4GNT-FNUHCUA-YC4OVJG-5K7YNQZ-NSUV7HG-OFIW6AY\",\"uptime\":3}";
static const char *DEVICES = "[{\"deviceID\":\"PQVYOOZ-D4QN3KW-JSH4GNT-FNUHCUA-YC4OVJG-5K7YNQZ-NSUV7HG-OFIW6AY\",\"name\":\"brick\",\"addresses\":[\"dynamic\"]},"
                             "{\"deviceID\":\"73MDBVS-YMPQ5SC-OOUBCKK-UVEAAFV-WRRBON2-N2XPLKA-YM32ZS3-XF2S3QF\",\"name\":\"Desk \\\"PC\\\"\",\"addresses\":[\"dynamic\"]},"
                             "{\"deviceID\":\"AAAAAAA-BBBBBBB-CCCCCCC-DDDDDDD-EEEEEEE-FFFFFFF-GGGGGGG-HHHHHHH\",\"name\":\"\"}]";
static const char *CONNS = "{\"connections\":{\"73MDBVS-YMPQ5SC-OOUBCKK-UVEAAFV-WRRBON2-N2XPLKA-YM32ZS3-XF2S3QF\":{\"connected\":true,\"clientVersion\":\"v2.1.7\"},"
                           "\"AAAAAAA-BBBBBBB-CCCCCCC-DDDDDDD-EEEEEEE-FFFFFFF-GGGGGGG-HHHHHHH\":{\"connected\":false}},\"total\":{}}";
static const char *PENDING = "{\"73MDBVS-YMPQ5SC-OOUBCKK-UVEAAFV-WRRBON2-N2XPLKA-YM32ZS3-XF2S3QF\":{\"time\":\"2026-11-14T08:56:49Z\",\"name\":\"vm\",\"address\":\"127.0.0.1:22001\"}}";
static const char *FOLDERS = "[{\"id\":\"chaos-saves\",\"label\":\"ChaOS Saves\",\"paused\":false},{\"id\":\"music\",\"paused\":false},{\"id\":\"chaos-bios\",\"paused\":true}]";
static const char *DBST = "{\"errors\":0,\"pullErrors\":1,\"globalBytes\":1000,\"needBytes\":250,\"state\":\"syncing\"}";

static void pure(void)
{
	char id[STH_ID_LEN], js[4096], sh[16];
	sth_device d[STH_MAX_DEV];
	sth_info in;
	int n;
	const char *ids[2] = { "73MDBVS-YMPQ5SC", "X\"Y" };

	CK(sth_parse_my_id(STATUS, id, sizeof id) && !strncmp(id, "PQVYOOZ-", 8), "my ID: %s", id);
	n = sth_parse_devices(DEVICES, CONNS, id, d, STH_MAX_DEV);
	CK(n == 2, "two devices besides this one, not %d", n);
	CK(n >= 1 && !strcmp(d[0].name, "Desk \"PC\"") && d[0].connected, "the first is connected and named");
	CK(n >= 2 && !strcmp(d[1].name, "AAAAAAA") && !d[1].connected, "a nameless one is its short ID: %s", n >= 2 ? d[1].name : "");
	n = sth_parse_pending(PENDING, d, STH_MAX_DEV);
	CK(n == 1 && !strcmp(d[0].name, "vm") && !strncmp(d[0].id, "73MDBVS", 7), "one asking to pair");
	CK(sth_parse_pending("{}", d, STH_MAX_DEV) == 0, "nobody asking");
	memset(&in, 0, sizeof in);
	sth_parse_folders(FOLDERS, &in);
	CK(in.folder[0].on && !in.folder[0].paused && !in.folder[1].on && in.folder[2].on && in.folder[2].paused,
	   "Saves on, Games off, BIOS on and paused");
	sth_parse_db_status(DBST, &in.folder[0]);
	CK(in.folder[0].percent == 75 && in.folder[0].errors == 1 && !strcmp(in.folder[0].state, "syncing"),
	   "75%% syncing with an error: %d %d %s", in.folder[0].percent, in.folder[0].errors, in.folder[0].state);
	sth_parse_db_status("{\"globalBytes\":0,\"needBytes\":0,\"state\":\"idle\"}", &in.folder[1]);
	CK(in.folder[1].percent == 100, "an empty folder is all there");
	CK(sth_folder_json(1, "/mnt/SDCARD", ids, 2, js, sizeof js) > 0 &&
	   strstr(js, "\"id\":\"chaos-roms\"") && strstr(js, "\"path\":\"/mnt/SDCARD/Roms\"") &&
	   strstr(js, "\"ignorePerms\":true") && strstr(js, "{\"deviceID\":\"X\\\"Y\"}"),
	   "a folder's config: %s", js);
	CK(sth_folder_json(1, "/mnt/SDCARD", ids, 2, js, 40) < 0, "too small a buffer says so");
	sth_short_id("PQVYOOZ-D4QN3KW", sh, sizeof sh);
	CK(!strcmp(sh, "PQVYOOZ"), "short ID");
	/* what a power off waits for */
	CK(sth_parse_has_all("{\"completion\":100,\"needBytes\":0,\"needDeletes\":0,\"needItems\":0}"), "a device with everything");
	CK(!sth_parse_has_all("{\"completion\":89.4,\"needBytes\":2,\"needDeletes\":0,\"needItems\":1}"), "one that needs a save");
	CK(!sth_parse_has_all("{\"completion\":95,\"needBytes\":0,\"needDeletes\":1,\"needItems\":0}"), "or has one to delete");
	CK(sth_parse_has_all("{\"completion\":0,\"needItems\":1,\"needDeletes\":0,\"remoteState\":\"notSharing\"}"), "one that never took the folder isn't waited for");
	CK(!sth_parse_has_all("{\"needItems\":1,\"needDeletes\":0,\"remoteState\":\"valid\"}"), "one that has it is");
	CK(!sth_parse_has_all("{\"needItems\":1,\"needDeletes\":0,\"remoteState\":\"unknown\"}"), "one still connecting is");
	CK(!sth_parse_has_all("") && !sth_parse_has_all("<html>"), "no answer is not everything");
	{
		static const char *SEEN = "{\"AAA\":{\"lastSeen\":\"2026-12-24T08:29:50-08:00\",\"lastConnectionDurationS\":0},"
		                          "\"BBB\":{\"lastSeen\":\"2026-12-24T16:29:50.25Z\"},\"CCC\":{\"lastSeen\":\"1970-01-01T01:00:00+01:00\"}}";
		const long long t = 1798129790;   /* 2026-12-24T16:29:50Z */

		CK(sth_parse_seen(SEEN, "AAA", t + 10, 30) && !sth_parse_seen(SEEN, "AAA", t + 40, 30), "seen in its own time zone");
		CK(sth_parse_seen(SEEN, "BBB", t + 10, 30), "or in UTC, with parts of a second");
		CK(!sth_parse_seen(SEEN, "CCC", t, 30) && !sth_parse_seen(SEEN, "DDD", t, 30), "never seen, or not there");
	}
	/* what the shelf's notice says (sth_judge_step), a round every 2 s */
	{
		static const char *EV = "[{\"id\":4,\"type\":\"StateChanged\",\"data\":{\"folder\":\"chaos-roms\",\"from\":\"idle\",\"to\":\"scanning\"}},"
		                        "{\"id\":7,\"type\":\"StateChanged\",\"data\":{\"folder\":\"music\",\"to\":\"scanning\"}}]";
		sth_judge j;
		sth_doing g;
		bool scan[STH_FOLDERS] = { true, false, false };
		const long long MB = 1 << 20;
		int i, was;

		CK(sth_parse_states(EV, 2, scan) == 7 && scan[0] && scan[1] && !scan[2], "events: %d %d %d", scan[0], scan[1], scan[2]);
		CK(sth_parse_states("[{\"id\":8,\"data\":{\"folder\":\"chaos-roms\",\"to\":\"idle\"}}]", 7, scan) == 8 && !scan[1], "and over");
		CK(sth_parse_states("", 8, scan) == 8 && sth_parse_states("[]", 8, scan) == 8, "no events");
		memset(&j, 0, sizeof j);
		g = sth_judge_step(&j, 1000, 0, 0, false);
		CK(!g.syncing && !g.checking, "nothing going on");
		g = sth_judge_step(&j, 3000, 100 * MB, 1 * MB, false);
		CK(!g.syncing, "not at once: a small save would flash it");
		for (i = 1, was = 0; i <= 9; i++) {
			g = sth_judge_step(&j, 3000 + i * 2000, (100 - i * 10) * MB, i * 10 * MB, false);
			CK(g.syncing == (i > 1) && (!g.syncing || (g.percent >= was && g.percent <= 99)), "going: %d %d%%", i, g.percent);
			was = g.percent;
		}
		CK(was >= 89, "nearly there says %d%%", was);
		g = sth_judge_step(&j, 23000, 0, 101 * MB, false);
		CK(!g.syncing, "over");
		/* one big file: its need stands still, its bytes don't */
		memset(&j, 0, sizeof j);
		sth_judge_step(&j, 1000, 0, 0, false);
		for (i = 1; i <= 30; i++) g = sth_judge_step(&j, 1000 + i * 2000, 300 * MB, i * 5 * MB, false);
		CK(g.syncing && g.percent >= 45 && g.percent <= 55, "one big file half way: %d %d%%", g.syncing, g.percent);
		/* a device that will never have it all: not syncing for ever */
		for (; i <= 45; i++) g = sth_judge_step(&j, 1000 + i * 2000, 300 * MB, 150 * MB, false);
		CK(!g.syncing, "stuck isn't syncing");
		memset(&j, 0, sizeof j);
		for (i = 0; i < 60; i++) { g = sth_judge_step(&j, 1000 + i * 2000, 500 * MB, i * 200, false); CK(!g.syncing, "nor from the start"); }
		/* more found on the way: never past what is so */
		memset(&j, 0, sizeof j);
		sth_judge_step(&j, 1000, 0, 0, false);
		sth_judge_step(&j, 3000, 10 * MB, 1 * MB, false);
		sth_judge_step(&j, 7000, 1 * MB, 9 * MB, false);
		g = sth_judge_step(&j, 9000, 100 * MB, 10 * MB, false);
		CK(g.syncing && g.percent <= 10, "more to send: %d%%", g.percent);
		/* looking through a folder */
		memset(&j, 0, sizeof j);
		g = sth_judge_step(&j, 1000, 0, 0, true);
		CK(!g.checking, "a short look says nothing");
		g = sth_judge_step(&j, 5000, 0, 0, true);
		CK(g.checking && !g.syncing, "a long one does");
		g = sth_judge_step(&j, 7000, 0, 0, false);
		CK(!g.checking, "and is over");
	}
	CK(strlen(STH_SHA256) == 64, "the pinned checksum is a SHA-256");
}

/* ---- live ---- */

static int sh(const char *cmd) { int r = system(cmd); return WIFEXITED(r) ? WEXITSTATUS(r) : -1; }

static bool poll_info(sth_info *in, int secs)
{
	time_t end = time(NULL) + secs;

	while (time(NULL) < end) {
		if (sth_poll_begin()) {
			while (!sth_poll_step(in)) usleep(20000);
			if (in->ok) return true;
		}
		usleep(300000);
	}
	return false;
}

/* power_off's wait (main.c, saves_away): how it ended, and in how long */
static sth_sent away(int secs, double *took)
{
	struct timespec a, b;
	sth_sent r = STH_SENT_WAIT;

	clock_gettime(CLOCK_MONOTONIC, &a);
	sth_sent_begin();
	do {
		r = sth_sent_step();
		usleep(16000);
		clock_gettime(CLOCK_MONOTONIC, &b);
		*took = (double)(b.tv_sec - a.tv_sec) + (double)(b.tv_nsec - a.tv_nsec) / 1e9;
	} while (r == STH_SENT_WAIT && *took < secs);
	sth_sent_end();
	return r;
}

/* The shelf's passes for `secs`: how often it said it was syncing, the
 * percents it went through, and the longest any pass took */
static void watch(int secs, const char *what, int *syncing, int *checking, int *first, int *last, bool *back)
{
	struct timespec a, b;
	time_t end = time(NULL) + secs;
	double worst = 0;
	sth_doing d = { 0 };

	*syncing = *checking = 0; *first = *last = -1; *back = false;
	while (time(NULL) < end) {
		double ms;

		clock_gettime(CLOCK_MONOTONIC, &a);
		sth_watch(&d);
		clock_gettime(CLOCK_MONOTONIC, &b);
		ms = (double)(b.tv_sec - a.tv_sec) * 1e3 + (double)(b.tv_nsec - a.tv_nsec) / 1e6;
		if (ms > worst) worst = ms;
		if (d.checking) (*checking)++;
		if (d.syncing) {
			if (*first < 0) *first = d.percent;
			if (d.percent < *last) *back = true;
			*last = d.percent;
			(*syncing)++;
		} else if (*syncing && !d.checking && *last > 80) break;
		usleep(16000);
	}
	printf("  live: %s: said syncing in %d passes (%d%% to %d%%), checking in %d; longest pass %.2f ms\n", what, *syncing, *first, *last, *checking, worst);
	CK(worst < 30, "a pass took %.1f ms", worst);
}

static void live(const char *bin)
{
	char base[] = "/tmp/sth-live-XXXXXX", cmd[2048], ud[200], card[200], p[400];
	sth_info in;
	int i;
	time_t end;

	if (!mkdtemp(base)) return;
	snprintf(ud, sizeof ud, "%s/ud", base);
	snprintf(card, sizeof card, "%s/card", base);
	snprintf(cmd, sizeof cmd, "mkdir -p %s/syncthing %s/Saves && cp '%s' %s/syncthing/syncthing && echo hi > %s/Saves/game.srm",
	         ud, card, bin, ud, card);
	sh(cmd);
	sth_init(ud, card);
	CK(sth_installed(), "installed");
	CK(sth_start(), "started: %s", sth_problem());
	CK(poll_info(&in, 30), "answered");
	printf("  live: this one is %.7s, password %s\n", in.my_id, sth_password());
	CK(sth_set_name("ChaOS Brick"), "named");
	CK(sth_folder_set(0, true), "Saves on");
	/* B, the "PC": its own Syncthing, which adds A by ID and dials it */
	snprintf(cmd, sizeof cmd,
	         "B=%s/B; S='%s'; STNODEFAULTFOLDER=1 $S generate --home=$B >/dev/null 2>&1;"
	         "(STGUIAPIKEY=kb $S serve --home=$B --no-browser --no-restart --no-upgrade --gui-address=127.0.0.1:18385 >/dev/null 2>&1 &);"
	         "until curl -s -H 'Authorization: Bearer kb' http://127.0.0.1:18385/rest/system/status >/dev/null; do :; done;"
	         "curl -s -H 'Authorization: Bearer kb' -X PATCH -d '{\"listenAddresses\":[\"tcp://127.0.0.1:22001\"],\"globalAnnounceEnabled\":false,\"relaysEnabled\":false,\"localAnnounceEnabled\":false}' http://127.0.0.1:18385/rest/config/options;"
	         "curl -s -H 'Authorization: Bearer kb' -X POST -d '{\"deviceID\":\"%s\",\"name\":\"Desk\",\"addresses\":[\"tcp://127.0.0.1:22000\"]}' http://127.0.0.1:18385/rest/config/devices",
	         base, bin, in.my_id);
	sh(cmd);
	end = time(NULL) + 90;
	do { poll_info(&in, 5); } while (in.npend == 0 && time(NULL) < end);
	CK(in.npend == 1, "B asks to pair");
	if (in.npend == 1) {
		char bid[STH_ID_LEN];

		snprintf(bid, sizeof bid, "%s", in.pend[0].id);
		CK(sth_accept(bid, in.pend[0].name), "accepted");
		poll_info(&in, 5);
		CK(in.ndev == 1 && in.npend == 0, "paired: %d devices, %d asking", in.ndev, in.npend);
		/* A dials B as well, to be quick about it */
		snprintf(cmd, sizeof cmd, "curl -s -H 'Authorization: Bearer %s' -X PATCH -d '{\"addresses\":[\"tcp://127.0.0.1:22001\"]}' http://127.0.0.1:%d/rest/config/devices/%s",
		         "x", STH_GUI_PORT, bid);
		/* (the key is ChaOS's own; read it from its file) */
		snprintf(cmd, sizeof cmd, "curl -s -H \"Authorization: Bearer $(cat %s/syncthing/apikey)\" -X PATCH -d '{\"addresses\":[\"tcp://127.0.0.1:22001\"]}' http://127.0.0.1:%d/rest/config/devices/%s",
		         ud, STH_GUI_PORT, bid);
		sh(cmd);
		/* B takes the offered Saves into its own folder */
		snprintf(cmd, sizeof cmd,
		         "until curl -s -H 'Authorization: Bearer kb' http://127.0.0.1:18385/rest/cluster/pending/folders | grep -q chaos-saves; do :; done;"
		         "curl -s -H 'Authorization: Bearer kb' -X PUT -d '{\"id\":\"chaos-saves\",\"label\":\"ChaOS Saves\",\"path\":\"%s/Bsaves\",\"devices\":[{\"deviceID\":\"%s\"}]}' http://127.0.0.1:18385/rest/config/folders/chaos-saves",
		         base, in.my_id);
		CK(sh(cmd) == 0, "B took Saves");
		snprintf(p, sizeof p, "%s/Bsaves/game.srm", base);
		end = time(NULL) + 60;
		while (access(p, R_OK) != 0 && time(NULL) < end) usleep(200000);
		CK(access(p, R_OK) == 0, "the save reached B");
		/* held for a game: a change made then arrives after */
		sth_hold(true);
		snprintf(cmd, sizeof cmd, "echo changed > %s/Saves/game.srm", card);
		sh(cmd);
		CK(!sth_poll_begin(), "no asking while it's held");
		sleep(3);
		snprintf(cmd, sizeof cmd, "grep -q changed %s", p);
		CK(sh(cmd) != 0, "nothing moves while it's held");
		sth_hold(false);
		end = time(NULL) + 60;
		while (sh(cmd) != 0 && time(NULL) < end) usleep(300000);
		CK(sh(cmd) == 0, "and it arrives once it goes on");
		/* the shelf's notice, at 4 MB a second: out, then in */
		{
			int sy, ch, f1, l1;
			bool back;

			watch(12, "nothing going on", &sy, &ch, &f1, &l1, &back);
			CK(!sy, "says syncing with nothing to sync");
			snprintf(cmd, sizeof cmd, "curl -s -H 'Authorization: Bearer kb' -X PATCH -d '{\"maxRecvKbps\":4000,\"maxSendKbps\":4000,\"limitBandwidthInLan\":true}' http://127.0.0.1:18385/rest/config/options;"
			         "for i in 1 2 3 4 5 6; do head -c 10000000 /dev/urandom > %s/Saves/n$i.srm; done", card);
			sh(cmd);
			watch(75, "60 MB going out", &sy, &ch, &f1, &l1, &back);
			CK(sy > 100 && f1 < 60 && l1 > 60 && !back, "going out: %d%% to %d%%%s", f1, l1, back ? ", and back" : "");
			snprintf(cmd, sizeof cmd, "head -c 60000000 /dev/urandom > %s/Bsaves/in.srm; curl -s -H 'Authorization: Bearer kb' -X POST http://127.0.0.1:18385/rest/db/scan?folder=chaos-saves", base);
			sh(cmd);
			watch(75, "one 60 MB file coming in", &sy, &ch, &f1, &l1, &back);
			CK(sy > 100 && f1 < 60 && l1 > 60 && !back, "coming in: %d%% to %d%%%s", f1, l1, back ? ", and back" : "");
			watch(10, "after it", &sy, &ch, &f1, &l1, &back);
			CK(!sy, "still says syncing");
			/* a big folder looked through, one nobody shares */
			snprintf(cmd, sizeof cmd, "mkdir -p %s/Bios; truncate -s 8G %s/Bios/big.bin", card, card);
			sh(cmd);
			sth_folder_set(2, true);
			watch(25, "8 GB looked through", &sy, &ch, &f1, &l1, &back);
			CK(ch > 20 && !sy, "a long look isn't said");
			/* hundreds of looks while nobody asked (hours in Muse): the
			 * next long one is said all the same */
			snprintf(cmd, sizeof cmd, "K=$(cat %s/syncthing/apikey); rm -f %s/Bios/big.bin; for i in $(seq 1 180); do curl -s -H \"Authorization: Bearer $K\" -X POST http://127.0.0.1:%d/rest/db/scan; done; truncate -s 9G %s/Bios/big2.bin;"
			         "(curl -s -H \"Authorization: Bearer $K\" -X POST 'http://127.0.0.1:%d/rest/db/scan?folder=chaos-bios' >/dev/null 2>&1 &)", ud, card, STH_GUI_PORT, card, STH_GUI_PORT);
			sh(cmd);
			watch(30, "9 GB, after 180 scans unheard", &sy, &ch, &f1, &l1, &back);
			CK(ch > 20, "deaf after many events");
			snprintf(cmd, sizeof cmd, "rm -f %s/Bios/big2.bin", card);
			sh(cmd);
			sth_folder_set(2, false);
			snprintf(cmd, sizeof cmd, "rm -f %s/Bios/big.bin %s/Saves/n?.srm %s/Saves/in.srm; curl -s -H 'Authorization: Bearer kb' -X PATCH -d '{\"maxRecvKbps\":0,\"maxSendKbps\":0}' http://127.0.0.1:18385/rest/config/options", card, card, card);
			sh(cmd);
			sleep(15);
		}
		/* a save written in a game, the power off straight after it: there
		 * before the power goes (it went out at the next start, until
		 * 2.9.3-test) */
		{
			double took;
			sth_sent r;

			sth_hold(true);
			snprintf(cmd, sizeof cmd, "echo at-the-end > %s/Saves/game.srm; head -c 40000000 /dev/urandom > %s/Saves/big.srm", card, card);
			sh(cmd);
			sth_hold(false);
			r = away(15, &took);
			snprintf(cmd, sizeof cmd, "grep -q at-the-end %s && cmp -s %s/Saves/big.srm %s/Bsaves/big.srm", p, card, base);
			CK(r == STH_SENT_ALL && sh(cmd) == 0, "power off right after a game: the saves are there (%d, %.1f s)", (int)r, took);
			printf("  live: 40 MB and a save, sent before the power goes: %.1f s\n", took);
			r = away(15, &took);
			CK(r == STH_SENT_ALL && took < 3, "nothing to send: no wait (%d, %.1f s)", (int)r, took);
			printf("  live: with nothing to send: %.1f s\n", took);
			/* the other device off: not waited for */
			snprintf(cmd, sizeof cmd, "pkill -f '[h]ome=%s/B'; sleep 40", base);
			sh(cmd);
			r = away(15, &took);
			CK(r == STH_SENT_NOBODY && took < 3, "nobody on: no wait (%d, %.1f s)", (int)r, took);
			printf("  live: with nobody on: %.1f s\n", took);
			snprintf(cmd, sizeof cmd, "(STGUIAPIKEY=kb '%s' serve --home=%s/B --no-browser --no-restart --no-upgrade --gui-address=127.0.0.1:18385 >/dev/null 2>&1 &)", bin, base);
			sh(cmd);
			end = time(NULL) + 90;
			do { poll_info(&in, 5); } while (!(in.ndev && in.dev[0].connected) && time(NULL) < end);
		}
		poll_info(&in, 5);
		CK(in.ndev == 1 && in.dev[0].connected && in.folder[0].on, "connected, Saves on: %d %d %d",
		   in.ndev, in.ndev ? in.dev[0].connected : 0, in.folder[0].on);
		CK(sth_folder_set(2, true) && poll_info(&in, 5) && in.folder[2].on, "BIOS on");
		CK(sth_folder_set(2, false) && poll_info(&in, 5) && !in.folder[2].on, "and off");
		CK(sth_forget(bid) && poll_info(&in, 5) && in.ndev == 0, "forgotten");
	}
	sth_stop();
	CK(!sth_running(), "stopped");
	snprintf(cmd, sizeof cmd, "pkill -f 'home=%s/B'; rm -rf %s", base, base);
	sh(cmd);
	for (i = 0; i < 1; i++) {}
}

int main(void)
{
	const char *bin = getenv("STH_LIVE");

	pure();
	if (bin && *bin) live(bin);
	if (fails) { printf("syncthing: %d failures\n", fails); return 1; }
	printf("ok: Syncthing's answers read%s\n", bin && *bin ? ", and two of them paired and syncing" : "");
	return 0;
}

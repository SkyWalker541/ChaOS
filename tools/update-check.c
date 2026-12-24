/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: what src/update.c decides without a network - reading a release's
 * ChaOS-ota.txt, ordering versions, and what it makes of a card with a
 * download already on it. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/update.h"

static int fails;

static void ck(int cond, const char *what)
{
	if (!cond) { printf("  FAIL %s\n", what); fails++; }
}

static void put(const char *path, const char *text)
{
	FILE *f = fopen(path, "w");
	if (f) { fputs(text, f); fclose(f); }
}

#define SHA "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"

/* ---- a whole download, against a stand-in curl --------------------------
 *
 * What broke: a download damaged on the card was refused, rightly, and left
 * to the player ("didn't match", then it worked: a tester, 2026-12-23). It is
 * fetched again by itself, once. The stand-in (NET_CHECK_CURL) reads curl's
 * config, writes what its folder holds for the file asked, and damages as
 * many of the first downloads as damage says. */
#define CURL "/tmp/chaos-update-check-curl"

static int count(const char *path)
{
	FILE *f = fopen(path, "r");
	int n = 0, c;

	if (!f) return 0;
	while ((c = fgetc(f)) != EOF) n += c == '\n';
	fclose(f);
	return n;
}

static upd_state fetch(const char *d, int damage, bool small, int *asked)
{
	char p[512], cmd[2048];
	int i;

	snprintf(p, sizeof p, "%s/damage", d);
	snprintf(cmd, sizeof cmd, "%d\n", damage);
	put(p, cmd);
	snprintf(cmd, sizeof cmd, "rm -rf '%s/asked' '%s/card/.dev'", d, d);
	if (system(cmd) != 0) fails++;
	snprintf(p, sizeof p, "%s/card", d);
	snprintf(cmd, sizeof cmd, "%s/card/ChaOS", d);
	upd_init(p, cmd, "0.9.2", "2.1.1");
	ck(upd_check(), "the check starts");
	for (i = 0; i < 500 && upd_get() == UPD_CHECKING; i++) { upd_tick(false); usleep(10000); }
	ck(upd_get() == UPD_AVAILABLE, "and finds the update");
	ck(upd_download(small), "the download starts");
	for (i = 0; i < 1000 && (upd_get() == UPD_DOWNLOADING || upd_get() == UPD_UNPACKING); i++) {
		upd_tick(false);
		usleep(10000);
	}
	snprintf(p, sizeof p, "%s/asked", d);
	*asked = count(p);
	return upd_get();
}

static void damaged(void)
{
	char d[] = "/tmp/update-fetch-XXXXXX", cmd[4096];
	int small, n;
	FILE *f;

	printf("a download damaged on the card:\n");
	if (!mkdtemp(d)) { fails++; return; }
	snprintf(cmd, sizeof cmd,
	         "cd %s && mkdir -p card/ChaOS w/ChaOS && echo 0123abcd4567ef89 > card/ChaOS/SYSTEM && "
	         "echo new > w/ChaOS/tortos.elf && echo 0.9.3 > w/ChaOS/VERSION && tar -C w -cJf app ChaOS && "
	         "printf 'hsqs and the rest of a system' | xz > root && "
	         "printf 'version = 0.9.3\\nbase = 2.1.1\\nroot = r.squashfs.xz\\nsha256 = %%s\\nsize = 60\\n"
	         "system = 0123abcd4567ef89\\napp = a.tar.xz\\napp_sha256 = %%s\\napp_size = 60\\n' "
	         "$(sha256sum root | cut -c1-64) $(sha256sum app | cut -c1-64) > ota", d);
	if (system(cmd) != 0) { ck(0, "the stage"); return; }
	if (!(f = fopen(CURL, "w"))) { ck(0, "the stand-in curl"); return; }
	fprintf(f, "#!/bin/sh\n"
	        "u=$(sed -n 's/^url = \"\\(.*\\)\"/\\1/p' \"$2\"); o=$(sed -n 's/^output = \"\\(.*\\)\"/\\1/p' \"$2\")\n"
	        "cd %s || exit 1\n"
	        "case \"$u\" in\n"
	        "*ChaOS-ota.txt) cp ota \"$o\"; exit 0 ;;\n"
	        "*r.squashfs.xz) s=root ;;\n"
	        "*a.tar.xz) s=app ;;\n"
	        "*) exit 22 ;;\n"
	        "esac\n"
	        "cp $s \"$o\"; echo $s >> asked\n"
	        "if [ $(wc -l < asked) -le $(cat damage) ]; then printf X | dd of=\"$o\" bs=1 seek=20 conv=notrunc 2> /dev/null; fi\n"
	        "exit 0\n", d);
	fclose(f);
	chmod(CURL, 0755);
	for (small = 0; small < 2; small++) {
		ck(fetch(d, 0, small, &n) == UPD_READY && n == 1, "a good one: downloaded once");
		ck(fetch(d, 1, small, &n) == UPD_READY && n == 2, "damaged once: fetched again by itself, and ready");
		ck(upd_latest()->small == (bool)small, "the same kind of update as was asked for");
		ck(fetch(d, 2, small, &n) == UPD_FAILED && n == 2, "damaged twice: not a third time");
		ck(!strcmp(upd_error(), "Checksum didn't match"), "and said");
		snprintf(cmd, sizeof cmd, "%s/card/.dev/chaos-update.squashfs.xz", d);
		ck(access(cmd, F_OK) != 0, "the damaged one is gone from the card");
	}
	unlink(CURL);
	snprintf(cmd, sizeof cmd, "rm -rf '%s'", d);
	if (system(cmd) != 0) fails++;
}

int main(void)
{
	ota_info o;
	char dir[] = "/tmp/update-check-XXXXXX", p[256], q[256], msg[96];

	printf("ChaOS-ota.txt:\n");
	ck(ota_parse("# ChaOS\nversion = 0.8.0\nbase = 2.1.1\n"
	             "root = ChaOS-v0.8.0-brick-root.squashfs.xz\nsha256 = " SHA "\n"
	             "size = 37680452\nnotes = Updates over Wi-Fi\n", &o),
	   "a release's file reads");
	ck(!strcmp(o.version, "0.8.0") && !strcmp(o.base, "2.1.1") && o.size == 37680452 &&
	   !strcmp(o.notes, "Updates over Wi-Fi"), "every field, spaces trimmed");
	ck(!ota_parse("version = 0.8.0\nbase = 2.1.1\nroot = x.squashfs.xz\nsize = 1\n", &o),
	   "no checksum, no update");
	ck(!ota_parse("version = 0.8.0\nbase = 2.1.1\nroot = ../x.squashfs.xz\nsha256 = " SHA
	              "\nsize = 1\n", &o), "the root is a file name, not a path");
	ck(!ota_parse("version = 0.8.0\nbase = 2.1.1\nroot = x.squashfs.xz\nsha256 = 12\nsize = 1\n", &o),
	   "a checksum is 64 hex digits");
	ck(!ota_parse("version = latest\nbase = 2.1.1\nroot = x.squashfs.xz\nsha256 = " SHA
	              "\nsize = 1\n", &o), "a version is numbers");
	ck(!ota_parse("<html>Not Found</html>", &o), "and a web page is not one");

	printf("versions:\n");
	ck(ota_parse("version = 2.7.10-test\nbase = 2.1.1\nroot = x.squashfs.xz\nsha256 = " SHA
	             "\nsize = 1\n", &o) && !strcmp(o.version, "2.7.10-test"),
	   "an unnumbered test build's file reads (since 2.7.8-test1)");
	ck(!ota_parse("version = 2.7.10-tests\nbase = 2.1.1\nroot = x.squashfs.xz\nsha256 = " SHA
	              "\nsize = 1\n", &o), "but not a near miss");
	ck(ota_vercmp("0.10.0", "0.9.2") > 0, "0.10.0 is after 0.9.2");
	ck(ota_vercmp("0.7.1", "0.7.1") == 0, "the same is the same");
	ck(ota_vercmp("0.7", "0.7.1") < 0 && ota_vercmp("1.0.0", "0.99.9") > 0, "and the rest");
	/* ChaOS: test builds, before the release they lead to */
	ck(ota_vercmp("2.6.0-test1", "2.5.0") > 0, "a test of 2.6.0 is after 2.5.0");
	ck(ota_vercmp("2.6.0-test1", "2.6.0") < 0 && ota_vercmp("2.6.0", "2.6.0-test9") > 0,
	   "and before 2.6.0");
	ck(ota_vercmp("2.6.0-test10", "2.6.0-test9") > 0 && ota_vercmp("2.6.0-test2", "2.6.0-test2") == 0,
	   "tests in order");
	ck(ota_vercmp("2.6.1", "2.6.0-test3") > 0 && ota_vercmp("2.5.9", "2.6.0-test1") < 0, "and around them");
	/* Unnumbered test builds since 2.7.8-test1: the version itself goes up */
	ck(ota_vercmp("2.7.10-test", "2.7.9-test") > 0 && ota_vercmp("2.7.9-test", "2.7.8-test1") > 0,
	   "2.7.10-test after 2.7.9-test after 2.7.8-test1");
	ck(ota_vercmp("2.7.9", "2.7.9-test") > 0 && ota_vercmp("2.7.9-test", "2.7.8") > 0,
	   "2.7.9-test between 2.7.8 and 2.7.9");

	printf("the small update:\n");
	ck(ota_parse("version = 0.9.3\nbase = 2.1.1\nroot = r.squashfs.xz\nsha256 = " SHA "\nsize = 9\n"
	             "system = 0123abcd4567ef89\napp = ChaOS-v0.9.3-brick-app.tar.xz\napp_sha256 = " SHA
	             "\napp_size = 4000000\n", &o) && o.app_size == 4000000 && !strcmp(o.system, "0123abcd4567ef89"),
	   "its fields read");
	ck(ota_parse("version = 0.9.3\nbase = 2.1.1\nroot = r.squashfs.xz\nsha256 = " SHA "\nsize = 9\n"
	             "system = 0123abcd4567ef89\napp = ../x.tar.xz\napp_sha256 = " SHA "\napp_size = 4\n", &o) &&
	   !o.app[0] && !o.system[0] && !o.app_size, "a bad one is dropped, the whole one still good");
	ck(ota_parse("version = 0.9.3\nbase = 2.1.1\nroot = r.squashfs.xz\nsha256 = " SHA "\nsize = 9\n", &o) &&
	   !o.app[0], "and a release without one has none");

	printf("a small update installed:\n");
	{
		char d[] = "/tmp/update-app-XXXXXX", q2[2048], buf[64];
		FILE *f;
		if (!mkdtemp(d)) return 1;
		snprintf(q2, sizeof q2, "mkdir -p %s/ChaOS/overlays/GB %s/.dev/chaos-app/ChaOS/overlays/GB "
		         "%s/.dev/chaos-app/Licenses && echo old > %s/ChaOS/tortos.elf && echo 0.9.2 > %s/ChaOS/VERSION "
		         "&& echo mine > %s/ChaOS/keep && echo new > %s/.dev/chaos-app/ChaOS/tortos.elf "
		         "&& echo 0.9.3 > %s/.dev/chaos-app/ChaOS/VERSION && echo sh > %s/.dev/chaos-app/ChaOS/launch.sh "
		         "&& echo png > %s/.dev/chaos-app/ChaOS/overlays/GB/n.png && echo lic > %s/.dev/chaos-app/Licenses/ChaOS.md "
		         "&& printf '0.9.3\\napp\\n' > %s/.dev/chaos-update.version",
		         d, d, d, d, d, d, d, d, d, d, d, d);
		if (system(q2) != 0) fails++;
		snprintf(q2, sizeof q2, "%s/ChaOS", d);
		upd_init(d, q2, "0.9.2", "2.1.1");
		ck(upd_get() == UPD_READY && upd_latest()->small, "found waiting, small");
		ck(upd_arm(), "installed");
		snprintf(q2, sizeof q2, "%s/ChaOS/tortos.elf", d);
		f = fopen(q2, "r"); buf[0] = 0; if (f) { if (!fgets(buf, sizeof buf, f)) buf[0] = 0; fclose(f); }
		ck(!strcmp(buf, "new\n"), "the new launcher in place");
		snprintf(q2, sizeof q2, "%s/ChaOS/VERSION", d);
		f = fopen(q2, "r"); buf[0] = 0; if (f) { if (!fgets(buf, sizeof buf, f)) buf[0] = 0; fclose(f); }
		ck(!strcmp(buf, "0.9.3\n"), "and its version");
		snprintf(q2, sizeof q2, "%s/ChaOS/keep", d);
		ck(access(q2, F_OK) == 0, "a file it doesn't carry left alone");
		snprintf(q2, sizeof q2, "%s/ChaOS/overlays/GB/n.png", d);
		ck(access(q2, F_OK) == 0, "subfolders too");
		snprintf(q2, sizeof q2, "%s/Licenses/ChaOS.md", d);
		ck(access(q2, F_OK) == 0, "and the notices beside ChaOS/");
		snprintf(q2, sizeof q2, "%s/.dev/chaos-app", d);
		ck(access(q2, F_OK) != 0, "the download cleared away");
		snprintf(q2, sizeof q2, "rm -rf %s", d);
		if (system(q2) != 0) fails++;
	}

	printf("a card with a download on it:\n");
	if (!mkdtemp(dir)) { perror("mkdtemp"); return 1; }
	snprintf(p, sizeof p, "%s/.dev", dir); mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/.dev/root-update.squashfs", dir); put(p, "hsqs....");
	snprintf(q, sizeof q, "%s/.dev/chaos-update.version", dir); put(q, "0.8.0\n");
	upd_init(dir, dir, "0.7.1", "2.1.1");
	ck(upd_get() == UPD_READY && !strcmp(upd_latest()->version, "0.8.0"),
	   "a newer one waiting is ready to install");
	ck(upd_row_value() && !strcmp(upd_row_value(), "0.8.0 ready"), "and the menu row says so");
	ck(!upd_announce(msg, sizeof msg), "ready is not announced: it is the player's already");
	ck(upd_remove() && access(p, F_OK) != 0 && access(q, F_OK) != 0,
	   "Remove Download removes it");

	put(p, "hsqs....");
	put(q, "0.8.0\n");
	upd_init(dir, dir, "0.8.0", "2.1.1");
	ck(upd_get() != UPD_READY && access(p, F_OK) != 0 && access(q, F_OK) != 0,
	   "one already installed is cleared away");
	printf("a full install of the version running, a repair:\n");
	{
		char r[300];

		snprintf(r, sizeof r, "%s/.dev/chaos-update.repair", dir);
		snprintf(p, sizeof p, "%s/.dev/root-update.squashfs", dir); put(p, "hsqs....");
		put(q, "0.8.0\nfull\n");
		put(r, "");
		upd_init(dir, dir, "0.8.0", "2.1.1");
		ck(upd_get() == UPD_READY && !upd_latest()->small, "waits while its root does");
		unlink(p);
		upd_init(dir, dir, "0.8.0", "2.1.1");
		ck(upd_get() != UPD_READY && access(q, F_OK) != 0 && access(r, F_OK) != 0,
		   "and is done once the boot has written it");

		/* 2026-11-23: an update downloaded here, then the same version put on
		 * with ChaOS Installer, asked to be installed again */
		printf("an update downloaded, then installed another way:\n");
		put(p, "hsqs....");
		put(q, "0.8.0\nfull\n");
		upd_init(dir, dir, "0.8.0", "2.1.1");
		ck(upd_get() != UPD_READY, "isn't offered: the version running is it");
		ck(access(p, F_OK) != 0 && access(q, F_OK) != 0, "and is cleared away");
		put(p, "hsqs....");
		put(q, "0.8.0-test2\nfull\n");
		upd_init(dir, dir, "0.8.0-test2", "2.1.1");
		ck(upd_get() != UPD_READY && access(p, F_OK) != 0, "a test build the same");
		put(p, "hsqs....");
		put(q, "0.8.0-test2\nfull\n");
		upd_init(dir, dir, "0.8.0", "2.1.1");
		ck(upd_get() != UPD_READY && access(p, F_OK) != 0,
		   "and an older one than the version running, the release after a test");
	}

	snprintf(p, sizeof p, "%s/BASE", dir); put(p, "2.2.0\n");
	upd_init(dir, dir, "0.8.0", "2.1.1");
	ck(!strcmp(upd_base(), "2.2.0"), "the card's BASE says which TortOS it is on");

	/* 2026-12-05: Public 2.8.5 has no Pro Detect, and a Brick Pro on the
	 * Public channel was offered it: installed, the Pro starts to a white
	 * screen. A Pro takes only a release whose base carries "+p". */
	printf("a Brick Pro and a release without Pro Detect:\n");
	{
		ota_info r;

		snprintf(p, sizeof p, "%s/BASE", dir); put(p, "2.3.0+p3\n");
		upd_init(dir, dir, "2.8.8-test", "2.3.0");
		upd_set_pro(false);
		ck(!upd_not_for_this_device("2.9.0", "2.3.0"), "a Brick takes anything");
		upd_set_pro(true);
		ck(upd_not_for_this_device("2.9.0", "2.3.0"), "a Pro refuses a base without +p");
		ck(!upd_not_for_this_device("2.9.0", "2.3.0+p3"), "and takes one with it, Public or not");
		ck(upd_not_for_this_device("2.8.5", NULL) && !upd_not_for_this_device("2.8.9-test", NULL),
		   "with no base known, a test build, and no Public one before 2.8.11");
		ck(upd_not_for_this_device("2.8.10", NULL) && upd_not_for_this_device("2.7.7", NULL),
		   "the last Public releases without Pro Detect are refused");
		/* 2026-12-12: Public 2.8.11 carries Pro Detect; an image of it sent
		 * through ChaOS Wire (no base) was refused as Public */
		ck(!upd_not_for_this_device("2.8.11", NULL) && !upd_not_for_this_device("2.9.0", NULL) &&
		   !upd_not_for_this_device("3.0.0", NULL), "and Public from 2.8.11 on is taken");
		ck(upd_not_for_this_device(NULL, NULL) && upd_not_for_this_device("", NULL),
		   "no version, no base: refused");
		ck(upd_not_for_this_device("2.8.5", ""), "an empty base is no base");

		ck(ota_parse("version = 2.9.0\nbase = 2.3.0\nroot = r.squashfs.xz\nsha256 = " SHA "\nsize = 9\n"
		             "system = s\napp = ChaOS-v2.9.0-brick-app.tar.xz\napp_sha256 = " SHA
		             "\napp_size = 4\n", &r), "a newer Public release reads");
		ck(upd_judge(&r) == UPD_CURRENT && upd_latest_not_here(), "on a Pro it is not offered");
		ck(!r.root[0] && !r.app[0] && !r.small && !r.can_small, "and nothing of it can be fetched");
		ck(!strcmp(r.version, "2.9.0"), "but it is named, so Updates can say why");

		ck(ota_parse("version = 2.8.9-test\nbase = 2.3.0+p3\nroot = r.squashfs.xz\nsha256 = " SHA
		             "\nsize = 9\n", &r), "a newer test build reads");
		ck(upd_judge(&r) == UPD_AVAILABLE && !upd_latest_not_here() && r.root[0],
		   "and is offered to a Pro as before");
		ck(ota_parse("version = 2.8.5\nbase = 2.3.0\nroot = r.squashfs.xz\nsha256 = " SHA
		             "\nsize = 9\n", &r), "an older Public release reads");
		ck(upd_judge(&r) == UPD_CURRENT && !upd_latest_not_here(),
		   "and is simply older: up to date, not 'not for Brick Pro'");

		upd_set_pro(false);
		ck(ota_parse("version = 2.9.0\nbase = 2.3.0\nroot = r.squashfs.xz\nsha256 = " SHA
		             "\nsize = 9\n", &r) && upd_judge(&r) == UPD_INSTALLER && r.root[0],
		   "on a Brick, the same Public release is offered (another base: ChaOS Installer)");

		/* One waiting on the card from before, version only */
		upd_set_pro(true);
		snprintf(p, sizeof p, "%s/.dev/root-update.squashfs", dir); put(p, "hsqs....");
		put(q, "2.9.0\nfull\n");
		upd_init(dir, dir, "2.8.8-test", "2.3.0");
		ck(upd_get() == UPD_READY && !upd_arm() && upd_error()[0],
		   "a Public download already waiting isn't installed on a Pro, and says why");
		upd_remove();
		upd_set_pro(false);
	}

	snprintf(p, sizeof p, "rm -rf %s", dir);
	if (system(p) != 0) fails++;
	damaged();
	if (fails) { printf("%d FAILED\n", fails); return 1; }
	printf("ok: every check passed\n");
	return 0;
}

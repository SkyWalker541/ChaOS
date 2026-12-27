/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef CHAOS_UPDATE_H
#define CHAOS_UPDATE_H

/* ChaOS: updates over Wi-Fi, from MENU > Updates.
 *
 * HOW AN UPDATE GOES ON. plastron's boot already knows how (its rootswitch,
 * in the initramfs on the boot partition): a new root at
 * .dev/root-update.squashfs on the games partition, and a file named
 * root-update on the boot partition, and the next boot writes the new root
 * over the root partition before anything has mounted it, reads it back, and
 * removes both. A write cut short leaves both, so the boot after tries again.
 * Then init.d/tortos sees a newer ChaOS in the new root and copies it onto the
 * card, as it does after ChaOS Installer's Update. This file gets the new root
 * there and asks for that boot; nothing here writes the system itself.
 *
 * WHAT IS FETCHED. Each release carries ChaOS-ota.txt, at the fixed address
 * of the latest release's downloads:
 *
 *     version = 0.8.0
 *     base    = 2.1.1          the TortOS release its boot partition is
 *     root    = ChaOS-v0.8.0-brick-root.squashfs.xz
 *     sha256  = <its SHA-256>
 *     size    = <its bytes>
 *     notes   = <one line>
 *
 * A release on another base may need a new boot partition (kernel, its
 * initramfs, the boot loader), which only ChaOS Installer writes, so it is
 * named and not offered. The download is checked against sha256 and then
 * unpacked (xz checks its own contents too); a mismatch removes it.
 *
 * NOTHING IS AUTOMATIC BUT THE QUESTION. Once a boot, when Wi-Fi is up, the
 * launcher asks whether there is a newer ChaOS and, if so, says so once on the
 * shelf and on the menu's row. Downloading and installing are the player's,
 * from the menu; a finished download waits on the card until they come back
 * to install it or remove it.
 *
 * No SDL here: tools/update-check.c links it. */

#include <stdbool.h>

typedef struct {
	char version[32];
	char base[32];
	char root[160];
	char sha256[65];
	long long size;
	char notes[160];
	/* The small update (ChaOS 0.9.2 on): ChaOS's own files alone, for a card
	 * whose system (ChaOS/SYSTEM) is the release's - see chaos-image.sh */
	char system[24];
	char app[160];
	char app_sha256[65];
	long long app_size;
	bool can_small;   /* this card can take the small one (its system is the release's) */
	bool small;       /* the one chosen: upd_download's */
} ota_info;

/* Parse ChaOS-ota.txt. False when a field it needs is missing or wrong; the
 * small update's fields are optional, and dropped when not all good. */
bool ota_parse(const char *text, ota_info *o);

/* Compare dotted versions, "0.10.0" after "0.9.2": <0, 0, >0. A test build
 * ("2.6.0-test1") comes before its release, after the tests before it. */
int ota_vercmp(const char *a, const char *b);

/* ChaOS: the testing channel (MENU > About ChaOS > Update Channels > Pre-Release): the
 * check takes the newest test build as well as the newest release, whichever
 * is newer. Off by default; the caller keeps the setting. */
void upd_set_testing(bool on);
bool upd_testing(void);

typedef enum {
	UPD_IDLE,         /* not asked yet */
	UPD_CHECKING,
	UPD_CURRENT,      /* asked: this is the latest */
	UPD_AVAILABLE,    /* a newer one, on this base */
	UPD_INSTALLER,    /* a newer one, on another base: ChaOS Installer */
	UPD_DOWNLOADING,
	UPD_UNPACKING,    /* checking and unpacking the download */
	UPD_READY,        /* on the card, waiting to be installed */
	UPD_FAILED        /* the last step failed: upd_error says why */
} upd_state;

/* Where things go. card is P_CARD (the games partition's mount), root the
 * ChaOS folder, version the running one (CHAOS_VERSION), base the TortOS
 * release built on when ChaOS/BASE does not say. Once, at start. */
void upd_init(const char *card, const char *root, const char *version,
              const char *base);

/* Moves things along: reaps what finished, starts the next step. Called from
 * every loop that runs for long (the shelf, the Updates screen). `online`
 * starts the once-a-boot check. Returns true when the state changed. */
bool upd_tick(bool online);

/* ChaOS: a Brick Pro boots only a release that carries Pro Detect
 * (dist/brick/plastron), whose base, as ChaOS-ota.txt and ChaOS/BASE give
 * it, ends "+p<rev>" (release.yml's cardbase). Every Pre-Release does, and
 * every Public one from 2.8.11; Public 2.8.10 on a Pro is a white screen.
 * Told once, at start, whether this is a Pro (it has two sticks). */
void upd_set_pro(bool pro);
/* The first Public release with Pro Detect (the maintainer, 2026-12-12). */
#define CHAOS_PRO_PUBLIC "2.8.11"
/* Whether `version` on `base` would leave this device unable to start: only
 * ever on a Pro. With no base known (an image a computer sent through ChaOS
 * Wire), a test build is taken, and a Public release from CHAOS_PRO_PUBLIC
 * on; an older Public one is refused. */
bool upd_not_for_this_device(const char *version, const char *base);
/* The check found a newer release this device can't take (above): it is
 * left as up to date, Latest names that release, and nothing installs it. */
bool upd_latest_not_here(void);
/* The state a release read from GitHub leaves this card in (update.c). */
upd_state upd_judge(ota_info *o);

upd_state   upd_get(void);
const ota_info *upd_latest(void);   /* valid from UPD_AVAILABLE on */
const char *upd_error(void);
/* The last FAILED was a check's (no answer from GitHub), not a download's or
 * an install's: for ChaOS Transfer, which asks again rather than reporting an
 * update that was never started as one that didn't work */
bool upd_check_failed(void);
const char *upd_base(void);         /* the base this card is on */
/* The bytes the update to the latest downloads: the small one's or the
 * whole system's */
long long   upd_size(void);
long long   upd_size_of(bool small);
/* 0..100 while downloading or unpacking */
int         upd_percent(void);
/* ChaOS: whether the download has begun arriving; before that it is still
 * connecting (GitHub's redirect, a new release's first request) */
bool        upd_receiving(void);

/* What the player asks for. Each returns false, with upd_error set, when it
 * cannot be done now. */
bool upd_check(void);
/* Update (small: ChaOS's own files, when can_small) or Full Install (the
 * whole system, ChaOS's files copied fresh from it at the next boot). Full
 * Install is offered for the version already installed too, to repair it.
 * Either keeps games, saves and settings: they are not ChaOS's files. */
bool upd_download(bool small);
void upd_cancel(void);
/* ChaOS: true while a game runs - a download stops, keeping what it has, and
 * unpacking freezes - and false after, when both carry on. */
void upd_hold(bool hold);               /* a download or unpack in progress */
void upd_let_go(void);                  /* held, and this process is ending: ended */
bool upd_remove(void);               /* a finished download, unwanted */
/* The boot partition told to install it at the next boot. The caller then
 * restarts the device (launch.sh's /tmp/chaos_reboot). */
bool upd_arm(void);

/* Asked to check or download with no network: says which - the radio off,
 * or on and not connected - the way any other failure is said. */
void upd_offline(bool radio_off);

/* Once per newer version found by the boot's check: true the first time it
 * is asked, so the shelf says so once. */
bool upd_announce(char *out, int outn);

/* For screenshots (--updates): the screen in a state, with made-up facts. */
void upd_demo(upd_state s, const char *version, const char *error);
void upd_demo_not_here(void);   /* --updates 2xx: a Brick Pro's view */

/* What's new in the latest release (its ChaOS-notes.txt), once fetched;
 * NULL until then. Fetched by upd_tick whenever a newer version is known and
 * the network is up. */
const char *upd_notes(void);

/* For the menu row: "0.8.0 available", "0.8.0 ready", "downloading 40%", or
 * NULL when there is nothing to say. */
const char *upd_row_value(void);

#endif

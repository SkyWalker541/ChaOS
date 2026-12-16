/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Wi-Fi: saved networks wpa_supplicant can read back (ChaOS, 2026-12-16).
 *
 * What broke, found against wpa_supplicant 2.11's own reader:
 *  - a network name or password holding a quote and, after it, a "#" was
 *    saved as a line wpa_supplicant can't read (its comment rule pairs the
 *    quotes): at the next start it refused the whole file and didn't start,
 *    so Wi-Fi was gone for every network;
 *  - a network joined with a 64-digit hex key was asked for as WPA2 and WPA3
 *    together, and wpa_supplicant won't save a WPA3 network with no password,
 *    so it was left out of the file and forgotten at the next start.
 *
 *     wificonf-check                  the cases below; exit 0 when all pass
 *     wificonf-check arg SSID PSK     what wifi_connect gives set_network's psk,
 *                                     a tab, and "key" or "password"
 *     wificonf-check repair FILE      wificonf_repair; prints the count
 *     wificonf-check pmk SSID PSK     the key, as wpa_passphrase computes it
 * tools/wificonf-live.py drives the real wpa_supplicant with the first two.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/wificonf.h"
#include "../src/wifi.h"

static int fails;
#define CK(cond, what) do { int ck_ = !!(cond); printf("  %s  %s\n", ck_ ? "ok  " : "FAIL", what); if (!ck_) fails++; } while (0)

static char *slurp(const char *p)
{
	FILE *f = fopen(p, "r");
	static char b[8192];
	size_t n;

	if (!f) return NULL;
	n = fread(b, 1, sizeof b - 1, f);
	fclose(f);
	b[n] = '\0';
	return b;
}

int main(int argc, char **argv)
{
	char k[80];

	if (argc == 4 && !strcmp(argv[1], "arg")) {
		bool key = wificonf_psk_arg(argv[2], argv[3], k, sizeof k);
		printf("%s\t%s\n", k, key ? "key" : "password");
		return 0;
	}
	if (argc == 4 && !strcmp(argv[1], "pmk")) {
		wificonf_psk_hex(argv[3], (const unsigned char *)argv[2], strlen(argv[2]), k);
		printf("%s\n", k);
		return 0;
	}
	if (argc == 3 && !strcmp(argv[1], "repair")) {
		int n = wificonf_repair(argv[2]);
		printf("%d\n", n);
		return n < 0;
	}

	/* The key: IEEE 802.11i's own examples (H.4.1) */
	wificonf_psk_hex("password", (const unsigned char *)"IEEE", 4, k);
	CK(!strcmp(k, "f42c6fc52df0ebef9ebb4b90b38a5f902e83fe1b135a70e23aed762e9710a12e"),
	   "the key of \"password\" on IEEE (802.11i H.4.1)");
	wificonf_psk_hex("ThisIsAPassword", (const unsigned char *)"ThisIsASSID", 11, k);
	CK(!strcmp(k, "0dc0d6eb90555ed6419756b9a15ec3e3209b63df707dd508d14581f8982721af"),
	   "the key of \"ThisIsAPassword\" on ThisIsASSID");

	/* What survives wpa_supplicant's reader */
	CK(wificonf_line_survives("\tssid=\"Home\""), "a plain name");
	CK(wificonf_line_survives("\tpsk=\"pa\"ss\"word\""), "quotes with no #");
	CK(wificonf_line_survives("\tpsk=\"pass#word\""), "a # with no quote");
	CK(wificonf_line_survives("\tpsk=\"a\"b\"c#d\""), "a # after an even count of quotes inside");
	CK(!wificonf_line_survives("\tpsk=\"ab\"c#def\""), "a quote, then a #: cut");
	CK(!wificonf_line_survives("\tssid=\"Q\"Hash#x\""), "a name the same way");
	CK(wificonf_line_survives("\tpsk=\"$PATH`x`\\\\;'\""), "shell characters and backslashes");

	/* What wifi_connect hands set_network */
	CK(wificonf_psk_arg("Home", "password", k, sizeof k) == false && !strcmp(k, "\"password\""),
	   "a password goes quoted");
	CK(wificonf_psk_arg("z", "0123456789abcdef0123456789ABCDEF0123456789abcdef0123456789abcdef", k, sizeof k) &&
	   !strcmp(k, "0123456789abcdef0123456789ABCDEF0123456789abcdef0123456789abcdef"),
	   "64 hex digits go as the key, unquoted (and WPA2 only)");
	CK(wificonf_psk_arg("IEEE", "ab\"c#def", k, sizeof k) && strlen(k) == 64 && !strchr(k, '"'),
	   "a password that wouldn't read back goes as its key");
	CK(wificonf_psk_arg("x", "p\xc3\xa4ssw\xc3\xb6rd\xf0\x9f\x98\x80", k, sizeof k) == false,
	   "accents and emoji go as the password");

	/* What WPA takes */
	CK(!wifi_psk_ok("1234567") && wifi_psk_ok("12345678"), "8 bytes at least");
	CK(wifi_psk_ok("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa") &&
	   !wifi_psk_ok("zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz"),
	   "63 at most, 64 only as hex");
	CK(wifi_psk_ok("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"), "64 hex digits");
	CK(!wifi_psk_ok("\xf0\x9f\x98\x80\xf0\x9f\x98\x80\xf0\x9f\x98\x80\xf0\x9f\x98\x80"
	                "\xf0\x9f\x98\x80\xf0\x9f\x98\x80\xf0\x9f\x98\x80\xf0\x9f\x98\x80"
	                "\xf0\x9f\x98\x80\xf0\x9f\x98\x80\xf0\x9f\x98\x80\xf0\x9f\x98\x80"
	                "\xf0\x9f\x98\x80\xf0\x9f\x98\x80\xf0\x9f\x98\x80\xf0\x9f\x98\x80"),
	   "16 emoji are 64 bytes: too long");

	/* What a scan's flags ask for */
	CK(wifi_flags_kind("[WPA2-PSK-CCMP][ESS]") == 1, "WPA2 Personal: a password");
	CK(wifi_flags_kind("[WPA2-SAE-CCMP][ESS]") == 1, "WPA3 Personal: a password");
	CK(wifi_flags_kind("[WPA2-PSK+SAE-CCMP][ESS]") == 1, "WPA2/WPA3 mixed: a password");
	CK(wifi_flags_kind("[WPA-PSK-TKIP+CCMP][WPA2-PSK-CCMP][ESS]") == 1, "WPA/WPA2 mixed: a password");
	CK(wifi_flags_kind("[WPA2-EAP+PSK-CCMP][ESS]") == 1, "Enterprise with Personal beside it: a password");
	CK(wifi_flags_kind("[WPA2-EAP-CCMP][ESS]") == 2, "Enterprise: not ours to join");
	CK(wifi_flags_kind("[WEP][ESS]") == 2, "WEP: not ours to join");
	CK(wifi_flags_kind("[WPA2-OWE-CCMP][ESS]") == 2, "OWE: not ours to join");
	CK(wifi_flags_kind("[ESS]") == 0 && wifi_flags_kind("") == 0, "open");

	/* A file an older ChaOS left unreadable, mended */
	{
		char p[] = "/tmp/wificonf-XXXXXX", pmk[65], line[128];
		int fd = mkstemp(p);
		FILE *f = fd >= 0 ? fdopen(fd, "w") : NULL;
		char *b;
		struct stat a, z;

		if (!f) return 2;
		fputs("ctrl_interface=/var/run/wpa_supplicant\nupdate_config=1\n\n"
		      "network={\n\tssid=\"IEEE\"\n\tpsk=\"ab\"c#def\"\n\tkey_mgmt=WPA-PSK SAE\n\tieee80211w=1\n}\n\n"
		      "network={\n\tssid=\"Q\"Hash#x\"\n\tkey_mgmt=NONE\n}\n\n"
		      "network={\n\tssid=\"Home\"\n\tpsk=\"password\"\n\tkey_mgmt=WPA-PSK\n}\n", f);
		fclose(f);
		CK(wificonf_repair(p) == 3, "three lines mended (the key_mgmt too)");
		CK(strstr(slurp(p), "\tkey_mgmt=WPA-PSK\n\tieee80211w=1\n}\n\nnetwork={\n\tssid=5122") != NULL,
		   "WPA2 only where the password went as its key: SAE with no password is dropped at the next save");
		b = slurp(p);
		wificonf_psk_hex("ab\"c#def", (const unsigned char *)"IEEE", 4, pmk);
		snprintf(line, sizeof line, "\tpsk=%s\n", pmk);
		CK(b && strstr(b, line), "the password, as its key on its own network");
		CK(b && strstr(b, "\tssid=5122486173682378\n"), "the name, as hex");
		CK(b && strstr(b, "\tssid=\"Home\"\n\tpsk=\"password\"\n"), "a good network as it was");
		CK(b && strstr(b, "ctrl_interface=/var/run/wpa_supplicant\nupdate_config=1\n"), "the header as it was");
		stat(p, &a);
		CK(wificonf_repair(p) == 0, "mended once: nothing more to do");
		stat(p, &z);
		CK(a.st_ino == z.st_ino && a.st_mtime == z.st_mtime, "and the file not rewritten");
		CK((z.st_mode & 0777) == 0600, "still readable by root only");
		unlink(p);
		CK(wificonf_repair("/tmp/wificonf-none-here") == 0, "no file: nothing to do");
	}

	if (fails) { printf("wificonf: %d failed\n", fails); return 1; }
	printf("ok: saved networks read back\n");
	return 0;
}

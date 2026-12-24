/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TORTOS_WIFI_H
#define TORTOS_WIFI_H

#include <stdbool.h>

/* WiFi, over the stock wpa_supplicant.
 *
 * TortOS ships no supplicant and no DHCP client of its own. The device has
 * wpa_supplicant, wpa_cli, udhcpc and iw already, procd supervises the
 * supplicant, and /usr/share/udhcpc/default.script already knows how to put
 * an address on an interface. All of that is firmware, and the whole of this
 * file is talking to it rather than replacing it -- the same position taken
 * on volume and brightness, and for the same reason.
 *
 * Everything here is a no-op returning failure on the host build. The shelf
 * has to keep running under `make native` with no radio anywhere near it.
 */

#define WIFI_SSID_MAX  33     /* 32 octets plus the terminator */
#define WIFI_MAX_NETS  24

typedef struct {
	char ssid[WIFI_SSID_MAX];
	int  signal;              /* dBm, less negative is stronger */
	bool secured;             /* needs a passphrase */
	bool known;               /* already saved in wpa_supplicant.conf */
	bool unsupported;         /* ChaOS: Enterprise, WEP or OWE: no password of ours joins it */
} wifi_net;

typedef enum {
	WIFI_OFF,                 /* the supplicant is not running */
	WIFI_IDLE,                /* running, not associated */
	WIFI_CONNECTING,
	WIFI_CONNECTED
} wifi_state;

/* Start or stop the stock service. `wifi_up` is idempotent and waits for the
 * control socket, so a caller can treat it as "make wifi usable". */
bool wifi_up(void);
void wifi_down(void);

/* Trigger a scan and read the results, strongest first, one entry per SSID.
 * Returns the count, or -1 if the supplicant is not reachable. Hidden
 * networks are dropped: without an SSID there is nothing to show or select. */
int wifi_scan(wifi_net *out, int max);

/* The networks the supplicant already holds, with no scan and no radio time.
 * Instant, so a screen can show something while a scan runs. `signal` is 0 and
 * meaningless: a saved network is not necessarily in range. */
int wifi_known(wifi_net *out, int max);

/* A scan the caller does not wait for. A full scan takes several seconds by
 * design - the weak networks arrive last, and cutting it short drops exactly
 * the ones somebody is looking for - so this splits the waiting out.
 *
 *   wifi_scan_start()  kick it off; false if the supplicant is not answering
 *   wifi_scan_poll()   0 running, 1 results ready, -1 no scan running.
 *                      Safe every frame: it does nothing until its next
 *                      second is due.
 *   wifi_scan_take()   fill the array from the results poll reported ready
 *
 * wifi_scan() above is these three with the waiting put back in. */
bool wifi_scan_start(void);
int  wifi_scan_poll(void);
int  wifi_scan_take(wifi_net *out, int max);

/* ChaOS: the poll's rule, apart from wpa_cli so tools/menu-check.c can test
 * it. What broke (the maintainer, 2026-12-10): Wi-Fi switched on showed the
 * saved networks, then an empty list until the screen was left and opened
 * again. Switched on, the supplicant scans for its saved networks at once,
 * so the screen's own "scan" was turned away busy; the results it then read
 * were scan_results' heading alone, and the heading was counted as a
 * network: two equal counts, "settled", and nothing heard replaced the saved
 * networks.
 *
 *   wifi_scan_networks()  the networks in scan_results' output, its heading
 *                         not counted
 *   wifi_scan_settle()    one second's look: 1 when the scan has settled
 *                         (the same count of networks, more than none, two
 *                         looks running; or the ninth look), else 0 */
typedef struct { int last, stable, ticks; } wifi_settle;
int wifi_scan_networks(const char *results);
int wifi_scan_settle(wifi_settle *s, int networks);
/* ChaOS: scan_results' text into networks, one per name, the strongest
 * `max` (it destroys `text`), for tools/menu-check.c */
int wifi_parse_results(char *text, wifi_net *out, int max);

/* Associate, and on success write the credential to wpa_supplicant.conf and
 * take a DHCP lease. `psk` may be NULL or empty for an open network. Blocking,
 * with an internal timeout. */
bool wifi_connect(const char *ssid, const char *psk);

/* Current state. `ssid` and `ip` may be NULL. */
wifi_state wifi_status(char *ssid, int ssid_cap, char *ip, int ip_cap);

/* ChaOS: for this thread, the flag that ends what it is waiting for (radio.c) */
void wifi_quit_flag(const _Atomic bool *quit);

/* Drop a saved network and forget its credential. */
bool wifi_forget(const char *ssid);

/* ChaOS: what a scan's flags say a network takes: 0 open, 1 a password
 * (WPA, WPA2 or WPA3 Personal), 2 a kind ChaOS can't join (Enterprise's
 * 802.1X, WEP, OWE): asked for a password, it could never connect */
int wifi_flags_kind(const char *flags);

/* ChaOS: wpa_supplicant's saved networks mended (wificonf.h), before the
 * boot starts it: lines rewritten, 0 none, -1 an error */
int wifi_mend(void);

/* ChaOS: 8 to 63 bytes, or 64 hex digits (the key itself): what WPA takes */
bool wifi_psk_ok(const char *psk);

#endif

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: what Wi-Fi and Bluetooth are doing, asked away from the screen.
 *
 * What broke (2.9.0, reported 2026-12-24): MENU could take seconds to open.
 * Building it asked wpa_cli and bluetoothctl and waited for both before a row
 * was drawn: 6 s for a bluetoothctl with no bluetoothd to talk to yet (a boot
 * with Bluetooth on), as long as a slow wpa_cli took, and again at once after
 * a slow answer, so the open menu stood still too.
 *
 * The rule: a screen never waits for something in the background. It draws
 * the last answer and asks for a newer one; a row whose own answer has never
 * come says "checking". One thread for Wi-Fi and one for Bluetooth, so
 * neither waits for the other. They ask only when a screen does, and sleep
 * otherwise: nothing of theirs starts during a game.
 *
 * Until radio_start (--shot, the checks) everything is answered in place. */
#ifndef CHAOS_RADIO_H
#define CHAOS_RADIO_H

#include "bt.h"
#include "wifi.h"

#define RADIO_AGE_MS 2000     /* an answer older than this is asked for again */

typedef struct {
	wifi_state st;
	char       ssid[WIFI_SSID_MAX];
	char       ip[64];
	unsigned   seq;           /* counts the answers; 0, none yet */
} radio_wifi;

typedef struct {
	bt_state  st;             /* bt_status's; never BT_STARTING */
	bool      starting;       /* stopped, and the start script is running */
	bool      listed;         /* dev is all BlueZ knows, not only the bonds */
	int       n;
	bt_device dev[BT_MAX];
	unsigned  seq;
} radio_bt;

void radio_start(void);

/* As the launcher closes: whatever they are waiting for is ended, so no
 * program of theirs is left on the card as it is let go. Half a second at
 * most, a twentieth as a rule, nothing when they are idle. */
void radio_stop(void);

/* The last answer, and a newer one asked for when it is older than age_ms.
 * Never waits. False while there has never been one (*out is then "off").
 * `meant_on` is the Bluetooth setting: only then is a start looked for.
 * `list` wants every device in range; false too until an answer has them. */
bool radio_wifi_get(radio_wifi *out, unsigned age_ms);
bool radio_bt_get(radio_bt *out, bool meant_on, bool list, unsigned age_ms);

/* Something was just changed, or a screen about this very thing opened: an
 * answer on its way is out of date and dropped, a new one asked for now. */
void radio_wifi_changed(void);
void radio_bt_changed(bool meant_on, bool list);

/* Whether the answer held was asked for since the last _changed */
bool radio_wifi_fresh(void);
bool radio_bt_fresh(void);

/* Wait for one that was, `ms` at most: only for a screen's own answer, short,
 * or behind a panel that says what it is doing. True when it came. */
bool radio_wifi_wait(unsigned ms);
bool radio_bt_wait(unsigned ms);

/* The Wi-Fi screen's scan. radio_scan_poll says what is new since the last
 * call, and copies it to `out` (WIFI_MAX_NETS of them): */
enum { RADIO_SCAN_NONE, RADIO_SCAN_SAVED, RADIO_SCAN_DONE, RADIO_SCAN_FAILED };
void radio_scan_start(void);
void radio_scan_stop(void);
int  radio_scan_poll(wifi_net *out, int *n);

#endif

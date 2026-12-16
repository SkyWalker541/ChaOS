/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: wpa_supplicant's saved networks, kept readable by wpa_supplicant.
 *
 * wpa_supplicant writes a network's name and password into its config in
 * double quotes, as they are, with nothing escaped, and strips a "#" comment
 * from each line it reads back by pairing the quotes (src/utils/config.c,
 * wpa_config_get_line, 2.10 and 2.11). A value holding a quote and, after
 * it, a "#" is written in a form it can't read: at the next start it refuses
 * the whole file and doesn't start, and Wi-Fi is gone for every network until
 * the file is mended by hand (found 2026-12-16, against wpa_supplicant 2.11).
 *
 * These are the pieces that mend it: whether a line survives the read, a
 * password's key (what wpa_passphrase computes), and a pass over the file
 * that rewrites any line that wouldn't survive in a form that does. No
 * radio, no wpa_cli: a host check drives them (tools/wificonf-check.c). */
#ifndef WIFICONF_H
#define WIFICONF_H

#include <stdbool.h>
#include <stddef.h>

/* The line as wpa_supplicant's reader leaves it is the line as written:
 * nothing cut as a comment. Leading and trailing white space aside. */
bool wificonf_line_survives(const char *line);

/* The 256-bit key of a WPA passphrase for a network name (PBKDF2-HMAC-SHA1,
 * 4096 rounds, IEEE 802.11i), as 64 lowercase hex digits. */
void wificonf_psk_hex(const char *passphrase, const unsigned char *ssid,
                      size_t ssid_len, char out[65]);

/* What wifi_connect hands set_network's psk for `psk` on network `ssid`:
 * 64 hex digits are the key itself, unquoted; a password that would be saved
 * as a line wpa_supplicant can't read back goes as its key; any other, the
 * password in quotes. True when it went as a key (WPA2 only: WPA3 needs the
 * password itself). `out` holds at least 66 bytes. */
bool wificonf_psk_arg(const char *ssid, const char *psk, char *out, size_t n);

/* Every line of `path` that wouldn't survive, rewritten so it does: a name
 * as hex, a password as its key, a WPA3 password (sae_password) as hex;
 * any other line as it is. In place,
 * through a temporary file renamed over it, and only when something changed.
 * The number of lines rewritten, 0 for none (or no file), -1 on an error. */
int wificonf_repair(const char *path);

#endif

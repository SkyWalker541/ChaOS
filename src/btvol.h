/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TORTOS_BTVOL_H
#define TORTOS_BTVOL_H
#include <stdbool.h>

/* Set a headset's own volume, 0..127 - AVRCP absolute volume, the headset
 * applying its own curve - through bluealsa's A2DP control for that one
 * device. `sink` is the PCM name launch.sh publishes, bt_AA_BB_CC_DD_EE_FF
 * (bt_pcm_name in bt-alsa.sh), from which the address is read back. False
 * when there is no such control: not connected, or not a headset name.
 *
 * One mixer open per call, so it is for changes, not for every frame. */
bool btvol_set(const char *sink, int level);

/* ChaOS: who turns a headset's sound down: itself (its own volume, as above),
 * or bluealsa before sending it ("software"), for one that takes no volume. In
 * the second the same level, btvol_set's, moves it, so games, Muse, ports and
 * Dreamcast all do, and nothing is turned down twice. bluealsa remembers it
 * for the headset. */
bool btvol_soft(const char *sink, bool on);

/* Which of the two: `fix` the player's own choice for this headset (Volume
 * Fix), `word` what btplayer found ("has", "none", "" not known yet). 1
 * software, 0 the headset, -1 leave it as it is. */
static inline int btvol_mode(bool fix, const char *word)
{
	if (fix) return 1;
	if (word[0] == 'n') return 1;
	return word[0] == 'h' ? 0 : -1;
}

#endif

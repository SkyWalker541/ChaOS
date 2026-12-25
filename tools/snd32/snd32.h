/* SPDX-License-Identifier: GPL-3.0-or-later */
/* As an additional permission under section 7 of the GNU GPL version 3, you
 * may load or link this file with a game or other program under any license,
 * and share the result, without that program having to be under the GPL. This
 * file itself stays under the GPL. */
/* ChaOS: sound for 32-bit ports. ALSA's plugins and what they share are per
 * kind of program: a 32-bit one can load neither the headset's plugin nor
 * ChaOS's that follows it (tools/alsafollow). So a 32-bit port's ALSA has one
 * device (plugin.c), and what is played there a 64-bit program (player.c)
 * plays on the default every other port has: mixer, headset or both.
 *
 * One player for each device opened, ended with it. The samples are in memory
 * both see, a ring of the size the port asked for; the commands and their
 * answers go over a socket. */
#ifndef CHAOS_SND32_H
#define CHAOS_SND32_H
#include <stdint.h>

enum { S_SET = 1, S_PREPARE, S_START, S_STOP, S_DRAIN };
/* Each command has a number and its answer the same: one that came too late
 * to be waited for isn't taken for the next one's */
struct answer { int32_t r; uint32_t n; };
struct ask { uint32_t version, n, op, rate, channels, period, buffer; };
#define SND32_VERSION 1

/* Frames counted from the last prepare, round 2^32 */
struct snd32 {
	_Alignas(64) uint32_t written;          /* by the port */
	_Alignas(64) uint32_t played;           /* by the player: heard, or as good as */
	int32_t xrun;                           /* it ran dry */
	_Alignas(64) int16_t ring[];            /* buffer * channels */
};
#define S_LOAD(p)     __atomic_load_n(p, __ATOMIC_ACQUIRE)
#define S_STORE(p, v) __atomic_store_n(p, v, __ATOMIC_RELEASE)
#define S_SIZE(frames, channels) (sizeof(struct snd32) + (size_t)(frames) * (channels) * 2)
#define S_FRAMES_MAX (1u << 17)
#endif

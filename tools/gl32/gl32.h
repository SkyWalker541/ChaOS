/* SPDX-License-Identifier: GPL-3.0-or-later */
/* As an additional permission under section 7 of the GNU GPL version 3, you
 * may load or link this file with a game or other program under any license,
 * and share the result, without that program having to be under the GPL. This
 * file itself stays under the GPL. */
/* ChaOS: OpenGL ES 2 for 32-bit ports. The Brick's PowerVR driver is 64-bit
 * alone, so a 32-bit program can't load it. client.c is a 32-bit libEGL and
 * libGLESv2 that load like any other; the first call starts server.c, a
 * 64-bit program, which makes the same calls on the real driver.
 *
 * A thread that draws has a channel of its own: memory shared with the helper,
 * and there a thread that does what it asks, in order. So each side's threads
 * and contexts match one to one, and the driver sees what it would have seen.
 *
 * In a channel, calls are written one after another round a ring, and a call
 * with nothing to give back isn't waited for. One that has (a name, an error,
 * pixels) waits for the helper to reach it. Both are of the same build and
 * the same file system: nothing here is a format to keep. */
#ifndef CHAOS_GL32_H
#define CHAOS_GL32_H

#include <linux/futex.h>
#include <stdint.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include "ops.h"

#define GL32_VERSION 1
#define RING  (8u << 20)        /* a power of two */
#define INLINE_MAX (RING / 8)   /* more is staged, a piece at a time */
#define REPLY (256u << 10)

struct shared {
	/* written by the client: how far it has said, and whether it sleeps */
	_Alignas(64) uint32_t head;
	uint32_t client_waits;
	/* and by the helper: how far it has done, the answers given, frames */
	_Alignas(64) uint32_t tail;
	uint32_t server_waits;
	uint32_t answers;       /* what the client sleeps on, asking */
	uint32_t frames;        /* and on frames shown */
	uint32_t ret, ret2;     /* a call's own answer; ret2, bytes in reply[] */
	uint32_t closed;        /* by either side */
	_Alignas(64) unsigned char reply[REPLY];
	_Alignas(64) unsigned char ring[RING];
};

/* A call in the ring: this, its words, and what it read, from a multiple of 8.
 * The whole a multiple of 16, this structure's size, so that what is left
 * before the ring's end always holds one, and never across that end. */
struct call {
	uint16_t op, words;
	uint32_t bytes;         /* the payload's; STAGED: it is what was staged */
	uint32_t size;          /* the whole, this included */
	uint32_t flags;
};
#define CALL_STAGED 1
#define CALL_NULL   2           /* the pointer was NULL */

#define UP8(x) (((x) + 7u) & ~7u)
#define UP16(x) (((x) + 15u) & ~15u)
#if defined __arm__ || defined __aarch64__
#define PAUSE() __asm__ volatile("yield")
#else
#define PAUSE() __asm__ volatile("" ::: "memory")
#endif

/* EGL's calls, all waited for, in OP_EGL's first word */
enum { E_GETDISPLAY, E_INITIALIZE, E_TERMINATE, E_CONFIGS, E_CHOOSE, E_ATTRIB, E_CONTEXT, E_NOCONTEXT,
       E_WINDOW, E_PBUFFER, E_NOSURFACE, E_CURRENT, E_INTERVAL, E_STRING, E_QSURFACE, E_QCONTEXT, E_ERROR,
       E_RELEASE, E_SURFATTR };

/* OP_STREAM, before a draw whose vertices or indices are the program's own
 * memory: how to find them in the payload, which starts with this */
struct stream_attr { uint32_t index, size, type, norm, stride, offset; };
struct stream_head { uint32_t n, element, ix, ixbytes; struct stream_attr a[16]; };

static inline uint32_t load(const uint32_t *p) { return __atomic_load_n(p, __ATOMIC_SEQ_CST); }
static inline void store(uint32_t *p, uint32_t v) { __atomic_store_n(p, v, __ATOMIC_SEQ_CST); }
static inline uint32_t fbits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static inline float bitsf(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

/* Both sides are other programs to each other: never the private kind. The
 * kernel's own timespec, whichever size of time this side's libc has. */
static inline void futex_wake(uint32_t *p) { syscall(SYS_futex, p, FUTEX_WAKE, 1 << 30, NULL, NULL, 0); }
static inline void futex_wait(uint32_t *p, uint32_t was, long ms)
{
	struct { long s, ns; } t = { ms / 1000, ms % 1000 * 1000000L };

	syscall(SYS_futex, p, FUTEX_WAIT, was, &t, NULL, 0);
}
#endif

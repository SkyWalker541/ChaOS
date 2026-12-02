/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: snprintf's result, held to its buffer.
 *
 * A path cut short at its buffer's end names some other file, and opening,
 * writing or deleting that one is wrong, so code that builds a path asks
 * fits() and gives up on it when it didn't. Text where a cut end is only
 * cosmetic - a name on screen, a log line - says so with cut_ok(). Either
 * way the compiler's -Wformat-truncation, which warned at each of these
 * (2.8.0, 79 places), knows the result was looked at. */
#ifndef CHAOS_FITS_H
#define CHAOS_FITS_H

#include <stdbool.h>
#include <stddef.h>

static inline bool fits(int n, size_t size) { return n >= 0 && (size_t)n < size; }
/* Not (void)n: GCC inlines that, sees the result dropped and warns anyway
 * (gcc 13, native and aarch64, -O1/-O2/-Os). An empty asm on a branch is a
 * use it can't see through, and compiles to nothing. */
static inline void cut_ok(int n) { if (n < 0) __asm__ volatile(""); }

#endif

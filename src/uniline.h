/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: where a line of text may end with no space there: between Japanese
 * and Chinese characters, by their own rules (none starts with 、 or ends
 * with 「). Everything that wraps text asks here (wrap_text, readpage.c, the
 * made-up cards). */
#ifndef CHAOS_UNILINE_H
#define CHAOS_UNILINE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The character at `s`, and its bytes in *n: always at least one, never past
 * the text's NUL. A byte that is no UTF-8 is itself one, U+FFFD. */
uint32_t ul_char(const char *s, int *n);
/* May a line end before s[i], which starts a character? Not told of spaces:
 * the caller knows those. */
bool ul_break(const char *s, size_t i);
/* A mark that is drawn on the character before it, or joins two: a line or a
 * cut never starts with one */
bool ul_mark(uint32_t c);
/* The end of the whole character after s[i], with the marks on it */
size_t ul_next(const char *s, size_t i, size_t len);

#endif

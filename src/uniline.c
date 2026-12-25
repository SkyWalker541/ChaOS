/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "uniline.h"

uint32_t ul_char(const char *str, int *n)
{
	const unsigned char *s = (const unsigned char *)str;
	uint32_t c;
	int k, i;

	*n = 1;
	if (s[0] < 0x80) return s[0];
	if ((s[0] & 0xE0) == 0xC0)      { c = s[0] & 0x1F; k = 1; }
	else if ((s[0] & 0xF0) == 0xE0) { c = s[0] & 0x0F; k = 2; }
	else if ((s[0] & 0xF8) == 0xF0) { c = s[0] & 0x07; k = 3; }
	else return 0xFFFD;
	for (i = 1; i <= k; i++) {
		if ((s[i] & 0xC0) != 0x80) return 0xFFFD;
		c = c << 6 | (s[i] & 0x3F);
	}
	if (c < (k == 1 ? 0x80u : k == 2 ? 0x800u : 0x10000u) || c > 0x10FFFF ||
	    (c >= 0xD800 && c < 0xE000))
		return 0xFFFD;
	*n = k + 1;
	return c;
}

/* Written without spaces, a line ending anywhere: Han, kana and their marks */
static bool cjk(uint32_t c)
{
	return (c >= 0x2E80 && c <= 0x312F) || (c >= 0x31A0 && c <= 0x9FFF) ||
	       (c >= 0xF900 && c <= 0xFAFF) || (c >= 0xFF00 && c <= 0xFFEF) ||
	       (c >= 0x20000 && c <= 0x3FFFF);
}

static bool in(const uint16_t *set, uint32_t c)
{
	for (; *set; set++) if (*set == c) return true;
	return false;
}

bool ul_mark(uint32_t c)
{
	if (c < 0x300) return false;
	return c <= 0x36F || (c >= 0x483 && c <= 0x489) || (c >= 0x591 && c <= 0x5BD) || c == 0x5BF ||
	       (c >= 0x610 && c <= 0x61A) || (c >= 0x64B && c <= 0x65F) || c == 0x670 ||
	       /* Indic, Thai, Lao, Tibetan, Burmese and Khmer: signs and vowels */
	       (c >= 0x900 && c <= 0xD7F && ((c & 0x7F) <= 0x03 || ((c & 0x7F) >= 0x3C && (c & 0x7F) <= 0x57 &&
	                                                          (c & 0x7F) != 0x3D && (c & 0x7F) != 0x50))) ||
	       (c >= 0xD81 && c <= 0xD83) || (c >= 0xDCA && c <= 0xDDF) ||
	       c == 0xE31 || (c >= 0xE33 && c <= 0xE3A) || (c >= 0xE47 && c <= 0xE4E) ||
	       c == 0xEB1 || (c >= 0xEB3 && c <= 0xEBC) || (c >= 0xEC8 && c <= 0xECD) ||
	       (c >= 0xF71 && c <= 0xFBC && c != 0xF85) || (c >= 0x102B && c <= 0x103E) ||
	       (c >= 0x1160 && c <= 0x11FF) ||   /* the rest of a Korean syllable written in pieces */
	       (c >= 0x17B4 && c <= 0x17D3) || (c >= 0x1AB0 && c <= 0x1AFF) || (c >= 0x1DC0 && c <= 0x1DFF) ||
	       c == 0x200D || (c >= 0x20D0 && c <= 0x20FF) || c == 0x3099 || c == 0x309A ||
	       (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0xFE20 && c <= 0xFE2F) || (c >= 0x1F3FB && c <= 0x1F3FF);
}

bool ul_break(const char *s, size_t i)
{
	/* never first on a line: closing marks, small kana, the long mark */
	static const uint16_t first[] = { ')', ',', '.', ':', ';', '!', '?', ']', '}', '%',
		0x2019, 0x201D, 0x2026, 0x3001, 0x3002, 0x3005, 0x3009, 0x300B, 0x300D, 0x300F, 0x3011,
		0x3015, 0x301C, 0x303B, 0x3041, 0x3043, 0x3045, 0x3047, 0x3049, 0x3063, 0x3083, 0x3085,
		0x3087, 0x308E, 0x3095, 0x3096, 0x309B, 0x309C, 0x309D, 0x309E, 0x30A1, 0x30A3, 0x30A5,
		0x30A7, 0x30A9, 0x30C3, 0x30E3, 0x30E5, 0x30E7, 0x30EE, 0x30F5, 0x30F6, 0x30FB, 0x30FC,
		0x30FD, 0x30FE, 0xFF01, 0xFF05, 0xFF09, 0xFF0C, 0xFF0E, 0xFF1A, 0xFF1B, 0xFF1F, 0xFF3D,
		0xFF5D, 0xFF5E, 0xFF61, 0xFF63, 0xFF64, 0xFF65, 0xFF70, 0 };
	/* never last: opening ones */
	static const uint16_t last[] = { '(', '[', '{', '$', 0x2018, 0x201C, 0x3008, 0x300A, 0x300C,
		0x300E, 0x3010, 0x3014, 0xFF08, 0xFF3B, 0xFF5B, 0xFF62, 0 };
	uint32_t a, b;
	size_t j = i;
	int n;

	if (!i || !s[i]) return false;
	do j--; while (j && ((unsigned char)s[j] & 0xC0) == 0x80);
	a = ul_char(s + j, &n);
	b = ul_char(s + i, &n);
	if (!cjk(a) && !cjk(b)) return false;
	return !ul_mark(b) && !in(first, b) && !in(last, a);
}

size_t ul_next(const char *s, size_t i, size_t len)
{
	uint32_t c = 0;
	int n;

	if (i >= len) return len;
	do {
		c = ul_char(s + i, &n);
		i += (size_t)n;
		/* what is joined to it by a joiner is part of it too */
	} while (i < len && (c == 0x200D || ul_mark(ul_char(s + i, &n))));
	return i < len ? i : len;
}

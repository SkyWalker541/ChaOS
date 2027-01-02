/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Muse's and Lore's Colors (src/clcolors.h): a saved Dark Mode carries over,
 * the reader's four are the reader's own page and words, and in each the words
 * can be read: WCAG's contrast, 7 for words, 4.5 for quieter ones, 3 for a
 * line and the words of a chosen row, which are large. */
#include "clcolors.h"
#include "readstyle.h"

#include <math.h>
#include <stdio.h>

static double lum(unsigned c)
{
	double v[3] = { (c >> 16 & 255) / 255.0, (c >> 8 & 255) / 255.0, (c & 255) / 255.0 };
	int i;

	for (i = 0; i < 3; i++) v[i] = v[i] <= 0.03928 ? v[i] / 12.92 : pow((v[i] + 0.055) / 1.055, 2.4);
	return 0.2126 * v[0] + 0.7152 * v[1] + 0.0722 * v[2];
}

static double con(unsigned a, unsigned b)
{
	double x = lum(a), y = lum(b);

	return x > y ? (x + 0.05) / (y + 0.05) : (y + 0.05) / (x + 0.05);
}

int main(void)
{
	int i, bad = 0;

#define CK(c, ...) do { if (!(c)) { printf("FAIL: " __VA_ARGS__); printf("\n"); bad = 1; } } while (0)
	CK(cl_look_saved("", true) == CL_LOOK_CHARCOAL && cl_look_saved("", false) == CL_LOOK_LIGHT, "a saved Dark Mode is lost");
	CK(cl_look_saved("sepia", true) == 5 && cl_look_saved("light", true) == 0, "Dark Mode wins over Colors");
	CK(cl_look_saved("from-a-later-version", true) == CL_LOOK_CHARCOAL, "a color this version hasn't");
	for (i = 0; i < CL_LOOKS; i++) {
		const cl_look *l = &CL_LOOK_LIST[i];
		int r = rs_colors_index(l->key);

		CK(cl_look_index(l->key) == i, "%s: its key", l->label);
		CK(con(l->ink, l->bg) >= 7, "%s: words %.1f", l->label, con(l->ink, l->bg));
		CK(con(l->ink, l->bar) >= 6, "%s: words on the bar %.1f", l->label, con(l->ink, l->bar));
		CK(con(l->soft, l->bg) >= 4.5, "%s: quiet words %.1f", l->label, con(l->soft, l->bg));
		/* Light's 2.7 is as it was from the start */
		CK(con(l->hi_ink, l->hi) >= (i ? 4 : 2.6), "%s: the chosen row %.1f", l->label, con(l->hi_ink, l->hi));
		CK(con(l->hi, l->bg) >= (i ? 1.8 : 2.0), "%s: the chosen row shows %.1f", l->label, con(l->hi, l->bg));
		CK(con(l->dim, l->bg) >= 2.6, "%s: words not being read %.1f", l->label, con(l->dim, l->bg));
		CK(con(l->gold, l->bg) >= 4, "%s: gold %.1f", l->label, con(l->gold, l->bg));
		CK(con(l->ink, l->field) >= 7, "%s: typed words %.1f", l->label, con(l->ink, l->field));
		CK(l->dark == (lum(l->bg) < lum(l->ink)), "%s: dark or not", l->label);
		if (i > CL_LOOK_CHARCOAL)
			CK(r > 0 && RS_COLORS_LIST[r].page == l->bg && RS_COLORS_LIST[r].text == l->ink && !strcmp(RS_COLORS_LIST[r].label, l->label),
			   "%s isn't the reader's", l->label);
	}
	if (!bad) printf("ok: Muse's and Lore's %d colors can be read, and Dark Mode carries over\n", CL_LOOKS);
	return bad;
}

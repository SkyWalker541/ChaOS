/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: from the save or from where it was left - see resumepick.h */
#include "resumepick.h"
#include "rahash.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

/* A card's dates go by two seconds, and the two files are written a moment
 * apart: closer than this says nothing */
#define APART_S 3

void rsp_note(const char *srm, char out[RSP_NOTE])
{
	struct stat st;
	char md5[40];

	out[0] = '\0';
	if (stat(srm, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0) return;
	if (ra_md5_file(srm, md5)) snprintf(out, RSP_NOTE, "%.32s", md5);
}

bool rsp_save_newer(const char *srm, const char *state, const char *noted)
{
	struct stat a, b;
	char now[RSP_NOTE];

	if (stat(state, &b) != 0 || b.st_size <= 0) return false;   /* nothing to resume anyway */
	if (stat(srm, &a) != 0 || !S_ISREG(a.st_mode) || a.st_size <= 0) return false;
	if (a.st_mtime < b.st_mtime + APART_S) return false;
	rsp_note(srm, now);
	/* one that can't be read is no reason to leave the resume */
	return now[0] && strcmp(now, noted ? noted : "") != 0;
}

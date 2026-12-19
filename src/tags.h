/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef TORTOS_TAGS_H
#define TORTOS_TAGS_H

#include <stdbool.h>

/* WHAT A BOOK'S FIRST FILE SAYS IT IS (#103). The four fields that name a
 * book, read from an ID3v2 tag at the front of an MP3 (versions 2.2, 2.3 and
 * 2.4) or from the ilst of an M4A or M4B, as UTF-8, empty where the file has
 * none. Lore's names come from these before a folder's name.
 *
 * Its own small reader rather than FFmpeg, which the launcher does not link:
 * a few hundred bytes from the front of the file, or from wherever an MP4
 * keeps its tags, never the audio. Measured on the Brick's card with the cache
 * dropped, 2026-11-16: about 1 ms a book, and 3 to 5 ms for an M4B whose tags
 * come after the audio.
 *
 * A file the reader does not understand, or a damaged one, is a file with no
 * tags: false, and every field empty. Pure: no SDL, nothing but the file, so
 * tools/tags-check.c can hand it files it builds. */
typedef struct {
	char title[128], artist[128], album[128], album_artist[128];
	/* ChaOS: for Muse Classic's lists (the iPod work): the track and disc
	 * numbers (0 when the file has none), the genre, the composer and the
	 * year, from ID3v2, an MP4's ilst, or a FLAC's, an Ogg Vorbis' or an
	 * Opus' comments. A book's four names come from the same reads as
	 * before. */
	int  track, disc;
	char genre[64], composer[128], year[8];
	/* ChaOS: the file carries a picture of its own (ID3's APIC or PIC, an
	 * MP4's covr, a FLAC PICTURE block, an Ogg METADATA_BLOCK_PICTURE), so
	 * Album Art leaves a Single that has one alone (the separate review,
	 * 2026-12-19). Only that one is there; the picture isn't read. */
	bool picture;
} file_tags;

bool tags_read(const char *path, file_tags *out);

#endif

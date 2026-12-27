#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: which screens' buttons may move what is playing. What broke: L1 and R1
# skipped songs, and started them, from Muse's and Lore's lists and Cover Flow,
# and Left and Right moved through the song there (the maintainer, 2026-12-26).
# Now Playing's screen and a read-along book's words are the only two: a call
# to skip or to seek anywhere else in src/main.c fails this.
cd "$(dirname "$0")/.." || exit 1
awk '
	/^[a-z].*\(.*[^;]$/ && !/^(typedef|struct|enum|union)/ { fn = $0; sub(/\(.*/, "", fn); sub(/.*[ *]/, "", fn) }
	/^[ \t]+.*(musec_next|musec_prev|musec_seek_by|np_transport|shoulder)\(/ && !/^[ \t]*(\/\*|\*)/ {
		seen[fn]++
		if (fn !~ /^(np_transport|muse_now_screen|lore_read_screen|rd_step|shoulder)$/) {
			print "FAIL: " fn " moves what is playing: src/main.c:" NR ": " $0; bad = 1
		}
	}
	END {
		if (!seen["np_transport"] || !seen["lore_read_screen"]) { print "FAIL: the two screens that may were not found"; bad = 1 }
		if (!bad) print "ok: only Now Playing and a book'"'"'s words skip and seek"
		exit bad
	}' src/main.c

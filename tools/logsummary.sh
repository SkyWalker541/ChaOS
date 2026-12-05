#!/bin/sh
# ChaOS: the part of a card's logs worth reading, so a report starts from a
# page rather than every log: each session's version, every error, warning,
# crash and kill, what each port said about itself (its "ChaOS:" lines and
# its last lines), and the logs' sizes. Runs anywhere with a POSIX shell:
# on the card's folder from a computer, or on a Download logs pack unpacked.
#
#   tools/logsummary.sh CARD_OR_LOGS_DIR [MAX_LINES]
#
# Reads only; masks nothing itself, so share the log pack (src/logpack.c
# masks it), not this, with anyone else.
D=${1:?usage: tools/logsummary.sh CARD_OR_LOGS_DIR [MAX_LINES]}
MAX=${2:-40}
L=$D/.userdata/brick/logs
P=$D/.userdata/brick/ports/logs
[ -d "$L" ] || L=$D
[ -d "$P" ] || P=$D/ports/logs

echo "== sessions (newest first)"
for f in "$L"/chaos.log "$L"/chaos.log.[1-9]; do
	[ -f "$f" ] && grep -m1 'logs: session' "$f" | sed "s|^|$(basename "$f"): |"
done

echo
echo "== errors, warnings, crashes (newest session, at most $MAX)"
[ -f "$L/chaos.log" ] &&
	grep -inE 'error|fail|warn|crash|segfault|killed|oom|timeout|timed out|could not|couldn.t|refus' "$L/chaos.log" |
	grep -v 'setting:' | tail -n "$MAX"

echo
echo "== ports, newest first"
if [ -d "$P" ]; then
	ls -t "$P"/*.log 2> /dev/null | head -8 | while IFS= read -r f; do
		echo "-- $(basename "$f") ($(head -1 "$f" | cut -c1-40))"
		grep -E '^ChaOS|pvrfb: (tried|no EGL)|Could not open|ALSA lib|Killed|Segmentation|exited' "$f" | head -n 15
		echo "   last lines:"
		tail -n 4 "$f" | sed 's/^/   /'
	done
fi

echo
echo "== kernel: oops, out of memory, I/O errors"
[ -f "$L/kernel.log" ] &&
	grep -iE 'oops|panic|out of memory|killed process|i/o error|mmc.*error|undervolt' "$L/kernel.log" | tail -n 10

echo
echo "== sizes"
du -sh "$L" "$P" 2> /dev/null

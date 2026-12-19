#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: check-teecap. res/ports/bin/tee, the ports' tee: everything on to
# stdout, each file at most 8 MB and a line saying so, -a appending, a file
# emptied first without it. What broke: a port's own tee to log.txt wrote
# 800 MB to a card (Doukutsu-rs, reported 2026-12-19). Run with BusyBox's
# awk too when there is one (CHAOS_AWK), the Brick's.
set -u
T=$(mktemp -d)
TEE=$(cd "$(dirname "$0")/.." && pwd)/res/ports/bin/tee
bad=0
fail() { echo "FAIL: $*"; bad=1; }
# 10 MB of lines, 100 bytes each
awk 'BEGIN { for (i = 0; i < 104858; i++) printf "%099d\n", i }' > "$T/in"
echo old > "$T/log.txt"
sh "$TEE" "$T/log.txt" "$T/second log.txt" < "$T/in" > "$T/out"
cmp -s "$T/in" "$T/out" || fail "stdout is not everything that came in"
s=$(wc -c < "$T/log.txt")
[ "$s" -le 8500000 ] && [ "$s" -ge 8388000 ] || fail "the log is $s bytes, not about 8 MB"
tail -n 1 "$T/log.txt" | grep -q 'the log stops here' || fail "no line saying where it stopped"
grep -q '^old$' "$T/log.txt" && fail "without -a the old log was kept"
cmp -s "$T/log.txt" "$T/second log.txt" || fail "a second file (with a space) differs"
echo kept > "$T/a.txt"
printf 'one\ntwo\n' | sh "$TEE" -a "$T/a.txt" > /dev/null
[ "$(cat "$T/a.txt")" = "$(printf 'kept\none\ntwo')" ] || fail "-a did not append"
printf 'x\n' | sh "$TEE" -i > "$T/o2" && [ "$(cat "$T/o2")" = x ] || fail "no file, -i: not just stdout"
# a file that can't be written: said, left out, the rest still written and
# everything passed on (the separate review: awk stopped, the port died)
printf 'p\nq\n' | sh "$TEE" "$T/no/such/dir/log.txt" "$T/ok.txt" > "$T/o3" 2> "$T/e3"
[ "$(cat "$T/o3")" = "$(printf 'p\nq')" ] || fail "an unwritable file stopped stdout"
[ "$(cat "$T/ok.txt")" = "$(printf 'p\nq')" ] || fail "an unwritable file stopped the others"
grep -q "can't be written" "$T/e3" || fail "an unwritable file not said"
printf 'p\n' | sh "$TEE" "$T/no/such/dir/log.txt" > /dev/null 2>&1 && fail "an unwritable file: exit 0, GNU tee's is 1"
printf 'p\n' | sh "$TEE" "$T/ok.txt" > /dev/null 2>&1 || fail "all written: not exit 0"
# -a over runs: at most 8 MB and the line, however many runs (the review)
: > "$T/ap.txt"
for r in 1 2 3; do sh "$TEE" -a "$T/ap.txt" < "$T/in" > /dev/null; done
s=$(wc -c < "$T/ap.txt")
[ "$s" -le 8500000 ] || fail "-a over three runs left $s bytes"
[ "$(grep -c 'the log stops here' "$T/ap.txt")" = 1 ] || fail "-a: the stop line not once"
# an option after a file name is an option, as GNU tee takes it
echo kept > "$T/b.txt"
printf 'z\n' | sh "$TEE" "$T/b.txt" -a > /dev/null
[ "$(cat "$T/b.txt")" = "$(printf 'kept\nz')" ] || fail "-a after the file name not taken"
[ -e "$T/-a" ] && fail "-a made a file"
rm -rf "$T"
[ $bad = 0 ] && echo "ok: the ports' tee caps each log at 8 MB and passes everything on"
exit $bad

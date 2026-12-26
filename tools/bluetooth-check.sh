#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: make check-bluetooth-state. Where pairings are kept
# (tools/chaos-bluetooth.sh), run from the changed script itself with
# stand-ins for mount and the card. What broke: a card with no plastron-state
# partition kept nothing, and every pairing was undone (2026-12-26).
ROOT=$(cd "$(dirname "$0")/.." && pwd)
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
bad=0
ck() { if [ "$1" = "$2" ]; then echo "ok   $3"; else echo "FAIL $3: got [$1], not [$2]"; bad=1; fi; }
cp "$ROOT/tools/fixtures/bluetooth-2.3.0" "$T/b"; cp "$ROOT/tools/fixtures/datapart-2.3.0" "$T/d"
sh "$ROOT/tools/chaos-bluetooth.sh" "$T/b" "$T/d" || exit 1
sed "s#^STATE=.*#STATE=$T/state#; s#/sys/class/block#$T/block#; s#/proc/mounts#$T/mounts#; s#/dev/kmsg#$T/said#; /^case \"\\\$1\" in/,\$d" "$T/b" > "$T/s"
mkdir -p "$T/bin" "$T/state" "$T/ud"
# mount says yes to a whole image (its ext4 magic) and to the partition
cat > "$T/bin/mount" <<'S'
#!/bin/sh
for a; do from=$to; to=$a; done
echo "$from" >> "$T/did"
[ ! -e "$T/slow" ] || sleep 0.3
[ ! -e "$T/no-loop" ] || case "$from" in *.img) exit 1 ;; esac
case "$from" in /dev/*) [ ! -e "$T/badpart" ] && if [ -e "$T/once" ]; then rm "$T/once"; false; fi ;; *) [ "$(od -An -tx1 -j1080 -N2 "$from" | tr -d ' ')" = 53ef ] ;; esac || exit 1
echo "$from $to ext4 rw 0 0" >> "$T/mounts"
S
chmod +x "$T/bin/mount"
go() { rm -f "$T/did" "$T/said"; : > "$T/mounts"
	T=$T PATH="$T/bin:$PATH" USERDATA_PATH="$T/ud" CHAOS_KMSG="$T/said" CHAOS_BT_LOCK="$T/lock" CHAOS_BT_EMPTY="$ROOT/dist/brick/bluetooth-state.gz" \
		${SH:-sh} -c '. "$1"; state' x "$T/s" 2>/dev/null; }
part() { mkdir -p "$T/block/mmcblk0p3"; echo "PARTNAME=$1" > "$T/block/mmcblk0p3/uevent"; }
for SH in sh "busybox sh"; do
	command -v ${SH%% *} > /dev/null || continue
	rm -rf "$T/ud"/* "$T/block" "$T/badpart" "$T/no-loop"
	part plastron-state; go; ck "$? $(cat "$T/did") $(ls "$T/ud")" "0 /dev/mmcblk0p3 " "$SH: a card with the partition uses it, and has no file"
	part other; go; ck "$? $(cat "$T/did")" "0 $T/ud/bluetooth.img" "$SH: without, a file on the card"
	ck "$(cat "$T/said")" "bluetooth: pairings in a file on the card (partitions: other )" "$SH: said, with the names there are"
	# one slow start: the partition asked again before a file is made for good
	rm "$T/ud/bluetooth.img"; part plastron-state; : > "$T/once"; go; ck "$? $(tail -n 1 "$T/did") $(ls "$T/ud")" "0 /dev/mmcblk0p3 " "$SH: a partition that comes a moment late is used"; part other; go
	echo mark >> "$T/ud/bluetooth.img"; go; ck "$? $(tail -c 5 "$T/ud/bluetooth.img")" "0 mark" "$SH: and the same file at the next start"
	# his card has the partition, unfound by name: were it found one day,
	# the headsets paired in the file would be gone (2026-12-26)
	part plastron-state; go; ck "$? $(cat "$T/did")" "0 $T/ud/bluetooth.img" "$SH: a card with the file goes on with it, the partition there or not"
	rm "$T/ud/bluetooth.img"; : > "$T/badpart"; go; ck "$? $(tail -n 1 "$T/did")" "0 $T/ud/bluetooth.img" "$SH: a partition that can't be read: a file"; rm "$T/badpart"
	part other; echo junk > "$T/ud/bluetooth.img"; go; ck "$? $(ls "$T/ud")" "0 bluetooth.img" "$SH: a file that is no store is made again"
	echo mark >> "$T/ud/bluetooth.img"; : > "$T/no-loop"; go; ck "$? $(tail -c 5 "$T/ud/bluetooth.img") $(ls "$T/ud")" "1 mark bluetooth.img" "$SH: nothing mounts: the pairings aren't thrown away"
	rm "$T/no-loop"
	mv "$T/ud/bluetooth.img" "$T/ud/bluetooth.img.bad"; go; ck "$? $(tail -c 5 "$T/ud/bluetooth.img") $(ls "$T/ud")" "0 mark bluetooth.img" "$SH: power lost while it was put aside: found again"
	# two starts at once, the mount slow: one mount
	: > "$T/slow"; rm -f "$T/did"; : > "$T/mounts"
	for i in 1 2; do T=$T PATH="$T/bin:$PATH" USERDATA_PATH="$T/ud" CHAOS_KMSG="$T/said" CHAOS_BT_LOCK="$T/lock" $SH -c '. "$1"; state' x "$T/s" 2>/dev/null & done; wait
	ck "$(grep -c img "$T/did")" 1 "$SH: two starts at once mount it once"; rm "$T/slow"
	mkdir "$T/x"; mv "$T/ud" "$T/x/ud"; go; ck "$?" 1 "$SH: no card: as before"; mv "$T/x/ud" "$T/ud"; rmdir "$T/x"
done
ck "$(grep -c 'umount /var/lib/state' "$T/d")" 1 "the store is let go of before the card is"
exit $bad

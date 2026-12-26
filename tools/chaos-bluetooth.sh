#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: plastron's /etc/init.d/bluetooth, changed so pairings are kept on a
# card whose plastron-state partition isn't found or can't be read: in a small
# ext4 image on the games partition instead (exFAT can't hold BlueZ's own
# files: their names are addresses, with colons). Without it every pairing was
# undone as "not saved", so no headset could be used at all (the maintainer's
# Brick Pro, 2026-12-26: his card has the partition, whole, and the Brick
# doesn't find it by its name). Once a card has the file it is used from then
# on, so the pairings are in one place. A card that has the partition and no
# file goes on as before.
#
#   tools/chaos-bluetooth.sh BLUETOOTH DATAPART     (both changed in place)
set -e
B=$1 D=$2
[ -f "$B" ] && [ -f "$D" ] || { echo "usage: $0 BLUETOOTH DATAPART" >&2; exit 2; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
SAY='	echo "bluetooth: no plastron-state partition; nothing will be kept" > /dev/kmsg'
[ "$(grep -cxF "$SAY" "$B")" = 1 ] && grep -qx 'state() {' "$B" && grep -qx 'STATE=/var/lib/state' "$B" ||
	{ echo "bluetooth has changed: check how it keeps its state" >&2; exit 1; }
[ "$(grep -cx '	until umount $SDCARD 2>/dev/null; do' "$D")" = 1 ] ||
	{ echo "datapart has changed: check how it lets go of the card" >&2; exit 1; }
cat > "$T/card.sh" <<'CARD'
# ChaOS: the state in a file on the card, for want of its partition
# (tools/chaos-bluetooth.sh). One that can't be mounted is put aside for a new
# one, and put back when a new one can't be either: then it isn't the file.
# One start at a time: two at once would mount the file twice over, two
# filesystems writing in it (the separate review)
state_on_card() {
	(
	flock 9
	grep -q " $STATE " /proc/mounts && exit 0
	img=${USERDATA_PATH:-/mnt/SDCARD/.userdata/brick}/bluetooth.img
	[ -d "${img%/*}" ] || exit 1
	[ -s "$img" ] || [ ! -s "$img.bad" ] || mv -f "$img.bad" "$img"
	for try in 1 2; do
		if [ ! -s "$img" ]; then
			gunzip -c ${CHAOS_BT_EMPTY:-/usr/share/chaos/bluetooth-state.gz} > "$img.new" 2> /dev/null &&
				mv -f "$img.new" "$img" || { rm -f "$img.new"; break; }
		fi
		if mount -t ext4 -o loop,noatime "$img" $STATE 2> /dev/null; then
			mkdir -p $STATE/bluetooth $STATE/bluealsa || exit 1
			[ $try = 1 ] || rm -f "$img.bad"
			# with the partitions' names, to tell why the state one isn't it
			echo "bluetooth: pairings in a file on the card (partitions: $(cat ${CHAOS_BT_PARTS:-/sys/class/block/mmcblk0p*/uevent} 2> /dev/null | sed -n 's/^PARTNAME=//p' | tr '\n' ' '))" > ${CHAOS_KMSG:-/dev/kmsg}
			exit 0
		fi
		[ $try = 2 ] || mv -f "$img" "$img.bad"
	done
	[ ! -s "$img.bad" ] || mv -f "$img.bad" "$img"
	exit 1
	) 9> ${CHAOS_BT_LOCK:-/tmp/chaos-bt-state.lock}
}

CARD
awk -v say="$SAY" -v f="$T/card.sh" '
	/^# What Bluetooth keeps, on the card/ { while ((getline l < f) > 0) print l; put = 1 }
	$0 == say {
		print "\t# ChaOS: once more, as a new file is for good, and one slow start"
		print "\t# would have left the pairings there unread (the separate review)"
		print "\tsleep 1; why=\"not found by name\""
		print "\tfor p in /sys/class/block/mmcblk0p*; do"
		print "\t\tgrep -q \"^PARTNAME=plastron-state$\" $p/uevent 2> /dev/null || continue"
		print "\t\tmount -t ext4 -o noatime /dev/${p##*/} $STATE &&"
		print "\t\t\tmkdir -p $STATE/bluetooth $STATE/bluealsa && return 0"
		print "\t\twhy=\"found, not mounted\""
		print "\tdone"
		print "\techo \"bluetooth: plastron-state $why\" > ${CHAOS_KMSG:-/dev/kmsg}"
		print "\tstate_on_card && return 0"
	}
	{ print }
	/^\tgrep -q " \$STATE " \/proc\/mounts && return 0$/ {
		print "\t# ChaOS: a card that has the file goes on with it"
		print "\tf=${USERDATA_PATH:-/mnt/SDCARD/.userdata/brick}/bluetooth.img"
		print "\t{ [ -s \"$f\" ] || [ -s \"$f.bad\" ]; } && state_on_card && return 0"
		first = 1
	}
	END { exit !(put && first) }' "$B" > "$T/b" || { echo "bluetooth has changed: check where its state is said" >&2; exit 1; }
cat "$T/b" > "$B"
# let go of before the card is, or the card would be left in use at power off
sed -i 's/^	until umount \$SDCARD 2>\/dev\/null; do$/	until umount \/var\/lib\/state 2> \/dev\/null; umount $SDCARD 2>\/dev\/null; do/' "$D"
grep -q '^	until umount /var/lib/state' "$D"
sh -n "$B"; sh -n "$D"

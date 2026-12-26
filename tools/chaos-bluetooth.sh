#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: plastron's /etc/init.d/bluetooth, changed so pairings are kept on a
# card whose plastron-state partition is missing or can't be read: in a small
# ext4 image on the games partition instead (exFAT can't hold BlueZ's own
# files: their names are addresses, with colons). Without it every pairing was
# undone as "not saved", so no headset could be used at all (the maintainer's
# Brick Pro, 2026-12-26). A card that has the partition goes on as before.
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
			echo "bluetooth: plastron-state missing or unreadable; kept in a file on the card" > ${CHAOS_KMSG:-/dev/kmsg}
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
	$0 == say { print "\tstate_on_card && return 0" }
	{ print }
	END { exit !put }' "$B" > "$T/b" || { echo "bluetooth has changed: check where its state is said" >&2; exit 1; }
cat "$T/b" > "$B"
# let go of before the card is, or the card would be left in use at power off
sed -i 's/^	until umount \$SDCARD 2>\/dev\/null; do$/	until umount \/var\/lib\/state 2> \/dev\/null; umount $SDCARD 2>\/dev\/null; do/' "$D"
grep -q '^	until umount /var/lib/state' "$D"
sh -n "$B"; sh -n "$D"

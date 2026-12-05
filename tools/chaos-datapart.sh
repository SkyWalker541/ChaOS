#!/bin/sh
# ChaOS: plastron's /etc/init.d/datapart, changed so the card's games
# partition is called ChaOS on a computer. tools/chaos-image.sh runs it on the
# image's copy; make check-datapart runs it on TortOS 2.3.0's
# (tools/fixtures/datapart-2.3.0) and runs the result.
#
#   tools/chaos-datapart.sh DATAPART     (changed in place)
set -e
D=$1
[ -f "$D" ] || { echo "usage: $0 DATAPART" >&2; exit 2; }
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT

# The games partition is called ChaOS on a computer: made so on a new card's
# first boot, and a TortOS card's TORTOS renamed on its first ChaOS boot.
# ChaOS Installer knows both names.
# From TortOS 2.3.0 rootswitch mounts the partition before datapart runs
# whenever it was unmounted cleanly (plastron eb7dea9), so datapart's own
# mount, and the rename beside it, only run on a card's first boot and after
# a power loss. On a TortOS card's first ChaOS boot (no ChaOS folder yet:
# init.d/tortos copies it on later in the boot) a partition rootswitch mounted
# is let go of, renamed and mounted again: exfatlabel writes the partition itself, and
# nothing has the card open yet (datapart runs before TortOS, Bluetooth and
# Wi-Fi, which are the first to read it). Every other boot pays one stat.
grep -q 'mkfs.exfat -c 32K -L TORTOS' "$D" || { echo "datapart has changed: check the label" >&2; exit 1; }
sed -i 's/mkfs.exfat -c 32K -L TORTOS/mkfs.exfat -c 32K -L ChaOS/; s/formatted as exFAT, label TORTOS/formatted as exFAT, label ChaOS/' "$D"
[ "$(grep -c '^			repair \$games$' "$D")" = 1 ] || { echo "datapart has changed: check where it repairs" >&2; exit 1; }
[ "$(grep -c '^		games=mounted$' "$D")" = 1 ] || { echo "datapart has changed: check what rootswitch mounted" >&2; exit 1; }
grep -q '^part() {$' "$D" && grep -q '^mounted() {$' "$D" || { echo "datapart has changed: no part or mounted" >&2; exit 1; }
cat > "$T/rename.sh" <<'RENAME'
			# ChaOS: a TortOS card named ChaOS from now on
			exfatlabel $games 2>/dev/null | grep -q "TORTOS$" &&
				exfatlabel $games ChaOS > /dev/null 2>&1 &&
				echo "datapart: $games renamed ChaOS" > /dev/kmsg
RENAME
cat > "$T/rename-mounted.sh" <<'RENAME'
		# ChaOS: a TortOS card named ChaOS, on its first ChaOS boot, when
		# rootswitch has mounted it: let go of for exfatlabel, which writes
		# the partition itself, and mounted again (tools/chaos-datapart.sh)
		if [ ! -d $SDCARD/ChaOS ]; then
			dev=$(part tortos)
			if [ -n "$dev" ] && exfatlabel $dev 2>/dev/null | grep -q "TORTOS$" &&
			   umount $SDCARD; then
				exfatlabel $dev ChaOS > /dev/null 2>&1 &&
					echo "datapart: $dev renamed ChaOS" > /dev/kmsg
				mount -t exfat -o noatime $dev $SDCARD || {
					repair $dev
					mount -t exfat -o noatime $dev $SDCARD
				} || echo "datapart: $dev not mounted again after the rename" > /dev/kmsg
			fi
		fi
RENAME
sed -i "/^			repair \$games\$/r $T/rename.sh" "$D"
sed -i "/^		games=mounted\$/r $T/rename-mounted.sh" "$D"
[ "$(grep -c 'renamed ChaOS' "$D")" = 2 ] || { echo "datapart: the rename did not go in" >&2; exit 1; }
sh -n "$D" || { echo "datapart: the rename broke it" >&2; exit 1; }

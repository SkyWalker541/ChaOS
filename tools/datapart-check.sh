#!/bin/sh
# ChaOS: make check-datapart. The card's games partition is called ChaOS on a
# computer (tools/chaos-datapart.sh). From TortOS 2.3.0, rootswitch mounts the
# partition before datapart runs whenever it was unmounted cleanly, so the
# rename beside datapart's own mount would have run only after a power loss:
# a TortOS card updated to ChaOS kept TORTOS. Here TortOS 2.3.0's own
# datapart (tools/fixtures/datapart-2.3.0) is changed as the image's is and
# run, with stand-ins for the card, in each state a boot can find it in.
#
# Only its paths are moved, so it runs off this machine's /proc, /sys and
# /dev; the commands it runs are stand-ins that log what was asked of them.
#
#   tools/datapart-check.sh BUILD_DIR
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
B=$1
[ -n "$B" ] || { echo "usage: tools/datapart-check.sh BUILD_DIR" >&2; exit 2; }
fail() { echo "datapart-check: $*" >&2; exit 1; }
rm -rf "$B"
mkdir -p "$B/bin"

cp "$ROOT/tools/fixtures/datapart-2.3.0" "$B/datapart.orig"
cp "$B/datapart.orig" "$B/datapart"
sh "$ROOT/tools/chaos-datapart.sh" "$B/datapart" || fail "the change didn't apply to 2.3.0's datapart"
grep -q 'mkfs.exfat -c 32K -L ChaOS' "$B/datapart" || fail "a new card's partition isn't made as ChaOS"
grep -q 'TORTOS' "$B/datapart.orig" && ! grep -q -- '-L TORTOS' "$B/datapart" || fail "TORTOS is still a label it makes"

# Its paths under $B; a card partition is $B/dev/p4, named tortos in its
# uevent as the kernel has it
sed "s|^SDCARD=/mnt/SDCARD$|SDCARD=$B/sd|; s|/dev/kmsg|$B/kmsg|g; s|/proc/mounts|$B/mounts|g; \
     s|/dev/games-mounting|$B/games-mounting|g; s|/sys/class/block/mmcblk0p\*|$B/sys/mmcblk0p*|; \
     s|echo /dev/\${p##\*/}|echo $B/dev/\${p##*/}|; s|/tmp/|$B/tmp/|g; s|/proc/uptime|$B/uptime|g" \
	"$B/datapart" > "$B/datapart.run"
grep -q "SDCARD=$B/sd" "$B/datapart.run" && grep -q "$B/sys/mmcblk0p\*" "$B/datapart.run" ||
	fail "datapart has changed: check this check's seds"
echo "1.00 0.50" > "$B/uptime"

# stand-ins: each logs what it was asked; the label is a file
for t in umount mount exfatlabel fsck.exfat seedrng usleep; do
	cat > "$B/bin/$t" <<EOF
#!/bin/sh
echo "$t \$*" >> "$B/calls"
B=$B
EOF
done
cat >> "$B/bin/exfatlabel" <<'EOF'
if [ $# = 1 ]; then echo "exfatlabel: label: $(cat "$B/label")"; else echo "$2" > "$B/label"; fi
EOF
cat >> "$B/bin/umount" <<'EOF'
[ -f "$B/busy" ] && exit 1
grep -v " $B/sd " "$B/mounts" > "$B/mounts.new"; mv "$B/mounts.new" "$B/mounts"
EOF
cat >> "$B/bin/mount" <<'EOF'
if [ -f "$B/mount-fails" ]; then rm -f "$B/mount-fails"; exit 32; fi
for a; do dev=$at; at=$a; done
echo "$dev $at exfat rw,noatime 0 0" >> "$B/mounts"
EOF
chmod 755 "$B/bin/"*

# A card as a boot finds it: $1 mounted by rootswitch (1) or not (0), $2 its
# label, $3 whether it has a ChaOS folder, $4 dirty (1) or clean (0)
card() {
	rm -rf "$B/sd" "$B/sys" "$B/dev" "$B/tmp" "$B/calls" "$B/kmsg" "$B/busy" "$B/mount-fails"
	mkdir -p "$B/sd/.plastron/seedrng" "$B/sys/mmcblk0p4" "$B/dev" "$B/tmp"
	echo "PARTNAME=tortos" > "$B/sys/mmcblk0p4/uevent"
	# byte 106 of the boot sector: VolumeFlags, bit 1 when dirty
	python3 -I -c 'import sys; b = bytearray(512); b[106] = 2 if sys.argv[2] == "1" else 0; open(sys.argv[1], "wb").write(b)' \
		"$B/dev/mmcblk0p4" "$4"
	: > "$B/mounts"
	[ "$1" = 1 ] && echo "$B/dev/mmcblk0p4 $B/sd exfat rw,noatime 0 0" >> "$B/mounts"
	echo "$2" > "$B/label"
	[ "$3" = 1 ] && mkdir "$B/sd/ChaOS"
	: > "$B/calls"
}
run() { PATH="$B/bin:$PATH" sh "$B/datapart.run" start; }
mounted() { grep -q " $B/sd " "$B/mounts"; }
asked() { grep -q "^$1" "$B/calls"; }

# A TortOS card's first ChaOS boot, mounted clean by rootswitch: renamed, and
# mounted again
card 1 TORTOS 0 0
run
[ "$(cat "$B/label")" = ChaOS ] || fail "a TortOS card mounted by rootswitch kept TORTOS"
mounted || fail "after the rename the card wasn't mounted again"
grep -q 'renamed ChaOS' "$B/kmsg" || fail "the rename wasn't logged"
asked "seedrng" || fail "the seed was left out after the rename"
echo "ok: a TortOS card mounted by rootswitch is renamed ChaOS and mounted again"

# A ChaOS card, any boot after its first: nothing asked of the label, nothing
# let go of
card 1 TORTOS 1 0
run
asked "exfatlabel" && fail "a card with ChaOS on it had its label read at boot: that's every boot"
asked "umount" && fail "a card with ChaOS on it was let go of at boot"
mounted || fail "a ChaOS card wasn't left mounted"
echo "ok: a card that has ChaOS costs no more than one look for its folder"

# Mounted by rootswitch, already ChaOS (a new card's first boot after its
# partition was made, say), no ChaOS folder yet: read, not let go of
card 1 ChaOS 0 0
run
asked "umount" && fail "a card already named ChaOS was let go of"
mounted || fail "a card named ChaOS wasn't left mounted"
echo "ok: a card already named ChaOS is left mounted"

# After a power loss rootswitch leaves it: datapart repairs, renames, mounts
card 0 TORTOS 0 1
run
asked "fsck.exfat" || fail "a card not unmounted cleanly wasn't checked"
[ "$(cat "$B/label")" = ChaOS ] || fail "a TortOS card mounted by datapart kept TORTOS"
mounted || fail "a card mounted by datapart wasn't mounted"
echo "ok: after a power loss it is checked, renamed and mounted, as before"

# Busy when it should be let go of (nothing should hold it): left mounted
# under its old name, for the next boot
card 1 TORTOS 0 0
touch "$B/busy"
run
mounted || fail "a card that couldn't be let go of ended up unmounted"
[ "$(cat "$B/label")" = TORTOS ] || fail "a card still mounted was relabeled"
echo "ok: a card that can't be let go of is left mounted, named as it was"

# Mounted again fails once: repaired if dirty and mounted again, so the boot goes on
# with its card
card 1 TORTOS 0 0
touch "$B/mount-fails"
run
mounted || fail "a remount that failed once left the card unmounted"
[ "$(grep -c '^mount ' "$B/calls")" = 2 ] || fail "a remount that failed wasn't tried again"
echo "ok: a remount that fails is tried again, after a check if the card asks for one"

# The rest of datapart as TortOS has it: the change only adds lines
diff "$B/datapart.orig" "$B/datapart" | grep '^<' | grep -v 'TORTOS' && fail "the change removed a line of TortOS's datapart"
echo "ok: TortOS's datapart is otherwise as it was"

#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: Pro Detect is in every Pre-Release, from 2.7.9-test1 on (the
# maintainer's rule, CLAUDE.md). A -test version without PLASTRON_REV or one
# of the boot files builds a card that boots a Brick and leaves a Brick Pro's
# screen white, and chaos-image.sh would leave them out without a word. Public
# releases carry them from 2.8.11 on, when the Brick Pro left Pre-Release
# (the maintainer, 2026-12-12; src/update.h's CHAOS_PRO_PUBLIC): before it,
# a Public release isn't checked.
ROOT=${1:-.}
V=$(tr -d ' \n' < "$ROOT/CHAOS_VERSION")
P=$ROOT/dist/brick/plastron
bad=0
fail() { echo "pro detect: $*" >&2; bad=1; }

FIRST=$(sed -n 's/^#define CHAOS_PRO_PUBLIC "\(.*\)"$/\1/p' "$ROOT/src/update.h")
[ -n "$FIRST" ] || { echo "pro detect: no CHAOS_PRO_PUBLIC in src/update.h" >&2; exit 1; }
case "$V" in
*-test*) ;;
*)	if [ "$(printf '%s\n%s\n' "$FIRST" "$V" | sort -V | head -1)" != "$FIRST" ]; then
		echo "ok: $V is a Public Release before $FIRST; Pro Detect isn't required"; exit 0
	fi ;;
esac

[ -s "$ROOT/PLASTRON_REV" ] || fail "$V is a release without PLASTRON_REV"
for f in boot.scr brickpro.dtb u-boot-sunxi-with-spl.bin brick-pad.ko brick-leds.ko Image.lz4 ImagePro.lz4 ImageProSafe.lz4 \
         source/0011-chaos-brick-pro-detect.patch source/boot.cmd; do
	[ -s "$P/$f" ] || fail "no $f in dist/brick/plastron"
done
# the boot loader leaves PRO! or BRIC; the boot script reads it and picks the
# Pro's tree and kernel
# (the SPL writes the word with instructions, so it isn't in the binary as
# text; the script reading it from 0x47f00000 is what shows it is used)
if [ -s "$P/boot.scr" ]; then
	grep -qai '47f00000' "$P/boot.scr" || fail "boot.scr doesn't read Pro Detect's mark"
	grep -qa 'brickpro.dtb' "$P/boot.scr" || fail "boot.scr doesn't load the Pro's tree"
	grep -qa 'ImagePro' "$P/boot.scr" || fail "boot.scr doesn't load the Pro's kernel"
	# the fallback kernel: the count in the RTC, the safe kernel, and the
	# kernel named for the launcher, which clears the count (2026-12-17)
	grep -qa '0x0700011c' "$P/boot.scr" || fail "boot.scr doesn't count starts (the fallback kernel)"
	grep -qa 'ImageProSafe.lz4' "$P/boot.scr" || fail "boot.scr has no fallback kernel"
	grep -qa 'chaoskernel=' "$P/boot.scr" || fail "boot.scr doesn't name the kernel it booted"
	# the updater finds root-update in the script it reads (src/update.c's
	# 16 KB, and 4 KB before 2.8.17): past 4 KB, every full update over
	# Wi-Fi said "Needs ChaOS Installer" (the separate review, 2026-12-17)
	[ "$(wc -c < "$P/boot.scr")" -lt 16384 ] || fail "boot.scr is past what the updater reads"
	head -c 4095 "$P/boot.scr" | grep -qa 'root-update' || fail "root-update isn't in boot.scr's first 4 KB"
	# boot.scr is boot.cmd's: a script changed and not rebuilt boots the old one
	tail -c +73 "$P/boot.scr" | head -c "$(wc -c < "$P/source/boot.cmd")" | cmp -s - "$P/source/boot.cmd" ||
		fail "boot.scr isn't source/boot.cmd's (mkimage -A arm64 -T script -C none -n \"Brick boot\")"
fi
cmp -s "$P/ImagePro.lz4" "$P/ImageProSafe.lz4" && fail "the fallback kernel is the kernel itself"
# What ports need of the kernel (0061, from p8), in both: loop devices and
# gzip squashfs to mount a runtime, and zram. And a Brick has a kernel to fall
# back to, as the Pro does, now that it boots one of ChaOS's
[ -s "$P/source/0061-ChaOS-what-ports-need-of-the-kernel.patch" ] || fail "no patch 0061"
if ! command -v lz4 > /dev/null; then
	fail "needs lz4 to look into the kernels (apt install lz4)"
else
	for k in Image.lz4 ImagePro.lz4; do
		for w in /dev/loop-control:loop-control zram:zram-control gzip-squashfs:zlib.workspace swap:swap-space.signature; do
			lz4 -dc "$P/$k" 2> /dev/null | grep -qa "${w#*:}" || fail "$k has no ${w%:*} (patch 0061)"
		done
	done
	lz4 -dc "$P/Image.lz4" | grep -qa gh7003 && fail "Image.lz4 is the Pro's kernel"
	lz4 -dc "$P/ImagePro.lz4" | grep -qa gh7003 || fail "ImagePro.lz4 isn't the Pro's kernel"
fi
grep -q '"$W/ImageSafe.lz4"' "$ROOT/tools/chaos-image.sh" || fail "the Brick has no fallback kernel"
# The codec's DAC compressor off in both trees, from p6: with dacdrc_cfg 2
# the driver turned it on whenever the speaker's path powered up, and every
# sound through the codec was evened out, coins in Super Mario Bros. at
# different loudness, music's dynamics squashed (a player, 2026-12-18).
# brick.dtb is ChaOS's from p6 (source/sun50iw10p1-trimui-brick-chaos.dts):
# an image with TortOS's would have it on again on every Brick.
[ -s "$P/brick.dtb" ] || fail "no brick.dtb in dist/brick/plastron (the Brick's tree, from p6)"
for t in brick.dtb brickpro.dtb; do
	[ -s "$P/$t" ] || continue
	v=$(python3 "$ROOT/tools/dtbprop.py" "$P/$t" /soc@03000000/codec@0x05096000 dacdrc_cfg) ||
		{ fail "$t: the codec's dacdrc_cfg can't be read"; continue; }
	[ "$v" = 0x0 ] || fail "$t turns the codec's DAC compressor on (dacdrc_cfg $v)"
done
# The second USB-C port, in both trees and in the modules, from p9: a USB-C
# DAC played in the one port alone (a player, 2026-12-31). And its 5 V off
# until asked for, never from the boot on
for t in brick.dtb brickpro.dtb; do
	for n in ehci1-controller@0x05200000 ohci1-controller@0x05200400; do
		[ "$(python3 "$ROOT/tools/dtbprop.py" "$P/$t" "/soc@03000000/$n" hci_ctrl_no 2>/dev/null)" = 0x1 ] ||
			fail "$t has no $n (the second USB-C port)"
	done
	python3 "$ROOT/tools/dtbprop.py" "$P/$t" /usb1-vbus regulator-boot-on > /dev/null 2>&1 &&
		fail "$t powers the second USB-C port from the boot"
done
for m in ehci ohci; do
	grep -qa "allwinner,sunxi-${m}1" "$P/$m-hcd.ko" 2>/dev/null || fail "$m-hcd.ko has no second port (patch 0062)"
done
[ -s "$P/source/0062-ChaOS-the-Brick-s-second-USB-C-port-is-a-host-when-asked.patch" ] || fail "no patch 0062"
grep -q '"$P/brick.dtb"' "$ROOT/tools/chaos-image.sh" || fail "chaos-image.sh doesn't put ChaOS's brick.dtb on the card"
grep -q '^/include/ "sun50iw10p1-trimui-brick-chaos.dts"$' "$P/source/sun50iw10p1-trimui-brickpro.dts" ||
	fail "the Pro's tree doesn't include ChaOS's Brick tree"
grep -q "plat_boot_reached();" "$ROOT/src/main.c" || fail "the launcher no longer clears the start count"
# the Pro's speaker amp on only while sound plays: without 0060 the board's
# noise was amplified into a squelch whenever a stream was open (2026-12-17)
grep -q 'gate_stream(substream);' \
	"$P/source/0060-ChaOS-the-Brick-Pro-s-speaker-amp-on-only-while-sound-plays.patch" 2>/dev/null ||
	fail "the Pro's speaker amp isn't gated to sound (patch 0060)"
# the Pro's M1/M2 as the Brick's F1/F2, and its sticks and L3/R3
[ -s "$P/source/0054-ChaOS-brick-pad-reads-the-Brick-Pro-s-L3-R3-and-sticks.patch" ] || fail "no stick patch"
[ -s "$P/source/0056-ChaOS-brick-pad-the-Brick-Pro-s-keys-as-the-Brick-s.patch" ] || fail "no Pro keys patch"
# the Pro's L1 and L2 on each other's pins: without 0059 they were swapped
# (2026-12-10)
grep -q '{ PB(2),  BTN_TL },' \
	"$P/source/0059-ChaOS-brick-pad-the-Brick-Pro-s-L1-and-L2-the-right-way-round.patch" 2>/dev/null ||
	fail "the Pro's L1 and L2 aren't put right (patch 0059)"
# the Pro's panel, and quick: without 0057 the boot animation showed 5 or 6
# frames of 32 (2026-12-09)
[ -s "$P/source/0055-ChaOS-the-Brick-Pro-s-panel-a-gh7003.patch" ] || fail "no Pro panel patch"
grep -q '{ "gh7003", gh7003_init, true },' \
	"$P/source/0057-ChaOS-the-Brick-Pro-s-panel-lights-sooner-the-gh7003-is-quick.patch" 2>/dev/null ||
	fail "the Pro's panel isn't marked quick (patch 0057)"
# and its backlight waits for the first picture: without 0058 the panel lit
# about 40 ms early and showed lines over black (2026-12-09)
grep -q 'brick_panel_shown();' \
	"$P/source/0058-ChaOS-the-Brick-Pro-s-backlight-waits-for-the-first-picture.patch" 2>/dev/null ||
	fail "the Pro's backlight doesn't wait for the first picture (patch 0058)"
grep -q 'dist/brick/plastron' "$ROOT/tools/chaos-image.sh" || fail "chaos-image.sh no longer writes the Pro's files"

[ $bad -eq 0 ] || { echo "pro detect: FAILED" >&2; exit 1; }
echo "ok: Pro Detect is in $V"

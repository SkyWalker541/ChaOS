#!/bin/sh
# A ChaOS card image for the TrimUI Brick, made from a TortOS release image.
#
#   tools/chaos-image.sh TortOS-v2.1.1-brick.img.xz OUT.img.xz [DIATOM]
#
# Until ChaOS has a plastron build of its own, this takes TortOS's released
# image and changes only the copy of TortOS it carries for the card
# (/usr/share/tortos/card in the root squashfs, copied onto the card at first
# boot by /etc/init.d/tortos): ChaOS's tortos.elf and diatom, the overlays it
# ships (TortOS/overlays, put in Overlays/ at first start), the boot
# animation (plastron's splash frames), ChaOS Transfer's
# web page (TortOS/res/web), its credits in
# Licenses/, and its version (CHAOS_VERSION) as TortOS/VERSION and TortOS/CHAOS.
# And /etc/init.d/tortos learns the version, and that a card whose TortOS is
# not ChaOS (no TortOS/CHAOS) gets ChaOS's copy whatever its version says, so
# an update from TortOS to ChaOS takes. The boot partition, the kernel and
# every other file are the release's, byte for byte.
#
# Needs xz, unsquashfs and mksquashfs, mtools, and root (to keep the files'
# owners).
# DIATOM defaults to ../chaos-diatom/build/brick/diatom; tortos.elf is
# build/tortos.elf (make -f mk/cross.mk DEVICE=brick), or TORTOS_ELF. The
# release (.github/workflows/release.yml) uses dist/brick's, with
# DIATOM_NOTICE naming ChaOS-diatom's THIRD-PARTY.md, ROOT_OUT, where the
# new root squashfs is copied for updates over Wi-Fi, and APP_OUT, where ChaOS's
# own files go for the small ones.
set -e
IN=$1 OUT=$2
ROOT=$(cd "$(dirname "$0")/.." && pwd)
DIATOM=${3:-$ROOT/../chaos-diatom/build/brick/diatom}
[ -n "$IN" ] && [ -n "$OUT" ] || { echo "usage: $0 TortOS-brick.img.xz OUT.img.xz [diatom]" >&2; exit 2; }
ELF=${TORTOS_ELF:-$ROOT/build/tortos.elf}
# The updater init runs for an update (TortOS 2.2.0's, /usr/sbin/tortos-update
# on the root), built from tools/tortos-update/ to take ChaOS's images:
# TortOS's own takes only TortOS-v<version>-<device>.img.xz and would refuse
# every ChaOS release. make -f mk/cross.mk build/tortos-update DEVICE=brick.
UPDATER=${TORTOS_UPDATE:-$ROOT/build/tortos-update}
NOTICE=${DIATOM_NOTICE:-$(dirname "$DIATOM")/../../THIRD-PARTY.md}
[ -f "$ELF" ] && [ -f "$DIATOM" ] || { echo "build tortos.elf and diatom first" >&2; exit 1; }
[ -f "$UPDATER" ] || { echo "build tortos-update first (mk/cross.mk)" >&2; exit 1; }
# ChaOS: bash, for ports (src/ports.h): static, aarch64 (tools/build-bash.sh)
BASH_BIN=${CHAOS_BASH:-$ROOT/dist/brick/bash}
file "$BASH_BIN" | grep -q 'ARM aarch64.*statically linked' ||
	{ echo "$BASH_BIN isn't a static aarch64 bash (tools/build-bash.sh)" >&2; exit 1; }
# ChaOS's, for the Brick: static (it runs once the root is gone), aarch64,
# with the request it reads and ChaOS's image names. The launcher has the
# names too, so they alone don't tell the two apart.
grep -q 'ChaOS-v%s-%s.img.xz' "$UPDATER" && grep -q '/games/.update/request' "$UPDATER" &&
	file "$UPDATER" | grep -q 'ARM aarch64.*statically linked' ||
	{ echo "$UPDATER isn't ChaOS's updater for the Brick" >&2; exit 1; }

W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
xz -dc "$IN" > "$W/card.img"

# The root partition, by its GPT name: start and length in 512-byte sectors.
set -- $(python3 - "$W/card.img" <<'EOF'
import struct, sys
f = open(sys.argv[1], 'rb'); f.seek(512); h = f.read(92)
lba, num, size = struct.unpack('<QII', h[72:88]); f.seek(lba * 512)
for i in range(num):
    e = f.read(size)
    if e[56:128].decode('utf-16le').rstrip('\0') == 'plastron-root':
        a, b = struct.unpack('<QQ', e[32:48]); print(a, b - a + 1)
EOF
)
START=$1 COUNT=$2
[ -n "$COUNT" ] || { echo "no plastron-root partition in $IN" >&2; exit 1; }

dd if="$W/card.img" of="$W/root.sqfs" bs=512 skip="$START" count="$COUNT" status=none
unsquashfs -q -d "$W/root" "$W/root.sqfs" > /dev/null
C=$W/root/usr/share/tortos/card
[ -f "$C/TortOS/tortos.elf" ] || { echo "no TortOS in this image's root" >&2; exit 1; }
INIT=$W/root/etc/init.d/tortos

install -m 755 "$ELF" "$C/TortOS/tortos.elf"
# ChaOS's updater in place of TortOS's, where init's ::restart: line runs it
[ -f "$W/root/usr/sbin/tortos-update" ] || { echo "no updater in this image's root: is it TortOS 2.2.0 or later?" >&2; exit 1; }
grep -q '::restart:/usr/sbin/tortos-update' "$W/root/etc/inittab" || { echo "inittab has changed: check the updater" >&2; exit 1; }
install -m 755 "$UPDATER" "$W/root/usr/sbin/tortos-update"
install -m 755 "$DIATOM" "$C/TortOS/diatom"
# Muse's player: ChaOS's build (tools/build-muse.sh) in place of TortOS's,
# from 2.7.9 on; its source is src/muse/
[ -f "$C/TortOS/muse" ] || { echo "no muse in this image's card folder" >&2; exit 1; }
install -m 755 "$ROOT/dist/brick/muse" "$C/TortOS/muse"
# ChaOS: btplayer, TortOS's with a headset that takes no volume told of
# (tools/build-btplayer.sh), only over the one it was made from
[ "$(sha256sum < "$C/TortOS/btplayer" | cut -d' ' -f1)" = 7905b5f3765b17fed475aecc8477a156e5b9fd686f25c19a2b94381961fd3b80 ] ||
	{ echo "TortOS's btplayer isn't 2.3.0's: bring its changes to tools/btplayer.c" >&2; exit 1; }
install -m 755 "$ROOT/dist/brick/btplayer" "$C/TortOS/btplayer"

# ChaOS's plastron (github.com/SkyWalker541/plastron, Eric Reinsmidt's with
# ChaOS's changes for the Brick Pro: dist/brick/plastron/README.md): its boot
# loader, which tells the Brick Pro from the Brick and sets up the Pro's DRAM;
# its boot script, which loads the Pro's device tree on a Pro; that tree; and
# the button driver, which reads the Pro's L3, R3 and sticks; and the Pro's
# own kernel, ImagePro.lz4, TortOS's with the Pro's panel added, which only a
# Pro boots. And the Brick's tree, brick.dtb: TortOS's with the codec's DAC
# compressor off (source/sun50iw10p1-trimui-brick-chaos.dts, PLASTRON_REV p6),
# which the Pro's includes. And both kernels with what ports need (patch 0061,
# p8): Image.lz4 is ChaOS's build of TortOS's, whose own stays beside it as
# ImageSafe.lz4, the kernel boot.scr falls back to. Every other module stays
# as it is. The boot partition is FAT, written with mtools; the boot loader goes
# 128 KiB into the card, ahead of the partitions.
# Only where PLASTRON_REV says this release carries them (from 2.6.0)
if [ -f "$ROOT/PLASTRON_REV" ]; then
	P=$ROOT/dist/brick/plastron
	for f in boot.scr brick.dtb brickpro.dtb u-boot-sunxi-with-spl.bin brick-pad.ko Image.lz4 ImagePro.lz4 ImageProSafe.lz4 sunxi_hci.ko ehci-hcd.ko ohci-hcd.ko brick-leds.ko; do
		[ -f "$P/$f" ] || { echo "no $f in dist/brick/plastron" >&2; exit 1; }
	done
	[ -f "$W/root/usr/lib/brick/brick-pad.ko" ] || { echo "no brick-pad.ko in the root: check plastron" >&2; exit 1; }
	install -m 644 "$P/brick-pad.ko" "$W/root/usr/lib/brick/brick-pad.ko"
	# The lights: ChaOS's own, and loaded by the launcher only while they are on
	install -m 644 "$P/brick-leds.ko" "$W/root/usr/lib/brick/brick-leds.ko"
	# The USB ports' host side, with the second port's (patch 0062): only over
	# the modules it was made from
	for m in sunxi_hci:0bd45e18d3aa732bda3f7d0ab5127fa2ca92902667b40a6d76270333f1dee914 \
	         ehci-hcd:292eb23028fda5fdbe43074114641eb0640b9c2e9091b2d4825209b64a136cbb \
	         ohci-hcd:562f162549b2f57f27bdc129b23117420d49c86181cc4e8aba2ee0b27362f0f0; do
		k=${m%%:*}.ko
		[ "$(sha256sum < "$W/root/usr/lib/brick/$k" | cut -d' ' -f1)" = "${m#*:}" ] ||
			{ echo "TortOS's $k isn't 2.3.0's: build ChaOS's from its source (dist/brick/plastron/README.md)" >&2; exit 1; }
		install -m 644 "$P/$k" "$W/root/usr/lib/brick/$k"
	done
	set -- $(python3 - "$W/card.img" <<-'EOF'
	import struct, sys
	f = open(sys.argv[1], 'rb'); f.seek(512); h = f.read(92)
	lba, num, size = struct.unpack('<QII', h[72:88]); f.seek(lba * 512)
	for i in range(num):
	    e = f.read(size)
	    if e[56:128].decode('utf-16le').rstrip('\0') == 'boot':
	        a, b = struct.unpack('<QQ', e[32:48]); print(a)
	EOF
	)
	BOOT_AT=$(($1 * 512))
	[ "$BOOT_AT" -gt 0 ] || { echo "no boot partition in $IN" >&2; exit 1; }
	mdir -i "$W/card.img@@$BOOT_AT" ::/brick.dtb > /dev/null || { echo "no brick.dtb on the boot partition" >&2; exit 1; }
	# ChaOS's brick.dtb is TortOS 2.3.0's with one change (p6): a TortOS
	# whose tree is another would have it replaced by a 2.3.0 one without a
	# word (the separate review, 2026-12-18), so this one is checked first
	mcopy -o -i "$W/card.img@@$BOOT_AT" ::/brick.dtb "$W/tortos-brick.dtb"
	[ "$(sha256sum < "$W/tortos-brick.dtb" | cut -d' ' -f1)" = 4b9a1f30c4643d2649c7a7faf46709703590fd4cce60385a4a87683869ac25fc ] ||
		{ echo "TortOS's brick.dtb isn't 2.3.0's: build ChaOS's from its tree (dist/brick/plastron/source)" >&2; exit 1; }
	# The fallback kernels, which boot.scr boots after two starts that never
	# reached the shelf: ImageProSafe.lz4, the Pro's kernel before, and
	# ImageSafe.lz4, TortOS's own, taken from its image here and checked, as
	# ChaOS's Image.lz4 is that one's source with patch 0061
	mcopy -o -i "$W/card.img@@$BOOT_AT" ::/Image.lz4 "$W/ImageSafe.lz4"
	[ "$(sha256sum < "$W/ImageSafe.lz4" | cut -d' ' -f1)" = f9e990fea97cd4af77e29d135446a52c63f66e087ecc31d2bca209639e14fd1d ] ||
		{ echo "TortOS's kernel isn't 2.3.0's: build ChaOS's from its source (dist/brick/plastron/README.md)" >&2; exit 1; }
	# brick.dtb: the Brick's tree, TortOS's but for the codec's DAC
	# compressor, off (source/sun50iw10p1-trimui-brick-chaos.dts)
	mcopy -o -i "$W/card.img@@$BOOT_AT" "$P/boot.scr" "$P/brick.dtb" "$P/brickpro.dtb" "$P/Image.lz4" "$W/ImageSafe.lz4" "$P/ImagePro.lz4" "$P/ImageProSafe.lz4" ::/
	[ "$(stat -c%s "$P/u-boot-sunxi-with-spl.bin")" -le $(( (8192 - 256) * 512 )) ] || { echo "the boot loader is too big" >&2; exit 1; }
	dd if="$P/u-boot-sunxi-with-spl.bin" of="$W/card.img" bs=1024 seek=128 conv=notrunc status=none
	# usbrole itself, ChaOS's build of plastron's (tools/build-usbrole.sh): a
	# USB headset's microphone isn't heard in its own earphones. Only over the
	# one it was made from: another TortOS's is looked at first
	[ "$(sha256sum < "$W/root/usr/sbin/usbrole" | cut -d' ' -f1)" = 56c511767c913801777538123ad360da9583a68ada53491be582c9f2c5c7267f ] ||
		{ echo "TortOS's usbrole isn't 2.3.0's: bring its changes to tools/usbrole" >&2; exit 1; }
	file "$ROOT/dist/brick/usbrole" | grep -q 'ARM aarch64.*statically linked' ||
		{ echo "dist/brick/usbrole isn't a static aarch64 one (tools/build-usbrole.sh)" >&2; exit 1; }
	install -m 755 "$ROOT/dist/brick/usbrole" "$W/root/usr/sbin/usbrole"
	# usbrole, which inittab respawns from TortOS 2.3.0 on, only where the
	# USB port has the host side it switches. The Pro's kernel and tree are
	# 2.3.0's from 2.8.5-test, with that host side, so there it runs as on
	# the Brick and a USB-C DAC plays. On a kernel without it (the Pro's
	# 2.2.0-based one, 2.8.4-test and before) usbrole found nothing, wrote a
	# line to the kernel's log, slept 10 s and was started again, for as long
	# as the device was on, games included: there it is left asleep instead.
	# Its own test, the host controller usbrole looks for.
	E=/sys/devices/platform/soc/5101000.ehci0-controller
	grep -q "$E" "$W/root/usr/sbin/usbrole" || { echo "usbrole has changed: check the Pro's gate" >&2; exit 1; }
	[ "$(grep -c '^::respawn:/usr/sbin/usbrole$' "$W/root/etc/inittab")" = 1 ] || { echo "inittab has changed: check usbrole" >&2; exit 1; }
	[ ! -e "$W/root/usr/sbin/chaos-usbrole" ] || { echo "the root has a chaos-usbrole already" >&2; exit 1; }
	cat > "$W/root/usr/sbin/chaos-usbrole" <<-USBROLE
	#!/bin/sh
	# ChaOS: usbrole only where the USB port has a host side to switch (the
	# Brick, and the Brick Pro on its 2.3.0 kernel); on a kernel without one,
	# asleep (tools/chaos-image.sh)
	[ -e $E ] && exec /usr/sbin/usbrole
	exec sleep 2147483647
	USBROLE
	chmod 755 "$W/root/usr/sbin/chaos-usbrole"
	sed -i 's|^::respawn:/usr/sbin/usbrole$|::respawn:/usr/sbin/chaos-usbrole|' "$W/root/etc/inittab"
	grep -q '^::respawn:/usr/sbin/chaos-usbrole$' "$W/root/etc/inittab" || { echo "inittab: the usbrole gate did not go in" >&2; exit 1; }
fi
# ChaOS: PlayStation, on PCSX-ReARMed (tools/build-pcsx.sh): ChaOS's own core,
# beside TortOS's
[ -d "$C/TortOS/cores" ] || { echo "no cores folder in this image: check the PlayStation core" >&2; exit 1; }
[ ! -e "$C/TortOS/cores/pcsx_rearmed_libretro.so" ] || { echo "TortOS ships PCSX-ReARMed now: check which to use" >&2; exit 1; }
install -m 755 "$ROOT/dist/brick/pcsx_rearmed_libretro.so" "$C/TortOS/cores/pcsx_rearmed_libretro.so"
# ChaOS: SuperGrafx games, on Beetle SuperGrafx (tools/build-supergrafx.sh)
[ ! -e "$C/TortOS/cores/mednafen_supergrafx_libretro.so" ] || { echo "TortOS ships Beetle SuperGrafx now: check which to use" >&2; exit 1; }
install -m 755 "$ROOT/dist/brick/mednafen_supergrafx_libretro.so" "$C/TortOS/cores/mednafen_supergrafx_libretro.so"
# ChaOS: ports (src/ports.h). PortMaster's standard places, so its ports and
# its own app work unchanged: bash at /bin/bash (the root has only BusyBox's
# sh), /roms for the card's Roms (the card is case-blind, so /roms/ports is
# Roms/Ports), and OS_NAME, which PortMaster reads as the system's name and
# so finds mod_ChaOS.txt by. On the card, ChaOS/ports: what runs a port and
# ChaOS's settings for PortMaster.
[ ! -e "$W/root/bin/bash" ] || { echo "the root has a bash already: check ports" >&2; exit 1; }
install -m 755 "$BASH_BIN" "$W/root/bin/bash"
# The libraries ports expect any system to have, which the Brick's doesn't:
# OpenAL, Ogg, Vorbis, FLAC, Opus, mpg123, SDL2_mixer, and SDL2 for ports in
# /usr/lib/chaos-ports (tools/build-portlibs.sh)
for f in $(tar -tJf "$ROOT/dist/brick/portlibs.tar.xz" | grep '^usr/lib/lib'); do
	[ ! -e "$W/root/$f" ] || { echo "the root has $f already: check the port libraries" >&2; exit 1; }
done
[ ! -e "$W/root/usr/lib/chaos-ports" ] || { echo "the root has /usr/lib/chaos-ports already" >&2; exit 1; }
# and the rest of what ports count on: X11's, cairo, OpenSSL 1.1, PulseAudio's,
# FFmpeg 4 and more, a font, stat and rsync (tools/build-portset.sh). Checked against
# this very root: none of them there already, none missing one of its own
python3 "$ROOT/tools/portset-check.py" "$ROOT/dist/brick/portset.tar.xz" "$ROOT/dist/brick/portlibs.tar.xz" "$W/root" "$ROOT/tools/fixtures/ports-ask-for.txt" ||
	{ echo "the port libraries don't fit this root" >&2; exit 1; }
for f in usr/bin/stat usr/bin/rsync usr/share/fonts etc/fonts; do
	[ ! -e "$W/root/$f" ] || { echo "the root has a $f already: check the port libraries" >&2; exit 1; }
done
tar -xJf "$ROOT/dist/brick/portlibs.tar.xz" -C "$W/root" --no-same-owner
tar -xJf "$ROOT/dist/brick/portset.tar.xz" -C "$W/root" --no-same-owner etc usr
# and for the ports whose program is 32-bit alone: their C library, SDL and
# the rest, where only a 32-bit program looks, and the helpers that draw and
# play for them (tools/build-armhf.sh)
python3 "$ROOT/tools/armhf-check.py" "$ROOT/dist/brick/armhf.tar.xz" "$ROOT/dist/brick/portset/PACKAGES32.txt" "$ROOT/tools/fixtures/ports-ask-for-32.txt" || exit 1
for f in lib/ld-linux-armhf.so.3 usr/lib/arm-linux-gnueabihf usr/share/alsa32; do
	[ ! -e "$W/root/$f" ] || { echo "the root has a $f already: check the 32-bit libraries" >&2; exit 1; }
done
tar -xJf "$ROOT/dist/brick/armhf.tar.xz" -C "$W/root" --no-same-owner lib usr
# Dreamcast (src/dreamcast.h): Deadcast with ChaOS's scripts and settings, and
# the GPU driver with Vulkan it draws with, which goes in for a game and out
# after it (res/deadcast/gpu.sh). Its two halves must be one version, and the
# module this kernel's, or no Dreamcast game starts: both looked at here.
for f in usr/lib/chaos-deadcast usr/lib/chaos-gpu; do
	[ ! -e "$W/root/$f" ] || { echo "the root has a $f already" >&2; exit 1; }
done
tar -xJf "$ROOT/dist/brick/deadcast.tar.xz" -C "$W/root" --no-same-owner usr
tar -xJf "$ROOT/dist/brick/gpu119.tar.xz" -C "$W/root" --no-same-owner usr
sh "$ROOT/tools/gpu119-get.sh" "$W/root" || { echo "the GPU's driver couldn't be fetched" >&2; exit 1; }
# The whole system's driver (the maintainer, 2026-12-26, for every release)
sh "$ROOT/tools/gpu119-all.sh" "$W/root" && sh "$ROOT/tools/gpu119-check.sh" "$W/root" ||
	{ echo "the GPU's driver doesn't fit this system" >&2; exit 1; }
install -m 755 "$ROOT/res/deadcast/run.sh" "$ROOT/res/deadcast/gpu.sh" "$W/root/usr/lib/chaos-deadcast/"
install -m 644 "$ROOT/res/deadcast/emu.cfg" "$W/root/usr/lib/chaos-deadcast/emu.cfg"
mkdir -p "$W/root/usr/lib/chaos-deadcast/mappings"
install -m 644 "$ROOT"/res/deadcast/mappings/*.cfg "$W/root/usr/lib/chaos-deadcast/mappings/"
# Names in any language (src/names.c): Noto's fonts, and FreeType, HarfBuzz and
# FriBidi, which the launcher opens by name when a name needs them
[ ! -e "$W/root/usr/share/chaos/fonts" ] || { echo "the root has a usr/share/chaos/fonts already" >&2; exit 1; }
mkdir -p "$W/root/usr/share/chaos/fonts"
install -m 644 "$ROOT"/res/fonts/names/* "$W/root/usr/share/chaos/fonts/"
for f in $(grep -o '"Noto[A-Za-z0-9-]*\.tt[fc]"' "$ROOT/src/names.c" | tr -d '"' | sort -u) \
         $(grep -o '\bN("[A-Za-z0-9]*"' "$ROOT/src/names.c" | sed 's/N("\(.*\)"/NotoSans\1-Regular.ttf/'); do
	[ -s "$W/root/usr/share/chaos/fonts/$f" ] || { echo "src/names.c asks for $f, which isn't there" >&2; exit 1; }
done
for l in libfreetype.so.6 libharfbuzz.so.0 libfribidi.so.0; do
	[ -e "$W/root/usr/lib/$l" ] || { echo "no $l in the root: names in other languages need it" >&2; exit 1; }
done
[ ! -e "$W/root/roms" ] || { echo "the root has a /roms already: check ports" >&2; exit 1; }
ln -s /mnt/SDCARD/Roms "$W/root/roms"
# OpenGL ES 1 by the name ports built elsewhere ask for (libGLESv1_CM);
# the Brick's PowerVR driver calls it libGLES_CM
[ -e "$W/root/usr/lib/libGLES_CM.so.1" ] || { echo "no libGLES_CM in the root: check ports" >&2; exit 1; }
for n in libGLESv1_CM.so.1 libGLESv1_CM.so; do
	[ ! -e "$W/root/usr/lib/$n" ] || { echo "the root has $n already: check ports" >&2; exit 1; }
	ln -s libGLES_CM.so.1 "$W/root/usr/lib/$n"
done
OSR=$W/root/etc/os-release
[ -L "$OSR" ] && OSR=$W/root/$(readlink "$OSR" | sed 's|^/||; s|^\.\./||')
grep -q '^NAME=' "$OSR" || { echo "no os-release to name ChaOS in" >&2; exit 1; }
grep -q '^OS_NAME=' "$OSR" || echo 'OS_NAME=ChaOS' >> "$OSR"
mkdir -p "$C/TortOS/ports"
install -m 755 "$ROOT/res/ports/run.sh" "$C/TortOS/ports/run.sh"
install -m 644 "$ROOT/res/ports/sound.sh" "$C/TortOS/ports/sound.sh"   # where a port's sound goes, sourced by run.sh
install -m 644 "$ROOT/res/ports/mod_ChaOS.txt" "$C/TortOS/ports/mod_ChaOS.txt"
install -m 644 "$ROOT/res/ports/libgl_ChaOS.txt" "$C/TortOS/ports/libgl_ChaOS.txt"
install -D -m 755 "$ROOT/dist/brick/libchaos-alsafix.so" "$C/TortOS/ports/lib/libchaos-alsafix.so"
# the ALSA plugin moving a port's sound between the headset and the mixer
# while it runs (tools/alsafollow/chaos-follow.c), named by sound.sh
install -m 755 "$ROOT/dist/brick/libasound_module_pcm_chaosfollow.so" "$C/TortOS/ports/lib/libasound_module_pcm_chaosfollow.so"
mkdir -p "$C/TortOS/ports/bin"
install -m 755 "$ROOT/res/ports/bin/pkill" "$ROOT/res/ports/bin/pgrep" "$ROOT/res/ports/bin/mount" "$ROOT/res/ports/bin/ln" "$ROOT/res/ports/bin/tee" "$ROOT/res/ports/bin/tar" "$ROOT/res/ports/bin/chaos-keys" "$C/TortOS/ports/bin/"
# unsquashfs, for runtimes the kernel can't mount (res/ports/bin/mount,
# tools/build-unsquashfs.sh)
install -m 755 "$ROOT/dist/brick/unsquashfs" "$C/TortOS/ports/bin/unsquashfs"
# MAME's chdman, for ROM Management > Convert Discs to CHD (src/cdconv.h,
# tools/chdman/build.sh)
install -m 755 "$ROOT/dist/brick/chdman" "$C/TortOS/chdman"
# PortMaster's own app: ChaOS's hooks for it, and the Python it runs on
# (tools/build-python.sh), unpacked by run.sh --portmaster on first use
# python3 for ports, at the end of their PATH (res/ports/pybin/python3)
mkdir -p "$C/TortOS/ports/pybin"
install -m 755 "$ROOT/res/ports/pybin/python3" "$C/TortOS/ports/pybin/python3"
# libudev-zero, for Weston's libinput: the Brick has no udev (tools/build-libudev.sh)
mkdir -p "$C/TortOS/ports/lib"
install -m 755 "$ROOT/dist/brick/libudev.so.1" "$C/TortOS/ports/lib/libudev.so.1"
install -m 644 "$ROOT/dist/brick/libudev-LICENSE.txt" "$C/TortOS/ports/lib/libudev-LICENSE.txt"
# and zip, which BusyBox hasn't (tools/build-zip.sh)
install -m 755 "$ROOT/dist/brick/zip" "$C/TortOS/ports/pybin/zip"
install -m 644 "$ROOT/dist/brick/zip-LICENSE.txt" "$C/TortOS/ports/pybin/zip-LICENSE.txt"
mkdir -p "$C/TortOS/ports/chaos" "$C/TortOS/ports/python"
install -m 644 "$ROOT/res/ports/chaos/launch_hooks.txt" "$C/TortOS/ports/chaos/launch_hooks.txt"
# and its look: PortMaster's theme in ChaOS's colors (res/ports/chaos_theme)
mkdir -p "$C/TortOS/ports/chaos_theme"
install -m 644 "$ROOT"/res/ports/chaos_theme/* "$C/TortOS/ports/chaos_theme/"
# the Ports shelf's PortMaster card (tools/genportmaster.py)
install -m 644 "$ROOT/res/ports/portmaster.png" "$C/TortOS/ports/portmaster.png"
install -m 644 "$ROOT/dist/brick/chaos-python.squashfs" "$C/TortOS/ports/python/chaos-python.squashfs"
# ChaOS: PICO-8 (src/pico8.h), the player's own copy: what runs it, the
# curl-backed wget its Splore downloads with, and the read-me the launcher
# puts in the card's PICO-8 folder. ChaOS carries none of PICO-8 itself.
mkdir -p "$C/TortOS/pico8/bin"
install -m 755 "$ROOT/res/pico8/run.sh" "$C/TortOS/pico8/run.sh"
install -m 755 "$ROOT/res/pico8/bin/wget" "$C/TortOS/pico8/bin/wget"
install -m 644 "$ROOT/res/pico8/README.txt" "$C/TortOS/pico8/README.txt"
install -m 644 "$ROOT/res/pico8/splore.png" "$C/TortOS/pico8/splore.png"   # Splore's label (tools/gensplore.py)
# and the overlay over it, when its console has one (res/pico8/overlay.c)
mkdir -p "$C/TortOS/pico8/lib"
install -m 755 "$ROOT/dist/brick/pico8-overlay.so" "$C/TortOS/pico8/lib/overlay.so"
[ -x "$W/root/usr/bin/curl" ] || { echo "no curl in the root: PICO-8's Splore needs it" >&2; exit 1; }
# The shelf: ChaOS's systems.cfg, with the Ports row, and the cards for the
# shelves that aren't consoles - Favorites, Lore, Muse, Recently Played, Ports - in
# both of TortOS's sets, as ChaOS draws them (tools/cardstyle.py,
# tools/gen*fancy.py); ChaOS's own two sets are drawn by the launcher)
[ -d "$C/TortOS/cards/classic" ] && [ -d "$C/TortOS/cards/fancy" ] || { echo "no cards in the image: check ports" >&2; exit 1; }
install -m 644 "$ROOT/config/systems.cfg" "$C/TortOS/systems.cfg"
# ChaOS Pixel Burst's two pixel fonts, beside the menu font, and their
# licenses (res/fonts/PIXEL-FONTS.md); mk/payload.sh does the same
install -m 644 "$ROOT/res/fonts/pixel.ttf" "$ROOT/res/fonts/pixel-head.ttf" "$C/TortOS/"
install -m 644 "$ROOT/res/fonts/OFL-pixel-galmuri.txt" "$ROOT/res/fonts/OFL-pixel-tiny5.txt" "$C/Licenses/"
# ChaOS: the menu face's fallback (Jost, OFL), for letters Josefin Sans lacks
install -m 644 "$ROOT/res/fonts/menu-more.ttf" "$C/TortOS/"
install -m 644 "$ROOT/res/fonts/OFL-jost.txt" "$ROOT/res/fonts/OFL-noto.txt" "$C/Licenses/"
install -m 644 "$ROOT/res/fonts/PIXEL-FONTS.md" "$C/Licenses/Pixel-fonts.md"
# Lore's faces for an ebook and their licenses, and Josefin Sans's; and the
# folder ebooks go in, on a new card
mkdir -p "$C/TortOS/fonts" "$C/Books"
install -m 644 "$ROOT"/res/fonts/reading/*.ttf "$C/TortOS/fonts/"
install -m 644 "$ROOT"/res/fonts/reading/*-OFL.txt "$C/Licenses/"
install -m 644 "$ROOT/res/fonts/OFL.txt" "$C/Licenses/JosefinSans-OFL.txt"
for set in classic fancy; do
	for card in FAVORITES LORE MUSE PORTS RECENT PICO8 PS DC; do
		install -m 644 "$ROOT/res/cards/$set/$card.png" "$C/TortOS/cards/$set/$card.png"
	done
done
# ChaOS's Physical Media set (src/cards.h): not in TortOS's image, so all of
# it, one card per system and the shelves', named as systems.cfg names them
mkdir -p "$C/TortOS/cards/media"
install -m 644 "$ROOT"/res/cards/media/*.png "$C/TortOS/cards/media/"
for card in $(awk -F'|' '$1=="sys"{gsub(/[ \t]/,"",$6); print $6}' "$ROOT/config/systems.cfg") \
            FAVORITES.png LORE.png MUSE.png RECENT.png; do
	[ -s "$C/TortOS/cards/media/$card" ] || { echo "Physical Media has no $card" >&2; exit 1; }
done
# One ROM folder per console, with the .media folder box art goes in, as
# mk/payload.sh makes them: TortOS's image has only TortOS's consoles, so
# without this a fresh card had no PlayStation folder (seen on 2.7.3-test2).
# Read from systems.cfg (awk, not sed: folder names contain spaces).
awk -F'|' '$1=="sys"{gsub(/^[ \t]+|[ \t]+$/,"",$3); print $3}' "$ROOT/config/systems.cfg" |
while IFS= read -r folder; do
	mkdir -p "$C/Roms/$folder/.media"
done
# bash's license beside the others; its source is in the sources archive
# (tools/chaos-sources.sh)
tar -xJOf "$ROOT/dist/brick/bash-source.tar.xz" bash-5.1.16/COPYING > "$C/Licenses/bash.txt"
chmod 644 "$C/Licenses/bash.txt"
tar -xJOf "$ROOT/dist/brick/unsquashfs-source.tar.xz" unsquashfs-source/squashfs-tools/COPYING > "$C/Licenses/squashfs-tools.txt"
chmod 644 "$C/Licenses/squashfs-tools.txt"
tar -xJOf "$ROOT/dist/brick/chdman-source.tar.xz" chdman-source/LICENSES.txt > "$C/Licenses/ChaOS-chdman.txt"
chmod 644 "$C/Licenses/ChaOS-chdman.txt"
# PCSX-ReARMed's (GPL-2.0), named ChaOS- so that a small update brings it with
# the core; its source is in the sources archive
tar -xJOf "$ROOT/dist/brick/pcsx_rearmed-source.tar.xz" pcsx_rearmed-7b0e8f8f/COPYING > "$C/Licenses/ChaOS-PCSX-ReARMed.md"
chmod 644 "$C/Licenses/ChaOS-PCSX-ReARMed.md"
# Beetle SuperGrafx's (GPL-2.0), the same way
tar -xJOf "$ROOT/dist/brick/supergrafx-source.tar.xz" beetle-supergrafx-9c11dcd2/COPYING > "$C/Licenses/ChaOS-Beetle-SuperGrafx.md"
chmod 644 "$C/Licenses/ChaOS-Beetle-SuperGrafx.md"
# and the port libraries' licenses, each project's own text
mkdir -p "$C/Licenses/ports"
for p in "ogg COPYING" "vorbis COPYING" "flac COPYING.Xiph" "flac COPYING.GPL" "opus COPYING" \
         "opusfile COPYING" "mpg123 COPYING" "openal-soft COPYING" "SDL_mixer LICENSE.txt" \
         "SDL2 LICENSE.txt" "bzip2 LICENSE" "zstd LICENSE" "libmodplug COPYING" \
         "libsndfile COPYING" "speex COPYING" "SDL2_gfx LICENSE" "fluidsynth LICENSE" \
         "SDL_net LICENSE.txt"; do
	set -- $p
	tar -xJOf "$ROOT/dist/brick/portlibs-source.tar.xz" "portlibs-source/$1/$2" > "$C/Licenses/ports/$1-${2%.txt}.txt"
done
# and the rest's (dist/brick/portset): each package's own copyright file, the
# licenses those name, and where every source is
tar -xJf "$ROOT/dist/brick/portset.tar.xz" -C "$C/Licenses/ports" --no-same-owner --strip-components=1 Licenses
mkdir -p "$C/Licenses/ports/32-bit"
tar -xJf "$ROOT/dist/brick/armhf.tar.xz" -C "$C/Licenses/ports/32-bit" --no-same-owner --strip-components=1 --exclude=Licenses/common-licenses Licenses
grep -v '^#' "$ROOT/dist/brick/portset/SOURCES.txt" | awk '{print $3}' > "$C/Licenses/ports/sources.txt"
# GCEM, inside FluidSynth
tar -xJOf "$ROOT/dist/brick/portlibs-source.tar.xz" "portlibs-source/fluidsynth/gcem/LICENSE" > "$C/Licenses/ports/fluidsynth-gcem-LICENSE.txt"
# Deadcast's, and what is in it
tar -xJf "$ROOT/dist/brick/deadcast.tar.xz" -C "$C/Licenses" --no-same-owner --strip-components=1 Licenses
# PortMaster's Python (tools/build-python.sh): CPython's license
install -m 644 "$ROOT/res/ports/python/LICENSE.Python.txt" "$C/Licenses/ports/python-LICENSE.txt"
find "$C/Licenses/ports" -type f -exec chmod 644 {} +
find "$C/Licenses/ports" -type d -exec chmod 755 {} +
rm -rf "$C/TortOS/overlays"
cp -R "$ROOT/res/overlays" "$C/TortOS/overlays"
find "$C/TortOS/overlays" -type d -exec chmod 755 {} +
find "$C/TortOS/overlays" -type f -exec chmod 644 {} +
# ChaOS's own wallpapers (src/wallpaper.h); the player's are in the card's Wallpapers/
rm -rf "$C/TortOS/wallpapers"
cp -R "$ROOT/res/wallpapers" "$C/TortOS/wallpapers"
chmod 755 "$C/TortOS/wallpapers"
chmod 644 "$C/TortOS/wallpapers/"*
# ChaOS Transfer's page: the launcher serves it off the card, so it is the
# card's copy that has to be ChaOS's (mk/payload.sh does the same)
rm -f "$C/TortOS/res/web/"*.html "$C/TortOS/res/web/"*.svg "$C/TortOS/res/web/"*.js "$C/TortOS/res/web/"*.css
install -m 644 "$ROOT/res/web/"* "$C/TortOS/res/web/"
# Over the cable the page wears the cable's name, ChaOS Wire (sys_menu.h)
sed 's/ChaOS Transfer/ChaOS Wire/g' "$ROOT/res/web/index.html" > "$C/TortOS/res/web/wire.html"
chmod 644 "$C/TortOS/res/web/wire.html"
# The boot: ChaOS's logo flying together (tools/genchaosmotion.py), in
# place of TortOS's flyby, for plastron's splash
install -m 644 "$ROOT/res/boot/chaos-splash-brick.bin" "$W/root/usr/share/splash/frames.bin"
# The games partition is called ChaOS on a computer (tools/chaos-datapart.sh)
sh "$ROOT/tools/chaos-datapart.sh" "$W/root/etc/init.d/datapart"
# Pairings kept on a card with no partition for them (tools/chaos-bluetooth.sh)
sh "$ROOT/tools/chaos-bluetooth.sh" "$W/root/etc/init.d/bluetooth" "$W/root/etc/init.d/datapart"
mkdir -p "$W/root/usr/share/chaos"
install -m 644 "$ROOT/dist/brick/bluetooth-state.gz" "$W/root/usr/share/chaos/bluetooth-state.gz"
# What a computer calls the Brick on the USB cable
sed -i 's|echo TortOS > \$g/strings/0x409/manufacturer|echo ChaOS > $g/strings/0x409/manufacturer|' "$W/root/etc/init.d/usbgadget"
install -m 644 "$ROOT/CREDITS.md" "$C/Licenses/ChaOS.md"
V=$(tr -d ' \n' < "$ROOT/CHAOS_VERSION")
# A test build (2.6.0-test1, the testing channel: src/update.h) seeds as just
# before the release it leads to: init.d/tortos reads TortOS/VERSION as three
# numbers at every boot, and a version it can't read would have it copy ChaOS
# onto the card at every boot. So 2.6.0-test1 is 2.5.999 there, and in
# SEED_V; TortOS/CHAOS keeps the real name.
NUM=${V%%-*}
IFS=. read -r va vb vc <<EOF
$NUM
EOF
SEED=$((va * 1000000 + vb * 1000 + ${vc:-0}))
SV=$NUM
if [ "$NUM" != "$V" ]; then
	case "$V" in *-test|*-test[0-9]*) ;; *) echo "CHAOS_VERSION $V: a test build is N.N.N-test" >&2; exit 1 ;; esac
	SEED=$((SEED - 1))
	SV=$((SEED / 1000000)).$((SEED / 1000 % 1000)).$((SEED % 1000))
fi
# A test image for the maintainer (CHAOS_TEST_IMAGE=<label>, never in a
# release): the version it leads to, not a higher one. Test images were
# numbered past the release (2.8.14-test to 2.8.18-test while 2.8.13-test
# was made), which left the maintainer's card ahead of the real draft, and
# a card takes an image's files only when its number is higher: 2.8.13-test
# couldn't be installed over 2.8.18-test (the maintainer, 2026-12-11). So
# a test image seeds one below what its release will (that release always
# takes over it), and its boot takes its files whenever the card holds
# another build (ChaOS/TESTIMAGE, below), whatever the numbers say.
TEST_IMAGE=${CHAOS_TEST_IMAGE:-}
if [ -n "$TEST_IMAGE" ]; then
	[ -z "${GITHUB_ACTIONS:-}" ] || { echo "CHAOS_TEST_IMAGE is for a test image, never a release" >&2; exit 1; }
	case "$TEST_IMAGE" in *[!A-Za-z0-9.-]*) echo "CHAOS_TEST_IMAGE: letters, digits, . and - only" >&2; exit 1 ;; esac
	SEED=$((SEED - 1))
	SV=$((SEED / 1000000)).$((SEED / 1000 % 1000)).$((SEED % 1000))
	# One build, told apart from every other: a new one is taken at its
	# first boot, the same one is not copied again
	printf '%s test image %s %s %s\n' "$V" "$TEST_IMAGE" \
		"$(git -C "$ROOT" rev-parse --short HEAD 2>/dev/null || echo nogit)" "$(date -u +%Y%m%d%H%M%S)" \
		> "$C/TortOS/TESTIMAGE"
	chmod 644 "$C/TortOS/TESTIMAGE"
fi
echo "$SV" > "$C/TortOS/VERSION"
echo "$V" > "$C/TortOS/CHAOS"
chmod 644 "$C/TortOS/VERSION" "$C/TortOS/CHAOS"
INIT=$W/root/etc/init.d/tortos
grep -q '^SEED_V=' "$INIT" || { echo "no SEED_V in the image's init.d/tortos" >&2; exit 1; }
sed -i "s/^SEED_V=.*/SEED_V=$SEED/" "$INIT"
grep -q '^newer_seed() {$' "$INIT" || { echo "no newer_seed in the image's init.d/tortos" >&2; exit 1; }
sed -i '/^newer_seed() {$/a\
	# ChaOS: a card whose TortOS is not ChaOS gets ChaOS, whatever its version\
	[ -f "$CARD/TortOS/CHAOS" ] || return 0' "$INIT"
[ -f "$NOTICE" ] && install -m 644 "$NOTICE" "$C/Licenses/ChaOS-diatom.md"

# ChaOS's own folder on the card is ChaOS/, where TortOS's was TortOS/: the
# image's copy, the launch script's and the Bluetooth player's paths, and
# plastron's init.d/tortos, which copies it onto the card. A TortOS card has
# no ChaOS/launch.sh, so its first ChaOS boot copies ChaOS on; then the old
# TortOS/ (TortOS's own files only, by its own design) goes, keeping where
# the shelf was and what was playing. The launcher looks in /mnt/SDCARD/ChaOS
# (src/device/brick.c), ChaOS Installer in either.
mv "$C/TortOS" "$C/ChaOS"
sed -i 's|/mnt/SDCARD/TortOS|/mnt/SDCARD/ChaOS|' "$C/ChaOS/launch.sh" "$W/root/etc/init.d/bluetooth"
grep -q '^TORTOS_DIR=/mnt/SDCARD/ChaOS$' "$C/ChaOS/launch.sh" || { echo "launch.sh has changed: check its folder" >&2; exit 1; }
grep -q 'SDCARD/ChaOS/btplayer' "$W/root/etc/init.d/bluetooth" || { echo "bluetooth has changed: check its path" >&2; exit 1; }
# bluealsa keeps a headset's stream 5 s after a program lets go of it. SDL
# (PICO-8, most ports) closes the sound device and opens it again at once
# as it starts, and that open waited on the headset: PICO-8 hung, an SDL
# port loaded slowly with no sound (2.8.1-test1, on a Brick). bluealsa's
# manual names --keep-alive for exactly that. The stream, not the device:
# Muse, a game or a port still opens it one at a time, as before.
grep -q '^	daemon bluealsa bluealsa -S -p a2dp-source -p hfp-ag --a2dp-volume$' "$W/root/etc/init.d/bluetooth" ||
	{ echo "bluetooth has changed: check how it starts bluealsa" >&2; exit 1; }
sed -i 's|^\(	daemon bluealsa bluealsa -S -p a2dp-source -p hfp-ag --a2dp-volume\)$|\1 --keep-alive=5|' "$W/root/etc/init.d/bluetooth"
grep -q -- '--a2dp-volume --keep-alive=5$' "$W/root/etc/init.d/bluetooth" || { echo "bluealsa's keep-alive didn't go in" >&2; exit 1; }
sed -i 's|\$CARD/TortOS|$CARD/ChaOS|g; s|\$SEED/TortOS|$SEED/ChaOS|g; s|= TortOS \]|= ChaOS ]|' "$INIT"
grep -q 'TortOS copied onto the card' "$INIT" || { echo "init.d/tortos has changed: check the seed" >&2; exit 1; }
# A test image's files are taken whenever the card holds another build
# (tools/testimage-rule.sh; make check-testimage). Only in a test image, so
# a release's root, and its system id, are as before.
[ -z "$TEST_IMAGE" ] || sh "$ROOT/tools/testimage-rule.sh" "$INIT"
cat > "$W/move.sh" <<'MOVE'
	# ChaOS: TortOS's folder from before, once ChaOS is on: where the shelf
	# was and what was playing kept, the rest, TortOS's own files, gone
	if [ -d "$CARD/TortOS" ]; then
		for f in .last .playing; do
			[ -f "$CARD/TortOS/$f" ] && [ ! -f "$CARD/ChaOS/$f" ] && cp "$CARD/TortOS/$f" "$CARD/ChaOS/"
		done
		rm -rf "$CARD/TortOS" && echo "tortos: TortOS's old folder removed" > /dev/kmsg
	fi
MOVE
sed -i "/echo \"tortos: TortOS copied onto the card\" > \/dev\/kmsg/r $W/move.sh" "$INIT"
sed -i 's/tortos: TortOS copied onto the card/tortos: ChaOS copied onto the card/' "$INIT"
grep -q "TortOS's old folder removed" "$INIT" || { echo "init.d/tortos: the move did not go in" >&2; exit 1; }
# Updates over Wi-Fi (src/update.h): which TortOS release this card's boot
# partition is, so the launcher offers only updates for the same one, and
# launch.sh's last line rebooting instead of powering off when the launcher
# leaves the flag for an update to install at the next boot
# ChaOS's own boot files make it a base of its own: TORTOS_BASE and
# PLASTRON_REV, "2.2.0+p1", so a card on TortOS's own boot files is offered
# the whole image (System Update, over Wi-Fi) to get them
if [ -f "$ROOT/PLASTRON_REV" ]; then
	printf '%s+%s' "$(tr -d ' \n' < "$ROOT/TORTOS_BASE")" "$(tr -d ' \n' < "$ROOT/PLASTRON_REV")" > "$C/ChaOS/BASE"
else
	tr -d ' \n' < "$ROOT/TORTOS_BASE" > "$C/ChaOS/BASE"
fi
chmod 644 "$C/ChaOS/BASE"
L=$C/ChaOS/launch.sh
# ChaOS's logs are chaos.log (and .1 to .9), as a player sees them on the card
# and in Download logs; a card's older tortos.log files take the new name on
# its first boot with this, so they still rotate out
grep -q '^LOG=$LOGS_PATH/tortos.log$' "$L" || { echo "launch.sh has changed: check its log" >&2; exit 1; }
sed -i 's|^LOG=$LOGS_PATH/tortos.log$|for f in "$LOGS_PATH"/tortos.log*; do [ -f "$f" ] \&\& mv -f "$f" "$LOGS_PATH/chaos.log${f#"$LOGS_PATH"/tortos.log}"; done\nLOG=$LOGS_PATH/chaos.log|; s|this one and tortos.log.1 to .9|this one and chaos.log.1 to .9|' "$L"
grep -q '^LOG=$LOGS_PATH/chaos.log$' "$L" || { echo "launch.sh: the log did not take its name" >&2; exit 1; }
# Diatom in the card's zone from its start (the launcher keeps it in
# .userdata/<device>/zone, src/main.c zone_set): launch.sh starts it before
# the launcher, and its log lines were in UTC, hours off the launcher's
grep -q '^	"$TORTOS_DIR/diatom" --socket "$TORTOS_DIATOM_SOCKET" \\$' "$L" || { echo "launch.sh has changed: check how it starts Diatom" >&2; exit 1; }
sed -i 's|^	"$TORTOS_DIR/diatom" --socket "$TORTOS_DIATOM_SOCKET" \\$|	z=""; [ -r "$USERDATA_PATH/zone" ] \&\& read -r z < "$USERDATA_PATH/zone"\n	${z:+env TZ="$z"} "$TORTOS_DIR/diatom" --socket "$TORTOS_DIATOM_SOCKET" \\|' "$L"
grep -q 'env TZ="$z"} "$TORTOS_DIR/diatom"' "$L" || { echo "launch.sh: Diatom's zone did not go in" >&2; exit 1; }
# Bluetooth's reconnect loop is TortOS's own from 2.3.0 (ead491b): launch.sh
# runs it for as long as the Brick is up, asleep on /tmp/tortos_bton while
# Bluetooth is off, and the launcher's switch wakes it (bt_loop_wake,
# src/bt.c). ChaOS's own copy of it (bt-reconnect.sh, 2026-11-27) is gone;
# make check-btloop runs this one.
grep -q '^bt_park() {$' "$L" && grep -q 'read _ < /tmp/tortos_bton$' "$L" &&
	grep -q '^if \[ "$BLUETOOTH" != 1 \]; then bt_loop & fi$' "$L" ||
	{ echo "launch.sh has changed: check how the launcher wakes the Bluetooth loop" >&2; exit 1; }
# ChaOS's bt_park (sd/brick/launch.sh, the one check-btloop runs) in place of
# TortOS's: TortOS's opened the pipe for reading alone, and a wake in the
# instant before that open was lost, the loop asleep with Bluetooth on. Only
# over TortOS 2.3.0's own, line for line; anything else is looked at first.
PARK=$(sed -n '/^bt_park() {$/,/^}$/p' "$L")
[ "$PARK" = "$(printf '%s\n' 'bt_park() {' \
	'	[ -p /tmp/tortos_bton ] || { rm -f /tmp/tortos_bton; mkfifo /tmp/tortos_bton; }' \
	'	# Without the pipe the read below would fail at once, and bt_loop spin.' \
	'	[ -p /tmp/tortos_bton ] || return 1' \
	'	read _ < /tmp/tortos_bton' \
	'	return 0' \
	'}')" ] || { echo "launch.sh's bt_park has changed: check ChaOS's against it" >&2; exit 1; }
sed -n '/^bt_park() {$/,/^}$/p' "$ROOT/sd/brick/launch.sh" > "$W/bt_park"
grep -q '3<> /tmp/tortos_bton$' "$W/bt_park" || { echo "sd/brick/launch.sh has no bt_park of ChaOS's" >&2; exit 1; }
awk -v f="$W/bt_park" '
	/^bt_park\(\) \{$/ { while ((getline l < f) > 0) print l; skip = 1; next }
	skip && /^}$/ { skip = 0; next }
	!skip' "$L" > "$L.new" && mv "$L.new" "$L"
[ "$(sed -n '/^bt_park() {$/,/^}$/p' "$L")" = "$(cat "$W/bt_park")" ] ||
	{ echo "launch.sh: ChaOS's bt_park did not go in" >&2; exit 1; }
[ "$(tail -n 1 "$L")" = "poweroff" ] || { echo "launch.sh has changed: check how it ends" >&2; exit 1; }
sed -i '$d' "$L"
cat >> "$L" <<'EOF2'
# ChaOS: an update installs at the next boot (src/update.h): boot again rather
# than power off
if [ -f /tmp/chaos_reboot ]; then reboot; else poweroff; fi
EOF2
# Updates over Wi-Fi come in two sizes (src/update.h). Most releases change
# only ChaOS's own files on the card - the launcher, the emulator, overlays,
# the web page - and send just those (APP_OUT: ChaOS/ without the cores, which
# are TortOS's and change only with it, and ChaOS's notices in Licenses/). One
# that changes the system around them (the kernel's modules, init scripts,
# the boot animation) sends the whole root. Which is which: SYSTEM, a hash of
# the root with ChaOS's copy left out and the version it seeds blanked, in
# ChaOS/SYSTEM on the card and in ChaOS-ota.txt; the same on both, and only
# the files are needed.
SYS_ID=$(cd "$W/root" && find . -path ./usr/share/tortos/card -prune -o \( -type f -o -type l \) -print \
	| LC_ALL=C sort | while read -r f; do
		if [ -L "$f" ]; then printf '%s -> %s\n' "$f" "$(readlink "$f")"
		elif [ "$f" = ./etc/init.d/tortos ]; then printf '%s ' "$f"; sed 's/^SEED_V=.*/SEED_V=/' "$f" | sha256sum
		else printf '%s ' "$f"; sha256sum < "$f"; fi
	done | sha256sum | cut -c1-16)
echo "$SYS_ID" > "$C/ChaOS/SYSTEM"
chmod 644 "$C/ChaOS/SYSTEM"
if [ -n "$APP_OUT" ]; then
	# TortOS's cores stay out; ChaOS's own go in, PlayStation's and the
	# SuperGrafx's, so a small update brings them
	EXCL=$(cd "$C" && for f in ChaOS/cores/*; do
		[ "$f" = ChaOS/cores/pcsx_rearmed_libretro.so ] || [ "$f" = ChaOS/cores/mednafen_supergrafx_libretro.so ] || printf -- '--exclude=%s ' "$f"; done)
	# shellcheck disable=SC2086
	tar -C "$C" --owner=0 --group=0 --sort=name $EXCL -cf - ChaOS \
		$(cd "$C" && ls Licenses/ChaOS*.md 2>/dev/null) | xz -T0 -9 > "$APP_OUT"
fi
echo "system $SYS_ID"
chown -R 0:0 "$C"

mksquashfs "$W/root" "$W/new.sqfs" -comp lz4 -Xhc -b 131072 -noappend -no-xattrs -quiet > /dev/null
[ "$(stat -c%s "$W/new.sqfs")" -le $((COUNT * 512)) ] || { echo "the new root does not fit" >&2; exit 1; }
# The root alone too, for updates over Wi-Fi: what plastron's boot writes
# over the root partition when it finds it on the card (src/update.h)
if [ -n "$ROOT_OUT" ]; then cp "$W/new.sqfs" "$ROOT_OUT"; fi
dd if=/dev/zero of="$W/card.img" bs=512 seek="$START" count="$COUNT" conv=notrunc status=none
dd if="$W/new.sqfs" of="$W/card.img" bs=512 seek="$START" conv=notrunc status=none
xz -T0 -6 -c "$W/card.img" > "$OUT"
echo "wrote $OUT"

#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-or-later
# ChaOS: Dreamcast's scripts (res/deadcast) with stand-ins for the kernel's
# modules and for Deadcast: the GPU's driver changed and changed back in every
# way that can go wrong, and what run.sh hands the emulator.
ROOT=$(cd "$(dirname "$0")/.." && pwd)
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
bad=0
ck() { if [ "$1" = "$2" ]; then echo "ok   $3"; else echo "FAIL $3: got [$1], not [$2]"; bad=1; fi; }

# --- gpu.sh: rmmod and insmod keep a list as /proc/modules has it
mkdir -p "$D/bin" "$D/new/firmware" "$D/old" "$D/dri"
for f in new/pvrsrvkm.ko new/libvulkan.so.1 new/firmware/rgx.fw.22.102.54.38 old/pvrsrvkm.ko old/dc_sunxi.ko; do echo x > "$D/$f"; done
cat > "$D/bin/insmod" <<'S'
#!/bin/sh
[ ! -e "$T/no-$(basename "$(dirname "$1")")-$(basename "$1")" ] || { echo "can't insert" >&2; exit 1; }
echo "$(basename "$1" .ko) 1 0" >> "$T/modules"; echo "in $(basename "$(dirname "$1")")/$(basename "$1") fw=$(tr -d '\0' < "$T/fw")" >> "$T/did"
S
cat > "$D/bin/rmmod" <<'S'
#!/bin/sh
[ ! -e "$T/busy-$1" ] || { echo "Resource temporarily unavailable" >&2; exit 1; }
grep -v "^$1 " "$T/modules" > "$T/m2"; mv "$T/m2" "$T/modules"; echo "out $1" >> "$T/did"
S
printf '#!/bin/sh\n' > "$D/bin/sleep"
chmod +x "$D/bin/"*
gpu() { T=$D PATH="$D/bin:$PATH" CHAOS_GPU_NEW=$D/new CHAOS_GPU_OLD=$D/old CHAOS_GPU_FW=$D/fw CHAOS_GPU_MODS=$D/modules \
	CHAOS_GPU_DRI=$D/dri CHAOS_GPU_MARK=$D/mark CHAOS_GPU_PROC=$D/proc sh "$ROOT/res/deadcast/gpu.sh" "$1" > "$D/said" 2>&1; }
boot() { rm -f "$D"/busy-* "$D"/no-* "$D"/mark* "$D/did"; printf 'pvrsrvkm 1 0\ndc_sunxi 1 0\n' > "$D/modules"; : > "$D/fw"; : > "$D/dri/renderD128"; }
did() { [ -e "$D/did" ] && tr '\n' ';' < "$D/did"; }
fw() { tr -d '\0' < "$D/fw"; }

boot; gpu new; ck "$?" 0 "the driver with Vulkan goes in"
ck "$(did)" "out dc_sunxi;out pvrsrvkm;in new/pvrsrvkm.ko fw=$D/new/firmware;" "the display's half first, and its firmware's folder set before it"
rm "$D/did"; gpu old; ck "$?" 0 "and the system's comes back"
ck "$(did)" "out pvrsrvkm;in old/pvrsrvkm.ko fw=;in old/dc_sunxi.ko fw=;" "the firmware's folder put back before the system's driver"
ck "$(ls "$D"/mark* 2>/dev/null)" "" "with nothing left to put right"
rm "$D/did"; gpu old; ck "$? $(did)" "0 " "asked again, it does nothing"

boot; : > "$D/busy-pvrsrvkm"; gpu new; ck "$?" 1 "a driver still in use: said"
ck "$(sort "$D/modules" | cut -d' ' -f1 | tr '\n' ' ')[$(fw)]" "dc_sunxi pvrsrvkm []" "and the system's is whole again"
ck "$(ls "$D"/mark* 2>/dev/null)" "" "nothing left to put right"

boot; : > "$D/no-new-pvrsrvkm.ko"; gpu new; ck "$?" 1 "a new driver that won't load: said"
ck "$(sort "$D/modules" | cut -d' ' -f1 | tr '\n' ' ')[$(fw)]$(did | grep -c 'in old/pvrsrvkm.ko fw=;')" "dc_sunxi pvrsrvkm []1" "and the system's back in, with its own firmware"

boot; rm "$D/dri/renderD128"; gpu new; ck "$?" 1 "a new driver that finds no GPU: said"
ck "$(did | grep -c 'out pvrsrvkm;in old/pvrsrvkm.ko fw=;in old/dc_sunxi.ko')" 1 "taken out, and the system's back"

boot; gpu new; : > "$D/busy-pvrsrvkm"; gpu old; ck "$?" 1 "one that won't come out again: said, for a restart"
ck "$([ -e "$D/mark" ] && echo there)" there "and the mark stays, for the next launcher"
rm "$D/busy-pvrsrvkm"; gpu old; ck "$?" 0 "which puts it right"

# a system on that driver altogether (tools/gpu119-all.sh): never touched
boot; : > "$D/new/all"; for w in recover old new; do gpu $w; ck "$? $(did)" "0 " "one driver for the system: $w changes nothing"; done
ck "$([ -e "$D/mark" ] && echo there)" there "the mark while a game runs, for a launcher that dies"
/bin/sleep 60 & P=$!
mkdir -p "$D/proc/$P/fd" "$D/proc/1/fd"; ln -s /dev/dri/renderD128 "$D/proc/$P/fd/5"
( while kill -0 $P 2>/dev/null; do /bin/sleep 0.05; done; rm -rf "$D/proc/$P" ) &
gpu recover; ck "$? $(did)$(ls "$D"/mark* 2>/dev/null)" "0 " "and the next launcher clears it"
wait $P 2>/dev/null; ck "$?" 143 "with the game that still had the GPU ended"
wait; rm -rf "$D/proc/1"; gpu new; gpu old; ck "$(ls "$D"/mark* 2>/dev/null)" "" "a game that ends clears it too"
rm "$D/dri/renderD128"; gpu new; ck "$?" 1 "and one that found no GPU: said"
rm "$D/new/all"

# a launcher that died with a game running: the game still has the GPU open,
# and the driver couldn't be changed back until it was ended (the review,
# 2026-12-24)
boot; gpu new; /bin/sleep 60 & P=$!
kill -STOP $P   # as the power menu leaves it
mkdir -p "$D/proc/$P/fd" "$D/proc/1/fd"; ln -s /dev/dri/renderD128 "$D/proc/$P/fd/5"; ln -s /dev/null "$D/proc/1/fd/0"
for i in 2 3 4 5 6 7 8 9; do mkdir -p "$D/proc/$i/fd"; for j in 0 1 2 3 4 5 6 7 8 9; do ln -s /dev/null "$D/proc/$i/fd/$j"; done; done
T0=$(date +%s)
( while kill -0 $P 2>/dev/null; do /bin/sleep 0.05; done; rm -rf "$D/proc/$P" ) &
printf '#!/bin/sh\nexec /bin/sleep 0.05\n' > "$D/bin/sleep"
gpu recover; ck "$?" 0 "after a launcher that died, the system's driver comes back"
kill -0 $P 2>/dev/null; ck "$?" 1 "whatever still had the GPU open ended first, stopped or not"
ck "$([ $(($(date +%s) - T0)) -lt 6 ] && echo soon)" soon "well inside the launcher's 45 s"
ck "$(did | grep -c 'in old/dc_sunxi.ko fw=;')$(ls "$D"/mark* 2>/dev/null)" 1 "and nothing left to put right"
printf '#!/bin/sh\n' > "$D/bin/sleep"
boot; gpu recover; ck "$? $(did)" "0 " "nothing to recover: nothing touched"

boot; rm "$D/new/libvulkan.so.1"; gpu new; ck "$? $(did)" "1 " "files missing: nothing touched"

# --- run.sh
C=$D/card; mkdir -p "$C/ChaOS" "$C/Roms/Dreamcast/Shenmue" "$D/dc" "$D/ud"
echo 9.9.9 > "$C/ChaOS/CHAOS"
cp "$ROOT/res/deadcast/run.sh" "$ROOT/res/deadcast/emu.cfg" "$D/dc/"
cat > "$D/dc/deadcast" <<'S'
#!/bin/sh
echo "disc=$1"; echo "rom=$DEADCAST_ROM"; echo "bios=$DEADCAST_BIOS_PATH"; echo "chaos=$DEADCAST_CHAOS"; echo "sticks=$CHAOS_STICKS"
exit 7
S
chmod +x "$D/dc/deadcast"
: > "$C/Roms/Dreamcast/Rez.chd"; : > "$C/Roms/Dreamcast/Shenmue/Shenmue (Disc 1).gdi"
printf '\357\273\277\r\n#EXTM3U\r\nShenmue (Disc 1).gdi\r\nShenmue (Disc 2).gdi\r\n' > "$C/Roms/Dreamcast/Shenmue/Shenmue.m3u"
run() { CHAOS_USERDATA=$D/ud CHAOS_CARD=$C CHAOS_ROOT=$C/ChaOS CHAOS_STICKS=leftx:a0, sh "$D/dc/run.sh" "$1"; }
L=$D/ud/deadcast/last.log
said() { sed -n "s|^$1=||p" "$L"; }
run "$C/Roms/Dreamcast/Rez.chd"; ck "$?" 7 "run.sh ends as Deadcast did"
ck "$(said disc)" "$C/Roms/Dreamcast/Rez.chd" "a disc is handed over"
ck "$(said bios)" "$C/Bios:$C/Bios/DC" "the BIOS from Bios, or Bios/DC"
ck "$(said chaos)$(said sticks)" "1leftx:a0," "it is told it is on ChaOS, and the sticks"
CFG=$D/ud/deadcast/emu.cfg
val() { awk -v k="$1" '/^\[/ { s = $0 } s == "[config]" && index($0, k " =") == 1 { sub(/^[^=]*= /, ""); print }' "$CFG"; }
ck "$(val Dreamcast.VMUPath)|$(val Dreamcast.SavestatePath)" "$C/Saves/Dreamcast|$C/Saves/Dreamcast" "VMUs and states go in Saves/Dreamcast"
ck "$([ -d "$C/Saves/Dreamcast" ] && echo there)" there "which is made"
sed -i 's/^rend.ShowFPS = no/rend.ShowFPS = yes/; s|^Dreamcast.VMUPath = .*|Dreamcast.VMUPath = /elsewhere|' "$CFG"
run "$C/Roms/Dreamcast/Shenmue/Shenmue.m3u"
ck "$(said disc)" "$C/Roms/Dreamcast/Shenmue/Shenmue (Disc 1).gdi" "a playlist starts its first disc, whatever wrote it"
ck "$(val rend.ShowFPS)|$(val Dreamcast.VMUPath)" "yes|$C/Saves/Dreamcast" "the player's settings are kept, and the saves' place"
ck "$(grep -c '^Dreamcast.VMUPath' "$CFG") $(grep -c '^\[' "$CFG")" "1 $(grep -c '^\[' "$ROOT/res/deadcast/emu.cfg")" "said once, and no section lost"
rm "$C/Roms/Dreamcast/Shenmue/Shenmue (Disc 1).gdi"; run "$C/Roms/Dreamcast/Shenmue/Shenmue.m3u"; ck "$?" 3 "a playlist whose disc is gone ends at once"

# the Brick's sed is BusyBox's, which reads no \x: a playlist with a byte order
# mark straight before #EXTM3U started nothing there, and passed here
grep -v '^#' "$ROOT/res/deadcast/run.sh" "$ROOT/res/deadcast/gpu.sh" | grep -q '\\x'; ck "$?" 1 "no \\x in what the Brick runs"
printf '\357\273\277#EXTM3U\nRez.chd\n' > "$C/Roms/Dreamcast/Rez.m3u"
run "$C/Roms/Dreamcast/Rez.m3u"; ck "$(said disc)" "$C/Roms/Dreamcast/Rez.chd" "a byte order mark before the first line is passed over"

# a Deadcast to try, on the card: a test image takes it, a release never
mkdir -p "$D/ud/deadcast"; printf '#!/bin/sh\necho card; exit 9\n' > "$D/ud/deadcast/deadcast"; chmod +x "$D/ud/deadcast/deadcast"
run "$C/Roms/Dreamcast/Rez.chd"; ck "$?" 7 "a release runs its own Deadcast"
echo 1 > "$C/ChaOS/TESTIMAGE"; run "$C/Roms/Dreamcast/Rez.chd"; ck "$?" 9 "a test image, the one on the card"
rm "$C/ChaOS/TESTIMAGE" "$D/ud/deadcast/deadcast"

# --- what ships
tar -xJf "$ROOT/dist/brick/gpu119.tar.xz" -C "$D" usr/lib/chaos-gpu
strings "$D/usr/lib/chaos-gpu/pvrsrvkm.ko" | grep -q 'rogueddk 1.19@6345021'; ck "$?" 0 "the module is the libraries' own version"
ck "$(tar -tJf "$ROOT/dist/brick/deadcast.tar.xz" | grep -c '^usr/lib/chaos-deadcast/deadcast$')" 1 "Deadcast is there"
# its Shader's scanlines, worked out for the rows of the Brick's page, which is 480 high, a line of its 240 to two:
# one bright, one dark. They were as dark as each other (2.9.6-test), as a line's middle fell between them
G=$(tar -xOJf "$ROOT/dist/brick/deadcast-source.tar.xz" --wildcards '*/shaders/quad_tv.frag' | sed -n 's/.*abs(fract(inUV\.y \* 240\.0\( + \([0-9.]*\)\)\{0,1\}) \* 2\.0 - 1\.0);.*/s\2/p')
ck "$(awk -v s="${G#s}" 'BEGIN { ok = 1; for (y = 0; y < 480; y++) { v = (y + .5) / 480 * 240 + s; g = (v - int(v)) * 2 - 1; if (g < 0) g = -g
	if (y % 2 ? g < .9 : g > .1) ok = 0 } print ok }')" "${G:+1}" "Scanlines are lines on the Brick's screen"
# its strengths (2026-12-31): at 100%, what it was before there were any, and the launcher's page knows them by name
S=$(tar -xOJf "$ROOT/dist/brick/deadcast-source.tar.xz" --wildcards '*/shaders/quad_tv.frag')
ck "$(echo "$S" | grep -c 'c \*= 1.0 + pushConstants.strength.x \* (0.14 - gap \* (0.62 - 0.34 \* bright));')$(echo "$S" | grep -c 'c \*= 1.0 + pushConstants.strength.y \* (0.22 \* lit - 0.10);')" 11 "a strength of 1 is the Shader as it was"
O=$(tar -xOJf "$ROOT/dist/brick/deadcast-source.tar.xz" --wildcards '*/core/cfg/option.cpp')
for o in ScreenEffect:0 ScanlineStrength:100 GrilleStrength:100; do
	echo "$O" | grep -q "\"rend.${o%:*}\", ${o#*:})" && grep -q "\"rend.${o%:*}\"" "$ROOT/src/main.c"; ck "$?" 0 "Dreamcast's ${o%:*}, in the game and in the menu"
done
for s in classic fancy media; do [ -s "$ROOT/res/cards/$s/DC.png" ]; ck "$?" 0 "the $s theme has its card"; done
exit $bad

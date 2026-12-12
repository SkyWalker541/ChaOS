#!/bin/sh
# make check-wifilock: the boot's wifi_on (sd/brick/launch.sh, as it is)
# run twice at once, against fake commands: a supplicant start that takes a
# second, a udhcpc that writes its pid file and stays, a wpa_cli that
# answers once something started the supplicant. What broke (the audit,
# 2026-12-10): the Wi-Fi screen opened during the boot's start could start
# the supplicant twice, or a second udhcpc. The launcher takes the same
# locks (src/wifi.c); here the shell's side, in sh and busybox ash.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
W=$(mktemp -d)
trap 'rm -rf "$W"' EXIT
mkdir "$W/bin"
cat > "$W/initd" <<X
#!/bin/sh
echo start >> $W/starts; sleep 1
X
cat > "$W/bin/wpa_cli" <<X
#!/bin/sh
[ -s $W/starts ] || exit 1
case "\$*" in *ping*) echo PONG ;; *) echo wpa_state=COMPLETED ;; esac
X
cat > "$W/bin/udhcpc" <<'X'
#!/bin/sh
pf=; while [ $# -gt 0 ]; do [ "$1" = -p ] && pf=$2; shift; done
echo client >> "${pf%/*}/clients"
( sleep 20 ) & echo $! > "$pf"
sleep 0.5
X
chmod +x "$W/initd" "$W/bin/"*
sed -n '/^WPA_SOCK=/,/^}/p' "$ROOT/sd/brick/launch.sh" |
	sed -e "s|/etc/init.d/wpa_supplicant|$W/initd|" -e "s|/var/run/udhcpc.wlan0.pid|$W/pid|" \
	    -e "s|/tmp/chaos-wifi-up.lock|$W/up.lock|" -e "s|/tmp/chaos-dhcp.lock|$W/dhcp.lock|" > "$W/fn.sh"
grep -q "$W/up.lock" "$W/fn.sh" && grep -q "$W/dhcp.lock" "$W/fn.sh" ||
	{ echo "FAIL: launch.sh's wifi_on has changed: check its locks"; exit 1; }
fail=0
for sh in sh "busybox sh"; do
	command -v ${sh%% *} > /dev/null || { echo "wifilock-check: no ${sh%% *} here"; continue; }
	: > "$W/starts"; : > "$W/clients"; : > "$W/pid"
	PATH=$W/bin:$PATH LOG=/dev/null $sh -c ". $W/fn.sh; wifi_on & wifi_on & wait"
	s=$(wc -l < "$W/starts"); c=$(wc -l < "$W/clients")
	if [ "$s" = 1 ] && [ "$c" = 1 ] && flock -n "$W/up.lock" true && flock -n "$W/dhcp.lock" true &&
	   kill -0 "$(cat "$W/pid")" 2> /dev/null; then
		echo "ok:   $sh: one supplicant start, one client, the locks free with it running"
	else
		echo "FAIL: $sh: $s start(s), $c client(s), or a lock still held"; fail=1
	fi
	kill "$(cat "$W/pid")" 2> /dev/null || true
done
[ "$fail" = 0 ] && echo "ok: the boot's Wi-Fi start takes turns" || { echo "FAILED: the boot's Wi-Fi start"; exit 1; }

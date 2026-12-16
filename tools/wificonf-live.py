"""Wi-Fi: every kind of name and password, through a real wpa_supplicant
(ChaOS, 2026-12-16). Each is set as wifi_connect sets it (the name as hex,
the password as wificonf-check's `arg` gives it, WPA2 and WPA3 unless it went
as a key, PMF where offered; open networks NONE), saved, mended
(wificonf_repair), and then the supplicant is started again from that file,
as at the next boot: it has to start, and hold every network as it was set.

Before this, a password with a quote and a "#" left a file it refused at the
next start, and a 64-digit key was never saved. wpa_supplicant runs on the
loopback with its wired driver, which needs no radio: the config is all that
is tested. WPA_SUPPLICANT and WPA_CLI name the binaries (the Brick has 2.11);
skipped when there are none."""
import os, shutil, signal, subprocess, sys, tempfile, time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHECK = f"{ROOT}/build-native/wificonf-check"
SUP = os.environ.get("WPA_SUPPLICANT") or shutil.which("wpa_supplicant")
CLI = os.environ.get("WPA_CLI") or shutil.which("wpa_cli")
if not (SUP and CLI and os.path.exists(CHECK)):
    print("wificonf-live: no wpa_supplicant here, skipped"); sys.exit(0)

tmp = tempfile.mkdtemp(prefix="wificonf-live-")
SOCK, CONF, PID = f"{tmp}/sock", f"{tmp}/w.conf", f"{tmp}/pid"
fails = []


def ck(ok, what):
    print(("  ok    " if ok else "  FAIL  ") + what)
    if not ok: fails.append(what)


def cli(*a):
    return subprocess.run([CLI, "-p", SOCK, "-i", "lo", *a], capture_output=True).stdout.decode("utf-8", "replace").strip()


def start():
    r = subprocess.run([SUP, "-B", "-i", "lo", "-D", "wired", "-c", CONF, "-P", PID], capture_output=True)
    for _ in range(60):
        if cli("ping") == "PONG": return True
        time.sleep(0.05)
    return False


def stop():
    try: os.kill(int(open(PID).read()), signal.SIGTERM)
    except Exception: pass
    for _ in range(40):
        if not os.path.exists(f"{SOCK}/lo"): break
        time.sleep(0.05)
    time.sleep(0.1)


def arg(ssid, psk):
    a, kind = subprocess.run([CHECK, "arg", ssid, psk], capture_output=True, text=True).stdout.rstrip("\n").split("\t")
    return a, kind == "key"


def pmk(ssid, psk):
    return subprocess.run([CHECK, "pmk", ssid, psk], capture_output=True, text=True).stdout.strip()


CASES = [  # name, password (None: open)
    ("Home", "password"),
    ("My Wifi 5G", "pass word 12"),
    ('Q"uote', 'pa"ss"word'),
    ("Back\\slash", "pa\\ss\\word"),
    ("$HOME", "$PATH$1`x`;|&"),
    ("Café 📶", "pässwörd😀"),
    ("Hash#Net", "pass#word"),
    ('Q"Hash#x', 'ab"c#def'),
    ("x" * 32, "a" * 63),
    ("y", "a" * 8),
    ("z", "0123456789abcdef0123456789ABCDEF0123456789abcdef0123456789abcdef"),
    (" lead", "  spaced  "),
    ("tab\tnet", "semi;colon'apos"),
    ("Open Cafe", None),
    ('Open "#1"', None),
    ("日本語ネット", "パスワード12"),
]

if os.path.exists(SOCK): shutil.rmtree(SOCK, ignore_errors=True)
open(CONF, "w").write(f"ctrl_interface={SOCK}\nupdate_config=1\n")
os.chmod(CONF, 0o600)
try:
    if not start():
        # its wired driver needs a packet socket: root (GitHub's runner
        # isn't, the review, 2026-12-16); the offline half still runs
        print("wificonf-live: wpa_supplicant can't start here (needs root), skipped"); sys.exit(0)
    for ssid, psk in CASES:
        i = cli("add_network").splitlines()[-1]
        ok = cli("set_network", i, "ssid", ssid.encode().hex()) == "OK"
        if psk is None:
            ok &= cli("set_network", i, "key_mgmt", "NONE") == "OK"
        else:
            a, key = arg(ssid, psk)
            ok &= cli("set_network", i, "psk", a) == "OK"
            if key or cli("set_network", i, "key_mgmt", "WPA-PSK SAE") != "OK":
                cli("set_network", i, "key_mgmt", "WPA-PSK")
            cli("set_network", i, "ieee80211w", "1")
        ck(ok, f"set as wifi_connect sets it: {ssid!r}")
    ck(cli("save_config") == "OK", "saved")
    r = subprocess.run([CHECK, "repair", CONF], capture_output=True, text=True)
    ck(r.returncode == 0, f"mended ({r.stdout.strip()} lines)")
    stop()
    ck(start(), "started again from the saved file, as at the next boot")
    conf = open(CONF, encoding="utf-8", errors="replace").read()
    listed = cli("list_networks").splitlines()[1:]
    ck(len(listed) == len(CASES), f"every network kept ({len(listed)} of {len(CASES)})")
    for n, (ssid, psk) in enumerate(CASES):
        got = cli("get_network", str(n), "ssid")
        want_hex, want_q = ssid.encode().hex(), '"' + ssid + '"'
        ck(got in (want_hex, want_q), f"its name: {ssid!r}")
        if psk is None: continue
        blk = conf.split("network={")[n + 1].split("}")[0]
        line = next((l.strip() for l in blk.splitlines() if l.strip().startswith("psk=")), "")
        good = line in (f'psk="{psk}"', f"psk={pmk(ssid, psk)}") or line.lower() == f"psk={psk}".lower()
        ck(good, f"its password, or its key: {ssid!r}")
finally:
    stop()
    if fails: print(f"wificonf-live: kept {tmp}")
    else: shutil.rmtree(tmp, ignore_errors=True)
if fails:
    print(f"wificonf-live: {len(fails)} failed"); sys.exit(1)
print("ok: every kind of network survives the supplicant's restart")

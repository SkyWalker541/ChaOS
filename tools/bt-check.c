/* Bluetooth: the parts that take input from the air.
 *
 * A device name is arbitrary bytes chosen by whoever owns the headset, it
 * arrives over the radio, and this process is root. Nothing here ever hands a
 * name to a command - but an ADDRESS is handed to bluetoothctl, so the
 * validator that decides what counts as one is the boundary, and it is checked
 * rather than trusted.
 *
 * The PCM naming is checked because it has a SECOND implementation, in
 * launch.sh, which runs at boot before this binary exists. The two must agree
 * exactly or a headset gets a PCM under one name and is looked for under
 * another.
 *
 * Links src/bt.c and NOT SDL.
 */
#include "../src/bt.h"
#include "../src/bt_menu.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>

static int fails;
static void ck(int cond, const char *what)
{
	if (!cond) { printf("  FAIL %s\n", what); fails++; }
}

static void addresses(void)
{
	printf("what counts as an address:\n");
	ck(bt_mac_valid("AA:BB:CC:DD:EE:FF"), "upper case");
	ck(bt_mac_valid("a0:b1:c2:d3:e4:f5"), "lower case");
	ck(bt_mac_valid("00:00:00:00:00:00"), "all zeroes");

	ck(!bt_mac_valid(NULL), "nothing");
	ck(!bt_mac_valid(""), "empty");
	ck(!bt_mac_valid("AA:BB:CC:DD:EE"), "too short");
	ck(!bt_mac_valid("AA:BB:CC:DD:EE:FF:"), "too long");
	ck(!bt_mac_valid("AA:BB:CC:DD:EE:GG"), "not hex");
	ck(!bt_mac_valid("AA-BB-CC-DD-EE-FF"), "wrong separator");
	ck(!bt_mac_valid("AABBCCDDEEFF"), "no separators");

	/* The reason this function exists. An address is the one value that goes
	 * back out as an argument, and execv means these could never have been a
	 * shell injection - but a value that is not an address has no business
	 * reaching bluetoothctl at all, whatever the transport. */
	ck(!bt_mac_valid("AA:BB:CC:DD:EE:FF; rm -rf /"), "a command after one");
	ck(!bt_mac_valid("$(reboot)"), "a substitution");
	ck(!bt_mac_valid("../../etc/passwd"), "a path");
}

static void device_lines(void)
{
	bt_device d[8];
	int n;

	printf("reading what bluetoothctl prints:\n");
	n = bt_parse_devices(
		"Device AA:BB:CC:DD:EE:FF Shokz OpenRun Pro\n"
		"Device 11:22:33:44:55:66 JBL Go\n", d, 8);
	ck(n == 2, "two devices");
	ck(!strcmp(d[0].mac, "AA:BB:CC:DD:EE:FF"), "the first address");
	ck(!strcmp(d[0].name, "Shokz OpenRun Pro"), "a name with spaces survives whole");
	ck(!strcmp(d[1].name, "JBL Go"), "and the second");

	printf("and what it does not:\n");
	n = bt_parse_devices("", d, 8);
	ck(n == 0, "nothing at all");
	n = bt_parse_devices("Agent registered\n[bluetooth]# \n", d, 8);
	ck(n == 0, "chatter that is not a device line");
	n = bt_parse_devices("Device NOTAMAC Something\n", d, 8);
	ck(n == 0, "a line whose address is not one");
	/* A scan in an ordinary room finds a dozen BLE beacons and somebody's
	 * phone, and BlueZ prints an address for everything it cannot name. Those
	 * filled the list with rows nobody could identify, so they are skipped -
	 * a bonded one is added back by bt_visible whatever it is called. */
	n = bt_parse_devices("Device AA:BB:CC:DD:EE:FF\n", d, 8);
	ck(n == 0, "a device with no name at all is skipped");
	n = bt_parse_devices("Device AA:BB:CC:DD:EE:FF AA-BB-CC-DD-EE-FF\n", d, 8);
	ck(n == 0, "and so is one BlueZ named after its own address");
	n = bt_parse_devices("Device aa:bb:cc:dd:ee:ff AA-BB-CC-DD-EE-FF\n", d, 8);
	ck(n == 0, "whatever the case");
	n = bt_parse_devices("Device AA:BB:CC:DD:EE:FF AA-BB-CC-DD-EE-FF Speaker\n", d, 8);
	ck(n == 1, "but an address FOLLOWED by a name is a name");

	/* A name is never handed to a command, so the only requirement is that a
	 * hostile one is carried as data and does not break the parse. */
	n = bt_parse_devices("Device AA:BB:CC:DD:EE:FF ; rm -rf / #\n", d, 8);
	ck(n == 1 && !strcmp(d[0].name, "; rm -rf / #"),
	   "a name that looks like a command is just a name");

	printf("the bound is respected:\n");
	n = bt_parse_devices(
		"Device 00:00:00:00:00:01 a\nDevice 00:00:00:00:00:02 b\n"
		"Device 00:00:00:00:00:03 c\n", d, 2);
	ck(n == 2, "it stops at max rather than writing past it");
}

/* Connection state is a property of the DEVICE, not of where the cursor is.
 * The version before this asked only about the selected row, so moving the
 * cursor up to the toggle made the headset go back to reading "paired". */
static void connections(void)
{
	bt_device d[3] = {
		{ "A8:F5:E1:4A:93:71", "Shokz", true, false },
		{ "11:22:33:44:55:66", "JBL",   true, false },
		{ "AA:BB:CC:DD:EE:FF", "Other", false, true },   /* stale, must clear */
	};
	const char *real =
		"Connections:\n"
		"\t> ACL A8:F5:E1:4A:93:71 handle 128 state 1 lm MASTER AUTH ENCRYPT \n";

	printf("who is connected, from one call for all of them:\n");
	ck(bt_mark_connected(real, d, 3) == 1, "one of three");
	ck(d[0].connected, "the one hcitool listed");
	ck(!d[1].connected, "not the one it did not");
	ck(!d[2].connected, "and a stale flag is cleared rather than left standing");

	ck(bt_mark_connected("Connections:\n", d, 3) == 0, "nothing connected");
	ck(!d[0].connected, "clears the previous answer too");

	/* Case differs between hcitool and the bond directory names. */
	ck(bt_mark_connected("\t> ACL a8:f5:e1:4a:93:71 handle 1 state 1\n", d, 3) == 1,
	   "lower case matches an upper case bond");

	/* A SCO link is the microphone channel and says nothing about audio out. */
	ck(bt_mark_connected("\t> SCO A8:F5:E1:4A:93:71 handle 5 state 1\n", d, 3) == 0,
	   "a SCO link is not an audio connection");

	/* A link being SET UP is listed too, and says state 5 with no AUTH or
	 * ENCRYPT. Anything that only looks for the address calls that connected;
	 * the device did exactly that while the headset was still held by a
	 * phone, and bluetoothctl said Connected: no at the same moment. */
	ck(bt_mark_connected(
	       "\t< ACL A8:F5:E1:4A:93:71 handle 0 state 5 lm MASTER \n", d, 3) == 0,
	   "a half-open link is not a connection");
	ck(bt_mark_connected(
	       "\t> ACL A8:F5:E1:4A:93:71 handle 128 state 1 lm MASTER AUTH ENCRYPT \n",
	       d, 3) == 1, "but an established one is");

	ck(bt_mark_connected("", d, 3) == 0, "empty output");
	ck(bt_mark_connected(NULL, d, 3) == 0, "no output at all");
}

static void labels(void)
{
	bt_device d = { "AA:BB:CC:DD:EE:FF", "Shokz", false, false };
	char v[32];

	printf("what the right-hand column says:\n");
	bt_label(&d, v, sizeof v);
	ck(!strcmp(v, "in range"), "seen but not paired");
	d.bonded = true;
	bt_label(&d, v, sizeof v);
	ck(!strcmp(v, "paired"), "paired but not connected");

	/* Connected has to outrank paired. A successful connect that redraws the
	 * list saying what it already said gives no sign anything happened, which
	 * is a mistake wifi_label made and this one is not repeating. */
	d.connected = true;
	bt_label(&d, v, sizeof v);
	ck(!strcmp(v, "connected"), "connected outranks paired");

	bt_label(NULL, v, sizeof v);
	ck(v[0] == '\0', "nothing at all says nothing");
}

/* The rows themselves. This is why bt_menu.c exists as its own SDL-free file:
 * the first version of this screen built its rows inside main.c, where nothing
 * could reach them. A build function has to be callable with no renderer and
 * no device. */
static void rows_are_shaped_like_the_others(void)
{
	bt_ui u = { 0 };
	menu_row r[16];
	int n;

	printf("the row layout, which follows the Wi-Fi screen:\n");
	u.state = BT_READY;
	u.n = 2;
	snprintf(u.dev[0].name, BT_NAME_MAX, "Shokz");
	snprintf(u.dev[1].name, BT_NAME_MAX, "JBL");
	u.dev[0].bonded = true;
	u.cursor = 0;

	n = bt_menu_build(&u, r, 16, 7);
	ck(n == 5, "toggle, two devices, a rule and a note");
	ck(!strcmp(r[0].label, "Bluetooth") && !strcmp(r[0].value, "on"),
	   "the toggle leads, the way Wi-Fi's does");
	ck(!strcmp(r[1].label, "Shokz"), "then the devices");

	/* A footer says something about the list rather than offering anything,
	 * so it sits under a rule - the same reason the key legend does. */
	ck(r[n - 2].label == NULL && r[n - 2].value == NULL, "a rule before the footer");
	ck(ROW_IS_NOTE(r[n - 1]), "and the footer is a note, not a row");

	printf("every row that can be chosen is live:\n");
	/* `live` is selectable, not selected - passing the cursor here drew every
	 * other row quiet and highlighted none of them, on both new screens. */
	ck(r[1].live && r[2].live, "both devices, not just the one under the cursor");

	printf("the footer follows the cursor:\n");
	u.cursor = -1;
	/* "turn off", not "turn Bluetooth off" - the heading and the row it sits
	 * under both say Bluetooth, so the footer repeating it is noise. */
	ck(!strcmp(bt_menu_footer(&u), "A: turn off   Y: search"),
	   "on the toggle it offers the toggle, without repeating the word");
	u.cursor = 0;
	ck(!strcmp(bt_menu_footer(&u), "A: connect   Y: search   X: forget"),
	   "on a bonded device, connect and forget");
	u.cursor = 1;
	ck(!strcmp(bt_menu_footer(&u), "A: pair   Y: search"),
	   "on one merely in range, pair and nothing to forget");
	u.dev[1].connected = true;
	ck(strstr(bt_menu_footer(&u), "A: disconnect") != NULL,
	   "and connected offers disconnect");

	snprintf(u.note, sizeof u.note, "Forgotten");
	ck(!strcmp(bt_menu_footer(&u), "Forgotten"),
	   "a message about what just happened takes the same slot");
	u.note[0] = '\0';

	printf("the list is bounded:\n");
	u.n = BT_MAX;
	n = bt_menu_build(&u, r, 16, 7);
	ck(n <= 16, "it never writes past the array it was given");
	ck(ROW_IS_NOTE(r[n - 1]), "and the footer still lands");

	u.state = BT_POWERED_OFF;
	u.n = 0;
	n = bt_menu_build(&u, r, 16, 7);
	ck(!strcmp(r[0].value, "off"), "the toggle says off");
	ck(!strcmp(bt_menu_footer(&u), "A: turn on"),
	   "and the footer says how to fix it");

	/* The stack not running (off at boot) said "no adapter", with the switch
	 * drawn dead and the footer pointing at the next boot - on devices that
	 * all have the radio, where A starts it at once (2026-11-27) */
	u.state = BT_STOPPED;
	n = bt_menu_build(&u, r, 16, 7);
	ck(!strcmp(r[0].value, "off") && r[0].toggle && r[0].live,
	   "stopped is off, a live switch, not \"no adapter\"");
	ck(!strcmp(bt_menu_footer(&u), "A: turn on"), "and A turns it on now");

	/* Coming up at boot read "off", and A then ran a second start beside
	 * the first (ChaOS 2.8.1) */
	u.state = BT_STARTING;
	n = bt_menu_build(&u, r, 16, 7);
	ck(!strcmp(r[0].value, "starting") && !r[0].toggle && !r[0].live,
	   "starting says so, with no switch to press");
	ck(!strcmp(bt_menu_footer(&u), "Starting..."), "and the footer offers no A");
	u.state = BT_STOPPED;
}

/* Starting is the system's start script running: found by its cmdline in a
 * /proc built here, as the real one has it ("/bin/sh", the script, "start") */
static void put_proc(const char *root, const char *pid, const char *cmd, size_t n)
{
	char p[256];
	FILE *f;

	snprintf(p, sizeof p, "%s/%s", root, pid);
	mkdir(p, 0755);
	snprintf(p, sizeof p, "%s/%s/cmdline", root, pid);
	if ((f = fopen(p, "w"))) { fwrite(cmd, 1, n, f); fclose(f); }
}

#define PROC(pid, lit) put_proc(P, (pid), (lit), sizeof (lit) - 1)   /* its NULs, not the last */

static void starting(void)
{
	const char *P = "/tmp/tortos-bt-proc";

	printf("starting is the start script running:\n");
	if (system("rm -rf /tmp/tortos-bt-proc") != 0) { }
	mkdir(P, 0755);
	ck(!bt_start_running(P), "nothing running: not starting");
	PROC("12", "/usr/sbin/bluetoothd\0-n\0");
	PROC("40", "/bin/sh\0/etc/init.d/bluetooth\0stop\0");
	PROC("41", "/bin/sh\0/etc/init.d/bluetoothd-helper\0start\0");
	PROC("42", "grep\0init.d/bluetooth start\0");
	mkdir("/tmp/tortos-bt-proc/self", 0755);
	ck(!bt_start_running(P), "the daemon, a stop, another script, a search: not starting");
	PROC("77", "/bin/sh\0/etc/init.d/bluetooth\0start\0");
	ck(bt_start_running(P), "the system's start script: starting");
	ck(!bt_start_running("/tmp/tortos-bt-noproc"), "no /proc: not starting, not a crash");
	if (system("rm -rf /tmp/tortos-bt-proc") != 0) { }
}

/* The sweep DELETES FILES, so it is checked against a tree built here rather
 * than trusted against the real one. That is why bt_sweep_cache takes a root
 * at all. */
#define SWEEPROOT "/tmp/tortos-bt-sweep"
#define ADAPTER   SWEEPROOT "/22:22:4A:65:48:D7"

static void mk(const char *path) { mkdir(path, 0755); }
static void touch(const char *path)
{
	FILE *f = fopen(path, "w");
	if (f) { fputs("[General]\nName=x\n", f); fclose(f); }
}
static bool there(const char *path) { return access(path, F_OK) == 0; }

static void sweep(void)
{
	printf("scanning leaves a cache entry for everything in range:\n");

	if (system("rm -rf " SWEEPROOT) != 0) { }   /* none there yet is fine */
	mk(SWEEPROOT); mk(ADAPTER); mk(ADAPTER "/cache");
	/* One bonded device, two that a scan merely saw. */
	mk(ADAPTER "/A8:F5:E1:4A:93:71");
	touch(ADAPTER "/A8:F5:E1:4A:93:71/info");
	touch(ADAPTER "/cache/A8:F5:E1:4A:93:71");
	touch(ADAPTER "/cache/78:E3:6D:82:98:02");
	touch(ADAPTER "/cache/11:22:33:44:55:66");
	touch(ADAPTER "/settings");                 /* not an address; leave alone */

	ck(bt_sweep_cache(SWEEPROOT) == 2, "the two nobody paired with go");
	ck(there(ADAPTER "/cache/A8:F5:E1:4A:93:71"),
	   "the bonded one keeps its cache - that is the cache doing its job");
	ck(!there(ADAPTER "/cache/78:E3:6D:82:98:02"), "the first scan leftover is gone");
	ck(!there(ADAPTER "/cache/11:22:33:44:55:66"), "and the second");
	ck(there(ADAPTER "/A8:F5:E1:4A:93:71/info"), "the bond itself is untouched");
	ck(there(ADAPTER "/settings"), "and a file that is not an address is left alone");

	ck(bt_sweep_cache(SWEEPROOT) == 0, "running it again removes nothing");
	ck(bt_sweep_cache("/tmp/tortos-bt-nosuchdir") == 0, "no bonds root is not a crash");

	if (system("rm -rf " SWEEPROOT) != 0) { }   /* a leftover only */
}

/* bt_loop_wake: the menu turning Bluetooth on wakes launch.sh's reconnect
 * loop, asleep on /tmp/tortos_bton since a boot with Bluetooth off or since
 * it was turned off (bt_park, TortOS's ead491b, which ChaOS takes in place of
 * its own loop script). Without it a headset connected after turning
 * Bluetooth on said Connected and played on the speaker (2026-11-27). It
 * never waits: with no loop on the pipe, or no pipe, it returns at once. */
#ifdef __linux__
#include <fcntl.h>
#include <time.h>
static void loop_wake(void)
{
	const char *pipe = "/tmp/tortos_bton";
	struct timespec t0, t1;
	pid_t p;
	int st;

	printf("the reconnect loop, woken:\n");
	unlink(pipe);
	clock_gettime(CLOCK_MONOTONIC, &t0);
	bt_loop_wake();
	clock_gettime(CLOCK_MONOTONIC, &t1);
	ck(t1.tv_sec - t0.tv_sec < 1, "no pipe: returns at once");
	ck(access(pipe, F_OK) != 0, "and makes none");

	if (mkfifo(pipe, 0600) != 0) { ck(0, "a pipe to wake on"); return; }
	clock_gettime(CLOCK_MONOTONIC, &t0);
	bt_loop_wake();
	clock_gettime(CLOCK_MONOTONIC, &t1);
	ck(t1.tv_sec - t0.tv_sec < 1, "no loop on the pipe: returns at once");
	/* ChaOS: and never with SIGPIPE, which nothing in the launcher ignores:
	 * a loop that let go of the pipe between bt_loop_wake's open and its
	 * write ended the launcher (review of 2.8.5-test). Opened read and
	 * write, this end always holds a reader; here the default action is
	 * left on, so a SIGPIPE would end this check. */
	signal(SIGPIPE, SIG_DFL);
	bt_loop_wake();
	bt_loop_wake();
	ck(1, "no loop on the pipe: no SIGPIPE");
	{
		char c;
		int fd = open(pipe, O_RDONLY | O_NONBLOCK);

		ck(fd >= 0 && read(fd, &c, 1) <= 0, "and no line left behind for a loop to come");
		if (fd >= 0) close(fd);
	}

	/* the loop, as bt_park has it: blocked opening the pipe to read */
	p = fork();
	if (p == 0) {
		int fd = open(pipe, O_RDONLY);

		_exit(fd >= 0 ? 0 : 1);
	}
	usleep(200000);
	ck(waitpid(p, &st, WNOHANG) == 0, "the loop waits on the pipe");
	bt_loop_wake();
	usleep(200000);
	ck(waitpid(p, &st, WNOHANG) == p && WIFEXITED(st) && WEXITSTATUS(st) == 0,
	   "and bt_loop_wake wakes it");
	if (waitpid(p, &st, WNOHANG) == 0) { kill(p, SIGKILL); waitpid(p, &st, 0); }

	/* ChaOS's bt_park: the pipe held open read and write, then a line read.
	 * TortOS's open-only wake left it asleep with Bluetooth on when it came
	 * in the instant before the loop's open (2.8.4-test); a line waits in the
	 * pipe for it */
	p = fork();
	if (p == 0) {
		char c;
		int fd = open(pipe, O_RDWR);

		_exit(fd >= 0 && read(fd, &c, 1) == 1 && c == '\n' ? 0 : 1);
	}
	usleep(200000);
	ck(waitpid(p, &st, WNOHANG) == 0, "ChaOS's loop waits on the pipe, held open");
	clock_gettime(CLOCK_MONOTONIC, &t0);
	bt_loop_wake();
	clock_gettime(CLOCK_MONOTONIC, &t1);
	ck(t1.tv_sec - t0.tv_sec < 1, "and bt_loop_wake returns at once");
	usleep(200000);
	ck(waitpid(p, &st, WNOHANG) == p && WIFEXITED(st) && WEXITSTATUS(st) == 0,
	   "and wakes it with a line");
	if (waitpid(p, &st, WNOHANG) == 0) { kill(p, SIGKILL); waitpid(p, &st, 0); }
	unlink(pipe);
}

/* bt_sink_withdraw: turned off, the headset stops being where the sound goes
 * at once, not up to a second later when the loop sees the adapter gone */
static void sink_withdraw(void)
{
	FILE *f = fopen("/tmp/tortos_btsink", "w");

	printf("the headset, withdrawn:\n");
	if (f) { fputs("bt_A8_F5_E1_4A_93_71\n7\n", f); fclose(f); }
	bt_sink_withdraw();
	ck(access("/tmp/tortos_btsink", F_OK) != 0, "the sink is gone at once");
	bt_sink_withdraw();
	ck(access("/tmp/tortos_btsink", F_OK) != 0, "and again with none there");
}
#endif

/* ChaOS: the cursor is a device, past seven as before them. What broke (the
 * separate review, 2026-12-10): with ten devices the highlight ran onto the
 * rule at the eighth Down, the window scrolled by itself, and A acted on a
 * device other than the one the player had moved to. Each step here checks
 * that the row drawn highlighted is the device A would act on. */
static void cursor_is_a_device(void)
{
	bt_ui u = { 0 };
	menu_row r[16];
	int i, n, step, ok = 1;

	printf("the cursor, past seven devices:\n");
	u.state = BT_READY;
	u.n = 10;
	for (i = 0; i < u.n; i++) {
		snprintf(u.dev[i].name, BT_NAME_MAX, "dev%d", i);
		snprintf(u.dev[i].mac, BT_MAC_MAX, "00:00:00:00:00:%02x", (unsigned)i & 0xffu);
	}
	u.cursor = -1;
	for (step = 0; step < 14; step++) {      /* down past the end, then more */
		bt_menu_move(&u, 1, 7);
		n = bt_menu_build(&u, r, 16, 7);
		i = bt_menu_row(&u);
		if (u.cursor < 0 || u.cursor >= u.n || i < 1 || i >= n - 2 ||
		    strcmp(r[i].label, u.dev[u.cursor].name)) ok = 0;
	}
	ck(ok, "going down, the row drawn highlighted is not the device A acts on");
	ck(u.cursor == 9 && u.top == 3, "the last device isn't held at the end of the list");
	for (step = 0, ok = 1; step < 14; step++) {
		bt_menu_move(&u, -1, 7);
		n = bt_menu_build(&u, r, 16, 7);
		i = bt_menu_row(&u);
		if (u.cursor >= 0 && strcmp(r[i].label, u.dev[u.cursor].name)) ok = 0;
		if (u.cursor < 0 && i != 0) ok = 0;
	}
	ck(ok, "going up, the row drawn highlighted is not the device A acts on");
	ck(u.cursor == -1 && u.top == 0, "up from the list doesn't end on the switch");

	/* the list read again in another order: the cursor stays on its device */
	u.cursor = 8;
	bt_menu_follow(&u, NULL, 7);
	{
		bt_device t = u.dev[8];
		char was[BT_MAC_MAX];

		snprintf(was, sizeof was, "%s", u.dev[8].mac);
		memmove(&u.dev[1], &u.dev[0], 8 * sizeof u.dev[0]);   /* dev8 first now */
		u.dev[0] = t;
		bt_menu_follow(&u, was, 7);
		n = bt_menu_build(&u, r, 16, 7);
		ck(u.cursor == 0 && !strcmp(r[bt_menu_row(&u)].label, "dev8"),
		   "a list come back in another order moved the cursor to another device");
	}
	/* the device gone, fewer left: held in the list */
	u.cursor = 9;
	u.n = 3;
	bt_menu_follow(&u, "11:11:11:11:11:11", 7);
	ck(u.cursor == 2 && u.top == 0, "a shorter list left the cursor past its end");
	u.n = 0;
	bt_menu_follow(&u, "", 7);
	ck(u.cursor == -1 && bt_menu_row(&u) == 0, "an empty list didn't leave the cursor on the switch");
}

int main(void)
{
	cursor_is_a_device();
	addresses();
	device_lines();
	connections();
	labels();
	rows_are_shaped_like_the_others();
	sweep();
	starting();
#ifdef __linux__
	loop_wake();
	sink_withdraw();
#endif
	if (fails) { printf("\n%d FAILED\n", fails); return 1; }
	printf("\nok: addresses are validated and names are only ever data\n");
	return 0;
}

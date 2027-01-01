/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * usbrole: the USB port is a host while something that wants power is
 * plugged into it, and a device otherwise.
 *
 * The Pixel 2's one USB-C port is both: a device to a computer (charging, and
 * the networking development runs over) and a host to a USB-C DAC. The USB
 * PHY tells them apart by the ID pin and reports it as its extcon's USB-HOST
 * cable, but nothing in the kernel acts on it: the dwc2 controller takes its
 * role from the role switch. This sets the role from the pin, once at startup
 * and then on every change, as ROCKNIX does on this device. It sleeps on the
 * kernel's uevents in between.
 *
 * It asks for host only while USB-HOST reads 1, so the port never supplies
 * power while a computer or a charger is powering it, which ROCKNIX warns can
 * damage the board.
 *
 * The TrimUI Brick's port is the same two things, told apart by its power
 * chip, whose driver keeps the same USB-HOST cable (kernel patch 0052). Its
 * kernel has no role switch: the port's two host controllers each have a
 * switch of their own, and their drivers and USB sound's are modules that a
 * boot without a DAC never loads, so here they are loaded by name, in order,
 * the first time a DAC goes in. The kernel itself keeps the port's 5 V from
 * anything that isn't asking for it, and turns it off when the plug comes
 * out, whatever this does.
 *
 * And when a DAC's sound card appears, it turns the DAC's own playback volume
 * to full: the volume the player moves is a software one in front of it
 * (asound.conf's pcm.usb), the same for every DAC.
 *
 * ChaOS: plastron's usbrole (Eric Reinsmidt's, buildroot/package/usbrole at
 * 2af44bf) with three changes: the Brick's other port (top_follow), a headset's microphone isn't heard in its own
 * earphones (monitor.h), and the Brick's charging light stays off while the
 * port powers something (charge_light). tools/build-usbrole.sh builds it.
 *
 * And it loads the driver for anything plugged in that has one as a module,
 * by the alias the kernel gives the device, as udev would: a USB Wi-Fi
 * adapter's, whose driver and wireless stack are modules so a boot without
 * one starts none of it. Everything else here is built in, and modprobe
 * finds nothing to load for it.
 */
#include <dirent.h>
#include <fcntl.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <linux/netlink.h>
#include <signal.h>
#include <sound/asound.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

#include "monitor.h"

/* Room for a directory name of the most a name can be, 255 */
static char host_state[320];   /* the USB-HOST cable's state file */
static char role_file[320];    /* the role switch */

/* The Brick: its host controllers' switches, and the modules behind them */
#define BRICK_EHCI "/sys/devices/platform/soc/5101000.ehci0-controller"
#define BRICK_OHCI "/sys/devices/platform/soc/5101000.ohci0-controller"
#define BRICK_MODULES "/usr/lib/brick"
static int brick;
/* ChaOS: the Brick's other USB-C port, a host alone. Its 5 V is a switch of
 * its own, and nothing says a plug is in, so it is on while the player has it
 * on (System Settings, Top USB-C Port): the launcher writes 1 or 0 here and
 * has the kernel announce the extcon again, which wakes this. Not there on a
 * kernel or tree without that port's host side: then nothing is done. */
#define TOP_EHCI "/sys/devices/platform/soc/5200000.ehci1-controller"
#define TOP_OHCI "/sys/devices/platform/soc/5200000.ohci1-controller"
#define TOP_WANTED "/tmp/chaos-top-usb"

static void log_to_kernel(const char *text)
{
	int fd = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);

	if (fd >= 0) {
		if (write(fd, text, strlen(text)) < 0) { /* nowhere to say so */ }
		close(fd);
	}
}

static int read_line(const char *path, char *out, size_t n)
{
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	ssize_t got;

	if (fd < 0)
		return -1;
	got = read(fd, out, n - 1);
	close(fd);
	if (got < 0)
		return -1;
	out[got] = '\0';
	out[strcspn(out, "\n")] = '\0';
	return 0;
}

/* The USB-HOST cable, among every extcon's cables, and the role switch */
static int find_files(void)
{
	DIR *d;
	struct dirent *e;

	if ((d = opendir("/sys/class/extcon"))) {
		while ((e = readdir(d)) && !host_state[0]) {
			for (int i = 0; i < 16; i++) {
				char path[320], name[32];

				snprintf(path, sizeof path, "/sys/class/extcon/%s/cable.%d/name",
				         e->d_name, i);
				if (read_line(path, name, sizeof name) < 0)
					break;
				/* "USB_HOST" to the Brick's Linux 4.9 */
				if (strcmp(name, "USB-HOST") && strcmp(name, "USB_HOST"))
					continue;
				snprintf(host_state, sizeof host_state,
				         "/sys/class/extcon/%s/cable.%d/state", e->d_name, i);
				break;
			}
		}
		closedir(d);
	}
	if ((d = opendir("/sys/class/usb_role"))) {
		while ((e = readdir(d)) && !role_file[0]) {
			if (e->d_name[0] == '.')
				continue;
			snprintf(role_file, sizeof role_file, "/sys/class/usb_role/%s/role",
			         e->d_name);
		}
		closedir(d);
	}
	brick = !role_file[0] && access(BRICK_EHCI, F_OK) == 0;
	return host_state[0] && (role_file[0] || brick) ? 0 : -1;
}

/* The Brick's charging light, in the power button: the power chip's own pin
 * (CHGLED), lit while the chip finds the battery charging, which it also does
 * while the port's 5 V is the Brick's own, going out to an adapter (found by a
 * player's adapter, 2026-12-31). Its register 0x70 says who drives the pin:
 * bits 2:0, 0 the charger, 6 bits 5:4, where 0 is off. So off while something
 * in the port is powered by the Brick, and the charger's again when it is
 * pulled out, and as this is told to end (power off): the chip keeps the
 * register with the Brick off, and a charger must light it then. The kernel
 * sets it at boot (its bits 2:1) and never after, and a write of one register
 * is whole on the bus, so this and the kernel's driver don't meet. */
#define CHGLED 0x70
static int light_fd = -1;

static int chip_reg(int fd, int write_it, unsigned char *v)
{
	union i2c_smbus_data d = { .byte = *v };
	struct i2c_smbus_ioctl_data a = {
		.read_write = write_it ? I2C_SMBUS_WRITE : I2C_SMBUS_READ,
		.command = CHGLED, .size = I2C_SMBUS_BYTE_DATA, .data = &d,
	};

	if (ioctl(fd, I2C_SMBUS, &a) < 0)
		return -1;
	*v = d.byte;
	return 0;
}

/* The chip: at 0x34, on whichever bus has the driver the kernel calls axp */
static void light_find(void)
{
	char path[80], name[32];

	for (int bus = 0; brick && light_fd < 0 && bus < 10; bus++) {
		snprintf(path, sizeof path, "/sys/bus/i2c/devices/%d-0034/name", bus);
		if (read_line(path, name, sizeof name) < 0 || strncmp(name, "axp", 3))
			continue;
		snprintf(path, sizeof path, "/dev/i2c-%d", bus);
		light_fd = open(path, O_RDWR | O_CLOEXEC);
		/* FORCE: the kernel's driver has the address */
		if (light_fd >= 0 && ioctl(light_fd, I2C_SLAVE_FORCE, (void *)0x34) < 0) {
			close(light_fd);
			light_fd = -1;
		}
	}
}

/* Safe in a signal handler: system calls alone */
static void charge_light(int chargers)
{
	unsigned char v = 0;

	if (light_fd < 0 || chip_reg(light_fd, 0, &v) < 0)
		return;
	if (chargers ? (v & 0x07) != 0x06 : (v & 0x37) == 0x06)
		return;   /* so already; the charger's own ways are left as set */
	v = (unsigned char)((v & ~0x37) | (chargers ? 0x00 : 0x06));
	chip_reg(light_fd, 1, &v);
}

static void told_to_end(int sig)
{
	(void)sig;
	charge_light(1);
	_exit(0);
}

/* One of the Brick's modules, by its file. Already loaded is fine. */
static void brick_load(const char *name)
{
	char path[128];
	int fd;

	snprintf(path, sizeof path, BRICK_MODULES "/%s.ko", name);
	fd = open(path, O_RDONLY | O_CLOEXEC);
	if (fd < 0)
		return;
	syscall(SYS_finit_module, fd, "", 0);
	close(fd);
}

static void brick_switch(const char *file, const char *value)
{
	int fd = open(file, O_WRONLY | O_CLOEXEC);

	if (fd < 0)
		return;
	if (write(fd, value, 1) < 0) { /* the kernel's log says why */ }
	close(fd);
}

static void brick_modules(void)
{
	static const char *const modules[] = {
		"sunxi_hci", "ehci-hcd", "ohci-hcd", "snd-hwdep",
		"snd-rawmidi", "snd-usbmidi-lib", "snd-usb-audio",
	};

	for (unsigned int i = 0; i < sizeof modules / sizeof *modules; i++)
		brick_load(modules[i]);
}

/* The Brick's host side on or off. Its switch reads "ehci:0, probe:1" while
 * the controller runs, and isn't there before its module is loaded. */
static void brick_follow(int want_host)
{
	char now[64] = "";
	int is_host;

	read_line(BRICK_EHCI "/ehci_enable", now, sizeof now);
	is_host = strstr(now, "probe:1") != NULL;
	if (want_host == is_host)
		return;
	if (want_host) {
		brick_modules();
		brick_switch(BRICK_EHCI "/ehci_enable", "1");
		brick_switch(BRICK_OHCI "/ohci_enable", "1");
		log_to_kernel("usbrole: host, something plugged in wants power\n");
	} else {
		brick_switch(BRICK_OHCI "/ohci_enable", "0");
		brick_switch(BRICK_EHCI "/ehci_enable", "0");
		log_to_kernel("usbrole: device, nothing plugged in wants power\n");
	}
}

/* The other port, as the player has it. Its switch reads as the first's. */
static void top_follow(void)
{
	char want[4] = "", now[64] = "";
	int is_on;

	if (access(TOP_EHCI, F_OK) != 0)
		return;
	read_line(TOP_WANTED, want, sizeof want);
	read_line(TOP_EHCI "/ehci_enable", now, sizeof now);
	is_on = strstr(now, "probe:1") != NULL;
	if ((strcmp(want, "1") == 0) == is_on)
		return;
	if (!is_on) {
		brick_modules();
		brick_switch(TOP_EHCI "/ehci_enable", "1");
		brick_switch(TOP_OHCI "/ohci_enable", "1");
		log_to_kernel("usbrole: the top port is a host, asked for\n");
	} else {
		brick_switch(TOP_OHCI "/ohci_enable", "0");
		brick_switch(TOP_EHCI "/ehci_enable", "0");
		log_to_kernel("usbrole: the top port is off\n");
	}
}

static void follow_pin(void)
{
	char state[8], role[16];
	const char *want;
	int fd;

	if (brick) {
		if (read_line(host_state, state, sizeof state) == 0) {
			charge_light(strcmp(state, "1") != 0);
			brick_follow(!strcmp(state, "1"));
		}
		top_follow();
		return;
	}
	if (read_line(host_state, state, sizeof state) < 0 ||
	    read_line(role_file, role, sizeof role) < 0)
		return;
	want = strcmp(state, "1") ? "device" : "host";
	if (!strcmp(role, want))
		return;
	fd = open(role_file, O_WRONLY | O_CLOEXEC);
	if (fd < 0)
		return;
	if (write(fd, want, strlen(want)) > 0)
		log_to_kernel(strcmp(want, "host") ?
		              "usbrole: device, nothing plugged in wants power\n" :
		              "usbrole: host, something plugged in wants power\n");
	close(fd);
}

/* A whole small file; the bytes read, 0 when there are none */
static size_t read_all(const char *path, char *out, size_t n)
{
	int fd = open(path, O_RDONLY | O_CLOEXEC);
	size_t have = 0;
	ssize_t got;

	if (fd < 0)
		return 0;
	while (have < n && (got = read(fd, out + have, n - have)) > 0)
		have += (size_t)got;
	close(fd);
	return have;
}

/* A card's units and its list of controls, for telling a headset's monitor
 * from its music. 0 when the card has them. The kernel announces a card's
 * controls just before it makes the card's files in /proc: waited for, half a
 * second at the very most, and only for a USB card. */
static char mixer_text[32768];
static unsigned char descriptors[16384];
static struct mon_units units;

static int card_units(int card)
{
	static const struct timespec nap = { 0, 10 * 1000000L };
	char path[80], config[8];
	size_t n;

	snprintf(path, sizeof path, "/sys/class/sound/card%d/device/../descriptors", card);
	n = read_all(path, (char *)descriptors, sizeof descriptors);
	if (!n)
		return -1;
	snprintf(path, sizeof path, "/sys/class/sound/card%d/device/../bConfigurationValue", card);
	if (read_line(path, config, sizeof config) < 0)
		return -1;
	mon_units_read(&units, descriptors, n, atoi(config));
	snprintf(path, sizeof path, "/proc/asound/card%d/usbmixer", card);
	for (int i = 0; i < 50; i++) {
		n = read_all(path, mixer_text, sizeof mixer_text - 1);
		if (n) {
			mixer_text[n] = '\0';
			return 0;
		}
		nanosleep(&nap, NULL);
	}
	return -1;
}

/* The output's controls, "... Playback Volume" and "... Playback Switch", at
 * full and on; a headset's microphone monitor or sidetone, which are playback
 * controls too, off and at their least. */
static void dac_full(int card)
{
	struct snd_ctl_elem_id ids[64];
	struct snd_ctl_elem_list list = { .space = 64, .pids = ids };
	char path[32];
	int fd, known, set = 0, quiet = 0;

	snprintf(path, sizeof path, "/dev/snd/controlC%d", card);
	if ((fd = open(path, O_RDWR | O_CLOEXEC)) < 0)
		return;
	known = card_units(card) == 0;
	if (ioctl(fd, SNDRV_CTL_IOCTL_ELEM_LIST, &list) < 0)
		list.used = 0;
	for (unsigned int i = 0; i < list.used; i++) {
		struct snd_ctl_elem_info info = { .id = ids[i] };
		struct snd_ctl_elem_value v = { .id = ids[i] };
		const char *name = (const char *)ids[i].name;
		int volume = strstr(name, "Playback Volume") != NULL;
		int on = strstr(name, "Playback Switch") != NULL;
		int unit, monitor;

		if (!volume && !on)
			continue;
		unit = known ? mon_unit_of(mixer_text, name, ids[i].index) : -1;
		monitor = unit >= 0 && mon_only_monitor(&units, unit);
		/* One only its name calls a microphone's is left alone, as before:
		 * a name can be the maker's own words ("Micro DAC") */
		if (!monitor && (strstr(name, "Mic") || strstr(name, "Sidetone") ||
		                 strstr(name, "Monitor")))
			continue;
		if (ioctl(fd, SNDRV_CTL_IOCTL_ELEM_INFO, &info) < 0 ||
		    !(info.access & SNDRV_CTL_ELEM_ACCESS_WRITE) ||
		    info.type != (volume ? SNDRV_CTL_ELEM_TYPE_INTEGER
		                         : SNDRV_CTL_ELEM_TYPE_BOOLEAN))
			continue;
		for (unsigned int c = 0; c < info.count && c < 128; c++)
			v.value.integer.value[c] = monitor ? (volume ? info.value.integer.min : 0)
			                                   : (volume ? info.value.integer.max : 1);
		if (ioctl(fd, SNDRV_CTL_IOCTL_ELEM_WRITE, &v) >= 0)
			*(monitor ? &quiet : &set) += 1;
	}
	close(fd);
	if (set || quiet) {
		char text[128];

		snprintf(text, sizeof text,
		         "usbrole: card %d's playback at full (%d), its microphone's monitor off (%d)%s\n",
		         card, set, quiet, known ? "" : ", by name alone");
		log_to_kernel(text);
	}
}

/* The driver for a device, by its alias ("usb:v0BDAp8179..."). Not waited
 * for: SIGCHLD is ignored, so nothing has to reap it. */
static void load_driver(const char *alias)
{
	if (strncmp(alias, "usb:", 4) || fork() != 0)
		return;
	execl("/sbin/modprobe", "modprobe", "-q", alias, (char *)NULL);
	_exit(127);
}

/* Devices plugged in before this started: the boot's own events came before
 * there was anyone to hear them */
static void load_present(void)
{
	DIR *d = opendir("/sys/bus/usb/devices");
	struct dirent *e;

	if (!d)
		return;
	while ((e = readdir(d))) {
		char path[320], alias[256];

		if (e->d_name[0] == '.')
			continue;
		snprintf(path, sizeof path, "/sys/bus/usb/devices/%s/modalias", e->d_name);
		if (read_line(path, alias, sizeof alias) == 0)
			load_driver(alias);
	}
	closedir(d);
}

int main(void)
{
	struct sockaddr_nl addr = { .nl_family = AF_NETLINK, .nl_groups = 1 };
	char msg[4096];
	int sock;

	if (find_files() < 0) {
		log_to_kernel("usbrole: no USB-HOST cable or no role switch\n");
		/* init respawns us; don't spin */
		sleep(10);
		return 1;
	}
	sock = socket(AF_NETLINK, SOCK_DGRAM | SOCK_CLOEXEC, NETLINK_KOBJECT_UEVENT);
	if (sock < 0 || bind(sock, (struct sockaddr *)&addr, sizeof addr) < 0) {
		log_to_kernel("usbrole: can't listen for the kernel's events\n");
		sleep(10);
		return 1;
	}

	signal(SIGCHLD, SIG_IGN);
	light_find();
	if (light_fd >= 0)
		signal(SIGTERM, told_to_end);
	follow_pin();
	/* A DAC already in, if init restarted us. Card 0 is the device's own. */
	for (int card = 1; card < 8; card++)
		dac_full(card);
	load_present();
	/* The PHY's extcon announces each change of its cables as a uevent:
	 * "change@/devices/.../extcon/extcon0". A sound card's controls arrive
	 * as "add@/devices/.../sound/card1/controlC1", the node already made. */
	for (;;) {
		ssize_t got = recv(sock, msg, sizeof msg - 1, 0);
		const char *last;

		if (got <= 0)
			continue;
		msg[got] = '\0';
		last = strrchr(msg, '/');
		if (strstr(msg, "/extcon/"))
			follow_pin();
		else if (!strncmp(msg, "add@", 4) && last && !strncmp(last, "/controlC", 9) &&
		         atoi(last + 9) > 0)
			dac_full(atoi(last + 9));
		/* The message's fields follow its header, each ended by a 0 */
		if (!strncmp(msg, "add@", 4))
			for (const char *f = msg + strlen(msg) + 1; f < msg + got; f += strlen(f) + 1)
				if (!strncmp(f, "MODALIAS=", 9))
					load_driver(f + 9);
	}
}

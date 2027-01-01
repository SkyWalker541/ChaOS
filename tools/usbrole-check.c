/* ChaOS: usbrole with a USB headset plugged in (tools/usbrole).
 *
 * What broke (a player, 2026-12-25; since TortOS 2.3.0's USB-C sound):
 * Apple's USB-C EarPods played their own microphone in the wearer's ears. The
 * kernel calls their microphone's monitor "Headset Playback Volume", as it
 * calls the music's, and usbrole turned every playback control up to full but
 * those with Mic, Sidetone or Monitor in the name.
 *
 * usbrole.c itself runs here, its files and the kernel's answers made up:
 * each device's controls as a real kernel named them from the same
 * descriptors (tried in a virtual machine, 2026-12-25). */
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sound/asound.h>
#include <linux/i2c.h>
#include <linux/i2c-dev.h>
#include <unistd.h>
#include <time.h>
#include "fixtures/usb-headsets.h"

struct ctl { const char *name; unsigned index, count; int unit, volume; long value[2]; };
struct device {
	const char *what;
	const unsigned char *desc;
	size_t desc_n;
	int config;    /* the configuration in use */
	int late;      /* how many looks before /proc has the card, -1 for never */
	struct ctl ctl[8];
	long want[8];
};

static struct device *dev;
static int looks, naps;
static char klog[256];
enum { FD_CTL = 1000, FD_CONFIG, FD_DESC, FD_MIXER, FD_KMSG, FD_NAME, FD_CHIP, FD_HOST, FD_SWITCH, FD_WANTED, FD_TOPE, FD_TOPO };
/* the other port: what is wanted, and its two controllers */
static const char *top_wanted;
static int top_there, top_e, top_o, top_writes;
/* the Brick's power chip: its light's register, and whether the port feeds */
static unsigned char chgled;
static int chip_bus, chip_writes, chip_ours;
static const char *host_says;
static size_t desc_at, mixer_at;
static char mixer[4096];

static int fake_open(const char *path, int flags, ...)
{
	(void)flags;
	if (!strcmp(path, "/dev/snd/controlC1")) return FD_CTL;
	if (!strcmp(path, "/dev/kmsg")) return FD_KMSG;
	if (!strncmp(path, "/sys/bus/i2c/devices/", 21)) return atoi(path + 21) == chip_bus ? FD_NAME : -1;
	if (!strncmp(path, "/dev/i2c-", 9)) return atoi(path + 9) == chip_bus ? FD_CHIP : -1;
	if (!strcmp(path, "a port")) return FD_HOST;
	if (!strcmp(path, "/tmp/chaos-top-usb")) return top_wanted ? FD_WANTED : -1;
	if (strstr(path, "5200000.") && strstr(path, "hci_enable")) return strstr(path, "ehci") ? FD_TOPE : FD_TOPO;
	if (strstr(path, "hci_enable")) return FD_SWITCH;
	if (!strcmp(path, "/sys/class/sound/card1/device/../descriptors") && dev->desc) {
		desc_at = 0;
		return FD_DESC;
	}
	if (!strcmp(path, "/sys/class/sound/card1/device/../bConfigurationValue")) return FD_CONFIG;
	if (!strcmp(path, "/proc/asound/card1/usbmixer") && dev->late >= 0 && looks++ >= dev->late) {
		size_t n = (size_t)snprintf(mixer, sizeof mixer, "USB Mixer: usb_id=0x12090001, ctrlif=0, ctlerr=0\nCard: a card\n");

		for (struct ctl *c = dev->ctl; c->name; c++)
			n += (size_t)snprintf(mixer + n, sizeof mixer - n,
				"  Unit: %d\n    Control: name=\"%s\", index=%u\n    Info: id=%d, control=2\n",
				c->unit, c->name, c->index, c->unit);
		mixer_at = 0;
		return FD_MIXER;
	}
	return -1;
}

static ssize_t give(const void *from, size_t n, size_t *at, void *to, size_t room)
{
	size_t left = n - *at, k = left < room ? left : room;

	if (k > 100) k = 100;   /* in pieces, as a file may come */
	memcpy(to, (const char *)from + *at, k);
	*at += k;
	return (ssize_t)k;
}

static ssize_t fake_read(int fd, void *to, size_t n)
{
	if (fd == FD_WANTED) return snprintf(to, n, "%s", top_wanted);
	if (fd == FD_TOPE) return snprintf(to, n, "ehci:1, probe:%d\n", top_e);
	if (fd == FD_NAME) return snprintf(to, n, "axp2202\n");
	if (fd == FD_HOST) return snprintf(to, n, "%s\n", host_says);
	if (fd == FD_CONFIG) return snprintf(to, n, "%d\n", dev->config);
	if (fd == FD_DESC) return give(dev->desc, dev->desc_n, &desc_at, to, n);
	if (fd == FD_MIXER) return give(mixer, strlen(mixer), &mixer_at, to, n);
	return -1;
}

static int fake_access(const char *path, int mode)
{
	(void)mode;
	return strstr(path, "5200000.ehci1-controller") && top_there ? 0 : -1;
}

static ssize_t fake_write(int fd, const void *from, size_t n)
{
	if (fd == FD_TOPE || fd == FD_TOPO) {
		*(fd == FD_TOPE ? &top_e : &top_o) = *(const char *)from == '1';
		top_writes++;
	}
	if (fd == FD_KMSG && n < sizeof klog) { memcpy(klog, from, n); klog[n] = '\0'; }
	return (ssize_t)n;
}

static int fake_close(int fd) { (void)fd; return 0; }
static int fake_nap(const struct timespec *t, struct timespec *r) { (void)t; (void)r; naps++; return 0; }

static struct ctl *find(const struct snd_ctl_elem_id *id)
{
	for (struct ctl *c = dev->ctl; c->name; c++)
		if (!strcmp(c->name, (const char *)id->name) && c->index == id->index) return c;
	return NULL;
}

static int fake_ioctl(int fd, unsigned long what, void *arg)
{
	if (fd == FD_CHIP && what == I2C_SLAVE_FORCE) { chip_ours = (long)arg == 0x34; return 0; }
	if (fd == FD_CHIP && what == I2C_SMBUS) {
		struct i2c_smbus_ioctl_data *a = arg;

		if (!chip_ours || a->command != 0x70 || a->size != I2C_SMBUS_BYTE_DATA) return -1;
		if (a->read_write == I2C_SMBUS_READ) a->data->byte = chgled;
		else { chgled = a->data->byte; chip_writes++; }
		return 0;
	}
	if (fd != FD_CTL) return -1;
	if (what == SNDRV_CTL_IOCTL_ELEM_LIST) {
		struct snd_ctl_elem_list *l = arg;

		for (struct ctl *c = dev->ctl; c->name; c++) {
			strcpy((char *)l->pids[l->used].name, c->name);
			l->pids[l->used++].index = c->index;
		}
		return 0;
	}
	if (what == SNDRV_CTL_IOCTL_ELEM_INFO) {
		struct snd_ctl_elem_info *i = arg;
		struct ctl *c = find(&i->id);

		if (!c) return -1;
		i->access = SNDRV_CTL_ELEM_ACCESS_WRITE;
		i->type = c->volume ? SNDRV_CTL_ELEM_TYPE_INTEGER : SNDRV_CTL_ELEM_TYPE_BOOLEAN;
		i->count = c->count;
		i->value.integer.min = 0;
		i->value.integer.max = c->volume ? 38 : 1;
		return 0;
	}
	if (what == SNDRV_CTL_IOCTL_ELEM_WRITE) {
		struct snd_ctl_elem_value *v = arg;
		struct ctl *c = find(&v->id);

		if (!c) return -1;
		for (unsigned i = 0; i < c->count; i++) c->value[i] = v->value.integer.value[i];
		return 0;
	}
	return -1;
}

#define open fake_open
#define read fake_read
#define write fake_write
#define close fake_close
#define ioctl(fd, what, arg) fake_ioctl(fd, what, arg)
#define nanosleep fake_nap
#define access(path, mode) fake_access(path, mode)
#define main usbrole_main
#include "usbrole/usbrole.c"
#undef main
#undef read
#undef write
#undef open
#undef close
#undef ioctl
#undef nanosleep
#undef access

#define SW(n, i, u)    { n " Playback Switch", i, 1, u, 0, { 7, 7 } }
#define VOL(n, i, c, u) { n " Playback Volume", i, c, u, 1, { 7, 7 } }
#define EAR { VOL("Headset", 0, 1, 4), SW("Headset", 0, 4), VOL("Headset", 1, 2, 5), SW("Headset", 1, 5), \
	{ "Headset Capture Volume", 0, 1, 8, 1, { 7, 7 } } }

static struct device devices[] = {
	{ "EarPods: the microphone off, the music full, recording left alone", earpods, sizeof earpods, 1, 0,
	  EAR, { 0, 0, 38, 1, 7 } },
	{ "EarPods, their files in /proc late", earpods, sizeof earpods, 1, 7, EAR, { 0, 0, 38, 1, 7 } },
	{ "EarPods that say nothing of themselves: by name, as before", earpods, sizeof earpods, 1, -1,
	  EAR, { 38, 1, 38, 1, 7 } },
	{ "a DAC with two volumes of one name: both full", dac, sizeof dac, 1, 0,
	  { VOL("PCM", 0, 2, 5), VOL("PCM", 1, 1, 5), SW("PCM", 0, 5) }, { 38, 38, 1 } },
	{ "a headset whose microphone is called one", mic, sizeof mic, 1, 0,
	  { VOL("Mic", 0, 1, 4), SW("Mic", 0, 4), VOL("Headphone", 0, 2, 5), SW("Headphone", 0, 5) }, { 0, 0, 38, 1 } },
	{ "a line in, played through: as before", line_in, sizeof line_in, 1, 0,
	  { VOL("Line", 0, 2, 4), SW("Line", 0, 4), VOL("PCM", 0, 2, 5), SW("PCM", 0, 5) }, { 38, 1, 38, 1 } },
	{ "a DAC whose maker's name has Mic in it: left alone, as before", dac, sizeof dac, 1, 0,
	  { VOL("Micro DAC", 0, 2, 5) }, { 7 } },
	{ "two configurations, the second in use: its own units, all music", two_configs, sizeof two_configs, 2, 0,
	  { VOL("PCM", 0, 2, 5), VOL("PCM", 1, 1, 5), SW("PCM", 0, 5) }, { 38, 38, 1 } },
	{ "the same with the first in use: its microphone's is off", two_configs, sizeof two_configs, 1, 0,
	  { VOL("Headset", 0, 1, 5), SW("Headset", 0, 5) }, { 0, 0 } },
	{ "two audio controls with one number for two units: never silenced", two_controls, sizeof two_controls, 1, 0,
	  { VOL("PCM", 0, 2, 5), SW("PCM", 0, 5) }, { 38, 1 } },
	{ "no USB card: no wait", NULL, 0, 1, -1, { VOL("Master", 0, 2, 0) }, { 38 } },
};

int main(void)
{
	int bad = 0;

	for (size_t i = 0; i < sizeof devices / sizeof *devices; i++) {
		dev = &devices[i];
		looks = naps = 0;
		klog[0] = '\0';
		dac_full(1);
		for (int c = 0; dev->ctl[c].name; c++)
			for (unsigned k = 0; k < dev->ctl[c].count; k++)
				if (dev->ctl[c].value[k] != dev->want[c]) {
					printf("%s: %s,%u is %ld, not %ld\n", dev->what, dev->ctl[c].name,
					       dev->ctl[c].index, dev->ctl[c].value[k], dev->want[c]);
					bad = 1;
				}
		if ((!dev->desc && naps) || naps > 50) { printf("%s: waited %d times\n", dev->what, naps); bad = 1; }
	}
	/* The charging light (the maintainer, 2026-12-31): it came on with a USB-C
	 * headphone adapter in. Off while the port feeds one, the charger's again
	 * after it and at power off, and not written when it is right already */
#define LIGHT(c, m) do { if (!(c)) { printf("light: %s (0x%02x, %d writes)\n", m, chgled, chip_writes); bad = 1; } } while (0)
	strcpy(host_state, "a port");
	brick = 1;
	for (int start = 0; start < 4; start++) {   /* the charger's four ways of lighting it */
		chgled = (unsigned char)(0x80 | start); chip_writes = 0; chip_bus = start == 3 ? 0 : 6;
		light_fd = -1; chip_ours = 0;
		light_find();
		LIGHT(light_fd == FD_CHIP && chip_ours, "the chip isn't found");
		host_says = "0"; follow_pin();
		LIGHT(chgled == (0x80 | start) && !chip_writes, "touched with nothing in the port");
		host_says = "1"; follow_pin();
		LIGHT((chgled & 0x07) == 6 && !(chgled & 0x30) && (chgled & 0x80), "not off with an adapter in");
		follow_pin();
		LIGHT(chip_writes == 1, "written again for nothing");
		host_says = "0"; follow_pin();
		LIGHT((chgled & 0x07) == 0 && (chgled & 0x80), "not the charger's again with the adapter out");
		host_says = "1"; follow_pin();
		charge_light(1);   /* told_to_end, at power off */
		LIGHT((chgled & 0x07) == 0, "left dark at power off");
	}
	chip_bus = 99; light_fd = -1; light_find();   /* no such chip: nothing, and no harm */
	host_says = "1"; chip_writes = 0; follow_pin();
	LIGHT(light_fd < 0 && !chip_writes, "a chip that isn't there");
	/* The top port (a player's DAC worked in the bottom one alone): powered
	 * only as asked, both controllers, and the other port left to itself */
#define TOP(c, m) do { if (!(c)) { printf("top port: %s (ehci %d, ohci %d, %d writes)\n", m, top_e, top_o, top_writes); bad = 1; } } while (0)
	host_says = "0";
	top_wanted = "1"; follow_pin();
	TOP(!top_writes, "touched where there is none");
	top_there = 1; top_wanted = NULL; follow_pin();
	TOP(!top_writes, "on with nobody having asked");
	top_wanted = "0"; follow_pin();
	TOP(!top_writes, "on when asked off");
	top_wanted = "1"; follow_pin(); follow_pin();
	TOP(top_e && top_o && top_writes == 2, "not on when asked, or asked twice");
	host_says = "1"; follow_pin(); host_says = "0"; follow_pin();
	TOP(top_e && top_o && top_writes == 2, "the other port's plug moved it");
	top_wanted = "0"; follow_pin(); follow_pin();
	TOP(!top_e && !top_o && top_writes == 4, "not off when asked");
	/* descriptors cut short, or wrong, anywhere: read without going past them */
	for (size_t cut = 0; cut <= sizeof earpods; cut++)
		for (int wrong = 0; wrong < 256; wrong += 5) {
			unsigned char *d = malloc(cut ? cut : 1);
			struct mon_units u;

			memcpy(d, earpods, cut);
			if (cut) d[cut * 7 % cut ? cut * 7 % cut : cut / 2] = (unsigned char)wrong;
			if (cut > 40) d[27 + (size_t)wrong % (cut - 27)] = (unsigned char)(cut + (size_t)wrong);
			mon_units_read(&u, d, cut, 1);
			for (int id = 0; id < 256; id++) mon_only_monitor(&u, id);
			free(d);
		}
	if (bad) return 1;
	printf("usbrole: a headset's microphone stays out of its earphones, and every DAC's music is at full\n");
	return 0;
}

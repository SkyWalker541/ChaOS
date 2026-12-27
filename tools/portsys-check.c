/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: src/portsys.c - which mounts a port left are taken off. Only loop
 * devices': the card, the system and a port's bound saves never. The mounting
 * and the swap themselves need ChaOS's kernel, and were tried on it in a
 * virtual machine (dist/brick/plastron/README.md, p8). */
#include "portsys.h"

#include <stdio.h>
#include <string.h>

static int fails;

static void want(const char *mounts, const char *all)
{
	char point[64], got[512] = "";
	size_t at = 0;

	while (portsys_loop_mount(mounts, &at, point, sizeof point)) {
		strncat(got, point, sizeof got - strlen(got) - 1);
		strncat(got, "|", sizeof got - strlen(got) - 1);
	}
	if (!strcmp(got, all)) return;
	printf("FAIL: found \"%s\", not \"%s\"\n", got, all);
	fails++;
}

int main(void)
{
	want("", "");
	want("/dev/root / squashfs ro 0 0\n/dev/mmcblk0p1 /mnt/SDCARD exfat rw 0 0\n"
	     "/dev/mmcblk0p1 /mnt/SDCARD/Roms/Ports/x/saves exfat rw 0 0\n", "");
	want("/dev/root / squashfs ro 0 0\n/dev/loop0 /tmp/godot squashfs ro 0 0\n"
	     "/dev/mmcblk0p1 /mnt/SDCARD exfat rw 0 0\n/dev/loop12 /mnt/SDCARD/a\\040b squashfs ro 0 0", "/tmp/godot|/mnt/SDCARD/a b|");
	/* a backslash that is one, and one that ends the text */
	want("/dev/loop0 /tmp/a\\134b squashfs ro 0 0\n/dev/loop1 /tmp/c\\04", "/tmp/a\\b|/tmp/c\\04|");
	/* a path too long to hold is not cut into another one */
	want("/dev/loop0 /tmp/0123456789012345678901234567890123456789012345678901234567890123 squashfs ro 0 0\n"
	     "/dev/loop1 /tmp/k squashfs ro 0 0\n", "/tmp/k|");
	/* ChaOS's own store for the headsets' pairings is no port's */
	want("/dev/loop0 /var/lib/state ext4 rw 0 0\n/dev/loop1 /tmp/k squashfs ro 0 0\n", "/tmp/k|");
	/* not a loop device, though its name is in the line */
	want("none /dev/loop0 tmpfs rw 0 0\n/dev/loop3\n", "");
	if (fails) return 1;
	printf("portsys: ok\n");
	return 0;
}

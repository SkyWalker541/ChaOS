/* SPDX-License-Identifier: GPL-3.0-or-later */
/* See portsys.h. */
#include "portsys.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/mount.h>
#include <sys/swap.h>
#endif

#define ZRAM     "/dev/zram0"
#define ZRAM_SYS "/sys/block/zram0/"
#define MIN_FREE "/proc/sys/vm/min_free_kbytes"

/* Measured on ChaOS's kernel with 1 GB (a virtual machine, programs filling
 * memory with data that packs well, half and not at all). Three eighths of
 * the memory, and 16 MB the kernel keeps free: a program 15% past the memory
 * finishes, and one that can't fit is ended within seconds. Half of it with
 * the kernel's own 4 MB reserve never ended: no page could be found to pack
 * another into, and the machine stood still trying. */
#define SWAP_NUM 3
#define SWAP_DEN 8
#define KEEP_FREE_KB 16384

bool portsys_loop_mount(const char *mounts, size_t *at, char *point, size_t n)
{
	while (mounts[*at]) {
		const char *l = mounts + *at, *e = strchr(l, '\n'), *p;
		size_t len = e ? (size_t)(e - l) : strlen(l), o = 0;

		*at += len + (e ? 1 : 0);
		if (len < 10 || strncmp(l, "/dev/loop", 9)) continue;
		if (!(p = memchr(l, ' ', len))) continue;
		for (p++; p < l + len && *p != ' '; p++) {
			char c = *p;

			/* a space, tab, new line or backslash is \ooo here */
			if (c == '\\' && l + len - p > 3 && p[1] >= '0' && p[1] <= '3' &&
			    p[2] >= '0' && p[2] <= '7' && p[3] >= '0' && p[3] <= '7') {
				c = (char)((p[1] - '0') * 64 + (p[2] - '0') * 8 + (p[3] - '0'));
				p += 3;
			}
			if (o + 1 >= n) { o = 0; break; }   /* cut short is another path */
			point[o++] = c;
		}
		if (!o) continue;
		point[o] = '\0';
		/* ChaOS's own: the headsets' pairings on a card with no partition
		 * for them (tools/chaos-bluetooth.sh) */
		if (!strcmp(point, "/var/lib/state")) continue;
		return true;
	}
	return false;
}

#ifdef __linux__

static bool put(const char *path, const char *text)
{
	int fd = open(path, O_WRONLY | O_CLOEXEC);
	size_t n = strlen(text);
	bool ok;

	if (fd < 0) return false;
	ok = write(fd, text, n) == (ssize_t)n;
	close(fd);
	return ok;
}

static char *slurp(const char *path)
{
	size_t cap = 16384, len = 0, got;
	char *b = malloc(cap + 1), *m;
	FILE *f = fopen(path, "r");

	if (!f || !b) { if (f) fclose(f); free(b); return NULL; }
	while ((got = fread(b + len, 1, cap - len, f)) > 0) {
		len += got;
		if (len < cap) continue;
		if (cap >= (1u << 20) || !(m = realloc(b, cap * 2 + 1))) break;
		b = m;
		cap *= 2;
	}
	fclose(f);
	b[len] = '\0';
	return b;
}

static bool swapping(void)
{
	char *s = slurp("/proc/swaps");
	bool on = s && strstr(s, "zram0") != NULL;

	free(s);
	return on;
}

/* The one page a swap starts with, as mkswap writes it: version 1, the last
 * page's number, and the kernel's word for it at the page's end */
static bool swap_header(long long bytes)
{
	long pg = sysconf(_SC_PAGESIZE);
	unsigned char *b;
	unsigned v[2];
	int fd;
	bool ok;

	if (pg < 4096 || bytes < pg * 16) return false;
	if (!(b = calloc(1, (size_t)pg))) return false;
	v[0] = 1;
	v[1] = (unsigned)(bytes / pg - 1);
	memcpy(b + 1024, v, sizeof v);
	memcpy(b + pg - 10, "SWAPSPACE2", 10);
	fd = open(ZRAM, O_WRONLY | O_CLOEXEC);
	ok = fd >= 0 && write(fd, b, (size_t)pg) == pg && fsync(fd) == 0;
	if (fd >= 0) close(fd);
	free(b);
	return ok;
}

/* What the reserve was, while it is raised: a file, so that a launcher that
 * died with a port running leaves the next one what to put back */
#define WAS "/tmp/chaos-port-minfree"

static void keep_free(bool on)
{
	char b[32], *s;
	long was;
	FILE *f;

	if (on) {
		if (!(s = slurp(MIN_FREE))) return;
		was = strtol(s, NULL, 10);
		free(s);
		if (was <= 0 || was >= KEEP_FREE_KB) return;
		if (!(f = fopen(WAS, "w"))) return;
		fprintf(f, "%ld\n", was);
		if (fclose(f) != 0) { unlink(WAS); return; }
		snprintf(b, sizeof b, "%d", KEEP_FREE_KB);
		put(MIN_FREE, b);
	} else if ((s = slurp(WAS))) {
		was = strtol(s, NULL, 10);
		free(s);
		snprintf(b, sizeof b, "%ld", was);
		if (was > 0) put(MIN_FREE, b);
		unlink(WAS);
	}
}

bool portsys_swap_on(void)
{
	long long bytes = (long long)sysconf(_SC_PHYS_PAGES) * sysconf(_SC_PAGESIZE) * SWAP_NUM / SWAP_DEN;
	char size[32];

	if (access(ZRAM, F_OK) != 0) return false;   /* a kernel without it */
	if (swapping()) return true;
	bytes &= ~((1LL << 20) - 1);
	snprintf(size, sizeof size, "%lld", bytes);
	put(ZRAM_SYS "reset", "1");
	put(ZRAM_SYS "comp_algorithm", "lz4");       /* its own LZO if not */
	if (!put(ZRAM_SYS "disksize", size) || !swap_header(bytes) || swapon(ZRAM, 0) != 0) {
		fprintf(stderr, "ports: no swap in memory (%s)\n", strerror(errno));
		put(ZRAM_SYS "reset", "1");
		return false;
	}
	keep_free(true);
	/* one page at a time: reading ahead gains nothing in memory */
	put("/proc/sys/vm/page-cluster", "0");
	fprintf(stderr, "ports: %lld MB of compressed swap in memory while it runs\n", bytes >> 20);
	return true;
}

void portsys_swap_off(void)
{
	char *s;
	long long orig = 0, packed = 0;
	int tries;

	if (!swapping()) { keep_free(false); return; }
	/* what it came to, for the log: written, and what that took */
	if ((s = slurp(ZRAM_SYS "mm_stat"))) {
		if (sscanf(s, "%lld %lld", &orig, &packed) != 2) orig = packed = 0;
		free(s);
	}
	/* refused for a moment after a big port was ended, its memory still
	 * being given back. Left on, the next port uses it, or takes it off. */
	for (tries = 0; swapoff(ZRAM) != 0; tries++) {
		if (errno != ENOMEM || tries == 20) {
			fprintf(stderr, "ports: the swap stays on (%s)\n", strerror(errno));
			return;
		}
		usleep(100000);
	}
	keep_free(false);
	put(ZRAM_SYS "reset", "1");
	fprintf(stderr, "ports: swap off: %lld MB in it at the end, in %lld MB\n", orig >> 20, packed >> 20);
}

void portsys_recover(void)
{
	if (access(WAS, F_OK) != 0) return;
	fprintf(stderr, "ports: the last port's swap was never taken off; now\n");
	portsys_swap_off();
}

int portsys_unmount_loops(void)
{
	char point[1024];
	int n = 0, pass;

	/* a mount on another goes first: until a pass finds none it can end */
	for (pass = 0; pass < 8; pass++) {
		char *m = slurp("/proc/mounts");
		size_t at = 0;
		int did = 0;

		if (!m) break;
		while (portsys_loop_mount(m, &at, point, sizeof point)) {
			if (umount2(point, 0) != 0 && umount2(point, MNT_DETACH) != 0) continue;
			fprintf(stderr, "ports: %s unmounted, left by the port\n", point);
			did++;
		}
		free(m);
		n += did;
		if (!did) break;
	}
	return n;
}

bool portsys_can_mount(void) { return access("/dev/loop-control", F_OK) == 0; }

#else   /* a computer: nothing of its own is touched */

bool portsys_swap_on(void) { return false; }
void portsys_swap_off(void) { }
void portsys_recover(void) { }
int portsys_unmount_loops(void) { return 0; }
bool portsys_can_mount(void) { return false; }

#endif

/* ChaOS: Muse taking the Bluetooth headset back from Diatom.
 *
 * What broke (2.8.0-test6, 2026-12-02): with a headset connected, Muse played
 * on the speaker every time the headset came back to it from a game or a
 * port. bluealsa gives the headset to one program at a time, so Muse waits
 * for Diatom to let go - but only in a SINK that arrives while it plays.
 * Since Muse closes the device on a pause, the launcher's SINK came while
 * paused, Muse only noted it, and the RESUME right after it opened the
 * headset once, found it busy (Diatom took ~200 ms to let go) and fell back.
 *
 * Built here: src/muse/muse.c itself, with a fake sound device and decoder
 * in place of ALSA and FFmpeg (this file, -DMUSE_FAKE), driven over its own
 * socket as the launcher drives it. The headset is "busy" while a holder file
 * exists - Diatom having it - and the holder lets go after a delay.
 *
 *   build-native/musesink-check                 (as the test)
 *   build-native/musesink-check --muse SOCK HOLD (the fake Muse; the test runs it)
 */

#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../src/muse/cover.h"
#include "../src/muse/dec.h"
#include "../src/muse/pcm.h"
#include "../src/muse/tags.h"

int muse_main(void);
const char *muse_sock_path;         /* SOCK_PATH, for muse.c built here */

/* ---- the fakes ---------------------------------------------------------- */

static const char *g_hold;          /* exists while "Diatom" has the headset */
static bool        g_open;
static int         g_last;
static char        g_err[160];
static char        g_dev_open[128];

bool pcm_open(const char *device)
{
	struct stat st;

	g_open = false;
	/* As bluealsa does it: the open succeeds, the params fail busy */
	if (strcmp(device, "default") && stat(g_hold, &st) == 0) {
		g_last = -EBUSY;
		snprintf(g_err, sizeof g_err, "set params on %s: Device or resource busy", device);
		return false;
	}
	g_last = 0;
	g_open = true;
	snprintf(g_dev_open, sizeof g_dev_open, "%s", device);
	fprintf(stderr, "fake: opened %s\n", device);
	return true;
}
void pcm_close(void) { g_open = false; }
bool pcm_write(const int16_t *f, int n) { (void)f; usleep((useconds_t)n * 1000000 / 48000); return g_open; }
void pcm_drop(void) { }
long pcm_queued(void) { return 0; }
const char *pcm_error(void) { return g_err; }
bool pcm_is_open(void) { return g_open; }
bool pcm_busy(void) { return g_last == -EBUSY; }
void pcm_note(const char *fmt, ...) { (void)fmt; }
void pcm_trail_dump(int fd) { (void)fd; }
long pcm_in_write_ms(void) { return 0; }

struct dec { double at; };
dec *dec_open(const char *path, double at, double speed, char *err, size_t errn)
{
	dec *d = calloc(1, sizeof *d);

	(void)path; (void)speed; (void)err; (void)errn;
	d->at = at;
	return d;
}
int dec_read(dec *d, int16_t *buf, int max)
{
	memset(buf, 0, (size_t)max * DEC_CHANNELS * sizeof *buf);
	d->at += (double)max / DEC_RATE;
	return max;
}
double dec_pos(const dec *d) { return d->at; }
double dec_len(const dec *d) { (void)d; return 600; }
const char *dec_tag(const dec *d, const char *k) { (void)d; (void)k; return ""; }
int dec_chapters(const dec *d) { (void)d; return 0; }
double dec_chapter_at(const dec *d, int i) { (void)d; (void)i; return 0; }
const char *dec_chapter_title(const dec *d, int i) { (void)d; (void)i; return ""; }
void dec_close(dec *d) { free(d); }
int cover_extract(const char *p, const char *b, char *o, size_t n) { (void)p; (void)b; (void)o; (void)n; return -1; }
int tags_folder_artist(const char *d, char *o, size_t n) { (void)d; if (n) o[0] = '\0'; return -1; }

/* ---- the test ----------------------------------------------------------- */

static char g_sock[96], g_holdp[128];
static int  fails;

static unsigned now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (unsigned)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

static void hold(bool on)
{
	if (on) { FILE *f = fopen(g_holdp, "w"); if (f) fclose(f); }
	else unlink(g_holdp);
}

static int dial(void)
{
	struct sockaddr_un sa = { .sun_family = AF_UNIX };
	int i;

	snprintf(sa.sun_path, sizeof sa.sun_path, "%s", g_sock);
	for (i = 0; i < 100; i++) {
		int fd = socket(AF_UNIX, SOCK_STREAM, 0);

		if (connect(fd, (struct sockaddr *)&sa, sizeof sa) == 0) return fd;
		close(fd);
		usleep(20000);
	}
	return -1;
}

static void sendl(int fd, const char *fmt, ...)
{
	char b[512];
	va_list ap;
	int n;

	va_start(ap, fmt);
	n = vsnprintf(b, sizeof b - 1, fmt, ap);
	va_end(ap);
	b[n++] = '\n';
	if (write(fd, b, (size_t)n) != n) perror("write");
}

/* Reads Muse's lines for `ms`, keeping the last SINK it reported. Lets the
 * holder go at `release_ms` (0: never). */
static void follow(int fd, unsigned ms, unsigned release_ms, char *sink, size_t n)
{
	static char buf[8192];
	static size_t have;
	unsigned t0 = now_ms();
	bool released = release_ms == 0;

	while (now_ms() - t0 < ms) {
		struct pollfd p = { fd, POLLIN, 0 };

		if (!released && now_ms() - t0 >= release_ms) { hold(false); released = true; }
		if (poll(&p, 1, 20) > 0) {
			ssize_t got = read(fd, buf + have, sizeof buf - have - 1);
			char *nl;

			if (got <= 0) return;
			have += (size_t)got;
			buf[have] = '\0';
			while ((nl = memchr(buf, '\n', have))) {
				*nl = '\0';
				if (!strncmp(buf, "SINK\tdevice=", 12))
					snprintf(sink, n, "%s", buf + 12);
				memmove(buf, nl + 1, have - (size_t)(nl + 1 - buf));
				have -= (size_t)(nl + 1 - buf);
			}
		}
	}
}

static void expect(const char *what, const char *got, const char *want)
{
	if (strcmp(got, want)) {
		fprintf(stderr, "FAIL %s: Muse is on %s, wanted %s\n", what, got, want);
		fails++;
	} else
		printf("ok   %s: %s\n", what, got);
}

int main(int argc, char **argv)
{
	char sink[128] = "", self[512];
	pid_t pid;
	int fd;
	ssize_t sl;

	if (argc == 4 && !strcmp(argv[1], "--muse")) {
		muse_sock_path = argv[2];
		g_hold = argv[3];
		return muse_main();
	}
	snprintf(g_sock, sizeof g_sock, "/tmp/musesink-check-%d.sock", (int)getpid());
	snprintf(g_holdp, sizeof g_holdp, "/tmp/musesink-check-%d.hold", (int)getpid());
	sl = readlink("/proc/self/exe", self, sizeof self - 1);
	if (sl <= 0) { snprintf(self, sizeof self, "%s", argv[0]); } else self[sl] = '\0';
	hold(false);
	pid = fork();
	if (pid == 0) {
		execl(self, self, "--muse", g_sock, g_holdp, (char *)NULL);
		_exit(127);
	}
	fd = dial();
	if (fd < 0) { fprintf(stderr, "FAIL: no Muse on %s\n", g_sock); kill(pid, SIGTERM); return 1; }

	/* Playing on the headset first, as when the song started */
	sendl(fd, "SINK\tdevice=bt_X");
	sendl(fd, "PLAY\tpath=/x.mp3\tat=0");
	follow(fd, 300, 0, sink, sizeof sink);
	expect("a song started on the headset", sink, "bt_X");

	/* 1. The bug: paused, the headset goes to Diatom; then, back in Muse,
	 * the launcher's SINK and RESUME arrive together while Diatom still has
	 * it, and Diatom lets go 250 ms later. */
	sendl(fd, "PAUSE");
	follow(fd, 200, 0, sink, sizeof sink);
	sendl(fd, "SINK\tdevice=default");
	follow(fd, 200, 0, sink, sizeof sink);
	hold(true);                                   /* Diatom has it */
	sendl(fd, "SINK\tdevice=bt_X");
	sendl(fd, "RESUME");
	follow(fd, 1800, 250, sink, sizeof sink);
	expect("resumed while Diatom let go", sink, "bt_X");

	/* 2. The same while playing: a SINK with the song going */
	sendl(fd, "SINK\tdevice=default");
	follow(fd, 300, 0, sink, sizeof sink);
	hold(true);
	sendl(fd, "SINK\tdevice=bt_X");
	follow(fd, 1800, 250, sink, sizeof sink);
	expect("handed over while playing", sink, "bt_X");

	/* 3. Never let go: the speaker after the wait, as before */
	sendl(fd, "PAUSE");
	follow(fd, 200, 0, sink, sizeof sink);
	sendl(fd, "SINK\tdevice=default");
	follow(fd, 200, 0, sink, sizeof sink);
	hold(true);
	sendl(fd, "SINK\tdevice=bt_X");
	sendl(fd, "RESUME");
	follow(fd, 2000, 0, sink, sizeof sink);
	expect("a headset never let go falls back", sink, "default");
	hold(false);

	kill(pid, SIGTERM);
	waitpid(pid, NULL, 0);
	unlink(g_sock);
	close(fd);
	if (fails) { fprintf(stderr, "musesink-check: %d failure(s)\n", fails); return 1; }
	printf("musesink-check: ok\n");
	return 0;
}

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
 * And (2.8.3) how sound starts and stops on a headset: a pause, a quick
 * resume and a power-off cut it off at full level, which the maintainer's
 * headphones turned into distortion. On a headset a start now leads with
 * silence and fades in, a pause fades out and ends on silence before Muse
 * lets go and says LETGO; the speaker is exactly as before. The fake device
 * writes each write's shape to a trace, which the test reads.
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
static char g_trace[160];           /* each write and close, for the test */

static void trace(const char *fmt, ...)
{
	FILE *t = fopen(g_trace, "a");
	va_list ap;

	if (!t) return;
	va_start(ap, fmt);
	vfprintf(t, fmt, ap);
	va_end(ap);
	fclose(t);
}

void pcm_close(void)
{
	if (g_open) trace("C %s\n", g_dev_open);
	g_open = false;
}
/* "W device frames first last": the left channel's first and last sample */
bool pcm_write(const int16_t *f, int n)
{
	if (g_open && n > 0) trace("W %s %d %d %d\n", g_dev_open, n, f[0], f[(n - 1) * 2]);
	usleep((useconds_t)((long long)n * 1000000 / 48000));   /* 64-bit: 7200 frames * 10^6 is past 32 */
	return g_open;
}
void pcm_drop(void) { }
/* What ALSA says is still to be heard: 0, or the number in "<hold>.queued"
 * while the test wants an ending to wait on it */
long pcm_queued(void)
{
	char p[200];
	long q = 0;
	FILE *f;

	snprintf(p, sizeof p, "%s.queued", g_hold);
	if ((f = fopen(p, "r"))) { if (fscanf(f, "%ld", &q) != 1) q = 0; fclose(f); }
	return q;
}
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
	int i;

	/* a level, so a fade and silence can be told apart from the song */
	for (i = 0; i < max * DEC_CHANNELS; i++) buf[i] = 10000;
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

static char g_sock[96], g_holdp[128], g_tracep[160];
static int  fails, g_letgos;
static char g_state[16];            /* the last STATE Muse said */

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
				if (!strcmp(buf, "LETGO")) g_letgos++;
				if (!strncmp(buf, "STATE\tstate=", 12))
					snprintf(g_state, sizeof g_state, "%.*s", (int)strcspn(buf + 12, "\t"), buf + 12);
				memmove(buf, nl + 1, have - (size_t)(nl + 1 - buf));
				have -= (size_t)(nl + 1 - buf);
			}
		}
	}
}

static void expect(const char *what, const char *got, const char *want);

/* ms from a PAUSE to its LETGO, -1 if none in `max` ms */
static long pause_to_letgo(int fd, unsigned max, char *sink, size_t n)
{
	unsigned t0 = now_ms();
	int lg = g_letgos;

	sendl(fd, "PAUSE");
	while (now_ms() - t0 < max) {
		follow(fd, 10, 0, sink, n);
		if (g_letgos > lg) return (long)(now_ms() - t0);
	}
	return -1;
}

static void queued(long frames)
{
	char p[200];
	FILE *f;

	snprintf(p, sizeof p, "%s.queued", g_holdp);
	if (frames <= 0) { unlink(p); return; }
	if ((f = fopen(p, "w"))) { fprintf(f, "%ld\n", frames); fclose(f); }
}

/* The trace's writes and closes, in order */
typedef struct { char op; char dev[32]; int n, first, last; } tw;
static int read_trace(tw *w, int cap)
{
	FILE *t = fopen(g_tracep, "r");
	char line[160];
	int k = 0;

	if (!t) return 0;
	while (k < cap && fgets(line, sizeof line, t)) {
		memset(&w[k], 0, sizeof w[k]);
		if (sscanf(line, "W %31s %d %d %d", w[k].dev, &w[k].n, &w[k].first, &w[k].last) == 4)
			w[k++].op = 'W';
		else if (sscanf(line, "C %31s", w[k].dev) == 1)
			w[k++].op = 'C';
	}
	fclose(t);
	return k;
}

static void check(bool ok, const char *what)
{
	if (ok) printf("ok   %s\n", what);
	else { fprintf(stderr, "FAIL %s\n", what); fails++; }
}

/* How sound starts and stops: on a headset, led in with silence and faded
 * in; paused, faded out, ended on silence, closed, LETGO. The speaker as
 * before: no silence, no fade, and a pause lets go at once. */
static void edges(int fd, char *sink, size_t n)
{
	tw w[256];
	int k, i, lead = -1, fade = -1, hush = -1, close_at = -1, lg;

	/* the headset */
	sendl(fd, "STOP");
	sendl(fd, "SINK\tdevice=bt_X");
	follow(fd, 300, 0, sink, n);
	unlink(g_tracep);
	sendl(fd, "PLAY\tpath=/x.mp3\tat=0");
	follow(fd, 400, 0, sink, n);
	lg = g_letgos;
	sendl(fd, "PAUSE");
	follow(fd, 700, 0, sink, n);
	k = read_trace(w, 256);
	check(k >= 2 && w[0].op == 'W' && w[0].n == 4800 && w[0].first == 0 && w[0].last == 0,
	      "a start on a headset leads with 100 ms of silence");
	check(k >= 2 && w[1].op == 'W' && w[1].first == 0 && w[1].last == 10000,
	      "and fades in from nothing to the song's level");
	for (i = 0; i < k; i++) {
		if (w[i].op == 'W' && w[i].n == 720 && w[i].first == 10000 && w[i].last < 100) fade = i;
		if (fade >= 0 && i > fade && w[i].op == 'W' && w[i].n == 7200 && w[i].first == 0 && w[i].last == 0) hush = i;
		if (w[i].op == 'C') close_at = i;
	}
	(void)lead;
	check(fade > 1, "a pause on a headset fades the song out over 15 ms");
	check(hush == fade + 1, "then 150 ms of silence");
	check(close_at == hush + 1 && close_at == k - 1, "then lets go of the headset, and writes nothing after");
	check(g_letgos == lg + 1, "and says LETGO");

	/* RESUME: led in and faded in again */
	unlink(g_tracep);
	sendl(fd, "RESUME");
	follow(fd, 300, 0, sink, n);
	k = read_trace(w, 256);
	check(k >= 2 && w[0].n == 4800 && w[0].first == 0 && w[1].first == 0 && w[1].last == 10000,
	      "a resume on a headset leads with silence and fades in");

	/* a SINK elsewhere while playing: faded out and silent before it moves */
	unlink(g_tracep);
	sendl(fd, "SINK\tdevice=default");
	follow(fd, 700, 0, sink, n);
	k = read_trace(w, 256);
	fade = hush = close_at = -1;
	for (i = 0; i < k; i++) {
		if (w[i].op == 'W' && !strcmp(w[i].dev, "bt_X") && w[i].n == 720 && w[i].first == 10000 && w[i].last < 100) fade = i;
		if (fade >= 0 && i == fade + 1 && w[i].n == 7200 && w[i].first == 0) hush = i;
		if (w[i].op == 'C' && !strcmp(w[i].dev, "bt_X")) close_at = i;
	}
	check(fade >= 0 && hush == fade + 1 && close_at == hush + 1,
	      "leaving a headset while playing fades out and ends on silence first");
	check(close_at >= 0 && close_at + 1 < k && w[close_at + 1].op == 'W' && !strcmp(w[close_at + 1].dev, "default") &&
	      w[close_at + 1].first == 10000 && w[close_at + 1].n == 1024,
	      "and the speaker then plays at once, with no silence and no fade");
	expect("moved to the speaker after the ending", sink, "default");

	/* the speaker: a pause drops and lets go at once, no fade */
	unlink(g_tracep);
	lg = g_letgos;
	sendl(fd, "PAUSE");
	follow(fd, 200, 0, sink, n);
	k = read_trace(w, 256);
	check(k == 1 && w[0].op == 'C', "a pause on the speaker lets go at once, nothing written after");
	check(g_letgos == lg + 1, "and says LETGO");
	unlink(g_tracep);
	sendl(fd, "RESUME");
	follow(fd, 200, 0, sink, n);
	k = read_trace(w, 256);
	check(k >= 1 && w[0].op == 'W' && w[0].n == 1024 && w[0].first == 10000,
	      "a resume on the speaker plays at once, as before");
	sendl(fd, "STOP");
	follow(fd, 200, 0, sink, n);

	/* The ending waits for what is queued to be heard (the delay ALSA
	 * reports, a headset's own included), and no longer than 500 ms of it:
	 * a SINK's answer, which the launcher waits 2.2 s for before Diatom
	 * opens the headset, comes after it (found in review). */
	{
		long t;

		sendl(fd, "SINK\tdevice=bt_X");
		sendl(fd, "PLAY\tpath=/x.mp3\tat=0");
		follow(fd, 300, 0, sink, n);
		queued(9600);                         /* 200 ms */
		t = pause_to_letgo(fd, 2000, sink, n);
		queued(0);
		check(t >= 165 + 200 && t < 165 + 200 + 250,
		      "a headset's ending waits for the 200 ms still queued to be heard");
		printf("     (PAUSE to LETGO: %ld ms)\n", t);
		sendl(fd, "RESUME");
		follow(fd, 300, 0, sink, n);
		queued(480000);                       /* 10 s: a stuck report */
		t = pause_to_letgo(fd, 3000, sink, n);
		queued(0);
		check(t >= 165 + 500 && t < 165 + 500 + 250,
		      "and no longer than 500 ms of it, whatever ALSA says");
		printf("     (PAUSE to LETGO: %ld ms)\n", t);
		sendl(fd, "STOP");
		follow(fd, 200, 0, sink, n);
	}

	/* A PAUSE taken before the device was opened: nothing to close, and
	 * LETGO at once, not the launcher's whole wait (found in review) */
	{
		unsigned t0;
		int lg;

		unlink(g_tracep);
		lg = g_letgos;
		t0 = now_ms();
		sendl(fd, "PLAY\tpath=/x.mp3\tat=0\nPAUSE");
		while (g_letgos == lg && now_ms() - t0 < 1500) follow(fd, 10, 0, sink, n);
		check(g_letgos > lg && now_ms() - t0 < 200, "a PAUSE before anything opened says LETGO at once");
		sendl(fd, "STOP");
		follow(fd, 200, 0, sink, n);
	}

	/* A cue: TortOS 2.3.0's PLAY paused=1, a player's place after power-on
	 * or after the other player (86167cd, proto 5 here). On a headset it is
	 * opened and placed and says it is paused, and nothing is written nor
	 * the headset taken until RESUME, which then starts as any start does,
	 * led in with silence and faded in (2.8.3's endings). */
	{
		sendl(fd, "SINK\tdevice=bt_X");
		follow(fd, 200, 0, sink, n);
		unlink(g_tracep);
		g_state[0] = '\0';
		sendl(fd, "PLAY\tpath=/x.mp3\tat=5\tpaused=1");
		follow(fd, 400, 0, sink, n);
		k = read_trace(w, 256);
		check(k == 0, "a cue on a headset writes nothing and opens nothing");
		expect("a cue says it is paused", g_state, "paused");
		sendl(fd, "RESUME");
		follow(fd, 300, 0, sink, n);
		k = read_trace(w, 256);
		check(k >= 2 && w[0].op == 'W' && w[0].n == 4800 && w[0].first == 0 && w[0].last == 0 &&
		      w[1].first == 0 && w[1].last == 10000,
		      "and its resume leads with silence and fades in");
		expect("and plays", g_state, "playing");

		/* a cue just after a pause, as START after pausing a song: the
		 * pause's fade and silence are played out and the headset let go
		 * first, not cut off by the cue (found in review) */
		{
			int i, fade = -1, hush = -1, close_at = -1;

			unlink(g_tracep);
			sendl(fd, "PAUSE\nPLAY\tpath=/x.mp3\tat=5\tpaused=1");
			follow(fd, 800, 0, sink, n);
			k = read_trace(w, 256);
			for (i = 0; i < k; i++) {
				if (w[i].op == 'W' && w[i].n == 720 && w[i].first == 10000 && w[i].last < 100) fade = i;
				if (fade >= 0 && i == fade + 1 && w[i].n == 7200 && w[i].first == 0) hush = i;
				if (w[i].op == 'C') close_at = i;
			}
			check(fade >= 0 && hush == fade + 1 && close_at == hush + 1 && close_at == k - 1,
			      "a cue just after a pause lets the pause fade out and end on silence first");
			expect("and is paused there", g_state, "paused");
		}
		sendl(fd, "STOP");
		follow(fd, 200, 0, sink, n);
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
		snprintf(g_trace, sizeof g_trace, "%s.trace", g_hold);
		return muse_main();
	}
	snprintf(g_sock, sizeof g_sock, "/tmp/musesink-check-%d.sock", (int)getpid());
	snprintf(g_holdp, sizeof g_holdp, "/tmp/musesink-check-%d.hold", (int)getpid());
	snprintf(g_tracep, sizeof g_tracep, "%s.trace", g_holdp);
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

	edges(fd, sink, sizeof sink);

	kill(pid, SIGTERM);
	waitpid(pid, NULL, 0);
	unlink(g_tracep);
	queued(0);
	unlink(g_sock);
	close(fd);
	if (fails) { fprintf(stderr, "musesink-check: %d failure(s)\n", fails); return 1; }
	printf("musesink-check: ok\n");
	return 0;
}

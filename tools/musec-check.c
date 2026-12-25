/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the launcher's side of Muse (src/musec.c), against a stand-in Muse
 * on its socket.
 *
 * What broke (found in review, 2.8.3's headset endings): musec_pause_let_go
 * waits for Muse's LETGO before a port, PICO-8 or a power-off, reading
 * Muse's lines as it waits. A track that ended in that wait sent its END,
 * the launcher started the next track at once, and Muse took the headset
 * back as the port opened it. Now an END in the wait is kept, and played
 * when music resumes after the port (musec_toggle).
 *
 * Also: the wait returns on LETGO, not at its limit.
 *
 *   musec-check SOCK
 */
#include "../src/musec.h"
#include "../src/platform.h"

#include <poll.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

/* ---- what musec.c needs from the platform ---- */
unsigned plat_now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (unsigned)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}
bool plat_spawn_detached(char *const argv[], const char *const envkv[], const char *workdir)
{
	(void)argv; (void)envkv; (void)workdir;
	return true;
}

static int fails;
static void check(bool ok, const char *what)
{
	if (ok) printf("ok   %s\n", what);
	else { fprintf(stderr, "FAIL %s\n", what); fails++; }
}

/* ---- the stand-in Muse: one client, lines in, lines out ---- */
static int  g_cfd = -1;
static char g_got[8192];               /* every line the launcher sent */
static pthread_mutex_t g_mu = PTHREAD_MUTEX_INITIALIZER;
static bool g_end_on_pause;            /* answer a PAUSE as a track ending */

static void say(const char *s) { if (write(g_cfd, s, strlen(s)) < 0) perror("write"); }

static void *muse(void *arg)
{
	int sfd = *(int *)arg;
	char buf[2048];
	size_t have = 0;

	g_cfd = accept(sfd, NULL, NULL);
	say("READY\tproto=5\nSINK\tdevice=default\nSTATE\tstate=stopped\tpath=\n");
	for (;;) {
		ssize_t n = read(g_cfd, buf + have, sizeof buf - have - 1);
		char *nl;

		if (n <= 0) return NULL;
		have += (size_t)n;
		buf[have] = '\0';
		while ((nl = memchr(buf, '\n', have))) {
			*nl = '\0';
			pthread_mutex_lock(&g_mu);
			strncat(g_got, buf, sizeof g_got - strlen(g_got) - 2);
			strcat(g_got, "\n");
			pthread_mutex_unlock(&g_mu);
			if (!strncmp(buf, "PLAY", 4)) say("STATE\tstate=playing\tpath=x\n");
			else if (!strncmp(buf, "RESUME", 6)) say("STATE\tstate=playing\tpath=x\n");
			else if (!strncmp(buf, "PAUSE", 5)) {
				usleep(300000);                  /* the fade and silence */
				if (g_end_on_pause)
					/* the track ran out just then: END, stopped, the
					 * device closed */
					say("END\tpath=x\nSTATE\tstate=stopped\tpath=x\nLETGO\n");
				else
					say("STATE\tstate=paused\tpath=x\nLETGO\n");
			}
			memmove(buf, nl + 1, have - (size_t)(nl + 1 - buf));
			have -= (size_t)(nl + 1 - buf);
		}
	}
}

static int count(const char *verb)
{
	int k = 0;
	const char *p;

	pthread_mutex_lock(&g_mu);
	for (p = g_got; (p = strstr(p, verb)); p++)
		if (p == g_got || p[-1] == '\n') k++;
	pthread_mutex_unlock(&g_mu);
	return k;
}

static void pump(unsigned ms)
{
	unsigned t0 = plat_now_ms();

	while (plat_now_ms() - t0 < ms) { musec_poll(); usleep(10000); }
}

int main(int argc, char **argv)
{
	struct sockaddr_un sa = { .sun_family = AF_UNIX };
	const char *tracks[] = { "Music/a.mp3", "Music/b.mp3", "Music/c.mp3" };
	pthread_t th;
	int sfd;
	unsigned t0, took;

	if (argc != 2) { fprintf(stderr, "usage: musec-check SOCK\n"); return 2; }
	setenv("MUSEC_SOCK", argv[1], 1);     /* musec.c's MUSE_SOCK, here */
	unlink(argv[1]);
	snprintf(sa.sun_path, sizeof sa.sun_path, "%s", argv[1]);
	sfd = socket(AF_UNIX, SOCK_STREAM, 0);
	if (bind(sfd, (struct sockaddr *)&sa, sizeof sa) || listen(sfd, 1)) { perror("bind"); return 1; }
	pthread_create(&th, NULL, muse, &sfd);

	musec_init("", "/card");
	musec_play(tracks, 3, 0, 0, false, 1.0, "", "");
	pump(300);
	check(count("PLAY") == 1 && musec_playing(), "the first track plays");

	/* a pause for a port: back on LETGO, not at the limit */
	t0 = plat_now_ms();
	musec_pause_let_go(2500);
	took = plat_now_ms() - t0;
	check(took >= 290 && took < 1000, "the wait for a port ends when Muse says LETGO");
	check(!musec_playing(), "and Muse is paused");
	musec_toggle();
	pump(200);
	check(count("RESUME") == 1 && musec_playing(), "after the port, the same track resumes");

	/* a track that ends during the wait: no next track until after the port */
	g_end_on_pause = true;
	musec_pause_let_go(2500);
	pump(300);
	check(count("PLAY") == 1, "a track ending while a port starts starts no next one then");
	g_end_on_pause = false;
	musec_toggle();
	pump(200);
	check(count("PLAY") == 2 && strstr(g_got, "Music/b.mp3") && musec_playing(),
	      "after the port, the next track plays");

	/* a new queue forgets an END held from before */
	g_end_on_pause = true;
	musec_pause_let_go(2500);
	g_end_on_pause = false;
	musec_play(tracks, 3, 2, 0, false, 1.0, "", "");
	pump(300);
	musec_toggle();                       /* pauses the new queue's track */
	pump(400);
	check(count("PLAY") == 3 && strstr(g_got, "Music/c.mp3") && count("PAUSE") == 4,
	      "a new queue isn't moved on by an END held from the old one");

	/* ChaOS: a queue across albums (Muse Classic's Songs) names each
	 * track's artist and album from its folders, until its tags do */
	{
		const char *across[] = { "Music/Artist A/Album A/01 One.mp3",
		                         "Music/Singles/02 Two.mp3" };

		musec_play(across, 2, 0, 0, false, 1.0, "", "");
		check(!strcmp(musec_now()->artist, "Artist A") && !strcmp(musec_now()->album, "Album A"),
		      "a queue across albums names the track's own artist and album");
		musec_play(across, 2, 1, 0, false, 1.0, "", "");
		check(!musec_now()->artist[0] && !strcmp(musec_now()->album, "Singles"),
		      "and a folder straight in Music is its album");
		musec_play(across, 2, 0, 0, false, 1.0, "The Band", "The Record");
		check(!strcmp(musec_now()->artist, "The Band"), "an album's own names still win");
		pump(200);
	}

	unlink(argv[1]);
	if (fails) { fprintf(stderr, "musec-check: %d failure(s)\n", fails); return 1; }
	printf("musec-check: ok\n");
	return 0;
}

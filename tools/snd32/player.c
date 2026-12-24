/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the 64-bit side of snd32 (snd32.h): plays a 32-bit port's sound on
 * ALSA's default, as the port would have. The port's buffer is kept as it
 * asked: what it is told was played is what the output says was, so its sound
 * comes no later than a 64-bit port's. */
#define _GNU_SOURCE
#include "snd32.h"

#include <alsa/asoundlib.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <unistd.h>

static snd_pcm_t *pcm;
static struct snd32 *s;
static size_t size;
static struct ask set;
static uint32_t given;          /* frames the output has taken */
static bool running;
static int waited;              /* turns since it was told to start */

static void answer(uint32_t n, int32_t v)
{
	struct answer r = { v, n };

	while (send(3, &r, sizeof r, MSG_NOSIGNAL) < 0 && errno == EINTR) { }
}

static int output(void)
{
	snd_pcm_hw_params_t *h;
	snd_pcm_sw_params_t *w;
	snd_pcm_uframes_t period = set.period, buffer = set.buffer, edge;
	unsigned int rate = set.rate;
	int r, dir = 0;

	if (pcm) { snd_pcm_close(pcm); pcm = NULL; }
	if ((r = snd_pcm_open(&pcm, "default", SND_PCM_STREAM_PLAYBACK, 0)) < 0) return r;
	snd_pcm_hw_params_alloca(&h);
	snd_pcm_sw_params_alloca(&w);
	if ((r = snd_pcm_hw_params_any(pcm, h)) < 0 ||
	    (r = snd_pcm_hw_params_set_access(pcm, h, SND_PCM_ACCESS_RW_INTERLEAVED)) < 0 ||
	    (r = snd_pcm_hw_params_set_format(pcm, h, SND_PCM_FORMAT_S16_LE)) < 0 ||
	    (r = snd_pcm_hw_params_set_channels(pcm, h, set.channels)) < 0 ||
	    (r = snd_pcm_hw_params_set_rate_near(pcm, h, &rate, NULL)) < 0 ||
	    (r = snd_pcm_hw_params_set_period_size_near(pcm, h, &period, &dir)) < 0 ||
	    (r = snd_pcm_hw_params_set_buffer_size_near(pcm, h, &buffer)) < 0 || (r = snd_pcm_hw_params(pcm, h)) < 0)
		goto bad;
	if (rate != set.rate) { r = -EINVAL; goto bad; }
	/* started when it is told to be, and stopped when it runs dry */
	if ((r = snd_pcm_sw_params_current(pcm, w)) < 0 || (r = snd_pcm_sw_params_get_boundary(w, &edge)) < 0 ||
	    (r = snd_pcm_sw_params_set_start_threshold(pcm, w, edge)) < 0 || (r = snd_pcm_sw_params(pcm, w)) < 0)
		goto bad;
	snd_pcm_nonblock(pcm, 1);
	fprintf(stderr, "chaos-snd32: a 32-bit port's sound: %u Hz, %u channel%s, %lu frames of %lu\n", rate,
	        set.channels, set.channels == 1 ? "" : "s", (unsigned long)buffer, (unsigned long)period);
	return 0;
bad:
	fprintf(stderr, "chaos-snd32: no output for %u Hz, %u channels: %s\n", set.rate, set.channels, snd_strerror(r));
	snd_pcm_close(pcm);
	pcm = NULL;
	return r;
}

/* What the port has written and the output has room for */
static int feed(void)
{
	for (;;) {
		uint32_t left = S_LOAD(&s->written) - given, at = given % set.buffer;
		snd_pcm_sframes_t n;

		if (left > set.buffer) left = set.buffer;
		if (left > set.buffer - at) left = set.buffer - at;
		if (!left) return 0;
		n = snd_pcm_writei(pcm, s->ring + at * set.channels, left);
		if (n == -EAGAIN || n == 0) return 0;
		if (n < 0) return (int)n;
		given += (uint32_t)n;
	}
}

static void heard(void)
{
	snd_pcm_sframes_t delay = 0;
	uint32_t p;

	if (snd_pcm_delay(pcm, &delay) < 0 || delay < 0) delay = 0;
	/* never back, and never past what it was given: a delay counts what is
	 * past the output's own buffer too (the mixer, the headset's queue),
	 * which the port can't wait for */
	if ((uint32_t)delay > set.buffer / 2) {
		snd_pcm_sframes_t room = snd_pcm_avail_update(pcm);
		snd_pcm_uframes_t b = 0, q = 0;

		snd_pcm_get_params(pcm, &b, &q);
		if (room >= 0 && (snd_pcm_uframes_t)room <= b && (snd_pcm_sframes_t)b - room < delay) delay = (snd_pcm_sframes_t)b - room;
	}
	p = given - ((uint32_t)delay > given - s->played ? given - s->played : (uint32_t)delay);
	/* told whenever there is more room, not once a period: room for one can
	 * come just after, and a port with a small buffer slept through it and
	 * ran dry (the separate review, 2026-12-24) */
	if (p == s->played) return;
	S_STORE(&s->played, p);
	send(3, "", 1, MSG_NOSIGNAL | MSG_DONTWAIT);
}

static void dry(void)
{
	running = false;
	S_STORE((uint32_t *)&s->xrun, 1u);
	send(3, "", 1, MSG_NOSIGNAL | MSG_DONTWAIT);
}

static void turn(void)
{
	snd_pcm_state_t st;
	int r;

	if (!running) return;
	/* after a pause (the power menu freezes both this and the port) the
	 * output has run dry, and so has the port's: it is told, and prepares
	 * and goes on as any program does */
	r = feed();
	st = snd_pcm_state(pcm);
	if (st == SND_PCM_STATE_SUSPENDED || st == SND_PCM_STATE_DISCONNECTED || st == SND_PCM_STATE_XRUN || (r < 0 && r != -EAGAIN)) {
		S_STORE(&s->played, given);
		dry();
		return;
	}
	/* A port may start with its first few milliseconds written and the rest
	 * coming: played at once they would be over before this looks again. So
	 * it starts with a third of the buffer, or what there is after 10 ms. */
	if (st == SND_PCM_STATE_PREPARED) {
		if (!given || (given < set.buffer / 3 && waited++ < 5)) return;
		snd_pcm_start(pcm);
	}
	heard();
}

static int command(const struct ask *a, int fd)
{
	int r, i;

	switch (a->op) {
	case S_SET:
		if (a->channels < 1 || a->channels > 2 || !a->period || a->buffer < a->period || a->buffer > S_FRAMES_MAX || fd < 0) return -EINVAL;
		if (s) munmap(s, size);
		running = false;
		size = S_SIZE(a->buffer, a->channels);
		s = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
		if (s == MAP_FAILED) { s = NULL; return -ENOMEM; }
		if (pcm && set.rate == a->rate && set.channels == a->channels && set.period == a->period && set.buffer == a->buffer) return 0;
		set = *a;
		return output();
	case S_PREPARE:
		if (!s) return -EBADFD;
		running = false;
		/* one that failed to open is tried again at each prepare */
		if (!pcm && (r = output()) < 0) return r;
		snd_pcm_drop(pcm);
		if ((r = snd_pcm_prepare(pcm)) < 0 && (r = output()) < 0) return r;     /* a DAC that was pulled out */
		given = 0;
		s->written = s->played = 0;
		S_STORE((uint32_t *)&s->xrun, 0u);
		return 0;
	case S_START:
		if (!pcm || !s) return -EBADFD;
		running = true;
		waited = 0;
		turn();
		return 0;
	case S_STOP:
		running = false;
		if (pcm) snd_pcm_drop(pcm);
		return 0;
	case S_DRAIN:
		if (!pcm || !s) return -EBADFD;
		running = true;
		for (i = 0; i < 1000 && running && s->played != s->written; i++) { turn(); usleep(5000); }
		running = false;
		snd_pcm_drop(pcm);
		return 0;
	default: return -EINVAL;
	}
}

int main(void)
{
	pid_t pid = fork();

	/* the port waits for the first of these; see tools/gl32/server.c */
	if (pid != 0) return pid < 0;
	prctl(PR_SET_NAME, "chaos-snd32");
	/* Closing a port asks its whole group to end (SIGTERM), this included. A
	 * port that saves on the way out still has to draw and play while it does,
	 * so this ends when the port does, by its socket, and not before (the
	 * separate review, 2026-12-24). What outstays that is killed outright. */
	signal(SIGTERM, SIG_IGN);
	signal(SIGINT, SIG_IGN);
	signal(SIGHUP, SIG_IGN);
	for (;;) {
		struct pollfd p = { 3, POLLIN, 0 };
		int ms = -1, fd = -1;

		if (running) {
			/* twice a period, and no less than each 2 ms */
			ms = (int)(set.period * 500u / set.rate);
			if (ms < 2) ms = 2;
			if (ms > 20) ms = 20;
			/* sooner while it waits to start, or with little left */
			if (snd_pcm_state(pcm) == SND_PCM_STATE_PREPARED) ms = 2;
			else if ((given - s->played) * 500u / set.rate < (unsigned)ms) ms = (int)((given - s->played) * 500u / set.rate) + 1;
		}
		if (poll(&p, 1, ms) > 0) {
			struct ask a = { 0 };
			struct iovec io = { &a, sizeof a };
			struct msghdr m = { 0 };
			union { struct cmsghdr h; char b[CMSG_SPACE(sizeof(int))]; } u;
			ssize_t n;

			m.msg_iov = &io;
			m.msg_iovlen = 1;
			m.msg_control = u.b;
			m.msg_controllen = sizeof u.b;
			n = recvmsg(3, &m, MSG_CMSG_CLOEXEC);
			if (n == 0) break;              /* the port closed it, or ended */
			if (n < 0) { if (errno == EINTR) continue; break; }
			if (CMSG_FIRSTHDR(&m)) memcpy(&fd, CMSG_DATA(CMSG_FIRSTHDR(&m)), sizeof fd);
			answer(a.n, a.version == SND32_VERSION ? command(&a, fd) : -EPROTO);
			if (fd >= 0) close(fd);
		}
		turn();
	}
	if (pcm) snd_pcm_close(pcm);
	return 0;
}

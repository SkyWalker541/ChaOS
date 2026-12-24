/* SPDX-License-Identifier: GPL-3.0-or-later */
/* As an additional permission under section 7 of the GNU GPL version 3, you
 * may load or link this file with a game or other program under any license,
 * and share the result, without that program having to be under the GPL. This
 * file itself stays under the GPL. */
/* ChaOS: the 32-bit side of snd32 (snd32.h): ALSA's device for a 32-bit port,
 * as an ioplug. Named in /usr/share/alsa32/alsa.conf. */
#define _GNU_SOURCE
#define PIC 1
#include "snd32.h"

#include <alsa/asoundlib.h>
#include <alsa/pcm_external.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <stdbool.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#ifndef SND32_PLAYER
#define SND32_PLAYER "/usr/lib/chaos-ports/snd32"
#endif

extern char **environ;

struct dev { snd_pcm_ioplug_t io; int sock; uint32_t asked; struct snd32 *s; size_t size; };

static int player(void)
{
	int s[2], st;
	pid_t pid;
	posix_spawn_file_actions_t fa;
	const char *path = getenv("CHAOS_SND32_PLAYER");
	char *argv[] = { (char *)(path ? path : SND32_PLAYER), NULL }, **env, **e;
	size_t n = 0, k = 0;

	if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, s) != 0) return -errno;
	for (e = environ; *e; e++) n++;
	if (!(env = calloc(n + 1, sizeof *env))) { close(s[0]); close(s[1]); return -ENOMEM; }
	/* as this program's, less the libraries that are this program's kind */
	for (e = environ; *e; e++)
		if (strncmp(*e, "LD_PRELOAD=", 11) && strncmp(*e, "LD_LIBRARY_PATH=", 16)) env[k++] = *e;
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, s[1], 3);
	st = posix_spawn(&pid, argv[0], &fa, NULL, argv, env);
	posix_spawn_file_actions_destroy(&fa);
	free(env);
	close(s[1]);
	if (st != 0) { fprintf(stderr, "chaos-snd32: %s: %s\n", argv[0], strerror(st)); close(s[0]); return -st; }
	while (waitpid(pid, &st, 0) < 0 && errno == EINTR) { }
	return s[0];
}

/* A command, with a file to share if fd isn't -1; its answer, 0 or -errno */
static int ask(struct dev *d, uint32_t op, int fd, int wait_ms)
{
	struct ask a = { SND32_VERSION, ++d->asked, op, d->io.rate, d->io.channels, (uint32_t)d->io.period_size, (uint32_t)d->io.buffer_size };
	struct iovec io = { &a, sizeof a };
	struct msghdr m = { 0 };
	union { struct cmsghdr h; char b[CMSG_SPACE(sizeof(int))]; } u;
	struct pollfd p = { d->sock, POLLIN, 0 };
	struct answer r;
	ssize_t n;

	m.msg_iov = &io;
	m.msg_iovlen = 1;
	if (fd >= 0) {
		memset(&u, 0, sizeof u);
		m.msg_control = u.b;
		m.msg_controllen = sizeof u.b;
		u.h.cmsg_level = SOL_SOCKET;
		u.h.cmsg_type = SCM_RIGHTS;
		u.h.cmsg_len = CMSG_LEN(sizeof(int));
		memcpy(CMSG_DATA(&u.h), &fd, sizeof fd);
	}
	if (sendmsg(d->sock, &m, MSG_NOSIGNAL) < 0) return -ENODEV;
	/* a tick (a byte), or an answer given up on before, may be in the way */
	for (;;) {
		int k = poll(&p, 1, wait_ms);

		if (k < 0 && errno == EINTR) continue;
		if (k <= 0) return -EIO;
		n = recv(d->sock, &r, sizeof r, 0);
		if (n == (ssize_t)sizeof r && r.n == a.n) return r.r;
		if (n == 0 || (n < 0 && errno != EINTR)) return -ENODEV;
	}
}

static int cb_start(snd_pcm_ioplug_t *io) { return ask(io->private_data, S_START, -1, 2000); }
static int cb_stop(snd_pcm_ioplug_t *io) { return ask(io->private_data, S_STOP, -1, 2000); }
static int cb_drain(snd_pcm_ioplug_t *io) { return ask(io->private_data, S_DRAIN, -1, 6000); }

static int cb_prepare(snd_pcm_ioplug_t *io)
{
	struct dev *d = io->private_data;

	if (!d->s) return -EBADFD;
	/* the player stops first, then both counts start over */
	return ask(d, S_PREPARE, -1, 5000);
}

static snd_pcm_sframes_t cb_pointer(snd_pcm_ioplug_t *io)
{
	struct dev *d = io->private_data;

	if (!d->s) return 0;
	if (S_LOAD((uint32_t *)&d->s->xrun)) return -EPIPE;
	return (snd_pcm_sframes_t)(S_LOAD(&d->s->played) % io->buffer_size);
}

static snd_pcm_sframes_t cb_transfer(snd_pcm_ioplug_t *io, const snd_pcm_channel_area_t *ar, snd_pcm_uframes_t offset,
                                     snd_pcm_uframes_t size)
{
	struct dev *d = io->private_data;
	uint32_t w = d->s->written, at = (uint32_t)(w % io->buffer_size), n = (uint32_t)size, k;
	const char *p = (const char *)ar[0].addr + (ar[0].first + ar[0].step * offset) / 8;
	size_t fb = io->channels * 2;

	k = (uint32_t)io->buffer_size - at;
	if (k > n) k = n;
	memcpy((char *)d->s->ring + at * fb, p, k * fb);
	if (n > k) memcpy(d->s->ring, p + k * fb, (n - k) * fb);
	S_STORE(&d->s->written, w + n);
	return (snd_pcm_sframes_t)size;
}

static int cb_hw_params(snd_pcm_ioplug_t *io, snd_pcm_hw_params_t *hw)
{
	struct dev *d = io->private_data;
	size_t size = S_SIZE(io->buffer_size, io->channels);
	int fd, r;

	(void)hw;
	fd = (int)syscall(SYS_memfd_create, "chaos-snd32", 1u);
	if (fd < 0 || ftruncate(fd, (off_t)size) != 0) { r = -errno; if (fd >= 0) close(fd); return r; }
	if (d->s) munmap(d->s, d->size);
	d->s = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (d->s == MAP_FAILED) { d->s = NULL; close(fd); return -ENOMEM; }
	d->size = size;
	r = ask(d, S_SET, fd, 10000);   /* it opens the output: a headset may take a moment */
	close(fd);
	return r;
}

/* The player sends a byte whenever more has been heard */
static int cb_revents(snd_pcm_ioplug_t *io, struct pollfd *p, unsigned int n, unsigned short *revents)
{
	struct dev *d = io->private_data;
	char b[16];     /* a tick, or a late answer: neither is wanted here */
	bool room;

	if (n != 1) return -EINVAL;
	while (recv(d->sock, b, sizeof b, MSG_DONTWAIT) > 0) { }
	room = !d->s || S_LOAD((uint32_t *)&d->s->xrun) ||
	       (uint32_t)io->buffer_size - (d->s->written - S_LOAD(&d->s->played)) >= io->period_size;
	*revents = p->revents & (POLLHUP | POLLERR) ? POLLERR : room ? POLLOUT : 0;
	return 0;
}

static int cb_close(snd_pcm_ioplug_t *io)
{
	struct dev *d = io->private_data;

	if (d->s) munmap(d->s, d->size);
	close(d->sock);
	free(d);
	return 0;
}

static const snd_pcm_ioplug_callback_t cb = {
	.start = cb_start, .stop = cb_stop, .pointer = cb_pointer, .transfer = cb_transfer, .prepare = cb_prepare,
	.drain = cb_drain, .hw_params = cb_hw_params, .poll_revents = cb_revents, .close = cb_close,
};

SND_PCM_PLUGIN_DEFINE_FUNC(chaos32)
{
	/* mapped too: what ALSA's converters in front of this ask for */
	static const unsigned int access[] = { SND_PCM_ACCESS_MMAP_INTERLEAVED, SND_PCM_ACCESS_RW_INTERLEAVED };
	static const unsigned int format[] = { SND_PCM_FORMAT_S16_LE };
	struct dev *d;
	int r;

	(void)root;
	(void)conf;
	if (stream != SND_PCM_STREAM_PLAYBACK) return -ENODEV;
	if (!(d = calloc(1, sizeof *d))) return -ENOMEM;
	if ((r = player()) < 0) { free(d); return r; }
	d->sock = r;
	d->io.version = SND_PCM_IOPLUG_VERSION;
	d->io.name = "ChaOS's sound, for a 32-bit port";
	d->io.callback = &cb;
	d->io.private_data = d;
	d->io.poll_fd = d->sock;
	d->io.poll_events = POLLIN;
	d->io.mmap_rw = 0;
	if ((r = snd_pcm_ioplug_create(&d->io, name, stream, mode)) < 0) { close(d->sock); free(d); return r; }
	/* 48 kHz stereo, what the mixer behind has; `plug` in front makes it of
	 * anything else. And no less than 60 ms of buffer: the mixer takes 1024
	 * frames at a time (21 ms), and a port with room for one of those ran
	 * dry over and over. A 64-bit port is never given so little either: ALSA
	 * gives it the mixer's own 85 ms. */
	if ((r = snd_pcm_ioplug_set_param_list(&d->io, SND_PCM_IOPLUG_HW_ACCESS, 2, access)) < 0 ||
	    (r = snd_pcm_ioplug_set_param_list(&d->io, SND_PCM_IOPLUG_HW_FORMAT, 1, format)) < 0 ||
	    (r = snd_pcm_ioplug_set_param_minmax(&d->io, SND_PCM_IOPLUG_HW_CHANNELS, 2, 2)) < 0 ||
	    (r = snd_pcm_ioplug_set_param_minmax(&d->io, SND_PCM_IOPLUG_HW_RATE, 48000, 48000)) < 0 ||
	    (r = snd_pcm_ioplug_set_param_minmax(&d->io, SND_PCM_IOPLUG_HW_PERIOD_BYTES, 1024, 65536)) < 0 ||
	    (r = snd_pcm_ioplug_set_param_minmax(&d->io, SND_PCM_IOPLUG_HW_PERIODS, 2, 64)) < 0 ||
	    (r = snd_pcm_ioplug_set_param_minmax(&d->io, SND_PCM_IOPLUG_HW_BUFFER_BYTES, 2880 * 4, 262144)) < 0) {
		snd_pcm_ioplug_delete(&d->io);
		return r;
	}
	*pcmp = d->io.pcm;
	return 0;
}
SND_PCM_PLUGIN_SYMBOL(chaos32);

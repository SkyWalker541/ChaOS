/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: a port's sound that follows the Bluetooth headset (an ALSA plugin,
 * pcm type "chaosfollow", res/ports/sound.sh sets it up).
 *
 * A port picked its output when it started and kept it: one started on a
 * headset that then dropped played on into nothing, silent until quit (the
 * maintainer, 2026-12-04 and 2026-12-11: Gone Fishing's OpenAL gave up on
 * "No such device" after the ALSA helper started its stream over); one
 * started on the speaker stayed there when a headset connected. Games through
 * Diatom and Muse already move. Here the port's stream is this plugin's, and
 * this plugin's own stream inside is the headset's or the speaker's: when the
 * headset's fails as gone, the speaker's (the shared mixer) is opened in its
 * place, at the same format, and the port never knows; when the launcher's
 * reconnect loop names a headset again (/tmp/tortos_btsink, which it keeps up
 * during games as TortOS intends), it goes back, if `follow` says the player's
 * Audio Output allows it.
 *
 * How it keeps time: every frame the port writes is taken at once, written to
 * the stream inside, which blocks while that is full: so the port is paced by
 * the real device, whichever it is. Its hardware pointer is the frames taken,
 * so the port always sees room; its poll is always ready (a pipe's write end,
 * never written), and its delay is the inner stream's.
 *
 * Only while on the speaker with `follow`, and at most once a second, does it
 * read the sink file (tmpfs, a few bytes); a headset that fails to open is
 * tried again when the file changes, or every ten seconds. Nothing else runs:
 * no thread, no timer. It says what it does on stderr, the port's log, never
 * the headset's name, which holds its address. */
#define _GNU_SOURCE
#include <alsa/asoundlib.h>
#include <alsa/pcm_external.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define LATENCY_US 64000        /* the speaker's stream inside: about the mixer's own */
#define HEADSET_US 42667        /* the headset's: two of SDL's short periods on one
                                 * (sound.sh's CHAOS_ALSA_PERIOD_MS), as it had */
#define LOOK_MS    1000         /* the sink file, at most this often */
#define RETRY_MS   10000        /* a headset that didn't open, the same again */

typedef struct {
	snd_pcm_ioplug_t io;
	snd_pcm_t *in;               /* the stream inside, or NULL */
	bool on_headset;
	bool follow;                 /* go to a headset the sink file names */
	char headset[64];            /* the headset's PCM, "" for none */
	char speaker[64];            /* the speaker's: plug:mixer */
	char sinkfile[256];
	unsigned rate, channels;
	snd_pcm_uframes_t ptr;       /* frames taken, the port's hw pointer */
	int pfd[2];
	long long next_look;         /* ms, monotonic */
	long long retry_at;
	char tried[160];             /* the sink file as last tried */
	int said;
} follow_t;

static long long now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void say(follow_t *f, const char *what)
{
	if (f->said++ < 40) fprintf(stderr, "chaos-follow: %s\n", what);
}

/* A name ALSA will take for a headset's PCM: bt_ and letters, digits, _ */
static bool pcm_name_ok(const char *s)
{
	if (strncmp(s, "bt_", 3) || !s[3]) return false;
	for (; *s; s++)
		if (!((*s >= 'A' && *s <= 'Z') || (*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '_'))
			return false;
	return true;
}

static int open_inner(follow_t *f, const char *name, unsigned us, snd_pcm_t **out)
{
	snd_pcm_t *p;
	int r;

	*out = NULL;
	if ((r = snd_pcm_open(&p, name, SND_PCM_STREAM_PLAYBACK, 0)) < 0) return r;
	if ((r = snd_pcm_set_params(p, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, f->channels,
	                            f->rate, 1, us)) < 0) {
		snd_pcm_close(p);
		return r;
	}
	*out = p;
	return 0;
}

static void close_inner(follow_t *f)
{
	if (f->in) {
		snd_pcm_drop(f->in);
		snd_pcm_close(f->in);
	}
	f->in = NULL;
}

static int to_speaker(follow_t *f)
{
	int r;

	close_inner(f);
	f->on_headset = false;
	if ((r = open_inner(f, f->speaker, LATENCY_US, &f->in)) < 0) say(f, "the speaker didn't open: tried again");
	return r;
}

/* The headset named, in place of the speaker; false if it didn't open */
static bool to_headset(follow_t *f, const char *name)
{
	snd_pcm_t *p;

	if (open_inner(f, name, HEADSET_US, &p) < 0) return false;
	close_inner(f);
	f->in = p;
	f->on_headset = true;
	snprintf(f->headset, sizeof f->headset, "%s", name);
	return true;
}

/* The sink file as it is, "" for none */
static void sink_now(follow_t *f, char *buf, size_t n)
{
	ssize_t got = -1;
	int fd;

	if ((fd = open(f->sinkfile, O_RDONLY | O_CLOEXEC)) >= 0) {
		got = read(fd, buf, n - 1);
		close(fd);
	}
	buf[got > 0 ? got : 0] = '\0';
}

/* On the speaker with `follow`: a headset the sink file names, if one */
static void look(follow_t *f)
{
	char buf[160], name[64];
	long long t = now_ms();

	if (f->on_headset || !f->follow || t < f->next_look) return;
	f->next_look = t + LOOK_MS;
	sink_now(f, buf, sizeof buf);
	if (!buf[0]) { f->tried[0] = '\0'; return; }
	/* the same as tried, and not yet time to try it again */
	if (!strcmp(buf, f->tried) && t < f->retry_at) return;
	snprintf(f->tried, sizeof f->tried, "%s", buf);
	f->retry_at = t + RETRY_MS;
	snprintf(name, sizeof name, "%.*s", (int)strcspn(buf, "\n"), buf);
	if (!pcm_name_ok(name)) return;
	if (to_headset(f, name)) say(f, "a headset connected: the sound goes to it");
}

static int cb_start(snd_pcm_ioplug_t *io) { (void)io; return 0; }

static int cb_stop(snd_pcm_ioplug_t *io)
{
	follow_t *f = io->private_data;

	if (f->in) snd_pcm_drop(f->in);
	return 0;
}

static snd_pcm_sframes_t cb_pointer(snd_pcm_ioplug_t *io)
{
	follow_t *f = io->private_data;

	(void)io;
	return (snd_pcm_sframes_t)f->ptr;      /* BOUNDARY_WA: up to the boundary, reset at prepare */
}

/* Every frame given to the stream inside; a gone headset swapped for the
 * speaker on the way. Whatever can't be played is let go, never refused: a
 * port that sees an error here may give its sound up for good. */
static snd_pcm_sframes_t cb_transfer(snd_pcm_ioplug_t *io, const snd_pcm_channel_area_t *areas,
                                     snd_pcm_uframes_t offset, snd_pcm_uframes_t size)
{
	follow_t *f = io->private_data;
	const char *buf = (const char *)areas[0].addr + (areas[0].first + areas[0].step * offset) / 8;
	size_t fb = (size_t)f->channels * 2;
	snd_pcm_uframes_t left = size;
	int tries = 0;
	bool again = false;

	look(f);
	if (!f->in) to_speaker(f);
	while (left && f->in && tries < 4) {
		snd_pcm_sframes_t w = snd_pcm_writei(f->in, buf, left);

		if (w >= 0) { buf += (size_t)w * fb; left -= (snd_pcm_uframes_t)w; tries = 0; again = false; continue; }
		tries++;
		if (w == -EAGAIN) continue;
		/* ran dry: started again, once; failing again straight after, on
		 * the headset, it has gone (bluealsa answers an underrun first) */
		if ((w == -EPIPE || w == -ESTRPIPE) && !again) {
			again = true;
			if (snd_pcm_prepare(f->in) >= 0) continue;
		}
		if (f->on_headset) {
			/* gone: ENODEV, or any other the headset's stream won't come
			 * back from. The speaker in its place, at once. */
			say(f, "the headset went: the sound goes to the speaker");
			/* tried again when the reconnect loop writes it anew (a new
			 * link each connection), or in ten seconds: the file still
			 * naming the headset that just went would have it open, fail
			 * and fall back, every second */
			f->next_look = now_ms() + LOOK_MS;
			f->retry_at = now_ms() + RETRY_MS;
			sink_now(f, f->tried, sizeof f->tried);
			to_speaker(f);
			continue;
		}
		if (snd_pcm_recover(f->in, (int)w, 1) < 0) to_speaker(f);
	}
	f->ptr += size;
	return (snd_pcm_sframes_t)size;
}

static int cb_prepare(snd_pcm_ioplug_t *io)
{
	follow_t *f = io->private_data;

	f->ptr = 0;
	if (!f->in) {
		if (!(f->headset[0] && to_headset(f, f->headset))) {
			if (f->headset[0]) say(f, "the headset didn't open: the sound goes to the speaker");
			to_speaker(f);
		}
		return 0;
	}
	snd_pcm_drop(f->in);
	if (snd_pcm_prepare(f->in) < 0 && f->on_headset) {
		say(f, "the headset went: the sound goes to the speaker");
		to_speaker(f);
	}
	return 0;
}

static int cb_drain(snd_pcm_ioplug_t *io)
{
	follow_t *f = io->private_data;

	if (f->in) snd_pcm_drain(f->in);
	return 0;
}

static int cb_delay(snd_pcm_ioplug_t *io, snd_pcm_sframes_t *d)
{
	follow_t *f = io->private_data;

	if (!f->in || snd_pcm_delay(f->in, d) < 0) *d = 0;
	return 0;
}

static int cb_close(snd_pcm_ioplug_t *io)
{
	follow_t *f = io->private_data;

	close_inner(f);
	if (f->pfd[0] >= 0) close(f->pfd[0]);
	if (f->pfd[1] >= 0) close(f->pfd[1]);
	free(f);
	return 0;
}

static const snd_pcm_ioplug_callback_t callbacks = {
	.start = cb_start,
	.stop = cb_stop,
	.pointer = cb_pointer,
	.transfer = cb_transfer,
	.close = cb_close,
	.prepare = cb_prepare,
	.drain = cb_drain,
	.delay = cb_delay,
};

SND_PCM_PLUGIN_DEFINE_FUNC(chaosfollow)
{
	snd_config_iterator_t i, next;
	follow_t *f;
	long v;
	int err;
	/* mmap too: ALSA's rate converter, in a plug before this, writes so */
	unsigned int access[2] = { SND_PCM_ACCESS_RW_INTERLEAVED, SND_PCM_ACCESS_MMAP_INTERLEAVED },
	             format = SND_PCM_FORMAT_S16_LE;

	(void)root;
	if (stream != SND_PCM_STREAM_PLAYBACK) return -EINVAL;
	if (!(f = calloc(1, sizeof *f))) return -ENOMEM;
	f->pfd[0] = f->pfd[1] = -1;
	f->rate = 48000;
	f->channels = 2;
	snprintf(f->speaker, sizeof f->speaker, "plug:mixer");
	snprintf(f->sinkfile, sizeof f->sinkfile, "/tmp/tortos_btsink");
	snd_config_for_each(i, next, conf) {
		snd_config_t *n = snd_config_iterator_entry(i);
		const char *id, *s;

		if (snd_config_get_id(n, &id) < 0) continue;
		if (!strcmp(id, "comment") || !strcmp(id, "type") || !strcmp(id, "hint")) continue;
		if (!strcmp(id, "headset") || !strcmp(id, "speaker") || !strcmp(id, "sinkfile")) {
			if (snd_config_get_string(n, &s) < 0) { err = -EINVAL; goto bad; }
			if (!strcmp(id, "headset")) snprintf(f->headset, sizeof f->headset, "%s", pcm_name_ok(s) ? s : "");
			else if (!strcmp(id, "speaker")) snprintf(f->speaker, sizeof f->speaker, "%s", s);
			else snprintf(f->sinkfile, sizeof f->sinkfile, "%s", s);
			continue;
		}
		if (!strcmp(id, "rate") || !strcmp(id, "channels") || !strcmp(id, "follow")) {
			if (snd_config_get_integer(n, &v) < 0) { err = -EINVAL; goto bad; }
			if (!strcmp(id, "rate") && v >= 8000 && v <= 192000) f->rate = (unsigned)v;
			else if (!strcmp(id, "channels") && (v == 1 || v == 2)) f->channels = (unsigned)v;
			else if (!strcmp(id, "follow")) f->follow = v != 0;
			continue;
		}
		SNDERR("chaosfollow: unknown field %s", id);
		err = -EINVAL;
		goto bad;
	}
	if (pipe2(f->pfd, O_CLOEXEC | O_NONBLOCK) < 0) { err = -errno; goto bad; }
	f->io.version = SND_PCM_IOPLUG_VERSION;
	f->io.name = "ChaOS: a port's sound, following the headset";
	f->io.callback = &callbacks;
	f->io.private_data = f;
	f->io.poll_fd = f->pfd[1];           /* always writable: the port never waits on it */
	f->io.poll_events = POLLOUT;
	/* transfer called for a write and for an mmap commit alike; and the
	 * pointer counted on, not wrapped at the buffer: a whole buffer taken
	 * between two looks would otherwise read as nothing played */
	f->io.mmap_rw = 0;
	f->io.flags = SND_PCM_IOPLUG_FLAG_BOUNDARY_WA;
	if ((err = snd_pcm_ioplug_create(&f->io, name, stream, mode)) < 0) goto bad;
	if ((err = snd_pcm_ioplug_set_param_list(&f->io, SND_PCM_IOPLUG_HW_ACCESS, 2, access)) < 0 ||
	    (err = snd_pcm_ioplug_set_param_list(&f->io, SND_PCM_IOPLUG_HW_FORMAT, 1, &format)) < 0 ||
	    (err = snd_pcm_ioplug_set_param_minmax(&f->io, SND_PCM_IOPLUG_HW_CHANNELS, f->channels, f->channels)) < 0 ||
	    (err = snd_pcm_ioplug_set_param_minmax(&f->io, SND_PCM_IOPLUG_HW_RATE, f->rate, f->rate)) < 0 ||
	    (err = snd_pcm_ioplug_set_param_minmax(&f->io, SND_PCM_IOPLUG_HW_PERIOD_BYTES, 64, 256 * 1024)) < 0 ||
	    (err = snd_pcm_ioplug_set_param_minmax(&f->io, SND_PCM_IOPLUG_HW_PERIODS, 2, 64)) < 0 ||
	    (err = snd_pcm_ioplug_set_param_minmax(&f->io, SND_PCM_IOPLUG_HW_BUFFER_BYTES, 256, 1024 * 1024)) < 0) {
		snd_pcm_ioplug_delete(&f->io);
		return err;
	}
	*pcmp = f->io.pcm;
	return 0;
bad:
	if (f->pfd[0] >= 0) close(f->pfd[0]);
	if (f->pfd[1] >= 0) close(f->pfd[1]);
	free(f);
	return err;
}

SND_PCM_PLUGIN_SYMBOL(chaosfollow);

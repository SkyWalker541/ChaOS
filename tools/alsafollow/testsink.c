/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: a stand-in sound device for make check-portfollow (pcm type
 * "chaostestsink"): it plays in real time, counts the frames it is given in
 * <dir>/<id>.frames, and does what a Bluetooth headset does when it goes:
 * - gone_at N: after N frames, <dir>/<id>.gone appears, and from then on
 *   every write answers -ENODEV (bluealsa's "No such device"), and an open
 *   too, while that file is there;
 * - announce_at N with announce PATH and revive PATH: after N frames, the
 *   file `revive` is removed (the headset back) and PATH is written as the
 *   launcher's reconnect loop writes /tmp/tortos_btsink (line LINE, link 2,
 *   and format FORMAT on a third line when given);
 * - linkdir PATH: the kernel's folder for the headset's link
 *   (/sys/class/bluetooth/hci0:<link>), removed when it goes, made again
 *   when it is announced, as the kernel does;
 * - relink_at N: after N frames the link's folder alone comes back, its
 *   stream not yet up (the headset's gone file still there), as a link comes
 *   a second or two before its audio stream;
 * - only_rate N: it takes that rate alone, as bluealsa takes its stream's
 *   current one (another is a codec change, which dropped the headset).
 * Only for the check; it never ships. */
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
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
	snd_pcm_ioplug_t io;
	char id[32], dir[256], announce[256], revive[256], line[128], linkdir[256];
	long gone_at, announce_at, total, only_rate, relink_at;
	snd_pcm_uframes_t ptr;
	int pfd[2];
	struct timespec t0;          /* when it started playing */
	bool playing;
} sink_t;

/* Frames played since it started, in real time, as a device plays them */
static snd_pcm_uframes_t played(sink_t *s)
{
	struct timespec t;

	if (!s->playing) return 0;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (snd_pcm_uframes_t)(((double)(t.tv_sec - s->t0.tv_sec) + (t.tv_nsec - s->t0.tv_nsec) / 1e9) * s->io.rate);
}

static void path(sink_t *s, const char *ext, char *out, size_t n)
{
	snprintf(out, n, "%s/%s.%s", s->dir, s->id, ext);
}

static int exists(const char *p) { return access(p, F_OK) == 0; }

static void put(const char *p, const char *text)
{
	char tmp[300];
	FILE *f;

	snprintf(tmp, sizeof tmp, "%s.tmp", p);
	if ((f = fopen(tmp, "w"))) { fputs(text, f); fclose(f); rename(tmp, p); }
}

static int cb_start(snd_pcm_ioplug_t *io)
{
	sink_t *s = io->private_data;

	if (!s->playing) clock_gettime(CLOCK_MONOTONIC, &s->t0);
	s->playing = true;
	return 0;
}
static int cb_stop(snd_pcm_ioplug_t *io) { (void)io; return 0; }

static snd_pcm_sframes_t cb_pointer(snd_pcm_ioplug_t *io)
{
	sink_t *s = io->private_data;
	char g[300];

	snd_pcm_uframes_t p;

	path(s, "gone", g, sizeof g);
	if (exists(g)) return -ENODEV;
	/* what has played out, never more than was given: a device's pointer */
	p = played(s);
	if (p > io->appl_ptr) p = io->appl_ptr;
	return (snd_pcm_sframes_t)p;
}

static snd_pcm_sframes_t cb_transfer(snd_pcm_ioplug_t *io, const snd_pcm_channel_area_t *areas,
                                     snd_pcm_uframes_t offset, snd_pcm_uframes_t size)
{
	sink_t *s = io->private_data;
	char g[300], fr[300], n[32];
	struct timespec t;

	(void)areas; (void)offset;
	path(s, "gone", g, sizeof g);
	if (exists(g)) return -ENODEV;
	/* a device's buffer: a write waits for room while it is full, as a
	 * blocking write to one does; playing begins with the first frames */
	cb_start(io);
	t.tv_sec = 0;
	t.tv_nsec = 1000000;
	while (io->appl_ptr + size > played(s) + io->buffer_size) nanosleep(&t, NULL);
	s->total += (long)size;
	s->ptr += size;
	path(s, "frames", fr, sizeof fr);
	snprintf(n, sizeof n, "%ld\n", s->total);
	put(fr, n);
	if (s->gone_at >= 0 && s->total >= s->gone_at) {
		put(g, "gone\n");
		if (s->linkdir[0]) rmdir(s->linkdir);
		s->gone_at = -1;
	}
	if (s->relink_at >= 0 && s->total >= s->relink_at && s->linkdir[0]) { mkdir(s->linkdir, 0755); s->relink_at = -1; }
	if (s->announce_at >= 0 && s->total >= s->announce_at && s->announce[0]) {
		if (s->revive[0]) unlink(s->revive);
		if (s->linkdir[0]) mkdir(s->linkdir, 0755);
		put(s->announce, s->line);
		s->announce_at = -1;
	}
	return (snd_pcm_sframes_t)size;
}

static int cb_prepare(snd_pcm_ioplug_t *io)
{
	sink_t *s = io->private_data;

	s->ptr = 0;
	s->playing = false;
	return 0;
}

static int cb_close(snd_pcm_ioplug_t *io)
{
	sink_t *s = io->private_data;

	close(s->pfd[0]);
	close(s->pfd[1]);
	free(s);
	return 0;
}

static const snd_pcm_ioplug_callback_t callbacks = {
	.start = cb_start, .stop = cb_stop, .pointer = cb_pointer, .transfer = cb_transfer,
	.close = cb_close, .prepare = cb_prepare,
};

SND_PCM_PLUGIN_DEFINE_FUNC(chaostestsink)
{
	snd_config_iterator_t i, next;
	sink_t *s;
	char g[300];
	int err;
	/* mmap too: ALSA's rate converter, in a plug before this, writes so */
	unsigned int access[2] = { SND_PCM_ACCESS_RW_INTERLEAVED, SND_PCM_ACCESS_MMAP_INTERLEAVED },
	             format = SND_PCM_FORMAT_S16_LE;

	(void)root;
	if (!(s = calloc(1, sizeof *s))) return -ENOMEM;
	s->gone_at = s->announce_at = s->relink_at = -1;
	snprintf(s->line, sizeof s->line, "bt_TEST\n1\n");
	snd_config_for_each(i, next, conf) {
		snd_config_t *n = snd_config_iterator_entry(i);
		const char *id, *v;
		long l;

		if (snd_config_get_id(n, &id) < 0 || !strcmp(id, "type") || !strcmp(id, "comment")) continue;
		if (snd_config_get_string(n, &v) == 0) {
			if (!strcmp(id, "id")) snprintf(s->id, sizeof s->id, "%s", v);
			else if (!strcmp(id, "dir")) snprintf(s->dir, sizeof s->dir, "%s", v);
			else if (!strcmp(id, "announce")) snprintf(s->announce, sizeof s->announce, "%s", v);
			else if (!strcmp(id, "revive")) snprintf(s->revive, sizeof s->revive, "%s", v);
			else if (!strcmp(id, "linkdir")) snprintf(s->linkdir, sizeof s->linkdir, "%s", v);
			else if (!strcmp(id, "line")) snprintf(s->line, sizeof s->line, "%s\n2\n", v);
			else if (!strcmp(id, "format")) {
				size_t l = strlen(s->line);

				snprintf(s->line + l, sizeof s->line - l, "%s\n", v);
			}
		} else if (snd_config_get_integer(n, &l) == 0) {
			if (!strcmp(id, "gone_at")) s->gone_at = l;
			else if (!strcmp(id, "announce_at")) s->announce_at = l;
			else if (!strcmp(id, "only_rate")) s->only_rate = l;
			else if (!strcmp(id, "relink_at")) s->relink_at = l;
		}
	}
	path(s, "gone", g, sizeof g);
	if (exists(g)) { free(s); return -ENODEV; }    /* a headset gone doesn't open */
	if (pipe(s->pfd) < 0) { free(s); return -errno; }
	s->io.version = SND_PCM_IOPLUG_VERSION;
	s->io.name = "ChaOS check: a stand-in device";
	s->io.callback = &callbacks;
	s->io.private_data = s;
	s->io.poll_fd = s->pfd[1];
	s->io.poll_events = POLLOUT;
	s->io.mmap_rw = 0;
	s->io.flags = SND_PCM_IOPLUG_FLAG_BOUNDARY_WA;
	if ((err = snd_pcm_ioplug_create(&s->io, name, stream, mode)) < 0) { cb_close(&s->io); return err; }
	snd_pcm_ioplug_set_param_list(&s->io, SND_PCM_IOPLUG_HW_ACCESS, 2, access);
	snd_pcm_ioplug_set_param_list(&s->io, SND_PCM_IOPLUG_HW_FORMAT, 1, &format);
	snd_pcm_ioplug_set_param_minmax(&s->io, SND_PCM_IOPLUG_HW_CHANNELS, 1, 2);
	snd_pcm_ioplug_set_param_minmax(&s->io, SND_PCM_IOPLUG_HW_RATE, s->only_rate ? (unsigned)s->only_rate : 8000,
	                                s->only_rate ? (unsigned)s->only_rate : 192000);
	snd_pcm_ioplug_set_param_minmax(&s->io, SND_PCM_IOPLUG_HW_PERIOD_BYTES, 64, 256 * 1024);
	snd_pcm_ioplug_set_param_minmax(&s->io, SND_PCM_IOPLUG_HW_PERIODS, 2, 64);
	snd_pcm_ioplug_set_param_minmax(&s->io, SND_PCM_IOPLUG_HW_BUFFER_BYTES, 256, 1024 * 1024);
	*pcmp = s->io.pcm;
	return 0;
}

SND_PCM_PLUGIN_SYMBOL(chaostestsink);

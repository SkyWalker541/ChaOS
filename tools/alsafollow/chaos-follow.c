/* SPDX-License-Identifier: GPL-3.0-or-later */
/* As an additional permission under section 7 of the GNU GPL version 3, you
 * may load or link this file with a game or other program under any license,
 * and share the result, without that program having to be under the GPL. This
 * file itself stays under the GPL. */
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
 * the real device, whichever it is. Its hardware pointer is all that was
 * taken, so the port always sees room and its poll is always ready (a pipe's
 * write end, never written): it can neither wait on room that never comes
 * nor spin on a poll that says ready with too little room. A pointer held
 * back by what the inner stream holds did both: one period short at 44.1
 * kHz, the mixer, which starts only at its start threshold, was never fed
 * enough to start, and SDL at 44100 Hz with 512 samples was silent (the
 * second review, 2026-12-11). So the port's buffer is what it renders ahead
 * of the inner stream's, held to 2048 frames (Doukutsu-rs's cpal asks 100 ms,
 * and was heard behind); the inner stream starts at one period; its delay is
 * the port's.
 *
 * A headset is opened at its own format, channels and rate, through a plug
 * (sound.sh's chaos_headset): bluealsa takes any other rate as a change of the
 * headset's codec configuration, which dropped and reconnected it (2.8.1-
 * test2, the review). The start's from sound.sh (bluealsa-cli); a headset that
 * connects, from the sink file's third line (the reconnect loop's, from
 * bluealsa-aplay -l); none there, 48 kHz stereo, as Diatom and Muse open one.
 * A name ALSA's configuration doesn't define is never opened: ALSA would say
 * "Unknown PCM" and the name, which holds the headset's address, in the log.
 *
 * Only while on the speaker with `follow`, and at most once a second, does it
 * read the sink file (tmpfs, a few bytes) and look for the kernel's folder for
 * the headset's link (sysfs, /sys/class/bluetooth/hci0:<link>, the file's
 * second line). A headset is tried when the file is written anew, or when its
 * link comes back after it was seen gone: the link's number is the same each
 * connection (128, on the maintainer's Pro), so after a drop the file read as
 * before and the headset back was never tried again (2026-12-11); or when the
 * loop writes the file anew, as it does once the headset's stream is up, a
 * second or two after the link. Otherwise a headset that fails to open is
 * tried again in 10, 30 and 60 seconds, then not until one of those (the loop
 * writes it every 20 s or so while connected): each open is done in the
 * port's sound thread. Nothing else runs: no thread, no timer. It says what it does on
 * stderr, the port's log, never the headset's name.
 *
 * Quiet (ChaOS, 2026-12-16; `quiet_ms`, sound.sh sets it on the Brick Pro
 * only): on the speaker, a port that has written nothing but silence for that
 * long has the speaker's stream let go, and the port is paced by the clock as
 * with no device; its first frame that isn't silence opens it again. The
 * Pro's amp is powered whenever the codec plays, silence too, and turns the
 * board's noise into a squelch (TrimUI's firmware_brickpro issue 5): heard in
 * PortMaster's menus, as it loads and as a port loads, where a port holds its
 * stream open with nothing in it. Diatom lets its device go between games and
 * while paused for the same reason (diatom_port_audio_idle). A headset is
 * never let go: its link and codec aren't the amp. */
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

#define LATENCY_US 42667        /* the speaker's stream inside: two of the mixer's periods */
#define LATENCY_WIDE_US 64000   /* where that isn't taken */
#define HEADSET_US 42667        /* the headset's: two of SDL's short periods on one
                                 * (sound.sh's CHAOS_ALSA_PERIOD_MS), as it had */
#define OUTER_FRAMES 2048       /* the port's buffer, at most: what it can render ahead
                                 * on top of the inner stream's (Doukutsu-rs's
                                 * cpal asks 100 ms, and was heard behind) */
#define LOOK_MS    1000         /* the sink file, at most this often */
#define SPEAKER_MS 1000         /* a speaker that didn't open, at most this often */

static const int retry_s[] = { 10, 30, 60 };   /* then not until the file changes */

typedef struct {
	snd_pcm_ioplug_t io;
	snd_pcm_t *in;               /* the stream inside, or NULL */
	bool on_headset;
	bool follow;                 /* go to a headset the sink file names */
	bool tell;                   /* "goes to it", said at its first write */
	char headset[64];            /* the headset's PCM, "" for none */
	char hs_format[24];          /* and its own format, channels, rate */
	unsigned hs_channels, hs_rate;
	char speaker[64];            /* the speaker's: chaos_speaker */
	char via[64];                /* the plug a headset is opened through */
	char sinkfile[256];
	char btsys[128];             /* the kernel's Bluetooth folder: /sys/class/bluetooth */
	bool link_gone;              /* the link seen gone since the last try */
	bool rewrite_ok;             /* a rewrite of the file may start one more try */
	bool links_seen;             /* this kernel keeps a folder per link: one was seen */
	unsigned rate, channels;
	int pfd[2];
	long long next_look;         /* ms, monotonic */
	long long retry_at;
	long long speaker_at;
	int tries;                   /* of the file's content in `tried` */
	char tried[160];             /* the sink file as last tried, or gone from */
	long long tried_at;          /* and when it had been written then */
	int said;
	long long t0;                /* when it opened: its lines say the time since */
	unsigned quiet_ms;           /* let the speaker go after this much silence, 0 never */
	long long quiet_since;       /* when the silence began, 0 when sound plays */
	bool quiet;                  /* the speaker let go for it */
	int quiet_said;
} follow_t;

static long long now_ms(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (long long)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

static void say(follow_t *f, const char *what)
{
	long long t = now_ms() - f->t0;

	if (f->said++ < 40) fprintf(stderr, "chaos-follow: %lld.%lld s: %s\n", t / 1000, t % 1000 / 100, what);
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

static bool format_ok(const char *s)
{
	if (!*s || strlen(s) > 16) return false;
	for (; *s; s++)
		if (!((*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '_')) return false;
	return true;
}

/* Defined where ALSA reads: an undefined one would be named in the log */
static bool pcm_defined(const char *name)
{
	char key[96];
	snd_config_t *n;

	if (snd_config_update() < 0 || !snd_config) return false;
	snprintf(key, sizeof key, "pcm.%s", name);
	return snd_config_search(snd_config, key, &n) >= 0;
}

static int open_inner(follow_t *f, const char *name, unsigned us, snd_pcm_t **out)
{
	snd_pcm_t *p;
	int r;

	*out = NULL;
	if ((r = snd_pcm_open(&p, name, SND_PCM_STREAM_PLAYBACK, 0)) < 0) return r;
	if ((r = snd_pcm_set_params(p, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, f->channels,
	                            f->rate, 1, us)) < 0 &&
	    (us >= LATENCY_WIDE_US || (r = snd_pcm_set_params(p, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED,
	                                                     f->channels, f->rate, 1, LATENCY_WIDE_US)) < 0)) {
		snd_pcm_close(p);
		return r;
	}
	/* started at one period, not at the whole buffer (snd_pcm_set_params'):
	 * a port writing little at a time otherwise waits a buffer for sound */
	{
		snd_pcm_uframes_t buf = 0, per = 0;
		snd_pcm_sw_params_t *sw;

		snd_pcm_sw_params_alloca(&sw);
		if (snd_pcm_get_params(p, &buf, &per) == 0 && per && snd_pcm_sw_params_current(p, sw) == 0 &&
		    snd_pcm_sw_params_set_start_threshold(p, sw, per) == 0)
			snd_pcm_sw_params(p, sw);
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
	f->speaker_at = now_ms() + SPEAKER_MS;
	if ((r = open_inner(f, f->speaker, LATENCY_US, &f->in)) < 0) say(f, "the speaker didn't open: tried again");
	return r;
}

static void sink_now(follow_t *f, char *buf, size_t n, long long *written);
static bool link_up(follow_t *f, const char *buf);

/* The headset named, at its own format, in place of the speaker; false if
 * it isn't there or didn't open */
static bool to_headset(follow_t *f, const char *name, const char *fmt, unsigned ch, unsigned rate)
{
	char how[200];
	snd_pcm_t *p;

	if (!pcm_name_ok(name) || !pcm_defined(name)) return false;
	if (f->via[0] && pcm_defined(f->via))
		snprintf(how, sizeof how, "%s:PCM=%s,FORMAT=%s,CHANNELS=%u,RATE=%u", f->via, name, fmt, ch, rate);
	else
		snprintf(how, sizeof how, "%s", name);
	if (open_inner(f, how, HEADSET_US, &p) < 0) return false;
	close_inner(f);
	f->in = p;
	f->on_headset = true;
	snprintf(f->headset, sizeof f->headset, "%s", name);
	/* whether this kernel keeps a folder per link, learnt while it is up:
	 * at the drop it has gone already */
	{
		char buf[160];

		sink_now(f, buf, sizeof buf, NULL);
		if (buf[0]) link_up(f, buf);
	}
	return true;
}

/* The sink file as it is, "" for none, and when it was last written: the
 * reconnect loop writes it anew (a rename) as a headset's stream comes up,
 * the same words as before when the headset comes back on the same link */
static void sink_now(follow_t *f, char *buf, size_t n, long long *written)
{
	ssize_t got = -1;
	struct stat st;
	int fd;

	if (written) *written = 0;
	if ((fd = open(f->sinkfile, O_RDONLY | O_CLOEXEC)) >= 0) {
		got = read(fd, buf, n - 1);
		if (written && fstat(fd, &st) == 0)
			*written = (long long)st.st_mtim.tv_sec * 1000000000LL + st.st_mtim.tv_nsec + (long long)st.st_ino;
		close(fd);
	}
	buf[got > 0 ? got : 0] = '\0';
}

/* Whether the link the sink file's content names is up: its kernel folder
 * there (no number, or no such folders kept, and it can't be told: up) */
static bool link_up(follow_t *f, const char *buf)
{
	char link[16] = "", path[200];
	const char *l = strchr(buf, '\n');
	struct stat st;
	size_t n;

	if (l && (n = strspn(l + 1, "0123456789")) > 0 && n < sizeof link) snprintf(link, sizeof link, "%.*s", (int)n, l + 1);
	if (!link[0]) return true;
	snprintf(path, sizeof path, "%s/hci0:%s", f->btsys, link);
	if (stat(path, &st) == 0) { f->links_seen = true; return true; }
	/* none ever seen: a kernel that keeps none, and it can't be told */
	return !f->links_seen;
}

/* When the same content is tried next: 10, 30, 60 s, then not again */
static void back_off(follow_t *f, long long t)
{
	int n = (int)(sizeof retry_s / sizeof retry_s[0]);

	f->retry_at = f->tries < n ? t + retry_s[f->tries] * 1000LL : -1;
	f->tries++;
}

/* On the speaker with `follow`: a headset the sink file names, if one */
static void look(follow_t *f)
{
	char buf[160], name[64], fmt[24] = "S16_LE";
	long long written;
	const char *l2, *l3;
	unsigned ch = 2, rate = 48000, c, r;
	long long t = now_ms();

	if (f->on_headset || !f->follow || t < f->next_look) return;
	f->next_look = t + LOOK_MS;
	sink_now(f, buf, sizeof buf, &written);
	if (!buf[0]) { f->tried[0] = '\0'; f->tries = 0; f->link_gone = true; return; }
	if (!link_up(f, buf)) { f->link_gone = true; return; }   /* named, not connected: nothing to try */
	/* the same words: tried at once when the link is back, and once more
	 * when the loop writes them anew after that (the stream up a second or
	 * two after the link); the loop's rewrites every 20 s otherwise start
	 * none, only the backoff does (the second review) */
	if (!strcmp(buf, f->tried) && (f->link_gone || (written != f->tried_at && f->rewrite_ok))) {
		f->rewrite_ok = f->link_gone;
		f->tries = 0;
	} else if (!strcmp(buf, f->tried)) {
		f->tried_at = written;
		if (f->retry_at < 0 || t < f->retry_at) return;      /* not yet, or no more */
	} else {
		snprintf(f->tried, sizeof f->tried, "%s", buf);  /* new words: tried at once */
		f->tries = 0;
		f->rewrite_ok = true;
	}
	f->link_gone = false;
	f->tried_at = written;
	back_off(f, t);
	snprintf(name, sizeof name, "%.*s", (int)strcspn(buf, "\n"), buf);
	/* its format, channels and rate, the third line: "S16_LE 2 44100" */
	if ((l2 = strchr(buf, '\n')) && (l3 = strchr(l2 + 1, '\n'))) {
		char f3[24];

		if (sscanf(l3 + 1, "%23s %u %u", f3, &c, &r) == 3 && format_ok(f3) && (c == 1 || c == 2) &&
		    r >= 8000 && r <= 192000) {
			snprintf(fmt, sizeof fmt, "%s", f3);
			ch = c;
			rate = r;
		}
	}
	/* reached: its count starts again, so a stream that fails later waits
	 * 10, 30 and 60 s as said, not the second left over (the batch review) */
	if (to_headset(f, name, fmt, ch, rate)) { f->tell = true; f->tries = 0; }
}

/* Nothing to play to: the frames' time passed, as a null device takes them,
 * so the port neither spins nor stops */
static void as_null(follow_t *f, snd_pcm_uframes_t size)
{
	struct timespec ts;
	long long ns = (long long)size * 1000000000LL / (f->rate ? f->rate : 48000);

	ts.tv_sec = (time_t)(ns / 1000000000LL);
	ts.tv_nsec = (long)(ns % 1000000000LL);
	nanosleep(&ts, NULL);
}

static int cb_start(snd_pcm_ioplug_t *io) { (void)io; return 0; }

static int cb_stop(snd_pcm_ioplug_t *io)
{
	follow_t *f = io->private_data;

	if (f->in) snd_pcm_drop(f->in);
	return 0;
}

/* All that was taken (BOUNDARY_WA: up to the boundary, from ioplug's own
 * appl_ptr, which snd_pcm_reset and _forward move too) */
static snd_pcm_sframes_t cb_pointer(snd_pcm_ioplug_t *io)
{
	return (snd_pcm_sframes_t)io->appl_ptr;
}

/* Every frame given to the stream inside; a gone headset swapped for the
 * speaker on the way. Whatever can't be played is let go, never refused: a
 * port that sees an error here may give its sound up for good. */
/* Nothing but silence in these frames */
static bool silent(const char *buf, size_t bytes)
{
	size_t i;

	for (i = 0; i < bytes; i++) if (buf[i]) return false;
	return true;
}

/* Quiet: true when the frames are to pass as silence with the speaker let
 * go (see the top). Opens the speaker again at the first sound. */
static bool quiet_now(follow_t *f, const char *buf, size_t bytes)
{
	long long t;

	if (!f->quiet_ms || f->on_headset) { f->quiet = false; f->quiet_since = 0; return false; }
	t = now_ms();
	if (!silent(buf, bytes)) {
		f->quiet_since = 0;
		if (f->quiet) {
			f->quiet = false;
			f->speaker_at = 0;               /* opened below, now */
			if (f->quiet_said++ < 6) say(f, "sound again: the speaker opened");
		}
		return false;
	}
	if (f->quiet) return true;
	if (!f->quiet_since) f->quiet_since = t;
	if (f->in && t - f->quiet_since >= (long long)f->quiet_ms) {
		close_inner(f);
		f->quiet = true;
		if (f->quiet_said++ < 6) say(f, "quiet: the speaker let go");
		return true;
	}
	return false;
}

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
	if (quiet_now(f, buf, (size_t)size * fb)) { as_null(f, size); return (snd_pcm_sframes_t)size; }
	if (!f->in && now_ms() >= f->speaker_at) to_speaker(f);
	while (left && f->in && tries < 4) {
		snd_pcm_sframes_t w = snd_pcm_writei(f->in, buf, left);

		if (w > 0) {
			buf += (size_t)w * fb;
			left -= (snd_pcm_uframes_t)w;
			tries = 0;
			again = false;
			if (f->tell) { f->tell = false; say(f, "a headset connected: the sound goes to it"); }
			continue;
		}
		tries++;
		if (w == 0 || w == -EAGAIN) continue;
		/* ran dry: started again, once; failing again straight after, on
		 * the headset, it has gone (bluealsa answers an underrun first) */
		if ((w == -EPIPE || w == -ESTRPIPE) && !again) {
			again = true;
			if (snd_pcm_prepare(f->in) >= 0) continue;
		}
		if (f->on_headset) {
			/* gone: ENODEV, or any other the headset's stream won't come
			 * back from. The speaker in its place, at once; this headset
			 * tried again as the file changes, or later (look). */
			long long t = now_ms();

			say(f, f->tell ? "the headset didn't play: the sound goes to the speaker"
			               : "the headset went: the sound goes to the speaker");
			f->tell = false;
			f->next_look = t + LOOK_MS;
			sink_now(f, f->tried, sizeof f->tried, &f->tried_at);
			/* its link already down, as usual by now: seen gone, so
			 * its coming back is seen however soon */
			f->link_gone = f->tried[0] && !link_up(f, f->tried);
			if (f->tries == 0) back_off(f, t);
			to_speaker(f);
			continue;
		}
		if (snd_pcm_recover(f->in, (int)w, 1) < 0) { close_inner(f); f->speaker_at = now_ms() + SPEAKER_MS; }
	}
	if (left && !f->in) as_null(f, left);
	return (snd_pcm_sframes_t)size;
}

static int cb_prepare(snd_pcm_ioplug_t *io)
{
	follow_t *f = io->private_data;

	if (!f->in) {
		f->quiet = false;
		f->quiet_since = 0;
		if (!(f->headset[0] && to_headset(f, f->headset, f->hs_format, f->hs_channels, f->hs_rate))) {
			if (f->headset[0]) say(f, "the headset didn't open: the sound goes to the speaker");
			f->headset[0] = '\0';
			/* Quiet: the speaker opened at the port's first sound, not
			 * here. Opened at once, the kernel kept the Pro's speaker path
			 * (and its amp) powered for seconds after the quiet let it go:
			 * a squelch over every launch and load (the maintainer's Pro,
			 * 2.8.16-test: let go at 2.1 s, still heard). As Diatom opens
			 * its device at the first frame played (0.9.29). */
			if (f->quiet_ms && !f->quiet_said++) say(f, "quiet: the speaker opens at the first sound");
			if (f->quiet_ms) { f->quiet = true; return 0; }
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
	f->t0 = now_ms();
	f->rate = f->hs_rate = 48000;
	f->channels = f->hs_channels = 2;
	snprintf(f->hs_format, sizeof f->hs_format, "S16_LE");
	snprintf(f->speaker, sizeof f->speaker, "chaos_speaker");
	snprintf(f->via, sizeof f->via, "chaos_headset");
	snprintf(f->sinkfile, sizeof f->sinkfile, "/tmp/tortos_btsink");
	snprintf(f->btsys, sizeof f->btsys, "/sys/class/bluetooth");
	snd_config_for_each(i, next, conf) {
		snd_config_t *n = snd_config_iterator_entry(i);
		const char *id, *s;

		if (snd_config_get_id(n, &id) < 0) continue;
		if (!strcmp(id, "comment") || !strcmp(id, "type") || !strcmp(id, "hint")) continue;
		if (!strcmp(id, "headset") || !strcmp(id, "speaker") || !strcmp(id, "sinkfile") ||
		    !strcmp(id, "headset_format") || !strcmp(id, "via") || !strcmp(id, "btsys")) {
			if (snd_config_get_string(n, &s) < 0) { err = -EINVAL; goto bad; }
			if (!strcmp(id, "headset")) snprintf(f->headset, sizeof f->headset, "%s", pcm_name_ok(s) ? s : "");
			else if (!strcmp(id, "speaker")) snprintf(f->speaker, sizeof f->speaker, "%s", s);
			else if (!strcmp(id, "via")) snprintf(f->via, sizeof f->via, "%s", s);
			else if (!strcmp(id, "btsys")) snprintf(f->btsys, sizeof f->btsys, "%s", s);
			else if (!strcmp(id, "headset_format")) { if (format_ok(s)) snprintf(f->hs_format, sizeof f->hs_format, "%s", s); }
			else snprintf(f->sinkfile, sizeof f->sinkfile, "%s", s);
			continue;
		}
		if (!strcmp(id, "rate") || !strcmp(id, "channels") || !strcmp(id, "follow") ||
		    !strcmp(id, "headset_rate") || !strcmp(id, "headset_channels") || !strcmp(id, "quiet_ms")) {
			if (snd_config_get_integer(n, &v) < 0) { err = -EINVAL; goto bad; }
			if (!strcmp(id, "rate") && v >= 8000 && v <= 192000) f->rate = (unsigned)v;
			else if (!strcmp(id, "channels") && (v == 1 || v == 2)) f->channels = (unsigned)v;
			else if (!strcmp(id, "headset_rate") && v >= 8000 && v <= 192000) f->hs_rate = (unsigned)v;
			else if (!strcmp(id, "headset_channels") && (v == 1 || v == 2)) f->hs_channels = (unsigned)v;
			else if (!strcmp(id, "follow")) f->follow = v != 0;
			else if (!strcmp(id, "quiet_ms") && v >= 0 && v <= 60000) f->quiet_ms = (unsigned)v;
			continue;
		}
		/* left: a newer sound.sh's, with this older plugin (an update cut
		 * short), still plays (the second review). Not SNDERR: that is ALSA
		 * 1.2.15's alone, and an older libasound would refuse this at all */
		fprintf(stderr, "chaos-follow: a field it doesn't know, left\n");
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
	{
		unsigned fb = f->channels * 2;

		if ((err = snd_pcm_ioplug_set_param_list(&f->io, SND_PCM_IOPLUG_HW_ACCESS, 2, access)) < 0 ||
		    (err = snd_pcm_ioplug_set_param_list(&f->io, SND_PCM_IOPLUG_HW_FORMAT, 1, &format)) < 0 ||
		    (err = snd_pcm_ioplug_set_param_minmax(&f->io, SND_PCM_IOPLUG_HW_CHANNELS, f->channels, f->channels)) < 0 ||
		    (err = snd_pcm_ioplug_set_param_minmax(&f->io, SND_PCM_IOPLUG_HW_RATE, f->rate, f->rate)) < 0 ||
		    (err = snd_pcm_ioplug_set_param_minmax(&f->io, SND_PCM_IOPLUG_HW_PERIOD_BYTES, 64 * fb, OUTER_FRAMES / 2 * fb)) < 0 ||
		    (err = snd_pcm_ioplug_set_param_minmax(&f->io, SND_PCM_IOPLUG_HW_PERIODS, 2, 64)) < 0 ||
		    (err = snd_pcm_ioplug_set_param_minmax(&f->io, SND_PCM_IOPLUG_HW_BUFFER_BYTES, 128 * fb, OUTER_FRAMES * fb)) < 0) {
			snd_pcm_ioplug_delete(&f->io);
			return err;
		}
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

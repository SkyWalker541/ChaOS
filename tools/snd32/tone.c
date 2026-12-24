/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: for tools/armhf-check.sh. Plays SECONDS of a tone as a port does,
 * in floats, to ALSA's default, and says how long it took, how often it ran
 * dry and the most it was told it was ahead. GAP=1: it stops for 300 ms
 * half way, once. */
#define _GNU_SOURCE
#include <alsa/asoundlib.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

static double now(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
	int rate = argc > 1 ? atoi(argv[1]) : 48000, ch = argc > 2 ? atoi(argv[2]) : 2, r, dry = 0, k;
	bool gap = getenv("GAP") != NULL;
	long n = 0, total = (long)((argc > 3 ? atof(argv[3]) : 1) * rate);
	snd_pcm_uframes_t buffer, period, i;
	double t0, t1;
	snd_pcm_sframes_t w, d, most = 0;
	snd_pcm_t *p;
	float *f;

	if ((r = snd_pcm_open(&p, argc > 4 ? argv[4] : "default", SND_PCM_STREAM_PLAYBACK, 0)) < 0 ||
	    (r = snd_pcm_set_params(p, SND_PCM_FORMAT_FLOAT_LE, SND_PCM_ACCESS_RW_INTERLEAVED, (unsigned)ch, (unsigned)rate, 1, 60000)) < 0) {
		printf("%s\n", snd_strerror(r));
		return 1;
	}
	snd_pcm_get_params(p, &buffer, &period);
	f = malloc(period * (size_t)ch * sizeof *f);
	t0 = now();
	while (n < total) {
		for (i = 0; i < period; i++)
			for (k = 0; k < ch; k++) f[i * (size_t)ch + (size_t)k] = .5f * sinf((float)(n + (long)i) * 6.2831853f * 440.f / (float)rate);
		if (snd_pcm_wait(p, 1000) == 0) { printf("waited a second for room\n"); return 1; }
		w = snd_pcm_writei(p, f, period);
		if (w == -EPIPE) { dry++; snd_pcm_prepare(p); continue; }
		if (w < 0) { printf("%s\n", snd_strerror((int)w)); return 1; }
		n += w;
		if (snd_pcm_delay(p, &d) == 0 && d > most) most = d;
		if (gap && n > total / 2) { gap = false; usleep(300000); }
	}
	snd_pcm_drain(p);
	t1 = now();
	/* frames, tenths of a second it took, times dry, how far ahead at most */
	printf("%ld %d %d %ld\n", n, (int)((t1 - t0) * 10 + .5), dry, (long)most * 1000 / rate);
	snd_pcm_close(p);
	return 0;
}

/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: Muse's decoder (src/muse/dec.c) through FFmpeg 6.1.1, the version
 * the Brick's root has (Ubuntu 24.04's, here and in CI).
 *
 * What broke: until 2.8.3 Muse took 2 dB off every song so that loud masters
 * didn't clip in the drop to 16 bits, and played 2 dB quieter than games,
 * ports and PICO-8, which play at full scale (heard on a headset,
 * 2.8.2-test1). A limiter now holds only the peaks. This drives dec.c itself
 * with files made here:
 *   - a song below full scale plays at its own level, not 2 dB under it;
 *   - one peaking over full scale (as 55 of 69 real tracks did) has no
 *     sample clipped at full scale;
 *   - the length and the position are the file's, so the limiter's
 *     look-ahead neither cuts a song's end nor moves where it says it is;
 *   - and at another speed (atempo), the graph still builds and plays.
 *
 *   musedec-check WORKDIR
 */
#include "../src/muse/dec.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

static int fails;

#define CHECK(c, ...) do { if (!(c)) { fprintf(stderr, "musedec-check: " __VA_ARGS__); fputc('\n', stderr); fails++; } } while (0)

/* A 32-bit float WAV at 44.1 kHz stereo, as a loud master decodes: FFmpeg
 * keeps float past full scale, which is where the clipping came from. */
static void wav(const char *path, double secs, double amp)
{
	FILE *f = fopen(path, "wb");
	uint32_t n = (uint32_t)(secs * 44100), bytes = n * 8, u32;
	uint16_t u16;

	if (!f) { perror(path); exit(1); }
#define W32(v) (u32 = (v), fwrite(&u32, 4, 1, f))
#define W16(v) (u16 = (v), fwrite(&u16, 2, 1, f))
	fwrite("RIFF", 1, 4, f); W32(36 + bytes); fwrite("WAVEfmt ", 1, 8, f);
	W32(16); W16(3 /* float */); W16(2); W32(44100); W32(44100 * 8); W16(8); W16(32);
	fwrite("data", 1, 4, f); W32(bytes);
	/* a chord, so the peaks come and go as music's do */
	for (uint32_t i = 0; i < n; i++) {
		double t = i / 44100.0;
		float s = (float)(amp * (0.5 * sin(2 * M_PI * 220 * t) + 0.3 * sin(2 * M_PI * 331 * t) +
		                         0.2 * sin(2 * M_PI * 1203 * t)));
		fwrite(&s, 4, 1, f);
		fwrite(&s, 4, 1, f);
	}
	fclose(f);
}

/* A zip of one part, `name`, stored as it is: a read-along book's audio, as
 * Storyteller writes it (TortOS 2.3.0's 2407ea0: Muse plays a part where it
 * sits in its EPUB, through FFmpeg's subfile). The reader needs no more than
 * the zip's directory to say where the part is. */
static void stored_zip(const char *path, const char *name, const char *src)
{
	FILE *in = fopen(src, "rb"), *f = fopen(path, "wb");
	unsigned char *b;
	long n;
	uint32_t crc, u32, cd, cdn;
	uint16_t u16, nl = (uint16_t)strlen(name);

	if (!in || !f) { perror(path); exit(1); }
	fseek(in, 0, SEEK_END); n = ftell(in); rewind(in);
	if (!(b = malloc((size_t)n)) || fread(b, 1, (size_t)n, in) != (size_t)n) { perror(src); exit(1); }
	fclose(in);
	crc = (uint32_t)crc32(0, b, (uInt)n);
	W32(0x04034b50); W16(20); W16(0); W16(0); W16(0); W16(0);
	W32(crc); W32((uint32_t)n); W32((uint32_t)n); W16(nl); W16(0);
	fwrite(name, 1, nl, f); fwrite(b, 1, (size_t)n, f);
	cd = (uint32_t)ftell(f);
	W32(0x02014b50); W16(20); W16(20); W16(0); W16(0); W16(0); W16(0);
	W32(crc); W32((uint32_t)n); W32((uint32_t)n); W16(nl); W16(0); W16(0); W16(0); W16(0);
	W32(0); W32(0);
	fwrite(name, 1, nl, f);
	cdn = (uint32_t)ftell(f) - cd;            /* not u32: W32's own */
	W32(0x06054b50); W16(0); W16(0); W16(1); W16(1); W32(cdn); W32(cd); W16(0);
	fclose(f);
	free(b);
}

/* Silence, then a tone from exactly `at` seconds to the end of a `secs`
 * file: where its onset and its last sound land says whether the limiter's
 * look-ahead moved the song (latency=1). Without it a song started 240
 * frames late and lost its last 240, and the length and position read the
 * same (found in review). */
static void step(const char *path, double secs, double at)
{
	FILE *f = fopen(path, "wb");
	uint32_t n = (uint32_t)(secs * 44100), bytes = n * 8, u32, on = (uint32_t)(at * 44100);
	uint16_t u16;

	if (!f) { perror(path); exit(1); }
	fwrite("RIFF", 1, 4, f); W32(36 + bytes); fwrite("WAVEfmt ", 1, 8, f);
	W32(16); W16(3); W16(2); W32(44100); W32(44100 * 8); W16(8); W16(32);
	fwrite("data", 1, 4, f); W32(bytes);
	for (uint32_t i = 0; i < n; i++) {
		float s = i < on ? 0.f : (float)(0.5 * sin(2 * M_PI * 1000 * (i - on) / 44100.0));
		fwrite(&s, 4, 1, f);
		fwrite(&s, 4, 1, f);
	}
	fclose(f);
}

/* The first and last frames over a small level, at 48 kHz */
static void edges(const char *path, long *first, long *last)
{
	char err[256] = "";
	dec *d = dec_open(path, 0, 1.0, err, sizeof err);
	int16_t buf[4096 * 2];
	long at = 0;
	int n;

	*first = *last = -1;
	if (!d) { fprintf(stderr, "musedec-check: %s didn't open: %s\n", path, err); fails++; return; }
	while ((n = dec_read(d, buf, 4096)) > 0) {
		for (int i = 0; i < n; i++, at++)
			if (abs(buf[i * 2]) > 1000) {
				if (*first < 0) *first = at;
				*last = at;
			}
	}
	dec_close(d);
}

struct got { long frames, at_full; double rms_db, peak; double pos_end; };

static struct got play(const char *path, double speed)
{
	struct got g = { 0 };
	char err[256] = "";
	dec *d = dec_open(path, 0, speed, err, sizeof err);
	int16_t buf[4096 * 2];
	double sum = 0;
	int n;

	if (!d) { fprintf(stderr, "musedec-check: %s didn't open: %s\n", path, err); fails++; return g; }
	while ((n = dec_read(d, buf, 4096)) > 0) {
		for (int i = 0; i < n * 2; i++) {
			double v = buf[i] / 32768.0;
			sum += v * v;
			if (fabs(v) > g.peak) g.peak = fabs(v);
			if (buf[i] >= 32767 || buf[i] <= -32768) g.at_full++;
		}
		g.frames += n;
	}
	CHECK(n == 0, "%s: a decode error (%d)", path, n);
	g.pos_end = dec_pos(d);
	g.rms_db = g.frames ? 10 * log10(sum / (g.frames * 2.0)) : -999;
	dec_close(d);
	return g;
}

int main(int argc, char **argv)
{
	char quiet[512], hot[512], stp[512];
	long first, last;
	struct got q, h, s;
	/* the chord's own RMS at amplitude a: the three partials' powers */
	double chord_db = 10 * log10((0.25 + 0.09 + 0.04) / 2);

	if (argc != 2) { fprintf(stderr, "usage: musedec-check WORKDIR\n"); return 2; }
	snprintf(quiet, sizeof quiet, "%s/quiet.wav", argv[1]);
	snprintf(hot, sizeof hot, "%s/hot.wav", argv[1]);
	wav(quiet, 4.0, 0.5);   /* peaks about -6 dB */
	wav(hot, 4.0, 1.25);    /* peaks about +1.9 dB, past the worst real track */

	snprintf(stp, sizeof stp, "%s/step.wav", argv[1]);
	step(stp, 2.0, 1.0);

	/* the tone starts at 48000 and sounds to the last frame, 95999: give
	 * or take the resampler's few frames, nowhere near the look-ahead's 240 */
	edges(stp, &first, &last);
	CHECK(first >= 47990 && first <= 48020, "a sound at 1.000 s starts at frame %ld, not about 48000", first);
	CHECK(last >= 95980, "a song's last sound is at frame %ld, not at its end (95999)", last);

	q = play(quiet, 1.0);
	/* 4 s at 48 kHz, give or take the resampler's edge */
	CHECK(labs(q.frames - 192000) <= 64, "a 4 s song gave %ld frames, not 192000", q.frames);
	CHECK(fabs(q.pos_end - 4.0) < 0.01, "at the end of a 4 s song the position is %.3f s", q.pos_end);
	/* its own level: 2 dB under it is the old headroom back */
	CHECK(fabs(q.rms_db - (chord_db + 20 * log10(0.5))) < 0.3,
	      "a song below full scale plays at %.2f dB RMS, not its own %.2f dB",
	      q.rms_db, chord_db + 20 * log10(0.5));
	CHECK(q.at_full == 0, "a song below full scale has %ld samples at full scale", q.at_full);

	h = play(hot, 1.0);
	CHECK(labs(h.frames - 192000) <= 64, "a loud 4 s song gave %ld frames, not 192000", h.frames);
	CHECK(h.at_full == 0, "a song peaking over full scale has %ld samples clipped at full scale", h.at_full);
	CHECK(h.peak <= 0.98, "a song peaking over full scale peaks at %.4f, past the limiter's 0.977", h.peak);
	/* held no more than its peaks are over: this chord peaks over full
	 * scale on every cycle, so it is held throughout, by up to its 1.9 dB
	 * over and the 0.2 dB under full scale the limiter keeps */
	CHECK(h.rms_db > chord_db + 20 * log10(1.25) - 2.2,
	      "a loud song lost more than its peaks: %.2f dB RMS", h.rms_db);

	s = play(quiet, 1.25);
	CHECK(labs(s.frames - 153600) <= 512, "a 4 s song at 1.25x gave %ld frames, not about 153600", s.frames);
	CHECK(fabs(s.pos_end - 4.0) < 0.05, "at the end at 1.25x the position is %.3f s", s.pos_end);

	/* A read-along book's narration, played where it sits in its EPUB:
	 * the same song, the same length and level, from a path that runs
	 * through the book; a part the book hasn't got doesn't open */
	{
		char book[512], part[640], err[256] = "";
		struct got e;
		dec *d;

		snprintf(book, sizeof book, "%s/Read Along.epub", argv[1]);
		stored_zip(book, "OEBPS/Audio/00001-00001.wav", quiet);
		snprintf(part, sizeof part, "%s/OEBPS/Audio/00001-00001.wav", book);
		e = play(part, 1.0);
		CHECK(labs(e.frames - q.frames) <= 64, "a part in an EPUB gave %ld frames, not the song's %ld",
		      e.frames, q.frames);
		CHECK(fabs(e.rms_db - q.rms_db) < 0.05, "a part in an EPUB plays at %.2f dB, not the song's %.2f",
		      e.rms_db, q.rms_db);
		snprintf(part, sizeof part, "%s/OEBPS/Audio/00009-00001.wav", book);
		d = dec_open(part, 0, 1.0, err, sizeof err);
		CHECK(!d && err[0], "a part the EPUB hasn't got opened, or said nothing");
		if (d) dec_close(d);
	}

	if (fails) return 1;
	printf("ok: Muse plays at a song's own level, with no peak clipped, its length and position kept,\n"
	       "    and a read-along book's narration where it sits in its EPUB\n");
	return 0;
}

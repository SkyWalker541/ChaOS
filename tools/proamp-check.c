/* SPDX-License-Identifier: GPL-2.0 */
/* ChaOS: the Brick Pro's speaker amp gate (kernel patch 0060), run here on
 * the code the patch adds, with the kernel's few calls stood in for. The
 * squelch it fixes (2026-12-17): the amp followed the speaker path's power,
 * so it was on whenever a stream was open, silence included, and amplified
 * the board's noise. Cases: silence keeps it off; sound queued turns it on
 * before it plays, with its lead; sound queued past the buffer's end
 * (wrapping) is seen; a stream that doesn't fill silence is read only up to
 * its application pointer (old sound beyond it is not sound); the amp holds
 * through a gap shorter than amp_hold_ms and goes off after it; it goes off
 * at once when the stream stops; quiet samples under amp_level are silence;
 * amp_gate=0 is the old behaviour; a format it can't read counts as sound.
 *
 *   cc tools/proamp-check.c -o build-native/proamp-check  (with GATE_C, the
 *   gate's code cut from the patch by make check-proamp)
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint8_t u8; typedef uint32_t u32; typedef uint64_t u64;
typedef int16_t s16; typedef int32_t s32;
typedef unsigned long snd_pcm_uframes_t;
#define READ_ONCE(x) (x)
#define min(a, b) ((a) < (b) ? (a) : (b))
#define PAGE_SIZE 4096
#define scnprintf snprintf
#define module_param(a, b, c)
#define MODULE_PARM_DESC(a, b)
#define module_param_cb(a, b, c, d)
struct kernel_param { int x; };
struct kernel_param_ops { int (*get)(char *, const struct kernel_param *); };
typedef int spinlock_t;
#define spin_lock_irqsave(l, f) ((void)(l), (void)(f))
#define spin_unlock_irqrestore(l, f) ((void)(l), (void)(f))
struct timer_list { int armed; };
static unsigned long jiffies;
#define msecs_to_jiffies(ms) ((unsigned long)(ms) / 4)   /* HZ 250 */
#define time_after(a, b) ((long)((b) - (a)) < 0)
static void mod_timer(struct timer_list *t, unsigned long e) { (void)e; t->armed = 1; }
static void del_timer(struct timer_list *t) { t->armed = 0; }
enum { SNDRV_PCM_FORMAT_S16_LE = 2, SNDRV_PCM_FORMAT_S24_LE = 6 };
struct snd_pcm_mmap_status { snd_pcm_uframes_t hw_ptr; };
struct snd_pcm_mmap_control { snd_pcm_uframes_t appl_ptr; };
struct snd_pcm_runtime {
	int format; unsigned int channels, rate;
	snd_pcm_uframes_t buffer_size, period_size, silence_size, boundary;
	unsigned char *dma_area;
	struct snd_pcm_mmap_status *status; struct snd_pcm_mmap_control *control;
};
struct snd_pcm_substream { struct snd_pcm_runtime *runtime; };
struct codec_spk_config { int quiet; };
static int amp_on;   /* the pin, as the stand-in for sunxi_codec_spk_put sets it */
static void sunxi_codec_spk_put(struct codec_spk_config *c, int a, int b, int quiet)
{
	(void)a; (void)b;
	if (quiet >= 0) c->quiet = quiet;
	amp_on = !c->quiet;
}

#include GATE_C

static int fails;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL: %s\n", what); fails++; } } while (0)

static struct snd_pcm_mmap_status st;
static struct snd_pcm_mmap_control ctl;
static struct snd_pcm_runtime rt;
static struct snd_pcm_substream sub = { &rt };
static struct codec_spk_config spk;
static s16 buf[4096 * 2];

static void reset(bool dmix)
{
	memset(buf, 0, sizeof buf);
	rt = (struct snd_pcm_runtime){ SNDRV_PCM_FORMAT_S16_LE, 2, 48000, 4096, 1024,
		dmix ? 0x40000000ul : 0, 0x40000000ul, (unsigned char *)buf, &st, &ctl };
	st.hw_ptr = ctl.appl_ptr = 0;
	spk.quiet = 1; amp_on = 0;
	memset(&gate, 0, sizeof gate);
	gate.spk = &spk;
	amp_gate = true; amp_hold_ms = 300; amp_level = 8;
}
static void tick(int n) { while (n--) { jiffies += 3; gate_tick(0); } }
static void at(snd_pcm_uframes_t frame, s16 v) { buf[(frame % 4096) * 2] = v; }

int main(void)
{
	char stats[4096];

	/* silence: off */
	reset(true); gate_stream(&sub); tick(10);
	CHECK(!amp_on, "silence turned the amp on");

	/* sound queued 2000 frames ahead: on before it plays, its lead counted */
	at(2000, 3000); tick(1);
	CHECK(amp_on, "queued sound left the amp off");
	CHECK(gate.lead_last_ms == 41, "lead of sound 2000 frames ahead isn't 41 ms");

	/* it plays, then silence: held for amp_hold_ms, then off */
	st.hw_ptr = 2048; at(2000, 0); tick(20);   /* 60 ms */
	CHECK(amp_on, "the amp went off inside amp_hold_ms");
	tick(100);
	CHECK(!amp_on, "the amp stayed on after amp_hold_ms of silence");

	/* past the end of the buffer: wrapping */
	st.hw_ptr = 4096 * 5 + 3500; at(4096 * 6 + 300, -500); tick(1);
	CHECK(amp_on, "sound past the buffer's end wasn't seen");

	/* stop: off at once, and the stream isn't read after */
	gate_stream(NULL);
	CHECK(!amp_on, "the amp stayed on after the stream stopped");
	rt.dma_area = NULL; tick(5);   /* a read now would crash */
	CHECK(!amp_on && !gate.timer.armed, "the gate ran after the stream stopped");

	/* not dmix: what lies beyond the application pointer is old sound */
	reset(false); gate_stream(&sub);
	ctl.appl_ptr = 512; at(1000, 3000); tick(2);
	CHECK(!amp_on, "old sound past the application pointer turned the amp on");
	ctl.appl_ptr = 1500; tick(1);
	CHECK(amp_on, "written sound inside the application pointer was missed");

	/* under amp_level: silence */
	reset(true); gate_stream(&sub); at(10, 8); at(20, -8); tick(3);
	CHECK(!amp_on, "samples at amp_level turned the amp on");
	at(30, 9); tick(1);
	CHECK(amp_on, "a sample over amp_level was missed");

	/* no further than 100 ms ahead (800 frames at 8 kHz): a stream on
	 * hw:0,0 can have a 256 KB buffer, read with interrupts off (the
	 * review) */
	reset(true); rt.rate = 8000; gate_stream(&sub); at(1000, 3000); tick(2);
	CHECK(!amp_on, "sound more than 100 ms ahead was read");
	st.hw_ptr = 300; tick(1);
	CHECK(amp_on, "sound inside 100 ms was missed");

	/* the right channel too */
	reset(true); gate_stream(&sub); buf[100 * 2 + 1] = 400; tick(1);
	CHECK(amp_on, "sound in the right channel only was missed");

	/* amp_gate=0: on with the stream, as before */
	reset(true); amp_gate = false; gate_stream(&sub);
	CHECK(amp_on, "amp_gate=0 kept the amp off while a stream ran");
	gate_stream(NULL);
	CHECK(amp_on, "amp_gate=0 turned the amp off at stop (the path's power does that)");

	/* a format it can't read: on, as before */
	reset(true); rt.format = SNDRV_PCM_FORMAT_S24_LE; gate_stream(&sub);
	CHECK(amp_on, "an unread format kept the amp off");

	/* the stats line */
	amp_stats_get(stats, NULL);
	CHECK(!strncmp(stats, "starts 1 late", 13), "amp_stats doesn't count the start");

	if (fails) return 1;
	printf("ok: the Pro's speaker amp gate, 14 cases\n");
	return 0;
}

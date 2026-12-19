/* SPDX-License-Identifier: GPL-2.0 */
/* ChaOS: the Brick Pro's speaker trim (kernel patch 0060), run here on the
 * code the patch adds (TRIM_C, cut from the patch by make check-protrim),
 * with the codec's registers stood in for.
 *
 * What broke (2026-12-18): the trim moved the headphone stage's gain to the
 * DAC's own gain, DAC_VOL, as a boost, counting on the digital volume's cut
 * to leave room. The chip boosts before it cuts, so with the DAC's
 * compressor off loud music clipped inside it from step 22 of 28 down on the
 * Pro's speaker. The trim now cuts the digital volume less instead. Checked
 * for every digital volume and every headphone stage the mixer can set:
 * DAC_VOL is never above the device tree's, the digital volume register only
 * ever cuts as much or less than asked and never below 0, the loudness is
 * within half a dB of what was asked and never louder, and the trim is off
 * at the top of the volume. And: going from one setting to the next, the
 * register written first is the one that makes it quieter.
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef uint32_t u32;
#define module_param(a, b, c)
#define MODULE_PARM_DESC(a, b)
#define EXPORT_SYMBOL_GPL(x)
struct mutex { int held; };
static void mutex_lock(struct mutex *m) { m->held++; }
static void mutex_unlock(struct mutex *m) { m->held--; }

#define SUNXI_DAC_DPC      0x00
#define SUNXI_DAC_VOL_CTRL 0x04
#define SUNXI_DAC_REG      0x310
#define DVOL               12
#define HEADPHONE_GAIN     28

struct snd_soc_codec { int unused; };
struct sunxi_codec_info {
	u32 hp_user, dvol_user, dac_digital_vol;
	bool dac_up;
	struct mutex trim_lock;
};
static struct sunxi_codec_info info;
static struct snd_soc_codec the_codec;
static u32 reg_dpc, reg_vol, reg_dac;
/* each write's loudness, for the order */
static double louder_than_both;
static int writes;
static double was_db, want_db;

static struct sunxi_codec_info *snd_soc_codec_get_drvdata(struct snd_soc_codec *c) { (void)c; return &info; }
static u32 *reg(unsigned r) { return r == SUNXI_DAC_DPC ? &reg_dpc : r == SUNXI_DAC_VOL_CTRL ? &reg_vol : &reg_dac; }
static unsigned int snd_soc_read(struct snd_soc_codec *c, unsigned r) { (void)c; return *reg(r); }

/* the loudness the registers give, in dB below the top */
static double level_db(void)
{
	return -(double)((reg_dpc >> DVOL) & 0x3f) * 1.16 - (double)((reg_dac >> HEADPHONE_GAIN) & 7) * 6.0;
}

static void after_write(void)
{
	double now = level_db();
	double hi = was_db > want_db ? was_db : want_db;

	writes++;
	if (now > hi + 0.01) louder_than_both = now - hi;
}
static int snd_soc_update_bits(struct snd_soc_codec *c, unsigned r, u32 mask, u32 v)
{
	(void)c;
	*reg(r) = (*reg(r) & ~mask) | (v & mask);
	after_write();
	return 1;
}
static int snd_soc_write(struct snd_soc_codec *c, unsigned r, u32 v)
{
	(void)c;
	*reg(r) = v;
	return 0;
}

#include TRIM_C

static int bad;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); bad = 1; } } while (0)

int main(void)
{
	unsigned dvol, hp, d2;
	int cases = 0;

	info.dac_digital_vol = 0xA0A0;
	info.dac_up = true;
	for (hp = 0; hp <= 7; hp++)
		for (dvol = 0; dvol <= 63; dvol++) {
			double asked = -(double)dvol * 1.16 - (double)hp * 6.0, got;
			unsigned cut;

			info.hp_user = hp;
			info.dvol_user = dvol;
			reg_dpc = dvol << DVOL; reg_dac = hp << HEADPHONE_GAIN; reg_vol = 0;
			was_db = want_db = asked;
			sunxi_codec_trim_apply(&the_codec);
			cut = (reg_dpc >> DVOL) & 0x3f;
			got = level_db();
			cases++;
			CHECK(reg_vol == info.dac_digital_vol, "dvol %u hp %u: DAC_VOL %#x, not the tree's %#x (boosted)",
			      dvol, hp, reg_vol, info.dac_digital_vol);
			CHECK(cut <= dvol, "dvol %u hp %u: the digital volume cuts more than asked (%u)", dvol, hp, cut);
			CHECK(got <= asked + 0.01, "dvol %u hp %u: %.2f dB, louder than the %.2f asked", dvol, hp, got, asked);
			CHECK(got >= asked - 0.5, "dvol %u hp %u: %.2f dB, more than half a dB under %.2f", dvol, hp, got, asked);
			if (dvol < 6)
				CHECK(cut == dvol && ((reg_dac >> HEADPHONE_GAIN) & 7) == hp,
				      "dvol %u: trimmed at the top of the volume", dvol);
			CHECK(info.trim_lock.held == 0, "the lock held after");
		}
	/* every step to every other, as a volume press does: never louder than
	 * both ends at any write */
	info.hp_user = 0;
	for (dvol = 0; dvol <= 63; dvol++)
		for (d2 = 0; d2 <= 63; d2++) {
			info.dvol_user = dvol;
			reg_dpc = 0; reg_dac = 0;
			sunxi_codec_trim_apply(&the_codec);
			was_db = level_db();
			want_db = -(double)d2 * 1.16;
			louder_than_both = 0;
			info.dvol_user = d2;
			sunxi_codec_trim_apply(&the_codec);
			CHECK(louder_than_both == 0, "from %u to %u: %.2f dB louder than both for a moment",
			      dvol, d2, louder_than_both);
		}
	/* and the headphone stage moving with it, as apply_volume writes the
	 * two one after the other (the separate review) */
	{
		unsigned h1, h2;

		for (h1 = 0; h1 <= 7; h1++)
			for (h2 = 0; h2 <= 7; h2++)
				for (dvol = 0; dvol <= 63; dvol += 3) {
					info.hp_user = h1;
					info.dvol_user = dvol;
					reg_dpc = 0; reg_dac = 0;
					sunxi_codec_trim_apply(&the_codec);
					was_db = level_db();
					info.hp_user = h2;
					want_db = -(double)dvol * 1.16 - (double)h2 * 6.0;
					louder_than_both = 0;
					sunxi_codec_trim_apply(&the_codec);
					CHECK(louder_than_both == 0, "stage %u to %u at dvol %u: %.2f dB louder for a moment",
					      h1, h2, dvol, louder_than_both);
				}
	}
	if (bad) { printf("protrim: FAILED\n"); return 1; }
	printf("ok: the Pro's speaker trim never boosts, %d settings and every step between\n", cases);
	return 0;
}

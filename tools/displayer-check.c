/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: make check-displayer. The volume line over a port (src/displayer.h):
 * the layers it asks the display engine for, against what else is shown; and
 * no device's address in a log (src/logaddr.h). */
#include <stdio.h>
#include <string.h>

#include "../src/displayer.h"
#include "../src/logaddr.h"
#include "../src/logstamp.h"
#include <stdlib.h>
#include <unistd.h>

static int bad;
static void ck(bool ok, const char *what) { if (!ok) { printf("FAIL %s\n", what); bad++; } }

static void mask(const char *in, const char *want)
{
	char b[200];
	/* exactly as long as the text: nothing past the end is read */
	size_t n = strlen(in);

	memset(b, 'A', sizeof b);
	memcpy(b, in, n);
	logaddr_mask(b, n);
	if (memcmp(b, want, n)) { printf("FAIL mask: [%.*s], not [%s]\n", (int)n, b, want); bad++; }
}

int main(void)
{
	struct chaos_disp_layer all[DL_CHANNELS * DL_LAYERS], bar[DL_BAR];
	int fb, z, ch, v, i;

	/* wherever fb0's own layer is, the line is above it and in another channel */
	for (fb = 0; fb < DL_CHANNELS * DL_LAYERS; fb++) {
		memset(all, 0, sizeof all);
		all[fb].enable = true;
		all[fb].zorder = (unsigned char)(fb % 5);
		ch = dl_bar_channel(all, &z);
		ck(ch >= DL_VIDEO && ch < DL_CHANNELS && ch != fb / DL_LAYERS, "a channel of its own");
		ck(z == fb % 5 + 1, "just above what is shown");
	}
	memset(all, 0, sizeof all);
	ck(dl_bar_channel(all, &z) < 0, "nothing shown: no line");
	all[0].enable = all[9].enable = all[15].enable = true;
	ck(dl_bar_channel(all, &z) < 0, "no channel free: no line");
	all[15].enable = false;
	ck(dl_bar_channel(all, &z) == 3, "the free one");

	for (v = -1; v <= 21; v++) {
		int in = v < 0 ? 0 : v > 20 ? 20 : v;

		dl_bar(bar, 3, 1, 1024, v, 20, 0x3DD6FF, 6, 3);
		for (i = 0; i < DL_BAR; i++) {
			ck(bar[i].channel == 3 && bar[i].layer_id == (unsigned)i, "its own three layers");
			if (!bar[i].enable) continue;
			ck(bar[i].mode == 1 && bar[i].zorder == 1, "plain colour, above");
			ck(bar[i].screen_win.w >= 1 && bar[i].screen_win.w <= 1024 && bar[i].screen_win.y + (int)bar[i].screen_win.h <= 12, "on the screen");
			ck(bar[i].fb.crop.w >> 32 == bar[i].screen_win.w && bar[i].fb.crop.h >> 32 == bar[i].screen_win.h, "its own size: nothing to scale");
		}
		ck(bar[2].enable == (in > 0) && (!in || bar[2].screen_win.w == 1024u * (unsigned)in / 20), "as far as the level");
		ck(!in || bar[2].color == 0xFF3DD6FFu, "in its colour");
		ck(bar[0].color >> 24 == 0x80, "the band half black");
	}

	/* A popup (2026-12-26): only where the kernel's new form says what the
	 * old one did, field by field; and what is asked for then */
	{
		struct chaos_disp_layer one;
		struct chaos_disp_layer2 two, n;
		unsigned char *raw = (unsigned char *)&two;
		size_t at;
		int held = 0;

		memset(&one, 0, sizeof one);
		memset(&two, 0, sizeof two);
		one.enable = two.enable = true;
		one.channel = two.channel = 2; one.layer_id = two.layer_id = 1; one.zorder = two.zorder = 5;
		one.alpha_mode = two.alpha_mode = 1; one.alpha_value = two.alpha_value = 255;
		one.screen_win.w = two.screen_win.w = 1024; one.screen_win.h = two.screen_win.h = 768;
		one.fb.size[0].w = two.fb.size[0].w = 1024; one.fb.size[0].h = two.fb.size[0].h = 2304;
		one.fb.format = two.fb.format = 4; one.fb.color_space = two.fb.color_space = 0x104;
		one.fb.crop.w = two.fb.crop.w = 1024LL << 32; one.fb.crop.h = two.fb.crop.h = 768LL << 32;
		one.fb.crop.y = two.fb.crop.y = 768LL << 32;
		two.fb.fd = -911; two.fb.eotf = 4;
		ck(dl_same(&one, &two), "the same layer in both forms");
		for (at = 0; at < sizeof two; at++) {
			/* a bool holds nothing but 0 and 1 */
			if (at == offsetof(struct chaos_disp_layer2, enable) || at == offsetof(struct chaos_disp_layer2, trd_out) ||
			    at == offsetof(struct chaos_disp_layer2, fb.pre_multiply)) continue;
			raw[at] ^= 0x41;
			held += !dl_same(&one, &two);
			raw[at] ^= 0x41;
		}
		ck(held >= 80, "a layout that differs is refused");
		two.enable = false;
		ck(!dl_same(&one, &two), "or one not on");
		two.enable = true;
		memset(raw, 0, sizeof two); two.channel = 2; two.layer_id = 1;
		ck(!dl_same(&one, &two), "nothing read back is refused");

		two.fb.color_space = 0x104; two.fb.eotf = 4;
		dl_note(&n, &two, 3, 6, 1024, 768, 17, 1024, 420, 130);
		ck(n.enable && n.mode == 0 && n.channel == 3 && n.layer_id == DL_NOTE && DL_NOTE >= DL_BAR && n.zorder == 6, "its own layer, none of the line's");
		ck(n.screen_win.x == 302 && n.screen_win.y == 768 - 130 - 32 && n.screen_win.w == 420 && n.screen_win.h == 130, "where a game's is");
		ck(n.fb.crop.w >> 32 == 420 && n.fb.crop.h >> 32 == 130 && n.fb.size[0].w == 1024 && n.fb.size[0].h == 130, "its picture, at its own size");
		ck(n.fb.fd == 17 && n.fb.format == 0 && n.fb.color_space == 0x104 && !n.fb.fbd_en && !n.fb.metadata_flag && !n.fb.flags, "and nothing else asked");
	}

	mask("audio: bt_AA_BB_CC_DD_EE_0F volume", "audio: bt_XX_XX_XX_XX_XX_0F volume");
	mask("wlan0: associate with 01:23:45:67:89:ab (try 1)", "wlan0: associate with XX:XX:XX:XX:XX:ab (try 1)");
	mask("AA:BB:CC:DD:EE:FF", "XX:XX:XX:XX:XX:FF");
	mask("AA:BB:CC:DD:EE:FF 11:22:33:44:55:66", "XX:XX:XX:XX:XX:FF XX:XX:XX:XX:XX:66");
	mask("[14:29:10.574 +15.5s] 0x12:34:56", "[14:29:10.574 +15.5s] 0x12:34:56");
	mask("AA:BB:CC:DD:EE:F", "AA:BB:CC:DD:EE:F");
	mask("AA:BB_CC:DD:EE:FF", "AA:BB_CC:DD:EE:FF");
	mask("rgx.fw.22.102.54.38 00:11:22:33:44:55:66", "rgx.fw.22.102.54.38 XX:XX:XX:XX:XX:55:66");
	/* through the log's own stream, which libc hands one printf in pieces cut
	 * anywhere: 64 of these 600 came out whole before the pieces were joined */
	{
		char name[] = "/tmp/logaddr-check.XXXXXX", *got = calloc(1, 1 << 20);
		int fd = mkstemp(name), out = dup(1), err = dup(2), at;
		size_t n;

		dup2(fd, 1);
		dup2(fd, 2);
		logstamp_install();
		for (at = 0; at < 600; at++)
			fprintf(stderr, "%0*d %s%s end%d\n", at + 1, 0, "bt_", at & 1 ? "AB_BC_CD_DE_EF_F0" : "AB:BC:CD:DE:EF:F0", at);
		fprintf(stderr, "cafe:");
		fprintf(stderr, "12_34\n");
		dup2(out, 1);
		dup2(err, 2);
		n = (size_t)pread(fd, got, (1 << 20) - 1, 0);
		unlink(name);
		ck(n > 180000, "the lines are there");
		ck(!strstr(got, "BC") && !strstr(got, "AB_") && !strstr(got, "AB:"), "no address through the stream");
		for (at = 0; at < 600; at++) {
			char w[80];

			snprintf(w, sizeof w, at & 1 ? " bt_XX_XX_XX_XX_XX_F0 end%d\n" : " bt_XX:XX:XX:XX:XX:F0 end%d\n", at);
			ck(strstr(got, w) != NULL, "and nothing else of the line lost");
		}
		ck(strstr(got, "cafe:12_34\n") != NULL, "what only looked like one is whole");
		free(got);
	}
	printf("the volume line's layers, and addresses in logs: %s\n", bad ? "FAILED" : "ok");
	return bad != 0;
}

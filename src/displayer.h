/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the display engine's layers, as the Brick's kernel has them, and the
 * volume and brightness line drawn with them over a port.
 *
 * A port draws the screen itself, so nothing here can draw in its picture
 * without it being in on it, or wiped by its next frame. The display engine
 * puts layers one over another as it reads them for the panel. The line is
 * three layers of plain colour (LAYER_MODE_COLOR: no picture in memory at
 * all) in a channel of their own, above the port's: the port is never stopped
 * and never knows, and its own layer isn't touched (the maintainer asked,
 * 2026-12-26, for "without it causing issues"). The kernel's own test colours
 * (dev_disp.c, disp_colorbar) are made the same way.
 *
 * Only structs and sums here, for tools/displayer-check.c. */
#ifndef CHAOS_DISPLAYER_H
#define CHAOS_DISPLAYER_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

/* struct disp_layer_config of the vendor's sunxi_display2.h, laid out by
 * hand: the toolchain has no such header */
struct chaos_disp_layer {
	int mode;                        /* 0: a buffer; 1: one colour, `color` */
	unsigned char zorder, alpha_mode, alpha_value;   /* 0 the pixels', 1 one value for all */
	struct { int x, y; unsigned w, h; } screen_win;
	bool trd_out;
	int out_trd_mode;
	union {
		unsigned color;                  /* ARGB, for mode 1 */
		struct {
			unsigned long long addr[3];
			struct { unsigned w, h; } size[3];
			unsigned align[3];
			int format, color_space;
			unsigned trd_right_addr[3];
			bool pre_multiply;
			struct { long long x, y, w, h; } crop;
			int flags, scan;
		} fb;
	};
	unsigned id, pad;
	bool enable;
	unsigned channel, layer_id;
};
_Static_assert(sizeof(void *) != 8 || (sizeof(struct chaos_disp_layer) == 184 &&
               offsetof(struct chaos_disp_layer, fb) == 32 && offsetof(struct chaos_disp_layer, color) == 32 &&
               offsetof(struct chaos_disp_layer, fb.crop) == 120 &&
               offsetof(struct chaos_disp_layer, enable) == 168),
               "struct disp_layer_config as the kernel has it");

/* The A133's screen: four channels of four layers, the first two for video,
 * which take no see-through colour (de_feat.c, de_rtmx_set_lay_fcolor) */
enum { DL_CHANNELS = 4, DL_VIDEO = 2, DL_LAYERS = 4, DL_BAR = 3 };

/* A channel with nothing in it, above whatever is shown, from every layer as
 * read (`l`, a channel after another). -1: none free, no line. */
static inline int dl_bar_channel(const struct chaos_disp_layer l[DL_CHANNELS * DL_LAYERS], int *zorder)
{
	int ch, i, top = -1, free_ch = -1;

	for (i = 0; i < DL_CHANNELS * DL_LAYERS; i++)
		if (l[i].enable && l[i].zorder > top) top = l[i].zorder;
	if (top < 0 || top >= 254) return -1;    /* nothing is shown, or nothing can go over it */
	for (ch = DL_VIDEO; ch < DL_CHANNELS; ch++) {
		for (i = 0; i < DL_LAYERS && !l[ch * DL_LAYERS + i].enable; i++) ;
		if (i == DL_LAYERS) free_ch = ch;
	}
	*zorder = top + 1;
	return free_ch;
}

/* The line across the top, as plat_draw_osd has it: a half-black band, the
 * faint track in it, and `val` of `max` filled. `rgb`: its colour. */
static inline void dl_bar(struct chaos_disp_layer out[DL_BAR], int channel, int zorder, int width,
                          int val, int max, unsigned rgb, int line, int pad)
{
	int i, fill;

	if (max < 1) max = 1;
	if (val < 0) val = 0;
	if (val > max) val = max;
	fill = width * val / max;
	memset(out, 0, DL_BAR * sizeof *out);
	for (i = 0; i < DL_BAR; i++) {
		struct chaos_disp_layer *l = &out[i];

		l->channel = (unsigned)channel;
		l->layer_id = (unsigned)i;
		l->enable = i < 2 || fill > 0;
		if (!l->enable) continue;
		l->mode = 1;
		l->zorder = (unsigned char)zorder;
		l->alpha_value = 255;                        /* the colour's own alpha: mode 0 */
		l->screen_win.y = i ? pad : 0;
		l->screen_win.w = (unsigned)(i == 2 ? fill : width);
		l->screen_win.h = (unsigned)(i ? line : line + 2 * pad);
		l->fb.crop.w = (long long)l->screen_win.w << 32;   /* drawn at its own size */
		l->fb.crop.h = (long long)l->screen_win.h << 32;
		l->color = i == 0 ? 0x80000000u : i == 1 ? 0xFF3C3E48u : 0xFF000000u | rgb;
	}
}

#endif

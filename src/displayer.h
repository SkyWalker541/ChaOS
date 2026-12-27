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

/* struct disp_layer_config2, whose picture is a dma-buf the kernel maps for
 * the display engine itself (its address needn't be known, nor whether the
 * engine reads memory through the IOMMU). Only what a popup sets is named;
 * the rest, zero, is what the kernel's own frames have. */
struct chaos_disp_layer2 {
	int mode;
	unsigned char zorder, alpha_mode, alpha_value;
	struct { int x, y; unsigned w, h; } screen_win;
	bool trd_out;
	int out_trd_mode;
	struct {
		int fd;
		struct { unsigned w, h; } size[3];
		unsigned align[3];
		int format, color_space, trd_right_fd;
		bool pre_multiply;
		struct { long long x, y, w, h; } crop;
		int flags, scan, eotf, depth;
		unsigned fbd_en;
		int metadata_fd;
		unsigned metadata_size, metadata_flag;
	} fb;
	unsigned id;
	unsigned rest[12];               /* atw, transform, snr */
	unsigned pad;
	bool enable;
	unsigned channel, layer_id;
};
_Static_assert(sizeof(struct chaos_disp_layer2) == 224 &&
               offsetof(struct chaos_disp_layer2, fb) == 32 && offsetof(struct chaos_disp_layer2, fb.size) == 36 &&
               offsetof(struct chaos_disp_layer2, fb.format) == 72 && offsetof(struct chaos_disp_layer2, fb.pre_multiply) == 84 &&
               offsetof(struct chaos_disp_layer2, fb.crop) == 88 && offsetof(struct chaos_disp_layer2, fb.eotf) == 128 &&
               offsetof(struct chaos_disp_layer2, id) == 152 && offsetof(struct chaos_disp_layer2, enable) == 208 &&
               offsetof(struct chaos_disp_layer2, channel) == 212 && offsetof(struct chaos_disp_layer2, layer_id) == 216,
               "struct disp_layer_config2 as the kernel has it");

/* The A133's screen: four channels of four layers, the first two for video,
 * which take no see-through colour (de_feat.c, de_rtmx_set_lay_fcolor) */
enum { DL_CHANNELS = 4, DL_VIDEO = 2, DL_LAYERS = 4, DL_BAR = 3, DL_NOTE = 3 };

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

/* Is the kernel's layer in the new form (`two`, as it reads it back) the one it
 * gave in the old (`one`, known to be right: the line is drawn with it)? A
 * popup is only ever asked for where every field here agrees: a struct laid
 * out differently would be a wrong picture address in the kernel's hands. The
 * file of a layer set the old way is DL_NO_FD (disp_manager.c). */
#define DL_NO_FD (-911)
static inline bool dl_same(const struct chaos_disp_layer *one, const struct chaos_disp_layer2 *two)
{
	return one->enable && two->enable && one->mode == 0 && two->mode == 0 && two->fb.fd == DL_NO_FD &&
	       one->channel == two->channel && one->layer_id == two->layer_id &&
	       one->zorder == two->zorder && one->alpha_mode == two->alpha_mode && one->alpha_value == two->alpha_value &&
	       one->screen_win.x == two->screen_win.x && one->screen_win.y == two->screen_win.y &&
	       one->screen_win.w == two->screen_win.w && one->screen_win.h == two->screen_win.h && one->screen_win.w > 0 &&
	       one->fb.size[0].w == two->fb.size[0].w && one->fb.size[0].h == two->fb.size[0].h && one->fb.size[0].w > 0 &&
	       one->fb.format == two->fb.format && one->fb.color_space == two->fb.color_space &&
	       one->fb.crop.x == two->fb.crop.x && one->fb.crop.y == two->fb.crop.y &&
	       one->fb.crop.w == two->fb.crop.w && one->fb.crop.h == two->fb.crop.h && one->fb.crop.w > 0;
}

/* A popup, w x h of straight-alpha BGRA in dma-buf `fd` whose rows are `stride`
 * pixels: low in the middle of the panel, as plat_draw_osd puts it, on the
 * line's channel's last layer. The colours are read as fb0's own are (`like`). */
static inline void dl_note(struct chaos_disp_layer2 *out, const struct chaos_disp_layer2 *like, int channel, int zorder,
                           int width, int height, int fd, int stride, int w, int h)
{
	memset(out, 0, sizeof *out);
	out->channel = (unsigned)channel;
	out->layer_id = DL_NOTE;
	out->enable = true;
	out->zorder = (unsigned char)zorder;
	out->alpha_value = 255;                              /* the pixels' own alpha: mode 0 */
	out->screen_win.x = (width - w) / 2;
	out->screen_win.y = height - h - height / 24;
	out->screen_win.w = out->fb.size[0].w = (unsigned)w;
	out->screen_win.h = out->fb.size[0].h = (unsigned)h;
	out->fb.size[0].w = (unsigned)stride;
	out->fb.fd = fd;
	out->fb.format = 0;                                  /* ARGB_8888 */
	out->fb.color_space = like->fb.color_space;
	out->fb.eotf = like->fb.eotf;
	out->fb.crop.w = (long long)w << 32;
	out->fb.crop.h = (long long)h << 32;
}

#endif

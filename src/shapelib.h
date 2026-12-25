/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: what src/names.c uses of FreeType, HarfBuzz and FriBidi, declared
 * here: they are opened by name the first time a name needs them, so neither
 * the launcher's start nor its build asks for them. The structures are those
 * libraries' own as far as names.c reads them, frozen parts of their ABI, and
 * tools/names-check.c holds them to the real headers. */
#ifndef CHAOS_SHAPELIB_H
#define CHAOS_SHAPELIB_H
#include <stdint.h>

typedef struct { void *data; void *fin; } sl_generic;

typedef struct {
	unsigned int rows, width;
	int pitch;
	unsigned char *buffer;
	unsigned short num_grays;
	unsigned char pixel_mode, palette_mode;
	void *palette;
} sl_bitmap;
#define SL_PIXEL_GRAY 2

typedef struct {
	void *library, *face, *next;
	unsigned int glyph_index;
	sl_generic generic;
	long metrics[8];
	long linear_hori, linear_vert;
	long advance_x, advance_y;
	int format;
	sl_bitmap bitmap;
	int bitmap_left, bitmap_top;
} sl_slot;

typedef struct {
	long num_faces, face_index, face_flags, style_flags, num_glyphs;
	char *family_name, *style_name;
	int num_fixed_sizes;
	void *available_sizes;
	int num_charmaps;
	void *charmaps;
	sl_generic generic;
	long bbox[4];
	unsigned short units_per_em;
	short ascender, descender, height;
	short max_advance_width, max_advance_height;
	short underline_position, underline_thickness;
	sl_slot *glyph;
} sl_face;

#define SL_LOAD_NO_HINTING 0x2
#define SL_LOAD_RENDER     0x4

typedef struct { uint32_t codepoint, mask, cluster, var1, var2; } sl_info;
typedef struct { int32_t x_advance, y_advance, x_offset, y_offset; uint32_t var; } sl_pos;

#define SL_TAG(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))
#define SL_LTR 4
#define SL_RTL 5
/* hb_unicode_general_category_t's marks */
#define SL_GC_FORMAT 1
#define SL_GC_MC 10
#define SL_GC_ME 11
#define SL_GC_MN 12

/* X(library's own name, what it gives back, what it takes) */
#define SL_FT(X) \
	X(FT_Init_FreeType, int, (void **)) \
	X(FT_Done_FreeType, int, (void *)) \
	X(FT_New_Face, int, (void *, const char *, long, sl_face **)) \
	X(FT_Done_Face, int, (sl_face *)) \
	X(FT_Set_Pixel_Sizes, int, (sl_face *, unsigned, unsigned)) \
	X(FT_Get_Char_Index, unsigned, (sl_face *, unsigned long)) \
	X(FT_Load_Glyph, int, (sl_face *, unsigned, int32_t))
#define SL_HB(X) \
	X(hb_buffer_create, void *, (void)) \
	X(hb_buffer_destroy, void, (void *)) \
	X(hb_buffer_reset, void, (void *)) \
	X(hb_buffer_set_direction, void, (void *, int)) \
	X(hb_buffer_set_script, void, (void *, uint32_t)) \
	X(hb_buffer_set_language, void, (void *, const void *)) \
	X(hb_buffer_add_codepoints, void, (void *, const uint32_t *, int, unsigned, int)) \
	X(hb_buffer_get_glyph_infos, sl_info *, (void *, unsigned *)) \
	X(hb_buffer_get_glyph_positions, sl_pos *, (void *, unsigned *)) \
	X(hb_language_from_string, const void *, (const char *, int)) \
	X(hb_shape, void, (void *, void *, const void *, unsigned)) \
	X(hb_ft_font_create_referenced, void *, (sl_face *)) \
	X(hb_ft_font_changed, void, (void *)) \
	X(hb_font_destroy, void, (void *)) \
	X(hb_unicode_funcs_get_default, void *, (void)) \
	X(hb_unicode_script, uint32_t, (void *, uint32_t)) \
	X(hb_unicode_general_category, int, (void *, uint32_t)) \
	X(hb_unicode_compose, int, (void *, uint32_t, uint32_t, uint32_t *)) \
	X(hb_unicode_mirroring, uint32_t, (void *, uint32_t))
/* fribidi_get_par_embedding_levels: the older call, in every version */
#define SL_FB(X) \
	X(fribidi_get_bidi_types, void, (const uint32_t *, int, uint32_t *)) \
	X(fribidi_get_par_embedding_levels, int, (const uint32_t *, int, uint32_t *, signed char *))
#define SL_PAR_ON 0x00000040u   /* the direction of the first letter that has one */

#endif

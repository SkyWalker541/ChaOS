/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "names.h"
#include "han.h"
#include "shapelib.h"
#include "uniline.h"

#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FONTS "/usr/share/chaos/fonts"    /* the system's (tools/chaos-image.sh) */

/* The launcher's workers draw made-up cards while it draws the shelf */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

/* ---- the libraries -------------------------------------------------------- */

#define DECL(name, ret, args) static ret (*p_##name) args;
SL_FT(DECL)
SL_HB(DECL)
SL_FB(DECL)

static enum { NOT_TRIED, READY, MISSING } state;
static void *ft, *ufuncs, *buf;
static const void *lang;
static char dir[256];

static bool open_libs(void)
{
	void *h;

#define LOAD(name, ret, args) if (!(*(void **)&p_##name = dlsym(h, #name))) return false;
	if (!(h = dlopen("libfreetype.so.6", RTLD_NOW | RTLD_LOCAL))) return false;
	SL_FT(LOAD)
	if (!(h = dlopen("libharfbuzz.so.0", RTLD_NOW | RTLD_LOCAL))) return false;
	SL_HB(LOAD)
	if (!(h = dlopen("libfribidi.so.0", RTLD_NOW | RTLD_LOCAL))) return false;
	SL_FB(LOAD)
	return true;
}

static bool ready(void)
{
	Uint32 t0;
	const char *e;

	if (state != NOT_TRIED) return state == READY;
	state = MISSING;
	t0 = SDL_GetTicks();
	e = getenv("TORTOS_NAMES");
	snprintf(dir, sizeof dir, "%s", e ? e : FONTS);
	if (!open_libs()) {
		e = dlerror();
		fprintf(stderr, "names: only the menu's own letters: %s\n", e ? e : "a library is another version");
		return false;
	}
	if (p_FT_Init_FreeType(&ft) || !(buf = p_hb_buffer_create())) { ft = NULL; return false; }
	ufuncs = p_hb_unicode_funcs_get_default();
	lang = p_hb_language_from_string("en", -1);
	state = READY;
	fprintf(stderr, "names: letters the menu's font lacks from Noto Sans (%u ms)\n",
	        (unsigned)(SDL_GetTicks() - t0));
	return true;
}

/* ---- Noto's faces --------------------------------------------------------- */

#define T(a, b, c, d) SL_TAG(a, b, c, d)
#define HAN T('H', 'a', 'n', 'i')
/* A script and its file, by HarfBuzz's name for the script. Those with none
 * are tried for a sign no script owns. */
static struct note {
	const char *file;
	uint32_t script[3];
	int index;               /* which of a collection's */
	bool tried;
	sl_face *face;
	void *hb;
	int px;
} noto[] = {
	{ "NotoSans-Regular.ttf", { T('L','a','t','n'), T('G','r','e','k'), T('C','y','r','l') }, 0, 0, 0, 0, 0 },
	{ "NotoSansCJK-DemiLight.ttc", { HAN }, 0, 0, 0, 0, 0 },     /* Japan's */
	{ "NotoSansCJK-DemiLight.ttc", { 0 }, 1, 0, 0, 0, 0 },       /* Korea's */
	{ "NotoSansCJK-DemiLight.ttc", { 0 }, 2, 0, 0, 0, 0 },       /* China's */
	{ "NotoSansCJK-DemiLight.ttc", { 0 }, 3, 0, 0, 0, 0 },       /* Taiwan's */
#define N(f, ...) { "NotoSans" f "-Regular.ttf", { __VA_ARGS__ }, 0, 0, 0, 0, 0 }
	N("Symbols", 0), N("Symbols2", 0), N("Math", 0),
	N("Arabic", T('A','r','a','b')), N("Hebrew", T('H','e','b','r')),
	N("Armenian", T('A','r','m','n')), N("Georgian", T('G','e','o','r')),
	N("Thai", T('T','h','a','i')), N("Lao", T('L','a','o','o')),
	N("Khmer", T('K','h','m','r')), N("Myanmar", T('M','y','m','r')),
	N("Devanagari", T('D','e','v','a')), N("Bengali", T('B','e','n','g')),
	N("Gurmukhi", T('G','u','r','u')), N("Gujarati", T('G','u','j','r')),
	N("Oriya", T('O','r','y','a')), N("Tamil", T('T','a','m','l')),
	N("Telugu", T('T','e','l','u')), N("Kannada", T('K','n','d','a')),
	N("Malayalam", T('M','l','y','m')), N("Sinhala", T('S','i','n','h')),
	N("Ethiopic", T('E','t','h','i')), N("Mongolian", T('M','o','n','g')),
	N("Syriac", T('S','y','r','c')), N("Thaana", T('T','h','a','a')),
	N("NKo", T('N','k','o','o')), N("Cherokee", T('C','h','e','r')),
	N("CanadianAboriginal", T('C','a','n','s')), N("Tifinagh", T('T','f','n','g')),
	N("Yi", T('Y','i','i','i')), N("Javanese", T('J','a','v','a')),
	N("Balinese", T('B','a','l','i')), N("Sundanese", T('S','u','n','d')),
	N("Adlam", T('A','d','l','m')), N("Vai", T('V','a','i','i')),
	N("OlChiki", T('O','l','c','k')), N("MeeteiMayek", T('M','t','e','i')),
	{ "NotoSerifTibetan-Regular.ttf", { T('T','i','b','t') }, 0, 0, 0, 0, 0 },
#undef N
};
#define NOTO ((int)(sizeof noto / sizeof noto[0]))
enum { N_SANS, N_JP, N_KR, N_CN, N_TW, N_SYM, N_SYM2, N_MATH };

static sl_face *note_face(int k)
{
	struct note *n = &noto[k];
	char path[sizeof dir + 64];

	if (n->face || n->tried) return n->face;
	n->tried = true;
	snprintf(path, sizeof path, "%s/%s", dir, n->file);
	if (p_FT_New_Face(ft, path, n->index, &n->face)) {
		n->face = NULL;
		fprintf(stderr, "names: no %s\n", n->file);
	}
	return n->face;
}

static bool note_has(int k, uint32_t c)
{
	sl_face *f = note_face(k);
	return f && p_FT_Get_Char_Index(f, c);
}

static bool note_size(int k, int px)
{
	struct note *n = &noto[k];

	if (!note_face(k)) return false;
	if (n->px == px && n->hb) return true;
	if (p_FT_Set_Pixel_Sizes(n->face, 0, (unsigned)px)) return false;
	n->px = px;
	if (n->hb) p_hb_ft_font_changed(n->hb);
	else if (!(n->hb = p_hb_ft_font_create_referenced(n->face))) return false;
	return true;
}

/* ---- glyphs, drawn once --------------------------------------------------- */

#define GLYPHS 1024
#define GLYPH_BYTES (2 * 1024 * 1024)
typedef struct { unsigned gid; short k, px; short left, top; int w, h; unsigned char *a; bool used; } glyph;
static glyph *glyphs;
static int glyph_n;
static size_t glyph_bytes;

static void glyphs_drop(void)
{
	for (int i = 0; glyphs && i < GLYPHS; i++) free(glyphs[i].a);
	free(glyphs);
	glyphs = NULL;
	glyph_n = 0;
	glyph_bytes = 0;
}

/* The glyph's picture; the pointer is good until the next one asked for */
static const glyph *glyph_get(int k, int px, unsigned gid)
{
	unsigned h = (gid * 2654435761u ^ (unsigned)(k * 40503 + px * 7919)) % GLYPHS;
	const sl_bitmap *b;
	sl_slot *s;
	glyph *g;

	if (glyph_n > GLYPHS * 3 / 4 || glyph_bytes > GLYPH_BYTES) glyphs_drop();
	if (!glyphs && !(glyphs = calloc(GLYPHS, sizeof *glyphs))) return NULL;
	for (g = &glyphs[h]; g->used; g = &glyphs[h = (h + 1) % GLYPHS])
		if (g->gid == gid && g->k == k && g->px == px) return g;
	if (!note_size(k, px)) return NULL;
	if (p_FT_Load_Glyph(noto[k].face, gid, SL_LOAD_NO_HINTING | SL_LOAD_RENDER)) return NULL;
	s = noto[k].face->glyph;
	b = &s->bitmap;
	*g = (glyph){ .gid = gid, .k = (short)k, .px = (short)px, .left = (short)s->bitmap_left,
	              .top = (short)s->bitmap_top, .used = true };
	glyph_n++;
	if (b->pixel_mode == SL_PIXEL_GRAY && b->width && b->rows && b->pitch > 0 &&
	    (g->a = malloc((size_t)b->width * b->rows))) {
		g->w = (int)b->width;
		g->h = (int)b->rows;
		for (int y = 0; y < g->h; y++)
			memcpy(g->a + (size_t)y * g->w, b->buffer + (size_t)y * b->pitch, (size_t)g->w);
		glyph_bytes += (size_t)g->w * g->h;
	}
	return g;
}

/* ---- laying a line out ---------------------------------------------------- */

#define MAXC 1024                       /* the characters of a line it reads */
#define F_NONE (-1)                     /* dropped: nothing to see */
#define F_BOX  (-2)                     /* no font has it: a box */
#define F_NOTO 16                       /* noto[k] is F_NOTO + k, below it the theme's */

typedef struct { unsigned gid; float x, y; } pen;
typedef struct {
	int font, x, w;                 /* where in the line it starts */
	char *text;                     /* the theme's face: what it draws */
	pen *pens;                      /* Noto: its glyphs, from x */
	int n;
} run;
typedef struct {
	names_faces fs;
	char *s;
	unsigned hash, used;
	int px, w, nruns;
	run *runs;
} layout;

/* Every row of a list is measured on every frame: the last lines laid out */
#define LAYOUTS 192
static layout lines[LAYOUTS];
static unsigned line_clock;

/* A line's characters while it is laid out */
static uint32_t cp[MAXC];
static uint32_t scr[MAXC], types[MAXC];
static signed char lev[MAXC];
static short font[MAXC];

static void layout_free(layout *l)
{
	for (int i = 0; i < l->nruns; i++) { free(l->runs[i].text); free(l->runs[i].pens); }
	free(l->runs);
	free(l->s);
	memset(l, 0, sizeof *l);
}

#define COMMON T('Z', 'y', 'y', 'y')
#define INHERITED T('Z', 'i', 'n', 'h')

static bool own_script(uint32_t s) { return s != COMMON && s != INHERITED && s != T('Z','z','z','z'); }

/* One family for the letters Japanese, Chinese and Korean share a font for */
static uint32_t family(uint32_t s)
{
	if (s == T('H','i','r','a') || s == T('K','a','n','a') || s == T('H','a','n','g') ||
	    s == T('B','o','p','o'))
		return HAN;
	return s;
}

/* Drawn by nothing: joiners, direction marks, a picture's variant */
static bool unseen(uint32_t c)
{
	return c < 0x20 || (c >= 0x7F && c < 0xA0) || c == 0xAD || c == 0x34F || c == 0x61C || c == 0x115F ||
	       c == 0x1160 || (c >= 0x180B && c <= 0x180E) || (c >= 0x200B && c <= 0x200F) ||
	       (c >= 0x2028 && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) || c == 0x3164 ||
	       (c >= 0xFE00 && c <= 0xFE0F) || c == 0xFEFF || (c >= 0x1F3FB && c <= 0x1F3FF) ||
	       (c >= 0xE0000 && c <= 0xE0FFF);
}

static bool from_right(uint32_t c)
{
	return (c >= 0x590 && c <= 0x8FF) || (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFE) ||
	       c == 0x200F || c == 0x202B || c == 0x202E || c == 0x2067 ||
	       (c >= 0x10800 && c <= 0x10FFF) || (c >= 0x1E800 && c <= 0x1EFFF);
}

/* Whose Han: Japan's with kana in the line, Korea's with Hangul; with
 * neither, Japan's when Japanese has every character, then the mainland's,
 * and Taiwan's for a line that has the older forms neither writes. */
static int han_face(int n)
{
	bool jp = true, cn = true;

	for (int i = 0; i < n; i++)
		if (scr[i] == T('H','i','r','a') || scr[i] == T('K','a','n','a')) return N_JP;
	for (int i = 0; i < n; i++) {
		if (scr[i] == T('H','a','n','g')) return N_KR;
		if (scr[i] == T('B','o','p','o')) return N_TW;
		if (scr[i] != HAN || cp[i] < 0x4E00 || cp[i] > 0x9FFF) continue;
		if (!(HAN_JP[(cp[i] - 0x4E00) >> 3] >> (cp[i] & 7) & 1)) jp = false;
		if (!(HAN_CN[(cp[i] - 0x4E00) >> 3] >> (cp[i] & 7) & 1)) cn = false;
	}
	return jp ? N_JP : cn ? N_CN : N_TW;
}

static bool has(const names_faces *fs, int f, uint32_t c)
{
	if (f >= F_NOTO) return note_has(f - F_NOTO, c);
	return f >= 0 && f < fs->n && fs->f[f] && TTF_GlyphIsProvided32(fs->f[f], c);
}

/* Any font at all with this one in it */
static int anywhere(const names_faces *fs, uint32_t c, int han)
{
	const int order[] = { F_NOTO + N_SANS, F_NOTO + han, F_NOTO + N_SYM, F_NOTO + N_SYM2, F_NOTO + N_MATH };

	for (int i = 0; i < fs->n; i++) if (has(fs, i, c)) return i;
	for (int i = 0; i < 5; i++) if (has(fs, order[i], c)) return order[i];
	return F_BOX;
}

/* The font for a script's characters in from..to: the first of the theme's
 * with every one of them, so a word is never half one face and half another
 * (Місто with its і alone from elsewhere), else Noto's for that script */
static int script_font(const names_faces *fs, int from, int to, uint32_t fam, int han)
{
	for (int f = 0; f < fs->n; f++) {
		int i;

		for (i = from; i < to; i++)
			if (family(scr[i]) == fam && !unseen(cp[i]) && !has(fs, f, cp[i])) break;
		if (i == to) return f;
	}
	if (fam == HAN) return F_NOTO + han;
	for (int k = 0; k < NOTO; k++)
		for (int j = 0; j < 3; j++) if (noto[k].script[j] == fam) return F_NOTO + k;
	return F_BOX;
}

static void choose(const names_faces *fs, int n)
{
	int han = han_face(n), i, j;

	for (i = 0; i < n; i++) font[i] = F_NONE;
	/* Letters: Western ones a word at a time, so one rare letter doesn't
	 * change the whole line's look; any other script the line through */
	for (i = 0; i < n; i++) {
		uint32_t fam = family(scr[i]);
		int from = 0, to = n, f;

		if (font[i] != F_NONE || !own_script(scr[i])) continue;
		if (fam == T('L','a','t','n')) {
			for (from = i; from && cp[from - 1] != ' '; from--) ;
			for (to = i; to < n && cp[to] != ' '; to++) ;
		}
		f = script_font(fs, from, to, fam, han);
		for (j = from; j < to; j++)
			if (family(scr[j]) == fam)
				font[j] = (short)(has(fs, f, cp[j]) || unseen(cp[j]) ? f : anywhere(fs, cp[j], han));
	}
	/* Signs, digits and spaces: with the letters around them when those are
	 * another face's (a run stays whole, and in a line read from the right its
	 * brackets turn), else the menu's own, as in any line */
	for (i = 0; i < n; i++) {
		int before = i ? font[i - 1] : F_NONE, after = F_NONE;

		if (own_script(scr[i])) continue;
		for (j = i + 1; j < n; j++) if (own_script(scr[j])) { after = font[j]; break; }
		if (before > 0 && (before == after || after == F_NONE || lev[i] & 1) &&
		    has(fs, before, cp[i])) font[i] = (short)before;
		else if (after >= F_NOTO && lev[i] & 1 && has(fs, after, cp[i])) font[i] = (short)after;
		else if (has(fs, 0, cp[i])) font[i] = 0;
		else if (before >= 0 && has(fs, before, cp[i])) font[i] = (short)before;
		else if (after >= 0 && has(fs, after, cp[i])) font[i] = (short)after;
		else if (unseen(cp[i])) font[i] = (short)(before >= F_NOTO ? before : F_NONE);
		else font[i] = (short)anywhere(fs, cp[i], han);
		/* a picture made of several, joined: one box, not one for each */
		if (font[i] == F_BOX && i > 1 && cp[i - 1] == 0x200D) font[i] = F_NONE;
	}
}

/* UTF-8 into code points, each mark put on its letter where there is one
 * character for the two: a Mac writes が in a file's name as か and a mark. */
static int decode(const char *s)
{
	int n = 0, k;

	while (*s && n < MAXC) {
		uint32_t c = ul_char(s, &k), both;

		s += k;
		if (n && c >= 0x300 && p_hb_unicode_compose(ufuncs, cp[n - 1], c, &both)) { cp[n - 1] = both; continue; }
		cp[n++] = c;
	}
	return n;
}

static int put(char *o, uint32_t c)
{
	if (c < 0x80)    { o[0] = (char)c; return 1; }
	if (c < 0x800)   { o[0] = (char)(0xC0 | c >> 6); o[1] = (char)(0x80 | (c & 63)); return 2; }
	if (c < 0x10000) {
		o[0] = (char)(0xE0 | c >> 12); o[1] = (char)(0x80 | (c >> 6 & 63)); o[2] = (char)(0x80 | (c & 63));
		return 3;
	}
	o[0] = (char)(0xF0 | c >> 18); o[1] = (char)(0x80 | (c >> 12 & 63));
	o[2] = (char)(0x80 | (c >> 6 & 63)); o[3] = (char)(0x80 | (c & 63));
	return 4;
}

/* One run's characters from..to laid out; its width is set, not where it is */
static bool run_make(const layout *l, run *r, int from, int to)
{
	int n = to - from, k = 0, i;

	r->font = font[from];
	if (r->font == F_BOX) {                 /* the box Noto Sans draws for what it lacks */
		r->font = F_NOTO + N_SANS;
		if (!note_size(N_SANS, l->px) || !(r->pens = calloc((size_t)n, sizeof *r->pens))) return false;
		for (i = 0; i < n; i++) r->pens[i] = (pen){ 0, (float)(i * l->px * 0.6), 0 };
		r->n = n;
		r->w = (int)(n * l->px * 0.6 + 0.5);
		return true;
	}
	if (r->font < F_NOTO) {
		if (!(r->text = malloc((size_t)n * 4 + 1))) return false;
		for (i = 0; i < n; i++) {
			uint32_t c = lev[from] & 1 ? p_hb_unicode_mirroring(ufuncs, cp[to - 1 - i]) : cp[from + i];

			if (!unseen(c)) k += put(r->text + k, c);
		}
		r->text[k] = '\0';
		if (k) TTF_SizeUTF8(l->fs.f[r->font], r->text, &r->w, NULL);
		return true;
	}
	{
		uint32_t tag = 0;
		unsigned ng = 0;
		double x = 0;
		sl_info *in;
		sl_pos *ps;

		if (!note_size(r->font - F_NOTO, l->px)) return false;
		for (i = from; i < to && !tag; i++) if (own_script(scr[i])) tag = scr[i];
		p_hb_buffer_reset(buf);
		p_hb_buffer_add_codepoints(buf, cp + from, n, 0, n);
		p_hb_buffer_set_direction(buf, lev[from] & 1 ? SL_RTL : SL_LTR);
		p_hb_buffer_set_script(buf, tag ? tag : COMMON);
		p_hb_buffer_set_language(buf, lang);
		p_hb_shape(noto[r->font - F_NOTO].hb, buf, NULL, 0);
		in = p_hb_buffer_get_glyph_infos(buf, &ng);
		ps = p_hb_buffer_get_glyph_positions(buf, &ng);
		if (!(r->pens = calloc(ng ? ng : 1, sizeof *r->pens))) return false;
		for (unsigned g = 0; g < ng; g++) {
			r->pens[g] = (pen){ in[g].codepoint, (float)(x + ps[g].x_offset / 64.0),
			                    (float)(ps[g].y_offset / 64.0) };
			x += ps[g].x_advance / 64.0;
		}
		r->n = (int)ng;
		r->w = (int)(x + 0.5);
	}
	return true;
}

static bool lay(layout *l)
{
	int n, i, j, mnx, mxx, mny, cap = 0, adv, max = 0, x = 0;
	signed char rl[MAXC];
	bool bidi = false;
	uint32_t last = COMMON;

	n = decode(l->s);
	if (TTF_GlyphMetrics(l->fs.f[0], 'H', &mnx, &mxx, &mny, &cap, &adv) || cap <= 0)
		cap = TTF_FontHeight(l->fs.f[0]) * 7 / 10;
	/* As tall a capital as the face's would be 1; small letters of Noto's
	 * are taller than Josefin's, so a little less looks the same size */
	l->px = (int)(cap / 0.714 * 0.855 + 0.5);
	if (l->px < 8) l->px = 8;

	for (i = 0; i < n; i++) {
		int gc = p_hb_unicode_general_category(ufuncs, cp[i]);

		scr[i] = p_hb_unicode_script(ufuncs, cp[i]);
		/* a mark is its letter's; the long mark of kana is kana's */
		if (gc == SL_GC_MN || gc == SL_GC_ME || gc == SL_GC_MC || cp[i] == 0x200C || cp[i] == 0x200D)
			scr[i] = own_script(scr[i]) ? scr[i] : last;
		else if (cp[i] == 0x30FC || cp[i] == 0xFF70) scr[i] = T('K','a','n','a');
		last = scr[i];
		lev[i] = 0;
		if (from_right(cp[i])) bidi = true;
	}
	if (bidi) {
		uint32_t base = SL_PAR_ON;

		p_fribidi_get_bidi_types(cp, n, types);
		if (!p_fribidi_get_par_embedding_levels(types, n, &base, lev)) memset(lev, 0, sizeof lev);
		/* a mark keeps its letter's side */
		for (i = 1; i < n; i++) if (ul_mark(cp[i])) lev[i] = lev[i - 1];
	}
	choose(&l->fs, n);

	if (!(l->runs = calloc((size_t)(n ? n : 1), sizeof *l->runs))) return false;
	for (i = 0; i < n; i = j) {
		uint32_t sc = own_script(scr[i]) ? scr[i] : 0;

		for (j = i + 1; j < n && font[j] == font[i] && lev[j] == lev[i]; j++) {
			/* Japanese's kana and Han each shape as themselves */
			if (font[i] < F_NOTO || !own_script(scr[j])) continue;
			if (sc && scr[j] != sc) break;
			sc = scr[j];
		}
		if (font[i] == F_NONE) continue;
		rl[l->nruns] = lev[i];
		if (lev[i] > max) max = lev[i];
		if (!run_make(l, &l->runs[l->nruns], i, j)) { l->nruns++; return false; }
		l->nruns++;
	}
	/* Runs in the order they are read across: each stretch at a level or
	 * above turned round, the deepest first (Unicode's rule L2) */
	for (; max > 0; max--)
		for (i = 0; i < l->nruns; i = j + 1) {
			for (j = i; j < l->nruns && rl[j] >= max; j++) ;
			for (int a = i, b = j - 1; a < b; a++, b--) {
				run t = l->runs[a];
				signed char v = rl[a];

				l->runs[a] = l->runs[b]; l->runs[b] = t;
				rl[a] = rl[b]; rl[b] = v;
			}
		}
	for (i = 0; i < l->nruns; i++) { l->runs[i].x = x; x += l->runs[i].w; }
	l->w = x;
	return true;
}

static layout *line_get(const names_faces *fs, const char *s)
{
	unsigned h = 2166136261u;
	layout *l = &lines[0];

	for (const unsigned char *p = (const unsigned char *)s; *p; p++) h = (h ^ *p) * 16777619u;
	for (int i = 0; i < LAYOUTS; i++) {
		layout *c = &lines[i];

		if (c->s && c->hash == h && c->fs.n == fs->n && !memcmp(c->fs.f, fs->f, sizeof(TTF_Font *) * (size_t)fs->n) &&
		    !strcmp(c->s, s)) {
			c->used = ++line_clock;
			return c;
		}
		if (c->used < l->used) l = c;
	}
	layout_free(l);
	l->fs = *fs;
	if (!(l->s = strdup(s)) || !lay(l)) { layout_free(l); return NULL; }
	l->hash = h;
	l->used = ++line_clock;
	return l;
}

/* ---- what ui.c asks ------------------------------------------------------- */

int names_width(const names_faces *fs, const char *s)
{
	layout *l;
	int w = -1;

	if (fs->n < 1 || !fs->f[0]) return -1;
	pthread_mutex_lock(&lock);
	if (ready() && (l = line_get(fs, s))) w = l->w;
	pthread_mutex_unlock(&lock);
	return w;
}

/* A stroke over another: the stronger of the two, so letters that touch
 * (Arabic's) don't show a seam */
static void lay_alpha(SDL_Surface *d, int x, int y, int w, int h, const unsigned char *a, int step, int pitch, int al)
{
	for (int j = y < 0 ? -y : 0; j < h && y + j < d->h; j++) {
		Uint32 *row = (Uint32 *)((Uint8 *)d->pixels + (size_t)(y + j) * d->pitch);

		for (int i = x < 0 ? -x : 0; i < w && x + i < d->w; i++) {
			Uint32 v = (Uint32)a[(size_t)j * pitch + (size_t)i * step] * (Uint32)al / 255;

			if (v > row[x + i] >> 24) row[x + i] = (row[x + i] & 0xFFFFFF) | v << 24;
		}
	}
}

static SDL_Surface *draw(layout *l, SDL_Color col, int *dy)
{
	int asc = TTF_FontAscent(l->fs.f[0]), top = 0, bot = TTF_FontHeight(l->fs.f[0]), right = l->w;
	SDL_Surface *d;
	int i, g;

	/* What is drawn may reach past the face's own line: Thai's marks, a
	 * sloping last letter */
	for (i = 0; i < l->nruns; i++) {
		const run *r = &l->runs[i];

		if (r->font < F_NOTO) {
			int t = asc - TTF_FontAscent(l->fs.f[r->font]);

			if (t < top) top = t;
			if (t + TTF_FontHeight(l->fs.f[r->font]) > bot) bot = t + TTF_FontHeight(l->fs.f[r->font]);
			continue;
		}
		for (g = 0; g < r->n; g++) {
			const glyph *q = glyph_get(r->font - F_NOTO, l->px, r->pens[g].gid);
			int x, y;

			if (!q || !q->a) continue;
			x = r->x + (int)(r->pens[g].x + 0.5f) + q->left;
			y = asc - (int)(r->pens[g].y + 0.5f) - q->top;
			if (y < top) top = y;
			if (y + q->h > bot) bot = y + q->h;
			if (x + q->w > right) right = x + q->w;
		}
	}
	if (right < 1) right = 1;
	if (!(d = SDL_CreateRGBSurfaceWithFormat(0, right, bot - top, 32, SDL_PIXELFORMAT_ARGB8888))) return NULL;
	SDL_FillRect(d, NULL, (Uint32)col.r << 16 | (Uint32)col.g << 8 | col.b);
	for (i = 0; i < l->nruns; i++) {
		const run *r = &l->runs[i];

		if (r->font < F_NOTO) {
			SDL_Surface *t = r->text[0] ? TTF_RenderUTF8_Blended(l->fs.f[r->font], r->text,
			                                                    (SDL_Color){ 255, 255, 255, 255 }) : NULL;

			if (!t) continue;
			if (t->format->BytesPerPixel == 4)
				lay_alpha(d, r->x, asc - TTF_FontAscent(l->fs.f[r->font]) - top, t->w, t->h,
				          (const unsigned char *)t->pixels + 3, 4, t->pitch, col.a);
			SDL_FreeSurface(t);
			continue;
		}
		for (g = 0; g < r->n; g++) {
			const glyph *q = glyph_get(r->font - F_NOTO, l->px, r->pens[g].gid);

			if (q && q->a)
				lay_alpha(d, r->x + (int)(r->pens[g].x + 0.5f) + q->left,
				          asc - (int)(r->pens[g].y + 0.5f) - q->top - top, q->w, q->h, q->a, 1, q->w, col.a);
		}
	}
	SDL_SetSurfaceBlendMode(d, SDL_BLENDMODE_BLEND);
	*dy = top;
	return d;
}

SDL_Surface *names_render(const names_faces *fs, const char *s, SDL_Color col, int *dy)
{
	SDL_Surface *out = NULL;
	layout *l;

	*dy = 0;
	if (fs->n < 1 || !fs->f[0]) return NULL;
	pthread_mutex_lock(&lock);
	if (ready() && (l = line_get(fs, s))) out = draw(l, col, dy);
	pthread_mutex_unlock(&lock);
	return out;
}

bool names_rtl(const char *s)
{
	int n;

	/* the first letter that has a direction (Unicode's rules P2 and P3) */
	while (*s) {
		uint32_t c = ul_char(s, &n);

		if (from_right(c) && !ul_mark(c)) return true;
		if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= 0xC0 && !(c >= 0x2000 && c <= 0x2BFF) &&
		    !(c >= 0x3000 && c <= 0x3004) && !(c >= 0x3008 && c <= 0x3020) && !ul_mark(c)))
			return false;
		s += n;
	}
	return false;
}

void names_forget(void)
{
	pthread_mutex_lock(&lock);
	for (int i = 0; i < LAYOUTS; i++) if (lines[i].s) layout_free(&lines[i]);
	pthread_mutex_unlock(&lock);
}

void names_quit(void)
{
	names_forget();
	pthread_mutex_lock(&lock);
	glyphs_drop();
	for (int k = 0; k < NOTO; k++) {
		if (noto[k].hb) p_hb_font_destroy(noto[k].hb);
		if (noto[k].face) p_FT_Done_Face(noto[k].face);
		noto[k].hb = noto[k].face = NULL;
		noto[k].tried = false;
		noto[k].px = 0;
	}
	if (buf) p_hb_buffer_destroy(buf);
	if (ft) p_FT_Done_FreeType(ft);
	buf = ft = NULL;
	if (state == READY) state = NOT_TRIED;
	pthread_mutex_unlock(&lock);
}

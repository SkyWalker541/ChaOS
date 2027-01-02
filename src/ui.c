/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "glass.h"
#include "ui.h"
#include "names.h"
#include "uniline.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GLOW_SIZE 192      /* the glow is drawn stretched; small is enough */
#define TEXT_CACHE 12

/* The type scale: one base size and a multiplier per role. The panel is
 * 1024x768 across about three inches, so the base is set for reading at arm's
 * length on a handheld rather than for a screen at desk distance, and the
 * ratios between the roles are what keeps a count from competing with a title.
 * UI_F_CARD is in card pixels, not screen pixels -- the card face is drawn at
 * 512 wide and shown at roughly two thirds of that. */
/* THE ONE SIZE THE LAUNCHER DRAWS AT, and 1.15 is here rather than 36.8 so it
 * stays legible as what it is: the largest of the three steps the Text Size row
 * used to offer, which was also the most readable of them.
 *
 * The row is gone. It ran 85% to 115%, and that band is too narrow to solve
 * anyone's problem - a player who cannot read the default is not rescued by
 * fifteen percent, and one who wants more games on screen is not served by
 * fifteen percent either. It changed how the launcher looked without changing
 * what anyone could do, while making every panel's fit a function of a
 * variable. The range once reached 1.50 and was cut to 1.15 because the
 * keyboard panel did not survive it: the panels size themselves from constants,
 * so a scale big enough to matter breaks their layout rather than stretching
 * it. That is what a large-text mode would have to fix first.
 *
 * Written as the same product it used to be evaluated as, so every font comes
 * out at exactly the point size 115% gave and nothing moves by a rounding
 * accident. */
#define FONT_BASE (32.0f * 1.15f)
static const float font_mul[UI_F_COUNT] = {
	[UI_F_TITLE] = 1.62f,   /* 52 */
	[UI_F_MENU]  = 1.34f,   /* 43 */
	[UI_F_LABEL] = 1.50f,   /* 48 */
	[UI_F_META]  = 1.00f,   /* 32 */
	[UI_F_CARD]  = 1.94f,   /* 62, in card pixels - the title IS the card */
};

static TTF_Font *fonts[UI_F_COUNT];
/* ChaOS Pixel Burst: its own two pixel fonts (res/fonts: Galmuri11 for
 * reading, Tiny5 SC for titles, both OFL), beside the menu font on the card,
 * opened the first time the theme is on and kept. Galmuri11 since 2.8.16-test
 * (the maintainer, 2026-12-16): Pixelify Sans, before it, drew 5 as S, 2 as
 * Z, B and 6 as G and the euro as B, and nothing of Japanese, Chinese or
 * Korean. Galmuri11 has every European accent, Vietnamese, Greek, Cyrillic,
 * kana, 6,477 CJK characters and all of Hangul. */
static TTF_Font *px_fonts[UI_F_COUNT];
/* The body face's stand-in: Galmuri11 lacks a few rare letters (Armenian
 * among them) that Tiny5 has. A string the body face cannot draw whole is drawn in Tiny5 instead,
 * so it stays in the theme's look rather than showing boxes. Opened the
 * first time one is needed, at the nearest size on Tiny5's eighth-em grid. */
static TTF_Font *px_fb[UI_F_COUNT];
/* ChaOS: the menu face's fallback, Jost (menu-more.ttf beside menu.ttf, OFL):
 * Josefin Sans has no Cyrillic, and a song named Юрий Симонов drew as a blank
 * row (the maintainer, 2026-12-19). A line Josefin can't draw whole is drawn
 * in Jost at the same size, which has the same cap height; its baseline is
 * set on Josefin's (text_entry.dy). One a role, and one for reading. It has
 * Russian's Cyrillic and no other language's: a line with letters it lacks
 * too goes to src/names.c, which has everyone's. */
static TTF_Font *more[UI_F_COUNT], *more_reading;
static bool more_tried[UI_F_COUNT], more_reading_tried;
/* a made-up cover's: Pixel Burst's big letter and author; kept at file scope so ui_quit closes them (TTF_Quit frees
 * every font: one kept past it was used freed after a port, the review) */
static TTF_Font *f_mark_px, *f_over_px;
static const int px_fb_pt[UI_F_COUNT] = {
	[UI_F_TITLE] = 40, [UI_F_MENU] = 40, [UI_F_LABEL] = 40,
	[UI_F_META] = 30, [UI_F_CARD] = 48,
};
static bool px_on, px_tried;
/* Sizes near each font's own pixel grid, so a letter's pixels land close to
 * whole screen pixels: Tiny5's pixel is an eighth of its size (5 screen
 * pixels at 40). Galmuri11's is a twelfth (3 at 36, 4 at 48), but at 48/36
 * seven menu values were cut and at 44 a menu showed four rows where it
 * showed five; at 40/30 nothing is cut (TORTOS_FITSPY on every screen
 * shots.list takes) and the rows are as many as before. */
static const int px_pt[UI_F_COUNT] = {
	[UI_F_TITLE] = 40, [UI_F_MENU] = 40, [UI_F_LABEL] = 40,
	[UI_F_META] = 28, [UI_F_CARD] = 48,
};
static TTF_Font *f_mark;
static TTF_Font *f_over;   /* a book's author over its title on a card */
static char font_path_kept[512];
static SDL_Texture *glow_tex;

/* One title is redrawn on every frame while the rest of the screen changes
 * around it. Rendering TTF text is milliseconds; blitting a texture is not.
 * A tiny most-recently-used cache turns the first into the second. */
struct text_entry {
	TTF_Font *font;
	char str[256];
	unsigned rgb;
	SDL_Texture *tex;
	int w, h;
	int dy;           /* ChaOS: drawn this much lower, a fallback face's baseline on the asked one's */
	unsigned used;
};
static struct text_entry cache[TEXT_CACHE];
static unsigned cache_clock;

static SDL_Texture *make_glow(SDL_Renderer *r)
{
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, GLOW_SIZE, GLOW_SIZE, 32,
	                                                SDL_PIXELFORMAT_ARGB8888);
	SDL_Texture *t;
	int x, y;
	if (!s) return NULL;
	for (y = 0; y < GLOW_SIZE; y++) {
		Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + (size_t)y * s->pitch);
		for (x = 0; x < GLOW_SIZE; x++) {
			float dx = (x - GLOW_SIZE / 2.0f) / (GLOW_SIZE / 2.0f);
			float dy = (y - GLOW_SIZE / 2.0f) / (GLOW_SIZE / 2.0f);
			float d = sqrtf(dx * dx + dy * dy);
			float a = 1.0f - d;
			if (a < 0) a = 0;
			a = a * a * a;   /* a soft shoulder, no visible edge */
			row[x] = SDL_MapRGBA(s->format, 255, 255, 255, (Uint8)(a * 255.0f));
		}
	}
	t = SDL_CreateTextureFromSurface(r, s);
	SDL_FreeSurface(s);
	if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_ADD);
	return t;
}


static void panel_corners_free(void);

bool ui_init(SDL_Renderer *r, const char *font_path)
{
	int i;

	if (TTF_Init() != 0) {
		fprintf(stderr, "ttf: %s\n", TTF_GetError());
		return false;
	}
	snprintf(font_path_kept, sizeof font_path_kept, "%s", font_path);
	for (i = 0; i < UI_F_COUNT; i++) {
		int pt = (int)(FONT_BASE * font_mul[i] + 0.5f);
		fonts[i] = TTF_OpenFont(font_path, pt);
		if (!fonts[i])
			fprintf(stderr, "font %s @%d: %s\n", font_path, pt, TTF_GetError());
	}
	glow_tex = make_glow(r);
	return fonts[UI_F_TITLE] != NULL;
}

static int reading_pt = 40;
static TTF_Font *f_reading;

void ui_reading_pt(int pt)
{
	if (pt == reading_pt) return;
	reading_pt = pt;
	names_forget();
	if (f_reading) { TTF_CloseFont(f_reading); f_reading = NULL; }
	if (more_reading) { TTF_CloseFont(more_reading); more_reading = NULL; }
	more_reading_tried = false;
}

TTF_Font *ui_font_reading(void)
{
	if (!f_reading && font_path_kept[0]) {
		f_reading = TTF_OpenFont(font_path_kept, reading_pt);
		if (!f_reading)
			fprintf(stderr, "font %s @%d: %s\n", font_path_kept, reading_pt, TTF_GetError());
	}
	return f_reading;
}

static void glyphs_free(void);
static void digits_free(void);

static void glass_free(void);
static unsigned g_ui_gen = 1;
unsigned ui_gen(void) { return g_ui_gen; }

void ui_quit(void)
{
	panel_corners_free();
	names_quit();
	glyphs_free();
	digits_free();
	for (int i = 0; i < TEXT_CACHE; i++)
		if (cache[i].tex) { SDL_DestroyTexture(cache[i].tex); cache[i].tex = NULL; }
	if (glow_tex) { SDL_DestroyTexture(glow_tex); glow_tex = NULL; }
	for (int i = 0; i < UI_F_COUNT; i++) {
		if (fonts[i]) { TTF_CloseFont(fonts[i]); fonts[i] = NULL; }
		if (px_fonts[i]) { TTF_CloseFont(px_fonts[i]); px_fonts[i] = NULL; }
		if (px_fb[i]) { TTF_CloseFont(px_fb[i]); px_fb[i] = NULL; }
		if (more[i]) { TTF_CloseFont(more[i]); more[i] = NULL; }
		more_tried[i] = false;
	}
	px_tried = px_on = false;
	glass_free();
	g_ui_gen++;
	if (f_mark) { TTF_CloseFont(f_mark); f_mark = NULL; }
	if (f_over) { TTF_CloseFont(f_over); f_over = NULL; }
	if (f_reading) { TTF_CloseFont(f_reading); f_reading = NULL; }
	if (more_reading) { TTF_CloseFont(more_reading); more_reading = NULL; }
	more_reading_tried = false;
	if (f_mark_px) { TTF_CloseFont(f_mark_px); f_mark_px = NULL; }
	if (f_over_px) { TTF_CloseFont(f_over_px); f_over_px = NULL; }
	TTF_Quit();
}

static void px_open(void)
{
	char dir[sizeof font_path_kept], path[sizeof font_path_kept + 32];
	char *slash;
	int i;

	px_tried = true;
	snprintf(dir, sizeof dir, "%s", font_path_kept);
	slash = strrchr(dir, '/');
	if (slash) *slash = 0; else snprintf(dir, sizeof dir, ".");
	for (i = 0; i < UI_F_COUNT; i++) {
		bool head = i == UI_F_TITLE || i == UI_F_LABEL || i == UI_F_CARD;
		int pt = px_pt[i];

		snprintf(path, sizeof path, "%s/%s", dir, head ? "pixel-head.ttf" : "pixel.ttf");
		px_fonts[i] = TTF_OpenFont(path, pt);
		if (!px_fonts[i]) fprintf(stderr, "font %s @%d: %s\n", path, pt, TTF_GetError());
	}
}

const char *ui_font_path(bool head)
{
	static char path[sizeof font_path_kept + 32];
	char *slash;

	if (!px_on) return font_path_kept;
	snprintf(path, sizeof path, "%s", font_path_kept);
	slash = strrchr(path, '/');
	snprintf(slash ? slash + 1 : path, sizeof path - (size_t)(slash ? slash + 1 - path : 0),
	         "%s", head ? "pixel-head.ttf" : "pixel.ttf");
	return path;
}

void ui_set_pixel(bool on)
{
	if (on && !px_tried) px_open();
	px_on = on;
}

bool ui_pixel(void) { return px_on; }

/* The font to draw `s` in: `f`, unless `f` is one of the theme's faces and is
 * missing a letter of `s`, when it is Tiny5 at the same role. Width and
 * drawing both ask, so a string is measured in the face it is drawn in. */
/* ChaOS: the letters of `s` that `f` doesn't have */
static int px_missing(TTF_Font *f, const char *s)
{
	int miss = 0, n;

	while (*s) {
		if ((unsigned char)*s >= 0x80 && !TTF_GlyphIsProvided32(f, ul_char(s, &n))) miss++;
		else if ((unsigned char)*s < 0x80) n = 1;      /* ASCII: both faces have it */
		s += n;
	}
	return miss;
}

/* A line the face can't draw whole is drawn in the theme's other face when
 * that one misses fewer of its letters: a heading's Japanese, Chinese or
 * Korean in Galmuri11 (Tiny5 has none), a body line's rare letter in Tiny5.
 * Only when fewer: a body line with one letter Galmuri lacks no longer went
 * wholly to Tiny5 and lost its Japanese (the review, 2026-12-16). */
static TTF_Font *more_open(int pt)
{
	char path[sizeof font_path_kept + 32], *slash;
	TTF_Font *m;

	snprintf(path, sizeof path, "%s", font_path_kept);
	slash = strrchr(path, '/');
	snprintf(slash ? slash + 1 : path, sizeof path - (size_t)(slash ? slash + 1 - path : 0), "menu-more.ttf");
	if (!(m = TTF_OpenFont(path, pt))) fprintf(stderr, "font %s @%d: %s\n", path, pt, TTF_GetError());
	return m;
}

/* the menu face's fallback for `s` in `f`, or `f`: only when it misses fewer
 * of `s`'s letters */
static TTF_Font *more_for(TTF_Font *f, const char *s)
{
	TTF_Font **slot = NULL;
	bool *tried = NULL;
	int i, pt = 0, mf;

	if (f == f_reading && f) { slot = &more_reading; tried = &more_reading_tried; pt = reading_pt; }
	for (i = 0; !slot && i < UI_F_COUNT; i++)
		if (fonts[i] == f) {
			slot = &more[i];
			tried = &more_tried[i];
			pt = (int)(FONT_BASE * font_mul[i] + 0.5f);
		}
	if (!slot || !(mf = px_missing(f, s))) return f;
	if (!*slot && !*tried) { *tried = true; *slot = more_open(pt); }
	if (!*slot) return f;
	return px_missing(*slot, s) < mf ? *slot : f;
}

TTF_Font *ui_font_fallback(TTF_Font *f)
{
	TTF_Font **slot = NULL;
	bool *tried = NULL;
	int i, pt = 0;

	if (px_on || !f) return f;
	if (f == f_reading) { slot = &more_reading; tried = &more_reading_tried; pt = reading_pt; }
	for (i = 0; !slot && i < UI_F_COUNT; i++)
		if (fonts[i] == f) { slot = &more[i]; tried = &more_tried[i]; pt = (int)(FONT_BASE * font_mul[i] + 0.5f); }
	if (!slot) return f;
	if (!*slot && !*tried) { *tried = true; *slot = more_open(pt); }
	return *slot ? *slot : f;
}

TTF_Font *ui_font_for(TTF_Font *f, const char *s)
{
	int i, mf, ma;
	bool head;

	if (!f || !s) return f;
	if (!px_on) return more_for(f, s);
	for (i = 0; i < UI_F_COUNT; i++) if (px_fonts[i] == f) break;
	if (i == UI_F_COUNT) return f;
	if (!(mf = px_missing(f, s))) return f;
	head = i == UI_F_TITLE || i == UI_F_LABEL || i == UI_F_CARD;
	if (!px_fb[i]) px_fb[i] = TTF_OpenFont(ui_font_path(!head), px_fb_pt[i]);
	if (!px_fb[i]) return f;
	ma = px_missing(px_fb[i], s);
	return ma < mf ? px_fb[i] : f;
}

TTF_Font *ui_font(ui_font_role role)
{
	if (role < 0 || role >= UI_F_COUNT) return NULL;
	if (px_on && px_fonts[role]) return px_fonts[role];
	return fonts[role];
}

int ui_font_line(ui_font_role role)
{
	TTF_Font *f = ui_font(role);
	return f ? TTF_FontLineSkip(f) : 0;
}

int ui_font_height(ui_font_role role)
{
	TTF_Font *f = ui_font(role);
	return f ? TTF_FontHeight(f) : 0;
}

/* From a line's top to the middle of its capitals: what is to sit on the middle
 * of a row, or of the chosen row's bubble. A face's height has more room under
 * the letters than over them, or less, so half of it is never their middle. */
int ui_font_mid(ui_font_role role)
{
	TTF_Font *f = ui_font(role);
	int a, b, c, top, d;

	if (!f) return 0;
	if (TTF_GlyphMetrics(f, 'H', &a, &b, &c, &top, &d) != 0) return TTF_FontHeight(f) / 2;
	return TTF_FontAscent(f) - top / 2;
}

/* The faces names.c tries for a line asked for in `f`: `f`, and the theme's
 * own stand-in for its role unless `alone` */
static names_faces faces_for(TTF_Font *f, bool alone)
{
	names_faces fs = { { f }, 1 };
	TTF_Font *other = f;
	int i;

	if (alone) return fs;
	if (!px_on) other = ui_font_fallback(f);
	else for (i = 0; i < UI_F_COUNT; i++)
		if (px_fonts[i] == f) {
			bool head = i == UI_F_TITLE || i == UI_F_LABEL || i == UI_F_CARD;

			if (!px_fb[i]) px_fb[i] = TTF_OpenFont(ui_font_path(!head), px_fb_pt[i]);
			if (px_fb[i]) other = px_fb[i];
		}
	if (other != f) fs.f[fs.n++] = other;
	return fs;
}

int ui_line_width(TTF_Font *f, const char *s, bool alone)
{
	int w = 0;

	if (!f || !s || !*s) return 0;
	if (px_missing(f, s)) {
		names_faces fs = faces_for(f, alone);

		if ((w = names_width(&fs, s)) >= 0) return w;
		if (!alone) f = ui_font_for(f, s);
	}
	TTF_SizeUTF8(f, s, &w, NULL);
	return w;
}

SDL_Surface *ui_line(TTF_Font *f, const char *s, SDL_Color col, bool alone, int *dy)
{
	TTF_Font *asked = f;

	*dy = 0;
	if (!f || !s || !*s) return NULL;
	if (px_missing(f, s)) {
		names_faces fs = faces_for(f, alone);
		SDL_Surface *t = names_render(&fs, s, col, dy);

		if (t) return t;
		if (!alone) f = ui_font_for(f, s);
		/* the baseline set only for Jost: Pixel Burst's fallback is as it
		 * was (the review) */
		if (f != asked && !px_on) *dy = TTF_FontAscent(asked) - TTF_FontAscent(f);
	}
	return TTF_RenderUTF8_Blended(f, s, col);
}

bool ui_book_alone(TTF_Font *f, const char *text)
{
	TTF_Font *other = f && px_missing(f, text) ? ui_font_fallback(f) : f;
	int n;

	if (other == f) return true;
	for (; *text; text += n) {
		uint32_t c = ul_char(text, &n);

		if (c >= 0x370 && c < 0x530 && !TTF_GlyphIsProvided32(other, c)) return true;
	}
	return false;
}

static struct text_entry *text_get(SDL_Renderer *r, TTF_Font *f, const char *s,
                                  SDL_Color col)
{
	unsigned rgb = ((unsigned)col.r << 16) | ((unsigned)col.g << 8) | col.b;
	int i, oldest = 0, dy = 0;

	if (!f || !s || !*s) return NULL;
	for (i = 0; i < TEXT_CACHE; i++) {
		if (cache[i].tex && cache[i].font == f && cache[i].rgb == rgb &&
		    strcmp(cache[i].str, s) == 0) {
			cache[i].used = ++cache_clock;
			return &cache[i];
		}
		if (!cache[i].tex) { oldest = i; goto fill; }
		if (cache[i].used < cache[oldest].used) oldest = i;
	}
fill:
	if (cache[oldest].tex) SDL_DestroyTexture(cache[oldest].tex);
	memset(&cache[oldest], 0, sizeof cache[oldest]);
	{
		SDL_Surface *surf = ui_line(f, s, col, false, &dy);

		if (!surf) return NULL;
		cache[oldest].tex = SDL_CreateTextureFromSurface(r, surf);
		cache[oldest].w = surf->w;
		cache[oldest].h = surf->h;
		SDL_FreeSurface(surf);
	}
	if (!cache[oldest].tex) return NULL;
	cache[oldest].font = f;
	cache[oldest].dy = dy;
	cache[oldest].rgb = rgb;
	snprintf(cache[oldest].str, sizeof cache[oldest].str, "%s", s);
	cache[oldest].used = ++cache_clock;
	return &cache[oldest];
}

int ui_text(SDL_Renderer *r, TTF_Font *f, const char *s, int x, int y,
            int anchor, SDL_Color col)
{
	struct text_entry *e = text_get(r, f, s, col);
	SDL_Rect dst;
	if (!e) return 0;
	dst.w = e->w;
	dst.h = e->h;
	dst.x = anchor == 0 ? x - e->w / 2 : (anchor > 0 ? x - e->w : x);
	dst.y = y + e->dy;
	SDL_SetTextureAlphaMod(e->tex, col.a);
	SDL_RenderCopy(r, e->tex, NULL, &dst);
	return e->w;
}

int ui_text_width(TTF_Font *f, const char *s)
{
	return ui_line_width(f, s, false);
}

/* ---- tabular digits ---------------------------------------------------------
 *
 * The ten digits of a font, rendered once in white and tinted as they are
 * drawn, apart from the string cache: a clock would otherwise put a string a
 * second into a cache of twelve and push out the title it sits under. One slot
 * per font, and Now Playing uses one font. */
#define DIGIT_FONTS 3
static struct {
	TTF_Font    *f;
	SDL_Texture *tex[10];
	int          w[10], h;
} digits[DIGIT_FONTS];

static void digits_free(void)
{
	int i, d;

	for (i = 0; i < DIGIT_FONTS; i++) {
		for (d = 0; d < 10; d++)
			if (digits[i].tex[d]) SDL_DestroyTexture(digits[i].tex[d]);
		memset(&digits[i], 0, sizeof digits[i]);
	}
}

/* The width every digit is given: the widest one's advance. */
static int digit_cell(TTF_Font *f)
{
	int d, cell = 0, minx, maxx, miny, maxy, adv;

	for (d = 0; d < 10; d++)
		if (TTF_GlyphMetrics(f, (Uint16)('0' + d), &minx, &maxx, &miny, &maxy, &adv) == 0 &&
		    adv > cell)
			cell = adv;
	return cell;
}

static int digits_for(SDL_Renderer *r, TTF_Font *f)
{
	static const SDL_Color white = { 255, 255, 255, 255 };
	int i, d, slot = -1;

	for (i = 0; i < DIGIT_FONTS; i++) {
		if (digits[i].f == f) return i;
		if (!digits[i].f && slot < 0) slot = i;
	}
	if (slot < 0) {                      /* all taken: the first makes room */
		for (d = 0; d < 10; d++)
			if (digits[0].tex[d]) SDL_DestroyTexture(digits[0].tex[d]);
		memset(&digits[0], 0, sizeof digits[0]);
		slot = 0;
	}
	for (d = 0; d < 10; d++) {
		SDL_Surface *s = TTF_RenderGlyph_Blended(f, (Uint16)('0' + d), white);

		if (!s) continue;
		digits[slot].tex[d] = SDL_CreateTextureFromSurface(r, s);
		digits[slot].w[d] = s->w;
		digits[slot].h = s->h;
		SDL_FreeSurface(s);
	}
	digits[slot].f = f;
	return slot;
}

/* The next run of `s`: digits one at a time, anything else up to the next
 * digit. Returns its length, and the run in `out`. */
static size_t tab_run(const char *s, char *out, size_t n)
{
	size_t len = 1;

	if (!(*s >= '0' && *s <= '9'))
		while (s[len] && !(s[len] >= '0' && s[len] <= '9')) len++;
	if (len >= n) len = n - 1;
	memcpy(out, s, len);
	out[len] = '\0';
	return len;
}

int ui_text_tabular_width(TTF_Font *f, const char *s)
{
	char run[128];
	int w = 0, cell;

	if (!f || !s) return 0;
	cell = digit_cell(f);
	while (*s) {
		s += tab_run(s, run, sizeof run);
		w += run[0] >= '0' && run[0] <= '9' ? cell : ui_text_width(f, run);
	}
	return w;
}

int ui_text_tabular(SDL_Renderer *r, TTF_Font *f, const char *s, int x, int y,
                    int anchor, SDL_Color col)
{
	char run[128];
	int w, cell, at, k;

	if (!f || !s || !*s) return 0;
	w = ui_text_tabular_width(f, s);
	cell = digit_cell(f);
	k = digits_for(r, f);
	at = anchor == 0 ? x - w / 2 : (anchor > 0 ? x - w : x);
	while (*s) {
		s += tab_run(s, run, sizeof run);
		if (run[0] >= '0' && run[0] <= '9') {
			int d = run[0] - '0';
			SDL_Texture *t = digits[k].tex[d];

			if (t) {
				/* Centered. At the cell's right edge, tried 2026-09-29, a
				 * thin digit closed up on the digit after it and opened a
				 * gap on the other side instead: "- 1:00: 10". */
				SDL_Rect dst = { at + (cell - digits[k].w[d]) / 2, y,
				                 digits[k].w[d], digits[k].h };

				SDL_SetTextureColorMod(t, col.r, col.g, col.b);
				SDL_SetTextureAlphaMod(t, col.a);
				SDL_RenderCopy(r, t, NULL, &dst);
			}
			at += cell;
		} else {
			at += ui_text(r, f, run, at, y, -1, col);
		}
	}
	return w;
}

/* Tuned by eye, and the first is the one that matters - see ui.h.
 *
 * 70 px/s is slow enough to read at arm's length on a three-inch panel and
 * fast enough that a 300px overrun is done in four seconds. The pause at the
 * far end stops the reversal reading as jitter: without it the text arrives
 * and instantly leaves, which looks like a glitch rather than an end. */
#define MQ_FADE_PX     36          /* how far the edges dissolve */
#define MQ_FADE_STEP    3
#define MQ_HOLD_MS   1400          /* stillness before it starts */
#define MQ_END_MS     900          /* stillness at the far end */
#define MQ_SPEED_PXPS  70

/* How far into a ping-pong a given phase has got: still at 0 for a beat, out
 * to `over` at a walking pace, still again at the far end, then back.
 *
 * Shared rather than written twice. A long title scrolling sideways on the
 * shelf and a long description scrolling down a card are the same gesture, and
 * two copies of this arithmetic would drift the moment either was retuned. */
int ui_pingpong(int over, unsigned phase)
{
	int travel = over * 1000 / MQ_SPEED_PXPS;
	unsigned cycle, p;

	if (over <= 0) return 0;
	if (travel < 1) travel = 1;
	cycle = (unsigned)(MQ_HOLD_MS + travel + MQ_END_MS + travel);
	p     = phase % cycle;

	if (p < MQ_HOLD_MS) return 0;
	if (p < (unsigned)(MQ_HOLD_MS + travel))
		return (int)((p - MQ_HOLD_MS) * (unsigned)over / (unsigned)travel);
	if (p < (unsigned)(MQ_HOLD_MS + travel + MQ_END_MS)) return over;
	return over - (int)((p - MQ_HOLD_MS - travel - MQ_END_MS)
	                    * (unsigned)over / (unsigned)travel);
}

int ui_scrollthrough(int cycle, unsigned phase)
{
	int travel = cycle * 1000 / MQ_SPEED_PXPS;
	unsigned lap, p;

	if (cycle <= 0) return 0;
	if (travel < 1) travel = 1;
	lap = (unsigned)(MQ_HOLD_MS + travel);
	p   = phase % lap;
	if (p < MQ_HOLD_MS) return 0;
	return (int)((p - MQ_HOLD_MS) * (unsigned)cycle / (unsigned)travel);
}

/* The same cycle as ui_pingpong, phase for phase - it has to be, or a caller
 * would wake early, costing a frame, or late, holding back a scroll that should
 * already have started. */
unsigned ui_pingpong_wait(int over, unsigned phase)
{
	int travel = over * 1000 / MQ_SPEED_PXPS;
	unsigned cycle, p;

	if (over <= 0) return (unsigned)-1;         /* fits, so it never moves */
	if (travel < 1) travel = 1;
	cycle = (unsigned)(MQ_HOLD_MS + travel + MQ_END_MS + travel);
	p     = phase % cycle;

	if (p < MQ_HOLD_MS) return MQ_HOLD_MS - p;
	if (p < (unsigned)(MQ_HOLD_MS + travel)) return 0;
	if (p < (unsigned)(MQ_HOLD_MS + travel + MQ_END_MS))
		return (unsigned)(MQ_HOLD_MS + travel + MQ_END_MS) - p;
	return 0;
}

/* A clip inside the one the caller set, if it set one: a slice of sliding
 * text must stay inside both. False when nothing of it is left to draw - an
 * empty rect can't be handed to SDL, which reads it as no clip at all. Until
 * 2.1.1 the slices replaced the caller's clip, so a long line in a scrolling
 * card (What's New) drew above and below the card's window. */
static bool clip_within(SDL_Renderer *r, const SDL_Rect *c, SDL_bool had, const SDL_Rect *was)
{
	SDL_Rect in;

	if (!had) { SDL_RenderSetClipRect(r, c); return true; }
	if (!SDL_IntersectRect(c, was, &in)) return false;
	SDL_RenderSetClipRect(r, &in);
	return true;
}

/* TORTOS_FITSPY=1: every string cut to fit, or scrolled because it does not,
 * on stderr - for comparing what two themes cut (the overflow sweep). */
static void fit_spy(TTF_Font *f, const char *s, int room)
{
	static int on = -1;

	if (on < 0) on = getenv("TORTOS_FITSPY") != NULL;
	if (on) fprintf(stderr, "FIT %d>%d %s\n", ui_text_width(f, s), room, s);
}

/* ChaOS: the soonest any line slid since ui_marquee_wait was last asked
 * will move, for a screen that draws only when something changes */
static unsigned g_mq_wait = (unsigned)-1;

unsigned ui_marquee_wait(void)
{
	unsigned w = g_mq_wait;

	g_mq_wait = (unsigned)-1;
	return w;
}

void ui_text_marquee(SDL_Renderer *r, TTF_Font *f, const char *s,
                     int x, int y, int w, unsigned phase, SDL_Color col)
{
	int tw = ui_text_width(f, s);
	int over, off, i;
	SDL_Rect clip, was;
	SDL_bool had;

	if (!f || !s || w <= 0) return;
	if (tw <= w) { ui_text(r, f, s, x, y, -1, col); return; }
	fit_spy(f, s, w);

	over = tw - w;
	off  = ui_pingpong(over, phase);
	{
		unsigned mw = ui_pingpong_wait(over, phase);

		if (mw < g_mq_wait) g_mq_wait = mw;
	}

	/* Nested clips: the caller may already have one, and dropping it would
	 * let this draw outside whatever panel it sits in. */
	had = SDL_RenderIsClipEnabled(r);
	if (had) SDL_RenderGetClipRect(r, &was);
	clip.x = x; clip.y = y;
	clip.w = w; clip.h = TTF_FontHeight(f);
	/* a line read from the right rests at its beginning, which is there */
	if (names_rtl(s)) off = over - off;
	if (!clip_within(r, &clip, had, &was)) { SDL_RenderSetClipRect(r, had ? &was : NULL); return; }

	/* Faded at both edges, and faded in the TEXT rather than by laying a
	 * gradient of the background over it. The background here is a coverflow
	 * with a vignette, not a flat color, so anything painted on top would
	 * show as a band. Fading the glyphs works over whatever is behind them.
	 *
	 * Without it the text is chopped mid-stroke - and on the shelf the left
	 * chop lands right beside the heart, where it reads as damage rather than
	 * as more text.
	 *
	 * EACH SLICE IS DRAWN EXACTLY ONCE, at its own alpha, with the clip
	 * deciding which part of the text lands. The first attempt drew the whole
	 * string at full alpha and then re-drew the edges dimmer on top, which
	 * cannot subtract - blending only adds - and used BLENDMODE_NONE to try to
	 * force it, which replaces the destination wholesale and painted two solid
	 * white blocks where the fades should have been. */
	{
		struct text_entry *e = text_get(r, f, s, col);
		SDL_Rect dst;

		if (!e) { SDL_RenderSetClipRect(r, had ? &was : NULL); return; }
		/* letters taller than the face's (Thai's marks): room for them */
		if (e->dy < 0) clip.y += e->dy;
		if (y + e->dy + e->h > clip.y + clip.h) clip.h = y + e->dy + e->h - clip.y;
		dst.x = x - off; dst.y = y + e->dy; dst.w = e->w; dst.h = e->h;

		/* A FADE MEANS "MORE TEXT THIS WAY", so each side only fades when
		 * there is something hidden on it. Both faded unconditionally at
		 * first, which put a soft left edge on a title resting at its
		 * beginning - nothing was hidden there, and it read as the name
		 * starting halfway through a word.
		 *
		 * The width is the amount hidden, capped. So it grows from nothing as
		 * the text pulls away and shrinks back to nothing as it returns,
		 * which also means neither end pops. */
		int lf = off < MQ_FADE_PX ? off : MQ_FADE_PX;
		int rf = (over - off) < MQ_FADE_PX ? (over - off) : MQ_FADE_PX;

		clip.x = x + lf;
		clip.w = w - lf - rf;
		if (clip.w > 0 && clip_within(r, &clip, had, &was)) {
			SDL_SetTextureAlphaMod(e->tex, col.a);
			SDL_RenderCopy(r, e->tex, NULL, &dst);
		}

		for (i = 0; i < lf; i += MQ_FADE_STEP) {
			SDL_SetTextureAlphaMod(e->tex, (Uint8)(col.a * i / lf));
			clip.x = x + i;
			clip.w = lf - i < MQ_FADE_STEP ? lf - i : MQ_FADE_STEP;
			if (clip_within(r, &clip, had, &was)) SDL_RenderCopy(r, e->tex, NULL, &dst);
		}
		for (i = 0; i < rf; i += MQ_FADE_STEP) {
			int sw = rf - i < MQ_FADE_STEP ? rf - i : MQ_FADE_STEP;

			SDL_SetTextureAlphaMod(e->tex, (Uint8)(col.a * i / rf));
			clip.x = x + w - sw - i;
			clip.w = sw;
			if (clip_within(r, &clip, had, &was)) SDL_RenderCopy(r, e->tex, NULL, &dst);
		}
		SDL_SetTextureAlphaMod(e->tex, 255);
	}
	SDL_RenderSetClipRect(r, had ? &was : NULL);
}

void ui_fit_text(TTF_Font *f, const char *src, char *dst, size_t dstn,
                 int maxw)
{
	size_t n, len;

	snprintf(dst, dstn, "%s", src ? src : "");
	/* a name cut by the buffer keeps its last character whole */
	for (n = len = strlen(dst); n > 0 && ((unsigned char)dst[n - 1] & 0xC0) == 0x80; n--) ;
	if (n > 0 && (unsigned char)dst[n - 1] >= 0xC0) {
		int k;

		ul_char(dst + n - 1, &k);
		if (n - 1 + (size_t)k != len) dst[len = n - 1] = '\0';
	}
	if (!f || ui_text_width(f, dst) <= maxw) return;
	fit_spy(f, dst, maxw);

	n = len;
	/* Letters names.c lays out cost more to measure: halfway each time finds
	 * near where it fits, and the steps below take it from there */
	if (px_missing(f, dst)) {
		char try[512];
		size_t lo = 0, hi = len;

		while (hi - lo > 8 && len < sizeof try - 4) {
			size_t mid = (lo + hi) / 2;

			while (mid > lo && ((unsigned char)dst[mid] & 0xC0) == 0x80) mid--;
			if (mid <= lo) break;
			memcpy(try, dst, mid);
			memcpy(try + mid, "...", 4);
			if (ui_text_width(f, try) <= maxw) lo = mid; else hi = mid;
		}
		n = hi;
	}
	while (n > 0) {
		int k;

		n--;
		while (n > 0 && ((unsigned char)dst[n] & 0xC0) == 0x80) n--;
		if (ul_mark(ul_char(dst + n, &k)) && n > 0) continue;   /* never a letter without its marks */
		if (n + 3 >= dstn) continue;
		{
			char keep[4];

			/* The rest is kept until the dots are known to fit: a mark's
			 * bytes are looked at above */
			memcpy(keep, dst + n, 4);
			memcpy(dst + n, "...", 4);
			if (ui_text_width(f, dst) <= maxw) return;
			memcpy(dst + n, keep, 4);
		}
	}
	dst[0] = '\0';
}

void ui_glow(SDL_Renderer *r, const SDL_Rect *rect, unsigned rgb, int alpha,
             float spread)
{
	SDL_Rect dst;
	int gw, gh;
	if (!glow_tex || px_on) return;      /* ChaOS Pixel Burst: no soft light */
	gw = (int)(rect->w * spread);
	gh = (int)(rect->h * spread);
	dst.x = rect->x + rect->w / 2 - gw / 2;
	dst.y = rect->y + rect->h / 2 - gh / 2;
	dst.w = gw;
	dst.h = gh;
	SDL_SetTextureColorMod(glow_tex, (Uint8)(rgb >> 16), (Uint8)(rgb >> 8), (Uint8)rgb);
	SDL_SetTextureAlphaMod(glow_tex, (Uint8)alpha);
	SDL_RenderCopy(r, glow_tex, NULL, &dst);
}

/* How much of a band the boundary between two colors eats at its widest, in
 * band widths, half of it on each side.
 *
 * WIDEST IS HALFWAY THROUGH A MOVE, AND ZERO AT REST - see rail_blend. At 0
 * throughout, the bands are hard and a crisp edge wipes across the marker as it
 * moves; at 1 the strip is one long gradient. 0.40 gives the moving edge about
 * 30px of a 76px marker, which reads as a blend rather than as a seam. */
#define RAIL_BLEND 0.40f

/* The blend width for a marker `index` items along, which is RAIL_BLEND only
 * in the middle of a move and nothing at all at rest.
 *
 * A MARKER AT REST IS EXACTLY ONE BAND WIDE, SO ITS EDGES SIT ON THE
 * BOUNDARIES. A blend straddling those tints a resting marker with the system
 * before it and the system after it - about a pixel of each on the device,
 * which Eric spotted on 2026-09-17, and no width setting can fix it because the
 * contamination is where the marker ENDS, not how wide the ramp is.
 *
 * Nothing needs softening at rest either: the softening exists for the edge
 * that sweeps across during a move, and at rest there is no edge, only one
 * band filling the window. So the width follows the distance between bands -
 * triangular, zero at both ends, so the ramp hardens back to nothing as the
 * move lands, exactly as it grew out of nothing when it left. */
static float rail_blend(float index)
{
	float f = index - floorf(index);

	return RAIL_BLEND * (1.0f - fabsf(2.0f * f - 1.0f));
}

static unsigned rgb_mix(unsigned a, unsigned b, float t)
{
	unsigned out = 0;
	int i;

	for (i = 16; i >= 0; i -= 8) {
		float x = (float)((a >> i) & 0xff);
		float y = (float)((b >> i) & 0xff);

		out |= (unsigned)(int)(x + (y - x) * t + 0.5f) << i;
	}
	return out;
}

/* The color the strip carries `x` items along it.
 *
 * THE STRIP IS FIXED TO THE TRACK AND THE MARKER IS A WINDOW ONTO IT. Eric's
 * idea, 2026-09-17: a line made of every system's color in order, invisible
 * except where the marker is. So the color is a function of WHERE ON THE TRACK
 * a pixel is, never of where the marker is - which is what makes the wrap come
 * out right for free. Mid-wrap the marker's remains at the far end still sit
 * over the last system's band while its copy at the near end sits over the
 * first system's, so the two stubs are correctly different colors without
 * anything being told that a wrap is happening.
 *
 * Bands are one item wide and the marker is one band wide, so at rest it
 * covers exactly its own system's band, pure to both edges. A rail whose marker
 * is WIDER than a band, which is any long list, covers several: that is only
 * ever the games rail, where every item carries its system's color and the
 * whole strip is one color anyway.
 *
 * `blend` is a width, not a switch: at zero the bands meet at a hard edge and
 * neither division below is reached. */
static unsigned rail_hue_at(float x, int count, float blend,
                            ui_rail_hue hue, void *ctx)
{
	int i = (int)floorf(x);
	float f = x - (float)i;

	i = ((i % count) + count) % count;
	/* Half the blend sits above the boundary and half below it, so the mix is
	 * exactly even where two bands meet. */
	if (f < blend * 0.5f)
		return rgb_mix(hue(ctx, i), hue(ctx, (i - 1 + count) % count),
		               0.5f - f / blend);
	if (f > 1.0f - blend * 0.5f)
		return rgb_mix(hue(ctx, i), hue(ctx, (i + 1) % count),
		               0.5f - (1.0f - f) / blend);
	return hue(ctx, i);
}

/* One marker, cut down to its track and colored by what it is over.
 *
 * Clipped rather than kept inside, because the rail describes a RING: the shelf
 * wraps, so the marker has to be able to leave by one end while the copy a lap
 * behind it arrives at the other. Both are handed over as whole rectangles and
 * the track decides how much of each is seen.
 *
 * `t0` and `dir` say where the strip's origin is relative to the rectangle:
 * the horizontal rail counts from the track's left edge, the vertical one from
 * its BOTTOM, because that is where its first item sits.
 *
 * Runs of one color are filled as one rectangle, so a rail nobody is moving -
 * and every rail whose items share a color, which is every games rail - still
 * costs the single fill it always did. */
/* Pixel Burst's track: dashes of the outline colour, 8 on and 4 off. */
static void px_track(SDL_Renderer *r, const SDL_Rect *t, bool vertical)
{
	int len = vertical ? t->h : t->w, k;

	SDL_SetRenderDrawColor(r, 0x3A, 0x34, 0x46, 255);
	for (k = 0; k < len; k += 12) {
		int n = len - k < 8 ? len - k : 8;
		SDL_Rect d = vertical ? (SDL_Rect){ t->x, t->y + k, t->w, n }
		                      : (SDL_Rect){ t->x + k, t->y, n, t->h };
		SDL_RenderFillRect(r, &d);
	}
}

static void rail_seg(SDL_Renderer *r, const SDL_Rect *track, SDL_Rect seg,
                     bool vertical, float step, float blend, int count,
                     unsigned flat, ui_rail_hue hue, void *ctx)
{
	SDL_Rect q;
	int len, k, run = 0;
	unsigned held = flat;

	if (!SDL_IntersectRect(track, &seg, &q)) return;
	if (px_on) {
		/* Pixel Burst: one flat orange block, no hue run. */
		SDL_SetRenderDrawColor(r, 0xFF, 0x7A, 0x2F, 255);
		SDL_RenderFillRect(r, &q);
		return;
	}
	len = vertical ? q.h : q.w;
	for (k = 0; k <= len; k++) {
		unsigned rgb = held;

		if (k < len && hue) {
			int t = vertical ? track->y + track->h - 1 - (q.y + k)
			                 : q.x + k - track->x;

			/* THE PIXEL'S CENTER, NOT ITS NEAR EDGE, and the half is
			 * load-bearing rather than tidy. The marker's rectangle is
			 * rounded to whole pixels and the bands are not, so wherever
			 * round(i * step) lands BELOW i * step - four of the eleven
			 * systems, and the second position once Favorites makes it
			 * twelve - the marker's first pixel starts just inside the
			 * previous band and comes out that system's color. One pixel,
			 * spotted on the device 2026-09-17. A pixel covers [t, t+1),
			 * so asking what is under its middle answers for the pixel
			 * rather than for the boundary it happens to start on. */
			rgb = rail_hue_at(((float)t + 0.5f) / step, count, blend,
			                  hue, ctx);
		}
		if (k == 0) { held = rgb; continue; }
		if (k < len && rgb == held) continue;
		SDL_SetRenderDrawColor(r, (Uint8)(held >> 16), (Uint8)(held >> 8),
		                       (Uint8)held, 235);
		SDL_RenderFillRect(r, vertical
			? &(SDL_Rect){ q.x, q.y + run, q.w, k - run }
			: &(SDL_Rect){ q.x + run, q.y, k - run, q.h });
		run = k;
		held = rgb;
	}
}

/* How far along a track of `track_len` the marker sits, in pixels from the
 * track's start, with one lap of the ring returned in the same units.
 *
 * `index` IS CONTINUOUS AND COMES FROM cf.pos, not from a cursor. The cursor
 * changes the instant a button goes down and the cards take the whole of
 * ANIM_MS to follow, so a rail drawn from it does not merely jump - it jumps
 * EARLY, arriving while the shelf is still setting off. The same fault the
 * system name had before cf_label, and cf.pos is the same answer.
 *
 * At whole numbers this is the integer version's own answer to within the
 * rounding - the first item against the near end, the last flush against the
 * far one - so nothing moved at rest when it changed.
 *
 * Taken modulo the lap because `pos` runs PAST the ends and is put back by
 * step_anim only once the move lands: a wrap carries the marker off the end it
 * left by, and the caller's copy one lap behind brings it back on at the other.
 * A lap is count steps, not the track: the last item is flush with the end, so
 * there is one more step to travel before the first item comes round again. */
static float rail_at(float index, int count, int track_len, int seg_len,
                     float *lap)
{
	float step = (float)(track_len - seg_len) / (float)(count - 1);
	float p = step * (float)count;
	float o = fmodf(index * step, p);

	if (o < 0.0f) o += p;
	*lap = p;
	return o;
}

void ui_rail(SDL_Renderer *r, int screen_w, int screen_h, float index, int count,
             unsigned rgb, ui_rail_hue hue, void *ctx)
{
	/* Grown upward from where the old 3px bar's bottom edge sat, so matching
	 * the settings line's weight did not also move the rail. */
	int h = UI_BAR_H, y = screen_h - 23 - h;
	int track_x = 90, track_w = screen_w - track_x * 2;
	SDL_Rect track;
	int seg_w, off, lap;
	float o, fl, step, blend;

	if (count <= 1) return;
	seg_w = track_w / count;
	if (seg_w < 18) seg_w = 18;
	o = rail_at(index, count, track_w, seg_w, &fl);
	step = fl / (float)count;
	blend = rail_blend(index);
	/* Rounded to whole pixels HERE rather than compared as floats below: at
	 * rest on the last item the offset is the track's far end to within a
	 * rounding error either way, and a float comparison would draw the wrapped
	 * copy on one side of that error and not the other - a second marker
	 * appearing at the near end of a long list for no reason. */
	off = (int)(o + 0.5f);
	lap = (int)(fl + 0.5f);
	track = (SDL_Rect){ track_x, y, track_w, h };

	SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
	/* The track carries twice the weight it used to, so it takes less alpha to
	 * say the same thing; brighter than this and an empty rail reads as a
	 * drawn element rather than as the absence of one. */
	if (px_on) px_track(r, &track, false);
	else {
		SDL_SetRenderDrawColor(r, 255, 255, 255, 16);
		SDL_RenderFillRect(r, &track);
	}
	rail_seg(r, &track, (SDL_Rect){ track_x + off, y, seg_w, h },
	         false, step, blend, count, rgb, hue, ctx);
	/* Only while the marker overhangs the far end, which is the only time the
	 * copy has anything to show. On a shelf whose segments tile the track -
	 * eleven systems, where a segment is one step wide - the two are exactly
	 * complementary and the marker crosses the seam without a break. On a long
	 * shelf a segment is many steps wide, so a stub shows at each end for the
	 * length of that one move; that seam is a genuine discontinuity in the
	 * list, and showing where it goes beats teleporting across it. */
	if (off > track_w - seg_w)
		rail_seg(r, &track, (SDL_Rect){ track_x + off - lap, y, seg_w, h },
		         false, step, blend, count, rgb, hue, ctx);
}

void ui_rail_v(SDL_Renderer *r, int screen_w, int screen_h, float index, int count,
               unsigned rgb, ui_rail_hue hue, void *ctx)
{
	int w = UI_BAR_H, x = 23;
	int track_y = 90, track_h = screen_h - track_y * 2;
	SDL_Rect track;
	int seg_h, off, lap, end;
	float o, fl, step, blend;

	(void)screen_w;
	if (count <= 1) return;
	seg_h = track_h / count;
	if (seg_h < 18) seg_h = 18;
	o = rail_at(index, count, track_h, seg_h, &fl);
	off = (int)(o + 0.5f);
	lap = (int)(fl + 0.5f);
	step = fl / (float)count;
	blend = rail_blend(index);
	/* Inverted: the first item sits at the BOTTOM and the last at the top, so
	 * the indicator travels the same way the shelf does. A rail that runs
	 * top-down under a shelf that runs bottom-up moves opposite the thumb.
	 * Which is all the inversion is - the offset is still measured from the
	 * first item, it is just subtracted from the far end rather than added to
	 * the near one. */
	end = track_y + track_h - seg_h;
	track = (SDL_Rect){ x, track_y, w, track_h };

	SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
	if (px_on) px_track(r, &track, true);
	else {
		SDL_SetRenderDrawColor(r, 255, 255, 255, 16);
		SDL_RenderFillRect(r, &track);
	}
	rail_seg(r, &track, (SDL_Rect){ x, end - off, w, seg_h },
	         true, step, blend, count, rgb, hue, ctx);
	if (off > track_h - seg_h)
		rail_seg(r, &track, (SDL_Rect){ x, end - off + lap, w, seg_h },
		         true, step, blend, count, rgb, hue, ctx);
}

void ui_round_rect(SDL_Renderer *r, const SDL_Rect *q, int radius, SDL_Color col)
{
	int y;

	if (q->w <= 0 || q->h <= 0) return;
	if (radius * 2 > q->w) radius = q->w / 2;
	if (radius * 2 > q->h) radius = q->h / 2;
	if (radius < 0) radius = 0;

	SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(r, col.r, col.g, col.b, col.a);
	/* ChaOS Pixel Burst: corners cut in steps of whole pixels, two steps at
	 * most, rather than rounded: the logo's handheld's corners */
	if (px_on) {
		int s = radius >= 8 ? 4 : radius >= 2 ? 2 : 0;

		if (!s) { SDL_RenderFillRect(r, q); return; }
		SDL_RenderFillRect(r, &(SDL_Rect){ q->x + s * 2, q->y, q->w - s * 4, s });
		SDL_RenderFillRect(r, &(SDL_Rect){ q->x + s, q->y + s, q->w - s * 2, s });
		SDL_RenderFillRect(r, &(SDL_Rect){ q->x, q->y + s * 2, q->w, q->h - s * 4 });
		SDL_RenderFillRect(r, &(SDL_Rect){ q->x + s, q->y + q->h - s * 2, q->w - s * 2, s });
		SDL_RenderFillRect(r, &(SDL_Rect){ q->x + s * 2, q->y + q->h - s, q->w - s * 4, s });
		return;
	}
	SDL_RenderFillRect(r, &(SDL_Rect){ q->x, q->y + radius, q->w, q->h - radius * 2 });
	for (y = 0; y < radius; y++) {
		int dy = radius - y;
		int dx = radius - (int)(sqrt((double)(radius * radius - dy * dy)) + 0.5);
		SDL_RenderFillRect(r, &(SDL_Rect){ q->x + dx, q->y + y, q->w - dx * 2, 1 });
		SDL_RenderFillRect(r, &(SDL_Rect){ q->x + dx, q->y + q->h - 1 - y,
		                                   q->w - dx * 2, 1 });
	}
}

/* ChaOS: the panel's border, a gradient (the maintainer, 2026-12-24, from
 * pictures: "half the last one"): UI_PANEL_BORDER pixels inside the panel's
 * outline, the accent solid where it meets the box and clear at the outline,
 * in even steps, round the corners too. It was solid, twelve pixels, and
 * read heavy.
 *
 * The straight sides are a fill a step. A corner is worked out pixel by pixel,
 * so it is made once for a radius and a color and kept: a menu redraws every
 * frame. Its picture holds the border and the box both, so that no edge is
 * blended twice. */
#define PANEL_BOX_R 22
#define PANEL_BOX_G 24
#define PANEL_BOX_B 32
/* Opaque enough that a card title behind it does not ghost through the
 * list, which at 95% it did. Lifted off the background's own near-black:
 * at 10,11,16 the panel was a hole in the screen rather than a surface on
 * it, and every row drawn on it inherited that as looking unlit. */
#define PANEL_BOX_A 252
#define PANEL_CORNERS 6

static struct panel_corner {
	SDL_Texture *tex;
	SDL_Renderer *r;
	int inner;          /* the box's own radius; the picture is this and the border */
	unsigned border;
	bool box;
	unsigned used;
} g_corner[PANEL_CORNERS];
static unsigned g_corner_clock;

static void panel_corners_free(void)
{
	int i;

	for (i = 0; i < PANEL_CORNERS; i++)
		if (g_corner[i].tex) SDL_DestroyTexture(g_corner[i].tex);
	memset(g_corner, 0, sizeof g_corner);
}

static struct { int mark; unsigned edge; int edge_a; } g_edge = { -1, 0, 255 };

void ui_panel_edge(int mark, unsigned edge, int edge_a)
{
	if (g_edge.mark == mark && g_edge.edge == edge && g_edge.edge_a == edge_a) return;
	g_edge.mark = mark;
	g_edge.edge = edge;
	g_edge.edge_a = edge_a;
	panel_corners_free();     /* they are kept by the color asked for */
}

static bool edged(unsigned border) { return g_edge.mark >= 0 && border == (unsigned)g_edge.mark; }
void ui_panel_glow(SDL_Renderer *r, const SDL_Rect *q, unsigned border)
{
	/* Round the panel alone: under it, all but opaque, the glow isn't seen, and there it
	 * was half of all that a tall menu painted (2027-01-02). One and a half times the
	 * panel, it is the whole screen; what is past its edges is left out by the GPU */
	const int in = 24;      /* past the border and the corners' round */
	const SDL_Rect hole = { q->x + in, q->y + in, q->w - in * 2, q->h - in * 2 };
	int w = 0, h = 0, i;
	SDL_Texture *to = SDL_GetRenderTarget(r);

	if (edged(border) || ui_glass()) return;      /* glass has its shadow */
	if (to) SDL_QueryTexture(to, NULL, NULL, &w, &h);
	else SDL_GetRendererOutputSize(r, &w, &h);
	if (hole.w <= 0 || hole.h <= 0 || w <= 0 || h <= 0 || SDL_RenderIsClipEnabled(r)) { ui_glow(r, q, border, 60, 1.5f); return; }
	{
		const SDL_Rect part[4] = {
			{ 0, 0, w, hole.y }, { 0, hole.y + hole.h, w, h - hole.y - hole.h },
			{ 0, hole.y, hole.x, hole.h }, { hole.x + hole.w, hole.y, w - hole.x - hole.w, hole.h },
		};

		for (i = 0; i < 4; i++) {
			if (part[i].w <= 0 || part[i].h <= 0) continue;
			SDL_RenderSetClipRect(r, &part[i]);
			ui_glow(r, q, border, 60, 1.5f);
		}
		SDL_RenderSetClipRect(r, NULL);
	}
}

/* The top left corner, `inner` + the border on a side */
static SDL_Texture *panel_corner_tex(SDL_Renderer *r, int inner, unsigned border, bool box)
{
	const int bw = UI_PANEL_BORDER, n = inner + bw;
	const double edge_k = edged(border) ? g_edge.edge_a / 255.0 : 1.0;
	const unsigned edge = edged(border) ? g_edge.edge : border;
	SDL_Surface *s;
	SDL_Texture *t;
	int i, x, y, at = 0;

	for (i = 0; i < PANEL_CORNERS; i++) {
		struct panel_corner *c = &g_corner[i];

		if (c->tex && c->r == r && c->inner == inner && c->border == border && c->box == box) {
			c->used = ++g_corner_clock;
			return c->tex;
		}
		if (!c->tex || (g_corner[at].tex && c->used < g_corner[at].used)) at = i;
	}
	s = SDL_CreateRGBSurfaceWithFormat(0, n, n, 32, SDL_PIXELFORMAT_ARGB8888);
	if (!s) return NULL;
	for (y = 0; y < n; y++) {
		Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + (size_t)y * s->pitch);

		for (x = 0; x < n; x++) {
			/* from the box's edge: past it is the border */
			double dx = n - (x + 0.5), dy = n - (y + 0.5);
			double out = sqrt(dx * dx + dy * dy) - inner;
			double in = 0.5 - out;                      /* the box's share of this pixel */
			double ba = out > bw ? 0.0 : ui_border_at(out, bw) * edge_k, a, k;
			int cr = (int)(edge >> 16) & 255, cg = (int)(edge >> 8) & 255, cb = (int)edge & 255;

			in = in < 0.0 ? 0.0 : in > 1.0 ? 1.0 : in;
			if (box) {
				a = in * PANEL_BOX_A / 255.0 + (1.0 - in) * ba;
				k = a > 0.0 ? in * PANEL_BOX_A / 255.0 / a : 0.0;
				cr = (int)(cr + (PANEL_BOX_R - cr) * k + 0.5);
				cg = (int)(cg + (PANEL_BOX_G - cg) * k + 0.5);
				cb = (int)(cb + (PANEL_BOX_B - cb) * k + 0.5);
			} else {
				a = (1.0 - in) * ba;
			}
			row[x] = (Uint32)(a * 255.0 + 0.5) << 24 | (Uint32)cr << 16 | (Uint32)cg << 8 | (Uint32)cb;
		}
	}
	t = SDL_CreateTextureFromSurface(r, s);
	SDL_FreeSurface(s);
	if (!t) return NULL;
	if (g_corner[at].tex) SDL_DestroyTexture(g_corner[at].tex);
	g_corner[at] = (struct panel_corner){ t, r, inner, border, box, ++g_corner_clock };
	return t;
}

/* `q` the outline, `inner` the box's radius, `box` whether it is filled */
static void panel_draw(SDL_Renderer *r, const SDL_Rect *q, int inner, unsigned border,
                       bool box, SDL_BlendMode mode)
{
	const int bw = UI_PANEL_BORDER;
	const unsigned edge = edged(border) ? g_edge.edge : border;
	const double edge_k = edged(border) ? g_edge.edge_a : 255;
	const Uint8 cr = (Uint8)(edge >> 16), cg = (Uint8)(edge >> 8), cb = (Uint8)edge;
	SDL_Texture *t;
	int n, i;

	if (q->w < bw * 2 + 2 || q->h < bw * 2 + 2) return;
	if (inner > q->w / 2 - bw) inner = q->w / 2 - bw;
	if (inner > q->h / 2 - bw) inner = q->h / 2 - bw;
	if (inner < 0) inner = 0;
	n = inner + bw;

	SDL_SetRenderDrawBlendMode(r, mode);
	for (i = 0; i < bw; i++) {
		Uint8 a = (Uint8)(ui_border_at(bw - i - 0.5, bw) * edge_k + 0.5);

		SDL_SetRenderDrawColor(r, cr, cg, cb, a);
		SDL_RenderFillRect(r, &(SDL_Rect){ q->x + n, q->y + i, q->w - n * 2, 1 });
		SDL_RenderFillRect(r, &(SDL_Rect){ q->x + n, q->y + q->h - 1 - i, q->w - n * 2, 1 });
		SDL_RenderFillRect(r, &(SDL_Rect){ q->x + i, q->y + n, 1, q->h - n * 2 });
		SDL_RenderFillRect(r, &(SDL_Rect){ q->x + q->w - 1 - i, q->y + n, 1, q->h - n * 2 });
	}
	if (box) {
		SDL_SetRenderDrawColor(r, PANEL_BOX_R, PANEL_BOX_G, PANEL_BOX_B, PANEL_BOX_A);
		/* three pieces, none over another: it is not quite opaque */
		SDL_RenderFillRect(r, &(SDL_Rect){ q->x + bw, q->y + n, q->w - bw * 2, q->h - n * 2 });
		if (inner > 0) {
			SDL_RenderFillRect(r, &(SDL_Rect){ q->x + n, q->y + bw, q->w - n * 2, inner });
			SDL_RenderFillRect(r, &(SDL_Rect){ q->x + n, q->y + q->h - n, q->w - n * 2, inner });
		}
	}
	SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
	if (!(t = panel_corner_tex(r, inner, border, box))) return;
	SDL_SetTextureBlendMode(t, mode);
	for (i = 0; i < 4; i++) {
		SDL_Rect d = { i & 1 ? q->x + q->w - n : q->x, i & 2 ? q->y + q->h - n : q->y, n, n };

		SDL_RenderCopyEx(r, t, NULL, &d, 0.0, NULL,
		                 (SDL_RendererFlip)((i & 1 ? SDL_FLIP_HORIZONTAL : 0) | (i & 2 ? SDL_FLIP_VERTICAL : 0)));
	}
}

/* ---- ChaOS: Glass ---------------------------------------------------------
 * Each piece is painted once for its size and kept: a frame is a copy of it. */
#define GLASS_KEPT 10
static int g_glass_mat;
static struct glass_kept {
	SDL_Texture *tex;
	SDL_Renderer *r;
	int w, h, rad, kind;     /* kind: 0 a panel, 1 a pill, 2 a lit one; 4 more, Pixel Burst's */
	unsigned used;
} g_gk[GLASS_KEPT];
static unsigned g_gk_clock;

static void glass_free(void)
{
	int i;

	for (i = 0; i < GLASS_KEPT; i++) if (g_gk[i].tex) SDL_DestroyTexture(g_gk[i].tex);
	memset(g_gk, 0, sizeof g_gk);
}

void ui_set_glass(int mat)
{
	if (mat < 0 || mat >= GLASS_ALL) mat = GLASS_OFF;
	if (mat == g_glass_mat) return;
	glass_free();
	g_glass_mat = mat;
}

int ui_glass(void) { return g_glass_mat; }

static SDL_Texture *glass_tex(SDL_Renderer *r, int w, int h, int rad, int kind)
{
	const int W = w + GLASS_PAD * 2, H = h + GLASS_PAD * 2;
	SDL_Texture *t;
	uint32_t *px;
	int i, at = 0;

	if (px_on) kind += 4;
	for (i = 0; i < GLASS_KEPT; i++) {
		struct glass_kept *k = &g_gk[i];

		if (k->tex && k->r == r && k->w == w && k->h == h && k->rad == rad && k->kind == kind) {
			k->used = ++g_gk_clock;
			return k->tex;
		}
		if (g_gk[at].tex && (!k->tex || k->used < g_gk[at].used)) at = i;
	}
	if (w < 8 || h < 8 || !(px = malloc((size_t)W * H * sizeof *px))) return NULL;
	if (kind > 4) glass_pill_px(px, w, h, g_glass_mat, kind == 6);
	else if (kind == 4) glass_panel_px(px, w, h, g_glass_mat);
	else if (kind) glass_pill(px, w, h, rad, g_glass_mat, kind == 2);
	else glass_panel(px, w, h, rad, g_glass_mat);
	if ((t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, W, H)))
		SDL_UpdateTexture(t, NULL, px, W * (int)sizeof *px);
	free(px);
	if (!t) return NULL;
	if (g_gk[at].tex) SDL_DestroyTexture(g_gk[at].tex);
	g_gk[at] = (struct glass_kept){ t, r, w, h, rad, kind, ++g_gk_clock };
	return t;
}

void ui_glass_pill(SDL_Renderer *r, const SDL_Rect *q, int radius, bool lit, int alpha)
{
	/* its two ends and a column between, stretched: a row's width changes as
	 * a cover beside it does, and its height between two kinds of row */
	const int cap = GLASS_PAD + radius + 4, body = (cap - GLASS_PAD) * 2 + 8, h = (q->h + 2) / 4 * 4;
	SDL_Texture *t;
	int y = q->y - GLASS_PAD, H = q->h + GLASS_PAD * 2, left = q->x - GLASS_PAD, W = q->w + GLASS_PAD * 2;

	if (!ui_glass() || alpha <= 0 || W < cap * 2 || !(t = glass_tex(r, body, h, radius, lit ? 2 : 1))) return;
	SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
	SDL_SetTextureAlphaMod(t, (Uint8)(alpha > 255 ? 255 : alpha));
	SDL_RenderCopy(r, t, &(SDL_Rect){ 0, 0, cap, h + GLASS_PAD * 2 }, &(SDL_Rect){ left, y, cap, H });
	SDL_RenderCopy(r, t, &(SDL_Rect){ cap + 2, 0, 2, h + GLASS_PAD * 2 }, &(SDL_Rect){ left + cap, y, W - cap * 2, H });
	SDL_RenderCopy(r, t, &(SDL_Rect){ body + GLASS_PAD * 2 - cap, 0, cap, h + GLASS_PAD * 2 }, &(SDL_Rect){ left + W - cap, y, cap, H });
}

static void panel_any(SDL_Renderer *r, const SDL_Rect *q, int radius, unsigned border,
                      SDL_BlendMode mode)
{
	if (ui_glass()) {
		SDL_Texture *t = glass_tex(r, q->w, q->h, radius, 0);

		if (t) {
			SDL_SetTextureBlendMode(t, mode);
			SDL_RenderCopy(r, t, NULL, &(SDL_Rect){ q->x - GLASS_PAD, q->y - GLASS_PAD, q->w + GLASS_PAD * 2, q->h + GLASS_PAD * 2 });
			return;
		}
	}
	/* ChaOS Pixel Burst: a cream rim, the logo's dark outline inside it, and
	 * the logo's ground: the handheld's body, cut corners and all */
	if (px_on) {
		SDL_Rect o = { q->x + 4, q->y + 4, q->w - 8, q->h - 8 };
		SDL_Rect f = { q->x + 10, q->y + 10, q->w - 20, q->h - 20 };

		ui_round_rect(r, q, 16, (SDL_Color){ 0xF4, 0xEA, 0xD5, 255 });
		ui_round_rect(r, &o, 16, (SDL_Color){ 0x3A, 0x34, 0x46, 255 });
		ui_round_rect(r, &f, 8, (SDL_Color){ 0x17, 0x15, 0x1C, 252 });
		return;
	}
	panel_draw(r, q, radius - UI_PANEL_BORDER, border, true, mode);
}

void ui_panel(SDL_Renderer *r, const SDL_Rect *q, int radius, unsigned border)
{
	panel_any(r, q, radius, border, SDL_BLENDMODE_BLEND);
}

void ui_panel_layer(SDL_Renderer *r, const SDL_Rect *q, int radius, unsigned border)
{
	panel_any(r, q, radius, border, SDL_BLENDMODE_NONE);
}

void ui_panel_ring(SDL_Renderer *r, const SDL_Rect *q, int radius, unsigned border)
{
	panel_draw(r, q, radius - UI_PANEL_BORDER, border, false, SDL_BLENDMODE_BLEND);
}

void ui_panel_frame(SDL_Renderer *r, const SDL_Rect *in, unsigned border)
{
	const int bw = UI_PANEL_BORDER;
	SDL_Rect q = { in->x - bw, in->y - bw, in->w + bw * 2, in->h + bw * 2 };

	if (px_on) {            /* Pixel Burst: solid, its corners cut */
		ui_round_rect(r, &q, bw, (SDL_Color){
			(Uint8)(border >> 16), (Uint8)(border >> 8), (Uint8)border, 255 });
		return;
	}
	panel_draw(r, &q, 0, border, false, SDL_BLENDMODE_BLEND);
}

unsigned ui_mix(unsigned a, unsigned b, float t)
{
	int ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255;
	int br = (b >> 16) & 255, bg = (b >> 8) & 255, bb = b & 255;
	int rr = (int)(ar + (br - ar) * t);
	int rg = (int)(ag + (bg - ag) * t);
	int rb = (int)(ab + (bb - ab) * t);
	return ((unsigned)rr << 16) | ((unsigned)rg << 8) | (unsigned)rb;
}

/* ---- the generated card ------------------------------------------------- */

#define CARD_W 512
#define CARD_H 656
#define CARD_RADIUS 22

static void round_corners(SDL_Surface *s, int radius)
{
	int x, y;
	for (y = 0; y < radius; y++) {
		Uint32 *top = (Uint32 *)((Uint8 *)s->pixels + (size_t)y * s->pitch);
		Uint32 *bot = (Uint32 *)((Uint8 *)s->pixels + (size_t)(s->h - 1 - y) * s->pitch);
		for (x = 0; x < radius; x++) {
			int dx = radius - x, dy = radius - y;
			if (dx * dx + dy * dy > radius * radius) {
				top[x] = 0; top[s->w - 1 - x] = 0;
				bot[x] = 0; bot[s->w - 1 - x] = 0;
			}
		}
	}
}

static void blit_line(SDL_Surface *dst, TTF_Font *f, const char *line, int *y,
                      int x)
{
	int dy, h = 0;
	SDL_Surface *t = ui_line(f, line, UI_TEXT, true, &dy);
	if (!t) return;
	/* as far apart as the face's own lines, whatever the letters' height */
	if (px_missing(f, line)) TTF_SizeUTF8(f, "H", NULL, &h);
	SDL_BlitSurface(t, NULL, dst,
	                &(SDL_Rect){ x < 0 ? (dst->w - t->w) / 2 : x, *y + dy, 0, 0 });
	*y += (h ? h : t->h) + 4;
	SDL_FreeSurface(t);
}

/* Break a title across lines that fit the card. `x` is where each line starts,
 * or -1 to center them. The line is built by appending in place and undoing the
 * append when it no longer fits, so there is no second buffer that could
 * truncate the first. Returns the y below the last line, which is where a rule
 * under the title goes. */
static int draw_wrapped(SDL_Surface *dst, TTF_Font *f, const char *title,
                        int box_w, int top_y, int x)
{
	char line[256], one[512];
	const char *p = one;
	int y = top_y, lines = 0;
	size_t k = 0;

	/* one space between words, however many the name has */
	for (; *title && k < sizeof one - 1; title++)
		if (*title != ' ' || (k && one[k - 1] != ' ')) one[k++] = *title;
	one[k] = '\0';

	/* As many words as fit, a word too long for the card broken where it
	 * fits, and a Japanese or Chinese title, which has no spaces, between
	 * its characters */
	while (lines < 4) {
		size_t len, i, good = 0, fit = 0;

		while (*p == ' ') p++;
		if (!(len = strlen(p))) break;
		for (i = 0; i < len; ) {
			size_t to = ul_next(p, i, len);

			if (to >= sizeof line) break;
			memcpy(line, p, to);
			line[to] = '\0';
			/* a space may hang over the edge */
			if (p[to - 1] != ' ' && ui_line_width(f, line, true) > box_w) break;
			fit = i = to;
			if (!p[i] || p[i] == ' ' || ul_break(p, i)) good = i;
		}
		if (!good) good = fit ? fit : ul_next(p, 0, len < sizeof line - 1 ? len : sizeof line - 1);
		memcpy(line, p, good);
		line[good] = '\0';
		while (good > 1 && line[good - 1] == ' ') line[--good] = '\0';
		blit_line(dst, f, line, &y, x);
		lines++;
		p += good;
	}
	return y;
}

/* The first letter of the title, enormous and barely there, running off the
 * bottom-right corner.
 *
 * It used to sit centered and upright at a third of the way down, which made it
 * the largest thing on the card - and on an alphabetized shelf it is the least
 * distinguishing: Castlevania, Contra and Crystalis sit next to each other and
 * were three identical Cs with the titles that tell them apart set small
 * underneath. Bled off the corner it is what it always was, a texture in the
 * system's color, and the title can have the space. */
static void draw_watermark(SDL_Surface *dst, TTF_Font *mark, const char *title,
                           unsigned rgb)
{
	char ch[2] = { 0, 0 };
	const char *p = title;
	SDL_Surface *t;

	while (*p && (unsigned char)*p <= ' ') p++;
	if (!*p) return;
	ch[0] = (*p >= 'a' && *p <= 'z') ? (char)(*p - 32) : *p;
	if ((unsigned char)ch[0] > 127) return;   /* one glyph, and an ASCII one */
	if (!mark) return;

	t = TTF_RenderUTF8_Blended(mark, ch, (SDL_Color){
		(Uint8)(rgb >> 16), (Uint8)(rgb >> 8), (Uint8)rgb, 55 });
	if (!t) return;
	SDL_SetSurfaceBlendMode(t, SDL_BLENDMODE_BLEND);
	/* Deliberately past both edges: what is wanted is the shoulder of the
	 * letter, not the letter. */
	SDL_BlitSurface(t, NULL, dst, &(SDL_Rect){
		dst->w - (int)(t->w * 0.62f), dst->h - (int)(t->h * 0.80f), 0, 0 });
	SDL_FreeSurface(t);
}

/* The card at any size: ui_make_card is a game's, ui_make_cover an album's.
 * One recipe, so an album with no art reads as the same kind of thing as a
 * game with none - except the corners, which an album's does not round: it
 * stands among square sleeves, where a game's stands among cards.
 *
 * Drawn into a surface with the fonts it is handed and nothing else, so the
 * loader's workers can draw one with their own fonts (ui_card_surface) while
 * the main thread goes on drawing the shelf with its. */
static SDL_Surface *card_surface(TTF_Font *title_font, TTF_Font *mark, TTF_Font *over_font,
                                 const char *over, const char *title, unsigned rgb,
                                 int cw, int ch, bool round)
{
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, cw, ch, 32,
	                                                SDL_PIXELFORMAT_ARGB8888);
	int y;
	if (!s) return NULL;

	/* A vertical gradient, darker at the foot, so a wall of generated cards
	 * still has some depth to it. */
	for (y = 0; y < ch; y++) {
		float k = (float)y / ch;
		Uint8 v = (Uint8)(38 - 18 * k);
		SDL_FillRect(s, &(SDL_Rect){ 0, y, cw, 1 },
		             SDL_MapRGBA(s->format, (Uint8)(v * 0.86f), (Uint8)(v * 0.92f),
		                         (Uint8)(v * 1.20f), 255));
	}

	draw_watermark(s, mark, title, rgb);

	/* The system's color as a band rather than a wash: a generated card
	 * should read as "this system, no art" at a glance in the row. */
	SDL_FillRect(s, &(SDL_Rect){ 0, 0, cw, 6 },
	             SDL_MapRGBA(s->format, (Uint8)(rgb >> 16), (Uint8)(rgb >> 8),
	                         (Uint8)rgb, 255));

	/* The title at the top and hard left, because that is the edge the eye
	 * runs down when the row is moving. A rule under it rather than across
	 * the card: it is the end of the name, not a divider between halves. */
	if (title_font) {
		/* Not at the top edge. Started at 76 it left the bottom half of the
		 * card empty for the one-line titles that are most of a shelf, and the
		 * bleed does not fill it - the face darkens toward the foot and takes
		 * the letter's tail with it. Four lines still fit below this. */
		int y;

		/* A book's author over its title, smaller, and the title where it
		 * would be a line or so lower (#103) */
		if (over && over[0] && over_font) {
			y = draw_wrapped(s, over_font, over, cw - 96, (int)(ch * 0.30f), 48);
			y = draw_wrapped(s, title_font, title, cw - 96, y + 10, 48);
		} else {
			y = draw_wrapped(s, title_font, title, cw - 96, (int)(ch * 0.38f), 48);
		}

		SDL_FillRect(s, &(SDL_Rect){ 48, y + 12, 90, 3 },
		             SDL_MapRGBA(s->format, (Uint8)(rgb >> 16),
		                         (Uint8)(rgb >> 8), (Uint8)rgb, 220));
	}

	if (round) round_corners(s, CARD_RADIUS);
	return s;
}

static SDL_Texture *make_card(SDL_Renderer *r, const char *over, const char *title,
                              unsigned rgb, int cw, int ch, bool round,
                              unsigned corner, int *w, int *h)
{
	SDL_Surface *s;
	SDL_Texture *t;

	TTF_Font *tf = fonts[UI_F_CARD], *mk, *of = NULL;

	if (!f_mark && font_path_kept[0])
		f_mark = TTF_OpenFont(font_path_kept, 560);
	mk = f_mark;
	if (px_on && px_fonts[UI_F_CARD]) {
		/* ChaOS Pixel Burst: a made-up cover is titled in the theme's
		 * heading font, its big letter too */
		if (!f_mark_px) f_mark_px = TTF_OpenFont(ui_font_path(true), 560);
		tf = px_fonts[UI_F_CARD];
		if (f_mark_px) mk = f_mark_px;
	}
	/* A book's author over its title (TortOS 2.3.0), a size smaller; in
	 * Pixel Burst in its heading font, as the title is */
	if (over && px_on && px_fonts[UI_F_CARD]) {
		if (!f_over_px)
			f_over_px = TTF_OpenFont(ui_font_path(true), (int)(px_pt[UI_F_CARD] * 0.62f + 0.5f));
		of = f_over_px;
	} else if (over) {
		if (!f_over && font_path_kept[0])
			f_over = TTF_OpenFont(font_path_kept, (int)(FONT_BASE * font_mul[UI_F_CARD] * 0.62f + 0.5f));
		of = f_over;
	}
	if (!(s = card_surface(tf, mk, of, over, title, rgb, cw, ch, round)))
		return NULL;
	if (corner) ui_audio_corner(s, corner);
	t = SDL_CreateTextureFromSurface(r, s);
	SDL_FreeSurface(s);
	if (t) { *w = cw; *h = ch; SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); }
	return t;
}

SDL_Texture *ui_make_card(SDL_Renderer *r, const char *title, unsigned rgb,
                          int *w, int *h)
{
	return make_card(r, NULL, title, rgb, CARD_W, CARD_H, true, 0, w, h);
}

SDL_Texture *ui_make_cover(SDL_Renderer *r, const char *title, unsigned rgb,
                           unsigned corner, int *w, int *h)
{
	return make_card(r, NULL, title, rgb, CARD_W, CARD_W, false, corner, w, h);
}

SDL_Texture *ui_make_book_cover(SDL_Renderer *r, const char *author, const char *title,
                                unsigned rgb, unsigned corner, int *w, int *h)
{
	return make_card(r, author, title, rgb, CARD_W, CARD_W, false, corner, w, h);
}

/* A worker's own two fonts, the card's title size and the 560 pt letter.
 *
 * A TTF_Font is not safe to use from two threads at once, so each worker gets
 * its own pair rather than borrowing fonts[] from under the main thread.
 * FreeType's rule for the one library SDL_ttf keeps is that faces are made and
 * freed from one thread at a time; drawing with separate faces at once is
 * allowed. So these are opened and closed on the main thread only, and only
 * drawn with on the worker that holds them. */
struct ui_card_fonts {
	TTF_Font *title, *mark;
};

ui_card_fonts *ui_card_fonts_open(void)
{
	ui_card_fonts *f;

	if (!font_path_kept[0] || !(f = calloc(1, sizeof *f))) return NULL;
	/* ChaOS Pixel Burst: the workers draw made-up covers in the theme's
	 * heading font too; they are reopened when the theme changes */
	if (px_on && px_fonts[UI_F_CARD]) {
		f->title = TTF_OpenFont(ui_font_path(true), px_pt[UI_F_CARD]);
		f->mark = TTF_OpenFont(ui_font_path(true), 560);
	}
	if (!f->title) {
		if (f->mark) TTF_CloseFont(f->mark);
		f->title = TTF_OpenFont(font_path_kept,
		                        (int)(FONT_BASE * font_mul[UI_F_CARD] + 0.5f));
		f->mark = TTF_OpenFont(font_path_kept, 560);
	}
	if (!f->title) {
		ui_card_fonts_close(f);
		return NULL;
	}
	return f;
}

void ui_card_fonts_close(ui_card_fonts *f)
{
	if (!f) return;
	names_forget();
	if (f->title) TTF_CloseFont(f->title);
	if (f->mark) TTF_CloseFont(f->mark);
	free(f);
}

SDL_Surface *ui_card_surface(ui_card_fonts *f, const char *title, unsigned rgb,
                             bool album)
{
	if (!f) return NULL;
	return album ? card_surface(f->title, f->mark, NULL, NULL, title, rgb, CARD_W, CARD_W, false)
	             : card_surface(f->title, f->mark, NULL, NULL, title, rgb, CARD_W, CARD_H, true);
}


/* ---- the play modes' marks ---------------------------------------------- */

/* Each mark is a few strokes and a few arrowheads in a unit square, y down,
 * rendered into a white texture with 4x4 supersampling - which is the whole of
 * the antialiasing - and tinted when drawn. Strokes are segments with round
 * ends; a curve is a few of them. */

typedef struct { float x0, y0, x1, y1; } g_seg;
typedef struct { float ax, ay, bx, by, cx, cy; } g_tri;

#define G_W   0.055f            /* half a stroke */
#define G_MAX 24

typedef struct {
	g_seg seg[G_MAX];
	g_tri tri[4];
	int   nseg, ntri;
	float w[G_MAX];              /* each stroke's half width */
} g_shape;

static void g_line(g_shape *s, float x0, float y0, float x1, float y1, float w)
{
	if (s->nseg == G_MAX) return;
	s->w[s->nseg] = w;
	s->seg[s->nseg++] = (g_seg){ x0, y0, x1, y1 };
}

/* A quarter of a circle as six strokes, from angle a0 to a1 (radians, y down). */
static void g_arc(g_shape *s, float cx, float cy, float r, float a0, float a1)
{
	int i;

	for (i = 0; i < 6; i++) {
		float t0 = a0 + (a1 - a0) * (float)i / 6.0f;
		float t1 = a0 + (a1 - a0) * (float)(i + 1) / 6.0f;

		g_line(s, cx + r * cosf(t0), cy + r * sinf(t0),
		       cx + r * cosf(t1), cy + r * sinf(t1), G_W);
	}
}

/* An arrowhead with its tip at (tx, ty), pointing along (dx, dy), a unit
 * vector. */
static void g_head(g_shape *s, float tx, float ty, float dx, float dy)
{
	float bx = tx - dx * 0.17f, by = ty - dy * 0.17f;
	float px = -dy * 0.13f, py = dx * 0.13f;

	if (s->ntri == 4) return;
	s->tri[s->ntri++] = (g_tri){ tx, ty, bx + px, by + py, bx - px, by - py };
}

static void g_build(ui_glyph g, g_shape *s)
{
	const float pi = 3.14159265f;

	memset(s, 0, sizeof *s);
	if (g == UI_GLYPH_HEADPHONES) {
		/* A band over the top, coming down into a cup at each end */
		g_arc(s, 0.50f, 0.58f, 0.32f, pi, 1.5f * pi);
		g_arc(s, 0.50f, 0.58f, 0.32f, 1.5f * pi, 2.0f * pi);
		g_line(s, 0.18f, 0.58f, 0.18f, 0.66f, G_W);
		g_line(s, 0.82f, 0.58f, 0.82f, 0.66f, G_W);
		g_line(s, 0.25f, 0.62f, 0.25f, 0.80f, 0.10f);
		g_line(s, 0.75f, 0.62f, 0.75f, 0.80f, 0.10f);
		return;
	}
	if (g == UI_GLYPH_SHUFFLE) {
		/* Two paths that cross, both arriving on the right. */
		g_line(s, 0.10f, 0.32f, 0.30f, 0.32f, G_W);
		g_line(s, 0.30f, 0.32f, 0.60f, 0.68f, G_W);
		g_line(s, 0.60f, 0.68f, 0.72f, 0.68f, G_W);
		g_head(s, 0.89f, 0.68f, 1.0f, 0.0f);
		g_line(s, 0.10f, 0.68f, 0.30f, 0.68f, G_W);
		g_line(s, 0.30f, 0.68f, 0.60f, 0.32f, G_W);
		g_line(s, 0.60f, 0.32f, 0.72f, 0.32f, G_W);
		g_head(s, 0.89f, 0.32f, 1.0f, 0.0f);
		return;
	}
	/* The loop: two arrows chasing each other round a rounded rectangle, one
	 * up the left and along the top, one down the right and along the
	 * bottom. */
	g_line(s, 0.12f, 0.60f, 0.12f, 0.42f, G_W);
	g_arc(s, 0.30f, 0.42f, 0.18f, pi, 1.5f * pi);
	g_line(s, 0.30f, 0.24f, 0.68f, 0.24f, G_W);
	g_head(s, 0.86f, 0.24f, 1.0f, 0.0f);
	g_line(s, 0.88f, 0.40f, 0.88f, 0.58f, G_W);
	g_arc(s, 0.70f, 0.58f, 0.18f, 0.0f, 0.5f * pi);
	g_line(s, 0.70f, 0.76f, 0.32f, 0.76f, G_W);
	g_head(s, 0.14f, 0.76f, -1.0f, 0.0f);
	if (g == UI_GLYPH_REPEAT_ONE) {
		/* A 1 in the middle, lighter than the loop and clear of it. */
		g_line(s, 0.50f, 0.38f, 0.50f, 0.62f, 0.04f);
		g_line(s, 0.50f, 0.38f, 0.445f, 0.43f, 0.04f);
	}
}

static int g_inside(const g_shape *s, float x, float y)
{
	int i;

	for (i = 0; i < s->nseg; i++) {
		const g_seg *g = &s->seg[i];
		float vx = g->x1 - g->x0, vy = g->y1 - g->y0;
		float len2 = vx * vx + vy * vy;
		float t = len2 > 0 ? ((x - g->x0) * vx + (y - g->y0) * vy) / len2 : 0;
		float dx, dy;

		if (t < 0) t = 0;
		if (t > 1) t = 1;
		dx = x - (g->x0 + t * vx);
		dy = y - (g->y0 + t * vy);
		if (dx * dx + dy * dy <= s->w[i] * s->w[i]) return 1;
	}
	for (i = 0; i < s->ntri; i++) {
		const g_tri *t = &s->tri[i];
		float d1 = (x - t->bx) * (t->ay - t->by) - (t->ax - t->bx) * (y - t->by);
		float d2 = (x - t->cx) * (t->by - t->cy) - (t->bx - t->cx) * (y - t->cy);
		float d3 = (x - t->ax) * (t->cy - t->ay) - (t->cx - t->ax) * (y - t->ay);
		int neg = d1 < 0 || d2 < 0 || d3 < 0, pos = d1 > 0 || d2 > 0 || d3 > 0;

		if (!(neg && pos)) return 1;
	}
	return 0;
}

/* How far (x, y) is outside the nearest stroke, in the unit square: below 0
 * inside it. Strokes only; arrowheads are left to g_inside. */
static float g_outside(const g_shape *s, float x, float y)
{
	float best = 1e9f;
	int i;

	for (i = 0; i < s->nseg; i++) {
		const g_seg *g = &s->seg[i];
		float vx = g->x1 - g->x0, vy = g->y1 - g->y0;
		float len2 = vx * vx + vy * vy;
		float t = len2 > 0 ? ((x - g->x0) * vx + (y - g->y0) * vy) / len2 : 0;
		float dx, dy, d;

		if (t < 0) t = 0;
		if (t > 1) t = 1;
		dx = x - (g->x0 + t * vx);
		dy = y - (g->y0 + t * vy);
		d = sqrtf(dx * dx + dy * dy) - s->w[i];
		if (d < best) best = d;
	}
	return best;
}

static SDL_Texture *g_render(SDL_Renderer *r, ui_glyph g, int size)
{
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, size, size, 32,
	                                                SDL_PIXELFORMAT_ARGB8888);
	SDL_Texture *t;
	g_shape shape;
	int x, y, i, j;

	if (!s) return NULL;
	g_build(g, &shape);
	/* ChaOS Pixel Burst: the mark on a coarse grid, each cell in or out,
	 * so it reads as pixel art beside the pixel letters */
	if (px_on) {
		int cell = size / 10 > 2 ? size / 10 : 2;

		for (y = 0; y < size; y++) {
			Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + (size_t)y * s->pitch);

			for (x = 0; x < size; x++) {
				float cx = ((float)(x / cell) + 0.5f) * cell / (float)size;
				float cy = ((float)(y / cell) + 0.5f) * cell / (float)size;

				row[x] = g_inside(&shape, cx, cy) ? 0xFFFFFFFFu : 0x00FFFFFFu;
			}
		}
		t = SDL_CreateTextureFromSurface(r, s);
		SDL_FreeSurface(s);
		if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
		return t;
	}
	for (y = 0; y < size; y++) {
		Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + (size_t)y * s->pitch);

		for (x = 0; x < size; x++) {
			int hit = 0;

			for (j = 0; j < 4; j++)
				for (i = 0; i < 4; i++)
					hit += g_inside(&shape, ((float)x + ((float)i + 0.5f) / 4.0f) / (float)size,
					                ((float)y + ((float)j + 0.5f) / 4.0f) / (float)size);
			row[x] = (Uint32)(hit * 255 / 16) << 24 | 0x00FFFFFFu;
		}
	}
	t = SDL_CreateTextureFromSurface(r, s);
	SDL_FreeSurface(s);
	if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
	return t;
}

/* The corner is 24% of the cover's shorter side, the headphones two fifths
 * of that, set in from the corner where the triangle is widest. Sizes
 * Eric picked from pictures on the Brick, 2026-12-20, in gold over dark
 * because dark vanished on a dark cover.
 *
 * Each pixel is covered by how far inside the edge its center is, for the
 * long edge and for the headphones' strokes both. Sampling the headphones
 * 4x4, as the marks are, took 182 ms on a 1400x2100 cover on the Brick's
 * loader, where the cover's own decode is the wait; one distance a pixel
 * draws the same shape for a sixteenth of the tests. */
void ui_audio_corner(SDL_Surface *s, unsigned rgb)
{
	const Uint8 cr = (Uint8)(rgb >> 16), cg = (Uint8)(rgb >> 8), cb = (Uint8)rgb;
	const Uint8 ir = 0x16, ig = 0x14, ib = 0x10;    /* the headphones' ink */
	g_shape shape;
	int side, t, gs, gx, gy, x, y;

	if (!s || s->format->format != SDL_PIXELFORMAT_ARGB8888) return;
	side = s->w < s->h ? s->w : s->h;
	t = (int)(0.24f * (float)side + 0.5f);
	gs = (int)(0.40f * (float)t + 0.5f);
	if (t < 8 || gs < 4) return;
	gx = s->w - (int)(0.30f * (float)t) - gs / 2;
	gy = (int)(0.30f * (float)t) - gs / 2;
	g_build(UI_GLYPH_HEADPHONES, &shape);
	if (SDL_MUSTLOCK(s) && SDL_LockSurface(s) != 0) return;
	for (y = 0; y < t; y++) {
		Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + (size_t)y * s->pitch);

		for (x = s->w - t; x < s->w; x++) {
			/* The long edge runs from (w - t, 0) down to (w, t) */
			float cov = (float)(x - (s->w - t) - y) / 1.41421356f + 0.5f;
			float r = cr, g = cg, b = cb;
			Uint32 p = row[x];
			unsigned pa = p >> 24;

			if (cov <= 0.0f) continue;
			if (cov > 1.0f) cov = 1.0f;
			if (x >= gx && x < gx + gs && y >= gy && y < gy + gs) {
				float k = 0.5f - g_outside(&shape, ((float)(x - gx) + 0.5f) / (float)gs,
				                           ((float)(y - gy) + 0.5f) / (float)gs) * (float)gs;

				if (k > 1.0f) k = 1.0f;
				if (k > 0.0f) {
					r += ((float)ir - r) * k;
					g += ((float)ig - g) * k;
					b += ((float)ib - b) * k;
				}
			}
			r = r * cov + (float)((p >> 16) & 0xFF) * (1.0f - cov);
			g = g * cov + (float)((p >> 8) & 0xFF) * (1.0f - cov);
			b = b * cov + (float)(p & 0xFF) * (1.0f - cov);
			pa = pa + (unsigned)((float)(255 - pa) * cov + 0.5f);
			row[x] = (Uint32)pa << 24 | (Uint32)(r + 0.5f) << 16 |
			         (Uint32)(g + 0.5f) << 8 | (Uint32)(b + 0.5f);
		}
	}
	if (SDL_MUSTLOCK(s)) SDL_UnlockSurface(s);
}

/* A handful of (mark, size) pairs is all a screen asks for. */
static struct { ui_glyph g; int size; bool px; SDL_Texture *tex; } g_cache[8];

static void glyphs_free(void)
{
	int i;

	for (i = 0; i < 8; i++)
		if (g_cache[i].tex) { SDL_DestroyTexture(g_cache[i].tex); g_cache[i].tex = NULL; }
}

void ui_glyph_draw(SDL_Renderer *r, ui_glyph g, int cx, int cy, int size,
                   SDL_Color col)
{
	SDL_Texture *t = NULL;
	int i, free_slot = -1;

	if (g < 0 || g >= UI_GLYPH_COUNT || size <= 0) return;
	for (i = 0; i < 8; i++) {
		if (g_cache[i].tex && g_cache[i].g == g && g_cache[i].size == size &&
		    g_cache[i].px == px_on) {
			t = g_cache[i].tex;
			break;
		}
		if (!g_cache[i].tex && free_slot < 0) free_slot = i;
	}
	if (!t) {
		if (free_slot < 0) { glyphs_free(); free_slot = 0; }
		t = g_render(r, g, size);
		if (!t) return;
		g_cache[free_slot].g = g;
		g_cache[free_slot].size = size;
		g_cache[free_slot].px = px_on;
		g_cache[free_slot].tex = t;
	}
	SDL_SetTextureColorMod(t, col.r, col.g, col.b);
	SDL_SetTextureAlphaMod(t, col.a);
	SDL_RenderCopy(r, t, NULL, &(SDL_Rect){ cx - size / 2, cy - size / 2, size, size });
}

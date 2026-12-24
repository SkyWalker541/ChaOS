/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: make check-names. Names in every language (src/names.c), through the
 * launcher's own ui.c.
 *
 * Why: 2.9.2-test drew a Ukrainian song as "М сто" and a Japanese one as
 * nothing. The menu's face lacked the letters, and the one stand-in had
 * Russian's alone.
 *
 *   names-check FONTS_DIR            the checks
 *   names-check FONTS_DIR OUT.png    the samples, to look at
 *   names-check FONTS_DIR time       what a line costs */
#include "../src/names.c"
#include "../src/ui.h"

#include <SDL_image.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb.h>
#include <stddef.h>

/* src/shapelib.h's structures are FreeType's and HarfBuzz's own */
#define SAME(a, x, b, y) _Static_assert(offsetof(a, x) == offsetof(b, y), #a "." #x)
SAME(sl_face, num_glyphs, FT_FaceRec, num_glyphs);
SAME(sl_face, units_per_em, FT_FaceRec, units_per_EM);
SAME(sl_face, glyph, FT_FaceRec, glyph);
SAME(sl_slot, bitmap, FT_GlyphSlotRec, bitmap);
SAME(sl_slot, bitmap_left, FT_GlyphSlotRec, bitmap_left);
SAME(sl_slot, bitmap_top, FT_GlyphSlotRec, bitmap_top);
SAME(sl_bitmap, pitch, FT_Bitmap, pitch);
SAME(sl_bitmap, buffer, FT_Bitmap, buffer);
SAME(sl_bitmap, pixel_mode, FT_Bitmap, pixel_mode);
SAME(sl_info, codepoint, hb_glyph_info_t, codepoint);
SAME(sl_pos, x_offset, hb_glyph_position_t, x_offset);
SAME(sl_pos, y_offset, hb_glyph_position_t, y_offset);
_Static_assert(sizeof(sl_info) == sizeof(hb_glyph_info_t) && sizeof(sl_pos) == sizeof(hb_glyph_position_t), "sizes");
_Static_assert(SL_PIXEL_GRAY == FT_PIXEL_MODE_GRAY && SL_LOAD_RENDER == FT_LOAD_RENDER &&
               SL_LOAD_NO_HINTING == FT_LOAD_NO_HINTING, "FreeType's numbers");
_Static_assert(SL_LTR == HB_DIRECTION_LTR && SL_RTL == HB_DIRECTION_RTL && COMMON == (uint32_t)HB_SCRIPT_COMMON &&
               INHERITED == (uint32_t)HB_SCRIPT_INHERITED && SL_GC_MN == HB_UNICODE_GENERAL_CATEGORY_NON_SPACING_MARK &&
               SL_GC_ME == HB_UNICODE_GENERAL_CATEGORY_ENCLOSING_MARK &&
               SL_GC_MC == HB_UNICODE_GENERAL_CATEGORY_SPACING_MARK, "HarfBuzz's numbers");

static const struct { const char *lang, *s; } SAMPLES[] = {
	{ "Ukrainian", "Місто / Меридіани, їжак, є, Ґудзик" },
	{ "Belarusian", "Беларусь, дзіўны, ў" },
	{ "Serbian, Macedonian", "Љубав, њега, ђак, џеп, ќерка, ѕвезда" },
	{ "Kazakh, Tatar, Mongol", "Қазақстан әңгіме, Өвөр Монгол" },
	{ "Russian", "Юрий Симонов, Ёлка" },
	{ "Greek", "Καλημέρα Ελλάδα, ΰ" },
	{ "Polish, Czech, Turkish", "Zażółć gęślą, Příliš žluťoučký, Iğdır ş" },
	{ "Vietnamese", "Tiếng Việt mạnh khoẻ, Đường" },
	{ "Romanian, Maltese, Pinyin", "Țară, ħobż, nǐ hǎo lǚ" },
	{ "Japanese", "Ado - ラブ&デストロイ, 椎名林檎『無罪モラトリアム』" },
	{ "Chinese", "你好世界, 周杰伦：青花瓷" },
	{ "Chinese, Taiwan", "五月天 後來的我們, 張惠妹" },
	{ "Korean", "방탄소년단 - 봄날, 쀍" },
	{ "Arabic", "أم كلثوم - ألف ليلة وليلة" },
	{ "Persian, Urdu", "گوگوش پیشم بمون، ٹھیک ہے" },
	{ "Hebrew", "שלום עולם (מהדורה 2)" },
	{ "Yiddish, Hebrew points", "בְּרֵאשִׁית ייִדיש" },
	{ "Hindi", "नमस्ते दुनिया, क्षत्रिय" },
	{ "Bengali", "আমার সোনার বাংলা" },
	{ "Punjabi, Gujarati", "ਸਤਿ ਸ੍ਰੀ ਅਕਾਲ, ગુજરાતી" },
	{ "Tamil, Telugu", "தமிழ் வாழ்க, తెలుగు పాట" },
	{ "Kannada, Malayalam", "ಕನ್ನಡ, മലയാളം" },
	{ "Oriya, Sinhala", "ଓଡ଼ିଆ, සිංහල ගීත" },
	{ "Thai, Lao", "สวัสดีชาวโลก ที่นี่, ສະບາຍດີ" },
	{ "Khmer, Burmese", "ភាសាខ្មែរ, မြန်မာဘာသာ" },
	{ "Tibetan", "བོད་སྐད་" },
	{ "Georgian, Armenian", "გამარჯობა, Բարեւ աշխարհ" },
	{ "Amharic, Mongolian", "ሰላም ለዓለም, ᠮᠣᠩᠭᠣᠯ" },
	{ "Syriac, Thaana, N'Ko", "ܫܠܡܐ, ދިވެހި, ߒߞߏ" },
	{ "Cherokee, Inuktitut, Berber", "ᏣᎳᎩ, ᐃᓄᒃᑎᑐᑦ, ⵜⴰⵎⴰⵣⵉⵖⵜ" },
	{ "Javanese, Balinese, Sundanese", "ꦗꦮ, ᬩᬮᬶ, ᮞᮥᮔ᮪ᮓ" },
	{ "Fula, Vai, Yi", "𞤆𞤵𞤤𞤢𞤪, ꕙꔤ, ꆈꌠꉙ" },
	{ "Santali, Meitei", "ᱥᱟᱱᱛᱟᱲᱤ, ꯃꯩꯇꯩ" },
	{ "Signs", "Lucky★Star ♥ ♪ → ∞ №5 ½ ™ € 𝓜𝓾𝓼𝓮 ①" },
};
#define NS ((int)(sizeof SAMPLES / sizeof SAMPLES[0]))

static int bad;
#define CHECK(ok, ...) do { if (!(ok)) { printf("names: " __VA_ARGS__); putchar('\n'); bad++; } } while (0)

static names_faces menu_faces(TTF_Font *f)
{
	names_faces fs = { { f }, 1 };
	TTF_Font *more = ui_font_fallback(f);

	if (more != f) fs.f[fs.n++] = more;
	return fs;
}

/* How many characters of the line come out as a box, or glyphs its font hasn't */
static int boxes(const names_faces *fs, const char *s)
{
	layout *l = line_get(fs, s);
	int n = 0;

	if (!l) return -1;
	for (int i = 0; i < l->nruns; i++)
		for (int g = 0; g < l->runs[i].n; g++) n += l->runs[i].pens[g].gid == 0;
	return n;
}

static void sheet(const char *out, bool pixel)
{
	SDL_Surface *d = SDL_CreateRGBSurfaceWithFormat(0, 1300, 24 + NS * 64, 32, SDL_PIXELFORMAT_ARGB8888);

	ui_set_pixel(pixel);
	SDL_FillRect(d, NULL, 0xFFF4F4F1);
	for (int i = 0; i < NS; i++) {
		SDL_Color ink = { 0x1C, 0x1C, 0x1E, 255 };
		int dy;
		SDL_Surface *t = ui_line(ui_font(UI_F_META), SAMPLES[i].lang, ink, false, &dy);

		SDL_BlitSurface(t, NULL, d, &(SDL_Rect){ 20, 24 + i * 64 + dy, 0, 0 });
		SDL_FreeSurface(t);
		if (!(t = ui_line(ui_font(UI_F_MENU), SAMPLES[i].s, ink, false, &dy))) continue;
		SDL_BlitSurface(t, NULL, d, &(SDL_Rect){ 520, 16 + i * 64 + dy, 0, 0 });
		SDL_FreeSurface(t);
	}
	IMG_SavePNG(d, out);
	SDL_FreeSurface(d);
}

static void timing(void)
{
	names_faces fs = menu_faces(ui_font(UI_F_MENU));
	double f = 1000.0 / (double)SDL_GetPerformanceFrequency();

	for (int i = 0; i < NS; i++) {
		int dy;
		Uint64 a = SDL_GetPerformanceCounter(), b, c, e;
		SDL_FreeSurface(names_render(&fs, SAMPLES[i].s, (SDL_Color){ 1, 1, 1, 255 }, &dy));
		b = SDL_GetPerformanceCounter();
		for (int k = 0; k < 100; k++) names_width(&fs, SAMPLES[i].s);
		c = SDL_GetPerformanceCounter();
		for (int k = 0; k < 20; k++) { names_forget(); names_width(&fs, SAMPLES[i].s); }
		e = SDL_GetPerformanceCounter();
		printf("%-30s first %6.2f ms, laid out again %.3f, asked again %.4f\n", SAMPLES[i].lang,
		       (double)(b - a) * f, (double)(e - c) * f / 20, (double)(c - b) * f / 100);
	}
}

/* The fonts a line's runs are in, as letters: a to c the theme's, N Noto Sans,
 * J K C W Japan's, Korea's, China's and Taiwan's, ? any other */
static const char *faces_of(const names_faces *fs, const char *str)
{
	static char o[64];
	layout *l = line_get(fs, str);
	int n = 0;

	for (int i = 0; l && i < l->nruns && n < 63; i++) {
		int f = l->runs[i].font;
		char c = f < F_NOTO ? (char)('a' + f) : f - F_NOTO <= N_TW ? "NJKCW"[f - F_NOTO] : '?';

		if (!n || o[n - 1] != c) o[n++] = c;
	}
	o[n] = '\0';
	return o;
}

static void rules(const names_faces *fs)
{
	static const struct { const char *s, *want, *why; } F[] = {
		{ "Юрий Симонов", "b", "Russian stays in Jost" },
		{ "Місто", "N", "a word is in one font, not its one odd letter in another" },
		{ "Юрий і Місто", "N", "and so is the line's Cyrillic" },
		{ "Ado - ラブ", "aJ", "a name's own Western letters stay the menu's" },
		{ "nǐ Tiếng", "Na", "a rare Western letter changes its word alone" },
		{ "東京事変", "J", "Japan's characters" },
		{ "你們 三國志", "W", "the older forms" },
		{ "周杰伦 青花瓷", "C", "the mainland's" },
		{ "三國 한국", "K", "Korea's, with Hangul there" },
		{ "Beyonc\xc3\xa9", "a", "an accent the menu's face has" },
		{ "Beyonce\xcc\x81", "a", "and the same one written apart, as a Mac does" },
		{ "か\xe3\x82\x99", "J", "kana's mark written apart" },
	};
	layout *l;
	int a, b;

	for (size_t i = 0; i < sizeof F / sizeof F[0]; i++)
		CHECK(!strcmp(faces_of(fs, F[i].s), F[i].want), "%s: %s: fonts %s, not %s", F[i].why, F[i].s,
		      faces_of(fs, F[i].s), F[i].want);
	CHECK(names_width(fs, "か\xe3\x82\x99") == names_width(fs, "が"), "が in two pieces isn't が");
	CHECK(names_width(fs, "Beyonce\xcc\x81") == names_width(fs, "Beyoncé"), "é in two pieces isn't é");
	CHECK(boxes(fs, "\xe1\x84\x92\xe1\x85\xa1\xe1\x86\xab") == 0 &&
	      names_width(fs, "\xe1\x84\x92\xe1\x85\xa1\xe1\x86\xab") == names_width(fs, "한"), "한 in three pieces isn't 한");
	/* What nobody has: a box, not nothing; a picture of several people, one */
	CHECK(boxes(fs, "a \xf0\x9f\xab\xa8") == 1, "a picture isn't one box");
	CHECK(boxes(fs, "\xf0\x9f\xab\xa8\xe2\x80\x8d\xf0\x9f\xab\xa8\xe2\x80\x8d\xf0\x9f\xab\xa8") == 1, "three joined aren't one box");
	CHECK(names_width(fs, "ラブ\xe2\x80\x8b\xef\xbb\xbf") == names_width(fs, "ラブ"), "marks not to be seen take room");
	/* From the right: the first word last on screen, a bracket turned, a
	 * number the right way round, Western words among it in place */
	CHECK(names_rtl("שלום") && names_rtl("(1) שלום") && !names_rtl("Next: שלום") && !names_rtl("ラブ שלום"), "direction");
	l = line_get(fs, "שלום ABC");
	CHECK(l && l->nruns >= 2 && l->runs[0].text && strstr(l->runs[0].text, "ABC"), "Hebrew, then ABC: ABC isn't at the left");
	l = line_get(fs, "ABC שלום");
	CHECK(l && l->runs[0].text && !strncmp(l->runs[0].text, "ABC", 3), "ABC, then Hebrew: ABC isn't at the left");
	l = line_get(fs, "שלום 12");
	CHECK(l && l->runs[0].text && strstr(l->runs[0].text, "12"), "a number in Hebrew is turned round");
	l = line_get(fs, "א(ב");
	a = 0;
	for (int i = 0; l && i < l->nruns; i++) if (l->runs[i].text && strchr(l->runs[i].text, ')')) a = 1;
	CHECK(a || (l && l->nruns == 1), "a bracket read from the right isn't turned");
	/* Arabic joins: the letter in a word is not the letter alone */
	a = names_width(fs, "ببب");
	b = names_width(fs, "ب");
	CHECK(a > 0 && a < 3 * b, "Arabic isn't joined");
	/* Hindi's i goes before its letter: the first glyph isn't क's */
	l = line_get(fs, "क");
	a = l ? (int)l->runs[0].pens[0].gid : 0;
	l = line_get(fs, "कि");
	CHECK(l && (int)l->runs[0].pens[0].gid != a, "Hindi's vowel is after its letter");
	/* Taller letters have room: nothing drawn is cut off */
	{
		int dy;
		SDL_Surface *t = names_render(fs, "ที่นี่ ပြုံး", (SDL_Color){ 0, 0, 0, 255 }, &dy);

		CHECK(t && t->h + dy >= TTF_FontHeight(fs->f[0]) && dy <= 0, "Thai's marks have no room");
		SDL_FreeSurface(t);
	}
}

static bool whole(const char *s)
{
	int n;

	for (; *s; s += n) if (ul_char(s, &n) == 0xFFFD) return false;
	return true;
}

/* A name cut to fit: it fits, whole characters, and no shorter than it must be */
static void fits(void)
{
	TTF_Font *f = ui_font(UI_F_MENU);
	char out[256], tiny[16];

	for (int i = 0; i < NS; i++)
		for (int w = 60; w < 700; w += 37) {
			size_t n;

			ui_fit_text(f, SAMPLES[i].s, out, sizeof out, w);
			CHECK(ui_text_width(f, out) <= w && whole(out), "%s cut to %d: %s", SAMPLES[i].lang, w, out);
			if (!strcmp(out, SAMPLES[i].s) || !out[0]) continue;
			n = strlen(out) - 3;
			CHECK(!strcmp(out + n, "...") && !strncmp(out, SAMPLES[i].s, n), "%s cut to %d: %s", SAMPLES[i].lang, w, out);
			/* one more letter, with its marks, is too long */
			n = ul_next(SAMPLES[i].s, n, strlen(SAMPLES[i].s));
			snprintf(out, sizeof out, "%.*s...", (int)n, SAMPLES[i].s);
			CHECK(from_right(ul_char(SAMPLES[i].s, &(int){ 0 })) || ui_text_width(f, out) > w,
			      "%s cut to %d: there was room for %s", SAMPLES[i].lang, w, out);
		}
	ui_fit_text(f, "ドラゴンの冒険", tiny, sizeof tiny, 5000);
	CHECK(whole(tiny) && !strcmp(tiny, "ドラゴンの"), "a name cut by its buffer: %s", tiny);
}

static void breaks(void)
{
	/* | where a line may end */
	static const char *const L[] = { "村|の|誰|も|が", "庭。|「い|つ|か」|と", "ちょっ|と", "ス|トー|リー",
	                                 "word 村|の", "안녕하세요", "Місто", "don't", "你|好，|世|界", "か\xe3\x82\x99|く" };

	for (size_t i = 0; i < sizeof L / sizeof L[0]; i++) {
		char plain[128], got[128];
		size_t n = 0, g = 0;

		for (const char *p = L[i]; *p; p++) if (*p != '|') plain[n++] = *p;
		plain[n] = '\0';
		for (size_t k = 0; k < n; ) {
			size_t to = ul_next(plain, k, n);

			memcpy(got + g, plain + k, to - k);
			g += to - k;
			if (to < n && plain[to] != ' ' && plain[to - 1] != ' ' && ul_break(plain, to)) got[g++] = '|';
			k = to;
		}
		got[g] = '\0';
		CHECK(!strcmp(got, L[i]), "line ends: %s, not %s", got, L[i]);
	}
}

/* Whatever bytes a file's name or tag has: nothing read past, nothing lost */
static void twist(const names_faces *fs)
{
	unsigned r = 12345;
	char s[400];

	for (int k = 0; k < 4000; k++) {
		int n = 0, dy, want = 1 + (int)((r = r * 1103515245u + 12345u) >> 16) % 80;

		while (want-- && n < 390) {
			r = r * 1103515245u + 12345u;
			if (r >> 28 < 3) s[n++] = (char)(1 + (r >> 8) % 255);
			else {
				const char *q = SAMPLES[(r >> 8) % NS].s;
				size_t at = (r >> 16) % strlen(q), to;

				while (at && ((unsigned char)q[at] & 0xC0) == 0x80) at--;
				to = ul_next(q, at, strlen(q));
				if (to - at > 9) to = at + 3;
				memcpy(s + n, q + at, to - at);
				n += (int)(to - at);
			}
		}
		s[n] = '\0';
		CHECK(names_width(fs, s) >= 0, "a line it can't lay out");
		if (k % 8 == 0) SDL_FreeSurface(names_render(fs, s, (SDL_Color){ 9, 9, 9, 200 }, &dy));
	}
	memset(s, 'x', sizeof s);
	memcpy(s + 395, "ラ", 4);
	CHECK(names_width(fs, s) > 0, "a long line");
}

int main(int argc, char **argv)
{
	names_faces fs;
	SDL_Surface *sf;
	SDL_Renderer *rr;
	char path[512];

	if (argc < 2) return 2;
	setenv("SDL_VIDEODRIVER", "dummy", 1);
	snprintf(path, sizeof path, "%s/names", argv[1]);
	setenv("TORTOS_NAMES", path, 0);
	snprintf(path, sizeof path, "%s/menu.ttf", argv[1]);
	SDL_Init(SDL_INIT_VIDEO);
	{
		sf = SDL_CreateRGBSurface(0, 8, 8, 32, 0, 0, 0, 0);
		if (!ui_init(rr = SDL_CreateSoftwareRenderer(sf), path)) return 1;
	}
	if (argc > 2 && !strcmp(argv[2], "time")) { timing(); return 0; }
	if (argc > 2) { sheet(argv[2], argc > 3); return 0; }
	/* An English library opens none of it, accents and all */
	ui_text_width(ui_font(UI_F_MENU), "The Legend of Pokémon: Édition Rouge (Señor & Čeština)");
	CHECK(state == NOT_TRIED, "English and accents opened the libraries");
	fs = menu_faces(ui_font(UI_F_MENU));
	CHECK(names_width(&fs, "Місто") > 0, "FreeType, HarfBuzz or FriBidi isn't here (apt install libharfbuzz0b libfribidi0)");
	if (bad) return 1;

	for (int i = 0; i < NS; i++) {
		int n = boxes(&fs, SAMPLES[i].s);
		CHECK(n == 0, "%s: %d letters no font has: %s", SAMPLES[i].lang, n, SAMPLES[i].s);
	}
	rules(&fs);
	fits();
	breaks();
	twist(&fs);
	/* No fonts there (an older system): the old way, not a crash */
	ui_quit();
	setenv("TORTOS_NAMES", "/nonexistent", 1);
	ui_init(rr, path);
	fs = menu_faces(ui_font(UI_F_MENU));
	CHECK(names_width(&fs, "ラブ") == -1, "no fonts, and it says it can");
	CHECK(ui_text_width(ui_font(UI_F_MENU), "Юрий ラブ") > 0, "no fonts, and nothing is drawn");
	ui_quit();
	SDL_DestroyRenderer(rr);
	SDL_FreeSurface(sf);
	SDL_Quit();
	if (!bad) printf("names: ok (%d samples, every letter from a font; order, cuts and line ends)\n", NS);
	return bad ? 1 : 0;
}

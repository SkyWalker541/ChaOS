/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the SuperGrafx core as it ships, run as Diatom runs one
 * (tools/supergrafx-check.sh, under qemu-user). What broke: SuperGrafx games
 * showed a white screen on the TurboGrafx's core (2027-01-01), which has one
 * video chip where the console has two; and this one crashed at the second game
 * of a run, since Diatom keeps a core loaded (tools/supergrafx/0001).
 *
 * The game is made here: a few bytes of HuC6280 that find out whether the
 * console has a SuperGrafx's 32 KB of memory or a TurboGrafx's 8, seen four times
 * over, and make the screen green for the one and red for the other. */
#include <dlfcn.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct info { const char *name, *version, *ext; bool full, block; };
struct game { const char *path; const void *data; size_t size; const char *meta; };

static int fmt;
static uint16_t mid;
static unsigned long heard;
static const char *dir;

static bool env(unsigned c, void *d)
{
	if (c == 10) { fmt = *(int *)d; return fmt == 2; }              /* SET_PIXEL_FORMAT: 565 */
	if (c == 9 || c == 31) { *(const char **)d = dir; return true; }  /* the system's folder, and the saves' */
	if (c == 15) {                 /* an option: its default, as Diatom answers; left unsaid, it forces a SuperGrafx */
		struct { const char *key, *value; } *o = d;

		o->value = strcmp(o->key, "sgx_forcesgx") ? NULL : "disabled";
		return o->value != NULL;
	}
	return false;
}
static void video(const void *d, unsigned w, unsigned h, size_t pitch)
{
	if (d) mid = *(const uint16_t *)((const uint8_t *)d + h / 2 * pitch + w / 2 * 2);
}
static size_t batch(const int16_t *d, size_t n) { (void)d; heard += n; return n; }
static void sample(int16_t l, int16_t r) { (void)l; (void)r; heard++; }
static void poll(void) { }
static int16_t state(unsigned a, unsigned b, unsigned c, unsigned d) { (void)a; (void)b; (void)c; (void)d; return 0; }

static const uint8_t CODE[] = {
	0x78, 0xD4, 0xD8,               /* sei; csh; cld */
	0xA9, 0xFF, 0x53, 0x01,         /* lda #$FF; tam 0: the hardware at $0000 */
	0xA9, 0xF8, 0x53, 0x02,         /* lda #$F8; tam 1: the memory at $2000 */
	0xA2, 0xFF, 0x9A,               /* ldx #$FF; txs */
	/* the console's memory: 8 KB, seen four times over, or 32 KB */
	0xA9, 0x11, 0x8D, 0x00, 0x30,   /* lda #$11; sta $3000 */
	0xA9, 0xF9, 0x53, 0x04,         /* lda #$F9; tam 2: the next 8 KB at $4000 */
	0xA9, 0x22, 0x8D, 0x00, 0x50,   /* lda #$22; sta $5000 */
	0x9C, 0x02, 0x04,               /* stz $0402: color 256, what shows with the picture off */
	0xA9, 0x01, 0x8D, 0x03, 0x04,   /* lda #1; sta $0403 */
	0xAD, 0x00, 0x30, 0xC9, 0x11,   /* lda $3000; cmp #$11: still there? */
	0xD0, 0x0A,                     /* bne red */
	0xA9, 0xC0, 0x8D, 0x04, 0x04,   /* green: GRB 333, $1C0 */
	0xA9, 0x01, 0x80, 0x08,         /* lda #1; bra set */
	0xEA,
	0xA9, 0x38, 0x8D, 0x04, 0x04,   /* red: $038 */
	0xA9, 0x00,
	0x8D, 0x05, 0x04,               /* set: sta $0405 */
	0x80, 0xFE,                     /* bra itself */
};

int main(int c, char **v)
{
	static uint8_t rom[0x2000];
	char path[2][600];
	int i, bad = 0;
	void *h;

	if (c < 3) return 2;
	setvbuf(stdout, NULL, _IONBF, 0);
	dir = v[2];
	memset(rom, 0xEA, sizeof rom);
	memcpy(rom, CODE, sizeof CODE);
	rom[0x1FFE] = 0x00; rom[0x1FFF] = 0xE0;       /* from $E000 */
	for (i = 0x1FF6; i < 0x1FFE; i += 2) { rom[i] = 0x00; rom[i + 1] = 0xE0; }
	for (i = 0; i < 2; i++) {
		FILE *f;

		snprintf(path[i], sizeof path[i], "%s/%d.%s", dir, i, i ? "pce" : "sgx");
		if (!(f = fopen(path[i], "wb"))) return 2;
		fwrite(rom, 1, sizeof rom, f);
		fclose(f);
	}
	if (!(h = dlopen(v[1], RTLD_NOW))) { printf("  FAIL  %s\n", dlerror()); return 1; }
#define F(T, n, ...) T (*n)(__VA_ARGS__) = (T (*)(__VA_ARGS__))dlsym(h, "retro_" #n)
	F(void, set_environment, bool (*)(unsigned, void *)); F(void, set_video_refresh, void (*)(const void *, unsigned, unsigned, size_t));
	F(void, set_audio_sample, void (*)(int16_t, int16_t)); F(void, set_audio_sample_batch, size_t (*)(const int16_t *, size_t));
	F(void, set_input_poll, void (*)(void)); F(void, set_input_state, int16_t (*)(unsigned, unsigned, unsigned, unsigned));
	F(void, init, void); F(bool, load_game, const struct game *); F(void, unload_game, void); F(void, run, void);
	F(void, get_system_info, struct info *);
	struct info si = { 0 };

	get_system_info(&si);
	printf("  %s %s\n", si.name, si.version);
	set_environment(env); init();
	set_video_refresh(video); set_audio_sample(sample); set_audio_sample_batch(batch); set_input_poll(poll); set_input_state(state);
	for (i = 0; i < 4; i++) {        /* a SuperGrafx's and a TurboGrafx's, twice, in the one run */
		struct game g = { path[i % 2], rom, sizeof rom, NULL };
		const bool super = !(i % 2);
		bool ok;
		int k;

		mid = 0; heard = 0;
		if (!load_game(&g)) { printf("  FAIL  game %d isn't taken\n", i + 1); return 1; }
		for (k = 0; k < 30; k++) run();
		unload_game();
		ok = heard > 1000 && (super ? (mid & 0x07E0) && !(mid & 0xF800) : (mid & 0xF800) && !(mid & 0x07E0));
		printf("  %s  game %d: %s, with its sound\n", ok ? "ok  " : "FAIL", i + 1, super ? "a SuperGrafx's 32 KB" : "a TurboGrafx's 8 KB, by its name");
		if (!ok) { printf("        color %04x, %lu samples\n", mid, heard); bad++; }
	}
	return bad != 0;
}

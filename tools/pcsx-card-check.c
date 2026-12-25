/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: PCSX-ReARMed's memory cards across a save state, in the core as it
 * ships (dist/brick/pcsx_rearmed_libretro.so, under qemu-user:
 * tools/pcsx-card-check.sh).
 *
 * Until 2.9.3-test every state load told the game that another card had been
 * put in, and ChaOS starts each game from its resume state: at its next save
 * the game met a "new" card (tools/pcsx/0001-cards-across-a-state.patch).
 *
 * The core gives no way to ask for a card's flag, but a state it makes now
 * says it. So: a two-word program that does nothing is started, a state is
 * made, and what it says of the card is set to "the game has written this
 * one". Loaded and made again, the state must say the same; and with a byte
 * of the card changed, or with no note in the state (an older core's), the
 * card must be new. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The little of libretro.h this needs, by its own numbers */
struct game { const char *path; const void *data; size_t size; const char *meta; };
struct variable { const char *key, *value; };
enum { SYSTEM_DIR = 9, PIXEL_FORMAT = 10, GET_VARIABLE = 15, LOG = 27, SAVE_DIR = 31 };

#define MARK "CCD1"
#define NEW  8u

static char dir[512];
static int fails;
#define CK(c, ...) do { if (!(c)) { fails++; printf("  FAIL "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void quiet(int level, const char *f, ...) { (void)level; (void)f; }

static bool env(unsigned cmd, void *data)
{
	switch (cmd & 0xffff) {
	case SYSTEM_DIR: case SAVE_DIR: *(const char **)data = dir; return true;
	case PIXEL_FORMAT: return true;
	case LOG: *(void (**)(int, const char *, ...))data = quiet; return true;
	case GET_VARIABLE: {
		struct variable *v = data;

		/* as ChaOS runs it (src/db.c), but no code made at run time */
		if (!strcmp(v->key, "pcsx_rearmed_memcard1")) v->value = "libretro";
		else if (!strcmp(v->key, "pcsx_rearmed_memcard2")) v->value = "none";
		else if (!strcmp(v->key, "pcsx_rearmed_bios")) v->value = "HLE";
		else if (!strcmp(v->key, "pcsx_rearmed_drc")) v->value = "disabled";
		else return false;
		return true;
	}
	}
	return false;
}
static void video(const void *d, unsigned w, unsigned h, size_t p) { (void)d; (void)w; (void)h; (void)p; }
static void audio(int16_t l, int16_t r) { (void)l; (void)r; }
static size_t audio_n(const int16_t *d, size_t n) { (void)d; return n; }
static void poll(void) { }
static int16_t input(unsigned a, unsigned b, unsigned c, unsigned d) { (void)a; (void)b; (void)c; (void)d; return 0; }

static uint32_t word(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void put(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

static uint8_t *note_in(uint8_t *b, size_t n) { return memmem(b, n, MARK, 4); }

int main(int argc, char **argv)
{
	static uint8_t exe[0x1000];
	char path[600];
	void *h;
	uint8_t *st, *again, *note, *card;
	size_t n;
	FILE *f;
	struct game g = { path, NULL, 0, NULL };
	void (*set_env)(bool (*)(unsigned, void *)), (*set_video)(void (*)(const void *, unsigned, unsigned, size_t));
	void (*set_audio)(void (*)(int16_t, int16_t)), (*set_audio_n)(size_t (*)(const int16_t *, size_t));
	void (*set_poll)(void (*)(void)), (*set_input)(int16_t (*)(unsigned, unsigned, unsigned, unsigned));
	void (*init)(void), (*run)(void), *(*mem)(unsigned);
	bool (*load)(const struct game *), (*ser)(void *, size_t), (*unser)(const void *, size_t);
	size_t (*size)(void), (*mem_size)(unsigned);

	if (argc < 3 || !(h = dlopen(argv[1], RTLD_NOW))) { printf("  FAIL %s\n", argc < 3 ? "usage: core dir" : dlerror()); return 1; }
	snprintf(dir, sizeof dir, "%s", argv[2]);
#define GET(v, name) if (!(*(void **)&(v) = dlsym(h, name))) { printf("  FAIL no %s\n", name); return 1; }
	GET(set_env, "retro_set_environment") GET(set_video, "retro_set_video_refresh")
	GET(set_audio, "retro_set_audio_sample") GET(set_audio_n, "retro_set_audio_sample_batch")
	GET(set_poll, "retro_set_input_poll") GET(set_input, "retro_set_input_state")
	GET(init, "retro_init") GET(load, "retro_load_game") GET(run, "retro_run")
	GET(ser, "retro_serialize") GET(unser, "retro_unserialize") GET(size, "retro_serialize_size")
	GET(mem, "retro_get_memory_data") GET(mem_size, "retro_get_memory_size")

	/* "b ." and its delay slot, at 0x80010000 */
	memcpy(exe, "PS-X EXE", 8);
	put(exe + 0x10, 0x80010000u); put(exe + 0x18, 0x80010000u); put(exe + 0x1c, 0x800); put(exe + 0x30, 0x801fff00u);
	put(exe + 0x800, 0x1000ffffu);
	snprintf(path, sizeof path, "%s/still.exe", dir);
	if (!(f = fopen(path, "wb")) || fwrite(exe, 1, sizeof exe, f) != sizeof exe || fclose(f)) { printf("  FAIL no program\n"); return 1; }

	set_env(env); set_video(video); set_audio(audio); set_audio_n(audio_n); set_poll(poll); set_input(input);
	init();
	if (!load(&g)) { printf("  FAIL the core didn't start the program\n"); return 1; }
	run(); run();
	CK(mem_size(0) == 128 * 1024 && (card = mem(0)), "the card is the game's .srm, 128 KB");
	card = mem(0);
	n = size();
	st = malloc(n); again = malloc(n);
	CK(ser(st, n) && (note = note_in(st, n)), "a state says which cards it was made with");
	if (fails) return 1;
	CK(word(note + 4) == NEW, "a card is new at the start (%u)", word(note + 4));

	put(note + 4, 0);      /* the game has written it since */
	CK(unser(st, n) && ser(again, n) && word(note_in(again, n) + 4) == 0, "resumed over the same card: it isn't new");
	run();
	CK(ser(again, n) && word(note_in(again, n) + 4) == 0, "nor a frame on");
	/* what the console's own memory holds there is as it always was */
	CK(unser(again, n), "a state made after a resume loads");

	card[0x2000] ^= 1;     /* one bit, in the first save */
	CK(unser(st, n) && ser(again, n) && word(note_in(again, n) + 4) == NEW, "resumed over a card that changed: new");
	card[0x2000] ^= 1;
	CK(unser(st, n) && ser(again, n) && word(note_in(again, n) + 4) == 0, "and as it was again: not new");
	card[128 * 1024 - 1] ^= 0x80;   /* and the very last */
	CK(unser(st, n) && ser(again, n) && word(note_in(again, n) + 4) == NEW, "its last byte counts too");
	card[128 * 1024 - 1] ^= 0x80;

	memset(note, 0, 4);    /* a state from before the patch */
	CK(unser(st, n), "an older core's state loads");
	CK(ser(again, n) && word(note_in(again, n) + 4) == NEW, "and its card is new, as it always was");
	if (!fails) printf("ok: a resume gives a PlayStation game its own memory card back\n");
	fflush(stdout);
	_Exit(fails != 0);     /* the core's own threads are left to the kernel */
}

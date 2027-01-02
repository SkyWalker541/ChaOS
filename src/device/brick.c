/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The TrimUI Brick (TG3040): the display, the buttons that arrive on three
 * different devices, the LEDs, the codec, the panel backlight, the battery,
 * and where things live on its card. Everything here is what makes a Brick a
 * Brick; the rest of TortOS reaches it through platform.h and device.h. */
#include "crtfilter.h"
#include "displayer.h"
#include "atomic.h"
#include "audioout.h"
#include "db.h"
#include "device.h"
#include "fbhold.h"
#include "portsticks.h"
#include "platform.h"
#include "volrungs.h"
#include "fits.h"

#include <errno.h>
#include <dirent.h>
#include <fcntl.h>
#ifdef __linux__
#include <linux/fb.h>
#include <stddef.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#endif
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static SDL_Window *win;
static SDL_Renderer *ren;

#define BITS_PER_LONG   (8 * (int)sizeof(long))
#define NLONGS(max)     (((max) + BITS_PER_LONG) / BITS_PER_LONG)
#define BIT_IS_SET(a,b) (((a)[(b) / BITS_PER_LONG] >> ((b) % BITS_PER_LONG)) & 1UL)

static int fd_pad = -1;     /* "Brick Gamepad": every button, the volume keys too */
static int fd_keys = -1;    /* "sunxi-keyboard": declares the volume keys, never sends them */
static int fd_power = -1;   /* "axp2202-pek" */
static int jack_fd = -1;
/* ChaOS: MENU as a modifier for brightness (key_in) */
static bool menu_held, menu_chorded, menu_release_next;
static bool shot_x;   /* ChaOS: the X of MENU + X, still down */
static in_button vol_as[2] = { IN_NONE, IN_NONE };    /* "audiocodec sunxi Audio Jack": the jack switch, for the settings */

/* TORTOS_INPUT_DEBUG=1 logs raw evdev codes, so one press tells you exactly
 * which device a control arrives on. */
static int dbg_input;
static bool dbg_input_env;   /* TORTOS_INPUT_DEBUG or the .input_debug marker */

/* ChaOS: About ChaOS > Logging > Button Presses, on top of the old ways */
void plat_input_debug(bool on) { dbg_input = on || dbg_input_env; }

#ifdef __linux__
/* Every button by its key code, as the Pixel 2 reads its own. brick-pad sends
 * the Pixel's codes: A, B, X and Y as SOUTH, EAST, NORTH and WEST, named for
 * their labels, and the d-pad as BTN_DPAD_*. Then the Brick's own: MENU, and
 * the two front keys - ChaOS: F1 and F2, rewind and fast forward in a game;
 * brightness is MENU plus the volume keys (key_in). */
static const struct { int code; in_button b; } keymap[] = {
	{ BTN_DPAD_UP, IN_UP },       { BTN_DPAD_DOWN, IN_DOWN },
	{ BTN_DPAD_LEFT, IN_LEFT },   { BTN_DPAD_RIGHT, IN_RIGHT },
	{ BTN_SOUTH, IN_ACCEPT },     { BTN_EAST, IN_BACK },
	{ BTN_NORTH, IN_X },          { BTN_WEST, IN_Y },
	{ BTN_TL, IN_L1 },            { BTN_TR, IN_R1 },
	{ BTN_SELECT, IN_SELECT },    { BTN_START, IN_START },
	{ BTN_MODE, IN_MENU },
	/* ChaOS: on the Brick Pro these are M1 and M2 (ChaOS's plastron patch 0056
	 * sends them as the Brick's); a player reads F1 and F2 on both */
	{ BTN_THUMBL, IN_F1 },        { BTN_THUMBR, IN_F2 },
	{ KEY_VOLUMEDOWN, IN_VOLDN }, { KEY_VOLUMEUP, IN_VOLUP },
	{ KEY_POWER, IN_POWER },
	/* ChaOS: L2 and R2, for the shelves' letter scrub */
	{ BTN_TL2, IN_L2 },           { BTN_TR2, IN_R2 },
	/* ChaOS: the Brick Pro's L3 and R3 (ChaOS's plastron patch 0054) */
	{ BTN_TRIGGER_HAPPY1, IN_L3 }, { BTN_TRIGGER_HAPPY2, IN_R3 },
	{ KEY_HOMEPAGE, IN_HOME },           /* ChaOS: the Brick Pro's, under its volume keys */
};
#endif

const char *P_ROOT = "/mnt/SDCARD/ChaOS";   /* TortOS/ on TortOS */
const char *P_CARD = "/mnt/SDCARD";
const char *P_ROMS = "/mnt/SDCARD/Roms";
const char *P_USERDATA = "/mnt/SDCARD/.userdata/brick";
const char *P_SHARED = "/mnt/SDCARD/.userdata/shared";
/* Over The Hare's page. On the card rather than in the binary so it can be
 * restyled with a text editor and a reload, which is the whole argument for
 * a file-transfer feature existing at all. */
const char *P_WEB = "/mnt/SDCARD/ChaOS/res/web";

const char *P_FONT = "/mnt/SDCARD/ChaOS/menu.ttf";

SDL_Renderer *plat_renderer(void) { return ren; }

/* The boot animation is plastron's splash, drawing into the framebuffer's
 * last page until TortOS draws. EGL's setup moves the screen to an empty page
 * before TortOS has drawn anything, which the splash puts back; so it is told
 * when the next move is TortOS's first frame, with a SIGUSR1, as on the
 * Pixel 2. By name, as nothing here knows its pid; none running (TrimUI's
 * firmware, or the splash already gone) is nothing to tell. */
static void signal_splash(int sig)
{
	DIR *proc = opendir("/proc");
	struct dirent *e;

	while (proc && (e = readdir(proc))) {
		char path[64], comm[32] = { 0 };
		int fd;

		if (e->d_name[0] < '1' || e->d_name[0] > '9') continue;
		if (!fits(snprintf(path, sizeof path, "/proc/%s/comm", e->d_name), sizeof path)) continue;
		if ((fd = open(path, O_RDONLY | O_CLOEXEC)) < 0) continue;
		if (read(fd, comm, sizeof comm - 1) > 0 && !strcmp(comm, "splash\n"))
			kill(atoi(e->d_name), sig);
		close(fd);
	}
	if (proc) closedir(proc);
}

/* The Brick's panel is the screen, so drawing to the screen is drawing to the
 * window. The first present tells the splash first, and goes on the kernel's
 * clock beside the splash's own lines, so the boot from power to shelf reads
 * off one log, as on the Pixel 2. */
/* ChaOS: plat_soft_begin's renderer, a picture in memory, and the panel's
 * pages while it is shown */
static SDL_Surface *soft;
#ifdef __linux__
static struct { int fd; uint8_t *mem; size_t len; unsigned stride; struct fb_var_screeninfo v; } soft_fb = { .fd = -1 };

static unsigned soft_frames;
unsigned plat_soft_frames(void) { return soft_frames; }

/* A screen's rows, worked on in three parts at once: for what the CPU does to a whole
 * screen while a game is stopped and its cores are free. The two others sleep between */
#define HANDS 2
static struct {
	SDL_sem *go[HANDS], *done;
	void (*work)(void *ctx, int from, int until);
	void *ctx;
	int rows, hands;
	bool tried;
} hands;

static int hands_part(int part) { return hands.rows * part / (hands.hands + 1); }

static int hands_one(void *arg)
{
	const int me = (int)(intptr_t)arg;

	for (;;) {
		if (SDL_SemWait(hands.go[me]) != 0) return 0;
		hands.work(hands.ctx, hands_part(me + 1), hands_part(me + 2));
		SDL_SemPost(hands.done);
	}
}

/* The main thread's alone */
static void hands_rows(void (*work)(void *ctx, int from, int until), void *ctx, int rows)
{
	int i;

	if (!hands.tried) {
		hands.tried = true;
		hands.done = SDL_CreateSemaphore(0);
		for (i = 0; i < HANDS && hands.done && SDL_GetCPUCount() > i + 1; i++) {
			SDL_Thread *t = (hands.go[i] = SDL_CreateSemaphore(0)) ? SDL_CreateThread(hands_one, "chaos-rows", (void *)(intptr_t)i) : NULL;

			if (!t) break;
			SDL_DetachThread(t);
			hands.hands++;
		}
	}
	hands.work = work;
	hands.ctx = ctx;
	hands.rows = rows;
	for (i = 0; i < hands.hands; i++) SDL_SemPost(hands.go[i]);
	work(ctx, 0, hands_part(1));
	for (i = 0; i < hands.hands; i++) SDL_SemWait(hands.done);
}

/* Dreamcast's menus to the panel, each row through the filter's (crt_through) or as it
 * is, opaque: the display engine reads the top byte as alpha */
typedef struct { uint8_t *to; const uint32_t *over; int lines; } soft_ctx;

static void soft_rows(void *ctx, int from, int until)
{
	const soft_ctx *c = ctx;
	int x, y;

	for (y = from; y < until; y++) {
		uint32_t *d = (uint32_t *)(c->to + (size_t)y * soft_fb.stride);
		const uint32_t *p = (const uint32_t *)((const uint8_t *)soft->pixels + (size_t)y * soft->pitch);

		if (c->over) crt_through(d, p, c->over + (size_t)(y % c->lines) * soft->w, soft->w);
		else for (x = 0; x < soft->w; x++) d[x] = p[x] | 0xff000000u;
	}
}

static void soft_present(const uint32_t *over, int lines)
{
	unsigned page = soft_fb.v.yoffset / soft_fb.v.yres;

	SDL_RenderFlush(ren);
	if (!soft_fb.mem) return;
	soft_frames++;
	page = page ? 0 : 1;
	hands_rows(soft_rows, &(soft_ctx){ soft_fb.mem + (size_t)page * soft_fb.v.yres * soft_fb.stride, over, lines }, soft->h);
	soft_fb.v.yoffset = page * soft_fb.v.yres;
	ioctl(soft_fb.fd, FBIOPAN_DISPLAY, &soft_fb.v);   /* waits for the panel's refresh */
}
#endif

#ifndef __linux__
unsigned plat_soft_frames(void) { return 0; }
#endif

SDL_Surface *plat_soft_picture(void) { return soft; }

bool plat_soft_begin(void)
{
	if (soft) return true;
	soft = SDL_CreateRGBSurfaceWithFormat(0, TORTOS_SCREEN_W, TORTOS_SCREEN_H, 32, SDL_PIXELFORMAT_ARGB8888);
	if (soft && !(ren = SDL_CreateSoftwareRenderer(soft))) { SDL_FreeSurface(soft); soft = NULL; }
	if (!soft) { fprintf(stderr, "screen: no picture to draw in: %s\n", SDL_GetError()); return false; }
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
	return true;
}

bool plat_soft_show(bool on)
{
#ifdef __linux__
	struct fb_fix_screeninfo f;

	if (soft_fb.mem) { munmap(soft_fb.mem, soft_fb.len); soft_fb.mem = NULL; }
	if (soft_fb.fd >= 0) { close(soft_fb.fd); soft_fb.fd = -1; }
	if (!on) return true;
	if (!soft || (soft_fb.fd = open("/dev/fb0", O_RDWR | O_CLOEXEC)) < 0) return false;
	if (ioctl(soft_fb.fd, FBIOGET_VSCREENINFO, &soft_fb.v) != 0 || ioctl(soft_fb.fd, FBIOGET_FSCREENINFO, &f) != 0 ||
	    soft_fb.v.bits_per_pixel != 32 || (int)soft_fb.v.xres != soft->w || (int)soft_fb.v.yres != soft->h ||
	    (size_t)f.smem_len < (size_t)f.line_length * soft_fb.v.yres * 2 || soft_fb.v.yres_virtual < soft_fb.v.yres * 2) {
		fprintf(stderr, "screen: the framebuffer isn't the menu's shape (%ux%u)\n", soft_fb.v.xres, soft_fb.v.yres);
		plat_soft_show(false);
		return false;
	}
	soft_fb.stride = f.line_length;
	soft_fb.len = f.smem_len;
	soft_fb.mem = mmap(NULL, soft_fb.len, PROT_READ | PROT_WRITE, MAP_SHARED, soft_fb.fd, 0);
	if (soft_fb.mem == MAP_FAILED) { soft_fb.mem = NULL; plat_soft_show(false); return false; }
	return true;
#else
	(void)on;
	return soft != NULL;
#endif
}

/* ChaOS: how smoothly frames come, by what they are of. A frame is timed from
 * the one before it, where both are of the same thing: a shelf at rest draws
 * none, and says so (render). */
#define FRAME_KINDS 9
static struct { const char *of; unsigned n, late; uint64_t sum, cpu; unsigned worst; } frames[FRAME_KINDS];      /* cpu: this thread's */
static const char *frames_of;
static int frames_said;

void plat_frames_of(const char *what) { frames_of = what; }

static void frames_note(void)
{
	static uint64_t was, was_cpu;
	static const char *was_of;
	struct timespec t;
	uint64_t cpu;
	const char *of = frames_of;
	uint64_t now;
	unsigned d;
	int i;

	clock_gettime(CLOCK_MONOTONIC, &t);
	now = (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
	d = of != was_of || now - was > 2000000 ? 0 : (unsigned)(now - was);
	was = now;
	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t);
	cpu = (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u - was_cpu;
	was_cpu += cpu;
	was_of = of;
	frames_of = NULL;            /* each says what it is */
	if (!of || !d || frames_said >= 60) return;
	for (i = 0; i < FRAME_KINDS - 1 && frames[i].of && frames[i].of != of; i++) ;
	if (frames[i].of != of) { memset(&frames[i], 0, sizeof frames[i]); frames[i].of = of; }
	frames[i].n++;
	frames[i].sum += d;
	frames[i].cpu += cpu;
	if (d > 250000) { fprintf(stderr, "frames: %s: %u ms with none\n", of, d / 1000); frames_said++; }
	if (d > 20000) frames[i].late++;      /* one a screen missed, at 60 a second */
	if (d > frames[i].worst) frames[i].worst = d;
	if (frames[i].n < 1200) return;
	fprintf(stderr, "frames: %s: %.1f a second, %u of %u late, the longest %.1f ms, %.1f ms of CPU each\n", of,
	        frames[i].n * 1e6 / (double)frames[i].sum, frames[i].late, frames[i].n, frames[i].worst / 1000.0,
	        (double)frames[i].cpu / frames[i].n / 1000.0);
	frames_said++;
	memset(&frames[i], 0, sizeof frames[i]);
	frames[i].of = of;
}

void plat_present(void)
{
	static bool shown;

	if (plat_frozen) return;   /* ChaOS: power off's logo stays */
#ifdef __linux__
	if (soft) {
		int lines = 1;
		const uint32_t *over = plat_over_soft ? plat_over_soft(&lines) : NULL;

		plat_shot_frame(ren, over, lines);
		soft_present(over, lines);
		return;
	}
#endif

	if (!shown) {
		signal_splash(SIGUSR1);
#ifdef __linux__
		struct timespec now;
		char line[64];
		int fd;

		clock_gettime(CLOCK_BOOTTIME, &now);
		snprintf(line, sizeof line, "tortos: first frame at %.3f s\n",
		         now.tv_sec + now.tv_nsec / 1e9);
		if ((fd = open("/dev/kmsg", O_WRONLY | O_CLOEXEC)) >= 0) {
			if (write(fd, line, strlen(line)) < 0) { /* not fatal */ }
			close(fd);
		}
#endif
		shown = true;
	}
	if (plat_over_hook) plat_over_hook(ren);
	plat_shot_frame(ren, NULL, 1);   /* ChaOS: MENU + X: before the swap, after which it is undefined */
	SDL_RenderPresent(ren);
	frames_note();
}
void plat_draw_to_screen(void) { SDL_SetRenderTarget(ren, NULL); }

#ifdef __linux__
/* The frame read back into every page of fb0 (fbhold.h). Only a 32-bit
 * framebuffer the frame's own size, as the Brick's is; anything else (a
 * desktop build, no fb0) is left alone, and the GPU's own present stands. */
static void hold_in_fb(const SDL_Surface *s)
{
	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo f;
	uint8_t *m;
	int fd, pages;

	if ((fd = open("/dev/fb0", O_RDWR | O_CLOEXEC)) < 0) return;
	if (ioctl(fd, FBIOGET_VSCREENINFO, &v) != 0 || ioctl(fd, FBIOGET_FSCREENINFO, &f) != 0 ||
	    v.bits_per_pixel != 32 || (int)v.xres != s->w || (int)v.yres != s->h ||
	    !f.line_length || !f.smem_len) {
		fprintf(stderr, "power: the framebuffer is not the frame's shape; logo left to the GPU\n");
		close(fd);
		return;
	}
	pages = (int)(f.smem_len / ((size_t)v.yres * f.line_length));
	m = mmap(NULL, (size_t)pages * v.yres * f.line_length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (m != MAP_FAILED) {
		if (!fbhold_fill(m, pages, f.line_length, s->pixels, (size_t)s->pitch, s->w, s->h))
			fprintf(stderr, "power: the logo could not be copied into the framebuffer\n");
		munmap(m, (size_t)pages * v.yres * f.line_length);
	}
	close(fd);
}
#endif

void plat_present_hold(void)
{
	SDL_Surface *s = NULL;
#ifdef __linux__
	int w = 0, h = 0;

	/* Read before the present: what is drawn is the back buffer, and after
	 * the swap what it holds is undefined */
	if (SDL_GetRendererOutputSize(ren, &w, &h) == 0 && w > 0 && h > 0 &&
	    (s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888)) &&
	    SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) != 0) {
		SDL_FreeSurface(s);
		s = NULL;
	}
#endif
	plat_over_soft = NULL;
	plat_over_hook = NULL;   /* ChaOS: the logo as it is, here as in the framebuffer */
	plat_present();
	plat_present_freeze();
#ifdef __linux__
	if (s) {
		hold_in_fb(s);
		SDL_FreeSurface(s);
	}
#endif
}

bool plat_video_init(void)
{
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
#ifdef __linux__
	SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengl");
	/* plastron loads the GPU's display driver while TortOS starts rather than
	 * before it, as nothing needs it until here: so this waits for it, which
	 * it normally doesn't have to. Only where it is plastron's module, which
	 * shows in /sys/module once loaded; 2 s at most. */
	if (access("/usr/lib/brick/dc_sunxi.ko", F_OK) == 0) {
		unsigned t0 = plat_now_ms(), waited;

		while (access("/sys/module/dc_sunxi", F_OK) != 0 && plat_now_ms() - t0 < 2000)
			usleep(2000);
		waited = plat_now_ms() - t0;
		if (waited >= 2)
			fprintf(stderr, "video: waited %u ms for the GPU's display driver\n", waited);
	}
#endif
	if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
		fprintf(stderr, "video init: %s\n", SDL_GetError());
		return false;
	}
	SDL_ShowCursor(SDL_DISABLE);
	win = SDL_CreateWindow("ChaOS", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
	                       TORTOS_SCREEN_W, TORTOS_SCREEN_H,
	                       SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
	if (!win) {
		fprintf(stderr, "window: %s\n", SDL_GetError());
		return false;
	}
	ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
	if (!ren) {
		fprintf(stderr, "renderer: %s\n", SDL_GetError());
		return false;
	}
	SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
	/* Whether vsync was GRANTED, not whether it was asked for. PRESENTVSYNC
	 * is a request the driver may decline in silence, and the shelf loop has
	 * no delay in it - so a declined request is not a slower animation, it is
	 * an uncapped loop presenting mid-scanout. This line existed and read
	 * info.name only, which is how the request came to be talked about as if
	 * it were the result. */
	SDL_RendererInfo info;
	if (SDL_GetRendererInfo(ren, &info) == 0)
		fprintf(stderr, "renderer: %s, driver: %s, vsync %s\n",
		        info.name, SDL_GetCurrentVideoDriver(),
		        (info.flags & SDL_RENDERER_PRESENTVSYNC) ? "granted"
		                                                 : "DECLINED (requested)");
	/* The cube turns two offscreen faces, so this is load-bearing rather than
	 * informational: without it the vertical shelves have nothing to draw. */
	if (SDL_GetRendererInfo(ren, &info) == 0)
		fprintf(stderr, "renderer: render-to-texture %s\n",
		        (info.flags & SDL_RENDERER_TARGETTEXTURE) ? "available"
		                                                  : "MISSING");
	return true;
}

void plat_video_quit(void)
{
	plat_osd_forget();
	if (ren) { SDL_DestroyRenderer(ren); ren = NULL; }
	if (win) { SDL_DestroyWindow(win); win = NULL; }
	SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

#ifdef __linux__
/* Every input device this file wants, found by what each reports, not by
 * number, in one pass, as pixel2.c finds the Pixel 2's: there is no udev, and
 * enumeration order is not a promise. Every node is kept but the ones not
 * wanted, as closing one waits out an RCU grace period in the kernel. */
static void input_scan(void)
{
	unsigned long keys[NLONGS(KEY_MAX)], sw[NLONGS(SW_MAX)];
	char path[32];
	int i, fd;

	for (i = 0; i < 32; i++) {
		bool kept = true;

		snprintf(path, sizeof path, "/dev/input/event%d", i);
		if ((fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC)) < 0) continue;
		memset(keys, 0, sizeof keys);
		memset(sw, 0, sizeof sw);
		ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
		ioctl(fd, EVIOCGBIT(EV_SW, sizeof sw), sw);
		if      (fd_pad < 0   && BIT_IS_SET(keys, BTN_SOUTH))           fd_pad = fd;
		else if (fd_keys < 0  && BIT_IS_SET(keys, KEY_VOLUMEUP))        fd_keys = fd;
		else if (fd_power < 0 && BIT_IS_SET(keys, KEY_POWER))           fd_power = fd;
		else if (jack_fd < 0  && BIT_IS_SET(sw, SW_HEADPHONE_INSERT))   jack_fd = fd;
		else kept = false;
		if (!kept) close(fd);
	}
}
#endif

static bool g_sticks;          /* ChaOS: the Brick Pro's, below */
#ifdef __linux__
static const int stick_abs[4];  /* ChaOS: below, with the sticks */
#endif
static int g_raw[4];
static unsigned g_stick_dirs, g_pad_dirs;
static void sticks_load(void);

bool plat_input_init(void)
{
	char marker[512];
	snprintf(marker, sizeof marker, "%s/.input_debug", P_ROOT);
	dbg_input_env = getenv("TORTOS_INPUT_DEBUG") != NULL || access(marker, F_OK) == 0;
	dbg_input = dbg_input || dbg_input_env;
#ifdef __linux__
	if (fd_pad < 0 || fd_keys < 0 || fd_power < 0) input_scan();
	if (fd_pad < 0)   fprintf(stderr, "input: no gamepad found\n");
	if (fd_keys < 0)  fprintf(stderr, "input: no volume keys found\n");
	if (fd_power < 0) fprintf(stderr, "input: no power key found\n");
	if (fd_pad >= 0 && !g_sticks) {
		unsigned long abs[NLONGS(ABS_MAX)];

		memset(abs, 0, sizeof abs);
		ioctl(fd_pad, EVIOCGBIT(EV_ABS, sizeof abs), abs);
		g_sticks = BIT_IS_SET(abs, ABS_X) && BIT_IS_SET(abs, ABS_RY);
		if (g_sticks) { fprintf(stderr, "input: two sticks (Brick Pro)\n"); sticks_load(); }
	}
#endif
	return true;
}

/* Throw away everything that queued up while a game owned the screen. */
void plat_input_flush(void)
{
	SDL_Event e;
	SDL_PumpEvents();
	while (SDL_PollEvent(&e)) { }
#ifdef __linux__
	{
		struct input_event ev;
		int fds[3], i;
		fds[0] = fd_power; fds[1] = fd_keys; fds[2] = fd_pad;
		for (i = 0; i < 3; i++)
			while (fds[i] >= 0 &&
			       read(fds[i], &ev, sizeof ev) == (ssize_t)sizeof ev) { }
		/* ChaOS: a MENU held across this is not a tap on its release */
		menu_held = menu_chorded = shot_x = false;
		vol_as[0] = vol_as[1] = IN_NONE;
		/* ChaOS: the sticks' moves were thrown away with the rest, so read
		 * where they are now; a stick let go of in a game would otherwise
		 * still be held here and scroll a menu by itself (Brick Pro) */
		g_pad_dirs = g_stick_dirs = 0;
		if (g_sticks && fd_pad >= 0) {
			struct input_absinfo ai;

			for (i = 0; i < 4; i++)
				if (ioctl(fd_pad, EVIOCGABS(stick_abs[i]), &ai) == 0) g_raw[i] = ai.value;
		}
	}
#endif
}

/* No wait, as on the Pixel 2: the keys are read straight from the kernel, and
 * a boot on plastron makes no input noise (three recorded 2026-10-12: a plain
 * one, power held, buttons pressed, had nothing but the presses themselves),
 * so emptying the queues is enough. The 350 ms this replaces waited out
 * TrimUI's input daemon. */
void plat_input_settle(in_state *st)
{
	plat_input_flush();
	memset(st, 0, sizeof *st);
}

/* The descriptors stay open: they are display-independent. */
void plat_input_quit(void) { }

/* ---- ChaOS: the Brick Pro's sticks ------------------------------------------
 *
 * brick-pad reports them raw (0 to 4095 each way) on the Brick Pro. In the
 * menus the left stick moves as the d-pad does, pushed past half its way and
 * let go below a third, so a stick resting near the line doesn't flicker.
 * Calibrate Sticks (main.c) learns the device's own ends, middles and which
 * way is which into sticks.cfg; Diatom reads the same file for the games.
 * Without it, portsticks_default: each axis its own, at rest where it was
 * when ChaOS started, falling toward right and down as a Brick Pro's do. */
#ifdef __linux__
static const int stick_abs[4] = { ABS_X, ABS_Y, ABS_RX, ABS_RY };
#endif
static int  g_raw[4];
static plat_stick_cal g_cal[4];
static stick_feel g_feel[2] = { STICK_FEEL_USUAL, STICK_FEEL_USUAL };   /* the left's, the right's (portsticks.h) */
static bool g_stick_idle;              /* the left stick moves no menu: a page that shows the sticks */
static unsigned g_stick_dirs;          /* the d-pad directions the left stick holds */
/* ChaOS: and the ones the d-pad itself holds, so letting go of one doesn't let
 * go of a direction the other still holds (left, right, up, down) */
static unsigned g_pad_dirs;
static const in_button dir_btn[4] = { IN_LEFT, IN_RIGHT, IN_UP, IN_DOWN };

static void lights_sticks(void);   /* the lights that answer to them */

static void sticks_load(void)
{
	static const char *const name[4] = { "lx", "ly", "rx", "ry" };
	char path[512], line[96];
	FILE *f;
	int i;

	for (i = 0; i < 4; i++) {
#ifdef __linux__
		struct input_absinfo ai;

		if (fd_pad >= 0 && ioctl(fd_pad, EVIOCGABS(stick_abs[i]), &ai) == 0) g_raw[i] = ai.value;
#endif
		{
			portsticks_cal d;

			portsticks_default(&d, i, g_raw[i]);
			g_cal[i].idx = d.idx; g_cal[i].neg = d.neg; g_cal[i].mid = d.mid; g_cal[i].pos = d.pos;
		}
	}
	snprintf(path, sizeof path, "%s/sticks.cfg", P_USERDATA);
	g_feel[0] = g_feel[1] = (stick_feel)STICK_FEEL_USUAL;
	if (!(f = fopen(path, "r"))) { lights_sticks(); return; }
	while (fgets(line, sizeof line, f)) {
		char n[8];
		int idx, neg, mid, pos;

		if (stick_feel_line(line, g_feel)) continue;
		if (sscanf(line, "%7s %d %d %d %d", n, &idx, &neg, &mid, &pos) != 5) continue;
		if (idx < 0 || idx > 3 || neg == mid || pos == mid) continue;
		for (i = 0; i < 4; i++)
			if (!strcmp(n, name[i])) {
				g_cal[i].idx = idx; g_cal[i].neg = neg; g_cal[i].mid = mid; g_cal[i].pos = pos;
			}
	}
	fclose(f);
	lights_sticks();
}

/* ChaOS: the fallback kernel (dist/brick/plastron/source/boot.cmd). The
 * boot script counts each start in the RTC's general purpose register 7,
 * tagged "CB" (0x4342 above a count of 0, 1 or 2), and boots the kernel
 * before (ImageProSafe.lz4) after two starts that never got here. It names
 * the kernel it booted on the command line: chaoskernel=main or =safe. A
 * main start that got here sets the count back to none. A safe one sets it
 * to 1, so the next start tries main once more: a fluke (a flat battery, two
 * forced offs mid-boot) doesn't leave the Pro on the old kernel for good, at
 * the cost of one more failed start per power-on with a broken one (the
 * separate review). Only the tagged register is written. */
#define BOOTCOUNT_REG   0x0700011cUL
#define BOOTCOUNT_TAG   0x43420000u
void plat_boot_reached(void)
{
	static bool done;
	char line[2048];
	const char *k;
	size_t n = 0;
	FILE *f;
	int fd;
	void *map;
	volatile uint32_t *reg;
	uint32_t v;
	bool safe;

	if (done) return;
	done = true;
	if (!(f = fopen("/proc/cmdline", "r"))) return;
	n = fread(line, 1, sizeof line - 1, f);
	fclose(f);
	line[n] = '\0';
	if (!(k = strstr(line, "chaoskernel="))) return;   /* no count: an older boot.scr */
	k += strlen("chaoskernel=");
	safe = strncmp(k, "main", 4) != 0 || (k[4] && k[4] != ' ' && k[4] != '\n');
	/* which kernel, every boot: test image 2's logs couldn't say */
	fprintf(stderr, "boot: kernel %s\n", safe ? "safe" : "main");
	if (safe)
		fprintf(stderr, "boot: on the fallback kernel; the newer one didn't reach the shelf "
		        "in two starts, and is tried again at the next start\n");
	/* the panic restart is for the boot (boot.scr's panic=10): from here a
	 * panic hangs as it always did, not restarting at power off */
	else if (strstr(line, " panic=") && (f = fopen("/proc/sys/kernel/panic", "w"))) {
		fputs("0\n", f);
		fclose(f);
	}
	if ((fd = open("/dev/mem", O_RDWR | O_SYNC | O_CLOEXEC)) < 0) {
		fprintf(stderr, "boot: couldn't clear the start count\n");
		return;
	}
	map = mmap(NULL, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, (off_t)(BOOTCOUNT_REG & ~0xfffUL));
	close(fd);
	if (map == MAP_FAILED) {
		fprintf(stderr, "boot: couldn't clear the start count\n");
		return;
	}
	reg = (volatile uint32_t *)((char *)map + (BOOTCOUNT_REG & 0xfffUL));
	v = *reg;
	/* main: none; safe: 1, so the next start tries main once more */
	if ((v & 0xffff0000u) == BOOTCOUNT_TAG) *reg = safe ? BOOTCOUNT_TAG + 1 : BOOTCOUNT_TAG;
	munmap(map, 4096);
}

/* ChaOS: a Brick or a Brick Pro: the A133 its device tree says it is, in
 * its compatible list ("allwinner,a133" on both; the Brick's model reads
 * only "sun50iw10"). A desktop, even an Arm one, is no A133. */
bool plat_clock_settable(void)
{
	char list[256];
	FILE *f = fopen("/proc/device-tree/compatible", "r");
	size_t n, i;

	if (!f) return false;
	n = fread(list, 1, sizeof list - 1, f);
	fclose(f);
	list[n] = '\0';
	for (i = 0; i < n; i += strlen(list + i) + 1)   /* NUL-separated entries */
		if (!strcmp(list + i, "allwinner,a133")) return true;
	return false;
}

bool plat_is_brick_pro(void)
{
	char model[64] = { 0 };
	FILE *f = fopen("/proc/device-tree/model", "r");

	if (f) {
		size_t n = fread(model, 1, sizeof model - 1, f);

		fclose(f);
		model[n] = '\0';
		return strstr(model, "Brick Pro") != NULL;
	}
	return g_sticks;
}

bool plat_sticks(int raw[4])
{
	int i;

	for (i = 0; i < 4; i++) raw[i] = g_raw[i];
	return g_sticks;
}

/* (on a device with none there is nothing to read; the checks' host has the file) */
void plat_sticks_reload(void) { if (g_sticks || fd_pad < 0) sticks_load(); }

bool plat_sticks_cal(plat_stick_cal out[4])
{
	memcpy(out, g_cal, sizeof g_cal);
	return g_sticks;
}

void plat_sticks_feel(stick_feel out[2]) { memcpy(out, g_feel, sizeof g_feel); }
void plat_sticks_idle(bool on) { g_stick_idle = on; }

/* A direction, -1 to 1 */
float plat_stick_axis(const plat_stick_cal *c, const int raw[4])
{
	float r = (float)raw[c->idx], mid = (float)c->mid, v;
	bool plus = (r >= mid) == (c->pos >= c->mid);
	float end = plus ? (float)c->pos : (float)c->neg;

	v = (r - mid) / (end - mid);
	if (v > 1) v = 1;
	if (v < 0) v = 0;
	return plus ? v : -v;
}

bool plat_panel_info(char *out, size_t n, double *hz)
{
#ifdef __linux__
	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo f;
	int fd = open("/dev/fb0", O_RDONLY | O_CLOEXEC);
	double rate = 0;

	if (fd < 0) return false;
	if (ioctl(fd, FBIOGET_VSCREENINFO, &v) != 0 || ioctl(fd, FBIOGET_FSCREENINFO, &f) != 0) {
		close(fd);
		return false;
	}
	close(fd);
	if (v.pixclock) {
		double total = (double)(v.xres + v.left_margin + v.right_margin + v.hsync_len) *
		               (v.yres + v.upper_margin + v.lower_margin + v.vsync_len);
		if (total > 0) rate = 1e12 / v.pixclock / total;
	}
	if (hz) *hz = rate;
	snprintf(out, n, "%ux%u, %u bpp, fb %ux%u, stride %u, rgba %u/%u/%u/%u, rotate %u, %.2f Hz",
	         v.xres, v.yres, v.bits_per_pixel, v.xres_virtual, v.yres_virtual, f.line_length,
	         v.red.offset, v.green.offset, v.blue.offset, v.transp.offset, v.rotate, rate);
	return true;
#else
	(void)out; (void)n; (void)hz;
	return false;
#endif
}

/* ChaOS: the sticks for a port (portsticks.h): the mapping's fields for
 * SDL, and each axis's range set around its calibrated middle until the port
 * ends. NULL with no sticks, or on the way back. */
const char *plat_port_sticks(int how)
{
	static char map[128];
#ifdef __linux__
	static struct input_absinfo saved[4];
	static int was_set[4];
	int i;

	if (how == PORT_STICKS_BACK) {
		for (i = 0; i < 4; i++)
			if (was_set[i] && fd_pad >= 0) ioctl(fd_pad, EVIOCSABS(stick_abs[i]), &saved[i]);
		memset(was_set, 0, sizeof was_set);
		return NULL;
	}
	if (!g_sticks || fd_pad < 0) return NULL;
	{
		unsigned long abs_bits[NLONGS(ABS_MAX)];
		portsticks_cal cal[4];
		portsticks_range range[4];
		const stick_feel plain[2] = { { 8, 100, 0 }, { 8, 100, 0 } };
		int sdl_axis[4], set[4], code, n = 0, r;

		/* SDL's numbering: every axis the device has, in ABS order, the
		 * hats left out (SDL2's linux joystick, ConfigJoystick) */
		memset(abs_bits, 0, sizeof abs_bits);
		ioctl(fd_pad, EVIOCGBIT(EV_ABS, sizeof abs_bits), abs_bits);
		for (r = 0; r < 4; r++) sdl_axis[r] = -1;
		for (code = 0; code < ABS_MAX; code++) {
			if (code == ABS_HAT0X) { code = ABS_HAT3Y; continue; }
			if (!BIT_IS_SET(abs_bits, code)) continue;
			for (r = 0; r < 4; r++) if (stick_abs[r] == code) sdl_axis[r] = n;
			n++;
		}
		for (i = 0; i < 4; i++) {
			cal[i].idx = g_cal[i].idx; cal[i].neg = g_cal[i].neg;
			cal[i].mid = g_cal[i].mid; cal[i].pos = g_cal[i].pos;
		}
		if (!portsticks_build(cal, sdl_axis, how == PORT_STICKS_PLAIN ? plain : g_feel, map, sizeof map, range, set)) return NULL;
		for (r = 0; r < 4; r++) {
			struct input_absinfo ai;

			if (!set[r] || ioctl(fd_pad, EVIOCGABS(stick_abs[r]), &ai) != 0) continue;
			saved[r] = ai;
			ai.minimum = range[r].min;
			ai.maximum = range[r].max;
			ai.flat = range[r].flat;
			if (ioctl(fd_pad, EVIOCSABS(stick_abs[r]), &ai) == 0) was_set[r] = 1;
		}
		fprintf(stderr, "input: sticks for the port: %s\n", map);
		return map;
	}
#else
	(void)how;
	(void)map;
	return NULL;
#endif
}

static void sticks_dpad(in_state *st)
{
	float x = plat_stick_axis(&g_cal[0], g_raw), y = plat_stick_axis(&g_cal[1], g_raw);
	float v[4] = { -x, x, -y, y };
	int i;

	if (g_stick_idle) memset(v, 0, sizeof v);

	for (i = 0; i < 4; i++) {
		bool held = g_stick_dirs & (1u << i), want = held ? v[i] > portsticks_back(&g_feel[0]) : v[i] > portsticks_push(&g_feel[0]);

		if (want == held) continue;
		g_stick_dirs ^= 1u << i;
		plat_set_btn(st, dir_btn[i], want || (g_pad_dirs & (1u << i)));
	}
}

#ifdef __linux__
/* ChaOS: brightness is MENU plus the volume keys. So MENU is a modifier, and
 * like the Pixel 2's FUNCTION it is told only on its release, and only when it
 * changed no brightness meanwhile: a tap is MENU, a chord is not. Nothing in
 * the launcher waits on MENU being held, so a tap reported a moment later
 * costs nothing. */
static void key_in(in_state *st, int code, bool down)
{
	size_t i;

	if (code == BTN_MODE) {
		if (down) {
			menu_held = true;
			menu_chorded = false;
		} else if (menu_held) {
			menu_held = false;
			if (!menu_chorded) {
				plat_set_btn(st, IN_MENU, true);
				menu_release_next = true;
			}
		}
		return;
	}
	/* ChaOS: MENU + X, a screenshot, as in games: the X is MENU's, so no
	 * screen sees it, nor its letting go */
	if (code == BTN_NORTH) {
		if (down && menu_held) {
			shot_x = menu_chorded = true;
			plat_shot_press(st);
			menu_release_next = true;
			return;
		}
		if (!down && shot_x) { shot_x = false; return; }
		shot_x = false;          /* its letting go was thrown away: a plain X again */
	}
	if (code == KEY_VOLUMEUP || code == KEY_VOLUMEDOWN) {
		int k = code == KEY_VOLUMEUP ? 0 : 1;

		if (down) {
			if (menu_held) {
				vol_as[k] = k == 0 ? IN_BRIGHTUP : IN_BRIGHTDN;
				menu_chorded = true;
			} else {
				vol_as[k] = k == 0 ? IN_VOLUP : IN_VOLDN;
			}
			plat_set_btn(st, vol_as[k], true);
		} else if (vol_as[k] != IN_NONE) {
			/* let go as whatever it went down as */
			plat_set_btn(st, vol_as[k], false);
			vol_as[k] = IN_NONE;
		}
		return;
	}
	for (i = 0; i < sizeof keymap / sizeof keymap[0]; i++)
		if (keymap[i].code == code) {
			unsigned k;

			for (k = 0; k < 4; k++)
				if (keymap[i].b == dir_btn[k]) break;
			if (k < 4) {   /* a d-pad direction: held while either holds it */
				if (down) g_pad_dirs |= 1u << k; else g_pad_dirs &= ~(1u << k);
				plat_set_btn(st, keymap[i].b, down || (g_stick_dirs & (1u << k)));
				return;
			}
			if (down && menu_held && keymap[i].b == IN_F1) menu_chorded = true;   /* MENU + F1, the player */
			plat_set_btn(st, keymap[i].b, down);
			return;
		}
}
#endif

/* A MENU tap reported last poll is let go of on this one. */
static void menu_tap_end(in_state *st)
{
#ifdef __linux__
	if (menu_release_next) {
		plat_set_btn(st, IN_MENU, false);
		menu_release_next = false;
	}
#else
	(void)st;
#endif
}

#ifdef __linux__
/* ChaOS: what was let go of while the pad's queue ran over, from the kernel.
 * The Brick Pro's sticks report every 10 ms, so 64 events are an eighth of a
 * second: a screen that took longer over one press (a Dreamcast game drawn
 * again under its menu) never read that the button was let go of, and went on
 * pressing it (the maintainer, 2.9.6-test: the Shader row going round by
 * itself). Only ever a letting go: a button still held may have been thrown
 * away on purpose as a screen opened (plat_input_flush), and is no new press
 * (the separate review). */
static void pad_resync(in_state *st)
{
	unsigned long held[NLONGS(KEY_MAX)] = { 0 };
	size_t i;

	if (ioctl(fd_pad, EVIOCGKEY(sizeof held), held) < 0) memset(held, 0, sizeof held);
	for (i = 0; i < sizeof keymap / sizeof keymap[0]; i++) {
		if (keymap[i].code == KEY_POWER || BIT_IS_SET(held, keymap[i].code)) continue;
		if (keymap[i].code == BTN_MODE) menu_held = false;    /* no tap */
		else key_in(st, keymap[i].code, false);
	}
	for (i = 0; g_sticks && i < 4; i++) {
		struct input_absinfo ai;

		if (ioctl(fd_pad, EVIOCGABS(stick_abs[i]), &ai) == 0) g_raw[i] = ai.value;
	}
}
#endif

#ifdef __linux__
static bool pad_key_down(int code)
{
	unsigned long held[NLONGS(KEY_MAX)] = { 0 };

	return fd_pad >= 0 && ioctl(fd_pad, EVIOCGKEY(sizeof held), held) >= 0 && BIT_IS_SET(held, code);
}
#endif

/* As the kernel has it as well: a screen that opens forgets what was held
 * before it (plat_input_flush), and MENU kept down through F1 twice is still
 * MENU + F1 the second time */
bool plat_menu_held(void)
{
#ifdef __linux__
	return menu_held || pad_key_down(BTN_MODE);
#else
	return false;
#endif
}

bool plat_chord_held(void)
{
#ifdef __linux__
	return pad_key_down(BTN_MODE) || pad_key_down(BTN_THUMBL);
#else
	return false;
#endif
}


static void poll_fd(int fd, in_state *st)
{
#ifdef __linux__
	struct input_event ev;
	size_t i;
	bool moved = false, lost = false;

	while (fd >= 0 && read(fd, &ev, sizeof ev) == (ssize_t)sizeof ev) {
		if (ev.type == EV_SYN && ev.code == SYN_DROPPED && fd == fd_pad) {
			lost = true;
			menu_chorded = true;    /* MENU held over a gap: with what can't be told, so no tap */
		}
		if (ev.type == EV_ABS && fd == fd_pad && g_sticks) {
			for (i = 0; i < 4; i++)
				if (stick_abs[i] == ev.code) { g_raw[i] = ev.value; moved = true; }
			continue;
		}
		if (ev.type != EV_KEY || ev.value == 2) continue;
		if (dbg_input) fprintf(stderr, "[in] fd=%d code=%d val=%d\n", fd, ev.code, ev.value);
		key_in(st, ev.code, ev.value == 1);
	}
	if (lost) { pad_resync(st); moved = g_sticks; }
	if (moved) sticks_dpad(st);
#else
	(void)fd; (void)st;
#endif
}

/* ChaOS: with the slider on mute a volume key moves nothing, here and in ports:
 * the level is as it was when the sound comes back. It is said, for a player
 * who doesn't know why it is silent. And the slider, as it moves. */
static bool g_keys_plain;
static int  g_mute_told = -1;       /* as last said, here or by a game's own notice (plat_mute_poll) */
void plat_keys_plain(bool on) { g_keys_plain = on; }

static void mute_keys_said(in_state *st)
{
	int now = plat_muted();
	const int was = g_mute_told;

	if (g_keys_plain) { g_mute_told = now; return; }
	if (was >= 0 && was != now) plat_osd_say(now ? "Mute\nOn" : "Mute\nOff");
	else if (now && (was < 0 || st->pressed[IN_VOLUP] || st->pressed[IN_VOLDN])) plat_osd_say(PLAT_MUTED_SAY);
	g_mute_told = now;
	if (now) st->pressed[IN_VOLUP] = st->pressed[IN_VOLDN] = st->down[IN_VOLUP] = st->down[IN_VOLDN] = false;
}

void device_child_poll(in_state *st)
{
	memset(st->pressed, 0, sizeof st->pressed);
	menu_tap_end(st);
	poll_fd(fd_pad, st);
	poll_fd(fd_keys, st);
	mute_keys_said(st);         /* said over a port's screen by plat_osd_port */
}

/* ChaOS: whether any button is down now, asked of the kernel: for a panel that
 * opens by itself, over whatever was being pressed */
bool device_child_held(void)
{
#ifdef __linux__
	int fds[2] = { fd_pad, fd_keys }, i;
	size_t k;

	for (i = 0; i < 2; i++) {
		unsigned char b[KEY_MAX / 8 + 1] = { 0 };

		if (fds[i] < 0 || ioctl(fds[i], EVIOCGKEY(sizeof b), b) < 0) continue;
		for (k = 0; k < sizeof b; k++) if (b[k]) return true;
	}
#endif
	return false;
}

/* ChaOS: the pad and keys to the launcher alone, or back: while it asks
 * something over a frozen port, so the answer isn't also a press the port
 * finds waiting when it goes on */
void device_child_grab(bool on)
{
#ifdef __linux__
	if (fd_pad >= 0) ioctl(fd_pad, EVIOCGRAB, on ? 1 : 0);
	if (fd_keys >= 0) ioctl(fd_keys, EVIOCGRAB, on ? 1 : 0);
#else
	(void)on;
#endif
}

/* keyboard fallback so the native dev build is drivable */
static in_button map_key(SDL_Keycode k)
{
	switch (k) {
	case SDLK_LEFT: return IN_LEFT;
	case SDLK_RIGHT: return IN_RIGHT;
	case SDLK_UP: return IN_UP;
	case SDLK_DOWN: return IN_DOWN;
	case SDLK_RETURN: return IN_ACCEPT;
	case SDLK_ESCAPE: return IN_BACK;
	case SDLK_BACKSPACE: return IN_BACK;
	case SDLK_MINUS: return IN_VOLDN;
	case SDLK_EQUALS: return IN_VOLUP;
	case SDLK_F1: return IN_F1;
	case SDLK_F2: return IN_F2;
	case SDLK_F10: return IN_POWER;
	case SDLK_TAB: return IN_SELECT;
	/* ChaOS: the face and menu buttons too, so a host build can drive the
	 * screens that need them (X's playlists, the keyboard's START) */
	case SDLK_LEFTBRACKET: return IN_L1;
	case SDLK_SEMICOLON: return IN_L2;
	case SDLK_QUOTE: return IN_R2;
	case SDLK_RIGHTBRACKET: return IN_R1;
	case SDLK_x: return IN_X;
	case SDLK_y: return IN_Y;
	case SDLK_s: return IN_START;
	case SDLK_m: return IN_MENU;
	default: return IN_NONE;
	}
}

void plat_input_poll(in_state *st)
{
	memset(st->pressed, 0, sizeof st->pressed);
	menu_tap_end(st);
	if (plat_terminating()) st->quit_requested = true;
	/* The jack, checked here because this is the one thing every screen does
	 * once a frame - and, more to the point, the one thing the launcher stops
	 * doing while a game runs, since it is blocked in plat_resident_wait. That
	 * is exactly the ownership boundary the level needs: whoever is pumping
	 * input owns the volume, so the launcher must not re-apply a level over
	 * Diatom's while Diatom holds it. Diatom polls the same switch on its own
	 * side for the same reason. */
	plat_audio_jack_poll();
	/* And the mute switch, for the same reason and on the same frame. */
	plat_mute_poll(true);
	SDL_Event e;
	while (SDL_PollEvent(&e)) {
		switch (e.type) {
		case SDL_QUIT:
			st->quit_requested = true;
			break;
		case SDL_KEYDOWN:
		case SDL_KEYUP:
			if (e.key.repeat) break;
			/* ChaOS: MENU + X on a desktop build */
			if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_p) {
				plat_shot_press(st);
				menu_release_next = true;
				break;
			}
			plat_set_btn(st, map_key(e.key.keysym.sym), e.type == SDL_KEYDOWN);
			if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_q)
				st->quit_requested = true;
			break;
		}
	}
	poll_fd(fd_pad, st);
	poll_fd(fd_keys, st);
	poll_fd(fd_power, st);
	mute_keys_said(st);
}

/* The launcher and Diatom take turns on one framebuffer here, so there is
 * nothing to hand over. */
void device_display_release(void) { }
void device_display_take(void) { }

/* The power key's queue, drained: true if a press was in it. The launcher
 * watches power this way while a child or a game owns the screen, which is
 * the one control that always has to work. */
bool device_power_pressed(void)
{
	bool pressed = false;
#ifdef __linux__
	struct input_event ev;

	while (fd_power >= 0 && read(fd_power, &ev, sizeof ev) == (ssize_t)sizeof ev)
		if (ev.type == EV_KEY && ev.code == KEY_POWER && ev.value == 1)
			pressed = true;
#endif
	return pressed;
}

/* ChaOS: the same queue, as presses and releases: true if a press was in
 * it, and *down whether the key is held now (for a hold, as a port's power
 * off is). Kept across calls, since a hold spans many. */
bool device_power_event(bool *down)
{
	static bool held;
	bool pressed = false;
#ifdef __linux__
	struct input_event ev;

	while (fd_power >= 0 && read(fd_power, &ev, sizeof ev) == (ssize_t)sizeof ev) {
		if (ev.type != EV_KEY || ev.code != KEY_POWER) continue;
		if (ev.value == 1) { pressed = true; held = true; }
		else if (ev.value == 0) held = false;
	}
#endif
	if (down) *down = held;
	return pressed;
}

/* ---- volume and brightness, straight at the hardware ----------------------
 *
 * TortOS's own code, against the same two device interfaces the emulator uses.
 * It replaced a third-party settings library, which bought three things beyond
 * independence:
 *
 *   - The scales MATCH. Diatom drives volume as 21 positions and brightness
 *     as a 12-rung ladder; libmsettings used 0-20 and 0-10. Every level
 *     crossing the socket had to be rescaled, and a rescale is where an
 *     off-by-one hides. Both sides now speak the same ladder and the
 *     conversion is the identity.
 *   - Settings persist in TortOS's own file rather than the stock firmware's
 *     /mnt/UDISK/system.json, which is TrimUI's state and not ours to own.
 *   - One fewer binary on the card.
 *
 * The device facts here were measured, not guessed, and two of them are traps:
 *
 *   `digital volume` (0-63) is the speaker level and is INVERTED - 0 is
 *   loudest, 63 is quietest - while the driver's own metadata advertises the
 *   opposite. It also declares mute=0, so its minimum is maximum attenuation
 *   (about -74 dB) rather than silence; the speaker switch carries the last
 *   step.
 *
 *   `Headphone Volume` is NOT a speaker level. Raising it routes audio to the
 *   jack and mutes the speakers. It stays at zero.
 *
 * The backlight has no /sys/class/backlight on this device; it is the
 * Allwinner disp2 engine, addressed with plain command numbers (not _IOWR) and
 * an unsigned long[4] argument block - the same call tools/setbright.c makes
 * before the launcher exists. */

#ifdef __linux__
#include <sys/ioctl.h>

/* From the kernel UAPI (sound/asound.h), vendored rather than depended on.
 * Only the integer case is needed; the union is declared at full size because
 * its size is what _IOWR bakes into the request number, and a wrong layout
 * produces a wrong request number rather than a failed call. */
struct pl_ctl_elem_id {
	unsigned int  numid;
	int           iface;
	unsigned int  device;
	unsigned int  subdevice;
	unsigned char name[44];
	unsigned int  index;
};
struct pl_aes_iec958 {
	unsigned char status[24], subcode[147], pad, dig_subframe[4];
};
struct pl_ctl_elem_value {
	struct pl_ctl_elem_id id;
	unsigned int indirect: 1;
	union {
		union { long value[128]; long *value_ptr; } integer;
		union { long long value[64]; long long *value_ptr; } integer64;
		union { unsigned int item[128]; unsigned int *item_ptr; } enumerated;
		union { unsigned char data[512]; unsigned char *data_ptr; } bytes;
		struct pl_aes_iec958 iec958;
	} value;
	unsigned char reserved[128];
};
#define PL_CTL_ELEM_READ   _IOWR('U', 0x12, struct pl_ctl_elem_value)
#define PL_CTL_ELEM_WRITE  _IOWR('U', 0x13, struct pl_ctl_elem_value)

/* And for making a control, as the Pixel 2's side does: the integer case of
 * the info struct, its union at full size for the same reason, and the TLV
 * header alone, since the request number holds the header's size and not the
 * data's. */
struct pl_ctl_elem_info {
	struct pl_ctl_elem_id id;
	int           type;
	unsigned int  access;
	unsigned int  count;
	int           owner;
	union {
		struct { long min, max, step; } integer;
		unsigned char reserved[128];
	} value;
	unsigned char reserved[64];
};
struct pl_ctl_tlv {
	unsigned int numid;
	unsigned int length;
	unsigned int tlv[];
};
#define PL_CTL_ELEM_INFO   _IOWR('U', 0x11, struct pl_ctl_elem_info)
#define PL_CTL_ELEM_ADD    _IOWR('U', 0x17, struct pl_ctl_elem_info)
#define PL_CTL_TLV_WRITE   _IOWR('U', 0x1b, struct pl_ctl_tlv)
#define PL_CTL_ELEM_UNLOCK _IOW('U', 0x15, struct pl_ctl_elem_id)

#define GAIN_CTL     "digital volume"
#define GAIN_RAW_MAX 63          /* 0 is loudest, 63 quietest */

/* Only the top of that register is worth spending on the volume keys. The
 * control is 1.16 dB per step, so using all 63 puts 73 dB across 21 positions -
 * 3.65 dB a press, which made 60% of the scale -29 dB and the bottom two thirds
 * inaudible. That is not a curve shape problem: dB is already the perceptually
 * even axis, the same reason the brightness ladder below is geometric. It is a
 * RANGE problem, and 73 dB is simply more than a handheld speaker has.
 *
 * Measured on the device 2026-08-28 with a 440 Hz tone at -1.4 dBFS captured on
 * its own microphone. Coarse sweep, room baseline ~40 rms:
 *
 *   raw 0   10034 rms   201x room      raw 31    114 rms   2.3x room
 *   raw 16   1485 rms    30x room      raw 47     34 rms   inaudible
 *
 * The floor was first set at 34 by reading that table, and Eric reported the
 * bottom of the scale as dead. A finer sweep says why - room baseline 33:
 *
 *   raw 18  1091 rms  32.7x      raw 30    85 rms   2.5x
 *   raw 22   404 rms  12.1x      raw 34    55 rms   1.6x
 *   raw 26   173 rms   5.2x
 *
 * 34 is 1.6x room noise, so the last few positions were all sitting in the
 * noise and were indistinguishable from each other. 26 is 5.2x: quiet, and
 * unmistakably present. That is the floor, ~1.5 dB a press across the 21
 * positions.
 *
 * Those rms numbers were captured with HP_CTL already at 0 - the sweep script
 * sets it before measuring - so they describe the chain as it behaves now, and
 * the 18 dB that mixer_defaults() restored was never inside them. A note here
 * briefly claimed the opposite. That was inferred rather than read off the
 * script which produced the table, and the script was on disk the whole time.
 * The 18 dB gap was between the SWEEP and gameplay, not inside the sweep, which
 * is exactly why the table looked sane while the device sounded quiet.
 *
 * What is weak here is the instrument, not the conditions. Those readings came
 * from a microphone across the room, where raw 26 is 5.2x the room and raw 34
 * is indistinguishable from it. A handheld at arm's length is a different
 * question: what reads as silence over there is plainly audible in your hands.
 * That is why the bottom of the scale was still reported as too loud once the
 * chain was fixed, and why the floor below is now set by ear rather than by
 * that table.
 *
 * That session had ONE WORKING SPEAKER, which nobody knew at the time. The
 * quiet channel turned out on 2026-09-02 to be a loose connection on the PCB;
 * it was resoldered and both now play evenly. So 39 was originally judged
 * against roughly half this device's output.
 *
 * It stood anyway. Re-heard on the repaired hardware the same day - the quiet
 * end, the balance and the general sound - and called right, so the constant
 * now has two independent confirmations rather than one lucky derivation. Do
 * not weaken it back to a guess on the strength of the history above.
 *
 * 39, chosen on the device on 2026-08-31 with a game playing, stepping the
 * register down until Eric called it: raw 37 is barely audible and is where he
 * wanted position 1. 39 is the constant that puts position 1 on 37 in this
 * ladder AND in Diatom's, which round differently; 26 put it on 25. Position 20
 * still lands on raw 0, so nothing about maximum changes.
 *
 * It costs resolution. Twenty positions across 39 is about 2.3 dB a press
 * rather than 1.5, bought with a range of 45 dB rather than 30. That is the
 * trade worth making: 30 dB down is not quiet in a room that is quiet, which
 * a microphone across the room could not tell us and an ear could. */
#define GAIN_RAW_USABLE 39

/* Headphones need a different window, not the same one moved.
 *
 * Set by ear on 2026-09-02 with a game playing and a plug in the jack, the same
 * method that produced 39. The ceiling first: above raw 8 it is uncomfortable,
 * so 8 is where position 20 belongs. Then the floor, stepping down - 37, 45,
 * 49, 53 and 57 were each still too loud to be a minimum, and 61 was called
 * right.
 *
 * So the jack spends 53 register steps where the speaker spends 39, and an
 * offset cannot express that. An offset from the measured ceiling would have
 * put position 1 on 47, which was rejected on the way past. That is physically
 * unsurprising: headphones are far more efficient than this speaker, so the
 * same twenty presses have to cover more ground.
 *
 * The cost is resolution. 53 steps across 20 positions is about 3.1 dB a press
 * against the speaker's 2.3. Giving the jack its own number of positions would
 * fix that and is not worth it - 21 positions are shared verbatim with Diatom
 * and launch.sh so a level crossing the socket needs no conversion, and that
 * property is worth more than 0.8 dB of granularity.
 *
 * Both pairs are tied to one game's mix, exactly as 39 was. A quieter game sits
 * under this floor. Consistent with what was already here, not worse. */
#define SPK_RAW_TOP     0
#define SPK_RAW_BOTTOM  GAIN_RAW_USABLE
#define HP_RAW_TOP      8
#define HP_RAW_BOTTOM   61

#define SPEAKER_CTL  "HpSpeaker Switch"   /* the speaker's only true mute */
#define HP_CTL       "Headphone Volume"   /* 0-7, 6 dB a step, INVERTED */
#define HP_CTL_QUIET 7                    /* its quiet end, for the cut */
#define SWAP_CTL     "DAC Swap"           /* 1 crosses left and right */
#define HPSW_CTL     "Headphone Switch"   /* the headphone stage, which the speaker runs off */
/* The ladder: PLAT_VOL_MAX's rungs, Diatom's scale as TortOS has it, and
 * ChaOS's PLAT_VOL_NIGHT_EXTRA under them (volrungs.h). The bottom is the same
 * ladder extended at the same step width, so it is the ordinary bottom scaled
 * by the extra rungs. Headphones cannot go lower than the register's end, so
 * for them the extra rungs are finer instead. Diatom takes the ladder's length
 * from the count it is sent (levels.c), so the two scales agree with no other
 * message. */
static void apply_volume(int v);
static int vol_top(void) { return PLAT_VOL_MAX + PLAT_VOL_NIGHT_EXTRA; }
static int vol_bottom(bool hp)
{
	int top = hp ? HP_RAW_TOP : SPK_RAW_TOP;
	int bot = hp ? HP_RAW_BOTTOM : SPK_RAW_BOTTOM;
	long b;

	b = top + ((long)(bot - top) * vol_top() + PLAT_VOL_MAX / 2) / PLAT_VOL_MAX;
	return b > GAIN_RAW_MAX ? GAIN_RAW_MAX : (int)b;
}

#define DISP_LCD_SET_BRIGHTNESS 0x102
#define DISP_LCD_GET_BRIGHTNESS 0x103

/* Perceived brightness is proportional, not linear, so the rungs are
 * geometric. The first is the panel's measured floor: 0 and 1 are black on
 * this display and the driver clamps neither. Identical to Diatom's ladder,
 * which is what makes the level handoff exact. */
static const unsigned char bright_ladder[] = {
	2, 4, 8, 16, 32, 48, 72, 96, 128, 160, 192, 255
};
#define BRIGHT_MAX ((int)(sizeof bright_ladder / sizeof bright_ladder[0]) - 1)
/* The table is the definition; the header only publishes its extent. If they
 * ever disagree this stops the build rather than shipping a rescale that is
 * quietly off by a rung, which is the bug that put the maximum in a header. */
_Static_assert(BRIGHT_MAX == PLAT_BRIGHT_MAX, "bright_ladder vs PLAT_BRIGHT_MAX");

static int clampi(int v, int lo, int hi)
{
	return v < lo ? lo : (v > hi ? hi : v);
}

static int mixer_fd = -1, disp_fd = -1;
static int cur_vol = -1, cur_bright = -1;

static int ctl_io(const char *name, long *val, int write)
{
	struct pl_ctl_elem_value v;

	if (mixer_fd < 0) return -1;
	memset(&v, 0, sizeof v);
	v.id.iface = 2;                                 /* SNDRV_CTL_ELEM_IFACE_MIXER */
	snprintf((char *)v.id.name, sizeof v.id.name, "%s", name);
	if (write) {
		v.value.integer.value[0] = *val;
		return ioctl(mixer_fd, PL_CTL_ELEM_WRITE, &v);
	}
	if (ioctl(mixer_fd, PL_CTL_ELEM_READ, &v) < 0) return -1;
	*val = v.value.integer.value[0];
	return 0;
}

/* A USB-C DAC's volume, as on the Pixel 2: a software one, "USB Playback
 * Volume" on this card, which plastron's ALSA config puts in front of the DAC
 * (its pcm.usb), with the DAC's own control set to full by the system when it
 * appears. The DAC's own comes and goes with it; this one is always here, so
 * it is written with every level, the codec's too, and plugging a DAC in needs
 * nothing re-applied.
 *
 * The Pixel's numbers, so a level is as loud through the same DAC on either:
 * 0-255 over -95.625 to 0 dB, 0.375 dB a step, 0 silence, and its window, set
 * by ear there with Apple's adapter. Not inverted, unlike this codec's own
 * controls. Diatom's Brick port writes the same control with the same numbers.
 * Change one, change the other, and asound.conf's min_dB with them. */
#define USB_CTL        "USB Playback Volume"
#define USB_RAW_MAX    255
#define USB_DB_MIN     (-9562)   /* hundredths of a dB, as alsa-lib rounds -95.625 */
#define USB_DB_STEP    37        /* and 0.375 */
#define USB_ATT_TOP    11
#define USB_ATT_BOTTOM 188

/* Both channels: one written alone reads as a balance problem. */
static void usb_write(long raw)
{
	struct pl_ctl_elem_value v;

	if (mixer_fd < 0) return;
	memset(&v, 0, sizeof v);
	v.id.iface = 2;                                 /* SNDRV_CTL_ELEM_IFACE_MIXER */
	snprintf((char *)v.id.name, sizeof v.id.name, "%s", USB_CTL);
	v.value.integer.value[0] = raw;
	v.value.integer.value[1] = raw;
	if (ioctl(mixer_fd, PL_CTL_ELEM_WRITE, &v) < 0)
		fprintf(stderr, "settings: mixer rejected '%s' = %ld\n", USB_CTL, raw);
}

/* ChaOS: the quiet rungs reach further down at the same step
 * width, as the speaker's do (vol_bottom) */
static int usb_bottom(void)
{
	long b = USB_ATT_TOP + ((long)(USB_ATT_BOTTOM - USB_ATT_TOP) * vol_top() +
	                        PLAT_VOL_MAX / 2) / PLAT_VOL_MAX;

	return b > USB_RAW_MAX ? USB_RAW_MAX : (int)b;
}

/* Silence at level 0 and with the mute switch down, as for the codec. */
static long usb_raw(int v, bool cut)
{
	return cut ? 0
	     : USB_RAW_MAX - aout_level_to_raw(v, vol_top(), USB_ATT_TOP, usb_bottom());
}

/* alsa-lib makes the USB control itself the first time something plays
 * through a DAC, at 0 dB, the loudest there is, and whoever made it is the
 * only one who may write it while they have it open (seen on the Brick
 * 2026-11-30: a second handle was refused). Made here first, before Muse or a
 * game can play, it is kept as it is, at the player's level. It has to be the
 * shape alsa-lib checks for, or it is replaced: two channels, 0-255, and a dB
 * scale. A control added by hand stays until the next boot, so a restart finds
 * it there. Unlocked, as this holds the card open for good and Diatom writes
 * the level during a game. */
static void usb_volume_create(void)
{
	struct pl_ctl_elem_info info;
	unsigned int tlv[6];

	if (mixer_fd < 0) return;
	memset(&info, 0, sizeof info);
	info.id.iface = 2;                              /* SNDRV_CTL_ELEM_IFACE_MIXER */
	snprintf((char *)info.id.name, sizeof info.id.name, "%s", USB_CTL);
	if (ioctl(mixer_fd, PL_CTL_ELEM_INFO, &info) == 0) return;
	info.type   = 2;                                /* SNDRV_CTL_ELEM_TYPE_INTEGER */
	/* The dB scale readable as well as writable: this kernel doesn't mark
	 * it readable once written, as newer ones do, and alsa-lib's softvol
	 * removes a control whose scale it can't read and adds its own, at
	 * full level and locked to whichever player has the DAC open. */
	info.access = 0x3 | 0x30;                       /* READWRITE, TLV_READWRITE */
	info.count  = 2;
	info.owner  = 1;                                /* one element, on adding */
	info.value.integer.max = USB_RAW_MAX;
	if (ioctl(mixer_fd, PL_CTL_ELEM_ADD, &info) < 0) {
		fprintf(stderr, "settings: could not add '%s'\n", USB_CTL);
		return;
	}
	tlv[0] = info.id.numid;
	tlv[1] = 4 * sizeof tlv[0];
	tlv[2] = 1;                                     /* SNDRV_CTL_TLVT_DB_SCALE */
	tlv[3] = 2 * sizeof tlv[0];
	tlv[4] = (unsigned int)USB_DB_MIN;
	tlv[5] = USB_DB_STEP;
	if (ioctl(mixer_fd, PL_CTL_TLV_WRITE, tlv) < 0)
		fprintf(stderr, "settings: no dB scale for '%s'\n", USB_CTL);
	if (ioctl(mixer_fd, PL_CTL_ELEM_UNLOCK, &info.id) < 0)
		fprintf(stderr, "settings: could not unlock '%s'\n", USB_CTL);
	/* Added at 0, silence: the middle until a level is known. */
	usb_write(usb_raw(vol_top() / 2, false));
}

/* Every nudge of the rocker lands here, including while a game is running, so
 * what this costs is a frame-budget question rather than a tidiness one.
 * Measured on the card 2026-09-05: the atomic_open/atomic_commit this replaces
 * was 3.03 ms median with a 9.27 ms tail, against a 16.7 ms frame. The two
 * writes below are 0.48 ms each with a 0.59 ms tail. */
static void levels_save(void)
{
	db_set_int(db_dev(), "volume", cur_vol);
	db_set_int(db_dev(), "brightness", cur_bright);
}

int plat_volume_max(void) { return vol_top(); }

/* Write a control and complain if it does not land. Discarding this return is
 * what cost the project 18 dB for its whole life; see mixer_defaults(). */
static void ctl_set(const char *name, long val)
{
	if (ctl_io(name, &val, 1) < 0)
		fprintf(stderr, "settings: mixer rejected '%s' = %ld\n", name, val);
}

/* Codec-wide state that the volume keys do not own, set once at init.
 *
 * HP_CTL is 0-7 at 6 dB a step and is INVERTED, exactly like GAIN_CTL above:
 * 0 is loudest, 7 is near silence. The driver's TLV claims the opposite
 * (dBscale-min=-42 dB, step +6 dB) and is wrong in the same way it is wrong
 * about GAIN_CTL, so the metadata cannot be trusted on this codec at all.
 *
 * Despite its name it is not the jack. SPEAKER_CTL drives the speaker off the
 * headphone stage, so this control gates everything the device plays. Diatom's
 * port carried a comment insisting that raising it rerouted output to the jack
 * and muted the speakers - what actually happens is that raising it attenuates
 * the speaker, which sounds identical and is not the same thing. Settled by
 * ear on 2026-08-31: at 7 the speaker is barely audible, at 0 it is loud.
 *
 * This write already existed, in apply_volume, spelled "Headphone" - a control
 * this codec does not have. PL_CTL_ELEM_WRITE matches names exactly, the
 * return was thrown away, and so every sound the device ever made came out
 * 18 dB down while the source read as though it were setting this to zero.
 *
 * SWAP_CTL at 1 crosses the channels. The stock hook clears it
 * (runtrimui-original.sh: `tinymix set 1 0`) and so does NextUI; we never did,
 * so left and right have been backwards the entire time. It is an enumerated
 * control rather than an integer, but the value union overlaps and we only
 * ever write item 0, so the integer path reaches it.
 *
 * HP_CTL stays at 0 for both outputs. The jack was calibrated on 2026-09-02 and
 * the answer was not this control: 9.3 dB was wanted at the ceiling and this
 * steps in sixes, and it attenuates the speaker as well, so it cannot be moved
 * for the jack alone. The headphone case is handled by its own window on
 * GAIN_CTL instead - see HP_RAW_TOP. The one exception is the cut, in
 * apply_volume.
 *
 * HPSW_CTL on, always. With it and SPEAKER_CTL both off the codec stops taking
 * samples (see apply_volume), so the cut, which turns SPEAKER_CTL off, is only
 * safe while this one is on. TrimUI's system left it on; plastron's comes up
 * with it off, and there every mute and every level 0 stopped the sound
 * device instead of silencing it: Muse's clock stood still until the cut came
 * off (found 2026-10-16). The speaker runs off this stage too, and with it
 * off after being on the speaker was weak. */
static void mixer_defaults(void)
{
	if (mixer_fd < 0) return;
	ctl_set(HPSW_CTL, 1);
	ctl_set(HP_CTL, 0);
	ctl_set(SWAP_CTL, 0);
}

/* Is there a plug in the headphone jack?
 *
 * SW_HEADPHONE_INSERT on the codec's own input node. This device exposes the
 * state nowhere else: there is no ALSA jack kcontrol among its seventeen
 * controls and nothing under /sys for it, so the only way to ask is EVIOCGSW,
 * which is why this opens an input device rather than reading a file.
 *
 * Found by capability rather than by number, by input_scan with the rest: the
 * cost of the wrong node is a volume ladder silently calibrated for the wrong
 * output. */
static int jack_present(void)
{
	unsigned long bits[NLONGS(SW_MAX)];

	if (jack_fd < 0) return 0;
	memset(bits, 0, sizeof bits);
	if (ioctl(jack_fd, EVIOCGSW(sizeof bits), bits) < 0) return 0;
	return BIT_IS_SET(bits, SW_HEADPHONE_INSERT) ? 1 : 0;
}

static int jack_was = -1;         /* last state acted on; -1 = never asked */

/* THE MUTE SWITCH, and why it is read here rather than as an input event.
 *
 * Measured 2026-09-16 by watching every input device and every exported GPIO
 * while the switch was flipped. It reports two ways: as EV_SW code 1 on
 * /dev/input/event3, and as this pin. The pin is the one worth reading,
 * because an event only arrives on a CHANGE - it says nothing about which way
 * the switch is pointing at boot, after a resume, or after the launcher
 * restarts, which is exactly when a physical control and the software can
 * disagree. A file that always holds the truth cannot drift.
 *
 * DOWN, which reads 1, is muted. Eric's call: "off" is what the position says,
 * and on a mute switch that labels the sound.
 *
 * Opened once and pread, not opened per poll: this runs from plat_input_poll,
 * which every screen calls once a frame. */
#define MUTE_GPIO "/sys/class/gpio/gpio243/value"
static int mute_fd = -1;
/* ChaOS: the pin's file, or for checks on a computer (make check-muse-menu)
 * a file standing in for it, named by TORTOS_SLIDER_GPIO */
static const char *mute_path(void)
{
	const char *e = getenv("TORTOS_SLIDER_GPIO");

	return e && *e ? e : MUTE_GPIO;
}
/* Tri-state: -1 means "not known", which is not the same as "not muted".
 *
 * The switch can be flipped DURING a game, when Diatom owns the codec and this
 * side is blocked in plat_resident_wait seeing nothing. Coming back with a
 * remembered position, the poll below compares the hardware against it, finds
 * them equal and returns without re-applying - so the launcher would play at
 * full volume with the switch down. Exactly the fault jack_forget exists to
 * prevent, and found by reading its comment. */
static int muted = -1;

static bool mute_switch_down(void)
{
	char c = 0;

	if (mute_fd < 0) mute_fd = open(mute_path(), O_RDONLY | O_CLOEXEC);
	if (mute_fd < 0) return false;
	if (pread(mute_fd, &c, 1, 0) != 1) return false;
	return c == '1';
}

static void apply_volume(int v)
{
	int hp = jack_present();
	bool cut = v == 0 || muted == 1;
	long raw = cut ? GAIN_RAW_MAX
	         : aout_level_to_raw(v, vol_top(), hp ? HP_RAW_TOP : SPK_RAW_TOP,
	                             vol_bottom(hp));
	long quiet = cut ? HP_CTL_QUIET : 0;
	long on = !cut;

	jack_was = hp;
	cur_vol = v;
	/* Zero has to cut the path, not merely attenuate it - and so does the
	 * switch, which is why it lands here rather than beside the callers: every
	 * route that re-applies a level (a nudge, a jack coming out) passes
	 * through this line and honors the switch for free.
	 *
	 * SPEAKER_CTL cuts the speaker only, so with headphones in the switch and
	 * level 0 both left them playing until 2026-09-30. They are cut by level
	 * instead: GAIN_CTL and HP_CTL both at their quiet ends, about -116 dB and
	 * silent by ear that day. Not "Headphone Switch", tried the same day: with
	 * it and SPEAKER_CTL both off the codec stops taking samples (hw_ptr stood
	 * still), and whatever waits on its stream waits until one comes back on -
	 * a game froze switching to a headset until the mute came off. */
	ctl_io(GAIN_CTL, &raw, 1);
	ctl_io(HP_CTL, &quiet, 1);
	ctl_io(SPEAKER_CTL, &on, 1);
	/* And a USB-C DAC, which the switch mutes with the rest */
	usb_write(usb_raw(v, cut));
}

/* Re-apply if the plug went in or came out since the last time.
 *
 * Without this a level only moves to the right ladder at the next volume press,
 * so plugging in mid-game leaves the old register in place - which is precisely
 * the moment the difference is 9 dB and being worn on your head. Cheap enough
 * to call from a periodic path: one ioctl on an already-open fd, and it writes
 * nothing unless the state actually changed. */
bool plat_headphones_present(void) { return jack_present() != 0; }

/* The codec is card 0, so a card 1 that has a USB id is a USB-C DAC, as on the
 * Pixel 2: plastron's usbrole makes the port a host when the power chip says
 * something that wants power is plugged in, and its kernel keeps the port's
 * 5 V from anything else, a charger above all, which is what held this back
 * until 2026-11-30. */
bool plat_usb_audio_present(void)
{
	return access("/proc/asound/card1/usbid", F_OK) == 0;
}

/* The top port is usbrole's to switch (tools/usbrole, top_follow): told what is
 * wanted, and woken by the kernel announcing the extcon again */
/* ChaOS: the lights (platform.h). The module sits with the buttons' own in the
 * root; an older root, or a desktop, has none, and no Lights row. */
#define LIGHTS_KO  "/usr/lib/brick/brick-leds.ko"
#define LIGHTS_DIR "/sys/kernel/brick_leds"

bool plat_lights_ok(void)
{
	static int ok = -1;

	if (ok < 0) ok = (access(LIGHTS_KO, R_OK) == 0 && access("/sys/class/leds/sunxi_led0r", F_OK) == 0) || getenv("TORTOS_LIGHTS");
	return ok;
}

static bool lights_write(const char *file, const char *what, size_t n)
{
	int fd = open(file, O_WRONLY | O_CLOEXEC);
	bool ok = fd >= 0 && write(fd, what, n) == (ssize_t)n;

	if (fd >= 0) close(fd);
	return ok;
}

/* The sticks as calibrated, for the effect that follows them */
static void lights_sticks(void)
{
	char b[160];
	int i, n = 0;

	if (!g_sticks || access(LIGHTS_DIR "/sticks", F_OK) != 0) return;
	for (i = 0; i < 4; i++) n += snprintf(b + n, sizeof b - (size_t)n, "%d %d %d %d\n", g_cal[i].idx, g_cal[i].mid, g_cal[i].neg, g_cal[i].pos);
	if (!lights_write(LIGHTS_DIR "/sticks", b, (size_t)n)) fprintf(stderr, "lights: the sticks' calibration wasn't taken\n");
}

bool plat_lights_up(void) { return access(LIGHTS_DIR, F_OK) == 0; }

bool plat_lights_load(bool on)
{
	static bool said;
	bool ok;

	if (on && plat_lights_up()) { lights_sticks(); return true; }      /* (a launcher started again) */
	if (on) {
		int fd = open(LIGHTS_KO, O_RDONLY | O_CLOEXEC);

		ok = fd >= 0 && syscall(SYS_finit_module, fd, "", 0) == 0;
		if (!ok && !said) fprintf(stderr, "lights: their module didn't load: %s\n", strerror(errno));
		if (fd >= 0) close(fd);
	} else {
		ok = syscall(SYS_delete_module, "brick_leds", O_NONBLOCK) == 0;
		if (!ok) fprintf(stderr, "lights: their module didn't unload: %s\n", strerror(errno));
	}
	if (ok) fprintf(stderr, "lights: %s\n", on ? "on" : "off");
	if (ok && on) lights_sticks();
	said = !ok;
	return ok;
}

/* What the driver finds of the lights' supply and its controller, into the log
 * when that has changed: a light that is told to come on and doesn't has only
 * this to say why */
void plat_lights_note(void)
{
	static char was[256];
	static int looked;      /* a few minutes of them, whatever they say */
	char b[256];
	int fd = looked < 40 ? open(LIGHTS_DIR "/health", O_RDONLY | O_CLOEXEC) : -1;
	ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : 0;

	if (fd >= 0) close(fd);
	looked++;
	if (n <= 0) return;
	b[n] = '\0';
	b[strcspn(b, "\n")] = '\0';
	if (!strcmp(b, was)) return;
	snprintf(was, sizeof was, "%s", b);
	fprintf(stderr, "lights: %s\n", b);
}

bool plat_lights_scene(const char *scene)
{
	static bool said;

	/* (a write of nothing isn't one: a line's end alone is a dark scene) */
	if (lights_write(LIGHTS_DIR "/scene", scene[0] ? scene : "\n", scene[0] ? strlen(scene) : 1)) return true;
	if (!said) fprintf(stderr, "lights: a scene wasn't taken: %s\n", strerror(errno));
	said = true;
	return false;
}

bool plat_lights_flash(int ms, const char *scene)
{
	char b[600];
	int n = snprintf(b, sizeof b, "%d\n%s", ms, scene);

	return n > 0 && n < (int)sizeof b && lights_write(LIGHTS_DIR "/flash", b, (size_t)n);
}

bool plat_top_usb_ok(void)
{
	return access("/sys/devices/platform/soc/5200000.ehci1-controller", F_OK) == 0 || getenv("TORTOS_TOPUSB");   /* a desktop shot of its row */
}

void plat_top_usb(bool on)
{
	DIR *d;
	struct dirent *e;
	FILE *f;

	if (!plat_top_usb_ok() || !(f = fopen("/tmp/chaos-top-usb", "w"))) return;
	fputs(on ? "1" : "0", f);
	fclose(f);
	fprintf(stderr, "usb: the top port asked %s\n", on ? "on" : "off");
	if (!(d = opendir("/sys/class/extcon"))) return;
	while ((e = readdir(d))) {
		char p[320];

		if (e->d_name[0] == '.' || snprintf(p, sizeof p, "/sys/class/extcon/%s/uevent", e->d_name) >= (int)sizeof p ||
		    !(f = fopen(p, "w"))) continue;
		fputs("change", f);
		fclose(f);
	}
	closedir(d);
}

/* Files over the USB cable while a computer has the Brick on it, Down To The
 * Wire as on the Pixel 2, and over Wi-Fi by Over The Hare otherwise. A
 * computer is one that has brought up the cable's network link (its carrier):
 * a charger powers the cable but never does. The controller's own state is no
 * use here, as it says "configured" from the first computer on, through
 * unplugs and chargers; plastron's usbgadget drops the link whenever the
 * cable loses power. plastron gives usb0 this address. Two small reads,
 * asked as menus are built. */
#define CABLE_ADDR "10.55.0.2"
#define CABLE_UDC  "/sys/class/udc/5100000.udc-controller"

static bool file_starts(const char *path, const char *word)
{
	char buf[32] = "";
	int fd = open(path, O_RDONLY | O_CLOEXEC);

	if (fd < 0) return false;
	if (read(fd, buf, sizeof buf - 1) < 0) buf[0] = '\0';
	close(fd);
	return strncmp(buf, word, strlen(word)) == 0;
}

bool plat_cable_link(char *addr, size_t n)
{
	if (!file_starts("/sys/class/net/usb0/carrier", "1") ||
	    !file_starts("/sys/class/power_supply/axp2202-usb/online", "1"))
		return false;
	if (addr && n) snprintf(addr, n, "%s", CABLE_ADDR);
	return true;
}

/* The controller lets go of the cable and takes it again, so the computer
 * sees the Brick plugged in afresh: the Pixel 2's computer once dropped it
 * while the controller went on saying "configured" (2026-10-08). A third of a
 * second apart, long enough for the computer to notice it went. */
void plat_cable_reconnect(void)
{
	static const struct timespec gap = { 0, 300 * 1000000L };
	int fd;

	if ((fd = open(CABLE_UDC "/soft_connect", O_WRONLY | O_CLOEXEC)) < 0) return;
	if (write(fd, "disconnect", 10) < 0) { /* left as it was */ }
	close(fd);
	nanosleep(&gap, NULL);
	if ((fd = open(CABLE_UDC "/soft_connect", O_WRONLY | O_CLOEXEC)) < 0) return;
	if (write(fd, "connect", 7) < 0) { /* the next screen tries again */ }
	close(fd);
	fprintf(stderr, "wire: the cable connection made fresh\n");
}

/* The charger's input held at 1 A at most while files move over the cable:
 * the Brick's data over it breaks while it charges hard. On a Mac's Type-C
 * port, which offers 3 A, 50 MiB from the Brick came damaged and four to five
 * times slower at a limit of 1.5 A and up, or the link stopped; at 1 A it came
 * clean (2026-11-06). What was there goes back after, but only while the limit
 * still reads 1 A: a replug in between has the PMIC and the USB driver set it
 * afresh, and that stands. plastron's kernel takes a write in uA from here
 * whatever the source offers (its patch 0045); an older one ignores it, which
 * the read back catches. */
#define CABLE_LIMIT   "/sys/class/power_supply/axp2202-usb/input_current_limit"
#define CABLE_SLOW_UA 1000000

static int cable_limit_ua(void)
{
	char buf[16] = "";
	int fd = open(CABLE_LIMIT, O_RDONLY | O_CLOEXEC);

	if (fd < 0) return -1;
	if (read(fd, buf, sizeof buf - 1) < 0) buf[0] = '\0';
	close(fd);
	return buf[0] ? atoi(buf) : -1;
}

static bool cable_set_limit_ua(int ua)
{
	char buf[16];
	int  n  = snprintf(buf, sizeof buf, "%d", ua);
	int  fd = open(CABLE_LIMIT, O_WRONLY | O_CLOEXEC);
	bool ok;

	if (fd < 0) return false;
	ok = write(fd, buf, (size_t)n) == n;
	close(fd);
	return ok;
}

void plat_cable_slow_charge(bool on)
{
	static int put_back;   /* the limit to restore, 0 when nothing was lowered */

	if (on && !put_back) {
		int ua = cable_limit_ua();

		if (ua > CABLE_SLOW_UA && cable_set_limit_ua(CABLE_SLOW_UA) &&
		    cable_limit_ua() == CABLE_SLOW_UA) {
			put_back = ua;
			fprintf(stderr, "wire: charging held at 1 A (was %d mA)\n", ua / 1000);
		}
	} else if (!on && put_back) {
		if (cable_limit_ua() == CABLE_SLOW_UA)
			cable_set_limit_ua(put_back);
		put_back = 0;
	}
}

/* busybox init runs its ::shutdown: lines on SIGQUIT and then execs the
 * ::restart: one, plastron's /usr/sbin/tortos-update. Only where that is on
 * the root: a system from before the updater has no such line to run. */
bool plat_update_handoff(void)
{
	if (access("/usr/sbin/tortos-update", X_OK) != 0) return false;
	sync();
	return kill(1, SIGQUIT) == 0;
}

/* The switch, checked wherever the jack is and for the same reason: this is
 * the one thing every screen does once a frame.
 *
 * It mutes the LAUNCHER's audio only. While a game runs the launcher is
 * blocked in plat_resident_wait and Diatom owns the codec - it must, or the
 * two would fight over one control - so the switch reaches a game by being
 * told to it, not by both of them reading the same pin. Deciding what a
 * physical control MEANS is the launcher's job; being quiet when asked is the
 * emulator's. */
/* ChaOS: from 2.9.4 to 2.9.6-test the switch opened Muse's and Lore's drawer and
 * mute was both volume keys; the switch is mute again, and the drawer is MENU +
 * F1 (the maintainer, 2026-12-31). Read from its pin, kept nowhere. */
static bool mute_want;

bool plat_muted(void) { return mute_want; }

bool plat_mute_poll(bool own_volume)
{
	int now;

	mute_want = mute_switch_down();
	now = mute_want ? 1 : 0;
	if (now == muted) return false;
	muted = now;
	/* Out of a game this side is the only writer. Diatom used to be told here
	 * too, and it answered by applying its own level - which out of a game is
	 * -1, unknown - so every unmute switched the speaker back off a moment
	 * after this side turned it on, and with headphones in wrote a gain past
	 * the register's end that wrapped around to full volume. Found
	 * 2026-09-30. It needs no telling here: every RUN sends the switch's
	 * state before the game starts. */
	if (own_volume) {
		if (cur_vol >= 0) apply_volume(cur_vol);
		return true;
	}
	g_mute_told = now;       /* the game's own notice says it (main.c, drawer_game_tick) */
	/* DURING A GAME, ONLY THE CUT - never this side's level.
	 *
	 * apply_volume would write GAIN_CTL from cur_vol, which is this side's
	 * idea of the volume and is stale the moment Diatom takes over: the
	 * player can change it in-game and only Diatom knows where it ended up.
	 * Re-applying it here is the exact fault the comment above plat_input_poll
	 * warns about, arriving by a new road.
	 *
	 * Turning the speaker back ON is safe even if Diatom sits at level 0,
	 * because it attenuates as well as switching - its own comment puts the
	 * control's minimum near -74 dB - so the worst case is a path opened onto
	 * something already inaudible, and Diatom's own next write settles it.
	 *
	 * This side cuts because it is immediate: 100 ms, the resident loop's
	 * period. The SETMUTE is what makes the cut STICK, since Diatom writes
	 * the same controls whenever it applies a level. Neither alone is
	 * enough - one is fast and one is durable. */
	plat_resident_tell("SETMUTE\ton=%d", muted == 1 ? 1 : 0);
	{
		long on = (muted != 1);

		ctl_io(SPEAKER_CTL, &on, 1);
		/* And the headphones, by level as in apply_volume - the cut only.
		 * Coming back, the level is Diatom's, and the SETMUTE above has it
		 * put its own back. */
		if (!on) {
			long raw = GAIN_RAW_MAX, quiet = HP_CTL_QUIET;

			ctl_io(GAIN_CTL, &raw, 1);
			ctl_io(HP_CTL, &quiet, 1);
		}
	}
	return true;
}

/* Whatever this side remembers of having applied it was formed while it was
 * driving; a game just was. Called where jack_forget is, and for its reason. */
static void mute_forget(void) { muted = -1; }

void plat_audio_jack_poll(void)
{
	if (!aout_should_reapply(jack_was, jack_present() != 0, cur_vol >= 0))
		return;
	apply_volume(cur_vol);
}

/* Forget which way the jack was, so the next poll re-applies whatever the
 * hardware says now instead of trusting a memory formed before a handover. */
static void jack_forget(void) { jack_was = -1; }

static void apply_brightness(int b)
{
	unsigned long a[4] = { 0, 0, 0, 0 };

	cur_bright = b;
	if (disp_fd < 0) return;
	a[1] = bright_ladder[b];
	ioctl(disp_fd, DISP_LCD_SET_BRIGHTNESS, a);
}

static void bar_sweep(void);

void plat_settings_init(void)
{
	int v = -1, b = -1;

	mixer_fd = open("/dev/snd/controlC0", O_RDWR);
	disp_fd  = open("/dev/disp", O_RDWR);
	if (mixer_fd < 0) fprintf(stderr, "settings: no /dev/snd/controlC0\n");
	if (disp_fd  < 0) fprintf(stderr, "settings: no /dev/disp\n");
	bar_sweep();
	mixer_defaults();
	usb_volume_create();
	if (jack_fd < 0) input_scan();
	if (jack_fd < 0) fprintf(stderr, "settings: no headphone jack input node; "
	                                 "volume will use the speaker ladder\n");

	/* The player's last choice, and it wins. The two-tier lookup this
	 * replaces - a saved level, then a shipped default - is one key each,
	 * because seeding writes the default once and a nudge overwrites it. Same
	 * outcome, and it can no longer get the precedence wrong: the config used
	 * to be reapplied over the saved level at every boot, which put it ahead
	 * of the player. */
	v = db_get_int(db_dev(), "volume", -1);
	b = db_get_int(db_dev(), "brightness", -1);

	/* Both are stored in the units this code uses - a rung each - so there is
	 * no conversion here and no way for one key to mean two things. */

	/* Last, whatever the panel is already at, so the launcher's first OSD
	 * tells the truth even with nothing configured anywhere - launch.sh set a
	 * brightness before this process existed. Nearest rung, because the panel
	 * reports raw values and only the ladder has rungs. */
	if (b < 0 && disp_fd >= 0) {
		int raw = ioctl(disp_fd, DISP_LCD_GET_BRIGHTNESS, (unsigned long[4]){ 0, 0, 0, 0 });
		int i;
		if (raw >= 0) {
			b = 0;
			for (i = 1; i <= BRIGHT_MAX; i++)
				if (abs(bright_ladder[i] - raw) < abs(bright_ladder[b] - raw)) b = i;
		}
	}
	/* ChaOS: once, a rung saved before the quiet ones were everyone's */
	if (!db_get_int(db_dev(), "volume.night", 0)) {
		int w = vol_widen(v, false, PLAT_VOL_NIGHT_EXTRA);

		/* said first: cut short between the two, quieter, never louder */
		db_set_int(db_dev(), "volume.night", 1);
		if (w != v) db_set_int(db_dev(), "volume", w);
		fprintf(stderr, "settings: eight quieter volume steps, level %d is %d now\n", v, w);
		v = w;
	}
	mute_want  = mute_switch_down();
	muted      = mute_want ? 1 : 0;      /* so the first level written is cut too */
	cur_vol    = v >= 0 ? clampi(v, 0, vol_top())  : -1;
	cur_bright = b >= 0 ? clampi(b, 0, BRIGHT_MAX) : BRIGHT_MAX / 2;
	if (cur_vol >= 0) apply_volume(cur_vol);
	apply_brightness(cur_bright);
}

/* The disp2 engine's LCD commands, beside SET/GET_BRIGHTNESS in the vendor's
 * sunxi_display2.h: 0x104 lights the backlight, 0x105 puts it out. Screen 0
 * in the first word, as for brightness. Watched on the device both ways. */
#define DISP_LCD_BACKLIGHT_ENABLE  0x104
#define DISP_LCD_BACKLIGHT_DISABLE 0x105

void plat_backlight(bool on)
{
	unsigned long a[4] = { 0, 0, 0, 0 };

	if (disp_fd < 0) return;
	ioctl(disp_fd, on ? DISP_LCD_BACKLIGHT_ENABLE : DISP_LCD_BACKLIGHT_DISABLE, a);
}

/* ChaOS: the layer fb0 is shown through (displayer.h). The kernel's fb driver sets alpha_mode once, and each frame shown
 * keeps what is there, so it is changed around a port and put back. */
#define DISP_LAYER_SET_CONFIG 0x47
#define DISP_LAYER_GET_CONFIG 0x48

/* Which layer is fb0's: the one whose picture is in its memory */
static bool fb_layer(struct chaos_disp_layer *l, unsigned *ch, unsigned *id)
{
	unsigned long a[4] = { 0, (unsigned long)(uintptr_t)l, 1, 0 };
	struct fb_fix_screeninfo fix;
	int fd;

	if (disp_fd < 0 || (fd = open("/dev/fb0", O_RDONLY | O_CLOEXEC)) < 0) return false;
	if (ioctl(fd, FBIOGET_FSCREENINFO, &fix) != 0) { close(fd); return false; }
	close(fd);
	for (*ch = 0; *ch < 4; ++*ch)
		for (*id = 0; *id < 4; ++*id) {
			memset(l, 0, sizeof *l);
			l->channel = *ch;
			l->layer_id = *id;
			if (ioctl(disp_fd, DISP_LAYER_GET_CONFIG, a) >= 0 && l->enable && l->mode == 0 &&
			    l->channel == *ch && l->layer_id == *id && l->fb.addr[0] >= fix.smem_start &&
			    l->fb.addr[0] < (unsigned long long)fix.smem_start + fix.smem_len)
				return true;
		}
	return false;
}

/* ChaOS: what is over a port: the line (layers 0 to 2) and a popup (layer 3) in
 * one channel, found when the first of them comes up, as what is shown changes
 * with what is running */
static struct { int chan, z, width, height; bool bar, note; } over = { .chan = -1 };

static bool over_find(void)
{
	struct chaos_disp_layer all[DL_CHANNELS * DL_LAYERS];
	int i;

	if (over.bar || over.note) return true;
	over.width = over.height = 0;
	for (i = 0; i < DL_CHANNELS * DL_LAYERS; i++) {
		unsigned long g[4] = { 0, (unsigned long)(uintptr_t)&all[i], 1, 0 };

		memset(&all[i], 0, sizeof all[i]);
		all[i].channel = (unsigned)(i / DL_LAYERS);
		all[i].layer_id = (unsigned)(i % DL_LAYERS);
		if (ioctl(disp_fd, DISP_LAYER_GET_CONFIG, g) < 0) all[i].enable = false;
		if (all[i].enable && all[i].screen_win.x == 0 && (int)all[i].screen_win.w > over.width) {
			over.width = (int)all[i].screen_win.w;
			over.height = all[i].screen_win.y + (int)all[i].screen_win.h;
		}
	}
	over.chan = dl_bar_channel(all, &over.z);
	return over.chan >= 0 && over.width >= 64;
}

/* ChaOS: the volume and brightness line over a port (displayer.h). `max` 0
 * takes it away. Whether it is there. */
bool device_bar(int val, int max, unsigned rgb, int line, int pad)
{
	static bool failed, said;           /* said: once in the log, not each press */
	struct chaos_disp_layer bar[DL_BAR];
	unsigned long a[4] = { 0, (unsigned long)(uintptr_t)bar, DL_BAR, 0 };
	int i;

	if (max <= 0) failed = false;       /* and tried again the next time */
	if (disp_fd < 0 || (max <= 0 && !over.bar)) return false;
	if (max <= 0) {
		memset(bar, 0, sizeof bar);
		for (i = 0; i < DL_BAR; i++) { bar[i].channel = (unsigned)over.chan; bar[i].layer_id = (unsigned)i; }
		ioctl(disp_fd, DISP_LAYER_SET_CONFIG, a);
		over.bar = false;
		return false;
	}
	if (failed) return false;
	if (!over_find()) {
		if (!said) fprintf(stderr, "port: no layer free for the volume line\n");
		said = failed = true;
		return false;
	}
	dl_bar(bar, over.chan, over.z, over.width, val, max, rgb, line, pad);
	if (ioctl(disp_fd, DISP_LAYER_SET_CONFIG, a) < 0) {
		if (!said) fprintf(stderr, "port: the volume line can't be shown: %s\n", strerror(errno));
		said = failed = true;
		return false;
	}
	if (!said) fprintf(stderr, "port: the volume line, on layers of its own (channel %d, over %d)\n", over.chan, over.z - 1);
	over.bar = said = true;
	return true;
}

/* ChaOS: A POPUP OVER A PORT (the maintainer, 2026-12-26: mute's and a
 * screenshot's showed everywhere but in ports and PICO-8). A picture, so
 * unlike the line it is in memory: a piece the display engine can read, from
 * the kernel's ION (drivers/staging/android/uapi/ion.h), kept from the first
 * popup on. Everything is asked for and checked before the one call that shows
 * it (dl_same): where anything isn't as expected there is no popup, the log
 * says why, and the port plays on. */
#define DISP_LAYER_SET_CONFIG2 0x49
#define DISP_LAYER_GET_CONFIG2 0x4a
struct chaos_ion_alloc { size_t len, align; unsigned heaps, flags; int handle; };
struct chaos_ion_fd { int handle, fd; };
#define ION_IOC_ALLOC_ _IOWR('I', 0, struct chaos_ion_alloc)
#define ION_IOC_FREE_  _IOWR('I', 1, int)
#define ION_IOC_SHARE_ _IOWR('I', 4, struct chaos_ion_fd)
#define ION_CONTIGUOUS (1u << 4)            /* ION_HEAP_TYPE_DMA: one piece, as a layer needs */
/* room for the widest said there at the largest text size, and no more: the
 * kernel may keep the last few such pieces mapped after a launcher is gone */
#define NOTE_W 640
#define NOTE_H 192

static struct { int fd; uint32_t *px; } note_mem = { -1, NULL };
static struct chaos_disp_layer2 note_like;   /* fb0's own layer, in the new form */

static bool note_no(const char *why)
{
	fprintf(stderr, "port: no popups over it: %s\n", why);
	return false;
}

bool device_note_ready(void)
{
	static int ready = -1;
	struct chaos_disp_layer one;
	/* more room than the struct, should a kernel's be longer */
	union { struct chaos_disp_layer2 l; unsigned char room[1024]; } two;
	unsigned long g[4] = { 0, (unsigned long)(uintptr_t)&two, 1, 0 };
	struct chaos_ion_alloc al = { NOTE_W * NOTE_H * 4, 4096, ION_CONTIGUOUS, 0, 0 };
	struct chaos_ion_fd sh = { 0, -1 };
	unsigned ch, id;
	void *m;
	int ion;

	if (ready >= 0) return ready;
	ready = 0;
	if (!fb_layer(&one, &ch, &id)) return note_no("the screen's own layer wasn't found");
	memset(&two, 0, sizeof two);
	two.l.channel = ch;
	two.l.layer_id = id;
	if (ioctl(disp_fd, DISP_LAYER_GET_CONFIG2, g) < 0 || !dl_same(&one, &two.l))
		return note_no("the kernel's layers aren't the ones known here");
	if ((ion = open("/dev/ion", O_RDONLY | O_CLOEXEC)) < 0) return note_no("no /dev/ion");
	if (ioctl(ion, ION_IOC_ALLOC_, &al) < 0) { close(ion); return note_no("no memory for them"); }
	sh.handle = al.handle;
	if (ioctl(ion, ION_IOC_SHARE_, &sh) < 0) sh.fd = -1;
	ioctl(ion, ION_IOC_FREE_, &al.handle);      /* the shared file keeps it */
	close(ion);
	if (sh.fd < 0) return note_no("its memory couldn't be shared");
	fcntl(sh.fd, F_SETFD, FD_CLOEXEC);
	m = mmap(NULL, al.len, PROT_READ | PROT_WRITE, MAP_SHARED, sh.fd, 0);
	if (m == MAP_FAILED) { close(sh.fd); return note_no("its memory couldn't be written"); }
	note_mem.fd = sh.fd;
	note_mem.px = m;
	note_like = two.l;
	ready = 1;
	return true;
}

bool device_note(const void *bgra, int w, int h)
{
	static bool said;
	struct chaos_disp_layer2 l;
	unsigned long a[4] = { 0, (unsigned long)(uintptr_t)&l, 1, 0 };
	int y;

	if (!bgra) {
		if (!over.note) return false;
		memset(&l, 0, sizeof l);
		l.channel = (unsigned)over.chan;
		l.layer_id = DL_NOTE;
		ioctl(disp_fd, DISP_LAYER_SET_CONFIG2, a);
		over.note = false;
		return false;
	}
	if (!device_note_ready() || w < 8 || h < 8 || w > NOTE_W || h > NOTE_H || !over_find() ||
	    w > over.width || h > over.height * 9 / 10) return false;
	/* one already up is taken off first, not written over while it is read */
	if (over.note) device_note(NULL, 0, 0);
	if (!over_find()) return false;
	for (y = 0; y < h; y++) memcpy(note_mem.px + (size_t)y * NOTE_W, (const uint8_t *)bgra + (size_t)y * w * 4, (size_t)w * 4);
	__sync_synchronize();
	dl_note(&l, &note_like, over.chan, over.z, over.width, over.height, note_mem.fd, NOTE_W, w, h);
	if (ioctl(disp_fd, DISP_LAYER_SET_CONFIG2, a) < 0) {
		if (!said) fprintf(stderr, "port: a popup can't be shown: %s\n", strerror(errno));
		said = true;
		return false;
	}
	if (!said) fprintf(stderr, "port: a popup, on a layer of its own (channel %d, over %d)\n", over.chan, over.z - 1);
	over.note = said = true;
	return true;
}

/* What a launcher that died left up: plain colours, and a picture on a popup's
 * own layer that isn't fb0's, are nobody else's */
static bool sweep_fb(const struct chaos_disp_layer *l)
{
	struct fb_fix_screeninfo f;
	int fd = open("/dev/fb0", O_RDONLY | O_CLOEXEC);
	bool ours = true;       /* can't tell: left alone */

	if (fd < 0) return true;
	if (ioctl(fd, FBIOGET_FSCREENINFO, &f) == 0)
		ours = l->fb.addr[0] >= f.smem_start && l->fb.addr[0] < (unsigned long long)f.smem_start + f.smem_len;
	close(fd);
	return ours;
}

static void bar_sweep(void)
{
	struct chaos_disp_layer l;
	unsigned long a[4] = { 0, (unsigned long)(uintptr_t)&l, 1, 0 };
	unsigned ch, id;

	for (ch = DL_VIDEO; disp_fd >= 0 && ch < DL_CHANNELS; ch++)
		for (id = 0; id < DL_LAYERS; id++) {
			memset(&l, 0, sizeof l);
			l.channel = ch;
			l.layer_id = id;
			if (ioctl(disp_fd, DISP_LAYER_GET_CONFIG, a) < 0 || !l.enable ||
			    (id == DL_NOTE ? l.mode != 0 || sweep_fb(&l) : l.mode != 1)) continue;
			memset(&l, 0, sizeof l);
			l.channel = ch;
			l.layer_id = id;
			ioctl(disp_fd, DISP_LAYER_SET_CONFIG, a);
		}
}

/* Read in three parts: this memory is slow to read for one core (29 to 43 ms of a whole
 * screen, as every pause did; the maintainer's log, 2027-01-02) */
typedef struct { SDL_Surface *to; const uint8_t *from; size_t stride; } fb_copy;

static void fb_rows(void *ctx, int from, int until)
{
	const fb_copy *c = ctx;
	int y;

	for (y = from; y < until; y++)
		memcpy((uint8_t *)c->to->pixels + (size_t)y * c->to->pitch, c->from + (size_t)y * c->stride, (size_t)c->to->w * 4);
}

/* ChaOS: a port's frame, for MENU + X: the page of fb0 the panel is showing.
 * By the display engine's own word (fbhold_shown): a port drawing through the
 * GPU flips pages without fb0's yoffset saying so (port_power_prompt); that
 * is only what is left when no layer answers. */
SDL_Surface *device_fb_frame(void)
{
	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo f;
	struct chaos_disp_layer l;
	unsigned ch, id;
	size_t off, len;
	long long shown;
	SDL_Surface *s = NULL;
	uint8_t *m;
	int fd = open("/dev/fb0", O_RDONLY | O_CLOEXEC);

	if (fd < 0) return NULL;
	if (ioctl(fd, FBIOGET_VSCREENINFO, &v) != 0 || ioctl(fd, FBIOGET_FSCREENINFO, &f) != 0 ||
	    v.bits_per_pixel != 32 || !v.xres || !v.yres || f.line_length < v.xres * 4) {
		fprintf(stderr, "screenshot: the framebuffer isn't one this can read\n");
		close(fd);
		return NULL;
	}
	len = (size_t)v.yres * f.line_length;
	shown = fb_layer(&l, &ch, &id) ? fbhold_shown(l.fb.addr[0], l.fb.crop.y, f.smem_start, f.smem_len, f.line_length, v.yres) : -1;
	off = shown >= 0 ? (size_t)shown : (size_t)v.yoffset * f.line_length;
	m = off + len <= f.smem_len ? mmap(NULL, f.smem_len, PROT_READ, MAP_SHARED, fd, 0) : MAP_FAILED;
	if (m != MAP_FAILED) {
		/* its top byte is no colour: XRGB, or as fb0 says */
		if ((s = SDL_CreateRGBSurfaceWithFormat(0, (int)v.xres, (int)v.yres, 32,
		                                        v.red.offset == 0 ? SDL_PIXELFORMAT_XBGR8888 : SDL_PIXELFORMAT_XRGB8888)))
			hands_rows(fb_rows, &(fb_copy){ s, m + off, f.line_length }, (int)v.yres);
		munmap(m, f.smem_len);
	}
	close(fd);
	return s;
}

static struct {
	bool on;
	struct fb_var_screeninfo var;
	uint8_t *mem;
	size_t len;
} g_fb_was;                                 /* device_fb_native's */
static struct fb_var_screeninfo g_fb_panel;     /* device_fb_settle's */
static bool g_fb_noted;

/* fb0 in `v`'s size, at its page */
static bool fb_mode(int fd, const struct fb_var_screeninfo *v)
{
	struct fb_var_screeninfo w = *v;
	bool ok = ioctl(fd, FBIOPUT_VSCREENINFO, &w) == 0;

	w = *v;
	return ioctl(fd, FBIOPAN_DISPLAY, &w) == 0 && ok;
}

/* A page of the panel's size with none of the rows [row, row + rows) in it,
 * the first there is; -1 without one */
static int fb_free_page(unsigned row, unsigned rows, size_t len, unsigned stride)
{
	unsigned h = g_fb_panel.yres, p;

	for (p = 0; (size_t)(p + 1) * h * stride <= len && (p + 1) * h <= g_fb_panel.yres_virtual; p++)
		if ((p + 1) * h <= row || p * h >= row + rows) return (int)p;
	return -1;
}

/* fb0 is the program's (Deadcast's) while it plays: smaller, enlarged by the
 * display engine, its lines as long as the panel's (the kernel's driver
 * changes only which part is shown, at the panel's next refresh). So the size
 * and the page change together, and a page is written before it is shown,
 * never while it is: the menu used to come up over the game's memory seen at
 * the panel's size, for as long as writing it all took (2.9.5-test's draft). */
bool device_fb_native(bool on)
{
	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo f;
	SDL_Surface *shown = NULL, *c = NULL, *whole = NULL;
	uint8_t *m = MAP_FAILED;
	size_t page;
	bool ok = false;
	int fd, y, p;

	if (on ? g_fb_was.on : !g_fb_was.on) return true;
	if ((fd = open("/dev/fb0", O_RDWR | O_CLOEXEC)) < 0) return false;
	if (ioctl(fd, FBIOGET_VSCREENINFO, &v) != 0 || ioctl(fd, FBIOGET_FSCREENINFO, &f) != 0) { close(fd); return false; }
	if (on && !g_fb_noted) { close(fd); return true; }
	m = mmap(NULL, f.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	page = (size_t)g_fb_panel.yres * f.line_length;
	if (!on) {
		if (m != MAP_FAILED) {
			size_t len = g_fb_was.len < f.smem_len ? g_fb_was.len : f.smem_len, at, end;

			/* the menu's page out of the way of the game's */
			p = fb_free_page(g_fb_was.var.yoffset, g_fb_was.var.yres, len, f.line_length);
			if (p >= 0 && (unsigned)p * g_fb_panel.yres != v.yoffset && ((size_t)v.yoffset + v.yres) * f.line_length <= len) {
				memmove(m + p * page, m + (size_t)v.yoffset * f.line_length, page);
				v.yoffset = (unsigned)p * g_fb_panel.yres;
				ioctl(fd, FBIOPAN_DISPLAY, &v);
			}
			at = p >= 0 ? p * page : 0;
			end = p >= 0 ? at + page : 0;
			memcpy(m, g_fb_was.mem, at);
			memcpy(m + end, g_fb_was.mem + end, len - end);
			ok = fb_mode(fd, &g_fb_was.var);
			memcpy(m + at, g_fb_was.mem + at, end - at);
			munmap(m, f.smem_len);
		} else {
			ok = fb_mode(fd, &g_fb_was.var);
		}
		free(g_fb_was.mem);
		memset(&g_fb_was, 0, sizeof g_fb_was);
		close(fd);
		return ok;
	}
	shown = device_fb_frame();
	g_fb_was.mem = malloc(f.smem_len);
	if (m == MAP_FAILED || !g_fb_was.mem) goto out;
	memcpy(g_fb_was.mem, m, f.smem_len);
	g_fb_was.len = f.smem_len;
	g_fb_was.var = v;
	whole = SDL_CreateRGBSurfaceWithFormat(0, (int)g_fb_panel.xres, (int)g_fb_panel.yres, 32, SDL_PIXELFORMAT_ARGB8888);
	if (!whole) goto out;
	/* enlarged as the menu's own picture of it is (gm_load_bg) */
	if (shown && (c = SDL_ConvertSurfaceFormat(shown, SDL_PIXELFORMAT_ARGB8888, 0))) SDL_SoftStretchLinear(c, NULL, whole, NULL);
	if ((p = fb_free_page(v.yoffset, v.yres, f.smem_len, f.line_length)) < 0) p = 0;
	for (y = 0; y < whole->h; y++) {
		uint32_t *d = (uint32_t *)(m + p * page + (size_t)y * f.line_length);
		const uint32_t *s = (const uint32_t *)((uint8_t *)whole->pixels + (size_t)y * whole->pitch);
		int x;

		for (x = 0; x < whole->w; x++) d[x] = s[x] | 0xff000000u;
	}
	{
		struct fb_var_screeninfo w = g_fb_panel;

		w.yoffset = (unsigned)p * g_fb_panel.yres;
		if (!fb_mode(fd, &w)) { memcpy(m, g_fb_was.mem, f.smem_len); fb_mode(fd, &v); goto out; }
	}
	g_fb_was.on = ok = true;
out:
	if (!ok) { free(g_fb_was.mem); memset(&g_fb_was, 0, sizeof g_fb_was); }
	if (m != MAP_FAILED) munmap(m, f.smem_len);
	SDL_FreeSurface(shown);
	SDL_FreeSurface(c);
	SDL_FreeSurface(whole);
	close(fd);
	return ok;
}

bool device_fb_aside(bool done, int *row, int *rows)
{
	unsigned h = g_fb_panel.yres, page = soft_fb.stride * h, last;
	int p;

	if (!g_fb_was.on || !soft_fb.mem || !page) return false;
	last = (unsigned)(soft_fb.len / page);
	if (last > soft_fb.v.yres_virtual / h) last = soft_fb.v.yres_virtual / h;
	if (last < 3) return false;
	/* the game's pages are from fb0's start, or past two of the panel's
	 * (Deadcast's core/rend/vulkan/panel.cpp) */
	p = g_fb_was.var.yoffset >= 2 * h ? 0 : (int)last - 1;
	*row = p * (int)h;
	*rows = (int)h;
	if (!done) {
		if (soft_fb.v.yoffset != (unsigned)p * h) {
			memcpy(soft_fb.mem + (size_t)p * page, soft_fb.mem + (size_t)(soft_fb.v.yoffset / h) * page, page);
			soft_fb.v.yoffset = (unsigned)p * h;
			ioctl(soft_fb.fd, FBIOPAN_DISPLAY, &soft_fb.v);
		}
		/* the game's memory as it left it, but for the menu's page */
		memcpy(soft_fb.mem, g_fb_was.mem, (size_t)p * page);
		memcpy(soft_fb.mem + (size_t)(p + 1) * page, g_fb_was.mem + (size_t)(p + 1) * page, g_fb_was.len - (size_t)(p + 1) * page);
		return true;
	}
	memcpy(g_fb_was.mem, soft_fb.mem, (size_t)p * page);
	memcpy(g_fb_was.mem + (size_t)(p + 1) * page, soft_fb.mem + (size_t)(p + 1) * page, g_fb_was.len - (size_t)(p + 1) * page);
	return true;
}

void device_fb_settle(bool before, bool keep)
{
	struct fb_var_screeninfo v;
	struct fb_fix_screeninfo f;
	int fd = open("/dev/fb0", O_RDWR | O_CLOEXEC);

	if (fd < 0) return;
	if (before) {
		g_fb_noted = ioctl(fd, FBIOGET_VSCREENINFO, &g_fb_panel) == 0;
		g_fb_panel.activate = FB_ACTIVATE_NOW;
		/* what a game that died in it left, from a launcher that died too */
		if (g_fb_noted && (g_fb_panel.xres != TORTOS_SCREEN_W || g_fb_panel.yres != TORTOS_SCREEN_H) &&
		    ioctl(fd, FBIOGET_FSCREENINFO, &f) == 0) {
			g_fb_panel.xres = g_fb_panel.xres_virtual = TORTOS_SCREEN_W;
			g_fb_panel.yres = TORTOS_SCREEN_H;
			g_fb_panel.yres_virtual = f.smem_len / (TORTOS_SCREEN_W * 4);
			g_fb_panel.xoffset = g_fb_panel.yoffset = 0;
			fb_mode(fd, &g_fb_panel);
		}
	} else if (g_fb_noted) {
		free(g_fb_was.mem);
		memset(&g_fb_was, 0, sizeof g_fb_was);
		if (ioctl(fd, FBIOGET_VSCREENINFO, &v) == 0 && ioctl(fd, FBIOGET_FSCREENINFO, &f) == 0) {
			uint8_t *m = mmap(NULL, f.smem_len, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);

			if (m != MAP_FAILED) {
				uint32_t *d = (uint32_t *)m;
				size_t i, at = 0, end = 0;

				if (keep && v.xres == g_fb_panel.xres && v.yres == g_fb_panel.yres) {
					at = (size_t)v.yoffset * f.line_length / 4;
					end = at + (size_t)v.yres * f.line_length / 4;
				}
				for (i = 0; i < f.smem_len / 4; i++) if (i < at || i >= end) d[i] = 0xff000000u;
				munmap(m, f.smem_len);
			}
			if (v.xres != g_fb_panel.xres || v.yres != g_fb_panel.yres || v.yres_virtual != g_fb_panel.yres_virtual) {
				fb_mode(fd, &g_fb_panel);
				fprintf(stderr, "port: the screen %ux%u again (it was %ux%u)\n", g_fb_panel.xres, g_fb_panel.yres, v.xres, v.yres);
			}
		}
	}
	close(fd);
}

static struct { unsigned ch, id; unsigned char mode, value; } was;
static bool changed, kept;              /* opaque now, by this; and told that it had to be done again */
static int  refused;     /* times a port's layer wouldn't be made opaque again */

void plat_port_opaque_keep(int pid)
{
	static Uint32 next;
	struct chaos_disp_layer l;
	unsigned long a[4] = { 0, (unsigned long)(uintptr_t)&l, 1, 0 };
	Uint32 now = plat_now_ms();

	if (!changed || refused >= 3 || disp_fd < 0 || (Sint32)(now - next) < 0) return;
	next = now + 250;
	memset(&l, 0, sizeof l);
	l.channel = was.ch;
	l.layer_id = was.id;
	if (ioctl(disp_fd, DISP_LAYER_GET_CONFIG, a) < 0 || !l.enable || (l.alpha_mode == 1 && l.alpha_value == 255)) return;
	/* still for it, as for a screenshot: a frame shown between the reading
	 * and the writing would be taken off again */
	if (pid > 0) { kill(-pid, SIGSTOP); usleep(4 * 1000); }
	memset(&l, 0, sizeof l);
	l.channel = was.ch;
	l.layer_id = was.id;
	if (ioctl(disp_fd, DISP_LAYER_GET_CONFIG, a) >= 0 && l.enable) {
		l.alpha_mode = 1;
		l.alpha_value = 255;
		if (ioctl(disp_fd, DISP_LAYER_SET_CONFIG, a) < 0 || ioctl(disp_fd, DISP_LAYER_GET_CONFIG, a) < 0 ||
		    l.alpha_mode != 1 || l.alpha_value != 255) {
			/* not again every quarter second, with the port held for each.
			 * What it was is still put back as the port ends. */
			if (++refused == 3) fprintf(stderr, "port: the screen's layer can't be kept opaque\n");
		} else if (refused = 0, !kept) {
			kept = true;
			fprintf(stderr, "port: the screen's layer was no longer opaque, and is again\n");
		}
	}
	if (pid > 0) kill(-pid, SIGCONT);
}

void plat_port_opaque(bool on)
{
	struct chaos_disp_layer l;
	unsigned long a[4] = { 0, (unsigned long)(uintptr_t)&l, 1, 0 };
	unsigned ch, id;

	if (disp_fd < 0) return;
	if (!on) {
		if (!changed) return;
		changed = false;
		memset(&l, 0, sizeof l);
		l.channel = was.ch;
		l.layer_id = was.id;
		if (ioctl(disp_fd, DISP_LAYER_GET_CONFIG, a) < 0 || !l.enable) return;
		l.alpha_mode = was.mode;
		l.alpha_value = was.value;
		ioctl(disp_fd, DISP_LAYER_SET_CONFIG, a);
		return;
	}
	if (!fb_layer(&l, &ch, &id)) {
		fprintf(stderr, "port: no layer of the screen's found; left as it was\n");
		return;
	}
	kept = false;
	refused = 0;
	was.ch = ch;
	was.id = id;
	was.mode = l.alpha_mode;
	was.value = l.alpha_value;
	if (l.alpha_mode == 1 && l.alpha_value == 255) { changed = true; return; }   /* it is already, and is kept so */
	l.alpha_mode = 1;
	l.alpha_value = 255;
	changed = ioctl(disp_fd, DISP_LAYER_SET_CONFIG, a) >= 0;
	fprintf(stderr, "port: the screen's layer %s\n", changed ? "opaque" : "left as it was");
}

#else   /* not __linux__ */

bool device_note_ready(void) { return false; }
bool device_note(const void *bgra, int w, int h) { (void)bgra; (void)w; (void)h; return false; }
bool device_bar(int val, int max, unsigned rgb, int line, int pad) { (void)val; (void)max; (void)rgb; (void)line; (void)pad; return false; }
void plat_port_opaque(bool on) { (void)on; }
void plat_port_opaque_keep(int pid) { (void)pid; }
SDL_Surface *device_fb_frame(void) { return NULL; }
bool device_fb_native(bool on) { (void)on; return true; }
bool device_fb_aside(bool done, int *row, int *rows) { (void)done; (void)row; (void)rows; return false; }
void device_fb_settle(bool before, bool keep) { (void)before; (void)keep; }

/* The host build exists to look at the shelf while changing how it looks
 * (mk/native.mk). There is no codec and no display engine here, so the
 * settings are state and nothing more - enough that the OSD draws and the
 * levels the launcher reports are consistent. */
int plat_volume_max(void) { return PLAT_VOL_MAX + PLAT_VOL_NIGHT_EXTRA; }
#define VOL_MAX    (PLAT_VOL_MAX + PLAT_VOL_NIGHT_EXTRA)
#define BRIGHT_MAX PLAT_BRIGHT_MAX
static int cur_vol = 8, cur_bright = 7;
static int mixer_fd = 0, disp_fd = 0;    /* "present", so the nudges run */
static int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static void levels_save(void) { }
static void apply_volume(int v) { cur_vol = v; }
static void apply_brightness(int b) { cur_bright = b; }
/* No jack on the host, so nothing can be plugged into it. */
void plat_audio_jack_poll(void) { }
/* And no switch to flip. */
static bool mute_want;
bool plat_mute_poll(bool own_volume) { (void)own_volume; return false; }
bool plat_muted(void) { return mute_want; }
bool plat_headphones_present(void) { return false; }
bool plat_usb_audio_present(void) { return false; }
bool plat_cable_link(char *addr, size_t n)
{
	(void)addr; (void)n;
	return false;
}
void plat_cable_reconnect(void) { }
void plat_cable_slow_charge(bool on) { (void)on; }
bool plat_lights_ok(void) { return getenv("TORTOS_LIGHTS") != NULL; }
static void lights_sticks(void) { }
bool plat_lights_load(bool on) { (void)on; return true; }
bool plat_lights_up(void) { return false; }
void plat_lights_note(void) { }
bool plat_lights_scene(const char *scene) { (void)scene; return true; }
bool plat_lights_flash(int ms, const char *scene) { (void)ms; (void)scene; return true; }
bool plat_top_usb_ok(void) { return false; }
void plat_top_usb(bool on) { (void)on; }
bool plat_update_handoff(void) { return false; }
static void jack_forget(void) { }
static void mute_forget(void) { }
void plat_backlight(bool on) { (void)on; }

/* No settings database on the host, so the config defaults are all there is.
 * Taken anyway rather than ignored: a shelf rendered by --shot should show the
 * OSD at the levels the card is configured for. */
void plat_settings_init(void)
{
	/* The host has no codec and no display engine, so the levels above are
	 * all there is and nothing needs applying to hardware. */
}

#endif  /* __linux__ */

/* Called by the transport the moment a game hands input back: whatever this
 * side remembers about the jack and the switch was formed while something
 * else was driving. */
void device_levels_forget(void)
{
	jack_forget();
	mute_forget();
}

int plat_volume_get(void)     { return cur_vol; }
int plat_brightness_get(void) { return cur_bright; }

void plat_volume_nudge(int delta)
{
	if (mixer_fd < 0) return;
	apply_volume(clampi((cur_vol < 0 ? 0 : cur_vol) + delta, 0, vol_top()));
	levels_save();
	plat_osd_show(2, cur_vol, vol_top());
}

void plat_brightness_nudge(int delta)
{
	if (disp_fd < 0) return;
	apply_brightness(clampi(cur_bright + delta, 0, BRIGHT_MAX));
	levels_save();
	plat_osd_show(1, cur_bright, BRIGHT_MAX);
}

void plat_volume_set_pct(int pct)
{
	if (mixer_fd < 0) return;
	apply_volume(clampi((pct * vol_top() + 50) / 100, 0, vol_top()));
	levels_save();
}

/* ChaOS: for now, and not kept: the Screen Test's, so that a Brick that goes
 * off during one starts at the player's own level */
void plat_brightness_show(int level)
{
	if (disp_fd < 0) return;
	apply_brightness(clampi(level, 0, BRIGHT_MAX));
}

void plat_brightness_set(int level)
{
	if (disp_fd < 0) return;
	apply_brightness(clampi(level, 0, BRIGHT_MAX));
	levels_save();
}

/* Both radios are on the Brick's board: the xradio chip carries Wi-Fi and
 * Bluetooth. */
bool plat_has_wifi(void)      { return true; }
bool plat_has_bluetooth(void) { return true; }

const char *plat_device_name(void) { return "brick"; }

/* F1 and F2, the front function keys. */
bool plat_brightness_on_volume(void) { return false; }

/* No lights of its own for the battery. */
bool plat_battery_lights(void) { return false; }

/* ---- battery ---- */

/* A level written to /tmp/tortos_fake_batt stands in for the gauge, off the
 * charger, for testing the low and empty battery: written from a shell, so it
 * can change while a game runs, and gone at power-off. "8 plugged" is plugged
 * in and not charging, "8 charging" charging. */
bool plat_battery(int *pct, power_state *pw)
{
	FILE *f = fopen("/tmp/tortos_fake_batt", "r");
	int v = -1;

	if (f) {
		char w[16] = "";

		if (fscanf(f, "%d %15s", &v, w) < 1) v = -1;
		fclose(f);
		if (v >= 0) {
			if (pct) *pct = v;
			if (pw) *pw = !strcmp(w, "plugged") ? POWER_PLUGGED : !strcmp(w, "charging") ? POWER_CHARGING : POWER_BATTERY;
			return true;
		}
	}
#ifdef __linux__
#define AXP "/sys/class/power_supply/axp2202-"
	if (!(f = fopen(AXP "battery/capacity", "r"))) return false;
	if (fscanf(f, "%d", &v) != 1) v = -1;
	fclose(f);
	if (v < 0) return false;
	if (pct) *pct = v;
	if (pw) *pw = power_read(AXP "battery", AXP "usb", "/sys/class/extcon");
#undef AXP
	return true;
#else
	return false;
#endif
}

bool plat_battery_mv(int *mv)
{
	FILE *f = fopen("/tmp/tortos_fake_batt_mv", "r");
	int v = -1;

	if (f) {
		if (fscanf(f, "%d", &v) != 1) v = -1;
		fclose(f);
		if (v > 0) {
			if (mv) *mv = v;
			return true;
		}
	}
#ifdef __linux__
	f = fopen("/sys/class/power_supply/axp2202-battery/voltage_now", "r");
	if (!f) return false;
	v = -1;
	if (fscanf(f, "%d", &v) != 1) v = -1;
	fclose(f);
	if (v <= 0) return false;
	if (mv) *mv = v / 1000;
	return true;
#else
	(void)mv;
	return false;
#endif
}

/* By voltage, as the gauge reads 0% for the last 45 minutes or more before
 * the power cut, falling from 25% in about 20. From two drains to the cut, Kirby
 * at full brightness and music with the screen off: 3.31 V came 24 and 26
 * minutes before it, 3.27 V 16 and 20. A heavier game sags more and leaves
 * less; Kirby to music, a much bigger change in load, moved it only 3 to 5
 * minutes. */
int plat_battery_critical_mv(void) { return 3310; }
int plat_battery_empty_mv(void)    { return 3270; }

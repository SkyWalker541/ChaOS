/* ChaOS: a stand-in for the Brick's framebuffer, for a check on a computer (LD_PRELOAD):
 * /dev/fb0 is the file $FAKEFB, 1024x768 at 32 bits, two pages of it. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>

static int fb = -1;
static unsigned at;

static int opened(const char *path, int flags, mode_t mode, const char *name)
{
	int (*real)(const char *, int, ...) = (int (*)(const char *, int, ...))dlsym(RTLD_NEXT, name);

	if (!strcmp(path, "/dev/fb0") && getenv("FAKEFB")) return fb = real(getenv("FAKEFB"), flags, mode);
	return real(path, flags, mode);
}
int open(const char *path, int flags, ...) { va_list v; va_start(v, flags); mode_t m = va_arg(v, mode_t); va_end(v); return opened(path, flags, m, "open"); }
int open64(const char *path, int flags, ...) { va_list v; va_start(v, flags); mode_t m = va_arg(v, mode_t); va_end(v); return opened(path, flags, m, "open64"); }

int ioctl(int fd, unsigned long what, ...)
{
	int (*real)(int, unsigned long, ...) = (int (*)(int, unsigned long, ...))dlsym(RTLD_NEXT, "ioctl");
	va_list v;
	void *arg;

	va_start(v, what);
	arg = va_arg(v, void *);
	va_end(v);
	if (what == FBIOGET_VSCREENINFO && fd == fb) {
		struct fb_var_screeninfo *i = arg;

		memset(i, 0, sizeof *i);
		i->xres = i->xres_virtual = 1024; i->yres = 768; i->yres_virtual = 1536; i->bits_per_pixel = 32; i->yoffset = at; i->red.offset = 16;
		return 0;
	}
	if (what == FBIOGET_FSCREENINFO && fd == fb) {
		struct fb_fix_screeninfo *i = arg;

		memset(i, 0, sizeof *i);
		i->line_length = 4096; i->smem_len = 4096 * 1536;
		return 0;
	}
	if (what == FBIOPAN_DISPLAY && fd == fb) { at = ((struct fb_var_screeninfo *)arg)->yoffset; return 0; }
	return real(fd, what, arg);
}

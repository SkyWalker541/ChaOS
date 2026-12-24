/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: for tools/portfit-check.sh. Stands in for the Brick's screen on a PC:
 * /dev/fb0 answers as 1024x768, and a window's surface is Mesa's off-screen
 * one. As SDL's EGL library (it hands on all but these) and preloaded. */
#define _GNU_SOURCE
#include <EGL/egl.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <stdarg.h>
#include <string.h>
#include <sys/ioctl.h>
static int fb = -1;
static void *real(const char *n) { static void *l; if (!l) l = dlopen("libEGL.so.1", RTLD_NOW); return dlsym(l, n); }
int open(const char *p, int f, ...)
{
	va_list a; int m;
	va_start(a, f); m = va_arg(a, int); va_end(a);
	if (!strcmp(p, "/dev/fb0")) return fb = openat(AT_FDCWD, "/dev/null", O_RDWR);
	return openat(AT_FDCWD, p, f, m);
}
int open64(const char *p, int f, ...) { va_list a; int m; va_start(a, f); m = va_arg(a, int); va_end(a); return open(p, f, m); }
int ioctl(int fd, unsigned long r, ...)
{
	static int (*o)(int, unsigned long, void *);
	va_list a; void *p;
	va_start(a, r); p = va_arg(a, void *); va_end(a);
	if (fd == fb && fd >= 0) {
		struct fb_var_screeninfo *v = p;
		if (r == FBIOGET_VSCREENINFO) { memset(v, 0, sizeof *v); v->xres = 1024; v->yres = 768; v->yres_virtual = 2304; v->bits_per_pixel = 32; }
		return 0;
	}
	if (!o) *(void **)&o = dlsym(RTLD_NEXT, "ioctl");
	return o(fd, r, p);
}
EGLBoolean eglChooseConfig(EGLDisplay d, const EGLint *at, EGLConfig *c, EGLint n, EGLint *got)
{
	EGLint b[64]; int i = 0, k = 0;
	for (; at && at[i] != EGL_NONE && k < 60; i += 2) if (at[i] != EGL_SURFACE_TYPE) { b[k++] = at[i]; b[k++] = at[i + 1]; }
	b[k++] = EGL_SURFACE_TYPE; b[k++] = EGL_PBUFFER_BIT; b[k] = EGL_NONE;
	return ((EGLBoolean (*)(EGLDisplay, const EGLint *, EGLConfig *, EGLint, EGLint *))real("eglChooseConfig"))(d, b, c, n, got);
}
EGLSurface eglCreateWindowSurface(EGLDisplay d, EGLConfig c, EGLNativeWindowType w, const EGLint *at)
{
	static const EGLint s[] = { EGL_WIDTH, 1024, EGL_HEIGHT, 768, EGL_NONE };
	(void)w; (void)at;
	return ((EGLSurface (*)(EGLDisplay, EGLConfig, const EGLint *))real("eglCreatePbufferSurface"))(d, c, s);
}
/* and counts the compressed images made with their data: the driver's fault with
 * those made empty and filled after isn't Mesa's to show */
int portfit_made;
static void (*image)(unsigned, int, unsigned, int, int, int, int, const void *);
static void counted(unsigned t, int l, unsigned f, int w, int h, int b, int n, const void *d) { if (d) portfit_made++; image(t, l, f, w, h, b, n, d); }
__eglMustCastToProperFunctionPointerType eglGetProcAddress(const char *n)
{
	__eglMustCastToProperFunctionPointerType f = ((__eglMustCastToProperFunctionPointerType (*)(const char *))real("eglGetProcAddress"))(n);
	if (strcmp(n, "glCompressedTexImage2D")) return f;
	*(void **)&image = (void *)f;
	return (__eglMustCastToProperFunctionPointerType)counted;
}

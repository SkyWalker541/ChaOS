/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: for tools/gl32-check.sh. Draws in every way a port may, and prints
 * what comes back: pixels, states, errors, names. Run on a driver itself and
 * through gl32 on that driver, the two must print the same.
 *
 *   gltest LIBEGL LIBGLES direct|bridge|close
 *
 * close: as a port whose player closes it: its whole group is asked to end,
 * and it draws five more frames, as one that saves on the way out does. */
#define _GNU_SOURCE
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <dlfcn.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void *le, *lg;
static void *sym(const char *n)
{
	void *(*gpa)(const char *) = (void *(*)(const char *))dlsym(le, "eglGetProcAddress");
	void *f = dlsym(n[0] == 'e' ? le : lg, n);

	if (!f) f = gpa(n);
	if (!f) { printf("no %s\n", n); exit(1); }
	return f;
}
#define F(n) ((__typeof__(&n))sym(#n))
#define W 64
#define H 48

static uint32_t sum(const void *p, size_t n) { const unsigned char *b = p; uint32_t h = 2166136261u; while (n--) h = (h ^ *b++) * 16777619u; return h; }
static void shot(const char *what)
{
	static unsigned char px[W * H * 4];

	memset(px, 1, sizeof px);
	F(glReadPixels)(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px);
	printf("%-34s %08x middle %d,%d,%d,%d error %x\n", what, sum(px, sizeof px), px[(H / 2 * W + W / 2) * 4], px[(H / 2 * W + W / 2) * 4 + 1],
	       px[(H / 2 * W + W / 2) * 4 + 2], px[(H / 2 * W + W / 2) * 4 + 3], F(glGetError)());
	F(glClear)(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

static GLuint shader(GLenum t, const char *a, const char *b)
{
	GLuint s = F(glCreateShader)(t);
	const char *src[2] = { a, b };
	GLint len[2] = { -1, (GLint)strlen(b) }, ok = 7, n = 7;
	char log[64] = "";
	GLsizei got = 9;

	F(glShaderSource)(s, 2, src, len);
	F(glCompileShader)(s);
	F(glGetShaderiv)(s, GL_COMPILE_STATUS, &ok);
	F(glGetShaderiv)(s, GL_SHADER_SOURCE_LENGTH, &n);
	F(glGetShaderSource)(s, 20, &got, log);
	printf("shader ok %d length %d source %d \"%s\"\n", ok, n, got, log);
	return s;
}

static const char VS[] = "attribute vec2 p; attribute vec4 c; attribute vec2 t; uniform mat4 m; uniform vec2 off[2]; varying vec4 vc; varying vec2 vt;"
                         "void main() { vc = c; vt = t; gl_Position = m * vec4(p + off[0] + off[1], 0.0, 1.0); }";
static const char FS[] = "precision mediump float; varying vec4 vc; varying vec2 vt; uniform sampler2D s; uniform float k;"
                         "void main() { gl_FragColor = mix(vc, texture2D(s, vt), k); }";
struct vtx { float x, y; unsigned char c[4]; short t[2]; };

static EGLDisplay dpy;
static EGLSurface surf;
static EGLConfig cfg;
static EGLContext ctx;

static void *other(void *arg)
{
	EGLint v2[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE }, small[] = { EGL_WIDTH, 8, EGL_HEIGHT, 8, EGL_NONE };
	EGLContext c = F(eglCreateContext)(dpy, cfg, ctx, v2);
	EGLSurface s = F(eglCreatePbufferSurface)(dpy, cfg, small);
	unsigned char red[4 * 4 * 4];
	int i;

	for (i = 0; i < 16; i++) { red[i * 4] = 255; red[i * 4 + 1] = (unsigned char)(i * 9); red[i * 4 + 2] = 0; red[i * 4 + 3] = 255; }
	printf("a second thread's context %d\n", F(eglMakeCurrent)(dpy, s, s, c));
	F(glBindTexture)(GL_TEXTURE_2D, *(GLuint *)arg);
	F(glTexSubImage2D)(GL_TEXTURE_2D, 0, 0, 0, 4, 4, GL_RGBA, GL_UNSIGNED_BYTE, red);
	F(glFlush)();
	F(eglMakeCurrent)(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	F(eglDestroyContext)(dpy, c);
	F(eglDestroySurface)(dpy, s);
	return NULL;
}

/* Draws in a context destroyed by the first thread while it is current here */
static sem_t up, gone;
static void *holds(void *arg)
{
	EGLint small[] = { EGL_WIDTH, 8, EGL_HEIGHT, 8, EGL_NONE };
	EGLSurface s = F(eglCreatePbufferSurface)(dpy, cfg, small);
	unsigned char px[4] = { 0 };
	GLuint b;
	int i;

	F(eglMakeCurrent)(dpy, s, s, *(EGLContext *)arg);
	sem_post(&up);
	sem_wait(&gone);
	F(glGenBuffers)(1, &b);
	for (i = 0; i < 50; i++) F(glBindBuffer)(GL_ARRAY_BUFFER, i & 1 ? b : 0);
	F(glClearColor)(0, 1, 0, 1);
	F(glClear)(GL_COLOR_BUFFER_BIT);
	F(glReadPixels)(2, 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
	printf("in a context destroyed meanwhile %d,%d,%d,%d\n", px[0], px[1], px[2], px[3]);
	F(eglMakeCurrent)(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	F(eglDestroySurface)(dpy, s);
	return NULL;
}

static volatile sig_atomic_t asked;
static void ask(int n) { (void)n; asked = 1; }

int main(int argc, char **argv)
{
	EGLint want[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
	                  EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE };
	EGLint v2[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE }, size[] = { EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE }, n = 0, v = 0, i, j;
	struct vtx q[8] = { { -.8f, -.8f, { 255, 0, 0, 255 }, { 0, 0 } }, { .8f, -.8f, { 0, 255, 0, 255 }, { 1, 0 } },
	                    { -.8f, .8f, { 0, 0, 255, 255 }, { 0, 1 } }, { .8f, .8f, { 255, 255, 255, 128 }, { 1, 1 } },
	                    { -.3f, -.3f, { 9, 200, 90, 255 }, { 0, 0 } }, { .3f, -.3f, { 90, 9, 200, 255 }, { 1, 0 } },
	                    { -.3f, .3f, { 200, 90, 9, 255 }, { 0, 1 } }, { .3f, .3f, { 1, 2, 3, 255 }, { 1, 1 } } };
	const GLushort ix[] = { 0, 1, 2, 2, 1, 3, 4, 5, 6, 6, 5, 7 };
	const GLubyte ix8[] = { 4, 5, 6, 6, 5, 7 };
	float m[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 }, off[4] = { .05f, 0, 0, .1f }, f[16];
	GLuint prog, tex[3], vbo[2], vao[2], fb, rb;
	GLint loc[3], iv[8];
	GLenum type;
	char name[32];
	unsigned char *big, *back;
	pthread_t t;

	if (argc < 4 || !(le = dlopen(argv[1], RTLD_NOW | RTLD_GLOBAL)) || !(lg = dlopen(argv[2], RTLD_NOW | RTLD_GLOBAL))) { printf("%s\n", dlerror()); return 1; }
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (!strcmp(argv[3], "direct")) dpy = ((PFNEGLGETPLATFORMDISPLAYEXTPROC)sym("eglGetPlatformDisplayEXT"))(0x31DD, EGL_DEFAULT_DISPLAY, NULL);
	else dpy = F(eglGetDisplay)(EGL_DEFAULT_DISPLAY);
	printf("initialize %d api %d\n", F(eglInitialize)(dpy, NULL, NULL), F(eglBindAPI)(EGL_OPENGL_ES_API));
	printf("choose %d", F(eglChooseConfig)(dpy, want, &cfg, 1, &n));
	printf(" %d\n", n);
	F(eglGetConfigAttrib)(dpy, cfg, EGL_DEPTH_SIZE, &v);
	printf("depth %d\n", v);
	ctx = F(eglCreateContext)(dpy, cfg, EGL_NO_CONTEXT, v2);
	surf = F(eglCreatePbufferSurface)(dpy, cfg, size);
	printf("current %d error %x\n", F(eglMakeCurrent)(dpy, surf, surf, ctx), F(eglGetError)());
	F(eglQuerySurface)(dpy, surf, EGL_WIDTH, &v);
	printf("width %d same context %d\n", v, F(eglGetCurrentContext)() == ctx);
	printf("no such surface %d", F(eglQuerySurface)(dpy, surf, 0x9999, &v));
	v = F(eglGetError)();
	printf(" error %x then %x\n", v, F(eglGetError)());
	if (!strcmp(argv[3], "close")) {
		signal(SIGTERM, ask);
		kill(0, SIGTERM);
		while (!asked) { }
		usleep(200000);
		for (i = 0; i < 5; i++) {
			F(glClear)(GL_COLOR_BUFFER_BIT);
			F(glFinish)();
			F(eglSwapBuffers)(dpy, surf);
		}
		printf("closed after five more frames, error %x\n", F(glGetError)());
		return 0;
	}

	prog = F(glCreateProgram)();
	F(glAttachShader)(prog, shader(GL_VERTEX_SHADER, "", VS));
	F(glAttachShader)(prog, shader(GL_FRAGMENT_SHADER, "", FS));
	F(glBindAttribLocation)(prog, 0, "p");
	F(glBindAttribLocation)(prog, 1, "c");
	F(glBindAttribLocation)(prog, 2, "t");
	F(glLinkProgram)(prog);
	F(glGetProgramiv)(prog, GL_LINK_STATUS, &v);
	F(glUseProgram)(prog);
	printf("linked %d attrib c %d none %d\n", v, F(glGetAttribLocation)(prog, "c"), F(glGetAttribLocation)(prog, "zz"));
	F(glGetProgramiv)(prog, GL_ACTIVE_UNIFORMS, &n);
	for (i = 0; i < n; i++) {
		GLsizei l = 0;
		GLint z = 0;

		F(glGetActiveUniform)(prog, (GLuint)i, sizeof name, &l, &z, &type, name);
		printf("uniform %s size %d type %x length %d\n", name, z, type, l);
	}
	F(glGetAttachedShaders)(prog, 2, &n, tex);
	printf("attached %d\n", n);
	loc[0] = F(glGetUniformLocation)(prog, "m");
	loc[1] = F(glGetUniformLocation)(prog, "off");
	loc[2] = F(glGetUniformLocation)(prog, "k");
	F(glUniformMatrix4fv)(loc[0], 1, GL_FALSE, m);
	F(glUniform2fv)(loc[1], 2, off);
	F(glUniform1f)(loc[2], 0.f);
	memset(f, 0, sizeof f);
	F(glGetUniformfv)(prog, loc[0], f);
	printf("matrix back %g %g %g %g\n", f[0], f[5], f[10], f[15]);
	F(glGetUniformfv)(prog, loc[1], f);
	printf("offset back %g %g, next left alone %g\n", f[0], f[1], f[2]);

	F(glClearColor)(.1f, .2f, .3f, 1.f);
	F(glClear)(GL_COLOR_BUFFER_BIT);
	shot("cleared");
	/* the program's memory: one struct, then apart, from the middle, and by index */
	F(glEnableVertexAttribArray)(0);
	F(glEnableVertexAttribArray)(1);
	F(glVertexAttribPointer)(0, 2, GL_FLOAT, GL_FALSE, sizeof *q, &q[0].x);
	F(glVertexAttribPointer)(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof *q, q[0].c);
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 0, 4);
	shot("own memory, one struct");
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 4, 4);
	shot("own memory, from the fifth");
	F(glDrawElements)(GL_TRIANGLES, 12, GL_UNSIGNED_SHORT, ix);
	shot("own memory, by index");
	F(glDrawElements)(GL_TRIANGLES, 6, GL_UNSIGNED_BYTE, ix8);
	shot("own memory, byte indices from 4");
	/* drawn, changed and drawn: what was there at each draw */
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 0, 4);
	for (i = 0; i < 4; i++) { q[i].x *= .5f; q[i].c[0] ^= 0x55; }
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 0, 4);
	shot("changed between two draws");
	{
		float pos[] = { -.5f, -.5f, .5f, -.5f, 0, .5f }, col[] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };

		F(glVertexAttribPointer)(0, 2, GL_FLOAT, GL_FALSE, 0, pos);
		F(glVertexAttribPointer)(1, 3, GL_FLOAT, GL_FALSE, 0, col);
		F(glDrawArrays)(GL_TRIANGLES, 0, 3);
		shot("own memory, apart, no stride");
	}
	/* buffers, and mixed with the program's memory */
	F(glGenBuffers)(2, vbo);
	F(glBindBuffer)(GL_ARRAY_BUFFER, vbo[0]);
	F(glBufferData)(GL_ARRAY_BUFFER, sizeof q, NULL, GL_DYNAMIC_DRAW);
	F(glBufferSubData)(GL_ARRAY_BUFFER, 0, sizeof q / 2, q);
	F(glBufferSubData)(GL_ARRAY_BUFFER, sizeof q / 2, sizeof q / 2, q + 4);
	F(glVertexAttribPointer)(0, 2, GL_FLOAT, GL_FALSE, sizeof *q, NULL);
	F(glVertexAttribPointer)(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof *q, (void *)8);
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 4, 4);
	shot("from a buffer");
	F(glBindBuffer)(GL_ELEMENT_ARRAY_BUFFER, vbo[1]);
	F(glBufferData)(GL_ELEMENT_ARRAY_BUFFER, sizeof ix, ix, GL_STATIC_DRAW);
	F(glDrawElements)(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, (void *)12);
	shot("buffers for both");
	F(glBindBuffer)(GL_ARRAY_BUFFER, 0);
	F(glVertexAttribPointer)(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof *q, q[0].c);
	F(glDrawElements)(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, (void *)12);
	shot("place in a buffer, colour not");
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 4, 4);
	shot("the same, not by index");
	F(glVertexAttribPointer)(0, 2, GL_FLOAT, GL_FALSE, sizeof *q, &q[0].x);
	F(glDrawElements)(GL_TRIANGLES, 12, GL_UNSIGNED_SHORT, NULL);
	shot("indices in a buffer, the rest not");
	F(glGetVertexAttribiv)(0, GL_VERTEX_ATTRIB_ARRAY_STRIDE, iv);
	F(glGetVertexAttribiv)(0, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, iv + 1);
	F(glGetIntegerv)(GL_ELEMENT_ARRAY_BUFFER_BINDING, iv + 2);
	F(glGetBufferParameteriv)(GL_ELEMENT_ARRAY_BUFFER, GL_BUFFER_SIZE, iv + 3);
	printf("stride %d buffer %d index buffer %d of %d\n", iv[0], iv[1], iv[2] == (GLint)vbo[1], iv[3]);
	{
		/* indices put in a buffer while it is bound for vertices */
		GLuint odd;

		F(glGenBuffers)(1, &odd);
		F(glBindBuffer)(GL_ARRAY_BUFFER, odd);
		F(glBufferData)(GL_ARRAY_BUFFER, sizeof ix, NULL, GL_STATIC_DRAW);
		F(glBufferSubData)(GL_ARRAY_BUFFER, 0, sizeof ix, ix);
		F(glBindBuffer)(GL_ARRAY_BUFFER, 0);
		F(glBindBuffer)(GL_ELEMENT_ARRAY_BUFFER, odd);
		/* moved, so that the last draw's vertices would show */
		for (i = 4; i < 8; i++) { q[i].x += .3f; q[i].c[1] ^= 0xff; }
		F(glDrawElements)(GL_TRIANGLES, 6, GL_UNSIGNED_SHORT, (void *)12);
		shot("indices put in as vertices");
		F(glDeleteBuffers)(1, &odd);
	}
	F(glBindBuffer)(GL_ELEMENT_ARRAY_BUFFER, 0);
	/* vertex array objects, each with its own */
	((PFNGLGENVERTEXARRAYSOESPROC)sym("glGenVertexArraysOES"))(2, vao);
	((PFNGLBINDVERTEXARRAYOESPROC)sym("glBindVertexArrayOES"))(vao[0]);
	F(glBindBuffer)(GL_ARRAY_BUFFER, vbo[0]);
	F(glBindBuffer)(GL_ELEMENT_ARRAY_BUFFER, vbo[1]);
	F(glVertexAttribPointer)(0, 2, GL_FLOAT, GL_FALSE, sizeof *q, NULL);
	F(glVertexAttribPointer)(1, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof *q, (void *)8);
	F(glEnableVertexAttribArray)(0);
	F(glEnableVertexAttribArray)(1);
	F(glBindBuffer)(GL_ARRAY_BUFFER, 0);
	((PFNGLBINDVERTEXARRAYOESPROC)sym("glBindVertexArrayOES"))(0);
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 0, 4);
	shot("array object 0 as it was");
	((PFNGLBINDVERTEXARRAYOESPROC)sym("glBindVertexArrayOES"))(vao[0]);
	F(glDrawElements)(GL_TRIANGLES, 12, GL_UNSIGNED_SHORT, NULL);
	shot("array object 1");
	((PFNGLDELETEVERTEXARRAYSOESPROC)sym("glDeleteVertexArraysOES"))(2, vao);
	F(glGetIntegerv)(GL_ELEMENT_ARRAY_BUFFER_BINDING, iv);
	printf("index buffer after %d\n", iv[0]);

	/* pictures: small with odd rows, then past what goes at once */
	F(glGenTextures)(3, tex);
	F(glUniform1f)(loc[2], 1.f);
	F(glEnableVertexAttribArray)(2);
	F(glVertexAttribPointer)(2, 2, GL_SHORT, GL_FALSE, sizeof *q, q[0].t);
	F(glBindTexture)(GL_TEXTURE_2D, tex[0]);
	F(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	F(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	F(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	F(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	big = malloc(2048 * 1024 * 4 + 64);
	back = malloc(2048 * 1024 * 4);
	for (i = 0; i < 2048 * 1024 * 4; i++) big[i] = (unsigned char)((i * 7) ^ (i >> 11));
	F(glTexImage2D)(GL_TEXTURE_2D, 0, GL_RGB, 5, 3, 0, GL_RGB, GL_UNSIGNED_BYTE, big);
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 0, 4);
	shot("5x3 RGB, rows of 16");
	F(glPixelStorei)(GL_UNPACK_ALIGNMENT, 1);
	F(glTexImage2D)(GL_TEXTURE_2D, 0, GL_RGB, 5, 3, 0, GL_RGB, GL_UNSIGNED_BYTE, big);
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 0, 4);
	shot("5x3 RGB, rows of 15");
	F(glTexImage2D)(GL_TEXTURE_2D, 0, GL_RGBA, 7, 7, 0, GL_RGBA, GL_UNSIGNED_SHORT_4_4_4_4, big);
	F(glTexSubImage2D)(GL_TEXTURE_2D, 0, 2, 3, 3, 2, GL_RGBA, GL_UNSIGNED_SHORT_4_4_4_4, big + 1000);
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 0, 4);
	shot("7x7 4444 and a piece");
	F(glPixelStorei)(GL_UNPACK_ALIGNMENT, 4);
	F(glTexImage2D)(GL_TEXTURE_2D, 0, GL_RGBA, 2048, 1024, 0, GL_RGBA, GL_UNSIGNED_BYTE, big);
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 0, 4);
	shot("2048x1024, 8 MB");
	/* drawn to, and all of it read back */
	F(glGenFramebuffers)(1, &fb);
	F(glBindFramebuffer)(GL_FRAMEBUFFER, fb);
	F(glFramebufferTexture2D)(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[0], 0);
	F(glGenRenderbuffers)(1, &rb);
	F(glBindRenderbuffer)(GL_RENDERBUFFER, rb);
	F(glRenderbufferStorage)(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, 2048, 1024);
	F(glFramebufferRenderbuffer)(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb);
	F(glGetRenderbufferParameteriv)(GL_RENDERBUFFER, GL_RENDERBUFFER_WIDTH, iv);
	F(glGetFramebufferAttachmentParameteriv)(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, iv + 1);
	printf("status %x width %d holds it %d\n", F(glCheckFramebufferStatus)(GL_FRAMEBUFFER), iv[0], iv[1] == (GLint)tex[0]);
	memset(back, 0, 2048 * 1024 * 4);
	F(glReadPixels)(0, 0, 2048, 1024, GL_RGBA, GL_UNSIGNED_BYTE, back);
	printf("8 MB back the same %d\n", !memcmp(big, back, 2048 * 1024 * 4));
	F(glBindFramebuffer)(GL_FRAMEBUFFER, 0);
	F(glDeleteFramebuffers)(1, &fb);
	/* more than the ring holds, a frame at a time */
	F(glBindTexture)(GL_TEXTURE_2D, tex[1]);
	F(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	F(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	for (i = 0; i < 300; i++) {
		F(glTexImage2D)(GL_TEXTURE_2D, 0, GL_RGBA, 100 + i, 97, 0, GL_RGBA, GL_UNSIGNED_BYTE, big + i * 16);
		F(glDrawArrays)(GL_TRIANGLE_STRIP, 0, 4);
		for (j = 0; j < 50; j++) F(glUniform1f)(loc[2], (float)j / 50);
		F(eglSwapBuffers)(dpy, surf);
	}
	F(glUniform1f)(loc[2], 1.f);
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 0, 4);
	shot("after 300 frames of pictures");
	/* a second thread's picture, seen by this one once it is done */
	F(glBindTexture)(GL_TEXTURE_2D, tex[2]);
	F(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	F(glTexParameteri)(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	F(glTexImage2D)(GL_TEXTURE_2D, 0, GL_RGBA, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, big);
	F(glFinish)();
	pthread_create(&t, NULL, other, &tex[2]);
	pthread_join(t, NULL);
	F(glBindTexture)(GL_TEXTURE_2D, tex[2]);
	F(glDrawArrays)(GL_TRIANGLE_STRIP, 0, 4);
	shot("another thread's picture");

	{
		EGLContext c = F(eglCreateContext)(dpy, cfg, ctx, v2);

		sem_init(&up, 0, 0);
		sem_init(&gone, 0, 0);
		pthread_create(&t, NULL, holds, &c);
		sem_wait(&up);
		printf("destroyed while current %d\n", F(eglDestroyContext)(dpy, c));
		sem_post(&gone);
		pthread_join(t, NULL);
	}

	/* what GL says */
	F(glGetIntegerv)(GL_VIEWPORT, iv);
	F(glGetIntegerv)(GL_ACTIVE_TEXTURE, iv + 4);
	printf("viewport %d %d %d %d active %x\n", iv[0], iv[1], iv[2], iv[3], iv[4]);
	F(glGetFloatv)(GL_COLOR_CLEAR_VALUE, f);
	printf("clear colour %g %g %g %g\n", f[0], f[1], f[2], f[3]);
	{
		GLboolean b[4] = { 9, 9, 9, 9 };

		F(glColorMask)(1, 0, 1, 0);
		F(glGetBooleanv)(GL_COLOR_WRITEMASK, b);
		printf("mask %d %d %d %d", b[0], b[1], b[2], b[3]);
		F(glColorMask)(1, 1, 1, 1);
		F(glGetBooleanv)(GL_DEPTH_TEST, b);
		printf(" depth test %d then %d\n", b[0], b[1]);
	}
	F(glGetShaderPrecisionFormat)(GL_FRAGMENT_SHADER, GL_HIGH_FLOAT, iv, iv + 2);
	printf("precision %d %d %d\n", iv[0], iv[1], iv[2]);
	F(glGetTexParameteriv)(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, iv);
	printf("filter %x texture %d not %d\n", iv[0], F(glIsTexture)(tex[1]), F(glIsTexture)(999));
	F(glEnable)(0x1234);
	F(glBindTexture)(0x1234, 1);
	v = (GLint)F(glGetError)();
	printf("wrong calls: %x then %x\n", v, F(glGetError)());
	F(glTexImage2D)(GL_TEXTURE_2D, 0, GL_RGBA, -1, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, big);
	F(glDrawArrays)(GL_TRIANGLES, 0, -5);
	printf("wrong sizes: %x\n", F(glGetError)());
	F(glGenTextures)(-1, tex);
	F(glDeleteBuffers)(-3, vbo);
	printf("wrong counts: %x\n", F(glGetError)());
	F(glDeleteBuffers)(2, vbo);
	F(glDeleteTextures)(3, tex);
	F(glDeleteProgram)(prog);
	shot("at the end");
	F(eglMakeCurrent)(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	printf("destroyed %d %d\n", F(eglDestroyContext)(dpy, ctx), F(eglDestroySurface)(dpy, surf));
	return 0;
}

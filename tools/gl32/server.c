/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: the 64-bit side of gl32 (gl32.h): started by a 32-bit port's first
 * EGL or GL call (client.c), it makes each call the port makes on the Brick's
 * own driver, and ends with the port. A thread for each of the port's.
 *
 * GL32_TEST, for tools/gl32/check.sh: any EGL that needs no screen, its frames
 * kept as pictures. */
#define _GNU_SOURCE
#include "gl32.h"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>
#include <GLES2/gl2ext.h>
#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/socket.h>

#include "server_gen.h"

/* ---- the driver ---------------------------------------------------------- */

#define GL_REST(X) \
	X(BindVertexArrayOES, void, (GLuint)) X(DeleteVertexArraysOES, void, (GLsizei, const GLuint *)) \
	X(BindBuffer, void, (GLenum, GLuint)) X(BufferData, void, (GLenum, GLsizeiptr, const void *, GLenum)) \
	X(BufferSubData, void, (GLenum, GLintptr, GLsizeiptr, const void *)) X(DeleteBuffers, void, (GLsizei, const GLuint *)) \
	X(DisableVertexAttribArray, void, (GLuint)) X(EnableVertexAttribArray, void, (GLuint)) \
	X(DrawArrays, void, (GLenum, GLint, GLsizei)) X(DrawElements, void, (GLenum, GLsizei, GLenum, const void *)) \
	X(Flush, void, (void)) X(GetError, GLenum, (void)) X(GetString, const GLubyte *, (GLenum)) \
	X(GetActiveAttrib, void, (GLuint, GLuint, GLsizei, GLsizei *, GLint *, GLenum *, GLchar *)) \
	X(GetActiveUniform, void, (GLuint, GLuint, GLsizei, GLsizei *, GLint *, GLenum *, GLchar *)) \
	X(GetAttachedShaders, void, (GLuint, GLsizei, GLsizei *, GLuint *)) \
	X(GetProgramInfoLog, void, (GLuint, GLsizei, GLsizei *, GLchar *)) X(GetShaderInfoLog, void, (GLuint, GLsizei, GLsizei *, GLchar *)) \
	X(GetShaderSource, void, (GLuint, GLsizei, GLsizei *, GLchar *)) \
	X(GetBooleanv, void, (GLenum, GLboolean *)) X(GetFloatv, void, (GLenum, GLfloat *)) X(GetIntegerv, void, (GLenum, GLint *)) \
	X(GetBufferParameteriv, void, (GLenum, GLenum, GLint *)) \
	X(GetFramebufferAttachmentParameteriv, void, (GLenum, GLenum, GLenum, GLint *)) \
	X(GetProgramiv, void, (GLuint, GLenum, GLint *)) X(GetShaderiv, void, (GLuint, GLenum, GLint *)) \
	X(GetRenderbufferParameteriv, void, (GLenum, GLenum, GLint *)) \
	X(GetTexParameterfv, void, (GLenum, GLenum, GLfloat *)) X(GetTexParameteriv, void, (GLenum, GLenum, GLint *)) \
	X(GetUniformfv, void, (GLuint, GLint, GLfloat *)) X(GetUniformiv, void, (GLuint, GLint, GLint *)) \
	X(GetVertexAttribfv, void, (GLuint, GLenum, GLfloat *)) X(GetVertexAttribiv, void, (GLuint, GLenum, GLint *)) \
	X(GetShaderPrecisionFormat, void, (GLenum, GLenum, GLint *, GLint *)) \
	X(PixelStorei, void, (GLenum, GLint)) X(ReadPixels, void, (GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *)) \
	X(ShaderBinary, void, (GLsizei, const GLuint *, GLenum, const void *, GLsizei)) \
	X(ShaderSource, void, (GLuint, GLsizei, const GLchar *const *, const GLint *)) \
	X(TexImage2D, void, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *)) \
	X(TexSubImage2D, void, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *)) \
	X(VertexAttribPointer, void, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void *))

#define X(n, r, a) r (*n) a;
static struct { GL_SIMPLE(X) GL_REST(X) } G;
#undef X

#define EGL_ALL(X) X(GetDisplay) X(Initialize) X(ChooseConfig) X(GetConfigAttrib) X(CreateContext) X(DestroyContext) \
	X(CreateWindowSurface) X(CreatePbufferSurface) X(DestroySurface) X(MakeCurrent) X(SwapBuffers) X(SwapInterval) \
	X(QueryString) X(QuerySurface) X(QueryContext) X(SurfaceAttrib) X(GetError) X(BindAPI) X(GetProcAddress)
#define X(n) __typeof__(egl##n) *n;
static struct { EGL_ALL(X) } E;
#undef X

static void noop(void) { }

static bool driver(void)
{
	void *e = dlopen("libEGL.so.1", RTLD_NOW | RTLD_GLOBAL), *g = dlopen("libGLESv2.so.2", RTLD_NOW | RTLD_GLOBAL);
	const char *miss = NULL;

	if (!e || !g) { fprintf(stderr, "chaos-gl32: %s\n", dlerror()); return false; }
#define X(n) if (!(*(void **)&E.n = dlsym(e, "egl" #n))) miss = "egl" #n;
	EGL_ALL(X)
#undef X
#define X(n, r, a) if (!(*(void **)&G.n = dlsym(g, "gl" #n)) && !(*(void **)&G.n = (void *)E.GetProcAddress("gl" #n))) \
	*(void **)&G.n = (void *)noop;
	if (!miss) { GL_SIMPLE(X) GL_REST(X) }
#undef X
	if (miss) fprintf(stderr, "chaos-gl32: the driver has no %s\n", miss);
	return !miss;
}

/* ---- the port's displays, configs, contexts and surfaces, as numbers ------ */

#define STREAMS 8
struct sctx { EGLContext egl; GLuint vb[STREAMS], ib[STREAMS]; int at; GLuint array; int threads; bool gone; };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static EGLDisplay dpy;
static void *things[4096];      /* from 1 */
static int nthings = 1;

static uint32_t number(void *p)
{
	int i;

	if (!p) return 0;
	pthread_mutex_lock(&lock);
	for (i = 1; i < nthings && things[i] != p; i++) { }
	if (i == nthings) {
		/* one let go before, else a new one */
		for (i = 1; i < nthings && things[i]; i++) { }
		if (i == 4096) i = 0;
		else { things[i] = p; if (i == nthings) nthings++; }
	}
	pthread_mutex_unlock(&lock);
	return (uint32_t)i;
}
static void *thing(uint32_t n) { return n && n < 4096 ? things[n] : NULL; }
static void drop(uint32_t n) { if (n && n < 4096) things[n] = NULL; }

/* ---- a channel ----------------------------------------------------------- */

struct chan {
	struct shared *s;
	uint32_t pos;
	unsigned char *stage, *big;     /* a payload past the ring's piece; an answer past reply[] */
	uint32_t staged, bign;
	bool out_big;
	struct sctx *ctx;
	uint32_t drawing;               /* the surface, for GL32_TEST */
};
static struct sctx nocontext;

static void *reply(struct chan *c, uint32_t n)
{
	if (n > 0x20000000u) n = 0;
	c->s->ret2 = n;
	c->out_big = n > REPLY;
	if (!c->out_big) return c->s->reply;
	if (c->bign < n) {
		free(c->big);
		c->big = calloc(1, n);
		c->bign = c->big ? n : 0;
		if (!c->big) { c->s->ret2 = 0; c->out_big = false; return c->s->reply; }
	}
	return c->big;
}

static void answer(struct chan *c)
{
	if (c->out_big) { memcpy(c->s->reply, c->big, REPLY); c->out_big = false; }
	store(&c->s->answers, c->s->answers + 1);
	if (load(&c->s->client_waits)) futex_wake(&c->s->answers);
}

/* How many words a glGet...v wrote: it is asked twice, over two patterns, and
 * what is the same after both was written. So no table of what each name has
 * is needed, and a driver's own names work too. */
static void getv(struct chan *c, const uint32_t *w)
{
	static __thread uint32_t a[1024], b[1024];
	uint32_t *v[2] = { a, b };
	int k, i, n = 0;

	memset(a, 0x5a, sizeof a);
	memset(b, 0xa5, sizeof b);
	for (k = 0; k < 2; k++) {
		GLint *iv = (GLint *)v[k];
		GLfloat *fv = (GLfloat *)v[k];

		switch (w[0]) {
		case OP_GetBooleanv: case OP_GetIntegerv: G.GetIntegerv(w[1], iv); break;
		case OP_GetFloatv: G.GetFloatv(w[1], fv); break;
		case OP_GetBufferParameteriv: G.GetBufferParameteriv(w[1], w[2], iv); break;
		case OP_GetFramebufferAttachmentParameteriv: G.GetFramebufferAttachmentParameteriv(w[1], w[2], w[3], iv); break;
		case OP_GetProgramiv: G.GetProgramiv(w[1], w[2], iv); break;
		case OP_GetShaderiv: G.GetShaderiv(w[1], w[2], iv); break;
		case OP_GetRenderbufferParameteriv: G.GetRenderbufferParameteriv(w[1], w[2], iv); break;
		case OP_GetTexParameterfv: G.GetTexParameterfv(w[1], w[2], fv); break;
		case OP_GetTexParameteriv: G.GetTexParameteriv(w[1], w[2], iv); break;
		case OP_GetUniformfv: G.GetUniformfv(w[1], (GLint)w[2], fv); break;
		case OP_GetUniformiv: G.GetUniformiv(w[1], (GLint)w[2], iv); break;
		case OP_GetVertexAttribfv: G.GetVertexAttribfv(w[1], w[2], fv); break;
		case OP_GetVertexAttribiv: G.GetVertexAttribiv(w[1], w[2], iv); break;
		case OP_GetShaderPrecisionFormat: G.GetShaderPrecisionFormat(w[1], w[2], iv, iv + 2); break;
		default: break;
		}
	}
	for (i = 0; i < 1024; i++) if (a[i] == b[i]) n = i + 1;
	/* GLES 2 is what the port has, whatever the driver could do */
	if (w[0] == OP_GetIntegerv && n == 1) {
		if (w[1] == 0x821B) a[0] = 2;           /* GL_MAJOR_VERSION */
		if (w[1] == 0x821C) a[0] = 0;
	}
	memcpy(reply(c, (uint32_t)n * 4), a, (size_t)n * 4);
	answer(c);
}

/* What the driver can do that needs no call this doesn't pass on: others are
 * left out, or a port would look for theirs */
static const char *const EXT[] = {
	"GL_OES_rgb8_rgba8", "GL_OES_depth24", "GL_OES_depth32", "GL_OES_packed_depth_stencil", "GL_OES_stencil8",
	"GL_OES_texture_npot", "GL_IMG_texture_npot", "GL_OES_element_index_uint", "GL_OES_standard_derivatives",
	"GL_OES_compressed_ETC1_RGB8_texture", "GL_IMG_texture_compression_pvrtc", "GL_IMG_texture_compression_pvrtc2",
	"GL_KHR_texture_compression_astc_ldr", "GL_EXT_texture_compression_s3tc", "GL_EXT_texture_compression_dxt1",
	"GL_OES_texture_float", "GL_OES_texture_float_linear", "GL_OES_texture_half_float", "GL_OES_texture_half_float_linear",
	"GL_EXT_color_buffer_half_float", "GL_EXT_color_buffer_float", "GL_OES_depth_texture", "GL_OES_vertex_half_float",
	"GL_OES_required_internalformat", "GL_OES_fragment_precision_high", "GL_EXT_blend_minmax", "GL_OES_vertex_array_object",
	"GL_EXT_discard_framebuffer", "GL_EXT_read_format_bgra", "GL_EXT_texture_format_BGRA8888",
	"GL_APPLE_texture_format_BGRA8888", "GL_IMG_texture_format_BGRA8888", "GL_IMG_read_format", "GL_EXT_shader_texture_lod",
	"GL_EXT_frag_depth", "GL_EXT_sRGB", "GL_EXT_texture_filter_anisotropic", "GL_EXT_texture_rg",
	"GL_EXT_unpack_subimage", "GL_EXT_shader_framebuffer_fetch", "GL_EXT_texture_type_2_10_10_10_REV",
	"GL_OES_surfaceless_context", "GL_APPLE_texture_max_level",
};

static void get_string(struct chan *c, GLenum name)
{
	const char *s = (const char *)G.GetString(name);
	char *out;
	size_t i, n = 0;

	c->s->ret = s != NULL;
	c->s->ret2 = 0;
	if (s && name == GL_EXTENSIONS) {
		out = reply(c, REPLY - 8);
		for (i = 0; i < sizeof EXT / sizeof EXT[0]; i++) {
			size_t l = strlen(EXT[i]);
			const char *p = s;

			while ((p = strstr(p, EXT[i])) && p[l] && p[l] != ' ') p += l;
			if (p) { memcpy(out + n, EXT[i], l); n += l; out[n++] = ' '; }
		}
		c->s->ret2 = (uint32_t)(n ? n - 1 : 0);
	} else if (s) {
		out = reply(c, REPLY - 8);
		n = (size_t)snprintf(out, 1024, name == GL_VERSION ? "OpenGL ES 2.0 (%s)" : "%s", s);
		c->s->ret2 = (uint32_t)(n < 1024 ? n : 1023);
	}
	answer(c);
}

static void text(struct chan *c, unsigned op, GLuint o, GLsizei max)
{
	GLsizei n = 0;
	char *s;

	if (max > (GLsizei)REPLY - 8 || max < 0) max = (GLsizei)REPLY - 8;
	s = reply(c, REPLY - 8);
	s[0] = '\0';
	if (op == OP_GetProgramInfoLog) G.GetProgramInfoLog(o, max, &n, s);
	else if (op == OP_GetShaderInfoLog) G.GetShaderInfoLog(o, max, &n, s);
	else G.GetShaderSource(o, max, &n, s);
	c->s->ret2 = n > 0 ? (uint32_t)n : 0;
	answer(c);
}

static void active(struct chan *c, unsigned op, GLuint o, GLuint i)
{
	GLsizei n = -1;
	GLint size = 0;
	GLenum type = 0;
	char *s = reply(c, REPLY - 8);

	(op == OP_GetActiveAttrib ? G.GetActiveAttrib : G.GetActiveUniform)(o, i, 4096, &n, &size, &type, s + 8);
	if (n >= 0) { memcpy(s, &size, 4); memcpy(s + 4, &type, 4); }
	c->s->ret2 = n >= 0 ? (uint32_t)n + 8 : 0;
	answer(c);
}

/* The port's own vertices and indices for the draw that follows, in buffers
 * of this context's, a few in turn so none is one the GPU still reads */
static void stream(struct chan *c, const unsigned char *p)
{
	const struct stream_head *h = (const struct stream_head *)(const void *)p;
	struct sctx *x = c->ctx;
	uint32_t i;

	if (!x->vb[0]) { G.GenBuffers(STREAMS, x->vb); G.GenBuffers(STREAMS, x->ib); }
	x->at = (x->at + 1) % STREAMS;
	if (h->n) {
		G.BindBuffer(GL_ARRAY_BUFFER, x->vb[x->at]);
		G.BufferData(GL_ARRAY_BUFFER, (GLsizeiptr)h->ix, p, GL_STREAM_DRAW);
		for (i = 0; i < h->n; i++)
			G.VertexAttribPointer(h->a[i].index, (GLint)h->a[i].size, h->a[i].type, (GLboolean)h->a[i].norm,
			                      (GLsizei)h->a[i].stride, (const void *)(uintptr_t)h->a[i].offset);
		G.BindBuffer(GL_ARRAY_BUFFER, x->array);
	}
	if (h->ixbytes) {
		G.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, x->ib[x->at]);
		G.BufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)h->ixbytes, p + h->ix, GL_STREAM_DRAW);
		G.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, h->element);
	}
}

/* ---- EGL ----------------------------------------------------------------- */

#ifdef GL32_TEST
static EGLDisplay test_display(void)
{
	PFNEGLGETPLATFORMDISPLAYEXTPROC f = (PFNEGLGETPLATFORMDISPLAYEXTPROC)E.GetProcAddress("eglGetPlatformDisplayEXT");

	return f ? f(0x31DD, EGL_DEFAULT_DISPLAY, NULL) : EGL_NO_DISPLAY;       /* Mesa's surfaceless */
}

/* GL32_SHOT=DIR,EVERY: every so many frames, one as DIR/N.ppm. The last
 * number and how many calls it took, always, in DIR/count */
static void test_frame(struct chan *c, uint32_t surface)
{
	static int n;
	static uint64_t calls0;
	extern uint64_t calls, asks;
	const char *e = getenv("GL32_SHOT");
	char dir[512], path[600];
	int every = 60, w = 0, h = 0, y;
	unsigned char *px;
	GLint fb;
	FILE *f;

	n++;
	if (!e || sscanf(e, "%511[^,],%d", dir, &every) < 1) return;
	snprintf(path, sizeof path, "%s/count", dir);
	if ((f = fopen(path, "w"))) { fprintf(f, "%d frames, %.0f calls a frame lately, %.1f asked\n", n, (double)(calls - calls0) / n, (double)asks / n); fclose(f); }
	if (n % every) return;
	E.QuerySurface(dpy, thing(surface), EGL_WIDTH, &w);
	E.QuerySurface(dpy, thing(surface), EGL_HEIGHT, &h);
	if (!(px = malloc((size_t)w * (size_t)h * 4))) return;
	G.GetIntegerv(GL_FRAMEBUFFER_BINDING, &fb);
	G.BindFramebuffer(GL_FRAMEBUFFER, 0);
	G.ReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
	G.BindFramebuffer(GL_FRAMEBUFFER, (GLuint)fb);
	snprintf(path, sizeof path, "%s/%06d.ppm", dir, n);
	if ((f = fopen(path, "wb"))) {
		fprintf(f, "P6 %d %d 255\n", w, h);
		for (y = h - 1; y >= 0; y--) { int x; for (x = 0; x < w; x++) fwrite(px + (y * w + x) * 4, 1, 3, f); }
		fclose(f);
	}
	free(px);
	(void)c;
}
uint64_t calls, asks;
#endif

/* The context this thread draws in; the one before is freed if it was
 * destroyed meanwhile and this was the last thread with it */
static void now_on(struct chan *c, struct sctx *x)
{
	struct sctx *was = c->ctx;

	if (was == x) return;
	pthread_mutex_lock(&lock);
	x->threads++;
	c->ctx = x;
	if (was == &nocontext || --was->threads || !was->gone) was = NULL;
	pthread_mutex_unlock(&lock);
	free(was);
}

static void egl(struct chan *c, const uint32_t *w, const EGLint *list)
{
	EGLint err = EGL_SUCCESS, *v;
	uint32_t r = 0;

	c->s->ret2 = 0;
	switch (w[0]) {
	case E_GETDISPLAY:
		pthread_mutex_lock(&lock);
#ifdef GL32_TEST
		if (!dpy) dpy = test_display();
#else
		if (!dpy) dpy = E.GetDisplay(EGL_DEFAULT_DISPLAY);
#endif
		pthread_mutex_unlock(&lock);
		r = dpy != EGL_NO_DISPLAY;
		break;
	case E_INITIALIZE:
		v = reply(c, 8);
		r = E.Initialize(dpy, &v[0], &v[1]);
		E.BindAPI(EGL_OPENGL_ES_API);
		break;
	case E_CHOOSE: {
		EGLint l[256], n = 0, i;
		EGLConfig k[1024];
		uint32_t *out;

		for (i = 0; list && i < 250 && list[i] != EGL_NONE; i += 2) {
			l[i] = list[i];
			l[i + 1] = list[i + 1];
			/* ES 3 isn't passed on; a config for ES 2 alone is asked for */
			if (l[i] == EGL_RENDERABLE_TYPE || l[i] == EGL_CONFORMANT) l[i + 1] &= ~EGL_OPENGL_ES3_BIT_KHR;
#ifdef GL32_TEST
			if (l[i] == EGL_SURFACE_TYPE) l[i + 1] = EGL_PBUFFER_BIT;
#endif
		}
#ifdef GL32_TEST
		l[i++] = EGL_SURFACE_TYPE;
		l[i++] = EGL_PBUFFER_BIT;
#endif
		l[i] = EGL_NONE;
		r = E.ChooseConfig(dpy, l, k, 1024, &n);
		if (!r) break;
		out = reply(c, (uint32_t)n * 4);
		for (i = 0; i < n; i++) out[i] = number(k[i]);
		break;
	}
	case E_ATTRIB:
		v = reply(c, 4);
		r = E.GetConfigAttrib(dpy, thing(w[2]), (EGLint)w[3], v);
		if (r && ((EGLint)w[3] == EGL_RENDERABLE_TYPE || (EGLint)w[3] == EGL_CONFORMANT)) *v &= EGL_OPENGL_ES_BIT | EGL_OPENGL_ES2_BIT;
		if (!r) c->s->ret2 = 0;
		break;
	case E_CONTEXT: {
		const EGLint es2[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
		struct sctx *share = thing(w[3]), *x;
		EGLint ver = 1;
		int i;

		for (i = 0; list && list[i] != EGL_NONE; i += 2) if (list[i] == EGL_CONTEXT_CLIENT_VERSION) ver = list[i + 1];
		if (ver != 2) {
			fprintf(stderr, "chaos-gl32: a context for OpenGL ES %d: 32-bit ports have ES 2 alone\n", ver);
			err = EGL_BAD_MATCH;
			goto done;
		}
		if (!(x = calloc(1, sizeof *x))) { err = EGL_BAD_ALLOC; goto done; }
		x->egl = E.CreateContext(dpy, thing(w[2]), share ? share->egl : EGL_NO_CONTEXT, es2);
		if (x->egl == EGL_NO_CONTEXT) { free(x); break; }
		r = number(x);
		break;
	}
	case E_NOCONTEXT: {
		struct sctx *x = thing(w[2]);

		if (!x) { err = EGL_BAD_CONTEXT; goto done; }
		r = E.DestroyContext(dpy, x->egl);
		/* current on any thread, it lives until it isn't, as EGL has it */
		if (r) {
			pthread_mutex_lock(&lock);
			drop(w[2]);
			x->gone = true;
			if (x->threads) x = NULL;
			pthread_mutex_unlock(&lock);
			free(x);
		}
		break;
	}
	case E_WINDOW: {
#ifdef GL32_TEST
		const EGLint size[] = { EGL_WIDTH, 1024, EGL_HEIGHT, 768, EGL_NONE };

		r = number(E.CreatePbufferSurface(dpy, thing(w[2]), size));
#else
		/* the whole screen: native window 0, as ChaOS's SDL makes its own */
		r = number(E.CreateWindowSurface(dpy, thing(w[2]), (EGLNativeWindowType)0, list));
#endif
		break;
	}
	case E_PBUFFER: r = number(E.CreatePbufferSurface(dpy, thing(w[2]), list)); break;
	case E_NOSURFACE:
		r = E.DestroySurface(dpy, thing(w[2]));
		if (r) drop(w[2]);
		break;
	case E_CURRENT: {
		struct sctx *x = thing(w[3]);

		r = E.MakeCurrent(dpy, thing(w[1]), thing(w[2]), x ? x->egl : EGL_NO_CONTEXT);
		if (r) {
			static bool told;

			now_on(c, x ? x : &nocontext);
			if (x && !told) {
				told = true;
				fprintf(stderr, "chaos-gl32: a 32-bit port, drawing with the %s\n", (const char *)G.GetString(GL_RENDERER));
			}
		}
		break;
	}
	case E_INTERVAL: r = E.SwapInterval(dpy, (EGLint)w[2]); break;
	case E_STRING: {
		const char *s = E.QueryString(dpy, (EGLint)w[2]);

		if (s) { size_t n = strlen(s); if (n > 4000) n = 4000; memcpy(reply(c, (uint32_t)n), s, n); r = 1; }
		break;
	}
	case E_QSURFACE: v = reply(c, 4); r = E.QuerySurface(dpy, thing(w[2]), (EGLint)w[3], v); if (!r) c->s->ret2 = 0; break;
	case E_QCONTEXT: {
		struct sctx *x = thing(w[2]);

		v = reply(c, 4);
		r = x && E.QueryContext(dpy, x->egl, (EGLint)w[3], v);
		if (!r) c->s->ret2 = 0;
		break;
	}
	case E_SURFATTR: r = list && E.SurfaceAttrib(dpy, thing(w[2]), list[0], list[1]); break;
	default: err = EGL_BAD_PARAMETER; goto done;
	}
	err = E.GetError();
done:
	c->s->ret = r;
	memcpy(c->s->reply + REPLY - 4, &err, 4);
	answer(c);
}

/* ---- a thread's work ----------------------------------------------------- */

static void one(struct chan *c, const struct call *q)
{
	const uint32_t *w = (const uint32_t *)(q + 1);
	const unsigned char *p = q->flags & CALL_NULL ? NULL : q->flags & CALL_STAGED ? c->stage
	                       : (const unsigned char *)q + UP8(sizeof *q + q->words * 4u);

	switch (q->op) {
	GL_DISPATCH
	case OP_PAD: break;
	case OP_STAGE:
		if (w[0] == 0 && c->staged < w[1]) {
			free(c->stage);
			c->stage = malloc(w[1]);
			c->staged = c->stage ? w[1] : 0;
		}
		if (c->stage && w[0] + q->bytes <= c->staged) memcpy(c->stage + w[0], p, q->bytes);
		break;
	case OP_FETCH:
		if (c->big && w[0] + w[1] <= c->bign && w[1] <= REPLY) memcpy(c->s->reply, c->big + w[0], w[1]);
		answer(c);
		break;
	case OP_EGL: egl(c, w, (const EGLint *)(const void *)p); break;
	case OP_SWAP: {
		static bool shown;
		EGLBoolean ok;

#ifdef GL32_TEST
		test_frame(c, w[0]);
#endif
		ok = E.SwapBuffers(dpy, thing(w[0]));
		if (!shown) { shown = true; fprintf(stderr, "chaos-gl32: %s\n", ok ? "first frame shown" : "a frame couldn't be shown"); }
		store(&c->s->frames, c->s->frames + 1);
		if (load(&c->s->client_waits)) futex_wake(&c->s->frames);
		break;
	}
	case OP_GETV: getv(c, w); break;
	case OP_STREAM: stream(c, p); break;
	case OP_BindBuffer:
		if (w[0] == GL_ARRAY_BUFFER) c->ctx->array = w[1];
		G.BindBuffer(w[0], w[1]);
		break;
	case OP_BindVertexArrayOES: G.BindVertexArrayOES(w[0]); break;
	case OP_DeleteVertexArraysOES: G.DeleteVertexArraysOES((GLsizei)w[0], (const GLuint *)(const void *)p); break;
	case OP_BufferData: G.BufferData(w[0], (GLint)w[1], p, w[2]); break;
	case OP_BufferSubData: G.BufferSubData(w[0], (GLint)w[1], (GLint)w[2], p); break;
	case OP_DeleteBuffers: {
		const GLuint *n = (const GLuint *)(const void *)p;
		uint32_t i;

		G.DeleteBuffers((GLsizei)w[0], n);
		for (i = 0; n && i < q->bytes / 4; i++) if (c->ctx->array == n[i]) c->ctx->array = 0;
		break;
	}
	case OP_EnableVertexAttribArray: G.EnableVertexAttribArray(w[0]); break;
	case OP_DisableVertexAttribArray: G.DisableVertexAttribArray(w[0]); break;
	case OP_VertexAttribPointer:
		G.VertexAttribPointer(w[0], (GLint)w[1], w[2], (GLboolean)w[3], (GLsizei)w[4], (const void *)(uintptr_t)w[5]);
		break;
	case OP_DrawArrays: G.DrawArrays(w[0], (GLint)w[1], (GLsizei)w[2]); break;
	case OP_DrawElements:
		if (w[4]) G.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, c->ctx->ib[c->ctx->at]);
		G.DrawElements(w[0], (GLsizei)w[1], w[2], w[4] ? NULL : (const void *)(uintptr_t)w[3]);
		if (w[4]) G.BindBuffer(GL_ELEMENT_ARRAY_BUFFER, w[5]);
		break;
	case OP_Flush:
		if (w[0]) { G.Finish(); answer(c); }
		else G.Flush();
		break;
	case OP_GetError: c->s->ret = G.GetError(); answer(c); break;
	case OP_GetString: get_string(c, w[0]); break;
	case OP_GetActiveAttrib: case OP_GetActiveUniform: active(c, q->op, w[0], w[1]); break;
	case OP_GetProgramInfoLog: case OP_GetShaderInfoLog: case OP_GetShaderSource: text(c, q->op, w[0], (GLsizei)w[1]); break;
	case OP_GetAttachedShaders: {
		GLsizei n = 0;

		G.GetAttachedShaders(w[0], 64, &n, reply(c, 256));
		c->s->ret2 = n > 0 ? (uint32_t)n * 4 : 0;
		answer(c);
		break;
	}
	case OP_PixelStorei: G.PixelStorei(w[0], (GLint)w[1]); break;
	case OP_ReadPixels: {
		void *out = reply(c, w[6]);

		/* none for a format not known here: its size isn't either */
		if (w[6] && c->s->ret2 == w[6]) G.ReadPixels((GLint)w[0], (GLint)w[1], (GLsizei)w[2], (GLsizei)w[3], w[4], w[5], out);
		answer(c);
		break;
	}
	case OP_ShaderSource: {
		const GLchar *s = (const GLchar *)p;

		if (s) G.ShaderSource(w[0], 1, &s, NULL);
		break;
	}
	case OP_ShaderBinary: { GLuint none = 0; G.ShaderBinary(0, &none, 0, &none, 0); break; }
	case OP_TexImage2D:
		G.TexImage2D(w[0], (GLint)w[1], (GLint)w[2], (GLsizei)w[3], (GLsizei)w[4], (GLint)w[5], w[6], w[7], p);
		break;
	case OP_TexSubImage2D:
		if (p) G.TexSubImage2D(w[0], (GLint)w[1], (GLint)w[2], (GLint)w[3], (GLsizei)w[4], (GLsizei)w[5], w[6], w[7], p);
		break;
	default: fprintf(stderr, "chaos-gl32: call %u isn't one\n", q->op); break;
	}
}

static void *work(void *arg)
{
	struct chan *c = arg;
	struct shared *s = c->s;
	uint32_t head, spin = 0, n = 0;

	prctl(PR_SET_NAME, "gl32-draw");
	E.BindAPI(EGL_OPENGL_ES_API);
	for (;;) {
		head = load(&s->head);
		if (head == c->pos) {
			if (load(&s->closed)) break;
			/* a moment's look: the port is usually about to say more,
			 * and a sleep and a waking take longer. Not for long: it is
			 * a battery. */
			if (spin++ < 2000) { PAUSE(); continue; }
			store(&s->server_waits, 1);
			if (load(&s->head) == head && !load(&s->closed)) futex_wait(&s->head, head, 5000);
			store(&s->server_waits, 0);
			continue;
		}
		spin = 0;
		while (c->pos != head) {
			const struct call *q = (const struct call *)(s->ring + (c->pos & (RING - 1)));
#ifdef GL32_TEST
			uint32_t a = s->answers;
#endif

			one(c, q);
#ifdef GL32_TEST
			__atomic_add_fetch(&calls, 1, __ATOMIC_RELAXED);
			__atomic_add_fetch(&asks, s->answers != a, __ATOMIC_RELAXED);
#endif
			c->pos += q->size;
			if (++n % 16 == 0 || c->pos == head) {
				store(&s->tail, c->pos);
				if (load(&s->client_waits)) futex_wake(&s->tail);
			}
		}
	}
	E.MakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	now_on(c, &nocontext);
	munmap(s, sizeof *s);
	free(c->stage);
	free(c->big);
	free(c);
	return NULL;
}

int main(void)
{
	pid_t pid = fork();

	/* the port waits for the first of these; the one that works isn't its
	 * child, but is in its group, frozen and ended with it */
	if (pid != 0) return pid < 0;
	prctl(PR_SET_NAME, "chaos-gl32");
	/* Closing a port asks its whole group to end (SIGTERM), this included. A
	 * port that saves on the way out still has to draw and play while it does,
	 * so this ends when the port does, by its socket, and not before (the
	 * separate review, 2026-12-24). What outstays that is killed outright. */
	signal(SIGTERM, SIG_IGN);
	signal(SIGINT, SIG_IGN);
	signal(SIGHUP, SIG_IGN);
	if (!driver()) return 1;
	for (;;) {
		struct msghdr m = { 0 };
		uint32_t hello = 0;
		struct iovec io = { &hello, sizeof hello };
		union { struct cmsghdr h; char b[CMSG_SPACE(sizeof(int))]; } u;
		struct chan *c;
		pthread_t t;
		ssize_t r;
		int fd = -1;

		m.msg_iov = &io;
		m.msg_iovlen = 1;
		m.msg_control = u.b;
		m.msg_controllen = sizeof u.b;
		r = recvmsg(3, &m, MSG_CMSG_CLOEXEC);
		if (r < 0) continue;
		if (r == 0) _exit(0);           /* the port has ended */
		if (CMSG_FIRSTHDR(&m)) memcpy(&fd, CMSG_DATA(CMSG_FIRSTHDR(&m)), sizeof fd);
		if (hello != GL32_VERSION || fd < 0 || !(c = calloc(1, sizeof *c))) {
			fprintf(stderr, "chaos-gl32: not its own library's\n");
			_exit(1);
		}
		c->s = mmap(NULL, sizeof(struct shared), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
		close(fd);
		c->ctx = &nocontext;
		if (c->s == MAP_FAILED || pthread_create(&t, NULL, work, c) != 0) _exit(1);
		pthread_detach(t);
	}
}

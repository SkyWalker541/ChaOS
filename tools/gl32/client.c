/* SPDX-License-Identifier: GPL-3.0-or-later */
/* As an additional permission under section 7 of the GNU GPL version 3, you
 * may load or link this file with a game or other program under any license,
 * and share the result, without that program having to be under the GPL. This
 * file itself stays under the GPL. */
/* ChaOS: the 32-bit side of gl32 (gl32.h): EGL and OpenGL ES 2 for a 32-bit
 * port, each call passed to the 64-bit helper. */
#define _GNU_SOURCE
#include "gl32.h"

/* the types alone: the calls are defined here, pointers as plain memory */
#define GL_GLES_PROTOTYPES 0
#include <EGL/egl.h>
#include <GLES2/gl2.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/wait.h>

#ifndef GL32_SERVER
#define GL32_SERVER "/usr/lib/chaos-ports/gl32"
#endif

extern char **environ;

#undef GL_API
#define GL_API __attribute__((visibility("default")))
#define EXPORT __attribute__((visibility("default")))

/* ---- a context's state this side keeps ----------------------------------- */

#define ATTRS 16
struct attr { bool on; GLint size; GLenum type; GLboolean norm; GLsizei stride; const void *ptr; GLuint buffer; };

/* A vertex array object: its attributes, and its index buffer. Number 0 is
 * the context's own. */
struct va { struct attr at[ATTRS]; GLuint element, name; struct va *next; };

struct ctx {
	struct va va0, *va;             /* the one bound */
	GLuint array;                   /* the vertex buffer bound */
	GLint pack, unpack;             /* rows' alignment */
	GLint unpack_row, unpack_skip_rows, unpack_skip_pixels;
	uint32_t handle;
	bool quiet;                     /* nothing sent since glGetError said none */
	char *str[4];
	int threads;                    /* it is current on, and destroyed meanwhile */
	bool gone;
};

/* Buffers' contents (either kind: indices may be put in one while it is bound
 * for vertices, and drawn with after), kept for a draw whose vertices are the program's
 * own memory: how many of them it reads is in its indices. Shared by every
 * context, as the buffers are by contexts that share. */
struct ebuf { GLuint name; GLsizeiptr size; unsigned char *data; struct ebuf *next; };
static struct ebuf *ebufs[64];
static pthread_mutex_t elock = PTHREAD_MUTEX_INITIALIZER;

/* ---- the helper and this thread's channel -------------------------------- */

struct chan { struct shared *s; uint32_t pos, said, frames, dead; struct ctx *ctx; EGLint err; };

static __thread struct chan *mine;
static void now_on(struct chan *c, struct ctx *x);
static pthread_key_t gone;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int sock = -1;
static int nchan;
static struct ctx nocontext = { .va = &nocontext.va0, .pack = 4, .unpack = 4 };

static void lost(const char *why)
{
	fprintf(stderr, "chaos-gl32: %s: the port can't go on\n", why);
	_exit(1);
}

/* The helper gone (ended, or killed for memory): the program would wait for
 * ever on a black screen, so it ends instead */
static void alive(void)
{
	char b;
	ssize_t r = recv(sock, &b, 1, MSG_DONTWAIT | MSG_PEEK);

	if (r == 0 || (r < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR)) lost("its graphics helper ended");
}

static void say(struct chan *c)
{
	if (c->said == c->pos) return;
	c->said = c->pos;
	store(&c->s->head, c->pos);
	if (load(&c->s->server_waits)) futex_wake(&c->s->head);
}

static void chan_gone(void *p)
{
	struct chan *c = p;

	/* said and left: the helper's thread ends when it gets there, and takes
	 * this side's memory for its own until then */
	store(&c->s->closed, 1);
	c->said = c->pos - 1;
	say(c);
	futex_wake(&c->s->head);
	munmap(c->s, sizeof *c->s);
	now_on(c, &nocontext);
	free(c);
	mine = NULL;
	__atomic_sub_fetch(&nchan, 1, __ATOMIC_SEQ_CST);
}

static void start(void)
{
	int s[2], st;
	pid_t pid;
	posix_spawn_file_actions_t fa;
	const char *path = getenv("CHAOS_GL32_SERVER");
	char *argv[] = { (char *)(path ? path : GL32_SERVER), NULL }, **env, **e;
	size_t n = 0, k = 0;

	pthread_key_create(&gone, chan_gone);
	if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, s) != 0) lost("no socket");
	/* the environment less what is preloaded: 32-bit libraries, some of it,
	 * and none of it the helper's business */
	for (e = environ; *e; e++) n++;
	if (!(env = calloc(n + 1, sizeof *env))) lost("no memory");
	for (e = environ; *e; e++)
		if (strncmp(*e, "LD_PRELOAD=", 11) && strncmp(*e, "LD_LIBRARY_PATH=", 16)) env[k++] = *e;
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, s[1], 3);
	st = posix_spawn(&pid, argv[0], &fa, NULL, argv, env);
	posix_spawn_file_actions_destroy(&fa);
	free(env);
	close(s[1]);
	if (st != 0) { errno = st; perror(argv[0]); lost("its graphics helper wouldn't start"); }
	/* it goes on in a child of its own, so a program that waits for its
	 * children never meets one it didn't start */
	while (waitpid(pid, &st, 0) < 0 && errno == EINTR) { }
	sock = s[0];
}

static struct chan *chan_new(void)
{
	struct chan *c = calloc(1, sizeof *c);
	struct msghdr m = { 0 };
	struct iovec io;
	uint32_t hello = GL32_VERSION;
	union { struct cmsghdr h; char b[CMSG_SPACE(sizeof(int))]; } u;
	int fd;

	pthread_once(&once, start);
	fd = (int)syscall(SYS_memfd_create, "chaos-gl32", 1u);
	if (!c || fd < 0 || ftruncate(fd, sizeof(struct shared)) != 0) lost("no memory to share");
	c->s = mmap(NULL, sizeof(struct shared), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (c->s == MAP_FAILED) lost("no memory to share");
	memset(&u, 0, sizeof u);
	io.iov_base = &hello;
	io.iov_len = sizeof hello;
	m.msg_iov = &io;
	m.msg_iovlen = 1;
	m.msg_control = u.b;
	m.msg_controllen = sizeof u.b;
	u.h.cmsg_level = SOL_SOCKET;
	u.h.cmsg_type = SCM_RIGHTS;
	u.h.cmsg_len = CMSG_LEN(sizeof(int));
	memcpy(CMSG_DATA(&u.h), &fd, sizeof fd);
	pthread_mutex_lock(&lock);
	if (sendmsg(sock, &m, MSG_NOSIGNAL) < 0) lost("its graphics helper ended");
	pthread_mutex_unlock(&lock);
	close(fd);
	c->ctx = &nocontext;
	c->err = EGL_SUCCESS;
	pthread_setspecific(gone, c);
	__atomic_add_fetch(&nchan, 1, __ATOMIC_SEQ_CST);
	return mine = c;
}

static void ctx_free(struct ctx *x)
{
	int i;

	if (!x) return;
	while (x->va0.next) { struct va *v = x->va0.next; x->va0.next = v->next; free(v); }
	for (i = 0; i < 4; i++) free(x->str[i]);
	free(x);
}

/* The context this thread draws in; the one before is freed if it was
 * destroyed meanwhile and this was the last thread with it */
static void now_on(struct chan *c, struct ctx *x)
{
	struct ctx *was = c->ctx;

	if (was == x) return;
	pthread_mutex_lock(&lock);
	x->threads++;
	c->ctx = x;
	if (was == &nocontext || --was->threads || !was->gone) was = NULL;
	pthread_mutex_unlock(&lock);
	ctx_free(was);
}

static inline struct chan *chan_get(void) { return mine ? mine : chan_new(); }

/* Room for n bytes on end in the ring, at the position to write */
static unsigned char *room(struct chan *c, uint32_t n)
{
	uint32_t at = c->pos & (RING - 1), need = at + n > RING ? RING - at + n : n, tail, tries = 0;

	while (c->pos - (tail = load(&c->s->tail)) + need > RING) {
		say(c);
		if (tries++ < 200) { PAUSE(); continue; }
		store(&c->s->client_waits, 1);
		if (load(&c->s->tail) == tail) futex_wait(&c->s->tail, tail, 500);
		store(&c->s->client_waits, 0);
		alive();
	}
	if (at + n > RING) {
		struct call *p = (struct call *)(c->s->ring + at);

		p->op = OP_PAD;
		p->size = RING - at;
		c->pos += RING - at;
		at = 0;
	}
	return c->s->ring + at;
}

/* A call written, all but its words, which the caller has back to fill in */
static uint32_t *put(struct chan *c, unsigned op, unsigned words, const void *data, uint32_t bytes)
{
	uint32_t flags = data ? 0 : CALL_NULL, head = UP8(sizeof(struct call) + words * 4), size;
	struct call *p;

	if (bytes > 0x40000000u) bytes = 0;     /* a count under nothing: GL says so itself */
	if (data && bytes > INLINE_MAX) {
		uint32_t at = 0, n;

		for (; at < bytes; at += n) {
			uint32_t *w;

			n = bytes - at < INLINE_MAX ? bytes - at : INLINE_MAX;
			w = put(c, OP_STAGE, 2, (const char *)data + at, n);
			w[0] = at;
			w[1] = bytes;
			c->pos += ((struct call *)((char *)w - sizeof(struct call)))->size;
			say(c);
		}
		flags |= CALL_STAGED;
	}
	size = UP16(head + (flags & CALL_STAGED || !data ? 0 : bytes));
	p = (struct call *)room(c, size);
	p->op = (uint16_t)op;
	p->words = (uint16_t)words;
	p->bytes = bytes;
	p->flags = flags;
	p->size = size;
	if (data && !(flags & CALL_STAGED) && bytes) memcpy((char *)p + head, data, bytes);
	return (uint32_t *)(p + 1);
}

static inline struct call *last(struct chan *c) { return (struct call *)(c->s->ring + (c->pos & (RING - 1))); }

/* The call put is whole: said to the helper once there is a little to do, so
 * it isn't woken for each */
static inline void sent(struct chan *c)
{
	c->pos += last(c)->size;
	c->ctx->quiet = false;
	if (c->pos - c->said >= 2048) say(c);
}

/* And waited for, with n bytes back into out. put() may have wrapped: last()
 * is where it wrote, as room() moved pos there. */
static void ask(struct chan *c, void *out, uint32_t n)
{
	uint32_t was = load(&c->s->answers), tries = 0, got;

	c->pos += last(c)->size;
	c->ctx->quiet = false;
	say(c);
	while (load(&c->s->answers) == was) {
		if (tries++ < 400) { PAUSE(); continue; }
		store(&c->s->client_waits, 1);
		if (load(&c->s->answers) == was) futex_wait(&c->s->answers, was, 500);
		store(&c->s->client_waits, 0);
		if (load(&c->s->answers) == was) alive();
	}
	if (!out || !n) return;
	got = c->s->ret2 < n ? c->s->ret2 : n;
	if (got <= REPLY) { memcpy(out, c->s->reply, got); return; }
	/* more than the reply holds: the rest is asked for, a piece at a time */
	{
		uint32_t at = REPLY;

		memcpy(out, c->s->reply, REPLY);
		while (at < got) {
			uint32_t k = got - at < REPLY ? got - at : REPLY, *w = put(c, OP_FETCH, 2, NULL, 0);

			w[0] = at;
			w[1] = k;
			ask(c, NULL, 0);
			memcpy((char *)out + at, c->s->reply, k);
			at += k;
		}
	}
}

#include "client_gen.h"

/* ---- buffers and vertices ------------------------------------------------ */

static struct ebuf **efind(GLuint n)
{
	struct ebuf **e = &ebufs[n % 64];

	while (*e && (*e)->name != n) e = &(*e)->next;
	return e;
}

static void eset(GLuint n, GLsizeiptr size, const void *data)
{
	struct ebuf **e, *b;

	if (!n || size < 0) return;
	pthread_mutex_lock(&elock);
	e = efind(n);
	if (!*e && (b = calloc(1, sizeof *b))) { b->name = n; *e = b; }
	if ((b = *e)) {
		if (b->size != size) { free(b->data); b->data = malloc((size_t)size + 1); }
		b->size = b->data ? size : 0;
		if (b->data && data) memcpy(b->data, data, (size_t)size);
		else if (b->data) memset(b->data, 0, (size_t)size);
	}
	pthread_mutex_unlock(&elock);
}

GL_API void glBindBuffer(GLenum target, GLuint buffer)
{
	struct chan *c = chan_get();
	uint32_t *w;

	if (target == GL_ARRAY_BUFFER) c->ctx->array = buffer;
	else if (target == GL_ELEMENT_ARRAY_BUFFER) c->ctx->va->element = buffer;
	w = put(c, OP_BindBuffer, 2, NULL, 0);
	w[0] = target;
	w[1] = buffer;
	sent(c);
}

GL_API void glBufferData(GLenum target, GLsizeiptr size, const void *data, GLenum usage)
{
	struct chan *c = chan_get();
	uint32_t *w = put(c, OP_BufferData, 3, data, data && size > 0 ? (uint32_t)size : 0);

	w[0] = target;
	w[1] = (uint32_t)size;
	w[2] = usage;
	sent(c);
	eset(target == GL_ELEMENT_ARRAY_BUFFER ? c->ctx->va->element : target == GL_ARRAY_BUFFER ? c->ctx->array : 0, size, data);
}

GL_API void glBufferSubData(GLenum target, GLintptr offset, GLsizeiptr size, const void *data)
{
	struct chan *c = chan_get();
	uint32_t *w = put(c, OP_BufferSubData, 3, data, data && size > 0 ? (uint32_t)size : 0);

	w[0] = target;
	w[1] = (uint32_t)offset;
	w[2] = (uint32_t)size;
	sent(c);
	if (data) {
		struct ebuf *b;

		pthread_mutex_lock(&elock);
		b = *efind(target == GL_ELEMENT_ARRAY_BUFFER ? c->ctx->va->element : c->ctx->array);
		if (b && offset >= 0 && size >= 0 && offset <= b->size && size <= b->size - offset)
			memcpy(b->data + offset, data, (size_t)size);
		pthread_mutex_unlock(&elock);
	}
}

GL_API void glDeleteBuffers(GLsizei n, const GLuint *names)
{
	struct chan *c = chan_get();
	int i, k;

	put(c, OP_DeleteBuffers, 1, names, names && n > 0 ? (uint32_t)n * 4 : 0)[0] = (uint32_t)n;
	sent(c);
	for (i = 0; names && i < n; i++) {
		struct ebuf **e, *b;

		if (!names[i]) continue;
		if (c->ctx->array == names[i]) c->ctx->array = 0;
		if (c->ctx->va->element == names[i]) c->ctx->va->element = 0;
		for (k = 0; k < ATTRS; k++)
			if (c->ctx->va->at[k].buffer == names[i]) { c->ctx->va->at[k].buffer = 0; c->ctx->va->at[k].ptr = NULL; }
		pthread_mutex_lock(&elock);
		if ((b = *(e = efind(names[i])))) { *e = b->next; free(b->data); free(b); }
		pthread_mutex_unlock(&elock);
	}
}

static struct va *va_find(struct ctx *x, GLuint name)
{
	struct va *v;

	for (v = &x->va0; v && v->name != name; v = v->next) { }
	return v;
}

GL_API void glBindVertexArrayOES(GLuint name)
{
	struct chan *c = chan_get();
	struct ctx *x = c->ctx;
	struct va *v = va_find(x, name);

	if (!v && (v = calloc(1, sizeof *v))) {
		v->name = name;
		v->next = x->va0.next;
		x->va0.next = v;
	}
	if (v) x->va = v;
	put(c, OP_BindVertexArrayOES, 1, NULL, 0)[0] = name;
	sent(c);
}

GL_API void glDeleteVertexArraysOES(GLsizei n, const GLuint *names)
{
	struct chan *c = chan_get();
	struct ctx *x = c->ctx;
	struct va **p, *v;
	int i;

	put(c, OP_DeleteVertexArraysOES, 1, names, names && n > 0 ? (uint32_t)n * 4 : 0)[0] = (uint32_t)n;
	sent(c);
	for (i = 0; names && i < n; i++) {
		if (!names[i]) continue;
		for (p = &x->va0.next; *p && (*p)->name != names[i]; p = &(*p)->next) { }
		if (!(v = *p)) continue;
		if (x->va == v) x->va = &x->va0;
		*p = v->next;
		free(v);
	}
}

static void attr_on(GLuint i, bool on)
{
	struct chan *c = chan_get();

	if (i < ATTRS) c->ctx->va->at[i].on = on;
	put(c, on ? OP_EnableVertexAttribArray : OP_DisableVertexAttribArray, 1, NULL, 0)[0] = i;
	sent(c);
}
GL_API void glEnableVertexAttribArray(GLuint index) { attr_on(index, true); }
GL_API void glDisableVertexAttribArray(GLuint index) { attr_on(index, false); }

GL_API void glVertexAttribPointer(GLuint index, GLint size, GLenum type, GLboolean norm, GLsizei stride, const void *ptr)
{
	struct chan *c = chan_get();
	struct ctx *x = c->ctx;
	uint32_t *w;

	if (index < ATTRS && size >= 1 && size <= 4 && stride >= 0) {
		struct attr *a = &x->va->at[index];

		a->size = size;
		a->type = type;
		a->norm = norm;
		a->stride = stride;
		a->ptr = ptr;
		a->buffer = x->array;
		/* the program's own memory: read when it draws, as GL says */
		if (!x->array && ptr) return;
	}
	w = put(c, OP_VertexAttribPointer, 6, NULL, 0);
	w[0] = index;
	w[1] = (uint32_t)size;
	w[2] = type;
	w[3] = norm;
	w[4] = (uint32_t)stride;
	w[5] = (uint32_t)(uintptr_t)ptr;
	sent(c);
}

static unsigned type_size(GLenum t)
{
	switch (t) {
	case GL_BYTE: case GL_UNSIGNED_BYTE: return 1;
	case GL_SHORT: case GL_UNSIGNED_SHORT: case 0x140B: case 0x8D61: return 2;   /* half floats, ES 3's and OES's */
	default: return 4;
	}
}

static void span(const void *ix, GLenum type, GLsizei n, uint32_t *lo, uint32_t *hi)
{
	uint32_t a = 0xffffffffu, b = 0;
	GLsizei i;

#define EACH(T) do { const T *p = ix; for (i = 0; i < n; i++) { uint32_t v = p[i]; if (v < a) a = v; if (v > b) b = v; } } while (0)
	if (type == GL_UNSIGNED_BYTE) EACH(uint8_t);
	else if (type == GL_UNSIGNED_SHORT) EACH(uint16_t);
	else EACH(uint32_t);
#undef EACH
	*lo = a;
	*hi = b;
}

/* The indices, lower by lo */
static void rebase(void *out, const void *ix, GLenum type, GLsizei n, uint32_t lo)
{
	GLsizei i;

#define EACH(T) do { const T *p = ix; T *o = out; for (i = 0; i < n; i++) o[i] = (T)(p[i] - lo); } while (0)
	if (type == GL_UNSIGNED_BYTE) EACH(uint8_t);
	else if (type == GL_UNSIGNED_SHORT) EACH(uint16_t);
	else EACH(uint32_t);
#undef EACH
}

/* Which attributes a draw reads from the program's memory, and from buffers */
static void vertices(const struct ctx *x, bool *own, bool *buffers)
{
	int i;

	*own = *buffers = false;
	for (i = 0; i < ATTRS; i++) {
		if (!x->va->at[i].on) continue;
		if (x->va->at[i].buffer) *buffers = true;
		else if (x->va->at[i].ptr) *own = true;
	}
}

/* The vertices from lo to hi of each attribute that is the program's memory,
 * and its indices if any are given, sent ahead of the draw. Attributes laid
 * out together (one struct a vertex) go once. Vertex lo becomes the first, so
 * the draw that follows counts from 0 (rebase()). */
static bool stream(struct chan *c, uint32_t lo, uint32_t hi, const void *ix, GLenum type, GLsizei count)
{
	struct { const char *from, *to; uint32_t at; } r[ATTRS];
	struct stream_head h;
	struct ctx *x = c->ctx;
	int i, k, nr = 0, which[ATTRS];
	uint32_t total;
	unsigned char *p, *own = NULL;

	memset(&h, 0, sizeof h);
	h.element = x->va->element;
	for (i = 0; i < ATTRS; i++) {
		const struct attr *a = &x->va->at[i];
		uint32_t el, stride;
		const char *f, *t;

		if (!a->on || a->buffer || !a->ptr) continue;
		el = type_size(a->type) * (uint32_t)a->size;
		stride = a->stride ? (uint32_t)a->stride : el;
		f = (const char *)a->ptr + (size_t)lo * stride;
		t = (const char *)a->ptr + (size_t)hi * stride + el;
		for (k = 0; k < nr; k++) if (f < r[k].to && r[k].from < t) break;
		if (k == nr) { r[nr].from = f; r[nr++].to = t; }
		if (f < r[k].from) r[k].from = f;
		if (t > r[k].to) r[k].to = t;
		which[h.n] = k;
		h.a[h.n++] = (struct stream_attr){ (uint32_t)i, (uint32_t)a->size, a->type, a->norm, stride, 0 };
	}
	total = UP8(sizeof h);
	for (k = 0; k < nr; k++) { r[k].at = total; total += UP8((uint32_t)(r[k].to - r[k].from)); }
	for (i = 0; i < (int)h.n; i++)
		h.a[i].offset = r[which[i]].at + (uint32_t)((const char *)x->va->at[h.a[i].index].ptr +
		                (size_t)lo * h.a[i].stride - r[which[i]].from);
	h.ix = total;
	h.ixbytes = ix ? (uint32_t)count * type_size(type) : 0;
	total += UP8(h.ixbytes);
	/* straight into the ring, or, past what goes at once, through a copy */
	if (total > INLINE_MAX) {
		if (!(p = own = malloc(total))) return false;
	} else {
		struct call *q = (struct call *)room(c, UP16((uint32_t)sizeof *q + total));

		*q = (struct call){ .op = OP_STREAM, .bytes = total, .size = UP16((uint32_t)sizeof *q + total) };
		p = (unsigned char *)(q + 1);
	}
	memcpy(p, &h, sizeof h);
	for (k = 0; k < nr; k++) memcpy(p + r[k].at, r[k].from, (size_t)(r[k].to - r[k].from));
	if (ix) rebase(p + h.ix, ix, type, count, lo);
	if (own) { put(c, OP_STREAM, 0, own, total); free(own); }
	sent(c);
	return true;
}

GL_API void glDrawArrays(GLenum mode, GLint first, GLsizei count)
{
	struct chan *c = chan_get();
	uint32_t *w;
	bool own, buffers;

	vertices(c->ctx, &own, &buffers);
	if (own && count > 0 && first >= 0) {
		/* with some in buffers, those keep the program's count */
		uint32_t lo = buffers ? 0 : (uint32_t)first;

		if (stream(c, lo, (uint32_t)first + (uint32_t)count - 1, NULL, 0, 0)) first -= (GLint)lo;
	}
	w = put(c, OP_DrawArrays, 3, NULL, 0);
	w[0] = mode;
	w[1] = (uint32_t)first;
	w[2] = (uint32_t)count;
	sent(c);
}

GL_API void glDrawElements(GLenum mode, GLsizei count, GLenum type, const void *indices)
{
	struct chan *c = chan_get();
	struct ctx *x = c->ctx;
	uint32_t *w, lo = 0, hi = 0, ours = 0;
	bool own, buffers;

	vertices(x, &own, &buffers);
	if (count > 0 && !x->va->element && indices) {
		if (own) span(indices, type, count, &lo, &hi);
		if (buffers || !own) lo = 0;
		ours = stream(c, lo, hi, indices, type, count);
	} else if (count > 0 && x->va->element && own) {
		/* indices in a buffer, vertices not: from the copy kept of it */
		size_t at = (size_t)(uintptr_t)indices;
		struct ebuf *b;

		pthread_mutex_lock(&elock);
		b = *efind(x->va->element);
		if (b && at + (size_t)count * type_size(type) <= (size_t)b->size) {
			span(b->data + at, type, count, &lo, &hi);
			if (buffers) lo = 0;
			ours = stream(c, lo, hi, b->data + at, type, count);
		}
		pthread_mutex_unlock(&elock);
	}
	w = put(c, OP_DrawElements, 6, NULL, 0);
	w[0] = mode;
	w[1] = (uint32_t)count;
	w[2] = type;
	w[3] = (uint32_t)(uintptr_t)indices;
	w[4] = ours;                    /* the indices are those just sent, */
	w[5] = x->va->element;          /* and then this is bound again */
	sent(c);
}

/* ---- pictures ------------------------------------------------------------ */

static uint32_t pixel_bytes(GLenum format, GLenum type)
{
	uint32_t n, k;

	switch (type) {
	case GL_UNSIGNED_SHORT_5_6_5: case GL_UNSIGNED_SHORT_4_4_4_4: case GL_UNSIGNED_SHORT_5_5_5_1:
	case 0x8365: case 0x8366: return 2;             /* EXT_read_format_bgra's reversed ones */
	case 0x84FA: case 0x8368: return 4;             /* 24_8, 2_10_10_10_REV */
	case GL_UNSIGNED_BYTE: case GL_BYTE: k = 1; break;
	case GL_UNSIGNED_SHORT: case GL_SHORT: case 0x140B: case 0x8D61: k = 2; break;
	case GL_FLOAT: case GL_UNSIGNED_INT: case GL_INT: k = 4; break;
	default: return 0;
	}
	switch (format) {
	case GL_ALPHA: case GL_LUMINANCE: case GL_DEPTH_COMPONENT: case 0x1903: n = 1; break;   /* and GL_RED */
	case GL_LUMINANCE_ALPHA: case 0x8227: n = 2; break;                                     /* and GL_RG */
	case GL_RGB: case 0x8C40: n = 3; break;                                                 /* and sRGB */
	case GL_RGBA: case 0x80E1: case 0x8C42: n = 4; break;                                   /* and BGRA, sRGBA */
	default: return 0;
	}
	return n * k;
}

/* What a picture takes, its rows on their alignment. 0, and said, for one
 * that isn't known: GL refuses it itself then. */
static uint32_t picture(GLsizei w, GLsizei h, GLenum format, GLenum type, GLint align, GLint row)
{
	uint32_t px = pixel_bytes(format, type), line;
	static int told;

	if (w <= 0 || h <= 0) return 0;
	if (!px) {
		if (told++ < 5) fprintf(stderr, "chaos-gl32: a picture of format 0x%x, type 0x%x isn't known\n", format, type);
		return 0;
	}
	line = ((uint32_t)(row > 0 ? row : w) * px + (uint32_t)align - 1) / (uint32_t)align * (uint32_t)align;
	return line * (uint32_t)(h - 1) + (uint32_t)w * px;
}

static const void *skip(const struct ctx *x, const void *p, GLsizei w, GLenum format, GLenum type)
{
	uint32_t px = pixel_bytes(format, type), line;

	if (!p || (!x->unpack_skip_rows && !x->unpack_skip_pixels)) return p;
	line = ((uint32_t)(x->unpack_row > 0 ? x->unpack_row : w) * px + (uint32_t)x->unpack - 1) / (uint32_t)x->unpack * (uint32_t)x->unpack;
	return (const char *)p + (size_t)line * (size_t)x->unpack_skip_rows + (size_t)px * (size_t)x->unpack_skip_pixels;
}

GL_API void glTexImage2D(GLenum target, GLint level, GLint internal, GLsizei width, GLsizei height, GLint border,
                         GLenum format, GLenum type, const void *pixels)
{
	struct chan *c = chan_get();
	uint32_t n = pixels ? picture(width, height, format, type, c->ctx->unpack, c->ctx->unpack_row) : 0, *w;

	pixels = skip(c->ctx, pixels, width, format, type);
	w = put(c, OP_TexImage2D, 8, n ? pixels : NULL, n);
	w[0] = target;
	w[1] = (uint32_t)level;
	w[2] = (uint32_t)internal;
	w[3] = (uint32_t)width;
	w[4] = (uint32_t)height;
	w[5] = (uint32_t)border;
	w[6] = format;
	w[7] = type;
	sent(c);
}

GL_API void glTexSubImage2D(GLenum target, GLint level, GLint x, GLint y, GLsizei width, GLsizei height,
                            GLenum format, GLenum type, const void *pixels)
{
	struct chan *c = chan_get();
	uint32_t n = pixels ? picture(width, height, format, type, c->ctx->unpack, c->ctx->unpack_row) : 0, *w;

	if (!n) return;
	w = put(c, OP_TexSubImage2D, 8, skip(c->ctx, pixels, width, format, type), n);
	w[0] = target;
	w[1] = (uint32_t)level;
	w[2] = (uint32_t)x;
	w[3] = (uint32_t)y;
	w[4] = (uint32_t)width;
	w[5] = (uint32_t)height;
	w[6] = format;
	w[7] = type;
	sent(c);
}

GL_API void glPixelStorei(GLenum pname, GLint param)
{
	struct chan *c = chan_get();
	struct ctx *x = c->ctx;
	uint32_t *w;
	bool ok = param == 1 || param == 2 || param == 4 || param == 8;

	if (pname == GL_PACK_ALIGNMENT && ok) x->pack = param;
	if (pname == GL_UNPACK_ALIGNMENT && ok) x->unpack = param;
	if (pname == 0x0CF2 && param >= 0) x->unpack_row = param;               /* EXT_unpack_subimage */
	/* these two are added to the pointer here, so the driver isn't told */
	if (pname == 0x0CF3 && param >= 0) { x->unpack_skip_rows = param; return; }
	if (pname == 0x0CF4 && param >= 0) { x->unpack_skip_pixels = param; return; }
	w = put(c, OP_PixelStorei, 2, NULL, 0);
	w[0] = pname;
	w[1] = (uint32_t)param;
	sent(c);
}

GL_API void glReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void *pixels)
{
	struct chan *c = chan_get();
	uint32_t n = picture(width, height, format, type, c->ctx->pack, 0), px = pixel_bytes(format, type), *w;

	w = put(c, OP_ReadPixels, 7, NULL, 0);
	w[0] = (uint32_t)x;
	w[1] = (uint32_t)y;
	w[2] = (uint32_t)width;
	w[3] = (uint32_t)height;
	w[4] = format;
	w[5] = type;
	w[6] = n;
	(void)px;
	ask(c, pixels, n);
}

/* ---- what GL says -------------------------------------------------------- */

GL_API GLenum glGetError(void)
{
	struct chan *c = chan_get();

	if (c->ctx->quiet) return GL_NO_ERROR;
	put(c, OP_GetError, 0, NULL, 0);
	ask(c, NULL, 0);
	c->ctx->quiet = c->s->ret == GL_NO_ERROR;
	return c->s->ret;
}

GL_API void glFlush(void)
{
	struct chan *c = chan_get();

	/* a flush is also how one thread hands what it made to another's
	 * context: with more than one, it is done before this goes on */
	put(c, OP_Flush, 1, NULL, 0)[0] = load((uint32_t *)&nchan) > 1;
	if (load((uint32_t *)&nchan) > 1) { ask(c, NULL, 0); return; }
	sent(c);
	say(c);
}

GL_API const GLubyte *glGetString(GLenum name)
{
	struct chan *c = chan_get();
	char **s = name >= GL_VENDOR && name <= GL_EXTENSIONS ? &c->ctx->str[name - GL_VENDOR]
	         : name == GL_SHADING_LANGUAGE_VERSION ? NULL : NULL, *b;
	static char sl[] = "OpenGL ES GLSL ES 1.00";

	if (name == GL_SHADING_LANGUAGE_VERSION) return (const GLubyte *)sl;
	if (s && *s) return (const GLubyte *)*s;
	put(c, OP_GetString, 1, NULL, 0)[0] = name;
	ask(c, NULL, 0);
	if (!c->s->ret || !s || !(b = malloc(c->s->ret2 + 1))) return NULL;
	memcpy(b, c->s->reply, c->s->ret2);
	b[c->s->ret2] = '\0';
	return (const GLubyte *)(*s = b);
}

/* Every glGet...v: which call, up to two words, a name. The helper says how
 * many values the driver wrote, and that many are copied. */
static void getv(unsigned op, uint32_t a, uint32_t b, uint32_t c3, void *out, bool bytes)
{
	struct chan *c = chan_get();
	uint32_t *w = put(c, OP_GETV, 4, NULL, 0);

	w[0] = op;
	w[1] = a;
	w[2] = b;
	w[3] = c3;
	ask(c, bytes ? NULL : out, 4096);
	if (bytes && out) {
		uint32_t i, n = c->s->ret2 / 4;
		const GLint *v = (const GLint *)(const void *)c->s->reply;

		for (i = 0; i < n; i++) ((GLboolean *)out)[i] = v[i] != 0;
	}
}

/* Asked every frame by some, and known here */
static bool known(struct ctx *x, GLenum p, GLint *v)
{
	switch (p) {
	case GL_ARRAY_BUFFER_BINDING: *v = (GLint)x->array; return true;
	case GL_ELEMENT_ARRAY_BUFFER_BINDING: *v = (GLint)x->va->element; return true;
	case GL_PACK_ALIGNMENT: *v = x->pack; return true;
	case GL_UNPACK_ALIGNMENT: *v = x->unpack; return true;
	case 0x0CF3: *v = x->unpack_skip_rows; return true;
	case 0x0CF4: *v = x->unpack_skip_pixels; return true;
	default: return false;
	}
}

GL_API void glGetIntegerv(GLenum p, GLint *v) { if (v && !known(chan_get()->ctx, p, v)) getv(OP_GetIntegerv, p, 0, 0, v, false); }
GL_API void glGetFloatv(GLenum p, GLfloat *v)
{
	GLint i;

	if (!v) return;
	if (known(chan_get()->ctx, p, &i)) *v = (GLfloat)i;
	else getv(OP_GetFloatv, p, 0, 0, v, false);
}
GL_API void glGetBooleanv(GLenum p, GLboolean *v)
{
	GLint i;

	if (!v) return;
	if (known(chan_get()->ctx, p, &i)) *v = i != 0;
	else getv(OP_GetBooleanv, p, 0, 0, v, true);
}
GL_API void glGetBufferParameteriv(GLenum t, GLenum p, GLint *v) { getv(OP_GetBufferParameteriv, t, p, 0, v, false); }
GL_API void glGetFramebufferAttachmentParameteriv(GLenum t, GLenum a, GLenum p, GLint *v) { getv(OP_GetFramebufferAttachmentParameteriv, t, a, p, v, false); }
GL_API void glGetProgramiv(GLuint o, GLenum p, GLint *v) { getv(OP_GetProgramiv, o, p, 0, v, false); }
GL_API void glGetShaderiv(GLuint o, GLenum p, GLint *v) { getv(OP_GetShaderiv, o, p, 0, v, false); }
GL_API void glGetRenderbufferParameteriv(GLenum t, GLenum p, GLint *v) { getv(OP_GetRenderbufferParameteriv, t, p, 0, v, false); }
GL_API void glGetTexParameterfv(GLenum t, GLenum p, GLfloat *v) { getv(OP_GetTexParameterfv, t, p, 0, v, false); }
GL_API void glGetTexParameteriv(GLenum t, GLenum p, GLint *v) { getv(OP_GetTexParameteriv, t, p, 0, v, false); }
GL_API void glGetUniformfv(GLuint o, GLint l, GLfloat *v) { getv(OP_GetUniformfv, o, (uint32_t)l, 0, v, false); }
GL_API void glGetUniformiv(GLuint o, GLint l, GLint *v) { getv(OP_GetUniformiv, o, (uint32_t)l, 0, v, false); }
/* range[2] and the precision, one after another */
GL_API void glGetShaderPrecisionFormat(GLenum s, GLenum p, GLint *range, GLint *precision)
{
	GLint v[3] = { 0, 0, 0 };

	getv(OP_GetShaderPrecisionFormat, s, p, 0, v, false);
	if (range) { range[0] = v[0]; range[1] = v[1]; }
	if (precision) *precision = v[2];
}

static bool vattr(GLuint i, GLenum p, GLint *v)
{
	const struct attr *a;

	if (i >= ATTRS) return false;
	a = &chan_get()->ctx->va->at[i];
	switch (p) {
	case GL_VERTEX_ATTRIB_ARRAY_ENABLED: *v = a->on; return true;
	case GL_VERTEX_ATTRIB_ARRAY_SIZE: *v = a->size; return true;
	case GL_VERTEX_ATTRIB_ARRAY_STRIDE: *v = a->stride; return true;
	case GL_VERTEX_ATTRIB_ARRAY_TYPE: *v = (GLint)a->type; return true;
	case GL_VERTEX_ATTRIB_ARRAY_NORMALIZED: *v = a->norm; return true;
	case GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING: *v = (GLint)a->buffer; return true;
	default: return false;
	}
}
GL_API void glGetVertexAttribiv(GLuint i, GLenum p, GLint *v) { if (!vattr(i, p, v)) getv(OP_GetVertexAttribiv, i, p, 0, v, false); }
GL_API void glGetVertexAttribfv(GLuint i, GLenum p, GLfloat *v)
{
	GLint n;

	if (vattr(i, p, &n)) *v = (GLfloat)n;
	else getv(OP_GetVertexAttribfv, i, p, 0, v, false);
}
GL_API void glGetVertexAttribPointerv(GLuint i, GLenum p, void **v)
{
	(void)p;
	*v = i < ATTRS ? (void *)(uintptr_t)chan_get()->ctx->va->at[i].ptr : NULL;
}

/* ---- shaders ------------------------------------------------------------- */

GL_API void glShaderSource(GLuint shader, GLsizei count, const GLchar *const *str, const GLint *len)
{
	struct chan *c = chan_get();
	size_t total = 0, n;
	char *b;
	int i;

	for (i = 0; i < count; i++) total += len && len[i] >= 0 ? (size_t)len[i] : strlen(str[i]);
	if (!(b = malloc(total + 1))) return;
	for (total = 0, i = 0; i < count; i++) {
		n = len && len[i] >= 0 ? (size_t)len[i] : strlen(str[i]);
		memcpy(b + total, str[i], n);
		total += n;
	}
	b[total] = '\0';
	put(c, OP_ShaderSource, 1, b, (uint32_t)total + 1)[0] = shader;
	sent(c);
	free(b);
}

GL_API void glShaderBinary(GLsizei n, const GLuint *shaders, GLenum format, const void *binary, GLsizei length)
{
	struct chan *c = chan_get();
	uint32_t *w = put(c, OP_ShaderBinary, 0, NULL, 0);

	/* none is offered (no formats): the driver's own refusal */
	(void)n; (void)shaders; (void)format; (void)binary; (void)length; (void)w;
	sent(c);
}

/* A log or source, into at most `max` with its end */
static void text(unsigned op, GLuint o, GLsizei max, GLsizei *length, GLchar *out)
{
	struct chan *c = chan_get();
	uint32_t *w = put(c, op, 2, NULL, 0), n;

	w[0] = o;
	w[1] = (uint32_t)max;
	ask(c, NULL, 0);
	n = c->s->ret2;
	if (length) *length = 0;
	if (max <= 0 || !out) return;
	if (n > (uint32_t)max - 1) n = (uint32_t)max - 1;
	memcpy(out, c->s->reply, n);
	out[n] = '\0';
	if (length) *length = (GLsizei)n;
}
GL_API void glGetProgramInfoLog(GLuint o, GLsizei m, GLsizei *l, GLchar *s) { text(OP_GetProgramInfoLog, o, m, l, s); }
GL_API void glGetShaderInfoLog(GLuint o, GLsizei m, GLsizei *l, GLchar *s) { text(OP_GetShaderInfoLog, o, m, l, s); }
GL_API void glGetShaderSource(GLuint o, GLsizei m, GLsizei *l, GLchar *s) { text(OP_GetShaderSource, o, m, l, s); }

static void active(unsigned op, GLuint o, GLuint i, GLsizei max, GLsizei *length, GLint *size, GLenum *type, GLchar *name)
{
	struct chan *c = chan_get();
	uint32_t *w = put(c, op, 2, NULL, 0), n;
	GLint v[2];

	w[0] = o;
	w[1] = i;
	ask(c, NULL, 0);
	if (!c->s->ret2) return;                /* no such one: nothing is written */
	memcpy(v, c->s->reply, sizeof v);
	n = c->s->ret2 - (uint32_t)sizeof v;
	if (size) *size = v[0];
	if (type) *type = (GLenum)v[1];
	if (max > 0 && name) {
		if (n > (uint32_t)max - 1) n = (uint32_t)max - 1;
		memcpy(name, c->s->reply + sizeof v, n);
		name[n] = '\0';
	} else n = 0;
	if (length) *length = (GLsizei)n;
}
GL_API void glGetActiveAttrib(GLuint o, GLuint i, GLsizei m, GLsizei *l, GLint *s, GLenum *t, GLchar *n) { active(OP_GetActiveAttrib, o, i, m, l, s, t, n); }
GL_API void glGetActiveUniform(GLuint o, GLuint i, GLsizei m, GLsizei *l, GLint *s, GLenum *t, GLchar *n) { active(OP_GetActiveUniform, o, i, m, l, s, t, n); }

GL_API void glGetAttachedShaders(GLuint o, GLsizei max, GLsizei *count, GLuint *shaders)
{
	struct chan *c = chan_get();
	uint32_t n;

	put(c, OP_GetAttachedShaders, 1, NULL, 0)[0] = o;
	ask(c, NULL, 0);
	n = c->s->ret2 / 4;
	if (max < 0) max = 0;
	if (n > (uint32_t)max) n = (uint32_t)max;
	if (shaders) memcpy(shaders, c->s->reply, n * 4);
	if (count) *count = (GLsizei)n;
}

/* ---- EGL ----------------------------------------------------------------- */

/* A display, config, context or surface here is the helper's number for it.
 * Every call sets what eglGetError says. */
struct surf { uint32_t handle; EGLint kind; };
static __thread EGLSurface cur_draw, cur_read;
static __thread EGLDisplay cur_dpy;

static uint32_t egl(uint32_t which, uint32_t a, uint32_t b, uint32_t d, const EGLint *list, void *out, uint32_t n)
{
	struct chan *c = chan_get();
	uint32_t bytes = 0, *w;

	if (list) { while (list[bytes] != EGL_NONE) bytes += 2; bytes = (bytes + 1) * 4; }
	w = put(c, OP_EGL, 4, list, bytes);
	w[0] = which;
	w[1] = a;
	w[2] = b;
	w[3] = d;
	c->s->ret2 = 0;
	ask(c, out, n);
	/* the error comes after what was asked for, in reply's last word */
	memcpy(&c->err, c->s->reply + REPLY - 4, 4);
	return c->s->ret;
}
#define N(p) ((uint32_t)(uintptr_t)(p))
#define H(n) ((void *)(uintptr_t)(n))

static EGLBoolean bad(EGLint e) { chan_get()->err = e; return EGL_FALSE; }

EXPORT EGLint eglGetError(void)
{
	struct chan *c = chan_get();
	EGLint e = c->err;

	c->err = EGL_SUCCESS;
	return e;
}
EXPORT EGLDisplay eglGetDisplay(EGLNativeDisplayType d) { (void)d; return H(egl(E_GETDISPLAY, 0, 0, 0, NULL, NULL, 0)); }
EXPORT EGLDisplay eglGetPlatformDisplay(EGLenum p, void *d, const intptr_t *a) { (void)p; (void)a; (void)d; return eglGetDisplay(EGL_DEFAULT_DISPLAY); }
EXPORT EGLDisplay eglGetPlatformDisplayEXT(EGLenum p, void *d, const EGLint *a) { (void)p; (void)a; (void)d; return eglGetDisplay(EGL_DEFAULT_DISPLAY); }
EXPORT EGLBoolean eglInitialize(EGLDisplay d, EGLint *major, EGLint *minor)
{
	EGLint v[2] = { 1, 4 };
	uint32_t r = egl(E_INITIALIZE, N(d), 0, 0, NULL, v, sizeof v);

	if (major) *major = v[0];
	if (minor) *minor = v[1];
	return r;
}
/* Never passed on: SDL ends and starts video again, and a context left from
 * before would go under it. The helper's end is the end of all of it. */
EXPORT EGLBoolean eglTerminate(EGLDisplay d) { (void)d; return EGL_TRUE; }
EXPORT EGLBoolean eglGetConfigs(EGLDisplay d, EGLConfig *out, EGLint size, EGLint *n)
{
	EGLint none[] = { EGL_NONE };

	(void)d;
	return eglChooseConfig(d, none, out, size, n);
}
EXPORT EGLBoolean eglChooseConfig(EGLDisplay d, const EGLint *list, EGLConfig *out, EGLint size, EGLint *n)
{
	uint32_t v[1024], got, i;
	EGLint none[] = { EGL_NONE };

	if (!n) return bad(EGL_BAD_PARAMETER);
	if (!egl(E_CHOOSE, N(d), 0, 0, list ? list : none, v, sizeof v)) return EGL_FALSE;
	got = chan_get()->s->ret2 / 4;
	if (out) {
		if (got > (uint32_t)(size < 0 ? 0 : size)) got = (uint32_t)(size < 0 ? 0 : size);
		for (i = 0; i < got; i++) out[i] = H(v[i]);
	}
	*n = (EGLint)got;
	return EGL_TRUE;
}
EXPORT EGLBoolean eglGetConfigAttrib(EGLDisplay d, EGLConfig k, EGLint a, EGLint *v) { return egl(E_ATTRIB, N(d), N(k), (uint32_t)a, NULL, v, 4); }
EXPORT EGLContext eglCreateContext(EGLDisplay d, EGLConfig k, EGLContext share, const EGLint *list)
{
	struct ctx *x = calloc(1, sizeof *x), *s = share;

	if (!x) { bad(EGL_BAD_ALLOC); return EGL_NO_CONTEXT; }
	x->va = &x->va0;
	x->pack = x->unpack = 4;
	x->handle = egl(E_CONTEXT, N(d), N(k), s ? s->handle : 0, list, NULL, 0);
	if (!x->handle) { free(x); return EGL_NO_CONTEXT; }
	return x;
}
EXPORT EGLBoolean eglDestroyContext(EGLDisplay d, EGLContext k)
{
	struct ctx *x = k;

	if (!x) return bad(EGL_BAD_CONTEXT);
	if (!egl(E_NOCONTEXT, N(d), x->handle, 0, NULL, NULL, 0)) return EGL_FALSE;
	/* current on any thread, it lives until it isn't, as EGL has it */
	pthread_mutex_lock(&lock);
	x->gone = true;
	if (x->threads) x = NULL;
	pthread_mutex_unlock(&lock);
	ctx_free(x);
	return EGL_TRUE;
}
EXPORT EGLSurface eglCreateWindowSurface(EGLDisplay d, EGLConfig k, EGLNativeWindowType win, const EGLint *list) { (void)win; return H(egl(E_WINDOW, N(d), N(k), 0, list, NULL, 0)); }
EXPORT EGLSurface eglCreatePlatformWindowSurface(EGLDisplay d, EGLConfig k, void *win, const intptr_t *list) { (void)list; (void)win; return eglCreateWindowSurface(d, k, 0, NULL); }
EXPORT EGLSurface eglCreatePbufferSurface(EGLDisplay d, EGLConfig k, const EGLint *list) { return H(egl(E_PBUFFER, N(d), N(k), 0, list, NULL, 0)); }
EXPORT EGLSurface eglCreatePixmapSurface(EGLDisplay d, EGLConfig k, EGLNativePixmapType p, const EGLint *list) { (void)d; (void)k; (void)p; (void)list; bad(EGL_BAD_NATIVE_PIXMAP); return EGL_NO_SURFACE; }
EXPORT EGLBoolean eglDestroySurface(EGLDisplay d, EGLSurface s) { return egl(E_NOSURFACE, N(d), N(s), 0, NULL, NULL, 0); }
EXPORT EGLBoolean eglSurfaceAttrib(EGLDisplay d, EGLSurface s, EGLint a, EGLint v)
{
	EGLint l[] = { a, v, EGL_NONE };

	return egl(E_SURFATTR, N(d), N(s), 0, l, NULL, 0);
}
EXPORT EGLBoolean eglMakeCurrent(EGLDisplay d, EGLSurface draw, EGLSurface read, EGLContext k)
{
	struct chan *c = chan_get();
	struct ctx *x = k;

	if (!egl(E_CURRENT, N(draw), N(read), x ? x->handle : 0, NULL, NULL, 0)) return EGL_FALSE;
	now_on(c, x ? x : &nocontext);
	cur_dpy = x ? d : EGL_NO_DISPLAY;
	cur_draw = x ? draw : EGL_NO_SURFACE;
	cur_read = x ? read : EGL_NO_SURFACE;
	return EGL_TRUE;
}
EXPORT EGLContext eglGetCurrentContext(void) { struct chan *c = chan_get(); return c->ctx == &nocontext ? EGL_NO_CONTEXT : c->ctx; }
EXPORT EGLSurface eglGetCurrentSurface(EGLint which) { return which == EGL_READ ? cur_read : cur_draw; }
EXPORT EGLDisplay eglGetCurrentDisplay(void) { return cur_dpy; }

/* One frame may wait to be shown while the next is drawn; a second waits for
 * it, so the program keeps the screen's pace as it would alone */
EXPORT EGLBoolean eglSwapBuffers(EGLDisplay d, EGLSurface s)
{
	struct chan *c = chan_get();
	uint32_t done;

	(void)d;
	if (!s) return bad(EGL_BAD_SURFACE);
	put(c, OP_SWAP, 1, NULL, 0)[0] = N(s);
	sent(c);
	say(c);
	c->frames++;
	while (c->frames - (done = load(&c->s->frames)) > 1 && c->frames != done) {
		store(&c->s->client_waits, 1);
		if (load(&c->s->frames) == done) futex_wait(&c->s->frames, done, 500);
		store(&c->s->client_waits, 0);
		if (load(&c->s->frames) == done) alive();
	}
	c->err = EGL_SUCCESS;
	return EGL_TRUE;
}
EXPORT EGLBoolean eglSwapInterval(EGLDisplay d, EGLint n) { return egl(E_INTERVAL, N(d), (uint32_t)n, 0, NULL, NULL, 0); }
EXPORT const char *eglQueryString(EGLDisplay d, EGLint name)
{
	static char *str[4];
	int i = name == EGL_VENDOR ? 0 : name == EGL_VERSION ? 1 : name == EGL_EXTENSIONS ? 2 : name == EGL_CLIENT_APIS ? 3 : -1;
	char b[4096];
	uint32_t n;

	if (i < 0) { bad(EGL_BAD_PARAMETER); return NULL; }
	/* no extension is passed on, before a display or with one */
	if (i == 2) return "";
	if (i == 3) return "OpenGL_ES";
	if (!str[i]) {
		if (!egl(E_STRING, N(d), (uint32_t)name, 0, NULL, b, sizeof b - 1)) return NULL;
		n = chan_get()->s->ret2;
		if (n > sizeof b - 1) n = sizeof b - 1;
		b[n] = '\0';
		str[i] = strdup(b);
	}
	return str[i];
}
EXPORT EGLBoolean eglQuerySurface(EGLDisplay d, EGLSurface s, EGLint a, EGLint *v) { return egl(E_QSURFACE, N(d), N(s), (uint32_t)a, NULL, v, 4); }
EXPORT EGLBoolean eglQueryContext(EGLDisplay d, EGLContext k, EGLint a, EGLint *v)
{
	if (!k) return bad(EGL_BAD_CONTEXT);
	if (a == EGL_CONTEXT_CLIENT_VERSION) { *v = 2; return EGL_TRUE; }
	return egl(E_QCONTEXT, N(d), ((struct ctx *)k)->handle, (uint32_t)a, NULL, v, 4);
}
/* GLES alone: a program that can do either (SDL's renderers) takes GLES then */
EXPORT EGLBoolean eglBindAPI(EGLenum api) { return api == EGL_OPENGL_ES_API ? (EGLBoolean)EGL_TRUE : bad(EGL_BAD_PARAMETER); }
EXPORT EGLenum eglQueryAPI(void) { return EGL_OPENGL_ES_API; }
EXPORT EGLBoolean eglReleaseThread(void)
{
	eglMakeCurrent(cur_dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
	return EGL_TRUE;
}
EXPORT EGLBoolean eglWaitClient(void) { glFinish(); return EGL_TRUE; }
EXPORT EGLBoolean eglWaitGL(void) { glFinish(); return EGL_TRUE; }
EXPORT EGLBoolean eglWaitNative(EGLint e) { (void)e; return EGL_TRUE; }
EXPORT EGLBoolean eglBindTexImage(EGLDisplay d, EGLSurface s, EGLint b) { (void)d; (void)s; (void)b; return bad(EGL_BAD_MATCH); }
EXPORT EGLBoolean eglReleaseTexImage(EGLDisplay d, EGLSurface s, EGLint b) { (void)d; (void)s; (void)b; return bad(EGL_BAD_MATCH); }
EXPORT EGLBoolean eglCopyBuffers(EGLDisplay d, EGLSurface s, EGLNativePixmapType p) { (void)d; (void)s; (void)p; return bad(EGL_BAD_NATIVE_PIXMAP); }

#define EGL_NAMES(X) X(eglBindAPI) X(eglChooseConfig) X(eglCreateContext) X(eglCreatePbufferSurface) \
	X(eglCreateWindowSurface) X(eglDestroyContext) X(eglDestroySurface) X(eglGetConfigAttrib) X(eglGetConfigs) \
	X(eglGetCurrentContext) X(eglGetCurrentDisplay) X(eglGetCurrentSurface) X(eglGetDisplay) X(eglGetError) \
	X(eglGetPlatformDisplay) X(eglInitialize) X(eglMakeCurrent) X(eglQueryAPI) X(eglQueryContext) \
	X(eglQueryString) X(eglQuerySurface) X(eglReleaseThread) X(eglSurfaceAttrib) X(eglSwapBuffers) \
	X(eglSwapInterval) X(eglTerminate) X(eglWaitClient) X(eglWaitGL) X(eglWaitNative)

EXPORT __eglMustCastToProperFunctionPointerType eglGetProcAddress(const char *name)
{
	static const struct { const char *name; void (*f)(void); } all[] = {
#define X(n) { #n, (void (*)(void))n },
		GL_NAMES(X) EGL_NAMES(X) { "eglGetProcAddress", (void (*)(void))eglGetProcAddress },
	};
	size_t i;

	for (i = 0; name && i < sizeof all / sizeof all[0]; i++) if (!strcmp(all[i].name, name)) return all[i].f;
	return NULL;
}

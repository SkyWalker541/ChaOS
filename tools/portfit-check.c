/* SPDX-License-Identifier: GPL-3.0-or-later */
/* ChaOS: for tools/portfit-check.sh. A game that sets a size for its window
 * after making it, as TMNT: Shredder's Revenge does, drawn through ports' SDL. */
#include <SDL2/SDL.h>
#include <GLES3/gl3.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
static int fails;
#define CK(c, ...) do { if (!(c)) { printf("portfit: " __VA_ARGS__); puts(""); fails++; } } while (0)
static SDL_Window *w;
static unsigned at(int x, int y) { unsigned char p[4]; glBindFramebuffer(GL_READ_FRAMEBUFFER, 0); glReadPixels(x, y, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p); return p[0] << 16 | p[1] << 8 | p[2]; }
/* green, its lower left quarter red, as large as the game thinks it is */
static void draw(int ww, int hh)
{
	glBindFramebuffer(GL_FRAMEBUFFER, 0);
	glDisable(GL_SCISSOR_TEST); glClearColor(0, 0, 1, 1); glClear(GL_COLOR_BUFFER_BIT);
	glEnable(GL_SCISSOR_TEST);
	glScissor(0, 0, ww, hh); glClearColor(0, 1, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
	glScissor(0, 0, ww / 2, hh / 2); glClearColor(1, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
}
static void see(const char *what, int ww, int hh, int fw, int fh)
{
	int x0 = (1024 - fw) / 2, y0 = (768 - fh) / 2, dw, dh;
	SDL_GetWindowSize(w, &dw, &dh);
	CK(dw == ww && dh == hh, "%s: the game is told %dx%d, not %dx%d", what, dw, dh, ww, hh);
	draw(dw, dh); SDL_GL_SwapWindow(w); draw(dw, dh); SDL_GL_SwapWindow(w);
	CK(at(x0 + 5, y0 + 5) == 0xff0000, "%s: bottom left is %06x", what, at(x0 + 5, y0 + 5));
	CK(at(x0 + fw - 5, y0 + 5) == 0x00ff00, "%s: bottom right is %06x", what, at(x0 + fw - 5, y0 + 5));
	CK(at(x0 + 5, y0 + fh - 5) == 0x00ff00, "%s: top left is %06x", what, at(x0 + 5, y0 + fh - 5));
	CK(at(x0 + fw - 5, y0 + fh - 5) == 0x00ff00, "%s: top right is %06x", what, at(x0 + fw - 5, y0 + fh - 5));
	if (y0 > 4) CK(at(512, y0 - 4) == 0 && at(512, y0 + fh + 4) == 0, "%s: the bars aren't black", what);
	if (x0 > 4) CK(at(x0 - 4, 384) == 0 && at(x0 + fw + 4, 384) == 0, "%s: the bars aren't black", what);
	CK(glGetError() == 0, "%s: a GL error left behind", what);
}
/* a compressed picture, made empty and filled as FNA does: 9 by 3 blocks of
 * 4x4 ASTC, each a color of its own */
static void picture(int *made)
{
	void (*sub)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLsizei, const void *);
	unsigned char d[27][16], p[4]; GLuint t, f; int i, how, was;

	*(void **)&sub = SDL_GL_GetProcAddress("glCompressedTexSubImage2D");
	CK(sub, "no glCompressedTexSubImage2D"); if (!sub) return;
	for (i = 0; i < 27; i++) { memset(d[i], 0xff, 16); d[i][0] = 0xfc; d[i][1] = 0xfd; d[i][8] = d[i][9] = i * 9; d[i][10] = d[i][11] = 200 - i; d[i][12] = d[i][13] = 7; }
	for (how = 0; how < 3; how++) {
		GLuint pr = 0; (void)pr;
		glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
		if (how == 1) glTexStorage2D(GL_TEXTURE_2D, 1, 0x93B0, 36, 12);
		else glCompressedTexImage2D(GL_TEXTURE_2D, 0, 0x93B0, 36, 12, 0, 27 * 16, NULL);
		was = *made;
		if (how == 2) for (i = 0; i < 3; i++) sub(GL_TEXTURE_2D, 0, 0, i * 4, 36, 4, 0x93B0, 9 * 16, d[i * 9]);
		else sub(GL_TEXTURE_2D, 0, 0, 0, 36, 12, 0x93B0, 27 * 16, d);
		CK(glGetError() == 0, "a compressed picture (%d): a GL error", how);
		CK(*made - was == (how == 0), "a compressed picture (%d): made with its data %d times", how, *made - was);
		if (glGetError()) { }
		/* read by drawing it: ASTC can't be a framebuffer's */
		{
			const char *vs = "#version 300 es\nvoid main(){gl_Position=vec4(gl_VertexID==1?3.:-1.,gl_VertexID==2?3.:-1.,0,1);}";
			const char *fs = "#version 300 es\nprecision highp float;uniform sampler2D t;out vec4 c;void main(){c=texelFetch(t,ivec2(gl_FragCoord.xy),0);}";
			GLuint a = glCreateShader(GL_VERTEX_SHADER), b = glCreateShader(GL_FRAGMENT_SHADER), q = glCreateProgram();
			glShaderSource(a, 1, &vs, NULL); glCompileShader(a); glShaderSource(b, 1, &fs, NULL); glCompileShader(b);
			glAttachShader(q, a); glAttachShader(q, b); glLinkProgram(q); glUseProgram(q);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
			glGenFramebuffers(1, &f); glBindFramebuffer(GL_FRAMEBUFFER, 0); glDisable(GL_SCISSOR_TEST); glColorMask(1, 1, 1, 1);
			glViewport(0, 0, 36, 12); glDrawArrays(GL_TRIANGLES, 0, 3);
			for (i = 0; i < 27; i++) { glReadPixels(i % 9 * 4 + 1, i / 9 * 4 + 1, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p); if (p[0] != i * 9 || p[1] != 200 - i) break; }
			CK(i == 27, "a compressed picture (%d): block %d is wrong", how, i);
			glDeleteProgram(q); glDeleteFramebuffers(1, &f);
		}
		glDeleteTextures(1, &t);
	}
}
int main(int argc, char **argv)
{
	SDL_GLContext c; GLuint t, f; GLint v; GLfloat cc[4]; GLboolean cm[4];
	(void)argc; (void)argv;
	SDL_Init(SDL_INIT_VIDEO);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	w = SDL_CreateWindow("x", 0, 0, 640, 480, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN | SDL_WINDOW_HIDDEN);
	if (!w || !(c = SDL_GL_CreateContext(w))) { printf("portfit: skipped (no off-screen GL here: %s)\n", SDL_GetError()); return 0; }
	SDL_ShowWindow(w);
	see("as it is made", 1024, 768, 1024, 768);
	SDL_SetWindowFullscreen(w, 0); see("out of full screen", 1024, 768, 1024, 768);
	SDL_SetWindowSize(w, 960, 540); see("960x540", 960, 540, 1024, 576);
	SDL_SetWindowSize(w, 640, 480); see("640x480", 640, 480, 1024, 768);
	SDL_SetWindowSize(w, 240, 320); see("240x320", 240, 320, 576, 768);
	SDL_SetWindowSize(w, 1280, 720); see("1280x720", 1024, 576, 1024, 576);
	SDL_SetWindowSize(w, 1024, 768); see("back to the screen's", 1024, 768, 1024, 768);
	SDL_SetWindowFullscreen(w, SDL_WINDOW_FULLSCREEN_DESKTOP); see("full screen", 1024, 768, 1024, 768);
	SDL_SetWindowSize(w, 1920, 1080); SDL_SetWindowFullscreen(w, 0); see("a large size set in full screen", 1024, 768, 1024, 768);
	/* the game's own GL state is as it left it */
	SDL_SetWindowSize(w, 320, 240); draw(320, 240);
	glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 8, 8, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glGenFramebuffers(1, &f); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, f); glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t, 0);
	glEnable(GL_SCISSOR_TEST); glScissor(1, 2, 3, 4); glClearColor(.25f, .5f, .75f, 1); glColorMask(1, 0, 1, 0);
	SDL_GL_SwapWindow(w);
	glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &v); CK(v == (GLint)f, "the game's draw framebuffer lost");
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &v); CK(v == 0, "the game's read framebuffer lost");
	glGetIntegerv(GL_RENDERBUFFER_BINDING, &v); CK(v == 0, "the game's renderbuffer lost");
	glGetFloatv(GL_COLOR_CLEAR_VALUE, cc); CK(cc[0] == .25f && cc[2] == .75f, "the game's clear color lost");
	glGetBooleanv(GL_COLOR_WRITEMASK, cm); CK(cm[0] && !cm[1] && cm[2] && !cm[3], "the game's color mask lost");
	CK(glIsEnabled(GL_SCISSOR_TEST), "the game's scissor lost");
	CK(at(5, 5) == 0xff0000 && at(1019, 763) == 0x00ff00, "with the game's state set: not filled (%06x %06x)", at(5, 5), at(1019, 763));
	/* a context made again, and two in turn */
	{
		SDL_GLContext c2;
		int *made = dlsym(RTLD_DEFAULT, "portfit_made");
		SDL_GL_DeleteContext(c); c = SDL_GL_CreateContext(w);
		see("a context made again", 320, 240, 1024, 768);
		c2 = SDL_GL_CreateContext(w); see("a second context", 320, 240, 1024, 768);
		SDL_GL_MakeCurrent(w, c); see("the first again", 320, 240, 1024, 768);
		SDL_GL_DeleteContext(c2);
		CK(made, "the check: its shim isn't there");
		if (made) picture(made);
	}
	if (!fails) puts("portfit: ok");
	return fails != 0;
}

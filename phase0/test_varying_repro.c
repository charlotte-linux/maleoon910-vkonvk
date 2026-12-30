#define _GNU_SOURCE
#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef void *EGLDisplay;
typedef void *EGLConfig;
typedef void *EGLContext;
typedef void *EGLSurface;
typedef int32_t EGLint;
typedef unsigned int EGLBoolean;
typedef unsigned int EGLenum;
typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;
typedef int GLsizei;
typedef float GLfloat;
typedef unsigned char GLboolean;

#define EGL_NO_DISPLAY ((EGLDisplay)0)
#define EGL_NO_CONTEXT ((EGLContext)0)
#define EGL_NO_SURFACE ((EGLSurface)0)
#define EGL_NONE 0x3038
#define EGL_SURFACE_TYPE 0x3033
#define EGL_PBUFFER_BIT 0x0001
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_ES2_BIT 0x0004
#define EGL_RED_SIZE 0x3024
#define EGL_GREEN_SIZE 0x3023
#define EGL_BLUE_SIZE 0x3022
#define EGL_ALPHA_SIZE 0x3021
#define EGL_CONTEXT_CLIENT_VERSION 0x3098
#define EGL_OPENGL_ES_API 0x30A0
#define EGL_VENDOR 0x3053
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD

#define GL_VENDOR 0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_TEXTURE_2D 0x0DE1
#define GL_RGBA 0x1908
#define GL_UNSIGNED_BYTE 0x1401
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_NEAREST 0x2600
#define GL_FRAMEBUFFER 0x8D40
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_ARRAY_BUFFER 0x8892
#define GL_STATIC_DRAW 0x88E4
#define GL_FLOAT 0x1406
#define GL_TRIANGLES 0x0004

struct test_case {
	const char *name;
	const char *vsrc;
	const char *fsrc;
	unsigned char exp[4];
};

static const struct test_case g_cases[] = {
	{
		"1_vec4_all_used",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying vec4 vCol;\n"
		"void main() { vCol = vec4(aCol, aPos.x * 0.001 + 1.0); gl_Position = vec4(aPos, 0.0, 1.0); }\n",
		"precision mediump float; varying vec4 vCol; uniform float uAlpha;\n"
		"void main() { gl_FragColor = vec4(vCol.x, vCol.y, vCol.z, vCol.w * 0.0001 + uAlpha); }\n",
		{ 127, 64, 64, 191 }
	},
	{
		"2_vec4_w_in_x_unused_alpha",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying vec4 vCol;\n"
		"void main() { vCol = vec4(aCol, aPos.x * 0.001 + 1.0); gl_Position = vec4(aPos, 0.0, 1.0); }\n",
		"precision mediump float; varying vec4 vCol; uniform float uAlpha;\n"
		"void main() { gl_FragColor = vec4(vCol.x + vCol.w * 0.000001, vCol.y, vCol.z, uAlpha); }\n",
		{ 127, 64, 64, 191 }
	},
	{
		"3_varying_vec3_es2gears_pattern",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying vec3 vCol;\n"
		"void main() { vCol = aCol; gl_Position = vec4(aPos, 0.0, 1.0); }\n",
		"precision mediump float; varying vec3 vCol; uniform float uAlpha;\n"
		"void main() { gl_FragColor = vec4(vCol, uAlpha); }\n",
		{ 127, 64, 64, 191 }
	},
	{
		"4_varying_vec3_highp",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying highp vec3 vCol;\n"
		"void main() { vCol = aCol; gl_Position = vec4(aPos, 0.0, 1.0); }\n",
		"precision highp float; varying highp vec3 vCol; uniform highp float uAlpha;\n"
		"void main() { gl_FragColor = vec4(vCol, uAlpha); }\n",
		{ 127, 64, 64, 191 }
	},
	{
		"5_varying_float",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying float vR;\n"
		"void main() { vR = aCol.r; gl_Position = vec4(aPos, 0.0, 1.0); }\n",
		"precision mediump float; varying float vR; uniform float uAlpha;\n"
		"void main() { gl_FragColor = vec4(vR, 0.25, 0.5, uAlpha); }\n",
		{ 127, 64, 128, 191 }
	},
};

int main(void) {
	void *egl = dlopen("libEGL.so.1", RTLD_NOW);
	void *gl = dlopen("libGLESv2.so.2", RTLD_NOW);
	if (!egl || !gl) { fprintf(stderr, "dlopen failed: %s\n", dlerror()); return 1; }

	EGLDisplay (*p_eglGetPlatformDisplay)(EGLenum, void*, const intptr_t*) = dlsym(egl, "eglGetPlatformDisplay");
	EGLBoolean (*p_eglInitialize)(EGLDisplay, EGLint*, EGLint*) = dlsym(egl, "eglInitialize");
	EGLBoolean (*p_eglBindAPI)(EGLenum) = dlsym(egl, "eglBindAPI");
	EGLBoolean (*p_eglChooseConfig)(EGLDisplay, const EGLint*, EGLConfig*, EGLint, EGLint*) = dlsym(egl, "eglChooseConfig");
	EGLContext (*p_eglCreateContext)(EGLDisplay, EGLConfig, EGLContext, const EGLint*) = dlsym(egl, "eglCreateContext");
	EGLBoolean (*p_eglMakeCurrent)(EGLDisplay, EGLSurface, EGLSurface, EGLContext) = dlsym(egl, "eglMakeCurrent");
	EGLBoolean (*p_eglDestroyContext)(EGLDisplay, EGLContext) = dlsym(egl, "eglDestroyContext");
	EGLBoolean (*p_eglTerminate)(EGLDisplay) = dlsym(egl, "eglTerminate");

	const unsigned char* (*p_glGetString)(GLenum) = dlsym(gl, "glGetString");
	void (*p_glGenTextures)(GLsizei, GLuint*) = dlsym(gl, "glGenTextures");
	void (*p_glBindTexture)(GLenum, GLuint) = dlsym(gl, "glBindTexture");
	void (*p_glTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = dlsym(gl, "glTexImage2D");
	void (*p_glTexParameteri)(GLenum, GLenum, GLint) = dlsym(gl, "glTexParameteri");
	void (*p_glGenFramebuffers)(GLsizei, GLuint*) = dlsym(gl, "glGenFramebuffers");
	void (*p_glBindFramebuffer)(GLenum, GLuint) = dlsym(gl, "glBindFramebuffer");
	void (*p_glFramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint) = dlsym(gl, "glFramebufferTexture2D");
	void (*p_glViewport)(GLint, GLint, GLsizei, GLsizei) = dlsym(gl, "glViewport");
	void (*p_glClearColor)(GLfloat, GLfloat, GLfloat, GLfloat) = dlsym(gl, "glClearColor");
	void (*p_glClear)(uint32_t) = dlsym(gl, "glClear");
	GLuint (*p_glCreateShader)(GLenum) = dlsym(gl, "glCreateShader");
	void (*p_glShaderSource)(GLuint, GLsizei, const char**, const GLint*) = dlsym(gl, "glShaderSource");
	void (*p_glCompileShader)(GLuint) = dlsym(gl, "glCompileShader");
	GLuint (*p_glCreateProgram)(void) = dlsym(gl, "glCreateProgram");
	void (*p_glAttachShader)(GLuint, GLuint) = dlsym(gl, "glAttachShader");
	void (*p_glBindAttribLocation)(GLuint, GLuint, const char*) = dlsym(gl, "glBindAttribLocation");
	void (*p_glLinkProgram)(GLuint) = dlsym(gl, "glLinkProgram");
	void (*p_glUseProgram)(GLuint) = dlsym(gl, "glUseProgram");
	GLint (*p_glGetUniformLocation)(GLuint, const char*) = dlsym(gl, "glGetUniformLocation");
	void (*p_glUniform1f)(GLint, float) = dlsym(gl, "glUniform1f");
	void (*p_glGenBuffers)(GLsizei, GLuint*) = dlsym(gl, "glGenBuffers");
	void (*p_glBindBuffer)(GLenum, GLuint) = dlsym(gl, "glBindBuffer");
	void (*p_glBufferData)(GLenum, ptrdiff_t, const void*, GLenum) = dlsym(gl, "glBufferData");
	void (*p_glEnableVertexAttribArray)(GLuint) = dlsym(gl, "glEnableVertexAttribArray");
	void (*p_glVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void*) = dlsym(gl, "glVertexAttribPointer");
	void (*p_glDrawArrays)(GLenum, GLint, GLsizei) = dlsym(gl, "glDrawArrays");
	void (*p_glFinish)(void) = dlsym(gl, "glFinish");
	void (*p_glReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*) = dlsym(gl, "glReadPixels");

	EGLDisplay dpy = p_eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, NULL, NULL);
	EGLint maj = 0, min = 0;
	if (!p_eglInitialize(dpy, &maj, &min)) { fprintf(stderr, "eglInitialize failed\n"); return 1; }
	p_eglBindAPI(EGL_OPENGL_ES_API);
	EGLint cfg_attr[] = {
		EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
		EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
		EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
		EGL_NONE
	};
	EGLConfig cfg; EGLint ncfg = 0;
	p_eglChooseConfig(dpy, cfg_attr, &cfg, 1, &ncfg);
	EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
	EGLContext ctx = p_eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
	if (!ctx || !p_eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
		fprintf(stderr, "ctx failed\n"); return 1;
	}
	printf("Renderer: %s (%s)\n", p_glGetString(GL_RENDERER), p_glGetString(GL_VERSION));

	GLuint tex = 0, fbo = 0;
	p_glGenTextures(1, &tex);
	p_glBindTexture(GL_TEXTURE_2D, tex);
	p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 128, 128, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	p_glGenFramebuffers(1, &fbo);
	p_glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
	p_glViewport(0, 0, 128, 128);

	float pos[] = { 0.0f, 0.6f, -0.6f, -0.6f, 0.6f, -0.6f };
	float cols[] = { 1,0,0,1, 0,1,0,1, 0,0,1,1 };
	GLuint vbo_pos = 0, vbo_col = 0;
	p_glGenBuffers(1, &vbo_pos);
	p_glBindBuffer(GL_ARRAY_BUFFER, vbo_pos);
	p_glBufferData(GL_ARRAY_BUFFER, sizeof(pos), pos, GL_STATIC_DRAW);
	p_glEnableVertexAttribArray(0);
	p_glVertexAttribPointer(0, 2, GL_FLOAT, 0, 8, (void*)0);

	p_glGenBuffers(1, &vbo_col);
	p_glBindBuffer(GL_ARRAY_BUFFER, vbo_col);
	p_glBufferData(GL_ARRAY_BUFFER, sizeof(cols), cols, GL_STATIC_DRAW);
	p_glEnableVertexAttribArray(1);
	p_glVertexAttribPointer(1, 3, GL_FLOAT, 0, 16, (void*)0);

	int fails = 0;
	for (size_t i = 0; i < sizeof(g_cases)/sizeof(g_cases[0]); i++) {
		const struct test_case *tc = &g_cases[i];
		const char *vs_s = tc->vsrc, *fs_s = tc->fsrc;
		GLuint vs = p_glCreateShader(GL_VERTEX_SHADER);
		p_glShaderSource(vs, 1, &vs_s, NULL); p_glCompileShader(vs);
		GLuint fs = p_glCreateShader(GL_FRAGMENT_SHADER);
		p_glShaderSource(fs, 1, &fs_s, NULL); p_glCompileShader(fs);
		GLuint prog = p_glCreateProgram();
		p_glAttachShader(prog, vs); p_glAttachShader(prog, fs);
		p_glBindAttribLocation(prog, 0, "aPos");
		p_glBindAttribLocation(prog, 1, "aCol");
		p_glLinkProgram(prog);
		p_glUseProgram(prog);
		GLint loc = p_glGetUniformLocation(prog, "uAlpha");
		if (loc >= 0) p_glUniform1f(loc, 0.75f);

		p_glClearColor(0.1f, 0.2f, 0.8f, 1.0f);
		p_glClear(GL_COLOR_BUFFER_BIT);
		p_glDrawArrays(GL_TRIANGLES, 0, 3);
		p_glFinish();

		unsigned char px[4] = {0};
		p_glReadPixels(64, 64, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
		int ok = 1;
		for (int c = 0; c < 4; c++) {
			int d = (int)px[c] - (int)tc->exp[c];
			if (d < -4 || d > 4) ok = 0;
		}
		if (!ok) fails++;
		printf("  %-32s got=(%3u,%3u,%3u,%3u) exp=(%3u,%3u,%3u,%3u) %s\n",
			tc->name, px[0], px[1], px[2], px[3],
			tc->exp[0], tc->exp[1], tc->exp[2], tc->exp[3],
			ok ? "PASS" : "FAIL");
	}

	p_eglDestroyContext(dpy, ctx);
	p_eglTerminate(dpy);
	return fails ? 2 : 0;
}

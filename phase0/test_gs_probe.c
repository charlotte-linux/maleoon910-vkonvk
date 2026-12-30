#define _GNU_SOURCE
#include <dlfcn.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* Tests Desktop OpenGL primitives (GL_QUADS / GL_POLYGON / GL_POINTS with point sprite)
 * where Mesa Zink may emit auto-generated Geometry Shaders, to test whether
 * BiSheng GS crashes at OPT=2 / OPT=1 / OPT=0. */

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

#define EGL_NO_CONTEXT ((EGLContext)0)
#define EGL_NO_SURFACE ((EGLSurface)0)
#define EGL_NONE 0x3038
#define EGL_SURFACE_TYPE 0x3033
#define EGL_PBUFFER_BIT 0x0001
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_BIT 0x0008
#define EGL_RED_SIZE 0x3024
#define EGL_GREEN_SIZE 0x3023
#define EGL_BLUE_SIZE 0x3022
#define EGL_ALPHA_SIZE 0x3021
#define EGL_OPENGL_API 0x30A2
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD

#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_TEXTURE_2D 0x0DE1
#define GL_RGBA 0x1908
#define GL_UNSIGNED_BYTE 0x1401
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_NEAREST 0x2600
#define GL_FRAMEBUFFER 0x8D40
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_POINTS 0x0000
#define GL_LINES 0x0001
#define GL_LINE_LOOP 0x0002
#define GL_QUADS 0x0007
#define GL_POLYGON 0x0009
#define GL_POINT_SPRITE 0x8861

int main(void) {
	void *egl = dlopen("libEGL.so.1", RTLD_NOW);
	void *gl = dlopen("libGL.so.1", RTLD_NOW);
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
	void (*p_glBegin)(GLenum) = dlsym(gl, "glBegin");
	void (*p_glEnd)(void) = dlsym(gl, "glEnd");
	void (*p_glColor3f)(GLfloat, GLfloat, GLfloat) = dlsym(gl, "glColor3f");
	void (*p_glVertex2f)(GLfloat, GLfloat) = dlsym(gl, "glVertex2f");
	void (*p_glPointSize)(GLfloat) = dlsym(gl, "glPointSize");
	void (*p_glLineWidth)(GLfloat) = dlsym(gl, "glLineWidth");
	void (*p_glEnable)(GLenum) = dlsym(gl, "glEnable");
	void (*p_glFinish)(void) = dlsym(gl, "glFinish");
	void (*p_glReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*) = dlsym(gl, "glReadPixels");

	EGLDisplay dpy = p_eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, NULL, NULL);
	EGLint maj = 0, min = 0;
	if (!p_eglInitialize(dpy, &maj, &min)) { fprintf(stderr, "eglInit failed\n"); return 1; }
	p_eglBindAPI(EGL_OPENGL_API);
	EGLint cfg_attr[] = {
		EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
		EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE
	};
	EGLConfig cfg; EGLint ncfg = 0;
	p_eglChooseConfig(dpy, cfg_attr, &cfg, 1, &ncfg);
	EGLContext ctx = p_eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, NULL);
	if (!ctx || !p_eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
		fprintf(stderr, "GL ctx failed\n"); return 1;
	}
	printf("Desktop GL: %s | %s\n", p_glGetString(GL_RENDERER), p_glGetString(GL_VERSION));

	GLuint rt = 0, fbo = 0;
	p_glGenTextures(1, &rt); p_glBindTexture(GL_TEXTURE_2D, rt);
	p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	p_glGenFramebuffers(1, &fbo); p_glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rt, 0);
	p_glViewport(0, 0, 64, 64);

	/* 1. GL_QUADS */
	p_glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	p_glClear(GL_COLOR_BUFFER_BIT);
	p_glBegin(GL_QUADS);
	p_glColor3f(0.8f, 0.4f, 0.2f);
	p_glVertex2f(-0.5f, -0.5f); p_glVertex2f(0.5f, -0.5f);
	p_glVertex2f(0.5f, 0.5f); p_glVertex2f(-0.5f, 0.5f);
	p_glEnd();
	p_glFinish();
	unsigned char px[4] = {0};
	p_glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
	printf("  GL_QUADS       center=(%3u,%3u,%3u,%3u) expect=(204,102, 51,255)\n", px[0],px[1],px[2],px[3]);

	/* 2. GL_POLYGON (5-gon) */
	p_glClear(GL_COLOR_BUFFER_BIT);
	p_glBegin(GL_POLYGON);
	p_glColor3f(0.2f, 0.8f, 0.4f);
	p_glVertex2f(-0.4f,-0.5f); p_glVertex2f(0.4f,-0.5f); p_glVertex2f(0.6f,0.1f);
	p_glVertex2f(0.0f,0.6f); p_glVertex2f(-0.6f,0.1f);
	p_glEnd();
	p_glFinish();
	p_glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
	printf("  GL_POLYGON     center=(%3u,%3u,%3u,%3u) expect=( 51,204,102,255)\n", px[0],px[1],px[2],px[3]);

	/* 3. GL_POINTS with large point size (often triggers Zink GS point-coord lowering) */
	p_glClear(GL_COLOR_BUFFER_BIT);
	p_glEnable(GL_POINT_SPRITE);
	p_glPointSize(32.0f);
	p_glBegin(GL_POINTS);
	p_glColor3f(0.3f, 0.5f, 0.9f);
	p_glVertex2f(0.0f, 0.0f);
	p_glEnd();
	p_glFinish();
	p_glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
	printf("  GL_POINTS(32)  center=(%3u,%3u,%3u,%3u) expect=( 77,128,230,255)\n", px[0],px[1],px[2],px[3]);

	/* 4. Wide GL_LINE_LOOP */
	p_glClear(GL_COLOR_BUFFER_BIT);
	p_glLineWidth(8.0f);
	p_glBegin(GL_LINE_LOOP);
	p_glColor3f(0.9f, 0.2f, 0.7f);
	p_glVertex2f(-0.8f, 0.0f); p_glVertex2f(0.8f, 0.0f); p_glVertex2f(0.0f, 0.8f);
	p_glEnd();
	p_glFinish();
	p_glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
	printf("  GL_LINE_LOOP   center=(%3u,%3u,%3u,%3u)\n", px[0],px[1],px[2],px[3]);

	p_eglDestroyContext(dpy, ctx);
	p_eglTerminate(dpy);
	return 0;
}

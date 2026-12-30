#define _GNU_SOURCE
#include <dlfcn.h>
#include <math.h>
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
#define EGL_DEPTH_SIZE 0x3025
#define EGL_CONTEXT_CLIENT_VERSION 0x3098
#define EGL_OPENGL_ES_API 0x30A0
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD

#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_RGBA 0x1908
#define GL_UNSIGNED_BYTE 0x1401
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_LINEAR 0x2601
#define GL_NEAREST 0x2600
#define GL_FRAMEBUFFER 0x8D40
#define GL_RENDERBUFFER 0x8D41
#define GL_DEPTH_COMPONENT16 0x81A5
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_DEPTH_TEST 0x0B71
#define GL_BLEND 0x0BE2
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_ARRAY_BUFFER 0x8892
#define GL_STATIC_DRAW 0x88E4
#define GL_FLOAT 0x1406
#define GL_TRIANGLES 0x0004

struct stress_case {
	const char *name;
	const char *vsrc;
	const char *fsrc;
	int use_blend;
	int use_tex;
};

static const struct stress_case g_cases[] = {
	{
		"01_es2gears_lit_vec3",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"uniform mat4 uMVP; varying vec3 vColor;\n"
		"void main() {\n"
		"  vec3 N = normalize(vec3(aPos.x, aPos.y, 1.0));\n"
		"  vec3 L = normalize(vec3(0.3, 0.5, 0.8));\n"
		"  float diff = max(dot(N, L), 0.2);\n"
		"  vColor = aCol * diff;\n"
		"  gl_Position = uMVP * vec4(aPos, 0.0, 1.0);\n"
		"}\n",
		"precision mediump float; varying vec3 vColor;\n"
		"void main() { gl_FragColor = vec4(vColor, 1.0); }\n",
		0, 0
	},
	{
		"02_multi_varyings_mixed_types",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying float vF; varying vec2 vUV; varying vec3 vN; varying vec4 vC;\n"
		"void main() {\n"
		"  vF = 0.5 + 0.25 * aPos.x;\n"
		"  vUV = aPos * 0.5 + 0.5;\n"
		"  vN = normalize(vec3(aPos, 1.0));\n"
		"  vC = vec4(aCol, 0.8);\n"
		"  gl_Position = vec4(aPos, 0.0, 1.0);\n"
		"}\n",
		"precision mediump float;\n"
		"varying float vF; varying vec2 vUV; varying vec3 vN; varying vec4 vC;\n"
		"uniform float uAlpha;\n"
		"void main() {\n"
		"  float r = clamp(vF * vC.r + vUV.x * 0.2, 0.0, 1.0);\n"
		"  float g = clamp(vN.z * vC.g + vUV.y * 0.2, 0.0, 1.0);\n"
		"  float b = clamp(vC.b * uAlpha, 0.0, 1.0);\n"
		"  gl_FragColor = vec4(r, g, b, vC.a);\n"
		"}\n",
		0, 0
	},
	{
		"03_tex2d_bilinear_varying_vec2",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying vec2 vUV; varying vec3 vTint;\n"
		"void main() { vUV = aPos * 0.5 + 0.5; vTint = aCol; gl_Position = vec4(aPos, 0.0, 1.0); }\n",
		"precision mediump float;\n"
		"uniform sampler2D uTex; varying vec2 vUV; varying vec3 vTint;\n"
		"void main() {\n"
		"  vec4 t = texture2D(uTex, vUV);\n"
		"  gl_FragColor = vec4(mix(t.rgb, vTint, 0.35), 1.0);\n"
		"}\n",
		0, 1
	},
	{
		"04_loop_and_branch_kawase_blur",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying vec2 vUV;\n"
		"void main() { vUV = aPos * 0.5 + 0.5; gl_Position = vec4(aPos, 0.0, 1.0); }\n",
		"precision mediump float;\n"
		"uniform sampler2D uTex; varying vec2 vUV; uniform float uAlpha;\n"
		"void main() {\n"
		"  vec4 acc = vec4(0.0);\n"
		"  for (int i = -2; i <= 2; i++) {\n"
		"    float fi = float(i) * 0.02;\n"
		"    vec2 uv = clamp(vUV + vec2(fi, -fi), 0.0, 1.0);\n"
		"    acc += texture2D(uTex, uv);\n"
		"  }\n"
		"  acc /= 5.0;\n"
		"  if (vUV.x > 0.25) acc.rgb = acc.rgb * uAlpha + vec3(0.1, 0.05, 0.02);\n"
		"  gl_FragColor = vec4(acc.rgb, 1.0);\n"
		"}\n",
		0, 1
	},
	{
		"05_discard_and_trig_math",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying vec2 vP; varying vec3 vC;\n"
		"void main() { vP = aPos; vC = aCol; gl_Position = vec4(aPos, 0.0, 1.0); }\n",
		"precision highp float; varying vec2 vP; varying vec3 vC;\n"
		"void main() {\n"
		"  float d = length(vP);\n"
		"  if (d > 0.95) discard;\n"
		"  float s = 0.5 + 0.5 * sin(vP.x * 6.28318 + cos(vP.y * 3.14159));\n"
		"  gl_FragColor = vec4(vC.r * s, vC.g * (1.0 - s), vC.b, 1.0);\n"
		"}\n",
		0, 0
	},
	{
		"06_alpha_blend_over_clear",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying vec3 vC;\n"
		"void main() { vC = aCol; gl_Position = vec4(aPos, 0.0, 1.0); }\n",
		"precision mediump float; varying vec3 vC; uniform float uAlpha;\n"
		"void main() { gl_FragColor = vec4(vC, uAlpha); }\n",
		1, 0
	},
	{
		"07_mat3_normal_specular_phong",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying vec3 vWorldPos; varying vec3 vNormal; varying vec3 vAlbedo;\n"
		"void main() {\n"
		"  vWorldPos = vec3(aPos * 2.0, 0.0);\n"
		"  mat3 rot = mat3(0.866, -0.5, 0.0, 0.5, 0.866, 0.0, 0.0, 0.0, 1.0);\n"
		"  vNormal = normalize(rot * vec3(aPos.x, aPos.y, 1.5));\n"
		"  vAlbedo = aCol;\n"
		"  gl_Position = vec4(aPos, 0.0, 1.0);\n"
		"}\n",
		"precision highp float;\n"
		"varying vec3 vWorldPos; varying vec3 vNormal; varying vec3 vAlbedo;\n"
		"void main() {\n"
		"  vec3 N = normalize(vNormal);\n"
		"  vec3 L = normalize(vec3(1.0, 1.0, 2.0) - vWorldPos);\n"
		"  vec3 V = normalize(vec3(0.0, 0.0, 3.0) - vWorldPos);\n"
		"  vec3 H = normalize(L + V);\n"
		"  float diff = max(dot(N, L), 0.0);\n"
		"  float spec = pow(max(dot(N, H), 0.0), 16.0);\n"
		"  vec3 col = vAlbedo * (0.15 + 0.7 * diff) + vec3(spec * 0.4);\n"
		"  gl_FragColor = vec4(clamp(col, 0.0, 1.0), 1.0);\n"
		"}\n",
		0, 0
	},
	{
		"08_array_indexing_uniform_lut",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying vec2 vP; varying vec3 vC;\n"
		"void main() { vP = aPos; vC = aCol; gl_Position = vec4(aPos, 0.0, 1.0); }\n",
		"precision mediump float; varying vec2 vP; varying vec3 vC; uniform vec4 uPalette[4];\n"
		"void main() {\n"
		"  int idx = int(clamp(floor((vP.x + 1.0) * 2.0), 0.0, 3.0));\n"
		"  vec4 p = uPalette[idx];\n"
		"  gl_FragColor = vec4(mix(vC, p.rgb, 0.5), 1.0);\n"
		"}\n",
		0, 0
	},
	{
		"09_struct_varying_helpers",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying vec2 vUV; varying float vMask; varying vec3 vCol;\n"
		"vec3 tone(vec3 c) { return c / (c + vec3(0.5)); }\n"
		"void main() { vUV = aPos * 0.5 + 0.5; vMask = 0.75; vCol = tone(aCol); gl_Position = vec4(aPos, 0.0, 1.0); }\n",
		"precision mediump float; varying vec2 vUV; varying float vMask; varying vec3 vCol;\n"
		"struct Mat { vec3 base; float k; };\n"
		"vec3 eval(Mat m, vec2 uv) { return m.base * m.k + vec3(uv.x * 0.2, uv.y * 0.2, 0.1); }\n"
		"void main() {\n"
		"  Mat m = Mat(vCol, vMask);\n"
		"  gl_FragColor = vec4(clamp(eval(m, vUV), 0.0, 1.0), 1.0);\n"
		"}\n",
		0, 0
	},
	{
		"10_kwin_rounded_rect_sdf",
		"attribute vec2 aPos; attribute vec3 aCol;\n"
		"varying vec2 vCoord; varying vec3 vTint;\n"
		"void main() { vCoord = aPos * 64.0; vTint = aCol; gl_Position = vec4(aPos, 0.0, 1.0); }\n",
		"precision highp float; varying vec2 vCoord; varying vec3 vTint; uniform float uAlpha;\n"
		"float sdRoundBox(vec2 p, vec2 b, float r) {\n"
		"  vec2 q = abs(p) - b + vec2(r);\n"
		"  return min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - r;\n"
		"}\n"
		"void main() {\n"
		"  float d = sdRoundBox(vCoord, vec2(48.0, 48.0), 12.0);\n"
		"  float aa = 1.0 - smoothstep(-1.0, 1.0, d);\n"
		"  gl_FragColor = vec4(vTint * aa, aa * uAlpha);\n"
		"}\n",
		1, 0
	},
};

int main(int argc, char **argv) {
	int dump_golden = (argc > 1 && strcmp(argv[1], "--dump") == 0);
	const char *golden_file = (argc > 2) ? argv[2] : NULL;

	void *egl = dlopen("libEGL.so.1", RTLD_NOW);
	void *gl = dlopen("libGLESv2.so.2", RTLD_NOW);
	if (!egl || !gl) { fprintf(stderr, "dlopen failed\n"); return 1; }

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
	void (*p_glActiveTexture)(GLenum) = dlsym(gl, "glActiveTexture");
	void (*p_glTexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*) = dlsym(gl, "glTexImage2D");
	void (*p_glTexParameteri)(GLenum, GLenum, GLint) = dlsym(gl, "glTexParameteri");
	void (*p_glGenFramebuffers)(GLsizei, GLuint*) = dlsym(gl, "glGenFramebuffers");
	void (*p_glBindFramebuffer)(GLenum, GLuint) = dlsym(gl, "glBindFramebuffer");
	void (*p_glFramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint) = dlsym(gl, "glFramebufferTexture2D");
	void (*p_glViewport)(GLint, GLint, GLsizei, GLsizei) = dlsym(gl, "glViewport");
	void (*p_glClearColor)(GLfloat, GLfloat, GLfloat, GLfloat) = dlsym(gl, "glClearColor");
	void (*p_glClear)(uint32_t) = dlsym(gl, "glClear");
	void (*p_glEnable)(GLenum) = dlsym(gl, "glEnable");
	void (*p_glDisable)(GLenum) = dlsym(gl, "glDisable");
	void (*p_glBlendFunc)(GLenum, GLenum) = dlsym(gl, "glBlendFunc");
	GLuint (*p_glCreateShader)(GLenum) = dlsym(gl, "glCreateShader");
	void (*p_glShaderSource)(GLuint, GLsizei, const char**, const GLint*) = dlsym(gl, "glShaderSource");
	void (*p_glCompileShader)(GLuint) = dlsym(gl, "glCompileShader");
	GLuint (*p_glCreateProgram)(void) = dlsym(gl, "glCreateProgram");
	void (*p_glAttachShader)(GLuint, GLuint) = dlsym(gl, "glAttachShader");
	void (*p_glBindAttribLocation)(GLuint, GLuint, const char*) = dlsym(gl, "glBindAttribLocation");
	void (*p_glLinkProgram)(GLuint) = dlsym(gl, "glLinkProgram");
	void (*p_glGetProgramiv)(GLuint, GLenum, GLint*) = dlsym(gl, "glGetProgramiv");
	void (*p_glUseProgram)(GLuint) = dlsym(gl, "glUseProgram");
	GLint (*p_glGetUniformLocation)(GLuint, const char*) = dlsym(gl, "glGetUniformLocation");
	void (*p_glUniform1f)(GLint, float) = dlsym(gl, "glUniform1f");
	void (*p_glUniform1i)(GLint, GLint) = dlsym(gl, "glUniform1i");
	void (*p_glUniform4fv)(GLint, GLsizei, const float*) = dlsym(gl, "glUniform4fv");
	void (*p_glUniformMatrix4fv)(GLint, GLsizei, GLboolean, const float*) = dlsym(gl, "glUniformMatrix4fv");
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
	if (!p_eglInitialize(dpy, &maj, &min)) return 1;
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
	if (!ctx || !p_eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) return 1;
	printf("Renderer: %s (%s)\n", p_glGetString(GL_RENDERER), p_glGetString(GL_VERSION));

	/* Render target FBO 128x128 */
	GLuint rt = 0, fbo = 0;
	p_glGenTextures(1, &rt);
	p_glBindTexture(GL_TEXTURE_2D, rt);
	p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 128, 128, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	p_glGenFramebuffers(1, &fbo);
	p_glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rt, 0);
	p_glViewport(0, 0, 128, 128);

	/* Sampled texture 64x64 gradient */
	unsigned char tdata[64*64*4];
	for (int y = 0; y < 64; y++)
		for (int x = 0; x < 64; x++) {
			int i = (y*64 + x)*4;
			tdata[i+0] = (unsigned char)(x * 4);
			tdata[i+1] = (unsigned char)(y * 4);
			tdata[i+2] = (unsigned char)(255 - x * 2);
			tdata[i+3] = 255;
		}
	GLuint stex = 0;
	p_glGenTextures(1, &stex);
	p_glActiveTexture(GL_TEXTURE0);
	p_glBindTexture(GL_TEXTURE_2D, stex);
	p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, tdata);
	p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	/* Full-screen quad (2 tris) */
	float pos[] = { -0.8f,-0.8f, 0.8f,-0.8f, 0.8f,0.8f,  -0.8f,-0.8f, 0.8f,0.8f, -0.8f,0.8f };
	float cols[] = { 1,0,0,1, 0,1,0,1, 0,0,1,1,  1,0,0,1, 0,0,1,1, 1,1,0,1 };
	GLuint vp = 0, vc = 0;
	p_glGenBuffers(1, &vp); p_glBindBuffer(GL_ARRAY_BUFFER, vp);
	p_glBufferData(GL_ARRAY_BUFFER, sizeof(pos), pos, GL_STATIC_DRAW);
	p_glEnableVertexAttribArray(0); p_glVertexAttribPointer(0, 2, GL_FLOAT, 0, 8, (void*)0);
	p_glGenBuffers(1, &vc); p_glBindBuffer(GL_ARRAY_BUFFER, vc);
	p_glBufferData(GL_ARRAY_BUFFER, sizeof(cols), cols, GL_STATIC_DRAW);
	p_glEnableVertexAttribArray(1); p_glVertexAttribPointer(1, 3, GL_FLOAT, 0, 16, (void*)0);

	size_t ncases = sizeof(g_cases)/sizeof(g_cases[0]);
	unsigned char golden[16][12];
	memset(golden, 0, sizeof(golden));
	FILE *gf = NULL;
	if (!dump_golden && golden_file) {
		gf = fopen(golden_file, "rb");
		if (gf) { fread(golden, 1, sizeof(golden), gf); fclose(gf); }
	}

	int fails = 0;
	float ident[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
	float pal[16] = {1,0.2f,0.1f,1, 0.2f,1,0.3f,1, 0.1f,0.4f,1,1, 0.9f,0.8f,0.2f,1};

	for (size_t i = 0; i < ncases; i++) {
		const struct stress_case *tc = &g_cases[i];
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
		GLint ok = 0; p_glGetProgramiv(prog, GL_LINK_STATUS, &ok);
		if (!ok) { printf("  %-32s LINK FAIL\n", tc->name); fails++; continue; }

		p_glUseProgram(prog);
		GLint l;
		if ((l = p_glGetUniformLocation(prog, "uAlpha")) >= 0) p_glUniform1f(l, 0.75f);
		if ((l = p_glGetUniformLocation(prog, "uTex")) >= 0) p_glUniform1i(l, 0);
		if ((l = p_glGetUniformLocation(prog, "uMVP")) >= 0) p_glUniformMatrix4fv(l, 1, 0, ident);
		if ((l = p_glGetUniformLocation(prog, "uPalette")) >= 0) p_glUniform4fv(l, 4, pal);

		if (tc->use_blend) { p_glEnable(GL_BLEND); p_glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); }
		else p_glDisable(GL_BLEND);

		p_glClearColor(0.1f, 0.2f, 0.4f, 1.0f);
		p_glClear(GL_COLOR_BUFFER_BIT);
		p_glDrawArrays(GL_TRIANGLES, 0, 6);
		p_glFinish();

		unsigned char s[12];
		p_glReadPixels(48, 48, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &s[0]);
		p_glReadPixels(64, 64, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &s[4]);
		p_glReadPixels(80, 80, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &s[8]);

		if (dump_golden) {
			memcpy(golden[i], s, 12);
			printf("  %-32s golden=(%3u,%3u,%3u,%3u) (%3u,%3u,%3u,%3u) (%3u,%3u,%3u,%3u)\n",
				tc->name, s[0],s[1],s[2],s[3], s[4],s[5],s[6],s[7], s[8],s[9],s[10],s[11]);
		} else {
			int max_err = 0;
			for (int k = 0; k < 12; k++) {
				int d = abs((int)s[k] - (int)golden[i][k]);
				if (d > max_err) max_err = d;
			}
			int pass = (max_err <= 4);
			if (!pass) fails++;
			printf("  %-32s max_err=%3d center=(%3u,%3u,%3u,%3u) ref=(%3u,%3u,%3u,%3u) %s\n",
				tc->name, max_err, s[4],s[5],s[6],s[7],
				golden[i][4],golden[i][5],golden[i][6],golden[i][7],
				pass ? "PASS" : "FAIL");
		}
	}

	if (dump_golden && golden_file) {
		gf = fopen(golden_file, "wb");
		if (gf) { fwrite(golden, 1, sizeof(golden), gf); fclose(gf); }
	}

	p_eglDestroyContext(dpy, ctx);
	p_eglTerminate(dpy);
	return fails ? 2 : 0;
}

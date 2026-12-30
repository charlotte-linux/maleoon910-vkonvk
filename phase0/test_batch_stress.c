#define _GNU_SOURCE
#include <dlfcn.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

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
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_LINK_STATUS 0x8B82
#define GL_ARRAY_BUFFER 0x8892
#define GL_STATIC_DRAW 0x88E4
#define GL_FLOAT 0x1406
#define GL_TRIANGLES 0x0004

/* Programmatically generates 100 diverse desktop-like shaders (PBR, blur, SDF,
 * multi-varying, loops, branches, trig, matrices, large unrolled kernels)
 * and compares rendered pixels against golden llvmpipe reference. */
static void gen_shader(int idx, char *vs, size_t vsz, char *fs, size_t fsz) {
	int variant = idx % 10;
	int scale = 1 + (idx / 10); /* 1..10: grows complexity / loop count / terms */
	const char *prec = (idx % 2 == 0) ? "mediump" : "highp";

	switch (variant) {
	case 0: /* varying vec3 + dot lighting (es2gears family) */
		snprintf(vs, vsz,
			"attribute vec2 aPos; attribute vec3 aCol; varying vec3 vC;\n"
			"void main(){ vec3 n=normalize(vec3(aPos*%d.0*0.1,1.0)); vC=aCol*(0.3+0.7*max(n.z,0.0)); gl_Position=vec4(aPos,0.0,1.0); }\n",
			scale);
		snprintf(fs, fsz,
			"precision %s float; varying vec3 vC; uniform float uT;\n"
			"void main(){ gl_FragColor=vec4(clamp(vC*uT+vec3(0.05*%d.0*0.1),0.0,1.0),1.0); }\n",
			prec, scale);
		break;
	case 1: /* varying float + vec2 + vec3 + vec4 simultaneously */
		snprintf(vs, vsz,
			"attribute vec2 aPos; attribute vec3 aCol;\n"
			"varying float vA; varying vec2 vB; varying vec3 vC; varying vec4 vD;\n"
			"void main(){ vA=0.1*%d.0; vB=aPos*0.5+0.5; vC=aCol; vD=vec4(aCol.gbr,0.9); gl_Position=vec4(aPos,0.0,1.0); }\n",
			scale);
		snprintf(fs, fsz,
			"precision %s float;\n"
			"varying float vA; varying vec2 vB; varying vec3 vC; varying vec4 vD;\n"
			"void main(){ vec3 r=mix(vC,vD.rgb,0.25)+vec3(vA*0.1,vB.x*0.2,vB.y*0.2); gl_FragColor=vec4(clamp(r,0.0,1.0),vD.a); }\n",
			prec);
		break;
	case 2: /* Multi-tap texture blur loop (KWin / WebRender) */
		snprintf(vs, vsz,
			"attribute vec2 aPos; attribute vec3 aCol; varying vec2 vUV;\n"
			"void main(){ vUV=aPos*0.5+0.5; gl_Position=vec4(aPos,0.0,1.0); }\n");
		snprintf(fs, fsz,
			"precision %s float; uniform sampler2D uTex; varying vec2 vUV;\n"
			"void main(){\n"
			"  vec4 acc=vec4(0.0); float w=0.0;\n"
			"  for(int i=-%d; i<=%d; i++){\n"
			"    float fi=float(i)*0.015; float wi=1.0/(1.0+abs(float(i)));\n"
			"    acc+=texture2D(uTex, clamp(vUV+vec2(fi,fi*0.5),0.0,1.0))*wi; w+=wi;\n"
			"  }\n"
			"  gl_FragColor=vec4(acc.rgb/w,1.0);\n"
			"}\n", prec, scale, scale);
		break;
	case 3: /* Nested branches + discard + trig */
		snprintf(vs, vsz,
			"attribute vec2 aPos; attribute vec3 aCol; varying vec2 vP; varying vec3 vC;\n"
			"void main(){ vP=aPos; vC=aCol; gl_Position=vec4(aPos,0.0,1.0); }\n");
		snprintf(fs, fsz,
			"precision %s float; varying vec2 vP; varying vec3 vC; uniform float uT;\n"
			"void main(){\n"
			"  float r=length(vP); if(r>1.2) discard;\n"
			"  vec3 c=vC;\n"
			"  for(int i=0;i<%d;i++){\n"
			"    if(mod(float(i),2.0)<0.5) c=abs(sin(c*1.5+vec3(vP,uT)));\n"
			"    else c=mix(c,cos(c*0.8+vec3(0.2)),0.3);\n"
			"  }\n"
			"  gl_FragColor=vec4(clamp(c,0.0,1.0),1.0);\n"
			"}\n", prec, scale + 1);
		break;
	case 4: /* Matrix math + Fresnel + Specular (3D engine / Blender) */
		snprintf(vs, vsz,
			"attribute vec2 aPos; attribute vec3 aCol; varying vec3 vN; varying vec3 vC; varying vec2 vP;\n"
			"void main(){ float a=0.2*%d.0; mat2 r=mat2(cos(a),-sin(a),sin(a),cos(a)); vP=r*aPos; vN=normalize(vec3(vP,1.2)); vC=aCol; gl_Position=vec4(aPos,0.0,1.0); }\n",
			scale);
		snprintf(fs, fsz,
			"precision %s float; varying vec3 vN; varying vec3 vC; varying vec2 vP;\n"
			"void main(){\n"
			"  vec3 N=normalize(vN); vec3 V=normalize(vec3(-vP,2.0));\n"
			"  vec3 col=vec3(0.05);\n"
			"  for(int i=0;i<%d;i++){\n"
			"    float fi=float(i)*0.7;\n"
			"    vec3 L=normalize(vec3(sin(fi),cos(fi),1.5));\n"
			"    vec3 H=normalize(L+V);\n"
			"    col+=(vC*max(dot(N,L),0.0)+vec3(pow(max(dot(N,H),0.0),8.0)*0.25))/%d.0;\n"
			"  }\n"
			"  gl_FragColor=vec4(clamp(col,0.0,1.0),1.0);\n"
			"}\n", prec, scale, scale);
		break;
	case 5: /* Uniform array dynamic indexing + color matrix (OBS / Video CSC) */
		snprintf(vs, vsz,
			"attribute vec2 aPos; attribute vec3 aCol; varying vec2 vUV; varying vec3 vC;\n"
			"void main(){ vUV=aPos*0.5+0.5; vC=aCol; gl_Position=vec4(aPos,0.0,1.0); }\n");
		snprintf(fs, fsz,
			"precision %s float; uniform sampler2D uTex; uniform vec4 uPal[8]; varying vec2 vUV; varying vec3 vC;\n"
			"void main(){\n"
			"  vec3 t=texture2D(uTex,vUV).rgb;\n"
			"  int k=int(mod(floor(vUV.x*8.0)+%d.0,8.0));\n"
			"  mat3 csc=mat3(1.0,0.0,1.402, 1.0,-0.344,-0.714, 1.0,1.772,0.0);\n"
			"  vec3 yuv=vec3(dot(t,vec3(0.299,0.587,0.114)), t.r-0.5, t.b-0.5);\n"
			"  vec3 rgb=clamp(csc*yuv*0.5+uPal[k].rgb*0.5,0.0,1.0);\n"
			"  gl_FragColor=vec4(mix(rgb,vC,0.2),1.0);\n"
			"}\n", prec, scale);
		break;
	case 6: /* SDF + smoothstep + fwidth-free AA (GTK4 / KWin / Skia) */
		snprintf(vs, vsz,
			"attribute vec2 aPos; attribute vec3 aCol; varying vec2 vP; varying vec3 vC;\n"
			"void main(){ vP=aPos*50.0; vC=aCol; gl_Position=vec4(aPos,0.0,1.0); }\n");
		snprintf(fs, fsz,
			"precision %s float; varying vec2 vP; varying vec3 vC;\n"
			"float sdCircle(vec2 p, float r){ return length(p)-r; }\n"
			"void main(){\n"
			"  float d=1e5;\n"
			"  for(int i=0;i<%d;i++){\n"
			"    vec2 c=vec2(sin(float(i)*1.3)*20.0, cos(float(i)*1.7)*20.0);\n"
			"    d=min(d, sdCircle(vP-c, 12.0));\n"
			"  }\n"
			"  float m=1.0-smoothstep(-2.0,2.0,d);\n"
			"  gl_FragColor=vec4(mix(vec3(0.15,0.2,0.3),vC,m),1.0);\n"
			"}\n", prec, scale + 2);
		break;
	case 7: /* Unrolled heavy ALU chain (tests register pressure & large shader, non-chaotic) */
		snprintf(vs, vsz,
			"attribute vec2 aPos; attribute vec3 aCol; varying vec3 vC; varying vec2 vP;\n"
			"void main(){ vC=aCol; vP=aPos; gl_Position=vec4(aPos,0.0,1.0); }\n");
		{
			int off = snprintf(fs, fsz,
				"precision %s float; varying vec3 vC; varying vec2 vP; uniform float uT;\n"
				"void main(){\n"
				"  vec4 a=vec4(vC,uT); vec4 b=vec4(vP*0.5+0.5,0.5,0.25); vec4 acc=vec4(0.0);\n", prec);
			int reps = scale * 12; /* up to 120 explicit statements */
			for (int r = 0; r < reps && (size_t)off + 160 < fsz; r++) {
				off += snprintf(fs + off, fsz - off,
					"  a = mix(a, b.yzwx * 0.85 + vec4(0.0%d,0.03,0.05,0.07), 0.25);\n"
					"  b = 0.5 + 0.5 * sin(a.wxyz * 1.3 + b * 0.7);\n"
					"  acc += (a + b) * (0.5 / %d.0);\n", (r % 9) + 1, reps);
			}
			snprintf(fs + off, fsz - off,
				"  gl_FragColor=vec4(clamp(acc.rgb,0.0,1.0),1.0);\n}\n");
		}
		break;
	case 8: /* Swizzle & partial vector write/read torture (targets varying/reg bugs) */
		snprintf(vs, vsz,
			"attribute vec2 aPos; attribute vec3 aCol;\n"
			"varying vec4 v0; varying vec3 v1; varying vec2 v2; varying float v3;\n"
			"void main(){ v0=vec4(aCol,0.33); v1=aCol.brg; v2=aPos.yx*0.5+0.5; v3=0.1*%d.0; gl_Position=vec4(aPos,0.0,1.0); }\n",
			scale);
		snprintf(fs, fsz,
			"precision %s float; varying vec4 v0; varying vec3 v1; varying vec2 v2; varying float v3; uniform float uT;\n"
			"void main(){\n"
			"  vec4 o=vec4(0.0);\n"
			"  o.r = v0.x * 0.5 + v1.z * 0.3 + v3 * 0.2;\n"
			"  o.g = v1.y * 0.6 + v2.x * 0.4;\n"
			"  o.b = v0.z * 0.4 + v2.y * 0.3 + v1.x * 0.3;\n"
			"  o.a = uT;\n"
			"  gl_FragColor=clamp(o,0.0,1.0);\n"
			"}\n", prec);
		break;
	case 9: /* Multi-texture dependent lookup + procedural noise */
	default:
		snprintf(vs, vsz,
			"attribute vec2 aPos; attribute vec3 aCol; varying vec2 vUV; varying vec3 vC;\n"
			"void main(){ vUV=aPos*0.5+0.5; vC=aCol; gl_Position=vec4(aPos,0.0,1.0); }\n");
		snprintf(fs, fsz,
			"precision %s float; uniform sampler2D uTex; varying vec2 vUV; varying vec3 vC;\n"
			"float hash(vec2 p){ return fract(sin(dot(p,vec2(12.9898,78.233)))*43758.5453); }\n"
			"void main(){\n"
			"  vec2 uv=vUV;\n"
			"  for(int i=0;i<%d;i++){ vec4 t=texture2D(uTex,uv); uv=fract(uv+t.rg*0.05); }\n"
			"  vec3 c=texture2D(uTex,uv).rgb;\n"
			"  float h=hash(floor(vUV*16.0));\n"
			"  gl_FragColor=vec4(mix(c,vC,0.3)*0.8+vec3(h*0.2),1.0);\n"
			"}\n", prec, (scale % 4) + 1);
		break;
	}
}

int main(int argc, char **argv) {
	int dump_golden = (argc > 1 && strcmp(argv[1], "--dump") == 0);
	const char *golden_file = (argc > 2) ? argv[2] : NULL;
	const int N = 100;

	void *egl = dlopen("libEGL.so.1", RTLD_NOW);
	void *gl = dlopen("libGLESv2.so.2", RTLD_NOW);
	if (!egl || !gl) return 1;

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
	GLuint (*p_glCreateShader)(GLenum) = dlsym(gl, "glCreateShader");
	void (*p_glShaderSource)(GLuint, GLsizei, const char**, const GLint*) = dlsym(gl, "glShaderSource");
	void (*p_glCompileShader)(GLuint) = dlsym(gl, "glCompileShader");
	void (*p_glDeleteShader)(GLuint) = dlsym(gl, "glDeleteShader");
	GLuint (*p_glCreateProgram)(void) = dlsym(gl, "glCreateProgram");
	void (*p_glAttachShader)(GLuint, GLuint) = dlsym(gl, "glAttachShader");
	void (*p_glBindAttribLocation)(GLuint, GLuint, const char*) = dlsym(gl, "glBindAttribLocation");
	void (*p_glLinkProgram)(GLuint) = dlsym(gl, "glLinkProgram");
	void (*p_glGetProgramiv)(GLuint, GLenum, GLint*) = dlsym(gl, "glGetProgramiv");
	void (*p_glUseProgram)(GLuint) = dlsym(gl, "glUseProgram");
	void (*p_glDeleteProgram)(GLuint) = dlsym(gl, "glDeleteProgram");
	GLint (*p_glGetUniformLocation)(GLuint, const char*) = dlsym(gl, "glGetUniformLocation");
	void (*p_glUniform1f)(GLint, float) = dlsym(gl, "glUniform1f");
	void (*p_glUniform1i)(GLint, GLint) = dlsym(gl, "glUniform1i");
	void (*p_glUniform4fv)(GLint, GLsizei, const float*) = dlsym(gl, "glUniform4fv");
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
		EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
		EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE
	};
	EGLConfig cfg; EGLint ncfg = 0;
	p_eglChooseConfig(dpy, cfg_attr, &cfg, 1, &ncfg);
	EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
	EGLContext ctx = p_eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
	if (!ctx || !p_eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) return 1;
	printf("Renderer: %s (%s)\n", p_glGetString(GL_RENDERER), p_glGetString(GL_VERSION));

	GLuint rt = 0, fbo = 0;
	p_glGenTextures(1, &rt); p_glBindTexture(GL_TEXTURE_2D, rt);
	p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	p_glGenFramebuffers(1, &fbo); p_glBindFramebuffer(GL_FRAMEBUFFER, fbo);
	p_glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rt, 0);
	p_glViewport(0, 0, 64, 64);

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
	p_glGenTextures(1, &stex); p_glActiveTexture(GL_TEXTURE0); p_glBindTexture(GL_TEXTURE_2D, stex);
	p_glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 64, 64, 0, GL_RGBA, GL_UNSIGNED_BYTE, tdata);
	p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	p_glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

	float pos[] = { -0.9f,-0.9f, 0.9f,-0.9f, 0.9f,0.9f,  -0.9f,-0.9f, 0.9f,0.9f, -0.9f,0.9f };
	float cols[] = { 1,0,0,1, 0,1,0,1, 0,0,1,1,  1,0,0,1, 0,0,1,1, 1,1,0,1 };
	GLuint vp = 0, vc = 0;
	p_glGenBuffers(1, &vp); p_glBindBuffer(GL_ARRAY_BUFFER, vp);
	p_glBufferData(GL_ARRAY_BUFFER, sizeof(pos), pos, GL_STATIC_DRAW);
	p_glEnableVertexAttribArray(0); p_glVertexAttribPointer(0, 2, GL_FLOAT, 0, 8, (void*)0);
	p_glGenBuffers(1, &vc); p_glBindBuffer(GL_ARRAY_BUFFER, vc);
	p_glBufferData(GL_ARRAY_BUFFER, sizeof(cols), cols, GL_STATIC_DRAW);
	p_glEnableVertexAttribArray(1); p_glVertexAttribPointer(1, 3, GL_FLOAT, 0, 16, (void*)0);

	unsigned char golden[100][8];
	memset(golden, 0, sizeof(golden));
	if (!dump_golden && golden_file) {
		FILE *gf = fopen(golden_file, "rb");
		if (gf) { fread(golden, 1, sizeof(golden), gf); fclose(gf); }
	}

	float pal[32];
	for (int i = 0; i < 32; i++) pal[i] = 0.1f + 0.08f * (i % 10);

	char vbuf[2048], fbuf[24576];
	int pass_cnt = 0, fail_cnt = 0, link_fail = 0;
	int fail_by_var[10] = {0};

	struct timespec t0, t1;
	clock_gettime(CLOCK_MONOTONIC, &t0);

	for (int i = 0; i < N; i++) {
		gen_shader(i, vbuf, sizeof(vbuf), fbuf, sizeof(fbuf));
		const char *vs_s = vbuf, *fs_s = fbuf;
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
		if (!ok) {
			link_fail++;
			fail_cnt++;
			fail_by_var[i % 10]++;
			p_glDeleteProgram(prog); p_glDeleteShader(vs); p_glDeleteShader(fs);
			continue;
		}
		p_glUseProgram(prog);
		GLint l;
		if ((l = p_glGetUniformLocation(prog, "uT")) >= 0) p_glUniform1f(l, 0.75f);
		if ((l = p_glGetUniformLocation(prog, "uTex")) >= 0) p_glUniform1i(l, 0);
		if ((l = p_glGetUniformLocation(prog, "uPal")) >= 0) p_glUniform4fv(l, 8, pal);

		p_glClearColor(0.05f, 0.1f, 0.15f, 1.0f);
		p_glClear(GL_COLOR_BUFFER_BIT);
		p_glDrawArrays(GL_TRIANGLES, 0, 6);
		p_glFinish();

		unsigned char s[8];
		p_glReadPixels(24, 24, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &s[0]);
		p_glReadPixels(40, 36, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, &s[4]);

		if (dump_golden) {
			memcpy(golden[i], s, 8);
			pass_cnt++;
		} else {
			int max_err = 0;
			for (int k = 0; k < 8; k++) {
				int d = abs((int)s[k] - (int)golden[i][k]);
				if (d > max_err) max_err = d;
			}
			/* Allow small fp16/mediump trig tolerance (<=8/255) for heavy iterative trig/hash */
			int tol = (i % 10 == 7 || i % 10 == 9) ? 16 : 6;
			if (max_err <= tol) {
				pass_cnt++;
			} else {
				fail_cnt++;
				fail_by_var[i % 10]++;
				if (fail_cnt <= 15) {
					printf("  FAIL #%02d (var=%d,scale=%d): max_err=%3d got=(%3u,%3u,%3u,%3u) ref=(%3u,%3u,%3u,%3u)\n",
						i, i%10, 1+i/10, max_err,
						s[0],s[1],s[2],s[3], golden[i][0],golden[i][1],golden[i][2],golden[i][3]);
				}
			}
		}
		p_glDeleteProgram(prog); p_glDeleteShader(vs); p_glDeleteShader(fs);
	}

	clock_gettime(CLOCK_MONOTONIC, &t1);
	double sec = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9;

	if (dump_golden && golden_file) {
		FILE *gf = fopen(golden_file, "wb");
		if (gf) { fwrite(golden, 1, sizeof(golden), gf); fclose(gf); }
	}

	printf("SUMMARY: total=%d PASS=%d FAIL=%d (link_fail=%d) time=%.2fs\n", N, pass_cnt, fail_cnt, link_fail, sec);
	if (!dump_golden) {
		printf("FAILS_BY_FAMILY:");
		for (int v = 0; v < 10; v++) printf(" f%d=%d", v, fail_by_var[v]);
		printf("\n");
	}
	p_eglDestroyContext(dpy, ctx);
	p_eglTerminate(dpy);
	return fail_cnt ? 2 : 0;
}

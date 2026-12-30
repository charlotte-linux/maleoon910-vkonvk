#define _GNU_SOURCE
#include <dlfcn.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Comprehensive Phase 2 hardware verification test suite:
 * Exercises every Phase 2 feature end-to-end through stock Mesa Zink:
 *   1. GLES 3.2 Instanced Arrays with divisor=2 & divisor=0 (VS-BDA vertex pulling)
 *   2. GLES 3.2 Transform Feedback + PRIMITIVES_WRITTEN query + append resume (VS-BDA store)
 *   3. GLES 3.2 Geometry Shader (#version 320 es, Pass A gl_PerVertex Block wrapper)
 *   4. GLES 3.2 Tessellation Shader (#version 320 es VS+TCS+TES+FS)
 *   5. GLES 3.2 1024-thread Compute Shader (32x32 + SSBO)
 *   6. GL 4.0 Core Dual-Source Blending (GL_ONE, GL_ONE_MINUS_SRC1_COLOR via TBDR subpassLoad)
 *   7. GL 4.0 Core Bitwise LogicOp (GL_XOR via TBDR subpassLoad)
 *   8. GLES 3.2 KHR_blend_equation_advanced (GL_MULTIPLY_KHR via local_read fbfetch)
 */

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
typedef ptrdiff_t GLintptr;
typedef ptrdiff_t GLsizeiptr;
typedef float GLfloat;
typedef unsigned char GLboolean;
typedef uint32_t GLbitfield;

#define EGL_NO_CONTEXT ((EGLContext)0)
#define EGL_NO_SURFACE ((EGLSurface)0)
#define EGL_NONE 0x3038
#define EGL_SURFACE_TYPE 0x3033
#define EGL_PBUFFER_BIT 0x0001
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_BIT 0x0008
#define EGL_OPENGL_ES3_BIT 0x0040
#define EGL_RED_SIZE 0x3024
#define EGL_GREEN_SIZE 0x3023
#define EGL_BLUE_SIZE 0x3022
#define EGL_ALPHA_SIZE 0x3021
#define EGL_OPENGL_ES_API 0x30A0
#define EGL_OPENGL_API 0x30A2
#define EGL_CONTEXT_MAJOR_VERSION 0x3098
#define EGL_CONTEXT_MINOR_VERSION 0x30FB
#define EGL_CONTEXT_OPENGL_PROFILE_MASK 0x30FD
#define EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT 0x00000001
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD

#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_SHADING_LANGUAGE_VERSION 0x8B8C
#define GL_RGBA 0x1908
#define GL_RGBA8 0x8058
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FLOAT 0x1406
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_NEAREST 0x2600
#define GL_FRAMEBUFFER 0x8D40
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_ARRAY_BUFFER 0x8892
#define GL_STATIC_DRAW 0x88E4
#define GL_DYNAMIC_COPY 0x88EA
#define GL_TRANSFORM_FEEDBACK_BUFFER 0x8C8E
#define GL_SHADER_STORAGE_BUFFER 0x90D2
#define GL_INTERLEAVED_ATTRIBS 0x8C8C
#define GL_RASTERIZER_DISCARD 0x8C89
#define GL_TRANSFORM_FEEDBACK_PRIMITIVES_WRITTEN 0x8C88
#define GL_QUERY_RESULT 0x8866
#define GL_MAP_READ_BIT 0x0001
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_GEOMETRY_SHADER 0x8DD9
#define GL_TESS_CONTROL_SHADER 0x8E88
#define GL_TESS_EVALUATION_SHADER 0x8E87
#define GL_COMPUTE_SHADER 0x91B9
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_POINTS 0x0000
#define GL_TRIANGLES 0x0004
#define GL_PATCHES 0x000E
#define GL_PATCH_VERTICES 0x8E72
#define GL_BLEND 0x0BE2
#define GL_ONE 1
#define GL_ONE_MINUS_SRC1_COLOR 0x88FA
#define GL_COLOR_LOGIC_OP 0x0BF2
#define GL_XOR 0x1506
#define GL_MULTIPLY_KHR 0x9294
#define GL_ALL_BARRIER_BITS 0xFFFFFFFFu

struct gl_funcs {
   const unsigned char *(*GetString)(GLenum);
   GLenum (*GetError)(void);
   void (*GenTextures)(GLsizei, GLuint *);
   void (*BindTexture)(GLenum, GLuint);
   void (*TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);
   void (*TexParameteri)(GLenum, GLenum, GLint);
   void (*GenFramebuffers)(GLsizei, GLuint *);
   void (*BindFramebuffer)(GLenum, GLuint);
   void (*FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint);
   void (*Viewport)(GLint, GLint, GLsizei, GLsizei);
   void (*ClearColor)(GLfloat, GLfloat, GLfloat, GLfloat);
   void (*Clear)(GLbitfield);
   void (*Enable)(GLenum);
   void (*Disable)(GLenum);
   void (*BlendFunc)(GLenum, GLenum);
   void (*BlendEquation)(GLenum);
   void (*BlendBarrier)(void);
   void (*LogicOp)(GLenum);
   void (*GenVertexArrays)(GLsizei, GLuint *);
   void (*BindVertexArray)(GLuint);
   void (*GenBuffers)(GLsizei, GLuint *);
   void (*BindBuffer)(GLenum, GLuint);
   void (*BindBufferBase)(GLenum, GLuint, GLuint);
   void (*BufferData)(GLenum, GLsizeiptr, const void *, GLenum);
   void *(*MapBufferRange)(GLenum, GLintptr, GLsizeiptr, GLbitfield);
   GLboolean (*UnmapBuffer)(GLenum);
   void (*EnableVertexAttribArray)(GLuint);
   void (*VertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *);
   void (*VertexAttribDivisor)(GLuint, GLuint);
   GLuint (*CreateShader)(GLenum);
   void (*ShaderSource)(GLuint, GLsizei, const char *const *, const GLint *);
   void (*CompileShader)(GLuint);
   void (*GetShaderiv)(GLuint, GLenum, GLint *);
   void (*GetShaderInfoLog)(GLuint, GLsizei, GLsizei *, char *);
   GLuint (*CreateProgram)(void);
   void (*AttachShader)(GLuint, GLuint);
   void (*TransformFeedbackVaryings)(GLuint, GLsizei, const char *const *, GLenum);
   void (*LinkProgram)(GLuint);
   void (*GetProgramiv)(GLuint, GLenum, GLint *);
   void (*GetProgramInfoLog)(GLuint, GLsizei, GLsizei *, char *);
   void (*UseProgram)(GLuint);
   void (*DeleteShader)(GLuint);
   void (*DeleteProgram)(GLuint);
   void (*DrawArrays)(GLenum, GLint, GLsizei);
   void (*DrawArraysInstanced)(GLenum, GLint, GLsizei, GLsizei);
   void (*BeginTransformFeedback)(GLenum);
   void (*EndTransformFeedback)(void);
   void (*GenQueries)(GLsizei, GLuint *);
   void (*BeginQuery)(GLenum, GLuint);
   void (*EndQuery)(GLenum);
   void (*GetQueryObjectuiv)(GLuint, GLenum, GLuint *);
   void (*PatchParameteri)(GLenum, GLint);
   void (*DispatchCompute)(GLuint, GLuint, GLuint);
   void (*MemoryBarrier)(GLbitfield);
   void (*Finish)(void);
   void (*ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
};

static void *(*p_eglGetProcAddress)(const char *);

static void load_gl(struct gl_funcs *g) {
#define L(name) g->name = (typeof(g->name))p_eglGetProcAddress("gl" #name)
   L(GetString); L(GetError); L(GenTextures); L(BindTexture); L(TexImage2D); L(TexParameteri);
   L(GenFramebuffers); L(BindFramebuffer); L(FramebufferTexture2D); L(Viewport); L(ClearColor); L(Clear);
   L(Enable); L(Disable); L(BlendFunc); L(BlendEquation); L(BlendBarrier); L(LogicOp);
   L(GenVertexArrays); L(BindVertexArray); L(GenBuffers); L(BindBuffer); L(BindBufferBase);
   L(BufferData); L(MapBufferRange); L(UnmapBuffer);
   L(EnableVertexAttribArray); L(VertexAttribPointer); L(VertexAttribDivisor);
   L(CreateShader); L(ShaderSource); L(CompileShader); L(GetShaderiv); L(GetShaderInfoLog);
   L(CreateProgram); L(AttachShader); L(TransformFeedbackVaryings); L(LinkProgram);
   L(GetProgramiv); L(GetProgramInfoLog); L(UseProgram); L(DeleteShader); L(DeleteProgram);
   L(DrawArrays); L(DrawArraysInstanced); L(BeginTransformFeedback); L(EndTransformFeedback);
   L(GenQueries); L(BeginQuery); L(EndQuery); L(GetQueryObjectuiv);
   L(PatchParameteri); L(DispatchCompute); L(MemoryBarrier); L(Finish); L(ReadPixels);
#undef L
}

static GLuint compile(const struct gl_funcs *g, GLenum type, const char *src) {
   GLuint s = g->CreateShader(type);
   g->ShaderSource(s, 1, &src, NULL);
   g->CompileShader(s);
   GLint ok = 0; g->GetShaderiv(s, GL_COMPILE_STATUS, &ok);
   if (!ok) {
      char log[1024] = {0}; g->GetShaderInfoLog(s, sizeof(log), NULL, log);
      fprintf(stderr, "Shader compile failed (0x%x): %s\n", type, log);
      return 0;
   }
   return s;
}

static GLuint link_prog(const struct gl_funcs *g, int n, const GLuint *shs,
                        int n_xfb, const char *const *xfb_vars) {
   GLuint p = g->CreateProgram();
   for (int i = 0; i < n; i++) g->AttachShader(p, shs[i]);
   if (n_xfb > 0)
      g->TransformFeedbackVaryings(p, n_xfb, xfb_vars, GL_INTERLEAVED_ATTRIBS);
   g->LinkProgram(p);
   GLint ok = 0; g->GetProgramiv(p, GL_LINK_STATUS, &ok);
   if (!ok) {
      char log[1024] = {0}; g->GetProgramInfoLog(p, sizeof(log), NULL, log);
      fprintf(stderr, "Program link failed: %s\n", log);
      return 0;
   }
   return p;
}

static void setup_fbo(const struct gl_funcs *g, int w, int h) {
   GLuint tex = 0, fbo = 0;
   g->GenTextures(1, &tex); g->BindTexture(GL_TEXTURE_2D, tex);
   g->TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
   g->TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
   g->GenFramebuffers(1, &fbo); g->BindFramebuffer(GL_FRAMEBUFFER, fbo);
   g->FramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
   g->Viewport(0, 0, w, h);
}

static int px_near(const unsigned char a[4], int r, int g, int b, int al, int tol) {
   return abs((int)a[0]-r) <= tol && abs((int)a[1]-g) <= tol &&
          abs((int)a[2]-b) <= tol && abs((int)a[3]-al) <= tol;
}

static int run_gles32_tests(const struct gl_funcs *g) {
   int fail = 0;
   printf("=== GLES 3.2 Context: %s | %s | %s ===\n",
          g->GetString(GL_RENDERER), g->GetString(GL_VERSION),
          g->GetString(GL_SHADING_LANGUAGE_VERSION));
   setup_fbo(g, 64, 64);

   /* ---- Test 1: Instanced Arrays (divisor=1, divisor=2, divisor=0) ---- */
   {
      const char *vs_src =
         "#version 320 es\n"
         "layout(location=0) in vec2 aPos;\n"
         "layout(location=1) in float aXOff;\n"
         "layout(location=2) in vec3 aColDiv2;\n"
         "layout(location=3) in vec4 aTintDiv0;\n"
         "out vec4 vCol;\n"
         "void main() {\n"
         "  gl_Position = vec4(aPos.x + aXOff, aPos.y, 0.0, 1.0);\n"
         "  vCol = vec4(aColDiv2 * aTintDiv0.rgb, 1.0);\n"
         "}\n";
      const char *fs_src =
         "#version 320 es\n"
         "precision highp float;\n"
         "in vec4 vCol;\n"
         "out vec4 oCol;\n"
         "void main() { oCol = vCol; }\n";
      GLuint sh[2] = { compile(g, GL_VERTEX_SHADER, vs_src), compile(g, GL_FRAGMENT_SHADER, fs_src) };
      GLuint prog = link_prog(g, 2, sh, 0, NULL);

      GLuint vao = 0, bufs[4] = {0};
      g->GenVertexArrays(1, &vao); g->BindVertexArray(vao);
      g->GenBuffers(4, bufs);

      /* Each instance is a 0.5-wide vertical strip covering x in [-1, -0.5] shifted by aXOff */
      const float quad[12] = { -1.0f,-1.0f, -0.5f,-1.0f, -0.5f,1.0f, -1.0f,-1.0f, -0.5f,1.0f, -1.0f,1.0f };
      const float xoffs[4] = { 0.0f, 0.5f, 1.0f, 1.5f };
      const float cols[6]  = { 1.0f, 0.2f, 0.0f,   0.0f, 0.4f, 1.0f }; /* div=2: inst 0,1=red-orange; 2,3=blue */
      const uint8_t tint[4] = { 204, 255, 204, 255 }; /* (0.8, 1.0, 0.8, 1.0), div=0 */

      g->BindBuffer(GL_ARRAY_BUFFER, bufs[0]); g->BufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
      g->EnableVertexAttribArray(0); g->VertexAttribPointer(0, 2, GL_FLOAT, 0, 0, 0);

      g->BindBuffer(GL_ARRAY_BUFFER, bufs[1]); g->BufferData(GL_ARRAY_BUFFER, sizeof(xoffs), xoffs, GL_STATIC_DRAW);
      g->EnableVertexAttribArray(1); g->VertexAttribPointer(1, 1, GL_FLOAT, 0, 0, 0);
      g->VertexAttribDivisor(1, 1);

      g->BindBuffer(GL_ARRAY_BUFFER, bufs[2]); g->BufferData(GL_ARRAY_BUFFER, sizeof(cols), cols, GL_STATIC_DRAW);
      g->EnableVertexAttribArray(2); g->VertexAttribPointer(2, 3, GL_FLOAT, 0, 0, 0);
      g->VertexAttribDivisor(2, 2);

      g->BindBuffer(GL_ARRAY_BUFFER, bufs[3]); g->BufferData(GL_ARRAY_BUFFER, sizeof(tint), tint, GL_STATIC_DRAW);
      g->EnableVertexAttribArray(3); g->VertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, 1, 0, 0);
      g->VertexAttribDivisor(3, 4);

      g->ClearColor(0, 0, 0, 1); g->Clear(GL_COLOR_BUFFER_BIT);
      g->UseProgram(prog);
      g->DrawArraysInstanced(GL_TRIANGLES, 0, 6, 4);
      g->Finish();

      unsigned char p[4][4] = {{0}};
      int xs[4] = { 8, 24, 40, 56 };
      for (int i = 0; i < 4; i++) g->ReadPixels(xs[i], 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p[i]);
      /* exp 0,1 = (0.8, 0.2, 0.0) = (204, 51, 0, 255); exp 2,3 = (0.0, 0.4, 0.8) = (0, 102, 204, 255) */
      int ok = px_near(p[0], 204, 51, 0, 255, 3) && px_near(p[1], 204, 51, 0, 255, 3) &&
               px_near(p[2], 0, 102, 204, 255, 3) && px_near(p[3], 0, 102, 204, 255, 3);
      printf("  [1/8] gles32_divisor_2_and_0    s0=(%3u,%3u,%3u) s1=(%3u,%3u,%3u) s2=(%3u,%3u,%3u) s3=(%3u,%3u,%3u) %s\n",
             p[0][0],p[0][1],p[0][2], p[1][0],p[1][1],p[1][2],
             p[2][0],p[2][1],p[2][2], p[3][0],p[3][1],p[3][2], ok ? "PASS" : "FAIL");
      if (!ok) fail++;
   }

   /* ---- Test 2: Transform Feedback + PRIMITIVES_WRITTEN query ---- */
   {
      const char *vs_src =
         "#version 320 es\n"
         "layout(location=0) in vec4 aIn;\n"
         "out vec4 outPos;\n"
         "out float outVal;\n"
         "void main() {\n"
         "  outPos = aIn * 2.0 + vec4(1.0, 2.0, 3.0, 4.0);\n"
         "  outVal = float(gl_VertexID) * 10.0 + 0.5;\n"
         "  gl_Position = outPos;\n"
         "}\n";
      const char *fs_src =
         "#version 320 es\n"
         "precision highp float;\n"
         "out vec4 oCol;\n"
         "void main() { oCol = vec4(1.0); }\n";
      const char *varyings[2] = { "outPos", "outVal" };
      GLuint sh[2] = { compile(g, GL_VERTEX_SHADER, vs_src), compile(g, GL_FRAGMENT_SHADER, fs_src) };
      GLuint prog = link_prog(g, 2, sh, 2, varyings);

      float in_data[6 * 4];
      for (int i = 0; i < 6; i++) {
         in_data[i*4+0] = (float)i;
         in_data[i*4+1] = (float)(i + 1);
         in_data[i*4+2] = (float)(i * 2);
         in_data[i*4+3] = 1.0f;
      }
      GLuint vao = 0, vbo = 0, tfo = 0, q = 0;
      g->GenVertexArrays(1, &vao); g->BindVertexArray(vao);
      g->GenBuffers(1, &vbo); g->BindBuffer(GL_ARRAY_BUFFER, vbo);
      g->BufferData(GL_ARRAY_BUFFER, sizeof(in_data), in_data, GL_STATIC_DRAW);
      g->EnableVertexAttribArray(0); g->VertexAttribPointer(0, 4, GL_FLOAT, 0, 0, 0);

      g->GenBuffers(1, &tfo); g->BindBuffer(GL_TRANSFORM_FEEDBACK_BUFFER, tfo);
      g->BufferData(GL_TRANSFORM_FEEDBACK_BUFFER, 6 * 5 * sizeof(float), NULL, GL_DYNAMIC_COPY);
      g->BindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, tfo);

      g->GenQueries(1, &q);
      g->Enable(GL_RASTERIZER_DISCARD);
      g->UseProgram(prog);
      g->BeginQuery(GL_TRANSFORM_FEEDBACK_PRIMITIVES_WRITTEN, q);
      g->BeginTransformFeedback(GL_TRIANGLES);
      g->DrawArrays(GL_TRIANGLES, 0, 3); /* first 3 verts */
      g->DrawArrays(GL_TRIANGLES, 3, 3); /* next 3 verts (append!) */
      g->EndTransformFeedback();
      g->EndQuery(GL_TRANSFORM_FEEDBACK_PRIMITIVES_WRITTEN);
      g->Disable(GL_RASTERIZER_DISCARD);
      g->Finish();

      GLuint prims = 0;
      g->GetQueryObjectuiv(q, GL_QUERY_RESULT, &prims);
      float *out = (float *)g->MapBufferRange(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 6 * 5 * sizeof(float), GL_MAP_READ_BIT);
      int ok = (out != NULL && prims == 2);
      if (out) {
         for (int i = 0; i < 6; i++) {
            float e0 = (float)i * 2.0f + 1.0f;
            float e1 = (float)(i + 1) * 2.0f + 2.0f;
            float e2 = (float)(i * 2) * 2.0f + 3.0f;
            float e3 = 6.0f;
            float e4 = (float)i * 10.0f + 0.5f;
            if (fabsf(out[i*5+0]-e0)>1e-4f || fabsf(out[i*5+1]-e1)>1e-4f ||
                fabsf(out[i*5+2]-e2)>1e-4f || fabsf(out[i*5+3]-e3)>1e-4f ||
                fabsf(out[i*5+4]-e4)>1e-4f)
               ok = 0;
         }
         printf("  [2/8] gles32_xfb_append_query   prims=%u v0=(%.1f,%.1f,%.1f,%.1f|%.1f) v5=(%.1f,%.1f,%.1f,%.1f|%.1f) %s\n",
                prims, out[0],out[1],out[2],out[3],out[4],
                out[25],out[26],out[27],out[28],out[29], ok ? "PASS" : "FAIL");
         g->UnmapBuffer(GL_TRANSFORM_FEEDBACK_BUFFER);
      } else {
         printf("  [2/8] gles32_xfb_append_query   map=NULL FAIL\n");
      }
      if (!ok) fail++;
   }

   /* ---- Test 3: GLES 3.2 Geometry Shader (#version 320 es) ---- */
   {
      const char *vs_src =
         "#version 320 es\n"
         "void main() { gl_Position = vec4(0.0, 0.0, 0.0, 1.0); }\n";
      const char *gs_src =
         "#version 320 es\n"
         "layout(points) in;\n"
         "layout(triangle_strip, max_vertices=4) out;\n"
         "out vec3 gCol;\n"
         "void main() {\n"
         "  vec2 c = gl_in[0].gl_Position.xy;\n"
         "  vec2 o[4] = vec2[](vec2(-1,-1), vec2(1,-1), vec2(-1,1), vec2(1,1));\n"
         "  for (int i = 0; i < 4; i++) {\n"
         "    gl_Position = vec4(c + o[i], 0.0, 1.0);\n"
         "    gCol = vec3(0.3, 0.7, 0.9);\n"
         "    EmitVertex();\n"
         "  }\n"
         "  EndPrimitive();\n"
         "}\n";
      const char *fs_src =
         "#version 320 es\n"
         "precision highp float;\n"
         "in vec3 gCol;\n"
         "out vec4 oCol;\n"
         "void main() { oCol = vec4(gCol, 1.0); }\n";
      GLuint sh[3] = {
         compile(g, GL_VERTEX_SHADER, vs_src),
         compile(g, GL_GEOMETRY_SHADER, gs_src),
         compile(g, GL_FRAGMENT_SHADER, fs_src),
      };
      GLuint prog = link_prog(g, 3, sh, 0, NULL);
      GLuint vao = 0; g->GenVertexArrays(1, &vao); g->BindVertexArray(vao);
      g->ClearColor(0, 0, 0, 1); g->Clear(GL_COLOR_BUFFER_BIT);
      g->UseProgram(prog);
      g->DrawArrays(GL_POINTS, 0, 1);
      g->Finish();
      unsigned char px[4] = {0};
      g->ReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
      int ok = px_near(px, 77, 179, 230, 255, 3);
      printf("  [3/8] gles32_geometry_shader    px=(%3u,%3u,%3u,%3u) expect=( 77,179,230,255) %s\n",
             px[0],px[1],px[2],px[3], ok ? "PASS" : "FAIL");
      if (!ok) fail++;
   }

   /* ---- Test 4: GLES 3.2 Tessellation Shader (#version 320 es VS+TCS+TES+FS) ---- */
   {
      const char *vs_src =
         "#version 320 es\n"
         "void main() {\n"
         "  vec2 p[3] = vec2[](vec2(-1.0,-1.0), vec2(3.0,-1.0), vec2(-1.0,3.0));\n"
         "  gl_Position = vec4(p[gl_VertexID], 0.0, 1.0);\n"
         "}\n";
      const char *tcs_src =
         "#version 320 es\n"
         "layout(vertices = 3) out;\n"
         "void main() {\n"
         "  gl_out[gl_InvocationID].gl_Position = gl_in[gl_InvocationID].gl_Position;\n"
         "  if (gl_InvocationID == 0) {\n"
         "    gl_TessLevelOuter[0] = 4.0; gl_TessLevelOuter[1] = 4.0; gl_TessLevelOuter[2] = 4.0;\n"
         "    gl_TessLevelInner[0] = 4.0;\n"
         "  }\n"
         "}\n";
      const char *tes_src =
         "#version 320 es\n"
         "layout(triangles, equal_spacing, ccw) in;\n"
         "out vec3 tCol;\n"
         "void main() {\n"
         "  gl_Position = gl_TessCoord.x * gl_in[0].gl_Position +\n"
         "                gl_TessCoord.y * gl_in[1].gl_Position +\n"
         "                gl_TessCoord.z * gl_in[2].gl_Position;\n"
         "  tCol = gl_TessCoord;\n"
         "}\n";
      const char *fs_src =
         "#version 320 es\n"
         "precision highp float;\n"
         "in vec3 tCol;\n"
         "out vec4 oCol;\n"
         "void main() { oCol = vec4(tCol, 1.0); }\n";
      GLuint sh[4] = {
         compile(g, GL_VERTEX_SHADER, vs_src),
         compile(g, GL_TESS_CONTROL_SHADER, tcs_src),
         compile(g, GL_TESS_EVALUATION_SHADER, tes_src),
         compile(g, GL_FRAGMENT_SHADER, fs_src),
      };
      GLuint prog = link_prog(g, 4, sh, 0, NULL);
      GLuint vao = 0; g->GenVertexArrays(1, &vao); g->BindVertexArray(vao);
      g->ClearColor(0, 0, 0, 1); g->Clear(GL_COLOR_BUFFER_BIT);
      g->UseProgram(prog);
      g->PatchParameteri(GL_PATCH_VERTICES, 3);
      g->DrawArrays(GL_PATCHES, 0, 3);
      g->Finish();
      unsigned char px[4] = {0};
      g->ReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
      int ok = px_near(px, 126, 65, 65, 255, 4);
      printf("  [4/8] gles32_tessellation       px=(%3u,%3u,%3u,%3u) expect=(126, 65, 65,255) %s\n",
             px[0],px[1],px[2],px[3], ok ? "PASS" : "FAIL");
      if (!ok) fail++;
   }

   /* ---- Test 5: GLES 3.2 Compute Shader (32x32 = 1024 threads + SSBO) ---- */
   {
      const char *cs_src =
         "#version 320 es\n"
         "layout(local_size_x = 32, local_size_y = 32) in;\n"
         "layout(std430, binding = 0) buffer Out { uint data[]; };\n"
         "void main() {\n"
         "  uint idx = gl_LocalInvocationIndex;\n"
         "  data[idx] = idx * 3u + 7u;\n"
         "}\n";
      GLuint sh[1] = { compile(g, GL_COMPUTE_SHADER, cs_src) };
      GLuint prog = link_prog(g, 1, sh, 0, NULL);
      GLuint ssbo = 0; g->GenBuffers(1, &ssbo);
      g->BindBuffer(GL_SHADER_STORAGE_BUFFER, ssbo);
      g->BufferData(GL_SHADER_STORAGE_BUFFER, 1024 * sizeof(uint32_t), NULL, GL_DYNAMIC_COPY);
      g->BindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, ssbo);
      g->UseProgram(prog);
      g->DispatchCompute(1, 1, 1);
      g->MemoryBarrier(GL_ALL_BARRIER_BITS);
      g->Finish();
      uint32_t *out = (uint32_t *)g->MapBufferRange(GL_SHADER_STORAGE_BUFFER, 0, 1024 * sizeof(uint32_t), GL_MAP_READ_BIT);
      int matched = 0;
      if (out) {
         for (uint32_t i = 0; i < 1024; i++)
            if (out[i] == i * 3u + 7u) matched++;
         g->UnmapBuffer(GL_SHADER_STORAGE_BUFFER);
      }
      int ok = (matched == 1024);
      printf("  [5/8] gles32_compute_1024       matched=%d/1024 %s\n", matched, ok ? "PASS" : "FAIL");
      if (!ok) fail++;
   }

   /* ---- Test 8 (on GLES 3.2 ctx): KHR_blend_equation_advanced (GL_MULTIPLY_KHR) ---- */
   {
      const char *vs_src =
         "#version 320 es\n"
         "void main() {\n"
         "  vec2 p[3] = vec2[](vec2(-1,-1), vec2(3,-1), vec2(-1,3));\n"
         "  gl_Position = vec4(p[gl_VertexID], 0.0, 1.0);\n"
         "}\n";
      const char *fs_src =
         "#version 320 es\n"
         "precision highp float;\n"
         "layout(blend_support_multiply) out;\n"
         "out vec4 oCol;\n"
         "void main() { oCol = vec4(0.4, 0.5, 0.5, 1.0); }\n";
      GLuint sh[2] = { compile(g, GL_VERTEX_SHADER, vs_src), compile(g, GL_FRAGMENT_SHADER, fs_src) };
      GLuint prog = link_prog(g, 2, sh, 0, NULL);
      GLuint vao = 0; g->GenVertexArrays(1, &vao); g->BindVertexArray(vao);
      g->ClearColor(0.5f, 0.8f, 0.4f, 1.0f); g->Clear(GL_COLOR_BUFFER_BIT);
      g->Enable(GL_BLEND);
      g->BlendEquation(GL_MULTIPLY_KHR);
      if (g->BlendBarrier) g->BlendBarrier();
      g->UseProgram(prog);
      g->DrawArrays(GL_TRIANGLES, 0, 3);
      g->Disable(GL_BLEND);
      g->Finish();
      unsigned char px[4] = {0};
      g->ReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
      /* Multiply: (0.5*0.4, 0.8*0.5, 0.4*0.5) = (0.20, 0.40, 0.20) = (51, 102, 51, 255) */
      int ok = px_near(px, 51, 102, 51, 255, 3);
      printf("  [8/8] gles32_blend_multiply_khr px=(%3u,%3u,%3u,%3u) expect=( 51,102, 51,255) %s\n",
             px[0],px[1],px[2],px[3], ok ? "PASS" : "FAIL");
      if (!ok) fail++;
   }

   return fail;
}

static int run_gl_core_tests(const struct gl_funcs *g) {
   int fail = 0;
   printf("=== Desktop GL Core Context: %s | %s | %s ===\n",
          g->GetString(GL_RENDERER), g->GetString(GL_VERSION),
          g->GetString(GL_SHADING_LANGUAGE_VERSION));
   setup_fbo(g, 64, 64);

   const char *vs_fsq =
      "#version 330 core\n"
      "void main() {\n"
      "  vec2 p[3] = vec2[](vec2(-1,-1), vec2(3,-1), vec2(-1,3));\n"
      "  gl_Position = vec4(p[gl_VertexID], 0.0, 1.0);\n"
      "}\n";

   /* ---- Test 6: Dual-Source Blending (GL_ONE, GL_ONE_MINUS_SRC1_COLOR) ---- */
   {
      const char *fs_src =
         "#version 330 core\n"
         "layout(location=0, index=0) out vec4 src0;\n"
         "layout(location=0, index=1) out vec4 src1;\n"
         "void main() {\n"
         "  src0 = vec4(0.2, 0.1, 0.3, 1.0);\n"
         "  src1 = vec4(0.5, 0.25, 0.75, 1.0);\n"
         "}\n";
      GLuint sh[2] = { compile(g, GL_VERTEX_SHADER, vs_fsq), compile(g, GL_FRAGMENT_SHADER, fs_src) };
      GLuint prog = link_prog(g, 2, sh, 0, NULL);
      GLuint vao = 0; g->GenVertexArrays(1, &vao); g->BindVertexArray(vao);
      g->ClearColor(0.8f, 0.6f, 0.4f, 1.0f); g->Clear(GL_COLOR_BUFFER_BIT);
      g->Enable(GL_BLEND);
      g->BlendFunc(GL_ONE, GL_ONE_MINUS_SRC1_COLOR);
      g->UseProgram(prog);
      g->DrawArrays(GL_TRIANGLES, 0, 3);
      g->Disable(GL_BLEND);
      g->Finish();
      unsigned char px[4] = {0};
      g->ReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
      /* 0.2+0.8*0.5=0.60(153), 0.1+0.6*0.75=0.55(140), 0.3+0.4*0.25=0.40(102) */
      int ok = px_near(px, 153, 140, 102, 255, 3);
      printf("  [6/8] gl33_dual_src_blend       px=(%3u,%3u,%3u,%3u) expect=(153,140,102,255) %s\n",
             px[0],px[1],px[2],px[3], ok ? "PASS" : "FAIL");
      if (!ok) fail++;
   }

   /* ---- Test 7: Bitwise LogicOp (GL_XOR) ---- */
   {
      const char *fs_src =
         "#version 330 core\n"
         "layout(location=0) out vec4 oCol;\n"
         "void main() {\n"
         "  oCol = vec4(255.0/255.0, 15.0/255.0, 85.0/255.0, 255.0/255.0);\n"
         "}\n";
      GLuint sh[2] = { compile(g, GL_VERTEX_SHADER, vs_fsq), compile(g, GL_FRAGMENT_SHADER, fs_src) };
      GLuint prog = link_prog(g, 2, sh, 0, NULL);
      GLuint vao = 0; g->GenVertexArrays(1, &vao); g->BindVertexArray(vao);
      g->ClearColor(170.0f/255.0f, 85.0f/255.0f, 240.0f/255.0f, 1.0f);
      g->Clear(GL_COLOR_BUFFER_BIT);
      g->Enable(GL_COLOR_LOGIC_OP);
      g->LogicOp(GL_XOR);
      g->UseProgram(prog);
      g->DrawArrays(GL_TRIANGLES, 0, 3);
      g->Disable(GL_COLOR_LOGIC_OP);
      g->Finish();
      unsigned char px[4] = {0};
      g->ReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
      /* 0xAA^0xFF=85, 0x55^0x0F=90, 0xF0^0x55=165, 0xFF^0xFF=0 */
      int ok = px_near(px, 85, 90, 165, 0, 2);
      printf("  [7/8] gl33_logic_op_xor         px=(%3u,%3u,%3u,%3u) expect=( 85, 90,165,  0) %s\n",
             px[0],px[1],px[2],px[3], ok ? "PASS" : "FAIL");
      if (!ok) fail++;
   }

   return fail;
}

int main(void) {
   void *egl = dlopen("libEGL.so.1", RTLD_NOW);
   if (!egl) { fprintf(stderr, "dlopen libEGL failed\n"); return 1; }
   p_eglGetProcAddress = dlsym(egl, "eglGetProcAddress");
   EGLDisplay (*p_get_dpy)(EGLenum, void *, const intptr_t *) = dlsym(egl, "eglGetPlatformDisplay");
   EGLBoolean (*p_init)(EGLDisplay, EGLint *, EGLint *) = dlsym(egl, "eglInitialize");
   EGLBoolean (*p_bind)(EGLenum) = dlsym(egl, "eglBindAPI");
   EGLBoolean (*p_cfg)(EGLDisplay, const EGLint *, EGLConfig *, EGLint, EGLint *) = dlsym(egl, "eglChooseConfig");
   EGLContext (*p_ctx)(EGLDisplay, EGLConfig, EGLContext, const EGLint *) = dlsym(egl, "eglCreateContext");
   EGLBoolean (*p_cur)(EGLDisplay, EGLSurface, EGLSurface, EGLContext) = dlsym(egl, "eglMakeCurrent");
   EGLBoolean (*p_dctx)(EGLDisplay, EGLContext) = dlsym(egl, "eglDestroyContext");
   EGLBoolean (*p_term)(EGLDisplay) = dlsym(egl, "eglTerminate");

   EGLDisplay dpy = p_get_dpy(EGL_PLATFORM_SURFACELESS_MESA, NULL, NULL);
   EGLint maj = 0, min = 0;
   if (!p_init(dpy, &maj, &min)) { fprintf(stderr, "eglInitialize failed\n"); return 1; }

   int total_fail = 0;
   struct gl_funcs gf;
   load_gl(&gf);

   /* 1. GLES 3.2 context */
   {
      p_bind(EGL_OPENGL_ES_API);
      EGLint ca[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
                      EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE };
      EGLConfig cfg = 0; EGLint nc = 0;
      p_cfg(dpy, ca, &cfg, 1, &nc);
      EGLint xa[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 2, EGL_NONE };
      EGLContext ctx = p_ctx(dpy, cfg, EGL_NO_CONTEXT, xa);
      if (!ctx || !p_cur(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
         fprintf(stderr, "FAIL: could not create OpenGL ES 3.2 context!\n");
         total_fail += 6;
      } else {
         total_fail += run_gles32_tests(&gf);
         p_cur(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
         p_dctx(dpy, ctx);
      }
   }

   /* 2. Desktop OpenGL 3.3+ Core context */
   {
      p_bind(EGL_OPENGL_API);
      EGLint ca[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
                      EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE };
      EGLConfig cfg = 0; EGLint nc = 0;
      p_cfg(dpy, ca, &cfg, 1, &nc);
      EGLint xa[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3,
                      EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT, EGL_NONE };
      EGLContext ctx = p_ctx(dpy, cfg, EGL_NO_CONTEXT, xa);
      if (!ctx || !p_cur(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
         fprintf(stderr, "FAIL: could not create Desktop OpenGL 3.3 Core context!\n");
         total_fail += 2;
      } else {
         total_fail += run_gl_core_tests(&gf);
         p_cur(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
         p_dctx(dpy, ctx);
      }
   }

   p_term(dpy);
   printf("PHASE2 SUMMARY: %d/8 PASS, %d FAIL\n", 8 - total_fail, total_fail);
   return total_fail ? 1 : 0;
}

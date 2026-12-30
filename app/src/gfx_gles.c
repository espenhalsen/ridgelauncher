/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* Drawing on the unit with OpenGL ES 2.0.
 *
 * Positions go to the graphics library as 16-bit integers in pixels and are
 * turned into its own coordinates by the vertex shader. The few numbers the
 * library wants as floats (a scale, colours) are passed as bit patterns made
 * by f32_ratio, so this file holds no floating-point arithmetic either. */
#include "gfx.h"

#define EGL_ALPHA_SIZE 0x3021
#define EGL_BLUE_SIZE 0x3022
#define EGL_GREEN_SIZE 0x3023
#define EGL_RED_SIZE 0x3024
#define EGL_SURFACE_TYPE 0x3033
#define EGL_NONE 0x3038
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_VENDOR 0x3053
#define EGL_VERSION 0x3054
#define EGL_EXTENSIONS 0x3055
#define EGL_HEIGHT 0x3056
#define EGL_WIDTH 0x3057
#define EGL_CONTEXT_CLIENT_VERSION 0x3098
#define EGL_OPENGL_ES_API 0x30A0
#define EGL_WINDOW_BIT 4
#define EGL_OPENGL_ES2_BIT 4

#define GL_TRIANGLE_STRIP 5
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_CULL_FACE 0x0B44
#define GL_DEPTH_TEST 0x0B71
#define GL_BLEND 0x0BE2
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_TEXTURE_2D 0x0DE1
#define GL_UNSIGNED_BYTE 0x1401
#define GL_SHORT 0x1402
#define GL_ALPHA 0x1906
#define GL_VENDOR 0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_EXTENSIONS 0x1F03
#define GL_NEAREST 0x2600
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_COLOR_BUFFER_BIT 0x4000
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_TEXTURE0 0x84C0
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82

#define ONE 0x3F800000u /* 1.0 */
#define MASKS 128

static void *display, *surface, *context;
static i32 width, height, ready;
static u32 plain, masked;
static i32 plain_scale, plain_color, masked_scale, masked_color, masked_sampler;
static struct { u32 texture; i16 w, h; } masks[MASKS];
static i32 egl_major, egl_minor;
static char facts[4000]; /* gathered on the drawing thread at start; the report is written on another */

static const char vertex_source[] =
    "attribute vec2 a_pos; attribute vec2 a_uv; uniform vec2 u_scale; varying vec2 v_uv;\n"
    "void main() { v_uv = a_uv; gl_Position = vec4(a_pos.x * u_scale.x - 1.0, 1.0 - a_pos.y * u_scale.y, 0.0, 1.0); }\n";
static const char plain_source[] =
    "precision mediump float; uniform vec4 u_color;\n"
    "void main() { gl_FragColor = u_color; }\n";
static const char masked_source[] =
    "precision mediump float; uniform vec4 u_color; uniform sampler2D u_mask; varying vec2 v_uv;\n"
    "void main() { gl_FragColor = vec4(u_color.rgb, u_color.a * texture2D(u_mask, v_uv).a); }\n";

static int have_functions(void)
{
    return os.eglGetDisplay && os.eglInitialize && os.eglChooseConfig && os.eglCreateWindowSurface &&
           os.eglCreateContext && os.eglMakeCurrent && os.eglSwapBuffers && os.eglGetError &&
           os.glCreateShader && os.glShaderSource && os.glCompileShader && os.glGetShaderiv &&
           os.glCreateProgram && os.glAttachShader && os.glBindAttribLocation && os.glLinkProgram &&
           os.glGetProgramiv && os.glUseProgram && os.glGetUniformLocation && os.glUniform1i &&
           os.glUniform2f && os.glUniform4f && os.glViewport && os.glEnable && os.glDisable &&
           os.glBlendFunc && os.glClearColor && os.glClear && os.glGenTextures && os.glDeleteTextures &&
           os.glBindTexture && os.glActiveTexture && os.glPixelStorei && os.glTexImage2D &&
           os.glTexParameteri && os.glVertexAttribPointer && os.glEnableVertexAttribArray && os.glDrawArrays;
}

static u32 shader(u32 kind, const char *source)
{
    u32 s = os.glCreateShader(kind);
    i32 ok = 0;
    os.glShaderSource(s, 1, &source, NULL);
    os.glCompileShader(s);
    os.glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char why[200];
        why[0] = 0;
        if (os.glGetShaderInfoLog) os.glGetShaderInfoLog(s, (i32)sizeof why - 1, NULL, why);
        log_line("gfx: a shader did not compile: %s", why);
    }
    return s;
}

static u32 program(const char *fragment)
{
    u32 p = os.glCreateProgram();
    i32 ok = 0;
    os.glAttachShader(p, shader(GL_VERTEX_SHADER, vertex_source));
    os.glAttachShader(p, shader(GL_FRAGMENT_SHADER, fragment));
    os.glBindAttribLocation(p, 0, "a_pos");
    os.glBindAttribLocation(p, 1, "a_uv");
    os.glLinkProgram(p);
    os.glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) log_line("gfx: a shader program did not link");
    return ok ? p : 0;
}

int gfx_init(HANDLE window, i32 want_w, i32 want_h)
{
    static const i32 config_wanted[] = {EGL_RED_SIZE, 5, EGL_GREEN_SIZE, 6, EGL_BLUE_SIZE, 5,
                                        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                                        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_NONE};
    static const i32 context_wanted[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    void *configs[32], *config = NULL;
    i32 count = 0, pass, i;
    ready = 0;
    if (!have_functions()) {
        log_line("gfx: the graphics libraries or some of their functions are missing");
        return 0;
    }
    display = os.eglGetDisplay(NULL);
    if (!os.eglInitialize(display, &egl_major, &egl_minor)) {
        u32 first = (u32)os.eglGetError();
        /* Some libraries want the window's own device in place of "the default display". */
        if (os.GetDC) display = os.eglGetDisplay(os.GetDC(window));
        if (!os.GetDC || !os.eglInitialize(display, &egl_major, &egl_minor)) {
            log_line("gfx: eglInitialize failed, errors %x and %x", first, (u32)os.eglGetError());
            return 0;
        }
    }
    if (!os.eglChooseConfig(display, config_wanted, configs, countof(configs), &count) || count < 1) {
        log_line("gfx: no display configuration, error %x", (u32)os.eglGetError());
        return 0;
    }
    if (count > countof(configs)) count = countof(configs);
    if (os.eglBindAPI) os.eglBindAPI(EGL_OPENGL_ES_API);
    /* The library lists the deepest colour formats first, and a window may take only the format
     * it already has. So try the configurations that are exactly 5-6-5 first, then the others. */
    surface = NULL;
    for (pass = 0; pass < 2 && !surface; pass++) {
        for (i = 0; i < count && !surface; i++) {
            i32 r = 0, g = 0, b = 0;
            if (os.eglGetConfigAttrib) {
                os.eglGetConfigAttrib(display, configs[i], EGL_RED_SIZE, &r);
                os.eglGetConfigAttrib(display, configs[i], EGL_GREEN_SIZE, &g);
                os.eglGetConfigAttrib(display, configs[i], EGL_BLUE_SIZE, &b);
            }
            if ((r == 5 && g == 6 && b == 5) != (pass == 0)) continue;
            surface = os.eglCreateWindowSurface(display, configs[i], window, NULL);
            if (surface) {
                config = configs[i];
                log_line("gfx: configuration %d of %d, colour bits %d-%d-%d", i + 1, count, r, g, b);
            }
        }
    }
    if (!surface) {
        log_line("gfx: no window surface with any of %d configurations, last error %x", count, (u32)os.eglGetError());
        return 0;
    }
    context = os.eglCreateContext(display, config, NULL, context_wanted);
    if (!context || !os.eglMakeCurrent(display, surface, surface, context)) {
        log_line("gfx: no drawing context, error %x", (u32)os.eglGetError());
        return 0;
    }
    width = height = 0;
    if (os.eglQuerySurface) {
        os.eglQuerySurface(display, surface, EGL_WIDTH, &width);
        os.eglQuerySurface(display, surface, EGL_HEIGHT, &height);
    }
    if (width <= 0 || height <= 0) {
        width = want_w;
        height = want_h;
    }
    plain = program(plain_source);
    masked = program(masked_source);
    if (!plain || !masked) return 0;
    plain_scale = os.glGetUniformLocation(plain, "u_scale");
    plain_color = os.glGetUniformLocation(plain, "u_color");
    masked_scale = os.glGetUniformLocation(masked, "u_scale");
    masked_color = os.glGetUniformLocation(masked, "u_color");
    masked_sampler = os.glGetUniformLocation(masked, "u_mask");
    log_line("gfx: drawing surface %d x %d, EGL %d.%d", width, height, egl_major, egl_minor);
    {
        i32 n = 0;
        if (os.eglQueryString)
            n += fmt(facts + n, (i32)sizeof facts - n, "EGL vendor: %s\r\nEGL version: %s\r\nEGL extensions: %s\r\n",
                     os.eglQueryString(display, EGL_VENDOR), os.eglQueryString(display, EGL_VERSION),
                     os.eglQueryString(display, EGL_EXTENSIONS));
        if (os.glGetString)
            fmt(facts + n, (i32)sizeof facts - n, "GL vendor: %s\r\nGL renderer: %s\r\nGL version: %s\r\nGL extensions: %s\r\n",
                os.glGetString(GL_VENDOR), os.glGetString(GL_RENDERER), os.glGetString(GL_VERSION),
                os.glGetString(GL_EXTENSIONS));
    }
    ready = 1;
    return 1;
}

void gfx_shutdown(void)
{
    if (!display) return;
    os.eglMakeCurrent(display, NULL, NULL, NULL);
    if (context && os.eglDestroyContext) os.eglDestroyContext(display, context);
    if (surface && os.eglDestroySurface) os.eglDestroySurface(display, surface);
    if (os.eglTerminate) os.eglTerminate(display);
    display = surface = context = NULL;
    ready = 0;
}

i32 gfx_width(void) { return width; }
i32 gfx_height(void) { return height; }

void gfx_describe(Writer *w)
{
    writer_put(w, "back end: OpenGL ES\r\nready: %d\r\nsurface: %d x %d\r\nEGL: %d.%d\r\n", ready, width, height, egl_major, egl_minor);
    writer_bytes(w, facts, str_len(facts));
}

static u32 channel(Color c, i32 shift)
{
    u32 v = (c >> shift) & 0xFF;
    return v == 255 ? ONE : f32_ratio(v, 255);
}

void gfx_begin(Color clear)
{
    if (!ready) return;
    os.glViewport(0, 0, width, height);
    os.glDisable(GL_DEPTH_TEST);
    os.glDisable(GL_CULL_FACE);
    os.glEnable(GL_BLEND);
    os.glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    os.glClearColor(channel(clear, 16), channel(clear, 8), channel(clear, 0), ONE);
    os.glClear(GL_COLOR_BUFFER_BIT);
    os.glEnableVertexAttribArray(0);
    os.glEnableVertexAttribArray(1);
}

static void quad(u32 prog, i32 scale, i32 color, i32 x, i32 y, i32 w, i32 h, Color c)
{
    i16 v[16];
    v[0] = (i16)x;        v[1] = (i16)y;        v[2] = 0;  v[3] = 0;
    v[4] = (i16)(x + w);  v[5] = (i16)y;        v[6] = 1;  v[7] = 0;
    v[8] = (i16)x;        v[9] = (i16)(y + h);  v[10] = 0; v[11] = 1;
    v[12] = (i16)(x + w); v[13] = (i16)(y + h); v[14] = 1; v[15] = 1;
    os.glUseProgram(prog);
    os.glUniform2f(scale, f32_ratio(2, (u32)width), f32_ratio(2, (u32)height));
    os.glUniform4f(color, channel(c, 16), channel(c, 8), channel(c, 0), ONE);
    os.glVertexAttribPointer(0, 2, GL_SHORT, 0, 8, v);
    os.glVertexAttribPointer(1, 2, GL_SHORT, 0, 8, v + 2);
    os.glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

void gfx_fill(i32 x, i32 y, i32 w, i32 h, Color c)
{
    if (!ready || w <= 0 || h <= 0) return;
    quad(plain, plain_scale, plain_color, x, y, w, h, c);
}

i32 gfx_mask_create(i32 w, i32 h, const u8 *coverage)
{
    i32 i;
    if (!ready || w <= 0 || h <= 0 || w > 2048 || h > 2048) return 0;
    for (i = 0; i < MASKS && masks[i].texture; i++) {}
    if (i == MASKS) return 0;
    os.glGenTextures(1, &masks[i].texture);
    os.glBindTexture(GL_TEXTURE_2D, masks[i].texture);
    os.glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    os.glTexImage2D(GL_TEXTURE_2D, 0, GL_ALPHA, w, h, 0, GL_ALPHA, GL_UNSIGNED_BYTE, coverage);
    os.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    os.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    os.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    os.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    masks[i].w = (i16)w;
    masks[i].h = (i16)h;
    return i + 1;
}

void gfx_mask_free(i32 id)
{
    if (id < 1 || id > MASKS || !masks[id - 1].texture) return;
    if (ready) os.glDeleteTextures(1, &masks[id - 1].texture);
    masks[id - 1].texture = 0;
}

void gfx_mask_draw(i32 id, i32 x, i32 y, Color c)
{
    if (!ready || id < 1 || id > MASKS || !masks[id - 1].texture) return;
    os.glActiveTexture(GL_TEXTURE0);
    os.glBindTexture(GL_TEXTURE_2D, masks[id - 1].texture);
    os.glUseProgram(masked);
    os.glUniform1i(masked_sampler, 0);
    quad(masked, masked_scale, masked_color, x, y, masks[id - 1].w, masks[id - 1].h, c);
}

void gfx_end(void)
{
    if (ready) os.eglSwapBuffers(display, surface);
}

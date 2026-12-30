/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Copyright (C) 2026 Halsen Utvikling */
/* A stand-in for the unit's graphics library, for a test build on the PC.
 *
 * The drawing back end for the unit (src/gfx_gles.c) cannot be run here: the
 * PC has no OpenGL ES. This file implements the few graphics calls that back
 * end makes, the way the OpenGL ES 2.0 specification describes them, and
 * paints into a picture in memory. A test then draws every screen twice, once
 * through this and once through the PC's own back end, and requires the two
 * pictures to be the same pixel for pixel.
 *
 * It also counts every call that is not what it should be: a texture of the
 * wrong kind, vertices in the wrong order, a draw without the state it needs.
 * It proves the back end's own logic. It cannot prove what the unit's real
 * library does with the same calls.
 *
 * Numbers arrive as the bit patterns of floats, as they will on the unit, and
 * are turned back into fixed-point here with integers. */
#include "gfx.h"

#define W 768
#define H 856 /* the stage: design token stage-h */
#define ONE32 (1ll << 32)

#define GL_TRIANGLE_STRIP 5
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_BLEND 0x0BE2
#define GL_UNPACK_ALIGNMENT 0x0CF5
#define GL_TEXTURE_2D 0x0DE1
#define GL_UNSIGNED_BYTE 0x1401
#define GL_SHORT 0x1402
#define GL_ALPHA 0x1906
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_VERTEX_SHADER 0x8B31

static u32 picture[W * H];
static struct { u8 *data; i32 w, h; } textures[200];
static struct { int masked, linked; u32 scale[2], color[4]; i32 sampler; } programs[8];
static struct { u32 kind; int masked, sane; } shaders[16];
static struct { const u8 *data; i32 size, stride; u32 kind; int on; } attributes[2];
static u32 next_shader = 1, next_program = 1, next_texture = 1, current, bound, clear_bits[4];
static i32 unpack = 4, blending, blend_right, frames;
static u32 problems;

static void problem(const char *what)
{
    problems++;
    log_line("gl emulation: %s", what);
}

/* The value of a float's bit pattern, times 2^32. Only small non-negative numbers come here. */
static i64 fixed(u32 bits)
{
    i32 exponent = (i32)((bits >> 23) & 0xFF), shift;
    i64 mantissa = (i64)((bits & 0x7FFFFF) | 0x800000);
    if (bits >> 31) problem("a negative number where none is expected");
    if (exponent == 0) return 0;
    shift = exponent - 127 - 23 + 32;
    return shift >= 0 ? mantissa << shift : mantissa >> -shift;
}

static u32 channel(u32 bits)
{
    i64 v = (fixed(bits) * 255 + ONE32 / 2) >> 32;
    return v > 255 ? 255u : (u32)v;
}

static int contains(const char *text, const char *word)
{
    for (; *text; text++) {
        i32 i = 0;
        while (word[i] && text[i] == word[i]) i++;
        if (!word[i]) return 1;
    }
    return 0;
}

/* ---- EGL ---- */

/* Two configurations, the deeper one first as the specification orders them. Only the 5-6-5 one
 * can take the window, the way a 16-bit screen layer behaves. */
#define DEEP ((void *)(uptr)10)
#define PLAIN ((void *)(uptr)11)

static void *e_get_display(void *native) { return (void *)(uptr)1; }
static i32 e_initialize(void *display, i32 *major, i32 *minor) { *major = 1; *minor = 4; return 1; }
static i32 e_choose_config(void *display, const i32 *wanted, void **configs, i32 cap, i32 *count)
{
    if (cap < 2) { problem("only one configuration asked for"); return 0; }
    configs[0] = DEEP;
    configs[1] = PLAIN;
    *count = 2;
    return 1;
}
static i32 e_config_attribute(void *display, void *config, i32 attribute, i32 *value)
{
    i32 deep = config == DEEP;
    if (attribute == 0x3024 || attribute == 0x3022) *value = deep ? 8 : 5; /* red, blue */
    else if (attribute == 0x3023) *value = deep ? 8 : 6;                    /* green */
    else return 0;
    return 1;
}
static i32 e_bind_api(u32 api) { return 1; }
static void *e_create_surface(void *display, void *config, HANDLE window, const i32 *attributes_)
{
    if (config == PLAIN) return (void *)(uptr)3;
    problem("the deep configuration was tried before the one that matches the screen");
    return NULL;
}
static void *e_create_context(void *display, void *config, void *share, const i32 *attributes_)
{
    if (config != PLAIN) problem("the context was made for another configuration than the surface");
    return (void *)(uptr)4;
}
static i32 e_make_current(void *display, void *draw, void *read, void *context) { return 1; }
static i32 e_query_surface(void *display, void *surface, i32 attribute, i32 *value)
{
    *value = attribute == 0x3057 ? W : H;
    return 1;
}
static i32 e_swap(void *display, void *surface) { frames++; return 1; }
static i32 e_error(void) { return 0x3000; }
static const char *e_string(void *display, i32 name) { return "emulation"; }
static i32 e_destroy(void *display, void *object) { return 1; }
static i32 e_terminate(void *display) { return 1; }

/* ---- shaders and programs ---- */

static u32 g_create_shader(u32 kind)
{
    u32 id = next_shader++;
    if (id >= countof(shaders)) { problem("too many shaders"); return 0; }
    shaders[id].kind = kind;
    return id;
}

static void g_shader_source(u32 shader, i32 count, const char *const *text, const i32 *lengths)
{
    if (count != 1 || lengths) problem("shader source in an unexpected form");
    if (shaders[shader].kind == GL_VERTEX_SHADER)
        shaders[shader].sane = contains(text[0], "a_pos") && contains(text[0], "u_scale") && contains(text[0], "gl_Position");
    else
        shaders[shader].sane = contains(text[0], "u_color") && contains(text[0], "gl_FragColor");
    shaders[shader].masked = contains(text[0], "texture2D") && contains(text[0], "u_mask");
    if (!shaders[shader].sane) problem("a shader that lacks what it must hold");
}

static void g_compile(u32 shader) {}
static void g_shader_iv(u32 shader, u32 name, i32 *value) { *value = 1; }
static void g_shader_log(u32 shader, i32 cap, i32 *length, char *log) { if (cap > 0) log[0] = 0; }
static u32 g_create_program(void) { return next_program < countof(programs) ? next_program++ : 0; }
static void g_attach(u32 program, u32 shader) { if (shaders[shader].masked) programs[program].masked = 1; }

static void g_bind_attribute(u32 program, u32 index, const char *name)
{
    if (!((index == 0 && contains(name, "a_pos")) || (index == 1 && contains(name, "a_uv")))) problem("attribute bound to the wrong slot");
}

static void g_link(u32 program) { programs[program].linked = 1; }
static void g_program_iv(u32 program, u32 name, i32 *value) { *value = programs[program].linked; }
static void g_use(u32 program) { current = program; }

static i32 g_uniform_location(u32 program, const char *name)
{
    if (contains(name, "u_scale")) return (i32)program * 4;
    if (contains(name, "u_color")) return (i32)program * 4 + 1;
    if (contains(name, "u_mask")) return programs[program].masked ? (i32)program * 4 + 2 : -1;
    return -1;
}

static void g_uniform_1i(i32 location, i32 value)
{
    if (location < 0 || (u32)location / 4 != current || location % 4 != 2 || value != 0) problem("sampler set wrongly");
    else programs[current].sampler = value;
}

static void g_uniform_2f(i32 location, u32 x, u32 y)
{
    if (location < 0 || (u32)location / 4 != current || location % 4 != 0) { problem("scale set on the wrong program"); return; }
    programs[current].scale[0] = x;
    programs[current].scale[1] = y;
}

static void g_uniform_4f(i32 location, u32 x, u32 y, u32 z, u32 w)
{
    if (location < 0 || (u32)location / 4 != current || location % 4 != 1) { problem("colour set on the wrong program"); return; }
    programs[current].color[0] = x;
    programs[current].color[1] = y;
    programs[current].color[2] = z;
    programs[current].color[3] = w;
}

/* ---- state ---- */

static void g_viewport(i32 x, i32 y, i32 w, i32 h) { if (x || y || w != W || h != H) problem("viewport is not the whole surface"); }
static void g_enable(u32 capability) { if (capability == GL_BLEND) blending = 1; }
static void g_disable(u32 capability) { if (capability == GL_BLEND) blending = 0; }
static void g_blend(u32 source, u32 destination) { blend_right = source == GL_SRC_ALPHA && destination == GL_ONE_MINUS_SRC_ALPHA; }

static void g_clear_color(u32 r, u32 g, u32 b, u32 a)
{
    clear_bits[0] = r;
    clear_bits[1] = g;
    clear_bits[2] = b;
    clear_bits[3] = a;
}

static void g_clear(u32 mask)
{
    u32 c = (channel(clear_bits[0]) << 16) | (channel(clear_bits[1]) << 8) | channel(clear_bits[2]);
    i32 i;
    for (i = 0; i < W * H; i++) picture[i] = c;
}

/* ---- textures ---- */

static void g_gen_textures(i32 n, u32 *names)
{
    if (n != 1 || next_texture >= countof(textures)) { problem("texture names asked for in an unexpected way"); names[0] = 0; return; }
    names[0] = next_texture++;
}

static void g_delete_textures(i32 n, const u32 *names)
{
    if (n != 1 || !names[0] || names[0] >= countof(textures) || !textures[names[0]].data) { problem("a texture deleted that does not exist"); return; }
    mem_drop(textures[names[0]].data);
    textures[names[0]].data = NULL;
}

static void g_bind_texture(u32 target, u32 name) { if (target != GL_TEXTURE_2D) problem("wrong texture target"); bound = name; }
static void g_active_texture(u32 unit) { if (unit != 0x84C0) problem("wrong texture unit"); }
static void g_pixel_store(u32 name, i32 value) { if (name == GL_UNPACK_ALIGNMENT) unpack = value; }

static void g_tex_image(u32 target, i32 level, i32 internal, i32 w, i32 h, i32 border, u32 format, u32 kind, const void *pixels)
{
    if (target != GL_TEXTURE_2D || level || internal != GL_ALPHA || format != GL_ALPHA || kind != GL_UNSIGNED_BYTE || border ||
        unpack != 1 || !bound || bound >= countof(textures) || w <= 0 || h <= 0) {
        problem("a texture uploaded in a form the back end should not use");
        return;
    }
    mem_drop(textures[bound].data);
    textures[bound].data = (u8 *)mem_get((uptr)w * (uptr)h);
    memcpy(textures[bound].data, pixels, (uptr)w * (uptr)h);
    textures[bound].w = w;
    textures[bound].h = h;
}

static void g_tex_parameter(u32 target, u32 name, i32 value) {}

/* ---- drawing ---- */

static void g_attribute_pointer(u32 index, i32 size, u32 kind, u32 normalized, i32 stride, const void *data)
{
    if (index > 1 || size != 2 || kind != GL_SHORT || normalized) { problem("vertex data in an unexpected form"); return; }
    attributes[index].data = (const u8 *)data;
    attributes[index].size = size;
    attributes[index].stride = stride;
    attributes[index].kind = kind;
}

static void g_enable_attribute(u32 index) { if (index <= 1) attributes[index].on = 1; }

static i16 vertex(i32 attribute, i32 corner, i32 part)
{
    const u8 *p = attributes[attribute].data + corner * attributes[attribute].stride + part * 2;
    return (i16)(p[0] | (p[1] << 8));
}

/* The first pixel whose centre lies at or after an edge given in 2^-32 pixels. */
static i32 first_pixel(i64 edge)
{
    return (i32)((edge - ONE32 / 2 + ONE32 - 1) >> 32);
}

static u32 mix(u32 over, u32 under, u32 a)
{
    return (over * a + under * (255 - a) + 127) / 255;
}

static void g_draw(u32 mode, i32 first, i32 count)
{
    i32 x0, y0, x1, y1, left, top, right, bottom, row, col, corner;
    u32 r, g, b;
    if (mode != GL_TRIANGLE_STRIP || first || count != 4 || !attributes[0].on || !attributes[1].on || !current ||
        !programs[current].linked) {
        problem("a draw call in an unexpected form");
        return;
    }
    /* The four corners must come as: top left, top right, bottom left, bottom right, with texture corners to match. */
    for (corner = 0; corner < 4; corner++)
        if (vertex(1, corner, 0) != (corner & 1) || vertex(1, corner, 1) != (corner >> 1)) problem("texture corners in the wrong order");
    x0 = vertex(0, 0, 0);
    y0 = vertex(0, 0, 1);
    x1 = vertex(0, 3, 0);
    y1 = vertex(0, 3, 1);
    if (vertex(0, 1, 0) != x1 || vertex(0, 1, 1) != y0 || vertex(0, 2, 0) != x0 || vertex(0, 2, 1) != y1 || x1 < x0 || y1 < y0)
        problem("corners do not form an upright rectangle");
    /* position in pixels = coordinate * scale * half the surface, as the vertex shader and the viewport make it */
    left = first_pixel((i64)x0 * fixed(programs[current].scale[0]) * (W / 2));
    right = first_pixel((i64)x1 * fixed(programs[current].scale[0]) * (W / 2));
    top = first_pixel((i64)y0 * fixed(programs[current].scale[1]) * (H / 2));
    bottom = first_pixel((i64)y1 * fixed(programs[current].scale[1]) * (H / 2));
    r = channel(programs[current].color[0]);
    g = channel(programs[current].color[1]);
    b = channel(programs[current].color[2]);
    if (channel(programs[current].color[3]) != 255) problem("a colour that is not opaque");
    if (programs[current].masked) {
        if (!blending || !blend_right) problem("a mask drawn without blending");
        if (!bound || !textures[bound].data || textures[bound].w != x1 - x0 || textures[bound].h != y1 - y0) {
            problem("a mask drawn at another size than its texture");
            return;
        }
    }
    for (row = top; row < bottom; row++) {
        if (row < 0 || row >= H) continue;
        for (col = left; col < right; col++) {
            u32 a = 255, under;
            if (col < 0 || col >= W) continue;
            if (programs[current].masked) a = textures[bound].data[(row - top) * textures[bound].w + (col - left)];
            if (!a) continue;
            under = picture[row * W + col];
            picture[row * W + col] = (mix(r, (under >> 16) & 255, a) << 16) | (mix(g, (under >> 8) & 255, a) << 8) | mix(b, under & 255, a);
        }
    }
}

static const char *g_string(u32 name) { return "emulation"; }
static u32 g_error(void) { return 0; }

void gl_emulation_install(void)
{
    os.eglGetDisplay = e_get_display;
    os.eglInitialize = e_initialize;
    os.eglChooseConfig = e_choose_config;
    os.eglGetConfigAttrib = e_config_attribute;
    os.eglBindAPI = e_bind_api;
    os.eglCreateWindowSurface = e_create_surface;
    os.eglCreateContext = e_create_context;
    os.eglMakeCurrent = e_make_current;
    os.eglQuerySurface = e_query_surface;
    os.eglSwapBuffers = e_swap;
    os.eglGetError = e_error;
    os.eglQueryString = e_string;
    os.eglDestroyContext = e_destroy;
    os.eglDestroySurface = e_destroy;
    os.eglTerminate = e_terminate;
    os.glCreateShader = g_create_shader;
    os.glShaderSource = g_shader_source;
    os.glCompileShader = g_compile;
    os.glGetShaderiv = g_shader_iv;
    os.glGetShaderInfoLog = g_shader_log;
    os.glCreateProgram = g_create_program;
    os.glAttachShader = g_attach;
    os.glBindAttribLocation = g_bind_attribute;
    os.glLinkProgram = g_link;
    os.glGetProgramiv = g_program_iv;
    os.glUseProgram = g_use;
    os.glGetUniformLocation = g_uniform_location;
    os.glUniform1i = g_uniform_1i;
    os.glUniform2f = g_uniform_2f;
    os.glUniform4f = g_uniform_4f;
    os.glViewport = g_viewport;
    os.glEnable = g_enable;
    os.glDisable = g_disable;
    os.glBlendFunc = g_blend;
    os.glClearColor = g_clear_color;
    os.glClear = g_clear;
    os.glGenTextures = g_gen_textures;
    os.glDeleteTextures = g_delete_textures;
    os.glBindTexture = g_bind_texture;
    os.glActiveTexture = g_active_texture;
    os.glPixelStorei = g_pixel_store;
    os.glTexImage2D = g_tex_image;
    os.glTexParameteri = g_tex_parameter;
    os.glVertexAttribPointer = g_attribute_pointer;
    os.glEnableVertexAttribArray = g_enable_attribute;
    os.glDrawArrays = g_draw;
    os.glGetString = g_string;
    os.glGetError = g_error;
}

static void put32(u8 *p, u32 v)
{
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
    p[2] = (u8)(v >> 16);
    p[3] = (u8)(v >> 24);
}

/* The same picture file the PC's own back end writes, so the two can be compared byte for byte. */
int gfx_save_bmp(const wch *relative)
{
    static u8 line[W * 3];
    u8 head[54];
    i32 row, col;
    HANDLE file = out_create(relative);
    int ok = 1;
    log_line("gl emulation: %u problems, %d frames shown", problems, frames);
    if (file == BAD_HANDLE) return 0;
    memset(head, 0, sizeof head);
    head[0] = 'B';
    head[1] = 'M';
    put32(head + 2, 54 + W * 3 * H);
    put32(head + 10, 54);
    put32(head + 14, 40);
    put32(head + 18, W);
    put32(head + 22, H);
    head[26] = 1;
    head[28] = 24;
    put32(head + 34, W * 3 * H);
    ok &= file_write(file, head, 54);
    for (row = H - 1; row >= 0; row--) {
        for (col = 0; col < W; col++) {
            u32 c = picture[row * W + col];
            line[col * 3] = (u8)c;
            line[col * 3 + 1] = (u8)(c >> 8);
            line[col * 3 + 2] = (u8)(c >> 16);
        }
        ok &= file_write(file, line, W * 3);
    }
    file_close(file);
    return ok && problems == 0;
}

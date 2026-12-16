// API 巡览：原生 GL 画布（examples/api_tours/canvas_gl）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/canvas_gl/。
// 页面上有一块 320×240 的 <canvas>：宿主用自己的 OpenGL 调用往里画一个旋转的三角形（GLSL 1.30 的 attribute / varying 写法，
// 三个顶点三种颜色，4 倍多重采样），画在 KUI 的帧回调里（set_draw_callback，连续模式每帧一次，request_frame 只出一帧）；
// 「Next background」则在回调之外、begin 与 end 之间清一次底色。GL 函数一律经 get_proc_address 取，不链接任何 GL 库。
// 画好之后宿主读回画布的像素逐项核对：期望值按三角形的几何（旋转、纵横比、重心坐标插值颜色）手算，不是拿同一份输出和自己比；
// #tour-result 最后是「PASS n/n」，页面按钮改参数后重画，用例的像素步骤再核对屏幕上合成出来的画面。
//
// Windows（WGL）与 Linux（X11 / GLX）+ 真 GPU 渲染器有原生 GL 画布；别的平台 / 渲染器（macOS、CPU 光栅、KUI_FORCE_CPU=1、软件 GL——
// Mesa llvmpipe 等，除非设了只用于测试 / 诊断的 KUI_GL_CANVAS_ALLOW_SOFTWARE_GL=1）上 isSupported 为假、取上下文失败且画布不被锁定：
// 页面写「not supported」，需要 GL 的检查记 skip，其余检查照常，仍以 PASS 收尾。
//
// 这份源码同时编成原生 C++（kui_api_canvas_gl）与 C++ Wrapper（kui_cpp_api_canvas_gl），差异在下面的几个小函数里抹平：
//   * 取上下文：原生是 HTMLCanvasElement::createNativeGL()，Wrapper 是 Element::createNativeGL()（同一个对象、归元素所有）；
//   * isSupported：原生取 Document*，Wrapper 取 Window*；
//   * 出错：C ABI 拒绝的调用（非画布元素取上下文）在 Wrapper 里抛 kui::Error，原生没有这个入口（dynamic_cast 就取不到）——这条检查
//     只在 Wrapper 侧核（kui::tour::kHasStatusCodes），原生记 skip。
#include <kui/kui.h>
#include <kui/html/canvas_rendering_context_2d.h>
#include <kui/html/native_gl_canvas.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../native/common/tour_runtime.h"

namespace {

using kui::tour::check;
using kui::tour::cat;

constexpr const char* kEntryId = "api_tours/canvas_gl";
constexpr double kPi = 3.14159265358979323846;

kui::Document* g_doc = nullptr;
kui::Element* g_canvas = nullptr;
kui::NativeGLCanvas* g_gl = nullptr;

void set_text(const char* id, const std::string& text) {
    if (kui::Element* element = g_doc->getElementById(id)) element->setTextContent(text);
}

// ---- 原生 C++ 与 Wrapper 的差异 ---------------------------------------------------------------

bool gl_supported(kui::Window& window) {
#ifdef KUI_CPP_WRAPPER
    return kui::NativeGLCanvas::isSupported(&window);
#else
    return kui::NativeGLCanvas::isSupported(window.document());
#endif
}

kui::NativeGLCanvas* gl_of(kui::Element& element, const kui::NativeGLCanvasOptions& options) {
#ifdef KUI_CPP_WRAPPER
    return element.createNativeGL(options);
#else
    auto* canvas = dynamic_cast<kui::HTMLCanvasElement*>(&element);
    return canvas ? canvas->createNativeGL(options) : nullptr;
#endif
}

kui::CanvasRenderingContext2D* context_2d_of(kui::Element& element) {
#ifdef KUI_CPP_WRAPPER
    return element.context2D();
#else
    auto* canvas = dynamic_cast<kui::HTMLCanvasElement*>(&element);
    return canvas ? canvas->context2D() : nullptr;
#endif
}

// ---- GL 函数：全部经 get_proc_address 取，类型自己声明（不需要任何 GL 头文件或库） ----------------------

#ifdef _WIN32
#define KGL __stdcall
#else
#define KGL
#endif

// 常量（OpenGL 的数值，写在这里省掉 GL 头）。
constexpr unsigned GL_COLOR_BUFFER_BIT = 0x4000;
constexpr unsigned GL_TRIANGLES = 0x0004;
constexpr unsigned GL_FLOAT = 0x1406;
constexpr unsigned GL_ARRAY_BUFFER = 0x8892;
constexpr unsigned GL_STATIC_DRAW = 0x88E4;
constexpr unsigned GL_VERTEX_SHADER = 0x8B31;
constexpr unsigned GL_FRAGMENT_SHADER = 0x8B30;
constexpr unsigned GL_COMPILE_STATUS = 0x8B81;
constexpr unsigned GL_LINK_STATUS = 0x8B82;
constexpr unsigned GL_FRAMEBUFFER_BINDING = 0x8CA6;
constexpr unsigned GL_VIEWPORT = 0x0BA2;

#define KUI_GL_FUNCTIONS(X)                                                                                      X(Viewport, "glViewport", void, (int, int, int, int))                                                        X(ClearColor, "glClearColor", void, (float, float, float, float))                                            X(Clear, "glClear", void, (unsigned))                                                                        X(DrawArrays, "glDrawArrays", void, (unsigned, int, int))                                                    X(GetError, "glGetError", unsigned, ())                                                                      X(GetIntegerv, "glGetIntegerv", void, (unsigned, int*))                                                      X(CreateShader, "glCreateShader", unsigned, (unsigned))                                                      X(ShaderSource, "glShaderSource", void, (unsigned, int, const char* const*, const int*))                     X(CompileShader, "glCompileShader", void, (unsigned))                                                        X(GetShaderiv, "glGetShaderiv", void, (unsigned, unsigned, int*))                                            X(GetShaderInfoLog, "glGetShaderInfoLog", void, (unsigned, int, int*, char*))                                X(CreateProgram, "glCreateProgram", unsigned, ())                                                            X(AttachShader, "glAttachShader", void, (unsigned, unsigned))                                                X(BindAttribLocation, "glBindAttribLocation", void, (unsigned, unsigned, const char*))                       X(LinkProgram, "glLinkProgram", void, (unsigned))                                                            X(GetProgramiv, "glGetProgramiv", void, (unsigned, unsigned, int*))                                          X(GetProgramInfoLog, "glGetProgramInfoLog", void, (unsigned, int, int*, char*))                              X(UseProgram, "glUseProgram", void, (unsigned))                                                              X(GetUniformLocation, "glGetUniformLocation", int, (unsigned, const char*))                                  X(Uniform1f, "glUniform1f", void, (int, float))                                                              X(Uniform2f, "glUniform2f", void, (int, float, float))                                                       X(GenBuffers, "glGenBuffers", void, (int, unsigned*))                                                        X(BindBuffer, "glBindBuffer", void, (unsigned, unsigned))                                                    X(BufferData, "glBufferData", void, (unsigned, std::ptrdiff_t, const void*, unsigned))                       X(EnableVertexAttribArray, "glEnableVertexAttribArray", void, (unsigned))                                    X(DisableVertexAttribArray, "glDisableVertexAttribArray", void, (unsigned))                                  X(VertexAttribPointer, "glVertexAttribPointer", void, (unsigned, int, unsigned, unsigned char, int, const void*))     X(DeleteShader, "glDeleteShader", void, (unsigned))                                                          X(DeleteProgram, "glDeleteProgram", void, (unsigned))                                                        X(DeleteBuffers, "glDeleteBuffers", void, (int, const unsigned*))

struct Gl {
#define KUI_GL_MEMBER(name, symbol, ret, args) ret(KGL* name) args = nullptr;
    KUI_GL_FUNCTIONS(KUI_GL_MEMBER)
#undef KUI_GL_MEMBER
};

Gl g_f;
int g_functions = 0;      // 要取的函数个数
int g_functions_missing = 0;

// 取全部 GL 函数，返回取不到的个数。
int load_functions(kui::NativeGLCanvas& gl) {
    g_functions = 0;
    g_functions_missing = 0;
#define KUI_GL_LOAD(name, symbol, ret, args)                                                  {                                                                                             ++g_functions;                                                                            g_f.name = reinterpret_cast<decltype(g_f.name)>(gl.getProcAddress(symbol));               if (!g_f.name) ++g_functions_missing;                                                 }
    KUI_GL_FUNCTIONS(KUI_GL_LOAD)
#undef KUI_GL_LOAD
    return g_functions_missing;
}

// ---- 着色器：GLSL 1.30，用 attribute / varying 的兼容写法（宿主要的是 GL 2.1 + FBO 之上的任何驱动） --------------------

const char* const k_vertex_shader =
    "#version 130\n"
    "attribute vec2 aPos;\n"
    "attribute vec3 aColor;\n"
    "uniform float uAngle;\n"
    "uniform vec2 uScale;\n"
    "varying vec3 vColor;\n"
    "void main() {\n"
    "  float c = cos(uAngle);\n"
    "  float s = sin(uAngle);\n"
    "  vec2 p = vec2(c * aPos.x - s * aPos.y, s * aPos.x + c * aPos.y);\n"
    "  gl_Position = vec4(p * uScale, 0.0, 1.0);\n"
    "  vColor = aColor;\n"
    "}\n";

const char* const k_fragment_shader =
    "#version 130\n"
    "varying vec3 vColor;\n"
    "void main() {\n"
    "  gl_FragColor = vec4(vColor, 1.0);\n"
    "}\n";

// ---- 三角形的几何与颜色（检查的期望值也是从这里手算出来的） ---------------------------------------------------

// 模型空间的三个顶点（x 向右、y 向上，范围 -1～1）：顶点 A 在上，B 在左下，C 在右下。
const double k_model[3][2] = {{0.0, 0.8}, {-0.7, -0.6}, {0.7, -0.6}};

struct Rgb {
    int r, g, b;
};
// 两套顶点颜色：rgb（红 / 绿 / 蓝）与 warm（琥珀 / 玫红 / 紫）。
const Rgb k_themes[2][3] = {{{239, 68, 68}, {34, 197, 94}, {59, 130, 246}}, {{245, 158, 11}, {225, 29, 72}, {139, 92, 246}}};
const char* const k_theme_names[2] = {"rgb", "warm"};
// 两种底色：slate（#0f172a）与 indigo（#312e81）。
const Rgb k_backgrounds[2] = {{15, 23, 42}, {49, 46, 129}};
const char* const k_background_names[2] = {"slate", "indigo"};

int g_angle = 0;          // 度，0～359
int g_theme = 0;
int g_background = 0;
int g_draws = 0;          // 绘制回调被调用的次数
int g_explicit_draws = 0; // begin / end 之间画过的帧数
int g_lost = 0, g_restored = 0, g_resized = 0;
unsigned g_event_w = 0, g_event_h = 0;
unsigned g_size_w = 320, g_size_h = 240;  // 位图尺寸（宿主要的）
bool g_small = false;                     // 位图缩成一半

// 第一次绘制回调里记下的状态（回调结束后再核对）。
struct CallbackState {
    bool seen = false;
    bool framebuffer_bound = false;
    bool viewport_full = false;
    bool error_clear = false;
    bool begin_refused = false;
    unsigned generation = 0;
    unsigned frame_w = 0, frame_h = 0;
    bool origin_bottom_left = false;
};
CallbackState g_cb;

// 屏幕上（图像坐标，y 向下）顶点 i 在角度 angle 时的位置。
void vertex_px(int i, double angle_deg, double w, double h, double* x, double* y) {
    const double a = angle_deg * kPi / 180.0;
    const double c = std::cos(a), s = std::sin(a);
    const double rx = c * k_model[i][0] - s * k_model[i][1];
    const double ry = s * k_model[i][0] + c * k_model[i][1];
    const double nx = rx * (h / w);  // 与着色器里的 uScale 一致：旋转时形状不被纵横比拉变
    const double ny = ry;
    *x = (nx + 1.0) / 2.0 * w;
    *y = (1.0 - ny) / 2.0 * h;
}

// 一个检查点：三个重心坐标权重（都为 0 表示「三角形外」的角落点，角落由 corner 给出）。
struct Sample {
    const char* name;
    double weights[3];
    bool inside;
    double corner_x, corner_y;  // inside 为假时，在位图里的比例位置
};
const Sample k_samples[] = {
    {"near A", {0.85, 0.075, 0.075}, true, 0, 0},     {"near B", {0.075, 0.85, 0.075}, true, 0, 0},
    {"near C", {0.075, 0.075, 0.85}, true, 0, 0},     {"centre", {1.0 / 3, 1.0 / 3, 1.0 / 3}, true, 0, 0},
    {"top-left corner", {0, 0, 0}, false, 0.03, 0.03}, {"bottom-right corner", {0, 0, 0}, false, 0.97, 0.97},
};

// 采样点在位图里的像素与期望颜色。
void sample_expected(const Sample& sample, double angle_deg, unsigned w, unsigned h, int theme, int background,
                     int* px, int* py, Rgb* want) {
    if (!sample.inside) {
        *px = static_cast<int>(sample.corner_x * w);
        *py = static_cast<int>(sample.corner_y * h);
        *want = k_backgrounds[background];
        return;
    }
    double x = 0, y = 0;
    for (int i = 0; i < 3; ++i) {
        double vx = 0, vy = 0;
        vertex_px(i, angle_deg, w, h, &vx, &vy);
        x += sample.weights[i] * vx;
        y += sample.weights[i] * vy;
    }
    *px = static_cast<int>(x);
    *py = static_cast<int>(y);
    double r = 0, g = 0, b = 0;
    for (int i = 0; i < 3; ++i) {
        r += sample.weights[i] * k_themes[theme][i].r;
        g += sample.weights[i] * k_themes[theme][i].g;
        b += sample.weights[i] * k_themes[theme][i].b;
    }
    *want = {static_cast<int>(r + 0.5), static_cast<int>(g + 0.5), static_cast<int>(b + 0.5)};
}

// 读回整张画布：返回顶行在前的 RGBA（预乘 alpha 在这里恒为不透明，不必还原）。
bool read_canvas(std::vector<std::uint8_t>* rgba, unsigned* w, unsigned* h) {
    *w = g_gl->width();
    *h = g_gl->height();
    if (*w == 0 || *h == 0) return false;
    std::vector<std::uint8_t> bottom_up(static_cast<std::size_t>(*w) * *h * 4);
    if (!g_gl->readPixels(bottom_up.data())) return false;
    rgba->assign(bottom_up.size(), 0);
    for (unsigned y = 0; y < *h; ++y)
        for (unsigned x = 0; x < *w * 4; ++x)
            (*rgba)[static_cast<std::size_t>(y) * *w * 4 + x] = bottom_up[static_cast<std::size_t>(*h - 1 - y) * *w * 4 + x];
    return true;
}

// 读回的画面在每个检查点上是否等于期望色；不符的写进 detail。
bool canvas_matches(double angle_deg, int theme, int background, std::string* detail) {
    std::vector<std::uint8_t> rgba;
    unsigned w = 0, h = 0;
    if (!read_canvas(&rgba, &w, &h)) {
        *detail = "readPixels failed";
        return false;
    }
    bool all = true;
    for (const Sample& sample : k_samples) {
        int px = 0, py = 0;
        Rgb want{};
        sample_expected(sample, angle_deg, w, h, theme, background, &px, &py, &want);
        const std::uint8_t* got = &rgba[(static_cast<std::size_t>(py) * w + px) * 4];
        const int tolerance = sample.inside ? 12 : 3;
        const bool ok = std::abs(got[0] - want.r) <= tolerance && std::abs(got[1] - want.g) <= tolerance &&
                        std::abs(got[2] - want.b) <= tolerance && got[3] == 255;
        if (!ok) {
            all = false;
            *detail += cat(sample.name, " @(", px, ",", py, ") want (", want.r, ",", want.g, ",", want.b, ") got (",
                           static_cast<int>(got[0]), ",", static_cast<int>(got[1]), ",", static_cast<int>(got[2]), ",",
                           static_cast<int>(got[3]), "); ");
        }
    }
    return all;
}

// ---- GL 对象与一帧的绘制 -------------------------------------------------------------------------------

unsigned g_program = 0, g_vbo = 0;
int g_loc_angle = -1, g_loc_scale = -1;
unsigned g_objects_generation = 0;  // 这些对象是在哪一代上下文里建的
bool g_objects_ready = false;
std::string g_build_log;

unsigned compile_shader(unsigned type, const char* source) {
    const unsigned shader = g_f.CreateShader(type);
    g_f.ShaderSource(shader, 1, &source, nullptr);
    g_f.CompileShader(shader);
    int ok = 0;
    g_f.GetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512] = {};
        g_f.GetShaderInfoLog(shader, sizeof log, nullptr, log);
        g_build_log += cat(type == GL_VERTEX_SHADER ? "vertex: " : "fragment: ", log, " ");
        g_f.DeleteShader(shader);
        return 0;
    }
    return shader;
}

// 在当前（回调里或 begin / end 之间的）上下文里建着色器程序和顶点缓冲。
bool build_objects(unsigned generation) {
    g_build_log.clear();
    g_program = 0;
    g_vbo = 0;
    const unsigned vs = compile_shader(GL_VERTEX_SHADER, k_vertex_shader);
    const unsigned fs = compile_shader(GL_FRAGMENT_SHADER, k_fragment_shader);
    if (!vs || !fs) return false;
    const unsigned program = g_f.CreateProgram();
    g_f.AttachShader(program, vs);
    g_f.AttachShader(program, fs);
    g_f.BindAttribLocation(program, 0, "aPos");
    g_f.BindAttribLocation(program, 1, "aColor");
    g_f.LinkProgram(program);
    g_f.DeleteShader(vs);
    g_f.DeleteShader(fs);
    int linked = 0;
    g_f.GetProgramiv(program, GL_LINK_STATUS, &linked);
    if (!linked) {
        char log[512] = {};
        g_f.GetProgramInfoLog(program, sizeof log, nullptr, log);
        g_build_log += cat("link: ", log);
        g_f.DeleteProgram(program);
        return false;
    }
    g_program = program;
    g_loc_angle = g_f.GetUniformLocation(program, "uAngle");
    g_loc_scale = g_f.GetUniformLocation(program, "uScale");
    g_f.GenBuffers(1, &g_vbo);
    g_objects_generation = generation;
    g_objects_ready = g_loc_angle >= 0 && g_loc_scale >= 0 && g_vbo != 0;
    return g_objects_ready;
}

// 画一帧：清底色，转 g_angle 度画三角形。回调里与 begin / end 之间共用。
void render(const kui::NativeGLFrame& frame) {
    if (!g_objects_ready || g_objects_generation != frame.contextGeneration) build_objects(frame.contextGeneration);
    g_f.Viewport(0, 0, static_cast<int>(frame.width), static_cast<int>(frame.height));
    const Rgb& bg = k_backgrounds[g_background];
    g_f.ClearColor(bg.r / 255.0f, bg.g / 255.0f, bg.b / 255.0f, 1.0f);
    g_f.Clear(GL_COLOR_BUFFER_BIT);
    if (!g_objects_ready) return;
    float vertices[15];
    for (int i = 0; i < 3; ++i) {
        vertices[i * 5 + 0] = static_cast<float>(k_model[i][0]);
        vertices[i * 5 + 1] = static_cast<float>(k_model[i][1]);
        vertices[i * 5 + 2] = k_themes[g_theme][i].r / 255.0f;
        vertices[i * 5 + 3] = k_themes[g_theme][i].g / 255.0f;
        vertices[i * 5 + 4] = k_themes[g_theme][i].b / 255.0f;
    }
    g_f.UseProgram(g_program);
    g_f.Uniform1f(g_loc_angle, static_cast<float>(g_angle * kPi / 180.0));
    g_f.Uniform2f(g_loc_scale, static_cast<float>(frame.height) / static_cast<float>(frame.width), 1.0f);
    g_f.BindBuffer(GL_ARRAY_BUFFER, g_vbo);
    g_f.BufferData(GL_ARRAY_BUFFER, sizeof vertices, vertices, GL_STATIC_DRAW);
    g_f.EnableVertexAttribArray(0);
    g_f.EnableVertexAttribArray(1);
    g_f.VertexAttribPointer(0, 2, GL_FLOAT, 0, 5 * sizeof(float), reinterpret_cast<const void*>(0));
    g_f.VertexAttribPointer(1, 3, GL_FLOAT, 0, 5 * sizeof(float), reinterpret_cast<const void*>(2 * sizeof(float)));
    g_f.DrawArrays(GL_TRIANGLES, 0, 3);
    g_f.DisableVertexAttribArray(0);
    g_f.DisableVertexAttribArray(1);
    g_f.BindBuffer(GL_ARRAY_BUFFER, 0);
    g_f.UseProgram(0);
}

// 绘制回调：KUI 每个要出的帧调用一次，GL 上下文已当前、画布的帧缓冲已绑好、状态是文档化的默认值。
void on_draw(kui::NativeGLCanvas& gl, const kui::NativeGLFrame& frame) {
    ++g_draws;
    if (!g_cb.seen) {
        g_cb.seen = true;
        int bound = -1;
        int viewport[4] = {-1, -1, -1, -1};
        g_f.GetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
        g_f.GetIntegerv(GL_VIEWPORT, viewport);
        g_cb.framebuffer_bound = bound == static_cast<int>(frame.framebuffer);
        g_cb.viewport_full = viewport[0] == 0 && viewport[1] == 0 && viewport[2] == static_cast<int>(frame.width) &&
                             viewport[3] == static_cast<int>(frame.height);
        g_cb.error_clear = g_f.GetError() == 0;
        // 回调里不能再 begin。
        kui::NativeGLFrame ignored;
        bool refused = false;
        const int status = kui::tour::statusOf([&] { refused = !gl.beginFrame(&ignored); });
        g_cb.begin_refused = status == kui::tour::kStatusOk && refused;
        g_cb.generation = frame.contextGeneration;
        g_cb.frame_w = frame.width;
        g_cb.frame_h = frame.height;
        g_cb.origin_bottom_left = frame.originBottomLeft;
    }
    if (gl.continuous()) g_angle = (g_angle + 2) % 360;  // 只有连续模式的帧才转；request_frame 的单帧用宿主设好的角度
    render(frame);
}

// 上下文事件：尺寸变了要重画；换了窗口 / 后端之后 GL 对象全部失效，下一帧重建。
void on_event(kui::NativeGLCanvas& gl, kui::NativeGLEvent event, unsigned width, unsigned height) {
    switch (event) {
    case kui::NativeGLEvent::Lost:
        ++g_lost;
        g_objects_ready = false;
        break;
    case kui::NativeGLEvent::Restored:
        ++g_restored;
        g_objects_ready = false;
        gl.requestFrame();
        break;
    case kui::NativeGLEvent::Resized:
        ++g_resized;
        g_event_w = width;
        g_event_h = height;
        gl.requestFrame();
        break;
    }
}

// begin / end 之间画一帧（回调之外）。成功返回 true。
bool draw_explicit() {
    kui::NativeGLFrame frame;
    if (!g_gl->beginFrame(&frame)) return false;
    render(frame);
    ++g_explicit_draws;
    return g_gl->endFrame();
}

// ---- 读数 ----------------------------------------------------------------------------------------------

void refresh_readout() {
    if (!g_gl) return;
    set_text("gl-out", cat("state=", g_gl->continuous() ? "running" : "paused", " | angle=", g_angle, " | theme=", k_theme_names[g_theme],
                           " | bg=", k_background_names[g_background], " | size=", g_gl->width(), "x", g_gl->height()));
    set_text("gl-draws", cat("draws=", g_draws));
    set_text("gl-events", cat("events: lost=", g_lost, " restored=", g_restored, " resized=", g_resized));
}

// ---- 检查 ----------------------------------------------------------------------------------------------

constexpr const char* kNoGl = "no native GL canvas on this platform / renderer";

void skip_gl_checks() {
    const char* names[] = {"glcanvas.not_a_canvas", "glcanvas.locked", "glcanvas.info", "glcanvas.proc_address",
                           "glcanvas.begin_end", "glcanvas.program", "glcanvas.draw_pixels", "glcanvas.request_frame",
                           "glcanvas.frame_state", "glcanvas.continuous", "glcanvas.resize", "glcanvas.events"};
    for (const char* name : names) kui::tour::skip(name, kNoGl);
}

// 不支持：isSupported 为假，取上下文失败，画布没被锁定（还能拿 2D 上下文）。
void check_unsupported() {
    kui::tour::runGroup("glcanvas", [] {
        kui::NativeGLCanvasOptions options;
        g_gl = gl_of(*g_canvas, options);
        check("glcanvas.support", g_gl == nullptr, "createNativeGL returned a context although isSupported is false");
        g_gl = nullptr;
        check("glcanvas.unsupported_not_locked", context_2d_of(*g_canvas) != nullptr,
              "a canvas that could not get a native GL context must stay free for 2D");
    });
    set_text("gl-status", "Native GL canvas: not supported on this platform or renderer - GL checks skipped");
    set_text("gl-info-out", "GL info: not available");
    skip_gl_checks();
    kui::tour::finish();
}

// 创建上下文、取信息与函数、登记回调。返回是否可以继续核对。
bool acquire() {
    kui::NativeGLCanvasOptions options;
    options.msaaSamples = 4;
    g_gl = gl_of(*g_canvas, options);
    check("glcanvas.support", g_gl != nullptr, "isSupported is true but createNativeGL returned no context");
    if (!g_gl) return false;
    set_text("gl-status", "Native GL canvas: available");
    set_text("btn-run", "Resume");  // 连续模式要等开场的几项检查做完才开（见 main 里的阶段）

    // 非画布元素：C ABI 返回 INVALID_ARG，Wrapper 抛 kui::Error；原生 C++ 没有这个入口。
    if (kui::tour::kHasStatusCodes) {
        int status = kui::tour::kStatusOk;
#ifdef KUI_CPP_WRAPPER
        if (kui::Element* body = g_doc->body()) {
            status = kui::tour::statusOf([&] { body->createNativeGL(kui::NativeGLCanvasOptions()); });
        }
#endif
        check("glcanvas.not_a_canvas", status == kui::tour::kStatusInvalidArg, cat("status ", status));
    } else {
        kui::tour::skip("glcanvas.not_a_canvas", "native C++ has no entry point on a non-canvas element");
    }
    check("glcanvas.locked", context_2d_of(*g_canvas) == nullptr,
          "a canvas with a native GL context must not hand out a 2D context");

    kui::NativeGLInfo info;
    const bool have_info = g_gl->info(&info);
    set_text("gl-info-out", have_info ? cat("GL info: ", info.glVersion, " | ", info.glRenderer, " | ", info.glVendor, " | maxTex=",
                                            info.maxTextureSize, " | samples=", info.samples, "/", info.maxSamples)
                                      : std::string("GL info: unavailable"));
    const unsigned expected_samples = info.maxSamples >= 4 ? 4 : (info.maxSamples >= 2 ? info.maxSamples : 0);
    check("glcanvas.info",
          have_info && !info.glVersion.empty() && !info.glRenderer.empty() && info.maxTextureSize >= 1024 &&
              info.samples == expected_samples,
          cat("version ", info.glVersion, " maxTex ", info.maxTextureSize, " samples ", info.samples, " want ", expected_samples));

    const int missing = load_functions(*g_gl);
    // 不存在的名字：Windows（WGL）上一定取不到（空）；Linux（GLX）的 glXGetProcAddress 对任何名字都可能给出非空的分派入口
    // （glvnd / Mesa 就是这样，kui_c.h 第 21 节写明），那里取到与取不到都对。
    const void* unknown = g_gl->getProcAddress("glThisFunctionDoesNotExist");
#ifdef _WIN32
    const bool unknown_ok = unknown == nullptr;
#else
    (void)unknown;
    const bool unknown_ok = true;
#endif
    check("glcanvas.proc_address", missing == 0 && unknown_ok,
          cat(missing, " of ", g_functions, " functions missing; unknown name handled=", unknown_ok));
    g_gl->setDrawCallback(on_draw);
    g_gl->setEventCallback(on_event);
    return missing == 0;
}

// 阶段 A（开场，事件循环之前）：begin / end 之间建对象、画 0°、读回核对。
void phase_explicit() {
    kui::tour::runGroup("glcanvas", [] {
        // 回调之外的 end 没有 begin：false。
        const bool end_alone = !g_gl->endFrame();
        kui::NativeGLFrame frame;
        const bool began = g_gl->beginFrame(&frame);
        bool nested_refused = false;
        if (began) {
            nested_refused = !g_gl->beginFrame(nullptr);
            int bound = -1;
            g_f.GetIntegerv(GL_FRAMEBUFFER_BINDING, &bound);
            const bool state_ok = bound == static_cast<int>(frame.framebuffer) && frame.originBottomLeft &&
                                  frame.contextGeneration >= 1 && frame.width == g_gl->width() && frame.height == g_gl->height();
            render(frame);
            ++g_explicit_draws;
            const bool ended = g_gl->endFrame();
            check("glcanvas.begin_end", end_alone && nested_refused && state_ok && ended && g_gl->inFrame() == false,
                  cat("end alone refused=", end_alone, " nested refused=", nested_refused, " state ok=", state_ok, " ended=", ended));
        } else {
            check("glcanvas.begin_end", false, "beginFrame refused outside the frame callback");
        }
        check("glcanvas.program", g_objects_ready, g_build_log.empty() ? "program or buffer missing" : g_build_log);
        std::string detail;
        const bool matches = canvas_matches(g_angle, g_theme, g_background, &detail);
        check("glcanvas.draw_pixels", matches, detail);
    });
}

// 阶段 B：Step 一帧（request_frame）。基线：回调次数 + 1，画面是 +15°。
int g_draws_before_step = 0;
int g_angle_before_step = 0;

void phase_step_start() {
    g_draws_before_step = g_draws;
    g_angle_before_step = g_angle;
    g_angle = (g_angle + 15) % 360;
    g_gl->requestFrame();
}

void phase_step_check() {
    kui::tour::runGroup("glcanvas", [] {
        std::string detail;
        const bool one_frame = g_draws == g_draws_before_step + 1;
        const bool matches = canvas_matches(g_angle, g_theme, g_background, &detail);
        check("glcanvas.request_frame", one_frame && matches && g_angle == (g_angle_before_step + 15) % 360,
              cat("callbacks ", g_draws - g_draws_before_step, " (want 1) angle ", g_angle, " ", detail));
    });
}

// 阶段 C：连续模式。回调连着来，第一次回调里记下的状态也在这里核对。
int g_draws_at_continuous = 0;

void phase_continuous_start() {
    g_draws_at_continuous = g_draws;
    g_gl->setContinuous(true);
    set_text("btn-run", "Pause");
}

void phase_continuous_check() {
    kui::tour::runGroup("glcanvas", [] {
        const int frames = g_draws - g_draws_at_continuous;
        check("glcanvas.continuous", g_gl->continuous() && frames >= 5, cat("callbacks in the window: ", frames));
        check("glcanvas.frame_state",
              g_cb.seen && g_cb.framebuffer_bound && g_cb.viewport_full && g_cb.error_clear && g_cb.begin_refused &&
                  g_cb.generation >= 1 && g_cb.frame_w == g_gl->width() && g_cb.frame_h == g_gl->height() &&
                  g_cb.origin_bottom_left,
              cat("seen=", g_cb.seen, " fb=", g_cb.framebuffer_bound, " viewport=", g_cb.viewport_full, " error clear=",
                  g_cb.error_clear, " begin refused=", g_cb.begin_refused, " size ", g_cb.frame_w, "x", g_cb.frame_h));
    });
}

// 阶段 D：改位图尺寸。先停下连续模式，缩成一半（Resized 事件、新尺寸、重画后画面对得上），再改回来，最后恢复连续。
int g_resized_before = 0;

void phase_resize_start() {
    g_gl->setContinuous(false);
    g_resized_before = g_resized;
    g_gl->resize(160, 120);
    g_small = true;
}

void phase_resize_check() {
    kui::tour::runGroup("glcanvas", [] {
        std::string detail;
        const bool event_ok = g_resized == g_resized_before + 1 && g_event_w == 160 && g_event_h == 120;
        const bool size_ok = g_gl->width() == 160 && g_gl->height() == 120;
        const bool matches = canvas_matches(g_angle, g_theme, g_background, &detail);
        check("glcanvas.resize", event_ok && size_ok && matches,
              cat("events +", g_resized - g_resized_before, " last ", g_event_w, "x", g_event_h, " size ", g_gl->width(), "x",
                  g_gl->height(), " ", detail));
    });
    g_gl->resize(320, 240);
    g_small = false;
}

void phase_resize_back_check() {
    kui::tour::runGroup("glcanvas", [] {
        std::string detail;
        const bool matches = canvas_matches(g_angle, g_theme, g_background, &detail);
        const bool size_ok = g_gl->width() == 320 && g_gl->height() == 240;
        check("glcanvas.events", g_resized == g_resized_before + 2 && g_lost == 0 && g_restored == 0 && size_ok && matches,
              cat("resized ", g_resized - g_resized_before, " lost ", g_lost, " restored ", g_restored, " ", detail));
    });
    g_gl->setContinuous(true);
    set_text("btn-run", "Pause");
    refresh_readout();
    kui::tour::finish();
}

// ---- 面板按钮 --------------------------------------------------------------------------------------------

void on_run() {
    if (!g_gl) return;
    const bool run = !g_gl->continuous();
    g_gl->setContinuous(run);
    set_text("btn-run", run ? "Pause" : "Resume");
    refresh_readout();
}

void on_step() {
    if (!g_gl) return;
    g_angle = (g_angle + 15) % 360;
    g_gl->requestFrame();
    refresh_readout();
}

void on_reset() {
    if (!g_gl) return;
    g_angle = 0;
    g_gl->requestFrame();
    refresh_readout();
}

void on_color() {
    if (!g_gl) return;
    g_theme = (g_theme + 1) % 2;
    g_gl->requestFrame();
    refresh_readout();
}

void on_background() {
    if (!g_gl) return;
    g_background = (g_background + 1) % 2;
    draw_explicit();
    refresh_readout();
}

void on_size() {
    if (!g_gl) return;
    g_small = !g_small;
    g_gl->resize(g_small ? 160 : 320, g_small ? 120 : 240);
    refresh_readout();
}

// 点 #id 就跑 handler（找不到按钮记一条失败的检查）。
void on_click(const char* id, void (*handler)()) {
    kui::Element* button = g_doc->getElementById(id);
    if (!button) {
        check(cat("ui.", id), false, "button missing");
        return;
    }
    button->addEventListener("click", [handler](kui::Event&) { handler(); });
}

}  // namespace

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = "KUI API — Native GL canvas",
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    if (!host.load(kEntryId)) return 2;
    host.start();
    g_doc = window->document();
    kui::tour::begin(*g_doc);
    kui::tour::bindThemeButton(*g_doc);

    on_click("btn-run", on_run);
    on_click("btn-step", on_step);
    on_click("btn-reset", on_reset);
    on_click("btn-color", on_color);
    on_click("btn-bg", on_background);
    on_click("btn-size", on_size);

    g_canvas = g_doc->getElementById("cv-gl");
    if (!g_canvas) {
        check("glcanvas.page", false, "#cv-gl missing");
        kui::tour::finish();
        return kui::Platform::run();
    }
    if (!gl_supported(*window)) {
        check_unsupported();
        return kui::Platform::run();
    }

    kui::tour::runGroup("glcanvas", [] {
        if (!acquire()) {
            skip_gl_checks();
            kui::tour::finish();
            return;
        }
        phase_explicit();
        refresh_readout();
        kui::Platform::setInterval([] { refresh_readout(); }, 100);
        // 事件循环起来之后分阶段：先 Step 一帧，再连续，再改尺寸；每一段之后核对。
        kui::Platform::setTimeout([] { phase_step_start(); }, 150);
        kui::Platform::setTimeout([] { phase_step_check(); }, 450);
        kui::Platform::setTimeout([] { phase_continuous_start(); }, 500);
        kui::Platform::setTimeout([] { phase_continuous_check(); }, 1000);
        kui::Platform::setTimeout([] { phase_resize_start(); }, 1050);
        kui::Platform::setTimeout([] { phase_resize_check(); }, 1350);
        kui::Platform::setTimeout([] { phase_resize_back_check(); }, 1650);
    });
    return kui::Platform::run();
}

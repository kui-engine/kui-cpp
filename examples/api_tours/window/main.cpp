// API 巡览：原生窗口（examples/api_tours/window）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/window/。
// 启动时宿主改标题、尺寸与位置（onResize 回调与窗口的 "resize" 监听，逐个移除），最大化 / 全屏各走一圈，改窗框形状，
// 设不透明度 / 置顶 / 光标 / 输入法候选位置，装原生菜单栏，绑快捷键，用模拟点击驱动一个隐藏的托盘图标，读 DevTools 状态并截图——
// 最后核对窗口完全回到原样。每条检查在 #tour-log 写一行，#tour-result 是「PASS n/n (known bugs: 1)」。
// 最小化、停止 DevTools 与托盘右键菜单 / 气泡只放在虚线按钮后面：它们会让渲染停下、断开检查器的连接或弹系统弹窗。
//
// 这份源码同时编成原生 C++（kui_api_window）与 C++ Wrapper（kui_cpp_api_window），两边差异：
//   * 错误码：Wrapper 失败的 setter 抛 kui::Error（status() 是 C ABI 的错误码），原生 API 不报错误码（kui::tour::statusOf 原生恒为 0，
//     检查落在读回的结果上）。只靠错误码才能核的那一半（不透明度 -0.1 / 1.5、光标 99 应得 INVALID_ARG）原生侧不调，同名检查只核两边都有的部分。
//   * 菜单项 id：Wrapper 的 MenuItemDef 带 id，Window::setMenuItemChecked / setMenuItemEnabled / clearMenuBar 按 id 改；原生 MenuItemDef 没有 id、
//     Window 只有 setMenuBar 与 menuBar()——本文件的 Menu 小节在原生侧照 C ABI 的实现做：记住菜单定义，按 id 改勾选 / 禁用后重新 setMenuBar，
//     清除是 menuBar().destroy()，找不到 id 记成 kStatusNotFound。
//   * 窗口能否接受输入（只有 Windows 有）：Wrapper Window::isEnabled / setEnabled（其它平台抛 NOT_SUPPORTED）；原生 Window 没有，在 Windows 上对原生句柄
//     IsWindowEnabled / EnableWindow（与 C ABI kui_window_is_enabled / set_enabled 同一做法），其它平台原生侧 skip（不被用例断言）。
//   * 渲染设备像素比：Wrapper Document::setRenderDevicePixelRatio；原生交给文档的渲染后端 setDevicePixelRatio（与 C ABI 同一实现）。
//   * 按键注入走 kui::tour::injectKey（两边都直达文档的 EventDispatcher）：注入的 F7 触发不了窗口快捷键，记为已知缺陷
//     （sc.devtools-key-reaches-shortcut）；真实按键在 Windows 上向原生窗口发 WM_KEYDOWN / WM_KEYUP，其它平台没有注入办法，sc.native-key-fires 记 skip。
// Window::title() 总是读整个标题，所以 C 版的标题小缓冲区检查在 C++ 没有对应写法，不做（Go / Rust 同）。
// 只有 C++ 有的检查：state.hide_show（hide / isVisible / show；C / Go / Rust 的示例集在别处覆盖这些导出）。
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <kui/kui.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <string>

#include "../../native/common/tour_runtime.h"

namespace {

using kui::tour::cat;
using kui::tour::check;
using kui::tour::kHasStatusCodes;
using kui::tour::kStatusInvalidArg;
using kui::tour::kStatusNotFound;
using kui::tour::kStatusNotSupported;
using kui::tour::kStatusOk;
using kui::tour::known;
using kui::tour::skip;
using kui::tour::statusOf;

constexpr const char* kEntryId = "api_tours/window";
constexpr const char* kTitle = "KUI API — Window";

// 光标样式（Window::setCursor 的取值，与 CSS cursor / C ABI 的 KUI_C_CURSOR_* 同序）与托盘事件（C ABI 的 KUI_C_TRAY_*）。
constexpr kui::u8 kCursorDefault = 1;
constexpr kui::u8 kCursorCrosshair = 3;
constexpr kui::u8 kCursorWait = 9;
enum TrayEvent { kTrayClick = 0, kTrayDoubleClick = 1, kTrayRightClick = 2, kTrayBalloonClick = 3 };

kui::Document* g_doc = nullptr;
kui::Window* g_window = nullptr;
kui::tour::Host* g_host = nullptr;

std::string fixed(double value, int digits) {
    char buf[48];
    std::snprintf(buf, sizeof buf, "%.*f", digits, value);
    return buf;
}

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (kui::Element* element = byId(id)) element->setTextContent(text);
}

// ---- 小读数 -----------------------------------------------------------------------------------------

struct Geometry {
    int width = 0, height = 0, x = 0, y = 0;
};

Geometry geometry() {
    Geometry g;
    g.width = static_cast<int>(g_window->width());
    g.height = static_cast<int>(g_window->height());
    const kui::Point position = g_window->position();
    g.x = static_cast<int>(position.x);
    g.y = static_cast<int>(position.y);
    return g;
}

// 窗口的一个标志：1 / 0；读取时抛错（Wrapper）为 -1（C 版输出值没被写时的样子）。
int flag(const std::function<bool()>& getter) {
    try {
        return getter() ? 1 : 0;
    } catch (const std::exception&) {
        return -1;
    }
}

int isMaximized() { return flag([] { return g_window->isMaximized(); }); }
int isMinimized() { return flag([] { return g_window->isMinimized(); }); }
int isFullscreen() { return flag([] { return g_window->isFullscreen(); }); }
int isVisible() { return flag([] { return g_window->isVisible(); }); }
int hasFocus() { return flag([] { return g_window->hasFocus(); }); }
int shouldClose() { return flag([] { return g_window->shouldClose(); }); }

// 页面 Lua 里一个数（tostring 之后的文字）；没有脚本引擎或算不出来时为 -1。
double luaNumber(const char* code) {
#ifdef KUI_HAS_SCRIPTING
    kui::ScriptEngine* script = g_host ? g_host->script() : nullptr;
    if (!script) return -1.0;
    const kui::ScriptResult result = script->eval(code, "tour");
    const std::string text = result.success ? std::string(result.value.asString()) : std::string();
    return text.empty() ? -1.0 : std::atof(text.c_str());
#else
    (void)code;
    return -1.0;
#endif
}

bool nearF(float a, float b) { return a - b < 0.01f && b - a < 0.01f; }

// 自检必须留下的样子。
std::string g_origTitle;
Geometry g_orig;
int g_origFrameless = 0, g_origShadow = 0, g_origSizeable = 0;

// 向原生窗口发一次真实的按下 / 抬起——键盘走的那条路，窗口快捷键在那里匹配。只有 Windows 能发；其它平台返回 false。
bool sendNativeKey(unsigned virtualKey) {
#ifdef _WIN32
    void* handle = g_window->nativeHandle();
    if (!handle) return false;
    SendMessageW(static_cast<HWND>(handle), WM_KEYDOWN, static_cast<WPARAM>(virtualKey), static_cast<LPARAM>(1));
    SendMessageW(static_cast<HWND>(handle), WM_KEYUP, static_cast<WPARAM>(virtualKey), static_cast<LPARAM>(0xC0000001u));
    return true;
#else
    (void)virtualKey;
    return false;
#endif
}

#ifdef _WIN32
constexpr unsigned kKeyF7 = VK_F7;
#else
constexpr unsigned kKeyF7 = 0x76u;
#endif

// ---- 两边差异：窗口能否接受输入、渲染设备像素比 ----------------------------------------------------------------

// 窗口是否接受输入：1 / 0；这个平台没有这个概念时为 -1（Wrapper 抛 NOT_SUPPORTED；原生只有 Windows 有原生句柄可问）。
int windowEnabled() {
#ifdef KUI_CPP_WRAPPER
    return flag([] { return g_window->isEnabled(); });
#elif defined(_WIN32)
    return ::IsWindowEnabled(static_cast<HWND>(g_window->nativeHandle())) ? 1 : 0;
#else
    return -1;
#endif
}

int setWindowEnabledStatus(bool enabled) {
#ifdef KUI_CPP_WRAPPER
    return statusOf([&] { g_window->setEnabled(enabled); });
#else
    return kui::examples::setWindowEnabled(*g_window, enabled) ? kStatusOk : kStatusNotSupported;
#endif
}

int setRenderRatioStatus(float ratio) {
#ifdef KUI_CPP_WRAPPER
    return statusOf([&] { g_doc->setRenderDevicePixelRatio(ratio); });
#else
    kui::RenderBackend* backend = g_doc->renderBackend();
    if (!backend) return kStatusNotSupported;
    backend->setDevicePixelRatio(ratio);
    return kStatusOk;
#endif
}

// ---- 标题、尺寸、位置、尺寸变化通知 ------------------------------------------------------------------------

int g_resizeCalls = 0;
kui::u32 g_resizeW = 0, g_resizeH = 0;
int g_eventsA = 0, g_eventsB = 0;

void showResize() {
    setText("resize-out", cat("on_resize ", g_resizeW, "x", g_resizeH, " (callbacks=", g_resizeCalls, ")"));
}

void checkGeometry() {
    const std::string hostTitle = "kui_api_window: title set by the host";

    check("win.get_title", g_origTitle == kTitle, cat("title '", g_origTitle, "'"));
    int status = statusOf([&] { g_window->setTitle(hostTitle); });
    std::string title = g_window->title();
    check("win.set_title", status == kStatusOk && title == hostTitle, cat("status ", status, " title '", title, "'"));
    g_window->setTitle(g_origTitle);
    title = g_window->title();
    check("win.set_title-restore", title == g_origTitle, cat("title '", title, "'"));

    float ratio = 0.0f;
    status = statusOf([&] { ratio = g_window->devicePixelRatio(); });
    const double luaRatio = luaNumber("return tostring(window.devicePixelRatio)");
    check("win.get_device_pixel_ratio", status == kStatusOk && ratio > 0.0f && nearF(ratio, static_cast<float>(luaRatio)),
          cat("status ", status, " ratio ", fixed(ratio, 3), ", Lua window.devicePixelRatio ", fixed(luaRatio, 3)));
    // width() / height() 是客户区的设备像素；页面看到的是 CSS px。
    const double innerWidth = luaNumber("return tostring(window.innerWidth)");
    check("win.get_size",
          g_orig.width > 0 && g_orig.height > 0 && innerWidth * ratio - g_orig.width < 1.5 && g_orig.width - innerWidth * ratio < 1.5,
          cat("size ", g_orig.width, "x", g_orig.height, ", innerWidth ", innerWidth, " x ratio ", fixed(ratio, 2)));
    void* handle = nullptr;
    status = statusOf([&] { handle = g_window->nativeHandle(); });
#ifdef _WIN32
    check("win.get_native_handle", status == kStatusOk && handle && IsWindow(static_cast<HWND>(handle)),
          cat("status ", status, " handle ", handle));
#else
    check("win.get_native_handle", status == kStatusOk && handle, cat("status ", status, " handle ", handle));
#endif

    // 两个 "resize" 监听与尺寸回调，再逐个移除。
    g_window->onResize([](kui::u32 width, kui::u32 height) {
        g_resizeCalls++;
        g_resizeW = width;
        g_resizeH = height;
        showResize();
    });
    const kui::u32 listenerA = g_window->addEventListener("resize", [](kui::Event&) { g_eventsA++; });
    g_window->addEventListener("resize", [](kui::Event&) { g_eventsB++; });
    status = statusOf([&] { g_window->resize(g_orig.width - 60, g_orig.height - 40); });
    Geometry g = geometry();
    check("win.resize", status == kStatusOk && g.width == g_orig.width - 60 && g.height == g_orig.height - 40,
          cat("status ", status, " size ", g.width, "x", g.height, ", wanted ", g_orig.width - 60, "x", g_orig.height - 40));
    check("win.on_resize",
          g_resizeCalls > 0 && static_cast<int>(g_resizeW) == g.width && static_cast<int>(g_resizeH) == g.height,
          cat(g_resizeCalls, " callback(s), last ", g_resizeW, "x", g_resizeH));
    check("win.add_event_listener-resize", g_eventsA > 0 && g_eventsB > 0, cat("listener a ", g_eventsA, ", b ", g_eventsB));

    int a = g_eventsA;
    int b = g_eventsB;
    status = statusOf([&] { g_window->removeEventListener("resize", listenerA); });
    g_window->resize(g_orig.width - 30, g_orig.height - 20);
    check("win.remove_event_listener", status == kStatusOk && g_eventsA == a && g_eventsB > b,
          cat("status ", status, ", removed listener ", a, " -> ", g_eventsA, ", kept listener ", b, " -> ", g_eventsB));
    a = g_eventsA;
    b = g_eventsB;
    const int calls = g_resizeCalls;
    status = statusOf([&] { g_window->removeEventListeners("resize"); });
    g_window->resize(g_orig.width, g_orig.height);
    g = geometry();
    check("win.remove_event_listeners", status == kStatusOk && g_eventsA == a && g_eventsB == b && g_resizeCalls > calls,
          cat("status ", status, ", listeners ", a, "/", b, " -> ", g_eventsA, "/", g_eventsB, ", callback ", calls, " -> ",
              g_resizeCalls));
    check("win.resize-back", g.width == g_orig.width && g.height == g_orig.height, cat("size ", g.width, "x", g.height));

    status = statusOf([&] { g_window->setPosition(g_orig.x + 24, g_orig.y + 16); });
    g = geometry();
    check("win.get_position", status == kStatusOk && g.x == g_orig.x + 24 && g.y == g_orig.y + 16,
          cat("status ", status, " moved to (", g.x, ", ", g.y, "), wanted (", g_orig.x + 24, ", ", g_orig.y + 16, ")"));
    g_window->setPosition(g_orig.x, g_orig.y);
}

// ---- 最大化 / 还原、全屏、焦点、关闭标志 -------------------------------------------------------------------

void checkState() {
    check("state.is_minimized", isMinimized() == 0, cat("is_minimized ", isMinimized()));
    check("state.should_close", shouldClose() == 0, cat("should_close ", shouldClose()));
    // 关闭请求：取消了 "close" 事件的监听器否决它，窗口留着（close() 是强制关闭，这里不调：会结束巡览）。
    {
        int closeEvents = 0;
        bool closed = true;
        const kui::u32 listener = g_window->addEventListener("close", [&closeEvents](kui::Event& event) {
            ++closeEvents;
            event.preventDefault();
        });
        const int request = statusOf([&] { closed = g_window->requestClose(); });
        g_window->removeEventListener("close", listener);
        check("state.request_close-vetoed", request == kStatusOk && !closed && closeEvents == 1 && shouldClose() == 0,
              cat("status ", request, " closed ", closed, " close events ", closeEvents, " should_close ", shouldClose()));
    }
    const int focused = hasFocus();
    check("state.has_focus", focused == 0 || focused == 1, cat("focused ", focused));

    check("state.is_maximized-initial", isMaximized() == 0, cat("is_maximized ", isMaximized()));
    int status = statusOf([] { g_window->maximize(); });
    Geometry g = geometry();
    check("state.maximize", status == kStatusOk && isMaximized() == 1 && g.width >= g_orig.width,
          cat("status ", status, " is_maximized ", isMaximized(), " size ", g.width, "x", g.height));
    status = statusOf([] { g_window->restore(); });
    g = geometry();
    check("state.restore", status == kStatusOk && isMaximized() == 0 && g.width == g_orig.width && g.height == g_orig.height,
          cat("status ", status, " is_maximized ", isMaximized(), " size ", g.width, "x", g.height));

    check("state.is_fullscreen-initial", isFullscreen() == 0, cat("is_fullscreen ", isFullscreen()));
    status = statusOf([] { g_window->setFullscreen(true); });
    g = geometry();
    check("state.set_fullscreen", status == kStatusOk && isFullscreen() == 1 && g.width >= g_orig.width,
          cat("status ", status, " is_fullscreen ", isFullscreen(), " size ", g.width, "x", g.height));
    status = statusOf([] { g_window->setFullscreen(false); });
    g = geometry();
    check("state.set_fullscreen-exit",
          status == kStatusOk && isFullscreen() == 0 && g.width == g_orig.width && g.height == g_orig.height &&
              g.x == g_orig.x && g.y == g_orig.y,
          cat("status ", status, " is_fullscreen ", isFullscreen(), " geometry ", g.width, "x", g.height, " at (", g.x, ", ",
              g.y, ")"));

    // 只有 C++ 有（C / Go / Rust 在别的示例里覆盖 hide / is_visible）：把窗口藏一下再显示，几何不变。
    const int shownBefore = isVisible();
    const int hidden = statusOf([] { g_window->hide(); });
    const int whileHidden = isVisible();
    const int shown = statusOf([] { g_window->show(); });
    const int shownAfter = isVisible();
    g = geometry();
    check("state.hide_show",
          hidden == kStatusOk && shown == kStatusOk && shownBefore == 1 && whileHidden == 0 && shownAfter == 1 &&
              g.width == g_orig.width && g.height == g_orig.height && g.x == g_orig.x && g.y == g_orig.y,
          cat("visible ", shownBefore, " -> hide ", hidden, " -> ", whileHidden, " -> show ", shown, " -> ", shownAfter,
              ", geometry ", g.width, "x", g.height, " at (", g.x, ", ", g.y, ")"));
}

// ---- 窗框形状：圆角、无框、阴影 ---------------------------------------------------------------------------

std::string radiiText(const kui::WindowFrameRadii& r) {
    return cat(fixed(r.topLeft, 1), " ", fixed(r.topRight, 1), " ", fixed(r.bottomRight, 1), " ", fixed(r.bottomLeft, 1));
}

struct FrameState {
    int frameless = -1, shadow = -1, sizeable = -1;
};

FrameState frameState() {
    FrameState s;
    s.frameless = g_window->isFrameless() ? 1 : 0;
    s.shadow = g_window->hasFramelessShadow() ? 1 : 0;
    s.sizeable = g_window->isFramelessSizeable() ? 1 : 0;
    return s;
}

void checkFrame() {
    kui::Optional<kui::WindowFrameRadii> r = g_window->frameRadii();
    check("frame.get_frame_radii-none", !r, r ? cat("radii ", radiiText(*r)) : std::string("none"));
    g_window->setFrameRadius(12.0f);
    r = g_window->frameRadii();
    check("frame.set_frame_radius",
          r && nearF(r->topLeft, 12.0f) && nearF(r->topRight, 12.0f) && nearF(r->bottomRight, 12.0f) &&
              nearF(r->bottomLeft, 12.0f),
          r ? cat("radii ", radiiText(*r)) : std::string("radii none"));
    g_window->setFrameRadii(kui::WindowFrameRadii(16.0f, 4.0f, 16.0f, 4.0f));
    r = g_window->frameRadii();
    check("frame.set_frame_radii",
          r && nearF(r->topLeft, 16.0f) && nearF(r->topRight, 4.0f) && nearF(r->bottomRight, 16.0f) && nearF(r->bottomLeft, 4.0f),
          r ? cat("radii ", radiiText(*r)) : std::string("radii none"));
    // 负的圆角不是合法形状：这次调用什么也不改。
    statusOf([] { g_window->setFrameRadii(kui::WindowFrameRadii(-1.0f, 4.0f, 4.0f, 4.0f)); });
    r = g_window->frameRadii();
    check("frame.set_frame_radii-negative-ignored", r && nearF(r->topLeft, 16.0f) && nearF(r->topRight, 4.0f),
          r ? cat("radii ", radiiText(*r)) : std::string("radii none"));
    int status = statusOf([] { g_window->clearFrameRadius(); });
    check("frame.clear_frame_radius", status == kStatusOk && !g_window->frameRadii(), cat("status ", status));

    status = statusOf([] { g_window->setFrameless(true); });
    const int frameless = g_window->isFrameless() ? 1 : 0;
    Geometry g = geometry();
    check("frame.set_frameless", status == kStatusOk && frameless == 1 && g.width == g_orig.width && g.height == g_orig.height,
          cat("status ", status, " frameless ", frameless, " client ", g.width, "x", g.height));
    status = statusOf([] { g_window->setFramelessShadow(true); });
    const int shadow = g_window->hasFramelessShadow() ? 1 : 0;
    check("frame.set_frameless_shadow", status == kStatusOk && shadow == 1, cat("status ", status, " shadow ", shadow));
    g_window->setFramelessShadow(g_origShadow != 0);
    g_window->setFrameless(g_origFrameless != 0);
    const FrameState s = frameState();
    g = geometry();
    check("frame.get_frame_state-restored",
          s.frameless == g_origFrameless && s.shadow == g_origShadow && s.sizeable == g_origSizeable && g.width == g_orig.width &&
              g.height == g_orig.height,
          cat("state ", s.frameless, "/", s.shadow, "/", s.sizeable, " (was ", g_origFrameless, "/", g_origShadow, "/",
              g_origSizeable, ") client ", g.width, "x", g.height));
}

// ---- 宿主集成：立即出一帧、允许 / 禁止输入、渲染像素比、基准路径、隐藏创建的窗口 ------------------------------------

void checkHost() {
    int status = statusOf([] { g_window->processFrame(); });
    check("host.process_frame", status == kStatusOk, cat("status ", status));

    // 允许 / 禁止输入只有 Windows 有：其它平台 Wrapper 报 NOT_SUPPORTED，原生没有可问的句柄（skip）。
    const int wasEnabled = windowEnabled();
    if (wasEnabled < 0) {
        if (kHasStatusCodes) {
            status = setWindowEnabledStatus(false);
            check("host.set_enabled", status == kStatusNotSupported, cat("status ", status));
        } else {
            skip("host.set_enabled", "a window accepts or refuses input only on Windows");
        }
    } else {
        setWindowEnabledStatus(false);
        const int disabled = windowEnabled() == 0 ? 1 : 0;
        setWindowEnabledStatus(true);
        check("host.set_enabled", wasEnabled == 1 && disabled == 1 && windowEnabled() == 1,
              cat("was ", wasEnabled, ", disabled ", disabled, ", now ", windowEnabled()));
    }

    // 把渲染像素比设成它现在的值，页面保持原样。
    const float ratio = g_window->devicePixelRatio();
    status = setRenderRatioStatus(ratio);
    check("host.set_render_device_pixel_ratio", status == kStatusOk, cat("status ", status, " ratio ", fixed(ratio, 3)));

    const std::string original = g_doc->basePath();
    g_doc->setBasePath("assets/");
    const std::string changed = g_doc->basePath();
    g_doc->setBasePath(original);
    check("host.set_get_base_path", changed == "assets/" && std::string(g_doc->basePath()) == original,
          cat("changed '", changed, "', restored '", g_doc->basePath(), "'"));

    // 隐藏创建的窗口（不闪一下）：还藏着时渲染第一帧，再显示。
    {
        kui::WindowConfig config;
        config.title = "kui-hidden";
        config.width = 320;
        config.height = 200;
        config.frameless = true;
        config.sizeable = true;
        config.frameRadius = 8.0f;
        config.visible = false;
        bool hidden = false, shown = false;
        std::string error;
        try {
            auto extra = kui::Window::create(config);
            if (!extra) {
                error = "Window::create returned null";
            } else {
                hidden = !extra->isVisible();
                extra->processFrame();
                extra->show();
                shown = extra->isVisible();
            }
        } catch (const std::exception& thrown) {
            error = thrown.what();
        }
        check("host.create_hidden_window", error.empty() && hidden && shown,
              cat("error '", error, "', hidden at creation ", hidden, ", visible after show ", shown));
    }

    // 无框窗口可以拖边改尺寸：切一下再放回。
    const bool sizeable = g_window->isFramelessSizeable();
    g_window->setFramelessSizeable(!sizeable);
    const bool toggled = g_window->isFramelessSizeable();
    g_window->setFramelessSizeable(sizeable);
    check("host.set_frameless_sizeable", toggled == !sizeable && g_window->isFramelessSizeable() == sizeable,
          cat("was ", sizeable, ", toggled ", toggled, ", restored ", g_window->isFramelessSizeable()));
}

// ---- 不透明度、置顶、光标、输入法候选位置 -------------------------------------------------------------------

void imeCaret(float* x, float* y) {
    kui::Element* input = byId("ime-input");
    const kui::Rect rect = input ? input->boundingClientRect() : kui::Rect{};
    *x = rect.x + 4.0f;
    *y = rect.y + rect.height;
}

void checkLook() {
    // 越界的不透明度 / 光标应得 INVALID_ARG：只有 Wrapper 报得出错误码，原生侧不做这几次调用。
    int status = statusOf([] { g_window->setOpacity(0.85f); });
    int low = kStatusInvalidArg, high = kStatusInvalidArg;
    if (kHasStatusCodes) {
        low = statusOf([] { g_window->setOpacity(-0.1f); });
        high = statusOf([] { g_window->setOpacity(1.5f); });
    }
    check("look.set_opacity",
          status == kStatusOk && low == kStatusInvalidArg && high == kStatusInvalidArg &&
              statusOf([] { g_window->setOpacity(1.0f); }) == kStatusOk,
          cat("0.85 -> ", status, ", -0.1 -> ", low, ", 1.5 -> ", high));
    status = statusOf([] { g_window->setAlwaysOnTop(true); });
    check("look.set_always_on_top", status == kStatusOk && statusOf([] { g_window->setAlwaysOnTop(false); }) == kStatusOk,
          cat("status ", status));
    status = statusOf([] { g_window->setCursor(kCursorCrosshair); });
    low = kStatusInvalidArg;
    if (kHasStatusCodes) low = statusOf([] { g_window->setCursor(99); });
    check("look.set_cursor",
          status == kStatusOk && low == kStatusInvalidArg && statusOf([] { g_window->setCursor(kCursorDefault); }) == kStatusOk,
          cat("crosshair -> ", status, ", 99 -> ", low));
    status = statusOf([] { g_window->setCursorVisible(false); });
    check("look.set_cursor_visible", status == kStatusOk && statusOf([] { g_window->setCursorVisible(true); }) == kStatusOk,
          cat("status ", status));
    float x, y;
    imeCaret(&x, &y);
    status = statusOf([&] { g_window->setImeCandidatePos(x, y); });
    check("look.set_ime_candidate_pos", status == kStatusOk, cat("status ", status, " at (", fixed(x, 0), ", ", fixed(y, 0), ")"));
}

// ---- 原生菜单栏 ----------------------------------------------------------------------------------------
// 菜单：View > Word wrap（可勾选，id 1）、分隔线、Reload（id 2）、Zoom > Zoom in（id 3）/ Zoom out（id 4）。

const std::uint32_t kMenuWrap = 1, kMenuReload = 2, kMenuZoomIn = 3, kMenuZoomOut = 4;
bool g_menuChecked = true;
bool g_menuEnabled = true;

kui::MenuItemDef menuItem(const char* text, std::uint32_t id, const char* shortcut = "") {
    kui::MenuItemDef item(text, [id] { setText("menu-out", cat("menu item ", id, " activated")); }, shortcut);
#ifdef KUI_CPP_WRAPPER
    item.id = id;
#endif
    return item;
}

kui::MenuBarDef buildMenu() {
    kui::MenuItemDef wrap = menuItem("&Word wrap", kMenuWrap);
    wrap.checkable = true;
    wrap.checked = true;
    kui::MenuItemDef zoom;
    zoom.text = "&Zoom";
    zoom.children = {menuItem("Zoom &in", kMenuZoomIn, "Ctrl++"), menuItem("Zoom &out", kMenuZoomOut)};
    kui::MenuBarDef menu;
    menu.addMenu("&View", {wrap, kui::MenuItemDef::separator(), menuItem("&Reload", kMenuReload), zoom});
    return menu;
}

#ifndef KUI_CPP_WRAPPER
// 原生侧的菜单状态：装上的菜单定义与 id → 菜单项（照 C ABI 的实现：按 id 改了之后整个重新 setMenuBar）。
kui::MenuBarDef g_menuDef;
bool g_menuInstalled = false;

kui::MenuItemDef* menuItemById(std::uint32_t id) {
    if (!g_menuInstalled || g_menuDef.menus.empty()) return nullptr;
    auto& items = g_menuDef.menus[0].items;   // Word wrap、分隔线、Reload、Zoom
    switch (id) {
        case kMenuWrap: return &items[0];
        case kMenuReload: return &items[2];
        case kMenuZoomIn: return &items[3].children[0];
        case kMenuZoomOut: return &items[3].children[1];
        default: return nullptr;
    }
}
#endif

int installMenu() {
    g_menuChecked = true;
    g_menuEnabled = true;
#ifdef KUI_CPP_WRAPPER
    return statusOf([] { g_window->setMenuBar(buildMenu()); });
#else
    g_menuDef = buildMenu();
    g_menuInstalled = true;
    g_window->setMenuBar(g_menuDef);
    return kStatusOk;
#endif
}

int menuSetChecked(std::uint32_t id, bool checked) {
#ifdef KUI_CPP_WRAPPER
    return statusOf([&] { g_window->setMenuItemChecked(id, checked); });
#else
    kui::MenuItemDef* item = menuItemById(id);
    if (!item) return kStatusNotFound;
    item->checked = checked;
    g_window->setMenuBar(g_menuDef);
    return kStatusOk;
#endif
}

int menuSetEnabled(std::uint32_t id, bool enabled) {
#ifdef KUI_CPP_WRAPPER
    return statusOf([&] { g_window->setMenuItemEnabled(id, enabled); });
#else
    kui::MenuItemDef* item = menuItemById(id);
    if (!item) return kStatusNotFound;
    item->disabled = !enabled;
    g_window->setMenuBar(g_menuDef);
    return kStatusOk;
#endif
}

int clearMenu() {
#ifdef KUI_CPP_WRAPPER
    return statusOf([] { g_window->clearMenuBar(); });
#else
    g_menuDef = kui::MenuBarDef{};
    g_menuInstalled = false;
    g_window->menuBar().destroy();
    return kStatusOk;
#endif
}

void checkMenu() {
    int status = menuSetChecked(kMenuWrap, false);
    check("menu.set_checked-no-menu", status == kStatusNotFound, cat("status ", status));
    status = installMenu();
    Geometry g = geometry();
    check("menu.set_menu_bar", status == kStatusOk, cat("status ", status));
#ifdef _WIN32
    // 原生菜单栏从客户区里占走高度。
    check("menu.set_menu_bar-client-area", g.width == g_orig.width && g.height < g_orig.height,
          cat("client ", g.width, "x", g.height, ", was ", g_orig.width, "x", g_orig.height));
#else
    (void)g;
    skip("menu.set_menu_bar-client-area", "the menu bar only takes client height on Windows");
#endif
    status = menuSetChecked(kMenuWrap, false);
    const int nested = menuSetChecked(kMenuZoomOut, true);
    int missing = menuSetChecked(999, true);
    check("menu.menu_set_checked", status == kStatusOk && nested == kStatusOk && missing == kStatusNotFound,
          cat("top-level ", status, ", submenu ", nested, ", unknown id ", missing));
    status = menuSetEnabled(kMenuReload, false);
    missing = menuSetEnabled(999, false);
    check("menu.menu_set_enabled", status == kStatusOk && missing == kStatusNotFound && menuSetEnabled(kMenuReload, true) == kStatusOk,
          cat("status ", status, ", unknown id ", missing));
    status = clearMenu();
    missing = menuSetChecked(kMenuWrap, true);
    g = geometry();
    check("menu.clear_menu_bar",
          status == kStatusOk && missing == kStatusNotFound && g.width == g_orig.width && g.height == g_orig.height,
          cat("status ", status, ", set_checked afterwards ", missing, ", client ", g.width, "x", g.height));
}

// ---- 键盘快捷键 ------------------------------------------------------------------------------------------

int g_f7First = 0;   // F7 最初绑的回调（在任何按键之前被替换掉）
int g_f7Hits = 0;    // 替换上去的回调
int g_ctrlKHits = 0;
int g_buttonHits = 0;

void checkShortcuts() {
    kui::ShortcutManager& shortcuts = g_window->shortcutManager();
    kui::ShortcutId f7 = shortcuts.bind("F7", [] { g_f7First++; });
    const kui::ShortcutId ctrlK = shortcuts.bind("Ctrl+Shift+K", [] { g_ctrlKHits++; });
    check("sc.bind_shortcut", f7 != 0 && ctrlK != 0 && ctrlK != f7, cat("ids ", f7, " / ", ctrlK));
    const kui::ShortcutId f7Again = shortcuts.bind("F7", [] { g_f7Hits++; });
    check("sc.bind_shortcut-rebind-same-id", f7Again == f7, cat("id ", f7Again, ", first id ", f7));
    const kui::ShortcutId invalid = shortcuts.bind("Ctrl+", [] { g_f7Hits++; });
    const kui::ShortcutId empty = shortcuts.bind("", [] { g_f7Hits++; });
    check("sc.bind_shortcut-invalid", invalid == 0 && empty == 0, cat("'Ctrl+' -> ", invalid, ", '' -> ", empty));

    // 注入的按键（DevTools 那条路）只到页面的事件分发器。
    kui::tour::injectKey(*g_doc, kui::tour::KeyAction::Down, "F7", "F7");
    kui::tour::injectKey(*g_doc, kui::tour::KeyAction::Up, "F7", "F7");
    known("sc.devtools-key-reaches-shortcut", g_f7Hits == 1,
          "devtools_dispatch_key_event bypasses the window ShortcutManager (only the native "
          "key-down path calls tryDispatch), so injected keys never trigger bound shortcuts",
          cat("F7 callback ran ", g_f7Hits, " time(s)"));

    int hits = g_f7Hits;
    if (sendNativeKey(kKeyF7)) {
        check("sc.native-key-fires", g_f7Hits == hits + 1 && g_f7First == 0,
              cat("replacing callback ", hits, " -> ", g_f7Hits, ", replaced callback ", g_f7First));
        hits = g_f7Hits;
        int status = statusOf([&] { shortcuts.setEnabled(false); });
        sendNativeKey(kKeyF7);
        check("sc.set_shortcuts_enabled-off", status == kStatusOk && g_f7Hits == hits && !shortcuts.isEnabled(),
              cat("status ", status, " hits ", hits, " -> ", g_f7Hits));
        status = statusOf([&] { shortcuts.setEnabled(true); });
        sendNativeKey(kKeyF7);
        check("sc.set_shortcuts_enabled-on", status == kStatusOk && g_f7Hits == hits + 1,
              cat("status ", status, " hits ", hits, " -> ", g_f7Hits));
        hits = g_f7Hits;
        status = statusOf([&] { shortcuts.unbind(f7); });
        sendNativeKey(kKeyF7);
        check("sc.unbind_shortcut", status == kStatusOk && g_f7Hits == hits, cat("status ", status, " hits ", hits, " -> ", g_f7Hits));
        f7 = shortcuts.bind("F7", [] { g_f7Hits++; });
        status = statusOf([&] { shortcuts.unbindAll(); });
        sendNativeKey(kKeyF7);
        check("sc.unbind_all_shortcuts", status == kStatusOk && g_f7Hits == hits, cat("status ", status, " hits ", hits, " -> ", g_f7Hits));
    } else {
        skip("sc.native-key-fires", "no native key injection on this platform");
        int status = statusOf([&] { shortcuts.setEnabled(false); });
        const bool off = !shortcuts.isEnabled();
        check("sc.set_shortcuts_enabled",
              status == kStatusOk && off && statusOf([&] { shortcuts.setEnabled(true); }) == kStatusOk && shortcuts.isEnabled(),
              cat("status ", status, " disabled ", off));
        status = statusOf([&] { shortcuts.unbind(f7); });
        check("sc.unbind_shortcut", status == kStatusOk, cat("status ", status));
        status = statusOf([&] { shortcuts.unbindAll(); });
        check("sc.unbind_all_shortcuts", status == kStatusOk, cat("status ", status));
    }
    check("sc.ctrl-shift-k-untouched", g_ctrlKHits == 0, cat("Ctrl+Shift+K ran ", g_ctrlKHits, " time(s)"));
}

// ---- 托盘图标（隐藏创建；模拟点击） --------------------------------------------------------------------------

int g_trayEvents[8] = {};
int g_trayCount = 0;
const char* const kTrayNames[] = {"click", "double click", "right click", "balloon click"};

void onTray(int event) {
    if (g_trayCount < 8) g_trayEvents[g_trayCount] = event;
    g_trayCount++;
    setText("tray-out", cat("tray callback: ", (event >= 0 && event <= 3) ? kTrayNames[event] : "?", " (events=", g_trayCount, ")"));
}

int trayFlag(const std::function<bool()>& getter) {
    try {
        return getter() ? 1 : 0;
    } catch (const std::exception&) {
        return 0;   // C 版那里读到的也是 0（输出值保持 0）
    }
}

int trayActive() { return trayFlag([] { return g_window->trayIcon().isActive(); }); }
int trayVisible() { return trayFlag([] { return g_window->trayIcon().isVisible(); }); }

// 一个用应用图标的托盘图标（visible 为 false 时隐藏）；这个平台没有托盘时返回 false。
bool ensureTray(bool visible) {
    kui::TrayIcon& tray = g_window->trayIcon();
    if (!trayActive()) {
        kui::TrayIconConfig config;
        config.visible = visible;
        if (!tray.create(g_window, config)) return false;
        tray.setTooltip("KUI API tour");
    }
    if (visible) tray.setVisible(true);
    tray.onClick([] { onTray(kTrayClick); });
    tray.onDoubleClick([] { onTray(kTrayDoubleClick); });
    tray.onRightClick([] { onTray(kTrayRightClick); });
    tray.onBalloonClick([] { onTray(kTrayBalloonClick); });
    return true;
}

void checkTray() {
    kui::TrayIcon& tray = g_window->trayIcon();
    int active = trayActive();
    int visible = trayVisible();
    check("tray.is_active-before-create", active == 0 && visible == 0, cat("active ", active, " visible ", visible));
    if (!ensureTray(false)) {
        skip("tray.simulate_event", "this platform has no tray icon");
        return;
    }
    active = trayActive();
    visible = trayVisible();
    check("tray.tray_is_active-hidden", active == 1 && visible == 0, cat("active ", active, " visible ", visible));
    g_trayCount = 0;
    tray.simulateClick();
    tray.simulateDoubleClick();
    tray.simulateRightClick();
    tray.simulateBalloonClick();
    check("tray.tray_simulate_event",
          g_trayCount == 4 && g_trayEvents[0] == kTrayClick && g_trayEvents[1] == kTrayDoubleClick &&
              g_trayEvents[2] == kTrayRightClick && g_trayEvents[3] == kTrayBalloonClick,
          cat(g_trayCount, " event(s), first ", g_trayEvents[0]));
    const int status = statusOf([&] { tray.setIcon(""); });
    active = trayActive();
    check("tray.tray_set_icon", status == kStatusOk && active == 1, cat("status ", status, " active ", active));
    statusOf([&] { tray.destroy(); });
    active = trayActive();
    check("tray.destroy", active == 0, cat("active ", active));
}

// ---- DevTools 状态与截图 -------------------------------------------------------------------------------

std::string tempPath(const char* name) {
    std::error_code error;
    std::filesystem::path dir = std::filesystem::temp_directory_path(error);
    if (error) dir = ".";
    return (dir / name).string();
}

// PNG 文件的字节数；不存在或不是 PNG 为 0。
long pngSize(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return 0;
    char head[8] = {};
    if (!file.read(head, sizeof head) || std::memcmp(head, "\x89PNG\r\n\x1a\n", 8) != 0) return 0;
    file.seekg(0, std::ios::end);
    return static_cast<long>(file.tellg());
}

bool saveScreenshot(const std::string& path) {
    kui::Renderer* renderer = g_window->renderer();
    return renderer && renderer->saveScreenshot(path);
}

void checkDevtoolsScreenshot() {
    kui::DevToolsServer* server = g_window->devToolsServer();
    const int running = server ? (server->isRunning() ? 1 : 0) : -1;
    const kui::u16 port = server ? server->port() : 0;
    const kui::u32 clients = server ? server->clientCount() : 0;
    check("dt.get_devtools_state", running == 1 && port != 0, cat("running ", running, " port ", port, " clients ", clients));

    std::string path = tempPath("kui_api_window_shot.png");
    std::remove(path.c_str());
    bool saved = saveScreenshot(path);
    const long size = pngSize(path);
    check("dt.save_screenshot", saved && size > 100, cat("saved ", saved ? 1 : 0, ", '", path, "' holds ", size, " PNG bytes"));
    std::remove(path.c_str());
    path = tempPath("kui-api-window-no-such-dir/shot.png");
    saved = saveScreenshot(path);
    check("dt.save_screenshot-unwritable", !saved, cat("saved ", saved ? 1 : 0));
}

// ---- 全部回到原样 ------------------------------------------------------------------------------------------

void checkRestored() {
    const std::string title = g_window->title();
    const Geometry g = geometry();
    const FrameState s = frameState();
    check("win.state-restored",
          title == g_origTitle && g.width == g_orig.width && g.height == g_orig.height && g.x == g_orig.x && g.y == g_orig.y &&
              isMaximized() == 0 && isFullscreen() == 0 && s.frameless == g_origFrameless && s.shadow == g_origShadow &&
              !g_window->frameRadii(),
          cat("title '", title, "' geometry ", g.width, "x", g.height, " at (", g.x, ", ", g.y, "), was ", g_orig.width, "x",
              g_orig.height, " at (", g_orig.x, ", ", g_orig.y, ")"));
}

// ---- 面板按钮 ----------------------------------------------------------------------------------------------

void showGeometry() {
    const Geometry g = geometry();
    setText("geom-out", cat("size=", g.width, "x", g.height, " pos=(", g.x, ", ", g.y, ") dpr=", fixed(g_window->devicePixelRatio(), 2),
                            " handle=", g_window->nativeHandle() ? "yes" : "no", " title=", g_window->title()));
}

bool g_titleToggle = false;

void showState(const std::string& prefix) {
    setText("state-out", cat(prefix, "maximized=", isMaximized(), " minimized=", isMinimized(), " fullscreen=", isFullscreen(),
                             " focused=", hasFocus(), " should_close=", shouldClose()));
}

void showFrame() {
    const kui::Optional<kui::WindowFrameRadii> r = g_window->frameRadii();
    const FrameState s = frameState();
    if (r) {
        setText("frame-out", cat("radii=", fixed(r->topLeft, 0), "/", fixed(r->topRight, 0), "/", fixed(r->bottomRight, 0), "/",
                                 fixed(r->bottomLeft, 0), " frameless=", s.frameless, " shadow=", s.shadow, " sizeable=", s.sizeable));
    } else {
        setText("frame-out", cat("radii=none frameless=", s.frameless, " shadow=", s.shadow, " sizeable=", s.sizeable));
    }
}

void onGeomShrink() {
    g_window->resize(g_orig.width - 60, g_orig.height - 40);
    showGeometry();
}

void onGeomRestore() {
    g_window->resize(g_orig.width, g_orig.height);
    showGeometry();
}

void onTitle() {
    g_titleToggle = !g_titleToggle;
    g_window->setTitle(g_titleToggle ? std::string("Title set from a button") : g_origTitle);
    showGeometry();
}

void onMaxCycle() {
    g_window->maximize();
    const std::string prefix = cat("while maximized: ", isMaximized(), " | after restore: ");
    g_window->restore();
    showState(prefix);
}

void onFsCycle() {
    g_window->setFullscreen(true);
    const std::string prefix = cat("while fullscreen: ", isFullscreen(), " | after exit: ");
    g_window->setFullscreen(false);
    showState(prefix);
}

// 手动：最小化的窗口不再渲染，直到从任务栏还原。
void onMinimize() { g_window->minimize(); }

void onFrameless() {
    const bool frameless = g_window->isFrameless();
    g_window->setFrameless(!frameless);
    g_window->setFramelessShadow(!frameless);
    showFrame();
}

void look(const char* okText, const char* failText, const std::function<void()>& call) {
    setText("look-out", statusOf(call) == kStatusOk ? okText : failText);
}

void onCursorHide() {
    g_window->setCursorVisible(false);
    setText("look-out", "cursor hidden for 1 s");
    kui::Platform::setTimeout(
        [] {
            g_window->setCursorVisible(true);
            setText("look-out", "cursor visible again");
        },
        1000);
}

void onIme() {
    if (kui::Element* input = byId("ime-input")) input->focus();
    float x, y;
    imeCaret(&x, &y);
    const int status = statusOf([&] { g_window->setImeCandidatePos(x, y); });
    setText("look-out", cat("IME candidates at (", fixed(x, 0), ", ", fixed(y, 0), "): status ", status));
}

void onMenuCheck() {
    const int status = menuSetChecked(kMenuWrap, !g_menuChecked);
    if (status == kStatusOk) g_menuChecked = !g_menuChecked;
    setText("menu-out", cat("Word wrap checked=", g_menuChecked ? 1 : 0, " (status ", status, ")"));
}

void onMenuEnable() {
    const int status = menuSetEnabled(kMenuReload, !g_menuEnabled);
    if (status == kStatusOk) g_menuEnabled = !g_menuEnabled;
    setText("menu-out", cat("Reload enabled=", g_menuEnabled ? 1 : 0, " (status ", status, ")"));
}

void onScBind() {
    g_buttonHits = 0;
    const kui::ShortcutId id =
        g_window->shortcutManager().bind("F7", [] { setText("sc-out", cat("F7 fired ", ++g_buttonHits, " time(s)")); });
    setText("sc-out", id ? cat("F7 bound (id ", id, ")") : std::string("bind failed"));
}

void onScPress() {
    const int before = g_buttonHits;
    if (!sendNativeKey(kKeyF7)) {
        setText("sc-out", "no native key injection on this platform: press F7");
        return;
    }
    if (g_buttonHits == before) setText("sc-out", cat("F7 sent, no shortcut ran (fired ", g_buttonHits, " time(s))"));
}

void onTraySimulate(void (kui::TrayIcon::*simulate)()) {
    if (!ensureTray(false)) {
        setText("tray-out", "no tray on this platform");
        return;
    }
    (g_window->trayIcon().*simulate)();
}

// 手动：显示托盘图标、气泡通知与图标的右键菜单（系统弹窗）。
void onTrayPopup() {
    if (!ensureTray(true)) {
        setText("tray-out", "no tray on this platform");
        return;
    }
    kui::TrayIcon& tray = g_window->trayIcon();
    kui::MenuBarDef menu;
    menu.addMenu("Tray", {kui::MenuItemDef("Say hello", [] { setText("tray-out", "tray menu item 1"); }),
                          kui::MenuItemDef("Hide icon", [] { setText("tray-out", "tray menu item 2"); })});
    tray.setContextMenu(menu);
    statusOf([&] { tray.showBalloon("KUI API tour", "The tray icon is visible now."); });
    setText("tray-out", tray.popUpContextMenu() ? "context menu shown" : "no context menu on this platform");
}

void onShot() {
    const std::string path = tempPath("kui_api_window_button.png");
    const bool saved = saveScreenshot(path);
    const long size = pngSize(path);
    std::remove(path.c_str());
    setText("dt-out", cat("saved=", saved ? 1 : 0, " PNG bytes=", size > 100 ? ">100" : "0", " (", path, ", removed again)"));
}

void onDtState() {
    kui::DevToolsServer* server = g_window->devToolsServer();
    setText("dt-out", cat("devtools running=", server && server->isRunning() ? 1 : 0, " port=", server ? server->port() : 0,
                          " clients=", server ? server->clientCount() : 0));
}

// 手动：停掉服务会断开所有检查器（包括自动验证）。
void onDtStop() {
    if (kui::DevToolsServer* server = g_window->devToolsServer()) server->stop();
    setText("dt-out", "devtools stopped");
}

// 点 #id 时调 handler（按钮不在算一条失败的检查）。
void onClick(const char* id, std::function<void()> handler) {
    kui::Element* button = byId(id);
    if (!button) {
        check(cat("ui.", id), false, "button missing");
        return;
    }
    button->addEventListener("click", [handler](kui::Event&) {
        try {
            handler();
        } catch (const std::exception& error) {
            std::fprintf(stderr, "kui_api_window: %s\n", error.what());
        }
    });
}

}  // namespace

int main() {
    kui::Platform::init();
    auto window = kui::Window::create({
        .title = kTitle,
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    if (!host.load(kEntryId)) return 2;
    host.start();
    g_host = &host;
    g_window = window.get();
    g_doc = window->document();
    kui::tour::begin(*g_doc);
    kui::tour::bindThemeButton(*g_doc);

    g_origTitle = g_window->title();
    g_orig = geometry();
    const FrameState s = frameState();
    g_origFrameless = s.frameless;
    g_origShadow = s.shadow;
    g_origSizeable = s.sizeable;

    kui::tour::runGroup("win", checkGeometry);
    kui::tour::runGroup("state", checkState);
    kui::tour::runGroup("frame", checkFrame);
    kui::tour::runGroup("look", checkLook);
    kui::tour::runGroup("menu", checkMenu);
    kui::tour::runGroup("sc", checkShortcuts);
    kui::tour::runGroup("tray", checkTray);
    kui::tour::runGroup("dt", checkDevtoolsScreenshot);
    kui::tour::runGroup("host", checkHost);
    kui::tour::runGroup("win", checkRestored);
    kui::tour::finish();

    onClick("btn-geom-read", showGeometry);
    onClick("btn-geom-shrink", onGeomShrink);
    onClick("btn-geom-restore", onGeomRestore);
    onClick("btn-title", onTitle);
    onClick("btn-state", [] { showState(""); });
    onClick("btn-max-cycle", onMaxCycle);
    onClick("btn-fs-cycle", onFsCycle);
    onClick("btn-minimize", onMinimize);
    onClick("btn-radius", [] {
        g_window->setFrameRadius(12.0f);
        showFrame();
    });
    onClick("btn-radii", [] {
        g_window->setFrameRadii(kui::WindowFrameRadii(16.0f, 4.0f, 16.0f, 4.0f));
        showFrame();
    });
    onClick("btn-radius-clear", [] {
        g_window->clearFrameRadius();
        showFrame();
    });
    onClick("btn-frameless", onFrameless);
    onClick("btn-opacity", [] { look("opacity 0.85", "set_opacity failed", [] { g_window->setOpacity(0.85f); }); });
    onClick("btn-opaque", [] { look("opacity 1.00", "set_opacity failed", [] { g_window->setOpacity(1.0f); }); });
    onClick("btn-top", [] { look("always on top", "set_always_on_top failed", [] { g_window->setAlwaysOnTop(true); }); });
    onClick("btn-untop", [] { look("normal z-order", "set_always_on_top failed", [] { g_window->setAlwaysOnTop(false); }); });
    onClick("btn-cursor", [] {
        look("cursor: wait (until the pointer moves to other content)", "set_cursor failed",
             [] { g_window->setCursor(kCursorWait); });
    });
    onClick("btn-cursor-hide", onCursorHide);
    onClick("btn-ime", onIme);
    onClick("btn-menu-set", [] {
        setText("menu-out", installMenu() == kStatusOk ? "menu installed: View > Word wrap (checked), Reload, Zoom" : "set_menu_bar failed");
    });
    onClick("btn-menu-check", onMenuCheck);
    onClick("btn-menu-enable", onMenuEnable);
    onClick("btn-menu-clear", [] { setText("menu-out", clearMenu() == kStatusOk ? "menu removed" : "clear_menu_bar failed"); });
    onClick("btn-sc-bind", onScBind);
    onClick("btn-sc-press", onScPress);
    onClick("btn-sc-disable", [] {
        g_window->shortcutManager().setEnabled(false);
        setText("sc-out", "shortcuts disabled");
    });
    onClick("btn-sc-enable", [] {
        g_window->shortcutManager().setEnabled(true);
        setText("sc-out", "shortcuts enabled");
    });
    onClick("btn-sc-unbind", [] {
        g_window->shortcutManager().unbindAll();
        setText("sc-out", "all shortcuts unbound");
    });
    onClick("btn-tray-click", [] { onTraySimulate(&kui::TrayIcon::simulateClick); });
    onClick("btn-tray-right", [] { onTraySimulate(&kui::TrayIcon::simulateRightClick); });
    onClick("btn-tray-popup", onTrayPopup);
    onClick("btn-shot", onShot);
    onClick("btn-dt-state", onDtState);
    onClick("btn-dt-stop", onDtStop);
    return kui::Platform::run();
}

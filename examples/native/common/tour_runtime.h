#pragma once

// API 巡览（examples/api_tours/<主题>/main.cpp）的共享辅助头：一份 main.cpp 同时编成原生 C++（kui_api_<主题>，链 kui）与
// C++ Wrapper（kui_cpp_api_<主题>，链 kui_c，宏 KUI_CPP_WRAPPER），这里抹平两边的差异，并放 14 个巡览共用的自检记账。
// 与 demo_runtime.h 一样是公共辅助，不是任何单个示例的规格（不进清单指纹，见 scripts/example_catalog.py 的 FINGERPRINT_EXCLUDED）。
//
// 用法（每个巡览的 main.cpp）：
//     #include "../../native/common/tour_runtime.h"
//     int main() {
//         kui::Platform::init();
//         auto window = kui::Window::create({.title = "KUI API — ...", .width = 1100, .height = 760});   // 与 tour.json 一致
//         kui::tour::Host host(*window);                    // 脚本引擎（页面里的 Lua、测试用的 DevTools eval）+ 测试开关
//         if (!host.load("api_tours/<主题>")) return 2;     // 加载 assets/api_tours/<主题>/page.html，执行页面脚本
//         host.start();                                     // KUI_EXAMPLE_DEVTOOLS_PORT 设了才启动 DevTools
//         kui::tour::begin(*window->document());            // 自检记账绑到文档：之后 check / known / skip，最后 finish
//         ...
//         return kui::Platform::run();
//     }
//
// 自检记账（页面约定：#tour-result 写判定，#tour-log 每条检查一行 <tr data-check data-result>）：
//   check(name, ok, detail)       文档写明的行为；失败计入 FAIL。
//   known(name, ok, bug, detail)  文档写明、但引擎现在做错的行为（已登记缺陷）：失败记「KNOWN BUG」不计入判定，通过就算 ok。
//   skip(name, why)               这一边（某平台 / 原生 C++ 或 Wrapper）没有这个能力：记一行 skip，不计数。用例不得单独断言被 skip 的行。
//   finish()                      把「PASS n/n」或「FAIL k/n: 名字…」写进 #tour-result（data-total / data-failed / data-known）。
//   runGroup(group, fn)           Wrapper 的方法出错会抛 kui::Error（原生不抛），抛了就记一条 <group>.exception 失败，不让整个巡览中断。
//
// 原生 C++ 与 Wrapper 的差异（下面的 `---- 原生 C++ 与 Wrapper 的差异` 一节）：两边都有、只是形状不同的能力在这里各写一份，巡览只调这里；
// 只有一边有的检查（比如只有 Wrapper 报 C ABI 的错误码），巡览按 kHasStatusCodes 选 check 还是 skip，用例不得单独断言这类行。
// 头文件约定：这里的函数用到的原生子系统头由本头 include；巡览自己另用的（kui/kui.h 没带的）在 main.cpp 里 `#ifndef KUI_CPP_WRAPPER` 下 include。

#include "demo_runtime.h"

#include <cstdio>
#include <exception>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#ifndef KUI_CPP_WRAPPER
#include <kui/dom/html_select_element.h>
#include <kui/event/event_dispatcher.h>
#include <kui/render/render_backend.h>
#include <kui/render/renderer.h>
#include <kui/version.h>
#endif

namespace kui::tour {

// 这份源码此刻编成哪一边：Wrapper（链 kui_c 的 C ABI 门面）为 true，原生 C++ 为 false。
#ifdef KUI_CPP_WRAPPER
inline constexpr bool kWrapper = true;
#else
inline constexpr bool kWrapper = false;
#endif

// 把任意多个可流输出的值拼成一个字符串（检查的说明文字用）。
template <typename... Parts>
std::string cat(const Parts&... parts) {
    std::ostringstream out;
    (out << ... << parts);
    return out.str();
}

inline bool contains(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

// ---- 自检记账 ------------------------------------------------------------------------------------

struct Ledger {
    Document* doc = nullptr;
    int total = 0;
    int failed = 0;
    int known = 0;
    std::string failedNames;
};

inline Ledger& ledger() {
    static Ledger state;
    return state;
}

inline void begin(Document& document) { ledger().doc = &document; }

inline void logRow(const std::string& name, const std::string& result, const std::string& cell) {
    Document* doc = ledger().doc;
    Element* log = doc ? doc->getElementById("tour-log") : nullptr;
    if (!log) return;
    auto row = doc->createElement("tr");
    row->setAttribute("data-check", name);
    row->setAttribute("data-result", result);
    if (result != "ok" && result != "skip") row->addClass("bad");
    auto first = doc->createElement("td");
    first->setTextContent(name);
    row->appendChild(first);
    auto second = doc->createElement("td");
    second->setTextContent(cell);
    row->appendChild(second);
    log->appendChild(row);
}

inline void check(const std::string& name, bool ok, const std::string& detail) {
    Ledger& state = ledger();
    state.total++;
    if (ok) {
        logRow(name, "ok", "ok");
        return;
    }
    state.failed++;
    state.failedNames += (state.failedNames.empty() ? "" : ", ") + name;
    std::fprintf(stderr, "tour check failed: %s: %s\n", name.c_str(), detail.c_str());
    logRow(name, "fail", "FAIL: " + detail);
}

inline void known(const std::string& name, bool ok, const std::string& bug, const std::string& detail) {
    Ledger& state = ledger();
    if (ok) {
        state.total++;
        logRow(name, "ok", "ok");
        return;
    }
    state.known++;
    std::fprintf(stderr, "tour known bug: %s: %s\n", name.c_str(), detail.c_str());
    logRow(name, "known", "KNOWN BUG: " + bug + " (" + detail + ")");
}

inline void skip(const std::string& name, const std::string& why) { logRow(name, "skip", "skipped: " + why); }

inline void finish() {
    Ledger& state = ledger();
    Element* result = state.doc ? state.doc->getElementById("tour-result") : nullptr;
    if (!result) return;
    std::string text = state.failed == 0 ? cat("PASS ", state.total, "/", state.total)
                                         : cat("FAIL ", state.failed, "/", state.total, ": ", state.failedNames);
    if (state.known) text += cat(" (known bugs: ", state.known, ")");
    result->setTextContent(text);
    result->setAttribute("data-total", std::to_string(state.total));
    result->setAttribute("data-failed", std::to_string(state.failed));
    result->setAttribute("data-known", std::to_string(state.known));
    result->removeClass("pass");
    result->removeClass("fail");
    result->addClass(state.failed == 0 ? "pass" : "fail");
}

inline void runGroup(const char* group, const std::function<void()>& body) {
    try {
        body();
    } catch (const std::exception& error) {
        check(cat(group, ".exception"), false, error.what());
    }
}

// ---- 宿主：脚本引擎 + 页面 + 测试开关 ------------------------------------------------------------
// 巡览页面可以带 <script type="text/lua">，测试也要经 DevTools 在页面 Lua 里读 DOM，所以总是建一个脚本引擎并绑到窗口
// （原生 C++ 没开脚本时没有引擎，页面脚本不执行）。TestHooks 不再另绑引擎（同一个窗口不能绑两个）。

class Host {
public:
    explicit Host(Window& window) : window_(window), hooks_(window, 1, false) {
#ifdef KUI_HAS_SCRIPTING
        script_ = ScriptEngine::create();
        if (script_) {
            script_->setErrorHandler([](const String& error, const String& source, int line) {
                std::fprintf(stderr, "[Lua] %s:%d: %s\n", source.c_str(), line, error.c_str());
            });
            script_->bindDocument(window.document());
            window.setScriptEngine(script_.get());
        }
#endif
    }

    Host(const Host&) = delete;
    Host& operator=(const Host&) = delete;

    // 加载 assets/<条目 id>/page.html（找不到时窗口里显示错误页并返回 false）并执行页面里的 Lua。
    bool load(const std::string& entryId) {
        if (!examples::loadExamplePage(*window_.document(), entryId)) return false;
#ifdef KUI_HAS_SCRIPTING
        if (script_) script_->executeScripts();
#endif
        return true;
    }

    // 测试开关：设了 KUI_EXAMPLE_DEVTOOLS_PORT 才启动 DevTools（与 C / Go / Rust 运行器同一个开关）。
    void start() { hooks_.start(); }

#ifdef KUI_HAS_SCRIPTING
    ScriptEngine* script() const { return script_.get(); }
#endif

private:
    Window& window_;
    examples::TestHooks hooks_;
#ifdef KUI_HAS_SCRIPTING
    decltype(ScriptEngine::create()) script_;
#endif
};

// ---- 原生 C++ 与 Wrapper 的差异 -------------------------------------------------------------------

// 行内样式里某个属性的值（序列化后的文本，具名颜色写成十六进制、长度带单位）；没设这个属性时为空串。
// Wrapper 的 getPropertyValue 直接给字符串（缺的给空串），原生的给 CSSValue（缺的是无效值）。
inline std::string inlineStyleValue(const Element* element, const std::string& property) {
    if (!element) return {};
#ifdef KUI_CPP_WRAPPER
    return element->style()->getPropertyValue(property);
#else
    const CSSValue value = element->style()->getPropertyValue(property);
    return value.isValid() ? std::string(value.serialize()) : std::string();
#endif
}

// 去掉文档里全部作者样式表（页面 <style>、<link> 引入的、宿主加的）。Wrapper 有 Document::clearStylesheets；原生逐个 removeStylesheet，
// 与 C ABI 的 kui_document_clear_stylesheets 做法相同。
inline void clearStylesheets(Document& document) {
#ifdef KUI_CPP_WRAPPER
    document.clearStylesheets();
#else
    while (!document.stylesheets().empty()) {
        if (!document.removeStylesheet(document.stylesheets().back().get())) break;
    }
#endif
}

// UTF-8 文本 → 路径（C++20 起 u8path 已弃用，用 char8_t 串构造；C++17 仍用 u8path）。
inline std::filesystem::path utf8Path(const std::string& text) {
#if defined(__cpp_char8_t)
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
#else
    return std::filesystem::u8path(text);
#endif
}

inline std::string lowerAscii(std::string text) {
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

// 页面 <head> 里自己的样式表文本，按文档顺序：<link rel="stylesheet" href> 引入的文件（相对页面目录 Document::basePath() 读）与
// <style> 的内容。clearStylesheets() 之后逐个 addStylesheet 回去，页面就回到加载时的样子（共享样式 kui-example.css 也在其中）。
// 读不到的 <link> 文件记在 missing 里。
inline std::vector<std::string> pageStylesheetTexts(Document& document, std::vector<std::string>* missing = nullptr) {
    std::vector<std::string> texts;
    Element* head = document.head();
    if (!head) return texts;
    const std::string base = document.basePath();
    for (Element* child = head->firstElementChild(); child; child = child->nextElementSibling()) {
        const std::string tag = lowerAscii(child->tagName());
        if (tag == "style") {
            texts.push_back(child->textContent());
        } else if (tag == "link" && lowerAscii(child->getAttribute("rel")) == "stylesheet") {
            const std::string href = child->getAttribute("href");
            std::filesystem::path path = utf8Path(href);
            if (path.is_relative() && !base.empty()) path = utf8Path(base) / path;
            const std::string text = examples::readTextFile(path);
            if (text.empty()) {
                if (missing) missing->push_back(href);
            } else {
                texts.push_back(text);
            }
        }
    }
    return texts;
}

// ---- 主题按钮 --------------------------------------------------------------------------------------
// 页头的 #themeBtn：明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值（与 apps 同一写法）。
inline void bindThemeButton(Document& document) {
    Element* button = document.getElementById("themeBtn");
    if (!button) return;
    Document* doc = &document;
    button->addEventListener("click", [doc](Event&) {
        Element* root = doc->documentElement();
        Element* label = doc->getElementById("themeBtn");
        if (!root) return;
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        if (label) label->setTextContent(dark ? "Dark theme" : "Light theme");
    });
}

// ---- 错误码（只有 Wrapper 有） -----------------------------------------------------------------------
// Wrapper 的方法把 C ABI 的错误码装进 kui::Error 抛出来；原生 C++ API 不报错误码（返回 void / bool / 空指针）。
// 「这个调用应当返回 KUI_ERR_xxx」这类检查只在 kHasStatusCodes 为 true 时能核，原生侧 skip（或核原生的等价语义）。
// 常量与 kui_c.h 的 KuiStatus 同值（原生侧不 include kui_c.h，所以在这里写一份）。
#ifdef KUI_CPP_WRAPPER
inline constexpr bool kHasStatusCodes = true;
inline constexpr int kStatusOk = KUI_OK;
inline constexpr int kStatusInvalidArg = KUI_ERR_INVALID_ARG;
inline constexpr int kStatusNotFound = KUI_ERR_NOT_FOUND;
inline constexpr int kStatusNotSupported = KUI_ERR_NOT_SUPPORTED;
#else
inline constexpr bool kHasStatusCodes = false;
inline constexpr int kStatusOk = 0;
inline constexpr int kStatusInvalidArg = 1;
inline constexpr int kStatusNotFound = 3;
inline constexpr int kStatusNotSupported = 4;
#endif

// 跑一次调用，返回它的错误码：Wrapper 接住 kui::Error 取 status()，没抛是 kStatusOk；原生 C++ 不抛，恒为 kStatusOk。
// 其它异常照常往外抛（由 runGroup 记成失败）。
template <typename Fn>
int statusOf(Fn&& fn) {
#ifdef KUI_CPP_WRAPPER
    try {
        fn();
    } catch (const kui::Error& error) {
        return static_cast<int>(error.status());
    }
#else
    fn();
#endif
    return kStatusOk;
}

// ---- 注入输入（测试 / 自检用，不经操作系统） ------------------------------------------------------------
// Wrapper：Document::dispatchMouse（C ABI kui_devtools_dispatch_mouse_event）；原生：文档的 EventDispatcher，与那条 C ABI 的实现
// 同一条路径（按钮掩码、连击数、之后请求重画）。clickCount 0 表示按时间与距离推断（与 Wrapper 的默认值相同），>0 原样作为连击数。
enum class MouseAction { Move, Down, Up };
enum class MouseKey { None, Left, Right };

inline void injectMouse(Document& document, MouseAction action, f32 x, f32 y, MouseKey key = MouseKey::None,
                        int clickCount = 0) {
#ifdef KUI_CPP_WRAPPER
    const KuiCMouseEventType type = action == MouseAction::Move ? KUI_C_MOUSE_MOVED
                                  : action == MouseAction::Down ? KUI_C_MOUSE_PRESSED
                                                                : KUI_C_MOUSE_RELEASED;
    const KuiCMouseButton button = key == MouseKey::Left    ? KUI_C_MOUSE_BUTTON_LEFT
                                   : key == MouseKey::Right ? KUI_C_MOUSE_BUTTON_RIGHT
                                                            : KUI_C_MOUSE_BUTTON_NONE;
    document.dispatchMouse(type, x, y, button, 0, clickCount);
#else
    EventDispatcher* dispatcher = document.eventDispatcher();
    if (!dispatcher) return;
    const MouseButton button = key == MouseKey::Left    ? MouseButton::Left
                               : key == MouseKey::Right ? MouseButton::Right
                                                        : MouseButton::None;
    const u8 buttons = key == MouseKey::Left ? 1u : key == MouseKey::Right ? 2u : 0u;
    const i32 clicks = clickCount > 0 ? clickCount : -1;
    switch (action) {
        case MouseAction::Move: dispatcher->handleMouseMove(x, y, buttons, false, false, false, false); break;
        case MouseAction::Down: dispatcher->handleMouseDown(x, y, button, buttons, false, false, false, false, clicks); break;
        case MouseAction::Up: dispatcher->handleMouseUp(x, y, button, buttons, false, false, false, false, clicks); break;
    }
    document.scheduleRepaint();
#endif
}

// 注入滚轮（视口坐标，delta 同 WheelEvent::deltaX / deltaY）：Wrapper Document::dispatchMouse(KUI_C_MOUSE_WHEEL)；原生 EventDispatcher::handleMouseWheel，
// 之后请求重画——与那条 C ABI 同一实现。
inline void injectWheel(Document& document, f32 x, f32 y, f32 deltaX, f32 deltaY) {
#ifdef KUI_CPP_WRAPPER
    document.dispatchMouse(KUI_C_MOUSE_WHEEL, x, y, KUI_C_MOUSE_BUTTON_NONE, 0, 0, deltaX, deltaY);
#else
    EventDispatcher* dispatcher = document.eventDispatcher();
    if (!dispatcher) return;
    dispatcher->handleMouseWheel(x, y, deltaX, deltaY, false, false, false, false);
    document.scheduleRepaint();
#endif
}

// 注入按键：Wrapper Document::dispatchKey（C ABI kui_devtools_dispatch_key_event）；原生文档的 EventDispatcher，与那条 C ABI 同一实现。
// Down / Up 是 keydown / keyup（code 为空时取 key）；Char 是键入一个字符（text 为空时取 key），走文字输入路径（文本框收到 input）。
// modifiers 是 DevTools 的修饰键位：kModAlt 1、kModCtrl 2、kModMeta 4、kModShift 8（与 kui_c.h 相同）。
enum class KeyAction { Down, Up, Char };
inline constexpr int kModAlt = 1;
inline constexpr int kModCtrl = 2;
inline constexpr int kModMeta = 4;
inline constexpr int kModShift = 8;

inline void injectKey(Document& document, KeyAction action, const std::string& key, const std::string& code = {},
                      int modifiers = 0, const std::string& text = {}) {
#ifdef KUI_CPP_WRAPPER
    const KuiCKeyEventType type = action == KeyAction::Down ? KUI_C_KEY_DOWN
                                : action == KeyAction::Up   ? KUI_C_KEY_UP
                                                            : KUI_C_KEY_CHAR;
    document.dispatchKey(type, key, code, modifiers, text);
#else
    EventDispatcher* dispatcher = document.eventDispatcher();
    if (!dispatcher) return;
    const bool alt = (modifiers & kModAlt) != 0;
    const bool ctrl = (modifiers & kModCtrl) != 0;
    const bool meta = (modifiers & kModMeta) != 0;
    const bool shift = (modifiers & kModShift) != 0;
    const std::string& keyCode = code.empty() ? key : code;
    switch (action) {
        case KeyAction::Down: dispatcher->handleKeyDown(key, keyCode, ctrl, shift, alt, meta, false); break;
        case KeyAction::Up: dispatcher->handleKeyUp(key, keyCode, ctrl, shift, alt, meta); break;
        case KeyAction::Char: {
            const std::string& typed = text.empty() ? key : text;
            if (!typed.empty()) dispatcher->handleTextInput(typed);
            break;
        }
    }
#endif
}

// 注入输入法组合：Start 开始、Update 组合中的文字、Commit 上屏（文字进文本框）、Cancel 取消。Wrapper Document::dispatchIme
// （C ABI kui_devtools_dispatch_ime_event）；原生 EventDispatcher 的 handleIME*，与那条 C ABI 同一实现。
enum class ImeAction { Start, Update, Commit, Cancel };

inline void injectIme(Document& document, ImeAction action, const std::string& text = {}) {
#ifdef KUI_CPP_WRAPPER
    const KuiCImeEventType type = action == ImeAction::Start    ? KUI_C_IME_START
                                : action == ImeAction::Update   ? KUI_C_IME_UPDATE
                                : action == ImeAction::Commit   ? KUI_C_IME_COMMIT
                                                                : KUI_C_IME_CANCEL;
    document.dispatchIme(type, text);
#else
    EventDispatcher* dispatcher = document.eventDispatcher();
    if (!dispatcher) return;
    switch (action) {
        case ImeAction::Start: dispatcher->handleIMECompositionStart(); break;
        case ImeAction::Update: dispatcher->handleIMECompositionUpdate(text); break;
        case ImeAction::Commit: dispatcher->handleIMECommit(text); break;
        case ImeAction::Cancel: dispatcher->handleIMECompositionEnd(); break;
    }
#endif
}

// ---- 合成事件 ------------------------------------------------------------------------------------
// 在元素上派发一个宿主合成的普通事件（isTrusted 为 false，走正常的捕获 / 冒泡路径），返回「没被取消」（有监听器 preventDefault 了就是 false）。
// Wrapper Element::dispatchEvent（C ABI kui_element_dispatch_event：元素必须挂在文档上，否则抛 KUI_ERR_INVALID_ARG）；原生
// EventDispatcher::dispatchSyntheticEvent（与那条 C ABI 同一路径；核心按 DOM 规范也能向没挂上文档的节点派发，「必须挂上」只是 C ABI 的约定）。
inline bool fireEvent(Element& element, const std::string& type, bool bubbles, bool cancelable) {
#ifdef KUI_CPP_WRAPPER
    return element.dispatchEvent(type, bubbles, cancelable);
#else
    Document* owner = element.ownerDocument();
    EventDispatcher* dispatcher = owner ? owner->eventDispatcher() : nullptr;
    if (!dispatcher) return true;
    Event event(type, bubbles, cancelable);
    return dispatcher->dispatchSyntheticEvent(&element, event);
#endif
}

// ---- 进程内的 DevTools 命令与盒模型 ----------------------------------------------------------------------
// 跑一条 CDP 命令（JSON 文本），返回 JSON 应答；不需要 DevTools 服务在跑、没有 WebSocket。Wrapper Document::dispatchDevToolsCommand
// （C ABI kui_devtools_dispatch_command）；原生临时建一个 DevToolsServer 挂上文档、dispatchCommandForTest，与那条 C ABI 同一实现。
inline std::string devToolsCommand(Document& document, const std::string& json) {
#ifdef KUI_CPP_WRAPPER
    return document.dispatchDevToolsCommand(json);
#else
    DevToolsServer server;
    server.attach(&document);
    std::string response = server.dispatchCommandForTest(json);
    server.detach();
    return response;
#endif
}

// 元素的四个盒（content / padding / border / margin）各一个四边形（视口坐标，四个角顺时针从左上起）与内容盒尺寸——DevTools 的
// DOM.getBoxModel。Wrapper Document::boxModel（C ABI kui_devtools_get_box_model）；原生 Element::getBoxQuads 取每种盒的第一个四边形
// （没有盒时退回包围盒），与那条 C ABI 同一实现。选择器找不到元素返回 false。
struct BoxQuads {
    Point content[4], padding[4], border[4], margin[4];
    f32 width = 0;   // 内容盒
    f32 height = 0;
};

inline bool boxModel(Document& document, const std::string& selector, BoxQuads& out) {
    out = {};
#ifdef KUI_CPP_WRAPPER
    const auto model = document.boxModel(selector);
    if (!model) return false;
    for (int corner = 0; corner < 4; ++corner) {
        out.content[corner] = model->content[corner];
        out.padding[corner] = model->padding[corner];
        out.border[corner] = model->border[corner];
        out.margin[corner] = model->margin[corner];
    }
    out.width = model->size.width;
    out.height = model->size.height;
    return true;
#else
    Element* element = document.querySelector(selector);
    if (!element) return false;
    auto first = [element](Element::CSSBoxType type) {
        const std::vector<Quad> quads = element->getBoxQuads(type);
        return quads.empty() ? Quad::fromRect(element->boundingClientRect()) : quads.front();
    };
    const Quad boxes[4] = {first(Element::CSSBoxType::Content), first(Element::CSSBoxType::Padding),
                           first(Element::CSSBoxType::Border), first(Element::CSSBoxType::Margin)};
    Point* targets[4] = {out.content, out.padding, out.border, out.margin};
    for (int box = 0; box < 4; ++box) {
        targets[box][0] = {boxes[box].p1.x, boxes[box].p1.y};
        targets[box][1] = {boxes[box].p2.x, boxes[box].p2.y};
        targets[box][2] = {boxes[box].p3.x, boxes[box].p3.y};
        targets[box][3] = {boxes[box].p4.x, boxes[box].p4.y};
    }
    const Rect content = boxes[0].getBounds();
    out.width = content.width;
    out.height = content.height;
    return true;
#endif
}

// ---- 文字测量 ------------------------------------------------------------------------------------
// 量一段文字：宽度与字体的 ascent / descent / 行高。Wrapper：Element::measureText（C ABI kui_element_measure_text）；原生：元素所属文档的
// 渲染后端，与那条 C ABI 的实现同一组调用（measureFontMetrics + measureSubstring）。还没有渲染后端（窗口还没建好）时返回 false。
struct TextMeasure {
    f32 width = 0;
    f32 ascent = 0;
    f32 descent = 0;
    f32 lineHeight = 0;
};

inline bool measureText(const Element* context, const std::string& text, TextMeasure& out,
                        const std::string& family = "sans-serif", f32 size = 14.0f, u16 weight = 400, bool italic = false) {
    out = {};
    if (!context) return false;
#ifdef KUI_CPP_WRAPPER
    TextStyle style;
    style.fontFamily = family;
    style.fontSize = size;
    style.fontWeight = weight;
    style.italic = italic;
    try {
        const TextMetrics metrics = context->measureText(text, style);
        out = {metrics.width, metrics.ascent, metrics.descent, metrics.lineHeight};
    } catch (const kui::Error&) {
        return false;
    }
    return true;
#else
    Document* owner = context->ownerDocument();
    RenderBackend* backend = owner ? owner->renderBackend() : nullptr;
    if (!backend) return false;
    const u8 slant = italic ? 1 : 0;
    const auto metrics = backend->measureFontMetrics(family, size, weight, slant);
    out.ascent = metrics.ascent;
    out.descent = metrics.descent;
    out.lineHeight = metrics.lineHeight;
    if (!text.empty()) out.width = backend->measureSubstring(text, static_cast<u32>(text.size()), family, size, weight, slant);
    return true;
#endif
}

// ---- DOM 查询与节点 ----------------------------------------------------------------------------------
// Wrapper 的集合查询直接给元素向量，原生给 RefPtr<NodeList>；这里统一成 std::vector<RefPtr<Element>>（只收元素节点）。
#ifndef KUI_CPP_WRAPPER
inline std::vector<RefPtr<Element>> elementsOf(const RefPtr<NodeList>& list) {
    std::vector<RefPtr<Element>> out;
    if (!list) return out;
    for (u32 index = 0; index < list->length(); ++index) {
        Node* node = list->item(index);
        if (node && node->isElement()) out.emplace_back(static_cast<Element*>(node));
    }
    return out;
}
#endif

inline std::vector<RefPtr<Element>> queryAll(Document& document, const std::string& selector) {
#ifdef KUI_CPP_WRAPPER
    return document.querySelectorAll(selector);
#else
    return elementsOf(document.querySelectorAll(selector));
#endif
}

inline std::vector<RefPtr<Element>> queryAll(const Element& scope, const std::string& selector) {
#ifdef KUI_CPP_WRAPPER
    return scope.querySelectorAll(selector);
#else
    return elementsOf(scope.querySelectorAll(selector));
#endif
}

inline std::vector<RefPtr<Element>> elementsByClassName(Document& document, const std::string& names) {
#ifdef KUI_CPP_WRAPPER
    return document.getElementsByClassName(names);
#else
    return elementsOf(document.getElementsByClassName(names));
#endif
}

inline std::vector<RefPtr<Element>> elementsByTagName(Document& document, const std::string& tag) {
#ifdef KUI_CPP_WRAPPER
    return document.getElementsByTagName(tag);
#else
    return elementsOf(document.getElementsByTagName(tag));
#endif
}

// 克隆一个元素：Wrapper 的 cloneNode 给元素，原生给 RefPtr<Node>（元素克隆出来仍是元素）。
inline RefPtr<Element> cloneElement(const Element& element, bool deep) {
#ifdef KUI_CPP_WRAPPER
    return element.cloneNode(deep);
#else
    RefPtr<Node> copy = element.cloneNode(deep);
    return copy && copy->isElement() ? RefPtr<Element>(static_cast<Element*>(copy.get())) : RefPtr<Element>();
#endif
}

// 在元素末尾加一段文字：Wrapper 有 Element::appendText；原生由文档建文字节点再 appendChild。
inline void appendText(Element& element, const std::string& text) {
#ifdef KUI_CPP_WRAPPER
    element.appendText(text);
#else
    if (Document* owner = element.ownerDocument()) element.appendChild(owner->createTextNode(text));
#endif
}

// ---- 表单：<select> 的选中序号 -------------------------------------------------------------------------
// Wrapper 统一放在 Element 上（不是 <select> 时抛错）；原生在 HTMLSelectElement 上。hasSelectedIndex：这个元素有没有「选中序号」。
inline bool hasSelectedIndex(Element* element) {
    if (!element) return false;
#ifdef KUI_CPP_WRAPPER
    try {
        (void)element->selectedIndex();
        return true;
    } catch (const kui::Error&) {
        return false;
    }
#else
    return dynamic_cast<HTMLSelectElement*>(element) != nullptr;
#endif
}

inline int controlSelectedIndex(Element* element) {
    if (!element) return -1;
#ifdef KUI_CPP_WRAPPER
    return element->selectedIndex();
#else
    auto* select = dynamic_cast<HTMLSelectElement*>(element);
    return select ? select->selectedIndex() : -1;
#endif
}

inline void setControlSelectedIndex(Element* element, int index) {
    if (!element) return;
#ifdef KUI_CPP_WRAPPER
    element->setSelectedIndex(index);
#else
    if (auto* select = dynamic_cast<HTMLSelectElement*>(element)) select->setSelectedIndex(index);
#endif
}

// ---- 引用计数 ----------------------------------------------------------------------------------------
// 多拿一次引用再放掉，返回错误码：Wrapper 经公开 C 句柄调 kui_*_retain / release（C ABI 的句柄引用）；原生多持一个 RefPtr 再放掉（恒 0）。
inline int retainRelease(Document& document) {
#ifdef KUI_CPP_WRAPPER
    const int retained = static_cast<int>(kui_document_retain(document.cHandle()));
    if (retained != KUI_OK) return retained;
    return static_cast<int>(kui_document_release(document.cHandle()));
#else
    RefPtr<Document> extra(&document);
    extra = nullptr;
    return kStatusOk;
#endif
}

inline int retainRelease(Element& element) {
#ifdef KUI_CPP_WRAPPER
    const int retained = static_cast<int>(kui_element_retain(element.cHandle()));
    if (retained != KUI_OK) return retained;
    return static_cast<int>(kui_element_release(element.cHandle()));
#else
    RefPtr<Element> extra(&element);
    extra = nullptr;
    return kStatusOk;
#endif
}

// ---- 重画请求 ----------------------------------------------------------------------------------------
// 请求重画整个元素：Wrapper Element::markNeedsPaint（C ABI kui_element_request_repaint）；原生 markNeedsPaint 并让文档排一帧（与那条 C ABI 同一实现）。
inline void requestRepaint(Element& element) {
#ifdef KUI_CPP_WRAPPER
    element.markNeedsPaint();
#else
    element.markNeedsPaint();
    if (Document* owner = element.ownerDocument()) owner->scheduleRepaint();
#endif
}

// 只重画元素内容盒里的一块（内容盒局部坐标，与自定义元素 paint 回调同一坐标系）：Wrapper Element::invalidateRect
// （C ABI kui_element_invalidate_rect）；原生交给渲染器换算到视口，还没有渲染器 / 盒（第一次排版之前）时退回整个元素重画——与那条 C ABI 同一实现。
inline void invalidateRect(Element& element, const Rect& rect) {
#ifdef KUI_CPP_WRAPPER
    element.invalidateRect(rect);
#else
    Document* owner = element.ownerDocument();
    if (!owner) return;
    Renderer* renderer = owner->renderer();
    if (!(renderer && renderer->invalidateElementRect(element, rect))) element.markNeedsPaint();
    owner->scheduleRepaint();
#endif
}

// ---- 文档加载与版本 ------------------------------------------------------------------------------------
// 加载一个 HTML 文件，返回错误码：Wrapper 取 kui::Error 的 status()；原生 Document::loadFile 只回成败，失败给 kStatusNotFound
// （原生不区分原因；需要具体错误码的检查按 kHasStatusCodes 只在 Wrapper 侧核）。
inline int loadFileStatus(Document& document, const std::string& path) {
#ifdef KUI_CPP_WRAPPER
    return statusOf([&] { document.loadFile(path); });
#else
    return document.loadFile(path) ? kStatusOk : kStatusNotFound;
#endif
}

// 运行时的 KUI 版本「主.次.补丁」：Wrapper 问 kui_c.dll（Platform::runtimeVersion）；原生取编译进来的 kui/version.h。
inline std::string runtimeVersionText() {
#ifdef KUI_CPP_WRAPPER
    const KuiVersion version = Platform::runtimeVersion();
    return cat(version.major, ".", version.minor, ".", version.patch);
#else
    return cat(KUI_VERSION_MAJOR, ".", KUI_VERSION_MINOR, ".", KUI_VERSION_PATCH);
#endif
}

}  // namespace kui::tour

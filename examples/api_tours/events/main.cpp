// API 巡览：宿主眼里的 DOM 事件（examples/api_tours/events）。
// 同一张页面（page.html，各语言共用）、同一套检查与用例：C / Go / Rust 的入口在 examples/{c,go,rust}/api_tours/events/。
// 启动时宿主登记监听，派发合成事件（kui::tour::fireEvent），再注入真实鼠标 / 键盘 / 滚轮 / 输入法输入（与操作系统输入同一条分发路径），
// 然后核对每个监听器看到了什么：冒泡顺序、当前目标、stopPropagation、标志位与 preventDefault、移除监听、鼠标按键与三种坐标、
// related target、key / code / 修饰键、焦点事件、文本框的 InputEvent，以及整套拖放数据 API（DataTransfer）。每条检查在 #tour-log 写一行，
// #tour-result 最后是「PASS n/n」。之后各面板响应真实输入。
//
// 这份源码同时编成原生 C++（kui_api_events）与 C++ Wrapper（kui_cpp_api_events），注入与合成事件由 ../../native/common/tour_runtime.h 抹平
// （injectMouse / injectWheel / injectKey / injectIme / fireEvent）。两边事件对象的差异在本文件里写明：
//   * 「拿错种类的访问器」：Wrapper 的监听器按参数类型取视图（MouseEvent& / KeyboardEvent& / InputEvent& / WheelEvent&），视图与事件不符时
//     访问器抛 kui::Error，status() 是 C ABI 的 KUI_ERR_NOT_SUPPORTED；原生事件是哪个类就只有哪个类的访问器，等价的读法是
//     dynamic_cast 不到那个类——两边都记成 kStatusNotSupported，检查相同。
//   * related target：Wrapper 放在 MouseEvent 视图上（focus / blur 的监听器也取 MouseEvent&）；原生在 MouseEvent 与 FocusEvent 上。
//   * DataTransfer：Wrapper Event::dataTransfer()（拖放事件之外是 nullptr）；原生 DragEvent::dataTransfer()。
//   * 只有一边有的检查：dispatch.detached（「元素必须挂在文档上」是 C ABI kui_element_dispatch_event 的约定，核心按 DOM 规范也能向游离节点派发），
//     原生侧 skip，用例不单独断言这一行。原生 PASS 比其余四路少 1。
#include <kui/kui.h>

#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../../native/common/tour_runtime.h"

namespace {

using kui::tour::cat;
using kui::tour::check;
using kui::tour::contains;
using kui::tour::kStatusNotSupported;
using kui::tour::kStatusOk;
using kui::tour::statusOf;

constexpr const char* kEntryId = "api_tours/events";

// 鼠标按键的取值（MouseEvent::button，与 C ABI 的 KUI_C_MOUSE_BUTTON_* 相同）。
constexpr int kButtonLeft = 1;
constexpr int kButtonRight = 3;

kui::Document* g_doc = nullptr;

// ---- 两边事件对象的差异 --------------------------------------------------------------------------------

#ifdef KUI_CPP_WRAPPER
using RelatedView = kui::MouseEvent;  // Wrapper：relatedTarget 在 MouseEvent 视图上（焦点事件也取这个视图）
#else
using RelatedView = kui::Event;  // 原生：MouseEvent / FocusEvent 各有 relatedTarget
#endif

kui::Element* relatedOf(RelatedView& event) {
#ifdef KUI_CPP_WRAPPER
    return event.relatedTarget();
#else
    if (auto* mouse = dynamic_cast<kui::MouseEvent*>(&event)) return mouse->relatedTarget();
    if (auto* focus = dynamic_cast<kui::FocusEvent*>(&event)) return focus->relatedTarget();
    return nullptr;
#endif
}

kui::Element* currentElement(const kui::Event& event) {
#ifdef KUI_CPP_WRAPPER
    return event.currentTarget();
#else
    kui::Node* node = event.currentTarget();
    return node && node->isElement() ? static_cast<kui::Element*>(node) : nullptr;
#endif
}

bool prevented(const kui::Event& event) {
#ifdef KUI_CPP_WRAPPER
    return event.defaultPrevented();
#else
    return event.isDefaultPrevented();
#endif
}

kui::DataTransfer* transferOf(kui::Event& event) {
#ifdef KUI_CPP_WRAPPER
    return event.dataTransfer();
#else
    auto* drag = dynamic_cast<kui::DragEvent*>(&event);
    return drag ? drag->dataTransfer() : nullptr;
#endif
}

int buttonOf(const kui::MouseEvent& event) { return static_cast<int>(event.button()); }

// ---- 小工具 --------------------------------------------------------------------------------------------

bool nearly(float a, float b) { return std::fabs(a - b) <= 0.51f; }

std::string fixed(float value, int digits) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.*f", digits, static_cast<double>(value));
    return buf;
}

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void append(std::string& out, const std::string& text) { out += (out.empty() ? "" : ",") + text; }

std::string idOf(const kui::Element* element) { return element ? std::string(element->id()) : std::string(); }

void setText(const char* id, const std::string& text) {
    if (kui::Element* element = byId(id)) element->setTextContent(text);
}

void setClass(const char* id, const char* value) {
    if (kui::Element* element = byId(id)) element->setClassName(value);
}

kui::Rect rectOf(const char* id) {
    kui::Element* element = byId(id);
    return element ? element->boundingClientRect() : kui::Rect{};
}

// 在 #id 上派发合成事件，返回「没被取消」（1 / 0；#id 不存在时 -1）。
int dispatch(const char* id, const char* name, bool bubbles, bool cancelable) {
    kui::Element* element = byId(id);
    if (!element) return -1;
    return kui::tour::fireEvent(*element, name, bubbles, cancelable) ? 1 : 0;
}

template <typename Fn>
void listen(const char* id, const char* name, Fn&& fn) {
    kui::Element* element = byId(id);
    if (!element) {
        std::fprintf(stderr, "kui_api_events: cannot listen for %s on #%s\n", name, id);
        return;
    }
    element->addEventListener(name, std::forward<Fn>(fn));
}

// 注入的真实输入，视口坐标。
void clickAt(const char* id, kui::tour::MouseKey key, int clicks) {
    const kui::Rect rect = rectOf(id);
    const float x = rect.x + rect.width / 2;
    const float y = rect.y + rect.height / 2;
    kui::tour::injectMouse(*g_doc, kui::tour::MouseAction::Move, x, y);
    kui::tour::injectMouse(*g_doc, kui::tour::MouseAction::Down, x, y, key, clicks);
    kui::tour::injectMouse(*g_doc, kui::tour::MouseAction::Up, x, y, key, clicks);
}

void moveTo(const char* id) {
    const kui::Rect rect = rectOf(id);
    kui::tour::injectMouse(*g_doc, kui::tour::MouseAction::Move, rect.x + rect.width / 2, rect.y + rect.height / 2);
}

void focusId(const char* id) {
    if (kui::Element* element = byId(id)) element->focus();
}

void blurId(const char* id) {
    if (kui::Element* element = byId(id)) element->blur();
}

// ---- 传播：每层一个监听器记下事件到了哪里 ----------------------------------------------------------------

std::string g_trace;    // 当前目标，按调用顺序
std::string g_targets;  // 目标，按调用顺序
int g_lastBubbles = -1;  // 最后一个运行的监听器读到的标志位
int g_lastCancelable = -1;
int g_lastPrevented = -1;

const char* const kLayers[] = {"ev-outer", "ev-middle", "ev-inner"};

void onLayer(kui::Event& event) {
    kui::Element* current = currentElement(event);
    std::string id = idOf(current);
    append(g_trace, id.size() > 3 ? id.substr(3) : std::string("?"));  // "ev-inner" -> "inner"
    id = idOf(kui::examples::eventTarget(event));
    append(g_targets, id.size() > 3 ? id.substr(3) : std::string("?"));
    g_lastBubbles = event.bubbles() ? 1 : 0;
    g_lastCancelable = event.cancelable() ? 1 : 0;
    g_lastPrevented = prevented(event) ? 1 : 0;
    if (current) current->addClass("hit");
}

int fireLayers(const char* id, const char* name, bool bubbles, bool cancelable) {
    g_trace.clear();
    g_targets.clear();
    g_lastBubbles = g_lastCancelable = g_lastPrevented = -1;
    for (const char* layer : kLayers) {
        if (kui::Element* element = byId(layer)) element->removeClass("hit");
    }
    return dispatch(id, name, bubbles, cancelable);
}

void bindLayers() {
    for (const char* layer : kLayers) {
        for (const char* name : {"ping", "halt", "veto"}) listen(layer, name, onLayer);
    }
    // "halt"：中间层在自己的监听器之后停止传播。
    listen("ev-middle", "halt", [](kui::Event& event) { event.stopPropagation(); });
    // "veto"：最内层取消默认行为。
    listen("ev-inner", "veto", [](kui::Event& event) { event.preventDefault(); });
}

void checkPropagation() {
    fireLayers("ev-inner", "ping", true, false);
    check("prop.bubble_order", g_trace == "inner,middle,outer", cat("current targets '", g_trace, "'"));
    check("prop.target", g_targets == "inner,inner,inner", cat("targets '", g_targets, "'"));

    fireLayers("ev-inner", "ping", false, false);
    check("prop.non_bubbling", g_trace == "inner" && g_lastBubbles == 0,
          cat("current targets '", g_trace, "', bubbles ", g_lastBubbles));

    fireLayers("ev-middle", "ping", true, false);
    check("prop.from_middle", g_trace == "middle,outer" && g_targets == "middle,middle",
          cat("current targets '", g_trace, "', targets '", g_targets, "'"));

    fireLayers("ev-inner", "halt", true, false);
    check("prop.stop_propagation", g_trace == "inner,middle", cat("current targets '", g_trace, "'"));

    int notCanceled = fireLayers("ev-inner", "veto", true, true);
    check("cancel.prevent_default", notCanceled == 0 && g_lastPrevented == 1 && g_lastCancelable == 1 &&
          g_lastBubbles == 1 && g_trace == "inner,middle,outer",
          cat("not canceled ", notCanceled, ", flags at outer b", g_lastBubbles, " c", g_lastCancelable,
              " p", g_lastPrevented, ", trace '", g_trace, "'"));

    // 不可取消的事件上 preventDefault 什么也不改。
    notCanceled = fireLayers("ev-inner", "veto", true, false);
    check("cancel.not_cancelable", notCanceled == 1 && g_lastPrevented == 0 && g_lastCancelable == 0,
          cat("not canceled ", notCanceled, ", flags at outer c", g_lastCancelable, " p", g_lastPrevented));

    // kui_c.h：没挂在文档上的元素不能派发（KUI_ERR_INVALID_ARG）。这是 C ABI 的约定：原生核心按 DOM 规范照样派发，没有对应。
    if (kui::tour::kHasStatusCodes) {
        auto loose = g_doc->createElement("div");
        const int status = statusOf([&] { kui::tour::fireEvent(*loose, "ping", true, false); });
        check("dispatch.detached", status == kui::tour::kStatusInvalidArg, cat("status ", status));
    } else {
        kui::tour::skip("dispatch.detached", "the attached-only rule is the C ABI's; the native dispatcher follows DOM and dispatches at a detached node");
    }
}

// ---- 监听器管理：id、移除一个、移除同名的全部 ----------------------------------------------------------

std::string g_tickTrace;
std::vector<kui::u32> g_tickIds;
int g_tickSerial = 0;

kui::u32 addTick() {
    kui::Element* target = byId("lm-target");
    const int serial = ++g_tickSerial;
    if (!target) return 0;
    return target->addEventListener("tick", [serial](kui::Event&) { append(g_tickTrace, std::to_string(serial)); });
}

int removeTick(kui::u32 id) {
    kui::Element* target = byId("lm-target");
    if (!target) return kui::tour::kStatusNotFound;
    return statusOf([&] { target->removeEventListener("tick", id); });
}

int removeAll(const char* name) {
    kui::Element* target = byId("lm-target");
    if (!target) return kui::tour::kStatusNotFound;
    return statusOf([&] { target->removeEventListeners(name); });
}

void fireTick(const char* name) {
    g_tickTrace.clear();
    dispatch("lm-target", name, false, false);
}

void checkListeners() {
    const kui::u32 first = addTick();
    const kui::u32 second = addTick();
    const kui::u32 third = addTick();

    fireTick("tick");
    check("listen.registration_order", g_tickTrace == "1,2,3" && first && second && third && first != second &&
          second != third, cat("ran '", g_tickTrace, "', ids ", first, " ", second, " ", third));

    int status = removeTick(second);
    fireTick("tick");
    check("listen.remove_event_listener", status == kStatusOk && g_tickTrace == "1,3",
          cat("status ", status, ", ran '", g_tickTrace, "'"));

    listen("lm-target", "tock", [](kui::Event&) { append(g_tickTrace, "tock"); });
    status = removeAll("tick");
    fireTick("tick");
    check("listen.remove_event_listeners", status == kStatusOk && g_tickTrace.empty(),
          cat("status ", status, ", ran '", g_tickTrace, "'"));
    fireTick("tock");
    check("listen.remove_keeps_other_names", g_tickTrace == "tock", cat("ran '", g_tickTrace, "'"));
    removeAll("tock");
    g_tickSerial = 0;
}

// ---- 事件对象：一个合成事件，以及别的种类的访问器 ---------------------------------------------------------

struct ProbeResult {
    std::string type;
    int tag = -1;
    int bubbles = -1, cancelable = -1, prevented = -1;
    bool related = true;  // 取到了 related target
    int mouseXy = kStatusOk, mouseButton = kStatusOk, key = kStatusOk, code = kStatusOk, modifiers = kStatusOk;
    bool dragData = true;  // 取到了 DataTransfer
    int dragFiles = kStatusOk;
};

ProbeResult g_probe;

void bindProbe() {
    // 基本视图：类型、类型标签、标志位与拖放数据。
    listen("probe", "probe", [](kui::Event& event) {
        g_probe = ProbeResult{};
        g_probe.type = event.type();
        g_probe.tag = static_cast<int>(event.typeTag());
        g_probe.bubbles = event.bubbles() ? 1 : 0;
        g_probe.cancelable = event.cancelable() ? 1 : 0;
        g_probe.prevented = prevented(event) ? 1 : 0;
        g_probe.dragData = transferOf(event) != nullptr;
#ifdef KUI_CPP_WRAPPER
        g_probe.dragFiles = statusOf([&] { event.dragFiles(); });
#else
        // 原生：合成事件是普通 Event，不是 MouseEvent / KeyboardEvent / DragEvent——那些访问器根本不在这个对象上（C ABI 报 NOT_SUPPORTED 的等价）。
        g_probe.dragFiles = g_probe.dragData ? kStatusOk : kStatusNotSupported;
        g_probe.related = relatedOf(event) != nullptr;
        const bool mouse = dynamic_cast<kui::MouseEvent*>(&event) != nullptr;
        g_probe.mouseXy = g_probe.mouseButton = mouse ? kStatusOk : kStatusNotSupported;
        const bool keyboard = dynamic_cast<kui::KeyboardEvent*>(&event) != nullptr;
        g_probe.key = g_probe.code = g_probe.modifiers = keyboard ? kStatusOk : kStatusNotSupported;
#endif
    });
#ifdef KUI_CPP_WRAPPER
    // 同一个事件的鼠标视图：related target、坐标与按键。
    listen("probe", "probe", [](kui::MouseEvent& event) {
        g_probe.related = event.relatedTarget() != nullptr;
        g_probe.mouseXy = statusOf([&] { event.clientX(); });
        g_probe.mouseButton = statusOf([&] { event.button(); });
    });
    // 键盘视图：key、code 与修饰键。
    listen("probe", "probe", [](kui::KeyboardEvent& event) {
        g_probe.key = statusOf([&] { event.key(); });
        g_probe.code = statusOf([&] { event.code(); });
        g_probe.modifiers = statusOf([&] { event.ctrlKey(); });
    });
#endif
}

void checkProbe() {
    const ProbeResult& p = g_probe;
    dispatch("probe", "probe", true, false);
    check("event.type", p.type == "probe" && p.tag == static_cast<int>(kui::EventTypeTag::Base),
          cat("type '", p.type, "', tag ", p.tag));
    check("event.flags", p.bubbles == 1 && p.cancelable == 0 && p.prevented == 0,
          cat("bubbles ", p.bubbles, " cancelable ", p.cancelable, " prevented ", p.prevented));
    check("event.no_related_target", !p.related, "a related target was returned");
    check("event.mouse_not_supported", p.mouseXy == kStatusNotSupported && p.mouseButton == kStatusNotSupported,
          cat("client ", p.mouseXy, ", button ", p.mouseButton));
    check("event.key_not_supported", p.key == kStatusNotSupported && p.code == kStatusNotSupported &&
          p.modifiers == kStatusNotSupported, cat("key ", p.key, ", code ", p.code, ", modifiers ", p.modifiers));
    check("event.drag_not_supported", !p.dragData && p.dragFiles == kStatusNotSupported,
          cat("dataTransfer ", p.dragData ? "present" : "null", ", files ", p.dragFiles));
}

// ---- 鼠标：按键、三种坐标、related target ------------------------------------------------------------

struct MouseRecord {
    int seen = 0;
    int button = -1;
    int tag = -1;
    float cx = 0, cy = 0, ox = 0, oy = 0, px = 0, py = 0;
    int bubbles = -1, cancelable = -1, prevented = -1;
};

MouseRecord g_click, g_down, g_dbl, g_ctx;

void writeMouseLine(const std::string& type, const MouseRecord& r) {
    kui::Element* out = byId("mouse-last");
    if (!out) return;
    out->setTextContent(cat(type, " button=", r.button, " client=", fixed(r.cx, 0), ",", fixed(r.cy, 0),
                            " offset=", fixed(r.ox, 0), ",", fixed(r.oy, 0), " page=", fixed(r.px, 0), ",",
                            fixed(r.py, 0)));
    out->setAttribute("data-type", type);
    out->setAttribute("data-button", std::to_string(r.button));
    out->setAttribute("data-cx", fixed(r.cx, 2));
    out->setAttribute("data-cy", fixed(r.cy, 2));
    out->setAttribute("data-ox", fixed(r.ox, 2));
    out->setAttribute("data-oy", fixed(r.oy, 2));
    out->setAttribute("data-px", fixed(r.px, 2));
    out->setAttribute("data-py", fixed(r.py, 2));
}

void onMouse(kui::MouseEvent& event, MouseRecord& r) {
    const std::string type = event.type();
    // 鼠标板有自己的右键菜单：取消默认的那个。
    if (type == "contextmenu") event.preventDefault();
    r.seen++;
    r.button = buttonOf(event);
    r.tag = static_cast<int>(event.typeTag());
    r.cx = event.clientX();
    r.cy = event.clientY();
    r.ox = event.offsetX();
    r.oy = event.offsetY();
    r.px = event.pageX();
    r.py = event.pageY();
    r.bubbles = event.bubbles() ? 1 : 0;
    r.cancelable = event.cancelable() ? 1 : 0;
    r.prevented = prevented(event) ? 1 : 0;
    if (type != "mousedown") writeMouseLine(type, r);
}

std::string g_enter;
std::string g_leave;
int g_enterBubbles = -1;

void onHover(RelatedView& event) {
    const std::string type = event.type();
    kui::Element* current = currentElement(event);
    const std::string related = idOf(relatedOf(event));
    if (type == "mouseenter") {
        g_enter = cat("#", idOf(current), " from #", related.empty() ? std::string("-") : related);
        g_enterBubbles = event.bubbles() ? 1 : 0;
    } else {
        g_leave = cat("#", idOf(current), " to #", related.empty() ? std::string("-") : related);
    }
    if (current) {
        if (type == "mouseenter") current->addClass("in");
        else current->removeClass("in");
    }
    setText("hover-out", cat("enter: ", g_enter.empty() ? std::string("-") : g_enter, " | leave: ",
                             g_leave.empty() ? std::string("-") : g_leave));
}

// 同两个盒子上的 Pointer Events 边界事件：每个事件一项，「type@current:related」。
std::string g_pointerBoundary;
int g_pointerEnterBubbles = -1;

void onPointerBoundary(RelatedView& event) {
    const std::string type = event.type();
    append(g_pointerBoundary, cat(type, "@", idOf(currentElement(event)), ":", idOf(relatedOf(event))));
    if (type == "pointerenter") g_pointerEnterBubbles = event.bubbles() ? 1 : 0;
}

// ---- 捕获阶段：capture = true 登记的监听器在事件往下走时运行 -------------------------------------------------

void checkCapture() {
    kui::Element* outer = byId("ev-outer");
    kui::Element* middle = byId("ev-middle");
    kui::Element* inner = byId("ev-inner");
    if (!outer || !middle || !inner) {
        check("capture.setup", false, "missing the propagation layers");
        return;
    }
    std::string order;
    auto tag = [&order](const char* name) {
        return [&order, name](kui::Event&) {
            order += name;
            order += ' ';
        };
    };
    const auto outerPlain = outer->addEventListener("capture-probe", tag("op"));
    const auto middlePlain = middle->addEventListener("capture-probe", tag("mp"));
    const auto innerPlain = inner->addEventListener("capture-probe", tag("ip"));
    const auto innerCapture = inner->addEventListener("capture-probe", tag("ic"), true);
    const auto outerCapture = outer->addEventListener("capture-probe", tag("oc"), true);
    kui::tour::fireEvent(*inner, "capture-probe", true, false);
    check("capture.order", order == "oc ic ip mp op ", cat("order '", order, "'"));

    outer->removeEventListener("capture-probe", outerCapture);
    order.clear();
    kui::tour::fireEvent(*inner, "capture-probe", true, false);
    check("capture.remove", order == "ic ip mp op ", cat("order '", order, "'"));

    outer->removeEventListener("capture-probe", outerPlain);
    middle->removeEventListener("capture-probe", middlePlain);
    inner->removeEventListener("capture-probe", innerPlain);
    inner->removeEventListener("capture-probe", innerCapture);
}

void bindMouse() {
    if (kui::Element* pad = byId("mouse-pad")) {
        const struct {
            const char* name;
            MouseRecord* record;
        } kinds[] = {{"click", &g_click}, {"mousedown", &g_down}, {"dblclick", &g_dbl}, {"contextmenu", &g_ctx}};
        for (const auto& kind : kinds) {
            MouseRecord* record = kind.record;
            pad->addEventListener(kind.name, [record](kui::Event& event) {
                if (auto* mouse = dynamic_cast<kui::MouseEvent*>(&event)) onMouse(*mouse, *record);
            });
        }
    }
    for (const char* id : {"hover-a", "hover-b"}) {
        listen(id, "mouseenter", onHover);
        listen(id, "mouseleave", onHover);
        for (const char* name : {"pointerout", "pointerleave", "pointerover", "pointerenter"})
            listen(id, name, onPointerBoundary);
    }
}

// ---- 滚轮：注入的滚轮事件的滚动量 --------------------------------------------------------------------

#ifdef KUI_CPP_WRAPPER
using WheelView = kui::WheelEvent;  // Wrapper：按参数类型取滚轮视图，不是滚轮事件时 deltaX 抛 KUI_ERR_NOT_SUPPORTED
#else
using WheelView = kui::Event;  // 原生：只有 WheelEvent 有滚动量
#endif

// 读滚轮事件的滚动量，返回错误码（不是滚轮事件为 kStatusNotSupported）。
int wheelDelta(WheelView& event, float& dx, float& dy) {
#ifdef KUI_CPP_WRAPPER
    return statusOf([&] {
        dx = event.deltaX();
        dy = event.deltaY();
    });
#else
    auto* wheel = dynamic_cast<kui::WheelEvent*>(&event);
    if (!wheel) return kStatusNotSupported;
    dx = wheel->deltaX();
    dy = wheel->deltaY();
    return kStatusOk;
#endif
}

void checkWheel() {
    kui::Element* pad = byId("mouse-pad");
    if (!pad) {
        check("wheel.setup", false, "missing #mouse-pad");
        return;
    }
    const kui::Rect rect = rectOf("mouse-pad");
    const float x = rect.x + rect.width / 2;
    const float y = rect.y + rect.height / 2;
    float dx = -1.0f, dy = -1.0f;
    int seen = 0;
    int status = kStatusOk;
    const auto wheelId = pad->addEventListener("wheel", [&](WheelView& event) {
        ++seen;
        status = wheelDelta(event, dx, dy);
    });
    kui::tour::injectWheel(*g_doc, x, y, 3.0f, -7.5f);
    pad->removeEventListener("wheel", wheelId);
    check("wheel.delta", seen == 1 && status == kStatusOk && nearly(dx, 3.0f) && nearly(dy, -7.5f),
          cat("seen ", seen, ", delta ", dx, ",", dy, ", status ", status));

    // 只有滚轮事件有滚动量。
    int notWheel = kStatusOk;
    const auto probeId = pad->addEventListener("wheel-probe", [&](WheelView& event) {
        float ignoredX = 0, ignoredY = 0;
        notWheel = wheelDelta(event, ignoredX, ignoredY);
    });
    kui::tour::fireEvent(*pad, "wheel-probe", false, false);
    pad->removeEventListener("wheel-probe", probeId);
    check("wheel.delta_of_a_non_wheel_event", notWheel == kStatusNotSupported, cat("status ", notWheel));
}

void checkMouse() {
    const kui::Rect pad = rectOf("mouse-pad");
    const float cx = pad.x + pad.width / 2;
    const float cy = pad.y + pad.height / 2;
    kui::Element* root = g_doc->documentElement();
    const float scrollTop = root ? root->scrollTop() : 0.0f;

    clickAt("mouse-pad", kui::tour::MouseKey::Left, 1);
    check("mouse.click", g_click.seen == 1 && g_click.button == kButtonLeft &&
          g_click.tag == static_cast<int>(kui::EventTypeTag::Mouse) && g_click.bubbles == 1 && g_click.cancelable == 1,
          cat("seen ", g_click.seen, ", button ", g_click.button, ", tag ", g_click.tag, ", bubbles ", g_click.bubbles,
              " cancelable ", g_click.cancelable));
    check("mouse.client_xy", nearly(g_click.cx, cx) && nearly(g_click.cy, cy),
          cat("client ", g_click.cx, ",", g_click.cy, ", pad centre ", cx, ",", cy));
    // offset 坐标相对 padding 盒：在 4px 边框之内。
    check("mouse.offset_xy", nearly(g_click.ox, cx - pad.x - 4) && nearly(g_click.oy, cy - pad.y - 4),
          cat("offset ", g_click.ox, ",", g_click.oy, ", want ", cx - pad.x - 4, ",", cy - pad.y - 4));
    // page 坐标 = client 坐标 + 文档（视口）滚动。
    check("mouse.page_xy", nearly(g_click.px, g_click.cx) && nearly(g_click.py, g_click.cy + scrollTop),
          cat("page ", g_click.px, ",", g_click.py, ", client ", g_click.cx, ",", g_click.cy, ", document scroll ",
              scrollTop));

    clickAt("mouse-pad", kui::tour::MouseKey::Right, 1);
    check("mouse.right_button", g_down.button == kButtonRight && g_ctx.seen == 1 && g_ctx.button == kButtonRight &&
          g_ctx.prevented == 1,
          cat("mousedown button ", g_down.button, ", contextmenu seen ", g_ctx.seen, " button ", g_ctx.button,
              " prevented ", g_ctx.prevented));

    // kui_c.h：连击数 2 注入的是双击的第二下。
    clickAt("mouse-pad", kui::tour::MouseKey::Left, 2);
    check("mouse.injected_click_count", g_dbl.seen == 1, cat("dblclick seen ", g_dbl.seen));
    // 同一处连点两下是双击。
    g_dbl.seen = 0;
    clickAt("mouse-pad", kui::tour::MouseKey::Left, 1);
    clickAt("mouse-pad", kui::tour::MouseKey::Left, 2);
    check("mouse.dblclick", g_dbl.seen == 1 && g_dbl.button == kButtonLeft,
          cat("dblclick seen ", g_dbl.seen, " button ", g_dbl.button));

    moveTo("hover-a");
    g_pointerBoundary.clear();
    moveTo("hover-b");
    check("mouse.related_target", g_leave == "#hover-a to #hover-b" && g_enter == "#hover-b from #hover-a",
          cat("leave '", g_leave, "', enter '", g_enter, "'"));
    // UI Events：mouseenter / mouseleave 不冒泡。
    check("mouse.enter_does_not_bubble", g_enterBubbles == 0, cat("bubbles ", g_enterBubbles));
    // Pointer Events：pointer 一族先发、顺序相同，跨过的每个元素一个事件。
    check("pointer.boundary_events",
          g_pointerBoundary == "pointerout@hover-a:hover-b,pointerleave@hover-a:hover-b,"
                               "pointerover@hover-b:hover-a,pointerenter@hover-b:hover-a",
          cat("sequence '", g_pointerBoundary, "'"));
    check("pointer.enter_does_not_bubble", g_pointerEnterBubbles == 0, cat("bubbles ", g_pointerEnterBubbles));
    moveTo("probe");
}

// ---- 键盘与焦点 ------------------------------------------------------------------------------------

struct KeyRecord {
    int seen = 0;
    std::string key, code;
    int ctrl = -1, shift = -1, alt = -1, meta = -1;
    int tag = -1;
    int mouse = kStatusOk;  // 同一个 keydown 的鼠标访问器
};

KeyRecord g_key;

// 旧式数字字段（keyCode / charCode / which）：keydown 带虚拟键码、没有字符码，keypress 两者都是产生的字符的码；which 等于 keyCode。
struct KeyCodes {
    int downSeen = 0, pressSeen = 0;
    std::uint32_t downKey = 0, downChar = 0, downWhich = 0, pressKey = 0, pressChar = 0, pressWhich = 0;
};
KeyCodes g_codes;

void onKeyCodes(kui::Event& event) {
    auto* key = dynamic_cast<kui::KeyboardEvent*>(&event);
    if (!key) return;
    if (event.type() == "keypress") {
        g_codes.pressSeen = 1;
        g_codes.pressKey = key->keyCode();
        g_codes.pressChar = key->charCode();
        g_codes.pressWhich = key->which();
    } else {
        g_codes.downSeen = 1;
        g_codes.downKey = key->keyCode();
        g_codes.downChar = key->charCode();
        g_codes.downWhich = key->which();
    }
}

std::string g_blurLine;
std::string g_focusLine;
int g_focusTag = -1;

void onKey(kui::Event& event) {
    auto* key = dynamic_cast<kui::KeyboardEvent*>(&event);
    if (!key) return;
    g_key = KeyRecord{};
    g_key.seen = 1;
    g_key.key = key->key();
    g_key.code = key->code();
    g_key.ctrl = key->ctrlKey() ? 1 : 0;
    g_key.shift = key->shiftKey() ? 1 : 0;
    g_key.alt = key->altKey() ? 1 : 0;
    g_key.meta = key->metaKey() ? 1 : 0;
    g_key.tag = static_cast<int>(event.typeTag());
#ifndef KUI_CPP_WRAPPER
    // 原生：键盘事件不是 MouseEvent，没有鼠标访问器（C ABI 报 NOT_SUPPORTED 的等价）。Wrapper 侧由下面那个 MouseEvent& 监听器读状态。
    g_key.mouse = dynamic_cast<kui::MouseEvent*>(&event) ? kStatusOk : kStatusNotSupported;
#endif
    std::string mods;
    if (g_key.ctrl) append(mods, "ctrl");
    if (g_key.shift) append(mods, "shift");
    if (g_key.alt) append(mods, "alt");
    if (g_key.meta) append(mods, "meta");
    setText("key-out", cat("keydown key=", g_key.key, " code=", g_key.code, " mods=",
                           mods.empty() ? std::string("none") : mods));
}

void onFocusChange(RelatedView& event) {
    const std::string type = event.type();
    const std::string current = idOf(currentElement(event));
    const std::string related = idOf(relatedOf(event));
    g_focusTag = static_cast<int>(event.typeTag());
    if (type == "blur") {
        g_blurLine = cat("blur #", current, " to #", related.empty() ? std::string("-") : related);
        setText("focus-out", g_blurLine);
    } else {
        g_focusLine = cat("focus #", current, " from #", related.empty() ? std::string("-") : related);
        setText("focus-out", g_focusLine);
    }
}

// 文本框的 input 事件是 InputEvent：data / inputType / isComposing（同浏览器的 InputEvent 字段）。
struct InputRecord {
    int calls = 0;
    int tag = -1;
    std::string data, inputType;
    int composing = -1;
    int dataStatus = kStatusOk, typeStatus = kStatusOk, composingStatus = kStatusOk;
};

InputRecord g_input;

#ifdef KUI_CPP_WRAPPER
using InputView = kui::InputEvent;  // Wrapper：按参数类型取视图，普通事件上的访问器抛 KUI_ERR_NOT_SUPPORTED
#else
using InputView = kui::Event;  // 原生：只有 InputEvent 有这三个字段
#endif

void onInput(InputView& event) {
    InputRecord record;
    record.calls = g_input.calls + 1;
    record.tag = static_cast<int>(event.typeTag());
#ifdef KUI_CPP_WRAPPER
    record.dataStatus = statusOf([&] { record.data = event.data(); });
    record.typeStatus = statusOf([&] { record.inputType = event.inputType(); });
    record.composingStatus = statusOf([&] { record.composing = event.isComposing() ? 1 : 0; });
#else
    if (auto* input = dynamic_cast<kui::InputEvent*>(&event)) {
        record.data = input->data();
        record.inputType = input->inputType();
        record.composing = input->isComposing() ? 1 : 0;
    } else {
        record.dataStatus = record.typeStatus = record.composingStatus = kStatusNotSupported;
    }
#endif
    g_input = record;
    setText("input-out", cat("input data='", g_input.data, "' inputType=", g_input.inputType,
                             " composing=", g_input.composing));
}

void bindKeyboard() {
    listen("key-text", "input", onInput);
    listen("key-pad", "keydown", onKey);
    listen("key-pad", "keydown", onKeyCodes);
    listen("key-other", "keydown", onKeyCodes);
    listen("key-other", "keypress", onKeyCodes);
#ifdef KUI_CPP_WRAPPER
    // 同一个 keydown 的鼠标视图：访问器必须拒绝键盘事件。
    listen("key-pad", "keydown", [](kui::MouseEvent& event) {
        g_key.mouse = statusOf([&] { event.clientX(); });
    });
#endif
    listen("key-pad", "focus", onFocusChange);
    listen("key-pad", "blur", onFocusChange);
    listen("key-other", "focus", onFocusChange);
}

void checkKeyboard() {
    using kui::tour::KeyAction;
    focusId("key-pad");
    kui::tour::injectKey(*g_doc, KeyAction::Down, "a", "KeyA", kui::tour::kModCtrl | kui::tour::kModShift);
    kui::tour::injectKey(*g_doc, KeyAction::Up, "a", "KeyA", kui::tour::kModCtrl | kui::tour::kModShift);
    check("key.key_code", g_key.seen && g_key.key == "a" && g_key.code == "KeyA",
          cat("seen ", g_key.seen, " key '", g_key.key, "' code '", g_key.code, "'"));
    check("key.modifiers", g_key.ctrl == 1 && g_key.shift == 1 && g_key.alt == 0 && g_key.meta == 0,
          cat("ctrl ", g_key.ctrl, " shift ", g_key.shift, " alt ", g_key.alt, " meta ", g_key.meta));
    check("key.type_tag", g_key.tag == static_cast<int>(kui::EventTypeTag::Keyboard) &&
          g_key.mouse == kStatusNotSupported, cat("tag ", g_key.tag, ", mouse accessor status ", g_key.mouse));
    check("key.legacy_codes_keydown", g_codes.downSeen && g_codes.downKey == 65 && g_codes.downChar == 0 &&
          g_codes.downWhich == 65,
          cat("keyCode ", g_codes.downKey, " charCode ", g_codes.downChar, " which ", g_codes.downWhich));

    focusId("key-other");
    check("focus.blur_related_target", g_blurLine == "blur #key-pad to #key-other", cat("'", g_blurLine, "'"));
    check("focus.focus_related_target", g_focusLine == "focus #key-other from #key-pad" &&
          g_focusTag == static_cast<int>(kui::EventTypeTag::Focus), cat("'", g_focusLine, "', tag ", g_focusTag));
    // Enter：keydown 13、没有字符码，之后 keypress 的 keyCode 与 charCode 都是 13。
    kui::tour::injectKey(*g_doc, KeyAction::Down, "Enter", "Enter");
    kui::tour::injectKey(*g_doc, KeyAction::Up, "Enter", "Enter");
    check("key.legacy_codes_keypress", g_codes.downKey == 13 && g_codes.downChar == 0 && g_codes.pressSeen &&
          g_codes.pressKey == 13 && g_codes.pressChar == 13 && g_codes.pressWhich == 13,
          cat("keydown keyCode ", g_codes.downKey, " charCode ", g_codes.downChar, "; keypress keyCode ",
              g_codes.pressKey, " charCode ", g_codes.pressChar, " which ", g_codes.pressWhich));
    blurId("key-other");

    // 往文本框键入、退格、输入法组合：input 事件的 InputEvent 字段。
    focusId("key-text");
    kui::tour::injectKey(*g_doc, KeyAction::Char, "a", "KeyA", 0, "a");
    check("input.insert_text", g_input.calls == 1 && g_input.tag == static_cast<int>(kui::EventTypeTag::Input) &&
          g_input.dataStatus == kStatusOk && g_input.data == "a" && g_input.inputType == "insertText" &&
          g_input.composingStatus == kStatusOk && g_input.composing == 0,
          cat("calls ", g_input.calls, " tag ", g_input.tag, " data '", g_input.data, "' inputType '",
              g_input.inputType, "' composing ", g_input.composing));
    kui::tour::injectKey(*g_doc, KeyAction::Down, "Backspace", "Backspace");
    kui::tour::injectKey(*g_doc, KeyAction::Up, "Backspace", "Backspace");
    check("input.delete_has_no_data", g_input.calls == 2 && g_input.inputType == "deleteContentBackward" &&
          g_input.data.empty(), cat("calls ", g_input.calls, " inputType '", g_input.inputType, "' data '", g_input.data, "'"));
    kui::tour::injectIme(*g_doc, kui::tour::ImeAction::Start);
    kui::tour::injectIme(*g_doc, kui::tour::ImeAction::Update, "ni");
    check("input.composition", g_input.calls == 3 && g_input.inputType == "insertCompositionText" &&
          g_input.data == "ni" && g_input.composing == 1,
          cat("calls ", g_input.calls, " inputType '", g_input.inputType, "' data '", g_input.data, "' composing ",
              g_input.composing));
    kui::tour::injectIme(*g_doc, kui::tour::ImeAction::Commit, "ni");
    // 合成的 input 是普通事件：三个访问器都不适用。
    if (kui::Element* textBox = byId("key-text")) kui::tour::fireEvent(*textBox, "input", true, false);
    check("input.plain_event_not_supported", g_input.tag == static_cast<int>(kui::EventTypeTag::Base) &&
          g_input.dataStatus == kStatusNotSupported && g_input.typeStatus == kStatusNotSupported &&
          g_input.composingStatus == kStatusNotSupported,
          cat("tag ", g_input.tag, ", statuses ", g_input.dataStatus, " ", g_input.typeStatus, " ", g_input.composingStatus));
    blurId("key-text");
}

// ---- 拖放：从 dragstart 到 dragend 的 DataTransfer API -------------------------------------------------

struct DragRecord {
    std::string seq;  // 事件类型，连续重复的合并
    std::string last;
    std::size_t startTypes = 0;  // dragstart 里 set ×3 + clear ×1 之后
    std::string startList;
    std::string startRead;
    int startAllowed = -1;
    int overEffect = -1;
    int drops = 0;
    std::string dropPlain;
    std::string dropCustom;
    bool dropJunk = true;  // hasData("text/x-junk")
    std::size_t dropTypes = 0;
    std::size_t dropFiles = 0;
    std::size_t transferFiles = 0;
    int dropAllowed = -1;
    int dropEffect = -1;
    int dropTag = -1;
    float dropX = 0, dropY = 0;
    std::size_t clearedTypes = 99;
    int endEffect = -1;
};

DragRecord g_drag;

const char* effectName(kui::DropEffect effect) {
    switch (effect) {
        case kui::DropEffect::Copy: return "copy";
        case kui::DropEffect::Move: return "move";
        case kui::DropEffect::Link: return "link";
        default: return "none";
    }
}

const char* allowedName(kui::EffectAllowed effect) {
    switch (effect) {
        case kui::EffectAllowed::None: return "none";
        case kui::EffectAllowed::Copy: return "copy";
        case kui::EffectAllowed::Move: return "move";
        case kui::EffectAllowed::Link: return "link";
        case kui::EffectAllowed::CopyMove: return "copyMove";
        case kui::EffectAllowed::CopyLink: return "copyLink";
        case kui::EffectAllowed::MoveLink: return "moveLink";
        case kui::EffectAllowed::All: return "all";
        default: return "uninitialized";
    }
}

void noteDrag(const std::string& type) {
    if (type == g_drag.last) return;
    g_drag.last = type;
    g_drag.seq += (g_drag.seq.empty() ? "" : " > ") + type;
    setText("drag-seq", g_drag.seq);
}

void onDragSource(kui::Event& event) {
    const std::string type = event.type();
    kui::DataTransfer* data = transferOf(event);
    if (type == "dragstart" && data) {
        g_drag = DragRecord{};
        setClass("drop-zone", "");
        setText("drop-out", "dragging...");
        data->setEffectAllowed(kui::EffectAllowed::CopyMove);
        data->setData("text/plain", "kui-chip");
        data->setData("text/x-kui", "42");
        data->setData("text/x-junk", "scratch");
        data->clearData("text/x-junk");
        const std::vector<std::string>& types = data->types();
        g_drag.startTypes = types.size();
        for (const auto& item : types) append(g_drag.startList, item);
        g_drag.startRead = data->getData("text/plain");
        g_drag.startAllowed = static_cast<int>(data->effectAllowed());
    } else if (type == "dragend" && data) {
        g_drag.endEffect = static_cast<int>(data->dropEffect());
    }
    noteDrag(type);
}

void onDropZone(kui::Event& event) {
    const std::string type = event.type();
    noteDrag(type);
    kui::DataTransfer* data = transferOf(event);
    if (!data) return;
    if (type == "dragenter" || type == "dragover") {
        // 接受放下，要求复制。
        event.preventDefault();
        data->setDropEffect(kui::DropEffect::Copy);
        g_drag.overEffect = static_cast<int>(data->dropEffect());
        setClass("drop-zone", "over");
        return;
    }
    if (type == "dragleave") {
        if (!g_drag.drops) setClass("drop-zone", "");
        return;
    }
    // drop
    event.preventDefault();
    g_drag.drops++;
    g_drag.dropPlain = data->getData("text/plain");
    g_drag.dropCustom = data->getData("text/x-kui");
    g_drag.dropJunk = data->hasData("text/x-junk");
    g_drag.dropTypes = data->types().size();
    const std::vector<std::string> files = kui::examples::dragFiles(event);
    g_drag.dropFiles = files.size();
    g_drag.transferFiles = data->files().size();
    std::string fileList;
    for (const auto& path : files) append(fileList, path);
    g_drag.dropAllowed = static_cast<int>(data->effectAllowed());
    g_drag.dropEffect = static_cast<int>(data->dropEffect());
    g_drag.dropTag = static_cast<int>(event.typeTag());
    if (auto* mouse = dynamic_cast<kui::MouseEvent*>(&event)) {
        g_drag.dropX = mouse->clientX();
        g_drag.dropY = mouse->clientY();
    }
    // 数据用完了：清掉全部格式。
    data->clearData();
    g_drag.clearedTypes = data->types().size();

    setText("drop-out", cat("dropped '", g_drag.dropPlain, "' + '", g_drag.dropCustom, "' | types ", g_drag.dropTypes,
                            " | files ", g_drag.dropFiles, fileList.empty() ? "" : ": ", fileList, " | effect ",
                            effectName(static_cast<kui::DropEffect>(g_drag.dropEffect)), " / allowed ",
                            allowedName(static_cast<kui::EffectAllowed>(g_drag.dropAllowed))));
    setClass("drop-zone", "dropped");
}

void bindDrag() {
    listen("drag-src", "dragstart", onDragSource);
    listen("drag-src", "dragend", onDragSource);
    for (const char* name : {"dragenter", "dragover", "dragleave", "drop"}) listen("drop-zone", name, onDropZone);
}

// 在小方块上按下，移过拖动阈值，移到放置区上松开。
void simulateDrag() {
    using kui::tour::MouseAction;
    using kui::tour::MouseKey;
    const kui::Rect src = rectOf("drag-src");
    const kui::Rect zone = rectOf("drop-zone");
    const float sx = src.x + src.width / 2;
    const float sy = src.y + src.height / 2;
    const float zx = zone.x + zone.width / 2;
    const float zy = zone.y + zone.height / 2;
    kui::tour::injectMouse(*g_doc, MouseAction::Move, sx, sy);
    kui::tour::injectMouse(*g_doc, MouseAction::Down, sx, sy, MouseKey::Left, 1);
    kui::tour::injectMouse(*g_doc, MouseAction::Move, sx + 12, sy, MouseKey::Left);
    kui::tour::injectMouse(*g_doc, MouseAction::Move, zx, zy, MouseKey::Left);
    kui::tour::injectMouse(*g_doc, MouseAction::Up, zx, zy, MouseKey::Left, 1);
}

void checkDrag() {
    const kui::Rect zone = rectOf("drop-zone");
    const DragRecord& d = g_drag;
    simulateDrag();
    check("drag.sequence", d.seq.rfind("dragstart", 0) == 0 && contains(d.seq, "dragenter > dragover") &&
          contains(d.seq, "drop") && contains(d.seq, "dragend"), cat("sequence '", d.seq, "'"));
    check("drag.set_clear_types", d.startTypes == 2 && d.startList == "text/plain,text/x-kui" &&
          d.startRead == "kui-chip",
          cat("types ", d.startTypes, " '", d.startList, "', read back '", d.startRead, "'"));
    check("drag.effect_allowed", d.startAllowed == static_cast<int>(kui::EffectAllowed::CopyMove) &&
          d.dropAllowed == static_cast<int>(kui::EffectAllowed::CopyMove),
          cat("dragstart ", d.startAllowed, ", drop ", d.dropAllowed));
    check("drag.drop_effect", d.overEffect == static_cast<int>(kui::DropEffect::Copy) &&
          d.dropEffect == static_cast<int>(kui::DropEffect::Copy),
          cat("dragover ", d.overEffect, ", drop ", d.dropEffect));
    check("drag.get_data", d.drops == 1 && d.dropPlain == "kui-chip" && d.dropCustom == "42" && !d.dropJunk &&
          d.dropTypes == 2,
          cat("drops ", d.drops, ", plain '", d.dropPlain, "', custom '", d.dropCustom, "', cleared format present ",
              d.dropJunk, ", types ", d.dropTypes));
    // 页面内的拖动不带文件。
    check("drag.files", d.dropFiles == 0 && d.transferFiles == 0,
          cat("files ", d.dropFiles, ", DataTransfer::files ", d.transferFiles));
    check("drag.clear_all", d.clearedTypes == 0, cat("types after clear ", d.clearedTypes));
    check("drag.drop_event", d.dropTag == static_cast<int>(kui::EventTypeTag::Drag) &&
          nearly(d.dropX, zone.x + zone.width / 2) && nearly(d.dropY, zone.y + zone.height / 2),
          cat("tag ", d.dropTag, ", client ", d.dropX, ",", d.dropY));
    // HTML 拖放：dragend 的 dropEffect 是放置目标选的操作（copy）。
    check("drag.dragend_effect", d.endEffect == static_cast<int>(kui::DropEffect::Copy),
          cat("dragend effect ", d.endEffect));
    moveTo("probe");
}

// ---- 面板按钮 ------------------------------------------------------------------------------------

void showProp(const char* name, int notCanceled) {
    setText("prop-out", cat(name, ": ", g_trace.empty() ? std::string("-") : g_trace, " | bubbles=", g_lastBubbles,
                            " cancelable=", g_lastCancelable, " prevented=", g_lastPrevented,
                            " not_canceled=", notCanceled));
}

void showListeners(const std::string& note) {
    setText("lm-out", cat("listeners=", g_tickIds.size(), note.empty() ? "" : " | ", note));
}

void onLmAdd() {
    if (g_tickIds.size() < 32) g_tickIds.push_back(addTick());
    showListeners("");
}

void onLmRemove() {
    if (!g_tickIds.empty()) {
        removeTick(g_tickIds.back());
        g_tickIds.pop_back();
    }
    showListeners("");
}

void onLmClear() {
    removeAll("tick");
    g_tickIds.clear();
    g_tickSerial = 0;
    showListeners("");
}

void onLmFire() {
    fireTick("tick");
    setClass("lm-target", g_tickTrace.empty() ? "" : "fired");
    showListeners(cat("ran: ", g_tickTrace.empty() ? std::string("none") : g_tickTrace));
}

void onProbeButton() {
    static const char* const tags[] = {"base", "mouse", "wheel", "pointer", "keyboard", "focus", "input", "drag"};
    const ProbeResult& p = g_probe;
    dispatch("probe", "probe", true, false);
    setText("probe-out", cat("type=", p.type, " tag=", (p.tag >= 0 && p.tag < 8) ? tags[p.tag] : "?",
                             " bubbles=", p.bubbles, " cancelable=", p.cancelable,
                             " | related=", p.related ? "?" : "none",
                             " mouse=", p.mouseXy == kStatusNotSupported ? "n/a" : "?",
                             " key=", p.key == kStatusNotSupported ? "n/a" : "?",
                             " drag=", !p.dragData ? "n/a" : "?"));
}

// 注入的拖动不能在这次点击自己的派发里跑：从定时器开始。
void onDndSimulate() {
    setText("drag-seq", "-");
    setText("drop-out", "-");
    kui::Platform::setTimeout([] { simulateDrag(); }, 10);
}

// 点 #id 运行 handler（按钮不存在记一条失败的检查）。
void onClick(const char* id, void (*handler)()) {
    kui::Element* button = byId(id);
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
        .title = "KUI API — events",
        .width = 1100,
        .height = 780,
    });
    kui::tour::Host host(*window);
    if (!host.load(kEntryId)) return 2;
    host.start();
    g_doc = window->document();
    kui::tour::begin(*g_doc);
    kui::tour::bindThemeButton(*g_doc);

    bindLayers();
    bindProbe();
    bindMouse();
    bindKeyboard();
    bindDrag();

    kui::tour::runGroup("prop", checkPropagation);
    kui::tour::runGroup("listen", checkListeners);
    kui::tour::runGroup("event", checkProbe);
    kui::tour::runGroup("mouse", checkMouse);
    kui::tour::runGroup("key", checkKeyboard);
    kui::tour::runGroup("drag", checkDrag);
    kui::tour::runGroup("wheel", checkWheel);
    kui::tour::runGroup("capture", checkCapture);
    kui::tour::finish();

    onClick("btn-prop-bubble", [] { showProp("ping", fireLayers("ev-inner", "ping", true, false)); });
    onClick("btn-prop-flat", [] { showProp("ping (no bubbles)", fireLayers("ev-inner", "ping", false, false)); });
    onClick("btn-prop-stop", [] { showProp("halt", fireLayers("ev-inner", "halt", true, false)); });
    onClick("btn-prop-cancel", [] { showProp("veto", fireLayers("ev-inner", "veto", true, true)); });
    onClick("btn-lm-add", onLmAdd);
    onClick("btn-lm-remove", onLmRemove);
    onClick("btn-lm-clear", onLmClear);
    onClick("btn-lm-fire", onLmFire);
    onClick("btn-probe", onProbeButton);
    onClick("btn-dnd-simulate", onDndSimulate);
    return kui::Platform::run();
}

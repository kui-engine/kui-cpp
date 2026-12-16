// 样式与属性失效：什么变化会让扩展知道、扩展什么时候重画。页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   目标      #target 是一个 <kui-hello name=KUI color=teal>（CSS 宽 240，高 36 是扩展自己报告的固有尺寸 onIntrinsicSize）。扩展对它数两样东西：属性变化的次数（attributeChanged，任何属性都算）与 onPaint 画它的次数，
//             宿主经 getElementStats（第 1 个结果 paints、第 3 个结果 attrChanges）读，每 250 ms 与每次操作之后刷新到 #paints / #attrEvents；#lastEvent 是扩展事件环里最新一条（getEvent(0)）：
//             「[序号] 种类 详情」，还没有属性事件时写「No attribute event yet.」。启动时先 resetStats，把页面解析时的连接 / 属性事件清掉。
//   操作      每个按钮做一件事，并在 #log 写一行「操作 -> told: yes - 扩展收到的最新事件」或「操作 -> told: no」（宿主在调用前后各读一次 getEventCount 判断扩展有没有被通知；
//             一次操作产生不止一条事件时写「told: yes (N events) - 最新事件」），记录最多 6 行、最新在最后：
//               Set name            setAttribute("name", #name 的实时值)
//               Set color           setAttribute("color", #color 的实时值)
//               Remove color        removeAttribute("color")（扩展回到默认的青色）
//               Set data-note       setAttribute("data-note", 序号)（与画面无关的属性：扩展照样被通知）
//               Width (CSSOM)       style().setProperty("width", "<160|240>px")（宽度在 240 与 160 之间来回；CSSOM 写入只同步 style 属性，不调扩展的 attributeChanged）
//               Width (style attr)  setAttribute("style", "width: <160|240>px")（同一个宽度状态；整个 style 属性是属性变化，扩展被通知）
//               Toggle class dim    setClassName("dim") / setClassName("")（class 属性是属性变化；.dim 把不透明度降到 0.45）
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <deque>
#include <string>

#include "../../common/demo_runtime.h"
#include "../_find_extensions_dir.h"

namespace {

constexpr const char* kEntryId = "native/extension/03_style_injection";
constexpr size_t kMaxLog = 6;

struct State {
    kui::Document* doc = nullptr;
    kui::ExtensionManager* manager = nullptr;
    std::deque<std::string> log;
    int note = 0;         // data-note 的序号
    int widthPx = 240;    // #target 现在的 CSS 宽度（两个宽度按钮共用）
    bool dim = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

long long intAt(const kui::ExtensionInvokeResult& result, size_t index) {
    return result && index < result.values.size() ? static_cast<long long>(result.values[index].intValue) : 0;
}

long long eventCount() { return intAt(g.manager->invoke(byId("target"), "getEventCount"), 0); }

// 扩展事件环里最新一条：{序号, 种类, 详情}；还没有事件时 ok = false。
struct LastEvent {
    bool ok = false;
    long long seq = 0;
    std::string kind, detail;
};

LastEvent lastEvent() {
    LastEvent out;
    const auto result = g.manager->invoke(byId("target"), "getEvent", {kui::ExtensionValue::integer(0)});
    if (result && result.values.size() == 3) {
        out.ok = true;
        out.seq = static_cast<long long>(result.values[0].intValue);
        out.kind = result.values[1].stringValue;
        out.detail = result.values[2].stringValue;
    }
    return out;
}

void refreshCounters() {
    const auto stats = g.manager->invoke(byId("target"), "getElementStats");   // paints, ticks, attrChanges, frame
    setText("paints", std::to_string(intAt(stats, 0)));
    setText("attrEvents", std::to_string(intAt(stats, 2)));
    const auto last = lastEvent();
    setText("lastEvent", last.ok ? "[" + std::to_string(last.seq) + "] " + last.kind + " " + last.detail : std::string("No attribute event yet."));
}

void logLine(const std::string& line) {
    g.log.push_back(line);
    while (g.log.size() > kMaxLog) g.log.pop_front();
    std::string text;
    for (const auto& entry : g.log) text += (text.empty() ? "" : "\n") + entry;
    setText("log", text);
}

// 做一件事，记下扩展有没有被通知。
template <typename Fn>
void perform(const std::string& label, Fn change) {
    const long long before = eventCount();
    change();
    const long long events = eventCount() - before;
    std::string line = label + " -> ";
    if (events > 0) {
        line += "told: yes";
        if (events > 1) line += " (" + std::to_string(events) + " events)";
        line += " - " + lastEvent().detail;
    } else {
        line += "told: no";
    }
    logLine(line);
    refreshCounters();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Style & Attribute Invalidation",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    doc->initExtensions(kui_examples_internal::findExtensionsDir("kui_ext_hello"));
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.manager = doc->extensionManager();
    g.manager->invoke(byId("target"), "resetStats");   // 页面解析时的连接 / 属性事件不算
    refreshCounters();

    byId("setName")->addEventListener("click", [](kui::Event&) {
        const std::string name = kui::examples::controlValue(byId("name"));
        perform("setAttribute(\"name\", \"" + name + "\")", [&] { byId("target")->setAttribute("name", name); });
    });
    byId("setColor")->addEventListener("click", [](kui::Event&) {
        const std::string color = kui::examples::controlValue(byId("color"));
        perform("setAttribute(\"color\", \"" + color + "\")", [&] { byId("target")->setAttribute("color", color); });
    });
    byId("removeColor")->addEventListener("click", [](kui::Event&) {
        perform("removeAttribute(\"color\")", [] { byId("target")->removeAttribute("color"); });
    });
    byId("setNote")->addEventListener("click", [](kui::Event&) {
        const std::string value = std::to_string(++g.note);
        perform("setAttribute(\"data-note\", \"" + value + "\")", [&] { byId("target")->setAttribute("data-note", value); });
    });
    byId("cssWidth")->addEventListener("click", [](kui::Event&) {
        g.widthPx = g.widthPx == 240 ? 160 : 240;
        const std::string value = std::to_string(g.widthPx) + "px";
        perform("style.setProperty(\"width\", \"" + value + "\")", [&] { byId("target")->style()->setProperty("width", value); });
    });
    byId("attrStyle")->addEventListener("click", [](kui::Event&) {
        g.widthPx = g.widthPx == 240 ? 160 : 240;
        const std::string value = "width: " + std::to_string(g.widthPx) + "px";
        perform("setAttribute(\"style\", \"" + value + "\")", [&] { byId("target")->setAttribute("style", value); });
    });
    byId("toggleClass")->addEventListener("click", [](kui::Event&) {
        g.dim = !g.dim;
        const std::string value = g.dim ? "dim" : "";
        perform("setClassName(\"" + value + "\")", [&] { byId("target")->setClassName(value); });
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    kui::Platform::setInterval([]() { refreshCounters(); }, 250);
    return kui::Platform::run();
}

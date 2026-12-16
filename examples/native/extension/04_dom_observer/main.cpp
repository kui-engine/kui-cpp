// DOM 生命周期：扩展元素挂进文档树就是 connected、摘下来就是 disconnected，挪动 = 先摘后挂，整棵子树一起摘每个元素各一次，display: none 不摘。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   探针    Box A 里 #p1（name P1，blue）#p2（P2，green），Box B 里 #p3（P3，orange）；新探针 id 依次 p4、p5…，name「P<序号>」，color 按序号取 teal / blue / green / orange / red / purple / slate 轮流（序号 % 7）。
//   操作    九个按钮各做一种 DOM 操作，并在 #log 写「操作 -> saw: 扩展看到的」：宿主在操作前后各读一次扩展的事件环（getEventCount / getEvent），把这一步新增的事件按种类数个数，
//           按 attribute、disconnected、connected 的顺序写成「attribute x3 · connected x1」（没有事件写 nothing）。记录最多 5 行、最新在最后：
//             Append to A        新探针 appendChild 到 A（先设 id / name / color 三个属性再挂上：attribute x3 · connected x1）
//             Remove from A      A 里最后一个探针 removeChild（A 空了写「removeChild -> Box A is empty」）
//             Move A -> B        A 里第一个探针摘下再挂到 B 的末尾（disconnected x1 · connected x1）
//             Replace in B       B 里第一个探针被新探针 replaceChild 换掉（B 空了写「replaceChild -> Box B is empty」）
//             Clone into B       A 里第一个探针（A 空就取 B 里第一个）cloneNode(true)，换新 id 再 appendChild 到 B（没有可复制的写「cloneNode -> nothing to clone」）
//             Reset A (HTML)     A.setInnerHTML(两个新探针的标记)：旧探针各 disconnected，新探针解析 + connected
//             Rename first       A 里第一个探针（A 空就取 B 里第一个）setAttribute("name", "R<次数>")：attribute x1（没有探针写「setAttribute -> no probe」）
//             Hide A / Show A    A 的 class 在 box 与 box hidden 之间切换（display: none 不摘：nothing），按钮文字随之换成 Show A / Hide A
//             Detach A / Attach A 整个 Box A 那一行（标签 + 盒子）从容器里 removeChild（里面每个探针各一次 disconnected），再 insertBefore 回 Box B 那一行前（各一次 connected），按钮文字换 Attach A / Detach A
//           Box A 被摘下来（Detach A）期间，碰 Box A 的操作（Append / Remove / Move / Reset / Hide）只写一行「<操作> -> Box A is detached」。
//   右边    Connected / Disconnected = 扩展累计数（启动时 resetStats 清零）；In the DOM = 文档里 <kui-hello> 探针个数（querySelectorAll，不含页面里调扩展用的隐藏 #handle）；
//           Live = 扩展自己数的在场个数（getStats 第 3 个结果减掉 #handle），应当永远相等；#events 是事件环最新 8 条（新的在上）：「[序号] 种类 详情」。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "../../common/demo_runtime.h"
#include "../_find_extensions_dir.h"

namespace {

constexpr const char* kEntryId = "native/extension/04_dom_observer";
constexpr const char* kTag = "kui-hello";
constexpr const char* kPalette[7] = {"teal", "blue", "green", "orange", "red", "purple", "slate"};
constexpr size_t kMaxLog = 5;
constexpr int kShownEvents = 8;

// removeChild 的返回值在原生 API 里是 RefPtr<Node>、在 Wrapper 里是 RefPtr<Element>：用 decltype 取同一个类型。
using Detached = decltype(std::declval<kui::Element*>()->removeChild(std::declval<kui::Element*>()));

struct State {
    kui::Document* doc = nullptr;
    kui::ExtensionManager* manager = nullptr;
    std::deque<std::string> log;
    int nextId = 4;     // 下一个探针的序号（页面里已有 p1～p3）
    int renames = 0;
    bool hidden = false;
    bool detached = false;
    Detached rowA;      // Detach A 摘下来的整行（标签 + Box A）
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// querySelectorAll 的返回值在原生 API 里是 RefPtr<NodeList>，在 Wrapper 里是 vector<RefPtr<Element>>：统一成元素指针（只在元素还在文档里时有效）。
std::vector<kui::Element*> matches(const kui::Element* scope, const std::string& selector) {
    std::vector<kui::Element*> out;
    auto list = scope->querySelectorAll(selector);
#ifdef KUI_CPP_WRAPPER
    for (const auto& element : list) out.push_back(element.get());
#else
    for (const auto& node : *list) {
        if (node->isElement()) out.push_back(static_cast<kui::Element*>(node.get()));
    }
#endif
    return out;
}

std::vector<kui::Element*> probesIn(const char* boxId) {
    auto* box = byId(boxId);   // Box A 被摘下来（Detach A）时不在文档里，取不到
    return box ? matches(box, kTag) : std::vector<kui::Element*>();
}

long long intAt(const kui::ExtensionInvokeResult& result, size_t index) {
    return result && index < result.values.size() ? static_cast<long long>(result.values[index].intValue) : 0;
}

long long eventTotal() { return intAt(g.manager->invoke(byId("handle"), "getEventCount"), 0); }

struct Event {
    long long seq = 0;
    std::string kind, detail;
};

// 事件环里第 index 新的一条（0 = 最新）；越界返回空。
bool eventAt(long long index, Event& out) {
    const auto result = g.manager->invoke(byId("handle"), "getEvent", {kui::ExtensionValue::integer(index)});
    if (!result || result.values.size() != 3) return false;
    out.seq = static_cast<long long>(result.values[0].intValue);
    out.kind = result.values[1].stringValue;
    out.detail = result.values[2].stringValue;
    return true;
}

std::string summarize(long long newEvents) {
    long long attribute = 0, disconnected = 0, connected = 0;
    for (long long i = 0; i < newEvents; ++i) {
        Event event;
        if (!eventAt(i, event)) break;
        if (event.kind == "attribute") ++attribute;
        else if (event.kind == "disconnected") ++disconnected;
        else if (event.kind == "connected") ++connected;
    }
    std::string out;
    auto add = [&out](const char* kind, long long count) {
        if (count > 0) out += (out.empty() ? "" : " · ") + std::string(kind) + " x" + std::to_string(count);
    };
    add("attribute", attribute);
    add("disconnected", disconnected);
    add("connected", connected);
    return out.empty() ? std::string("nothing") : out;
}

void refresh() {
    const auto stats = g.manager->invoke(byId("handle"), "getStats");   // connected, disconnected, live, attrChanges, paints, ticks
    setText("connected", std::to_string(intAt(stats, 0)));
    setText("disconnected", std::to_string(intAt(stats, 1)));
    setText("inDom", std::to_string(matches(g.doc->documentElement(), "kui-hello:not(#handle)").size()));
    setText("live", std::to_string(intAt(stats, 2) - 1));   // 减掉隐藏的 #handle
    std::string events;
    for (int i = 0; i < kShownEvents; ++i) {
        Event event;
        if (!eventAt(i, event)) break;
        events += (events.empty() ? "" : "\n") + std::string("[") + std::to_string(event.seq) + "] " + event.kind + " " + event.detail;
    }
    setText("events", events);
}

void logLine(const std::string& line);

// Box A 被摘下来时，碰它的操作只写一行说明。
bool boxADetached(const char* what) {
    if (!g.detached) return false;
    logLine(std::string(what) + " -> Box A is detached");
    return true;
}

void logLine(const std::string& line) {
    g.log.push_back(line);
    while (g.log.size() > kMaxLog) g.log.pop_front();
    std::string text;
    for (const auto& entry : g.log) text += (text.empty() ? "" : "\n") + entry;
    setText("log", text);
    refresh();
}

// 做一件事，把这一步扩展看到的写进记录。
template <typename Fn>
void perform(const std::string& label, Fn change) {
    const long long before = eventTotal();
    change();
    logLine(label + " -> saw: " + summarize(eventTotal() - before));
}

kui::RefPtr<kui::Element> makeProbe(int number) {
    auto probe = g.doc->createElement(kTag);
    probe->setAttribute("id", "p" + std::to_string(number));
    probe->setAttribute("name", "P" + std::to_string(number));
    probe->setAttribute("color", kPalette[number % 7]);
    return probe;
}

std::string probeMarkup(int number) {
    return "<kui-hello id=\"p" + std::to_string(number) + "\" name=\"P" + std::to_string(number) + "\" color=\"" + kPalette[number % 7] + "\"></kui-hello>";
}

kui::Element* firstProbe() {
    auto inA = probesIn("boxA");
    if (!inA.empty()) return inA.front();
    auto inB = probesIn("boxB");
    return inB.empty() ? nullptr : inB.front();
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — DOM Lifecycle",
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
    g.manager->invoke(byId("handle"), "resetStats");   // 页面解析时的连接 / 属性事件不算
    refresh();

    byId("append")->addEventListener("click", [](kui::Event&) {
        if (boxADetached("appendChild")) return;
        const int number = g.nextId++;
        perform("appendChild(#p" + std::to_string(number) + ")", [&] { byId("boxA")->appendChild(makeProbe(number)); });
    });
    byId("removeLast")->addEventListener("click", [](kui::Event&) {
        if (boxADetached("removeChild")) return;
        auto probes = probesIn("boxA");
        if (probes.empty()) {
            logLine("removeChild -> Box A is empty");
            return;
        }
        auto* last = probes.back();
        perform("removeChild(#" + last->id() + ")", [&] { byId("boxA")->removeChild(last); });
    });
    byId("move")->addEventListener("click", [](kui::Event&) {
        if (boxADetached("move")) return;
        auto probes = probesIn("boxA");
        if (probes.empty()) {
            logLine("move -> Box A is empty");
            return;
        }
        auto* first = probes.front();
        perform("move #" + first->id() + " A -> B", [&] {
            auto taken = byId("boxA")->removeChild(first);
            byId("boxB")->appendChild(taken);
        });
    });
    byId("replace")->addEventListener("click", [](kui::Event&) {
        auto probes = probesIn("boxB");
        if (probes.empty()) {
            logLine("replaceChild -> Box B is empty");
            return;
        }
        auto* old = probes.front();
        const int number = g.nextId++;
        perform("replaceChild(#" + old->id() + " -> #p" + std::to_string(number) + ")", [&] { byId("boxB")->replaceChild(makeProbe(number), old); });
    });
    byId("clone")->addEventListener("click", [](kui::Event&) {
        auto* source = firstProbe();
        if (!source) {
            logLine("cloneNode -> nothing to clone");
            return;
        }
        const int number = g.nextId++;
        perform("cloneNode(#" + source->id() + ") into B", [&] {
            auto copy = source->cloneNode(true);   // 原生返回 RefPtr<Node>，Wrapper 返回 RefPtr<Element>
            auto* element = dynamic_cast<kui::Element*>(copy.get());
            if (!element) return;
            element->setAttribute("id", "p" + std::to_string(number));   // 复制来的 id 与原件重名，先换掉再挂上
            byId("boxB")->appendChild(copy);
        });
    });
    byId("reset")->addEventListener("click", [](kui::Event&) {
        if (boxADetached("innerHTML")) return;
        const int first = g.nextId++;
        const int second = g.nextId++;
        perform("A.innerHTML = #p" + std::to_string(first) + ", #p" + std::to_string(second),
                [&] { byId("boxA")->setInnerHTML(probeMarkup(first) + probeMarkup(second)); });
    });
    byId("rename")->addEventListener("click", [](kui::Event&) {
        auto* probe = firstProbe();
        if (!probe) {
            logLine("setAttribute -> no probe");
            return;
        }
        const std::string name = "R" + std::to_string(++g.renames);
        perform("setAttribute(\"name\", \"" + name + "\") on #" + probe->id(), [&] { probe->setAttribute("name", name); });
    });
    byId("hide")->addEventListener("click", [](kui::Event&) {
        if (boxADetached("display")) return;
        g.hidden = !g.hidden;
        perform(std::string("Box A display: ") + (g.hidden ? "none" : "block"), [] { byId("boxA")->setClassName(g.hidden ? "box hidden" : "box"); });
        setText("hide", g.hidden ? "Show A" : "Hide A");
    });
    byId("detach")->addEventListener("click", [](kui::Event&) {
        if (!g.detached) {
            perform("removeChild(Box A)", [] { g.rowA = byId("boxes")->removeChild(byId("rowA")); });
        } else {
            perform("insertBefore(Box A)", [] {
                byId("boxes")->insertBefore(g.rowA, byId("rowB"));
                g.rowA = Detached();
            });
        }
        g.detached = !g.detached;
        setText("detach", g.detached ? "Attach A" : "Detach A");
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

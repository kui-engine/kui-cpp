// 装载一个扩展并用它：宿主先 initExtensions(kui_ext_hello 所在目录)，再加载页面——这样解析器认得 <kui-hello>，页面里的横幅就是扩展的 onPaint 画的。
// 页面是同目录的 page.html（各语言共用），本文件只管宿主逻辑：
//   状态     装上了就显示 Loaded（绿）、插件名与版本（getVersion 的前三个结果与名字）、标签名（getVersion 的最后一个结果）、装了几个扩展（ExtensionManager::count）；
//            没装上（kui_ext_hello 不在可执行文件旁）显示 Not loaded（红）并禁用两个按钮。
//   Greet    读 #name 的实时值（用户键入的，不是 value 属性）：为空写「Type a name first.」；否则调扩展的 greet(name)，结果写进 #greeting
//            （失败写「invoke(greet) failed: <错误>」），并把横幅的 name 属性改成这个名字（属性变化 → 扩展重画）。
//   计数     每 250 ms 读一次：Frames = 扩展自己数的 tick（getFrameCount 方法），Ticks / Paints = 宿主替它量的回调次数（ExtensionManager::getPerfStats）。
//            扩展的 onNeedsTick 只在前 300 帧要 tick，之后计数不再涨。
//   Reset    宿主侧 resetPerfStats() + 扩展侧 resetStats()，两边都从 0 重新计。
//   Calls    下面的记录区：每次调扩展方法写一行（最多留 8 行，最新在最后）：getVersion() -> 版本, 插件名, 标签名（装载时）、greet("名字") -> "结果"、resetStats() -> ok。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

#include <deque>
#include <string>

#include "../../common/demo_runtime.h"
#include "../_find_extensions_dir.h"

namespace {

constexpr const char* kEntryId = "native/extension/01_hello_extension";
constexpr const char* kTag = "kui-hello";

constexpr size_t kMaxCalls = 8;

struct State {
    kui::Document* doc = nullptr;
    kui::ExtensionManager* manager = nullptr;
    std::deque<std::string> calls;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

void logCall(const std::string& line) {
    g.calls.push_back(line);
    while (g.calls.size() > kMaxCalls) g.calls.pop_front();
    std::string text;
    for (const auto& entry : g.calls) text += (text.empty() ? "" : "\n") + entry;
    setText("calls", text);
}

// 方法返回的第 index 个结果取整数 / 字符串；调用失败或类型不对给默认值。
long long intResult(const kui::ExtensionInvokeResult& result, size_t index) {
    return result && index < result.values.size() ? static_cast<long long>(result.values[index].intValue) : -1;
}

std::string stringResult(const kui::ExtensionInvokeResult& result, size_t index) {
    return result && index < result.values.size() ? result.values[index].stringValue : std::string();
}

void refreshCounters() {
    auto* hello = byId("hello");
    if (!hello || !g.manager) return;
    const auto frames = g.manager->invoke(hello, "getFrameCount");
    const auto perf = g.manager->getPerfStats(kTag);
    setText("frames", std::to_string(intResult(frames, 0)));
    setText("ticks", std::to_string(perf.tickCount));
    setText("paints", std::to_string(perf.paintCount));
}

}  // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Hello Extension",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    // 扩展先装、页面后载：解析 <kui-hello> 时注册表里已经有它的定义。
    doc->initExtensions(kui_examples_internal::findExtensionsDir("kui_ext_hello"));
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.manager = doc->extensionManager();

    const bool loaded = g.manager && g.manager->isExtensionLoaded(kTag);
    auto* hello = byId("hello");
    if (!loaded || !hello) {
        byId("status")->setClassName("kx-tag kx-tag-danger");
        setText("status", "Not loaded");
        setText("note", "kui_ext_hello was not found next to the executable, so <kui-hello> stays an ordinary unknown element.");
        byId("greet")->setAttribute("disabled", "");
        byId("reset")->setAttribute("disabled", "");
    } else {
        byId("status")->setClassName("kx-tag kx-tag-success");
        setText("status", "Loaded");
        const auto version = g.manager->invoke(hello, "getVersion");
        const std::string versionText = std::to_string(intResult(version, 0)) + "." + std::to_string(intResult(version, 1)) + "." +
                                        std::to_string(intResult(version, 2));
        setText("plugin", stringResult(version, 3) + " " + versionText);
        logCall("getVersion() -> " + versionText + ", " + stringResult(version, 3) + ", " + stringResult(version, 4));
        setText("element", "<" + stringResult(version, 4) + ">");
        const size_t count = g.manager->count();
        setText("loadedCount", count == 1 ? std::string("1 extension") : std::to_string(count) + " extensions");
        refreshCounters();

        byId("greet")->addEventListener("click", [](kui::Event&) {
            auto* banner = byId("hello");
            const std::string name = kui::examples::controlValue(byId("name"));   // 实时值：用户键入的
            if (name.empty()) {
                setText("greeting", "Type a name first.");
                return;
            }
            const auto result = g.manager->invoke(banner, "greet", {kui::ExtensionValue::string(name)});
            const bool ok = result && !result.values.empty();
            setText("greeting", ok ? result.values[0].stringValue : "invoke(greet) failed: " + result.error);
            logCall("greet(\"" + name + "\") -> " + (ok ? "\"" + result.values[0].stringValue + "\"" : "failed: " + result.error));
            banner->setAttribute("name", name);   // 属性变化：扩展收到 attributeChanged，请求重画
            refreshCounters();
        });

        byId("reset")->addEventListener("click", [](kui::Event&) {
            g.manager->resetPerfStats();                    // 宿主侧的回调计数
            g.manager->invoke(byId("hello"), "resetStats");   // 扩展侧的计数（帧数、生命周期、事件环）
            logCall("resetStats() -> ok");
            refreshCounters();
        });

        kui::Platform::setInterval([]() { refreshCounters(); }, 250);
    }

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

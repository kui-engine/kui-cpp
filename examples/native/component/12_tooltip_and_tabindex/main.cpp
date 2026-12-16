// 引擎自带的两个能力：title 提示与 tabindex 顺序。① 任何带 title 属性的元素悬停一会儿后，引擎自己弹出原生提示（没有 title 就沿祖先找；页面里的一组按钮、
// 一个只在父容器上有 title 的按钮、一个自己的 title 盖过父容器的按钮演示这些），宿主不写一行；本文件只让右边的 Set A / Set B / Remove 三个按钮改 / 去掉 #dyn 的 title 属性，
// 并把它读回来（getAttribute / hasAttribute）。② tabindex 决定 Tab / Shift+Tab 的顺序：正数从小到大先走（卡片 A=1、B=2、C=3），再走 0 与默认可聚焦的元素（主题按钮、卡片 D、
// 右边的按钮）按文档顺序，-1（卡片 E）不参与 Tab、但点一下可以聚焦；:focus 画焦点环是页面样式。宿主在每张卡片上监听 focus / blur（不冒泡，所以逐个挂），
// 在根元素上监听 keydown 的 Tab（引擎随后才做焦点移动，所以日志里 [keydown] 一行总排在 [blur] / [focus] 之前），把它们记成日志（最新在上、保留 6 行），Focused 读回当前聚焦的卡片。
// （自己用 DOM + CSS 搭提示组件是 component/04 的内容；锚定 API 是 component/11 的内容。）
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/component/12_tooltip_and_tabindex";
constexpr std::size_t kLogLines = 6;
const char* const kCards[] = {"cardA", "cardB", "cardC", "cardD", "cardE"};

struct State {
    kui::Document* doc = nullptr;
    std::vector<std::string> lines;   // 最新在前
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

void logLine(const std::string& line) {
    g.lines.insert(g.lines.begin(), line);
    if (g.lines.size() > kLogLines) g.lines.pop_back();
    std::string text;
    for (std::size_t i = 0; i < g.lines.size(); ++i) text += (i ? "\n" : "") + g.lines[i];
    setText("log", text);
}

// #dyn 的 title 属性读回：有就是它的文字，没有写 (none)。
void showTitle() {
    auto* dyn = byId("dyn");
    setText("titleNow", dyn->hasAttribute("title") ? std::string(dyn->getAttribute("title")) : std::string("(none)"));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Tooltip and Tabindex",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;

    // 元素级 focus / blur 不冒泡：每张卡片各挂一个。
    for (const char* id : kCards) {
        auto* card = byId(id);
        const std::string name = card->getAttribute("data-name");
        card->addEventListener("focus", [name](kui::Event&) {
            logLine("[focus] " + name);
            setText("focused", name);
        });
        card->addEventListener("blur", [name](kui::Event&) {
            logLine("[blur]  " + name);
            setText("focused", "-");
        });
    }

    // Tab 的 keydown 先派给页面（冒泡到根），随后引擎才按 tabindex 顺序移动焦点。
    doc->documentElement()->addEventListener("keydown", [](kui::Event& e) {
        auto& key = static_cast<kui::KeyboardEvent&>(e);
        if (key.key() != "Tab") return;
        logLine(key.shiftKey() ? "[keydown] Shift+Tab -> focus moves back" : "[keydown] Tab -> focus advances");
    });

    byId("titleA")->addEventListener("click", [](kui::Event&) {
        byId("dyn")->setAttribute("title", "First tooltip text");
        showTitle();
    });
    byId("titleB")->addEventListener("click", [](kui::Event&) {
        byId("dyn")->setAttribute("title", "Second tooltip text");
        showTitle();
    });
    byId("titleOff")->addEventListener("click", [](kui::Event&) {
        byId("dyn")->removeAttribute("title");
        showTitle();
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

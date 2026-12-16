// class 操作：#panel 的外观完全由它身上的 class 决定（expanded / highlight / danger / dim，样式在 page.html 里）。右边四个按钮各用
// toggleClass 切换一个 class；Add all / Remove all 用 addClass / removeClass 一次处理四个；Replace 用 setClassName 整个换掉 class 属性
// （"panel highlight dim"）；Reset 用 setClassName 回到只有 "panel"。每次改动后宿主把面板的 className、四个 class 各自的 hasClass 结果、
// 计算出来的左边框颜色读回页面，按钮上的 on / off 与 chip 高亮也跟着读回的结果走。highlight 和 danger 同时在时红色赢（样式表里 danger 写在后面），
// 读回的颜色能看出来。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/advanced/03_class_toggling";
constexpr std::size_t kLogLines = 3;

struct Chip {
    const char* cls;
    const char* id;
};
constexpr Chip kChips[] = {
    {"expanded", "toggleExpanded"},
    {"highlight", "toggleHighlight"},
    {"danger", "toggleDanger"},
    {"dim", "toggleDim"},
};

struct State {
    kui::Document* doc = nullptr;
    int seq = 1;                   // 日志行的序号（#1 start）
    std::vector<std::string> log;
};

State g;

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// 日志最新的在最上面，只留最近 kLogLines 行。
void pushLog(const std::string& reason) {
    g.log.insert(g.log.begin(), "#" + std::to_string(++g.seq) + " " + reason);
    if (g.log.size() > kLogLines) g.log.pop_back();
    std::string joined;
    for (std::size_t i = 0; i < g.log.size(); ++i) joined += (i ? "\n" : "") + g.log[i];
    setText("log", joined);
}

kui::Element* panel() { return g.doc->getElementById("panel"); }

// 把面板现在的 class 状态读回页面：className、hasClass、计算出来的左边框颜色，以及每个按钮的 on / off。
void refresh() {
    auto* element = panel();
    setText("classes", element->className());
    std::string contains;
    for (const auto& chip : kChips) {
        const bool on = element->hasClass(chip.cls);
        contains += std::string(contains.empty() ? "" : " ") + chip.cls + (on ? "=1" : "=0");
        auto* button = g.doc->getElementById(chip.id);
        if (on) button->addClass("on");
        else button->removeClass("on");
        if (auto* state = button->querySelector(".state")) state->setTextContent(on ? "on" : "off");
    }
    setText("contains", contains);
    setText("computed", element->computedStylePropertyValue("border-left-color"));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Class Toggling",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.log.push_back("#1 start");
    refresh();

    for (const auto& chip : kChips) {
        const std::string cls = chip.cls;
        doc->getElementById(chip.id)->addEventListener("click", [cls](kui::Event&) {
            panel()->toggleClass(cls);
            refresh();
            pushLog("toggle " + cls + " -> " + (panel()->hasClass(cls) ? "on" : "off"));
        });
    }

    doc->getElementById("addAllBtn")->addEventListener("click", [](kui::Event&) {
        for (const auto& chip : kChips) panel()->addClass(chip.cls);
        refresh();
        pushLog("addClass x4");
    });
    doc->getElementById("removeAllBtn")->addEventListener("click", [](kui::Event&) {
        for (const auto& chip : kChips) panel()->removeClass(chip.cls);
        refresh();
        pushLog("removeClass x4");
    });
    doc->getElementById("replaceBtn")->addEventListener("click", [](kui::Event&) {
        panel()->setClassName("panel highlight dim");
        refresh();
        pushLog("replace -> highlight dim");
    });
    doc->getElementById("resetBtn")->addEventListener("click", [](kui::Event&) {
        panel()->setClassName("panel");
        refresh();
        pushLog("reset -> panel");
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

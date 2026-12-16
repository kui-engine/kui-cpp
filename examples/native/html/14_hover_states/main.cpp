// 悬停状态：六张卡片（可用 Tab 聚焦）与五个按钮（四种变体加一个禁用的）演示 :hover（背景、边框、上浮、阴影、颜色）、:focus-visible 焦点环、:disabled 不响应悬停，
// 过渡时长（自定义属性 --dur）由下拉改。宿主在每个可交互元素上听 mouseenter / mouseleave / focus / blur，把「现在悬停在谁身上、焦点在谁身上、
// 进入与离开各发生了几次」写进右边的「Pointer log」；Reset counters 把两个计数清零。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/14_hover_states";

struct Item {
    const char* id;
    const char* name;
};

// 禁用的按钮（bDisabled）不挂监听：禁用的表单控件在浏览器里也不收鼠标事件。
const Item kItems[] = {
    {"c1", "Analytics"}, {"c2", "Settings"}, {"c3", "Users"}, {"c4", "Storage"}, {"c5", "Security"}, {"c6", "Billing"},
    {"bPrimary", "Primary"}, {"bDanger", "Danger"}, {"bOutline", "Outline"}, {"bGhost", "Ghost"},
};

struct State {
    kui::Document* doc = nullptr;
    std::string hovering = "none";
    std::string focused = "none";
    int entered = 0;
    int left = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

void refresh() {
    setText("vHover", g.hovering);
    setText("vFocus", g.focused);
    setText("vEntered", std::to_string(g.entered));
    setText("vLeft", std::to_string(g.left));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Hover States",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    refresh();

    for (const Item& item : kItems) {
        auto* element = byId(item.id);
        element->addEventListener("mouseenter", [item](kui::Event&) {
            ++g.entered;
            g.hovering = item.name;
            refresh();
        });
        element->addEventListener("mouseleave", [item](kui::Event&) {
            ++g.left;
            if (g.hovering == item.name) g.hovering = "none";
            refresh();
        });
        element->addEventListener("focus", [item](kui::Event&) {
            g.focused = item.name;
            refresh();
        });
        element->addEventListener("blur", [item](kui::Event&) {
            if (g.focused == item.name) g.focused = "none";
            refresh();
        });
    }

    // 过渡时长：写在包着卡片与按钮的 #board 上（自定义属性 --dur），卡片与按钮的 transition-duration 都是 var(--dur)。
    byId("dur")->addEventListener("change", [](kui::Event&) { byId("board")->style()->setProperty("--dur", kui::examples::controlValue(byId("dur"))); });
    byId("resetBtn")->addEventListener("click", [](kui::Event&) {
        g.entered = 0;
        g.left = 0;
        refresh();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 与页面里的 --hv-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

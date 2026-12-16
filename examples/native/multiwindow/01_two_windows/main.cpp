// 两个独立窗口：同一个进程里建两个 Window，每个窗口有自己的文档、样式、状态——页面是同一张 page.html，宿主在每个窗口里各载入一份、各自设 data-role（primary / secondary）。
// 每个窗口自己的计数器与主题互不影响；页面读回「这个窗口」的标题 / 尺寸 / 位置 / 焦点（窗口自己的 resize / move / focus / blur 事件到来时重读）；
// 「Windows open」是两个窗口共同的事实：任何一个窗口关闭（关闭按钮调 requestClose，系统的关闭请求同一条路），另一个窗口的数字立刻变；
// 「Focus the other window」调另一个窗口的 Window::focus()。最后一个窗口关闭时进程结束（Windows 上最后一个窗口销毁就结束消息循环）。
// 多窗口的 DevTools 约定：第 N 个窗口（创建顺序）在 KUI_EXAMPLE_DEVTOOLS_PORT + N - 1 上，验证脚本的 in_window 步骤按这个端口连。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/multiwindow/01_two_windows";
constexpr int kPaneCount = 2;

struct Pane {
    kui::Window* window = nullptr;
    kui::Document* doc = nullptr;
    const char* role = "";
    int count = 0;       // 这个窗口自己的计数
    bool open = true;    // 窗口还没关闭
};
Pane g_panes[kPaneCount];

kui::Element* byId(Pane& pane, const char* id) { return pane.doc->getElementById(id); }

void setText(Pane& pane, const char* id, const std::string& text) {
    if (auto* element = byId(pane, id)) element->setTextContent(text);
}

// 这个窗口自己的标题 / 尺寸 / 位置 / 焦点（resize、move、focus、blur 时重读）。
void readWindow(Pane& pane) {
    if (!pane.open) return;
    setText(pane, "titleText", pane.window->title());
    setText(pane, "sizeText", std::to_string(pane.window->width()) + " × " + std::to_string(pane.window->height()));
    const auto position = pane.window->position();
    setText(pane, "posText", std::to_string(static_cast<int>(position.x)) + ", " + std::to_string(static_cast<int>(position.y)));
    setText(pane, "focusText", pane.window->hasFocus() ? "Active" : "Inactive");
}

// 两个窗口共同的事实：还开着几个窗口；对方已经关了就把「Focus the other window」灰掉。
void refreshOpen() {
    int open = 0;
    for (const auto& pane : g_panes) open += pane.open ? 1 : 0;
    for (int i = 0; i < kPaneCount; ++i) {
        Pane& pane = g_panes[i];
        if (!pane.open) continue;
        setText(pane, "openCount", std::to_string(open));
        auto* button = byId(pane, "focusOther");
        if (g_panes[1 - i].open) button->removeAttribute("disabled");
        else button->setAttribute("disabled", "");
        if (!g_panes[1 - i].open) setText(pane, "hint", "The other window was closed. This one keeps running on its own.");
    }
}

} // namespace

int main() {
    kui::Platform::init();

    const auto monitor = kui::Platform::primaryMonitor();
    const int top = static_cast<int>(monitor.workArea.y) + 60;
    const int left = static_cast<int>(monitor.workArea.x) + 60;

    kui::WindowConfig first;
    first.title  = "KUI — Primary";
    first.width  = 560;
    first.height = 480;
    auto w1 = kui::Window::create(first);
    kui::WindowConfig second;
    second.title  = "KUI — Secondary";
    second.width  = 480;
    second.height = 480;
    auto w2 = kui::Window::create(second);
    w1->setPosition(left, top);
    w2->setPosition(left + 560 + 24, top);
    kui::examples::TestHooks hooks1(*w1, 1);
    kui::examples::TestHooks hooks2(*w2, 2);

    kui::Window* windows[kPaneCount] = {w1.get(), w2.get()};
    const char* roles[kPaneCount] = {"primary", "secondary"};
    for (int i = 0; i < kPaneCount; ++i) {
        Pane& pane = g_panes[i];
        pane.window = windows[i];
        pane.doc = windows[i]->document();
        pane.role = roles[i];
        if (!kui::examples::loadExamplePage(*pane.doc, kEntryId)) return 2;
        pane.doc->documentElement()->setAttribute("data-role", pane.role);
        setText(pane, "who", i == 0 ? "Primary Window" : "Secondary Window");
        setText(pane, "slot", i == 0 ? "Window 1 of 2" : "Window 2 of 2");
    }
    hooks1.start();
    hooks2.start();

    for (int i = 0; i < kPaneCount; ++i) {
        Pane& pane = g_panes[i];
        readWindow(pane);
        for (const char* name : {"resize", "move", "focus", "blur"}) {
            pane.window->addEventListener(name, [i](kui::Event&) { readWindow(g_panes[i]); });
        }
        // 窗口关闭（关闭按钮、系统的关闭请求都走 close 事件；这里没人否决）：记下来，另一个窗口的数字跟着变。
        pane.window->addEventListener("close", [i](kui::Event&) {
            g_panes[i].open = false;
            refreshOpen();
        });

        byId(pane, "incBtn")->addEventListener("click", [i](kui::Event&) {
            Pane& p = g_panes[i];
            setText(p, "count", std::to_string(++p.count));
        });
        byId(pane, "zeroBtn")->addEventListener("click", [i](kui::Event&) {
            Pane& p = g_panes[i];
            p.count = 0;
            setText(p, "count", "0");
        });
        byId(pane, "focusOther")->addEventListener("click", [i](kui::Event&) {
            Pane& other = g_panes[1 - i];
            if (!other.open) return;
            other.window->focus();
            setText(g_panes[i], "hint", "Asked the other window to take the focus.");
        });
        byId(pane, "closeBtn")->addEventListener("click", [i](kui::Event&) { g_panes[i].window->requestClose(); });

        // 每个窗口的主题只改自己文档根元素上的 data-theme，另一个窗口不受影响。
        byId(pane, "themeBtn")->addEventListener("click", [i](kui::Event&) {
            Pane& p = g_panes[i];
            auto* root = p.doc->documentElement();
            const bool dark = root->getAttribute("data-theme") != "light";
            root->setAttribute("data-theme", dark ? "light" : "dark");
            setText(p, "themeBtn", dark ? "Dark theme" : "Light theme");
        });
    }
    refreshOpen();

    return kui::Platform::run();
}

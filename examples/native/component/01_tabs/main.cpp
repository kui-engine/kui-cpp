// 标签页组件：role=tablist / tab / tabpanel 与 aria-selected / aria-controls / aria-labelledby，roving tabindex（整组只有一个标签在
// Tab 顺序里）。点标签选中它；方向键 Left / Right 循环移动、Home / End 跳两端，跳过 aria-disabled 的标签（Pricing）。两种激活模式：
// 自动（默认）方向键移到哪就选中哪；手动（勾 Manual activation）方向键只移焦点，回车 / 空格才选中。右边的 State 读回当前选中的标签、
// 焦点所在的标签（focusin / focusout）、Tab 停靠点（读 DOM 里 tabindex=0 的那个）和激活模式。面板用 hidden 切换。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/component/01_tabs";
constexpr int kTabCount = 5;
const char* const kNames[kTabCount] = {"Overview", "Features", "Specs", "Reviews", "Pricing"};
constexpr int kDisabled = 4;   // Pricing

struct State {
    kui::Document* doc = nullptr;
    int selected = 0;          // 当前选中的标签
    int stop = 0;              // Tab 停靠点（tabindex=0 的那个）：方向键移动它，选中不一定跟着走
};

State g;

kui::Element* byId(const std::string& id) { return g.doc->getElementById(id.c_str()); }
kui::Element* tabAt(int i) { return byId("tab" + std::to_string(i)); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

bool isManual() { return kui::examples::controlChecked(byId("manual")); }

// 标签是否可用：Pricing 带 aria-disabled，不能选中、方向键跳过它。
bool enabled(int i) { return tabAt(i)->getAttribute("aria-disabled") != "true"; }

void showState() {
    setText("selected", kNames[g.selected]);
    setText("stop", kNames[g.stop]);
    setText("mode", isManual() ? "Manual" : "Automatic");
}

// 选中第 i 个标签：aria-selected 与面板的 hidden 一起换。
void selectTab(int i) {
    if (!enabled(i)) return;
    g.selected = i;
    for (int k = 0; k < kTabCount; ++k) {
        tabAt(k)->setAttribute("aria-selected", k == i ? "true" : "false");
        auto* panel = byId("panel" + std::to_string(k));
        if (k == i) panel->removeAttribute("hidden");
        else panel->setAttribute("hidden", "");
    }
    showState();
}

// roving tabindex：只有停靠点的 tabindex 是 0，其余 -1。
void setStop(int i) {
    g.stop = i;
    for (int k = 0; k < kTabCount; ++k) tabAt(k)->setAttribute("tabindex", k == i ? "0" : "-1");
    showState();
}

// 从 from 出发朝 step 方向（+1 / -1）找下一个可用的标签，循环、跳过禁用的。
int nextEnabled(int from, int step) {
    int i = from;
    for (int n = 0; n < kTabCount; ++n) {
        i = (i + step + kTabCount) % kTabCount;
        if (enabled(i)) return i;
    }
    return from;
}

void moveTo(int i) {
    setStop(i);
    tabAt(i)->focus();
    if (!isManual()) selectTab(i);   // 自动激活：焦点到哪选中到哪
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Tabs",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    showState();

    for (int i = 0; i < kTabCount; ++i) {
        // 点击（回车 / 空格激活按钮时引擎也会派发 click）：选中并把停靠点带过来。
        tabAt(i)->addEventListener("click", [i](kui::Event&) {
            if (!enabled(i)) return;
            setStop(i);
            selectTab(i);
        });
    }

    // 方向键 / Home / End：在可用的标签之间移动；手动激活模式下只移焦点。
    byId("tablist")->addEventListener("keydown", [](kui::Event& e) {
        const std::string key = static_cast<kui::KeyboardEvent&>(e).key();
        int next = -1;
        if (key == "ArrowRight") next = nextEnabled(g.stop, 1);
        else if (key == "ArrowLeft") next = nextEnabled(g.stop, -1);
        else if (key == "Home") next = enabled(0) ? 0 : nextEnabled(0, 1);
        else if (key == "End") next = enabled(kTabCount - 1) ? kTabCount - 1 : nextEnabled(kTabCount - 1, -1);
        if (next < 0) return;
        e.preventDefault();
        moveTo(next);
    });

    // 焦点：focusin 冒泡到 tablist，写出是哪个标签；焦点离开整个列表（focusout 之后没有新的 focusin）时回到 none。
    byId("tablist")->addEventListener("focusin", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        const std::string id = target ? target->getAttribute("id") : std::string();
        for (int i = 0; i < kTabCount; ++i) {
            if (id == "tab" + std::to_string(i)) setText("focused", kNames[i]);
        }
    });
    byId("tablist")->addEventListener("focusout", [](kui::Event&) { setText("focused", "none"); });

    byId("manual")->addEventListener("change", [](kui::Event&) { showState(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

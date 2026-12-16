// 手风琴组件：四个标题（button，带 aria-expanded / aria-controls）各管一个 role=region 的面板，面板用 .open 类与 max-height 过渡展开收起，
// 箭头跟着 aria-expanded 旋转。默认只允许一个面板展开（再点它就收起，可以全部收起）；勾 Allow multiple open 后各面板互不影响，
// Expand all / Collapse all 才可用（单开模式下 Expand all 是禁用的）；从多开切回单开时只保留最上面那个展开的。键盘：标题上
// ArrowDown / ArrowUp 循环、Home / End 跳两端移动焦点，回车 / 空格是按钮自己的激活（引擎派发 click）。右边 State 读回模式、
// 展开个数与是哪几个（读 DOM 里的 aria-expanded）、焦点在哪个标题（focusin / focusout）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/component/02_accordion";
constexpr int kCount = 4;
const char* const kKeys[kCount] = {"About", "Rendering", "Scripting", "Platforms"};

struct State {
    kui::Document* doc = nullptr;
};

State g;

kui::Element* byId(const std::string& id) { return g.doc->getElementById(id.c_str()); }
kui::Element* header(int i) { return byId("h" + std::to_string(i)); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

bool multi() { return kui::examples::controlChecked(byId("multi")); }
bool isOpen(int i) { return header(i)->getAttribute("aria-expanded") == "true"; }

// 展开 / 收起第 i 项：aria-expanded 与面板的 .open 类一起换（箭头与高度都由样式跟着变）。
void setOpen(int i, bool open) {
    header(i)->setAttribute("aria-expanded", open ? "true" : "false");
    auto* body = byId("b" + std::to_string(i));
    if (open) body->addClass("open");
    else body->removeClass("open");
}

// 右边的读回区：全部从 DOM 里重新读。
void refresh() {
    int open = 0;
    std::string names;
    for (int i = 0; i < kCount; ++i) {
        if (!isOpen(i)) continue;
        ++open;
        names += (names.empty() ? "" : ", ") + std::string(kKeys[i]);
    }
    setText("mode", multi() ? "Multiple" : "Single");
    setText("count", std::to_string(open) + " of " + std::to_string(kCount));
    setText("open", names.empty() ? std::string("none") : names);
    auto* expandAll = byId("expandAll");
    if (multi()) expandAll->removeAttribute("disabled");
    else expandAll->setAttribute("disabled", "");
}

void toggle(int i) {
    const bool open = !isOpen(i);
    if (open && !multi()) {
        for (int k = 0; k < kCount; ++k) {
            if (k != i) setOpen(k, false);   // 单开：先收起别的
        }
    }
    setOpen(i, open);
    refresh();
}

int indexOfHeader(const std::string& id) {
    for (int i = 0; i < kCount; ++i) {
        if (id == "h" + std::to_string(i)) return i;
    }
    return -1;
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Accordion",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    refresh();

    for (int i = 0; i < kCount; ++i) {
        header(i)->addEventListener("click", [i](kui::Event&) { toggle(i); });
    }

    // 键盘：焦点在某个标题上时，方向键 / Home / End 把焦点移到另一个标题（不改变展开状态）。
    byId("acc")->addEventListener("keydown", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        const int from = target ? indexOfHeader(target->getAttribute("id")) : -1;
        if (from < 0) return;
        const std::string key = static_cast<kui::KeyboardEvent&>(e).key();
        int next = -1;
        if (key == "ArrowDown") next = (from + 1) % kCount;
        else if (key == "ArrowUp") next = (from + kCount - 1) % kCount;
        else if (key == "Home") next = 0;
        else if (key == "End") next = kCount - 1;
        if (next < 0) return;
        e.preventDefault();
        header(next)->focus();
    });

    byId("acc")->addEventListener("focusin", [](kui::Event& e) {
        auto* target = kui::examples::eventTarget(e);
        const int i = target ? indexOfHeader(target->getAttribute("id")) : -1;
        if (i >= 0) setText("focused", kKeys[i]);
    });
    byId("acc")->addEventListener("focusout", [](kui::Event&) { setText("focused", "none"); });

    // 多开 / 单开：切回单开时只留最上面那个展开的。
    byId("multi")->addEventListener("change", [](kui::Event&) {
        if (!multi()) {
            bool kept = false;
            for (int i = 0; i < kCount; ++i) {
                if (!isOpen(i)) continue;
                if (kept) setOpen(i, false);
                kept = true;
            }
        }
        refresh();
    });
    byId("expandAll")->addEventListener("click", [](kui::Event&) {
        if (!multi()) return;
        for (int i = 0; i < kCount; ++i) setOpen(i, true);
        refresh();
    });
    byId("collapseAll")->addEventListener("click", [](kui::Event&) {
        for (int i = 0; i < kCount; ++i) setOpen(i, false);
        refresh();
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

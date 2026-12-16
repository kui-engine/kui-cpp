// 提示（tooltip）组件，自己用 DOM + CSS 搭，不用 title 属性、也不依赖引擎内建的提示：八个触发器各有一个 role=tooltip 的元素（id tip<Name>），
// 触发器用 aria-describedby 指向它；四个放置方向（top / right / bottom / left）由 data-placement 决定，小三角用伪元素画，显示 / 隐藏只是给外层包装加减 .on 类
// （提示的 opacity 过渡）。显示由宿主决定：鼠标进入触发器的外层包装（mouseenter / mouseleave）或焦点进入它（focusin / focusout）就显示，右边两个复选框
// 分别开关「悬停触发」与「焦点触发」；Esc（根元素上的 keydown）把当前显示的提示收起，直到再次进入同一个触发器。最后一个触发器的按钮是 disabled 的，
// 禁用的按钮收不到鼠标事件，所以提示挂在外层包装 #wrapDisabled 上（包装带 tabindex=0，键盘也能聚焦它）。
// 状态机只有三个变量（悬停在谁身上 / 焦点在谁身上 / 被 Esc 收起的是谁），每次变化后统一重算「谁该显示」，右边 Tooltip state 读回显示的是谁、
// 因何而开、触发器的 aria-describedby。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/component/04_tooltip_comp";
constexpr int kCount = 8;
const char* const kNames[kCount] = {"Top", "Right", "Bottom", "Left", "Short", "Long", "Rich", "Disabled"};

struct State {
    kui::Document* doc = nullptr;
    int hover = -1;        // 鼠标现在在哪个触发器的包装上（-1 = 都不在）
    int focus = -1;        // 焦点现在在哪个触发器的包装里
    int dismissed = -1;    // 被 Esc 收起的那个
};

State g;

kui::Element* byId(const std::string& id) { return g.doc->getElementById(id.c_str()); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// 统一重算：哪个提示该显示、因何而开；再把读回区与各包装的 .on 类对上。悬停优先于焦点。
void render() {
    int visible = -1;
    std::string by = "-";
    if (kui::examples::controlChecked(byId("onHover")) && g.hover >= 0) {
        visible = g.hover;
        by = "hover";
    } else if (kui::examples::controlChecked(byId("onFocus")) && g.focus >= 0) {
        visible = g.focus;
        by = "focus";
    }
    if (visible >= 0 && visible == g.dismissed) {
        visible = -1;
        by = "-";
    }
    for (int i = 0; i < kCount; ++i) {
        auto* wrap = byId(std::string("wrap") + kNames[i]);
        if (i == visible) wrap->addClass("on");
        else wrap->removeClass("on");
    }
    setText("visible", visible >= 0 ? kNames[visible] : "none");
    setText("openedBy", by);
    setText("describedBy", visible >= 0 ? std::string(byId(std::string("btn") + kNames[visible])->getAttribute("aria-describedby")) : "-");
    setText("dismissed", g.dismissed >= 0 ? kNames[g.dismissed] : "-");
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Tooltip Component",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    render();

    for (int i = 0; i < kCount; ++i) {
        auto* wrap = byId(std::string("wrap") + kNames[i]);
        wrap->addEventListener("mouseenter", [i](kui::Event&) {
            g.hover = i;
            if (g.dismissed == i) g.dismissed = -1;   // 再次进入：Esc 的收起作废
            render();
        });
        wrap->addEventListener("mouseleave", [i](kui::Event&) {
            if (g.hover == i) g.hover = -1;
            render();
        });
        wrap->addEventListener("focusin", [i](kui::Event&) {
            g.focus = i;
            if (g.dismissed == i) g.dismissed = -1;
            render();
        });
        wrap->addEventListener("focusout", [i](kui::Event&) {
            if (g.focus == i) g.focus = -1;
            render();
        });
    }

    // Esc：把当前显示的提示收起（根元素上的 keydown：焦点在哪、没有焦点都收得到）。
    doc->documentElement()->addEventListener("keydown", [](kui::Event& e) {
        if (static_cast<kui::KeyboardEvent&>(e).key() != "Escape") return;
        int visible = -1;
        for (int i = 0; i < kCount; ++i) {
            if (byId(std::string("wrap") + kNames[i])->hasClass("on")) visible = i;
        }
        if (visible < 0) return;
        g.dismissed = visible;
        render();
    });

    byId("onHover")->addEventListener("change", [](kui::Event&) { render(); });
    byId("onFocus")->addEventListener("change", [](kui::Event&) { render(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

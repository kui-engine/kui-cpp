// 溢出：#oBox 是一个 200 × 120 的盒子，里面是一块可以调大小的网格内容 #oContent（滑块改它的宽高，内容比盒子大才会溢出）。两个下拉把 overflow-x / overflow-y
// （visible / hidden / scroll / auto / clip）写成 #oBox 的内联样式，「Round clip」给它加 50% 的圆角（overflow 不是 visible 时内容被圆角裁掉）。
// 宿主把引擎排好版之后的真实结果读回来：有没有出滚动条（盒子的边框盒宽高与 clientWidth / clientHeight 之差，不为零就是被滚动条占了位）、内容的滚动尺寸
// （scrollWidth × scrollHeight）、滚到头了没有。「To end」「To start」用代码滚动，滚轮 / 拖滚动条滚动时 scroll 事件也让读数更新。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/20_overflow";

struct State {
    kui::Document* doc = nullptr;
    std::string ox = "auto";
    std::string oy = "auto";
    int cw = 280;
    int ch = 150;
    bool round = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

const char* yesNo(bool value) { return value ? "yes" : "no"; }

// 读引擎排好版之后的真实结果。
void refresh() {
    auto* box = byId("oBox");
    const kui::Rect rect = box->boundingClientRect();
    const bool verticalBar = rounded(rect.width) - rounded(box->clientWidth()) > 0;
    const bool horizontalBar = rounded(rect.height) - rounded(box->clientHeight()) > 0;
    setText("rBars", std::string(yesNo(verticalBar)) + " · " + yesNo(horizontalBar));
    setText("rScroll", std::to_string(rounded(box->scrollWidth())) + " × " + std::to_string(rounded(box->scrollHeight())));
    const bool endX = box->scrollLeft() + box->clientWidth() >= box->scrollWidth() - 1.0f;
    const bool endY = box->scrollTop() + box->clientHeight() >= box->scrollHeight() - 1.0f;
    setText("rEnd", std::string(yesNo(endX)) + " · " + yesNo(endY));
}

// 把状态写成 #oBox 与 #oContent 的内联样式，再读回来。
void update() {
    auto* box = byId("oBox");
    box->style()->setProperty("overflow-x", g.ox);
    box->style()->setProperty("overflow-y", g.oy);
    box->style()->setProperty("border-radius", g.round ? "50%" : "0");
    auto* content = byId("oContent");
    content->style()->setProperty("width", std::to_string(g.cw) + "px");
    content->style()->setProperty("height", std::to_string(g.ch) + "px");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Overflow",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("ox")->addEventListener("change", [](kui::Event&) {
        g.ox = kui::examples::controlValue(byId("ox"));
        update();
    });
    byId("oy")->addEventListener("change", [](kui::Event&) {
        g.oy = kui::examples::controlValue(byId("oy"));
        update();
    });
    byId("cw")->addEventListener("input", [](kui::Event&) {
        g.cw = std::atoi(kui::examples::controlValue(byId("cw")).c_str());
        setText("cwValue", std::to_string(g.cw) + "px");
        update();
    });
    byId("ch")->addEventListener("input", [](kui::Event&) {
        g.ch = std::atoi(kui::examples::controlValue(byId("ch")).c_str());
        setText("chValue", std::to_string(g.ch) + "px");
        update();
    });
    byId("round")->addEventListener("change", [](kui::Event&) {
        g.round = kui::examples::controlChecked(byId("round"));
        update();
    });
    byId("toEnd")->addEventListener("click", [](kui::Event&) {
        auto* box = byId("oBox");
        box->setScrollLeft(box->scrollWidth());
        box->setScrollTop(box->scrollHeight());
        refresh();
    });
    byId("toStart")->addEventListener("click", [](kui::Event&) {
        auto* box = byId("oBox");
        box->setScrollLeft(0.0f);
        box->setScrollTop(0.0f);
        refresh();
    });
    // 滚轮 / 拖滚动条 / 键盘滚动盒子时，读数也要跟着变（scroll 事件不冒泡，直接挂在盒子上）。
    byId("oBox")->addEventListener("scroll", [](kui::Event&) { refresh(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

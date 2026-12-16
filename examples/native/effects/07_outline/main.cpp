// outline 试验场：#ob 是被演示的盒子（120 × 72），两边各有一个邻居盒子。下拉选线型（solid / dashed / dotted / double / groove / ridge / inset / outset），
// 两个滑块给线宽（1～12px）与 outline-offset（-8～16px，负值缩进盒子里面），第二个下拉选颜色，复选框把盒子换成 16px 圆角（outline 会跟着圆角走）。宿主把四个长写属性写成 #ob 的内联样式，
// 读引擎给出的 outline 计算值，再读 #ob 的布局尺寸与它到两个邻居的间距——outline 不占布局的位置，所以画得再粗、离得再远，这几个数都不变；线实际画成什么样由用例的像素断言对 Chrome。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/effects/07_outline";

struct State {
    kui::Document* doc = nullptr;
    std::string style = "solid";
    int width = 4;
    int offset = 0;
    std::string color = "#f59e0b";
    bool round = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 读引擎排好版之后的真实结果：outline 的计算值、盒子的布局尺寸、盒子到两个邻居的间距。
void refresh() {
    auto* ob = byId("ob");
    setText("rOutline", ob->computedStylePropertyValue("outline-width") + " " + ob->computedStylePropertyValue("outline-style") + " " + ob->computedStylePropertyValue("outline-color"));
    setText("rOffset", ob->computedStylePropertyValue("outline-offset"));
    const kui::Rect box = ob->boundingClientRect();
    const kui::Rect left = byId("left")->boundingClientRect();
    const kui::Rect right = byId("right")->boundingClientRect();
    setText("rBox", std::to_string(std::lround(box.width)) + " \xC3\x97 " + std::to_string(std::lround(box.height)) + " px");
    setText("rGap", std::to_string(std::lround(box.x - (left.x + left.width))) + " \xC2\xB7 " + std::to_string(std::lround(right.x - (box.x + box.width))) + " px");
}

// 把状态写成 #ob 的内联样式，再读回来。
void update() {
    auto* ob = byId("ob");
    ob->style()->setProperty("outline-style", g.style);
    ob->style()->setProperty("outline-width", std::to_string(g.width) + "px");
    ob->style()->setProperty("outline-color", g.color);
    ob->style()->setProperty("outline-offset", std::to_string(g.offset) + "px");
    ob->style()->setProperty("border-radius", g.round ? "16px" : "0px");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Outline",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("style")->addEventListener("change", [](kui::Event&) {
        g.style = kui::examples::controlValue(byId("style"));
        update();
    });
    byId("width")->addEventListener("input", [](kui::Event&) {
        g.width = std::atoi(kui::examples::controlValue(byId("width")).c_str());
        setText("widthValue", std::to_string(g.width));
        update();
    });
    byId("offset")->addEventListener("input", [](kui::Event&) {
        g.offset = std::atoi(kui::examples::controlValue(byId("offset")).c_str());
        setText("offsetValue", std::to_string(g.offset));
        update();
    });
    byId("color")->addEventListener("change", [](kui::Event&) {
        g.color = kui::examples::controlValue(byId("color"));
        update();
    });
    byId("round")->addEventListener("change", [](kui::Event&) {
        g.round = kui::examples::controlChecked(byId("round"));
        update();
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

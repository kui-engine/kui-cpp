// 多栏：#cols 是多栏容器，里面是一个标题 #c1 和三段文字。下拉在 column-count 与 column-width（120px / 180px，栏数由宽度定）之间切，滑块写 column-count 与 column-gap，
// 复选框写 column-rule。多栏不在 KUI 的支持范围内：引擎算得准的是栏宽（没被断开的标题 #c1 的宽度就是栏宽）和栏数，各栏里文字怎么平衡、怎么断开与浏览器不完全一样，
// 所以宿主只读回实际的栏宽、由栏宽与栏间距推出的栏数；容器高度与文字落在第几栏不读。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/layout/04_multi_column";

struct State {
    kui::Document* doc = nullptr;
    std::string mode = "count";
    int count = 3;
    int gap = 16;
    bool rule = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

// 读引擎排好版之后的真实结果：栏宽就是标题的宽度；栏数 = (容器宽 + 栏间距) ÷ (栏宽 + 栏间距)。
void refresh() {
    const int columnWidth = rounded(byId("c1")->boundingClientRect().width);
    const int containerWidth = rounded(byId("cols")->boundingClientRect().width);
    const long columns = std::lround(static_cast<double>(containerWidth + g.gap) / (columnWidth + g.gap));
    setText("rWidth", std::to_string(columnWidth) + " px");
    setText("rCount", std::to_string(columns));
}

// 把状态写成容器的内联样式，再读回来。
void update() {
    auto* cols = byId("cols");
    const bool byCount = g.mode == "count";
    cols->style()->setProperty("column-count", byCount ? std::to_string(g.count) : "auto");
    cols->style()->setProperty("column-width", byCount ? "auto" : (g.mode == "w120" ? "120px" : "180px"));
    cols->style()->setProperty("column-gap", std::to_string(g.gap) + "px");
    cols->style()->setProperty("column-rule", g.rule ? "2px solid #f59e0b" : "none");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Multi-Column",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("mode")->addEventListener("change", [](kui::Event&) {
        g.mode = kui::examples::controlValue(byId("mode"));
        update();
    });
    byId("count")->addEventListener("input", [](kui::Event&) {
        g.count = std::atoi(kui::examples::controlValue(byId("count")).c_str());
        setText("countValue", std::to_string(g.count));
        update();
    });
    byId("gap")->addEventListener("input", [](kui::Event&) {
        g.gap = std::atoi(kui::examples::controlValue(byId("gap")).c_str());
        setText("gapValue", std::to_string(g.gap) + "px");
        update();
    });
    byId("rule")->addEventListener("change", [](kui::Event&) {
        g.rule = kui::examples::controlChecked(byId("rule"));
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

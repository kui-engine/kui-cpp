// calc()：#cb 的宽度是 calc(<百分比> ± <像素>)（容器 #cwWrap）；#sbSide 是固定宽度的侧栏，#sbMain 的宽度是 calc(100% - 侧栏宽)；#t1～#t3 三个等宽的列，宽度是 calc((100% - 2 * 间距) / 3)。
// 滑块与下拉给这些数字，宿主把它们写成内联样式，再读引擎排好版之后的真实宽度，旁边是按公式手算的结果（两个对得上，calc() 才算名实相符）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/layout/07_calc_values";

struct State {
    kui::Document* doc = nullptr;
    int a = 50;
    std::string op = "+";
    int b = 20;
    int sb = 160;
    int gap = 16;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string px(int value) { return std::to_string(value) + "px"; }

// 读引擎排好版之后的真实结果，旁边是按公式手算的数。
void refresh() {
    const kui::Rect wrap = byId("cwWrap")->boundingClientRect();
    const kui::Rect bar = byId("cb")->boundingClientRect();
    const double barByHand = wrap.width * g.a / 100.0 + (g.op == "+" ? g.b : -g.b);
    setText("rBar", std::to_string(rounded(bar.width)) + " px");
    setText("rBarHand", std::to_string(g.a) + "% of " + std::to_string(rounded(wrap.width)) + " " + g.op + " " + std::to_string(g.b) + " = " +
                            std::to_string(static_cast<int>(std::lround(barByHand))) + " px");

    const kui::Rect line = byId("sbWrap")->boundingClientRect();
    const kui::Rect side = byId("sbSide")->boundingClientRect();
    const kui::Rect main = byId("sbMain")->boundingClientRect();
    setText("rSb", std::to_string(rounded(side.width)) + " + " + std::to_string(rounded(main.width)) + " = " + std::to_string(rounded(side.width + main.width)) + " px");
    setText("rFill", std::fabs((side.width + main.width) - line.width) < 0.5 ? "yes" : "no");

    const kui::Rect cols = byId("trWrap")->boundingClientRect();
    const kui::Rect cell = byId("t1")->boundingClientRect();
    const double colByHand = (cols.width - 2.0 * g.gap) / 3.0;
    setText("rCol", std::to_string(rounded(cell.width)) + " px");
    setText("rColHand", "(" + std::to_string(rounded(cols.width)) + " - 2 \xC3\x97 " + std::to_string(g.gap) + ") \xC3\xB7 3 = " + std::to_string(static_cast<int>(std::lround(colByHand))) + " px");
}

// 把状态写成内联样式（只写长写：简写在运行中改写有已登记的缺陷），再读回来。
void update() {
    const std::string expr = "calc(" + std::to_string(g.a) + "% " + g.op + " " + px(g.b) + ")";
    byId("cb")->style()->setProperty("width", expr);
    setText("cbLabel", expr);

    byId("sbSide")->style()->setProperty("width", px(g.sb));
    setText("sbSide", px(g.sb));
    const std::string mainExpr = "calc(100% - " + px(g.sb) + ")";
    byId("sbMain")->style()->setProperty("width", mainExpr);
    setText("sbLabel", mainExpr);

    byId("trWrap")->style()->setProperty("column-gap", px(g.gap));
    const std::string colExpr = "calc((100% - 2 * " + px(g.gap) + ") / 3)";
    for (const char* id : {"t1", "t2", "t3"}) byId(id)->style()->setProperty("width", colExpr);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — calc()",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("a")->addEventListener("input", [](kui::Event&) {
        g.a = std::atoi(kui::examples::controlValue(byId("a")).c_str());
        setText("aValue", std::to_string(g.a) + "%");
        update();
    });
    byId("op")->addEventListener("change", [](kui::Event&) {
        g.op = kui::examples::controlValue(byId("op"));
        update();
    });
    byId("b")->addEventListener("input", [](kui::Event&) {
        g.b = std::atoi(kui::examples::controlValue(byId("b")).c_str());
        setText("bValue", px(g.b));
        update();
    });
    byId("sb")->addEventListener("input", [](kui::Event&) {
        g.sb = std::atoi(kui::examples::controlValue(byId("sb")).c_str());
        setText("sbValue", px(g.sb));
        update();
    });
    byId("gap")->addEventListener("input", [](kui::Event&) {
        g.gap = std::atoi(kui::examples::controlValue(byId("gap")).c_str());
        setText("gapValue", px(g.gap));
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

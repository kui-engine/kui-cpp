// 百分比尺寸：#pc 是容器（宽度、高度由下拉定），#pk 是它的子元素（宽 / 高 / 上内边距 / 左外边距都是百分比），#pg 是 #pk 里的小方块（宽度是 #pk 内容宽的 50%）。
// 百分比总是相对包含块算，但基准不同：width、margin、padding 的百分比相对包含块的宽度，height 的百分比相对包含块的高度（高度是 auto 时当作 auto）。
// 宿主把滑块与下拉写成内联样式，再读引擎排好版之后的真实结果，旁边写出该用哪条规则。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/layout/08_percentage_sizing";

struct State {
    kui::Document* doc = nullptr;
    std::string cw = "320px";
    std::string ch = "200px";
    int w = 50;
    int h = 50;
    int pad = 10;
    int ml = 5;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string pct(int value) { return std::to_string(value) + "%"; }

std::string px(int value) { return std::to_string(value) + " px"; }

// 读引擎排好版之后的真实结果，旁边写出该用哪条规则。
void refresh() {
    const kui::Rect pc = byId("pc")->boundingClientRect();
    const kui::Rect pk = byId("pk")->boundingClientRect();
    const kui::Rect pg = byId("pg")->boundingClientRect();
    setText("rWidth", px(rounded(pk.width)));
    setText("rInner", px(rounded(pg.width)));
    setText("rHeight", px(rounded(pk.height)));
    setText("rHeightBy", g.ch == "auto" ? "auto (percentage ignored)" : pct(g.h) + " of " + px(rounded(pc.height)));
    setText("rPad", px(rounded(pg.y - pk.y)) + " = " + pct(g.pad) + " of the width (" + px(rounded(pc.width)) + ")");
    setText("rMargin", px(rounded(pk.x - pc.x)));
}

// 把状态写成内联样式（只写长写），再读回来。
void update() {
    auto* container = byId("pc");
    container->style()->setProperty("width", g.cw);
    container->style()->setProperty("height", g.ch);
    auto* child = byId("pk");
    child->style()->setProperty("width", pct(g.w));
    child->style()->setProperty("height", pct(g.h));
    child->style()->setProperty("padding-top", pct(g.pad));
    child->style()->setProperty("margin-left", pct(g.ml));
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Percentage Sizing",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("cw")->addEventListener("change", [](kui::Event&) {
        g.cw = kui::examples::controlValue(byId("cw"));
        update();
    });
    byId("ch")->addEventListener("change", [](kui::Event&) {
        g.ch = kui::examples::controlValue(byId("ch"));
        update();
    });
    byId("w")->addEventListener("input", [](kui::Event&) {
        g.w = std::atoi(kui::examples::controlValue(byId("w")).c_str());
        setText("wValue", pct(g.w));
        update();
    });
    byId("h")->addEventListener("input", [](kui::Event&) {
        g.h = std::atoi(kui::examples::controlValue(byId("h")).c_str());
        setText("hValue", pct(g.h));
        update();
    });
    byId("pad")->addEventListener("input", [](kui::Event&) {
        g.pad = std::atoi(kui::examples::controlValue(byId("pad")).c_str());
        setText("padValue", pct(g.pad));
        update();
    });
    byId("ml")->addEventListener("input", [](kui::Event&) {
        g.ml = std::atoi(kui::examples::controlValue(byId("ml")).c_str());
        setText("mlValue", pct(g.ml));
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

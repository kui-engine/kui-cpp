// 值为 auto 的外边距：#bk 是块级流里一个定宽的块（左右 auto 居中、一边 auto 被推到另一边，四边 auto 时竖直方向不起作用），#fa / #fb / #fc 是 flex 行里的三个项（B、C 的 auto 外边距吃掉主轴上的剩余空间），
// #vb 是另一个 flex 容器里的单个项（auto 外边距把它推到底部 / 右边或在两个方向居中）。下拉与滑块改外边距，宿主把它们写成内联样式，再读引擎排好版之后的真实位置。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/layout/09_auto_margins";

struct State {
    kui::Document* doc = nullptr;
    std::string blk = "none";
    int bw = 160;
    std::string fx = "none";
    std::string cx = "none";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string num(int value) { return std::to_string(value); }

const char* autoIf(bool on) { return on ? "auto" : "0px"; }

// 四个外边距长写：运行中改内联样式只写长写（简写在运行中改写有已登记的缺陷）。
void setMargins(const char* id, bool top, bool right, bool bottom, bool left) {
    auto* style = byId(id)->style();
    style->setProperty("margin-top", autoIf(top));
    style->setProperty("margin-right", autoIf(right));
    style->setProperty("margin-bottom", autoIf(bottom));
    style->setProperty("margin-left", autoIf(left));
}

// 读引擎排好版之后的真实位置。
void refresh() {
    const kui::Rect d1 = byId("d1")->boundingClientRect();
    const kui::Rect bk = byId("bk")->boundingClientRect();
    setText("rBlockX", num(rounded(bk.x - d1.x)) + " / " + num(rounded((d1.x + d1.width) - (bk.x + bk.width))) + " px");
    setText("rBlockY", num(rounded(bk.y - d1.y)) + " / " + num(rounded((d1.y + d1.height) - (bk.y + bk.height))) + " px");

    const kui::Rect d2 = byId("d2")->boundingClientRect();
    const kui::Rect fa = byId("fa")->boundingClientRect();
    const kui::Rect fb = byId("fb")->boundingClientRect();
    const kui::Rect fc = byId("fc")->boundingClientRect();
    setText("rFlex", num(rounded(fa.x - d2.x)) + " \xC2\xB7 " + num(rounded(fb.x - d2.x)) + " \xC2\xB7 " + num(rounded(fc.x - d2.x)) + " px");

    const kui::Rect d3 = byId("d3")->boundingClientRect();
    const kui::Rect vb = byId("vb")->boundingClientRect();
    setText("rItem", "x " + num(rounded(vb.x - d3.x)) + " \xC2\xB7 y " + num(rounded(vb.y - d3.y)) + " px");
}

// 把状态写成内联样式，再读回来。
void update() {
    const bool left = g.blk == "left" || g.blk == "both" || g.blk == "all";
    const bool right = g.blk == "right" || g.blk == "both" || g.blk == "all";
    const bool vertical = g.blk == "all";
    setMargins("bk", vertical, right, vertical, left);
    byId("bk")->style()->setProperty("width", num(g.bw) + "px");

    setMargins("fa", false, false, false, false);
    setMargins("fb", false, g.fx == "bboth", false, g.fx == "b" || g.fx == "bboth");
    setMargins("fc", false, false, false, g.fx == "c");

    const bool all = g.cx == "all";
    setMargins("vb", g.cx == "top" || all, all, all, g.cx == "left" || all);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Auto Margins",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("blk")->addEventListener("change", [](kui::Event&) {
        g.blk = kui::examples::controlValue(byId("blk"));
        update();
    });
    byId("bw")->addEventListener("input", [](kui::Event&) {
        g.bw = std::atoi(kui::examples::controlValue(byId("bw")).c_str());
        setText("bwValue", num(g.bw) + "px");
        update();
    });
    byId("fx")->addEventListener("change", [](kui::Event&) {
        g.fx = kui::examples::controlValue(byId("fx"));
        update();
    });
    byId("cx")->addEventListener("change", [](kui::Event&) {
        g.cx = kui::examples::controlValue(byId("cx"));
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

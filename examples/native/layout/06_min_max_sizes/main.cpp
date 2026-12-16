// 最小 / 最大尺寸：#mw 是一条宽度条（宽度是容器 #mwWrap 的百分比），#mh 是一个固定宽度的方块（高度是像素）。滑块给「想要的」宽 / 高，下拉给 min-width / max-width / min-height / max-height，
// 宿主把它们写成内联样式，再读引擎排好版之后的真实结果：条的宽度、方块的高度；另按 CSS 的规则（先受 max 限制、再受 min 限制，所以 min 大于 max 时 min 说了算）推出「是哪一条规则决定了它」。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/layout/06_min_max_sizes";

struct State {
    kui::Document* doc = nullptr;
    int w = 60;
    std::string minW = "0px";
    std::string maxW = "none";
    int h = 80;
    std::string minH = "0px";
    std::string maxH = "none";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

// "240px" -> 240，"none" -> 0（没有这个限制）。
int pixels(const std::string& value) { return std::atoi(value.c_str()); }

// 先受 max 限制、再受 min 限制（min 大于 max 时 min 说了算），返回决定最终尺寸的那条规则。
std::string decidedBy(double wanted, const char* wantedName, const std::string& wantedText, const std::string& minValue, const std::string& maxValue,
                      const char* minName, const char* maxName) {
    std::string rule = std::string(wantedName) + ": " + wantedText;
    double size = wanted;
    const int maxPx = pixels(maxValue);
    if (maxPx > 0 && size > maxPx) {
        size = maxPx;
        rule = std::string(maxName) + ": " + maxValue;
    }
    const int minPx = pixels(minValue);
    if (minPx > 0 && size < minPx) {
        rule = std::string(minName) + ": " + minValue;
    }
    return rule;
}

// 读引擎排好版之后的真实结果。
void refresh() {
    const kui::Rect bar = byId("mw")->boundingClientRect();
    const kui::Rect wrap = byId("mwWrap")->boundingClientRect();
    const kui::Rect box = byId("mh")->boundingClientRect();
    setText("rWidth", std::to_string(rounded(bar.width)) + " px");
    setText("rWidthBy", decidedBy(wrap.width * g.w / 100.0, "width", std::to_string(g.w) + "%", g.minW, g.maxW, "min-width", "max-width"));
    setText("rHeight", std::to_string(rounded(box.height)) + " px");
    setText("rHeightBy", decidedBy(g.h, "height", std::to_string(g.h) + "px", g.minH, g.maxH, "min-height", "max-height"));
}

// 把状态写成两个盒子的内联样式，再读回来。
void update() {
    auto* bar = byId("mw");
    bar->style()->setProperty("width", std::to_string(g.w) + "%");
    bar->style()->setProperty("min-width", g.minW);
    bar->style()->setProperty("max-width", g.maxW);
    auto* box = byId("mh");
    box->style()->setProperty("height", std::to_string(g.h) + "px");
    box->style()->setProperty("min-height", g.minH);
    box->style()->setProperty("max-height", g.maxH);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Min/Max Sizes",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("w")->addEventListener("input", [](kui::Event&) {
        g.w = std::atoi(kui::examples::controlValue(byId("w")).c_str());
        setText("wValue", std::to_string(g.w) + "%");
        update();
    });
    byId("minW")->addEventListener("change", [](kui::Event&) {
        g.minW = kui::examples::controlValue(byId("minW"));
        update();
    });
    byId("maxW")->addEventListener("change", [](kui::Event&) {
        g.maxW = kui::examples::controlValue(byId("maxW"));
        update();
    });
    byId("h")->addEventListener("input", [](kui::Event&) {
        g.h = std::atoi(kui::examples::controlValue(byId("h")).c_str());
        setText("hValue", std::to_string(g.h) + "px");
        update();
    });
    byId("minH")->addEventListener("change", [](kui::Event&) {
        g.minH = kui::examples::controlValue(byId("minH"));
        update();
    });
    byId("maxH")->addEventListener("change", [](kui::Event&) {
        g.maxH = kui::examples::controlValue(byId("maxH"));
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

// 行内流：#line 是一个行高固定的容器，里面是六个大小不同的 inline-block（A 到 F）和几个单词。滑块写容器宽度，下拉写容器的 line-height 与盒子们的 vertical-align，
// 复选框切 white-space: nowrap；宿主把引擎排好版之后的真实结果读回来：行数（盒子的左边不再增大就是换行了）、容器高度、六个盒子的上沿（相对容器上沿）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/layout/02_inline_flow";
constexpr const char* kBoxIds[6] = {"ib1", "ib2", "ib3", "ib4", "ib5", "ib6"};

struct State {
    kui::Document* doc = nullptr;
    int lw = 400;
    std::string va = "baseline";
    std::string lh = "20px";
    bool nowrap = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

// 读引擎排好版之后的真实结果。
void refresh() {
    const kui::Rect line = byId("line")->boundingClientRect();
    int lines = 1;
    int previousLeft = 0;
    std::string tops;
    for (int i = 0; i < 6; ++i) {
        const kui::Rect box = byId(kBoxIds[i])->boundingClientRect();
        const int left = rounded(box.x);
        if (i > 0 && left <= previousLeft) ++lines;
        previousLeft = left;
        if (i > 0) tops += " · ";
        tops += std::to_string(rounded(box.y) - rounded(line.y));
    }
    setText("rLines", std::to_string(lines));
    setText("rHeight", std::to_string(rounded(line.height)) + " px");
    setText("rTops", tops);
}

// 把状态写成容器与盒子们的内联样式，再读回来。
void update() {
    auto* line = byId("line");
    line->style()->setProperty("width", std::to_string(g.lw) + "px");
    line->style()->setProperty("line-height", g.lh);
    line->style()->setProperty("white-space", g.nowrap ? "nowrap" : "normal");
    for (const char* id : kBoxIds) byId(id)->style()->setProperty("vertical-align", g.va);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Inline Flow",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("lw")->addEventListener("input", [](kui::Event&) {
        g.lw = std::atoi(kui::examples::controlValue(byId("lw")).c_str());
        setText("lwValue", std::to_string(g.lw) + "px");
        update();
    });
    byId("va")->addEventListener("change", [](kui::Event&) {
        g.va = kui::examples::controlValue(byId("va"));
        update();
    });
    byId("lh")->addEventListener("change", [](kui::Event&) {
        g.lh = kui::examples::controlValue(byId("lh"));
        update();
    });
    byId("nowrap")->addEventListener("change", [](kui::Event&) {
        g.nowrap = kui::examples::controlChecked(byId("nowrap"));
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

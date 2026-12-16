// 块级流：#wrap 是父元素，里面是块 A 和块 B，#bC 是它后面的块。三个滑块写 A 的下外边距、B 的上外边距、A 的上外边距，「Parent padding」给父元素加 8px 内边距，
// 「Parent display」在 block 与纵向 flex 之间切（flex 项的外边距不折叠），C 的宽度滑块与 max-width 下拉写 #bC 的 width / max-width。
// 宿主把引擎排好版之后的真实结果读回来：A 与 B 之间的间距、A 在父元素里的位置、父元素在舞台里的位置、C 的宽度（getBoundingClientRect）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/layout/01_block_flow";

struct State {
    kui::Document* doc = nullptr;
    int mA = 24;
    int mB = 16;
    int mT = 16;
    bool pad = false;
    std::string disp = "block";
    int wC = 60;
    std::string maxC = "none";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string px(int value) { return std::to_string(value) + " px"; }

// 读引擎排好版之后的真实结果。
void refresh() {
    const kui::Rect stage = byId("stage")->boundingClientRect();
    const kui::Rect wrap = byId("wrap")->boundingClientRect();
    const kui::Rect a = byId("bA")->boundingClientRect();
    const kui::Rect b = byId("bB")->boundingClientRect();
    const kui::Rect c = byId("bC")->boundingClientRect();
    setText("rGap", px(rounded(b.y) - rounded(a.y + a.height)));
    setText("rIn", px(rounded(a.y) - rounded(wrap.y)));
    setText("rOut", px(rounded(wrap.y) - rounded(stage.y)));
    setText("rC", px(rounded(c.width)) + " of " + px(rounded(wrap.width)));
}

// 把状态写成各个块的内联样式，再读回来。
void update() {
    byId("bA")->style()->setProperty("margin-bottom", std::to_string(g.mA) + "px");
    byId("bA")->style()->setProperty("margin-top", std::to_string(g.mT) + "px");
    byId("bB")->style()->setProperty("margin-top", std::to_string(g.mB) + "px");
    auto* wrap = byId("wrap");
    wrap->style()->setProperty("padding", g.pad ? "8px 0" : "0");
    wrap->style()->setProperty("display", g.disp == "flex" ? "flex" : "block");
    wrap->style()->setProperty("flex-direction", "column");
    auto* c = byId("bC");
    c->style()->setProperty("width", std::to_string(g.wC) + "%");
    c->style()->setProperty("max-width", g.maxC);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Block Flow",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("mA")->addEventListener("input", [](kui::Event&) {
        g.mA = std::atoi(kui::examples::controlValue(byId("mA")).c_str());
        setText("mAValue", std::to_string(g.mA) + "px");
        update();
    });
    byId("mB")->addEventListener("input", [](kui::Event&) {
        g.mB = std::atoi(kui::examples::controlValue(byId("mB")).c_str());
        setText("mBValue", std::to_string(g.mB) + "px");
        update();
    });
    byId("mT")->addEventListener("input", [](kui::Event&) {
        g.mT = std::atoi(kui::examples::controlValue(byId("mT")).c_str());
        setText("mTValue", std::to_string(g.mT) + "px");
        update();
    });
    byId("pad")->addEventListener("change", [](kui::Event&) {
        g.pad = kui::examples::controlChecked(byId("pad"));
        update();
    });
    byId("disp")->addEventListener("change", [](kui::Event&) {
        g.disp = kui::examples::controlValue(byId("disp"));
        update();
    });
    byId("wC")->addEventListener("input", [](kui::Event&) {
        g.wC = std::atoi(kui::examples::controlValue(byId("wC")).c_str());
        setText("wCValue", std::to_string(g.wC) + "%");
        update();
    });
    byId("maxC")->addEventListener("change", [](kui::Event&) {
        g.maxC = kui::examples::controlValue(byId("maxC"));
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

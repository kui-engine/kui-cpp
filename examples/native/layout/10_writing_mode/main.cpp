// writing-mode：#w1～#w3 是三个只含一个西文单词的行内块（#wm 是它们的容器）。下拉改三个单词的 writing-mode（横排 / 竖排从右到左 / 竖排从左到右），滑块改 #wm 的 line-height（一行的厚度），
// 宿主把它们写成内联样式，再读引擎排好版之后的真实尺寸：每个单词盒子的宽 × 高、文字沿哪个方向排（由第一个盒子是宽还是高推出来）、一行的厚度（盒子较窄的那条边，应当等于行高）。
// 竖排不在 KUI 的支持范围内（ADR-001 D-01）：只含纯文字的块能竖排，块里有行内元素或换行就仍然横排，也没有 text-orientation，
// 多行文字怎么分列、汉字的竖排字距也与浏览器不同，所以样例里只放单个西文单词，读的是盒子尺寸。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/layout/10_writing_mode";

struct State {
    kui::Document* doc = nullptr;
    std::string mode = "horizontal-tb";
    int lh = 28;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

// "<宽> × <高> px"，× 是 U+00D7。
std::string size(float width, float height) { return std::to_string(rounded(width)) + " \xC3\x97 " + std::to_string(rounded(height)) + " px"; }

// 读引擎排好版之后的真实尺寸。
void refresh() {
    const kui::Rect w1 = byId("w1")->boundingClientRect();
    const kui::Rect w2 = byId("w2")->boundingClientRect();
    const kui::Rect w3 = byId("w3")->boundingClientRect();
    setText("rW1", size(w1.width, w1.height));
    setText("rW2", size(w2.width, w2.height));
    setText("rW3", size(w3.width, w3.height));
    setText("rRuns", w1.width > w1.height ? "left to right" : "top to bottom");
    setText("rThick", std::to_string(rounded(std::min(w1.width, w1.height))) + " px");
}

// 把状态写成内联样式，再读回来。
void update() {
    for (const char* id : {"w1", "w2", "w3"}) byId(id)->style()->setProperty("writing-mode", g.mode);
    byId("wm")->style()->setProperty("line-height", std::to_string(g.lh) + "px");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Writing Mode",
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
    byId("lh")->addEventListener("input", [](kui::Event&) {
        g.lh = std::atoi(kui::examples::controlValue(byId("lh")).c_str());
        setText("lhValue", std::to_string(g.lh) + "px");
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

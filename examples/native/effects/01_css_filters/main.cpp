// filter 试验场：#fb 是被演示的图（上面一排六个纯色块，下面一条黑到白的渐变）。下拉选一个滤镜函数、滑块给它的量（0～100，每个函数按自己的单位换算），
// 第二个下拉再串一个滤镜、复选框决定它排在前面还是后面（滤镜按书写顺序依次作用，顺序不同结果不同）。宿主把拼好的字符串写成 #fb 的内联 filter，再读引擎给出的计算值
// （百分比会被换成小数）和盒子的布局尺寸（滤镜不改变布局）；画面上每种滤镜实际长什么样由用例的像素断言对 Chrome。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/effects/01_css_filters";

struct State {
    kui::Document* doc = nullptr;
    std::string fn = "blur";
    int amt = 50;
    std::string chain;
    bool first = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 滑块的量（0～100，步长 10）按每个函数自己的单位换成滤镜参数：
// blur 0～10px；brightness / contrast / saturate 0～200%（50 = 不变）；grayscale / invert / sepia / opacity 0～100%；hue-rotate 0～360deg；drop-shadow 偏移 0～10px、模糊为偏移的两倍。
std::string functionText(const std::string& fn, int amt) {
    const int tens = amt / 10;
    if (fn == "blur") return "blur(" + std::to_string(tens) + "px)";
    if (fn == "brightness" || fn == "contrast" || fn == "saturate") return fn + "(" + std::to_string(amt * 2) + "%)";
    if (fn == "hue-rotate") return "hue-rotate(" + std::to_string(tens * 36) + "deg)";
    if (fn == "drop-shadow") {
        return "drop-shadow(" + std::to_string(tens) + "px " + std::to_string(tens) + "px " + std::to_string(tens * 2) + "px rgba(0, 0, 0, 0.6))";
    }
    return fn + "(" + std::to_string(amt) + "%)";
}

std::string filterText() {
    const std::string main = functionText(g.fn, g.amt);
    if (g.chain.empty()) return main;
    return g.first ? g.chain + " " + main : main + " " + g.chain;
}

// 读引擎排好版之后的真实结果：filter 的计算值、盒子的布局尺寸。
void refresh() {
    auto* fb = byId("fb");
    setText("rReport", fb->computedStylePropertyValue("filter"));
    const kui::Rect box = fb->boundingClientRect();
    setText("rBox", std::to_string(std::lround(box.width)) + " \xC3\x97 " + std::to_string(std::lround(box.height)) + " px");
}

// 把状态写成 #fb 的内联样式，再读回来。
void update() {
    const std::string text = filterText();
    byId("fb")->style()->setProperty("filter", text);
    setText("rWrote", text);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — CSS Filters",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("fn")->addEventListener("change", [](kui::Event&) {
        g.fn = kui::examples::controlValue(byId("fn"));
        update();
    });
    byId("amt")->addEventListener("input", [](kui::Event&) {
        g.amt = std::atoi(kui::examples::controlValue(byId("amt")).c_str());
        setText("amtValue", std::to_string(g.amt));
        update();
    });
    byId("chain")->addEventListener("change", [](kui::Event&) {
        g.chain = kui::examples::controlValue(byId("chain"));
        update();
    });
    byId("first")->addEventListener("change", [](kui::Event&) {
        g.first = kui::examples::controlChecked(byId("first"));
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

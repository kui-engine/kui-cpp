// backdrop-filter 试验场：#back 是一张硬边的竖条纹底图，#glass 是压在上面的玻璃面板（自己带半透明底色）。下拉选滤镜函数、滑块给量（0～100，每个函数按自己的单位换算），
// 第二个下拉换玻璃的底色，第二个滑块把玻璃从左推到右（压在不同的条纹上）。宿主把滤镜、底色、位置写成 #glass 的内联样式，再读玻璃面板的布局尺寸与它在底图里的位置
// （backdrop-filter 只改后面的画面，不改布局）；画面上实际滤出什么颜色由用例的像素断言对 Chrome。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/effects/03_backdrop_filter";

struct State {
    kui::Document* doc = nullptr;
    std::string fn = "blur";
    int amt = 50;
    std::string tint = "rgba(255, 255, 255, 0.12)";
    int pos = 50;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 滑块的量（0～100，步长 10）按每个函数自己的单位换成滤镜参数：
// blur 0～10px；brightness / contrast / saturate 0～200%（50 = 不变）；grayscale / invert / sepia 0～100%；hue-rotate 0～360deg。
std::string functionText(const std::string& fn, int amt) {
    const int tens = amt / 10;
    if (fn == "blur") return "blur(" + std::to_string(tens) + "px)";
    if (fn == "brightness" || fn == "contrast" || fn == "saturate") return fn + "(" + std::to_string(amt * 2) + "%)";
    if (fn == "hue-rotate") return "hue-rotate(" + std::to_string(tens * 36) + "deg)";
    return fn + "(" + std::to_string(amt) + "%)";
}

// 读引擎排好版之后的真实结果：玻璃面板的布局尺寸，以及它在底图里的位置（backdrop-filter 不改布局）。
void refresh() {
    const kui::Rect glass = byId("glass")->boundingClientRect();
    const kui::Rect back = byId("back")->boundingClientRect();
    setText("rBox", std::to_string(std::lround(glass.width)) + " \xC3\x97 " + std::to_string(std::lround(glass.height)) + " px");
    setText("rAt", std::to_string(std::lround(glass.x - back.x)) + ", " + std::to_string(std::lround(glass.y - back.y)) + " px");
}

// 把状态写成 #glass 的内联样式，再读回来。
void update() {
    auto* glass = byId("glass");
    const std::string text = functionText(g.fn, g.amt);
    glass->style()->setProperty("backdrop-filter", text);
    glass->style()->setProperty("background-color", g.tint);
    glass->style()->setProperty("left", std::to_string(20 + g.pos) + "px");
    setText("rWrote", "backdrop-filter: " + text);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Backdrop Filter",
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
    byId("tint")->addEventListener("change", [](kui::Event&) {
        g.tint = kui::examples::controlValue(byId("tint"));
        update();
    });
    byId("pos")->addEventListener("input", [](kui::Event&) {
        g.pos = std::atoi(kui::examples::controlValue(byId("pos")).c_str());
        setText("posValue", std::to_string(g.pos));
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

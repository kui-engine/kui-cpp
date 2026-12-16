// 背景混合试验场：#photo 是背景图（四层渐变叠出来的日落），#tint 是盖在它上面的纯色层，#frame 是 isolation: isolate 的叠层，混合只发生在这两层之间。
// KUI 还没有实现 background-blend-mode 属性，所以「把一层颜色混进背景图」用颜色层加 mix-blend-mode 来做：下拉选颜色（蓝 / 橙 / 绿 / 粉 / 紫）与混合模式
// （multiply / screen / overlay / soft-light / color / luminosity），滑块给这层颜色的浓度（opacity，0～100 %）。宿主把三者写成 #tint 的内联样式，读引擎给出的颜色与 opacity 计算值；
// 混出来的画面由用例的像素断言对 Chrome。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/effects/08_background_blend";

struct State {
    kui::Document* doc = nullptr;
    std::string color = "#3b82f6";
    std::string mode = "multiply";
    int amt = 60;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 整数写 "1"，小数写 "0.6"（%g 恰好是 opacity 的写法）。
std::string opacityText() {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%g", g.amt / 100.0);
    return buffer;
}

// 读引擎给出的真实结果：颜色层的背景色与 opacity 的计算值。
void refresh() {
    auto* tint = byId("tint");
    setText("rColor", tint->computedStylePropertyValue("background-color"));
    setText("rOpacity", tint->computedStylePropertyValue("opacity"));
}

// 把状态写成 #tint 的内联样式，再读回来。
void update() {
    auto* tint = byId("tint");
    tint->style()->setProperty("background-color", g.color);
    tint->style()->setProperty("mix-blend-mode", g.mode);
    tint->style()->setProperty("opacity", opacityText());
    setText("rWrote", "mix-blend-mode: " + g.mode + "; opacity: " + opacityText());
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Background Blend",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("tintColor")->addEventListener("change", [](kui::Event&) {
        g.color = kui::examples::controlValue(byId("tintColor"));
        update();
    });
    byId("mode")->addEventListener("change", [](kui::Event&) {
        g.mode = kui::examples::controlValue(byId("mode"));
        update();
    });
    byId("amt")->addEventListener("input", [](kui::Event&) {
        g.amt = std::atoi(kui::examples::controlValue(byId("amt")).c_str());
        setText("amtValue", std::to_string(g.amt));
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

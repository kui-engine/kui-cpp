// mix-blend-mode 试验场：#sb 是一个 isolation: isolate 的叠层（混合只发生在里面），底层是四条纯色竖带，上层 #fg 是被混合的那一层（两块纯色，或一条黑到白的渐变）。
// 下拉选混合模式（12 种，B 是下面已经画好的颜色、S 是这一层的颜色），滑块给上层的不透明度，第二个下拉换上层的图。宿主把模式与不透明度写成 #fg 的内联样式，
// 读引擎给出的 opacity 计算值；每种模式的逐通道算式是写死的说明文字，画面上实际混出来什么颜色由用例的像素断言对 Chrome。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/effects/02_blend_modes";

struct State {
    kui::Document* doc = nullptr;
    std::string mode = "normal";
    int op = 100;
    std::string src = "blocks";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 每种模式的逐通道算式（B = 下面已经画好的颜色，S = 这一层的颜色，都在 0～1 之间）。
std::string formulaFor(const std::string& mode) {
    if (mode == "multiply") return "B x S";
    if (mode == "screen") return "B + S - B x S";
    if (mode == "overlay") return "hard-light with B and S swapped";
    if (mode == "darken") return "min(B, S)";
    if (mode == "lighten") return "max(B, S)";
    if (mode == "color-dodge") return "B / (1 - S)";
    if (mode == "color-burn") return "1 - (1 - B) / S";
    if (mode == "hard-light") return "multiply if S <= 0.5, else screen";
    if (mode == "soft-light") return "a softer hard-light";
    if (mode == "difference") return "|B - S|";
    if (mode == "exclusion") return "B + S - 2 x B x S";
    return "S (the layer just covers B)";
}

// 整数写 "1"，小数写 "0.5"（%g 恰好是 opacity 的写法）。
std::string opacityText() {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%g", g.op / 100.0);
    return buffer;
}

void refresh() {
    setText("rOpacity", "opacity: " + byId("fg")->computedStylePropertyValue("opacity"));
}

// 把状态写成 #fg 的内联样式与 class，再读回来。
void update() {
    auto* fg = byId("fg");
    fg->style()->setProperty("mix-blend-mode", g.mode);
    fg->style()->setProperty("opacity", opacityText());
    fg->setAttribute("class", "fg " + g.src);
    setText("rWrote", "mix-blend-mode: " + g.mode + "; opacity: " + opacityText());
    setText("rFormula", formulaFor(g.mode));
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Blend Modes",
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
    byId("op")->addEventListener("input", [](kui::Event&) {
        g.op = std::atoi(kui::examples::controlValue(byId("op")).c_str());
        setText("opValue", std::to_string(g.op));
        update();
    });
    byId("src")->addEventListener("change", [](kui::Event&) {
        g.src = kui::examples::controlValue(byId("src"));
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

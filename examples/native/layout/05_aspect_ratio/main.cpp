// aspect-ratio：#ar 是演示的盒子，#stage 是它的容器。下拉选比例（1:1、16:9、4:3、3:2、21:9、9:16）与定尺寸的方式——只给宽（高 auto，高 = 宽 ÷ 比例）、
// 只给高（宽 auto，盒子是 flex 项，宽 = 高 × 比例）、宽高都给（比例不再起作用）、放进三列 grid 的格子（宽度由格子定，高度跟着走）；两个滑块给宽 / 高。
// 宿主把引擎排好版之后的真实结果读回来：盒子的宽 × 高、实际的宽高比与声明的比例。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/layout/05_aspect_ratio";

struct Ratio {
    const char* value;
    const char* label;
    int w;
    int h;
};
constexpr Ratio kRatios[] = {
    {"1 / 1", "1:1", 1, 1},   {"16 / 9", "16:9", 16, 9}, {"4 / 3", "4:3", 4, 3},
    {"3 / 2", "3:2", 3, 2},   {"21 / 9", "21:9", 21, 9}, {"9 / 16", "9:16", 9, 16},
};

struct State {
    kui::Document* doc = nullptr;
    int ratio = 1;
    std::string mode = "width";
    int w = 100;
    int h = 80;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

// 把「百分之几」的整数写成两位小数：178 -> 1.78。
std::string twoDecimals(long hundredths) {
    const long fraction = hundredths % 100;
    return std::to_string(hundredths / 100) + "." + (fraction < 10 ? "0" : "") + std::to_string(fraction);
}

// 读引擎排好版之后的真实结果。
void refresh() {
    const kui::Rect box = byId("ar")->boundingClientRect();
    const int width = rounded(box.width);
    const int height = rounded(box.height);
    setText("rSize", std::to_string(width) + " × " + std::to_string(height));
    setText("rRatio", height > 0 ? twoDecimals(std::lround(100.0 * width / height)) : "-");
    const Ratio& declared = kRatios[g.ratio];
    setText("rDeclared", twoDecimals(std::lround(100.0 * declared.w / declared.h)));
}

// 把状态写成容器与盒子的内联样式，再读回来。
void update() {
    byId("stage")->style()->setProperty("display", g.mode == "grid" ? "grid" : "flex");
    auto* box = byId("ar");
    box->style()->setProperty("aspect-ratio", kRatios[g.ratio].value);
    const bool setWidth = g.mode == "width" || g.mode == "both";
    const bool setHeight = g.mode == "height" || g.mode == "both";
    box->style()->setProperty("width", setWidth ? std::to_string(g.w) + "px" : "auto");
    box->style()->setProperty("height", setHeight ? std::to_string(g.h) + "px" : "auto");
    setText("arLabel", kRatios[g.ratio].label);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Aspect Ratio",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("ratio")->addEventListener("change", [](kui::Event&) {
        const std::string value = kui::examples::controlValue(byId("ratio"));
        for (int i = 0; i < 6; ++i) {
            if (value == kRatios[i].value) g.ratio = i;
        }
        update();
    });
    byId("mode")->addEventListener("change", [](kui::Event&) {
        g.mode = kui::examples::controlValue(byId("mode"));
        update();
    });
    byId("w")->addEventListener("input", [](kui::Event&) {
        g.w = std::atoi(kui::examples::controlValue(byId("w")).c_str());
        setText("wValue", std::to_string(g.w) + "px");
        update();
    });
    byId("h")->addEventListener("input", [](kui::Event&) {
        g.h = std::atoi(kui::examples::controlValue(byId("h")).c_str());
        setText("hValue", std::to_string(g.h) + "px");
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

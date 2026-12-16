// border-radius 试验场：#rb 是被演示的盒子（里面的 #rc 是占上半部分的橙色子块，上面两个角的圆弧是父盒子裁出来的）。四个滑块写四个角的半径，下拉改单位（px / %）与盒子大小，
// 复选框切「椭圆角」（斜杠后面的纵向半径 = 横向的一半）与 8px 边框。宿主把这些写成 #rb 的内联 border-radius 简写，再读引擎给出的四个角的计算值，
// 并按「相邻两角半径之和超过边长时整体等比缩小」的规则，用引擎排出的盒子大小算出缩小比例；画面上圆弧实际长什么样由用例的像素断言对 Chrome。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/styling/01_border_radius";

struct State {
    kui::Document* doc = nullptr;
    int tl = 40;
    int tr = 0;
    int br = 40;
    int bl = 0;
    std::string unit = "px";
    std::string size = "180x120";
    bool ell = false;
    bool bd = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 整数写 "5"，半个单位写 "2.5"（%g 恰好是这个口径）。
std::string num(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%g", value);
    return buffer;
}

std::string radiusList(double factor) {
    const double values[4] = {static_cast<double>(g.tl), static_cast<double>(g.tr), static_cast<double>(g.br), static_cast<double>(g.bl)};
    std::string out;
    for (int i = 0; i < 4; ++i) {
        if (i) out += " ";
        out += num(values[i] * factor) + g.unit;
    }
    return out;
}

// 相邻两角半径之和超过边长时，四个半径按同一个比例缩小：比例 = min(边长 / 该边两端半径之和)。
// 横向半径对着宽、纵向半径对着高；% 的横向半径是宽的百分比、纵向半径是高的百分比。
std::string overlapText() {
    const kui::Rect box = byId("rb")->boundingClientRect();
    const double ky = g.ell ? 0.5 : 1.0;
    auto horizontal = [&](int v) { return g.unit == "%" ? v * box.width / 100.0 : static_cast<double>(v); };
    auto vertical = [&](int v) { return g.unit == "%" ? v * ky * box.height / 100.0 : v * ky; };
    double factor = 1.0;
    auto limit = [&](double length, double sum) {
        if (sum > length) factor = std::min(factor, length / sum);
    };
    limit(box.width, horizontal(g.tl) + horizontal(g.tr));
    limit(box.width, horizontal(g.bl) + horizontal(g.br));
    limit(box.height, vertical(g.tl) + vertical(g.bl));
    limit(box.height, vertical(g.tr) + vertical(g.br));
    if (factor >= 1.0) return "none (radii fit)";
    return "scaled to " + std::to_string(std::lround(factor * 100)) + " %";
}

// 读引擎排好版之后的真实结果：四个角的计算值，以及按盒子大小算出的缩小比例。
void refresh() {
    auto* rb = byId("rb");
    setText("rTop", rb->computedStylePropertyValue("border-top-left-radius") + " \xC2\xB7 " + rb->computedStylePropertyValue("border-top-right-radius"));
    setText("rBottom", rb->computedStylePropertyValue("border-bottom-right-radius") + " \xC2\xB7 " + rb->computedStylePropertyValue("border-bottom-left-radius"));
    setText("rScale", overlapText());
}

// 把状态写成 #rb 的内联样式，再读回来。
void update() {
    auto* rb = byId("rb");
    const auto x = g.size.find('x');
    rb->style()->setProperty("width", g.size.substr(0, x) + "px");
    rb->style()->setProperty("height", g.size.substr(x + 1) + "px");
    rb->style()->setProperty("border-width", g.bd ? "8px" : "0px");
    std::string radius = radiusList(1.0);
    if (g.ell) radius += " / " + radiusList(0.5);
    rb->style()->setProperty("border-radius", radius);
    refresh();
}

void bindSlider(const char* id, const char* valueId, int State::*member) {
    byId(id)->addEventListener("input", [id, valueId, member](kui::Event&) {
        g.*member = std::atoi(kui::examples::controlValue(byId(id)).c_str());
        setText(valueId, std::to_string(g.*member));
        update();
    });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Border Radius",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    bindSlider("tl", "tlValue", &State::tl);
    bindSlider("tr", "trValue", &State::tr);
    bindSlider("br", "brValue", &State::br);
    bindSlider("bl", "blValue", &State::bl);
    byId("unit")->addEventListener("change", [](kui::Event&) {
        g.unit = kui::examples::controlValue(byId("unit"));
        update();
    });
    byId("size")->addEventListener("change", [](kui::Event&) {
        g.size = kui::examples::controlValue(byId("size"));
        update();
    });
    byId("ell")->addEventListener("change", [](kui::Event&) {
        g.ell = kui::examples::controlChecked(byId("ell"));
        update();
    });
    byId("bd")->addEventListener("change", [](kui::Event&) {
        g.bd = kui::examples::controlChecked(byId("bd"));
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

// opacity 试验场：舞台里并排两组红蓝重叠的方块。左边的 opacity 写在父元素 #ga 上（先合成整体再整体变淡，重叠处只看到蓝色），右边把同一个 opacity 分别写在两个孩子 #b1 / #b2 上
// （各自变淡，重叠处能透过蓝看到红）。滑块给 opacity（0～100 %），复选框把方块换成带白边的圆角方块。宿主把数值写成内联样式，读引擎给出的 opacity 计算值，
// 再对两组重叠处的中心点做命中测试（opacity 降到 0 时方块看不见，但仍接收点击）；画面上实际混出什么颜色由用例的像素断言对 Chrome。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/effects/05_opacity_layers";

struct State {
    kui::Document* doc = nullptr;
    int op = 60;
    bool round = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 整数写 "1"，小数写 "0.6"（%g 恰好是 opacity 的写法）。
std::string opacityText() {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%g", g.op / 100.0);
    return buffer;
}

// 在两个方块重叠区域的中心点做命中测试，返回命中元素的 id（没有 id 写 "-"）。
std::string hitAtOverlap(const char* firstId, const char* secondId) {
    const kui::Rect first = byId(firstId)->boundingClientRect();
    const kui::Rect second = byId(secondId)->boundingClientRect();
    const float x = (second.x + first.x + first.width) / 2.0f;
    const float y = (second.y + first.y + first.height) / 2.0f;
    kui::Element* hit = g.doc->elementFromPoint(x, y);
    if (!hit) return "-";
    const std::string id = hit->getAttribute("id");
    return id.empty() ? "-" : id;
}

// 读引擎排好版之后的真实结果：opacity 的计算值、两组重叠处的命中测试。
void refresh() {
    setText("rGroup", "opacity: " + byId("ga")->computedStylePropertyValue("opacity"));
    setText("rBoxes", "opacity: " + byId("b1")->computedStylePropertyValue("opacity") + " \xC2\xB7 " + byId("b2")->computedStylePropertyValue("opacity"));
    setText("rHit", hitAtOverlap("a1", "a2") + " \xC2\xB7 " + hitAtOverlap("b1", "b2"));
}

// 把状态写成内联样式与 class，再读回来。
void update() {
    const std::string opacity = opacityText();
    byId("ga")->style()->setProperty("opacity", opacity);
    byId("b1")->style()->setProperty("opacity", opacity);
    byId("b2")->style()->setProperty("opacity", opacity);
    byId("stage")->setAttribute("class", g.round ? "stage round" : "stage");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Opacity Layers",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("op")->addEventListener("input", [](kui::Event&) {
        g.op = std::atoi(kui::examples::controlValue(byId("op")).c_str());
        setText("opValue", std::to_string(g.op));
        update();
    });
    byId("round")->addEventListener("change", [](kui::Event&) {
        g.round = kui::examples::controlChecked(byId("round"));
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

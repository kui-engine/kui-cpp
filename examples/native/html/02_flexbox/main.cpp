// Flexbox 布局：页面里的 #flex 是 display: flex 的容器（高 160px），最多 5 个定宽 84px 的方块 A～E；右边的控件改容器的 flex-direction / flex-wrap /
// justify-content / align-items / gap（内联样式），滑块「items」决定显示几个方块（3～5，多出来的 display: none），复选框让方块 C 带上 flex-grow: 1。
// 每改一次，宿主把引擎排好版之后每个可见方块相对容器的真实位置与大小（getBoundingClientRect 与容器的差）列在「Item rectangles」里，
// 并数出现在有几行（按 DOM 顺序看主轴坐标：同一行里它沿主轴往前走，换行时折回——row 看 x 不再变大，row-reverse 看 x 不再变小，column / column-reverse 看 y；nowrap 永远是 1 行）；「Written CSS」那一行是刚写进容器的声明。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/02_flexbox";
constexpr int kMaxItems = 5;
const char* const kItemIds[kMaxItems] = {"i1", "i2", "i3", "i4", "i5"};
const char kItemNames[kMaxItems] = {'A', 'B', 'C', 'D', 'E'};

struct State {
    kui::Document* doc = nullptr;
    std::string direction = "row";
    std::string wrap = "nowrap";
    std::string justify = "flex-start";
    std::string align = "stretch";
    int gap = 8;
    int count = 4;
    bool grow = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

void setStyle(const char* id, const char* property, const std::string& value) {
    if (auto* element = byId(id)) element->style()->setProperty(property, value);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

// 把当前状态写成容器的内联样式、决定哪几个方块显示、C 要不要 grow，并把写的声明列在「Written CSS」里。
void applyAll() {
    setStyle("flex", "flex-direction", g.direction);
    setStyle("flex", "flex-wrap", g.wrap);
    setStyle("flex", "justify-content", g.justify);
    setStyle("flex", "align-items", g.align);
    setStyle("flex", "gap", std::to_string(g.gap) + "px");
    for (int i = 0; i < kMaxItems; ++i) setStyle(kItemIds[i], "display", i < g.count ? "block" : "none");
    setStyle("i3", "flex-grow", g.grow ? "1" : "0");
    setText("css", "flex-direction: " + g.direction + "; flex-wrap: " + g.wrap + ";\njustify-content: " + g.justify + ";\nalign-items: " + g.align +
                       "; gap: " + std::to_string(g.gap) + "px;");
}

// 每个可见方块相对容器的位置与大小，以及现在有几行。
void refresh() {
    const kui::Rect container = byId("flex")->boundingClientRect();
    const bool vertical = g.direction == "column" || g.direction == "column-reverse";
    const bool reversed = g.direction == "row-reverse" || g.direction == "column-reverse";
    int lines = 1, previous = 0;
    std::string text;
    for (int i = 0; i < g.count; ++i) {
        const kui::Rect r = byId(kItemIds[i])->boundingClientRect();
        const int x = rounded(r.x - container.x), y = rounded(r.y - container.y);
        char line[96];
        std::snprintf(line, sizeof line, "%c  x %3d  y %3d  w %3d  h %3d", kItemNames[i], x, y, rounded(r.width), rounded(r.height));
        text += (i ? "\n" : "") + std::string(line);
        const int along = vertical ? y : x;   // 主轴坐标：同一行里沿主轴往前走，换行时折回
        if (i > 0 && (reversed ? along >= previous : along <= previous)) ++lines;
        previous = along;
    }
    setText("rects", text);
    setText("lines", "Lines: " + std::to_string(lines));
}

void update() {
    applyAll();
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Flexbox Layout",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    // 四个下拉：值就是 CSS 关键字，原样写进容器。
    const struct { const char* id; std::string State::*field; } selects[] = {
        {"direction", &State::direction}, {"wrap", &State::wrap}, {"justify", &State::justify}, {"align", &State::align},
    };
    for (const auto& select : selects) {
        doc->getElementById(select.id)->addEventListener("change", [select](kui::Event&) {
            g.*(select.field) = kui::examples::controlValue(byId(select.id));
            update();
        });
    }

    doc->getElementById("gap")->addEventListener("input", [](kui::Event&) {
        g.gap = std::atoi(kui::examples::controlValue(byId("gap")).c_str());
        setText("gapValue", std::to_string(g.gap) + "px");
        update();
    });
    doc->getElementById("count")->addEventListener("input", [](kui::Event&) {
        g.count = std::atoi(kui::examples::controlValue(byId("count")).c_str());
        if (g.count < 3) g.count = 3;
        if (g.count > kMaxItems) g.count = kMaxItems;
        setText("countValue", std::to_string(g.count));
        update();
    });
    doc->getElementById("grow")->addEventListener("change", [](kui::Event&) {
        g.grow = kui::examples::controlChecked(byId("grow"));
        update();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 与页面里的 --fx-ink 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

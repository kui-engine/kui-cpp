// CSS Grid：页面里的 #grid 是 display: grid 的容器（高 140px，行高 44px），里面 6 个格子。右边的控件改 grid-template（三种轨道写法：等分 repeat(3, 1fr)、固定 + 弹性
// 120px 1fr 80px、auto-fill + minmax(96px, 1fr)，另有一种命名区域 grid-template-areas：header / side / main / footer）、grid-auto-flow（row / row dense / column）、gap，
// 两个复选框让格子 1 跨两列（grid-column: span 2）、格子 4 跨两行（grid-row: span 2）；命名区域模板用 grid-area 按名字放格子 1～4，格子 5、6 隐藏。
// 每改一次，宿主把引擎排好版之后每个可见格子相对容器的真实位置与大小（getBoundingClientRect）列在「Cell rectangles」里，并数出现在有几列几行
// （可见格子里有几种不同的 x、y），「Written CSS」是刚写进容器的声明。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/03_grid_layout";
constexpr int kCells = 6;
const char* const kCellIds[kCells] = {"c1", "c2", "c3", "c4", "c5", "c6"};
const char* const kAreaNames[4] = {"header", "side", "main", "footer"};

struct State {
    kui::Document* doc = nullptr;
    std::string templateName = "equal";
    std::string flow = "row";
    int gap = 8;
    bool span1 = false;
    bool span4 = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

void setStyle(const char* id, const char* property, const std::string& value) {
    if (auto* element = byId(id)) element->style()->setProperty(property, value);
}

void clearStyle(const char* id, const char* property) {
    if (auto* element = byId(id)) element->style()->removeProperty(property);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

// 把当前状态写成容器与格子的内联样式，并把写的声明列在「Written CSS」里。
void applyAll() {
    const bool areas = g.templateName == "areas";
    std::string columns, css;
    if (g.templateName == "equal") columns = "repeat(3, 1fr)";
    else if (g.templateName == "mixed") columns = "120px 1fr 80px";
    else if (g.templateName == "autofill") columns = "repeat(auto-fill, minmax(96px, 1fr))";
    else columns = "110px 1fr";
    setStyle("grid", "grid-template-columns", columns);
    setStyle("grid", "grid-template-rows", areas ? "44px 1fr 44px" : "none");
    setStyle("grid", "grid-template-areas", areas ? "\"header header\" \"side main\" \"footer footer\"" : "none");
    setStyle("grid", "grid-auto-flow", g.flow);
    setStyle("grid", "gap", std::to_string(g.gap) + "px");
    for (int i = 0; i < kCells; ++i) {
        setStyle(kCellIds[i], "display", areas && i >= 4 ? "none" : "flex");
        // 命名区域模板按名字放格子 1～4；别的模板不写 grid-area（写成 auto 会让格子塌掉，见工作日志），跨列 / 跨行也只在需要时才写。
        if (areas && i < 4) setStyle(kCellIds[i], "grid-area", kAreaNames[i]);
        else clearStyle(kCellIds[i], "grid-area");
    }
    if (!areas && g.span1) setStyle("c1", "grid-column", "span 2");
    else if (!areas) clearStyle("c1", "grid-column");
    if (!areas && g.span4) setStyle("c4", "grid-row", "span 2");
    else if (!areas) clearStyle("c4", "grid-row");
    if (areas) {
        css = "grid-template-areas: \"header header\" \"side main\" \"footer footer\";\ngrid-template-columns: 110px 1fr;\ngrid-template-rows: 44px 1fr 44px; gap: " +
              std::to_string(g.gap) + "px;";
    } else {
        css = "grid-template-columns: " + columns + ";\ngrid-auto-flow: " + g.flow + "; gap: " + std::to_string(g.gap) + "px;";
    }
    setText("css", css);
}

// 每个可见格子相对容器的位置与大小，以及现在有几列几行。
void refresh() {
    const kui::Rect container = byId("grid")->boundingClientRect();
    const bool areas = g.templateName == "areas";
    const int visible = areas ? 4 : kCells;
    std::set<int> columns, rows;
    std::string text;
    for (int i = 0; i < visible; ++i) {
        const kui::Rect r = byId(kCellIds[i])->boundingClientRect();
        const int x = rounded(r.x - container.x), y = rounded(r.y - container.y);
        char line[96];
        std::snprintf(line, sizeof line, "%d  x %3d  y %3d  w %3d  h %3d", i + 1, x, y, rounded(r.width), rounded(r.height));
        text += (i ? "\n" : "") + std::string(line);
        columns.insert(x);
        rows.insert(y);
    }
    setText("rects", text);
    setText("tracks", "Columns " + std::to_string(columns.size()) + " \xC2\xB7 Rows " + std::to_string(rows.size()));
}

void update() {
    applyAll();
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — CSS Grid",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    doc->getElementById("template")->addEventListener("change", [](kui::Event&) {
        g.templateName = kui::examples::controlValue(byId("template"));
        update();
    });
    doc->getElementById("flow")->addEventListener("change", [](kui::Event&) {
        g.flow = kui::examples::controlValue(byId("flow"));
        update();
    });
    doc->getElementById("gap")->addEventListener("input", [](kui::Event&) {
        g.gap = std::atoi(kui::examples::controlValue(byId("gap")).c_str());
        setText("gapValue", std::to_string(g.gap) + "px");
        update();
    });
    doc->getElementById("span1")->addEventListener("change", [](kui::Event&) {
        g.span1 = kui::examples::controlChecked(byId("span1"));
        update();
    });
    doc->getElementById("span4")->addEventListener("change", [](kui::Event&) {
        g.span4 = kui::examples::controlChecked(byId("span4"));
        update();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 与页面里的 --gd-ink 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

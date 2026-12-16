// 表格：#tbl 是一张带 caption、两行表头（Team 跨两行 rowspan、Q1 / Q2 各跨两列 colspan）、三行正文的表。右边的下拉与滑块把 border-collapse、
// border-spacing、caption-side、table-layout 与单元格内边距写成 #tbl 的内联样式（--pad 是内边距的自定义属性），Zebra rows 切换斑马纹的类；
// 宿主把引擎排好版之后的真实结果读回来：表的整体尺寸、caption 的位置与高度、跨行 / 跨列单元格的尺寸、五列的宽度、三行正文的高度。
// 合并边框（collapse）时 border-spacing 不起作用，滑块被禁用。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/17_tables";

struct State {
    kui::Document* doc = nullptr;
    std::string collapse = "separate";
    int spacing = 2;
    std::string side = "top";
    std::string layout = "auto";
    int pad = 4;
    bool zebra = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string num(float value) { return std::to_string(rounded(value)); }

// 读引擎排好版之后的真实结果。
void refresh() {
    const kui::Rect table = byId("tbl")->boundingClientRect();
    const kui::Rect cap = byId("cap")->boundingClientRect();
    setText("rTable", num(table.width) + " × " + num(table.height));
    setText("rCaption", "y " + num(cap.y - table.y) + "  h " + num(cap.height));
    setText("rRowspan", num(byId("hTeam")->boundingClientRect().height));
    setText("rColspan", num(byId("hQ1")->boundingClientRect().width));
    static const char* const kCols[] = {"hTeam", "hQ1p", "hQ1a", "hQ2p", "hQ2a"};
    std::string cols;
    for (const char* id : kCols) {
        if (!cols.empty()) cols += " · ";
        cols += num(byId(id)->boundingClientRect().width);
    }
    setText("rCols", cols);
    static const char* const kRows[] = {"r1", "r2", "r3"};
    std::string rows;
    for (const char* id : kRows) {
        if (!rows.empty()) rows += " · ";
        rows += num(byId(id)->boundingClientRect().height);
    }
    setText("rRows", rows);
}

// 把状态写成 #tbl 的内联样式与类，再读回来。
void update() {
    auto* table = byId("tbl");
    const bool collapsed = g.collapse == "collapse";
    table->style()->setProperty("border-collapse", g.collapse);
    table->style()->setProperty("border-spacing", std::to_string(g.spacing) + "px");
    table->style()->setProperty("caption-side", g.side);
    table->style()->setProperty("table-layout", g.layout);
    table->style()->setProperty("--pad", std::to_string(g.pad) + "px");
    table->setClassName(g.zebra ? "tbl zebra" : "tbl");
    if (collapsed) byId("spacing")->setAttribute("disabled", "");
    else byId("spacing")->removeAttribute("disabled");
    setText("css", collapsed ? "collapse" : "separate · spacing " + std::to_string(g.spacing) + "px");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Tables",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("collapse")->addEventListener("change", [](kui::Event&) {
        g.collapse = kui::examples::controlValue(byId("collapse"));
        update();
    });
    byId("spacing")->addEventListener("input", [](kui::Event&) {
        g.spacing = std::atoi(kui::examples::controlValue(byId("spacing")).c_str());
        setText("spacingValue", std::to_string(g.spacing) + "px");
        update();
    });
    byId("side")->addEventListener("change", [](kui::Event&) {
        g.side = kui::examples::controlValue(byId("side"));
        update();
    });
    byId("layout")->addEventListener("change", [](kui::Event&) {
        g.layout = kui::examples::controlValue(byId("layout"));
        update();
    });
    byId("pad")->addEventListener("input", [](kui::Event&) {
        g.pad = std::atoi(kui::examples::controlValue(byId("pad")).c_str());
        setText("padValue", std::to_string(g.pad) + "px");
        update();
    });
    byId("zebra")->addEventListener("change", [](kui::Event&) {
        g.zebra = kui::examples::controlChecked(byId("zebra"));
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

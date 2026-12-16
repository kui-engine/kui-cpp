// 列表：左边是一个无序列表 #ul 与一个有序列表 #ol，第二项里各有一个嵌套的子列表（勾上 Nested lists 才显示）。右边的下拉把 list-style-type（圆点 / 数字 / 字母 / 罗马数字 / 无）
// 写成两个列表各自的内联样式、list-style-position（outside / inside）写给两个列表，滑块与复选框把 start 与 reversed 写成 #ol 的属性。
// 列表标记（圆点、数字、字母）不在 DOM 里，宿主读不到它们本身，读的是它们撑出来的真实布局：每个列表第一项的文字离列表左边多远（outside 是固定的 padding，
// inside 要再加上标记的宽度）、嵌套列表的文字比外层文字缩进多少、两个列表的高度。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/18_lists";

struct State {
    kui::Document* doc = nullptr;
    std::string ulType = "disc";
    std::string olType = "decimal";
    std::string position = "outside";
    int start = 1;
    bool reversed = false;
    bool nested = false;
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
    setText("rUl", num(byId("ulT")->boundingClientRect().x - byId("ul")->boundingClientRect().x));
    setText("rOl", num(byId("olT")->boundingClientRect().x - byId("ol")->boundingClientRect().x));
    if (g.nested) {
        setText("rNest", num(byId("ulNT")->boundingClientRect().x - byId("ulB")->boundingClientRect().x) + " · " +
                             num(byId("olNT")->boundingClientRect().x - byId("olB")->boundingClientRect().x));
    } else {
        setText("rNest", "-");
    }
    setText("rHeights", num(byId("ul")->boundingClientRect().height) + " · " + num(byId("ol")->boundingClientRect().height));
}

// 把状态写成两个列表的内联样式与 #ol 的属性，再读回来。
void update() {
    auto* ul = byId("ul");
    auto* ol = byId("ol");
    ul->style()->setProperty("list-style-type", g.ulType);
    ol->style()->setProperty("list-style-type", g.olType);
    ul->style()->setProperty("list-style-position", g.position);
    ol->style()->setProperty("list-style-position", g.position);
    ol->setAttribute("start", std::to_string(g.start));
    if (g.reversed) ol->setAttribute("reversed", "");
    else ol->removeAttribute("reversed");
    byId("lists")->setClassName(g.nested ? "cols nested" : "cols");
    // 引擎缺陷的绕开（已登记 T-BUG-OL-START-AND-REVERSED-ATTRIBUTE-CHANGES-DO-NOT-UPDATE-THE-LIST-MARKERS）：运行中只改 start / reversed，标记不更新，
    // 直到列表重建盒子；所以让 #ol 临时 display: none 再恢复一次，中间读一次几何让引擎真的排一次版。
    ol->style()->setProperty("display", "none");
    (void)ol->boundingClientRect();
    ol->style()->setProperty("display", "block");
    std::string css = g.ulType + " · " + g.olType + " · " + g.position;
    if (g.start != 1) css += " · start " + std::to_string(g.start);
    if (g.reversed) css += " · reversed";
    setText("css", css);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Lists",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("ulType")->addEventListener("change", [](kui::Event&) {
        g.ulType = kui::examples::controlValue(byId("ulType"));
        update();
    });
    byId("olType")->addEventListener("change", [](kui::Event&) {
        g.olType = kui::examples::controlValue(byId("olType"));
        update();
    });
    byId("position")->addEventListener("change", [](kui::Event&) {
        g.position = kui::examples::controlValue(byId("position"));
        update();
    });
    byId("start")->addEventListener("input", [](kui::Event&) {
        g.start = std::atoi(kui::examples::controlValue(byId("start")).c_str());
        setText("startValue", std::to_string(g.start));
        update();
    });
    byId("reversed")->addEventListener("change", [](kui::Event&) {
        g.reversed = kui::examples::controlChecked(byId("reversed"));
        update();
    });
    byId("nested")->addEventListener("change", [](kui::Event&) {
        g.nested = kui::examples::controlChecked(byId("nested"));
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

// CSS 变量：页面里的 #scope 是一块「小应用预览」，--primary / --primary-dark / --bg / --surface / --text / --radius / --gap 定义在它自己身上，
// 卡片、色板、按钮、备注都用 var() 读它们（按钮圆角是 calc(var(--radius) / 2)，备注颜色是 var(--missing, #f59e0b)，--missing 没有定义，走备用值）。
// 右边的下拉与滑块把调色板（pal-* 类重新定义 --primary / --primary-dark）、圆角、间距（内联自定义属性 --radius / --gap）写给 #scope，勾上 Dark scope 加 theme-dark 类
// （那个类在子树上重新定义同一批变量）。左边的读数是引擎解析 var() 之后的结果：卡片内容离卡片左边多远（= --gap）、卡片与按钮的圆角、按钮底色、备注颜色。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/16_css_variables";

struct State {
    kui::Document* doc = nullptr;
    std::string palette = "blue";
    int radius = 12;
    int gap = 16;
    bool dark = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 引擎解析 var() 之后的真实结果。
void refresh() {
    const float inset = byId("pvTitle")->boundingClientRect().x - byId("pvCard")->boundingClientRect().x;
    setText("vGap", std::to_string(static_cast<int>(std::lround(inset))) + "px");
    setText("vRadius", byId("pvCard")->computedStylePropertyValue("border-top-left-radius"));
    setText("vBtnRadius", byId("pvBtn")->computedStylePropertyValue("border-top-left-radius"));
    setText("vPrimary", byId("pvBtn")->computedStylePropertyValue("background-color"));
    setText("vNote", byId("pvNote")->computedStylePropertyValue("color"));
}

// 把状态写给 #scope：类名决定调色板与深浅，内联自定义属性决定圆角与间距。
void update() {
    std::string classes = "scope";
    if (g.dark) classes += " theme-dark";
    if (g.palette != "blue") classes += " pal-" + g.palette;
    auto* scope = byId("scope");
    scope->setClassName(classes);
    scope->style()->setProperty("--radius", std::to_string(g.radius) + "px");
    scope->style()->setProperty("--gap", std::to_string(g.gap) + "px");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — CSS Variables",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("palette")->addEventListener("change", [](kui::Event&) {
        g.palette = kui::examples::controlValue(byId("palette"));
        update();
    });
    byId("radius")->addEventListener("input", [](kui::Event&) {
        g.radius = std::atoi(kui::examples::controlValue(byId("radius")).c_str());
        setText("radiusValue", std::to_string(g.radius) + "px");
        update();
    });
    byId("gap")->addEventListener("input", [](kui::Event&) {
        g.gap = std::atoi(kui::examples::controlValue(byId("gap")).c_str());
        setText("gapValue", std::to_string(g.gap) + "px");
        update();
    });
    byId("darkScope")->addEventListener("change", [](kui::Event&) {
        g.dark = kui::examples::controlChecked(byId("darkScope"));
        update();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值（预览区自己的变量不受它影响）。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

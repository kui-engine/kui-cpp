// @import：一张样式表把别的 CSS 文件拉进来，被拉进来的规则排在它自己的规则前面。示例卡片 #card 的样子写在四个随示例分发的 CSS 文件里（与页面同一个目录）：import-base.css 是底子，
// import-ocean.css / import-forest.css / import-sunset.css 各给一个主题类（theme-ocean / theme-forest / theme-sunset）换颜色、圆角和标题字号；页面样式表最前面用四行 @import 把它们拉进来。
// 下拉给 #card 换主题类，复选框加上 sharp 类（`.imp-card.sharp { border-radius: 2px; }` 写在 @import 后面，与主题文件里的规则优先级相同，后写的赢）。
// 宿主读引擎算出来的计算值：内边距（来自 import-base.css）、边框颜色、圆角、标题字号（来自主题文件）——数字是引擎真的读了那些文件之后的结果。
// 页面和四个 CSS 文件都在同目录（各语言共用），运行期一起放在 assets/<条目 id>/ 下；页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/styling/11_import_rule";

struct State {
    kui::Document* doc = nullptr;
    std::string theme = "none";
    bool sharp = false;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 选中的主题 + sharp 开关 → #card 的 class 属性。
std::string cardClass() {
    std::string text = "imp-card";
    if (g.theme != "none") text += " theme-" + g.theme;
    if (g.sharp) text += " sharp";
    return text;
}

// 读引擎算出来的计算值。
void refresh() {
    auto* card = byId("card");
    setText("rPad", card->computedStylePropertyValue("padding-top"));
    setText("rBorder", card->computedStylePropertyValue("border-top-color"));
    setText("rRadius", card->computedStylePropertyValue("border-top-left-radius"));
    setText("rTitle", byId("impName")->computedStylePropertyValue("font-size"));
}

void update() {
    const std::string text = cardClass();
    byId("card")->setAttribute("class", text);
    setText("classText", "class=\"" + text + "\"");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — @import",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("theme")->addEventListener("change", [](kui::Event&) {
        g.theme = kui::examples::controlValue(byId("theme"));
        update();
    });
    byId("sharp")->addEventListener("change", [](kui::Event&) {
        g.sharp = kui::examples::controlChecked(byId("sharp"));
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

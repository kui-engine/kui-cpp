// 颜色写法试验场：#sw 是色块，它的 background-color 由下拉（预设）或输入框（自己键入）写成内联样式；色块压在左白右黑两半底色上，带透明度的颜色能看出透出了什么。
// 宿主每次先清掉旧的内联 background-color 再写新的：写完读回内联声明——合法的颜色会留在声明里，不合法的（#12、notacolor）被引擎丢掉，读回是空的；
// 再读引擎解析后的计算值（hex / 命名色 / hsl() 都归一成 rgb() 或 rgba()，transparent 是 rgba(0, 0, 0, 0)，currentcolor 取色块自己的 color）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/styling/03_color_formats";

struct State {
    kui::Document* doc = nullptr;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 色块的内联声明里现在有没有 background-color：原生 API 读回 CSSValue（isValid 判断有没有），Wrapper 读回字符串（空串就是没有）。
bool hasInlineColor(kui::Element* element) {
#ifdef KUI_CPP_WRAPPER
    return !element->style()->getPropertyValue("background-color").empty();
#else
    return element->style()->getPropertyValue("background-color").isValid();
#endif
}

// 把一段文字写成色块的 background-color，再读回声明与计算值。
void apply(const std::string& text) {
    auto* sw = byId("sw");
    sw->style()->removeProperty("background-color");
    sw->style()->setProperty("background-color", text);
    setText("rValid", hasInlineColor(sw) ? "yes" : "no (dropped)");
    setText("rComputed", sw->computedStylePropertyValue("background-color"));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Color Formats",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    apply(kui::examples::controlValue(byId("cin")));

    // 下拉选一个预设：把预设写进输入框（不触发 input），再应用。
    byId("preset")->addEventListener("change", [](kui::Event&) {
        const std::string text = kui::examples::controlValue(byId("preset"));
        kui::examples::setControlValue(byId("cin"), text);
        apply(text);
    });
    // 输入框每键入一个字符就应用一次。
    byId("cin")->addEventListener("input", [](kui::Event&) {
        apply(kui::examples::controlValue(byId("cin")));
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

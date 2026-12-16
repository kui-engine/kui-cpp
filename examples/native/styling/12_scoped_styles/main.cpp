// 把一条样式限定在一个组件里：KUI 没有 Shadow DOM，也没有 <style scoped>，靠的是选择器本身——后代选择器加组件类名、CSS 嵌套、嵌套里用 & 指代外层。
// 页面里三个组件（.widget-a / -b / -c）用同样的类名 .title / .body，各自的规则只写在自己的类名下面（A 用后代选择器、B 用嵌套、C 用嵌套加 &），所以外观各不相同、互不影响。
// 「再写一条规则」：下拉选一种写法和一个组件，宿主把它写成 <style id="scopeRule"> 里的一条规则，给 .title 加 `opacity: 0.5` 做标记，再读引擎算出来的三个 .title 的计算值：
// 没限定作用域的 `.title { … }` 会漏进每个组件，加了组件类名的写法只影响被选中的那一个。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/styling/12_scoped_styles";

struct State {
    kui::Document* doc = nullptr;
    std::string form = "none";
    std::string target = "a";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 选中的写法 + 组件 → 一条规则的文字（没有额外规则时是空串）。
std::string ruleText() {
    const std::string widget = ".widget-" + g.target;
    const std::string mark = "opacity: 0.5";
    if (g.form == "bare") return ".title { " + mark + " }";
    if (g.form == "prefix") return widget + " .title { " + mark + " }";
    if (g.form == "child") return widget + " > .title { " + mark + " }";
    if (g.form == "nest") return widget + " { .title { " + mark + " } }";
    if (g.form == "amp") return widget + " { & .title { " + mark + " } }";
    if (g.form == "where") return ":where(" + widget + ") .title { " + mark + " }";
    return "";
}

// 某个组件的 .title 被标记了（opacity 计算值是 0.5）吗。
std::string titleState(const char* id) { return byId(id)->computedStylePropertyValue("opacity") == "0.5" ? "faded" : "normal"; }

// 把规则写成 <style id="scopeRule">，再读三个 .title 的计算值。
void update() {
    const std::string rule = ruleText();
    byId("scopeRule")->setTextContent(rule);
    setText("ruleText", rule.empty() ? "(no extra rule)" : rule);
    setText("rA", titleState("ta"));
    setText("rB", titleState("tb"));
    setText("rC", titleState("tc"));
}

void bindSelect(const char* id, std::string State::*member) {
    byId(id)->addEventListener("change", [id, member](kui::Event&) {
        g.*member = kui::examples::controlValue(byId(id));
        update();
    });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Scoped Styles",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    bindSelect("form", &State::form);
    bindSelect("target", &State::target);

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

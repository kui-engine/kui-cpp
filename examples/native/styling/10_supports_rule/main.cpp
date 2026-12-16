// @supports：引擎认识括号里的写法时，里面的规则才生效；不认识（属性名不存在、值不合法）就整条跳过。
// 左边是页面样式表里自己写的八条 @supports，每一条成立时把对应那一行的小圆点（#d0…#d7）的 opacity 从 0.35 变成 1，宿主读引擎算出来的计算值写出 Supported / Not supported；
// 右边「试一个条件」：下拉或输入框给出一个完整的条件（可以用 and / or / not 组合，也可以写 selector(…)），宿主写成 <style id="supRule"> 里的一条规则
// `@supports <条件> { #supProbe { opacity: 1 } }`，再读 #supProbe 的计算值——1 就是引擎认识，所以结果是引擎真实求值的，不是写死的字。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/styling/10_supports_rule";

struct State {
    kui::Document* doc = nullptr;
    std::string condition = "(display: grid)";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

kui::Element* byId(const std::string& id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 某个小圆点的 opacity 是 1，就是它那条 @supports 成立了。
bool supported(const std::string& id) { return byId(id)->computedStylePropertyValue("opacity") == "1"; }

// 读引擎求值之后的真实结果：页面自己的八条 @supports，以及右边试的那一条。
void refresh() {
    for (int i = 0; i < 8; ++i) {
        const std::string index = std::to_string(i);
        byId("s" + index)->setTextContent(supported("d" + index) ? "Supported" : "Not supported");
    }
    setText("rResult", supported("supProbe") ? "Supported" : "Not supported");
}

// 把条件写成 <style id="supRule"> 里的 @supports 规则，再读回来。
void apply() {
    byId("supRule")->setTextContent("@supports " + g.condition + " { #supProbe { opacity: 1 } }");
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — @supports",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    apply();

    // 下拉选一个例子：把它写进输入框（不触发 input），再应用。
    byId("preset")->addEventListener("change", [](kui::Event&) {
        g.condition = kui::examples::controlValue(byId("preset"));
        kui::examples::setControlValue(byId("sup"), g.condition);
        apply();
    });
    // 输入框每键入一个字符就应用一次。
    byId("sup")->addEventListener("input", [](kui::Event&) {
        g.condition = kui::examples::controlValue(byId("sup"));
        apply();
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

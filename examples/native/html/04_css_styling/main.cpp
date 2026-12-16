// CSS 样式：选择器怎么选中元素、层叠怎么选出赢家。左边的示例文档自己就是用选择器上色的（:nth-child 的奇偶底色、:first-child / :last-child 的左边条、[data-status] 属性选择器、
// 后代 / 子代选择器）。右边「Style rule」让你输入一个选择器（或从下拉里挑一个例子），宿主把它写成 <style id="live"> 里的一条规则「#doc <选择器> { 琥珀色底 }」——
// 逗号分隔的每一段各自加上 #doc 前缀——由引擎自己的样式解析去匹配（不是 querySelectorAll）；写完之后宿主读文档里每个元素的计算背景色，数出有几个变成了琥珀色
// （琥珀色取自页面里那一小块参照色 #amber 的计算值）。解析不了的选择器写进样式表也不会匹配任何元素，所以数出来是 0。
// 「Cascade」：同一段文字 #spec 上有四种来源的 color——p 规则、.hot 规则、#spec 规则（源码里按特异性从高到低的反序写）、style 属性，外加给 p 规则加 !important；
// 五个复选框各开关一次（给 #casc 加减 on-tag / on-class / on-id / imp 类，style 属性用内联样式），宿主读 #spec 的计算颜色，对着每个复选框前面的色板找出赢家。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/04_css_styling";

kui::Document* g_doc = nullptr;

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// querySelectorAll 的返回值在原生 API 里是 RefPtr<NodeList>（元素是 Node*），在 Wrapper 里是 vector<RefPtr<Element>>：这里按元素逐个调用 fn。
template <typename Fn>
void forEachMatch(const kui::Element* scope, const std::string& selector, Fn fn) {
    auto list = scope->querySelectorAll(selector);
#ifdef KUI_CPP_WRAPPER
    for (const auto& element : list) fn(element.get());
#else
    for (const auto& node : *list) {
        if (node->isElement()) fn(static_cast<kui::Element*>(node.get()));
    }
#endif
}

std::string trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

// 逗号分隔的每一段都加上 #doc 前缀，让规则只作用在示例文档里。
std::string scoped(const std::string& selector) {
    std::string out;
    std::size_t start = 0;
    while (start <= selector.size()) {
        std::size_t comma = selector.find(',', start);
        if (comma == std::string::npos) comma = selector.size();
        const std::string part = trimmed(selector.substr(start, comma - start));
        if (!part.empty()) out += (out.empty() ? "" : ", ") + std::string("#doc ") + part;
        start = comma + 1;
    }
    return out;
}

// 文档里有几个元素（#doc 的后代，不含 #doc 自己）的计算背景色等于参照的琥珀色。
int countAmber() {
    const std::string amber = std::string(byId("amber")->computedStylePropertyValue("background-color"));
    int count = 0;
    auto check = [&](kui::Element* element) {
        if (std::string(element->computedStylePropertyValue("background-color")) == amber) ++count;
    };
    forEachMatch(byId("doc"), "*", check);
    return count;
}

void applyRule() {
    const std::string selector = trimmed(kui::examples::controlValue(byId("sel")));
    const std::string rule = scoped(selector);
    if (rule.empty()) {
        setText("live", "");
        setText("query", "/* no rule written */");
        setText("countText", "No rule yet");
        return;
    }
    const std::string css = rule + " { background-color: #f59e0b; color: #1c1405; }";
    setText("live", css);
    setText("query", css);
    const int count = countAmber();
    setText("countText", std::to_string(count) + (count == 1 ? " element styled" : " elements styled"));
}

// 五种来源 / 开关：给 #casc 加减开关类、给 #spec 写或去掉内联 color，再读 #spec 的计算颜色找赢家。
void applyCascade() {
    std::string classes = "casc";
    if (kui::examples::controlChecked(byId("tagOn"))) classes += " on-tag";
    if (kui::examples::controlChecked(byId("classOn"))) classes += " on-class";
    if (kui::examples::controlChecked(byId("idOn"))) classes += " on-id";
    if (kui::examples::controlChecked(byId("impOn"))) classes += " imp";
    byId("casc")->setClassName(classes);
    auto* spec = byId("spec");
    if (kui::examples::controlChecked(byId("inlineOn"))) spec->style()->setProperty("color", "#ef4444");
    else spec->style()->removeProperty("color");

    const std::string color = std::string(spec->computedStylePropertyValue("color"));
    struct Entry { const char* swatch; const char* name; };
    const Entry entries[] = {
        {"swTag", "p rule"}, {"swClass", ".hot rule"}, {"swId", "#spec rule"}, {"swInline", "style attribute"}, {"swImp", "p rule with !important"},
    };
    std::string winner = "no rule applies";
    for (const auto& entry : entries) {
        if (std::string(byId(entry.swatch)->computedStylePropertyValue("color")) == color) {
            winner = entry.name;
            break;
        }
    }
    setText("winner", winner);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — CSS Styling",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    applyCascade();

    // 选择器输入框：每敲一个字就重写一次规则；下拉里挑一个例子 = 把它放进输入框再写规则。
    doc->getElementById("sel")->addEventListener("input", [](kui::Event&) { applyRule(); });
    doc->getElementById("preset")->addEventListener("change", [](kui::Event&) {
        const std::string selector = kui::examples::controlValue(byId("preset"));
        if (selector.empty()) return;
        kui::examples::setControlValue(byId("sel"), selector);
        applyRule();
    });

    for (const char* id : {"tagOn", "classOn", "idOn", "inlineOn", "impOn"}) {
        doc->getElementById(id)->addEventListener("change", [](kui::Event&) { applyCascade(); });
    }

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

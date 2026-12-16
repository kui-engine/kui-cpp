// 选择器查询：#sandbox 里是一份库存清单（带 id、class、data-kind 的 li 与里面的 span），文本框里写一个 CSS 选择器，
// Query all 用 Element::querySelectorAll 找出 #sandbox 里的全部匹配、Query first 用 querySelector 只找第一个；命中的元素加 hit 类
// （第一个再加 first 类），宿主把个数与命中项的名字（有 id 用 id，没有就用文字）显示出来。下面的预设按钮往文本框放常见写法
// （类、id、复合、:nth-child、属性、子代组合器）并直接 Query all；最后一个是写不全的选择器：KUI 对解析不了的选择器不报错，
// 只是什么都匹配不到。每次查询记一行日志。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；
// 本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/advanced/09_querySelector";
constexpr std::size_t kLogLines = 6;

struct State {
    kui::Document* doc = nullptr;
    int seq = 1;                   // 日志行的序号（#1 start）
    std::vector<std::string> log;
};

State g;

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// 日志最新的在最上面，只留最近 kLogLines 行。
void pushLog(const std::string& reason) {
    g.log.insert(g.log.begin(), "#" + std::to_string(++g.seq) + " " + reason);
    if (g.log.size() > kLogLines) g.log.pop_back();
    std::string joined;
    for (std::size_t i = 0; i < g.log.size(); ++i) joined += (i ? "\n" : "") + g.log[i];
    setText("log", joined);
}

// querySelectorAll 的返回值在原生 API 里是 RefPtr<NodeList>（元素是 Node*），在 Wrapper 里是 vector<RefPtr<Element>>：
// 这里按元素逐个调用 fn。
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

// 命中项的名字：有 id 用 id（#sandbox 里的 li），没有就用文字（比如 .qty 的数字）。
std::string labelOf(kui::Element* element) {
    const std::string id = element->getAttribute("id");
    return id.empty() ? std::string(element->textContent()) : id;
}

// 去掉上一次查询留下的高亮。
void clearHits() {
    auto* sandbox = g.doc->getElementById("sandbox");
    std::vector<kui::Element*> hits;
    forEachMatch(sandbox, ".hit", [&](kui::Element* element) { hits.push_back(element); });
    for (auto* element : hits) {
        element->removeClass("hit");
        element->removeClass("first");
    }
}

// 在 #sandbox 里查：all 用 querySelectorAll，否则用 querySelector（只有第一个）；命中的加 hit，第一个再加 first。
void run(bool all) {
    const std::string selector = kui::examples::controlValue(g.doc->getElementById("selector"));
    auto* sandbox = g.doc->getElementById("sandbox");
    clearHits();
    std::vector<kui::Element*> hits;
    if (all) {
        forEachMatch(sandbox, selector, [&](kui::Element* element) { hits.push_back(element); });
    } else if (auto* first = sandbox->querySelector(selector)) {
        hits.push_back(first);
    }
    std::string names;
    for (std::size_t i = 0; i < hits.size(); ++i) {
        hits[i]->addClass("hit");
        if (i == 0) hits[i]->addClass("first");
        names += (i ? ", " : "") + labelOf(hits[i]);
    }
    setText("count", std::to_string(hits.size()) + (hits.size() == 1 ? " match" : " matches"));
    setText("hits", hits.empty() ? std::string("(none)") : names);
    pushLog(std::string(all ? "query all: " : "query first: ") + selector + " -> " + std::to_string(hits.size()));
}

// 预设：把选择器放进文本框，并直接 Query all。
void chip(const char* selector) {
    kui::examples::setControlValue(g.doc->getElementById("selector"), selector);
    run(true);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Query Selectors",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.log.push_back("#1 start");

    doc->getElementById("queryAllBtn")->addEventListener("click", [](kui::Event&) { run(true); });
    doc->getElementById("queryOneBtn")->addEventListener("click", [](kui::Event&) { run(false); });
    doc->getElementById("chipFruit")->addEventListener("click", [](kui::Event&) { chip(".fruit"); });
    doc->getElementById("chipId")->addEventListener("click", [](kui::Event&) { chip("#carrot"); });
    doc->getElementById("chipNew")->addEventListener("click", [](kui::Event&) { chip("li.new"); });
    doc->getElementById("chipOdd")->addEventListener("click", [](kui::Event&) { chip("li:nth-child(odd)"); });
    doc->getElementById("chipAttr")->addEventListener("click", [](kui::Event&) { chip("[data-kind=\"veg\"]"); });
    doc->getElementById("chipChild")->addEventListener("click", [](kui::Event&) { chip(".item > .qty"); });
    doc->getElementById("chipBroken")->addEventListener("click", [](kui::Event&) { chip("li["); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

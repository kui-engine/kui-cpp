// innerHTML 操作：文本框里的同一段文字，既可以当标记写进 #target（Set innerHTML：解析成元素、替换子节点），也可以当纯文本写进去
// （Set textContent：标签原样显示），还可以解析后追加到末尾（Append，insertAdjacentHTML("beforeend")），或者清空。每次写完，
// 宿主都把 #target 的 innerHTML（解析器造出来的标记，坏标记会被修好）与 textContent 读回页面。四个预设按钮往文本框里放
// 合法标记、不合法标记（没闭合的标签）、转义过的文字或空串。每次操作记一行日志。页面是同目录的 page.html（各语言共用），
// 页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/advanced/08_inner_html";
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

std::string markup() { return kui::examples::controlValue(g.doc->getElementById("markup")); }

// 把 #target 现在的 innerHTML 与 textContent 读回页面（空的写 (empty)）。
void refresh() {
    auto* target = g.doc->getElementById("target");
    if (!target) return;
    const std::string html = target->innerHTML();
    const std::string text = target->textContent();
    setText("readback", html.empty() ? "(empty)" : html);
    setText("plain", text.empty() ? "(empty)" : text);
}

// 预设：往文本框放一段文字（不触发任何写入，点 Set 才写）。
void preset(const char* name, const std::string& text) {
    kui::examples::setControlValue(g.doc->getElementById("markup"), text);
    pushLog(std::string("preset: ") + name);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — innerHTML Manipulation",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.log.push_back("#1 start");
    refresh();

    doc->getElementById("presetValid")->addEventListener("click", [](kui::Event&) {
        preset("valid", "<b>Bold</b>, <i>italic</i> and a <a href=\"#\">link</a>.<ul><li>one</li><li>two</li></ul>");
    });
    // 没闭合的标签：解析器会把它们补全（读回的 innerHTML 里能看到补出来的闭合标签）。
    doc->getElementById("presetBroken")->addEventListener("click", [](kui::Event&) {
        preset("broken", "<p>Unclosed <b>bold <i>both</p><span>after</span>");
    });
    doc->getElementById("presetEscaped")->addEventListener("click", [](kui::Event&) {
        preset("escaped", "&lt;b&gt;not bold&lt;/b&gt; &amp; &copy; 2026");
    });
    doc->getElementById("presetEmpty")->addEventListener("click", [](kui::Event&) { preset("empty", ""); });

    doc->getElementById("setHtmlBtn")->addEventListener("click", [](kui::Event&) {
        const std::string text = markup();
        g.doc->getElementById("target")->setInnerHTML(text);
        refresh();
        pushLog("set innerHTML: " + std::to_string(text.size()) + " bytes");
    });
    doc->getElementById("setTextBtn")->addEventListener("click", [](kui::Event&) {
        const std::string text = markup();
        g.doc->getElementById("target")->setTextContent(text);
        refresh();
        pushLog("set textContent: " + std::to_string(text.size()) + " bytes");
    });
    doc->getElementById("appendBtn")->addEventListener("click", [](kui::Event&) {
        const std::string text = markup();
        g.doc->getElementById("target")->insertAdjacentHTML("beforeend", text);
        refresh();
        pushLog("append: " + std::to_string(text.size()) + " bytes");
    });
    doc->getElementById("clearBtn")->addEventListener("click", [](kui::Event&) {
        g.doc->getElementById("target")->setInnerHTML("");
        refresh();
        pushLog("clear");
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

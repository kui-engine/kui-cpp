// 读取计算样式：页面里的 #target 用百分比、rem / em 和 var() 写样式，宿主用 getComputedStyle(el).getPropertyValue(name)（原生 API
// 叫 computedStylePropertyValue）把它的计算值读出来列在表里——百分比变成 px、auto 的高度变成算出来的 px、rem / em 变成 px、var() 变成 rgb。右边的控件
// 改 #target 的内联样式（宽度、字号、内边距、颜色取自哪个语义色），每改一次、以及切换明暗主题之后，宿主都重新读一遍（也可以点 Read again 手动重读）；每次改动记一行
// 日志。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cstdlib>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/advanced/07_computed_styles";
constexpr std::size_t kLogLines = 6;

struct State {
    kui::Document* doc = nullptr;
    int seq = 1;                   // 日志行的序号（#1 start）
    std::string width = "60%";     // 页面里「写的是什么」：宿主改的每一项都记在这里
    std::string fontSize = "1.5rem";
    std::string padding = "16px";
    std::string tint = "accent";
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

// #target 现在的计算值（getComputedStyle(el).getPropertyValue）。
std::string computed(const char* property) {
    auto* target = g.doc->getElementById("target");
    return target ? std::string(target->computedStylePropertyValue(property)) : std::string();
}

// 「写的是什么」那一行：宽度、字号、内边距、颜色，都是百分比 / 相对单位 / var()，表里读出来的才是计算值。
void showWritten() {
    setText("written", "width: " + g.width + "; height: auto; font-size: " + g.fontSize + "; padding: " + g.padding +
                           "; color: var(--kx-" + g.tint + ");");
}

// 把表里的「computed」一列重新读一遍。
void refresh() {
    setText("cpWidth", computed("width"));
    setText("cpHeight", computed("height"));
    setText("cpFont", computed("font-size"));
    setText("cpPad", computed("padding-left"));
    setText("cpColor", computed("color"));
    setText("cpBg", computed("background-color"));
}

void setStyle(const char* property, const std::string& value) {
    if (auto* target = g.doc->getElementById("target")) target->style()->setProperty(property, value);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Reading Computed Styles",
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

    // 表里是读的那一刻的快照（比如窗口缩放以后宽度的百分比会变成别的像素），Read again 重新读一遍。
    doc->getElementById("readBtn")->addEventListener("click", [](kui::Event&) {
        refresh();
        pushLog("read");
    });

    doc->getElementById("width")->addEventListener("input", [](kui::Event&) {
        const std::string percent = kui::examples::controlValue(g.doc->getElementById("width")) + "%";
        g.width = percent;
        setStyle("width", percent);
        setText("widthValue", percent);
        showWritten();
        refresh();
        pushLog("width: " + percent);
    });

    doc->getElementById("fontSize")->addEventListener("change", [](kui::Event&) {
        const std::string size = kui::examples::controlValue(g.doc->getElementById("fontSize"));
        g.fontSize = size;
        setStyle("font-size", size);
        showWritten();
        refresh();
        pushLog("font-size: " + size);
    });

    doc->getElementById("padding")->addEventListener("change", [](kui::Event&) {
        const std::string padding = kui::examples::controlValue(g.doc->getElementById("padding"));
        g.padding = padding;
        setStyle("padding", padding);
        showWritten();
        refresh();
        pushLog("padding: " + padding);
    });

    // 颜色取自哪个语义色：文字、边框用 var(--kx-<名>)，背景用 var(--kx-<名>-soft)，页面里都是 var()，计算后才变成 rgb。
    doc->getElementById("tint")->addEventListener("change", [](kui::Event&) {
        const std::string tint = kui::examples::controlValue(g.doc->getElementById("tint"));
        setStyle("color", "var(--kx-" + tint + ")");
        setStyle("border-color", "var(--kx-" + tint + ")");
        setStyle("background-color", "var(--kx-" + tint + "-soft)");
        g.tint = tint;
        showWritten();
        refresh();
        pushLog("tint: " + tint);
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值；换主题之后计算色跟着变，所以重新读一遍。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
        refresh();
        pushLog(std::string("theme: ") + (dark ? "light" : "dark"));
    });

    return kui::Platform::run();
}

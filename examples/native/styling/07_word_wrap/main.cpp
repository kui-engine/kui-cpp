// 文字在盒子里怎么换行、放不下怎么办：#wbox 是被切换的盒子（宽度由滑块定，字号 13px、行高 20px 写死，所以行数 = 内容高度 ÷ 20）。控件改 overflow-wrap / word-break / white-space，
// 以及「放不下时」的处理（全部显示 / overflow: hidden / 再加 text-overflow: ellipsis / max-height 截成两行）。
// 宿主把这些写成内联样式，再读引擎排好版之后的真实结果：一共排了几行、文字是否比盒子宽（scrollWidth）、是否比盒子高（scrollHeight）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/styling/07_word_wrap";

struct State {
    kui::Document* doc = nullptr;
    std::string sample = "prose";
    int width = 200;
    std::string wrap = "normal";
    std::string brk = "normal";
    std::string space = "normal";
    std::string cut = "show";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

std::string num(int value) { return std::to_string(value); }

// 三个样例文字：短单词（正常换行）、整段只有一个超长单词、整段只有一长串校验码。
std::string sampleText(const std::string& key) {
    if (key == "word") return "Supercalifragilisticexpialidocious";
    if (key == "hash") return "a3f9c2e8b1d04567a3f9c2e8b1d04567a3f9c2e8b1d04567";
    return "The quick brown fox jumps over the lazy dog while the sun sets slowly behind the hills.";
}

// 读引擎排好版之后的真实结果：scrollHeight 含上下内边距各 8px，行数 = (scrollHeight - 16) / 20。
void refresh() {
    auto* box = byId("wbox");
    const int scrollW = rounded(box->scrollWidth());
    const int clientW = rounded(box->clientWidth());
    const int scrollH = rounded(box->scrollHeight());
    const int clientH = rounded(box->clientHeight());
    setText("rLines", num(rounded((static_cast<float>(scrollH) - 16.0f) / 20.0f)));
    setText("rWide", scrollW > clientW ? "yes, by " + num(scrollW - clientW) + " px" : "no");
    setText("rTall", scrollH > clientH ? "yes, by " + num(scrollH - clientH) + " px" : "no");
}

// 把状态写成内联样式，再读回来。
void update() {
    auto* box = byId("wbox");
    box->setTextContent(sampleText(g.sample));
    auto* style = box->style();
    style->setProperty("width", num(g.width) + "px");
    style->setProperty("overflow-wrap", g.wrap);
    style->setProperty("word-break", g.brk);
    style->setProperty("white-space", g.space);
    style->setProperty("overflow", g.cut == "show" ? "visible" : "hidden");
    style->setProperty("text-overflow", g.cut == "ellipsis" ? "ellipsis" : "clip");
    style->setProperty("max-height", g.cut == "clamp" ? "58px" : "none");
    refresh();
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
        .title  = "KUI — Word Wrap",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    bindSelect("sample", &State::sample);
    bindSelect("wrap", &State::wrap);
    bindSelect("brk", &State::brk);
    bindSelect("space", &State::space);
    bindSelect("cut", &State::cut);
    byId("width")->addEventListener("input", [](kui::Event&) {
        g.width = std::atoi(kui::examples::controlValue(byId("width")).c_str());
        setText("widthVal", num(g.width) + " px");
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

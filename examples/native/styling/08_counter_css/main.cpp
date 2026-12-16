// CSS 计数器：左边是编号步骤（counter-reset 起始值、counter-increment 步长、counter(名字, 样式) 画出十进制 / 补零 / 罗马数字 / 字母），右边是文档大纲（嵌套列表用 counters() 画 1、1.1、2 这样的层级编号）。
// 生成的编号文字不在 DOM 里，宿主读不到文字本身，所以量它占的宽度：每个标签是等宽字体的行内块（左右各 8px 内边距、右边 8px 外边距），条目文字 span.t 的 x 减去条目的 x 再减去这 24px 就是编号文字的宽度，
// 除以同一字体下一个字符的宽度（#ruler 里十个 0 量出来的）得到「标签有几个字符」。宿主按状态用 innerHTML 重画两个列表，每次重画后重读。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/styling/08_counter_css";

const char* const kStepNames[] = {"Initialize the platform", "Create a window", "Load the HTML", "Parse the CSS", "Compute the layout",
                                  "Paint the frame", "Present it", "Handle input", "Run animations", "Shut down"};
constexpr int kMaxSteps = 10;
constexpr int kMaxChapters = 12;
constexpr int kMaxSections = 6;

struct State {
    kui::Document* doc = nullptr;
    std::string fmt = "decimal";
    int start = 1;
    int by = 1;
    int steps = 5;
    std::vector<int> chapters = {2, 0};   // 每章有几个小节
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

kui::Element* byId(const std::string& id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string num(int value) { return std::to_string(value); }

// 一个条目的标签有几个字符：span.t 的 x 减条目的 x，再减去标签的 8px 右外边距与左右各 8px 内边距，除以一个字符的宽度。
int labelChars(const std::string& itemId, float charWidth) {
    const kui::Rect item = byId(itemId)->boundingClientRect();
    const kui::Rect text = byId(itemId + "t")->boundingClientRect();
    return static_cast<int>(std::lround((text.x - item.x - 24.0f) / charWidth));
}

std::string characters(int count) { return num(count) + " characters"; }

// 读引擎排好版之后的真实结果：每个标签有几个字符，取最长的。
void refresh() {
    const float charWidth = byId("ruler")->boundingClientRect().width / 10.0f;
    int stepsLongest = 0;
    for (int i = 0; i < g.steps; ++i) stepsLongest = std::max(stepsLongest, labelChars("st" + num(i), charWidth));
    setText("rSteps", num(g.steps));
    setText("rLabel", characters(stepsLongest));

    int sections = 0;
    int outlineLongest = 0;
    for (size_t c = 0; c < g.chapters.size(); ++c) {
        const std::string chapter = "ch" + num(static_cast<int>(c));
        outlineLongest = std::max(outlineLongest, labelChars(chapter, charWidth));
        for (int s = 0; s < g.chapters[c]; ++s) {
            outlineLongest = std::max(outlineLongest, labelChars(chapter + "s" + num(s), charWidth));
            ++sections;
        }
    }
    setText("rChapters", num(static_cast<int>(g.chapters.size())));
    setText("rSections", num(sections));
    setText("rOutLabel", characters(outlineLongest));
}

// 按状态重画两个列表。起始值写在容器的内联 counter-reset 上（要让第一个标签恰好是 start，就是 start - by），步长写在每个条目的内联 counter-increment 上。
void update() {
    auto* steps = byId("steps");
    steps->setAttribute("class", "list steps fmt-" + g.fmt);
    steps->style()->setProperty("counter-reset", "step " + num(g.start - g.by));
    std::string html;
    for (int i = 0; i < g.steps; ++i) {
        html += "<li id=\"st" + num(i) + "\" style=\"counter-increment: step " + num(g.by) + "\"><span id=\"st" + num(i) + "t\" class=\"t\">" +
                kStepNames[i] + "</span></li>";
    }
    steps->setInnerHTML(html);

    std::string outline;
    for (size_t c = 0; c < g.chapters.size(); ++c) {
        const std::string chapter = "ch" + num(static_cast<int>(c));
        outline += "<li id=\"" + chapter + "\"><span id=\"" + chapter + "t\" class=\"t\">Chapter</span>";
        if (g.chapters[c] > 0) {
            outline += "<ul>";
            for (int s = 0; s < g.chapters[c]; ++s) {
                outline += "<li id=\"" + chapter + "s" + num(s) + "\"><span id=\"" + chapter + "s" + num(s) + "t\" class=\"t\">Section</span></li>";
            }
            outline += "</ul>";
        }
        outline += "</li>";
    }
    byId("outline")->setInnerHTML(outline);
    refresh();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — CSS Counters",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    update();

    byId("fmt")->addEventListener("change", [](kui::Event&) {
        g.fmt = kui::examples::controlValue(byId("fmt"));
        update();
    });
    byId("start")->addEventListener("change", [](kui::Event&) {
        g.start = std::atoi(kui::examples::controlValue(byId("start")).c_str());
        update();
    });
    byId("by")->addEventListener("change", [](kui::Event&) {
        g.by = std::atoi(kui::examples::controlValue(byId("by")).c_str());
        update();
    });
    byId("addStep")->addEventListener("click", [](kui::Event&) {
        if (g.steps < kMaxSteps) ++g.steps;
        update();
    });
    byId("delStep")->addEventListener("click", [](kui::Event&) {
        if (g.steps > 1) --g.steps;
        update();
    });
    byId("addChapter")->addEventListener("click", [](kui::Event&) {
        if (static_cast<int>(g.chapters.size()) < kMaxChapters) g.chapters.push_back(0);
        update();
    });
    byId("addSection")->addEventListener("click", [](kui::Event&) {
        if (g.chapters.back() < kMaxSections) ++g.chapters.back();
        update();
    });
    byId("delOutline")->addEventListener("click", [](kui::Event&) {
        if (g.chapters.back() > 0) --g.chapters.back();
        else if (g.chapters.size() > 1) g.chapters.pop_back();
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

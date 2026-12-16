// 伪元素：四张卡片各演示 ::before / ::after 的一种常见用法——content: attr() 加字符串（徽章的前缀与可选后缀）、绝对定位 + 边框画出来的三角（提示框的箭头，
// 箭头大小是自定义属性 --arrow）、flex 里两条 flex: 1 的空伪元素夹着文字（分隔线，线粗是自定义属性 --line）、counter() 编号（步骤列表，可增删）。
// 伪元素不在 DOM 里，宿主读不到它们本身；这里读的是它们撑出来的真实布局：徽章的宽（前后缀把徽章撑宽多少）、提示框的尺寸、分隔线中间文字的位置与宽度、
// 步骤文字被编号推出去多远（编号到 10 以后多一位数，文字就再往右推一截）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/13_pseudo_elements";
constexpr int kMaxSteps = 12;

struct State {
    kui::Document* doc = nullptr;
    int steps = 4;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

int rounded(float value) { return static_cast<int>(std::lround(value)); }

// 徽章的宽：前缀、后缀都把它撑宽。
void refreshBadges() {
    const struct { const char* id; const char* name; } badges[] = {{"b1", "Featured"}, {"b2", "New"}, {"b3", "Hot"}};
    std::string text;
    for (const auto& badge : badges) {
        text += (text.empty() ? "" : " · ") + std::string(badge.name) + " " + std::to_string(rounded(byId(badge.id)->boundingClientRect().width));
    }
    setText("badgeRead", text);
}

void refreshTip() {
    const kui::Rect box = byId("tip")->boundingClientRect();
    setText("tipRead", "tooltip " + std::to_string(rounded(box.width)) + " × " + std::to_string(rounded(box.height)));
}

// 分隔线中间文字的位置（相对分隔线左端）与宽度。
void refreshDivider() {
    const kui::Rect line = byId("divider")->boundingClientRect();
    const kui::Rect label = byId("dlabel")->boundingClientRect();
    setText("divRead", "label x " + std::to_string(rounded(label.x - line.x)) + " · width " + std::to_string(rounded(label.width)));
}

// 第一个与最后一个步骤的文字，相对各自那一行的左端被编号推出去多远。
void refreshSteps() {
    auto offset = [](const char* itemSelector, const char* textSelector) {
        auto* item = g.doc->querySelector(itemSelector);
        auto* span = g.doc->querySelector(textSelector);
        return item && span ? rounded(span->boundingClientRect().x - item->boundingClientRect().x) : 0;
    };
    setText("stepRead", std::to_string(g.steps) + (g.steps == 1 ? " step" : " steps") + " · first text x " +
                            std::to_string(offset("#steps li:first-child", "#steps li:first-child .t")) + " · last text x " +
                            std::to_string(offset("#steps li:last-child", "#steps li:last-child .t")));
    auto setDisabled = [](const char* id, bool disabled) {
        auto* element = byId(id);
        if (disabled) element->setAttribute("disabled", "");
        else element->removeAttribute("disabled");
    };
    setDisabled("addStep", g.steps >= kMaxSteps);
    setDisabled("removeStep", g.steps <= 1);
}

void renderSteps() {
    static const char* const kNames[] = {"Initialize the platform", "Create a window", "Load HTML content", "Run the event loop"};
    std::string html;
    for (int i = 0; i < g.steps; ++i) {
        html += "<li><span class=\"t\">" + (i < 4 ? std::string(kNames[i]) : "Step " + std::to_string(i + 1)) + "</span></li>";
    }
    byId("steps")->setInnerHTML(html);
}

void refreshAll() {
    refreshBadges();
    refreshTip();
    refreshDivider();
    refreshSteps();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Pseudo Elements",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    refreshAll();

    // 徽章：data-mark 写给三个徽章，勾上 ::after count 给容器加 with-count。
    byId("mark")->addEventListener("input", [](kui::Event&) {
        const std::string mark = kui::examples::controlValue(byId("mark"));
        for (const char* id : {"b1", "b2", "b3"}) byId(id)->setAttribute("data-mark", mark);
        refreshBadges();
    });
    byId("counts")->addEventListener("change", [](kui::Event&) {
        byId("badges")->setClassName(kui::examples::controlChecked(byId("counts")) ? "with-count" : "");
        refreshBadges();
    });

    // 提示框：箭头在哪一边（换类名）、多大（自定义属性 --arrow）。
    byId("side")->addEventListener("change", [](kui::Event&) {
        byId("tip")->setClassName("tipbox arrow-" + kui::examples::controlValue(byId("side")));
        refreshTip();
    });
    byId("arrow")->addEventListener("input", [](kui::Event&) {
        const std::string size = kui::examples::controlValue(byId("arrow")) + "px";
        byId("tip")->style()->setProperty("--arrow", size);
        setText("arrowValue", size);
        refreshTip();
    });

    // 分隔线：中间的文字、线粗（自定义属性 --line）。
    byId("label")->addEventListener("input", [](kui::Event&) {
        setText("dlabel", kui::examples::controlValue(byId("label")));
        refreshDivider();
    });
    byId("thick")->addEventListener("input", [](kui::Event&) {
        const std::string thickness = kui::examples::controlValue(byId("thick")) + "px";
        byId("divider")->style()->setProperty("--line", thickness);
        setText("thickValue", thickness);
        refreshDivider();
    });

    // 步骤：重画列表（编号由 counter() 排出来），再读第一个与最后一个步骤的文字位置。
    byId("addStep")->addEventListener("click", [](kui::Event&) {
        if (g.steps < kMaxSteps) ++g.steps;
        renderSteps();
        refreshSteps();
    });
    byId("removeStep")->addEventListener("click", [](kui::Event&) {
        if (g.steps > 1) --g.steps;
        renderSteps();
        refreshSteps();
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

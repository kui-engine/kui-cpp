// 主题切换：KUI 的主题就是根元素上的 data-theme 属性，页面里所有颜色都是 var(--kx-*)，属性一变，整页重新取色。本例在此之上
// 再演示「不改主题只换强调色」：往根元素的内联样式里写 --kx-accent / --kx-accent-soft，覆盖主题给的值。宿主每次切换都把结果
// 读回来显示：根元素上的 data-theme 属性、强调色是来自主题还是内联覆盖，以及预览卡片的计算背景色与 draft 标签的计算文字色。页面是同目录的
// page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/advanced/06_theme_switching";
constexpr std::size_t kLogLines = 6;

struct Accent {
    const char* key;      // 日志与页面里的名字
    const char* buttonId;
    const char* value;    // --kx-accent；default 没有覆盖
    const char* soft;     // --kx-accent-soft
};

constexpr Accent kAccents[] = {
    {"default", "accDefault", "", ""},
    {"orange", "accOrange", "#f97316", "rgba(249, 115, 22, 0.2)"},
    {"green", "accGreen", "#10b981", "rgba(16, 185, 129, 0.2)"},
    {"pink", "accPink", "#ec4899", "rgba(236, 72, 153, 0.2)"},
    {"violet", "accViolet", "#8b5cf6", "rgba(139, 92, 246, 0.2)"},
};

struct State {
    kui::Document* doc = nullptr;
    int accent = 0;                // kAccents 里的序号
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

// 元素现在的计算值（getComputedStyle(el).getPropertyValue）。读 draft 标签而不是 Save 按钮：按钮带 transition，
// 刚换完强调色那一刻读到的是过渡的起点（旧颜色），这是 CSS 该有的行为。
std::string computedValue(const char* id, const char* property) {
    auto* element = g.doc->getElementById(id);
    return element ? std::string(element->computedStylePropertyValue(property)) : std::string();
}

// 把当前状态读回页面：根元素上的 data-theme、强调色的来源、预览卡片的计算背景色与 draft 标签的计算文字色，并同步按钮的选中样式。
void refresh() {
    auto* root = g.doc->documentElement();
    const std::string theme = root->getAttribute("data-theme") == "light" ? "light" : "dark";
    setText("srcTheme", "<html data-theme=\"" + theme + "\">");
    const Accent& accent = kAccents[g.accent];
    setText("srcAccent", g.accent == 0 ? std::string("from the theme") : std::string(accent.value) + " (inline override)");
    setText("srcCard", computedValue("preview", "background-color"));
    setText("srcTag", computedValue("pvTag", "color"));

    setText("themeBtn", theme == "dark" ? "Light theme" : "Dark theme");
    if (auto* dark = g.doc->getElementById("themeDark")) {
        theme == "dark" ? dark->addClass("kx-btn-primary") : dark->removeClass("kx-btn-primary");
    }
    if (auto* light = g.doc->getElementById("themeLight")) {
        theme == "light" ? light->addClass("kx-btn-primary") : light->removeClass("kx-btn-primary");
    }
    for (int i = 0; i < static_cast<int>(sizeof(kAccents) / sizeof(kAccents[0])); ++i) {
        if (auto* swatch = g.doc->getElementById(kAccents[i].buttonId)) {
            i == g.accent ? swatch->addClass("swatch-on") : swatch->removeClass("swatch-on");
        }
    }
}

void setTheme(const std::string& theme) {
    g.doc->documentElement()->setAttribute("data-theme", theme);
    refresh();
    pushLog("theme: " + theme);
}

// 强调色：default 去掉内联覆盖（颜色回到主题给的值），其余写 --kx-accent / --kx-accent-soft。
void setAccent(int index) {
    g.accent = index;
    auto* style = g.doc->documentElement()->style();
    if (index == 0) {
        style->removeProperty("--kx-accent");
        style->removeProperty("--kx-accent-soft");
    } else {
        style->setProperty("--kx-accent", kAccents[index].value);
        style->setProperty("--kx-accent-soft", kAccents[index].soft);
    }
    refresh();
    pushLog(std::string("accent: ") + kAccents[index].key);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Theme Switching",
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

    doc->getElementById("themeDark")->addEventListener("click", [](kui::Event&) { setTheme("dark"); });
    doc->getElementById("themeLight")->addEventListener("click", [](kui::Event&) { setTheme("light"); });
    // 页头的按钮是各示例共有的明暗切换：在两个主题之间来回。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        setTheme(g.doc->documentElement()->getAttribute("data-theme") == "light" ? "dark" : "light");
    });
    for (int i = 0; i < static_cast<int>(sizeof(kAccents) / sizeof(kAccents[0])); ++i) {
        doc->getElementById(kAccents[i].buttonId)->addEventListener("click", [i](kui::Event&) { setAccent(i); });
    }

    return kui::Platform::run();
}

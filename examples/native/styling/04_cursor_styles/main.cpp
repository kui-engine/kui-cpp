// cursor 试验场：#tiles 里是十六个各写了一种 cursor 的块，#group 里三个块演示继承（外层写 cursor: pointer，里面不写就继承、写 text 用自己的、写 auto 回到 auto）。
// 指针移进哪一块，宿主就读那一块的 cursor 计算值——这是引擎决定「这里该显示什么光标」时用的值；光标形状本身画在系统里，页面和截图里看不到。
// 事件挂在外层 #area 上（mouseover 会冒泡上来，目标是被移进的那一块），移出 #area 时清掉读数。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/styling/04_cursor_styles";
constexpr size_t kLogLines = 5;

struct State {
    kui::Document* doc = nullptr;
    int entered = 0;
    std::vector<std::string> lines;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 块的 class 里有 tile 才算「一块」；缝隙、外层容器的悬停只更新读数，不计数。
bool isTile(kui::Element* element) {
    const std::string classes = " " + element->getAttribute("class") + " ";
    return classes.find(" tile ") != std::string::npos;
}

// 日志只留最近几行。
void note(const std::string& line) {
    g.lines.push_back(line);
    if (g.lines.size() > kLogLines) g.lines.erase(g.lines.begin());
    std::string text;
    for (size_t i = 0; i < g.lines.size(); ++i) {
        if (i) text += "\n";
        text += g.lines[i];
    }
    setText("log", text);
}

// 指针移进了 target：读它的 cursor 计算值。
void entered(kui::Element* target) {
    if (!target) return;
    const std::string cursor = target->computedStylePropertyValue("cursor");
    if (isTile(target)) {
        const std::string name = target->textContent();
        setText("hovName", name);
        setText("rCursor", cursor);
        ++g.entered;
        setText("rCount", std::to_string(g.entered));
        note(name + " -> " + cursor);
    } else {
        setText("hovName", "(between tiles)");
        setText("rCursor", cursor);
    }
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Cursor Styles",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;

    byId("area")->addEventListener("mouseover", [](kui::Event& event) {
        entered(kui::examples::eventTarget(event));
    });
    byId("area")->addEventListener("mouseleave", [](kui::Event&) {
        setText("hovName", "-");
        setText("rCursor", "-");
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

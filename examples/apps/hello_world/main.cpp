// Hello World：KUI 窗口应用的起点——一张 HTML 页面（同目录的 page.html，各语言共用）加几行宿主逻辑。
// 「Click me」每点一次计数加一（按钮是真的 <button>，Tab 聚焦后 Enter / 空格同样能按），计数到 5 换成暖色、到 10 换成完成色：
// 宿主只切换计数元素的类（warm / done），颜色来自共享样式的主题色，所以切明暗主题时颜色跟着换、宿主不用重新上色。
// 状态行写「点了几次」，提示行写「下一次换色还差几次」；Reset 回到 0。
// 与 quickstart 的分工：quickstart 是各语言最小的 API 调用（无窗口也能跑），这里是有窗口、有页面、有交互的最小应用。
#include <kui/kui.h>

#include <string>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/hello_world";
constexpr int kWarmAt = 5;
constexpr int kDoneAt = 10;

kui::Document* g_doc = nullptr;
int g_count = 0;

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

std::string statusText(int count) {
    if (count == 0) return "Not clicked yet";
    if (count == 1) return "Clicked 1 time";
    return "Clicked " + std::to_string(count) + " times";
}

std::string nextText(int count) {
    if (count >= kDoneAt) return "All colors reached";
    const int target = count >= kWarmAt ? kDoneAt : kWarmAt;
    return "Next color at " + std::to_string(target) + " clicks";
}

void render() {
    setText("counter", std::to_string(g_count));
    setText("status", statusText(g_count));
    setText("next", nextText(g_count));
    const char* stage = g_count >= kDoneAt ? "counter done" : g_count >= kWarmAt ? "counter warm" : "counter";
    if (auto* counter = g_doc->getElementById("counter")) counter->setAttribute("class", stage);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Hello World",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    render();

    doc->getElementById("clickBtn")->addEventListener("click", [](kui::Event&) {
        ++g_count;
        render();
    });
    doc->getElementById("resetBtn")->addEventListener("click", [](kui::Event&) {
        g_count = 0;
        render();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

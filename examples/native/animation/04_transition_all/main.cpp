// transition-property：四个方块声明不同的过渡（all / 只写 transform / 列表 opacity + background-color / none），
// 同一次「变化」（transform、border-radius、opacity、background-color、box-shadow 五个一起变）打在四个方块上——
// 悬停任意一个方块，或按 Apply changes 给舞台加 .on。被写进 transition-property 的属性渐变，其余的一步跳到终点；
// 每个方块监听 transitionstart / transitionend，下面的计数就是引擎真的开了几个过渡、收了几个。时长由下拉选，
// 宿主写成每个方块的内联样式。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；
// 本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/animation/04_transition_all";
constexpr int kBoxCount = 4;

struct State {
    kui::Document* doc = nullptr;
    bool on = false;
    int durationMs = 500;
    int started[kBoxCount] = {0, 0, 0, 0};
    int ended[kBoxCount] = {0, 0, 0, 0};
};

State g;

void setText(const std::string& id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

void showCount(int index) {
    setText("cnt" + std::to_string(index + 1),
            "Started " + std::to_string(g.started[index]) + " \xC2\xB7 Ended " + std::to_string(g.ended[index]));
}

void resetCounts() {
    for (int i = 0; i < kBoxCount; ++i) {
        g.started[i] = 0;
        g.ended[i] = 0;
        showCount(i);
    }
}

void applyDuration() {
    for (int i = 1; i <= kBoxCount; ++i) {
        if (auto* box = g.doc->getElementById("box" + std::to_string(i))) {
            box->style()->setProperty("transition-duration", std::to_string(g.durationMs) + "ms");
        }
    }
}

// Apply changes：给舞台加 / 去掉 .on（悬停写的是同一套声明）。计数重新数。
void toggleChanges() {
    g.on = !g.on;
    resetCounts();
    auto* stage = g.doc->getElementById("stage");
    if (g.on) stage->addClass("on"); else stage->removeClass("on");
    setText("applyBtn", g.on ? "Revert changes" : "Apply changes");
    setText("state", g.on ? "Changed" : "Original");
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Transition All Properties",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    applyDuration();
    for (int i = 0; i < kBoxCount; ++i) {
        auto* box = doc->getElementById("box" + std::to_string(i + 1));
        box->addEventListener("transitionstart", [i](kui::Event&) {
            ++g.started[i];
            showCount(i);
        });
        box->addEventListener("transitionend", [i](kui::Event&) {
            ++g.ended[i];
            showCount(i);
        });
    }

    doc->getElementById("applyBtn")->addEventListener("click", [](kui::Event&) { toggleChanges(); });
    doc->getElementById("duration")->addEventListener("change", [](kui::Event&) {
        g.durationMs = std::atoi(kui::examples::controlValue(g.doc->getElementById("duration")).c_str());
        applyDuration();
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

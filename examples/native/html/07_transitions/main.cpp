// 过渡：页面里七个方块各过渡一个（最后一个三个）属性——背景色、缩放、旋转、圆角、不透明度、阴影、组合——由 :hover 触发，鼠标移上去、移开各过渡一次。
// 右边的控件改 transition-duration（100～1500ms）、transition-delay（0～1000ms）与 transition-timing-function（ease / linear / ease-in / ease-out / ease-in-out / steps / cubic-bezier），
// 宿主把它们写成每个方块的内联样式；每个方块上监听 transitionstart 与 transitionend，下面的「started / ended」是它收到的两种事件各多少个（引擎真的跑了过渡、真的收尾了，
// 不是页面上的数字在变）；「Reset counters」清零。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/07_transitions";
constexpr int kBoxes = 7;
const char* const kBoxIds[kBoxes] = {"box1", "box2", "box3", "box4", "box5", "box6", "box7"};
const char* const kCountIds[kBoxes] = {"count1", "count2", "count3", "count4", "count5", "count6", "count7"};

struct State {
    kui::Document* doc = nullptr;
    int started[kBoxes] = {};
    int ended[kBoxes] = {};
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

void setStyle(const char* id, const char* property, const std::string& value) {
    if (auto* element = byId(id)) element->style()->setProperty(property, value);
}

// 每个方块下面的「started / ended」与右上角的总数。
void showCounts() {
    int started = 0, ended = 0;
    for (int i = 0; i < kBoxes; ++i) {
        setText(kCountIds[i], std::to_string(g.started[i]) + " / " + std::to_string(g.ended[i]));
        started += g.started[i];
        ended += g.ended[i];
    }
    setText("total", std::to_string(started) + " started \xC2\xB7 " + std::to_string(ended) + " ended");
}

// 把时长、延迟、缓动写成七个方块的内联样式。
void applyTiming() {
    const std::string duration = kui::examples::controlValue(byId("duration")) + "ms";
    const std::string delay = kui::examples::controlValue(byId("delay")) + "ms";
    const std::string timing = kui::examples::controlValue(byId("timing"));
    for (const char* id : kBoxIds) {
        setStyle(id, "transition-duration", duration);
        setStyle(id, "transition-delay", delay);
        setStyle(id, "transition-timing-function", timing);
    }
    setText("durationValue", duration);
    setText("delayValue", delay);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Transitions",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    showCounts();

    // 每个方块监听自己的 transitionstart / transitionend，各数一次。
    for (int i = 0; i < kBoxes; ++i) {
        doc->getElementById(kBoxIds[i])->addEventListener("transitionstart", [i](kui::Event&) {
            ++g.started[i];
            showCounts();
        });
        doc->getElementById(kBoxIds[i])->addEventListener("transitionend", [i](kui::Event&) {
            ++g.ended[i];
            showCounts();
        });
    }

    doc->getElementById("duration")->addEventListener("input", [](kui::Event&) { applyTiming(); });
    doc->getElementById("delay")->addEventListener("input", [](kui::Event&) { applyTiming(); });
    doc->getElementById("timing")->addEventListener("change", [](kui::Event&) { applyTiming(); });
    doc->getElementById("resetBtn")->addEventListener("click", [](kui::Event&) {
        for (int i = 0; i < kBoxes; ++i) g.started[i] = g.ended[i] = 0;
        showCounts();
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

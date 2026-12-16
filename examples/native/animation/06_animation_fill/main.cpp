// animation-fill-mode：四条轨道各一个圆点，fill-mode 依次是 none / forwards / backwards / both，延迟与时长由滑块和下拉改；
// 重播、改延迟、改时长都会让动画从头再播一遍，日志里记每一次。圆点平时停在轨道左端（rest），关键帧从 35%（from）走到
// 100%（to）：延迟期间它在 rest 还是 from、播完停在 to 还是回到 rest，就是 fill-mode 的差别。页面是同目录的 page.html
// （各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cstdlib>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/animation/06_animation_fill";
constexpr int kLaneCount = 4;
constexpr std::size_t kLogLines = 6;

struct State {
    kui::Document* doc = nullptr;
    int plays = 1;                 // 页面一加载就播第 1 次
    bool useA = true;              // 当前播的是 fill-a 还是 fill-b（来回换名字才会从头重播）
    int delayMs = 1500;
    int durationMs = 1200;
    std::vector<std::string> log;
};

State g;

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

// 日志最新的在最上面，只留最近 kLogLines 行。
void pushLog(const std::string& line) {
    g.log.insert(g.log.begin(), line);
    if (g.log.size() > kLogLines) g.log.pop_back();
    std::string joined;
    for (std::size_t i = 0; i < g.log.size(); ++i) joined += (i ? "\n" : "") + g.log[i];
    setText("log", joined);
}

// 四个圆点共用同一个延迟 / 时长：写进各自的内联样式。
void applyTiming() {
    for (int lane = 1; lane <= kLaneCount; ++lane) {
        const std::string dot = "dot" + std::to_string(lane);
        if (auto* element = g.doc->getElementById(dot.c_str())) {
            element->style()->setProperty("animation-delay", std::to_string(g.delayMs) + "ms");
            element->style()->setProperty("animation-duration", std::to_string(g.durationMs) + "ms");
        }
    }
}

// 重播：#stage 在 run-a / run-b 之间换，两个 @keyframes 内容相同、名字不同，换名字让动画从头开始。
void replay(const std::string& reason) {
    auto* stage = g.doc->getElementById("stage");
    if (!stage) return;
    stage->removeClass(g.useA ? "run-a" : "run-b");
    g.useA = !g.useA;
    stage->addClass(g.useA ? "run-a" : "run-b");
    ++g.plays;
    setText("plays", "Plays: " + std::to_string(g.plays));
    pushLog("#" + std::to_string(g.plays) + " " + reason);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Animation Fill Mode",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.log.push_back("#1 start");

    doc->getElementById("replayBtn")->addEventListener("click", [](kui::Event&) { replay("replay"); });

    doc->getElementById("delay")->addEventListener("input", [](kui::Event&) {
        g.delayMs = std::atoi(kui::examples::controlValue(g.doc->getElementById("delay")).c_str());
        setText("delayValue", std::to_string(g.delayMs) + " ms");
        applyTiming();
        replay("delay: " + std::to_string(g.delayMs) + " ms");
    });

    doc->getElementById("duration")->addEventListener("change", [](kui::Event&) {
        g.durationMs = std::atoi(kui::examples::controlValue(g.doc->getElementById("duration")).c_str());
        applyTiming();
        replay("duration: " + std::to_string(g.durationMs) + " ms");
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

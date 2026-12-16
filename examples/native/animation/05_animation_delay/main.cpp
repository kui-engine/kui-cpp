// animation-delay 与 animation-direction：四条轨道各带一个圆点，延迟按「步长 × 轨道序号」依次错开，
// 方向由下拉框选；重播、改步长、改方向都会让动画从头再播一遍，日志里记每一次。页面是同目录的 page.html
// （各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/animation/05_animation_delay";
constexpr int kLaneCount = 4;
constexpr std::size_t kLogLines = 6;

struct State {
    kui::Document* doc = nullptr;
    int plays = 1;                 // 页面一加载就播第 1 次
    bool useA = true;              // 当前播的是 slide-a 还是 slide-b（来回换名字才会从头重播）
    int stepMs = 400;
    std::string direction = "normal";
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

// 第 i 条轨道的延迟 = i × 步长：写进圆点的 animation-delay，并把轨道标签改成同一个数字。
void applyDelays() {
    for (int lane = 1; lane <= kLaneCount; ++lane) {
        const std::string ms = std::to_string((lane - 1) * g.stepMs);
        const std::string dot = "dot" + std::to_string(lane);
        if (auto* element = g.doc->getElementById(dot.c_str())) {
            element->style()->setProperty("animation-delay", ms + "ms");
        }
        setText(("lane" + std::to_string(lane)).c_str(), "delay " + ms + " ms");
    }
}

void applyDirection() {
    for (int lane = 1; lane <= kLaneCount; ++lane) {
        const std::string dot = "dot" + std::to_string(lane);
        if (auto* element = g.doc->getElementById(dot.c_str())) {
            element->style()->setProperty("animation-direction", g.direction);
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
        .title  = "KUI — Animation Delay & Direction",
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

    doc->getElementById("direction")->addEventListener("change", [](kui::Event&) {
        g.direction = kui::examples::controlValue(g.doc->getElementById("direction"));
        applyDirection();
        replay("direction: " + g.direction);
    });

    doc->getElementById("step")->addEventListener("input", [](kui::Event&) {
        g.stepMs = std::atoi(kui::examples::controlValue(g.doc->getElementById("step")).c_str());
        setText("stepValue", std::to_string(g.stepMs) + " ms");
        applyDelays();
        replay("step: " + std::to_string(g.stepMs) + " ms");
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

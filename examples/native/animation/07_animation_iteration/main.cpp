// animation-iteration-count：五条轨道各一个圆点，次数依次是 1 / 2 / 3 / infinite 和一条由滑块定的次数（可以是 0.5 的整数倍，
// 小数次数停在最后一趟的中途），每一趟 1 秒；宿主监听 animationiteration / animationend 数每条轨道已经跑了几趟整趟，标在轨道
// 标签上（有限次数播完标 (done)，infinite 一直数）。方向下拉在 normal / alternate 之间选，Replay 让全部从头再播；改次数、改方向
// 都会从头再播（引擎对正在跑的同名动画只同步延迟，所以靠换 @keyframes 名字重启）；每次操作记一行日志。页面是同目录的 page.html
// （各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/animation/07_animation_iteration";
constexpr int kLaneCount = 5;
constexpr std::size_t kLogLines = 6;

struct State {
    kui::Document* doc = nullptr;
    int plays = 1;                 // 页面一加载就播第 1 次
    int seq = 1;                   // 日志行的序号（#1 start）
    bool useA = true;              // 当前播的是 sweep-a 还是 sweep-b（来回换名字才会从头重播）
    std::string direction = "normal";
    std::string customCount = "2.5";  // 最后一条轨道的次数（滑块的原文）
    int passes[kLaneCount] = {0, 0, 0, 0, 0};
    bool done[kLaneCount] = {false, false, false, false, false};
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

// 第 lane 条轨道的总趟数，写成轨道标签里的文字：1 / 2 / 3 / infinite / 滑块的原文。
std::string totalText(int lane) {
    switch (lane) {
        case 1: return "1";
        case 2: return "2";
        case 3: return "3";
        case 4: return "infinite";
        default: return g.customCount;
    }
}

// 这条轨道的次数是不是整数（只有整数次数，最后一趟才算「整趟」）。
bool wholeCount(int lane) {
    if (lane == 4) return false;
    const double count = std::atof(totalText(lane).c_str());
    return count == std::floor(count);
}

// 轨道标签：passes: 已跑完的整趟数 / 总趟数，有限次数跑完加 (done)。
void showPasses(int lane) {
    std::string text = "passes: " + std::to_string(g.passes[lane - 1]) + " / " + totalText(lane);
    if (g.done[lane - 1]) text += " (done)";
    setText(("passes" + std::to_string(lane)).c_str(), text);
}

void applyDirection() {
    for (int lane = 1; lane <= kLaneCount; ++lane) {
        const std::string dot = "dot" + std::to_string(lane);
        if (auto* element = g.doc->getElementById(dot.c_str())) {
            element->style()->setProperty("animation-direction", g.direction);
        }
    }
}

// 重播：#stage 在 run-a / run-b 之间换，两个 @keyframes 内容相同、名字不同，换名字让动画从头开始；趟数清零。
void replay(const std::string& reason) {
    auto* stage = g.doc->getElementById("stage");
    if (!stage) return;
    stage->removeClass(g.useA ? "run-a" : "run-b");
    g.useA = !g.useA;
    stage->addClass(g.useA ? "run-a" : "run-b");
    ++g.plays;
    setText("plays", "Plays: " + std::to_string(g.plays));
    for (int lane = 1; lane <= kLaneCount; ++lane) {
        g.passes[lane - 1] = 0;
        g.done[lane - 1] = false;
        showPasses(lane);
    }
    pushLog(reason);
}

// animationiteration：一整趟跑完、下一趟开始。
void onIteration(int lane) {
    ++g.passes[lane - 1];
    showPasses(lane);
}

// animationend：最后一趟结束；整数次数的最后一趟也是整趟，小数次数的最后半趟不算。
void onEnd(int lane) {
    if (wholeCount(lane)) ++g.passes[lane - 1];
    g.done[lane - 1] = true;
    showPasses(lane);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Animation Iteration Count",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    g.log.push_back("#1 start");

    // 每个圆点：每跑完一整趟（最后一趟之前）触发 animationiteration，最后一趟结束触发 animationend。
    for (int lane = 1; lane <= kLaneCount; ++lane) {
        auto* dot = doc->getElementById(("dot" + std::to_string(lane)).c_str());
        dot->addEventListener("animationiteration", [lane](kui::Event&) { onIteration(lane); });
        dot->addEventListener("animationend", [lane](kui::Event&) { onEnd(lane); });
    }

    doc->getElementById("replayBtn")->addEventListener("click", [](kui::Event&) { replay("replay"); });

    doc->getElementById("direction")->addEventListener("change", [](kui::Event&) {
        g.direction = kui::examples::controlValue(g.doc->getElementById("direction"));
        applyDirection();
        replay("direction: " + g.direction);
    });

    doc->getElementById("count")->addEventListener("input", [](kui::Event&) {
        g.customCount = kui::examples::controlValue(g.doc->getElementById("count"));
        setText("countValue", g.customCount);
        setText("count5", g.customCount);
        if (auto* dot = g.doc->getElementById("dot5")) {
            dot->style()->setProperty("animation-iteration-count", g.customCount);
        }
        replay("count: " + g.customCount);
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

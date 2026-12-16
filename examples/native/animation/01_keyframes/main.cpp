// @keyframes：八段关键帧动画（旋转、脉冲、弹跳、变色、滑入、抖动、淡入淡出、变大小）并排跑。Pause 给舞台加 .paused
// （animation-play-state: paused），再按一次接着播；滑块把每个动画拨到「自己那一轮的百分之几」——重建八个方块、
// 写成每个方块的负 animation-delay，并让它们出生就是暂停的，所以停下来的画面是确定的；Replay 同样重建，动画（包括只播一次的 Slide in）
// 从头再来。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/animation/01_keyframes";
constexpr int kBoxCount = 8;

// 每个方块的类名与一轮的时长（毫秒，与 page.html 里 animation 的时长一致）。
struct Anim {
    const char* cls;
    int durationMs;
};
constexpr Anim kAnims[kBoxCount] = {
    {"a-spin", 2000}, {"a-pulse", 1500}, {"a-bounce", 1000}, {"a-color", 3000},
    {"a-slide", 1000}, {"a-shake", 500}, {"a-fade", 2000},   {"a-grow", 2000},
};

struct State {
    kui::Document* doc = nullptr;
    bool paused = false;
    int frame = -1;   // 拨到一轮的百分之几；-1 = 没拨过（正常播放）
};

State g;

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

void showState() {
    std::string text = "Playing";
    if (g.paused) text = g.frame >= 0 ? "Paused at " + std::to_string(g.frame) + " %" : "Paused";
    setText("state", text);
    setText("pauseBtn", g.paused ? "Resume" : "Pause");
    if (auto* tag = g.doc->getElementById("state")) {
        tag->removeClass(g.paused ? "kx-tag-success" : "kx-tag-warning");
        tag->addClass(g.paused ? "kx-tag-warning" : "kx-tag-success");
    }
}

void setPaused(bool paused) {
    g.paused = paused;
    g.frame = -1;   // 拨过的位置只在「拨完那一刻」有意义；手动暂停 / 接着播之后是「Paused」/「Playing」
    auto* stage = g.doc->getElementById("stage");
    if (paused) stage->addClass("paused"); else stage->removeClass("paused");
    showState();
}

// 把八个方块各重建一遍：新元素 = 新动画。percent >= 0 时每个方块带上 animation-delay = -(百分比 × 一轮时长)，
// 配合舞台上的 .paused，新建的动画「出生就是暂停的」，停在那一轮的那个位置，与之前播了多久无关。
void buildBoxes(int percent) {
    for (int i = 0; i < kBoxCount; ++i) {
        const std::string n = std::to_string(i + 1);
        auto* arena = g.doc->getElementById("arena" + n);
        if (!arena) continue;
        std::string html = "<div id=\"box" + n + "\" class=\"box " + kAnims[i].cls + "\"";
        if (percent >= 0) {
            html += " style=\"animation-delay: -" + std::to_string(percent * kAnims[i].durationMs / 100) + "ms\"";
        }
        arena->setInnerHTML(html + "></div>");
    }
}

// 滑块：暂停，并把每个动画拨到一轮的 percent%。
void scrubTo(int percent) {
    g.frame = percent;
    g.paused = true;
    g.doc->getElementById("stage")->addClass("paused");
    buildBoxes(percent);
    setText("frameValue", std::to_string(percent) + " %");
    showState();
}

// Replay：重建八个方块，取消暂停，滑块回到 0；Slide in 这种只播一次的也从头再来。
void replay() {
    g.frame = -1;
    g.paused = false;
    g.doc->getElementById("stage")->removeClass("paused");
    buildBoxes(-1);
    kui::examples::setControlValue(g.doc->getElementById("frame"), "0");
    setText("frameValue", "0 %");
    showState();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — @keyframes Animation",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;

    doc->getElementById("pauseBtn")->addEventListener("click", [](kui::Event&) {
        // 暂停时再按 = 接着播；拨过的负延迟留着，所以是从拨到的位置往下播。
        setPaused(!g.paused);
    });
    doc->getElementById("replayBtn")->addEventListener("click", [](kui::Event&) { replay(); });
    doc->getElementById("frame")->addEventListener("input", [](kui::Event&) {
        scrubTo(std::atoi(kui::examples::controlValue(g.doc->getElementById("frame")).c_str()));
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

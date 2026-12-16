// Multi Window Animation：一个进程、三个窗口、一个 Platform::run() 事件循环，三个窗口里的动画各跑各的。
// 页面是同目录的 page.html（各语言共用），宿主在三个窗口里各载入一份，给根元素设 data-view 选出这个窗口显示哪一节：
//   * 窗口 1 transitions：悬停与「Next card」选中的卡片走 transition（背景色、边框色、位移），「Fill / Empty」让进度条的宽度 2 秒过渡到 100% / 0%；
//   * 窗口 2 keyframes：六个 @keyframes 动画（旋转、脉冲、弹跳、变色、滑入、淡入淡出），「Pause / Play」切 animation-play-state；
//   * 窗口 3 composited：多重 transform 的轨道、box-shadow 呼吸、宽度动画的柱条、变色色带，同样能暂停。
// 每个窗口的工具条现读自己的序号、尺寸与位置（窗口自己的 resize / move 事件到来时重读），「Focus next」把焦点交给下一个窗口，
// 「Close all」发关闭请求；任何一个窗口关闭（关闭按钮、系统的关闭请求都走 close 事件），另外两个一起关，最后一个窗口关掉时进程结束。
// 三个窗口按主显示器工作区居中并排。DevTools 测试开关：第 N 个窗口在 KUI_EXAMPLE_DEVTOOLS_PORT + N - 1 上。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <string>

#include "../../native/common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "apps/multi_window_animation";
constexpr int kPaneCount = 3;
constexpr int kWidth = 440;
constexpr int kHeight = 560;
constexpr int kGap = 20;

struct Pane {
    kui::Window* window = nullptr;
    kui::Document* doc = nullptr;
    const char* view = "";
    bool paused = false;  // keyframes / composited：动画暂停中
    int card = 1;         // transitions：选中的卡片
    bool full = false;    // transitions：进度条的目标是 100%
};
Pane g_panes[kPaneCount];
bool g_closingAll = false;

kui::Element* byId(Pane& pane, const char* id) { return pane.doc->getElementById(id); }

void setText(Pane& pane, const char* id, const std::string& text) {
    if (auto* element = byId(pane, id)) element->setTextContent(text);
}

void setClass(Pane& pane, const char* id, const char* className) {
    if (auto* element = byId(pane, id)) element->setAttribute("class", className);
}

// 这个窗口自己的序号、尺寸、位置（resize、move 时重读）。
void readWindow(int index) {
    Pane& pane = g_panes[index];
    const auto position = pane.window->position();
    setText(pane, "facts", "Window " + std::to_string(index + 1) + " of 3 · " + std::to_string(pane.window->width()) + " × " +
                               std::to_string(pane.window->height()) + " · at " + std::to_string(static_cast<int>(position.x)) + ", " +
                               std::to_string(static_cast<int>(position.y)));
}

void showTransitions(Pane& pane) {
    for (int i = 1; i <= 3; ++i) {
        const std::string id = "card" + std::to_string(i);
        setClass(pane, id.c_str(), i == pane.card ? "tcard selected" : "tcard");
    }
    setClass(pane, "progressFill", pane.full ? "full" : "");
    setText(pane, "progressBtn", pane.full ? "Empty" : "Fill");
    setText(pane, "transitionState", "Card " + std::to_string(pane.card) + " · progress " + (pane.full ? "100%" : "0%"));
}

// keyframes / composited：暂停就是给动画所在的容器加 paused 类（样式表里把 animation-play-state 设为 paused）。
void showPaused(Pane& pane, const char* containerId, const char* buttonId, const char* stateId, int animations) {
    setClass(pane, containerId, pane.paused ? "paused" : "");
    setText(pane, buttonId, pane.paused ? "Play" : "Pause");
    setText(pane, stateId, std::to_string(animations) + (pane.paused ? " paused" : " running"));
}

} // namespace

int main() {
    kui::Platform::init();

    // 三个窗口在主显示器工作区里居中并排。
    const auto monitor = kui::Platform::primaryMonitor();
    const int total = kWidth * kPaneCount + kGap * (kPaneCount - 1);
    const int left = static_cast<int>(monitor.workArea.x) + (static_cast<int>(monitor.workArea.width) - total) / 2;
    const int top = static_cast<int>(monitor.workArea.y) + (static_cast<int>(monitor.workArea.height) - kHeight) / 2;

    kui::WindowConfig config1;
    config1.title = "KUI — Multi Window Animation";
    config1.width = kWidth;
    config1.height = kHeight;
    auto w1 = kui::Window::create(config1);
    kui::WindowConfig config2;
    config2.title = "KUI — Multi Window Animation · Keyframes";
    config2.width = kWidth;
    config2.height = kHeight;
    auto w2 = kui::Window::create(config2);
    kui::WindowConfig config3;
    config3.title = "KUI — Multi Window Animation · Composited";
    config3.width = kWidth;
    config3.height = kHeight;
    auto w3 = kui::Window::create(config3);
    kui::examples::TestHooks hooks1(*w1, 1);
    kui::examples::TestHooks hooks2(*w2, 2);
    kui::examples::TestHooks hooks3(*w3, 3);

    kui::Window* windows[kPaneCount] = {w1.get(), w2.get(), w3.get()};
    const char* views[kPaneCount] = {"transitions", "keyframes", "composited"};
    for (int i = 0; i < kPaneCount; ++i) {
        Pane& pane = g_panes[i];
        pane.window = windows[i];
        pane.doc = windows[i]->document();
        pane.view = views[i];
        pane.window->setPosition(left + (kWidth + kGap) * i, top);
        if (!kui::examples::loadExamplePage(*pane.doc, kEntryId)) return 2;
        pane.doc->documentElement()->setAttribute("data-view", pane.view);
    }
    hooks1.start();
    hooks2.start();
    hooks3.start();

    for (int i = 0; i < kPaneCount; ++i) {
        Pane& pane = g_panes[i];
        readWindow(i);
        for (const char* name : {"resize", "move"}) {
            pane.window->addEventListener(name, [i](kui::Event&) { readWindow(i); });
        }
        // 任何一个窗口关闭（「Close all」的关闭请求、标题栏的关闭按钮、系统的关闭请求），另外两个一起关。
        pane.window->addEventListener("close", [i](kui::Event&) {
            if (g_closingAll) return;
            g_closingAll = true;
            for (int k = 0; k < kPaneCount; ++k) {
                if (k != i) g_panes[k].window->close();
            }
        });

        byId(pane, "focusNext")->addEventListener("click", [i](kui::Event&) {
            const int next = (i + 1) % kPaneCount;
            g_panes[next].window->focus();
            setText(g_panes[i], "hint", "Asked window " + std::to_string(next + 1) + " to take the focus.");
        });
        byId(pane, "closeAll")->addEventListener("click", [i](kui::Event&) { g_panes[i].window->requestClose(); });

        // 每个窗口的主题只改自己文档根元素上的 data-theme。
        byId(pane, "themeBtn")->addEventListener("click", [i](kui::Event&) {
            Pane& p = g_panes[i];
            auto* root = p.doc->documentElement();
            const bool dark = root->getAttribute("data-theme") != "light";
            root->setAttribute("data-theme", dark ? "light" : "dark");
            setText(p, "themeBtn", dark ? "Dark theme" : "Light theme");
        });
    }

    // 窗口 1：过渡。
    Pane& transitions = g_panes[0];
    byId(transitions, "nextCard")->addEventListener("click", [](kui::Event&) {
        Pane& p = g_panes[0];
        p.card = p.card % 3 + 1;
        showTransitions(p);
    });
    byId(transitions, "progressBtn")->addEventListener("click", [](kui::Event&) {
        Pane& p = g_panes[0];
        p.full = !p.full;
        showTransitions(p);
    });
    showTransitions(transitions);

    // 窗口 2：关键帧；窗口 3：组合动画。
    byId(g_panes[1], "kfPause")->addEventListener("click", [](kui::Event&) {
        Pane& p = g_panes[1];
        p.paused = !p.paused;
        showPaused(p, "kfStage", "kfPause", "keyframeState", 6);
    });
    byId(g_panes[2], "compPause")->addEventListener("click", [](kui::Event&) {
        Pane& p = g_panes[2];
        p.paused = !p.paused;
        showPaused(p, "compStage", "compPause", "compositeState", 8);
    });

    return kui::Platform::run();
}

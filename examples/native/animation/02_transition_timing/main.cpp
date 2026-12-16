// transition-timing-function：七个圆点走同一段距离、同一个时长，只有缓动函数不同（ease / linear / ease-in / ease-out /
// ease-in-out / steps(5, end) 与一条可以自己调的 cubic-bezier）。时长、起点（负的 transition-delay）由下拉选，
// Run 把所有圆点的 left 在 0% 与 100% 之间来回切，Reset 立刻回到起点；每个圆点监听 transitionstart / transitionend，
// 页面上的计数就是引擎真的开了几个过渡、收了几个。页面是同目录的 page.html（各语言共用），页面外壳用
// examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/animation/02_transition_timing";
constexpr int kDotCount = 7;

struct State {
    kui::Document* doc = nullptr;
    bool atEnd = false;              // 圆点现在（或正在去）的位置：false = 起点 0%，true = 终点 100%
    int durationMs = 1000;
    int startAt = 0;                 // 跳过一趟的百分之几（负的 transition-delay）
    int started = 0;
    int ended = 0;
    // 自定义曲线的四个数（x1 y1 x2 y2），滑块给的百分之一整数：65 / 0 / 35 / 100
    int curve[4] = {65, 0, 35, 100};
};

State g;

const char* const kFixedTiming[6] = {"ease", "linear", "ease-in", "ease-out", "ease-in-out", "steps(5, end)"};

void setText(const char* id, const std::string& text) {
    if (auto* element = g.doc->getElementById(id)) element->setTextContent(text);
}

std::string dotId(int i) { return "d" + std::to_string(i); }

// 0.65 / 0 / 1 这样的写法：百分之几按两位小数写，去掉多余的 0。
std::string number(int hundredths) {
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%g", hundredths / 100.0);
    return buffer;
}

std::string curveText() {
    return "cubic-bezier(" + number(g.curve[0]) + ", " + number(g.curve[1]) + ", " + number(g.curve[2]) + ", " +
           number(g.curve[3]) + ")";
}

void setStyle(const std::string& id, const char* property, const std::string& value) {
    if (auto* element = g.doc->getElementById(id)) element->style()->setProperty(property, value);
}

void showCounts() {
    setText("counts", "Started " + std::to_string(g.started) + " \xC2\xB7 Ended " + std::to_string(g.ended));
}

// 每个圆点的过渡写成内联样式：duration、负的 delay 与自己的缓动函数。
void applyTiming() {
    const std::string delay = "-" + std::to_string(g.durationMs * g.startAt / 100) + "ms";
    for (int i = 1; i <= kDotCount; ++i) {
        const std::string id = dotId(i);
        setStyle(id, "transition-property", "left");
        setStyle(id, "transition-duration", std::to_string(g.durationMs) + "ms");
        setStyle(id, "transition-delay", g.startAt > 0 ? delay : std::string("0ms"));
        setStyle(id, "transition-timing-function", i <= 6 ? std::string(kFixedTiming[i - 1]) : curveText());
    }
}

void resetCounts() {
    g.started = 0;
    g.ended = 0;
    showCounts();
}

void animate() {
    g.atEnd = !g.atEnd;
    applyTiming();
    resetCounts();
    for (int i = 1; i <= kDotCount; ++i) setStyle(dotId(i), "left", g.atEnd ? "100%" : "0%");
    setText("goBtn", g.atEnd ? "Run back" : "Run to end");
}

// Reset：transition-property 写成 none 再把 left 放回 0%，所有圆点立刻回到起点，正在跑的过渡一并取消
// （只把时长写成 0 取消不掉正在跑的过渡，见工作日志）。下一次 Run 的 applyTiming() 再把 transition-property 写回 left。
void reset() {
    g.atEnd = false;
    for (int i = 1; i <= kDotCount; ++i) {
        setStyle(dotId(i), "transition-property", "none");
        setStyle(dotId(i), "left", "0%");
    }
    resetCounts();
    setText("goBtn", "Run to end");
}

void showCurve() {
    static const char* const kValueIds[4] = {"x1v", "y1v", "x2v", "y2v"};
    for (int k = 0; k < 4; ++k) setText(kValueIds[k], number(g.curve[k]));
    setText("curveText", curveText());
    // 自定义曲线只影响第 7 个圆点的下一次过渡。
    setStyle(dotId(7), "transition-timing-function", curveText());
}

void onCurveInput(int index, const char* id) {
    g.curve[index] = static_cast<int>(std::lround(std::atof(kui::examples::controlValue(g.doc->getElementById(id)).c_str()) * 100));
    showCurve();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Timing Functions",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    applyTiming();
    for (int i = 1; i <= kDotCount; ++i) {
        auto* dot = doc->getElementById(dotId(i));
        dot->addEventListener("transitionstart", [](kui::Event&) {
            ++g.started;
            showCounts();
        });
        dot->addEventListener("transitionend", [](kui::Event&) {
            ++g.ended;
            showCounts();
        });
    }

    doc->getElementById("goBtn")->addEventListener("click", [](kui::Event&) { animate(); });
    doc->getElementById("resetBtn")->addEventListener("click", [](kui::Event&) { reset(); });

    doc->getElementById("duration")->addEventListener("change", [](kui::Event&) {
        g.durationMs = std::atoi(kui::examples::controlValue(g.doc->getElementById("duration")).c_str());
    });
    doc->getElementById("startAt")->addEventListener("change", [](kui::Event&) {
        g.startAt = std::atoi(kui::examples::controlValue(g.doc->getElementById("startAt")).c_str());
    });

    static const char* const kSliders[4] = {"x1", "y1", "x2", "y2"};
    for (int k = 0; k < 4; ++k) {
        doc->getElementById(kSliders[k])->addEventListener("input", [k](kui::Event&) { onCurveInput(k, kSliders[k]); });
    }

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

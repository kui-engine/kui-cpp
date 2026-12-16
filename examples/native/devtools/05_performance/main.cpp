// 性能监视：DevTools 的 Performance 面板读的数据，在应用内自己读一遍。
//   * 每 500ms 宿主向引擎要一份快照（CDP 的 Performance.snapshot：帧率、各阶段耗时、已画帧数、DOM 节点数、布局盒数）和最近的帧时间线
//     （Performance.getTimeline），画在右边：大数字、五个阶段的耗时条、计数、最近 30 帧的柱状图（超过 16.7 ms 的帧标红）；
//   * 左边是可以调的负载：Animate（CSS 动画让窗口一直在出帧，Boxes 选盒子个数）、额外的 DOM 节点（每次 +100，快照里的 DOM 节点数与布局盒数随之精确地涨）、
//     每 60ms 强制一次重新布局；再配一个 2 秒的测量（Measure 2 s）：这 2 秒里窗口画了多少帧、平均帧率；
//   * 命令都是进程内派发的 CDP，与外部的 DevTools 前端发的是同一条；DevTools 服务器在窗口创建后启动，角上显示端口与客户端数（不展示令牌）。
// 窗口是按需出帧的：没有动画、没有改动的时候不出帧，帧率 / 耗时读数停在最后一帧的值（页面上写「while drawing」）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "../devtools_runtime.h"

namespace {

constexpr const char* kEntryId = "native/devtools/05_performance";
constexpr kui::u32 kRefreshMs = 500;
constexpr kui::u32 kStressMs = 60;
constexpr kui::u32 kMeasureMs = 2000;
constexpr int kExtraStep = 100;
constexpr int kExtraMax = 2000;
constexpr std::size_t kTimelineFrames = 30;

namespace dt = kui::examples::devtools;

kui::Window* g_window = nullptr;
kui::Document* g_doc = nullptr;
int g_extra = 0;                    // 额外的 DOM 节点数
bool g_measuring = false;
bool g_wide = false;                // 强制布局：池子的宽度在 100% 与 92% 之间来回
kui::u32 g_stressTimer = 0;         // 0 = 没在跑
std::string g_timelineSignature;

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }
void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string fixed(double value, int digits) {
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.*f", digits, value);
    return buffer;
}

std::string repeat(const std::string& piece, int count) {
    std::string out;
    out.reserve(piece.size() * static_cast<std::size_t>(count > 0 ? count : 0));
    for (int i = 0; i < count; ++i) out += piece;
    return out;
}

// 一个阶段：耗时文字与耗时条（宽度 = 占这一帧总耗时的百分比，最多 100）。
void phase(const char* valueId, const char* barId, double ms, double frameMs) {
    setText(valueId, fixed(ms, 2) + " ms");
    const double percent = frameMs > 0.0001 ? std::min(100.0, ms * 100.0 / frameMs) : 0.0;
    byId(barId)->setAttribute("style", "width: " + fixed(percent, 0) + "%");
}

void renderTimeline() {
    const std::string response = dt::devToolsCommand(*g_window, "Performance.getTimeline");
    std::vector<std::string> frames = dt::arrayObjects(response, "frames");
    if (frames.size() > kTimelineFrames) frames.erase(frames.begin(), frames.end() - static_cast<std::ptrdiff_t>(kTimelineFrames));
    // 恒定 30 根柱子（没有帧的位置是空柱）：时间线自己的节点数不变，DOM 节点数 / 布局盒数读数里才看得出负载造成的变化。
    std::string html;
    for (std::size_t i = 0; i < kTimelineFrames - frames.size(); ++i) html += "<div class=\"bar none\" style=\"height: 2px\"></div>";
    for (const std::string& frame : frames) {
        const double total = dt::jsonNumber(frame, "total");
        const double height = std::max(2.0, std::min(54.0, total * 3.0));
        html += std::string("<div class=\"bar") + (total > 16.7 ? " slow" : "") + "\" style=\"height: " + fixed(height, 0) + "px\"></div>";
    }
    if (html == g_timelineSignature) return;
    g_timelineSignature = html;
    byId("timeline")->setInnerHTML(html);
}

void refresh() {
    const std::string snapshot = dt::resultOf(dt::devToolsCommand(*g_window, "Performance.snapshot"));
    const double frameMs = dt::jsonNumber(snapshot, "frameMs");
    setText("fps", fixed(dt::jsonNumber(snapshot, "fps"), 1));
    setText("frameMs", fixed(frameMs, 1));
    phase("msStyle", "barStyle", dt::jsonNumber(snapshot, "styleMs"), frameMs);
    phase("msLayout", "barLayout", dt::jsonNumber(snapshot, "layoutMs"), frameMs);
    phase("msPaint", "barPaint", dt::jsonNumber(snapshot, "paintMs"), frameMs);
    phase("msComposite", "barComposite", dt::jsonNumber(snapshot, "compositeMs"), frameMs);
    phase("msScript", "barScript", dt::jsonNumber(snapshot, "scriptMs"), frameMs);
    setText("domNodes", fixed(dt::jsonNumber(snapshot, "domNodeCount"), 0));
    setText("layoutBoxes", fixed(dt::jsonNumber(snapshot, "layoutBoxCount"), 0));
    setText("frameCount", fixed(dt::jsonNumber(snapshot, "frameCount"), 0));
    renderTimeline();
}

void buildStage() {
    const int count = std::atoi(kui::examples::controlValue(byId("boxCount")).c_str());
    byId("stage")->setInnerHTML(repeat("<i class=\"pbox\"></i>", count));
}

void renderPool() {
    byId("pool")->setInnerHTML(repeat("<i class=\"cell\"></i>", g_extra));
    setText("extraCount", std::to_string(g_extra));
}

void setStress(bool on) {
    if (on && g_stressTimer == 0) {
        g_stressTimer = kui::Platform::setInterval([]() {
            g_wide = !g_wide;
            byId("pool")->setAttribute("style", g_wide ? "width: 92%" : "width: 100%");
        }, kStressMs);
    } else if (!on && g_stressTimer != 0) {
        kui::Platform::clearTimer(g_stressTimer);
        g_stressTimer = 0;
        byId("pool")->removeAttribute("style");
    }
}

// 2 秒测量：开始时记下已画帧数，到点再读一次，差就是这 2 秒里窗口画了多少帧（帧率 = 帧数 / 2）。
// （CDP 还有 Performance.startRecording / stopRecording 的录制，但进程内派发每条命令都在文档上临时挂一个服务器、派发完就摘掉，摘掉时引擎会停止录制，所以录制只能靠真正连着的 DevTools 前端做。）
double frameCountNow() {
    return dt::jsonNumber(dt::resultOf(dt::devToolsCommand(*g_window, "Performance.snapshot")), "frameCount");
}

void startMeasure() {
    if (g_measuring) return;
    g_measuring = true;
    const double startFrames = frameCountNow();
    byId("measureBtn")->setAttribute("disabled", "");
    setText("measureState", "Measuring…");
    kui::Platform::setTimeout([startFrames]() {
        const long long frames = static_cast<long long>(frameCountNow() - startFrames);
        setText("measureState", "Drew " + std::to_string(frames) + (frames == 1 ? " frame" : " frames") + " in 2 s · " +
                                fixed(static_cast<double>(frames) / 2.0, 1) + " fps");
        g_measuring = false;
        byId("measureBtn")->removeAttribute("disabled");
    }, kMeasureMs);
}

} // namespace

int main() {
    kui::Platform::init();
    kui::Platform::setF12DevToolsEnabled(true);   // F12 起 DevTools 服务器并在系统浏览器里打开它

    auto window = kui::Window::create({
        .title  = "KUI — Performance Monitor",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    g_window = window.get();
    g_doc = doc;
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();                                  // 验证脚本设了环境变量时按它指定的端口起 DevTools
    dt::ensureDevTools(*window);
    dt::renderDevToolsTag(*window);
    buildStage();
    renderPool();
    refresh();

    kui::Platform::setInterval([]() {
        dt::renderDevToolsTag(*g_window);
        refresh();
    }, kRefreshMs);

    byId("animToggle")->addEventListener("change", [](kui::Event&) {
        byId("stage")->setClassName(kui::examples::controlChecked(byId("animToggle")) ? "running" : "");
    });
    byId("boxCount")->addEventListener("change", [](kui::Event&) { buildStage(); });
    byId("addNodes")->addEventListener("click", [](kui::Event&) {
        g_extra = std::min(kExtraMax, g_extra + kExtraStep);
        renderPool();
    });
    byId("clearNodes")->addEventListener("click", [](kui::Event&) {
        g_extra = 0;
        renderPool();
    });
    byId("stressToggle")->addEventListener("change", [](kui::Event&) { setStress(kui::examples::controlChecked(byId("stressToggle"))); });
    byId("measureBtn")->addEventListener("click", [](kui::Event&) { startMeasure(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

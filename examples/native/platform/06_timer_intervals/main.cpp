// 定时器：平台的三个定时器调用各演示一遍。setInterval 周期重复（计数器与进度条随它走，周期可选 50 / 100 / 250 / 500 毫秒，运行中改周期会重启定时器）；
// setTimeout 只触发一次（可以同时排好几个，页面显示还在等的个数与已经触发的个数）；clearTimer 取消任何一个（Stop 停掉周期定时器，Cancel pending 取消所有还没触发的 setTimeout）。
// 日志不再每次覆盖：每个动作追加一行带全局序号的记录（`[7] Timeout #2 fired`），最新在前，最多保留 8 行；Clear 清空（序号不归零）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <cstdlib>
#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/platform/06_timer_intervals";
constexpr int kLogMax = 8;

struct Pending {
    int seq;
    kui::u32 timer;
};

kui::Document* g_doc = nullptr;
int g_count = 0;
kui::u32 g_intervalTimer = 0;       // 0 = 没在跑
int g_period = 100;                 // 当前周期（毫秒）
int g_logSeq = 0;
std::vector<std::string> g_log;     // 最新在前
int g_timeoutSeq = 0;
int g_fired = 0;
std::vector<Pending> g_pending;     // 按排定的先后顺序

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

int selectedNumber(const char* id, int fallback) {
    const int value = std::atoi(kui::examples::controlValue(byId(id)).c_str());
    return value > 0 ? value : fallback;
}

void renderLog() {
    std::string joined;
    for (std::size_t i = 0; i < g_log.size(); ++i) {
        if (i) joined += "\n";
        joined += g_log[i];
    }
    setText("log", joined);
}

void logLine(const std::string& message) {
    ++g_logSeq;
    g_log.insert(g_log.begin(), "[" + std::to_string(g_logSeq) + "] " + message);
    if (static_cast<int>(g_log.size()) > kLogMax) g_log.pop_back();
    renderLog();
}

void renderInterval() {
    setText("counter", std::to_string(g_count));
    byId("bar")->style()->setProperty("width", std::to_string(g_count % 100) + "%");
    setText("intervalState", g_intervalTimer ? "Running · every " + std::to_string(g_period) + " ms" : std::string("Stopped"));
}

void renderPending() {
    setText("pending", std::to_string(g_pending.size()));
    setText("fired", std::to_string(g_fired));
}

void startInterval() {
    g_intervalTimer = kui::Platform::setInterval([]() {
        ++g_count;
        renderInterval();
    }, static_cast<kui::u32>(g_period));
}

void stopInterval() {
    if (!g_intervalTimer) return;
    kui::Platform::clearTimer(g_intervalTimer);
    g_intervalTimer = 0;
}

void onStart() {
    if (g_intervalTimer) return;
    g_period = selectedNumber("interval", 100);
    startInterval();
    logLine("Interval started (" + std::to_string(g_period) + " ms)");
    renderInterval();
}

void onStop() {
    if (!g_intervalTimer) return;
    stopInterval();
    logLine("Interval stopped at " + std::to_string(g_count));
    renderInterval();
}

void onReset() {
    stopInterval();
    g_count = 0;
    logLine("Interval reset");
    renderInterval();
}

void onIntervalChanged() {
    g_period = selectedNumber("interval", 100);
    if (g_intervalTimer) {
        stopInterval();
        startInterval();
        logLine("Interval changed to " + std::to_string(g_period) + " ms");
    }
    renderInterval();
}

void onTimeout(int seq) {
    for (std::size_t i = 0; i < g_pending.size(); ++i) {
        if (g_pending[i].seq == seq) {
            g_pending.erase(g_pending.begin() + static_cast<std::ptrdiff_t>(i));
            break;
        }
    }
    ++g_fired;
    logLine("Timeout #" + std::to_string(seq) + " fired");
    renderPending();
}

void onSchedule() {
    const int delay = selectedNumber("delay", 500);
    const int seq = ++g_timeoutSeq;
    const kui::u32 timer = kui::Platform::setTimeout([seq]() { onTimeout(seq); }, static_cast<kui::u32>(delay));
    g_pending.push_back({seq, timer});
    logLine("Timeout #" + std::to_string(seq) + " scheduled (" + std::to_string(delay) + " ms)");
    renderPending();
}

void onCancel() {
    if (g_pending.empty()) {
        logLine("No pending timeouts to cancel");
        return;
    }
    const std::vector<Pending> cancelled = g_pending;
    g_pending.clear();
    for (const Pending& item : cancelled) {
        kui::Platform::clearTimer(item.timer);
        logLine("Timeout #" + std::to_string(item.seq) + " cancelled");
    }
    renderPending();
}

void onClearLog() {
    g_log.clear();
    renderLog();
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Timer & Intervals",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    g_period = selectedNumber("interval", 100);
    renderInterval();
    renderPending();

    byId("startBtn")->addEventListener("click", [](kui::Event&) { onStart(); });
    byId("stopBtn")->addEventListener("click", [](kui::Event&) { onStop(); });
    byId("resetBtn")->addEventListener("click", [](kui::Event&) { onReset(); });
    byId("interval")->addEventListener("change", [](kui::Event&) { onIntervalChanged(); });
    byId("scheduleBtn")->addEventListener("click", [](kui::Event&) { onSchedule(); });
    byId("cancelBtn")->addEventListener("click", [](kui::Event&) { onCancel(); });
    byId("clearLogBtn")->addEventListener("click", [](kui::Event&) { onClearLog(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

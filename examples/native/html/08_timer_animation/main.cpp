// 定时器驱动的页面：宿主用 Platform::setInterval 起一个定时器，每一拍把本机本地时间写进 #clock（%H:%M:%S）与 #date（%Y-%m-%d %A），把 #progress 的宽度设成秒数 × 100 / 59 %
// （宽度变化带 0.3s 的过渡），并给 #counter 记一拍（Ticks: N）。右边的控件：下拉改拍的间隔（250 / 500 / 1000 / 2000 ms：清掉旧定时器、起一个新的）、Pause / Resume（清掉定时器 /
// 重起一个）、Reset ticks 把拍数清零。暂停的时候时钟不更新——它只在拍上读本地时间。页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；
// 本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <chrono>
#include <cstdlib>
#include <ctime>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/html/08_timer_animation";

struct State {
    kui::Document* doc = nullptr;
    kui::u32 timer = 0;      // 运行时的 setInterval 句柄
    bool running = true;
    int interval = 1000;
    int ticks = 0;
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

// 本机本地时间写进时钟、日期与进度条。
void showTime() {
    const auto now = std::chrono::system_clock::now();
    const auto seconds = std::chrono::system_clock::to_time_t(now);
    struct tm local;
#if defined(_WIN32)
    localtime_s(&local, &seconds);
#else
    localtime_r(&seconds, &local);
#endif
    char clockText[16], dateText[32];
    std::strftime(clockText, sizeof clockText, "%H:%M:%S", &local);
    std::strftime(dateText, sizeof dateText, "%Y-%m-%d %A", &local);
    setText("clock", clockText);
    setText("date", dateText);
    const std::string width = std::to_string(local.tm_sec * 100 / 59) + "%";
    if (auto* progress = byId("progress")) progress->style()->setProperty("width", width);
    setText("progressText", width);
}

void tick() {
    showTime();
    ++g.ticks;
    setText("counter", "Ticks: " + std::to_string(g.ticks));
}

void stopTimer() {
    if (g.timer != 0) kui::Platform::clearTimer(g.timer);
    g.timer = 0;
}

void startTimer() {
    stopTimer();
    g.timer = kui::Platform::setInterval([]() { tick(); }, static_cast<kui::u32>(g.interval));
}

// 间隔的读数：毫秒与每秒几拍。
void showInterval() {
    setText("intervalText", std::to_string(g.interval) + " ms");
    setText("rate", g.interval == 250 ? "4" : g.interval == 500 ? "2" : g.interval == 1000 ? "1" : "0.5");
}

// 运行 / 暂停的外观：状态标签与按钮文字。
void showState() {
    byId("stateTag")->setClassName(g.running ? "kx-tag kx-tag-success" : "kx-tag kx-tag-warning");
    setText("stateTag", g.running ? "Running" : "Paused");
    setText("pauseBtn", g.running ? "Pause" : "Resume");
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Timer Animation",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;
    showTime();
    showInterval();
    startTimer();

    doc->getElementById("interval")->addEventListener("change", [](kui::Event&) {
        g.interval = std::atoi(kui::examples::controlValue(byId("interval")).c_str());
        showInterval();
        if (g.running) startTimer();   // 暂停时只记下新间隔，Resume 的时候才用
    });
    doc->getElementById("pauseBtn")->addEventListener("click", [](kui::Event&) {
        g.running = !g.running;
        if (g.running) startTimer();
        else stopTimer();
        showState();
    });
    doc->getElementById("resetBtn")->addEventListener("click", [](kui::Event&) {
        g.ticks = 0;
        setText("counter", "Ticks: 0");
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

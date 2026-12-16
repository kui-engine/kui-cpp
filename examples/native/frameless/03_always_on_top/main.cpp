// 置顶窗口：Window::setAlwaysOnTop 在运行时切换。示例是一个小小的专注计时器（10 秒 / 5 分钟 / 25 分钟三个预设，Start / Pause / Reset）——
// 计时器放在别的程序上面才有意义，所以窗口一开始就是置顶的；标题栏上的 Pin 按钮随时切换：钉住时窗口始终在所有普通窗口之上，取消钉住就和普通窗口一样。
// 窗口是无边框的（整条标题栏是拖拽区，按钮是 no-drag），关闭按钮调 Window::requestClose()。
// 计时器用 Platform::setInterval 每秒走一格，只在运行时才有定时器（Pause / Reset / 走完都 clearTimer）；剩余秒数就是状态，页面是它的视图。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cstdio>
#include <string>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/frameless/03_always_on_top";
constexpr int kPresetSeconds[3] = {10, 5 * 60, 25 * 60};
const char* const kPresetIds[3] = {"preset10s", "preset5m", "preset25m"};

kui::Document* g_doc = nullptr;
kui::Window* g_window = nullptr;
bool g_pinned = true;
int g_preset = 2;            // 当前预设的下标
int g_remaining = kPresetSeconds[2];
bool g_running = false;
kui::u32 g_timer = 0;        // 运行时的 setInterval 句柄

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string clockText(int seconds) {
    char buffer[16];
    std::snprintf(buffer, sizeof buffer, "%02d:%02d", seconds / 60, seconds % 60);
    return buffer;
}

// 把剩余秒数、状态文字、按钮标签、预设高亮一次画进页面。
void render(const char* state) {
    setText("clock", clockText(g_remaining));
    byId("clock")->setClassName(g_remaining == 0 ? "clock done" : "clock");
    setText("timerState", state);
    setText("startBtn", g_running ? "Pause" : "Start");
    for (int i = 0; i < 3; ++i) {
        byId(kPresetIds[i])->setClassName(i == g_preset ? "kx-btn kx-btn-sm on" : "kx-btn kx-btn-sm");
    }
}

void stopTimer() {
    if (g_running) kui::Platform::clearTimer(g_timer);
    g_running = false;
}

void tick() {
    if (!g_running) return;
    if (g_remaining > 0) --g_remaining;
    if (g_remaining == 0) {
        stopTimer();
        render("Done");
    } else {
        render("Running");
    }
}

void startOrPause() {
    if (g_running) {
        stopTimer();
        render("Paused");
        return;
    }
    if (g_remaining == 0) g_remaining = kPresetSeconds[g_preset];   // 走完之后再点 Start：从头来
    g_running = true;
    g_timer = kui::Platform::setInterval([]() { tick(); }, 1000);
    render("Running");
}

void choosePreset(int index) {
    stopTimer();
    g_preset = index;
    g_remaining = kPresetSeconds[index];
    render("Ready");
}

// 切换置顶：Window::setAlwaysOnTop 现在就生效，标题栏按钮、读回的两行字都跟着变。
void applyPin(bool pinned) {
    g_pinned = pinned;
    g_window->setAlwaysOnTop(pinned);
    auto* button = byId("pinBtn");
    button->setClassName(pinned ? "win-btn wide pinned" : "win-btn wide");
    button->setAttribute("aria-pressed", pinned ? "true" : "false");
    button->setTextContent(pinned ? "Pinned" : "Pin");
    setText("pinFact", pinned ? "On" : "Off");
    setText("pinNote", pinned ? "Pinned: this window stays above every other window, even while you work in them."
                              : "Not pinned: this window behaves like any other and can be covered.");
}

} // namespace

int main() {
    kui::Platform::init();

    kui::WindowConfig config;
    config.title       = "KUI — Always On Top";
    config.width       = 480;
    config.height      = 400;
    config.frameless   = true;
    config.shadow      = true;
    config.alwaysOnTop = true;   // 创建时就置顶：页面标记里已经是 Pinned 状态、g_pinned 初值也是 true，启动时不再补调 setAlwaysOnTop
    auto window = kui::Window::create(config);
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    g_window = window.get();
    render("Ready");

    byId("pinBtn")->addEventListener("click", [](kui::Event&) { applyPin(!g_pinned); });
    byId("startBtn")->addEventListener("click", [](kui::Event&) { startOrPause(); });
    byId("resetBtn")->addEventListener("click", [](kui::Event&) {
        stopTimer();
        g_remaining = kPresetSeconds[g_preset];
        render("Ready");
    });
    for (int i = 0; i < 3; ++i) {
        byId(kPresetIds[i])->addEventListener("click", [i](kui::Event&) { choosePreset(i); });
    }

    byId("btn-close")->addEventListener("click", [](kui::Event&) { g_window->requestClose(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

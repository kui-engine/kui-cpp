// KUI Quick Start — Window：开一扇窗口加载页面（程序旁 assets/quickstart/02_window/page.html），点按钮改 DOM，用定时器驱动界面，
// 右上角切明暗主题；进事件循环，关窗口就退出。命令行给一个秒数（例如 1）就在这么多秒后自己退出，无人值守也能跑。
//   「Click me」：计数加一，状态行写点了几次；
//   「Start timer」：每 250 毫秒走一格，走满 3 格自己停（再点从 0 重来）——定时器回调只在事件循环里执行；
//   主题按钮：只切根元素的 data-theme，颜色全部来自共享样式里的 --kx-* 主题色。
// 标准输出：window opened: 800x600、（给了秒数时）auto quit after N s、退出前 event loop returned <退出码>。找不到页面退出码 2。
//
// 单文件、只用公开 API（<kui/kui.h>）：原生 C++ SDK 与 C++ Wrapper 同源编译这一份，两边写法相同。
// C / Go / Rust 版在 examples/{c,go,rust}/quickstart/02_window/，行为与输出一字不差（同一份用例核对五种语言）。
#include <kui/kui.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

constexpr int kTimerSteps = 3;
constexpr kui::u32 kTimerIntervalMs = 250;

kui::Document* g_doc = nullptr;
int g_clicks = 0;
int g_ticks = 0;
kui::u32 g_timer = 0;

// 文件路径交给 KUI 时用 UTF-8（C++17 的 u8string 是 std::string，C++20 起是 std::u8string，两种都接）。
std::string utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

std::string clickedText(int clicks) {
    if (clicks == 1) return "Clicked 1 time";
    return "Clicked " + std::to_string(clicks) + " times";
}

void onTick() {
    ++g_ticks;
    if (g_ticks < kTimerSteps) {
        setText("ticks", "Timer ticks: " + std::to_string(g_ticks));
        return;
    }
    kui::Platform::clearTimer(g_timer);   // 在自己的回调里停掉也可以
    g_timer = 0;
    setText("ticks", "Timer ticks: " + std::to_string(g_ticks) + " (stopped)");
}

void startTimer() {
    if (g_timer != 0) kui::Platform::clearTimer(g_timer);
    g_ticks = 0;
    setText("ticks", "Timer ticks: 0");
    g_timer = kui::Platform::setInterval(onTick, kTimerIntervalMs);
}

// 页面随程序分发：可执行文件旁 assets/quickstart/02_window/page.html（共享样式在 assets/_shared/）。程序目录取自 argv[0]；
// argv[0] 是相对路径、工作目录又不是启动时那个时（例如从别处启动并把工作目录设成程序目录），再按当前目录找一次。
std::filesystem::path findPage(const char* argv0) {
    const std::filesystem::path relative = "assets/quickstart/02_window/page.html";
    for (const auto& base : {std::filesystem::absolute(argv0).parent_path(), std::filesystem::current_path()}) {
        if (std::filesystem::is_regular_file(base / relative)) return base / relative;
    }
    return {};
}

} // namespace

int main(int argc, char** argv) {
    const int seconds = argc > 1 ? std::atoi(argv[1]) : 0;
    const std::filesystem::path page = findPage(argv[0]);
    if (page.empty()) {
        std::fprintf(stderr, "page not found: assets/quickstart/02_window/page.html\n");
        return 2;
    }

    kui::Platform::init();
    auto window = kui::Window::create({
        .title  = "KUI Quick Start — Window",
        .width  = 800,
        .height = 600,
    });
    // 测试开关：设了 KUI_EXAMPLE_DEVTOOLS_PORT=<端口>（scripts/verify_example_ports.py 会设）就在这个端口起 DevTools，
    // 自动化用例才能点按钮、读回 DOM；平时没设，什么也不做。
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)   // getenv：只读一个环境变量
#endif
    const char* port = std::getenv("KUI_EXAMPLE_DEVTOOLS_PORT");
#ifdef _MSC_VER
#pragma warning(pop)
#endif
    if (port && *port) window->startDevTools(static_cast<kui::u16>(std::atoi(port)));

    g_doc = window->document();
    g_doc->loadFile(utf8(page));
    std::printf("window opened: 800x600\n");

    g_doc->getElementById("clickBtn")->addEventListener("click", [](kui::Event&) {
        ++g_clicks;
        setText("count", std::to_string(g_clicks));
        setText("status", clickedText(g_clicks));
    });
    g_doc->getElementById("timerBtn")->addEventListener("click", [](kui::Event&) { startTimer(); });
    // 明暗两套主题只差根元素上的 data-theme
    g_doc->getElementById("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    if (seconds > 0) {
        std::printf("auto quit after %d s\n", seconds);
        kui::Platform::setTimeout([] { kui::Platform::quit(0); }, static_cast<kui::u32>(seconds) * 1000);
    }
    std::fflush(stdout);
    const int code = kui::Platform::run();   // 阻塞到 quit 或窗口关闭
    std::printf("event loop returned %d\n", code);
    window.reset();              // 先销毁窗口，再关平台
    kui::Platform::shutdown();
    return code;
}

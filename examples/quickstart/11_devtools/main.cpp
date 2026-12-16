// KUI Quick Start — DevTools：开一扇窗口加载页面（程序旁 assets/quickstart/11_devtools/page.html），启动内建的 DevTools 服务，
// 把端口与调试地址打印出来、写进页面，然后进事件循环，关窗口就退出。命令行给一个秒数（例如 1）就在这么多秒后自己退出，无人值守也能跑。
//   DevTools 端口：设了环境变量 KUI_EXAMPLE_DEVTOOLS_PORT 就用它（scripts/verify_example_ports.py 经这个端口连进来读页面），
//                  否则传 0 由引擎分配（从 9229 起找第一个空闲端口）；地址里带访问令牌，浏览器打开它就能调试这个窗口；
//   「Ping」：连进来的工具（或你自己）点它，计数加一——证明页面活着、事件循环在跑；
//   主题按钮：只切根元素的 data-theme，颜色全部来自共享样式里的 --kx-* 主题色。
// 标准输出：window opened: 800x600、devtools started on port <端口>、devtools url: <地址>、（给了秒数时）auto quit after N s、
// 退出前 event loop returned <退出码>。DevTools 起不来退出码 1，找不到页面 2。
//
// 单文件、只用公开 API（<kui/kui.h>）：原生 C++ SDK 与 C++ Wrapper 同源编译这一份，两边写法相同。
// C / Go / Rust 版在 examples/{c,go,rust}/quickstart/11_devtools/，行为与输出一字不差（同一份用例核对五种语言）。
#include <kui/kui.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

kui::Document* g_doc = nullptr;
int g_pings = 0;

// 文件路径交给 KUI 时用 UTF-8（C++17 的 u8string 是 std::string，C++20 起是 std::u8string，两种都接）。
std::string utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

// 页面随程序分发：可执行文件旁 assets/quickstart/11_devtools/page.html（共享样式在 assets/_shared/）。程序目录取自 argv[0]；
// argv[0] 是相对路径、工作目录又不是启动时那个时（例如从别处启动并把工作目录设成程序目录），再按当前目录找一次。
std::filesystem::path findPage(const char* argv0) {
    const std::filesystem::path relative = "assets/quickstart/11_devtools/page.html";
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
        std::fprintf(stderr, "page not found: assets/quickstart/11_devtools/page.html\n");
        return 2;
    }

    kui::Platform::init();
    auto window = kui::Window::create({
        .title  = "KUI Quick Start — DevTools",
        .width  = 800,
        .height = 600,
    });
    g_doc = window->document();
    g_doc->loadFile(utf8(page));
    std::printf("window opened: 800x600\n");

    // DevTools 端口：KUI_EXAMPLE_DEVTOOLS_PORT（测试用）或 0（引擎从 9229 起找空闲端口）。起不来时返回空指针。
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)   // getenv：只读一个环境变量
#endif
    const char* portText = std::getenv("KUI_EXAMPLE_DEVTOOLS_PORT");
#ifdef _MSC_VER
#pragma warning(pop)
#endif
    const auto requested = static_cast<kui::u16>(portText && *portText ? std::atoi(portText) : 0);
    kui::DevToolsServer* server = window->startDevTools(requested);
    if (!server) {
        std::fprintf(stderr, "FAILED: DevTools did not start\n");
        window.reset();
        kui::Platform::shutdown();
        return 1;
    }
    const unsigned port = server->port();
    const std::string url = window->devToolsUrl();   // http://localhost:<端口>?token=<访问令牌>
    std::printf("devtools started on port %u\n", port);
    std::printf("devtools url: %s\n", url.c_str());
    setText("status", "Running on port " + std::to_string(port));
    g_doc->getElementById("status")->setAttribute("class", "kx-tag kx-tag-success");
    setText("url", url);

    g_doc->getElementById("ping")->addEventListener("click", [](kui::Event&) {
        ++g_pings;
        setText("pings", std::to_string(g_pings));
    });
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
    window.reset();              // 先销毁窗口（DevTools 服务随窗口停止），再关平台
    kui::Platform::shutdown();
    return code;
}

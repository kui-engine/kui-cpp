// KUI Quick Start — Platform Info：不开窗口，向平台层查询操作系统名与版本、显示器数量、主显示器的尺寸与缩放，写进页面（程序旁
// assets/quickstart/06_platform_info/page.html，加载进一个文档）并逐行打印，跑完退出（成功 0，失败 1，找不到页面 2）。
// 数值随机器而变：尺寸是主显示器在虚拟屏幕坐标里的大小（逻辑像素），缩放是它的 DPI 缩放比例。
//
// 单文件、只用公开 API（<kui/kui.h>）：原生 C++ SDK 与 C++ Wrapper 同源编译这一份，两边写法相同。
// Wrapper 出错时抛异常，原生 C++ 不抛，所以整段放在 try 里。
// C / Go / Rust 版在 examples/{c,go,rust}/quickstart/06_platform_info/，打印的格式与这里一字不差（同一份用例核对五种语言的输出）。
#include <kui/kui.h>

#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>

namespace {

// 文件路径交给 KUI 时用 UTF-8（C++17 的 u8string 是 std::string，C++20 起是 std::u8string，两种都接）。
std::string utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

int run(const std::filesystem::path& page) {
    // 平台查询：操作系统、全部显示器、主显示器
    const std::string os = kui::Platform::osName() + " " + kui::Platform::osVersion();
    const auto monitors = kui::Platform::monitors();
    const auto primary = kui::Platform::primaryMonitor();
    char size[64];
    std::snprintf(size, sizeof size, "%.0f x %.0f", static_cast<double>(primary.bounds.width),
                  static_cast<double>(primary.bounds.height));
    char scale[32];
    std::snprintf(scale, sizeof scale, "%.2f", static_cast<double>(primary.scale));

    auto doc = kui::Document::create();
    doc->loadFile(utf8(page));
    std::printf("page loaded: assets/quickstart/06_platform_info/page.html\n");
    const char* ids[] = {"os", "monitors", "primary", "scale"};
    const std::string values[] = {os, std::to_string(monitors.size()), size, scale};
    for (int i = 0; i < 4; ++i) {
        kui::Element* element = doc->getElementById(ids[i]);
        if (!element) {
            std::fprintf(stderr, "FAILED: page.html has no #%s\n", ids[i]);
            return 1;
        }
        element->setTextContent(values[i]);
    }

    std::printf("OS: %s\n", os.c_str());
    std::printf("Monitors: %zu\n", monitors.size());
    std::printf("Primary monitor: %s, scale %s\n", size, scale);
    if (monitors.empty()) return 1;
    std::printf("PASS\n");
    return 0;
}

// 页面随程序分发：可执行文件旁 assets/quickstart/06_platform_info/page.html（共享样式在 assets/_shared/）。
// argv[0] 是相对路径、工作目录又不是启动时那个时（例如从别处启动并把工作目录设成程序目录），再按当前目录找一次。
std::filesystem::path findPage(const char* argv0) {
    const std::filesystem::path relative = "assets/quickstart/06_platform_info/page.html";
    for (const auto& base : {std::filesystem::absolute(argv0).parent_path(), std::filesystem::current_path()}) {
        if (std::filesystem::is_regular_file(base / relative)) return base / relative;
    }
    return {};
}

} // namespace

int main(int argc, char** argv) {
    (void)argc;
    const std::filesystem::path page = findPage(argv[0]);
    if (page.empty()) {
        std::fprintf(stderr, "page not found: assets/quickstart/06_platform_info/page.html\n");
        return 2;
    }
    try {
        kui::Platform::init();   // 显示器信息来自平台层
        const int code = run(page);
        kui::Platform::shutdown();
        return code;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAILED: %s\n", error.what());
        return 1;
    }
}

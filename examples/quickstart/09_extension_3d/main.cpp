// KUI Quick Start — 3D Extension：不开窗口，从一个目录加载 DOM 元素扩展，确认 3D 扩展提供的 <kui-3d-view> 已经可用，
// 把结果写进页面（程序旁 assets/quickstart/09_extension_3d/page.html）并逐行打印，跑完退出（可用 0，没有 1，找不到页面 2）。
// 扩展目录默认是程序所在目录（各 SDK 包把 kui_ext_3d 和它要的 procedural_pbr.filamat 放在程序旁），命令行第一个参数可以换成别的目录。
//
// 单文件、只用公开 API（<kui/kui.h> 与扩展管理器的公开头 <kui/extension/extension_manager.h>）：原生 C++ SDK 与 C++ Wrapper
// 同源编译这一份，两边写法相同。C / Go / Rust 版在 examples/{c,go,rust}/quickstart/09_extension_3d/，打印的每一行与这里一字不差
// （同一份用例核对五种语言的输出）。
#include <kui/kui.h>
#include <kui/extension/extension_manager.h>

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

int run(const std::filesystem::path& page, const std::string& directory, const char* shown) {
    auto doc = kui::Document::create();
    // 先加载扩展、再加载页面：页面里出现的扩展标签（如 <kui-3d-view>）在解析时就由扩展创建。
    doc->initExtensions(directory);
    doc->loadFile(utf8(page));
    std::printf("page loaded: assets/quickstart/09_extension_3d/page.html\n");

    // 扩展管理器归文档所有：数一数载入了几个扩展，再按标签名问 <kui-3d-view> 是否由某个扩展提供
    const std::size_t count = doc->extensionManager()->count();
    const bool available = doc->extensionManager()->isExtensionLoaded("kui-3d-view");
    std::printf("extension directory: %s\n", shown);
    std::printf("extensions loaded: %zu\n", count);
    std::printf("kui-3d-view available: %s\n", available ? "yes" : "no");

    // 结果也写进页面（不开窗口时看不见，换成开窗的程序就是这几行）
    if (auto* element = doc->getElementById("dir")) element->setTextContent(shown);
    if (auto* element = doc->getElementById("count")) element->setTextContent(std::to_string(count));
    if (auto* element = doc->getElementById("view")) element->setTextContent(available ? "yes" : "no");

    if (!available) return 1;
    std::printf("PASS\n");
    return 0;
}

// 页面随程序分发：可执行文件旁 assets/quickstart/09_extension_3d/page.html（共享样式在 assets/_shared/）。程序目录取自 argv[0]；
// argv[0] 是相对路径、工作目录又不是启动时那个时（例如从别处启动并把工作目录设成程序目录），再按当前目录找一次。
std::filesystem::path findPage(const char* argv0) {
    const std::filesystem::path relative = "assets/quickstart/09_extension_3d/page.html";
    for (const auto& base : {std::filesystem::absolute(argv0).parent_path(), std::filesystem::current_path()}) {
        if (std::filesystem::is_regular_file(base / relative)) return base / relative;
    }
    return {};
}

} // namespace

int main(int argc, char** argv) {
    const std::filesystem::path page = findPage(argv[0]);
    if (page.empty()) {
        std::fprintf(stderr, "page not found: assets/quickstart/09_extension_3d/page.html\n");
        return 2;
    }
    // 扩展目录：给了参数就用参数（原样打印），否则是程序所在目录——找到页面的那个目录（page 是 <它>/assets/quickstart/09_extension_3d/page.html，
    // 往上四级），打印成 "(program directory)"（路径因机器而异）
    const std::string directory =
        argc > 1 ? std::string(argv[1]) : utf8(page.parent_path().parent_path().parent_path().parent_path());
    const char* shown = argc > 1 ? argv[1] : "(program directory)";
    try {
        kui::Platform::init();
        const int code = run(page, directory, shown);   // 文档在 run 里，返回时已销毁
        kui::Platform::shutdown();
        return code;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAILED: %s\n", error.what());
        return 1;
    }
}

// KUI Quick Start — Lua Script：不开窗口，把页面（程序旁 assets/quickstart/03_lua_script/page.html）加载进一个文档，
// 建一个 Lua 脚本引擎、绑到这个文档，让脚本改页面里的 #output，再由宿主把结果读回来，跑完退出（成功 0，失败 1，找不到页面 2）。
//
// 单文件、只用公开 API（<kui/kui.h> 与脚本引擎的公开头）：原生 C++ SDK 与 C++ Wrapper 同源编译这一份，两边写法相同。
// Wrapper 出错时抛异常，原生 C++ 不抛，所以整段放在 try 里。没有编进 Lua 的构建里 ScriptEngine::create() 返回空。
// C / Go / Rust 版在 examples/{c,go,rust}/quickstart/03_lua_script/，打印的每一行与这里一字不差（同一份用例核对五种语言的输出）。
#include <kui/kui.h>
#include <kui/script/script_engine.h>

#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>

namespace {

// 宿主执行的脚本：改 #output 的文字，再把改后的文字作为返回值交回宿主。
const char* kScript =
    "local output = document:getElementById('output')\n"
    "output.textContent = 'Lua result: ' .. tostring(6 * 7)\n"
    "return output.textContent";

// 文件路径交给 KUI 时用 UTF-8（C++17 的 u8string 是 std::string，C++20 起是 std::u8string，两种都接）。
std::string utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

int run(const std::filesystem::path& page) {
    auto doc = kui::Document::create();
    doc->loadFile(utf8(page));
    std::printf("page loaded: assets/quickstart/03_lua_script/page.html\n");

    auto engine = kui::ScriptEngine::create();
    if (!engine) {
        std::fprintf(stderr, "FAILED: this KUI build has no Lua scripting\n");
        return 1;
    }
    engine->bindDocument(doc.get());                         // 脚本里的 document 就是这个文档
    doc->getElementById("script")->setTextContent(kScript);  // 页面上显示要执行的脚本

    const kui::ScriptResult result = engine->eval(kScript, "03_lua_script");
    if (!result.success) {
        std::fprintf(stderr, "FAILED: Lua error: %s\n", result.error.c_str());
        return 1;
    }
    std::printf("Lua returned: %s\n", result.value.asString().c_str());

    // 宿主从 DOM 读回脚本写进去的文字
    const std::string text = doc->getElementById("output")->textContent();
    std::printf("#output now: %s\n", text.c_str());
    if (text != "Lua result: 42") return 1;
    std::printf("PASS\n");
    return 0;
}

// 页面随程序分发：可执行文件旁 assets/quickstart/03_lua_script/page.html（共享样式在 assets/_shared/）。
// argv[0] 是相对路径、工作目录又不是启动时那个时（例如从别处启动并把工作目录设成程序目录），再按当前目录找一次。
std::filesystem::path findPage(const char* argv0) {
    const std::filesystem::path relative = "assets/quickstart/03_lua_script/page.html";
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
        std::fprintf(stderr, "page not found: assets/quickstart/03_lua_script/page.html\n");
        return 2;
    }
    try {
        return run(page);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAILED: %s\n", error.what());
        return 1;
    }
}

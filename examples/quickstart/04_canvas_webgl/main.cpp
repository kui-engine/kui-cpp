// KUI Quick Start — Canvas & WebGL：开一扇窗口加载页面（程序旁 assets/quickstart/04_canvas_webgl/page.html），建一个 Lua 脚本引擎绑到文档，
// 由 Lua 从页面里的两块 <canvas> 取 2d 与 webgl 上下文各画一笔：2d 填一个矩形，webgl 用清屏色涂满整块画布。
//   「Change colors」：宿主再调一次脚本里的 paint，换下一组颜色重画（宿主随时可以调用 Lua 里定义的函数）；
//   主题按钮：只切根元素的 data-theme。
// 画布要渲染后端（WebGL 上下文建在窗口的 GL 设备上）——单独 create 的文档没有渲染后端，getContext('webgl') 会返回 nil，所以这个示例开窗。
// 标准输出：Canvas 2D context: yes / WebGL context: yes、（给了秒数时）auto quit after N s、退出前 event loop returned <退出码>。
// 命令行给一个秒数（例如 1）就在这么多秒后自己退出。两个上下文有一个没取到退出码 1，找不到页面退出码 2。
//
// 单文件、只用公开 API（<kui/kui.h> 与脚本引擎的公开头）：原生 C++ SDK 与 C++ Wrapper 同源编译这一份，两边写法相同。
// C / Go / Rust 版在 examples/{c,go,rust}/quickstart/04_canvas_webgl/，行为与输出一字不差（同一份用例核对五种语言）。
#include <kui/kui.h>
#include <kui/script/script_engine.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

// 脚本先定义 paint(fill, r, g, b)：2d 清空后填一个矩形，webgl 在 beginFrame / endFrame 之间清屏成 (r, g, b)
// （endFrame 把这一帧交给画布显示），再把两个上下文是否取到写进页面；
// 最后用第一组颜色画一次。宿主之后换颜色时直接调用 paint。
const char* kScript =
    "local canvas2d = document:getElementById('canvas2d')\n"
    "local ctx = canvas2d:getContext('2d')\n"
    "local gl = document:getElementById('webgl'):getContext('webgl')\n"
    "function paint(fill, r, g, b)\n"
    "  if ctx then\n"
    "    ctx:clearRect(0, 0, 240, 140)\n"
    "    ctx.fillStyle = fill\n"
    "    ctx:fillRect(20, 20, 200, 100)\n"
    "  end\n"
    "  if gl then\n"
    "    gl:beginFrame()\n"
    "    gl:clearColor(r, g, b, 1.0)\n"
    "    gl:clear(gl.COLOR_BUFFER_BIT)\n"
    "    gl:endFrame()\n"
    "  end\n"
    "end\n"
    "document:getElementById('ctx2d').textContent = ctx and 'yes' or 'no'\n"
    "document:getElementById('ctxgl').textContent = gl and 'yes' or 'no'\n"
    "paint('#2563eb', 0.0625, 0.75, 0.5)";

// 「Change colors」轮流用的两组颜色：2d 的填充色、webgl 的清屏色（0～1）。
const char* const kSecondColors = "paint('#f59e0b', 0.5, 0.25, 0.875)";
const char* const kFirstColors = "paint('#2563eb', 0.0625, 0.75, 0.5)";

kui::Document* g_doc = nullptr;
kui::ScriptEngine* g_engine = nullptr;
int g_round = 0;

// 文件路径交给 KUI 时用 UTF-8（C++17 的 u8string 是 std::string，C++20 起是 std::u8string，两种都接）。
std::string utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

std::string textOf(const char* id) {
    auto* element = g_doc->getElementById(id);
    return element ? element->textContent() : std::string();
}

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

// 页面随程序分发：可执行文件旁 assets/quickstart/04_canvas_webgl/page.html（共享样式在 assets/_shared/）。程序目录取自 argv[0]；
// argv[0] 是相对路径、工作目录又不是启动时那个时（例如从别处启动并把工作目录设成程序目录），再按当前目录找一次。
std::filesystem::path findPage(const char* argv0) {
    const std::filesystem::path relative = "assets/quickstart/04_canvas_webgl/page.html";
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
        std::fprintf(stderr, "page not found: assets/quickstart/04_canvas_webgl/page.html\n");
        return 2;
    }

    kui::Platform::init();
    auto window = kui::Window::create({
        .title  = "KUI Quick Start — Canvas & WebGL",
        .width  = 800,
        .height = 600,
    });
    // 测试开关：设了 KUI_EXAMPLE_DEVTOOLS_PORT=<端口>（scripts/verify_example_ports.py 会设）就在这个端口起 DevTools，
    // 自动化用例才能点按钮、读回 DOM 与像素；平时没设，什么也不做。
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

    auto engine = kui::ScriptEngine::create();
    if (!engine) {
        std::fprintf(stderr, "FAILED: this KUI build has no Lua scripting\n");
        return 1;
    }
    g_engine = engine.get();
    g_engine->bindDocument(g_doc);   // 脚本里的 document 就是窗口的文档
    const kui::ScriptResult result = g_engine->eval(kScript, "04_canvas_webgl");
    if (!result.success) {
        std::fprintf(stderr, "FAILED: Lua error: %s\n", result.error.c_str());
        return 1;
    }
    const std::string has2d = textOf("ctx2d");
    const std::string hasGl = textOf("ctxgl");
    std::printf("Canvas 2D context: %s\n", has2d.c_str());
    std::printf("WebGL context: %s\n", hasGl.c_str());
    if (has2d != "yes" || hasGl != "yes") return 1;

    g_doc->getElementById("colorBtn")->addEventListener("click", [](kui::Event&) {
        g_round = 1 - g_round;
        g_engine->eval(g_round == 1 ? kSecondColors : kFirstColors, "04_canvas_webgl");
        setText("round", g_round == 1 ? "Colors: second set" : "Colors: first set");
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
    engine.reset();              // 先放掉脚本引擎，再销毁窗口，最后关平台
    window.reset();
    kui::Platform::shutdown();
    return code;
}

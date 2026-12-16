// KUI Quick Start — PDF Export：开一扇窗口加载页面（程序旁 assets/quickstart/10_pdf_export/page.html），窗口里这张页面就是被导出的文档：
// 一启动就把它导出成 A4、带大纲的 PDF（系统临时目录下的 kui-quickstart-pdf-export.pdf），把结果写进页面右边的卡片，然后进事件循环，
// 关窗口就退出。命令行给一个秒数（例如 1）就在这么多秒后自己退出，无人值守也能跑。
//   「Export again」：再导出一次（覆盖同一个文件），状态行写导出了几次；
//   主题按钮：只切根元素的 data-theme，颜色全部来自共享样式里的 --kx-* 主题色。
// 页面里的 @media print 规则决定 PDF 里有什么：页头、按钮与结果卡在导出时隐藏，只留左边的报告。
// 导出要用文档的渲染后端（排版的字体度量与 PDF 输出）：原生 C++ 里窗口的文档才有，单独 Document::create() 的文档导不出（printToPDF 返回 false），
// 所以这个示例开窗。
// 标准输出：window opened: 800x600、pdf written: kui-quickstart-pdf-export.pdf in the temporary directory、（给了秒数时）
// auto quit after N s、退出前 event loop returned <退出码>。第一次导出失败退出码 1，找不到页面 2。
//
// 单文件、只用公开 API（<kui/kui.h>）：原生 C++ SDK 与 C++ Wrapper 同源编译这一份，两边写法相同。
// C / Go / Rust 版在 examples/{c,go,rust}/quickstart/10_pdf_export/，行为与输出一字不差（同一份用例核对五种语言）。
#include <kui/kui.h>

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <string>
#include <system_error>

namespace {

constexpr const char* kFileName = "kui-quickstart-pdf-export.pdf";

kui::Document* g_doc = nullptr;
std::filesystem::path g_output;
int g_exports = 0;

// 文件路径交给 KUI 时用 UTF-8（C++17 的 u8string 是 std::string，C++20 起是 std::u8string，两种都接）。
std::string utf8(const std::filesystem::path& path) {
    const auto text = path.generic_u8string();
    return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

// 把整份文档导出成 PDF，再看文件是否写出、有多大，结果写进页面。成功（写出了非空文件）返回 true。
bool exportPdf() {
    kui::PDFOptions options;
    options.title = "KUI Quick Start — PDF Export";
    options.author = "KUI";
    options.pageWidth_pt = 595.0f;   // A4：595 × 842 pt
    options.pageHeight_pt = 842.0f;
    options.generatePDFOutline = true;
    bool written = false;
    try {
        written = g_doc->printToPDF(utf8(g_output), options);
    } catch (const std::exception&) {
        // 写不出来时原生 C++ 返回 false，C++ Wrapper 抛异常（C ABI 返回 KUI_ERR_IO）：两种都当作没写出
    }

    std::error_code error;
    const auto bytes = written ? std::filesystem::file_size(g_output, error) : 0;
    const bool ok = written && !error && bytes > 0;
    if (ok) ++g_exports;
    auto* status = g_doc->getElementById("status");
    status->setTextContent(!ok ? std::string("Export failed")
                               : g_exports == 1 ? std::string("Exported 1 time")
                                                : "Exported " + std::to_string(g_exports) + " times");
    status->setAttribute("class", ok ? "kx-tag kx-tag-success" : "kx-tag kx-tag-danger");
    setText("path", utf8(g_output));
    setText("size", std::to_string(ok ? bytes : 0) + " bytes");
    return ok;
}

// 页面随程序分发：可执行文件旁 assets/quickstart/10_pdf_export/page.html（共享样式在 assets/_shared/）。程序目录取自 argv[0]；
// argv[0] 是相对路径、工作目录又不是启动时那个时（例如从别处启动并把工作目录设成程序目录），再按当前目录找一次。
std::filesystem::path findPage(const char* argv0) {
    const std::filesystem::path relative = "assets/quickstart/10_pdf_export/page.html";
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
        std::fprintf(stderr, "page not found: assets/quickstart/10_pdf_export/page.html\n");
        return 2;
    }
    g_output = std::filesystem::temp_directory_path() / kFileName;

    kui::Platform::init();
    auto window = kui::Window::create({
        .title  = "KUI Quick Start — PDF Export",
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

    int code = 1;
    if (!exportPdf()) {
        std::fprintf(stderr, "FAILED: the PDF was not written: %s\n", utf8(g_output).c_str());
    } else {
        std::printf("pdf written: %s in the temporary directory\n", kFileName);
        g_doc->getElementById("exportBtn")->addEventListener("click", [](kui::Event&) { exportPdf(); });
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
        code = kui::Platform::run();   // 阻塞到 quit 或窗口关闭
        std::printf("event loop returned %d\n", code);
    }
    window.reset();              // 先销毁窗口，再关平台
    kui::Platform::shutdown();
    return code;
}

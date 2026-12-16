// 打印成 PDF：Document::printToPDF——窗口里这页就是被打印的文档。左边的报告 #report 有 12 个小节，滑块决定打印前几个（宿主写 #report 的 data-n 属性，页面里的规则把其余的小节隐藏）；
// 打印时引擎自动启用 @media print：页头、控件栏隐藏（.no-print）、报告不再限高滚动、每个小节后换页（最后一个除外），@page 带页眉页脚与页码。
// 下拉选纸张（A4 / Letter，写进 PDFOptions 的页宽页高），文本框是 PDF 的标题。Export PDF 把文档写成文件，宿主再把文件读回来解析真实的内容：
// 页数（页树根节点的 /Count，所有 /Count 里最大的那个）、纸张（第一个 /MediaBox）、标题（/Title），加上文件大小与 printToPDF 的耗时，写进右边的 Result。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "../../common/demo_runtime.h"

namespace fs = std::filesystem;

namespace {

constexpr const char* kEntryId = "native/html/23_print_pdf";

struct State {
    kui::Document* doc = nullptr;
    int sections = 6;
    std::string paper = "a4";
    fs::path file;   // 输出的 PDF
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

std::string format1(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.1f", value);
    return buffer;
}

std::string readBytes(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// 所有 "/Count <数字>" 里最大的那个：页树根节点的 /Count 就是总页数（中间节点只数各自的子树）。
int pdfPages(const std::string& bytes) {
    int best = 0;
    const std::string key = "/Count ";
    for (std::size_t at = bytes.find(key); at != std::string::npos; at = bytes.find(key, at + key.size())) {
        best = std::max(best, std::atoi(bytes.c_str() + at + key.size()));
    }
    return best;
}

// 第一个 "/MediaBox [a b c d]"：纸张是后两个数（pt）。
std::string pdfPaper(const std::string& bytes) {
    const std::size_t at = bytes.find("/MediaBox [");
    if (at == std::string::npos) return "?";
    double v[4] = {0, 0, 0, 0};
    if (std::sscanf(bytes.c_str() + at + 11, "%lf %lf %lf %lf", &v[0], &v[1], &v[2], &v[3]) != 4) return "?";
    return std::to_string(static_cast<int>(std::lround(v[2] - v[0]))) + " × " + std::to_string(static_cast<int>(std::lround(v[3] - v[1]))) + " pt";
}

// "/Title (…)"：括号里的文字（ASCII 标题）。
std::string pdfTitle(const std::string& bytes) {
    const std::size_t at = bytes.find("/Title (");
    if (at == std::string::npos) return "(none)";
    const std::size_t start = at + 8;
    const std::size_t end = bytes.find(')', start);
    return end == std::string::npos ? std::string("(none)") : bytes.substr(start, end - start);
}

void showSections() {
    setText("sectionsValue", std::to_string(g.sections));
    setText("count", std::to_string(g.sections) + (g.sections == 1 ? " section" : " sections"));
    byId("report")->setAttribute("data-n", std::to_string(g.sections));
}

void showResult(bool ok, const std::string& status, const std::string& pages, const std::string& title, const std::string& size, const std::string& path) {
    setText("rStatus", status);
    byId("rStatus")->setClassName(ok ? "res-val ok" : "res-val fail");
    setText("rFile", pages);
    setText("rTitle", title);
    setText("rSize", size);
    setText("rPath", path);
}

// Export PDF：printToPDF 写文件，再把文件读回来。
void exportPdf() {
    const bool a4 = g.paper == "a4";
    kui::PDFOptions options;
    options.pageWidth_pt = a4 ? 595.0f : 612.0f;
    options.pageHeight_pt = a4 ? 842.0f : 792.0f;
    options.title = kui::examples::controlValue(byId("docTitle"));
    options.author = "KUI examples";
    options.subject = "printToPDF demo";
    std::error_code error;
    fs::remove(g.file, error);
    const std::string path = kui::examples::utf8PathText(g.file);
    const double start = kui::Platform::now();
    bool written = false;
    try {
        written = g.doc->printToPDF(path, options);
    } catch (const std::exception&) {
        written = false;
    }
    const double elapsed = kui::Platform::now() - start;
    const auto bytes = fs::exists(g.file, error) ? readBytes(g.file) : std::string();
    if (!written || bytes.empty()) {
        showResult(false, "Export failed", "-", "-", "-", path);
        return;
    }
    const int pages = pdfPages(bytes);
    showResult(true, "Exported", std::to_string(pages) + (pages == 1 ? " page" : " pages") + " · " + pdfPaper(bytes), pdfTitle(bytes),
               format1(static_cast<double>(bytes.size()) / 1024.0) + " KB · " + format1(elapsed) + " ms", path);
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Print to PDF",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;

    // 输出文件夹：KUI_EXAMPLE_START_DIR 指的，没设就在系统临时文件夹里。
    const std::string startDir = kui::examples::environmentValue("KUI_EXAMPLE_START_DIR");
    const fs::path folder = startDir.empty() ? fs::temp_directory_path() / "kui_print_to_pdf_demo" : fs::path(startDir);
    std::error_code error;
    fs::create_directories(folder, error);
    g.file = folder / "kui_report.pdf";

    showSections();

    byId("sections")->addEventListener("input", [](kui::Event&) {
        g.sections = std::atoi(kui::examples::controlValue(byId("sections")).c_str());
        showSections();
    });
    byId("paper")->addEventListener("change", [](kui::Event&) { g.paper = kui::examples::controlValue(byId("paper")); });
    byId("exportBtn")->addEventListener("click", [](kui::Event&) { exportPdf(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g.doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

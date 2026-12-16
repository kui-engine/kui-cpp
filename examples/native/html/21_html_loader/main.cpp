// HTML 加载器：Document::loadFile 从磁盘文件加载 HTML。左边的文本框是一页示例 HTML（可以改），「File path」是文件路径（默认在 KUI_EXAMPLE_START_DIR 指的文件夹里，
// 没设就在系统临时文件夹的 kui_html_loader_demo 里），Save 把文本框的内容写进这个文件，Load file 用 loadFile 把文件加载成当前文档：
// 成功时窗口里换成文件的内容，宿主在 body 最前面插一条加载器工具条（文件名 · 元素个数 · 耗时 · 标题，Back to loader 重新加载这个面板）；
// 失败（路径不存在 / 是目录）时 loadFile 不动当前文档，面板原样留着。右边「Result」写真实结果：状态、文件大小、加载耗时、文档标题、元素个数。
// 示例页里的 <link href="theme.css"> 按文件所在目录解析（loadFile 成功后文档的基准路径就是文件的目录）。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>
#include <kui/event/event.h>

#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>

#include "../../common/demo_runtime.h"

namespace fs = std::filesystem;

namespace {

constexpr const char* kEntryId = "native/html/21_html_loader";

// 加载成功后插在 body 最前面的工具条（内联样式，加载进来的页面不需要认识任何样式表）。
constexpr const char* kBarHtml =
    "<div id=\"loaderBar\" style=\"position: fixed; left: 0; right: 0; bottom: 0; z-index: 2147483647; display: flex; flex-direction: row; align-items: center; gap: 12px; "
    "padding: 8px 14px; background: #111827; color: #e5e7eb; border-top: 1px solid #374151; font-family: 'Segoe UI', sans-serif; font-size: 13px;\">"
    "<span id=\"loaderInfo\" style=\"flex: 1;\"></span>"
    "<button id=\"loaderBack\" type=\"button\" style=\"padding: 6px 12px; border: 1px solid #4b5563; border-radius: 6px; background: #1f2937; color: #e5e7eb; font-size: 13px;\">Back to loader</button>"
    "</div>";

struct State {
    kui::Document* doc = nullptr;
    std::string path;     // 文件路径（UTF-8）
    std::string source;   // 面板上的页面源码；回到面板时放回文本框（空 = 用页面里写的示例）
    bool light = false;
    // 最近一次结果（回到面板时重新写出来）
    std::string status = "Nothing done yet";
    bool statusOk = false;
    bool statusFail = false;
    std::string size = "-";
    std::string time = "-";
    std::string title = "-";
    std::string elements = "-";
};

State g;

kui::Element* byId(const char* id) { return g.doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

fs::path pathFromUtf8(const std::string& text) {
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(text.data()), text.size()));
}

// 路径里的文件名（UTF-8）。
std::string fileNameOf(const std::string& path) { return kui::examples::utf8PathText(pathFromUtf8(path).filename()); }

// 文档里的元素个数（根元素 <html> 加上它的全部后代）。
int countElements() {
    int count = 1;
    auto list = g.doc->documentElement()->querySelectorAll("*");
#ifdef KUI_CPP_WRAPPER
    count += static_cast<int>(list.size());
#else
    for (const auto& node : *list) count += node->isElement() ? 1 : 0;
#endif
    return count;
}

std::string documentTitle() {
    auto* title = g.doc->documentElement()->querySelector("title");
    return title ? std::string(title->textContent()) : std::string();
}

std::string millis(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof buffer, "%.1f", value);
    return buffer;
}

// loadFile：原生返回 bool，Wrapper 在失败时抛异常。
bool loadFromFile(const std::string& path) {
#ifdef KUI_CPP_WRAPPER
    try {
        g.doc->loadFile(path);
        return true;
    } catch (const std::exception&) {
        return false;
    }
#else
    return g.doc->loadFile(path);
#endif
}

void showResult() {
    setText("rStatus", g.status);
    byId("rStatus")->setClassName(g.statusOk ? "res-val ok" : g.statusFail ? "res-val fail" : "res-val");
    setText("rSize", g.size);
    setText("rTime", g.time);
    setText("rTitle", g.title);
    setText("rElements", g.elements);
}

void bindPanel();

// 把面板重新加载回来（页面里的文本框、路径、结果都从宿主记着的状态里放回去）。
void backToPanel() {
    if (!kui::examples::loadExamplePage(*g.doc, kEntryId)) return;
    bindPanel();
}

// Save：把文本框的内容写进文件。
void save() {
    g.source = kui::examples::controlValue(byId("source"));
    g.path = kui::examples::controlValue(byId("path"));
    std::error_code error;
    const fs::path file = pathFromUtf8(g.path);
    if (file.has_parent_path()) fs::create_directories(file.parent_path(), error);
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    if (out) out.write(g.source.data(), static_cast<std::streamsize>(g.source.size()));
    out.close();
    if (!out || error) {
        g.status = "Could not save the file";
        g.statusOk = false;
        g.statusFail = true;
    } else {
        g.status = "Saved";
        g.statusOk = true;
        g.statusFail = false;
        g.size = std::to_string(g.source.size()) + " bytes";
    }
    showResult();
}

// Load file：loadFile；成功就换成文件的内容、插工具条，失败就留在面板上写错误。
void load() {
    g.source = kui::examples::controlValue(byId("source"));
    g.path = kui::examples::controlValue(byId("path"));
    std::error_code error;
    const auto bytes = fs::file_size(pathFromUtf8(g.path), error);
    const double start = kui::Platform::now();
    const bool loaded = loadFromFile(g.path);
    const double elapsed = kui::Platform::now() - start;
    if (!loaded) {
        g.status = "Could not open the file";
        g.statusOk = false;
        g.statusFail = true;
        g.size = "-";
        g.time = "-";
        g.title = "-";
        g.elements = "-";
        showResult();
        return;
    }
    // 文档已经换成文件的内容：先记结果，再插工具条（元素个数在插之前数）。
    const std::string title = documentTitle();
    const int elements = countElements();
    g.status = "Loaded";
    g.statusOk = true;
    g.statusFail = false;
    g.size = std::to_string(static_cast<unsigned long long>(error ? 0 : bytes)) + " bytes";
    g.time = millis(elapsed) + " ms";
    g.title = title.empty() ? std::string("(no title)") : title;
    g.elements = std::to_string(elements);
    g.doc->body()->insertAdjacentHTML("afterbegin", kBarHtml);
    setText("loaderInfo", fileNameOf(g.path) + " · " + g.elements + " elements · " + millis(elapsed) + " ms · " + g.title);
    byId("loaderBack")->addEventListener("click", [](kui::Event&) { backToPanel(); });
}

// 面板（page.html）加载好之后：放回状态、挂事件。
void bindPanel() {
    kui::examples::setControlValue(byId("path"), g.path);
    if (!g.source.empty()) kui::examples::setControlValue(byId("source"), g.source);
    g.doc->documentElement()->setAttribute("data-theme", g.light ? "light" : "dark");
    setText("themeBtn", g.light ? "Dark theme" : "Light theme");
    showResult();
    byId("saveBtn")->addEventListener("click", [](kui::Event&) { save(); });
    byId("loadBtn")->addEventListener("click", [](kui::Event&) { load(); });
    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        g.light = !g.light;
        g.doc->documentElement()->setAttribute("data-theme", g.light ? "light" : "dark");
        setText("themeBtn", g.light ? "Dark theme" : "Light theme");
    });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — HTML Loader",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g.doc = doc;

    // 工作文件夹：KUI_EXAMPLE_START_DIR 指的，没设就在系统临时文件夹里。文件还没有时 Load file 会得到真实的「打不开」。
    const std::string startDir = kui::examples::environmentValue("KUI_EXAMPLE_START_DIR");
    const fs::path folder = startDir.empty() ? fs::temp_directory_path() / "kui_html_loader_demo" : pathFromUtf8(startDir);
    std::error_code error;
    fs::create_directories(folder, error);
    g.path = kui::examples::utf8PathText(folder / "hello.html");

    bindPanel();

    return kui::Platform::run();
}

// Markdown Editor：左边写 Markdown、右边实时预览。Markdown → HTML 的转换在 page.html 底部的 Lua 里（各语言共用这一份），textarea 每次 input 都重画预览。
// 宿主只管文件与状态：
// - 文件：工作文件夹（环境变量 KUI_EXAMPLE_START_DIR，没设时是系统临时目录下的 kui_markdown_editor）里的 notes.md。启动时有就打开、没有就放样例；
//   Open 从磁盘重读（文件不在时状态写「notes.md not found」，内容不动），Save 写回；New 清空，Sample 换回样例（样例文本在页面里隐藏的 #sample）；
// - 状态：#docState 是「Not saved yet / Saved / Modified」，用户一改就是 Modified；#stats 是字数 · 字符数（Unicode 码点）· 行数；
// - 宿主从代码里改了编辑器内容之后派发一个 input 事件，预览就和用户打字时一样由页面脚本重画（宿主自己的 input 监听器借一个标志把这次当作「不是用户改的」）；
// - 右上角按钮切明暗主题。
#include <kui/kui.h>
#ifdef KUI_HAS_SCRIPTING
#include <kui/script/script_engine.h>
#endif

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <system_error>

#include "../../native/common/demo_runtime.h"

namespace fs = std::filesystem;

namespace {

constexpr const char* kEntryId = "apps/markdown_editor";
constexpr const char* kFileName = "notes.md";

kui::Document* g_doc = nullptr;
fs::path g_file;
bool g_programmatic = false;   // 宿主自己派发的 input：不算用户修改

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = byId(id)) element->setTextContent(text);
}

void setState(const std::string& state) { setText("docState", state); }

// 字数（以空白分隔的词）、字符数（UTF-8 码点）、行数（空文本 0 行，否则换行数 + 1）。
void updateStats(const std::string& text) {
    int words = 0, chars = 0, lines = text.empty() ? 0 : 1;
    bool inWord = false;
    for (unsigned char c : text) {
        if ((c & 0xC0) != 0x80) ++chars;
        if (c == '\n') ++lines;
        const bool space = c == ' ' || c == '\n' || c == '\r' || c == '\t';
        if (!space && !inWord) ++words;
        inWord = !space;
    }
    setText("stats", std::to_string(words) + " words \xC2\xB7 " + std::to_string(chars) + " characters \xC2\xB7 " +
                         std::to_string(lines) + " lines");
}

// 从代码里换掉编辑器的内容，再派发 input 让页面脚本重画预览（浏览器里的 el.dispatchEvent(new Event('input')) 同理）。
void setEditorText(const std::string& text) {
    auto* editor = byId("editor");
    if (!editor) return;
    kui::examples::setControlValue(editor, text);
    g_programmatic = true;
#ifdef KUI_CPP_WRAPPER
    editor->dispatchEvent("input", true, false);
#else
    kui::Event input("input", true, false);
    g_doc->eventDispatcher()->dispatchSyntheticEvent(editor, input);
#endif
    g_programmatic = false;
    updateStats(text);
}

bool readFile(const fs::path& path, std::string& text) {
    std::ifstream input(path, std::ios::binary);
    if (!input) return false;
    std::ostringstream stream;
    stream << input.rdbuf();
    text = stream.str();
    return true;
}

void openFile() {
    std::string text;
    if (!readFile(g_file, text)) {
        setState(std::string(kFileName) + " not found");
        return;
    }
    setEditorText(text);
    setState("Saved");
}

void saveFile() {
    std::ofstream output(g_file, std::ios::binary | std::ios::trunc);
    const std::string text = kui::examples::controlValue(byId("editor"));
    output << text;
    output.close();
    setState(output ? "Saved" : "Save failed");
}

void on(const char* id, const char* event, std::function<void()> fn) {
    if (auto* element = byId(id)) element->addEventListener(event, [fn](kui::Event&) { fn(); });
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Markdown Editor",
        .width  = 800,
        .height = 600,
    });
    // 脚本引擎由本示例自己建（预览的转换在页面 Lua 里），两个引擎不能同时绑一个窗口，所以测试开关不再替它建。
    kui::examples::TestHooks hooks(*window, 1, /*bindScript=*/false);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    g_doc = doc;

#ifdef KUI_HAS_SCRIPTING
    auto scriptEngine = kui::ScriptEngine::create();
    if (scriptEngine) {
        scriptEngine->setErrorHandler([](const kui::String& error, const kui::String& source, int line) {
            std::fprintf(stderr, "[Lua Error] %s:%d  %s\n", source.c_str(), line, error.c_str());
        });
        scriptEngine->bindDocument(doc);
        scriptEngine->executeScripts();
        window->setScriptEngine(scriptEngine.get());
    } else {
        std::fprintf(stderr, "[markdown_editor] ScriptEngine::create() failed; the preview will not render.\n");
    }
#else
    std::fprintf(stderr, "[markdown_editor] KUI_HAS_SCRIPTING is off; the preview will not render.\n");
#endif
    hooks.start();

    // 工作文件夹与文件：有 notes.md 就打开，没有就放样例（不自动保存）。
    const std::string startDir = kui::examples::environmentValue("KUI_EXAMPLE_START_DIR");
    const fs::path folder = startDir.empty() ? fs::temp_directory_path() / "kui_markdown_editor" : fs::path(startDir);
    std::error_code error;
    fs::create_directories(folder, error);
    g_file = folder / kFileName;
    setText("filePath", kui::examples::utf8PathText(g_file));
    if (fs::exists(g_file, error)) {
        openFile();
    } else {
        setEditorText(kui::examples::controlValue(byId("sample")));
        setState("Not saved yet");
    }

    // 用户的每一次修改（打字、删除、粘贴、撤销）都会触发 input：页面脚本重画预览，宿主更新统计并标成 Modified。
    on("editor", "input", [] {
        if (g_programmatic) return;
        updateStats(kui::examples::controlValue(byId("editor")));
        setState("Modified");
    });
    on("newBtn", "click", [] {
        setEditorText("");
        setState("Modified");
    });
    on("sampleBtn", "click", [] {
        setEditorText(kui::examples::controlValue(byId("sample")));
        setState("Modified");
    });
    on("openBtn", "click", [] { openFile(); });
    on("saveBtn", "click", [] { saveFile(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    on("themeBtn", "click", [] {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

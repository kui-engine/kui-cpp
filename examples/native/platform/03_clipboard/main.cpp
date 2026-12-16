// 剪贴板：用 Platform::setClipboardText / clipboardText / hasClipboardText 读写系统剪贴板里的文本。
// Copy 把多行输入框里的文字写进剪贴板并在旁边写「Copied N characters」（输入框是空的就什么都不做、提示原因）；Paste 把剪贴板里的文字读进结果框，
// 并现算字符数（按 UTF-8 码点）、字节数、行数；Paste into field 把剪贴板文字填回输入框；右边「Clipboard now」写当前剪贴板是否有文字与前 60 个字符的预览，
// 点 Refresh 或窗口重新获得焦点（用户多半刚在别处复制过）时刷新；History 记本窗口做过的操作（最新在前，最多 6 条）。
// 读出来的文字一律用 setTextContent 写进页面，不当成标记解析；剪贴板为空时结果框写 (empty)。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/platform/03_clipboard";
constexpr int kHistoryMax = 6;
constexpr int kPreviewChars = 60;

kui::Document* g_doc = nullptr;
std::vector<std::string> g_history;

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

// UTF-8 码点数：不是续字节（10xxxxxx）的字节各算一个字符。
int countChars(const std::string& text) {
    int count = 0;
    for (unsigned char byte : text) {
        if ((byte & 0xC0) != 0x80) ++count;
    }
    return count;
}

// 行数：空串 0；否则换行符个数，末尾不是换行再加一行（"a\nb" 2 行，"a\n" 1 行）。
int countLines(const std::string& text) {
    if (text.empty()) return 0;
    int lines = 0;
    for (char c : text) {
        if (c == '\n') ++lines;
    }
    if (text.back() != '\n') ++lines;
    return lines;
}

std::string characters(int n) { return std::to_string(n) + (n == 1 ? " character" : " characters"); }
std::string linesText(int n) { return std::to_string(n) + (n == 1 ? " line" : " lines"); }

// 前 limit 个字符（码点，不会切断多字节字符），超出的写省略号。
std::string preview(const std::string& text, int limit) {
    int count = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if ((static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) {
            if (count == limit) return text.substr(0, i) + "…";
            ++count;
        }
    }
    return text;
}

void pushHistory(const std::string& line) {
    g_history.insert(g_history.begin(), line);
    if (static_cast<int>(g_history.size()) > kHistoryMax) g_history.pop_back();
    std::string joined;
    for (std::size_t i = 0; i < g_history.size(); ++i) {
        if (i) joined += "\n";
        joined += g_history[i];
    }
    setText("history", joined);
}

// 「Clipboard now」：此刻剪贴板里有没有文字、前 60 个字符。
void refreshNow() {
    const bool has = kui::Platform::hasClipboardText();
    setText("hasText", has ? "Yes" : "No");
    setText("preview", has ? preview(kui::Platform::clipboardText(), kPreviewChars) : std::string("(no text)"));
}

void onCopy() {
    const std::string text = kui::examples::controlValue(byId("copyInput"));
    if (text.empty()) {
        setText("copyStatus", "Nothing to copy: the field is empty.");
        pushHistory("Copy skipped: the field is empty");
        return;
    }
    kui::Platform::setClipboardText(text);
    const int n = countChars(text);
    setText("copyStatus", "Copied " + characters(n) + " to the clipboard.");
    pushHistory("Copied " + characters(n));
    refreshNow();
}

void showPasted(const std::string& text) {
    setText("pasteResult", text);
    setText("pasteChars", std::to_string(countChars(text)));
    setText("pasteBytes", std::to_string(text.size()));
    setText("pasteLines", std::to_string(countLines(text)));
}

void onPaste() {
    const std::string text = kui::Platform::clipboardText();
    if (text.empty()) {
        showPasted("(empty)");
        setText("pasteChars", "0");
        setText("pasteBytes", "0");
        setText("pasteLines", "0");
        pushHistory("Paste: the clipboard has no text");
        return;
    }
    showPasted(text);
    pushHistory("Pasted " + characters(countChars(text)) + " (" + linesText(countLines(text)) + ")");
}

void onPasteInto() {
    const std::string text = kui::Platform::clipboardText();
    if (text.empty()) {
        pushHistory("Paste into field: the clipboard has no text");
        return;
    }
    kui::examples::setControlValue(byId("copyInput"), text);
    pushHistory("Pasted " + characters(countChars(text)) + " into the field");
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — Clipboard",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    refreshNow();

    byId("copyBtn")->addEventListener("click", [](kui::Event&) { onCopy(); });
    byId("pasteBtn")->addEventListener("click", [](kui::Event&) { onPaste(); });
    byId("pasteIntoBtn")->addEventListener("click", [](kui::Event&) { onPasteInto(); });
    byId("refreshBtn")->addEventListener("click", [](kui::Event&) { refreshNow(); });
    window->addEventListener("focus", [](kui::Event&) { refreshNow(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

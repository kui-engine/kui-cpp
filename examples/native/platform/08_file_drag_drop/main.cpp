// 外部文件拖放：从操作系统（资源管理器 / Finder / 文件管理器）把文件或文件夹拖进窗口。整个窗口是投放目标（监听挂在根元素上），拖进来时左上的投放区高亮；
// 松手后 drop 事件带来 UTF-8 路径列表，页面右边的表按路径拆出名字、类型（按扩展名分类）与所在文件夹，同一路径只收一次。
// 标准 HTML 拖放的约定在这里同样成立：dragenter / dragover 里要 preventDefault() 才允许投放（否则收到 dragleave，系统显示「不允许」光标），drop 里 preventDefault() 表示这次投放已被接收，
// 投放成功之后不会再有 dragleave——所以高亮在 drop 里自己去掉。左下角的四个计数是这四个事件各来了几次；页面里那块可拖的文字（draggable="true"）拖上来是同一套事件、但没有文件，页面写「That drop carried no files.」。
// 没有文件管理器在手（远程桌面、无界面环境）时，可以在输入框里键入路径再按 Add 或回车：走同一个加入函数。路径一律当文本写进页面（表格逐元素创建，setInnerHTML 只用来清空），
// 旧版把路径拼进 setInnerHTML——路径里带 < 或 & 会破坏页面。路径拆分只按 / 与 \ 两种分隔符做字符串运算，不碰文件系统。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/platform/08_file_drag_drop";

kui::Document* g_doc = nullptr;
std::vector<std::string> g_items;      // 已收到的路径，按先后顺序
int g_enter = 0, g_over = 0, g_leave = 0, g_drop = 0;

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const char* id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id)) element->setTextContent(text);
}

std::string items(int n) { return std::to_string(n) + (n == 1 ? " item" : " items"); }

struct PathParts {
    std::string parent;
    std::string name;
};

// 去掉末尾的分隔符（保留至少一个字符），再按最后一个 / 或 \ 拆成上一级与名字；
// 上一级为空（"/home"）或以冒号结尾（"C:\x"）时补回那个分隔符（"/"、"C:\"）。
PathParts splitPath(const std::string& path) {
    std::string trimmed = path;
    while (trimmed.size() > 1 && (trimmed.back() == '/' || trimmed.back() == '\\')) trimmed.pop_back();
    const std::size_t at = trimmed.find_last_of("/\\");
    if (at == std::string::npos) return {"", trimmed};
    std::string parent = trimmed.substr(0, at);
    if (parent.empty() || parent.back() == ':') parent += trimmed[at];
    return {parent, trimmed.substr(at + 1)};
}

// 扩展名转小写（只处理 ASCII 字母）；没有扩展名（无点、点开头、点结尾）返回空串。
std::string extensionOf(const std::string& name) {
    const std::size_t dot = name.rfind('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 == name.size()) return "";
    std::string ext = name.substr(dot + 1);
    for (char& c : ext) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return ext;
}

bool oneOf(const std::string& ext, const std::vector<std::string>& list) {
    for (const auto& item : list) {
        if (item == ext) return true;
    }
    return false;
}

// 按扩展名分类（同一个表在三种语言里一字不差）。
std::string categoryOf(const std::string& ext) {
    if (ext.empty()) return "No extension";
    if (oneOf(ext, {"png", "jpg", "jpeg", "gif", "bmp", "webp", "svg", "ico"})) return "Image";
    if (oneOf(ext, {"txt", "md", "pdf", "doc", "docx", "rtf", "odt"})) return "Document";
    if (oneOf(ext, {"c", "h", "cpp", "hpp", "cc", "rs", "go", "py", "js", "ts", "html", "css", "json", "xml", "yml", "yaml", "toml", "sh"})) return "Code";
    if (oneOf(ext, {"zip", "7z", "rar", "tar", "gz", "bz2", "xz"})) return "Archive";
    if (oneOf(ext, {"mp3", "wav", "flac", "ogg", "mp4", "mkv", "avi", "mov", "webm"})) return "Media";
    return "Other";
}

void renderCounters() {
    setText("evEnter", std::to_string(g_enter));
    setText("evOver", std::to_string(g_over));
    setText("evLeave", std::to_string(g_leave));
    setText("evDrop", std::to_string(g_drop));
}

void appendCell(kui::Element* row, const std::string& text, const char* className) {
    auto cell = g_doc->createElement("td");
    if (className[0]) cell->setClassName(className);
    cell->setTextContent(text);
    row->appendChild(cell);
}

// 重画右边的表：空时写一句提示，否则一个三列的表（名字、类型、所在文件夹），每个单元格都是 setTextContent 写的纯文本。
void renderItems() {
    auto* box = byId("items");
    box->setInnerHTML("");
    setText("summary", g_items.empty() ? std::string() : "(" + std::to_string(g_items.size()) + ")");
    if (g_items.empty()) {
        auto empty = g_doc->createElement("div");
        empty->setClassName("empty");
        empty->setTextContent("No items yet. Drop files here or type a path.");
        box->appendChild(empty);
        return;
    }
    auto table = g_doc->createElement("table");
    table->setClassName("tbl");
    auto head = g_doc->createElement("thead");
    auto headRow = g_doc->createElement("tr");
    for (const char* title : {"Name", "Type", "Folder"}) {
        auto th = g_doc->createElement("th");
        th->setTextContent(title);
        headRow->appendChild(th);
    }
    head->appendChild(headRow);
    table->appendChild(head);
    auto body = g_doc->createElement("tbody");
    for (const std::string& path : g_items) {
        const PathParts parts = splitPath(path);
        auto row = g_doc->createElement("tr");
        appendCell(row.get(), parts.name, "");
        appendCell(row.get(), categoryOf(extensionOf(parts.name)), "");
        appendCell(row.get(), parts.parent.empty() ? std::string("-") : parts.parent, "dir");
        body->appendChild(row);
    }
    table->appendChild(body);
    box->appendChild(table);
}

// 把一批路径加进列表（已经有的不再收）；verb 是 Dropped（系统拖放）或 Added（手工键入）。
void addPaths(const std::vector<std::string>& paths, const std::string& verb) {
    int added = 0, already = 0;
    for (const std::string& path : paths) {
        if (path.empty()) continue;
        bool known = false;
        for (const std::string& item : g_items) {
            if (item == path) { known = true; break; }
        }
        if (known) {
            ++already;
        } else {
            g_items.push_back(path);
            ++added;
        }
    }
    std::string message = added > 0 ? verb + " " + items(added) : std::string("Nothing new");
    if (already > 0) message += " · " + std::to_string(already) + " already listed";
    setText("status", message);
    renderItems();
}

// 去掉首尾的空格与制表符。
std::string trimBlanks(const std::string& text) {
    std::size_t from = 0, to = text.size();
    while (from < to && (text[from] == ' ' || text[from] == '\t')) ++from;
    while (to > from && (text[to - 1] == ' ' || text[to - 1] == '\t')) --to;
    return text.substr(from, to - from);
}

void addTyped() {
    auto* input = byId("pathInput");
    const std::string path = trimBlanks(kui::examples::controlValue(input));
    if (path.empty()) {
        setText("status", "Type a path first.");
        return;
    }
    addPaths({path}, "Added");
    kui::examples::setControlValue(input, "");
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — External File Drag & Drop",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    renderItems();
    renderCounters();

    // 整个窗口是投放目标：监听挂在根元素上。dragenter / dragover 里 preventDefault() 才允许投放。
    auto* root = doc->documentElement();
    root->addEventListener("dragenter", [](kui::Event& e) {
        ++g_enter;
        e.preventDefault();
        byId("zone")->setClassName("zone over");
        renderCounters();
    });
    root->addEventListener("dragover", [](kui::Event& e) {
        ++g_over;
        e.preventDefault();
        byId("zone")->setClassName("zone over");
        renderCounters();
    });
    root->addEventListener("dragleave", [](kui::Event&) {
        ++g_leave;
        byId("zone")->setClassName("zone");
        renderCounters();
    });
    // 投放成功之后不再有 dragleave，所以高亮在 drop 里自己去掉；只有真带了文件才 preventDefault()（表示收下了）。
    root->addEventListener("drop", [](kui::Event& e) {
        ++g_drop;
        byId("zone")->setClassName("zone");
        const std::vector<std::string> files = kui::examples::dragFiles(e);
        if (files.empty()) {
            setText("status", "That drop carried no files.");
        } else {
            e.preventDefault();
            addPaths(files, "Dropped");
        }
        renderCounters();
    });

    // 页面里那块可拖的文字：拖上来走同一套事件，但不带文件。
    byId("textChip")->addEventListener("dragstart", [](kui::Event& e) {
        kui::examples::setDragData(e, "text/plain", "A text snippet, not a file");
    });

    byId("addBtn")->addEventListener("click", [](kui::Event&) { addTyped(); });
    byId("pathInput")->addEventListener("keydown", [](kui::Event& e) {
        if (static_cast<kui::KeyboardEvent&>(e).key() == "Enter") addTyped();
    });
    byId("clearBtn")->addEventListener("click", [](kui::Event&) {
        g_items.clear();
        setText("status", "List cleared.");
        renderItems();
    });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* theme = g_doc->documentElement();
        const bool dark = theme->getAttribute("data-theme") != "light";
        theme->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}

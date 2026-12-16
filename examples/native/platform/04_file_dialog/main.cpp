// 原生文件对话框：Platform::openFileDialog / openFilesDialog / saveFileDialog / selectFolderDialog 弹出操作系统自己的（模态）对话框，选中返回路径，取消返回空。
// 本例把四种结果写在页面右边：状态（Chosen. / Cancelled.）、完整路径（多选时一行一个）、从路径拆出来的文件名与扩展名（文件夹则是名字与上一级），History 记最近 6 次。
// 选项：「Start in folder」交给 defaultPath（一个存在的文件夹：对话框从那里打开，压过系统记着的「这个程序上次用过的文件夹」）；「File type filter」同时给打开与保存对话框（每个模式一项下拉）；
// 保存对话框的默认文件名走同一个 defaultPath——「起始文件夹 / 文件名」让对话框从那个文件夹打开并预填文件名（起始文件夹为空就只预填名字）；
// 勾上「Open: select several files」后 Open 改弹多选对话框（Platform::openFilesDialog，旧版 allowMultiple 不被任何对话框读，一直是单选）。
// 选文件夹对话框没有初始文件夹与过滤器。路径拆分只按 / 与 \ 两种分隔符做字符串运算，不碰文件系统。
// 页面是同目录的 page.html（各语言共用），页面外壳用 examples/_shared/kui-example.css；本文件只管宿主逻辑。
#include <kui/kui.h>

#include <string>
#include <vector>

#include "../../common/demo_runtime.h"

namespace {

constexpr const char* kEntryId = "native/platform/04_file_dialog";
constexpr int kHistoryMax = 6;

kui::Document* g_doc = nullptr;
std::vector<std::string> g_history;

kui::Element* byId(const char* id) { return g_doc->getElementById(id); }

void setText(const std::string& id, const std::string& text) {
    if (auto* element = g_doc->getElementById(id.c_str())) element->setTextContent(text);
}

// 过滤器：下拉框的值 -> 传给打开对话框的模式列表（text 是默认）。
std::vector<std::string> filtersFor(const std::string& choice) {
    if (choice == "web") return {"*.html", "*.css"};
    if (choice == "all") return {"*.*"};
    return {"*.txt", "*.md"};
}

// 保存对话框的 defaultPath：「起始文件夹 / 文件名」；任何一个为空就只剩另一个（都空是空串）。
// 分隔符用文件夹自己用的那一种（有反斜杠就用反斜杠，否则用正斜杠）：Windows 上「反斜杠的文件夹 + 正斜杠 + 名字」混着写，对话框没有从那个文件夹打开（见工作日志）。
std::string joinPath(const std::string& folder, const std::string& name) {
    if (folder.empty()) return name;
    if (name.empty()) return folder;
    const char last = folder.back();
    if (last == '/' || last == '\\') return folder + name;
    return folder + (folder.find('\\') != std::string::npos ? '\\' : '/') + name;
}

std::string filterLine(const std::string& choice) {
    std::string line = "Filters: ";
    const auto filters = filtersFor(choice);
    for (std::size_t i = 0; i < filters.size(); ++i) {
        if (i) line += ", ";
        line += filters[i];
    }
    return line;
}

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

// 扩展名：名字里最后一个点起（不含以点开头的 ".gitignore" 与以点结尾的 "a."），没有写 (none)。
std::string extensionOf(const std::string& name) {
    const std::size_t dot = name.rfind('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 == name.size()) return "(none)";
    return name.substr(dot);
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

// kind：open / save / folder；path 为空表示用户取消了对话框。
void show(const std::string& kind, const char* label, const kui::Optional<std::string>& path) {
    if (!path || path->empty()) {
        setText(kind + "State", "Cancelled.");
        setText(kind + "Path", "");
        setText(kind + "Name", "-");
        setText(kind == "folder" ? "folderParent" : kind + "Ext", "-");
        pushHistory(std::string(label) + ": cancelled");
        return;
    }
    const PathParts parts = splitPath(*path);
    setText(kind + "State", "Chosen.");
    setText(kind + "Path", *path);
    setText(kind + "Name", parts.name);
    if (kind == "folder") setText("folderParent", parts.parent.empty() ? "-" : parts.parent);
    else setText(kind + "Ext", extensionOf(parts.name));
    pushHistory(std::string(label) + ": " + *path);
}

// 打开对话框多选的结果：状态写个数，路径一行一个，名字与扩展名各自用逗号连起来（扩展名去重，保持第一次出现的顺序）；取消同单选。
void showMany(const std::vector<std::string>& paths) {
    if (paths.empty()) {
        show("open", "Open", kui::Optional<std::string>());
        return;
    }
    const std::string count = std::to_string(paths.size()) + (paths.size() == 1 ? " file" : " files");
    std::string joinedPaths, names, extensions;
    std::vector<std::string> seen;
    for (const std::string& path : paths) {
        const std::string name = splitPath(path).name;
        const std::string ext = extensionOf(name);
        if (!joinedPaths.empty()) joinedPaths += "\n";
        joinedPaths += path;
        if (!names.empty()) names += ", ";
        names += name;
        bool known = false;
        for (const std::string& item : seen) known = known || item == ext;
        if (!known) {
            seen.push_back(ext);
            if (!extensions.empty()) extensions += ", ";
            extensions += ext;
        }
    }
    setText("openState", "Chosen " + count + ".");
    setText("openPath", joinedPaths);
    setText("openName", names);
    setText("openExt", extensions);
    pushHistory("Open: " + count + " (" + names + ")");
}

std::string defaultSavePath() {
    return joinPath(kui::examples::controlValue(byId("startDir")), kui::examples::controlValue(byId("saveAs")));
}

void onOpen() {
    const std::string choice = kui::examples::controlValue(byId("filter"));
    const std::string startDir = kui::examples::controlValue(byId("startDir"));
    if (kui::examples::controlChecked(byId("multi"))) {
        showMany(kui::Platform::openFilesDialog({"Open documents", startDir, filtersFor(choice), true}));
        return;
    }
    show("open", "Open", kui::Platform::openFileDialog({"Open a document", startDir, filtersFor(choice), false}));
}

void onSave() {
    const std::string choice = kui::examples::controlValue(byId("filter"));
    show("save", "Save", kui::Platform::saveFileDialog({"Save a document", defaultSavePath(), filtersFor(choice)}));
}

void onFolder() {
    show("folder", "Folder", kui::Platform::selectFolderDialog("Select a folder"));
}

// 过滤器那一行与「保存对话框会建议的路径」那一行：都是即将传给对话框的值，输入变了就重算。
void updateFilterLine() {
    setText("filterText", filterLine(kui::examples::controlValue(byId("filter"))));
    const std::string suggested = defaultSavePath();
    setText("saveHint", "Save suggests: " + (suggested.empty() ? std::string("(nothing)") : suggested));
}

} // namespace

int main() {
    kui::Platform::init();

    auto window = kui::Window::create({
        .title  = "KUI — File Dialog",
        .width  = 800,
        .height = 600,
    });
    kui::examples::TestHooks hooks(*window);

    auto* doc = window->document();
    if (!kui::examples::loadExamplePage(*doc, kEntryId)) return 2;
    hooks.start();

    g_doc = doc;
    updateFilterLine();

    byId("openBtn")->addEventListener("click", [](kui::Event&) { onOpen(); });
    byId("saveBtn")->addEventListener("click", [](kui::Event&) { onSave(); });
    byId("folderBtn")->addEventListener("click", [](kui::Event&) { onFolder(); });
    byId("filter")->addEventListener("change", [](kui::Event&) { updateFilterLine(); });
    byId("startDir")->addEventListener("input", [](kui::Event&) { updateFilterLine(); });
    byId("saveAs")->addEventListener("input", [](kui::Event&) { updateFilterLine(); });

    // 明暗两套主题只差根元素上的 data-theme，颜色全部经共享样式里的 --kx-* 取值。
    byId("themeBtn")->addEventListener("click", [](kui::Event&) {
        auto* root = g_doc->documentElement();
        const bool dark = root->getAttribute("data-theme") != "light";
        root->setAttribute("data-theme", dark ? "light" : "dark");
        setText("themeBtn", dark ? "Dark theme" : "Light theme");
    });

    return kui::Platform::run();
}
